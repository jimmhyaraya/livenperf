// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// The pictures of the digital engines: PHASE (eng_phase.c), WAVE (eng_wave.c, wave_tables.h), CHIP (eng_chip.c: LOFI
// eng_lofi.c, TRIO eng_trio.c), LA (eng_la.c, la_attacks.h), BLADE (eng_blade.c). Each engine: { pages, defaults,
// examples, osc(e, m, ctx), filter(e, m, ctx) } (graphs.js): e its 8 values, m the modulation as vmod_t. Each follows
// its C source: the same bends, tables, chips and filters, at C4.
import { P, FS, clamp, frac, saw, sine, tri, sampleWave, svf, ladder, cutoffHz, responsePicture, responseLines, fmtHz,
  FREQS, noise, NOTE16_C4, noteHz } from "./gr-core.js";

const F0 = noteHz(NOTE16_C4);                                               // the note the pictures play (C4)
const LATER = 0.25;                                                         // detuned lines drawn 250 ms into the note
const pct = (v) => Math.round((v * 100) / 127) + "%";
const envQ = (m) => Math.trunc(32767 * (m.env || 0));                       // m->envq15
const softclip = (x) => Math.tanh(x / 32768) * 32767;                       // dsp.c softclip, Q15 in and out
const ln = (pts, o = {}) => ({ pts, ...o });
const yOf = (v, k = 0.44) => clamp(0.5 + v * k, 0, 1);
// SVF_G (interpolated as tsvf_coef): g = tan(pi fc / FS) at a cutoff 0..127 << 8
const gOf = (q8) => {
  const c = clamp(q8, 0, 127 << 8), i = c >> 8, g = (k) => Math.tan(Math.PI * Math.min(30 * Math.pow(16000 / 30, k / 127), 0.45 * FS) / FS);
  return i < 127 ? g(i) + (g(i + 1) - g(i)) * ((c & 255) / 256) : g(127);
};
// one sample's span of a cycle of `cyc` cycles drawn in [x0, x1]: the points of f(ph), ph 0..cyc
const span = (f, x0, x1, cyc = 1, n = 200) => Array.from({ length: n + 1 }, (_, i) => [x0 + ((x1 - x0) * i) / n, f((i / n) * cyc)]);
// the values as the firmware's stores hold them: each within its descriptor's range [lo, hi]
const inRange = (e, R) => e.map((v, i) => clamp(v | 0, R[i][0], R[i][1]));
const R127 = [0, 127];
// an engine's pictures with its values clamped first
const ranged = (eng, R) => ({ ...eng, osc: (e, m, c) => eng.osc(inRange(e, typeof R === "function" ? R(e) : R), m, c),
  filter: (e, m, c) => eng.filter(inRange(e, typeof R === "function" ? R(e) : R), m, c) });
const peakOf = (...ys) => ys.reduce((a, y) => y.reduce((b, v) => Math.max(b, Math.abs(v)), a), 0);

// =====================================================================================================================
// PHASE: CrispyZebra's phase distortion (pd_setup / pd_wave), WAVE2 every other cycle, a second line, SUB, FOLD
// =====================================================================================================================
const PD_WAVE = ["SAW", "SQR", "PLS", "DSIN", "SPLS", "RSAW", "RTRI", "RTRP"];
const PD_WAVE2 = ["-", ...PD_WAVE];
const pdCos = (ph16) => -Math.cos((2 * Math.PI * (ph16 & 0xffff)) / 65536);
const slope = (s, l) => Math.floor((s * 65536) / (l || 1));
function pdSetup(w, dcw) {
  const b = { w, x: 0, k0: 0, k1: 0, peak: 0, rez: 0 };
  let x;
  switch (w) {
    case 0: x = 32768 + ((dcw * 32767) >> 16); b.k0 = slope(32768, x); b.k1 = slope(32767, 65535 - x); break;
    case 1: x = 32768 - ((dcw * 31120) >> 16); b.k0 = slope(32768, x); b.k1 = slope(32767, x); break;
    case 2: x = 65535 - Math.floor((dcw * 63487) / 65536); b.k0 = slope(65535, x); break;
    case 3: x = 65535 - Math.floor((dcw * 49151) / 65536); b.k0 = slope(65535, x); b.k1 = slope(65535, 65535 - x); break;
    case 4:
      x = 65535 - ((dcw * 32767) >> 16);
      b.peak = Math.floor((x * (32768 + ((dcw * 29491) >> 16))) / 65536) || 1;
      b.k0 = slope(32768, b.peak); b.k1 = slope(32767, x - b.peak); break;
    default: x = 0; b.rez = Math.floor((dcw * 44000) / 65536);
  }
  b.x = x;
  return b;
}
function pdWave(b, ph) {                                                    // ph 0..65535 -> -1..1
  const x = b.x, M = (a, k) => Math.floor((a * k) / 65536);
  let pd;
  switch (b.w) {
    case 0: pd = ph < x ? M(ph, b.k0) : 32768 + M(ph - x, b.k1); break;
    case 1: pd = ph < x ? M(ph, b.k0) : ph < 32768 ? 32768 : ph < 32768 + x ? 32768 + M(ph - 32768, b.k1) : 65535; break;
    case 2: pd = ph < x ? M(ph, b.k0) : 65535; break;
    case 3: pd = ph < x ? M(ph, b.k0) : M(ph - x, b.k1); break;
    case 4: pd = ph >= x ? 65535 : ph < b.peak ? M(ph, b.k0) : 32768 + M(ph - b.peak, b.k1); break;
    default: {                                                              // RESONANCE: a windowed sine
      const rp = (ph + M(ph, b.rez) * 7) & 0xffff, core = (pdCos(rp) * 5) / 8;
      const win = b.w === 5 ? 65535 - ph : b.w === 6 ? (ph < 32768 ? ph * 2 : (65535 - ph) * 2) : ph < 16384 ? ph * 4 : ph > 49152 ? (65535 - ph) * 4 : 65535;
      return (core * Math.min(win, 65535)) / 65536;
    }
  }
  return pdCos(pd);
}
// DCW: (DCW << 8) + m.cutoff + ENV x envq15 + the shape, 0..127 << 8, to the bend's classic range
function pdBends(e, m) {
  let depth = (e[2] << 8) + m.cutoff + ((envQ(m) * (e[3] * 256)) >> 15);
  depth = clamp(depth + (m.shape - (64 << 8)), 0, 127 << 8);
  const dcw = (Math.floor((depth * 65535) / (127 << 8)) * 56000) >> 16;
  const w1 = e[0] & 7, w2 = e[1] | 0;
  return { b1: pdSetup(w1, dcw), b2: pdSetup(w2 ? w2 - 1 : w1, dcw), depth };
}
const pdLine = ({ b1, b2 }) => (ph) => pdWave(Math.floor(ph) & 1 ? b2 : b1, Math.floor(frac(ph) * 65536) & 0xffff);
const PHASE = {
  pages: ["PHS", "LINE"],
  defaults: [0, 0, 60, 64, 0, 0, 0, 0],
  examples: [
    { name: "PD BASS", e: [5, 0, 36, 70, 0, 0, 72, 0] }, { name: "PD STRING", e: [0, 4, 50, 40, 12, 0, 0, 0] },
    { name: "PD PAD", e: [1, 4, 45, 30, 14, 0, 0, 0] }, { name: "PD RESO", e: [6, 0, 80, 90, 0, 0, 0, 0] },
    { name: "FOLD BASS", e: [3, 0, 30, 40, 0, 0, 40, 50] }, { name: "FOLD LEAD", e: [0, 0, 50, 60, 6, 0, 0, 80] },
  ],
  // the two cycles: WAVE, then WAVE2 (or WAVE again), bent by DCW; the ghost where the engine's ENV takes the bend
  osc(e, m) {
    const at = (mm) => sampleWave(pdLine(pdBends(e, mm)), 2);
    const y = at(m), ghosts = [];
    if (!m.env && e[3]) ghosts.push(at({ ...m, env: 1 }));
    const w2 = e[1] | 0, d = pdBends(e, m).depth;
    return { lines: waveLinesK(y, ghosts), label: `${PD_WAVE[e[0] & 7]}${w2 ? " › " + PD_WAVE2[w2] : ""} · DCW ${Math.round((d * 100) / (127 << 8))}%${e[3] ? " · ENV " + pct(e[3]) : ""}`, grid: { cols: 8, rows: 4 } };
  },
  // the voice's output: line 1, line 2 (DTN cents up, 250 ms in) mixed or ring-modulated, the FOLD, the SUB; the
  // ghost line 1 alone
  filter(e, m) {
    const bends = pdBends(e, m), l1 = pdLine(bends), det = e[4], ring = !!e[5], line2 = det !== 0 || ring;
    const r2 = Math.pow(2, det / 1200), off = LATER * F0 * (r2 - 1), sub = (e[6] * 200) / 32768;
    const fg = e[7] > 0 ? (163 + ((Math.floor((e[7] * ((2048 - 163) << 4)) / 127)) >> 4)) / 256 : 0;   // at C4 (below A4)
    let y = sampleWave((ph) => {
      let s = l1(ph);
      if (line2) { const s2 = l1(ph * r2 + off); s = ring ? s * s2 : (s + s2) / 2; }
      if (fg) s = Math.sin((Math.PI / 2) * s * fg);
      return s;
    }, 2, fg ? 800 : 400);
    if (fg) { const mu = y.reduce((a, v) => a + v, 0) / y.length; y = y.map((v) => v - mu); }   // the DC blocker
    if (sub) y = y.map((v, i) => clamp(v + sine(i / y.length) * sub, -2, 2));                  // an octave down
    const plain = sampleWave(l1, 2), same = !line2 && !fg && !sub;
    const parts = [ring ? "RING" : "MIX", det ? det + " CT" : "", sub ? "SUB " + pct(e[6]) : "", fg ? `FOLD ${fg.toFixed(1)}X` : ""].filter(Boolean);
    return { lines: waveLinesK(y, same ? [] : [plain], Math.max(1, peakOf(y))), label: parts.join(" · "), grid: { cols: 8, rows: 4 } };
  },
};
// a wave with ghosts at a fixed scale (1 = full scale nearly fills it): levels compare between pictures
function waveLinesK(y, ghosts = [], pk = 1) {
  const k = 0.44 / pk, n = y.length - 1, pts = (a) => Array.from(a, (v, i) => [i / n, yOf(v, k)]);
  return [...ghosts.map((g) => ln(pts(g), { ghost: true })), ln(pts(y), { fill: "mid" })];
}

// =====================================================================================================================
// WAVE: 8 tables of 8 frames (tools/gen_wavetables.py's recipes, redrawn here: the same 8-bit frames), the vector, lad4
// =====================================================================================================================
const WT_NAMES = ["BASIC", "RESO", "PWM", "SYNC", "VOCAL", "ORGAN", "BELL", "DIGI"];
const WT_LEN = 128, WT_H = 24;
const fromHarm = (amp, ph = null) => Array.from({ length: WT_LEN }, (_, i) => {
  const x = (2 * Math.PI * i) / WT_LEN; let s = 0;
  amp.forEach((a, n) => { if (n && a) s += a * Math.sin(n * x + (ph ? ph[n] : 0)); });
  return s;
});
function bandLimit(c) {
  const amp = new Array(WT_H + 1).fill(0), ph = new Array(WT_H + 1).fill(0);
  for (let n = 1; n <= WT_H; n++) {
    let re = 0, im = 0;
    c.forEach((v, i) => { re += v * Math.cos((2 * Math.PI * n * i) / WT_LEN); im += v * Math.sin((2 * Math.PI * n * i) / WT_LEN); });
    amp[n] = (2 * Math.hypot(re, im)) / WT_LEN; ph[n] = Math.atan2(re, im);
  }
  return fromHarm(amp, ph);
}
const pulseC = (w) => bandLimit(Array.from({ length: WT_LEN }, (_, i) => (i < w * WT_LEN ? 1 : -w / (1 - w))));
const harm = (f) => Array.from({ length: WT_H + 1 }, (_, n) => (n ? f(n) : 0));
const VOWELS = { A: [730, 1090, 2440], E: [530, 1840, 2480], I: [270, 2290, 3010], O: [570, 840, 2410], U: [300, 870, 2240] };
const WT_RECIPES = [
  (t, f) => {                                                                // BASIC
    if (f === 0) return fromHarm(harm((n) => (n === 1 ? 1 : 0)));
    if (f >= 6) return pulseC(f === 6 ? 0.25 : 0.125);
    const triH = (n) => (n % 2 ? ((8 / Math.PI ** 2) * (-1) ** ((n - 1) / 2)) / n ** 2 : 0), sawH = (n) => 1 / n, sqH = (n) => (n % 2 ? 1 / n : 0);
    const [x, y, k] = { 1: [triH, null, 0], 2: [triH, sawH, 0.5], 3: [sawH, null, 0], 4: [sawH, sqH, 0.5], 5: [sqH, null, 0] }[f];
    return fromHarm(harm((n) => (1 - k) * x(n) + (y ? k * y(n) : 0)));
  },
  (t) => fromHarm(harm((n) => 0.25 / n + Math.exp(-(((n - (2 + t * 20)) / 1.4) ** 2)))),   // RESO
  (t) => pulseC(0.5 - t * 0.44),                                             // PWM
  (t) => bandLimit(Array.from({ length: WT_LEN }, (_, i) => 2 * frac((i / WT_LEN) * (1 + t * 3.5)) - 1)),   // SYNC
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
const WT_DIGI = ["Dk7/MTTN/9msHQokfiIZDYWnqoQFCwJV+d37lcPrrADysgHPzDMBJ1Tj9tyC3ufze1lWfPv1/qsHIwVrPRVUAA==",
  "vPjW/UTa2g7/HAvtAxoa/hYT/TYI9kT6DD7bJz/aJwrpU/3UG/wiHL/kHiD2xNQGN/GX6gsNFI7DRfD01508Jg==",
  "GDO/qea14TDQtPneAUD/BjG5hfMX58jC6fPSD2tB9P8H8hgv8t/y1O0yLkde++hLQyIg6vv+keJ/F9QoBPpBFw==",
  "STHG1f7dv6q5AjE2Ivbi8xIV8v0ZBCxdCNDk0wEw+iFdIz1N2wBAyLXz7EBLudEhClE/pNtBAOrIgcv2xQAoEg==",
  "8s7hxt4AyfYi8hcV7iUF0gsS7uEAJ9LINuzLNQEPXfUcf/LkWhzYCDIJ1goS2Pnv6TPz5VwT3TAG7ADW/gHC7w==",
  "04mxMVYW3Or8zckNBMC5zvElFfwqHeQRJtPJ8973S1IzNDUqBM/X+PMRWXBA6s8fNesNT+OBzhYXHB43ReGRyg==",
  "Dj4cFyMDAiz8jqIaKPclR/rmKxrZ3cy1EUvfm8rR1Qvoswo88QlM5pP2MAYVHuoFO/arye7/Hic1ZFIQHjLjvA==",
  "5/T+YTzN+dfoOs7WGP5nXCBc9eFJFjFE3/Uf67XPBf5FN6wDE6UW+pLqzNE1C+PK8kwiLBi6DQWu/vnbC/zx5A=="];
const b64 = (s) => { const t = atob(s); return Array.from(t, (c) => { const v = c.charCodeAt(0); return v > 127 ? v - 256 : v; }); };
const WT = [];
function wtFrame(k, f) {                                                    // signed 8-bit, as wave_tables.h
  WT[k] = WT[k] || [];
  if (!WT[k][f]) {
    if (k === 7) WT[k][f] = b64(WT_DIGI[f]);
    else {
      const c = WT_RECIPES[k](f / 7, f), mu = c.reduce((a, v) => a + v, 0) / c.length, d = c.map((v) => v - mu);
      const pk = Math.max(...d.map(Math.abs)) || 1;
      WT[k][f] = d.map((v) => clamp(Math.round((v * 127) / pk), -127, 127));
    }
  }
  return WT[k][f];
}
// wt_at + wt_read: table k at pos (Q8 of 0..127): the two frames around it crossfaded, each read linearly; -1..1
function wtAt(k, pos) {
  const q = Math.trunc((clamp(pos, 0, 127 << 8) * 7) / 127);
  let f = q >> 8, x = (q & 255) / 256;
  if (f >= 7) { f = 6; x = 1; }
  const a = wtFrame(k & 7, f), b = wtFrame(k & 7, f + 1);
  return (ph) => {
    const rd = (fr) => { const L = fr.length, u = frac(ph) * L, i = Math.floor(u), j = (i + 1) % L, t = u - i; return fr[i] + (fr[j] - fr[i]) * t; };
    return (rd(a) * (1 - x) + rd(b) * x) / 128;
  };
}
const wtPos = (e, m) => (e[1] << 8) + (m.shape - (64 << 8)) + ((envQ(m) * e[2]) >> 6);
// a cycle through the 4-pole ladder (lad4, TPT stages: 1 / (1 + j tan(pi f / FS) / g)), harmonic by harmonic at C4
function ladderCycle(f, cut, rk, n = 400, cycles = 2) {
  const N = 128, g = gOf(cut), k = rk / 4096, c = [];
  const xs = Array.from({ length: N }, (_, i) => f(i / N));
  for (let h = 1; h <= 40; h++) {
    let re = 0, im = 0;
    xs.forEach((v, i) => { re += v * Math.cos((2 * Math.PI * h * i) / N); im -= v * Math.sin((2 * Math.PI * h * i) / N); });
    const w = Math.tan(Math.PI * Math.min(h * F0, FS * 0.499) / FS) / g, d = 1 + w * w;
    let hr = 1, hi = 0; const pr = 1 / d, pi = -w / d;
    for (let s = 0; s < 4; s++) { const r = hr * pr - hi * pi; hi = hr * pi + hi * pr; hr = r; }
    const dr = 1 + k * hr, di = k * hi, dd = dr * dr + di * di, Hr = (hr * dr + hi * di) / dd, Hi = (hi * dr - hr * di) / dd;
    c.push([h, (2 / N) * (re * Hr - im * Hi), (2 / N) * (re * Hi + im * Hr)]);
  }
  return sampleWave((ph) => c.reduce((a, [h, cr, ci]) => a + cr * Math.cos(2 * Math.PI * h * ph) - ci * Math.sin(2 * Math.PI * h * ph), 0), cycles, n);
}
const WAVE = {
  pages: ["WAVE", "VECT"],
  defaults: [0, 0, 0, 1, 0, 0, 100, 10],
  examples: [
    { name: "WAVE PAD", e: [1, 20, 30, 6, 40, 30, 90, 10] }, { name: "DIGI BELL", e: [6, 30, 40, 7, 30, 0, 110, 0] },
    { name: "SYNC WAVE", e: [3, 10, 50, 0, 0, 0, 100, 20] }, { name: "CHOIR WAVE", e: [4, 50, 0, 4, 0, 50, 100, 10] },
    { name: "RESO BASS", e: [1, 20, 20, 0, 0, 0, 104, 24], p: { [P.ED_FLT]: 30 } }, { name: "GLASS WAVE", e: [6, 80, -30, 1, 40, 20, 110, 20] },
  ],
  // the vector's two ends at POS: TABL's cycle (left), TAB2's (right); the ghosts at the ENV's peak position
  osc(e, m) {
    const pos = wtPos(e, m), lines = [];
    const half = (k, x0, x1, p, o) => ln(span((ph) => yOf(wtAt(k, p)(ph)), x0, x1), o);
    if (!m.env && e[2]) { const pk = wtPos(e, { ...m, env: 1 }); lines.push(half(e[0], 0, 0.48, pk, { ghost: true }), half(e[3], 0.52, 1, pk, { ghost: true })); }
    lines.push(half(e[0], 0, 0.48, pos, { fill: "mid" }), half(e[3], 0.52, 1, pos, { fill: "mid" }));
    const pq = Math.round(clamp(pos, 0, 127 << 8) / 256);
    return { lines, label: `POS ${pq}${e[2] ? " · ENV " + (e[2] > 0 ? "+" : "") + e[2] : ""}`, grid: { cols: 8, rows: 4 },
      labels: [{ text: WT_NAMES[e[0] & 7], x: 0.24, y: 0.02, align: "center" }, { text: WT_NAMES[e[3] & 7], x: 0.76, y: 0.02, align: "center" }] };
  },
  // what sounds: the two tables mixed by VECT, through the 4-pole low-pass at CUT / RES; the ghosts two points of
  // MOVE's circle (POS +-40, VECT +-40)
  filter(e, m) {
    const cut = (e[6] << 8) + m.cutoff, rk = Math.trunc((e[7] * 16300) / 127);
    const at = (dp, dv) => {
      const pos = wtPos(e, m) + (dp << 8), vx = Math.min(1, (clamp((e[4] + dv) << 8, 0, 127 << 8) * 258) / 256 / 32767);
      const a = wtAt(e[0], pos), b = wtAt(e[3], pos);
      return ladderCycle((ph) => a(ph) * (1 - vx) + b(ph) * vx, cut, rk);
    };
    const y = at(0, 0), ghosts = e[5] ? [at(28, 28), at(-28, -28)] : [];
    const hz = ((e[5] * e[5] + 400) * 12 * 32) / 4294967296 * (FS / 32);
    return { lines: waveLinesK(y, ghosts, Math.max(1, peakOf(y, ...ghosts))), grid: { cols: 8, rows: 4 },
      label: `VECT ${pct(e[4])} · ${e[5] ? `MOVE ${hz.toFixed(2)} HZ · ${fmtHz(cutoffHz(cut))}` : `${fmtHz(cutoffHz(cut))} · RES ${e[7]}`}` };
  },
};

// =====================================================================================================================
// CHIP: LOFI's chips (4BIT 4B/2 8BIT 1BIT STEP) or TRIO's three SID-style oscillators (SIDLP SIDBP SIDHP SIDNT)
// =====================================================================================================================
const CHIPK = ["4BIT", "4B/2", "8BIT", "1BIT", "STEP", "SIDLP", "SIDBP", "SIDHP", "SIDNT"];
const RWAVE = ["PLS", "TRI", "SAW", "NOIS", "WRAM"];
const RARP = ["OFF", "OCT", "MAJ", "MIN"];
const WRAM_N = ["SQ50", "SQ25", "SQ12", "SINE", "TRI", "SAW", "SAW2", "BAS1", "BAS2", "ORGN", "HOLW", "VOXA", "VOXO", "VOXE", "BUZZ", "STAIR"];
const WRAM = ["FFFFFFFFFFFFFFFF0000000000000000", "FFFFFFFF000000000000000000000000", "FFFF0000000000000000000000000000",
  "89ACDEEFFFEEDCA98653211000112356", "0123456789ABCDEFFEDCBA9876543210", "00112233445566778899AABBCCDDEEFF",
  "011233455677899A5667889AABCCDEEF", "EEEFFFFFFFEEEDDC1110000000111223", "CEFFEDBA9ABDEFFEC964210000012469",
  "8BEFEDBA9AAA98778887655565421014", "8DFEDDDDCDDDDEFD8201222232222102", "8FFCA767898888878877777678985300",
  "8FEEFDDB986666778889999764220110", "7F96CFBBCCBBAA987765544334403960", "F3001222112222222222222222222222",
  "FFFFFFFFAAAAAAAA5555555500000000"];   // eng_lofi.c WRAM: 32 nibbles each, high first
const Q4 = 2184, CTL = 32;
const TRIO_WAVE = ["SAW3", "PLS3", "PPT", "SST", "TRI3", "S&T", "P&S", "P+N", "NOIS", "SYNC", "SYNCP", "SYNC3", "RING", "RING3", "R+S", "R+SP"];
const [TOFF, TTRI, TSAW, TPLS, TNOI, TST, TPS] = [0, 1, 2, 3, 4, 5, 6], G3 = 11000, G2 = 15000, G1 = 24000;
const TRIO_SETS = [   // [w1, w2, w3], ring, sync, [g1, g2, g3]
  [[TSAW, TSAW, TSAW], 0, 0, [G3, G3, G3]], [[TPLS, TPLS, TPLS], 0, 0, [G3, G3, G3]], [[TPLS, TPLS, TTRI], 0, 0, [G3, G3, G3 + 3000]],
  [[TSAW, TSAW, TTRI], 0, 0, [G3, G3, G3 + 3000]], [[TTRI, TTRI, TTRI], 0, 0, [G3 + 2000, G3 + 2000, G3 + 2000]],
  [[TST, TST, TTRI], 0, 0, [G3 + 3000, G3 + 3000, G3]], [[TPS, TPS, TTRI], 0, 0, [G3 + 3000, G3 + 3000, G3]],
  [[TPLS, TOFF, TNOI], 0, 0, [G2, 0, G2 - 4000]], [[TNOI, TOFF, TOFF], 0, 0, [G1, 0, 0]],
  [[TSAW, TSAW, TOFF], 0, 1, [G2 - 5000, G2 + 5000, 0]], [[TPLS, TPLS, TOFF], 0, 1, [G2 - 5000, G2 + 5000, 0]],
  [[TSAW, TSAW, TTRI], 0, 1, [G3 - 3000, G3 + 4000, G3]], [[TTRI, TOFF, TOFF], 1, 0, [G1, 0, 0]],
  [[TTRI, TOFF, TTRI], 1, 0, [G2 + 2000, 0, G2 - 3000]], [[TTRI, TSAW, TOFF], 1, 1, [G2 + 2000, G2, 0]], [[TTRI, TPLS, TOFF], 1, 1, [G2 + 2000, G2, 0]],
];
const isSid = (e) => e[0] >= 5;
const U32 = 4294967296;

// LOFI (lofi_render): the held, quantised chip wave and TONE's one-pole, sample by sample at C4; -1..1
function lofiWave(e, m, cycles = 2, warmCycles = 3) {
  const chip = e[0] | 0, wave = e[1] | 0, stepc = chip === 4, e2 = e[2] | 0;
  const duty = stepc ? 0x20000000 * [1, 2, 4, 6][Math.trunc(e2 / 32) & 3] : ((1 + Math.floor((e2 >>> 0) / 32)) % 8) * 0x20000000;
  const crush = stepc ? 0 : e[3] | 0, bits = chip === 2 ? 8 : chip === 3 ? 1 : 4, hold = 1 + Math.trunc(crush / 8) + (chip === 1 ? 1 : 0);
  const lpk = Math.min(32767, 3000 + (e[7] << 8) + Math.max(0, m.cutoff));
  const wr = WRAM[(e2 >>> 3) & 15], nib = (k) => parseInt(wr[k], 16);
  let wdc = 0;
  if (wave === 4) {
    let sum = 0;
    for (let i = 0; i < 16; i++) { const hi = nib(2 * i), lo = nib(2 * i + 1); sum += bits === 1 ? ((hi >> 3) + (lo >> 3)) * 2 - 2 : hi + lo - 15; }
    wdc = bits === 1 ? Math.trunc((sum * 32767) / 32) : Math.trunc((sum * 2 * Q4) / 32);
  }
  const inc = Math.round((F0 / FS) * U32), per = FS / F0, warm = Math.round(per * warmCycles), tot = warm + Math.round(per * cycles);
  let ph = 0, cnt = 0, held = 0, lp = 0, lfsr = 0x7fff;
  const out = [];
  for (let i = 0; i < tot; i++) {
    if (--cnt <= 0) {
      let s, q = true;
      cnt = hold;
      if (wave === 1) {
        if (stepc) { const k = Math.floor(ph / 0x8000000); s = (k < 16 ? 15 - k : k - 16) * 2 * Q4 - 15 * Q4; q = false; }
        else { const t = Math.floor(ph / 32768); s = t < 65536 ? t - 32768 : 98303 - t; }
      } else if (wave === 2) s = Math.floor(ph / 65536) - 32768;
      else if (wave === 3) {
        if ((ph + ((Math.imul(inc, hold) >>> 0))) >= U32 || chip === 3) lfsr = (lfsr >> 1) | (((lfsr ^ (lfsr >> 1)) & 1) << 14);
        s = lfsr & 1 ? 32767 : -32768;
      } else if (wave === 4) {
        const b = nib(Math.floor(ph / 0x8000000));
        s = (bits === 1 ? (b >= 8 ? 32767 : -32767) : (b * 2 - 15) * Q4) - wdc; q = false;
      } else s = (ph < duty ? 32767 : -32768) - (Math.floor(duty / 65536) - 32768);
      if (q) s = ((s + (1 << (15 - bits))) >> (16 - bits)) << (16 - bits);
      if (crush > 64) s = (s >> 12) << 12;
      held = s;
    }
    ph = (ph + inc) % U32;
    lp += (clamp(held - lp, -65535, 65535) * lpk) >> 15;
    if (i >= warm) out.push(lp / 32768);
  }
  return out;
}
// the pitch over the first 400 ms (lofi_render, a control block of 32 samples): SWP's fall, VIB, the ARP's steps
function lofiPitch(e) {
  const blk = CTL / FS, nb = Math.ceil(0.4 / blk), st = [];
  const ARPS = [[0, 0, 0], [0, 12, 0], [0, 4, 7], [0, 3, 7]];
  let s3 = 0, s5 = 0, ph1 = 0;
  for (let b = 0; b <= nb; b++) {
    if (s3 < 4096) s3 += Math.trunc(e[4] / 8);
    s5++;
    const pitch = clamp(NOTE16_C4 - s3 + ARPS[e[6] & 3][Math.floor(s5 / 28) % 3] * 16, 0, 2047);
    const vib = e[5] ? ((((Math.trunc(Math.sin(2 * Math.PI * ph1 / U32) * 32767) >> 8) * e[5]) >> 4) >> 4) / 4096 : 0;
    ph1 = (ph1 + 0x01000000) % U32;
    st.push((pitch - NOTE16_C4) / 16 + 12 * Math.log2(1 + vib));
  }
  return st;
}
const stY = (s) => clamp(0.62 + Math.sign(s) * Math.sqrt(Math.abs(s)) * 0.0866, 0.03, 0.97);   // +12 st at the top

// TRIO: the three oscillators of the set at C4 (WAVE, INT2 / INT3, DTN 250 ms in, PW), the mix into the filter
function trioMix(e, m) {
  const set = TRIO_SETS[e[1] & 15], [w1, w2, w3] = set[0], ring = set[1], sync = set[2], [g1, g2, g3] = set[3].map((g) => g / 32768);
  const duty = clamp((e[7] << 8) + m.shape - (64 << 8), 768, 32000), pw = duty * 131072, pdc = 2 * duty - 32768, psm = 32768 - ((duty * duty) >> 15);
  const r2 = Math.pow(2, (e[2] + e[4] / 100) / 12), r3 = Math.pow(2, (e[3] - e[4] / 100) / 12);
  const o2 = 0x1c000000 / U32 + LATER * F0 * (r2 - Math.pow(2, e[2] / 12)), o3 = 0x38000000 / U32 + LATER * F0 * (r3 - Math.pow(2, e[3] / 12));
  const rn = noise(5), nz = [rn(), rn(), rn(), rn(), rn(), rn(), rn(), rn()];
  const osc = (w, ph, k) => {
    const u = Math.floor(frac(ph) * U32) >>> 0;
    switch (w) {
      case TTRI: return tri(ph);
      case TSAW: return saw(ph);
      case TPLS: return ((u < pw ? 32767 : -32768) - pdc) / 32768;
      case TNOI: { const j = Math.floor(ph * 16) + k * 977; if (nz.length <= (j & 127)) for (let i = nz.length; i <= (j & 127); i++) nz.push(rn()); return nz[j & 127]; }
      case TST: { const t16 = ((u & 0x80000000 ? ~u >>> 0 : u) >>> 15) & 0xffff; return (((u >>> 16) & t16) - 16384) / 32768; }
      case TPS: return ((u >= pw ? u >>> 16 : 0) - psm) / 32768;
      default: return 0;
    }
  };
  return (ph) => {
    const p3 = ph * r3 + o3;
    let s = ring ? tri(ph) * (frac(p3) >= 0.5 ? -1 : 1) * g1 : osc(w1, ph, 1) * g1;
    s += osc(w2, sync ? frac(ph) * r2 : ph * r2 + o2, 2) * g2;
    s += osc(w3, p3, 3) * g3;
    const a = Math.abs(s * 32768);                                           // the input's soft knee above 16000
    return a > 16000 ? Math.sign(s) * (16000 + softclip((a - 16000) * 2) / 2) / 32768 : s;
  };
}
// TRIO's SVF: damping 2 .. 0.25 by RES, out LP / BP (x 1400 / 1024) / HP / notch
function trioResp(mode, cut, res) {
  const g = gOf(cut), k = (8192 - Math.trunc((res * 7168) / 127)) / 4096;
  return FREQS.map((f) => {
    const w = Math.tan(Math.PI * Math.min(f, FS * 0.4999) / FS) / g, den = Math.hypot(1 - w * w, k * w);
    const mg = [1, (1400 / 1024) * w, w * w, Math.abs(1 - w * w)][mode] / den;
    return 20 * Math.log10(Math.max(mg, 1e-6));
  });
}
const CHIP = {
  pages: ["CHIP", "MOTN"],
  defaults: [0, 0, 64, 0, 0, 0, 0, 127],
  examples: [
    { name: "GAME LEAD", e: [0, 0, 32, 0, 0, 20, 0, 127] }, { name: "8BIT ARP", e: [2, 0, 96, 0, 0, 0, 2, 110] },
    { name: "WAVE LEAD", e: [0, 4, 40, 0, 0, 40, 0, 120] }, { name: "CHIP NOISE", e: [2, 3, 64, 0, 90, 0, 0, 127] },
    { name: "FAT BASS", e: [5, 0, 0, -12, 9, 72, 45, 64], p: { [P.ED_FLT]: 40 } }, { name: "SYNC LEAD", e: [5, 9, 9, 0, 0, 82, 30, 64], p: { [P.ED_FLT]: 18 } },
  ],
  osc(e, m) {
    if (isSid(e)) {
      const y = sampleWave(trioMix(e, m), 2), iv = (v) => (v > 0 ? "+" : "") + v;
      return { lines: waveLinesK(y, [], Math.max(1, peakOf(y))), grid: { cols: 8, rows: 4 },
        label: `SID · ${TRIO_WAVE[e[1] & 15]} · ${iv(e[2])} ${iv(e[3])} ST` };
    }
    const chip = e[0] | 0, wave = e[1] | 0, nz = wave === 3, y = nz ? lofiWave(e, m, 16, 300) : lofiWave(e, m);
    const wn = RWAVE[wave] || "PLS", b = e[3] >> 2;
    const what = wave === 4 ? WRAM_N[(e[2] >>> 3) & 15] : wave === 0 || wave > 4
      ? Math.round(chip === 4 ? [12.5, 25, 50, 75][Math.trunc(e[2] / 32) & 3] : (((1 + Math.floor((e[2] >>> 0) / 32)) % 8) * 12.5)) + "%" : "";
    const tail = chip === 4 ? (b >= 0 && b <= 31 ? " · DCY " + (b ? (b <= 16 ? "D" + (b - 1) : "L" + (b - 16)) : "CONST") : "") : e[3] > 0 ? " · CRSH " + e[3] : "";
    return { lines: waveLinesK(Float32Array.from(y), [], 1.05), label: `${CHIPK[chip]} · ${wn}${what ? " " + what : ""}${tail}`, grid: { cols: 8, rows: 4 } };
  },
  filter(e, m) {
    if (isSid(e)) {
      const mode = e[0] - 5, cut = clamp((e[5] << 8) + m.cutoff, 0, 127 << 8), fc = cutoffHz(cut);
      const pls = TRIO_SETS[e[1]][0].some((w) => w === TPLS || w === TPS);
      return responsePicture(trioResp(mode, cut, e[6]), { fc, label: `${["LP", "BP", "HP", "NOT"][mode]} ${fmtHz(fc)} · RES ${e[6]}${e[4] ? ` · ${e[4]} CT` : ""}${pls ? ` · PW ${pct(e[7])}` : ""}` });
    }
    const st = lofiPitch(e), n = st.length - 1, pts = st.map((s, i) => [i / n, stY(s)]);
    const lpk = Math.min(32767, 3000 + (e[7] << 8) + Math.max(0, m.cutoff)) / 32768;
    const fcT = lpk >= 32767 / 32768 ? 1e9 : (-Math.log(1 - lpk) * FS) / (2 * Math.PI), tone = fcT > 16000 ? "OPEN" : fmtHz(fcT);
    const parts = [e[4] ? `SWP ${Math.round((Math.trunc(e[4] / 8) / 16) / (CTL / FS))} ST/S` : "", e[5] ? "VIB" : "", e[6] & 3 ? RARP[e[6] & 3] : "", "TONE " + tone];
    return { lines: [ln([[0, stY(0)], [1, stY(0)]], { ghost: true }), ln(pts, { fill: "bottom" })], grid: { cols: 8, rows: 4 },
      marks: [], label: parts.filter(Boolean).join(" · ") };
  },
};

// =====================================================================================================================
// LA: an 8-bit attack (la_attacks.h) over one or two oscillators through lad4
// =====================================================================================================================
const LA_ATK = ["BRTH", "MLLT", "BELL", "PLCK", "HAMR", "SLAP", "BOW", "VOX"];
const LA_WAVE = ["SAW", "SQR", "SINE", "TRI"];
// each attack's peak in 64 blocks of 32 samples (of 2048 at 22050 Hz: 93 ms at C4), 0..61 a character
const LA_ENV = ["DYiznkZYVTMJGFDBA87776544432221111111000000000000000000000000000",
  "rzggTPSLIJGDCBA9776554433322212111111000000000000000000000000000", "RzigiTHTbdQOI8EFF9A97A863121121011100111000000000000000000000000",
  "vzwikiUaTOTKOIFJEBFAC99A7876654544333332222121111111111100000000", "czWgEMTGLECE89A6745534433122111111110000000000000000000000000000",
  "zmneTXRQLJHEDBAA885644423222111111000000000000000000000000000000", "15BHJQccrofvUbxczNYqNSgOZBKSGINDJ7BG9DC8B56958246335341231120000",
  "bNbaVoRewiztenTWfQYKMTJINFJ9CGBDD9B57968656445342332232211100000"];
const ENV_CS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
const LA_MS = 2048 / 22050 * 1000;                                          // the attack's length at C4, 92.9 ms
const fmtMs = (ms) => (ms < 1000 ? ms + " MS" : (ms / 1000).toFixed(1) + " S");
const swellMs = (v) => 5 + Math.trunc((v * v * 19) / 100);                  // SWEL / SLOW: 5 .. ~3070 ms
const laOsc = (w, ph) => [saw, (x) => (frac(x) < 0.5 ? 1 : -1), sine, tri][w & 3](ph);
const LA = {
  pages: ["ATTACK", "SUSTAIN"],
  defaults: [2, 100, 127, 0, 0, 0, 100, 0],
  examples: [
    { name: "DREAM BELL", e: [2, 110, 127, 0, 40, 60, 70, 10], p: { [P.ED_FLT]: 10 } }, { name: "MALLET KEY", e: [1, 127, 100, 2, 0, 0, 90, 0] },
    { name: "PICK STRNG", e: [3, 120, 127, 0, 20, 30, 64, 10], p: { [P.ED_FLT]: 20 } }, { name: "THUMB BASS", e: [5, 110, 80, 0, 0, 0, 56, 30], p: { [P.ED_FLT]: 30 } },
    { name: "BOW STRING", e: [6, 110, 127, 0, 40, 50, 58, 0] }, { name: "VOX PAD", e: [7, 100, 127, 3, 30, 70, 54, 20] },
  ],
  // left, the first 100 ms: the attack's level (ALVL, cut at ALEN with its last quarter faded) over the sustain's
  // swell (ghost); right, two cycles of the sustain's wave (WAVE, DTUN's second oscillator a third of a turn on)
  osc(e) {
    const k = e[0] & 7, env = LA_ENV[k], X1 = 0.6, T = 100, alvl = (e[1] * 258) / 32768;
    const endS = e[2] >= 127 ? 2047 : Math.floor((2047 * (24 + e[2])) / 151), fz = endS / 4, ms = swellMs(e[5]);
    const atk = [], sus = [];
    for (let i = 0; i <= 160; i++) {
      const t = (i / 160) * T, s = (t / LA_MS) * 2048;                       // the attack's sample at t
      let a = 0;
      if (s < endS) { const j = Math.min(63, Math.floor(s / 32)); a = (ENV_CS.indexOf(env[j]) / 61) * alvl; if (endS - s < fz) a *= (endS - s) / fz; }
      atk.push([(i / 160) * X1, 0.16 + a * 0.8]);
      sus.push([(i / 160) * X1, 0.16 + (e[5] ? Math.min(1, t / ms) : 1) * 0.5 * 0.8]);
    }
    const dt = e[4] * 5, r = 1 + dt / 32768;
    const wv = span((ph) => 0.58 + 0.36 * (dt ? (laOsc(e[3], ph) + laOsc(e[3], ph * r + 1 / 3)) / 2 : laOsc(e[3], ph)), X1 + 0.04, 1, 2, 160);
    const cut = e[2] >= 127 ? "" : ` · ${Math.round((endS / 2048) * LA_MS)} MS`;
    return { lines: [ln(sus, { ghost: true }), ln(atk, { fill: "bottom" }), ln(wv)], grid: { cols: 8, rows: 4 },
      label: `${pct(e[1])}${cut}${e[5] ? " · SWEL " + fmtMs(ms) : ""}`,
      labels: [{ text: LA_ATK[k], x: X1 / 2, y: 0.02, align: "center" }, { text: LA_WAVE[e[3] & 3] + (dt ? " × 2" : ""), x: (X1 + 1.04) / 2, y: 0.02, align: "center" }] };
  },
  // the sustain's 4-pole low-pass (lad4: k = RES x 16300 / 127, Q12) at C4
  filter(e, m) {
    const cut = (e[6] << 8) + m.cutoff, fc = cutoffHz(cut), k = Math.trunc((e[7] * 16300) / 127) / 4096;
    const ct = Math.round(1200 * Math.log2(1 + (e[4] * 5) / 32768));
    const parts = [`LP ${fmtHz(fc)} · RES ${e[7]}`, ct ? `DTUN ${ct} CT` : ""];
    return responsePicture(ladder(fc, k), { fc, label: parts.filter(Boolean).join(" · ") });
  },
};

// =====================================================================================================================
// BLADE: two layers a voice, each saw-to-square through its own 2-pole low-pass; layer II detuned, swelling in
// =====================================================================================================================
const bladeOsc = (ph, k) => (saw(ph) - k * saw(ph + 0.5)) / 2;             // blade_osc: k Q15 / 32768
const BLADE = {
  pages: ["LAYERS", "TOUCH"],
  defaults: [64, 0, 0, 30, 0, 40, 90, 0],
  examples: [
    { name: "FILM BRASS", e: [64, 0, 20, 40, 40, 60, 56, 20], p: { [P.ED_FLT]: 40 } }, { name: "BLADE PAD", e: [70, 10, 60, 50, 90, 30, 60, 10], p: { [P.ED_FLT]: 10 } },
    { name: "SWELL BRSS", e: [80, 0, 0, 30, 70, 70, 50, 30], p: { [P.ED_FLT]: 30 } }, { name: "HOLLOW PAD", e: [64, 127, 100, 40, 80, 20, 64, 10] },
    { name: "SOLO BRASS", e: [50, 0, 30, 20, 30, 90, 54, 30], p: { [P.ED_FLT]: 50 } },
  ],
  // the two layers summed (BAL: I x (1 - BAL), II x BAL, once swelled), II DTUN cents up (250 ms in, from its own
  // start phase); the ghosts each layer alone
  osc(e) {
    const g2 = (e[0] * 258) / 32768, g1 = 1 - g2, k1 = (e[1] * 258) / 32768, k2 = (e[2] * 258) / 32768;
    const r = 1 + (e[3] * 6) / 32768, off = 0x6a09e667 / U32 + LATER * F0 * (r - 1);
    const l1 = sampleWave((ph) => bladeOsc(ph, k1) * g1, 2), l2 = sampleWave((ph) => bladeOsc(ph * r + off, k2) * g2, 2);
    const y = l1.map((v, i) => v + l2[i]), ct = Math.round(1200 * Math.log2(r));
    return { lines: waveLinesK(y, [l1, l2], Math.max(0.55, peakOf(y, l1, l2))), grid: { cols: 8, rows: 4 }, label: `I ${pct(127 - e[0])} · II ${pct(e[0])} · ${ct} CT` };
  },
  // layer I's low-pass at the played velocity (CUT + (vel - 64) x TCH); the ghosts: at full velocity (TCH) and layer
  // II's, 100 ms into its swell (32 steps below at the start)
  filter(e, m) {
    const vel = m.vel == null ? 100 : m.vel, base = (e[6] << 8) + m.cutoff, at = (v) => base + (v - 64) * e[5];
    const cut = at(vel), fc = cutoffHz(cut), ms = swellMs(e[4]), sw = e[4] ? Math.min(1, 100 / ms) : 1;
    const ghosts = [];
    if (e[5]) ghosts.push(svf("LP", at(127), e[7]));
    if (sw < 1) ghosts.push(svf("LP", cut - (32 << 8) * (1 - sw), e[7]));
    const pic = responsePicture(svf("LP", cut, e[7]), { fc, label: `${fmtHz(fc)}${e[7] ? " · RES " + e[7] : ""}${e[5] ? " · TCH " + e[5] : ""}${e[4] ? " · SLOW " + fmtMs(ms) : ""}` });
    pic.lines = responseLines(svf("LP", cut, e[7]), { ghosts });
    return pic;
  },
};

const SID_R = [[0, 8], [0, 15], [-24, 24], [-24, 24], [0, 50], R127, R127, R127];
const LOFI_R = [[0, 8], [0, 15], [-24, 127], [-24, 127], R127, R127, R127, R127];
export const DIGITAL = {
  PHASE: ranged(PHASE, [[0, 7], [0, 8], R127, R127, R127, [0, 1], R127, R127]),
  WAVE: ranged(WAVE, [[0, 7], R127, [-64, 63], [0, 7], R127, R127, R127, R127]),
  CHIP: ranged(CHIP, (e) => (clamp(e[0] | 0, 0, 8) >= 5 ? SID_R : LOFI_R)),
  LA: ranged(LA, [[0, 7], R127, R127, [0, 3], R127, R127, R127, R127]),
  BLADE: ranged(BLADE, Array(8).fill(R127)),
};
