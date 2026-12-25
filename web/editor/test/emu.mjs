// SPDX-License-Identifier: GPL-3.0-only
// The editor against the firmware itself: docs/emu/livenperf.wasm (the emulator's build), driven as the worklet
// drives it, with the editor's Store over web_sysex. Run after the emulator is rebuilt: node web/editor/test/emu.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { Link, splitFrames } from "../js/proto.js";
import { Store } from "../js/store.js";
import { LNP, decodeSetobj, decodePats, putPat, PBANK } from "../js/format.js";

globalThis.btoa ??= (s) => Buffer.from(s, "binary").toString("base64");
globalThis.atob ??= (s) => Buffer.from(s, "base64").toString("binary");
const root = join(dirname(fileURLToPath(import.meta.url)), "../../..");
const mod = await WebAssembly.compile(readFileSync(join(root, "docs/emu/livenperf.wasm")));
const imports = {};
for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (imports[i.module] ??= {})[i.name] = () => 0;
const ex = (await WebAssembly.instantiate(mod, imports)).exports;
ex._initialize(); ex.web_nor_erase(); ex.web_master(700); ex.web_boot();
const run = (ms) => { const n = Math.round(ms * 44.1); for (let k = 0; k < n; k += 512) ex.web_render(512); };
run(3000);                                                       // (the boot)
const link = new Link((d) => {
  const n = d.length;
  new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), n).set(d);
  const len = ex.web_sysex(n);
  const out = len ? Uint8Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_out(), len)) : [];
  setTimeout(() => { for (const f of splitFrames(out)) link.receive(f); run(20); }, 0);
}, { timeout: 2000 });
const rq = (r, o) => link.request(r, { ...o, timeout: 3000 });
let n = 0;
const t = async (name, f) => { await f(); n++; console.log("ok -", name); };

let pcount;
await t("INFO says LIVEnPERF contract 1; a fresh unit reads", async () => {
  const st = new Store(); const info = await st.read(rq);
  assert.equal(info.lnp, 1); assert.equal(info.songVer, 4);   // (1.4.1: songs as references) assert.equal(info.setVer, 3);
  pcount = info.pcount;
  console.log("   ", info.version, "pcount", info.pcount, "songs used", st.songs.filter((s) => s.used).length, "set", st.setobj.set.slot.length);
});
await t("write songs, parts, grooves, pedals; read back the same; nothing left to send", async () => {
  const st = new Store(); await st.read(rq);
  for (const [k, name, bpm] of [[0, "CONVERSION", 125], [1, "", 100], [5, "QUEDATE", 110]]) {
    const s = st.songs[k];
    Object.assign(s, { used: true, ver: LNP.VER, np: pcount, name, bpm, root: 11, scale: 2, sig: 0, swing: 10 });
    s.snd = s.snd.map((x, i) => ({ ...x, kind: i < 3 ? 1 : i === 3 ? 2 : 0, engine: 0, preset: 0, user: 0, name: i === 0 ? "BAJO" : "" }));
  }
  st.setobj.set.slot = [5, 0, 1];
  st.setobj.scn[0][1] = { used: true, snd: [0, LNP.NONE, 2], drum: 1, dg: 3, arp: [2, 0, 0], dry: 1 | 16, name: "CORO", col: 4, fill: 1 };
  st.setobj.ugr[0] = { len: 16, div: 2, lane: [0, 2, 4, 5, 3, 7], row: [0x11111111, 0x04040404, 0x55555555, 0, 0, 0] };
  st.setobj.ped[0] = 0x80 + 60; st.setobj.quant = 2; st.setobj.countIn = 1; st.setobj.midi.pedal = 6;
  const sent = await st.send(rq);
  assert.deepEqual(sent, [LNP.OBJ_SONG0, LNP.OBJ_SETLIST]);   // (1.4.1: songs 1..14 in one bank)
  run(500);
  const b = new Store(); await b.read(rq);
  assert.equal(b.songs[0].name, "CONVERSION"); assert.equal(b.songs[0].bpm, 125); assert.equal(b.songs[0].snd[0].name, "");   // (1.4.1: a sound's name is its own, not the song's)
  assert.ok(b.songs[1].used); assert.equal(b.songs[1].name, "");
  assert.deepEqual(b.setobj.set.slot, [5, 0, 1]);
  assert.deepEqual(b.setobj.scn[0][1], st.setobj.scn[0][1]);
  assert.deepEqual(b.setobj.ugr[0], st.setobj.ugr[0]);
  assert.equal(b.setobj.ped[0], 188); assert.equal(b.setobj.quant, 2); assert.equal(b.setobj.countIn, 1); assert.equal(b.setobj.midi.pedal, 6);
  assert.equal(b.changeCount(), 0, "the device's own load changes nothing the editor sent");
});
await t("the firmware refuses a damaged setlist (rc 2) and keeps the old one", async () => {
  const st = new Store(); await st.read(rq);
  const bad = st.objectBytes(LNP.OBJ_SETLIST); bad[4] = 40;     // n > 32
  const { bkWrite } = await import("../js/proto.js");
  await assert.rejects(bkWrite(rq, LNP.OBJ_SETLIST, bad), (e) => e.key === "invalid");
  const b = new Store(); await b.read(rq); assert.deepEqual(b.setobj.set.slot, [5, 0, 1]);
});
await t("full backup: a sample, the sounds and the songs come back as they were (restore after changes)", async () => {
  const BK = await import("../js/backup.js");
  const { smpWrite, bkList, crc32 } = await import("../js/proto.js");
  const { testSample } = await import("./sample.mjs");
  const smp = testSample();
  await smpWrite(rq, 0, smp); run(200);
  const { bkWrite } = await import("../js/proto.js");
  const fav = new Uint8Array(32).fill(0xFF); fav.set([0, 0, 3, 0]);   // (factory banks 0 and 3)
  await bkWrite(rq, 50, fav); run(200);
  const st = new Store(); const info = await st.read(rq);
  const f = JSON.parse(JSON.stringify(await BK.capture(rq, info)));
  const m = BK.objectsOf(f);
  console.log("    objects", f.objects.map((o) => `${o.id}:${o.len}`).join(" "));
  assert.deepEqual(m.get(32).subarray(0, 480), smp.subarray(0, 480)); assert.deepEqual(m.get(32).subarray(512), smp.subarray(512));
  // change things: the sample erased, a song renamed
  await smpWrite(rq, 0, new Uint8Array(0));
  await bkWrite(rq, 50, new Uint8Array(32).fill(0xFF));
  assert.deepEqual(m.get(50), fav, "the favourites in the backup");
  st.songs[0].name = "CAMBIADA"; await st.send(rq); run(300);
  const r = await BK.restore(rq, m, ["gSongs", "gSounds", "gSamples", "gGlobal"]);
  console.log("    written", r.written.join(" "), "skipped", JSON.stringify(r.skipped), "failed", JSON.stringify(r.failed));
  assert.deepEqual(r.failed, []);
  run(500);
  const now = new Map((await bkList(rq)).map((it) => [it.id, it]));
  for (const id of [9, 32, 33, 34, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 6, 7, 8, 50]) if (m.has(id) && (id < 40 || m.get(id).length)) assert.equal(now.get(id).crc, crc32(m.get(id)), "object " + id);
  const b = new Store(); await b.read(rq); assert.equal(b.songs[0].name, "CONVERSION");
  assert.ok(b.songs.slice(6).every((x) => !x.used), "a bank empty in the backup: its songs unused");
});
await t("sounds: open a song's sound on track 2, a preset, a parameter; close puts the track back", async () => {
  const { SoundEditor, soundIds } = await import("../js/sound.js");
  const { readInfo } = await import("../js/proto.js");
  const info = await readInfo(rq);
  const se = new SoundEditor(rq, info);
  const before = await se.dump(1), sel0 = (await rq([27, []]))[0];
  const d = { kind: 1, engine: 2, preset: 0, user: 0, name: "", np: info.pcount, p: new Array(72).fill(0) };
  d.p[0] = 90; d.p[39] = -10;                                   // (level and pan: the song's)
  await se.open(d, 1); run(50);
  const names = await se.presetNames(0);
  assert.ok(names.list.length > 5 && names.titles[0]);
  await se.preset(d, 0, 4); run(50);                            // ANALOG, ACID SAW
  assert.equal(d.engine, 0); assert.equal(d.preset, 4); assert.equal(d.p[0], 90, "level kept"); assert.equal(d.p[39], -10);
  const E = info.pe0, desc = await se.describe(0, [E, E + 4, 10]);
  assert.equal(desc[E + 4].label, "CUT"); assert.equal(desc[10].names[0], "SIN");
  assert.equal(await se.set(d, E + 4, 500), 127, "clamped as the FM-1 does");
  const on = await se.dump(1); assert.equal(on.p[E + 4], 127); assert.equal(on.engine, 0);
  await se.close(); run(50);
  const back = await se.dump(1);
  for (const id of soundIds(1, info.pcount)) assert.equal(back.p[id], before.p[id], "param " + id);
  assert.equal(back.engine, before.engine); assert.equal((await rq([27, []]))[0], sel0);
  // the drum track: its kit
  const dr = { kind: 2, engine: 12, preset: 0, user: 0, name: "", np: info.pcount, p: new Array(72).fill(0) }; dr.p[E] = 5; dr.p[0] = 100;
  const b3 = await se.dump(3);
  await se.open(dr, 3); assert.equal((await se.dump(3)).p[E], 5);
  await se.close(); assert.equal((await se.dump(3)).p[E], b3.p[E]);
});
await t("sounds: ANALOG WAVE SYNC / SUB rename E1 / E2 (fresh describe); PHASE E7 is FOLD", async () => {
  const { SoundEditor } = await import("../js/sound.js");
  const { readInfo } = await import("../js/proto.js");
  const info = await readInfo(rq);
  const se = new SoundEditor(rq, info);
  const d = { kind: 1, engine: 0, preset: 0, user: 0, name: "", np: info.pcount, p: new Array(72).fill(0) };
  const E = info.pe0;
  await se.open(d, 0, true); run(50);
  const w = await se.describe(0, [E]);
  assert.deepEqual(w[E].names.slice(0, 7), ["SAW", "SQR", "TRI", "SIN", "PWM", "SYNC", "SUB"]);
  // DESC answers the engine's desc hook (2eb6fca), as the FM-1 shows them: the editor asks again after a change
  await se.set(d, E, 5); run(20);
  const e1 = (await se.describe(0, [E + 1], true))[E + 1];
  assert.equal(e1.label, "SYNC"); assert.equal(e1.max, 127);
  await se.set(d, E, 6); run(20);
  const e2 = (await se.describe(0, [E + 2], true))[E + 2];
  assert.equal(e2.label, "SUB"); assert.equal(e2.max, 127);
  await se.set(d, E, 0); run(20);
  assert.equal((await se.describe(0, [E + 1], true))[E + 1].label, "DTN", "SAW: DTN again");
  const ph = info.engines.indexOf("PHASE");
  assert.ok(ph >= 0, "PHASE engine");
  await se.preset(d, ph, 0); run(50);
  const e7 = (await se.describe(ph, [E + 7]))[E + 7];
  assert.equal(e7.label, "FOLD"); assert.equal(e7.max, 127);
  const nm = (await se.presetNames(ph)).list;
  assert.ok(nm.some((x) => /FOLD/.test(x)), "FOLD presets: " + nm.join(","));
  await se.close(); run(50);
});
await t("a sound's bank pattern (pref, 1.2.3+: the song keeps no notes of its own) goes and comes back", async () => {
  const st = new Store(); await st.read(rq);
  const k = st.songs.findIndex((x) => x.used); assert.ok(k >= 0);
  st.songs[k].raw[24] = 5;
  run(500); await st.send(rq); run(500);
  const b = new Store(); await b.read(rq); assert.equal(b.songs[k].raw[24], 5);
});
await t("faders (setlist V5, 3,840 B): written, refused when SOUND PARAM is not allowed, kept by a V4 PUT; board 0", async () => {
  const { FAD_CC, FAD_SOUND } = await import("../js/format.js");
  const { bkList, bkWrite } = await import("../js/proto.js");
  const st = new Store(); const info = await st.read(rq);
  assert.equal(info.board, 0);
  assert.equal((await bkList(rq)).find((x) => x.id === LNP.OBJ_SETLIST).len, 3840);
  assert.equal(st.setobj.fad.length, 8); assert.equal(st.setobj.fad[0].on, 0);
  st.setobj.fad[0] = { on: 1, dest: FAD_CC, track: 0, arg: 74 };
  st.setobj.fad[6] = { on: 1, dest: FAD_SOUND, track: 2, arg: 67 };   // (an engine id: E4 from 0.6)
  st.setobj.fad[3] = { on: 1, dest: 7, track: 4, arg: 0 };            // REVERB SEND, DR
  run(500); assert.deepEqual(await st.send(rq), [LNP.OBJ_SETLIST]); run(500);
  const b = new Store(); await b.read(rq);
  assert.deepEqual(b.setobj.fad[0], { on: 1, dest: FAD_CC, track: 0, arg: 74 });
  assert.deepEqual(b.setobj.fad[6], { on: 1, dest: FAD_SOUND, track: 2, arg: 67 });
  assert.deepEqual(b.setobj.fad[3], { on: 1, dest: 7, track: 4, arg: 0 });
  b.setobj.fad[1] = { on: 1, dest: FAD_SOUND, track: 1, arg: 40 };   // MUTE: a list of names -> rc 2
  await assert.rejects(b.send(rq));
  const v4 = b.objectBytes(LNP.OBJ_SETLIST).slice(0, 3828);           // (a 0.5 editor's object: the unit keeps its faders)
  await bkWrite(rq, LNP.OBJ_SETLIST, v4); run(500);
  const c = new Store(); await c.read(rq); assert.deepEqual(c.setobj.fad[0], { on: 1, dest: FAD_CC, track: 0, arg: 74 });
});
await t("0.6 P_AT (signed, 252bc22): a negative amount written and read, Done puts it back", async () => {
  const { SoundEditor } = await import("../js/sound.js");
  const { readInfo } = await import("../js/proto.js");
  const { P_AT, P_AT_DEF, atPack, atUnpack } = await import("../js/format.js");
  const info = await readInfo(rq);
  assert.equal(info.pcount, 72); assert.equal(info.pe0, 64);
  const se = new SoundEditor(rq, info);
  const before = await se.dump(2);
  console.log("    track 3's P_AT before:", before.p[P_AT]);
  const q = (await se.describe(0, [P_AT]))[P_AT]; assert.equal(q.min, -8192); assert.equal(q.max, 8191);
  const d = { kind: 1, engine: 1, preset: 0, user: 0, name: "", np: info.pcount, p: new Array(72).fill(0) };
  await se.open(d, 2, true); run(50);
  console.log("    after a factory preset:", d.p[P_AT]);
  const v = atPack({ sens: 9, dest: 4, amt: -40 });
  assert.equal(await se.set(d, P_AT, v), v);
  assert.deepEqual(atUnpack((await se.dump(2)).p[P_AT]), { sens: 9, dest: 4, amt: -40 });
  await se.close(); run(50);
  assert.equal((await se.dump(2)).p[P_AT], before.p[P_AT]);
});
await t("USER presets (1.4, banks 52.. of 42 x 90 B): a sound to U03 and U100 (its kind, P_AT), read back, to a file and back, deleted; 6 and a 1.3 bank refused; 0.9 and 1.3 backups brought over slot by slot", async () => {
  const SF = await import("../js/soundfile.js"), B = await import("../js/backup.js");
  const { bkList, bkRead, bkWrite, readInfo } = await import("../js/proto.js");
  const { SoundEditor } = await import("../js/sound.js");
  const info = await readInfo(rq), se = new SoundEditor(rq, info);
  const lay = SF.userLayout(await bkList(rq));
  assert.equal(lay.v, 3); assert.equal(lay.slots, info.board === 1 ? 714 : 546);   // (1.4.1 23b2467: 13 banks FM-1, 17 SMK)
  const readAll = async () => { const items = await bkList(rq); return SF.decodeUsers(lay, await Promise.all(lay.ids.map((id) => { const it = items.find((x) => x.id === id); return it && it.len ? bkRead(rq, it) : null; }))); };
  const writeSlot = async (k, r) => {   // (as the Library tab writes: the slot's bank, the rest as it was)
    const id = lay.ids[Math.floor(k / lay.per)], it = (await bkList(rq)).find((x) => x.id === id), raw = it && it.len ? await bkRead(rq, it) : null;
    const part = new Array(lay.per).fill(undefined); part[k % lay.per] = r;
    await bkWrite(rq, id, SF.encodeUserBank(lay, part, raw)); run(300);
  };
  const d = await se.dump(0);                                   // (a sound as the unit has it: track 1)
  const rec = (name, kind = 0) => ({ engine: d.engine, np: info.pcount, name, kind, p: d.p.slice(0, 72), seq: null });
  await writeSlot(2, { ...rec("COMPARTIDO", 5), p: d.p.slice(0, 72).map((v, i) => (i === 63 ? 4133 : v)) }); await writeSlot(99, rec("CIEN"));
  let u = await readAll();
  assert.equal(u[2].name, "COMPARTIDO"); assert.equal(u[2].kind, 5); assert.equal(u[2].p[63], 4133);
  assert.deepEqual(u[2].p.slice(0, 72).filter((_, i) => i !== 63), d.p.slice(0, 72).filter((_, i) => i !== 63)); assert.equal(u[99].name, "CIEN");
  await assert.rejects(bkWrite(rq, 53, SF.encodeUpBank2([rec("OLD")])));   // (a 1.0..1.3 bank: rc 2)
  const f = JSON.parse(JSON.stringify(SF.soundFile([{ name: u[2].name, kind: 1, engine: u[2].engine, np: u[2].np, p: u[2].p.slice(0, u[2].np) }], info)));
  assert.deepEqual(SF.readSoundFile(f, info).sounds[0].p.slice(0, 72), u[2].p.slice(0, 72));
  await writeSlot(2, null);
  u = await readAll(); assert.equal(u[2], null); assert.equal(u[99].name, "CIEN");
  await assert.rejects(bkWrite(rq, 6, SF.encodeUpBank([rec("X")], null)), (e) => e.key === "invalid");
  // a 0.9 backup (6 and 7) restored: USER 1 and 17 where they were, U100 kept
  const old = new Map([[6, SF.encodeUpBank([rec("ONE")], null)], [7, SF.encodeUpBank([rec("SEVENTEEN")], null)]]);
  const r = await B.restore(rq, old, ["gSounds"]); run(300);
  assert.deepEqual(r.written, [52]); assert.equal(r.failed.length, 0);
  u = await readAll(); assert.equal(u[0].name, "ONE"); assert.equal(u[16].name, "SEVENTEEN"); assert.equal(u[99].name, "CIEN");
  // a 1.3 backup (24 x 160 B banks): U31 and U50 where they were (bank 53 record 6 / bank 54 record 1 there)
  const b53 = new Array(24).fill(null); b53[6] = rec("TREINTAYUNO"); const b54 = new Array(24).fill(null); b54[1] = rec("CINCUENTA");
  const r13 = await B.restore(rq, new Map([[52, SF.encodeUpBank2([rec("ONE")])], [53, SF.encodeUpBank2(b53)], [54, SF.encodeUpBank2(b54)]]), ["gSounds"]); run(300);
  assert.equal(r13.failed.length, 0, JSON.stringify(r13.failed));
  u = await readAll(); assert.equal(u[30].name, "TREINTAYUNO"); assert.equal(u[49].name, "CINCUENTA"); assert.equal(u[0].name, "ONE");
  await writeSlot(30, null); await writeSlot(49, null);
  // a full backup of 1.0 holds the banks and comes back as it was
  const m = B.objectsOf(await B.capture(rq, info));
  assert.ok(lay.ids.every((id) => m.has(id)));
  await writeSlot(0, null);
  const r2 = await B.restore(rq, m, ["gSounds"]); run(300);
  assert.equal(r2.failed.length, 0, JSON.stringify(r2.failed)); assert.equal((await readAll())[0].name, "ONE");
  await writeSlot(0, null); await writeSlot(16, null); await writeSlot(99, null);
});
await t("library: an audio file to USR2 (SMP_*), a DX7 bank to the FM6 bank (object 8); a SAMPLE sound on USR2 links it", async () => {
  const { slotImage, slotInfo } = await import("../js/samples.js");
  const { FM6 } = await import("../js/fm6.js");
  const SF = await import("../js/soundfile.js");
  const { bkList, bkRead, bkWrite, smpWrite, readInfo } = await import("../js/proto.js");
  const { SoundEditor } = await import("../js/sound.js");
  const info = await readInfo(rq);
  const x = Array.from({ length: 11025 }, (_, i) => Math.sin(i / 8) * 0.8);
  const { img } = slotImage("TONO", x, { root: 57 });
  await smpWrite(rq, 1, img); run(200);
  const it = (await bkList(rq)).find((o) => o.id === 33);
  const back = await bkRead(rq, it);
  assert.equal(slotInfo(back).name, "TONO"); assert.deepEqual(back.subarray(512, img.length), img.subarray(512));
  // the FM6 bank: three DX7 voices from a 32-voice SysEx
  const r = FM6.parseSysex(FM6.bankSysex([FM6.factory(0), FM6.factory(2), FM6.factory(5)]));
  assert.equal(r.voices.length, 32);
  const slots = new Array(27).fill(null); slots[0] = FM6.pack(r.voices[0].v); slots[4] = FM6.pack(r.voices[2].v);
  await bkWrite(rq, 8, FM6.bankObj(slots)); run(200);
  const b8 = FM6.bankUnobj(await bkRead(rq, (await bkList(rq)).find((o) => o.id === 8)));
  assert.equal(FM6.name(FM6.unpack(b8[0])), "TINE EP"); assert.equal(FM6.name(FM6.unpack(b8[4])), "WOOD BARS"); assert.equal(b8[1], null);
  // (1.1, da3dee4: a SAMPLE sound whose set is not installed plays FM6 TINE EP: PIANO's example in USR1 for preset 0)
  await smpWrite(rq, 0, slotImage("PIANO", x, { root: 60 }).img); run(200);
  // the unit's own names: SAMPLE's SET on USR2 and FM6's PTCH on B5 are links
  const se = new SoundEditor(rq, info), E = info.pe0;
  const sm = info.engines.indexOf("SAMPLE"), fm = info.engines.indexOf("FM6");
  const d = { kind: 1, engine: sm, preset: 0, user: 0, name: "", np: info.pcount, p: new Array(72).fill(0) };
  await se.open(d, 0, true); run(50);
  const set = (await se.describe(sm, [E]))[E], k = set.names.indexOf("USR2");
  assert.ok(k >= 0, "SET names USR2: " + set.names.join(","));
  await se.set(d, E, set.min + k);
  const ds = await se.describe(sm, Array.from({ length: 8 }, (_, i) => E + i));
  assert.deepEqual(SF.soundLinks(d, ds, E).map((l) => l.name), ["USR2"]);
  await se.preset(d, fm, 0); run(50);
  const dp = await se.describe(fm, Array.from({ length: 8 }, (_, i) => E + i)), pt = Object.values(dp).find((q) => q && q.label === "PTCH");
  assert.ok(pt, "FM6 has PTCH");
  const pid = +Object.keys(dp).find((i) => dp[i] === pt);
  await se.set(d, pid, pt.max + 1 - 27 + 4);                    // B5 (F1.. first, then the bank's 27)
  assert.deepEqual(SF.soundLinks(d, dp, E).map((l) => l.name), ["B5"]);
  assert.equal(SF.relink(d.p[pid], "B5", "B7") - d.p[pid], 2);
  await se.close(); run(50);
});
await t("patterns (1.2.3, Jim): the bank (object 51) read and sent before the songs; a sound points at P03 (pref), 40 events back as sent", async () => {
  const st = new Store(); await st.read(rq);
  assert.ok(st.pbankOn, "the unit lists object 51");
  const ev = Array.from({ length: 40 }, (_, i) => (i % 2 ? 0xC1 : 60 + (i % 12)));
  st.pbank = putPat(st.pbank, 2, ev);
  const k = st.songs.findIndex((x) => x.used); assert.ok(k >= 0, "a song");
  st.songs[k].raw[24] = 3; st.songs[k].pat[0] = ev.slice(0, 16);
  const sent = await st.send(rq);
  assert.equal(sent[0], 51, "51 first: " + sent.join(","));
  const b = new Store(); await b.read(rq);
  assert.deepEqual(decodePats(b.pbank)[2], ev);
  assert.equal(b.songs[k].raw[24], 3);
  assert.equal(b.pbank.length, PBANK.SIZE);
});
await t("1.4: TRACK_PUT (101) puts a whole sound on a track in one message; a song's USER slot past 255 written and read back", async () => {
  const { readInfo } = await import("../js/proto.js"), { SoundEditor } = await import("../js/sound.js");
  const F = await import("../js/format.js");
  const info = await readInfo(rq), se = new SoundEditor(rq, info);
  await se.borrow(1);
  const d0 = await se.dump(0), d = { kind: 1, engine: d0.engine, preset: d0.preset, np: info.pcount, p: d0.p.slice() };
  d.p[1] = d.p[1] === 10 ? 11 : 10; d.p[28] = -12;
  assert.equal(await se.put(d), true);
  const got = await se.dump(1);
  assert.equal(got.engine, d.engine); assert.equal(got.p[1], d.p[1]); assert.equal(got.p[28], -12);
  await se.close();
  const s = F.emptySong(0); s.used = true; s.ver = F.LNP.VER; s.np = info.pcount;
  s.snd[0] = { kind: 1, engine: 0, preset: 0, user: 300, name: "U300", p: new Array(72).fill(0) };
  s.ref = Array.from({ length: F.LNP.NREF }, () => ({ kind: 0, a: 0, b: 0 })); s.ref[0] = { kind: F.LNP.REF_USR, a: 400, b: 0 };
  const b = F.encodeSong(s); assert.equal(b[F.OFF.song.snd + 2], 1); assert.equal(b[F.OFF.song.snd + 3], 300 - 255);
  F.USER_SLOTS.max = 420;   // (an SMK-37: 420 slots)
  const back = F.decodeSong(b, 0); assert.equal(back.snd[0].user, 300); assert.equal(back.snd[0].preset, 0); assert.equal(back.ref[0].a, 400);
  F.USER_SLOTS.max = 144; assert.equal(F.decodeSong(b, 0).snd[0].user, 45);   // (a 1.3 unit: an older editor's preset byte ignored)
  F.USER_SLOTS.max = 420;
});
await t("1.4.1 songs (23b2467): 2 banks of 14 x 274 B; a 1.3 backup and a 1.4 one converted and taken (references and mix); 3,136 B and bank 43 refused", async () => {
  const B = await import("../js/backup.js"), F = await import("../js/format.js"), M = await import("../js/mock.js");
  const { bkList, bkWrite } = await import("../js/proto.js");
  const ids = (await bkList(rq)).filter((x) => F.isSongId(x.id)).map((x) => x.id);
  assert.deepEqual(ids, [41, 42]);
  await assert.rejects(bkWrite(rq, 41, new Uint8Array(3136)));
  await assert.rejects(bkWrite(rq, 43, new Uint8Array(3836)));
  for (const lay of [2, 3]) {
    const old = M.demoObjects(0, false, lay === 3 ? 3 : false), L = F.SONG_LAY[lay], m = new Map([...old].filter(([id]) => F.isSongId(id) || id === 40));
    const songs = []; for (let b = 0; b < L.banks; b++) songs.push(...F.decodeBank(m.get(41 + b), b, L));
    songs[3].snd[0].p[0] = 77; songs[3].snd[0].p[39] = -12; songs[3].snd[1].user = 300; songs[3].snd[2].p[17] = 15; songs[3].snd[2].p[19] = 2;
    songs[26] = Object.assign(F.emptySong(26), { ...songs[0], slot: 26, name: "VEINTISIETE" + lay });
    for (let b = 0; b < L.banks; b++) m.set(41 + b, F.encodeBank(songs.slice(L.perBank * b, L.perBank * (b + 1)), L));
    const r = await B.restore(rq, m, ["gSongs"]); run(400);
    assert.equal(r.failed.length, 0, JSON.stringify(r)); assert.deepEqual(r.written, [41, 42, 40]);
    const st = new Store(); await st.read(rq);
    assert.equal(st.lay.v, 4); assert.equal(st.songs[0].name, "CONVERSION"); assert.equal(st.songs[26].name, "VEINTISIETE" + lay);
    const s3 = st.songs[3].snd;
    assert.deepEqual([s3[0].p[0], s3[0].p[39], s3[1].user, s3[2].p[17], s3[2].p[19]], [77, -12, 300, 15, 2]);
    st.songs[26].bpm = 70 + lay; await st.send(rq); run(300);
    const st2 = new Store(); await st2.read(rq); assert.equal(st2.songs[26].bpm, 70 + lay); assert.deepEqual(st2.changed(), []);
  }
});
await t("Hear on a track a part left silent (MUTE): it plays while heard, MUTE back after (Jim 2026-12-13)", async () => {
  const { readInfo } = await import("../js/proto.js"), { SoundEditor } = await import("../js/sound.js");
  const info = await readInfo(rq), a = new SoundEditor(rq, info);
  await a.borrow(0); await a.param(40, 1); a.before = await a.dump(0); await a.close(); run(100);   // (track 1 muted, as a silent part leaves it)
  assert.equal((await a.dump(0)).p[40], 1);
  const se = new SoundEditor(rq, info);
  await se.borrow(0); await se.ask(8, [0, 1], 1500); run(100);
  assert.equal((await se.dump(0)).p[40], 0, "heard: not muted");
  await se.close(); run(100);
  assert.equal((await se.dump(0)).p[40], 1, "after: muted again");
  const b = new SoundEditor(rq, info); await b.borrow(0); b.before.p[40] = 0; await b.close();
});
console.log(`emu: ${n} tests OK (the firmware's wasm)`);
process.exit(0);
