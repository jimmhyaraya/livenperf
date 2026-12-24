// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LADDER's own pictures (eng_ladder.c): the classic American mono synth. What a player needs to see on it:
//   EDIT 1 (OSC)  the three oscillators side by side (wave, interval, level; the third an octave down) and how fast the
//                 detune (or a tempered interval) makes them beat against each other: the fatness, as a slow swell
//   EDIT 2 (FLT)  the driven mixer (what the clip shaves off the sum), the 24 dB ladder with the note's partials through
//                 it (EMPH's peak, and the low end it costs)
//   the sound     the output wave itself, the firmware's loop run here (four TPT stages, the saturating fed back input)
// The note played is C4 + the track's TRN (the bass presets play two octaves down), the key tracking fixed as the C.
import { P, FS, clamp, lerp, frac, saw, tri, pulse, sampleWave, cutoffHz, svfG, fmtHz, NOTE16_C4, noteHz, ladder, flat,
  sumDb, RESP_N, F_HI, freqX, dbY, waveLines, responseLines } from "./gr-core.js?v=545111dc";

const W = ["SAW", "TRI", "SQR", "PLS"], IV = [0, 7, 12, -12, 19, 24];
const IVR = { 0: [1, 1], 7: [3, 2], 12: [2, 1], [-12]: [1, 2], 19: [3, 1], 24: [4, 1] };   // the just ratio it sits near
const soft = (u) => Math.tanh(clamp(u, -2, 2));                     // dsp.c softclip: TANH_Q15, held past 2
const q15 = (v) => (clamp(v, 0, 127) * 258) / 32768;                 // OSC2 / OSC3 as the engine's Q15 level (v * 258)
const pct = (v) => Math.round((clamp(v, 0, 127) * 100) / 127);
const pwOf = (m) => frac(0.5 + ((m.shape - (64 << 8)) * 32768) / 4294967296);   // 0x80000000 + (shape - 64 << 8) << 15
const NOTES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
const ivOf = (v2) => IV[(Math.max(0, v2 | 0) >> 2) % 6];
const ivTxt = (iv) => (iv ? (iv > 0 ? "+" : "") + iv : "");
const osc = (w, ph, pw) => (w === 1 ? tri(ph) : w === 2 ? pulse(ph, 0.5) : w === 3 ? pulse(ph, pw) : saw(ph));

// the note: C4 + TRN (pitch16), its key tracking (64: (64 * (pitch16 - 960)) >> 4), the three pitch ratios as render()
function voiceOf(e, m, ctx) {
  const tr = clamp((ctx && ctx.p && ctx.p[P.TRANS]) | 0, -24, 24), p16 = clamp((m.pitch16 || NOTE16_C4) + tr * 16, 0, 2047);
  const v2 = Math.max(0, e[1] | 0), det = clamp(e[2] | 0, 0, 127), iv = ivOf(v2);
  const d16 = Math.trunc((det * 16) / 100), rem = det * 16 - d16 * 100;
  const r2 = !det && v2 < 4 ? 1 : Math.pow(2, (d16 + iv * 16) / 192) * (1 + Math.trunc((rem * 2367) / 16000) / 4096);
  const o = (ctx && ctx.vals) || {}, iv3 = o.iv3 === undefined ? -12 : o.iv3, w3 = o.w3 === undefined ? v2 & 3 : o.w3;   // (J-MINI's WAV3; before: 2's wave, an octave down)
  const r3 = Math.pow(2, (iv3 * 16 - (d16 >> 1)) / 192);
  const n = Math.round(p16 / 16);
  return { p16, f0: noteHz(p16), r2, r3, iv, det, w1: e[0] & 3, w2: v2 & 3, w3, iv3, name: NOTES[n % 12] + (Math.floor(n / 12) - 1),
    cut: clamp((e[5] << 8) + m.cutoff + ((64 * (p16 - 60 * 16)) >> 4), 0, 127 << 8), k: Math.trunc((clamp(e[6], 0, 127) * 15900) / 127) / 4096 };
}
// the mixer's output at osc 1's phase ph (cycles): note on puts 2 a twelfth of a turn on, 3 a sixth; drv false: undriven
function mixer(e, m, v, { drv = true, beat = 0 } = {}) {
  const l2 = q15(e[3]), l3 = q15(e[4]), pw = pwOf(m), g = drv ? 1 + (clamp(e[7], 0, 127) * 160) / 4096 : 1;
  return (ph) => {
    let s = osc(v.w1, ph, pw) / 2;
    if (l2) s += (osc(v.w2, ph * v.r2 + 1 / 12 + beat / 2, pw) * l2) / 2;
    if (l3) s += (osc(v.w3, ph * v.r3 + 1 / 6 - beat / 4, pw) * l3) / 2;
    return drv ? soft(s * g) : s;
  };
}
// a wave's n-th harmonic, relative (saw 1/n, square odd 1/n, triangle odd 1/n², pulse |sin(pi n pw)| / n)
const harm = (w, n, pw) => (w === 0 ? 1 / n : w === 1 ? (n & 1 ? 1 / (n * n) : 0) : w === 2 ? (n & 1 ? 1 / n : 0) : Math.abs(Math.sin(Math.PI * n * pw)) / n);

// ---- the partials of the mixer through the response (thin stems) ----------------------------------------------------
const DFT_N = 1024, COS = Float64Array.from({ length: DFT_N }, (_, i) => Math.cos((2 * Math.PI * i) / DFT_N));
function partials(f, f0, cycles = 4) {
  const y = Float64Array.from({ length: DFT_N }, (_, i) => f((i / DFT_N) * cycles)), out = [];
  for (let k = 1; k < DFT_N / 2; k++) {
    const hz = (k * f0) / cycles;
    if (hz > F_HI) break;
    let re = 0, im = 0;
    for (let i = 0, j = 0; i < DFT_N; i++, j = (j + k) & (DFT_N - 1)) { re += y[i] * COS[j]; im += y[i] * COS[(j + DFT_N * 3 / 4) & (DFT_N - 1)]; }
    const a = (2 * Math.hypot(re, im)) / DFT_N;
    if (a > 1e-3) out.push([hz, a]);
  }
  return out;
}
const dbAt = (dbs, hz) => { const u = freqX(hz) * RESP_N, i = Math.min(RESP_N - 1, Math.floor(u)); return lerp(dbs[i], dbs[i + 1], u - i); };
function stems(parts, dbs) {
  const pts = [[0, 0]];
  for (const [hz, a] of parts) {
    const y = dbY(20 * Math.log10(a) + dbAt(dbs, hz)), x = freqX(hz);
    if (y > 0.01) pts.push([x, 0], [x, y], [x, 0]);
  }
  pts.push([1, 0]);
  return { pts, ghost: true };
}

// ---- the firmware's loop (ladder_render): mixer, driven, the input stage with EMPH fed back, four TPT one-poles -------
function run(e, m, v, cycles = 2, settle = 0.12) {
  const f = mixer(e, m, v), g = svfG(v.cut), gk = g / (1 + g), k = v.k, comp = 1 + k / 4;
  const per = FS / v.f0, n0 = Math.ceil(settle * FS), n1 = Math.ceil(per * cycles), out = new Float32Array(n1 + 1);
  let s1 = 0, s2 = 0, s3 = 0, s4 = 0, y4 = 0;
  for (let i = 0; i <= n0 + n1; i++) {
    const s = f(i / per);
    let x = soft(s * comp - k * y4), vv;
    vv = (x - s1) * gk; x = vv + s1; s1 = x + vv;
    vv = (x - s2) * gk; x = vv + s2; s2 = x + vv;
    vv = (x - s3) * gk; x = vv + s3; s3 = x + vv;
    vv = (x - s4) * gk; y4 = vv + s4; s4 = y4 + vv;
    if (i >= n0) out[i - n0] = y4;
  }
  return out;
}
const resample = (y, n = 400) => Float32Array.from({ length: n + 1 }, (_, i) => { const u = (i / n) * (y.length - 1), j = Math.min(y.length - 2, Math.floor(u)); return lerp(y[j], y[j + 1], u - j); });

// ---- the pictures ---------------------------------------------------------------------------------------------------
// EDIT 1: three lanes, each oscillator over two cycles of the first, as loud as its level (silent: a faint flat line)
function oscs(e, m, ctx) {
  const v = voiceOf(e, m, ctx), pw = pwOf(m), lv = [1, q15(e[3]), q15(e[4])], N = 240, x0 = 0.37;
  const rs = [1, v.r2, v.r3], ph0 = [0, 1 / 12, 1 / 6], ws = [v.w1, v.w2, v.w3], lines = [], labels = [];
  const names = [`1 ${W[v.w1]}${v.w1 === 3 ? " " + Math.round(pw * 100) : ""}`, `2 ${W[v.w2]}${ivTxt(v.iv)}`, `3 ${W[v.w3]}${ivTxt(v.iv3)}`];
  for (let o = 0; o < 3; o++) {
    const yc = 0.86 - o * 0.36, a = 0.15 * clamp(lv[o], 0, 1.05), pts = [];
    for (let i = 0; i <= N; i++) pts.push([x0 + (i / N) * (1 - x0), yc + (a ? osc(ws[o], (i / N) * 2 * rs[o] + ph0[o], pw) * a : 0)]);
    lines.push(a ? { pts } : { pts, ghost: true });
    labels.push({ text: names[o], x: 0.01, y: yc, align: "left", valign: "middle", color: a ? "text" : undefined });
    if (o) labels.push({ text: pct(e[2 + o]) + "%", x: x0 - 0.02, y: yc, align: "right", valign: "middle" });
  }
  return { lines, labels, label: `DTN ${v.det} CT`, grid: { cols: 0, rows: 0 }, marks: [x0 - 0.005] };
}
// EDIT 1: the swell of the sum over two seconds: osc 2 against 1 where their partials meet (q f2 ≈ p f1), 3 against 1
// (an octave and half the detune down); the deeper the levels, the deeper the swell
function beat(e, m, ctx) {
  const v = voiceOf(e, m, ctx), pw = pwOf(m), l2 = q15(e[3]), l3 = q15(e[4]), [p, q] = IVR[v.iv], [p3, q3] = IVR[v.iv3];
  const f2 = v.f0 * v.r2, f3 = v.f0 * v.r3, b2 = Math.abs(q * f2 - p * v.f0), b3 = Math.abs(q3 * f3 - p3 * v.f0);
  const a1 = harm(v.w1, p, pw), a2 = harm(v.w2, q, pw) * l2, c1 = harm(v.w1, p3, pw), c3 = harm(v.w3, q3, pw) * l3;
  const N = 240, T = 2, raw = [];
  for (let i = 0; i <= N; i++) {
    const t = (i / N) * T;
    raw.push(Math.hypot(a1 + a2 * Math.cos(2 * Math.PI * b2 * t), a2 * Math.sin(2 * Math.PI * b2 * t)) / (a1 + a2 || 1) +
      Math.hypot(c1 + c3 * Math.cos(2 * Math.PI * b3 * t + 1), c3 * Math.sin(2 * Math.PI * b3 * t + 1)) / (c1 + c3 || 1));
  }
  const pts = raw.map((r, i) => [i / N, 0.04 + (clamp(r, 0, 2) / 2) * 0.9]);
  const hz = (b) => (b < 10 ? Math.round(b * 10) / 10 : Math.round(b)) + " HZ";
  const live2 = a2 > 1e-3 && b2 > 0.01, live3 = c3 > 1e-3 && b3 > 0.01;
  const label = live2 || live3 ? [live2 ? `2: ${hz(b2)}` : "", live3 ? `3: ${hz(b3)}` : ""].filter(Boolean).join(" · ") : "LOCKED";
  return { lines: [{ pts, fill: "bottom" }], label: `BEAT AT ${v.name} · ${label}`, grid: { cols: 4, rows: 2 },
    labels: [{ text: "2 S", x: 0.99, y: 0.02, align: "right" }] };
}
// EDIT 2: the mixer's output over two cycles: the driven sum (the line) and the same before the clip (the ghost)
function mix(e, m, ctx) {
  const v = voiceOf(e, m, ctx), g = 1 + (clamp(e[7], 0, 127) * 160) / 4096, cl = mixer(e, m, v, { drv: false });
  const y = sampleWave(mixer(e, m, v), 2, 240), pre = sampleWave((ph) => clamp(cl(ph) * g, -1.1, 1.1), 2, 240);
  let pk = 0, pp = 0;
  for (let i = 0; i < y.length; i++) { pk = Math.max(pk, Math.abs(y[i])); pp = Math.max(pp, Math.abs(cl(i / 120)) * g); }
  const shaved = pp > 0 ? Math.max(0, Math.round(20 * Math.log10(Math.max(pp, 1e-3) / Math.max(pk, 1e-3)))) : 0;
  return { lines: waveLines(y, { ghosts: [pre], scale: 1.1 }), label: `DRV ${(Math.round(g * 10) / 10)}X${shaved ? " · CLIP -" + shaved + " DB" : ""}`, grid: { cols: 4, rows: 4 } };
}
// EDIT 2: the ladder's response at the note (CUT + ENV + key tracking), EMPH's peak and the low end it costs (the input
// stage gives back a quarter); the mixer's partials through it
function flt(e, m, ctx) {
  const v = voiceOf(e, m, ctx), fc = cutoffHz(v.cut), k = v.k;
  const dbs = sumDb(ladder(fc, k), flat(20 * Math.log10(1 + k / 4)));
  const loss = Math.round(20 * Math.log10((1 + k / 4) / (1 + k))), labels = [];
  if (loss < 0) labels.push({ text: `LOW ${loss} DB`, x: 0.02, y: dbY(loss) + 0.04, align: "left", valign: "bottom" });
  if (k > 3.4) labels.push({ text: "SINGS", x: clamp(freqX(fc), 0.1, 0.9), y: 0.97, align: "center", valign: "top", color: "text" });
  return { lines: [stems(partials(mixer(e, m, v), v.f0), dbs), ...responseLines(dbs)], marks: [freqX(fc)], labels,
    label: `24 DB · ${fmtHz(fc)} · EMPH ${pct(e[6])}%`, grid: { cols: 3, rows: 3, logX: true } };
}
// the sound: two cycles of what comes out, the engine's loop run for a moment first (a note already sounding)
function out(e, m, ctx) {
  const v = voiceOf(e, m, ctx), y = resample(run(e, m, v), 400);
  let pk = 0;
  for (const s of y) pk = Math.max(pk, Math.abs(s));
  return { lines: waveLines(y, { scale: 0.75 }), label: `OUT · ${v.name}${pk < 0.02 ? " · SHUT" : ""}`, grid: { cols: 8, rows: 4 } };
}

export default {
  pages: ["OSC", "MIX+FLT"],
  defaults: [0, 0, 8, 100, 0, 70, 30, 20],
  // (eng_ladder.c LADDER_PRESETS: the 8 values, ENV > FLT, and TRN where it has one)
  examples: [
    { name: "MINI BASS", e: [0, 0, 6, 100, 90, 40, 50, 40], p: { [P.ED_FLT]: 50, [P.TRANS]: -24 } },
    { name: "MINI LEAD", e: [0, 2, 8, 110, 0, 62, 70, 50], p: { [P.ED_FLT]: 40 } },
    { name: "FAT BRASS", e: [0, 0, 12, 127, 60, 46, 30, 30], p: { [P.ED_FLT]: 44 } },
    { name: "RUBBER BAS", e: [2, 2, 4, 90, 0, 50, 40, 30], p: { [P.ED_FLT]: 60, [P.TRANS]: -24 } },
    { name: "TRI LEAD", e: [1, 1, 3, 100, 0, 80, 40, 10], p: { [P.ED_FLT]: 10 } },
    { name: "SWEEP PAD", e: [0, 0, 14, 127, 0, 30, 60, 20], p: { [P.ED_FLT]: 50 } },
  ],
  graphs: [
    { id: "oscs", title: "OSC 1 2 3", page: 1, h: 150, why: "the three oscillators side by side: each one's wave, interval and level (the third an octave down)" },
    { id: "beat", title: "BEAT", page: 1, h: 88, why: "how fast the detuned (or fifth-tuned) oscillators swell against each other: the fatness DTN gives" },
    { id: "flt", title: "LADDER 24 DB", page: 2, h: 150, why: "the 24 dB ladder at the note: CUT, EMPH's peak and the low end it costs, the mix's partials through it" },
    { id: "mix", title: "DRIVE", page: 2, h: 88, why: "the mixer driven into its soft clip: what DRV shaves off the sum before the filter" },
    { id: "out", title: "OUT", page: 0, h: 132, wide: true, color: "#6FC2C9", why: "the wave that comes out, the engine's own loop run here: the oscillators through the drive and the ladder" },
  ],
  draw: { oscs, beat, flt, mix, out },
};
