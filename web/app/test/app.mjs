// LIVEnPERF Companion: the stage rules, against the editor's simulated FM-1 (js/mock.js) behind the demo backend.
//   node --import ./test/register.mjs test/app.mjs
import assert from "node:assert/strict";
import { Connection } from "../js/conn.js";
import { demoBackend } from "../js/midi/demo.js";
import { History } from "../js/history.js";
import { memoryKv } from "../js/kv.js";
import { Store } from "#core/store.js";
import { objectsOf, restore } from "#core/backup.js";
import { LNP } from "#core/format.js";

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function until(f, ms = 3000, what = "condition") {
  const t0 = Date.now();
  while (!f()) { if (Date.now() - t0 > ms) throw new Error("timeout waiting for " + what); await sleep(5); }
}
let n = 0;
const test = async (name, fn) => { await fn(); n++; console.log("ok", name); };
const fast = { heartbeat: 60, look: [10, 20, 30] };

await test("finds the FM-1 and reads INFO", async () => {
  const be = demoBackend({ latency: 1 }), c = new Connection(be, fast);
  c.start(); await until(() => c.ready, 2000, "ready");
  assert.equal(c.info.lnp, 1); assert.equal(c.name, "Demo FM-1");
  c.stop(); assert.equal(c.state, "off");
});

await test("cable out -> lost at once; cable in -> ready again by itself", async () => {
  const be = demoBackend({ latency: 1 }), c = new Connection(be, fast), seen = [];
  c.on("state", (s) => seen.push(s));
  c.start(); await until(() => c.ready);
  be.unplug(); assert.equal(c.state, "lost");
  await sleep(80); assert.equal(c.state, "lost");
  be.plug(); await until(() => c.ready, 2000, "reconnect");
  assert.deepEqual(seen.filter((s, i) => s !== seen[i - 1]), ["searching", "ready", "lost", "ready"]);
  c.stop();
});

await test("silent device (port open, no answers) -> lost by the heartbeat, back when it answers", async () => {
  const be = demoBackend({ latency: 1 }), c = new Connection(be, fast);
  c.start(); await until(() => c.ready);
  be.silence(true);
  await until(() => c.state === "lost", 3000, "heartbeat loss");
  be.silence(false); await until(() => c.ready, 3000, "back");
  c.stop();
});

await test("a write cut by the cable fails once and is not retried; the FM-1 keeps a valid set", async () => {
  const be = demoBackend({ latency: 1 }), c = new Connection(be, fast), st = new Store();
  c.start(); await until(() => c.ready);
  await st.read(c.rq);
  const k = st.songs.findIndex((s) => s.used);
  st.songs[k].bpm = 133;
  const before = be.device.writes;
  setTimeout(() => be.unplug(), 3);
  await assert.rejects(c.write((rq) => st.send(rq)));
  await sleep(50);
  assert.equal(be.device.writes, before, "nothing half-written was committed");
  be.plug(); await until(() => c.ready);
  await st.read(c.rq, () => {}, true);                  // keep the working copy
  assert.equal(st.songs[k].bpm, 133, "the change is still in the app");
  await c.write((rq) => st.send(rq));
  assert.equal(be.device.writes, before + 1);
  c.stop();
});

await test("SHOW: the app cannot write (the firmware refuses, nothing changes)", async () => {
  const be = demoBackend({ latency: 1 }), c = new Connection(be, fast), st = new Store();
  c.start(); await until(() => c.ready);
  await st.read(c.rq);
  st.songs[st.songs.findIndex((s) => s.used)].bpm = 99;
  be.device.show = true;
  const w = be.device.writes;
  await assert.rejects(c.write((rq) => st.send(rq)), (e) => e.key === "showMode");
  assert.equal(be.device.writes, w);
  assert.ok(st.dirty, "the change stays in the app");
  c.stop();
});

await test("one write at a time", async () => {
  const be = demoBackend({ latency: 1 }), c = new Connection(be, fast);
  c.start(); await until(() => c.ready);
  const a = c.write(() => sleep(30));
  await assert.rejects(c.write(() => 1), (e) => e.key === "busy");
  await a; c.stop();
});

await test("automatic backup: first time reads all, then only what changed; history kept and pruned", async () => {
  const be = demoBackend({ latency: 0 }), c = new Connection(be, fast);
  let t = 1000;
  const h = new History(memoryKv(), { keep: 2, now: () => ++t });
  c.start(); await until(() => c.ready);
  const r1 = await h.take(c.rq, c.info, c.name);
  assert.ok(r1.changed && r1.read > 0);
  for (let b = 0; b < LNP.BANKS; b++) assert.ok(r1.snap.objects.some((o) => o.id === LNP.OBJ_SONG0 + b), "song bank " + b);
  const r2 = await h.take(c.rq, c.info, c.name);
  assert.equal(r2.read, 0); assert.equal(r2.changed, false);
  assert.equal((await h.list()).length, 1);
  // a change on the FM-1: only that object is read again
  const id = LNP.OBJ_SETLIST, d = Uint8Array.from(be.device.objs.get(id)); d[8] ^= 0; d[4] = Math.max(0, d[4] - 1);
  be.device.objs.set(id, d);
  const r3 = await h.take(c.rq, c.info, c.name);
  assert.ok(r3.changed); assert.equal(r3.read, d.length);
  const d2 = Uint8Array.from(d); d2[4] = Math.max(0, d2[4] - 1); be.device.objs.set(id, d2);
  await h.take(c.rq, c.info, c.name);
  const all = await h.list();
  assert.equal(all.length, 2, "kept 2");
  // the oldest blob of the setlist is gone, the ones in use are there
  const blobs = (await h.kv.keys("blob/40/")).length;
  assert.equal(blobs, 2);
  // the file opens with the editor's reader, and restores
  const f = await h.toFile(all[1]);
  const m = objectsOf(JSON.parse(JSON.stringify(f)));
  assert.deepEqual([...m.get(id)], [...d]);
  const out = await c.write((rq) => restore(rq, m, ["gSongs"]));
  assert.ok(out.written.includes(id));
  assert.deepEqual([...be.device.objs.get(id)], [...d]);
  c.stop();
});

await test("automatic backup never writes to the FM-1", async () => {
  const be = demoBackend({ latency: 0 }), c = new Connection(be, fast), h = new History(memoryKv());
  c.start(); await until(() => c.ready);
  const w = be.device.writes; be.device.log.length = 0;
  await h.take(c.rq, c.info, c.name);
  assert.equal(be.device.writes, w);
  assert.ok(!be.device.log.some((cmd) => [3, 8, 11, 12, 13, 14, 36].includes(cmd)), "only reads were sent");
  c.stop();
});


// ---- the working copy across a restart and a reconnection
const { saveWork, loadWork, readMerged, takeDevice } = await import("../js/work.js");
await test("working copy: saved, restored after a restart, merged with what changed on the FM-1", async () => {
  const be = demoBackend({ latency: 0 }), kv = memoryKv();
  let c = new Connection(be, fast), st = new Store();
  c.start(); await until(() => c.ready);
  await readMerged(c.rq, st);
  const used = st.songs.filter((s) => s.used).map((s) => s.slot);
  const mine = used[0], theirs = used.find((k) => Math.floor(k / 3) !== Math.floor(mine / 3));
  st.songs[mine].bpm = 141;
  await saveWork(kv, st);
  c.stop();
  // meanwhile, on the FM-1, a song of another bank changes (someone saved on the device)
  const bid = LNP.OBJ_SONG0 + Math.floor(theirs / 3);
  const fmw = new Store(); fmw.setObjects(be.device.objs); fmw.songs[theirs].bpm = 77;
  be.device.objs.set(bid, fmw.objectBytes(bid));
  // the app starts again
  st = new Store(); assert.ok(await loadWork(kv, st)); assert.equal(st.songs[mine].bpm, 141); assert.ok(st.dirty);
  c = new Connection(be, fast); c.start(); await until(() => c.ready);
  const r = await readMerged(c.rq, st);
  assert.deepEqual(r.conflicts, []); assert.deepEqual(r.took, [bid]);
  assert.equal(st.songs[mine].bpm, 141, "mine kept");
  assert.equal(st.songs[theirs].bpm, 77, "the FM-1's taken");
  await c.write((rq) => st.send(rq));
  const check = new Store(); await check.read(c.rq);
  assert.equal(check.songs[mine].bpm, 141); assert.equal(check.songs[theirs].bpm, 77, "the FM-1's change was not overwritten");
  c.stop();
});
await test("working copy: the same bank changed in both -> conflict, the person picks", async () => {
  const be = demoBackend({ latency: 0 }), kv = memoryKv();
  let c = new Connection(be, fast), st = new Store();
  c.start(); await until(() => c.ready);
  await readMerged(c.rq, st);
  const k = st.songs.find((s) => s.used).slot, bid = LNP.OBJ_SONG0 + Math.floor(k / 3);
  st.songs[k].bpm = 141; await saveWork(kv, st); c.stop();
  const fmw = new Store(); fmw.setObjects(be.device.objs); fmw.songs[k].bpm = 66; be.device.objs.set(bid, fmw.objectBytes(bid));
  st = new Store(); await loadWork(kv, st);
  c = new Connection(be, fast); c.start(); await until(() => c.ready);
  const r = await readMerged(c.rq, st);
  assert.deepEqual(r.conflicts, [bid]); assert.equal(st.songs[k].bpm, 141);
  takeDevice(st, r.conflicts);
  assert.equal(st.songs[k].bpm, 66); assert.ok(!st.changed().includes(bid));
  c.stop();
});
console.log(`app: ${n} tests passed`);
await test("the emulator's port (any name) is tried; a USB port with a stranger's name is not", async () => {
  const { candidates } = await import("../js/midi/port.js");
  assert.deepEqual(candidates([{ id: 1, name: "IAC Bus" }, { id: 2, name: "FM-1" }, { id: 3, name: "USB-MIDI" }]).map((p) => p.id), [2, 3]);
  const be = demoBackend({ latency: 0 }); be.kind = "emu"; const list = be.list; be.list = async () => (await list()).map((p) => ({ ...p, name: "Emulator 0.5" }));
  const c = new Connection(be, fast); c.start(); await until(() => c.ready); c.stop();
});
console.log(`app: ${n} tests passed (total)`);
await test("STATS status: playing / SHOW known; a firmware without STATS: unknown", async () => {
  const be = demoBackend({ latency: 0 }), c = new Connection(be, fast);
  c.start(); await until(() => c.ready);
  assert.deepEqual(c.dev, { playing: false, show: false }); assert.ok(c.quiet);
  be.device.playing = true; await until(() => c.dev && c.dev.playing, 2000, "playing seen");
  assert.ok(!c.quiet);
  be.device.playing = false; be.device.show = true; await until(() => c.dev && c.dev.show && !c.dev.playing, 2000, "show seen");
  c.stop();
  const old = demoBackend({ latency: 0, noStats: true }), c2 = new Connection(old, fast);
  c2.start(); await until(() => c2.ready); assert.equal(c2.dev, null); assert.ok(!c2.quiet); c2.stop();
});
await test("the backup stops when the music starts", async () => {
  const be = demoBackend({ latency: 2 }), c = new Connection(be, fast), h = new History(memoryKv());
  c.start(); await until(() => c.ready);
  setTimeout(() => { be.device.playing = true; }, 30);
  await assert.rejects(h.take(c.rq, c.info, c.name, () => {}, async () => !(await c.stillQuiet())), (e) => e.key === "stopped");
  c.stop();
});

const { parseState, encodeState, LiveState } = await import("../js/state.js");
await test("STATE layout: encode / parse round trip", async () => {
  const s = { playing: true, show: true, latch: true, setPos: 2, setN: 8, song: 5, part: 1, next: 2, barsLeft: 6, bar: 300, six: 9, bpm: 92, track: 3, filter: 64, space: 10, dust: 0, punchFx: 2, level: 0, page: null, cue: 7 };
  const p = parseState(encodeState(s));
  for (const k of Object.keys(s)) assert.deepEqual(p[k], s[k], k);
  assert.equal(parseState([2, ...encodeState(s).slice(1)]), null, "another version: not read");
});
await test("live state: WATCH, pushes while playing, part changes, stop", async () => {
  const be = demoBackend({ latency: 0 }), c = new Connection(be, fast), ls = new LiveState(c);
  let n = 0; ls.on(() => n++);
  c.start(); await until(() => ls.supported === true, 2000, "watch");
  assert.equal(ls.s.playing, false);
  be.sim.play();
  await until(() => ls.s.playing && ls.s.six > 2, 3000, "pushes");
  be.sim.stop(); await until(() => !ls.s.playing, 2000, "stopped");
  assert.ok(n > 3);
  be.unplug(); assert.equal(ls.s, null, "nothing shown that the FM-1 did not confirm");
  c.stop();
});
await test("live state: a firmware without STATE -> unsupported, nothing else changes", async () => {
  const be = demoBackend({ latency: 0, noState: true }), c = new Connection(be, fast), ls = new LiveState(c);
  c.start(); await until(() => ls.supported === false, 3000, "unsupported"); assert.ok(c.ready); c.stop();
});

const NT = await import("../js/notes.js");
await test("lyrics follow the song, never the slot", async () => {
  const song = (name) => ({ used: true, name });
  let songs = [song("LUZ"), song("MAR"), song("RUTA")];
  const notes = NT.upgrade({ 0: "letra luz", 1: "letra mar" }, songs);
  assert.equal(NT.noteFor(notes, songs, 0).text, "letra luz");
  // the FM-1 moved LUZ to slot 2 and put a new song in slot 0
  songs = [song("NUEVA"), song("MAR"), song("LUZ")];
  const r = NT.noteFor(notes, songs, 2);
  assert.equal(r.state, "moved"); assert.equal(r.text, "letra luz");
  assert.equal(NT.noteFor(notes, songs, 0).text, "", "the new song in slot 0 never shows LUZ's lyrics");
  // renamed on the FM-1: not shown, said
  songs[1] = song("MAR 2");
  assert.equal(NT.noteFor(notes, songs, 1).state, "orphan");
  NT.adopt(notes, songs, 1); assert.equal(NT.noteFor(notes, songs, 1).text, "letra mar");
  // two songs with a name whose note is elsewhere: ambiguous, not shown
  const n2 = { 5: { name: "ECO", text: "x" } }, s2 = [song("ECO"), song("ECO")];
  assert.equal(NT.noteFor(n2, s2, 0).state, "ambiguous");
});
console.log(`app: ${n} tests passed (total)`);
