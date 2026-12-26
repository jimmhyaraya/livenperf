// SPDX-License-Identifier: GPL-3.0-only
// The editor against the simulated FM-1 (js/mock.js): read, edit, send, read back; refusals; a file round trip.
import assert from "node:assert/strict";
import { Link, readInfo } from "../js/proto.js";
import { makeMockDevice } from "../js/mock.js";
import { Store } from "../js/store.js";
import { LNP, cleanName, encodeSong, decodeSong, encodeSetobj, decodeSetobj, emptySong as emptySongX } from "../js/format.js";

globalThis.btoa ??= (s) => Buffer.from(s, "binary").toString("base64");
globalThis.atob ??= (s) => Buffer.from(s, "base64").toString("binary");
function connect(opts) {
  const dev = makeMockDevice(opts);
  const link = new Link((d) => dev.send(d), { timeout: 200 });
  dev.onmessage = (d) => link.receive(d);
  return { dev, rq: (r, o) => link.request(r, o) };
}
let n = 0;
const t = async (name, f) => { await f(); n++; console.log("ok -", name); };

await t("codec round trip is byte-exact on the demo", async () => {
  const { dev } = connect();
  for (const [id, d] of dev.objs) {
    if (id < LNP.OBJ_SETLIST || id >= LNP.OBJ_SONG0 + LNP.BANKS) continue;                            // (the full backup's other objects)
    if (id === LNP.OBJ_SETLIST) assert.deepEqual(encodeSetobj(decodeSetobj(d)), d);
    else for (let i = 0; i < 3; i++) { const s = d.subarray(i * 1280, (i + 1) * 1280); assert.deepEqual(encodeSong(decodeSong(s, i)), Uint8Array.from(s)); }
  }
});
await t("read, nothing changed, nothing sent", async () => {
  const { dev, rq } = connect(); const st = new Store();
  const info = await st.read(rq);
  assert.equal(info.lnp, 1); assert.equal(st.songs[0].name, "CONVERSION"); assert.equal(st.setobj.set.slot.length, 16);
  assert.deepEqual(st.changed(), []);
  assert.deepEqual(await st.send(rq), []); assert.equal(dev.writes, 0);
});
await t("edit a song and the set: banks first, then the setlist; read back equal", async () => {
  const { dev, rq } = connect(); const st = new Store();
  await st.read(rq);
  st.songs[4].bpm = 101; st.songs[4].name = "Jornalero 2";
  st.setobj.set.slot.reverse(); st.setobj.quant = 2; st.setobj.ped[4] = 0x80 + 60;
  st.setobj.scn[4][1] = { used: true, snd: [0, 0xFF, 2], drum: 0, dg: 2, arp: [3, 0, 0], dry: 1 | 8, name: "PUENTE", col: 5, fill: 1 };
  const sent = await st.send(rq);
  assert.deepEqual(sent, [LNP.OBJ_SONG0 + 1, LNP.OBJ_SETLIST]);
  const st2 = new Store(); await st2.read(rq);
  assert.equal(st2.songs[4].bpm, 101); assert.equal(st2.songs[4].name, "JORNALERO 2");
  assert.equal(st2.setobj.set.slot[0], 15); assert.equal(st2.setobj.quant, 2); assert.equal(st2.setobj.ped[4], 188);
  assert.deepEqual(st2.setobj.scn[4][1], st.setobj.scn[4][1].name ? { ...st.setobj.scn[4][1] } : null);
  assert.equal(dev.writes, 2);
});
await t("a new song in an empty slot and in the set", async () => {
  const { rq } = connect(); const st = new Store(); await st.read(rq);
  const s = st.songs[20];
  Object.assign(s, { used: true, ver: LNP.VER, np: st.info.pcount, name: "NUEVA", bpm: 90 });
  s.snd = s.snd.map((x, i) => ({ ...x, kind: i < 3 ? 1 : i === 3 ? 2 : 0 }));
  st.setobj.set.slot.push(20);
  await st.send(rq);
  const st2 = new Store(); await st2.read(rq);
  assert.equal(st2.songs[20].name, "NUEVA"); assert.equal(st2.setobj.set.slot.at(-1), 20);
});
await t("a set slot pointing to an empty song is dropped before sending", async () => {
  const { rq } = connect(); const st = new Store(); await st.read(rq);
  st.setobj.set.slot.push(25); await st.send(rq);
  assert.ok(!st.setobj.set.slot.includes(25));
});
await t("refusals: playing (rc 3) and an old firmware", async () => {
  const { dev, rq } = connect(); const st = new Store(); await st.read(rq);
  st.songs[0].bpm = 99; dev.playing = true;
  await assert.rejects(st.send(rq), (e) => e.key === "playing");
  assert.ok(st.dirty);                       // nothing lost: still to send
  dev.playing = false; dev.show = true;
  await assert.rejects(st.send(rq), (e) => e.key === "showMode");
  dev.show = false;
  const old = connect({ legacy: true });
  await assert.rejects(readInfo(old.rq), (e) => e.key === "firmwareOld");
});
await t("file round trip", async () => {
  const { rq } = connect(); const st = new Store(); await st.read(rq);
  st.songs[2].bpm = 77;
  const f = JSON.parse(JSON.stringify(st.toFile()));
  const st2 = new Store(); st2.fromFile(f);
  assert.equal(st2.songs[2].bpm, 77); assert.equal(st2.source, "file");
  f.objects[0].crc ^= 1; assert.throws(() => new Store().fromFile(f));
});
await t("QA 0.1: counts, blank names, accents, reconnect keeps changes", async () => {
  const { rq } = connect(); const st = new Store(); await st.read(rq);
  st.songs[1].bpm = 99; st.songs[2].bpm = 98; st.setobj.quant = 1; st.setobj.ped[0] = 40; st.setobj.showCh = 3;
  st.setobj.scn[1][0].drum = 0; st.setobj.ugr[0].len = 8;
  assert.equal(st.changeCount(), 4);                       // 2 songs (one with its parts), pedals+play, 1 groove
  assert.equal(cleanName("Quédate ñu", 12), "QUEDATE NU");
  const s = st.songs[22]; Object.assign(s, { used: true, ver: 2, np: 71, name: "" }); st.setobj.set.slot.push(22);
  await st.send(rq);
  const st2 = new Store(); await st2.read(rq);
  assert.ok(st2.songs[22].used); assert.equal(st2.songs[22].name, ""); assert.equal(st2.setobj.set.slot.at(-1), 22);
  st2.songs[0].bpm = 111;
  const st3 = st2; await st3.read(rq, () => {}, true);      // reconnect, keeping the work
  assert.equal(st3.songs[0].bpm, 111); assert.equal(st3.changeCount(), 1);
});
await t("audit: device changed since read; a bank of unknown length; a partial send; rc 5 restarts", async () => {
  const { dev, rq } = connect(); const st = new Store(); await st.read(rq);
  st.songs[0].bpm = 90;
  dev.objs.get(LNP.OBJ_SONG0)[20] ^= 1;                                  // saved on the FM-1 meanwhile
  await assert.rejects(st.send(rq), (e) => e.key === "changedOnDevice" && e.ids[0] === LNP.OBJ_SONG0);
  assert.deepEqual(await st.send(rq, () => {}, true), [LNP.OBJ_SONG0]);
  st.setobj.quant = 1; const so = dev.objs.get(LNP.OBJ_SETLIST); so[7] |= 0x0C; so[5] = 1;   // the FM-1's own marks only (PUNCH effect, SHOW state)
  assert.deepEqual(await st.send(rq), [LNP.OBJ_SETLIST]);
  assert.equal(dev.objs.get(LNP.OBJ_SETLIST)[7] & 0x0C, 0x0C); assert.equal(dev.objs.get(LNP.OBJ_SETLIST)[5], 1);
  st.setobj.quant = 3; dev.objs.get(LNP.OBJ_SETLIST)[5] = 0; dev.show = true;          // (QA 6af67f7d: refused in SHOW, count kept)
  const before = st.changeCount();
  await assert.rejects(st.send(rq), (e) => e.key === "showMode");
  assert.equal(st.changeCount(), before); dev.show = false;
  const c2 = connect(); c2.dev.objs.set(LNP.OBJ_SONG0 + 2, new Uint8Array(100));
  const s2 = new Store(); await s2.read(c2.rq);
  assert.ok(s2.bad.has(LNP.OBJ_SONG0 + 2)); assert.ok(s2.songs[6].bad);
  s2.songs[6].used = true; assert.ok(!s2.changed().includes(LNP.OBJ_SONG0 + 2));   // never sent
  const c3 = connect(); const s3 = new Store(); await s3.read(c3.rq);
  s3.songs[0].bpm = 91; s3.songs[3].bpm = 92; s3.setobj.quant = 3;
  let calls = 0; const orig = c3.dev.send;
  c3.dev.send = (b) => { if (b[4] === 36 && b[5] === 2 && b[6] === LNP.OBJ_SONG0 + 1) { c3.dev.playing = true; } orig(b); };
  await assert.rejects(s3.send(c3.rq), (e) => e.key === "playing" && e.done[0] === LNP.OBJ_SONG0 && e.left.includes(LNP.OBJ_SETLIST));
  c3.dev.playing = false;
  const c4 = connect(); const s4 = new Store(); await s4.read(c4.rq); s4.songs[0].bpm = 93;
  const o4 = c4.dev.send; let once = true;
  c4.dev.send = (b) => { if (once && b[4] === 36 && b[5] === 1) { once = false; c4.dev.put = null; } o4(b); };   // dropped mid-way
  await s4.send(c4.rq); const r4 = new Store(); await r4.read(c4.rq); assert.equal(r4.songs[0].bpm, 93);
});
await t("the setlist with the remote's map (3,828 B): read, edited, sent back with its tail as it came", async () => {
  const { dev, rq } = connect();
  const old = dev.objs.get(LNP.OBJ_SETLIST), big = new Uint8Array(LNP.SETOBJ.sizeRmt); big.set(old);
  big[3772] = 0x7E; big[3773] = 3; for (let i = 3775; i < 3800; i++) big[i] = i & 127;
  dev.objs.set(LNP.OBJ_SETLIST, big);
  const st = new Store(); await st.read(rq);
  assert.equal(st.bad.size, 0); assert.equal(st.changeCount(), 0);
  st.setobj.quant = 2; await st.send(rq);
  const now = dev.objs.get(LNP.OBJ_SETLIST);
  assert.equal(now.length, 3828); assert.deepEqual(now.subarray(3772), big.subarray(3772));
});
await t("a file from someone else: keep this FM-1's pedal and remote maps", async () => {
  const { dev, rq } = connect();
  const big = new Uint8Array(LNP.SETOBJ.sizeRmt); big.set(dev.objs.get(LNP.OBJ_SETLIST)); big[3772] = 0x7E; big[3773] = 5;
  dev.objs.set(LNP.OBJ_SETLIST, big);
  const st = new Store(); await st.read(rq); st.setobj.ped[0] = 50;
  const other = new Store(); await other.read(rq); other.setobj.ped[0] = 99; other.songs[0].bpm = 70;
  const f = JSON.parse(JSON.stringify(other.toFile()));
  st.fromFile(f, true);
  assert.equal(st.setobj.ped[0], 20); assert.equal(st.songs[0].bpm, 70);   // (the FM-1's map: CC 20) assert.equal(st.setobj.raw[3773], 5);
  st.fromFile(f, false); assert.equal(st.setobj.ped[0], 99);
  assert.equal(st.source, "device"); assert.ok(st.changeCount() > 0);   // (QA E13: still the device's copy, still to send)
  st.fromFile(f, false); assert.equal(st.source, "device"); assert.ok(st.changeCount() > 0);
  st.fromFile(f, true); assert.equal(st.setobj.ped[0], 20);   // (QA E13b: the device's own map, not the last file's)
});
await t("0.5's channels in rmt[53..55] and PC on rmt[54] bit 1: written only when changed; a map of before (0) kept", async () => {
  const { dev, rq } = connect();
  const big = new Uint8Array(LNP.SETOBJ.sizeRmt); big.set(dev.objs.get(LNP.OBJ_SETLIST)); big[3772] = 0x7E; big[3773] = 1;
  big[6] = 5;                                                   // (an old SHOW channel 5, rmt[55] 0: migrated)
  dev.objs.set(LNP.OBJ_SETLIST, big);
  const st = new Store(); await st.read(rq);
  assert.deepEqual(st.setobj.midi, { ok: true, play: 2, multi: 0, pc: 0, pedal: 6, ctrl: 1 }); assert.equal(st.setobj.pcOn, 0);
  assert.equal(st.changeCount(), 0);
  st.setobj.midi.pedal = 11; st.setobj.pcOn = 1; await st.send(rq);
  const o = dev.objs.get(LNP.OBJ_SETLIST);
  assert.equal(o[3772 + 55], 12); assert.equal(o[3772 + 53], 0); assert.equal(o[3772 + 54], 2); assert.equal(o[7], big[7]);
  const b = new Store(); await b.read(rq); assert.equal(b.setobj.midi.pedal, 11); assert.equal(b.setobj.pcOn, 1);
});

// ---------------------------------------------------------- the full backup (file version 2) ---
const BK = await import("../js/backup.js");
const { smpWrite, crc32 } = await import("../js/proto.js");
const { testSample } = await import("./sample.mjs");
const fileOf = (f) => JSON.parse(JSON.stringify(f));
await t("full backup: everything listed, back to another unit by groups; the settings stay that unit's", async () => {
  const A = connect(); const sa = new Store(); const info = await sa.read(A.rq);
  await smpWrite(A.rq, 1, testSample());
  A.dev.objs.set(6, (() => { const b = Uint8Array.from({ length: 3080 }, (_, i) => i & 255), v = new DataView(b.buffer);   // (a user preset bank: its header as up_bank_t)
    v.setUint32(0, 0x31425055, true); v.setUint16(4, 192, true); v.setUint16(6, 16, true); return b; })());
  sa.songs[0].name = "OTRA"; await sa.send(A.rq);
  const f = fileOf(await BK.capture(A.rq, info));
  assert.equal(f.version, 2); assert.equal(f.kind, "full");
  assert.deepEqual(f.objects.map((o) => o.id).sort((a, b) => a - b), [1, 6, 7, 8, 9, 32, 33, 34, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51]);   // (no SLOOP projects 2-5: Jim, 1.0)
  const m = BK.objectsOf(f), sum = BK.summary(m);
  assert.deepEqual(sum.filter((g) => g.on).map((g) => g.key), ["gSongs", "gSounds", "gSamples"]);
  const B = connect({ objects: new Map([...connect().dev.objs].map(([id, d]) => [id, id === 1 ? new Uint8Array(220).fill(9) : d])) });
  const r = await BK.restore(B.rq, m, sum.filter((g) => g.on).map((g) => g.key));
  assert.deepEqual(r.failed, []); assert.deepEqual(r.skipped, []);
  assert.deepEqual(r.written, [6, 7, 8, 9, 50, 41, 42, 43, 44, 45, 46, 47, 48, 49, 40, 32, 33, 34], "sounds, songs, set, samples");
  for (const id of [6, 7, 8, 9, 33, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49]) assert.deepEqual(B.dev.objs.get(id), m.get(id), "object " + id);
  assert.deepEqual(B.dev.objs.get(1), new Uint8Array(220).fill(9), "the settings: not picked");
  const sb = new Store(); await sb.read(B.rq); assert.equal(sb.songs[0].name, "OTRA");
});
await t("an older backup with SLOOP's projects (2-5): it opens, the projects are not offered and never written", async () => {
  const A = connect(); const f = fileOf(await BK.capture(A.rq, null));
  const d = new Uint8Array(64).fill(7);
  for (const id of [2, 3, 4, 5]) f.objects.push({ id, len: d.length, crc: crc32(d), data: Buffer.from(d).toString("base64") });
  const m = BK.objectsOf(f);
  assert.ok(![2, 3, 4, 5].some((id) => m.has(id))); assert.ok(!BK.summary(m).some((g) => g.key === "gProjects"));
  const B = connect(); for (const id of [2, 3, 4, 5]) B.dev.objs.delete(id);
  const r = await BK.restore(B.rq, m, ["gSounds", "gProjects", "gSongs", "gGlobal", "gSamples"]);
  assert.ok(![2, 3, 4, 5].some((id) => r.written.includes(id) || B.dev.objs.has(id)));
});
await t("an FM-1 backup on an SMK-37 (1 sample slot): USR2/USR3 skipped, never sent; a sample with no answer does not stop the rest", async () => {
  const A = connect(); await smpWrite(A.rq, 0, testSample());
  const m = BK.objectsOf(fileOf(await BK.capture(A.rq, null)));
  assert.ok(m.has(33) && m.has(34));
  const B = connect({ board: 1 });
  const r = await BK.restore(B.rq, m, ["gSounds", "gSongs", "gGlobal", "gSamples"], () => {}, { slots: 1 });
  assert.deepEqual(r.skipped.filter((x) => x.why === "noSlot").map((x) => x.id), [33, 34]);
  assert.ok(r.written.includes(32) && r.written.includes(1) && r.failed.length === 0);
  // a unit that does not answer for a sample slot: reported, the next one still written
  const C = connect(); const send = C.dev.send.bind(C.dev);
  C.dev.send = (d) => { if (d[4] === 14 || (d[4] === 11 && d[5] === 1)) return; send(d); };
  const r2 = await BK.restore(C.rq, m, ["gSamples"]);
  assert.ok(r2.failed.some((x) => x.id === 33 && x.why === "noAnswer") && r2.written.includes(32));
});
await t("restore: SHOW / playing stop it at once; nothing written after", async () => {
  const A = connect(); const m = BK.objectsOf(fileOf(await BK.capture(A.rq, null)));
  const B = connect(); B.dev.show = true;
  await assert.rejects(BK.restore(B.rq, m, ["gSongs", "gSounds"]), (e) => e.key === "showMode" && e.at === 6 && e.result.written.length === 0);
  assert.equal(B.dev.writes, 0);
  const C = connect(); C.dev.playing = true;
  await assert.rejects(BK.restore(C.rq, m, ["gSamples"]), (e) => e.key === "playing" && e.at === 32);
});
await t("restore: an object this firmware lacks is skipped; a refused bank keeps the setlist off", async () => {
  const A = connect(); const m = BK.objectsOf(fileOf(await BK.capture(A.rq, null)));
  const B = connect({ noIds: [9] });
  const r = await BK.restore(B.rq, m, ["gSounds"]);
  assert.deepEqual(r.skipped, [{ id: 9, why: "notHere" }]); assert.deepEqual(r.written, [6, 7, 8, 50]);
  const bad = new Map(m); const bank = Uint8Array.from(m.get(LNP.OBJ_SONG0 + 1)); bank[0] = 7; bad.set(LNP.OBJ_SONG0 + 1, bank);
  const C = connect(); const before = C.dev.objs.get(LNP.OBJ_SETLIST);
  const r2 = await BK.restore(C.rq, bad, ["gSongs"]);
  assert.deepEqual(r2.failed, [{ id: LNP.OBJ_SONG0 + 1, why: "refused" }]);
  assert.deepEqual(r2.skipped, [{ id: LNP.OBJ_SETLIST, why: "songsFailed" }]);
  assert.equal(C.dev.objs.get(LNP.OBJ_SETLIST), before);
});
await t("restore: settings picked from a backup without MIDI LEARN / theme write their defaults; a damaged file is refused", async () => {
  const A = connect(); const f = fileOf(await BK.capture(A.rq, null));
  const B = connect(); const r = await BK.restore(B.rq, BK.objectsOf(f), ["gGlobal"]);
  assert.deepEqual(r.written, [11, 10, 1]); assert.equal(B.dev.objs.get(10).length, 40); assert.equal(B.dev.objs.get(11).length, 0);
  f.objects[0].data = btoa("xx"); assert.throws(() => BK.objectsOf(f), /badFile/);
});
await t("a set file (Save file, version 1) restores as songs and setlist only", async () => {
  const A = connect(); const st = new Store(); await st.read(A.rq);
  const sum = BK.summary(BK.objectsOf(fileOf(st.toFile())));
  assert.deepEqual(sum.filter((g) => g.ids.length).map((g) => g.key), ["gSongs"]);
  // and a full backup opens in the editor as a set (its other objects left out)
  const st2 = new Store(); st2.fromFile(fileOf(await BK.capture(A.rq, null))); assert.equal(st2.songs[0].name, "CONVERSION");
});
await t("sounds: a sound opened on a track, a preset, a value clamped; Done puts the track back; SHOW refuses", async () => {
  const { SoundEditor } = await import("../js/sound.js");
  const { dev, rq } = connect(); const st = new Store(); const info = await st.read(rq);
  const se = new SoundEditor(rq, info), before = JSON.stringify(dev.trk[1]);
  const d = structuredClone(st.songs[0].snd[1]); d.p[0] = 100;
  await se.open(d, 1);
  assert.equal(dev.trk[1].engine, d.engine); assert.equal(dev.trk[1].p[0], 100);
  await se.preset(d, 3, 2); assert.equal(d.engine, 3); assert.equal(d.preset, 2); assert.equal(d.p[0], 100, "level stays the song's");
  assert.equal(d.p[64], dev.trk[1].p[64]);
  assert.equal(await se.set(d, 1, 999), 127);
  await se.close(); assert.equal(JSON.stringify(dev.trk[1]), before);
  st.songs[0].snd[1] = d; assert.deepEqual(await st.send(rq), [LNP.OBJ_SONG0]);
  const b = new Store(); await b.read(rq); assert.equal(b.songs[0].snd[1].engine, 3); assert.equal(b.songs[0].snd[1].p[1], 127);
  dev.show = true;
  await assert.rejects(se.open(structuredClone(d), 0), (e) => e.key === "soundShow");
});
await t("PAT: notes, ties and rests kept as the FM-1 stores them (0x80 | n tie, 0xC0 | n rest)", async () => {
  const { rq } = connect(); const st = new Store(); await st.read(rq);
  st.songs[0].pat[0] = [60, 0x82, 0xC3, 64, 67]; await st.send(rq);
  const b = new Store(); await b.read(rq); assert.deepEqual(b.songs[0].pat[0], [60, 0x82, 0xC3, 64, 67]);
});
await t("SMK-37: INFO says board 1; the faders (setlist V5, 3,840 B) read as the factory's, edited, sent, read back", async () => {
  const { FAD_CC, FAD_SOUND } = await import("../js/format.js");
  const { dev, rq } = connect({ board: 1 }); const st = new Store(); const info = await st.read(rq);
  assert.equal(info.board, 1);
  assert.equal(st.setobj.fad.length, 8); assert.deepEqual(st.setobj.fad.map((f) => [f.on, f.dest, f.track]),
    [[0, 1, 1], [0, 1, 2], [0, 1, 3], [0, 1, 4], [0, 2, 0], [0, 3, 0], [0, 4, 0], [0, 5, 0]]);
  st.setobj.fad[0] = { on: 1, dest: FAD_CC, track: 0, arg: 74 };
  st.setobj.fad[7] = { on: 1, dest: FAD_SOUND, track: 2, arg: 67 };
  st.setobj.fad[5] = { on: 1, dest: 3, track: 0, arg: 0 };       // SPACE
  st.setobj.fad[2] = { on: 1, dest: 0, track: 0, arg: 0 };       // OFF
  assert.deepEqual(await st.send(rq), [LNP.OBJ_SETLIST]);
  const o = dev.objs.get(LNP.OBJ_SETLIST), F = LNP.SETOBJ.fad;
  assert.equal(o.length, 3840);
  // code | arg bits 0-2 << 5; then arg bits 3-6 by nibbles (74 = 0b1001010: 2 | 9 << 3; 67 = 0b1000011: 3 | 8 << 3)
  assert.deepEqual(Array.from(o.subarray(F, F + 12)), [11 | (2 << 5), 0, 1, 0, 0, 3, 0, 27 + 2 | (3 << 5), 9, 0, 0, 8 << 4]);
  const b = new Store(); await b.read(rq);
  assert.deepEqual(b.setobj.fad[0], { on: 1, dest: FAD_CC, track: 0, arg: 74 }); assert.equal(b.setobj.fad[1].on, 0);
  assert.equal(b.changed().length, 0);
  // ext[5], ext[6]: the SMK's pad pressure (cc2d037), the unit's: kept as they came when the set is edited
  const E = LNP.SETOBJ.ext; o[E + 5] = 0x82; o[E + 6] = 99;
  const c = new Store(); await c.read(rq); c.setobj.quant = (c.setobj.quant + 1) & 3; await c.send(rq);
  assert.equal(dev.objs.get(LNP.OBJ_SETLIST)[E + 5], 0x82); assert.equal(dev.objs.get(LNP.OBJ_SETLIST)[E + 6], 99);
});
await t("SMK-37: a file without faders keeps the unit's; an FM-1 (no board byte) shows none", async () => {
  const FAD_SOUND_ = 13;
  const { dev, rq } = connect({ board: 1 }); const st = new Store(); await st.read(rq);
  st.setobj.fad[2] = { on: 1, dest: 7, track: 3, arg: 0 }; await st.send(rq);
  st.setobj.fad[0] = { on: 1, dest: FAD_SOUND_, track: 1, arg: 40 };   // (MUTE: a list of names, refused as the FM-1 does)
  await assert.rejects(st.send(rq)); await st.read(rq);
  const old = new Store(); old.setObjects(new Map([[LNP.OBJ_SETLIST, encodeSetobj(decodeSetobj(null))]])); old.source = "file";
  const f = JSON.parse(JSON.stringify(old.toFile()));
  await st.read(rq); st.fromFile(f, false);
  assert.equal(st.setobj.fad[2].dest, 7); assert.equal(st.objectBytes(LNP.OBJ_SETLIST).length, 3840);
  await st.send(rq); assert.equal(dev.objs.get(LNP.OBJ_SETLIST)[LNP.SETOBJ.fad + 2], 17 + 3);
  const c = connect(); const s2 = new Store(); const i2 = await s2.read(c.rq);
  assert.equal(i2.board, 0); assert.equal(s2.setobj.fad, null);
  assert.ok(Store.knownLength(LNP.OBJ_SETLIST, 3840)); assert.ok(!Store.knownLength(LNP.OBJ_SETLIST, 3844));
});
await t("0.6: a song from before (np 71) to np 72 as the unit does: E1..E8 move up, P_AT takes its default", async () => {
  const { songToNp, P_AT, P_AT_DEF, atPack, atUnpack } = await import("../js/format.js");
  const s = emptySongFor();
  s.snd[0].p = Array.from({ length: 72 }, (_, i) => (i < 71 ? i + 1000 : 0));
  assert.ok(songToNp(s, 72)); assert.equal(s.np, 72);
  assert.equal(s.snd[0].p[62], 1062); assert.equal(s.snd[0].p[P_AT], P_AT_DEF);
  for (let k = 0; k < 8; k++) assert.equal(s.snd[0].p[64 + k], 1063 + k);
  assert.ok(!songToNp(s, 72), "once");
  assert.deepEqual(atUnpack(P_AT_DEF), { sens: 5, dest: 2, amt: 16 }); assert.equal(atPack({ sens: 5, dest: 2, amt: 16 }), P_AT_DEF);
  assert.deepEqual(atUnpack(atPack({ sens: 10, dest: 4, amt: -64 })), { sens: 10, dest: 4, amt: -64 }); assert.equal(atPack({ sens: 10, dest: 4, amt: -64 }), -8192 + 4 * 16 + 10);
});
function emptySongFor() {
  const s = decodeSong(encodeSong({ ...emptySongX(), used: true, ver: LNP.VER, np: 71, name: "OLD", bpm: 100, root: 0, scale: 1, sig: 0, swing: 0 }), 0);
  return s;
}
await t("sounds to share: a song's sound and USER presets out to a file and back; a pack; what a file cannot bring", async () => {
  const SF = await import("../js/soundfile.js");
  const { bkList, bkRead, bkWrite, readInfo } = await import("../js/proto.js");
  const { dev, rq } = connect(); const info = await readInfo(rq);
  // a song's sound from before 0.6 (np 71) -> a file -> this firmware (72): by count
  const p71 = Array.from({ length: 71 }, (_, i) => i - 30);
  const f = JSON.parse(JSON.stringify(SF.soundFile([{ name: "BAJO", kind: 1, engine: 2, np: 71, p: p71, pat: [60, 0x82, 0xC1], needs: ["USR1"] },
    { name: "KIT", kind: 2, engine: 12, np: 71, p: p71 }], { ...info, pcount: 71, pe0: 63 })));
  assert.equal(f.format, "livenperf-sound"); assert.equal(f.sounds[0].engine, info.engines[2]); assert.equal(f.sounds[1].engine, "DRUM");
  const r = SF.readSoundFile(f, info);
  assert.equal(r.sounds.length, 2); assert.equal(r.sounds[0].engine, 2); assert.equal(r.sounds[1].engine, info.nengines);
  assert.equal(r.sounds[0].p[62], p71[62]); assert.equal(r.sounds[0].p[63], 2085); assert.equal(r.sounds[0].p[64], p71[63]); assert.equal(r.sounds[0].p[71], p71[70]);
  assert.deepEqual(r.sounds[0].pat, [60, 0x82, 0xC1]); assert.deepEqual(r.sounds[0].needs, ["USR1"]);
  // what it cannot take
  assert.throws(() => SF.readSoundFile({ ...f, version: 2 }, info), /soundNewer/);
  assert.throws(() => SF.readSoundFile({ format: "x" }, info), /badSound/);
  const odd = SF.readSoundFile({ ...f, sounds: [{ ...f.sounds[0], engine: "THEREMIN" }, { ...f.sounds[0], p: [1, 2] }] }, info);
  assert.equal(odd.sounds.length, 0); assert.deepEqual(odd.warnings.map((w) => w[0]), ["soundNoEngine", "soundBad"]);
  // 1.1 (Core 3a0eb69): DIGITAL/TRIO/GRAIN retired ("-"), LOFI's place is CHIP; old files still land, a "-" never offered
  const E10 = ["ANALOG", "DIGITAL", "PHASE", "LOFI", "SAMPLE", "VOICE", "TRIO", "WHEEL", "GRAIN", "FM6", "PHYS", "NOISE"];
  const E11 = ["ANALOG", "-", "PHASE", "CHIP", "SAMPLE", "VOICE", "-", "WHEEL", "-", "FM6", "PHYS", "NOISE", "LADDER", "POLYMOD", "DCO", "ACID", "STRINGS", "TINE", "CLAV"];
  const i11 = { ...info, engines: E11, nengines: E11.length }, i10 = { ...info, engines: E10, nengines: E10.length };
  const as = (eng, inf) => SF.readSoundFile({ ...f, sounds: [{ ...f.sounds[0], engine: eng }] }, inf).sounds.map((d) => [d.engine, d.engineName])[0];
  assert.deepEqual([as("LOFI", i11), as("TRIO", i11), as("DIGITAL", i11), as("GRAIN", i11), as("TINE", i11)], [[3, "CHIP"], [6, "TRIO"], [1, "DIGITAL"], [8, "GRAIN"], [17, "TINE"]]);
  assert.deepEqual([as("CHIP", i10), as("TRIO", i10)], [[3, "LOFI"], [6, "TRIO"]]);
  assert.equal(SF.readSoundFile({ ...f, sounds: [{ ...f.sounds[0], engine: "-" }] }, i11).sounds.length, 0);
  assert.equal(SF.soundFile([{ name: "OLD", kind: 1, engine: 6, np: 72, p: r.sounds[0].p }], i11).sounds[0].engine, "TRIO");
  assert.ok(!SF.engineChoices(i11).some(([, n]) => ["-", "DIGITAL", "TRIO", "GRAIN"].includes(n)) && SF.engineChoices(i11, 6).some(([i, n]) => i === 6 && n === "TRIO"));
  // USER presets: two banks, written and read back through BK_* (empty banks on a fresh unit)
  const items = await bkList(rq); assert.equal(items.find((x) => x.id === 6).len, 0);
  const recs = Array.from({ length: 16 }, () => null);
  recs[2] = { engine: 1, np: 72, name: "Pad ñ suave", p: r.sounds[0].p, seq: { note: [60, 0, 62], flags: [1, 0, 4] } };
  await bkWrite(rq, 6, SF.encodeUpBank(recs, null));
  const it = (await bkList(rq)).find((x) => x.id === 6); assert.equal(it.len, 3080);
  const back = SF.decodeUpBank(await bkRead(rq, it));
  assert.equal(back[2].name, "PAD N SUAVE"); assert.equal(back[2].engine, 1); assert.deepEqual(back[2].p, r.sounds[0].p);
  assert.deepEqual(back[2].seq.note.slice(0, 3), [60, 0, 62]); assert.equal(back[0], null);
  // another slot changes; slot 3 stays as it was, byte for byte (undefined = as it was)
  const raw = await bkRead(rq, it), two = SF.encodeUpBank([undefined, { ...back[2], name: "B" }], raw);
  assert.deepEqual(SF.decodeUpBank(two)[2], back[2]); assert.equal(SF.decodeUpBank(two)[1].name, "B");
  assert.equal(dev.objs.get(6).length, 3080);
  const bad = SF.encodeUpBank(recs, null); bad[4] = 1;
  await assert.rejects(bkWrite(rq, 6, bad));
});
await t("0.7: sounds 8..16 by reference (lnp_ref_t at 1,243): read, kept, written; a part on sound 8 accepted", async () => {
  const s = emptySongX(4);
  Object.assign(s, { used: true, ver: LNP.VER, np: 72, name: "REFS" });
  s.ref = Array.from({ length: LNP.NREF }, () => ({ kind: 0, a: 0, b: 0 }));
  s.ref[0] = { kind: LNP.REF_FAC, a: 6, b: 11 }; s.ref[8] = { kind: LNP.REF_USR, a: 31, b: 0 };
  const b = encodeSong(s);
  assert.deepEqual([...b.subarray(1243, 1247)], [1, 6, 11, 0]); assert.deepEqual([...b.subarray(1275, 1279)], [2, 31, 0, 0]);
  const d = decodeSong(b, 4);
  assert.deepEqual(d.ref[0], { kind: 1, a: 6, b: 11 }); assert.deepEqual(d.ref[8], { kind: 2, a: 31, b: 0 }); assert.equal(d.ref[3].kind, 0);
  assert.deepEqual([...encodeSong(d)], [...b]);
  const v1 = Uint8Array.from(b); v1[1] = 1;                     // a v1 song: its spare bytes are not references
  assert.equal(decodeSong(v1, 4).ref[0].kind, 0);
  const so = decodeSetobj(null); so.scn[0][1] = { ...so.scn[0][0], used: true, snd: [7, 15, LNP.NONE] };
  assert.deepEqual(decodeSetobj(encodeSetobj(so)).scn[0][1].snd, [7, 15, LNP.NONE]);
});
await t("0.9: the FM-1's USR3 is 76 KiB (SMP_USER_LEN): the editor cuts to it; the SMK's stays 80 KiB; 51 backed up first", async () => {
  const S = await import("../js/samples.js"), B = await import("../js/backup.js");
  assert.equal(S.slotLen(2, 0), 0x13000); assert.equal(S.slotLen(1, 0), 0x14000); assert.equal(S.slotLen(0, 1), 0x14000);
  const x = Array.from({ length: 22050 * 8 }, (_, i) => Math.sin(i / 7));       // 8 s: more than both (7.0 / 7.4 s)
  const a = S.slotImage("LONG", x, { size: S.slotLen(2, 0), trim: false }), b = S.slotImage("LONG", x, { trim: false });
  assert.ok(a.cut && a.img.length <= 0x13000 && b.img.length > 0x13000 && b.img.length <= 0x14000);
  const { rq } = connect({ board: 0 });
  const P = await import("../js/proto.js");
  await P.smpWrite(rq, 2, a.img);
  await assert.rejects(P.smpWrite(rq, 2, b.img));
  await P.smpWrite(rq, 1, b.img);
  assert.deepEqual(B.GROUPS[0].ids.slice(0, 3), [100, 51, 41]);   // (2.5: the user kits, the patterns, then the songs that name them)
});
await t("move to another unit: an FM-1's set and sounds onto an SMK-37; its faders, pedals and remote stay; USR2 has no slot there", async () => {
  const P = await import("../js/proto.js"), B = await import("../js/backup.js"), S = await import("../js/samples.js"), F = await import("../js/format.js");
  const a = connect({ board: 0 }), b = connect({ board: 1 });
  // the FM-1: a song renamed, a USER bank, a sample on USR2
  const so = decodeSetobj(await P.bkRead(a.rq, (await P.bkList(a.rq)).find((x) => x.id === 40)));
  const bank0 = F.decodeBank(await P.bkRead(a.rq, (await P.bkList(a.rq)).find((x) => x.id === 41)), 0); bank0[0].name = "DESDE FM1";
  await P.bkWrite(a.rq, 41, F.encodeBank(bank0));
  const SF = await import("../js/soundfile.js"), recs = Array.from({ length: 16 }, () => null);
  recs[0] = { engine: 1, np: 72, name: "PAD", p: new Array(72).fill(0), seq: null };
  await P.bkWrite(a.rq, 6, SF.encodeUpBank(recs, null));
  await P.smpWrite(a.rq, 1, S.slotImage("TONE", Array.from({ length: 4000 }, (_, i) => Math.sin(i / 9))).img);
  // the SMK-37: its own faders and pedal map
  const L = (await P.bkList(b.rq)).find((x) => x.id === 40), bso = decodeSetobj(await P.bkRead(b.rq, L));
  bso.fad[0] = { on: 1, dest: 6, track: 0, arg: 0 }; bso.ped[0] = 7;
  await P.bkWrite(b.rq, 40, encodeSetobj(bso));
  const info = await readInfo(a.rq), m = B.objectsOf(await B.capture(a.rq, info));
  const dst40 = await P.bkRead(b.rq, (await P.bkList(b.rq)).find((x) => x.id === 40));
  const plan = B.moveObjects(m, dst40, { samples: true, slots: 1, slotLen: (k) => S.slotLen(k, 1) });
  assert.deepEqual(plan.dropped.map((x) => [x.id, x.why]), [[33, "noSlot"]]);
  assert.ok(!plan.m.has(1) && !plan.m.has(10) && !plan.m.has(11) && !plan.m.has(2));   // (never settings or projects)
  const r = await B.restore(b.rq, plan.m, plan.keys);
  assert.equal(r.failed.length, 0);
  const got = decodeSetobj(await P.bkRead(b.rq, (await P.bkList(b.rq)).find((x) => x.id === 40)));
  assert.deepEqual(got.fad[0], { on: 1, dest: 6, track: 0, arg: 0 }); assert.equal(got.ped[0], 7);
  assert.deepEqual(got.set.slot, so.set.slot); assert.deepEqual(got.scn[0], so.scn[0]);
  assert.equal(F.decodeBank(await P.bkRead(b.rq, (await P.bkList(b.rq)).find((x) => x.id === 41)), 0)[0].name, "DESDE FM1");
  assert.equal(SF.decodeUpBank(await P.bkRead(b.rq, (await P.bkList(b.rq)).find((x) => x.id === 6)))[0].name, "PAD");
  // with the source's maps asked for: the FM-1's (factory) faders and pedals
  const plan2 = B.moveObjects(m, dst40, { maps: true });
  const g2 = decodeSetobj(plan2.m.get(40)); assert.notEqual(g2.ped[0], 7);
});
await t("1.0 USER 144/240: banks 52.. read/written; an old backup's 6/7 brought over (slot k stays k, U33.. kept); SMK banks 58.. skipped on an FM-1", async () => {
  const P = await import("../js/proto.js"), B = await import("../js/backup.js"), SF = await import("../js/soundfile.js");
  const rec = (name, e = 1) => ({ engine: e, np: 72, name, p: Array.from({ length: 72 }, (_, i) => i - 30), seq: null });
  const a = connect({ board: 0, u2: true }), s = connect({ board: 1, u2: true });
  assert.deepEqual(SF.userLayout(await P.bkList(a.rq)), { v: 2, ids: [52, 53, 54, 55, 56, 57], per: 24, slots: 144 });
  assert.equal(SF.userLayout(await P.bkList(s.rq)).slots, 240);
  assert.equal(SF.userLayout(await P.bkList(connect({ board: 0 }).rq)).v, 1);
  // a record round trip, and the firmware's checks (a bad record: rc 2; SLOOP's 6 / 7 refused)
  const b2 = SF.encodeUpBank2([rec("PAD"), null, rec("LEAD", 3)]);
  await P.bkWrite(a.rq, 53, b2);
  const got = SF.decodeUpBank2(await P.bkRead(a.rq, (await P.bkList(a.rq)).find((x) => x.id === 53)));
  assert.equal(got[0].name, "PAD"); assert.equal(got[2].engine, 3); assert.equal(got[0].p[0], -30); assert.equal(got[1], null);
  const bad = b2.slice(); bad[1] = 1; await assert.rejects(P.bkWrite(a.rq, 53, bad));
  await assert.rejects(P.bkWrite(a.rq, 6, SF.encodeUpBank([rec("X")], null)));
  // U33 (slot 32, bank 53 record 8) is the unit's; a 0.9 backup with USER 1 and USER 17 restored
  await P.bkWrite(a.rq, 53, SF.encodeUpBank2([undefined, undefined, undefined, undefined, undefined, undefined, undefined, undefined, rec("KEEP")], b2));
  const old = new Map([[6, SF.encodeUpBank([rec("ONE")], null)], [7, SF.encodeUpBank([rec("SEVENTEEN")], null)]]);
  const r = await B.restore(a.rq, old, ["gSounds"]);
  assert.deepEqual(r.written, [52, 53]); assert.equal(r.failed.length, 0);
  const u = SF.decodeUsers(SF.userLayout(await P.bkList(a.rq)), await Promise.all([52, 53, 54, 55, 56, 57].map(async (id) => { const it = (await P.bkList(a.rq)).find((x) => x.id === id); return it.len ? P.bkRead(a.rq, it) : null; })));
  assert.equal(u.length, 144); assert.equal(u[0].name, "ONE"); assert.equal(u[16].name, "SEVENTEEN"); assert.equal(u[24], null); assert.equal(u[32].name, "KEEP");
  assert.equal(SF.uLabel(143), "U144"); assert.equal(SF.uLabel(6), "U07");
  // an SMK-37's backup (banks 52..61) onto an FM-1: 58.. with sounds said, not sent; an empty bank written as 24 empty records
  await P.bkWrite(s.rq, 60, SF.encodeUpBank2([rec("SMKONLY")]));
  const m = B.objectsOf(await B.capture(s.rq, await readInfo(s.rq)));
  assert.ok(m.has(59) && !m.get(59).length);
  const r2 = await B.restore(a.rq, m, ["gSounds"]);
  assert.deepEqual(r2.skipped.map((x) => [x.id, x.why]), [[60, "noSlot"], [61, "noSlot"]]); assert.equal(r2.failed.length, 0);
  assert.ok(r2.written.includes(57) && !r2.written.includes(6) && !r2.written.includes(58));
});
await t("a 1.0 backup on a 0.9 unit: 52/53 back to 6/7 (U01-U32), U33.. said; one with no USER leaves 0.9's USER", async () => {
  const P = await import("../js/proto.js"), B = await import("../js/backup.js"), SF = await import("../js/soundfile.js");
  const rec = (name) => ({ engine: 2, np: 72, name, p: new Array(72).fill(3), seq: null });
  const old = connect({ board: 0 });
  await P.bkWrite(old.rq, 7, SF.encodeUpBank([rec("MINE")], null));
  const empty = new Map([[6, new Uint8Array(0)], [7, new Uint8Array(0)], ...[52, 53, 54, 55, 56, 57].map((id) => [id, new Uint8Array(0)])]);
  const r0 = await B.restore(old.rq, empty, ["gSounds"]);
  assert.deepEqual(r0.written, []); assert.equal(r0.failed.length + r0.skipped.length, 0);
  assert.equal(SF.decodeUpBank(await P.bkRead(old.rq, (await P.bkList(old.rq)).find((x) => x.id === 7)))[0].name, "MINE");
  const b53 = new Array(24).fill(null); b53[0] = rec("U25"); b53[9] = rec("U34");
  const m = new Map([[6, new Uint8Array(0)], [7, new Uint8Array(0)], [52, SF.encodeUpBank2([rec("U01")])], [53, SF.encodeUpBank2(b53)], [54, new Uint8Array(0)]]);
  const r = await B.restore(old.rq, m, ["gSounds"]);
  assert.deepEqual(r.written, [6, 7]); assert.deepEqual(r.skipped.map((x) => [x.id, x.why]), [[53, "noSlot"]]); assert.equal(r.failed.length, 0);
  const u = [6, 7].map(async (id) => SF.decodeUpBank(await P.bkRead(old.rq, (await P.bkList(old.rq)).find((x) => x.id === id))));
  const [u6, u7] = await Promise.all(u);
  assert.equal(u6[0].name, "U01"); assert.equal(u7[8].name, "U25"); assert.equal(u7[0], null);
});
await t("1.4 songs: 7 banks of 4 x 784 B read, edited, sent; a 1.3 backup converted onto a 1.4 unit and back; values as int8 + P_AT's high byte", async () => {
  const F = await import("../js/format.js"), B = await import("../js/backup.js"), P = await import("../js/proto.js");
  const a = connect({ s3: true }), st = new Store();
  const info = await st.read(a.rq);
  assert.equal(info.songVer, 3); assert.equal(st.lay.v, 3); assert.deepEqual(st.songIds, [41, 42, 43, 44, 45, 46, 47]);
  assert.equal(st.songs[0].name, "CONVERSION"); assert.equal(st.songs[15].name, "SE TE HACE T"); assert.deepEqual(st.changed(), []);
  // a pack / unpack round trip of every song, P_AT and a negative value kept
  st.songs[5].snd[0].p[63] = -6000; st.songs[5].snd[0].p[3] = -77; st.songs[5].snd[1].p[70] = 99; st.songs[5].pat[0] = [60, 0x82, 0xC3, 64];
  st.songs[26] = Object.assign(F.emptySong(26), { used: true, ver: 2, np: 72, name: "LAST", bpm: 99, snd: st.songs[0].snd.map((d) => ({ ...d, p: d.p.slice() })), pat: st.songs[0].pat, ref: st.songs[0].ref });
  assert.deepEqual(st.changed(), [42, 47]);                    // (song 6 in bank 2, song 27 in bank 7)
  await st.send(a.rq);
  const b = new Store(); await b.read(a.rq);
  assert.equal(b.songs[5].snd[0].p[63], -6000); assert.equal(b.songs[5].snd[0].p[3], -77); assert.equal(b.songs[5].snd[1].p[70], 99);
  assert.deepEqual(b.songs[5].pat[0], [60, 0x82, 0xC3, 64]); assert.equal(b.songs[26].name, "LAST");
  assert.equal(a.dev.objs.get(47).length, 3136); assert.equal(a.dev.objs.get(47)[2 * 784 + 1], 3);   // (song 27: bank 7 place 3, ver 3)
  // a value past a byte is clamped (the firmware keeps every value but P_AT in 8 bits)
  const raw = F.encodeSong(Object.assign(b.songs[5], {})), pk = F.songPack(raw);
  assert.equal(pk.length, 784); assert.deepEqual(F.songPack(F.songUnpack(pk)), pk);
  // a 1.3 backup (9 banks of 3, a song with np 71, a user sound with a stray preset, a USR ref with b) onto this unit
  const old = connect({}), o = new Store(); await o.read(old.rq);
  o.songs[2].np = 71; o.songs[2].snd[0].p = Array.from({ length: 72 }, (_, i) => (i < 71 ? i - 20 : 0));
  o.songs[3].snd[1] = { ...o.songs[3].snd[1], user: 4, preset: 0 };
  await o.send(old.rq);
  const r3 = new Uint8Array(old.dev.objs.get(42)); r3[32 + 156 + 2] = 9; old.dev.objs.set(42, r3);   // (song 4's sound 2: preset 9 left by an old editor)
  const m = B.objectsOf(await B.capture(old.rq, await readInfo(old.rq)));
  assert.ok(m.has(48) && m.has(49));
  const r = await B.restore(a.rq, m, ["gSongs"]);
  assert.deepEqual(r.written, [41, 42, 43, 44, 45, 46, 47, 40]); assert.equal(r.failed.length, 0);
  const c = new Store(); await c.read(a.rq);
  assert.equal(c.songs[2].np, 72); assert.equal(c.songs[2].snd[0].p[63], F.P_AT_DEF); assert.equal(c.songs[2].snd[0].p[64], 43);   // (by count: E0 was 63)
  assert.equal(c.songs[3].snd[1].user, 4); assert.equal(a.dev.objs.get(41)[3 * 784 + 32 + 85 + 2], 0);   // (song 4 = bank 1 place 3: preset 0)
  assert.equal(c.songs[26].used, false); assert.equal(c.songs[15].name, "SE TE HACE T");
  // and a 1.4 backup onto a 1.3 unit: back in 9 banks of 3
  const m2 = B.objectsOf(await B.capture(a.rq, await readInfo(a.rq)));
  assert.ok(!m2.has(48) && m2.get(41).length === 3136);
  const r2 = await B.restore(old.rq, m2, ["gSongs"]);
  assert.deepEqual(r2.written, [41, 42, 43, 44, 45, 46, 47, 48, 49, 40]);
  const d = new Store(); await d.read(old.rq);
  assert.equal(d.lay.v, 2); assert.equal(d.songs[2].np, 72); assert.equal(d.songs[2].snd[0].p[64], 43); assert.equal(d.songs[15].name, "SE TE HACE T");
  // a file of the store (Save file) in 1.3's layout opened on the 1.4 unit: the songs as they were, sent in 1.4's
  const f = o.toFile(); c.fromFile(f);
  assert.equal(c.lay.v, 3); assert.equal(c.songs[2].np, 71);
  const ch = c.changed(); assert.ok(ch.every((id) => id === 40 || (id >= 41 && id <= 47)));
  await c.send(a.rq, () => {}, true);
  const e = new Store(); await e.read(a.rq); assert.equal(e.songs[2].snd[0].p[64], 43); assert.equal(e.songs[2].np, 72);
  // a 784 B bank on a 1.3 unit is refused; a 3,840 B bank on a 1.4 unit too
  await assert.rejects(P.bkWrite(a.rq, 41, new Uint8Array(3840).fill(0)));
});
await t("1.4.1 song bank from an SMK-37 on an FM-1 (546 slots): USER U601 kept, not remapped (Auditor 3 B2)", async () => {
  const F = await import("../js/format.js"), L = F.SONG_LAY[4];
  F.USER_SLOTS.max = 714;
  const s = F.emptySong(0); Object.assign(s, { used: true, ver: F.LNP.VER, np: 72, name: "XPLAT", bpm: 120 });
  s.snd[0] = { ...s.snd[0], kind: 1, engine: 0, preset: 0, user: 601, name: "HIGH", p: new Array(72).fill(0) }; s.ref[0] = { kind: F.LNP.REF_USR, a: 600, b: 0 };
  const bank = F.encodeBank([s, ...Array.from({ length: 13 }, (_, i) => F.emptySong(i + 1))], L);
  F.USER_SLOTS.max = 546;
  const back = F.decodeBank(bank, 0, L), again = F.encodeBank(back, L);
  assert.equal(back[0].snd[0].user, 601); assert.equal(back[0].ref[0].a, 600); assert.deepEqual(again, bank);
  F.USER_SLOTS.max = 420;
});

await t("VIBE (INFO board 2): reads in 192-byte pieces, so no reply frame passes the host's 256 B", async () => {
  const P = await import("../js/proto.js"), B = await import("../js/backup.js");
  const a = connect({ s3: 4, u2: true, board: 2 }), seen = [];
  const rq = (r, o) => { if (r[0] === P.CMD.BK_GET) seen.push(r[1][6] | (r[1][7] << 7)); return a.rq(r, o); };
  const info = await readInfo(rq); assert.equal(info.board, 2); assert.equal(P.readStep(), 192);
  const m = B.objectsOf(await B.capture(rq, info));
  assert.ok(m.get(41).length === 3836 && seen.length > 0 && Math.max(...seen) === 192);
  await readInfo(connect({ s3: 4, u2: true }).rq); assert.equal(P.readStep(), 256);
});

await t("a port's long replies in pieces (F0 7D 46 4C 7E seq last ... F7, VIBE 248 B a piece) are joined: a whole read with 256-byte reads", async () => {
  const P = await import("../js/proto.js");
  const dev = makeMockDevice({ s3: 4, u2: true }); let pieces = 0, lost = false;
  const link = new Link((d) => dev.send(d), { timeout: 200 });
  dev.onmessage = (d) => {                                   // (as targets/vibe/livenperf/livenperf.c v_sx_send)
    if (d.length <= 256) { link.receive(d); return; }
    const body = d.slice(4, d.length - 1), np = Math.ceil(body.length / 248);
    for (let k = 0; k < np; k++) { pieces++; link.receive([0xF0, 0x7D, 0x46, 0x4C, 0x7E, k, k + 1 === np ? 1 : 0, ...body.slice(k * 248, (k + 1) * 248), 0xF7]); }
  };
  const rq = (r, o) => link.request(r, o), st = new Store();
  await st.read(rq);
  assert.ok(pieces > 0 && st.songs[0].name === "CONVERSION", "read through pieces");
  // a piece out of order: dropped, the request retried (here: answered whole the second time)
  const l2 = new Link(() => {}, { timeout: 50 }); let got = null;
  const pr = l2.request([P.CMD.PING, []], { retries: 0 }).then((a) => { got = a; }, () => { lost = true; });
  l2.receive([0xF0, 0x7D, 0x46, 0x4C, 0x7E, 1, 1, 9, 0xF7]); await pr;
  assert.ok(lost && got == null, "a lone second piece is not taken as a reply");
});

await t("QW-D1: the set's raw-only settings (TAP, PUNCH) survive a send after the unit rewrote its set (a 3-way merge, bit by bit)", async () => {
  const GL = await import("../js/glo.js");
  const a = connect({ s3: 4, u2: true }), st = new Store();
  await st.read(a.rq);
  GL.setUnitBit(st.setobj.raw, "tap8", 1); GL.setUnitBit(st.setobj.raw, "punch", 3);
  const o = a.dev.objs.get(40), b = Uint8Array.from(o); b[5] |= 1;              // (the unit meanwhile: SHOW on, a byte the editor does not show)
  a.dev.objs.set(40, b);
  const sent = await st.send(a.rq);
  assert.ok(sent.includes(40));
  const st2 = new Store(); await st2.read(a.rq);
  const u = GL.decodeUnitBits(st2.setobj.raw);
  assert.equal(u.tap8, 1); assert.equal(u.punch, 3); assert.equal(st2.setobj.raw[5] & 1, 1, "the unit's own bit kept");
});

await t("1.4.1 songs: 2 banks of 14 x 274 B (references and the mix) read, edited, sent; a 1.4 backup converted onto it; its backup kept from a 1.4 unit", async () => {
  const F = await import("../js/format.js"), B = await import("../js/backup.js"), P = await import("../js/proto.js");
  const a = connect({ s3: 4, u2: true }), st = new Store();
  const info = await st.read(a.rq);
  assert.equal(info.songVer, 4); assert.equal(st.lay.v, 4); assert.deepEqual(st.songIds, [41, 42]);
  assert.equal(a.dev.objs.get(41).length, 3836); assert.equal(st.songs[0].name, "CONVERSION"); assert.equal(st.songs[15].name, "SE TE HACE T");
  assert.deepEqual(st.changed(), []);
  assert.deepEqual([st.songs[0].ref[0].kind, st.songs[0].ref[0].a, st.songs[0].ref[0].b, st.songs[0].ref[1].kind, st.songs[0].ref[1].a], [1, 5, 3, 2, 2]);
  // the mix, MUTE, a USER sound past 255, a PAT arpeggiator, the drums' kit; song 20 = bank 42
  const s5 = st.songs[5], s19 = st.songs[19] = Object.assign(F.emptySong(19), { used: true, ver: 2, np: 72, name: "VEINTE", bpm: 90, snd: st.songs[0].snd.map((d) => ({ ...d, p: d.p.slice() })), pat: st.songs[0].pat, ref: st.songs[0].ref });
  s5.snd[0].p[0] = 90; s5.snd[0].p[39] = -20; s5.snd[0].p[40] = 1; s5.snd[0].p[3] = 55;
  Object.assign(s5.snd[1], { user: 300, preset: 0 });
  s5.snd[2].p[17] = 15; s5.snd[2].p[18] = 7; s5.raw[24 + 2] = 3;   // (pref: kept in the raw record)
  s5.snd[3].p[64] = 4; s5.snd[3].p[0] = 77;
  assert.deepEqual(st.changed(), [41, 42]);
  await st.send(a.rq);
  const b = new Store(); await b.read(a.rq); const r5 = b.songs[5];
  assert.deepEqual([r5.snd[0].p[0], r5.snd[0].p[39], r5.snd[0].p[40], r5.snd[0].p[3]], [90, -20, 1, 0]);   // (a sound's own value: not the song's)
  assert.equal(r5.snd[1].user, 300); assert.equal(a.dev.objs.get(41)[5 * 274 + 32 + 7 + 3] | (a.dev.objs.get(41)[5 * 274 + 32 + 7 + 4] << 8), 300);
  assert.deepEqual([r5.snd[2].p[17], r5.snd[2].p[18], r5.raw[24 + 2]], [15, 7, 3]);
  assert.deepEqual([r5.snd[3].kind, r5.snd[3].p[64], r5.snd[3].p[0]], [2, 4, 77]);
  assert.equal(b.songs[19].name, "VEINTE"); assert.equal(a.dev.objs.get(42)[5 * 274 + 1], 4);   // (song 20: bank 42 place 6, ver 4)
  assert.deepEqual(b.changed(), []);
  // a 1.4 backup onto this unit: converted
  const old = connect({ s3: 3, u2: true }), o = new Store(); await o.read(old.rq);
  o.songs[7] = Object.assign(F.emptySong(7), { used: true, ver: 2, np: 72, name: "OCHO", bpm: 100, snd: o.songs[0].snd.map((d) => ({ ...d, p: d.p.slice() })), pat: o.songs[0].pat, ref: o.songs[0].ref });
  await o.send(old.rq);
  const m = B.objectsOf(await B.capture(old.rq, await readInfo(old.rq)));
  const r = await B.restore(a.rq, m, ["gSongs"]);
  assert.deepEqual(r.written, [41, 42, 40]); assert.equal(r.failed.length, 0);
  const c = new Store(); await c.read(a.rq);
  assert.equal(c.songs[7].name, "OCHO"); assert.equal(c.songs[15].name, "SE TE HACE T"); assert.equal(c.songs[19].used, false);
  // this unit's backup onto the 1.4 unit: the songs and the setlist left out (said), the unit's kept
  const m2 = B.objectsOf(await B.capture(a.rq, await readInfo(a.rq)));
  assert.equal(m2.get(41).length, 3836); assert.ok(m2.has(96));
  // (QA 0.24.0) its own backup restored onto it: songs, setlist and NAMES taken
  const r3 = await B.restore(a.rq, m2, ["gSongs", "gGlobal"]);
  assert.deepEqual(r3.failed, []); assert.ok(r3.written.includes(41) && r3.written.includes(96));
  // (Core 1.4.2) a 1.4.2 FM-1's settings (panel "PAN6") onto a 1.4.1 FM-1: refused there, said as newer, the rest written
  const m4 = new Map(m2), s1 = Uint8Array.from(m4.get(1)); s1.set([0x36, 0x4E, 0x41, 0x50], 16); m4.set(1, s1);
  const a5 = connect({ s3: 4, u2: true, panel5: true }), r4 = await B.restore(a5.rq, m4, ["gGlobal"]);
  assert.deepEqual(r4.failed, []); assert.deepEqual(r4.skipped.map((x) => [x.id, x.why]), [[1, "settingsNewer"]]); assert.ok(r4.written.includes(96) && r4.written.includes(10));
  const before = Uint8Array.from(old.dev.objs.get(41));
  const r2 = await B.restore(old.rq, m2, ["gSongs"]);
  assert.deepEqual(r2.written, []); assert.deepEqual(r2.skipped.map((x) => x.why), ["songsNewer", "songsNewer", "songsNewer"]);
  assert.deepEqual(old.dev.objs.get(41), before);
  // a 3,136 B bank on this unit is refused, and bank 43
  await assert.rejects(P.bkWrite(a.rq, 41, new Uint8Array(3136).fill(0)));
  await assert.rejects(P.bkWrite(a.rq, 43, new Uint8Array(3836).fill(0)));
});

// ----------------------------------------------------------------------------------------- 2.0: the song record v5 ---
await t("2.0 songs: v5 (16 places, the drums with the song) read, edited, sent, read back byte-exact; INFO songVer 5", async () => {
  const F = await import("../js/format.js");
  const a = connect({ s3: 5, u2: true }), st = new Store();
  const info = await st.read(a.rq);
  assert.equal(info.songVer, 5); assert.equal(st.lay.v, 5); assert.deepEqual(st.songIds, [41, 42]);
  assert.equal(a.dev.objs.get(41).length, 3836); assert.equal(a.dev.objs.get(41)[1], 5);
  assert.equal(st.songs[0].name, "CONVERSION"); assert.equal(st.songs[15].name, "SE TE HACE T");
  assert.deepEqual(st.changed(), []);
  const s0 = st.songs[0].v5;
  assert.equal(s0.pl.length, 16); assert.ok(s0.pl[7].on && s0.pl[7].level === 90 && s0.pl[7].pan === -10);
  assert.ok(s0.pl[8].user === 2 && s0.pl[8].layer === 8); assert.equal(s0.dkit, 1); assert.equal(s0.dp[0], 96);
  assert.equal(st.songs[1].v5.dkit, 2);
  // the bank round trip is exact; an edit of the model goes to the unit and comes back
  assert.deepEqual(F.encodeBank(st.songs.slice(0, 14), F.SONG_LAY[5]), a.dev.objs.get(41));
  s0.pl[10] = { ...F.emptyPlace(), on: true, e: 5, p: 9, level: 70, pat: 3, mpat: true };
  s0.arp[0] = [11, 4, 0, 0, 0, 0, 0, 0, 0]; s0.dkit = 3; s0.dp[0] = 64; st.songs[19].name = st.songs[19].name;   // (song 20 stays untouched)
  assert.deepEqual(st.changed(), [41]);
  await st.send(a.rq);
  const b = new Store(); await b.read(a.rq);
  assert.deepEqual([b.songs[0].v5.pl[10].e, b.songs[0].v5.pl[10].p, b.songs[0].v5.pl[10].pat, b.songs[0].v5.pl[10].mpat], [5, 9, 3, true]);
  assert.deepEqual([b.songs[0].v5.dkit, b.songs[0].v5.dp[0], b.songs[0].v5.arp[0][0]], [3, 64, 11]);
  assert.deepEqual(b.changed(), []); assert.deepEqual(b.objectBytes(41), a.dev.objs.get(41));
  // a v5 backup file of the working copy: the same bytes back
  const f = JSON.parse(JSON.stringify(b.toFile())); assert.equal(f.songVer, 5);
  const c = new Store(); await c.read(a.rq); c.fromFile(f);
  assert.deepEqual(c.objectBytes(41), a.dev.objs.get(41)); assert.deepEqual(c.changed(), []);
});

// a v4 song bank with what v5 moves: a pattern of a place, a PAT arp, the drums (place 4), a user sound
function v4Bank() {
  const bank = Uint8Array.from(connect({ s3: 4, u2: true }).dev.objs.get(41)), S = { pref: 24, drum: 31, plc: 32, arp: 144, dkit: 200, dathi: 201, dp: 202 };
  const c = bank.subarray(0, 274);
  c[S.pref + 0] = 5; c[S.pref + 2] = 9;                                   // (the bank patterns of places 1 and 3)
  c.set([15, 3, 1, 0, 0, 0, 0, 0], S.arp + 8 * 2);                         // (place 3: MODE PAT)
  c[S.drum] = 3; c[S.plc + 3 * 7] = 2 | 0x80; c[S.plc + 3 * 7 + 2] = 2; c[S.dkit] = 2; c[S.dathi] = 1; c[S.dp] = 77; c[S.dp + 39] = 5;
  c[S.plc + 5 * 7] = 1; c[S.plc + 5 * 7 + 3] = 44; c[S.plc + 5 * 7 + 4] = 1; c[S.plc + 5 * 7 + 5] = 99; c[S.plc + 5 * 7 + 6] = 0x80;   // (place 6: USER slot 300 as 44 + 256)
  return bank;
}
await t("2.0: a v4 bank becomes v5 (places keep their index, the drum place empty, patterns, PAT arps, the drums)", async () => {
  const F = await import("../js/format.js");
  const b4 = v4Bank(), conv = (b) => { const o = new Uint8Array(b.length); for (let i = 0; i < 14; i++) { const r = b.subarray(i * 274, (i + 1) * 274); o.set(r[0] === 0xA6 && r[1] === 4 ? F.song4to5(r) : r, i * 274); } return o; };
  assert.equal(F.convertSongs(new Map([[41, b4]]), F.SONG_LAY[5]).get(41), b4, "contract v2: a v4 bank is not converted by a restore");
  const out = new Map([[41, conv(b4)], [40, new Uint8Array(0)]]);
  assert.equal(F.songLayOf(out).v, 5); assert.equal(out.get(41).length, 3836); assert.ok(out.has(40));
  const c = out.get(41).subarray(0, 274), m = F.unpack5(c);
  assert.equal(c[1], 5); assert.equal(m.pl.length, 16);
  assert.ok(m.pl[0].on && m.pl[2].on && !m.pl[3].on, "the drum place (4) is empty");
  assert.deepEqual([m.pl[0].pat, m.pl[2].pat], [5, 9]);
  assert.ok(m.pl[2].mpat); assert.deepEqual(m.arp[0], [3, 15, 3, 1, 0, 0, 0, 0, 0]);
  assert.deepEqual([m.dkit, m.dathi, m.dp[0], m.dp[39]], [2, 1, 0, 0]);   // (level and pan from the drums place: SX-1)
  assert.equal(m.pl[5].user, 300, "the user sound (slot + 1) kept");
  assert.equal(m.pl[5].level, 99); assert.equal(m.pl[5].pan, 0);   // (own pan: 0 as the unit saves it)
  // a song without drums: the factory kit, the default level
  const nd = Uint8Array.from(b4); nd[274 + 31] = 0xFF; nd[274 + 32 + 3 * 7] = 0;
  const d = conv(nd);
  const m1 = F.unpack5(d.subarray(274, 548)); assert.equal(d[274 + 1], 5); assert.deepEqual([m1.dkit, m1.dp[0]], [0, 104]);
  // and the editor's own decode of a v4 record found in a v5 bank
  const mix = Uint8Array.from(out.get(41)); mix.set(b4.subarray(274, 548), 274);
  const dec = F.decodeBank(mix, 0, F.SONG_LAY[5]); assert.ok(dec[1].v5 && dec[1].used);
});
await t("2.0: a v4 bank by BK_PUT onto a v5 unit stays v4 (contract v2); a v5 bank onto a 1.4.1 unit is refused", async () => {
  const F = await import("../js/format.js"), P = await import("../js/proto.js");
  const a = connect({ s3: 5, u2: true }), b4 = v4Bank();
  await P.bkWrite(a.rq, 41, b4);
  const got = a.dev.objs.get(41);
  assert.equal(got.length, 3836); assert.equal(got[1], 4); assert.equal(got[274 + 1], 4);
  assert.deepEqual(got, b4);
  const v5b = Uint8Array.from(got); v5b.set(F.song4to5(got.subarray(0, 274)), 0);                // (a mixed bank: song 1 v5, song 2 v4)
  await P.bkWrite(a.rq, 41, v5b); assert.equal(a.dev.objs.get(41)[274 + 1], 4);
  const old = connect({ s3: 4, u2: true });
  await assert.rejects(P.bkWrite(old.rq, 41, v5b));
  await assert.rejects(P.bkWrite(a.rq, 41, (() => { const x = Uint8Array.from(got); x[0 * 274 + 24] = 1 | 0x80 | 0x04; x[24 + 5] = 25; return x; })()));   // (place kind 1 with a pattern 25)
});
await t("2.0: restore and move across layouts: v5 -> v5 byte-exact, v4 -> v5 converted, v5 -> 1.4.x refused (songsNewer)", async () => {
  const F = await import("../js/format.js"), B = await import("../js/backup.js");
  const v5 = connect({ s3: 5, u2: true }), v4 = connect({ s3: 4, u2: true }), v3 = connect({ s3: 3, u2: true });
  const m5 = B.objectsOf(JSON.parse(JSON.stringify(await B.capture(v5.rq, await readInfo(v5.rq)))));
  const m4 = B.objectsOf(JSON.parse(JSON.stringify(await B.capture(v4.rq, await readInfo(v4.rq)))));
  assert.equal(m5.get(41)[1], 5); assert.equal(B.songsNewer(m5, 4), true); assert.equal(B.songsNewer(m5, 5), false); assert.equal(B.songsNewer(m4, 5), false); assert.equal(B.songsNewer(m4, 3), true);
  // v5 onto an empty-songs v5 unit: byte-exact
  const dst = connect({ s3: 5, u2: true }); dst.dev.objs.set(41, new Uint8Array(3836)); dst.dev.objs.set(42, new Uint8Array(3836));
  let r = await B.restore(dst.rq, m5, ["gSongs"], () => {}, { songVer: 5 });
  assert.deepEqual(r.failed, []); assert.ok(r.written.includes(41) && r.written.includes(42));
  assert.deepEqual(dst.dev.objs.get(41), v5.dev.objs.get(41)); assert.deepEqual(dst.dev.objs.get(42), v5.dev.objs.get(42));
  // (without the caller's songVer: the first song says which)
  dst.dev.objs.set(41, new Uint8Array(3836)); r = await B.restore(dst.rq, m5, ["gSongs"]); assert.deepEqual(r.failed, []); assert.deepEqual(dst.dev.objs.get(41), v5.dev.objs.get(41));
  // v4 backup onto the v5 unit: converted, the unit's own 1.4.1 file of 3,836 B taken as v4
  r = await B.restore(dst.rq, m4, ["gSongs"], () => {}, { songVer: 5 });
  assert.deepEqual(r.failed, []); assert.deepEqual(r.skipped, []);
  assert.deepEqual(dst.dev.objs.get(41), m4.get(41));                  // (contract v2: stays v4 on the unit)
  assert.equal(dst.dev.objs.get(42)[1], m4.get(42)[1]);
  // v5 backup onto 1.4.1 and 1.4 units: the songs and the setlist left out, said; the unit's bytes untouched
  const before = Uint8Array.from(v4.dev.objs.get(41));
  r = await B.restore(v4.rq, m5, ["gSongs"]);
  assert.deepEqual(r.written, []); assert.ok(r.skipped.length >= 3 && r.skipped.every((x) => x.why === "songsNewer")); assert.deepEqual(v4.dev.objs.get(41), before);
  r = await B.restore(v3.rq, m5, ["gSongs"]); assert.ok(r.skipped.every((x) => x.why === "songsNewer") && !r.written.includes(41));
  // "Pass to another unit": a 1.4.1 unit's set onto a 2.0 unit (converted) and a 2.0 unit's onto a 1.4.1 unit (refused, said)
  const plan = B.moveObjects(m4, dst.dev.objs.get(40), {}); assert.ok(plan.keys.includes("gSongs"));
  const tgt = connect({ s3: 5, u2: true }); tgt.dev.objs.set(41, new Uint8Array(3836)); tgt.dev.objs.set(42, new Uint8Array(3836));
  r = await B.restore(tgt.rq, plan.m, plan.keys, () => {}, { slots: 3, songVer: 5 });
  assert.deepEqual(r.failed, []); assert.equal(tgt.dev.objs.get(41)[1], 4); assert.equal(tgt.dev.objs.get(41)[0], 0xA6);
  const plan5 = B.moveObjects(m5, v4.dev.objs.get(40), {});
  r = await B.restore(v4.rq, plan5.m, plan5.keys, () => {}, { slots: 3 });
  assert.ok(r.skipped.some((x) => x.why === "songsNewer")); assert.deepEqual(v4.dev.objs.get(41), before);
});
await t("2.0: a file against a Store: v5 on v5 exact, v4 on v5 converted, v5 on a 1.4.1 unit refused, v4 files still open on 1.4.1", async () => {
  const F = await import("../js/format.js");
  const v5 = connect({ s3: 5, u2: true }), v4 = connect({ s3: 4, u2: true });
  const s5 = new Store(); await s5.read(v5.rq); const f5 = JSON.parse(JSON.stringify(s5.toFile()));
  const s4 = new Store(); await s4.read(v4.rq); const f4 = JSON.parse(JSON.stringify(s4.toFile())); assert.equal(f4.songVer, 4);
  // no unit: a file takes its own layout
  const lone = new Store(); lone.fromFile(f5); assert.equal(lone.lay.v, 5); assert.ok(lone.songs[0].v5); assert.deepEqual(lone.objectBytes(41), v5.dev.objs.get(41));
  const lone4 = new Store(); lone4.fromFile(f4); assert.equal(lone4.lay.v, 4); assert.deepEqual(lone4.objectBytes(41), v4.dev.objs.get(41));
  // with a 2.0 unit read: a v4 file is converted (its songs the unit's as v5), sent by the unit's layout
  const on5 = new Store(); await on5.read(v5.rq); on5.fromFile(f4);
  assert.equal(on5.lay.v, 5); assert.ok(on5.songs[0].v5); assert.equal(on5.songs[0].name, "CONVERSION");
  assert.deepEqual(on5.objectBytes(41), v4.dev.objs.get(41));      // (not edited: the v4 records as they were)
  assert.ok(on5.changed().includes(41)); await on5.send(v5.rq); assert.equal(v5.dev.objs.get(41)[1], 4);
  // a v5 file onto a unit read as 1.4.1: refused, the working copy as it was
  const on4 = new Store(); await on4.read(v4.rq); const was = on4.objectBytes(41);
  assert.throws(() => on4.fromFile(f5), (e) => e.key === "fileSongsNewer"); assert.deepEqual(on4.objectBytes(41), was);
  on4.fromFile(f4); assert.deepEqual(on4.changed(), []);                 // (a 1.4.1 file on 1.4.1: as before)
  // the working copy of a 2.0 file kept (read(keep)) cannot go to a 1.4.1 unit
  await assert.rejects(lone.read(v4.rq, () => {}, true), (e) => e.key === "fileSongsNewer");
});
console.log(`protocol: ${n} tests OK`);
