// SPDX-License-Identifier: GPL-3.0-only
// J-PRO's panel on 2.7 (js/jpro27.js): the original's switches over the sound's values.
//   node jpro27.mjs [2.7.wasm]     what each group says and sets; and with the firmware: it keeps every value the panel sets
import assert from "node:assert/strict"; import { SW, DIAL, ROWS, lfoWord, setWave, picture, panelText, unitText } from "../js/jpro27.js"; import { XPK } from "../js/xpack.js"; import { picture as pic } from "../js/graphs.js";
const W = process.argv[2]; let seed = 7, n = 0; const r = (a, b) => a + (seed = (seed * 1664525 + 1013904223) >>> 0) % (b - a + 1), t = async (w, f) => { await f(); n++; console.log("ok -", w); };
const snd = () => { const p = Array(96).fill(0); p[10] = r(0, 4); [3, 3, 36, 127, 127, 5, 127, 127].forEach((m, i) => { p[64 + i] = r(0, m); }); for (const [k, , a, b] of XPK["J-PRO"]) p[72 + k] = r(0, 2) ? r(a, b) : 0; p[90] = p[80] === 127 ? r(0, 27) : 0; p[85] = r(0, 48) | r(0, 1) << 6; if (p[77]) p[77] |= 8; return p; };
const inRange = (p) => XPK["J-PRO"].every(([k, , a, b, , y, z]) => p[72 + k] >= a && p[72 + k] <= b && (!y || (p[72 + y] >= 0 && p[72 + y] <= z))), full = (g) => (1 << SW[g].n.length) - 1;
await t("every group: what is set is what it says after, nothing out of range, the others as they were", () => {
  for (let i = 0; i < 4000; i++) for (const g of Object.keys(SW)) {
    const p = snd(), m = r(0, full(g)), was = Object.fromEntries(Object.keys(SW).map((k) => [k, SW[k].get(p)])); SW[g].set(p, m);
    if (g !== "wb" || m) assert.equal(SW[g].get(p), m, g); assert.ok(inRange(p), g);
    for (const k of Object.keys(SW)) if (k !== g && !(g === "wmF" && k === "wmR") && !(g === "wmR" && k === "wmF")) assert.equal(SW[k].get(p), was[k], g + " moved " + k);
  }
});
await t("the dials: each place, both ways; a sound of 2.6: A full, both widths square, the cutoff its own", () => {
  for (const [k, d] of Object.entries(DIAL)) for (let v = k === "pwb" ? 1 : d.min || 0; v <= d.max; v++) { const p = snd(); d.set(p, v); assert.equal(d.get(p), v, k); assert.ok(inRange(p)); }
  const p = Array(96).fill(0); p[70] = 90; assert.deepEqual(["mixa", "pwa", "pwb", "cut", "frqa"].map((k) => DIAL[k].get(p)), [127, 64, 64, 90, 0]);
  const at = (c, n) => { p[70] = c; p[89] = n; return DIAL.cut.get(p); }; assert.deepEqual([at(127, 40), at(127, 41), at(0, 41), at(0, 80), at(0, 40), at(0, 0), at(64, 20), at(64, 60)], [167, 127, -1, -40, 0, 0, 64, 64]);   // (the steps count only at the ends)
  p[80] = 127; p[90] = 27; assert.equal(DIAL.fatk.get(p), 154); p[80] = 100; assert.equal(DIAL.fatk.get(p), 100);
});
await t("what a knob says is what the unit says (a141198c, param_format and lnp_panel_val: every value compared once in C)", () => {
  const q = (fmt, min, max) => ({ fmt, min, max, names: [], unit: "" }); assert.deepEqual([-40, 0, 90, 127, 166, 167].map(DIAL.cut.text), ["0.0", "1.9", "6.2", "8.0", "9.9", "10"]); assert.deepEqual([0, 127, 154].map(DIAL.fatk.text), ["0.0", "8.2", "10"]);
  assert.deepEqual([-64, -10, 0, 20, 63].map((v) => panelText(q(2, -64, 63), v)), ["-10", "-1.5", "0.0", "3.1", "10"]); assert.deepEqual([0, 64, 127].map((v) => panelText(q(1, 0, 127), v)), ["0.0", "5.0", "10"]); assert.equal(panelText(q(0, 0, 36), 12), "12");
  assert.deepEqual([[3, 0, 127, 0], [3, 0, 127, 127], [1, 0, 127, 90], [2, -64, 63, -20], [6, 0, 127, 0], [6, 0, 127, 104], [15, -64, 63, 0], [4, 0, 127, 0]].map(([f, a, b, v]) => unitText(q(f, a, b), v)), ["1.0 ms", "10.0 s", "71 %", "-31 %", "OFF", "-4.0 dB", "OPEN", ".050 Hz"]);
});
await t("LFO > WAVE and SHAPE say one thing", () => { const p = Array(96).fill(0); assert.equal(lfoWord(p), null); SW.shape.set(p, 5); assert.equal(lfoWord(p).word, "SAW+SQR"); SW.shape.set(p, 0); assert.equal(lfoWord(p).word, "OFF"); SW.shape.set(p, 2); assert.equal(lfoWord(p).wave, 1); setWave(p, 4); assert.equal(lfoWord(p), null); assert.equal(p[10], 4); });
await t("the pictures follow: DEST's wires, the shapes", () => {
  const p = Array(96).fill(0); p[68] = 60; p[70] = 80; SW.dst.set(p, 0); const at = (m) => { SW.dst.set(p, m); return pic("route", "POLYMOD", p, { vals: picture(p) }).boxes.filter((b) => !b.ghost).map((b) => b.text); };
  assert.deepEqual(at(1), ["ENV", "A FREQ"]); p[78] = 40; assert.deepEqual(at(6), ["ENV", "B", "A PW", "FILTER"]); assert.deepEqual(at(0), []);
  for (const k of ["osc", "route", "sweep", "filter"]) for (let i = 0; i < 60; i++) { const q = snd(), x = pic(k, "POLYMOD", q, { vals: picture(q) }); assert.ok(x && x.label && !/NaN|undefined/.test(x.label) && x.lines.every((l) => l.pts.every(([a, b]) => Number.isFinite(a) && Number.isFinite(b))), k + " " + (x && x.label)); }
  SW.shape.set(p, 5); assert.match(pic("lfo", "POLYMOD", p, { vals: picture(p) }).label, /^SAW\+SQR/);
  for (let m = 1; m < 8; m++) for (const u of [0, 1]) { const q = Array(96).fill(0); q[9] = 60; q[62] = u; SW.shape.set(q, m); const x = pic("lfo", "POLYMOD", q, { vals: picture(q) }), l = x.lines.at(-1).pts.map((a) => a[1]), z = 0.08 + 0.84 / 3; assert.ok(l.every((v) => v >= 0.0799 && v <= 0.9201), "LFO " + m); if (!u && !(m & 2)) assert.ok(Math.min(...l) >= z - 1e-6 && Math.max(...l) > 0.9, "up from the note " + m); }
});
if (W) {
  const { makeUnits } = await import("./emu-unit.mjs"), { readInfo } = await import("../js/proto.js"), { SoundEditor } = await import("../js/sound.js"), u = await (await makeUnits(W))(), info = await readInfo(u.rq), se = new SoundEditor(u.rq, info); await se.borrow(0);
  await t("real 2.7: a sound of 2.6's, 120 changes on the panel, one value at a time: the unit has them all", async () => {
    const d = { kind: 1, engine: 13, preset: 0, np: info.pcount, p: (await (async () => { await se.ask(8, [13, 0, se.seq()], 1500); return se.dump(0); })()).p.slice() };
    const clock = setInterval(() => u.run(20), 20);              // (the unit's own time goes on: 250 ms is what it takes a repeat for an echo)
    for (let i = 0; i < 120; i++) { const p = d.p.slice(), keys = [...Object.keys(SW).filter((g) => g !== "rel" || info.rel % 100 >= 28), ...Object.keys(DIAL)], k = keys[r(0, keys.length - 1)]; SW[k] ? SW[k].set(p, r(0, full(k))) : DIAL[k].set(p, r(DIAL[k].min || 1, DIAL[k].max));
      for (let j = 0; j < 96; j++) if (p[j] !== d.p[j]) { d.p[j] = p[j]; await se.set(d, j, p[j]); }
      assert.deepEqual(d.p, p, k + ": as confirmed"); }
    clearInterval(clock); const now = (await se.dump(0)).p; assert.deepEqual([10, 13, 14, 15, ...Array.from({ length: 32 }, (_, i) => 64 + i)].map((i) => now[i]), [10, 13, 14, 15, ...Array.from({ length: 32 }, (_, i) => 64 + i)].map((i) => d.p[i]));
  });
}
assert.ok(ROWS.osc.length === 3); console.log(`jpro27: ${n} tests OK`); process.exit(0);
