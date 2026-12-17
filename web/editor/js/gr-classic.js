// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// The pictures of the classic subtractive engines: ANALOG (eng_analog.c) ... Each engine: { pages, defaults, examples,
// osc(e, m, ctx), filter(e, m, ctx) } (graphs.js): e its 8 values, m the modulation as vmod_t (cutoff, shape, pitch16),
// ctx.p the whole sound. Each follows its C source: the same waves, mix, cutoff sum and filter.
import { P, clamp, saw, sine, tri, pulse, sampleWave, svf, cutoffHz, wavePicture, responsePicture, fmtHz, tanh2, noise, NOTE16_C4 } from "./gr-core.js";

// ---- ANALOG: two oscillators (SAW SQR TRI SIN PWM, SYNC, SUB), noise, drive, the SVF LP / BP / HP ------------------------
const AN_WAVES = ["SAW", "SQR", "TRI", "SIN", "PWM", "SYNC", "SUB"];
const ANALOG = {
  pages: ["OSC", "FLT"],
  defaults: [0, 10, 64, 0, 90, 30, 0, 64],
  examples: [
    { name: "808 BOOM", e: [3, 0, 0, 0, 127, 0, 48, 0] }, { name: "ACID SAW", e: [0, 0, 0, 0, 36, 112, 44, 64], p: { [P.ED_FLT]: 52 } },
    { name: "REESE", e: [0, 22, 64, 0, 56, 22, 36, 40] }, { name: "WARM PAD", e: [4, 12, 64, 6, 52, 8, 0, 32], p: { [P.LD_SHP]: 20 } },
    { name: "HARD SYNC", e: [5, 40, 64, 0, 100, 20, 20, 64], p: { [P.ED_SHP]: 20 } }, { name: "SUB SAW", e: [6, 0, 80, 0, 70, 20, 20, 64] },
  ],
  osc(e, m) {
    const wave = clamp(e[0], 0, 6), det = e[1], mix = e[2] * 258 / 32768, nz = e[3] * 200 / 32768, drv = e[6];
    const pw = clamp(0.5 + ((m.shape - (64 << 8)) * 32768) / 4294967296, 0, 1);   // 0x80000000 + (shape - 64 << 8) << 15
    // OSC 2's pitch against OSC 1: DTN cents (SUB: an octave below; SYNC: 3/16 semitone a step, the shape sweeping it)
    const r2 = wave === 6 ? Math.pow(2, det / 1200) / 2 : wave === 5 ? Math.pow(2, (det * 3 + ((m.shape - (64 << 8)) * 3) / 256) / 192) : det ? Math.pow(2, det / 1200) : 1;
    const one = (ph) => [saw, (x) => pulse(x, 0.5), tri, sine, (x) => pulse(x, pw), saw, saw][wave](ph);
    const two = (ph, ph1) => (wave === 5 ? saw(ph1) : wave === 6 ? pulse(ph, 0.5) : wave === 4 ? pulse(ph, pw) : one(ph));
    const rn = noise(3), dw = (drv * 258) / 32768, gain = 1 + (drv * 768) / 32768;
    const f = (ph) => {
      const a = one(ph), b = wave === 5 ? saw((ph % 1) * r2) : two(ph * r2 + (wave === 5 ? 0 : 0.25));
      let s = mix ? a * (1 - mix) + b * mix : a;
      if (nz) s += rn() * 0.5 * nz;
      if (drv) s += (tanh2((s * gain) / 2) - s) * dw;                  // DRV: towards the soft clip of the driven signal
      return s;
    };
    const y = sampleWave(f, 2);
    const name = AN_WAVES[wave] + (wave === 5 ? ` · SYNC ${det}` : wave === 6 ? ` · SUB ${e[2]}` : mix && wave < 5 ? ` × 2 · ${det} CT` : "");
    return wavePicture(y, { label: name + (wave === 4 ? ` · PW ${Math.round(pw * 100)}%` : "") });
  },
  filter(e, m, ctx) {
    const ft = clamp(ctx.p[P.FTYPE] | 0, 0, 2), type = ["LP", "BP", "HP"][ft];
    // cut = (CUT << 8) + m.cutoff + KTR * (pitch16 - 60 * 16) >> 4: at C4 the key tracking adds nothing
    const cut = (e[4] << 8) + m.cutoff + ((e[7] * ((m.pitch16 || NOTE16_C4) - 60 * 16)) >> 4);
    const fc = cutoffHz(cut);
    return responsePicture(svf(type, cut, e[5]), { fc, label: `${type} 12 DB · ${fmtHz(fc)} · RES ${e[5]}` });
  },
};

export const CLASSIC = { ANALOG };
