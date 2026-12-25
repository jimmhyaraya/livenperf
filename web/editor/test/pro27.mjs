// SPDX-License-Identifier: GPL-3.0-only
// J-PRO's own values as 2.7 keeps them in a USER record: packed (js/xpack.js, from the firmware's lnp_xpack.h).
//   node pro27.mjs                      by the spec's words, and records that 2.6 stored (tests/lnp_xpack_r26.h of the firmware)
//   node pro27.mjs 2.7.wasm (or 2.8's)   and the real firmware: a USER written by the editor loads with its values, and what it packs is read the same
import assert from "node:assert/strict";
import * as S from "../js/soundfile.js"; import { XPK } from "../js/xpack.js"; import { newKind } from "../js/jpro27.js";
const [W27, W26] = process.argv.slice(2); let n = 0; const t = async (name, f) => { await f(); n++; console.log("ok -", name); };
const E = 13, L = XPK["J-PRO"], AT = [25, 26, 27, 29, 30, 31, 32, 49, 50, 51, 52, 40, 0, 39, 58], DEF = { 0: 104, 29: 16, 30: 2, 32: 64 };   // (ROOT SCALE QUANT SLEN SDIV SSWING SGATE CHORD TFLT STRUM VLEAD MUTE LEVEL PAN FTYPE)
let seed = 27; const rnd = (a, b) => a + (seed = (seed * 1664525 + 1013904223) >>> 0) % (b - a + 1);
const i27 = { nengines: 30, pcount: 72, pe0: 64, engines: Array.from({ length: 30 }, (_, i) => (i === E ? "J-PRO" : [3, 6, 19].includes(i) ? "-" : "E" + i)) }, i26 = { ...i27, engines: i27.engines.map((x, i) => (i === 3 ? "CHIP" : x)) };
const sound = (f) => { const p = Array.from({ length: 96 }, (_, i) => (i === 63 ? rnd(-8192, 8191) : i < 72 ? (i % 3 ? rnd(0, 63) : rnd(-60, 60)) : 0)); p[42] = rnd(0, 2); for (const i of AT) p[i] = DEF[i] || 0; L.forEach(([k, , min, max, def, y, ymax]) => { p[72 + k] = f(k, min, max, def); if (y) p[72 + y] = p[72 + k] === max ? f(y, 0, ymax, 0) : 0; }); return p; };
const own = (p) => L.flatMap(([k, , , , , y]) => [p[72 + k], ...(y ? [p[72 + y]] : [])]);
const bank = (l) => S.encodeUpBank3(Array.from({ length: 42 }, (_, i) => l[i] || null), null), rec = (p, kind = 3) => ({ engine: E, np: 72, name: "TEST", kind, p, seq: null }), at = (b, k) => b.subarray(4 + 90 * k, 94 + 90 * k);
// records as 2.6 (6a7dcd53) stored them, and the 96 values it read (R26, V26: two of the eight)
const R26 = [[165,3,13,72,82,50,54,32,51,0,0,0,0,0,0,0,132,24,76,89,23,49,21,242,40,250,253,84,4,62,103,200,237,254,74,14,5,2,78,62,7,1,0,200,1,0,248,0,0,0,0,108,18,11,28,2,38,247,76,0,2,0,79,1,14,3,34,0,95,37,79,3,19,55,83,74,0,0,9,0,1,78,0,3,29,111,24,4,32,77],
  [165,3,13,72,82,50,54,32,53,0,0,0,0,0,0,0,134,228,120,118,92,88,27,30,45,222,24,26,1,74,20,246,5,224,69,15,1,4,88,27,35,1,0,31,1,0,239,0,0,0,0,79,101,105,96,0,24,241,90,1,0,1,122,0,5,5,123,0,22,81,87,0,29,92,59,122,0,0,7,1,0,145,0,0,8,2,26,2,1,93]];
const V26 = [[76,89,23,49,21,-14,40,-6,-3,84,4,62,103,-56,-19,-2,74,14,5,2,78,62,7,1,0,0,0,0,-8,16,2,0,64,108,18,11,28,2,38,-9,0,0,2,0,79,1,14,3,34,0,0,0,0,3,19,55,83,74,0,0,9,0,1,6222,0,3,29,111,24,4,32,77,-56,1,0,0,0,0,0,0,95,37,79,76,0,0,0,0,0,0,0,0,0,0,0,0],
  [120,118,92,88,27,30,45,-34,24,26,1,74,20,-10,5,-32,69,15,1,4,88,27,35,1,0,0,0,0,-17,16,2,0,64,79,101,105,96,0,24,-15,0,1,0,1,122,0,5,5,123,0,0,0,0,0,29,92,59,122,0,0,7,1,0,-7023,0,0,8,2,26,2,1,93,31,1,0,0,0,0,0,0,22,81,87,90,0,0,0,0,0,0,0,0,0,0,0,0]];

await t("the bits where the spec says; each sound read back the same, at its ends and 2000 at random", () => {
  for (let i = 0; i < 2000; i++) {
    const p = sound((k, min, max) => (i === 0 ? min : i === 1 || (k === 8 && i % 3 === 0) ? max : rnd(min, max))); if (i === 0) p[72 + 2] = 1;
    const b = bank([rec(p)]), r = at(b, 0), want = new Uint8Array(15); let o = 0;
    for (const [k, bits, min] of L) for (let j = 0; j < bits; j++, o++) if ((k === 8 ? p[80] + p[90] : p[72 + k] - min) >> j & 1) want[o >> 3] |= 1 << (o & 7);
    assert.equal(r[16], 0xC3); assert.deepEqual(AT.map((id) => r[18 + id]), [...want]); const d = S.decodeUpBank3(b)[0]; assert.deepEqual(d.p, p); assert.deepEqual([d.kind, d.own, d.pk, !!d.newer], [3, true, true, false]);
  }
});
await t("the frozen form (a141198c): 119 bits (after 2.7: two at the end), F-ATTACK and ATK+ as one number from bit 9, CUT+ the last 7; ATK+ alone asks for it, and counts only over a 127", () => {
  assert.equal(L.reduce((s, r) => s + r[1], 0), 119); const bit = (r, at, n) => Array.from({ length: n }, (_, i) => (r[18 + AT[(at + i) >> 3]] >> ((at + i) & 7) & 1) << i).reduce((a, b) => a | b);
  const p = sound((k, min, max, def) => def), q = (f, c = 0) => { const x = p.slice(); x[80] = Math.min(f, 127); x[90] = Math.max(f - 127, 0); x[89] = c; return x; };
  for (let f = 0; f <= 154; f++) { const b = bank([rec(q(f))]), r = at(b, 0), d = S.decodeUpBank3(b)[0]; assert.equal(r[16], f > 127 ? 0xC3 : 0x83, "ATTACK " + f); if (f > 127) assert.equal(bit(r, 9, 8), f); assert.deepEqual([d.p[80], d.p[90]], [Math.min(f, 127), Math.max(f - 127, 0)]); }
  for (let c = 1; c <= 80; c++) { const b = bank([rec(q(154, c))]); assert.equal(bit(at(b, 0), 110, 7), c); assert.equal(S.decodeUpBank3(b)[0].p[89], c); }
  const x = q(60, 3); x[90] = 9; assert.deepEqual([...S.decodeUpBank3(bank([rec(x)]))[0].p.slice(80, 91)].filter((_, i) => i === 0 || i === 10), [60, 0]);
  const b = bank([rec(q(154))]); for (let i = 9; i < 17; i++) at(b, 0)[18 + AT[i >> 3]] |= 1 << (i & 7); const d = S.decodeUpBank3(b)[0]; assert.deepEqual([d.p[80], d.p[90]], [127, 27], "damaged: in range");
  assert.deepEqual([S.fit26(E, q(154), i26)[80], S.fit26(E, q(154), i26)[90]], [127, 0]); assert.equal(S.fit26(E, q(154), i27)[90], 27);
});
await t("what 2.6 stored: its values, the new ones at 0; and one with nothing of 2.7's is written as 2.6 does", () => {
  const b = bank([]); R26.forEach((x, i) => b.set(x, 4 + 90 * i)); const d = S.decodeUpBank3(b);
  R26.forEach((x, i) => { const w = V26[i].slice(); for (const id of [39, 40]) w[id] = 0; w[0] = 104; const g = d[i].p.slice(); g[0] = 104; for (const id of [39, 40]) g[id] = 0; assert.deepEqual(g, w); assert.equal(d[i].pk, undefined); assert.equal(at(bank([null, null, d[i]]), 2)[16], x[16]); });
});
await t("packed: on a 2.6 it is a newer firmware's, kept byte for byte and left out of what is written; its own ones stay", () => {
  const b = bank([rec(sound((k, a, z) => rnd(a, z)))]); b.set(R26[0], 4 + 90); const d = S.decodeUpBank3(b);
  assert.deepEqual(S.recsFor(i26, d).slice(0, 2).map((r) => !!r.newer), [true, false]); assert.deepEqual(S.recsFor(i27, d).slice(0, 2).map((r) => !!r.newer), [false, false]);
  assert.deepEqual([...bank(S.recsFor(i26, d))], [...b]); assert.deepEqual(S.withoutNewer(b, 0, i26).left, ["U01 TEST"]); assert.equal(S.withoutNewer(b, 0, i27).left.length, 0); assert.equal(S.withoutNewer(b, 0).left.length, 2);
  for (const bad of [[0x43, E], [0xC3, 0], [0xC9, E]]) { const c = b.slice(); c[4 + 16] = bad[0]; c[4 + 2] = bad[1]; assert.ok(S.decodeUpBank3(c)[0].newer, bad.join()); }
});
await t("a .lnpsound: from 2.7 to 2.7 whole; of 2.6, as it is; to a 2.6, without what it has not, and said", () => {
  const p = sound((k, a, z) => rnd(a, z)), f = S.soundFile([rec(p)].map((r) => ({ ...r, kind: 1 })), i27); assert.deepEqual(S.readSoundFile(f, i27).sounds[0].p, p);
  const o = structuredClone(f); o.sounds[0].x = V26[0].slice(72); assert.deepEqual(S.readSoundFile(o, i27).sounds[0].p.slice(72), V26[0].slice(72));
  const r = S.readSoundFile(f, i26); assert.ok(r.warnings.some(([k]) => k === "soundNewerParams")); assert.equal(at(bank([{ ...rec(r.sounds[0].p) }]), 0)[16], 0x83); assert.deepEqual([0, 1, 8, 9, 10, 11].map((k) => r.sounds[0].p[72 + k]), [0, 1, 8, 9, 10, 11].map((k) => p[72 + k]));
});
if (W27) {
  const { makeUnits } = await import("./emu-unit.mjs"), { readInfo, bkWrite, bkRead, bkList } = await import("../js/proto.js"), { SoundEditor } = await import("../js/sound.js"), { LNP, decodeBank, encodeBank, SONG_LAY } = await import("../js/format.js");
  const u = await (await makeUnits(W27))(), info = await readInfo(u.rq), se = new SoundEditor(u.rq, info), lay = SONG_LAY[5], b0 = decodeBank(await u.get(LNP.OBJ_SONG0), 0, lay);
  const load = async (user) => { Object.assign(b0[0].v5.pl[0], { on: true, user, e: 12, p: 0 }); await bkWrite(u.rq, LNP.OBJ_SONG0, encodeBank(b0, lay)); u.run(600); return se.dump(0); };
  await t("real 2.7: its own values, by name and range, are the list's", async () => {
    await se.borrow(0); await se.ask(8, [E, 0, se.seq()], 1500); await se.describe(E, [...L.map(([k]) => 72 + k), 90]);
    for (const [k, , min, max, def] of [...L.filter((r) => r[0] !== 19 || info.rel % 100 >= 28), ...L.filter((r) => r[5]).map((r) => [r[5], 0, 0, r[6], 0])]) { const q = se.descs.get(`${E}:${72 + k}`); assert.ok(q && q.label !== "-", "P_X" + k); assert.deepEqual([q.min, q.max, q.def], [min, max, def], "P_X" + k); }
  });
  await t("real 2.7: a USER the editor packs loads with every value; one that 2.6 stored, too", async () => {
    for (let i = 0; i < 12; i++) { const p = sound((k, a, z) => (k === 19 && info.rel % 100 < 28 ? 0 : i === 0 ? a : i === 1 || (k === 8 && i % 2) ? z : rnd(a, z))), b = bank([rec(p)]); if (i === 11) b.set(R26[0], 4);
      await bkWrite(u.rq, S.UP3.OBJ0, b); await load(0); const d = await load(1); assert.equal(d.engine, E); const w = S.decodeUpBank3(b)[0].p; if (info.rel % 100 >= 28) newKind(w);   /* (after 2.7 the unit makes each the original's kind as it comes) */ assert.deepEqual([...own(d.p), ...d.p.slice(64, 72)], [...own(w), ...w.slice(64, 72).map((v, j) => Math.max(0, Math.min(v, [3, 3, 36, 127, 127, 5, 127, 127][j])))], "sound " + i);
      assert.deepEqual([...await bkRead(u.rq, (await bkList(u.rq)).find((x) => x.id === S.UP3.OBJ0))], [...b]); }
  });
}
console.log(`pro27: ${n} tests OK`); process.exit(0);
