// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// SUPERSAW's own pictures (firmware/src/eng_supersaw.c): seven saws a voice detuned round the note by fixed ratios
// (SSW_OFF, scaled by DTUN through a curve fine at the bottom), the centre one against the six sides by MIX's two
// curves, SAWS 3 / 5 / 7 keeping the inner ones, a sine an octave down (SUB), a one-pole high-pass at the note (HPF),
// the 4-pole ladder (CUT RES, DRV into it; the cutoff follows the key by 64, as the firmware's).
//   FAN        where the saws sit round the note and how loud: the unison the way a musician hears it (cents)
//   HARMONICS  the same saws on the harmonics: the spread grows with each harmonic, the shimmer is in the highs
//   FILTER     the note's high-pass and the ladder, the sound's partials (driven) under the curve
// ENV and LFO stay the common ones: the ENV is the amplitude and goes to the filter, the LFO to PIT FLT AMP (a trance
// gate). SHP does nothing here (the engine reads no m.shape), so no shape ghost.
import { P, FS, F_HI, RESP_N, FREQS, NOTE16_C4, clamp, lerp, frac, saw, sine, noteHz, cutoffHz, freqX, dbY, sumDb, ladder,
  responsePicture, fmtHz } from "./gr-core.js?v=2648a8ad";

// ---- the engine as the firmware computes it ---------------------------------------------------------------------------
const SSW_OFF = [-3605, -2061, -640, 0, 652, 2037, 3521], SSW_SET = [[2, 5], [1, 6], [0, 7]];
const q15 = (v) => (clamp(v, 0, 127) * 258) / 32768;                  // a value as the engine's Q15 (v * 258)
const soft = (u) => Math.tanh(clamp(u, -2, 2));                        // dsp.c softclip (lad4's input stage)
const f0Of = (m) => noteHz(clamp(m.pitch16 || NOTE16_C4, 0, 2047));
const ktr = (m) => (64 * ((m.pitch16 || NOTE16_C4) - 60 * 16)) >> 4;  // the cutoff follows the key (fixed 64)
const db = (a) => 20 * Math.log10(Math.max(a, 1e-6));
const dtunOf = (v) => { const d = q15(v); return d * (0.25 + 0.75 * d * d); };   // d (0.25 + 0.75 d^2)
function sswOf(e) {
  const d = dtunOf(e[0]), x = q15(e[1]), n = Math.max(0, e[2] | 0) % 3, set = SSW_SET[n];
  const c = 0.998 - 0.554 * x, sd = 0.0448 + 1.284 * x - 0.738 * x * x;   // the centre's and each pair's curves
  const ks = []; for (let k = set[0]; k < set[1]; k++) ks.push(k);
  return {
    d, n: [3, 5, 7][n], ks, c, sd, side: sd / 4,                      // (the sides' sum >> 2, whatever their number)
    sub: (clamp(e[3], 0, 127) * 200) / 32768,
    ratio: (k) => 1 + (SSW_OFF[k] / 32768) * d,
    lvl: (k) => (k === 3 ? c : sd / 4),
    drv: (256 + clamp(e[7], 0, 127) * 6) / 512,                         // (s * drv) >> 9
  };
}
const cents = (r) => 1200 * Math.log2(r);
// the driven sum's loudness against the clean one (the ladder's softclip input): a gain on the partials
function driveGain(s) {
  const ph0 = SSW_OFF.map((_, k) => frac((k + 1) * 0.6180339887));
  let a = 0, b = 0;
  for (let i = 0; i < 600; i++) {
    const ph = (i / 600) * 6;
    let x = sine(ph / 2) * s.sub;
    for (const k of s.ks) x += saw(ph0[k] + ph * s.ratio(k)) * s.lvl(k);
    const y = soft(x * s.drv);
    a += x * x; b += y * y;
  }
  return a > 1e-9 ? Math.sqrt(b / a) : 1;
}

// ---- FAN: the saws as bars round the note, x in cents (a square-root scale: the fine detunes stay apart) ----------
const RANGE = 220, XC = 0.56, XW = 0.4;
const xCt = (ct) => XC + Math.sign(ct) * Math.sqrt(Math.min(Math.abs(ct), RANGE) / RANGE) * XW;
const hDb = (a) => 0.1 + clamp((db(a) + 36) / 36, 0, 1) * 0.8;        // 0 .. -36 dB
function fan(e) {
  const s = sswOf(e), bw = 0.014, bars = [], maxR = (k) => 1 + SSW_OFF[k] / 32768;
  for (const k of s.ks) {                                              // the room: where DTUN 127 takes each saw
    if (k === 3) continue;
    const x = xCt(cents(maxR(k)));
    bars.push({ x0: x - 0.002, x1: x + 0.002, y0: 0.1, y1: 0.9, ghost: true });
  }
  for (const k of s.ks) {
    const x = xCt(cents(s.ratio(k))), w = k === 3 ? bw * 1.5 : bw;
    bars.push({ x0: x - w / 2, x1: x + w / 2, y0: 0.1, y1: hDb(s.lvl(k)) });
  }
  const xs = 0.05;
  if (s.sub) bars.push({ x0: xs - bw, x1: xs + bw, y0: 0.1, y1: hDb(s.sub) });
  const spread = Math.round(Math.max(...s.ks.map((k) => Math.abs(cents(s.ratio(k))))));
  const rel = Math.round(db(s.side / s.c));
  return {
    lines: [], bars, marks: [xCt(0)], grid: { cols: 0, rows: 4 },
    labels: [{ text: "SUB", x: xs, y: 0.02, align: "center" }, { text: "-1ST", x: xCt(-100), y: 0.02, align: "center" },
      { text: "+1ST", x: xCt(100), y: 0.02, align: "center" }],
    label: `${s.n} SAWS · ±${spread} CT · SIDES ${rel > 0 ? "+" : ""}${rel} DB`,
  };
}

// ---- HARMONICS: the first harmonics of the note, linear (0 .. H_N x f0): every saw's n-th harmonic at n x its ratio.
// Each harmonic's cluster drawn at its levels against the centre (the saw's 1/n left out, so the band stays readable):
// a detune of a few cents is a hair at the fundamental and a band higher up. The SUB at a half --------------------------
const H_N = 16, HB = 0.12;
function harmonics(e, m) {
  const s = sswOf(e), f0 = f0Of(m), X = (h) => h / (H_N + 0.6), st = [];
  const H = (a) => HB + clamp((db(a) + 30) / 30, 0, 1) * (0.9 - HB);
  for (let n = 1; n <= H_N; n++) for (const k of s.ks) st.push([n * s.ratio(k), s.lvl(k)]);
  if (s.sub) st.push([0.5, s.sub]);
  st.sort((a, b) => a[0] - b[0]);
  const pts = [[0, HB]];
  for (const [h, a] of st) { const x = X(h); if (x <= 1) pts.push([x, HB], [x, H(a)], [x, HB]); }
  pts.push([1, HB]);
  const w = f0 * (s.ratio(s.ks[s.ks.length - 1]) - s.ratio(s.ks[0]));
  return {
    lines: [{ pts: [[0, H(s.c)], [1, H(s.c)]], ghost: true }, { pts }], grid: { cols: 0, rows: 0 }, marks: [],
    labels: [1, 4, 8, 12, 16].map((h) => ({ text: h === 1 ? "F0" : "X" + h, x: X(h), y: 0.02, align: "center" })),
    label: `C4 · F0 ±${w / 2 < 10 ? Math.round(w * 5) / 10 : Math.round(w / 2)} HZ · X16 ±${Math.round(w * 8)} HZ`,
  };
}

// ---- FILTER: the note's one-pole high-pass (hp += (s - hp) a, a = 2 pi f0 / FS x HPF), the ladder (k = RES x 16300 / 127
// in Q12) and the partials of the seven saws and the sub, driven, under the curve --------------------------------------
function filter(e, m) {
  const s = sswOf(e), f0 = f0Of(m), hk = Math.min(16384, Math.trunc((f0 / FS) * 205887)) / 32768, a = hk * q15(e[4]);
  const cut = clamp((e[5] << 8) + m.cutoff + ktr(m), 0, 127 << 8), fc = cutoffHz(cut), res = clamp(e[6], 0, 127);
  const hp = FREQS.map((f) => {
    if (!a) return 0;
    const w = (2 * Math.PI * Math.min(f, FS / 2)) / FS, dr = 1 - (1 - a) * Math.cos(w), di = (1 - a) * Math.sin(w), d2 = dr * dr + di * di;
    return db(Math.hypot(1 - (a * dr) / d2, (a * di) / d2));
  });
  const dbs = sumDb(ladder(fc, Math.trunc((res * 16300) / 127) / 4096), hp);
  const at = (hz) => { const u = freqX(hz) * RESP_N, i = Math.min(RESP_N - 1, Math.floor(u)); return lerp(dbs[i], dbs[i + 1], u - i); };
  const g = db(s.drv * driveGain(s)) + 6, pts = [[0, 0]], parts = [];
  for (let n = 1; n * f0 * 0.89 <= F_HI; n++) for (const k of s.ks) parts.push([n * f0 * s.ratio(k), (s.lvl(k) * 0.64) / n]);
  if (s.sub) parts.push([f0 / 2, s.sub]);
  parts.sort((x, y) => x[0] - y[0]);
  for (const [hz, amp] of parts) {
    if (hz > F_HI) continue;
    const y = dbY(db(amp) + g + at(hz)), x = freqX(hz);
    if (y > 0.01) pts.push([x, 0], [x, y], [x, 0]);
  }
  pts.push([1, 0]);
  const hpHz = a ? (-Math.log(1 - a) * FS) / (2 * Math.PI) : 0;
  const pic = responsePicture(dbs, { fc, label: `LP ${fmtHz(fc)} · RES ${Math.round((res * 100) / 127)}%${a ? ` · HP ${fmtHz(hpHz)}` : ""}` });
  if (a) pic.marks.push(freqX(hpHz));
  pic.lines.unshift({ pts, ghost: true });
  return pic;
}

// the presets of the C table (SUPERSAW_PRESETS): EDIT values, ADSR, the ENV to the filter
const ex = (name, e, adsr, fenv, more = {}) => ({ name, e, p: { [P.ATK]: adsr[0], [P.DEC]: adsr[1], [P.SUS]: adsr[2], [P.REL]: adsr[3], [P.ED_FLT]: fenv, ...more } });
export default {
  pages: ["SAWS", "FLT"],
  defaults: [50, 60, 2, 0, 64, 100, 0, 0],
  examples: [
    ex("TRANCE LD", [64, 80, 2, 0, 80, 100, 10, 20], [2, 80, 110, 40], 10),
    ex("EDM PLUCK", [50, 70, 2, 0, 60, 72, 20, 10], [0, 70, 0, 30], 50),
    ex("HYPER PAD", [80, 90, 2, 0, 60, 70, 0, 0], [70, 90, 120, 90], 0),
    ex("ANTHEM", [70, 90, 2, 40, 50, 110, 0, 30], [4, 80, 120, 50], 0),
    ex("SUPER BASS", [30, 50, 1, 80, 0, 50, 20, 40], [0, 60, 80, 20], 40, { [P.TRANS]: -24 }),
    ex("DETUNE LD", [100, 100, 2, 0, 60, 90, 20, 40], [2, 80, 110, 40], 10, { [P.GLIDE]: 30 }),
  ],
  graphs: [
    { id: "fan", title: "FAN", page: 1, why: "where the saws sit round the note (DTUN, SAWS) and how loud the sides are against the centre (MIX), the sub an octave down" },
    { id: "harmonics", title: "HARMONICS", page: 1, wide: true, why: "the same detune on every harmonic: a hair at the fundamental, a wide shimmering band higher up, where the supersaw's width lives" },
    { id: "filter", title: "FILTER", page: 2, why: "the high-pass that follows the note (HPF) and the 4-pole low-pass (CUT RES), the driven saws' partials under it (DRV)" },
  ],
  draw: { fan, harmonics, filter },
};
