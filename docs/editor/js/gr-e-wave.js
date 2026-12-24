// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// WAVE's own pictures (eng_wave.c, wave_tables.h, tools/gen_wavetables.py). An 8-bit wavetable read at POS (the two
// frames around it crossfaded), a second table TAB2 at the same position mixed in by VECT, MOVE a circle round
// (POS, VECT), then the 4-pole ladder (lad4) at CUT / RES. What a musician needs to see:
//   table   the two tables as stacked frames, the frame that sounds at POS, how far ENV / LFO / MOVE push it (EDIT 1)
//   vector  the vector field: position across, the mix of the two tables up, MOVE's circle (EDIT 2)
//   filter  the mix's harmonics at C4 and the ladder's curve over them: what CUT and RES keep (EDIT 2)
//   out     one cycle of what sounds: the mix through the ladder, MOVE's reach as ghosts (EDIT 2)
// The common ENV (the amplitude and POS's sweep) and LFO (LFO > SHP moves POS) stay: both shape this engine.
import { P, FS, clamp, frac, sampleWave, cutoffHz, fmtHz, freqX, FREQS, RESP_N, dbY, NOTE16_C4, noteHz } from "./gr-core.js?v=098925ef";

const F0 = noteHz(NOTE16_C4);
const NAMES = ["BASIC", "RESO", "PWM", "SYNC", "VOCAL", "ORGAN", "BELL", "DIGI"];
const LEN = 128, H = 24, POSQ = 127 << 8;
const pct = (v) => Math.round((v * 100) / 127) + "%";
const sgn = (v) => (v > 0 ? "+" : "") + v;
const envQ = (m) => Math.trunc(32767 * (m.env || 0));                       // m->envq15

// ---- the tables: gen_wavetables.py's recipes, the same signed 8-bit frames ------------------------------------------
const fromHarm = (amp, ph = null) => Array.from({ length: LEN }, (_, i) => {
  const x = (2 * Math.PI * i) / LEN; let s = 0;
  amp.forEach((a, n) => { if (n && a) s += a * Math.sin(n * x + (ph ? ph[n] : 0)); });
  return s;
});
function bandLimit(c) {
  const amp = new Array(H + 1).fill(0), ph = new Array(H + 1).fill(0);
  for (let n = 1; n <= H; n++) {
    let re = 0, im = 0;
    c.forEach((v, i) => { re += v * Math.cos((2 * Math.PI * n * i) / LEN); im += v * Math.sin((2 * Math.PI * n * i) / LEN); });
    amp[n] = (2 * Math.hypot(re, im)) / LEN; ph[n] = Math.atan2(re, im);
  }
  return fromHarm(amp, ph);
}
const pulseC = (w) => bandLimit(Array.from({ length: LEN }, (_, i) => (i < w * LEN ? 1 : -w / (1 - w))));
const harm = (f) => Array.from({ length: H + 1 }, (_, n) => (n ? f(n) : 0));
const VOWELS = { A: [730, 1090, 2440], E: [530, 1840, 2480], I: [270, 2290, 3010], O: [570, 840, 2410], U: [300, 870, 2240] };
const RECIPES = [
  (t, f) => {                                                                // BASIC: sine .. pulse 12 %
    if (f === 0) return fromHarm(harm((n) => (n === 1 ? 1 : 0)));
    if (f >= 6) return pulseC(f === 6 ? 0.25 : 0.125);
    const triH = (n) => (n % 2 ? ((8 / Math.PI ** 2) * (-1) ** ((n - 1) / 2)) / n ** 2 : 0), sawH = (n) => 1 / n, sqH = (n) => (n % 2 ? 1 / n : 0);
    const [x, y, k] = { 1: [triH, null, 0], 2: [triH, sawH, 0.5], 3: [sawH, null, 0], 4: [sawH, sqH, 0.5], 5: [sqH, null, 0] }[f];
    return fromHarm(harm((n) => (1 - k) * x(n) + (y ? k * y(n) : 0)));
  },
  (t) => fromHarm(harm((n) => 0.25 / n + Math.exp(-(((n - (2 + t * 20)) / 1.4) ** 2)))),   // RESO
  (t) => pulseC(0.5 - t * 0.44),                                             // PWM
  (t) => bandLimit(Array.from({ length: LEN }, (_, i) => 2 * frac((i / LEN) * (1 + t * 3.5)) - 1)),   // SYNC
  (t, f) => {                                                                // VOCAL
    const seq = [["A", "A", 0], ["A", "E", 0.5], ["E", "E", 0], ["E", "I", 0.5], ["I", "I", 0], ["O", "O", 0], ["U", "U", 0], ["U", "U", 0]];
    const [v0, v1, k] = seq[f], fmt = [0, 1, 2].map((j) => VOWELS[v0][j] * (1 - k) + VOWELS[v1][j] * k), f0 = f < 7 ? 180 : 150;
    return fromHarm(harm((n) => fmt.reduce((a, fm, j) => a + [1, 0.7, 0.35][j] * Math.exp(-(((n * f0 - fm) / [90, 120, 160][j]) ** 2)), 0) + 0.04 / n));
  },
  (t, f) => {                                                                // ORGAN
    const regs = [{ 1: 1 }, { 1: 1, 2: 0.7 }, { 1: 1, 3: 0.7 }, { 1: 1, 2: 0.7, 3: 0.7 }, { 1: 1, 2: 0.7, 4: 0.6, 8: 0.4 },
      { 1: 0.8, 3: 0.8, 5: 0.6, 7: 0.4 }, { 1: 1, 2: 0.8, 3: 0.8, 4: 0.7, 6: 0.6, 8: 0.6 }, { 2: 1, 3: 0.8, 4: 0.8, 6: 0.7, 8: 0.7, 12: 0.5, 16: 0.4 }];
    return fromHarm(harm((n) => regs[f][n] || 0));
  },
  (t, f) => {                                                                // BELL
    const a = harm((n) => (n === 1 ? 1 : 0)), g = [[5, 9], [6, 11], [7, 13], [9, 15], [11, 17], [13, 19], [15, 21], [17, 23]][f];
    for (const n of g) { a[n] = 0.8; a[n - 1] = a[n + 1] = 0.3; }
    a[3] = 0.4 * (1 - t);
    return fromHarm(a);
  },
];
// DIGI's frames come from Python's seeded random spectra: the real frames (wave_tables.h), every other sample
const DIGI = ["Dk7/MTTN/9msHQokfiIZDYWnqoQFCwJV+d37lcPrrADysgHPzDMBJ1Tj9tyC3ufze1lWfPv1/qsHIwVrPRVUAA==",
  "vPjW/UTa2g7/HAvtAxoa/hYT/TYI9kT6DD7bJz/aJwrpU/3UG/wiHL/kHiD2xNQGN/GX6gsNFI7DRfD01508Jg==",
  "GDO/qea14TDQtPneAUD/BjG5hfMX58jC6fPSD2tB9P8H8hgv8t/y1O0yLkde++hLQyIg6vv+keJ/F9QoBPpBFw==",
  "STHG1f7dv6q5AjE2Ivbi8xIV8v0ZBCxdCNDk0wEw+iFdIz1N2wBAyLXz7EBLudEhClE/pNtBAOrIgcv2xQAoEg==",
  "8s7hxt4AyfYi8hcV7iUF0gsS7uEAJ9LINuzLNQEPXfUcf/LkWhzYCDIJ1goS2Pnv6TPz5VwT3TAG7ADW/gHC7w==",
  "04mxMVYW3Or8zckNBMC5zvElFfwqHeQRJtPJ8973S1IzNDUqBM/X+PMRWXBA6s8fNesNT+OBzhYXHB43ReGRyg==",
  "Dj4cFyMDAiz8jqIaKPclR/rmKxrZ3cy1EUvfm8rR1Qvoswo88QlM5pP2MAYVHuoFO/arye7/Hic1ZFIQHjLjvA==",
  "5/T+YTzN+dfoOs7WGP5nXCBc9eFJFjFE3/Uf67XPBf5FN6wDE6UW+pLqzNE1C+PK8kwiLBi6DQWu/vnbC/zx5A=="];
const b64 = (s) => Array.from(atob(s), (c) => { const v = c.charCodeAt(0); return v > 127 ? v - 256 : v; });
const WT = [];
function frame(k, f) {                                                       // signed 8-bit, as wave_tables.h
  WT[k] = WT[k] || [];
  if (!WT[k][f]) {
    if (k === 7) WT[k][f] = b64(DIGI[f]);
    else {
      const c = RECIPES[k](f / 7, f), mu = c.reduce((a, v) => a + v, 0) / c.length, d = c.map((v) => v - mu);
      const pk = Math.max(...d.map(Math.abs)) || 1;
      WT[k][f] = d.map((v) => clamp(Math.round((v * 127) / pk), -127, 127));
    }
  }
  return WT[k][f];
}
const rd = (fr, ph) => { const L = fr.length, u = frac(ph) * L, i = Math.floor(u), j = (i + 1) % L, t = u - i; return fr[i] + (fr[j] - fr[i]) * t; };
// wt_at + wt_read: table k at pos (Q8 of 0..127): the two frames around it crossfaded; a function of the phase, -1..1
function wtAt(k, pos) {
  const q = Math.trunc((clamp(pos, 0, POSQ) * 7) / 127);
  let f = q >> 8, x = (q & 255) / 256;
  if (f >= 7) { f = 6; x = 1; }
  const a = frame(k & 7, f), b = frame(k & 7, f + 1);
  return (ph) => (rd(a, ph) * (1 - x) + rd(b, ph) * x) / 128;
}

// ---- the render's arithmetic -----------------------------------------------------------------------------------------
const vals = (e) => [clamp(e[0] | 0, 0, 7), clamp(e[1] | 0, 0, 127), clamp(e[2] | 0, -64, 63), clamp(e[3] | 0, 0, 7),
  clamp(e[4] | 0, 0, 127), clamp(e[5] | 0, 0, 127), clamp(e[6] | 0, 0, 127), clamp(e[7] | 0, 0, 127)];
const posOf = (e, m) => (e[1] << 8) + (m.shape - (64 << 8)) + ((envQ(m) * e[2]) >> 6);   // Q8, unclamped
const vxOf = (v8) => Math.min(1, (clamp(v8, 0, POSQ) * 258) / 256 / 32767);              // TAB2's share, 0..1
const moveHz = (r) => (r ? ((r * r + 400) * 12 * FS) / 4294967296 : 0);
const cutOf = (e, m) => (e[6] << 8) + m.cutoff;                                            // (key tracking: 0 at C4)
const resK = (r) => Math.trunc((r * 16300) / 127) / 4096;                                  // lad4's feedback
const hzTxt = (h) => (h < 1 ? h.toFixed(2) : h.toFixed(1)) + " HZ";
// lad4 at the frequency f: four TPT one-poles at g = SVF_G(cut), fed back by k (the analog prototype at tan(pi f / FS))
function g4(cut) {
  const c = clamp(cut, 0, POSQ), i = c >> 8, g = (k) => Math.tan(Math.PI * Math.min(30 * Math.pow(16000 / 30, k / 127), 0.45 * FS) / FS);
  return i < 127 ? g(i) + (g(i + 1) - g(i)) * ((c & 255) / 256) : g(127);
}
function lad(f, g, k) {                                                       // complex gain [re, im]
  const w = Math.tan((Math.PI * Math.min(f, FS * 0.499)) / FS) / g, d = 1 + w * w, pr = 1 / d, pi = -w / d;
  let hr = 1, hi = 0;
  for (let s = 0; s < 4; s++) { const r = hr * pr - hi * pi; hi = hr * pi + hi * pr; hr = r; }
  const dr = 1 + k * hr, di = k * hi, dd = dr * dr + di * di;
  return [(hr * dr + hi * di) / dd, (hi * dr - hr * di) / dd];
}
// the mix's harmonics at C4: [n, re, im] of the cycle f
function harmonics(f) {
  const xs = Array.from({ length: LEN }, (_, i) => f(i / LEN)), out = [];
  for (let n = 1; n <= H; n++) {
    let re = 0, im = 0;
    xs.forEach((v, i) => { re += v * Math.cos((2 * Math.PI * n * i) / LEN); im -= v * Math.sin((2 * Math.PI * n * i) / LEN); });
    out.push([n, (2 / LEN) * re, (2 / LEN) * im]);
  }
  return out;
}
// the vector at (POS + dp, VECT + dv): the cycle that sounds before the filter
function mixAt(e, m, dp = 0, dv = 0) {
  const pos = posOf(e, m) + (dp << 8), vx = vxOf((e[4] + dv) << 8), a = wtAt(e[0], pos), b = wtAt(e[3], pos);
  return (ph) => a(ph) * (1 - vx) + b(ph) * vx;
}
// where POS can go: the ENV's peak, the LFO > SHP depth, MOVE's +-40 (Q8)
function reach(e, m, ctx) {
  const pos = posOf(e, m), env = m.env ? 0 : (32767 * e[2]) >> 6, lfo = Math.abs((32767 * ((ctx.p || [])[P.LD_SHP] | 0)) >> 7), mv = e[5] ? 40 << 8 : 0;
  const lo = Math.min(pos, pos + env) - lfo - mv, hi = Math.max(pos, pos + env) + lfo + mv;
  return { pos, env, lfo, mv, lo: clamp(lo, 0, POSQ), hi: clamp(hi, 0, POSQ) };
}

// ---- TABLE: both tables as stacked frames, the one that sounds bold -------------------------------------------------
const YB = 0.15, DY = 0.58, AMP = 0.14;
function stack(k, x0, fw, dx, at, o = {}) {
  const lines = [], fr = (pts, depth) => pts.map(([u, v]) => [x0 + depth * dx + u * fw, YB + depth * DY + v * AMP]);
  for (let f = 0; f < 8; f++) {
    const c = frame(k, f), n = 48;
    lines.push({ pts: fr(Array.from({ length: n + 1 }, (_, i) => [i / n, rd(c, i / n) / 128]), f / 7), ghost: true });
  }
  const cyc = (pq, ghost) => {
    const fn = wtAt(k, pq), d = clamp(pq, 0, POSQ) / POSQ, n = 96;
    return { pts: fr(Array.from({ length: n + 1 }, (_, i) => [i / n, fn(i / n)]), d), ghost };
  };
  if (o.envPk != null) lines.push(cyc(o.envPk, true));
  lines.push(cyc(at, !o.heard));
  const rail = (q) => [x0 + (q / POSQ) * dx - 0.012, YB + (q / POSQ) * DY];
  lines.push({ pts: [rail(0), rail(POSQ)], ghost: true });
  if (o.reach) lines.push({ pts: [rail(o.reach.lo), rail(o.reach.hi)] });
  return { lines, dot: rail(clamp(at, 0, POSQ)) };
}
function drawTable(e0, m, ctx) {
  const e = vals(e0), r = reach(e, m, ctx), v2 = e[4] || e[5];
  const envPk = !m.env && e[2] ? r.pos + r.env : null;
  const A = stack(e[0], 0.04, 0.36, 0.16, r.pos, { heard: e[4] < 127, envPk, reach: r.hi - r.lo > 64 ? r : null });
  const B = stack(e[3], 0.64, 0.22, 0.1, r.pos, { heard: !!v2, envPk: v2 ? envPk : null });
  const parts = [`POS ${Math.round(clamp(r.pos, 0, POSQ) / 256)}`, e[2] ? "ENV " + sgn(e[2]) : "", r.lfo ? "LFO" : "", e[5] ? "MOVE" : ""].filter(Boolean);
  return { lines: [...A.lines, ...B.lines], dots: [A.dot], label: parts.join(" · "), grid: { cols: 0, rows: 0 },
    labels: [{ text: NAMES[e[0]], x: 0.02, y: 0.98, align: "left", valign: "top", color: "text" },
      { text: v2 ? `${NAMES[e[3]]} ${pct(e[4])}` : `${NAMES[e[3]]} OFF`, x: 0.62, y: 0.98, align: "left", valign: "top", color: v2 ? "text" : undefined }] };
}

// ---- VECTOR: the field. Across, the position in the tables; up, TAB2's share; MOVE's circle --------------------------
const FX0 = 0.03, FX1 = 0.97, FY0 = 0.04, FY1 = 0.96;
const fxy = (pq, v8) => [FX0 + (clamp(pq, 0, POSQ) / POSQ) * (FX1 - FX0), FY0 + (clamp(v8, 0, POSQ) / POSQ) * (FY1 - FY0)];
function drawVector(e0, m, ctx) {
  const e = vals(e0), pos = posOf(e, m), v8 = e[4] << 8, lines = [];
  lines.push({ pts: [fxy(0, 0), fxy(POSQ, 0), fxy(POSQ, POSQ), fxy(0, POSQ), fxy(0, 0)], ghost: true });
  const circ = (p0) => Array.from({ length: 65 }, (_, i) => { const a = (i / 64) * 2 * Math.PI; return fxy(p0 + Math.sin(a) * (40 << 8), v8 + Math.cos(a) * (40 << 8)); });
  const dots = [fxy(pos, v8)];
  if (!m.env && e[2]) {                                                       // the ENV's push of POS
    const pk = pos + ((32767 * e[2]) >> 6);
    lines.push({ pts: [fxy(pos, v8), fxy(pk, v8)], ghost: !!e[5] });
    if (e[5]) lines.push({ pts: circ(pk), ghost: true });
  }
  if (e[5]) lines.push({ pts: circ(pos) });
  else lines.push({ pts: [fxy(pos, 0), fxy(pos, POSQ)], ghost: true });        // the line POS reads the two tables on
  const hz = moveHz(e[5]);
  return { lines, dots, grid: { cols: 4, rows: 4 }, label: `VECT ${pct(e[4])}${e[5] ? " · " + hzTxt(hz) : ""}`,
    labels: [{ text: NAMES[e[0]], x: 0.05, y: 0.07, align: "left", valign: "bottom" },
      { text: NAMES[e[3]], x: 0.05, y: 0.93, align: "left", valign: "top" }] };
}

// ---- FILTER: the mix's harmonics at C4 (faint: before; bright: after) under the ladder's curve -----------------------
function drawFilter(e0, m) {
  const e = vals(e0), cut = cutOf(e, m), g = g4(cut), k = resK(e[7]), hs = harmonics(mixAt(e, m));
  const resp = FREQS.map((f) => { const [r, i] = lad(f, g, k); return 20 * Math.log10(Math.max(Math.hypot(r, i), 1e-6)); });
  const top = Math.max(1e-6, ...hs.map(([, re, im]) => Math.hypot(re, im))), db = (a) => 20 * Math.log10(Math.max(a / top, 1e-6));
  const bars = [];
  for (const [n, re, im] of hs) {
    const a = Math.hypot(re, im); if (a / top < 0.01) continue;
    const x = freqX(n * F0), [hr, hi] = lad(n * F0, g, k), y0 = dbY(db(a)), y1 = dbY(db(a * Math.hypot(hr, hi)));
    bars.push({ x0: x - 0.004, x1: x + 0.004, y0: 0, y1: y0, ghost: true }, { x0: x - 0.004, x1: x + 0.004, y0: 0, y1: Math.max(0.005, y1) });
  }
  const fc = cutoffHz(cut);
  return { lines: [{ pts: resp.map((d, i) => [i / RESP_N, dbY(d)]) }], bars, marks: [freqX(fc)], grid: { cols: 3, rows: 3, logX: true },
    label: `${fmtHz(fc)}${e[7] ? " · RES " + pct(e[7]) : ""}` };
}

// ---- OUT: one cycle of what sounds (2 at C4), through lad4 harmonic by harmonic; MOVE's reach as ghosts --------------
function cycleOut(f, cut, k) {
  const g = g4(cut), c = harmonics(f).map(([n, re, im]) => { const [hr, hi] = lad(n * F0, g, k); return [n, re * hr - im * hi, re * hi + im * hr]; });
  return sampleWave((ph) => c.reduce((a, [n, cr, ci]) => a + cr * Math.cos(2 * Math.PI * n * ph) - ci * Math.sin(2 * Math.PI * n * ph), 0), 2, 300);
}
function drawOut(e0, m) {
  const e = vals(e0), cut = cutOf(e, m), k = resK(e[7]);
  const y = cycleOut(mixAt(e, m), cut, k), gh = e[5] ? [cycleOut(mixAt(e, m, 28, 28), cut, k), cycleOut(mixAt(e, m, -28, -28), cut, k)] : [];
  let pk = 0.5; for (const a of [y, ...gh]) for (const v of a) pk = Math.max(pk, Math.abs(v));
  const pts = (a) => Array.from(a, (v, i) => [i / (a.length - 1), clamp(0.5 + (v * 0.44) / pk, 0, 1)]);
  return { lines: [...gh.map((a) => ({ pts: pts(a), ghost: true })), { pts: pts(y), fill: "mid" }], grid: { cols: 8, rows: 4 },
    label: e[4] ? `${NAMES[e[0]]} + ${NAMES[e[3]]}` : NAMES[e[0]] };
}

const PRE = (a, d, s, r, x = {}) => ({ [P.ATK]: a, [P.DEC]: d, [P.SUS]: s, [P.REL]: r, ...x });
export default {
  pages: ["WAVE", "VECT"],
  defaults: [0, 0, 0, 1, 0, 0, 100, 10],
  examples: [
    { name: "WAVE PAD", e: [1, 20, 30, 6, 40, 30, 90, 10], p: PRE(60, 90, 110, 80) },
    { name: "DIGI BELL", e: [6, 30, 40, 7, 30, 0, 110, 0], p: PRE(0, 90, 0, 70) },
    { name: "VECTOR PAD", e: [0, 64, 0, 5, 64, 60, 100, 10], p: PRE(80, 90, 120, 90) },
    { name: "RESO BASS", e: [1, 20, 20, 0, 0, 0, 104, 24], p: PRE(0, 60, 60, 20, { [P.ED_FLT]: 30, [P.TRANS]: -24 }) },
    { name: "SLOW PWM", e: [2, 20, 0, 2, 0, 0, 90, 10], p: PRE(20, 90, 120, 60, { [P.LD_SHP]: 40, [P.LRATE]: 30 }) },
    { name: "GLASS WAVE", e: [6, 80, -30, 1, 40, 20, 110, 20], p: PRE(0, 100, 60, 80) },
  ],
  graphs: [
    { id: "table", title: "WAVETABLE", page: 1, wide: true, h: 180, why: "the two tables as stacked frames: the frame POS plays, and how far ENV, LFO and MOVE sweep it" },
    { id: "vector", title: "VECTOR", page: 2, h: 150, why: "where the sound sits between the frames (across) and the two tables (up), and the circle MOVE takes it round" },
    { id: "filter", title: "HARMONICS", page: 2, h: 132, why: "the mix's harmonics at C4 under the ladder's curve: what CUT and RES keep or ring" },
    { id: "out", title: "OUT", page: 2, h: 132, why: "one cycle of what sounds: the vector's mix through the filter, MOVE's reach faint" },
  ],
  draw: { table: drawTable, vector: drawVector, filter: drawFilter, out: drawOut },
};
