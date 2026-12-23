// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// NOISE's own pictures (firmware/src/eng_noise.c, noise_render), five of them for what a noise source needs shown:
//   SPECTRUM (EDIT 1)  the source's colour (MODE, COLR, the register's lines) as a faint ghost, and what FREQ / RES
//                      (the SVF morphing from low-pass to a narrow band-pass) leave of it: the sound's tone
//   SOURCE   (EDIT 1)  the raw source before the filter: white / pink / brown noise, DUST's impulses, the LFSR's bits
//                      (one period marked, and the pitch it repeats at) or META's sequence, one cycle a key period
//   GRAIN    (EDIT 2)  the output close up: the impulses DENS throws in, CRSH's hold steps and fewer bits, the clock
//   KEYS     (EDIT 2)  FREQ over the keyboard: TRK's slope around C4 (the faint line: a semitone a semitone)
//   DRIFT    (EDIT 2)  DRFT's slow random wander of FREQ (and the clock) over 8 s, the reach it may go to
// ENV and LFO stay (graphs.js): a noise sound is mostly its envelope (hats, snares, risers), the LFO on FLT its sweep.
import { FS, clamp, lerp, FREQS, RESP_N, freqX, cutoffHz, noteHz, NOTE16_C4, fmtHz, dbY, noise } from "./gr-core.js?v=5bda3adf";

const dB = (m) => 20 * Math.log10(Math.max(m, 1e-6));
const hzOf = (m) => noteHz(m && m.pitch16 ? m.pitch16 : NOTE16_C4);
const sclip = (x) => Math.tanh(clamp(x, -2, 2));
const pct = (v) => Math.round((v * 100) / 127) + "%";
const st = (v) => (v > 0 ? "+" : "") + v;

const MODES = ["ANLG", "DUST", "LFSR", "META"];
const LONG = ["L23", "L20", "L17", "L15", "L13", "L11", "L9", "L7"], BITS = [23, 20, 17, 15, 13, 11, 9, 7];
const TAPS = [0x420000, 0x90000, (1 << 16) | (1 << 13), 0x6000, 0x100d, 0x500, 0x110, 0x60];
const SEQ = [
  [[0xd13c50c1, 0x91c2f95c, 0xa58ded6c, 0x01fd533b], 127, 16128, -16384], [[0xdbd165f1, 0x9e46a1fd, 0x84c15692, 0x019b1ceb], 127, 16128, -16384],
  [[0x41008001, 0x00492402, 0x00824824, 0], 93, 16384, -3404], [[0x27179461, 0x03f566ed, 0, 0], 63, 15872, -16384],
  [[0x75a6c487, 0x02fca8cf, 0, 0], 63, 15872, -16384], [[0x05763e69, 0, 0, 0], 31, 15360, -16384],
  [[0x00000f59, 0, 0, 0], 15, 14336, -16384], [[0x0000001d, 0, 0, 0], 7, 12288, -16384],
];
const META = ["127", "127B", "93", "63", "63B", "31", "15", "7"];
const seqBit = (sel, j) => ((SEQ[sel][0][j >> 5] >>> (j & 31)) & 1 ? SEQ[sel][2] : SEQ[sel][3]);
const maskOf = (t) => { let k = t; k |= k >>> 1; k |= k >>> 2; k |= k >>> 4; k |= k >>> 8; k |= k >>> 16; return k >>> 0; };
const fmtF = (h) => (h < 10 ? Math.round(h * 10) / 10 + " HZ" : fmtHz(h));

// the values as noise_render reads them, at the key the pictures play (C4: TRK adds nothing there)
function vals(e, m) {
  const mode = e[0] & 3, sel = (e[5] >> 4) & 7, res = clamp(e[3], 0, 127);
  const colr = clamp((e[1] << 8) + ((m.shape ?? 64 << 8) - (64 << 8)), 0, 127 << 8) / 256;    // SHP moves COLR
  const cut = clamp((e[2] << 8) + (m.cutoff || 0), 0, 127 << 8);
  const k = (8192 - Math.trunc((res * 7800) / 127)) / 4096, mix = (res * 258) / 32768;
  const wf = 1 - (colr * 230) / 32768;
  const mk = Math.min(1279, Math.trunc((((127 << 8) - cut) >> 8) * 7 * wf) + 214 + (mode === 1 ? 512 : 0));
  const rate = mode <= 1 && e[5] ? Math.pow(2, (e[5] * 22) / 256) : 0;                       // impulses a second
  const clk = mode >= 2 ? e[7] : 0, f0 = hzOf(m);
  return { mode, sel, res, colr, cut, k, mix, gain: Math.pow(2, mk / 256), rate, crsh: mode < 2 ? e[7] : 0, clk, drft: e[6], f0, fclk: f0 * Math.pow(2, clk / 12) };
}
const colName = (c) => (c < 22 ? "WHITE" : c < 48 ? "W-PINK" : c < 80 ? "PINK" : c < 108 ? "P-BRWN" : "BROWN");

// ---- the spectrum ---------------------------------------------------------------------------------------------------
// |H| of the colour (Kellet's three pink poles, the brown leaky integrator, COLR's crossfade) at f
function colourH(f, colr) {
  if (!colr) return 1;
  const w = (2 * Math.PI * f) / FS, c = Math.cos(w), s = -Math.sin(w);
  const pole = (a, g) => { const re = 1 - a * c, im = -a * s, d = re * re + im * im; return [(g * re) / d, (-g * im) / d]; };
  const p = [pole(32690 / 32768, 3245 / 32768), pole(31555 / 32768, 9716 / 32768), pole(18678 / 32768, 17247 / 16384)];
  const pk = [(p[0][0] + p[1][0] + p[2][0] + 6055 / 32768) / 4, (p[0][1] + p[1][1] + p[2][1]) / 4];
  if (colr <= 64) { const cf = colr / 64; return Math.hypot(1 + (pk[0] - 1) * cf, pk[1] * cf); }
  const br = pole(32580 / 32768, 3480 / 32768), cf = (colr - 64) / 63;
  return Math.hypot(pk[0] + (br[0] - pk[0]) * cf, pk[1] + (br[1] - pk[1]) * cf);
}
// the SVF's low-pass morphing into a band-pass of 1.5 sqrt(k) (noise_render's y), |H| at f
function filterH(f, V) {
  const g = Math.tan((Math.PI * Math.min(cutoffHz(V.cut), 0.45 * FS)) / FS), w = Math.tan((Math.PI * Math.min(f, FS * 0.4999)) / FS) / g;
  const dr = 1 - w * w, di = V.k * w, d2 = dr * dr + di * di, b = 1.5 * Math.sqrt(V.k) * w;
  return Math.hypot(dr / d2 + ((b * di) / d2 - dr / d2) * V.mix, -di / d2 + ((b * dr) / d2 + di / d2) * V.mix);
}
// a line spectrum (harmonics of fund, magnitudes mag(k)) as an analyser holding its peaks: lines where the picture tells
// them apart, their envelope where it cannot
function lineSpec(fund, mag) {
  return FREQS.map((f) => {
    const k0 = Math.max(1, Math.ceil(f / 1.018 / fund)), k1 = Math.floor((f * 1.018) / fund);
    if (k1 >= k0) { let a = 0; for (let k = k0; k <= k1 && k - k0 < 64; k++) a = Math.max(a, mag(k)); return a; }
    const k = Math.max(1, Math.round(f / fund)), x = f / (k * fund), q = 30;
    return (mag(k) * (x / q)) / Math.hypot(1 - x * x, x / q);
  });
}
const sinc = (x) => (Math.abs(x) < 1e-9 ? 1 : Math.sin(Math.PI * x) / (Math.PI * x));
const metaH = {};
function source(V) {
  if (V.mode <= 1) {                                                   // white, plus the impulses (power a sample)
    const pw = (V.mode === 0 ? 1 : 0) + (V.rate ? (V.rate / FS) * 8.7 : 0);
    return FREQS.map(() => Math.sqrt(pw));
  }
  if (V.mode === 2) {                                                  // the register, a held level per clock
    const len = Math.pow(2, BITS[V.sel]) - 1, lvl = 1.27 * Math.sqrt(Math.max(1, FS / V.fclk) / 2);
    const env = (f) => (V.fclk >= FS ? 1.27 : lvl * Math.abs(sinc(f / V.fclk)));
    const sp = V.fclk / len;
    return sp < 15 ? FREQS.map(env) : lineSpec(sp, (k) => env(k * sp) * Math.sqrt(2 / len) * 1.27);
  }
  const L = SEQ[V.sel][1], H = metaH[V.sel] || (metaH[V.sel] = []);    // META: the sequence's own harmonics
  return lineSpec(V.fclk, (k) => {
    if (k > 4 * L) return 0;
    if (H[k] === undefined) {
      let re = 0, im = 0;
      for (let j = 0; j < L; j++) { const v = seqBit(V.sel, j) / 16384, a = (-2 * Math.PI * k * j) / L; re += v * Math.cos(a); im += v * Math.sin(a); }
      H[k] = ((2 * Math.hypot(re, im)) / L) * Math.abs(sinc(k / L)) * 1.4;
    }
    return H[k];
  });
}

// ---- noise_render in floating point -------------------------------------------------------------------------------
// the source's next value (w, before the colour): the generator, the register, the sequence
function srcGen(V, seed = 61) {
  const rn = noise(seed), thr = V.rate / FS, taps = TAPS[V.sel], inc = V.fclk / FS, L = SEQ[V.sel][1];
  let ph = 0, reg = (0x2b5f1 & maskOf(taps)) | 1;
  return () => {
    if (V.mode <= 1) {
      let w = V.mode === 0 ? rn() * 16384 : 0;
      if ((rn() + 1) / 2 < thr) { const a = 8192 + ((rn() + 1) / 2) * 32767; w += rn() > 0 ? a : -a; }
      return w;
    }
    if (V.mode === 2) {
      ph += inc;
      let ns = Math.min(64, Math.floor(ph)); ph -= Math.floor(ph);
      while (ns-- > 0) reg = (reg >>> 1) ^ (reg & 1 ? taps : 0);
      return reg & 1 ? 12000 : -12000;
    }
    const w = seqBit(V.sel, Math.floor(ph * L) % L); ph = (ph + inc) % 1;
    return w;
  };
}
function colourGen(V) {
  let b0 = 0, b1 = 0, b2 = 0, br = 0;
  const cf = V.colr <= 64 ? V.colr / 64 : (V.colr - 64) / 63;
  return (w) => {
    if (!V.colr) return w;
    b0 = clamp(b0 * (32690 / 32768) + w * (3245 / 32768), -65535, 65535);
    b1 = clamp(b1 * (31555 / 32768) + w * (9716 / 32768), -65535, 65535);
    b2 = b2 * (18678 / 32768) + w * (17247 / 16384);
    const pk = (b0 + b1 + b2 + w * (6055 / 32768)) / 4;
    if (V.colr <= 64) return w + (pk - w) * cf;
    br = clamp(br * (32580 / 32768) + w * (3480 / 32768), -65535, 65535);
    return pk + (br - pk) * cf;
  };
}
// n samples of the output at C4 (after a settling pre-roll); raw: the coloured source alone
function render(V, n, { pre = 600, raw = false } = {}) {
  const src = srcGen(V), col = colourGen(V), out = new Float32Array(n);
  const g = Math.tan((Math.PI * Math.min(cutoffHz(V.cut), 0.45 * FS)) / FS), a1 = 1 / (1 + g * (g + V.k)), a2 = g * a1, a3 = g * a2, bk = 1.5 * Math.sqrt(V.k);
  let ic1 = 0, ic2 = 0, dc = 0, hold = 0, held = 0;
  for (let i = -pre; i < n; i++) {
    const x = col(src());
    if (raw) { if (i >= 0) out[i] = x; continue; }
    const v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = clamp(2 * v1 - ic1, -150000, 150000); ic2 = clamp(2 * v2 - ic2, -150000, 150000);
    let y = (v2 + (v1 * bk - v2) * V.mix) * V.gain;
    const a = Math.abs(y);
    if (a > 24000) y = Math.sign(y) * (24000 + 8192 * sclip((a - 24000) / 16384));
    if (V.mode === 3) { dc += (y - dc) / 512; y -= dc; }
    if (V.crsh) {                                                      // CRSH: hold 1..16 samples, fewer bits
      if (--hold <= 0) { hold = 1 + Math.trunc(V.crsh / 8); const s = Math.pow(2, Math.trunc(V.crsh / 11)); held = Math.floor(y / s) * s; }
      y = held;
    }
    if (i >= 0) out[i] = y;
  }
  return out;
}
// a long stretch as an overview: each column's lowest and highest
function overview(y, cols = 200, k = 0.44 / 32768) {
  const n = y.length, pts = [];
  for (let c = 0; c < cols; c++) {
    let lo = 0, hi = 0;
    for (let i = Math.floor((c * n) / cols); i < Math.floor(((c + 1) * n) / cols); i++) { lo = Math.min(lo, y[i]); hi = Math.max(hi, y[i]); }
    pts.push([c / cols, clamp(0.5 + hi * k, 0, 1)], [(c + 0.5) / cols, clamp(0.5 + lo * k, 0, 1)]);
  }
  return pts;
}
// steps: a held level per step (the register's bits, a sequence), x 0..1 over n steps
const stepPts = (n, at, k) => { const pts = []; for (let j = 0; j < n; j++) { const y = 0.5 + at(j) * k; pts.push([j / n, y], [(j + 1) / n, y]); } return pts; };
const msOf = (n) => { const t = (n * 1000) / FS; return (t < 10 ? Math.round(t * 10) / 10 : Math.round(t)) + " MS"; };

// ---- the drift: the firmware's targets and lag, by 32-sample blocks ---------------------------------------------
const BLK = 32;
function driftPath(drft, seconds, pts) {
  const rn = noise(23), blocks = Math.round((seconds * FS) / BLK), every = Math.max(1, Math.floor(blocks / pts)), out = [];
  let tg = 0, cnt = 0, drift = 0;
  for (let b = 0; b <= blocks; b++) {
    if (--cnt <= 0) { tg = Math.round(rn() * 32767); cnt = 1024 + Math.floor(((rn() + 1) / 2) * 3071); }
    drift += ((tg * 16) - drift) / 1024;
    if (b % every === 0) {
      const d16 = ((drift / 2048) * drft * drft) / 16384, gain = 1 - ((1 - drift / 524288) / 2 * drft) / 256;
      out.push({ t: (b * BLK) / FS, st: d16 / 16, gain });
    }
  }
  return out;
}

// ---- the pictures --------------------------------------------------------------------------------------------------
const draw = {
  // SPECTRUM: the source and its colour (ghost), through FREQ / RES (the line), drawn with its loudest at +9 dB
  spectrum(e, m) {
    const V = vals(e, m), src = source(V);
    const col = FREQS.map((f, i) => dB(src[i] * colourH(f, V.colr) * V.gain));
    let out = FREQS.map((f, i) => col[i] + dB(filterH(f, V)));
    const top = Math.max(...out), sh = top > -60 ? 9 - top : 0;
    out = out.map((v) => v + sh);
    const fc = cutoffHz(V.cut), lines = [];
    if (top > -60) lines.push({ pts: col.map((v, i) => [i / RESP_N, dbY(v + sh)]), ghost: true });
    lines.push({ pts: out.map((v, i) => [i / RESP_N, dbY(v)]), fill: "bottom" });
    const what = V.mode === 2 ? LONG[V.sel] : V.mode === 3 ? "SEQ " + META[V.sel] : colName(V.colr);
    const silent = V.mode === 1 && !V.rate;
    return { lines, marks: [freqX(fc)], grid: { cols: 3, rows: 3, logX: true },
      label: silent ? "DUST · SILENT: DENS 0" : `${MODES[V.mode]} ${what} · ${V.res >= 64 ? "BP" : "LP"} ${fmtHz(fc)}` };
  },
  // SOURCE: the raw source before the filter
  source(e, m) {
    const V = vals(e, m);
    if (V.mode === 2) {                                                // the register's output bit, clock by clock
      const len = Math.pow(2, BITS[V.sel]) - 1, n = len <= 127 ? 140 : 96, taps = TAPS[V.sel], bits = [];
      let reg = (0x2b5f1 & maskOf(taps)) | 1;
      for (let j = 0; j < n; j++) { reg = (reg >>> 1) ^ (reg & 1 ? taps : 0); bits.push(reg & 1 ? 1 : -1); }
      const rep = V.fclk / len;
      return { lines: [{ pts: stepPts(n, (j) => bits[j], 0.36), fill: "mid" }], marks: len < n ? [len / n] : [], grid: { cols: 8, rows: 4 },
        label: `${LONG[V.sel]} · ${len} STEPS · ${rep >= 20 ? "TONE " + fmtF(rep) : "HISS"}` };
    }
    if (V.mode === 3) {                                                // two cycles of the sequence, a cycle a key period
      const L = SEQ[V.sel][1];
      return { lines: [{ pts: stepPts(2 * L, (j) => seqBit(V.sel, j % L) / 16384, 0.4), fill: "mid" }], marks: [0.5], grid: { cols: 8, rows: 4 },
        label: `SEQ ${META[V.sel]} · ${L} STEPS · ${fmtF(V.fclk)}` };
    }
    const n = V.mode === 1 ? (V.rate ? Math.round(clamp((10 * FS) / V.rate, 441, 22050)) : 441) : 441;
    const y = render(V, n, { raw: true, pre: 4000 });
    let pk = 1;
    for (const v of y) pk = Math.max(pk, Math.abs(v));
    if (V.mode === 1 && !V.rate) return { lines: [{ pts: [[0, 0.5], [1, 0.5]] }], grid: { cols: 8, rows: 4 }, label: "NO IMPULSES: DENS 0" };
    const k = 0.44 / pk;
    const pts = n > 600 ? overview(y, 200, k) : Array.from(y, (v, i) => [i / (n - 1), 0.5 + v * k]);
    return { lines: [{ pts, fill: "mid" }], grid: { cols: 8, rows: 4 },
      label: V.mode === 1 ? `DUST · ${Math.round(V.rate)}/S · ${msOf(n)}` : `${colName(V.colr)}${V.rate ? " + " + Math.round(V.rate) + "/S" : ""} · ${msOf(n)}` };
  },
  // GRAIN: the output close up (after the filter): the impulses, CRSH's steps, the clocked tone
  grain(e, m) {
    const V = vals(e, m);
    let n, label;
    if (V.crsh) { n = 220; label = `HOLD ${1 + Math.trunc(V.crsh / 8)} · ${16 - Math.trunc(V.crsh / 11)} BIT`; }
    else if (V.mode >= 2) { n = 505; label = `CLK ${st(V.clk)} ST · ${fmtF(V.fclk)}`; }
    else { n = V.rate ? Math.round(clamp((12 * FS) / V.rate, 2048, 44100)) : 4096; label = (V.rate ? `${Math.round(V.rate)} IMPULSES/S` : "NO IMPULSES") + " · " + msOf(n); }
    const y = render(V, n);
    let pk = 4096;                                                     // (close up: CRSH's steps fill the height)
    if (V.crsh) for (const v of y) pk = Math.max(pk, Math.abs(v));
    const pts = n > 600 ? overview(y) : V.crsh ? stepPts(n, (j) => y[j] / pk, 0.44) : Array.from(y, (v, i) => [i / (n - 1), 0.5 + clamp(v / 32768, -1, 1) * 0.44]);
    return { lines: [{ pts, fill: "mid" }], grid: { cols: 8, rows: 4 }, label };
  },
  // KEYS: FREQ's cutoff over the keys C1..C8, TRK's slope through C4; the faint line: a semitone a semitone
  keys(e, m) {
    const cutAt = (note, trk) => clamp((e[2] << 8) + (m.cutoff || 0) + Math.trunc(((note - 60) * 16 * trk * 151) / 1024), 0, 127 << 8);
    const Y = (q) => 0.06 + (q / (127 << 8)) * 0.86, line = (trk) => Array.from({ length: 43 }, (_, i) => [i / 42, Y(cutAt(24 + i * 2, trk))]);
    return { lines: [{ pts: line(127), ghost: true }, { pts: line(e[4]), fill: "bottom" }], dots: [[36 / 84, Y(cutAt(60, e[4]))]],
      labels: [{ text: "C1", x: 0.01, y: 0.02 }, { text: "C4", x: 36 / 84, y: 0.02, align: "center" }, { text: "C8", x: 0.99, y: 0.02, align: "right" }],
      label: `TRK ${pct(e[4])} · C4 ${fmtHz(cutoffHz(cutAt(60, e[4])))}`, grid: { cols: 7, rows: 4 } };
  },
  // DRIFT: 8 s of FREQ's wander in semitones (the level follows it, down to -6 dB), the reach it may take as ghosts
  drift(e, m) {
    const V = vals(e, m), reach = (16 * V.drft * V.drft) / 16129, Y = (s) => 0.5 + (s / 16) * 0.44;
    const path = driftPath(V.drft, 8, 240), lines = [];
    if (reach) lines.push({ pts: [[0, Y(reach)], [1, Y(reach)]], ghost: true }, { pts: [[0, Y(-reach)], [1, Y(-reach)]], ghost: true });
    lines.push({ pts: path.map((q) => [q.t / 8, Y(q.st)]), fill: "mid" });
    const low = Math.min(...path.map((q) => q.gain));
    return { lines, grid: { cols: 8, rows: 4 },
      label: V.drft ? `±${Math.round(reach * 10) / 10} ST ${V.mode >= 2 ? "FREQ+CLK" : "FREQ"} · ${Math.round(dB(low))} DB` : "DRFT 0 · STILL" };
  },
};

export default {
  pages: ["SRC", "MOVE"],
  defaults: [0, 64, 80, 30, 64, 0, 0, 0],
  examples: [
    { name: "WIND", e: [0, 64, 70, 100, 127, 0, 70, 0] }, { name: "RAIN", e: [1, 30, 88, 80, 64, 105, 40, 0] },
    { name: "NZ ARCADE", e: [2, 0, 127, 0, 127, 112, 0, 84] }, { name: "NZ METAL", e: [3, 0, 100, 40, 100, 32, 0, 0] },
    { name: "OCEAN", e: [0, 100, 50, 20, 0, 0, 110, 0] }, { name: "BITCRUSH", e: [0, 40, 90, 40, 64, 0, 0, 100] },
  ],
  graphs: [
    { id: "spectrum", title: "SPECTRUM", page: 1, wide: true, why: "the source's colour (faint) and what FREQ and RES leave of it: the noise's tone" },
    { id: "source", title: "SOURCE", page: 1, why: "the raw source before the filter: smooth or rough noise, sparse impulses, or a register's bits and the pitch they repeat at" },
    { id: "grain", title: "GRAIN", page: 2, why: "the sound up close: how dense the impulses are, CRSH's held steps, the clocked tone" },
    { id: "keys", title: "KEYS", page: 2, why: "how FREQ follows the keyboard with TRK, against a semitone a semitone" },
    { id: "drift", title: "DRIFT", page: 2, h: 132, why: "how far and how slowly DRFT makes FREQ (and the clock) wander, with the level" },
  ],
  draw,
};
