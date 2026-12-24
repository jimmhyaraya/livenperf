// SPDX-License-Identifier: GPL-3.0-only
// J-PRO's presets between the Yei Edition and LIVEnPERF (js/ye.js).
//   node ye.mjs                     the 59 of the YE 0.7.5 (ye-jpro.json) and random ones: there and back
//   node ye.mjs yei.wasm 2.7.wasm   and stored in the two real firmwares on the way (ye-unit.c)
import assert from "node:assert/strict"; import fs from "node:fs"; import * as Y from "../js/ye.js"; import * as F from "../js/soundfile.js"; import { XPK } from "../js/xpack.js";
const [WY, WL] = process.argv.slice(2), S = Y.SYNTHS["J-PRO"], ALL = JSON.parse(fs.readFileSync(new URL("ye-jpro.json", import.meta.url))), E = 13; let n = 0, seed = 11;
const t = async (w, f) => { await f(); n++; console.log("ok -", w); }, r = (a, b) => a + (seed = (seed * 1664525 + 1013904223) >>> 0) % (b - a + 1), wire = (x) => JSON.parse(JSON.stringify(x));
const i27 = { nengines: 30, pcount: 72, pe0: 64, engines: Array.from({ length: 30 }, (_, i) => (i === E ? "J-PRO" : [3, 6, 19].includes(i) ? "-" : "E" + i)) };
const RG = { P_E0: [0, 3], P_E1: [0, 3], P_E2: [0, 60], P_E5: [0, 5], P_ED_FLT: [-64, 63], P_ED_PIT: [-64, 63], P_ED_SHP: [-64, 63], P_ED_FX: [-64, 63], P_LWAVE: [0, 4], P_LD_PIT: [-64, 63], P_LD_FLT: [-64, 63], P_LD_SHP: [-64, 63], P_TRANS: [-24, 24],
  P_PAN: [-64, 63], P_VOICE: [0, 3], P_PRIO: [0, 2], P_FM4_DEC: [0, 112], P_FM2_ATK: [0, 3], P_AMODE: [0, 14], P_CHRD: [0, 9], P_VOIC: [0, 4] };
const FREE = "P_LEVEL P_ATK P_DEC P_SUS P_REL P_LRATE P_LPHASE P_LFADE P_LD_AMP P_GLIDE P_DETUNE P_DIST P_CHOR P_DLY P_REV P_SPRD P_E3 P_E4 P_E6 P_E7 P_FM1_ATK P_FM1_DEC P_FM1_SUS P_FM1_REL P_FM1_LEVEL P_FM2_DEC P_FM2_SUS P_FM2_REL P_FM2_LEVEL P_FM3_ATK P_FM3_DEC P_FM3_SUS P_FM3_REL P_FM4_ATK P_FM4_SUS P_FM4_REL P_FM4_LEVEL".split(" ");
const yeRnd = () => { const o = Y.yeNamed(ALL[r(0, 58)].p); for (const k of Object.keys(RG)) if (r(0, 1)) o[k] = r(...RG[k]); for (const k of FREE) if (r(0, 1)) o[k] = r(0, 127); return { engine: 15, name: "R", p: Y.yeValues(o), note: Array(16).fill(0), flags: Array(16).fill(0), cat: r(0, 8) }; };
const lnpRnd = () => { const p = Array(96).fill(0); p[0] = 104; p[63] = 2085; for (const [i, a, b] of [[1, 0, 127], [2, 0, 127], [3, 0, 127], [4, 0, 127], [5, -64, 63], [7, -64, 63], [8, -64, 63], [9, 0, 127], [10, 0, 4], [13, -64, 63], [14, -64, 63], [15, -64, 63], [20, 1, 127], [28, -24, 24], [34, 0, 127], [37, 0, 3], [38, 0, 127], [42, 0, 2], [44, 0, 127], [50, -64, 63], [63, -8192, 8191], [64, 0, 3], [65, 0, 3], [66, 0, 36], [67, 0, 127], [68, 0, 127], [69, 0, 5], [70, 0, 127], [71, 0, 127]]) p[i] = r(a, b);
  p[19] = 1; p[29] = 16; p[30] = 2; p[32] = 64; p[46] = 1; for (const [k, , a, b, , y, z] of XPK["J-PRO"]) { p[72 + k] = r(a, b); if (y) p[72 + y] = p[72 + k] === b ? r(0, z) : 0; } return p; };
const okL = (p) => p.length === 96 && p.every((v, i) => Number.isInteger(v) && (i === 63 || (v >= -128 && v <= 127))) && XPK["J-PRO"].every(([k, , a, b, , y, z]) => p[72 + k] >= a && p[72 + k] <= b && (!y || (p[72 + y] >= 0 && p[72 + y] <= z))) && [3, 3, 36, 127, 127, 5, 127, 127].every((m, i) => p[64 + i] >= 0 && p[64 + i] <= m);
const okY = (p) => p.length === 111 && p.every((v) => Number.isInteger(v) && v >= -64 && v <= 127);

await t("YE -> LIVEnPERF -> YE, by the file: the 59 and 5000 at random, every value as it was", () => {
  for (const x of [...ALL, ...Array.from({ length: 5000 }, yeRnd)]) { const f = wire(Y.fileFromYe(x)); assert.ok(okL([...f.p, ...f.x]), x.name); const b = Y.yeOfFile(f); assert.deepEqual([b.engine, b.name, b.p], [x.engine, x.name, x.p]); if (x.note) assert.deepEqual([b.note, b.flags, b.cat], [x.note, x.flags, x.cat]); }
});
await t("LIVEnPERF -> YE -> LIVEnPERF, by the file: 5000 at random, every value as it was", () => {
  for (let i = 0; i < 5000; i++) { const p = lnpRnd(), f = wire(Y.fileFromLnp({ engine: "J-PRO", name: "L", p })), y = Y.yeOfFile(f); assert.ok(okY(y.p)); assert.deepEqual(Y.lnpOfYe(y, f).p, p); }
});
await t("edited on the other side: what was turned goes back changed; what was not, as the original has it", () => {
  for (let i = 0; i < 5000; i++) {
    const x = i % 2 ? yeRnd() : ALL[r(0, 58)], f = wire(Y.fileFromYe(x)), o = Y.yeNamed(x.p); f.p[71] = (f.p[71] + 9) % 128; f.p[1] = (f.p[1] + 5) % 128; f.x[10] = (f.x[10] + 30) % 128; const b = Y.yeNamed(Y.yeOfFile(f).p);
    assert.deepEqual([b.P_E7, b.P_ATK, b.P_FM1_SUS], [f.p[71], f.p[1], f.x[10]]); assert.deepEqual(Y.YE_NAMES.filter((k) => b[k] !== o[k] && !["P_E7", "P_ATK", "P_FM1_SUS"].includes(k)), [], x.name);
    const p = lnpRnd(), g = wire(Y.fileFromLnp({ engine: "J-PRO", name: "L", p })), y = Y.yeOfFile(g), q = Y.yeNamed(y.p); q.P_E7 = (q.P_E7 + 9) % 128; q.P_FM2_SUS = (q.P_FM2_SUS + 9) % 128; const w = Y.lnpOfYe({ ...y, p: Y.yeValues(q) }, g).p; assert.deepEqual([w[71], w[84]], [q.P_E7, 127 - q.P_FM2_SUS]); p[71] = w[71]; p[84] = w[84]; assert.deepEqual(w, p);
  }
});
await t("a law of the YE's own, turned here: back in the YE it is what was heard (DECAY, ENV AMT of an original's program)", () => {
  const x = ALL[24], f = wire(Y.fileFromYe(x)), o = Y.yeNamed(x.p); f.p[2] += 13; f.p[5] -= 10; const b = Y.yeNamed(Y.yeOfFile(f).p); assert.equal(b.P_DEC, o.P_DEC + 10); assert.equal(b.P_ED_FLT, o.P_ED_FLT - 8); assert.equal(b.P_FM2_ATK, 3);
});
await t("the file is a .lnpsound that today's editor opens, its values as they go", () => {
  for (const x of ALL) { const f = Y.fileFromYe(x), R = F.readSoundFile(wire(Y.FILE([f])), i27); assert.equal(R.sounds.length, 1); assert.deepEqual(R.warnings, []); assert.deepEqual(R.sounds[0].p, [...f.p, ...f.x]); }
});
// the 12 that both firmwares have: Core brought them to 2.6 by hand; the conversion gives the same values (SCALE and the level's trim apart)
if (WY) {
  const { yeUnit } = await import("./ye-unit.mjs"), { makeUnits } = await import("./emu-unit.mjs"), { readInfo, bkWrite } = await import("../js/proto.js"), { SoundEditor } = await import("../js/sound.js"), { LNP, decodeBank, encodeBank, SONG_LAY } = await import("../js/format.js");
  const y = await yeUnit(WY), g = y.ex.x_gp(0), u = await (await makeUnits(WL))(), info = await readInfo(u.rq), se = new SoundEditor(u.rq, info), lay = SONG_LAY[5], b0 = decodeBank(await u.get(LNP.OBJ_SONG0), 0, lay);
  const load = async (user) => { Object.assign(b0[0].v5.pl[0], { on: true, user, e: 12, p: 0 }); await bkWrite(u.rq, LNP.OBJ_SONG0, encodeBank(b0, lay)); u.run(600); return se.dump(0); };
  await t("the 12 that Core brought by hand: the same values", async () => {
    await se.borrow(0); const N = (await se.presetNames(E)).list; let k = 0; for (let i = 0; i < N.length; i++) { const x = ALL.find((a) => a.name.toUpperCase() === N[i]); if (!x) continue; await se.ask(8, [E, i, se.seq()], 1500); const d = await se.dump(0), p = Y.fileFromYe(x).ye.made; k++;
      assert.deepEqual(p.map((v, j) => (v !== d.p[j] && ![8, 26].includes(j) && !(j === 38 && Math.abs(v - d.p[j]) === 1) ? j : -1)).filter((j) => j >= 0), [], N[i]); } assert.equal(k, 12); await se.close();
  });
  await t("a preset of the YE, stored as USER in LIVEnPERF, read back and stored in the YE again: whole", async () => {
    for (const i of [1, 9, 16, 24, 26, 29, 41, 54, 56, 58]) {
      const f = wire(Y.fileFromYe(ALL[i])), was = [...f.p, ...f.x]; await bkWrite(u.rq, F.UP3.OBJ0, F.encodeUpBank3([{ engine: E, np: 72, name: ALL[i].name, kind: 0, p: was }], null)); await load(0); const d = await load(1); assert.equal(d.engine, E);
      const c = F.decodeUpBank3(await u.get(F.UP3.OBJ0))[0]; assert.deepEqual(c.p, was, ALL[i].name + ": the record"); f.p = c.p.slice(0, 72); f.x = c.p.slice(72);
      const b = Y.yeOfFile(f); y.put(g + 2, 15, b.p); assert.deepEqual(y.dump(), { engine: 15, p: ALL[i].p }, ALL[i].name);
      const at = [...Array(24).keys()].map((k) => 72 + k); assert.deepEqual(at.map((k) => d.p[k]), at.map((k) => was[k]), ALL[i].name + ": what it plays");
    }
  });
}
console.log(`ye: ${n} tests OK`); process.exit(0);
