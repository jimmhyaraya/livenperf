// SPDX-License-Identifier: GPL-3.0-only
// The other eight synths' presets between the Yei Edition and LIVEnPERF (js/ye.js; J-PRO and J-106: ye.mjs).
//   node ye8.mjs                     random ones: there and back
//   node ye8.mjs yei.wasm 2.7.wasm   and the YE's own 296 presets, stored in the two real firmwares on the way (ye-unit.c); and those that Core brought by hand
import assert from "node:assert/strict"; import * as Y from "../js/ye.js"; import * as F from "../js/soundfile.js"; import { FM6 } from "../js/fm6.js";
const [WY, WL] = process.argv.slice(2), N8 = { "J-MINI": [4, 12], "J-8": [13, 27], "J-OBX": [14, 28], "J-C80": [7, 25], "J-CZ1": [9, 2], "J-DX7": [15, 9], "J-B3": [10, 7], "J-FISA": [6, 29] }; let n = 0, seed = 5;
const t = async (w, f) => { await f(); n++; console.log("ok -", w); }, r = (a, b) => a + (seed = (seed * 1664525 + 1013904223) >>> 0) % (b - a + 1), wire = (x) => JSON.parse(JSON.stringify(x));
// the ranges: the common values', then each synth's own (YE and LIVEnPERF)
const ALL = "P_LEVEL P_ATK P_DEC P_SUS P_REL P_LRATE P_LPHASE P_LFADE P_LD_AMP P_GLIDE P_DETUNE P_DIST P_CHOR P_DLY P_REV P_SPRD".split(" "), BI = "P_ED_FLT P_ED_PIT P_ED_SHP P_LD_PIT P_LD_FLT P_LD_SHP".split(" "), FM = [1, 2, 3, 4].flatMap((k) => ["ATK", "DEC", "SUS", "REL", "LEVEL"].map((q) => `P_FM${k}_${q}`));
const E8 = { "J-MINI": [[0, 3], [0, 23], , , , , ,], "J-8": [[0, 3], [0, 3], [-24, 24], [-50, 50]], "J-OBX": [[0, 3], [0, 3], [-24, 36], [0, 60], , , , [-64, 63]], "J-C80": [[0, 6], [0, 6], [-50, 50], , , , , [-64, 63]], "J-CZ1": [[0, 7], [0, 8], , , , [0, 2]],
  "J-DX7": [[1, 32], [0, 7], [-64, 63], [-16, 16], [-64, 63], [-7, 7], , [0, 63]], "J-B3": [[0, 15], [-8, 8], [-8, 8], [-8, 8], [0, 6], , , [0, 2]], "J-FISA": [[16, 23], [-8, 8], [-8, 8], [-8, 8], [0, 6], , , [0, 2]] };
const LAW = { "J-MINI": ["P_FM2_ATK", [0, 1, 1, 2, 2]], "J-8": ["P_FM3_LEVEL", [1, 1, 127]], "J-OBX": ["P_FM4_DEC", [2, 2, 1, 0]], "J-C80": ["P_FM2_ATK", [2, 2, 1, 0]], "J-CZ1": ["P_FM4_DEC", [1, 1, 0]], "J-B3": ["P_FM2_ATK", [1, 1, 0]] };
const voice = () => { const v = FM6.pack(FM6.init()); for (let i = 0; i < 6; i++) v[17 * i + 14] = r(0, 99); v[110] = r(0, 31); v[111] = r(0, 7); return btoa(String.fromCharCode(...v)); };
const full = (f) => [...f.p, ...f.x, f.vint | 0];
const yeRnd = (N) => { const s = Y.SYNTHS[N], o = Y.yeNamed(Y.yeValues({})); for (const k of ALL) if (r(0, 1)) o[k] = r(0, 127); for (const k of BI) if (!r(0, 2)) o[k] = r(-64, 63); for (const k of FM) o[k] = r(0, 127);
  Object.assign(o, { P_LWAVE: r(0, 4), P_TRANS: r(-24, 24), P_VOICE: r(0, 3), P_PAN: r(-64, 63), P_PRIO: r(0, 2), P_FTYPE: r(0, 2), P_AMODE: r(0, 14), P_CHRD: r(0, 9), P_ED_FX: r(-64, 63), P_VINT: r(0, 1) * r(0, 10) }); for (let k = 0; k < 8; k++) o["P_E" + k] = r(...(E8[N][k] || [0, 127]));
  if (N === "J-CZ1") Object.assign(o, { P_FM2_ATK: r(0, 8), P_FM2_DEC: r(0, 48), P_FM2_REL: r(0, 9), P_FM3_ATK: r(0, 9) }); if (N === "J-MINI") Object.assign(o, { P_FM1_REL: r(0, 41), P_FM2_SUS: r(0, 41), P_FM3_ATK: r(0, 41), P_FM2_DEC: r(0, 4), P_FM2_REL: r(0, 16) }); if (LAW[N]) o[LAW[N][0]] = LAW[N][1][r(0, LAW[N][1].length - 1)];
  return { engine: s.ye, name: "R", p: Y.yeValues(o), note: Array(16).fill(0), flags: Array(16).fill(0), cat: r(0, 8), ...(s.voice ? { voice: voice() } : {}) }; };
// (LIVEnPERF's own values' ranges: eng_*.c's xedit)
const X8 = { "J-MINI": [[0, 15], [0, 63], [0, 3], 0, 0, 0, 0, 0, 1, 1, 1], "J-8": [1, [0, 2], 1, 1, [0, 2], [0, 1], 1, [0, 3], 1, 1, 1, 1], "J-OBX": [[0, 36], [0, 1], [-64, 63], 1, [0, 2], [0, 1], 1, 1, 1, 1, 1, 1], "J-C80": [1, [-64, 63], 1, 1, 1, 1, 1, 0, 1, 1, [-64, 63], 1, 1, 1],
  "J-CZ1": [[0, 8], [0, 48], 1, [0, 9], 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, [0, 9], 1, 1], "J-DX7": [[1, 6], [0, 1], 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, [0, 63], [0, 32], [0, 8]], "J-B3": [], "J-FISA": [] };
const EL = { "J-MINI": [[0, 3], [0, 23]], "J-8": [, , , , [0, 3], [0, 3], [-24, 24], [-50, 50]], "J-OBX": [, , [-64, 63], , [0, 3], [0, 3], [-24, 36], [0, 60]], "J-C80": [, [0, 6], [0, 6], [-50, 50]], "J-CZ1": E8["J-CZ1"], "J-DX7": [...E8["J-DX7"].slice(0, 7), [0, 42]], "J-B3": E8["J-B3"], "J-FISA": [[0, 7], ...E8["J-B3"].slice(1)] };
const lnpRnd = (N) => { const p = Array(96).fill(0); p[0] = 104; p[63] = 2085; p[19] = 1; p[29] = 16; p[30] = 2; p[32] = 64; p[46] = 1; for (const [i, a, b] of [[1, 0, 127], [2, 0, 127], [3, 0, 127], [4, 0, 127], [5, -64, 63], [6, -64, 63], [7, -64, 63], [8, -64, 63], [9, 0, 127], [10, 0, 4], [13, -64, 63], [14, -64, 63], [15, -64, 63], [16, 0, 127], [28, -24, 24], [34, 0, 127], [37, 0, 3], [38, 0, 127], [44, 0, 127], [50, -64, 63]]) p[i] = r(a, b);
  if (N === "J-8") p[15] = r(0, 2); for (let k = 0; k < 8; k++) p[64 + k] = r(...(EL[N][k] || [0, 127])); X8[N].forEach((q, k) => { if (q) p[72 + k] = r(...(q === 1 ? [0, 127] : q)); }); p[96] = r(0, 1) * r(0, 10); return p; };
const lnpFile = (N, p) => Y.fileFromLnp({ engine: N, name: "L", p, ...(N === "J-DX7" && p[71] >= 8 && p[71] < 35 ? { attach: [{ type: "fm6", from: "B" + (p[71] - 7), id: 71, value: p[71], data: voice() }] } : {}) });
const inR = (N, p) => p.length === 97 && p.every((v, i) => Number.isInteger(v) && (i === 63 || (v >= -64 && v <= 127))) && [0, 1, 2, 3, 4, 5, 6, 7].every((k) => { const [a, b] = EL[N][k] || [0, 127]; return p[64 + k] >= a && p[64 + k] <= b; }) && Array.from({ length: 24 }, (_, k) => k).every((k) => { const q = X8[N][k], [a, b] = !q ? [0, 0] : q === 1 ? [0, 127] : q; return p[72 + k] >= a && p[72 + k] <= b; });
const okY = (N, p) => p.length === 112 && p.every((v) => Number.isInteger(v) && v >= -64 && v <= 127) && [0, 1, 2, 3, 4, 5, 6, 7].every((k) => { const [a, b] = E8[N][k] || [0, 127]; return (N === "J-DX7" && k === 7) || (p[104 + k] >= a && p[104 + k] <= b); });

for (const N of Object.keys(N8)) await t(`${N}: there and back by the file, 3000 at random each way: every value as it was, none out of its range`, () => {
  for (let i = 0; i < 3000; i++) {
    const x = yeRnd(N), f = wire(Y.fileFromYe(x)), p1 = full(f); assert.ok(inR(N, p1), p1.join()); const b = Y.yeOfFile(f); assert.deepEqual([b.engine, b.name, b.p, b.note, b.flags, b.cat, b.voice], [x.engine, x.name, x.p, x.note, x.flags, x.cat, x.voice]);
    const p = lnpRnd(N), g = wire(lnpFile(N, p)), y = Y.yeOfFile(g); assert.ok(okY(N, y.p), y.p.join()); const w = Y.lnpOfYe(y, g); assert.deepEqual(w.p, p); assert.deepEqual(w.attach, g.attach);
  }
});
await t("edited on LIVEnPERF: what was turned goes back changed, the rest as the original has it", () => {
  const T1 = { "J-MINI": [70, "P_E6"], "J-8": [64, "P_E4"], "J-OBX": [71, "P_E3", 60], "J-C80": [70, "P_E4"], "J-CZ1": [66, "P_E2"], "J-DX7": [70, "P_E6"], "J-B3": [69, "P_E5"], "J-FISA": [69, "P_E5"] };
  for (const N of Object.keys(N8)) for (let i = 0; i < 500; i++) { const x = yeRnd(N), f = wire(Y.fileFromYe(x)), o = Y.yeNamed(x.p), [id, k, m = 127] = T1[N]; f.p[id] = (f.p[id] + 9) % (m + 1); f.p[1] = (f.p[1] + 5) % 128; const b = Y.yeOfFile(f), q = Y.yeNamed(b.p); assert.deepEqual([q[k], q.P_ATK], [f.p[id], f.p[1]], N); assert.deepEqual(Y.YE_NAMES.filter((c) => q[c] !== o[c] && c !== k && c !== "P_ATK"), [], N); assert.equal(b.voice, x.voice); }
});
await t("J-MINI with the original's panel (the YE's mini_up of a sound): the same values here as before it", () => {
  const W = [2, 0, 3, 6], R2 = [3, 3, 4, 2, 4, 5], F2 = [64, 120, 64, 64, 120, 64], R3 = [2, 3, 3, 4], F3 = [64, 64, 120, 64];
  for (let i = 0; i < 2000; i++) { const x = yeRnd("J-MINI"), o = Y.yeNamed(x.p); o.P_FM2_ATK = 1; o.P_ED_FX = r(0, 63); o.P_E3 = r(1, 127); o.P_E4 = r(1, 127); o.P_E2 = r(0, 100); if (!o.P_FM2_REL) o.P_FM2_REL = 1; const a = Y.fileFromYe({ ...x, p: Y.yeValues(o) }).ye.made, i2 = o.P_E1 >> 2, o3 = (o.P_FM2_REL - 1) & 15;
    Object.assign(o, { P_FM1_REL: W[o.P_E0] + 21, P_FM2_SUS: W[o.P_E1 & 3] + 7 * R2[i2], P_FM3_DEC: F2[i2], P_FM3_ATK: W[o3 & 3] + 7 * R3[o3 >> 2], P_FM3_SUS: F3[o3 >> 2], P_FM3_REL: 127, P_FM4_ATK: 0, P_FM4_DEC: 7, P_FM4_SUS: 5, P_FM4_REL: 127, P_FM4_LEVEL: 0, P_FM2_ATK: 2 });
    const b = Y.fileFromYe({ ...x, p: Y.yeValues(o) }).ye.made; const used = [o.P_E0, o.P_E1 & 3, o3 & 3].includes(3); assert.deepEqual(b.map((v, k) => (v !== a[k] && (used || k !== 73) ? k : -1)).filter((k) => k >= 0), [], a.slice(64, 75) + " / " + b.slice(64, 75)); }
});
await t("the file opens in today's editor, a J-DX7's voice with it", () => {
  const nm = Object.fromEntries(Object.entries(N8).map(([k, v]) => [v[1], k])), i27 = { nengines: 30, vint: true, pcount: 72, pe0: 64, engines: Array.from({ length: 30 }, (_, i) => nm[i] || ([3, 6, 19].includes(i) ? "-" : "E" + i)) };
  for (const N of Object.keys(N8)) for (let i = 0; i < 50; i++) { const f = Y.fileFromYe(yeRnd(N)), R = F.readSoundFile(wire(Y.FILE([f])), i27); assert.equal(R.sounds.length, 1); assert.deepEqual(R.warnings, []); assert.deepEqual(R.sounds[0].p, full(f)); assert.deepEqual(R.sounds[0].attach || [], f.attach || []); }
});
if (WY) {
  const { yeUnit } = await import("./ye-unit.mjs"), { makeUnits } = await import("./emu-unit.mjs"), { readInfo, bkWrite } = await import("../js/proto.js"), { SoundEditor } = await import("../js/sound.js"), { LNP, decodeBank, encodeBank, SONG_LAY } = await import("../js/format.js");
  const y = await yeUnit(WY), u = await (await makeUnits(WL))(), info = await readInfo(u.rq), se = new SoundEditor(u.rq, info), P8 = {};
  for (const [N, [g]] of Object.entries(N8)) { P8[N] = []; for (let i = 0; i < 64; i++) { y.load(g * 64 + i); const name = y.name(g * 64 + i), d = y.dump(); if (name === "-") break; P8[N].push({ name, ...d, ...(N === "J-DX7" ? { voice: y.voice() } : {}) }); } }
  await t("the YE's own presets: whole there and back, and stored in the YE again as they were", () => {
    let k = 0; for (const [N, [g]] of Object.entries(N8)) P8[N].forEach((x, i) => { const f = wire(Y.fileFromYe(x)), b = Y.yeOfFile(f); assert.ok(inR(N, full(f)), x.name); assert.deepEqual([b.engine, b.p, b.voice], [x.engine, x.p, x.voice], x.name); if (i % 6 === 0) { y.put(g * 64 + i, b.engine, b.p); assert.deepEqual(y.dump(), { engine: x.engine, p: x.p }, x.name); } k++; }); console.log("    " + k + " presets"); assert.equal(k, 296);
  });
  await t("stored as USER in LIVEnPERF and read back: whole; what the record has no room for is nothing of the synth's", async () => {
    const lay = SONG_LAY[5], b0 = decodeBank(await u.get(LNP.OBJ_SONG0), 0, lay), load = async (user) => { Object.assign(b0[0].v5.pl[0], { on: true, user, e: 12, p: 0 }); await bkWrite(u.rq, LNP.OBJ_SONG0, encodeBank(b0, lay)); u.run(600); return se.dump(0); };
    for (const [N, [, e]] of Object.entries(N8)) for (let i = 0; i < P8[N].length; i += 5) { const x = P8[N][i], f = wire(Y.fileFromYe(x)), was = full(f); if (f.attach) { const s = Array(27).fill(null); s[0] = Buffer.from(f.attach[0].data, "base64"); await bkWrite(u.rq, 8, FM6.bankObj(s)); }
      await bkWrite(u.rq, F.UP3.OBJ0, F.encodeUpBank3([{ engine: e, np: 72, name: x.name, kind: 0, p: was }], null)); await load(0); const d = await load(1); assert.equal(d.engine, e, x.name);
      const ids = [1, 2, 3, 4, 5, 6, 7, 9, 10, 12, 13, 14, 15, 16, 28, 37, 38, ...Array.from({ length: 8 + Y.SYNTHS[N].own }, (_, k) => 64 + k)]; assert.deepEqual(ids.filter((k) => d.p[k] !== was[k]).map((k) => `${k}:${was[k]}>${d.p[k]}`), [], x.name);
      const c = F.decodeUpBank3(await u.get(F.UP3.OBJ0))[0]; if (N === "J-FISA" && c.engine === 7) c.p[64] -= 16;      // (LIVEnPERF keeps a J-FISA as engine 7's REG 16..23)
      f.p = c.p.slice(0, 72); f.x = Array.from({ length: 24 }, (_, k) => c.p[72 + k] ?? 0); f.vint = c.p[96] | 0; const b = Y.yeOfFile(f); assert.deepEqual(b.p, x.p, x.name + ": the record"); assert.equal(b.voice, x.voice); }
  });
  await t("those that Core brought by hand, to 2.6: the same sound's values", async () => {
    const NM = { "J-MINI": "THICK BASS=Mini Bass,FIFTH LEAD=Fifth Lead,INIT=Init,ACID BASS=Acid Ladder,SNAP FUNK=Funk Bass,BOUNCE BAS=Bounce Bass,PROG LEAD=Prog Lead,TRI LEAD=Tri Lead,WHISTLE=Whistle Ld,SWEEP PAD=Sweep Pad,FAT STAB=Fat Stab,TINE BELL=Tine Bell,HOLLOW PAD=Hollow Pad", "J-8": "STRINGS=Strings,ORGAN=Organ,MALLETS=Vibes,VELVET PAD=Warm Pad", "J-OBX": "POLY STRGS=Poly Strings,LOW SQUARE=Square Lead,SHINE PAD=Glass Pad,WIND PAD=Breath Pad,SYNC CUT=Sync Lead,RANDOM=Sample Hold,UNI LEAD=Uni Lead",
      "J-CZ1": "DIGI BASS=PD Bass,PHASE EP=PD E.Piano,WIRE PAD=Wire Pad,DIGI HARP=Digi Harp,DIGI BRASS=PD Brass,PHASE LEAD=PD Lead,PHASE PAD=Soft Pad,ICE BELL=Glass Bell,DIGI SUB=PD Sub Bass,RESO LEAD=Reso Lead,DIGI ORGAN=PD Organ,RESO PAD=Sweep Pad,HOLLOW LD=Sqr Lead,RESO SWEEP=Reso Sweep,WIRE KEYS=Clavi,BRITE KEYS=Bright Keys", "J-DX7": "CRYSTAL EP=Crystal EP,FM SLAP=Slap Bass,FM VIBES=Vibraphone,STEEL DRUM=Steel Drum,FLUTE=Flute", "J-B3": "GOSPEL=Gospel,JAZZ ORGAN=Jazz Perc,FULL ORGAN=Full Organ,SLOW PERC=Slow Perc,ORGAN BASS=Organ Bass", "J-FISA": "COMBO ORG=Combo Org,SURF ORGAN=Surf Organ,PSYCH ORG=Psych Org,COMBO BASS=Combo Bass,SOLO REED=Solo Reed,SPY THEME=Spy Theme,TEX MEX=Tex Mex,CARNIVAL=Carnival" };
    await se.borrow(0); let k = 0; for (const [N, l] of Object.entries(NM)) { const L = (await se.presetNames(N8[N][1])).list; for (const [a, b] of l.split(",").map((q) => q.split("="))) { await se.ask(8, [N8[N][1], L.indexOf(a), se.seq()], 1500); const d = await se.dump(0), p = Y.fileFromYe(P8[N].find((q) => q.name === b)).ye.made; k++;
      assert.deepEqual([1, 2, 3, 4, 5, 6, 7, 9, 10, 12, 13, 14, 15, 16, 28, 37, 38, ...Array.from({ length: 8 + Y.SYNTHS[N].own }, (_, q) => 64 + q)].filter((q) => p[q] !== d.p[q] && !(q === 38 && Math.abs(p[q] - d.p[q]) < 2)).map((q) => `${q}:${p[q]}/${d.p[q]}`), [], `${N} ${a}`); } } console.log("    " + k + " sounds"); await se.close();
  });
}
console.log(`ye8: ${n} tests OK`); process.exit(0);
