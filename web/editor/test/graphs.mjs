// SPDX-License-Identifier: GPL-3.0-only
// The sound's live pictures (js/graphs.js, gr-*.js): every engine, its defaults, its examples and a sweep of each of its
// 8 values give well-formed pictures; the shared curves behave as the firmware's; a mock canvas takes every picture.
//   node test/graphs.mjs
import { J106_LAW } from "../js/gr-j106.js";
import { asEngine } from "../js/sound.js";
import { voiceName, ownOf } from "../js/graphs.js";
import assert from "node:assert/strict";
import { picture, panels, graphs, paint, ENGINES, ENGINE_NAMES, engineOf } from "../js/graphs.js";
import { svf, cutoffHz, timeMs, lfoHz, FREQS, P, PE0, esyncMs, ladder } from "../js/gr-core.js";

let n = 0;
const ok = (c, m) => { assert.ok(c, m); n++; };

// ---- the shared curves -----------------------------------------------------------------------------------------------
ok(Math.abs(cutoffHz(0) - 30) < 0.01 && Math.abs(cutoffHz(127 << 8) - 16000) < 1, "CUTOFF_HZ 30 Hz .. 16 kHz");
ok(Math.abs(timeMs(0) - 1) < 1e-9 && Math.abs(timeMs(127) - 10000) < 1e-6, "TIME 1 ms .. 10 s");
ok(Math.abs(lfoHz(0) - 0.05) < 1e-9 && Math.abs(lfoHz(127) - 40) < 1e-6, "LFO 0.05 .. 40 Hz");
ok(Math.abs(esyncMs(14 * 128 / 25 + 1, 120) - 500) < 1, "ENV SYNC 1/4 at 120 BPM = 500 ms");
{
  const at = (hz) => FREQS.findIndex((f) => f >= hz);
  const lp = svf("LP", 64 << 8, 0), fc = cutoffHz(64 << 8);
  ok(lp[at(50)] > -1 && lp[at(fc * 8)] < -30, "SVF LP: flat below, 12 dB/oct above");
  ok(Math.abs(lp[at(fc)] + 6) < 1.5, "SVF LP at RES 0 (k = 2): -6 dB at the cutoff");
  const r = svf("LP", 64 << 8, 127);
  ok(Math.max(...r) > 15, "SVF LP at RES 127: a peak of ~1/0.145 (+17 dB)");
  const hp = svf("HP", 64 << 8, 0);
  ok(hp[at(50)] < -30 && hp[at(15000)] > -1, "SVF HP");
  const bp = svf("BP", 64 << 8, 60), i = bp.indexOf(Math.max(...bp));
  ok(Math.abs(FREQS[i] / fc - 1) < 0.1, "SVF BP peaks at the cutoff");
  const l = ladder(1000, 0);
  ok(l[at(8000)] < -60, "ladder 24 dB/oct");
}

// ---- every engine ---------------------------------------------------------------------------------------------------
const base = () => { const p = new Array(PE0 + 8).fill(0); p[P.ATK] = 10; p[P.DEC] = 70; p[P.SUS] = 90; p[P.REL] = 60; p[P.LRATE] = 60; return p; };
const finitePic = (pic, what) => {
  assert.ok(pic && Array.isArray(pic.lines), what + ": a picture");
  for (const l of pic.lines) for (const [x, y] of l.pts) assert.ok(Number.isFinite(x) && Number.isFinite(y) && x >= -1e-6 && x <= 1 + 1e-6 && y >= -0.05 && y <= 1.05, `${what}: point ${x},${y}`);
  for (const b of pic.bars || []) assert.ok([b.x0, b.x1, b.y0, b.y1].every(Number.isFinite), what + ": bar");
  for (const d of pic.dots || []) assert.ok(d.every(Number.isFinite), what + ": dot");
  assert.ok(pic.lines.length || (pic.bars || []).length || (pic.labels || []).length, what + ": something drawn");
  n++;
};
const mock = () => { const calls = []; const ctx = new Proxy({}, { get: (t, k) => (k in t ? t[k] : (...a) => calls.push(k)), set: (t, k, v) => ((t[k] = v), true) }); return { ctx, width: 520, height: 132, calls }; };
const names = Object.keys(ENGINES);
for (const name of names) {
  const eng = ENGINES[name];
  ok(eng.new26 || ENGINE_NAMES.includes(name), name + " has an engine number");
  ok(Array.isArray(eng.defaults) && eng.defaults.length === 8, name + ": its 8 defaults");
  const gl = graphs(name), kinds = [...new Set([...panels(name), ...gl.map((g) => g.id)])];
  if (eng.graphs) for (const g of eng.graphs) ok(g.id && g.title && g.why && [0, 1, 2].includes(g.page ?? 0) && eng.draw && eng.draw[g.id], `${name} ${g.id}: titled, explained, drawn`);
  const sets = [{ what: "defaults", e: eng.defaults, p: {} }, ...(eng.examples || []).map((x) => ({ what: x.name, e: x.e, p: x.p || {} }))];
  for (let k = 0; k < 8; k++) for (const v of [0, 31, 64, 96, 127]) { const e = eng.defaults.slice(); e[k] = v; sets.push({ what: `E${k}=${v}`, e, p: {} }); }
  for (const s of sets) {
    const p = base(); s.e.forEach((v, i) => (p[PE0 + i] = v)); for (const [id, v] of Object.entries(s.p)) p[id] = v;
    for (const kind of kinds) {
      const pic = picture(kind, name, p);
      finitePic(pic, `${name} ${s.what} ${kind}`);
      const m = mock(); paint(m, pic, {}); assert.ok(m.calls.length > 3, `${name} ${kind}: painted`);
    }
    p[P.ED_FLT] = 40; p[P.ED_SHP] = -30;                                // the ghost where the ENV takes it
    for (const kind of kinds) finitePic(picture(kind, name, p), `${name} ${s.what} ${kind} (ENV mod)`);
  }
  // a value of the first page moves the first picture, one of the second the second (where the engine has them)
  const pageOf = [["osc", 1], ["filter", 2], ...gl.filter((g) => g.page && !g.still).map((g) => [g.id, g.page])];
  for (const [kind, pg] of pageOf) {
    const ks = pg === 1 ? [0, 1, 2, 3] : [4, 5, 6, 7];
    if (!kinds.includes(kind) || eng.still === kind) continue;
    const p0 = base(); eng.defaults.forEach((v, i) => (p0[PE0 + i] = v));
    const a = JSON.stringify(picture(kind, name, p0));
    const moved = ks.some((k) => [0, 40, 90, 127].some((v) => { const p = p0.slice(); p[PE0 + k] = v; return JSON.stringify(picture(kind, name, p)) !== a; }));
    ok(moved, `${name}: the ${kind} picture follows its page's values`);
  }
  for (const g of gl) {                                                      // what the editor knows beyond the sound
    const p = base(); eng.defaults.forEach((v, i) => (p[PE0 + i] = v));
    finitePic(picture(g.id, name, p, { data: { fm6Bank: [], samples: {} } }), `${name} ${g.id} (empty data)`);
  }
}
for (const name of names) {                                                  // (UX: a 2 x 2 screen, 2 a panel shown)
  const gl = graphs(name);
  for (const h of [1, 2, "env", "lfo"]) {
    const on = gl.filter((g) => g.home === h && g.main).length;
    ok(on >= 1 && on <= 2, `${name}: panel ${h} shows 1 or 2 (${on})`);
  }
  for (const g of gl.filter((x) => !x.main)) ok(g.trigger && g.trigger.length, `${name} ${g.id}: a hidden one has cells that bring it`);
}
ok(engineOf(0) === "ANALOG" && engineOf("analog") === "ANALOG" && engineOf(1) === null, "engine by number or name");
{
  const p = base(); p[PE0 + 4] = 40; const a = picture("filter", "ANALOG", p); p[PE0 + 4] = 100; const b = picture("filter", "ANALOG", p);
  ok(a.marks[0] < b.marks[0], "ANALOG: CUT moves the cutoff right");
  p[P.ED_FLT] = 40; ok(picture("filter", "ANALOG", p).lines.some((l) => l.ghost), "ENV > FLT: a ghost curve");
  const q = base(); q[P.LPOL] = 1; ok(picture("lfo", "ANALOG", q).lines.at(-1).pts.every(([, y]) => y >= 0.07), "LFO UNI stays above the floor");
  const r = base(); r[P.ATK] = 127; const e1 = picture("env", "ANALOG", r); r[P.ATK] = 0; const e0 = picture("env", "ANALOG", r);
  ok(e1.dots[0][0] > e0.dots[0][0], "ENV: a longer attack reaches its peak later");
}
{                                                                             // (2.6) the slope, an own value: 24 dB falls faster
  const f = (name, s) => { const p = [...base().slice(0, 72), ...new Array(24).fill(0)]; [60, 0, 0, 64, 1, 1, 0, 0].forEach((v, i) => (p[PE0 + i] = v)); p[77] = s; return picture("vcf", name, p).lines.at(-1).pts[110][1]; };
  for (const name of ["J-8", "J-OBX"]) ok(f(name, 1) < f(name, 0), name + ": SLOPE 24 under 12 past the cutoff");
}
{                                                                             // (2.6) the J-106's own times; what each engine makes of the common ids
  const p = base(), at = (a, d, r) => { p[P.ATK] = a; p[P.DEC] = d; p[P.REL] = r; return picture("env", "DCO", p, { law: J106_LAW }).label; };
  ok(/^A 4\.2 MS/.test(at(0, 64, 64)) && /^A 3306 MS/.test(at(127, 64, 64)), "J-106: ATTACK from a loop to 3.3 s");
  let was = 0; for (let v = 0; v < 128; v++) { const m = J106_LAW.fall(v).ms; ok(m >= was, "J-106: a longer DECAY at " + v); was = m; }
  ok(J106_LAW.hz(0) < 0.04 && J106_LAW.hz(127) > 29 && J106_LAW.hz(127) < 31, "J-106: RATE 0.04 to 30 Hz");
  p[P.LFADE] = 60; ok(/DELAY$/.test(picture("lfo", "DCO", p, { law: J106_LAW }).label) && /FADE$/.test(picture("lfo", "DCO", p).label), "J-106: DELAY, the others FADE");
  const q = { id: 7, min: -64, max: 63, label: "SHP" }, gone = (e, id) => { const x = asEngine(e, id, q); return x.max <= x.min; };
  ok(gone("J-CZ1", 7) && gone("J-8", 7) && gone("J-OBX", 7) && gone("J-DX7", 59) && [5, 7, 14, 15].every((i) => gone("J-B3", i) && gone("J-FISA", i)), "2.6: a place an engine has no use for is not shown");
  ok(asEngine("J-MINI", 7, q) === q && asEngine("J-8", 15, q).names.length === 3 && asEngine("J-DX7", 2, q).mid === 64 && asEngine("J-CZ1", 5, q).label === "DCW", "2.6: the others as the engine says them");
  { const v = base(), g = (off) => picture("alg", "FM6", v, { vals: { off } }).boxes.map((b) => b.ghost); v[PE0 + 7] = 1; ok(!g(0)[1] && g(2)[1] && !g(2)[0], "J-DX7: an operator turned off is faint in ALGORITHM"); }
  ok(voiceName(1) === "F2 GLASS BELL" && voiceName(8, { fm6Bank: [null] }) === "B1 EMPTY", "J-DX7: PATCH by its voice's name");
}
{                                                                             // (QW-26-5) the oscillator 3 and the line 2 that 2.6 has of their own
  const p = [...base().slice(0, 72), ...new Array(24).fill(0)], pic = (k, e, nm) => picture(k, e, p, { vals: ownOf(nm, p) });
  [0, 2, 8, 100, 90, 84, 0, 0].forEach((v, i) => (p[PE0 + i] = v)); const w3 = (v) => { p[72] = v; return pic("oscs", "LADDER", "J-MINI").labels.map((l) => l.text).find((x) => /^3 /.test(x)); };
  ok(w3(0) === "3 SAW-12" && w3(6) === "3 SQR" && w3(11) === "3 PLS+7", "J-MINI: WAV3 as its cell says: " + w3(0));
  [0, 0, 16, 84, 2, 0, 0, 0].forEach((v, i) => (p[PE0 + i] = v)); p[72] = 4; p[73] = 12; p[74] = 70; p[86] = 127;
  ok(/MIX \+12 2 CT/.test(pic("out", "PHASE", "J-CZ1").label), "J-CZ1: line 2 an octave up");
}
const missing = ENGINE_NAMES.filter((x) => x !== "-" && !ENGINES[x]);
console.log(`graphs ok (${n} checks, ${names.length} engines${missing.length ? "; not drawn yet: " + missing.join(" ") : ""})`);
