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
import { Names } from "../js/names.js";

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
await test("2.0: a v5 song's places are named: USER from the backup's banks, factory by NAMES (once per engine, only quiet)", async () => {
  const nm = new Names(), asked = [];
  const sg = { used: true, v5: { pl: [{ on: true, user: 0, e: 2, p: 1 }, { on: true, user: 3, e: 0, p: 0 }, { on: false }, { on: true, user: 0, e: 5, p: 0 }, { on: true, user: 0, e: 1, p: 4 }] } };
  const info = { engines: ["ANALOG", "FM6", "PHASE", "OLD", "X", "-"] };
  const z = (s) => [...s].map((c) => c.charCodeAt(0)).concat(0);
  const rq = async ([cmd, a]) => { asked.push(a[0]); assert.equal(cmd, 10); if (a[0] === 1) throw new Error("no answer"); return Uint8Array.from([a[0], 2, ...z("SOFT PAD"), ...z("GLASS PAD")]); };
  nm.users = [null, null, { name: "MY BASS     " }];
  assert.equal(await nm.fetch(rq, info, [sg]), true);
  assert.deepEqual(asked.sort(), [1, 2], "engines 1 and 2 only (5 is retired, place 1 is USER)");
  assert.equal(nm.place(sg, 0), "GLASS PAD"); assert.equal(nm.place(sg, 1), "MY BASS"); assert.equal(nm.place(sg, 2), "");
  assert.equal(nm.place(sg, 3), "", "a retired engine: only the number"); assert.equal(nm.place(sg, 4), "FM6 #5", "no NAMES answer: engine and number");
  await nm.fetch(rq, info, [sg]); assert.equal(asked.length, 2, "asked once");
  nm.forget(); assert.equal(await nm.fetch(rq, info, [sg], async () => false), false, "not while it plays");
});
await test("help: 2.0 drum pages and STAGE LAYER (STATE sub 3's names) find the 2.0 annex's GRID / KIT / DRUM / STAGE", async () => {
  const { locate } = await import("../js/help.js");
  const en = ["STAGE", "GROOVE", "GRID", "KIT", "DRUM", "LAYER"].map((title, i) => ({ n: i + 1, title, grp: "Level 1" }));
  assert.equal(locate(en, { screen: "DRUMS GRID" }).n, 3); assert.equal(locate(en, { screen: "DRUMS KIT" }).n, 4);
  assert.equal(locate(en, { screen: "DRUMS SOUND" }).n, 5); assert.equal(locate(en, { screen: "STAGE LAYER" }).n, 1);
  assert.equal(locate(en, { screen: "LAYER" }).n, 6);
  const old = [{ n: 9, title: "DRUMS GRID", grp: "Level 2" }];   // (a 1.x annex keeps its own name)
  assert.equal(locate(old, { screen: "DRUMS GRID" }).n, 9);
});
await test("help (2.1): the unit's PRESETS / BANKS / BANK LIST / PLACES / BANK find the 2.1 annex, or the 2.0 one's BROWSE / SONGS / SETLIST / SOUNDS / SONG", async () => {
  const { locate } = await import("../js/help.js");
  const mk = (ts) => ts.map((title, i) => ({ n: i + 1, title, grp: "Level 1" }));
  const old = mk(["STAGE", "SHOW SETLIST", "SETLIST", "SONGS", "SONG", "SOUNDS", "BROWSE"]);
  const nw = mk(["STAGE", "SHOW BANK LIST", "BANK LIST", "BANKS", "BANK", "PLACES", "PRESETS"]);
  for (const [scr, i] of [["SHOW BANK LIST", 2], ["BANK LIST", 3], ["BANKS", 4], ["BANK", 5], ["PLACES", 6], ["PRESETS", 7]]) {
    assert.equal(locate(old, { screen: scr }).n, i, scr + " on the 2.0 annex"); assert.equal(locate(nw, { screen: scr }).n, i, scr + " on the 2.1 annex");
  }
  assert.equal(locate(mk(["SONG", "DRUMS"]), { screen: "PART DRUMS" }).n, 2, "2.1-dev's PART DRUMS: the DRUMS page");
  assert.equal(locate(mk(["SONG", "BANK (2/6)"]), { screen: "BANK" }).n, 2, "the unit's own name, with a suffix, wins over the alias");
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
await test("2.0 STATE (28 bytes): the chosen sound, the list, the drums' mute, the ones still sounding, the layer", async () => {
  const s = { playing: true, song: 3, bpm: 120, sound: 9, nSounds: 12, drumsMuted: true, ringing: [0, 6, 7, 13, 15], layer: 10 };
  const b = encodeState(s); assert.equal(b.length, 28); assert.ok(b.every((x) => x >= 0 && x <= 127), "7-bit");
  const p = parseState(b);
  for (const k of ["sound", "nSounds", "drumsMuted", "ringing", "layer"]) assert.deepEqual(p[k], s[k], k);
  assert.deepEqual(b.slice(24, 27), [0b1000001, 0b1000001, 0b10], "bit p of 24..26 (contract 5)");
  const none = parseState(encodeState({ ...s, sound: null, layer: null, ringing: [] }));
  assert.equal(none.sound, null); assert.equal(none.layer, null); assert.deepEqual(none.ringing, []);
  const old = parseState(encodeState({ song: 3 })); assert.equal(old.sound, undefined, "a 1.x firmware (21 bytes): no sounds view");
  // the demo as a 2.0 unit
  const be = demoBackend({ latency: 0, v2: true }), c = new Connection(be, fast), ls = new LiveState(c);
  c.start(); await until(() => ls.supported === true, 2000, "watch");
  assert.equal(ls.s.sound, 0); assert.equal(ls.s.nSounds, 9); assert.equal(ls.s.drumsMuted, false);
  be.sim.soundStep(1); be.sim.drums(); await until(() => ls.s.sound === 1 && ls.s.drumsMuted, 2000, "pushed");
  c.stop();
});
await test("2.0 PERFORM: SOUND -/+ and STOP from the pedal map; STOP absent before 2.0", async () => {
  const FMT = await import("#core/format.js"), PF = await import("../js/perform.js");
  const so = FMT.decodeSetobj(null); so.ped[6] = 26; so.ped[7] = 27; so.ped[9] = 29;
  let m = PF.mapFrom(so);
  assert.deepEqual([m.sndm.code, m.sndp.code, m.mute.code], [26, 27, 29]);
  assert.equal(m.stop.code, so.ped[13] ?? null, "STOP: the editor core's code (factory CC 86 in 2.0)");
  so.ped[13] = 0x80; m = PF.mapFrom(so); assert.ok(!PF.usable(m.stop), "STOP OFF: the button stays off");
  so.ped[13] = 33; m = PF.mapFrom(so); assert.equal(m.stop.code, 33);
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
await test("1.4.1 songs (2 banks of 14): the working copy merges by the unit's own banks", async () => {
  const be = demoBackend({ latency: 0, mock: { s3: 4, u2: true } }), kv = memoryKv();
  let c = new Connection(be, fast), st = new Store();
  c.start(); await until(() => c.ready);
  await readMerged(c.rq, st);
  assert.equal(st.lay.v, 4); assert.deepEqual(st.songIds, [LNP.OBJ_SONG0, LNP.OBJ_SONG0 + 1]);
  const used = st.songs.filter((s) => s.used).map((s) => s.slot);
  const mine = used[0], theirs = used.find((k) => st.songAt(k).id !== st.songAt(mine).id);
  assert.ok(theirs !== undefined, "songs in both banks");
  st.songs[mine].bpm = 141; await saveWork(kv, st); c.stop();
  const bid = st.songAt(theirs).id, fmw = new Store(); fmw.lay = st.lay; fmw.setObjects(be.device.objs, st.lay); fmw.songs[theirs].bpm = 77;
  be.device.objs.set(bid, fmw.objectBytes(bid));
  st = new Store(); assert.ok(await loadWork(kv, st)); assert.equal(st.lay.v, 4); assert.equal(st.songs[mine].bpm, 141);
  c = new Connection(be, fast); c.start(); await until(() => c.ready);
  const r = await readMerged(c.rq, st);
  assert.deepEqual(r.conflicts, []); assert.deepEqual(r.took, [bid]);
  await c.write((rq) => st.send(rq));
  const check = new Store(); await check.read(c.rq);
  assert.equal(check.songs[mine].bpm, 141); assert.equal(check.songs[theirs].bpm, 77);
  assert.equal(be.sim.song(theirs).bpm, 77, "the demo's STAGE finds the song in its bank of 14");
  c.stop();
});
await test("a working copy saved before the update to 1.4.1 is converted, not lost", async () => {
  const old = demoBackend({ latency: 0 }), kv = memoryKv();
  let c = new Connection(old, fast), st = new Store();
  c.start(); await until(() => c.ready);
  await readMerged(c.rq, st);
  const k = st.songs.find((s) => s.used).slot, name = st.songs[k].name;
  st.songs[k].bpm = 133; await saveWork(kv, st); c.stop();
  const be = demoBackend({ latency: 0, mock: { s3: 4, u2: true } });
  st = new Store(); await loadWork(kv, st); assert.equal(st.lay.v, 2);
  c = new Connection(be, fast); c.start(); await until(() => c.ready);
  await readMerged(c.rq, st);
  assert.equal(st.lay.v, 4, "the unit's layout");
  const s = st.songs.find((x) => x.used && x.name === name);
  assert.ok(s, "the song is still there"); assert.equal(s.bpm, 133, "the change survived");
  c.stop();
});
await test("2.0 (lnp 2, songs v5): connects, merges by bank, a 1.4 working copy survives the update", async () => {
  const be = demoBackend({ latency: 0, mock: { s3: 5, u2: true } }), kv = memoryKv();
  let c = new Connection(be, fast), st = new Store();
  c.start(); await until(() => c.ready || c.err, 3000, "ready"); assert.ok(c.ready, "lnp_proto 2 accepted: " + c.err);
  await readMerged(c.rq, st);
  assert.equal(st.lay.v, 5);
  const used = st.songs.filter((x) => x.used).map((x) => x.slot), mine = used[0], theirs = used.find((k) => st.songAt(k).id !== st.songAt(mine).id);
  st.songs[mine].bpm = 141; await saveWork(kv, st); c.stop();
  const bid = st.songAt(theirs).id, fmw = new Store(); fmw.lay = st.lay; fmw.setObjects(be.device.objs, st.lay); fmw.songs[theirs].bpm = 77;
  be.device.objs.set(bid, fmw.objectBytes(bid));
  st = new Store(); await loadWork(kv, st); assert.equal(st.lay.v, 5);
  c = new Connection(be, fast); c.start(); await until(() => c.ready);
  const r = await readMerged(c.rq, st);
  assert.deepEqual(r.conflicts, []); assert.deepEqual(r.took, [bid]);
  await c.write((rq) => st.send(rq));
  const check = new Store(); await check.read(c.rq);
  assert.equal(check.songs[mine].bpm, 141); assert.equal(check.songs[theirs].bpm, 77);
  c.stop();
  // a copy saved on 1.4.x (v4), the unit updated to 2.0 (v5): converted, the change kept
  const o = demoBackend({ latency: 0, mock: { s3: 4, u2: true } }), kv2 = memoryKv();
  c = new Connection(o, fast); st = new Store(); c.start(); await until(() => c.ready);
  await readMerged(c.rq, st); const k = st.songs.find((x) => x.used).slot, name = st.songs[k].name;
  st.songs[k].bpm = 133; await saveWork(kv2, st); c.stop();
  const n5 = demoBackend({ latency: 0, mock: { s3: 5, u2: true } });
  st = new Store(); await loadWork(kv2, st); assert.equal(st.lay.v, 4);
  c = new Connection(n5, fast); c.start(); await until(() => c.ready);
  await readMerged(c.rq, st); assert.equal(st.lay.v, 5);
  const s5 = st.songs.find((x) => x.used && x.name === name); assert.ok(s5); assert.equal(s5.bpm, 133);
  c.stop();
});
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
await test("2.0: a v5 song's places are named: USER from the backup's banks, factory by NAMES (once per engine, only quiet)", async () => {
  const nm = new Names(), asked = [];
  const sg = { used: true, v5: { pl: [{ on: true, user: 0, e: 2, p: 1 }, { on: true, user: 3, e: 0, p: 0 }, { on: false }, { on: true, user: 0, e: 5, p: 0 }, { on: true, user: 0, e: 1, p: 4 }] } };
  const info = { engines: ["ANALOG", "FM6", "PHASE", "OLD", "X", "-"] };
  const z = (s) => [...s].map((c) => c.charCodeAt(0)).concat(0);
  const rq = async ([cmd, a]) => { asked.push(a[0]); assert.equal(cmd, 10); if (a[0] === 1) throw new Error("no answer"); return Uint8Array.from([a[0], 2, ...z("SOFT PAD"), ...z("GLASS PAD")]); };
  nm.users = [null, null, { name: "MY BASS     " }];
  assert.equal(await nm.fetch(rq, info, [sg]), true);
  assert.deepEqual(asked.sort(), [1, 2], "engines 1 and 2 only (5 is retired, place 1 is USER)");
  assert.equal(nm.place(sg, 0), "GLASS PAD"); assert.equal(nm.place(sg, 1), "MY BASS"); assert.equal(nm.place(sg, 2), "");
  assert.equal(nm.place(sg, 3), "", "a retired engine: only the number"); assert.equal(nm.place(sg, 4), "FM6 #5", "no NAMES answer: engine and number");
  await nm.fetch(rq, info, [sg]); assert.equal(asked.length, 2, "asked once");
  nm.forget(); assert.equal(await nm.fetch(rq, info, [sg], async () => false), false, "not while it plays");
});
await test("help: 2.0 drum pages and STAGE LAYER (STATE sub 3's names) find the 2.0 annex's GRID / KIT / DRUM / STAGE", async () => {
  const { locate } = await import("../js/help.js");
  const en = ["STAGE", "GROOVE", "GRID", "KIT", "DRUM", "LAYER"].map((title, i) => ({ n: i + 1, title, grp: "Level 1" }));
  assert.equal(locate(en, { screen: "DRUMS GRID" }).n, 3); assert.equal(locate(en, { screen: "DRUMS KIT" }).n, 4);
  assert.equal(locate(en, { screen: "DRUMS SOUND" }).n, 5); assert.equal(locate(en, { screen: "STAGE LAYER" }).n, 1);
  assert.equal(locate(en, { screen: "LAYER" }).n, 6);
  const old = [{ n: 9, title: "DRUMS GRID", grp: "Level 2" }];   // (a 1.x annex keeps its own name)
  assert.equal(locate(old, { screen: "DRUMS GRID" }).n, 9);
});
console.log(`app: ${n} tests passed (total)`);

const PF = await import("../js/perform.js");
const FMT = await import("#core/format.js");
await test("PERFORM: the FM-1's own maps (factory, changed channels, OFF, NOTE codes)", async () => {
  const raw = new Uint8Array(LNP.SETOBJ.sizeRmt);
  let M = PF.mapFrom(FMT.decodeSetobj(raw));                       // a map of before / blank: the factory one
  assert.deepEqual([M.filter.code, M.space.code, M.dust.code], [3, 9, 14]);
  assert.deepEqual([M.ctrl, M.pedal], [1, 1]);
  assert.deepEqual(PF.msg(M.filter, 100), [0xB0, 3, 100]);
  assert.deepEqual(PF.msg(M.punch, 127), [0xB0, 30, 127]);         // PUNCH = CC 20 + 10
  assert.deepEqual(PF.msg(M.drop, 0), [0xB0, 85, 0]);
  // a map of 0.5: PLAY 5, CONTROL 7, PEDAL SAME (= CONTROL), FILTER on its own channel 12, SPACE OFF, DUST a NOTE
  const R = LNP.SETOBJ.rmt, r = (i, v) => { raw[R + i] = v; };
  r(0, 0x7E); r(1, 8); r(2, 0); r(53, 6); r(55, 2);
  for (let i = 0; i < 25; i++) { r(3 + i, 0x80); r(28 + i, 0); }
  r(3 + 21, 74); r(28 + 21, 12); r(3 + 22, 0x80); r(3 + 23, 128 + 60);
  M = PF.mapFrom(FMT.decodeSetobj(raw));
  assert.deepEqual([M.ctrl, M.pedal], [7, 7]);
  assert.deepEqual(PF.msg(M.filter, 5), [0xBB, 74, 5]);
  assert.equal(PF.usable(M.space), false, "OFF: the button is not offered");
  assert.deepEqual(PF.msg(M.dust, 90), [0x96, 60, 127]); assert.deepEqual(PF.msg(M.dust, 0), [0x86, 60, 0]);
  r(1, 0); M = PF.mapFrom(FMT.decodeSetobj(raw));                  // CONTROL OFF: no remote, PEDAL SAME = none
  assert.equal(PF.usable(M.dust), false); assert.equal(PF.usable(M.punch), false);
  assert.equal(PF.usable(M.filter), true, "a control with its own channel still listens");
});
await test("PERFORM: two pedal codes never reach the FM-1 together (burst filter); releases are never held back", async () => {
  let t = 0; const sent = [], timers = [];
  const p = new PF.Pacer((b) => sent.push([t, b[1], b[2]]), { gap: 120, now: () => t, later: (f, ms) => timers.push([t + ms, f]) });
  const run = (to) => { for (;;) { timers.sort((a, b) => a[0] - b[0]); if (!timers.length || timers[0][0] > to) break; const [at, f] = timers.shift(); t = at; f(); } t = to; };
  p.push(30, [0xB0, 30, 127], true); p.push(30, [0xB0, 30, 0], false);   // PUNCH tap: same code, at once
  p.push(85, [0xB0, 85, 127], true);                                      // DROP right after: waits
  assert.deepEqual(sent.map((s) => s[1] + ":" + s[2]), ["30:127", "30:0"]);
  run(200);
  assert.deepEqual(sent[2], [120, 85, 127]);
  t = 150; p.push(28, [0xB0, 28, 127], true); p.push(85, [0xB0, 85, 0], false);   // LATCH waits, DROP's release behind it
  assert.equal(sent.length, 3);
  p.cut();                                                                 // the app goes away: presses dropped, releases sent
  assert.deepEqual(sent.slice(3).map((s) => s[1] + ":" + s[2]), ["85:0"]);
});
await test("2.0: a v5 song's places are named: USER from the backup's banks, factory by NAMES (once per engine, only quiet)", async () => {
  const nm = new Names(), asked = [];
  const sg = { used: true, v5: { pl: [{ on: true, user: 0, e: 2, p: 1 }, { on: true, user: 3, e: 0, p: 0 }, { on: false }, { on: true, user: 0, e: 5, p: 0 }, { on: true, user: 0, e: 1, p: 4 }] } };
  const info = { engines: ["ANALOG", "FM6", "PHASE", "OLD", "X", "-"] };
  const z = (s) => [...s].map((c) => c.charCodeAt(0)).concat(0);
  const rq = async ([cmd, a]) => { asked.push(a[0]); assert.equal(cmd, 10); if (a[0] === 1) throw new Error("no answer"); return Uint8Array.from([a[0], 2, ...z("SOFT PAD"), ...z("GLASS PAD")]); };
  nm.users = [null, null, { name: "MY BASS     " }];
  assert.equal(await nm.fetch(rq, info, [sg]), true);
  assert.deepEqual(asked.sort(), [1, 2], "engines 1 and 2 only (5 is retired, place 1 is USER)");
  assert.equal(nm.place(sg, 0), "GLASS PAD"); assert.equal(nm.place(sg, 1), "MY BASS"); assert.equal(nm.place(sg, 2), "");
  assert.equal(nm.place(sg, 3), "", "a retired engine: only the number"); assert.equal(nm.place(sg, 4), "FM6 #5", "no NAMES answer: engine and number");
  await nm.fetch(rq, info, [sg]); assert.equal(asked.length, 2, "asked once");
  nm.forget(); assert.equal(await nm.fetch(rq, info, [sg], async () => false), false, "not while it plays");
});
await test("help: 2.0 drum pages and STAGE LAYER (STATE sub 3's names) find the 2.0 annex's GRID / KIT / DRUM / STAGE", async () => {
  const { locate } = await import("../js/help.js");
  const en = ["STAGE", "GROOVE", "GRID", "KIT", "DRUM", "LAYER"].map((title, i) => ({ n: i + 1, title, grp: "Level 1" }));
  assert.equal(locate(en, { screen: "DRUMS GRID" }).n, 3); assert.equal(locate(en, { screen: "DRUMS KIT" }).n, 4);
  assert.equal(locate(en, { screen: "DRUMS SOUND" }).n, 5); assert.equal(locate(en, { screen: "STAGE LAYER" }).n, 1);
  assert.equal(locate(en, { screen: "LAYER" }).n, 6);
  const old = [{ n: 9, title: "DRUMS GRID", grp: "Level 2" }];   // (a 1.x annex keeps its own name)
  assert.equal(locate(old, { screen: "DRUMS GRID" }).n, 9);
});
console.log(`app: ${n} tests passed (total)`);

const UMP = await import("../js/midi/ump.js");
await test("iOS: MIDI bytes <-> UMP words (SysEx of any length, notes, CC, program change, clock)", async () => {
  const msgs = [[0xB0, 3, 100], [0x90, 60, 127], [0xC5, 7], [0xF8], [0xF2, 1, 2], [0xF0, 0xF7], [0xF0, 1, 2, 3, 4, 5, 6, 0xF7], [0xF0, 1, 2, 3, 4, 5, 6, 7, 0xF7]];
  const big = [0xF0, 0x7D, 0x46, 0x4C]; for (let i = 0; i < 3900; i++) big.push(i & 0x7F); big.push(0xF7); msgs.push(big);
  assert.deepEqual(UMP.toUmp([0xB0, 3, 100]), [0x20B00364]);
  assert.deepEqual(UMP.toUmp([0xF0, 1, 2, 3, 0xF7]), [0x30030102, 0x03000000]);
  const got = [];
  const r2 = new UMP.UmpReader((b) => got.push(Array.from(b)));
  for (const m of msgs) r2.feed(UMP.toUmp(m));
  assert.deepEqual(got, msgs);
});
const { nativeBackend } = await import("../js/midi/native.js");
await test("iOS module (fake CoreMIDI): the app talks UMP to it, gets whole SysEx back, sees the cable go", async () => {
  const ls = {}, sent = [];
  const P = {
    list: async () => ({ ump: true, ports: [{ id: "77", name: "FM-1" }] }),
    open: async () => ({}), close: async () => ({}),
    send: async (o) => { sent.push(o); return {}; },
    addListener: (ev, f) => { ls[ev] = f; },
  };
  const be = nativeBackend({ Plugins: { LnpMidi: P } });
  assert.ok(be.available());
  const port = await be.open("77"); const rx = []; let closed = 0;
  port.onmessage = (b) => rx.push(Array.from(b)); port.onclose = () => closed++;
  port.send(Uint8Array.from([0xF0, 0x7D, 0x46, 0x4C, 25, 0xF7]));
  assert.deepEqual(sent[0].words, UMP.toUmp([0xF0, 0x7D, 0x46, 0x4C, 25, 0xF7]));
  const reply = [0xF0, 0x7D, 0x46, 0x4C, 25, 1, 2, 3, 4, 5, 6, 7, 0xF7], w = UMP.toUmp(reply);
  ls.message({ id: "77", words: w.slice(0, 2) }); ls.message({ id: "77", words: w.slice(2) });   // (two CoreMIDI packets)
  assert.deepEqual(rx, [reply]);
  ls.state({ id: "77", state: "disconnected" }); assert.equal(closed, 1);
});
await test("2.0: a v5 song's places are named: USER from the backup's banks, factory by NAMES (once per engine, only quiet)", async () => {
  const nm = new Names(), asked = [];
  const sg = { used: true, v5: { pl: [{ on: true, user: 0, e: 2, p: 1 }, { on: true, user: 3, e: 0, p: 0 }, { on: false }, { on: true, user: 0, e: 5, p: 0 }, { on: true, user: 0, e: 1, p: 4 }] } };
  const info = { engines: ["ANALOG", "FM6", "PHASE", "OLD", "X", "-"] };
  const z = (s) => [...s].map((c) => c.charCodeAt(0)).concat(0);
  const rq = async ([cmd, a]) => { asked.push(a[0]); assert.equal(cmd, 10); if (a[0] === 1) throw new Error("no answer"); return Uint8Array.from([a[0], 2, ...z("SOFT PAD"), ...z("GLASS PAD")]); };
  nm.users = [null, null, { name: "MY BASS     " }];
  assert.equal(await nm.fetch(rq, info, [sg]), true);
  assert.deepEqual(asked.sort(), [1, 2], "engines 1 and 2 only (5 is retired, place 1 is USER)");
  assert.equal(nm.place(sg, 0), "GLASS PAD"); assert.equal(nm.place(sg, 1), "MY BASS"); assert.equal(nm.place(sg, 2), "");
  assert.equal(nm.place(sg, 3), "", "a retired engine: only the number"); assert.equal(nm.place(sg, 4), "FM6 #5", "no NAMES answer: engine and number");
  await nm.fetch(rq, info, [sg]); assert.equal(asked.length, 2, "asked once");
  nm.forget(); assert.equal(await nm.fetch(rq, info, [sg], async () => false), false, "not while it plays");
});
await test("help: 2.0 drum pages and STAGE LAYER (STATE sub 3's names) find the 2.0 annex's GRID / KIT / DRUM / STAGE", async () => {
  const { locate } = await import("../js/help.js");
  const en = ["STAGE", "GROOVE", "GRID", "KIT", "DRUM", "LAYER"].map((title, i) => ({ n: i + 1, title, grp: "Level 1" }));
  assert.equal(locate(en, { screen: "DRUMS GRID" }).n, 3); assert.equal(locate(en, { screen: "DRUMS KIT" }).n, 4);
  assert.equal(locate(en, { screen: "DRUMS SOUND" }).n, 5); assert.equal(locate(en, { screen: "STAGE LAYER" }).n, 1);
  assert.equal(locate(en, { screen: "LAYER" }).n, 6);
  const old = [{ n: 9, title: "DRUMS GRID", grp: "Level 2" }];   // (a 1.x annex keeps its own name)
  assert.equal(locate(old, { screen: "DRUMS GRID" }).n, 9);
});
console.log(`app: ${n} tests passed (total)`);
await test("setlist object V5 (3,844 B, SMK-37 faders): PERFORM reads the same maps", async () => {
  const raw = new Uint8Array(LNP.SETOBJ.sizeFad);
  const so = FMT.decodeSetobj(raw), M = PF.mapFrom(so);
  assert.deepEqual([M.filter.code, M.punch.code, M.ctrl], [3, 30, 1]);
  raw[LNP.SETOBJ.ext + 5] = 77; raw[LNP.SETOBJ.ext + 6] = 88; raw[3839] = 99;          // (pads' pressure, faders)
  const back = FMT.encodeSetobj(FMT.decodeSetobj(raw));
  assert.equal(back.length, 3840); assert.deepEqual([back[LNP.SETOBJ.ext + 5], back[LNP.SETOBJ.ext + 6], back[3839]], [77, 88, 99]);
});
await test("2.0: a v5 song's places are named: USER from the backup's banks, factory by NAMES (once per engine, only quiet)", async () => {
  const nm = new Names(), asked = [];
  const sg = { used: true, v5: { pl: [{ on: true, user: 0, e: 2, p: 1 }, { on: true, user: 3, e: 0, p: 0 }, { on: false }, { on: true, user: 0, e: 5, p: 0 }, { on: true, user: 0, e: 1, p: 4 }] } };
  const info = { engines: ["ANALOG", "FM6", "PHASE", "OLD", "X", "-"] };
  const z = (s) => [...s].map((c) => c.charCodeAt(0)).concat(0);
  const rq = async ([cmd, a]) => { asked.push(a[0]); assert.equal(cmd, 10); if (a[0] === 1) throw new Error("no answer"); return Uint8Array.from([a[0], 2, ...z("SOFT PAD"), ...z("GLASS PAD")]); };
  nm.users = [null, null, { name: "MY BASS     " }];
  assert.equal(await nm.fetch(rq, info, [sg]), true);
  assert.deepEqual(asked.sort(), [1, 2], "engines 1 and 2 only (5 is retired, place 1 is USER)");
  assert.equal(nm.place(sg, 0), "GLASS PAD"); assert.equal(nm.place(sg, 1), "MY BASS"); assert.equal(nm.place(sg, 2), "");
  assert.equal(nm.place(sg, 3), "", "a retired engine: only the number"); assert.equal(nm.place(sg, 4), "FM6 #5", "no NAMES answer: engine and number");
  await nm.fetch(rq, info, [sg]); assert.equal(asked.length, 2, "asked once");
  nm.forget(); assert.equal(await nm.fetch(rq, info, [sg], async () => false), false, "not while it plays");
});
await test("help: 2.0 drum pages and STAGE LAYER (STATE sub 3's names) find the 2.0 annex's GRID / KIT / DRUM / STAGE", async () => {
  const { locate } = await import("../js/help.js");
  const en = ["STAGE", "GROOVE", "GRID", "KIT", "DRUM", "LAYER"].map((title, i) => ({ n: i + 1, title, grp: "Level 1" }));
  assert.equal(locate(en, { screen: "DRUMS GRID" }).n, 3); assert.equal(locate(en, { screen: "DRUMS KIT" }).n, 4);
  assert.equal(locate(en, { screen: "DRUMS SOUND" }).n, 5); assert.equal(locate(en, { screen: "STAGE LAYER" }).n, 1);
  assert.equal(locate(en, { screen: "LAYER" }).n, 6);
  const old = [{ n: 9, title: "DRUMS GRID", grp: "Level 2" }];   // (a 1.x annex keeps its own name)
  assert.equal(locate(old, { screen: "DRUMS GRID" }).n, 9);
});
console.log(`app: ${n} tests passed (total)`);

const RC = await import("../js/rec.js"), PT = await import("../js/pitch.js");
await test("REHEARSAL: a take is written every second, markers kept, survives a stop, shared under a clear name", async () => {
  let t = 0; const recs = [];
  class FakeMR {
    constructor(stream, o) { this.mimeType = o.mimeType; recs.push(this); }
    static isTypeSupported(m) { return m === "audio/mp4"; }
    start() { this.state = "recording"; }
    tick(s) { this.ondataavailable({ data: new Blob([s]) }); }
    stop() { this.tick("end"); this.state = "inactive"; setTimeout(() => this.onstop(), 0); }
  }
  const kv = memoryKv(), takes = new RC.Takes(kv);
  const r = new RC.Recorder({ takes, stream: {}, MR: FakeMR, now: () => t });
  assert.equal(r.mime, "audio/mp4");
  const at = new Date(2026, 11, 6, 19, 55).getTime();
  await r.start("LUZ", at);
  const mr = recs[0];
  t = 1000; mr.tick("a"); r.mark("LUZ · INTRO", true);
  t = 2000; mr.tick("b"); r.mark("LUZ · INTRO", true); r.mark("LUZ · CORO", true); r.mark("guitar out", false);
  // (closed here, before stop: what was written plays, the take is listed)
  await r.chain;
  let l = await takes.list();
  assert.equal(l.length, 1); assert.equal(l[0].done, false); assert.equal(await (await takes.blob(l[0].id)).text(), "ab");
  t = 3500; const tk = await r.stop();
  assert.equal(tk.dur, 3500); assert.equal(tk.done, true);
  assert.deepEqual(tk.marks.map((m) => [m.t, m.label]), [[1000, "LUZ · INTRO"], [2000, "LUZ · CORO"], [2000, "guitar out"]]);
  assert.equal(await (await takes.blob(tk.id)).text(), "abend");
  assert.equal(RC.Takes.fileName(tk), "LIVEnPERF 2026-12-06 19-55 LUZ.m4a");
  await takes.fav(tk.id, true); assert.equal((await takes.get(tk.id)).fav, true);
  await takes.del(tk.id); assert.equal((await takes.list()).length, 0); assert.equal((await kv.keys("takec/")).length, 0);
});
await test("tuner: guitar strings found within 2 cents; silence and noise give nothing", async () => {
  const sr = 48000, N = 4096;
  for (const [f, name] of [[82.41, "E"], [110, "A"], [146.83, "D"], [196, "G"], [246.94, "B"], [329.63, "E"]]) {
    const x = new Float32Array(N);
    for (let i = 0; i < N; i++) { const p = (f * i / sr) % 1; x[i] = 0.3 * (2 * p - 1) + 0.1 * Math.sin(2 * Math.PI * 2 * f * i / sr); }
    const r = PT.detect(x, sr), n = PT.noteOf(r.freq);
    assert.equal(n.name, name); assert.ok(Math.abs(1200 * Math.log2(r.freq / f)) < 2, f + " Hz");
  }
  assert.equal(PT.detect(new Float32Array(N), sr), null);
  let s = 1; const noise = Float32Array.from({ length: N }, () => ((s = (s * 16807) % 2147483647) / 2147483647 - 0.5));
  assert.equal(PT.detect(noise, sr), null);
  assert.deepEqual(PT.noteOf(442, 440), { midi: 69, name: "A", octave: 4, cents: 8 });
  assert.equal(PT.noteOf(432, 432).cents, 0);
});
await test("2.0: a v5 song's places are named: USER from the backup's banks, factory by NAMES (once per engine, only quiet)", async () => {
  const nm = new Names(), asked = [];
  const sg = { used: true, v5: { pl: [{ on: true, user: 0, e: 2, p: 1 }, { on: true, user: 3, e: 0, p: 0 }, { on: false }, { on: true, user: 0, e: 5, p: 0 }, { on: true, user: 0, e: 1, p: 4 }] } };
  const info = { engines: ["ANALOG", "FM6", "PHASE", "OLD", "X", "-"] };
  const z = (s) => [...s].map((c) => c.charCodeAt(0)).concat(0);
  const rq = async ([cmd, a]) => { asked.push(a[0]); assert.equal(cmd, 10); if (a[0] === 1) throw new Error("no answer"); return Uint8Array.from([a[0], 2, ...z("SOFT PAD"), ...z("GLASS PAD")]); };
  nm.users = [null, null, { name: "MY BASS     " }];
  assert.equal(await nm.fetch(rq, info, [sg]), true);
  assert.deepEqual(asked.sort(), [1, 2], "engines 1 and 2 only (5 is retired, place 1 is USER)");
  assert.equal(nm.place(sg, 0), "GLASS PAD"); assert.equal(nm.place(sg, 1), "MY BASS"); assert.equal(nm.place(sg, 2), "");
  assert.equal(nm.place(sg, 3), "", "a retired engine: only the number"); assert.equal(nm.place(sg, 4), "FM6 #5", "no NAMES answer: engine and number");
  await nm.fetch(rq, info, [sg]); assert.equal(asked.length, 2, "asked once");
  nm.forget(); assert.equal(await nm.fetch(rq, info, [sg], async () => false), false, "not while it plays");
});
await test("help: 2.0 drum pages and STAGE LAYER (STATE sub 3's names) find the 2.0 annex's GRID / KIT / DRUM / STAGE", async () => {
  const { locate } = await import("../js/help.js");
  const en = ["STAGE", "GROOVE", "GRID", "KIT", "DRUM", "LAYER"].map((title, i) => ({ n: i + 1, title, grp: "Level 1" }));
  assert.equal(locate(en, { screen: "DRUMS GRID" }).n, 3); assert.equal(locate(en, { screen: "DRUMS KIT" }).n, 4);
  assert.equal(locate(en, { screen: "DRUMS SOUND" }).n, 5); assert.equal(locate(en, { screen: "STAGE LAYER" }).n, 1);
  assert.equal(locate(en, { screen: "LAYER" }).n, 6);
  const old = [{ n: 9, title: "DRUMS GRID", grp: "Level 2" }];   // (a 1.x annex keeps its own name)
  assert.equal(locate(old, { screen: "DRUMS GRID" }).n, 9);
});
console.log(`app: ${n} tests passed (total)`);

const HL = await import("../js/help.js"), { annex } = await import("../tools/help-build.mjs");
const { readScreen } = await import("../js/state.js");
await test("DISCOVER: the manual's screens, found by the unit's screen title, or by STAGE / level without it", async () => {
  const { readFileSync } = await import("node:fs");
  const en = annex(readFileSync(new URL("../../../docs/manual/index.html", import.meta.url), "utf8"), "screens");
  const es = annex(readFileSync(new URL("../../../docs/manual/es/index.html", import.meta.url), "utf8"), "pantallas");
  assert.ok(en.length >= 40); assert.equal(en.length, es.length);
  assert.deepEqual(en.map((e) => e.title), es.map((e) => e.title), "the same screens in both languages");
  const at = (q) => { const r = HL.locate(en, q); return r && r.n ? HL.byN(en, r.n).title : r && r.group; };
  assert.equal(at({ screen: "LIVE TIMING" }), "LIVE TIMING");
  assert.equal(at({ screen: "REMOTE MAP" }), "REMOTE MAP");
  assert.equal(at({ screen: "ALL PRESETS" }), "ALL PRESETS"); assert.equal(at({ screen: "PUT IN BANK" }), "PUT IN BANK");
  assert.equal(at({ screen: "BANK ORDER" }), "BANK ORDER"); assert.equal(at({ screen: "SHOW BANK ORDER" }), "SHOW BANK ORDER");
  // (2.3 annex) a 2.0 or 2.1 unit's names find the same screens
  for (const [u, a] of [["BROWSE", "ALL PRESETS"], ["PUT ON", "PUT IN BANK"], ["SETLIST", "BANK ORDER"], ["SHOW SETLIST", "SHOW BANK ORDER"], ["SONGS", "BANKS"], ["SONG", "BANK"], ["SOUNDS", "BANK PRESETS"],
    ["PRESETS", "ALL PRESETS"], ["BANK LIST", "BANK ORDER"], ["SHOW BANK LIST", "SHOW BANK ORDER"], ["PLACES", "BANK PRESETS"]]) assert.equal(at({ screen: u }), a, u);
  assert.equal(at({ screen: "FILTER (FX)" }), "FILTER (FX)");
  assert.equal(at({ screen: "DRUMS GRID" }), "GRID");   // (2.0 annex: the unit still says DRUMS GRID, AP-4)
  assert.equal(at({ screen: "LAYER" }), "LAYER"); assert.equal(at({ screen: "GROOVE" }), "GROOVE");
  assert.equal(at({ stage: true, show: true }), "SHOW STAGE");
  assert.match(at({ level: 2 }), /^Level 2/);   // (2.3 annex: only levels 1-2 are numbered; a 2.x unit always names its screen)
  assert.equal(HL.locate(en, { level: 0 }), null);
  // the demo answers SCREEN; an older firmware does not
  const be = demoBackend({ latency: 0 }), c = new Connection(be, fast);
  c.start(); await until(() => c.ready);
  assert.equal(await readScreen(c), "STAGE"); be.sim.screen = "PARTS"; assert.equal(await readScreen(c), "PARTS"); c.stop();
  const be2 = demoBackend({ latency: 0, noScreen: true }), c2 = new Connection(be2, fast);
  c2.start(); await until(() => c2.ready); assert.equal(await readScreen(c2), null); c2.stop();
});
await test("2.0: a v5 song's places are named: USER from the backup's banks, factory by NAMES (once per engine, only quiet)", async () => {
  const nm = new Names(), asked = [];
  const sg = { used: true, v5: { pl: [{ on: true, user: 0, e: 2, p: 1 }, { on: true, user: 3, e: 0, p: 0 }, { on: false }, { on: true, user: 0, e: 5, p: 0 }, { on: true, user: 0, e: 1, p: 4 }] } };
  const info = { engines: ["ANALOG", "FM6", "PHASE", "OLD", "X", "-"] };
  const z = (s) => [...s].map((c) => c.charCodeAt(0)).concat(0);
  const rq = async ([cmd, a]) => { asked.push(a[0]); assert.equal(cmd, 10); if (a[0] === 1) throw new Error("no answer"); return Uint8Array.from([a[0], 2, ...z("SOFT PAD"), ...z("GLASS PAD")]); };
  nm.users = [null, null, { name: "MY BASS     " }];
  assert.equal(await nm.fetch(rq, info, [sg]), true);
  assert.deepEqual(asked.sort(), [1, 2], "engines 1 and 2 only (5 is retired, place 1 is USER)");
  assert.equal(nm.place(sg, 0), "GLASS PAD"); assert.equal(nm.place(sg, 1), "MY BASS"); assert.equal(nm.place(sg, 2), "");
  assert.equal(nm.place(sg, 3), "", "a retired engine: only the number"); assert.equal(nm.place(sg, 4), "FM6 #5", "no NAMES answer: engine and number");
  await nm.fetch(rq, info, [sg]); assert.equal(asked.length, 2, "asked once");
  nm.forget(); assert.equal(await nm.fetch(rq, info, [sg], async () => false), false, "not while it plays");
});
await test("help: 2.0 drum pages and STAGE LAYER (STATE sub 3's names) find the 2.0 annex's GRID / KIT / DRUM / STAGE", async () => {
  const { locate } = await import("../js/help.js");
  const en = ["STAGE", "GROOVE", "GRID", "KIT", "DRUM", "LAYER"].map((title, i) => ({ n: i + 1, title, grp: "Level 1" }));
  assert.equal(locate(en, { screen: "DRUMS GRID" }).n, 3); assert.equal(locate(en, { screen: "DRUMS KIT" }).n, 4);
  assert.equal(locate(en, { screen: "DRUMS SOUND" }).n, 5); assert.equal(locate(en, { screen: "STAGE LAYER" }).n, 1);
  assert.equal(locate(en, { screen: "LAYER" }).n, 6);
  const old = [{ n: 9, title: "DRUMS GRID", grp: "Level 2" }];   // (a 1.x annex keeps its own name)
  assert.equal(locate(old, { screen: "DRUMS GRID" }).n, 9);
});
console.log(`app: ${n} tests passed (total)`);
await test("1.0: the automatic backup keeps the USER banks 52.. (FM-1 52-57, SMK-37 52-61), 6/7 only empty, and restores them", async () => {
  for (const [board, last] of [[0, 57], [1, 61]]) {
    const be = demoBackend({ latency: 0, mock: { u2: true, board } }), c = new Connection(be, fast);
    const h = new History(memoryKv());
    c.start(); await until(() => c.ready);
    const r = await h.take(c.rq, c.info, c.name), ids = r.snap.objects.map((o) => o.id);
    for (let id = 52; id <= last; id++) assert.ok(ids.includes(id), "USER bank " + id + " board " + board);
    assert.ok(!ids.some((i) => i >= 2 && i <= 5), "no SLOOP projects");
    assert.ok(r.snap.objects.filter((o) => o.id === 6 || o.id === 7).every((o) => o.len === 0), "6 / 7 only as the unit's empty ones");
    const m = await h.objects(r.snap);
    const out = await c.write((rq) => restore(rq, m, ["gSongs", "gSounds"]));
    assert.equal(out.failed.length, 0); assert.ok(out.written.includes(52));
    c.stop();
  }
});
await test("2.0: a v5 song's places are named: USER from the backup's banks, factory by NAMES (once per engine, only quiet)", async () => {
  const nm = new Names(), asked = [];
  const sg = { used: true, v5: { pl: [{ on: true, user: 0, e: 2, p: 1 }, { on: true, user: 3, e: 0, p: 0 }, { on: false }, { on: true, user: 0, e: 5, p: 0 }, { on: true, user: 0, e: 1, p: 4 }] } };
  const info = { engines: ["ANALOG", "FM6", "PHASE", "OLD", "X", "-"] };
  const z = (s) => [...s].map((c) => c.charCodeAt(0)).concat(0);
  const rq = async ([cmd, a]) => { asked.push(a[0]); assert.equal(cmd, 10); if (a[0] === 1) throw new Error("no answer"); return Uint8Array.from([a[0], 2, ...z("SOFT PAD"), ...z("GLASS PAD")]); };
  nm.users = [null, null, { name: "MY BASS     " }];
  assert.equal(await nm.fetch(rq, info, [sg]), true);
  assert.deepEqual(asked.sort(), [1, 2], "engines 1 and 2 only (5 is retired, place 1 is USER)");
  assert.equal(nm.place(sg, 0), "GLASS PAD"); assert.equal(nm.place(sg, 1), "MY BASS"); assert.equal(nm.place(sg, 2), "");
  assert.equal(nm.place(sg, 3), "", "a retired engine: only the number"); assert.equal(nm.place(sg, 4), "FM6 #5", "no NAMES answer: engine and number");
  await nm.fetch(rq, info, [sg]); assert.equal(asked.length, 2, "asked once");
  nm.forget(); assert.equal(await nm.fetch(rq, info, [sg], async () => false), false, "not while it plays");
});
await test("help: 2.0 drum pages and STAGE LAYER (STATE sub 3's names) find the 2.0 annex's GRID / KIT / DRUM / STAGE", async () => {
  const { locate } = await import("../js/help.js");
  const en = ["STAGE", "GROOVE", "GRID", "KIT", "DRUM", "LAYER"].map((title, i) => ({ n: i + 1, title, grp: "Level 1" }));
  assert.equal(locate(en, { screen: "DRUMS GRID" }).n, 3); assert.equal(locate(en, { screen: "DRUMS KIT" }).n, 4);
  assert.equal(locate(en, { screen: "DRUMS SOUND" }).n, 5); assert.equal(locate(en, { screen: "STAGE LAYER" }).n, 1);
  assert.equal(locate(en, { screen: "LAYER" }).n, 6);
  const old = [{ n: 9, title: "DRUMS GRID", grp: "Level 2" }];   // (a 1.x annex keeps its own name)
  assert.equal(locate(old, { screen: "DRUMS GRID" }).n, 9);
});
console.log(`app: ${n} tests passed (total)`);
