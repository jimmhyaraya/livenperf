// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// J-8's and J-OBX's pictures (LIVEnPERF 2.6; shared/engines/je_j8.c, je_obx.c): both are two oscillators, a mix and a low-pass of 12 or
// 24 dB with an envelope of its own, and both have the FILTER on EDIT 1 and the OSC on EDIT 2. What a player needs to see: the filter with
// its slope, the high-pass before it (J-8) and where its envelope takes it; and what the two oscillators make together, each alone behind.
import { P, PE0, FREQS, clamp, frac, tri, noise, sampleWave, waveLines, responsePicture, onePole, ladder, cutoffHz, fmtHz } from "./gr-core.js?v=bdb0ba67";

const X = PE0 + 8, OCT_OBX = Math.log2(16000 / 30) / 127;             // (the own values' first id; J-OBX's cutoff: octaves a step)
const own = (ctx, k, def) => (ctx.p.length > X + k ? ctx.p[X + k] | 0 : def);   // (a sound with no own values: the engine's defaults)
// a 2-pole low-pass of damping k at fc, and a 4-pole one whose feedback gives back `back` of the lows it takes
const lp12 = (fc, k) => FREQS.map((f) => { const x = f / fc; return -20 * Math.log10(Math.max(1e-6, Math.hypot(1 - x * x, k * x))); });
const lp24 = (fc, k, back) => ladder(fc, k).map((d) => d + 20 * Math.log10(1 + back * k));
const plus = (a, b) => a.map((d, i) => d + b[i]);

const NZ = (() => { const f = noise(7); return Array.from({ length: 240 }, f); })();

const J8 = {
  w1: ["TRI", "SAW", "PLS", "SQR"], w2: ["SIN", "SAW", "PLS", "NOIS"],
  fc: (cut) => clamp(16 * Math.pow(2, (10.2877 * cut) / 127), 16, 20000),
  k: (r) => { const x = clamp(r, 0, 127) / 127; return 3.85 * x * (0.35 + 0.65 * x); },
  env: (e) => (9 * clamp(e[2], 0, 127)) / 127,                         // (octaves, the envelope at its top)
  resp(fc, e, ctx) {
    const k = J8.k(e[1]), hp = clamp(own(ctx, 3, 0), 0, 127), s24 = own(ctx, 5, 1) !== 0;
    // (12 dB: the tap after the second stage of the same loop: the fourth's less two one-poles)
    const four = lp24(fc, k, 0.35), l = s24 ? four : four.map((d, i) => d + 10 * Math.log10(1 + (FREQS[i] / fc) ** 2) * 2);
    return hp ? plus(l, onePole("HP", 16 * Math.pow(2, (7.6439 * hp) / 127))) : l;
  },
  s24: (ctx) => own(ctx, 5, 1) !== 0, gains: (m) => [1 - m / 127, m / 127], width: (ctx) => 0.5 - (0.45 * clamp(own(ctx, 2, 0), 0, 127)) / 127, noise: () => 0,
};
const OBX = {
  w1: ["TRI", "SAW", "PLS", "S+P"], w2: ["TRI", "SAW", "PLS", "S+P"],
  fc: (cut) => cutoffHz(clamp(cut, 0, 127) << 8),
  k: (r) => clamp(r, 0, 127) / 127,
  env: (e) => ((94 * clamp(e[2], -64, 63)) / 63) * OCT_OBX,
  resp: (fc, e, ctx) => (OBX.s24(ctx) ? lp24(fc, 0.41 + 3.49 * OBX.k(e[1]), 0) : lp12(fc, 1.74 - 1.69 * OBX.k(e[1]))),
  s24: (ctx) => own(ctx, 5, 0) !== 0, gains: (m) => [Math.min(1, (127 - m) / 63), Math.min(1, m / 63)], width: (ctx) => clamp(0.5 + own(ctx, 2, 0) / 128, 0.04, 0.96), noise: (ctx) => clamp(own(ctx, 3, 0), 0, 127) / 127,
};
const osc = (n, ph, w) => {
  const x = frac(ph), s = 2 * x - 1, q = x < w ? 1 : -1;
  switch (n) {
    case "TRI": return tri(ph);
    case "SAW": return s;
    case "PLS": return q;
    case "SQR": return x < 0.5 ? 1 : -1;
    case "S+P": return 0.64 * (s + q);
    case "NOIS": return NZ[Math.floor(ph * 60) % NZ.length];
    default: return Math.sin(2 * Math.PI * x);
  }
};
const make = (M) => {
  function vcf(e, m, ctx) {
    const fc = M.fc(e[0]), oct = M.env(e), top = clamp(fc * Math.pow(2, oct), 16, 20000), moved = Math.abs(Math.log2(top / fc)) > 0.05;
    return responsePicture(M.resp(fc, e, ctx), { fc, ghost: moved ? M.resp(top, e, ctx) : null,
      label: `${M.s24(ctx) ? 24 : 12} DB · ${fmtHz(fc)}${moved ? " > " + fmtHz(top) : ""}` });
  }
  function oscs(e, m, ctx) {
    const [a, b] = M.gains(clamp(e[3], 0, 127)), n1 = M.w1[e[4] & 3], n2 = M.w2[e[5] & 3], w = M.width(ctx), nz = M.noise(ctx);
    const r = Math.pow(2, e[6] / 12 + e[7] / 1200), at = (g1, g2, g3) => sampleWave((ph) => g1 * osc(n1, ph, w) + g2 * osc(n2, ph * r, w) + (g3 ? g3 * NZ[Math.floor(ph * 60) % NZ.length] : 0));
    const side = a > 0 && b > 0 ? [at(a, 0, 0), at(0, b, 0)] : [];
    return { lines: waveLines(at(a, b, nz), { ghosts: side }), grid: { cols: 8, rows: 4 },
      label: b <= 0 ? n1 : a <= 0 ? n2 : `${n1} + ${n2}${e[6] ? ` ${e[6] > 0 ? "+" : ""}${e[6]} ST` : ""}` };
  }
  return { vcf, oscs };
};
const ex = (name, e, [a, d, s, r]) => ({ name, e, p: { [P.ATK]: a, [P.DEC]: d, [P.SUS]: s, [P.REL]: r } });
const def = (M, defaults, examples) => ({
  pages: ["FILTER", "OSC"], new26: true, ghost: false, defaults, examples,
  graphs: [
    { id: "vcf", title: "FILTER", page: 1, h: 132, why: "the low-pass with its slope, and where its envelope takes it" },
    { id: "oscs", title: "OSC 1 2", page: 2, h: 132, why: "what the two oscillators make together, each alone behind" },
  ],
  draw: make(M),
});
export const JU8 = def(J8, [100, 0, 0, 64, 1, 1, 0, 5], [ex("BIG BRASS", [55, 15, 70, 64, 1, 1, 0, 3], [35, 65, 100, 62]), ex("TWIN BASS", [75, 25, 55, 64, 1, 1, -12, 5], [0, 80, 100, 42])]);
export const JOBX = def(OBX, [70, 48, 30, 64, 1, 1, 0, 9], [ex("INIT", [100, 0, 0, 0, 1, 1, 0, 0], [0, 64, 127, 16])]);
