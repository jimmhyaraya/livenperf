// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor 2.0, the sound's live pictures: the shared part. The firmware's tables and curves (tools/gen_tables.py,
// dsp.c, voice.c) as plain numbers, the oscillator shapes, the filter responses, the ENV and LFO pictures, and the
// picture format every engine (gr-*.js) returns. Nothing here draws or talks to the unit: graphs.js draws.
//
// A picture: { lines: [{ pts: [[x, y], ...] (0..1, y up), ghost?: true, fill?: "bottom" | "mid" }], dots?: [[x, y]],
//   marks?: [x], bars?: [{ x0, x1, y0, y1, ghost? }], labels?: [{ text, x, y, align? }], label?: "the summary, top right",
//   boxes?: [{ x0, x1, y0, y1, fill?, text?, ghost? }], grid?: { cols, rows, logX? } }
// labels: { text, x, y, align: left | center | right, valign?: top | middle | bottom (at y; without it, y < 0.5 puts it
//   under the picture), color?: "text" | "line" (the panel's) | the dim default }
// A ghost line is where the sound goes when it moves (the ENV's peak on the filter, the shape swept): drawn faint.

export const FS = 44100;
export const clamp = (x, a, b) => (x < a ? a : x > b ? b : x);
export const lerp = (a, b, k) => a + (b - a) * k;

// ---- the firmware's parameter ids (core.h): the sound's values p[] are indexed by them ----------------------------
export const P = {
  LEVEL: 0, ATK: 1, DEC: 2, SUS: 3, REL: 4, ED_FLT: 5, ED_PIT: 6, ED_SHP: 7, ED_FX: 8,
  LRATE: 9, LWAVE: 10, LPHASE: 11, LFADE: 12, LD_PIT: 13, LD_FLT: 14, LD_SHP: 15, LD_AMP: 16,
  TRANS: 28, VOICE: 37, GLIDE: 38, DETUNE: 44, TFLT: 50,
  FTYPE: 58, ESYNC: 59, LSYNC: 60, LTRIG: 61, LPOL: 62, AT: 63, E0: 64,
};
export const PE0 = 64;

// ---- tables (tools/gen_tables.py) -----------------------------------------------------------------------------------
export const timeMs = (v) => Math.pow(10000, clamp(v, 0, 127) / 127);                 // ATK DEC REL FADE GLIDE: 1 ms .. 10 s
export const lfoHz = (v) => 0.05 * Math.pow(800, clamp(v, 0, 127) / 127);            // RATE: 0.05 .. 40 Hz
// CUT as the engines feed it: 0..127 << 8 (a fraction between table points, as tsvf_coef interpolates g)
export const cutoffHz = (q8) => 30 * Math.pow(16000 / 30, clamp(q8, 0, 127 << 8) / 256 / 127);
export const cutoffHzOf = (v) => cutoffHz(v * 256);
export const svfG = (q8) => {                                                                   // SVF_G, interpolated as tsvf_coef
  const c = clamp(q8, 0, 127 << 8), i = c >> 8, g = (k) => Math.tan(Math.PI * Math.min(30 * Math.pow(16000 / 30, k / 127), 0.45 * FS) / FS);
  return i < 127 ? lerp(g(i), g(i + 1), (c & 255) / 256) : g(127);
};
// ENV SYNC (params.c ESYNC_UNITS): ATK DEC REL as note values, 0..127 over 25 of them, in 1/384 of a bar (a quarter 96)
const ESYNC_UNITS = [0, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48, 64, 72, 96, 128, 144, 192, 256, 288, 384, 576, 768, 1152, 1536];
export const esyncMs = (v, bpm = 120) => Math.max(1, (ESYNC_UNITS[((clamp(v, 0, 127) | 0) * 25) >> 7] * 60000) / bpm / 96);
const LSYNC_PULSES = [0, 384, 192, 96, 48, 24, 12, 8, 6, 4, 3];                     // voice.c: a cycle in 24ths of a beat
export const NOTE16_C4 = 60 * 16;                                                       // the pitch the pictures play (1/16 st)
export const noteHz = (p16) => 440 * Math.pow(2, (p16 / 16 - 69) / 12);

// ---- oscillator shapes, in the firmware's units: one cycle = phase 0..1, value -1..1 (Q15 / 32768) -------------------
export const frac = (x) => x - Math.floor(x);
export const saw = (ph) => 2 * frac(ph) - 1;                                            // osc_saw (rising)
export const sine = (ph) => Math.sin(2 * Math.PI * frac(ph));                          // osc_sine
export const tri = (ph) => { const s = frac(ph); return s < 0.5 ? 4 * s - 1 : 3 - 4 * s; }; // osc_tri: -1 at 0, +1 at 1/2
// osc_pulse: (saw(ph) - saw(ph + pw)) / 2, so -pw .. 1 - pw (its DC offset kept: what the filter sees)
export const pulse = (ph, pw = 0.5) => (saw(ph) - saw(ph + pw)) / 2;
export const square = (ph) => (frac(ph) < 0.5 ? 1 : -1);
export const tanh2 = (x) => Math.tanh(2 * clamp(x, -1, 1));                             // softclip(x) of dsp.c, x and y in -1..1
// a pseudo-random but fixed stream for noise in pictures (the same picture each time)
export function noise(seed = 1) { let s = (seed * 2654435761) >>> 0 || 1; return () => { s ^= s << 13; s >>>= 0; s ^= s >>> 17; s ^= s << 5; s >>>= 0; return (s / 4294967296) * 2 - 1; }; }

// n samples of f over `cycles` cycles of the base pitch (f(ph) gets the base's phase in cycles: 0..cycles)
export const WAVE_N = 400;
export function sampleWave(f, cycles = 2, n = WAVE_N) {
  const y = new Float32Array(n + 1);
  for (let i = 0; i <= n; i++) y[i] = f((i / n) * cycles, i / n);
  return y;
}

// ---- filter responses: magnitude in dB at each of FREQS -------------------------------------------------------------
export const F_LO = 20, F_HI = 20000, RESP_N = 200;
export const FREQS = Array.from({ length: RESP_N + 1 }, (_, i) => F_LO * Math.pow(F_HI / F_LO, i / RESP_N));
export const freqX = (hz) => Math.log(clamp(hz, F_LO, F_HI) / F_LO) / Math.log(F_HI / F_LO);
const db = (m) => 20 * Math.log10(Math.max(m, 1e-6));
// the trapezoidal SVF (dsp.c tsvf_coef: damping k = 2 .. ~0.15 by RES 0..127; g = tan(pi fc / FS) from SVF_G): exact,
// because the bilinear transform maps f to the analog prototype at tan(pi f / FS) / g. type "LP" (tsvf_lp, peak 1/k at
// the cutoff), "BP" (the band-pass v1 of ANALOG, 1/k at the cutoff), "HP" (in - k v1 - v2)
export function svf(type, cutQ8, res) {
  const g = svfG(cutQ8), k = (8192 - Math.trunc((clamp(res, 0, 127) * 7600) / 127)) / 4096;
  return FREQS.map((f) => {
    const w = Math.tan((Math.PI * Math.min(f, FS * 0.4999)) / FS) / g;              // Ω
    const re = 1 - w * w, im = k * w, den = Math.hypot(re, im);
    const m = type === "HP" ? (w * w) / den : type === "BP" ? w / den : 1 / den;
    return db(m);
  });
}
export const svfK = (res) => (8192 - Math.trunc((clamp(res, 0, 127) * 7600) / 127)) / 4096;
// a one-pole low pass / high pass at fc (Hz), for tone controls and simple engines
export const onePole = (type, fc) => FREQS.map((f) => { const x = f / fc, m = type === "HP" ? x / Math.hypot(1, x) : 1 / Math.hypot(1, x); return db(m); });
// an n-pole ladder (four one-poles in a loop with feedback k: 0 none, ~4 self-oscillation), analog prototype at fc (Hz)
export function ladder(fc, k, poles = 4) {
  return FREQS.map((f) => {
    const x = f / fc;                                    // H1 = 1 / (1 + j x); H = H1^n / (1 + k H1^n)
    let re = 1, im = 0;
    const a = 1 / (1 + x * x), hr = a, hi = -x * a;      // one pole
    for (let i = 0; i < poles; i++) { const r = re * hr - im * hi; im = re * hi + im * hr; re = r; }
    const dr = 1 + k * re, di = k * im;
    return db(Math.hypot(re, im) / Math.hypot(dr, di));
  });
}
// a peak (resonator) of gain g (linear, at its centre) and quality q at fc: a band-pass for formants and bodies
export const peak = (fc, q, g = 1) => FREQS.map((f) => { const x = f / fc, d = Math.hypot(1 - x * x, x / q); return db((g * (x / q)) / d); });
export const flat = (dbv = 0) => FREQS.map(() => dbv);
export const sumDb = (...cs) => FREQS.map((_, i) => cs.reduce((a, c) => a + c[i], 0));     // filters in series
export function addLin(...cs) { return FREQS.map((_, i) => db(cs.reduce((a, c) => a + Math.pow(10, c[i] / 20), 0))); }   // in parallel

// ---- picture builders -----------------------------------------------------------------------------------------------
// a wave: y samples (-1..1, of the base's cycles) as a line, centred, scaled so the loudest of `all` nearly fills it
export function waveLines(ys, { ghosts = [], fill = true, scale = null } = {}) {
  const all = [ys, ...ghosts];
  let pk = scale;
  if (pk == null) { pk = 0.05; for (const y of all) for (const v of y) pk = Math.max(pk, Math.abs(v)); }
  const k = 0.44 / pk, n = ys.length - 1;
  const pts = (y) => Array.from(y, (v, i) => [i / n, 0.5 + v * k]);
  return [...ghosts.map((g) => ({ pts: pts(g), ghost: true })), { pts: pts(ys), fill: fill ? "mid" : undefined }];
}
// a response (dB over FREQS) as a line, -36 .. +18 dB, filled to the bottom
export const DB_LO = -36, DB_HI = 18;
export const dbY = (d) => (clamp(d, DB_LO, DB_HI) - DB_LO) / (DB_HI - DB_LO);
export function responseLines(dbs, { ghosts = [], fill = true } = {}) {
  const pts = (d) => d.map((v, i) => [i / RESP_N, dbY(v)]);
  return [...ghosts.map((g) => ({ pts: pts(g), ghost: true })), { pts: pts(dbs), fill: fill ? "bottom" : undefined }];
}
// (UX 2026-12-25) rounded as the knobs beside them and the unit do: 3.36 S, 43 MS, .411 HZ, 1.0 KHZ
export const fmtHz = (x) => { const h = Math.round(x); return h >= 10000 ? Math.round(h / 1000) + " KHZ" : h >= 1000 ? (Math.floor(h / 100) / 10).toFixed(1) + " KHZ" : h + " HZ"; };
export const fmtTime = (x) => { const t = Math.round(x * 10); return t < 100 ? (t / 10).toFixed(1) + " MS" : t < 10000 ? Math.floor((t + 5) / 10) + " MS" : t < 100000 ? (Math.floor(t / 100) / 100).toFixed(2) + " S" : (Math.floor(t / 1000) / 10).toFixed(1) + " S"; };
export const fmtLfo = (x) => { const h = Math.round(x * 1000); return (h < 1000 ? (h / 1000).toFixed(3).replace(/^0/, "") : h < 9995 ? (Math.floor((h + 5) / 10) / 100).toFixed(2) : (Math.floor((h + 50) / 100) / 10).toFixed(1)) + " HZ"; };
// the usual response picture: the curve, the cutoff marked, "LP · 1.2 KHZ · RES 30" (marks the frequency axis too)
export function responsePicture(dbs, { fc = null, ghost = null, label = "" } = {}) {
  return { lines: responseLines(dbs, { ghosts: ghost ? [ghost] : [] }), marks: fc ? [freqX(fc)] : [], label, grid: { cols: 3, rows: 3, logX: true } };
}
export function wavePicture(ys, { ghost = null, label = "", ghosts = null } = {}) {
  return { lines: waveLines(ys, { ghosts: ghosts || (ghost ? [ghost] : []) }), label, grid: { cols: 8, rows: 4 } };
}
// bars: values 0..1 (or -1..1 with bip) side by side, with their names under them
export function barsPicture(vals, { names = [], bip = false, label = "" } = {}) {
  const n = vals.length, w = 1 / n, bars = [], labels = [], lo = names.length ? 0.2 : 0.08, hi = 0.92;   // (room for the names)
  vals.forEach((v, i) => {
    const x0 = i * w + w * 0.18, x1 = (i + 1) * w - w * 0.18, mid = bip ? (lo + hi) / 2 : lo;
    const y = bip ? mid + clamp(v, -1, 1) * (hi - lo) / 2 : lo + clamp(v, 0, 1) * (hi - lo);
    bars.push({ x0, x1, y0: lo, y1: hi, ghost: true }, { x0, x1, y0: Math.min(mid, y), y1: Math.max(mid, y) });
    if (names[i] != null) labels.push({ text: String(names[i]), x: (x0 + x1) / 2, y: 0.02, align: "center" });
  });
  return { lines: [], bars, labels, label, grid: { cols: 0, rows: 4 } };
}

// ---- the sound's modulation at rest and at the ENV's peak (voice.c: m.cutoff, m.shape) --------------------------------
// m: { cutoff (0..127 << 8, added to the engine's CUT), shape (64 << 8 at rest), pitch16, env (0..1) } as vmod_t
export function modsOf(p) {
  const rest = { cutoff: 0, shape: 64 << 8, pitch16: NOTE16_C4, env: 0, vel: 100 };
  const pkEnv = 1;                                                           // (the ENV at its peak, 1.0)
  const peakM = { cutoff: Math.trunc(32767 * pkEnv * (p[P.ED_FLT] | 0) / 128), shape: (64 << 8) + Math.trunc(32767 * pkEnv * (p[P.ED_SHP] | 0) / 128), pitch16: NOTE16_C4, env: pkEnv, vel: 100 };
  return { rest, peak: peakM };
}
export const sameLines = (a, b) => a.length === b.length && a.every((l, i) => l.pts.length === b[i].pts.length && l.pts.every((q, j) => Math.abs(q[1] - b[i].pts[j][1]) < 1e-4));

// ---- the ENV (voice.c env_tick): the attack linear to 1, the decay exponential to SUS, held, the release exponential ---
// each stage's width on the picture grows with the square root of its time (10 s next to 1 ms stays readable)
export function envPicture(p, { bpm = 120, own = null, law = null } = {}) {
  const sync = !!p[P.ESYNC], t = (v) => (sync ? esyncMs(v, bpm) : timeMs(v));
  const j = !sync && law, fd = j && j.fall(p[P.DEC]), fr = j && j.fall(p[P.REL]), exp = (u) => Math.exp(-4.6 * u);   // (law: an engine's own times, gr-j106.js)
  const fall = j ? fd.at : exp, rel = j ? fr.at : exp;
  const ta = j ? j.atkMs(p[P.ATK]) : t(p[P.ATK] | 0), td = j ? fd.ms : t(p[P.DEC] | 0), tr = j ? fr.ms : t(p[P.REL] | 0), sus = clamp((p[P.SUS] | 0) / 127, 0, 1);
  const wOf = (ms) => 0.03 + Math.sqrt(ms / 10000);
  const wa = wOf(ta), wd = wOf(td), wh = 0.35, wr = wOf(tr), tot = wa + wd + wh + wr;
  const X = (u) => 0.02 + (u / tot) * 0.96, pts = [];
  for (let i = 0; i <= 24; i++) pts.push([X((i / 24) * wa), (i / 24) * 0.9]);
  // decay: env += (sus - env) * k each tick, k for "99 % of the way in td": exp(-4.6 u)
  for (let i = 1; i <= 40; i++) { const u = i / 40; pts.push([X(wa + u * wd), 0.9 * (sus + (1 - sus) * fall(u))]); }
  const s = 0.9 * (sus + (1 - sus) * fall(1));
  pts.push([X(wa + wd + wh), s]);
  for (let i = 1; i <= 40; i++) { const u = i / 40; pts.push([X(wa + wd + wh + u * wr), s * rel(u)]); }
  pts.push([X(tot), 0]);
  const ms = fmtTime;
  return {
    lines: [{ pts, fill: "bottom" }],
    dots: [[X(wa), 0.9], [X(wa + wd), s], [X(wa + wd + wh), s]],
    marks: [X(wa), X(wa + wd), X(wa + wd + wh)],
    label: own || `A ${ms(ta)} · D ${ms(td)} · S ${Math.round(sus * 100)}% · R ${ms(tr)}`,
    grid: { cols: 8, rows: 4 },
  };
}

// ---- the LFO (voice.c lfo_wave, track_lfo_tick): its wave over the time it takes, PHS where a note starts it, FADE
// bringing it in, POL UNI 0..1; SYNC a note value of the tempo. A fixed stretch of time, so RATE shows as speed
export const LFO_WAVES = ["SIN", "TRI", "SAW", "SQR", "S&H"];
export function lfoAt(wave, ph, rnd = 0) {
  switch (wave) {
    case 1: return tri(ph);
    case 2: return saw(ph);
    case 3: return frac(ph) < 0.5 ? 1 : -1;
    case 4: return rnd;
    default: return sine(ph);
  }
}
export function lfoPicture(p, { bpm = 120, seconds = null, law: j = null, vals = {} } = {}) {
                                                  // (law, J-106: its own RATE; FADE is a DELAY there: silence, then up)
  const syncK = p[P.LSYNC] | 0, wave = clamp(p[P.LWAVE] | 0, 0, 4), uni = !!p[P.LPOL];
  const hz = syncK ? (24 / LSYNC_PULSES[clamp(syncK, 1, 10)]) * (bpm / 60) : j ? j.hz(p[P.LRATE]) : lfoHz(p[P.LRATE] | 0);
  const span = seconds || clamp(3 / hz, 0.25, 4);                             // (about three cycles, 0.25 .. 4 s)
  const [hold, fadeMs] = !p[P.LFADE] ? [0, 0] : j ? j.delay(p[P.LFADE]) : [0, timeMs(p[P.LFADE])], ph0 = ((p[P.LPHASE] | 0) & 127) / 128;
  const N = 480, pts = [], env = [], rn = noise(7), mix = vals && vals.lfoMix;
  // (vals.lfoMix, J-PRO: SAW, TRI, SQUARE summed, a bit each: SAW and SQUARE go up from the note, twice as far, TRI about it; -1 .. 2 at most)
  const hi = mix & 5 ? 2 : 1, y = (v) => (uni ? 0.08 + (v / ((hi + 1) / 2)) * 0.84 : 0.08 + ((v + 1) / (hi + 1)) * 0.84);
  let cyc = -1, r = 0;
  for (let i = 0; i <= N; i++) {
    const tt = (i / N) * span, ph = ph0 + tt * hz, c = Math.floor(ph);
    if (c !== cyc) { cyc = c; r = rn(); }
    let v = mix == null ? lfoAt(wave, ph, r) : clamp([2, 1, 3].reduce((s, w, b) => s + (mix >> b & 1 ? lfoAt(w, ph, r) + (w === 1 ? 0 : 1) : 0), 0), -1, 2);
    if (uni) v = (v + 1) / 2;
    const f = fadeMs ? clamp((tt * 1000 - hold) / fadeMs, 0, 1) : 1;
    pts.push([i / N, y(v * f)]);
    if (fadeMs) env.push([i / N, y(f * (uni ? (hi + 1) / 2 : hi))]);
  }
  const rate = syncK ? ["", "4BAR", "2BAR", "1BAR", "1/2", "1/4", "1/8", "8T", "1/16", "16T", "1/32"][clamp(syncK, 1, 10)] : fmtLfo(hz);
  const lines = [];
  if (hi > 1 && !uni) lines.push({ pts: [[0, y(0)], [1, y(0)]], ghost: true });   // (the note)
  if (fadeMs) lines.push({ pts: env, ghost: true });
  lines.push({ pts, fill: uni ? "bottom" : undefined });
  return { lines, label: `${mix == null ? LFO_WAVES[wave] : [2, 1, 3].filter((_, b) => mix >> b & 1).map((w) => LFO_WAVES[w]).join("+") || "OFF"} · ${rate}${uni ? " · UNI" : ""}${fadeMs ? (j ? " · DELAY" : " · FADE") : ""}`, grid: { cols: 8, rows: 4 }, marks: [] };
}
