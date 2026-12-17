// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// The pictures of the classic subtractive engines: ANALOG (eng_analog.c), LADDER, ACID, DCO (+ eng_bbd.c), POLYMOD, SUPERSAW. Each engine: { pages, defaults, examples,
// osc(e, m, ctx), filter(e, m, ctx) } (graphs.js): e its 8 values, m the modulation as vmod_t (cutoff, shape, pitch16),
// ctx.p the whole sound. Each follows its C source: the same waves, mix, cutoff sum and filter.
import { P, FS, clamp, lerp, frac, saw, sine, tri, pulse, sampleWave, svf, cutoffHz, wavePicture, responsePicture, fmtHz, tanh2, noise, NOTE16_C4,
  noteHz, ladder, flat, sumDb, FREQS, RESP_N, F_HI, freqX, dbY, DB_LO, waveLines } from "./gr-core.js";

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


// ---- shared by the classic engines below ----------------------------------------------------------------------------
const soft = (u) => Math.tanh(clamp(u, -2, 2));                     // dsp.c softclip: tanh(x / 32768), held past 2
const pct = (v) => Math.round((clamp(v, 0, 127) * 100) / 127);
const q15 = (v) => (clamp(v, 0, 127) * 258) / 32768;                 // a value as the engines' Q15 level (v * 258)
const pwOf = (m) => frac(0.5 + ((m.shape - (64 << 8)) * 32768) / 4294967296);   // 0x80000000 + (shape - 64 << 8) << 15
const f0Of = (m, st = 0) => noteHz(clamp((m.pitch16 || NOTE16_C4) + st * 16, 0, 2047));
const ktr = (m, amt = 64) => (amt * ((m.pitch16 || NOTE16_C4) - 60 * 16)) >> 4;   // key tracking: nothing at C4
const fmtS = (s) => (s < 1 ? Math.round(s * 1000) + " MS" : Math.round(s * 10) / 10 + " S");
const NOTES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
const noteName = (n) => NOTES[((n % 12) + 12) % 12] + (Math.floor(n / 12) - 1);
const dbAt = (dbs, hz) => { const u = freqX(hz) * RESP_N, i = Math.min(RESP_N - 1, Math.floor(u)); return lerp(dbs[i], dbs[i + 1], u - i); };
const ghostOf = (dbs) => ({ pts: dbs.map((v, i) => [i / RESP_N, dbY(v)]), ghost: true });
// the partials of a signal: f(ph) over `cycles` cycles of the note (or its samples), a note of f0 Hz: [[hz, amplitude]]
const DFT_N = 1024, COS = Float64Array.from({ length: DFT_N }, (_, i) => Math.cos((2 * Math.PI * i) / DFT_N));
function partials(f, f0, cycles = 4) {
  const y = typeof f === "function" ? Float64Array.from({ length: DFT_N }, (_, i) => f((i / DFT_N) * cycles)) : f, out = [];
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
// the note's partials through the response: thin stems under the curve (what of the oscillators the filter lets by)
function stemLine(parts, dbs, gainDb = 0) {
  const pts = [[0, 0]];
  for (const [hz, a] of parts) {
    const y = dbY(20 * Math.log10(a) + gainDb + dbAt(dbs, hz)), x = freqX(hz);
    if (y > 0.01) pts.push([x, 0], [x, y], [x, 0]);
  }
  pts.push([1, 0]);
  return { pts, ghost: true };
}
const withStems = (pic, stems) => { pic.lines.unshift(stems); return pic; };

// ---- LADDER (eng_ladder.c): three oscillators (the third an octave down), a driven mixer, the 4-pole ladder ---------
const LD_W = ["SAW", "TRI", "SQR", "PLS"], LD_IV = [0, 7, 12, -12, 19, 24];
const ldW2 = (v) => LD_W[v & 3] + (LD_IV[(v >> 2) % 6] ? (LD_IV[(v >> 2) % 6] > 0 ? "+" : "") + LD_IV[(v >> 2) % 6] : "");
// the mixer's output, f(ph): beat moves oscillator 2 half a turn (3 a quarter of that, the other way: half the detune
// below its octave) as the detune does over time; exact leaves the detune out (for the partials)
function ladderMix(e, m, { beat = 0, exact = false } = {}) {
  const w1 = e[0] & 3, v2 = Math.max(0, e[1] | 0), w2 = v2 & 3, det = exact ? 0 : clamp(e[2], 0, 127), l2 = q15(e[3]), l3 = q15(e[4]);
  const drv = 1 + (clamp(e[7], 0, 127) * 160) / 4096, pw = pwOf(m), iv = LD_IV[(v2 >> 2) % 6];
  const d16 = Math.trunc((det * 16) / 100), rem = det * 16 - d16 * 100;
  const r2 = !det && v2 < 4 ? 1 : Math.pow(2, (d16 + iv * 16) / 192) * (1 + Math.trunc((rem * 2367) / 16000) / 4096);
  const r3 = Math.pow(2, (-192 - (d16 >> 1)) / 192);
  const osc = (w, ph) => (w === 1 ? tri(ph) : w === 2 ? pulse(ph, 0.5) : w === 3 ? pulse(ph, pw) : saw(ph));
  return (ph) => {
    let s = osc(w1, ph) / 2;
    if (l2) s += (osc(w2, ph * r2 + 1 / 12 + beat / 2) * l2) / 2;      // (note on: 2 a twelfth of a turn on, 3 a sixth)
    if (l3) s += (osc(w2, ph * r3 + 1 / 6 - beat / 8) * l3) / 2;
    return soft(s * drv);                                              // the mixer, driven
  };
}
const LADDER = {
  pages: ["OSC", "FLT"],
  defaults: [0, 0, 8, 100, 0, 70, 30, 20],
  examples: [
    { name: "MINI BASS", e: [0, 0, 6, 100, 90, 40, 50, 40], p: { [P.ED_FLT]: 50 } }, { name: "MINI LEAD", e: [0, 2, 8, 110, 0, 62, 70, 50], p: { [P.ED_FLT]: 40 } },
    { name: "FAT BRASS", e: [0, 0, 12, 127, 60, 46, 30, 30], p: { [P.ED_FLT]: 44 } }, { name: "RUBBER BAS", e: [2, 2, 4, 90, 0, 50, 40, 30], p: { [P.ED_FLT]: 60 } },
    { name: "TRI LEAD", e: [1, 1, 3, 100, 0, 80, 40, 10], p: { [P.ED_FLT]: 10 } }, { name: "SWEEP PAD", e: [0, 0, 14, 127, 0, 30, 60, 20], p: { [P.ED_FLT]: 50 } },
  ],
  osc(e, m) {
    const y = sampleWave(ladderMix(e, m), 2), det = clamp(e[2], 0, 127);
    const ghost = det && (e[3] > 0 || e[4] > 0) ? sampleWave(ladderMix(e, m, { beat: 1 }), 2) : null;   // the detune's beat
    const w1 = LD_W[e[0] & 3];
    return wavePicture(y, { ghost, label: `${w1}${(e[0] & 3) === 3 ? " " + Math.round(pwOf(m) * 100) + "%" : ""} · ${ldW2(Math.max(0, e[1] | 0))} ${pct(e[3])}% · ${det} CT` });
  },
  filter(e, m) {
    // cut = (CUT << 8) + m.cutoff + key tracking (fixed, as ANALOG's KTR 64); EMPH k 0 .. 3.88; the input x (1 + k / 4)
    const cut = clamp((e[5] << 8) + m.cutoff + ktr(m), 0, 127 << 8), fc = cutoffHz(cut);
    const k = Math.trunc((clamp(e[6], 0, 127) * 15900) / 127) / 4096;
    const dbs = sumDb(ladder(fc, k), flat(20 * Math.log10(1 + k / 4)));
    return withStems(responsePicture(dbs, { fc, label: `LP 24 DB · ${fmtHz(fc)} · EMPH ${e[6]}` }), stemLine(partials(ladderMix(e, m, { exact: true }), f0Of(m)), dbs));
  },
};

// ---- ACID (eng_acid.c): one oscillator, the 4-pole ladder, its own decaying filter envelope, the accent -------------
const ACID = {
  pages: ["OSC", "FLT"],
  defaults: [0, 40, 90, 70, 40, 80, 30, 0],
  examples: [
    { name: "ACID LINE", e: [0, 30, 100, 80, 30, 90, 30, 0] }, { name: "ACID SQR", e: [1, 36, 90, 70, 40, 80, 50, 0] },
    { name: "SQUELCH", e: [0, 20, 118, 110, 22, 110, 70, 0] }, { name: "ACID DEEP", e: [0, 18, 80, 60, 60, 70, 20, 0] },
    { name: "ACID PLUCK", e: [0, 40, 90, 100, 10, 80, 30, 0] }, { name: "TECHNO BAS", e: [1, 20, 60, 50, 30, 60, 60, 0] },
  ],
  // EDIT 1: the filter where the note's envelope leaves it (CUT) and where a note starts it (+ ENVM: a ghost), the wave's
  // partials through it (a square: the odd ones)
  osc(e, m) {
    const sq = e[0] & 1, res = clamp(e[2], 0, 127), k = Math.trunc((res * 15800) / 127) / 4096;
    const base = clamp((e[1] << 8) + m.cutoff, 0, 127 << 8), top = clamp((e[1] << 8) + m.cutoff + 128 * clamp(e[3], 0, 127), 0, 127 << 8);
    const fc = cutoffHz(base), dbs = ladder(fc, k), ghost = top > base ? ladder(cutoffHz(top), k) : null;
    const pic = responsePicture(dbs, { fc, ghost, label: `${sq ? "SQR" : "SAW"} · 24 DB · ${fmtHz(fc)} · RES ${res}` });
    return withStems(pic, stemLine(partials((ph) => (sq ? pulse(ph, 0.5) : saw(ph)) / 2, f0Of(m, clamp(e[7], -12, 12))), dbs));
  },
  // EDIT 2: the cutoff over a note's first seconds (up: higher, as the CUT knob): a plain note (filled), an accented
  // one (the line: + ACC, the pile a quarter up), a run of accents (the ghost: the pile full); the note's own pitch
  // (a faint level line: TUNE)
  filter(e, m) {
    const dec = clamp(e[4], 0, 127), acc = clamp(e[5], 0, 127), tune = clamp(e[7], -12, 12);
    const tau = Math.pow(2, 30) / Math.trunc(120000 / (2 + dec)) / FS, ptau = Math.pow(2, 30) / 600 / FS, span = 3, N = 160;
    const base = (e[1] << 8) + m.cutoff, envm = 128 * clamp(e[3], 0, 127), Y = (c) => 0.03 + (clamp(c, 0, 127 << 8) / (127 << 8)) * 0.92;
    const line = (a, pile) => Array.from({ length: N + 1 }, (_, i) => {
      const t = (i / N) * span, fe = Math.exp(-t / tau);
      return [i / N, Y(base + envm * fe + a * 64 * acc * (fe + pile * Math.exp(-t / ptau)))];
    });
    const f0 = f0Of(m, tune), noteY = Y((127 * 256 * Math.log(f0 / 30)) / Math.log(16000 / 30));
    return {
      lines: [{ pts: line(1, 1), ghost: true }, { pts: [[0, noteY], [1, noteY]], ghost: true }, { pts: line(1, 0.25) }, { pts: line(0, 0), fill: "bottom" }],
      marks: tau < span ? [tau / span] : [],
      labels: [{ text: noteName(60 + tune), x: 0.985, y: 0.02, align: "right" }],
      label: `DEC ${fmtS(tau)} · ACC ${acc} · DRV ${clamp(e[6], 0, 127)}`, grid: { cols: 6, rows: 4 },
    };
  },
};

// ---- DCO (eng_dco.c, Jr-106's voice; eng_bbd.c bbd_juno its chorus): one DCO's pulse, saw, sub and noise, the
// 106's HPF, its 4-pole VCF through the DAC curve, the chorus I / II / I+II -----------------------------------------------
const JUNO_K106 = [0, 150, 303, 457, 614, 772, 932, 1093, 1256, 1420, 1586, 1753, 1921, 2090, 2260, 2431, 2602, 2775, 2948, 3121, 3295, 3469, 3643, 3818, 3992, 4167, 4341, 4516, 4690, 4864, 5037, 5210, 5383, 5555, 5726, 5897, 6067, 6236, 6404, 6571, 6737, 6903, 7067, 7230, 7391, 7552, 7711, 7869, 8025, 8180, 8333, 8485, 8635, 8783, 8930, 9075, 9218, 9360, 9500, 9637, 9773, 9907, 10039, 10169, 10297, 10423, 10547, 10669, 10788, 10906, 11021, 11134, 11245, 11354, 11461, 11565, 11667, 11767, 11864, 11959, 12052, 12143, 12231, 12317, 12401, 12482, 12561, 12638, 12712, 12784, 12858, 12937, 13020, 13107, 13199, 13295, 13396, 13502, 13612, 13727, 13846, 13970, 14098, 14232, 14369, 14512, 14659, 14812, 14968, 15130, 15223, 15248, 15272, 15293, 15313, 15523, 15741, 15957, 16173, 16387, 16599, 16811, 17021, 17229, 17436, 17642, 17847, 18050];
const JUNO_PULL106 = [4547, 4581, 4615, 4650, 4685, 4720, 4755, 4790, 4825, 4860, 4895, 4930, 4964, 4999, 5033, 5067, 5101, 5135, 5168, 5201, 5234, 5266, 5298, 5329, 5360, 5375, 5367, 5358, 5350, 5341, 5333, 5325, 5317, 5308, 5300, 5292, 5284, 5276, 5267, 5259, 5251, 5243, 5235, 5227, 5219, 5211, 5204, 5196, 5188, 5180, 5172, 5165, 5157, 5149, 5142, 5134, 5127, 5119, 5112, 5105, 5098, 5090, 5083, 5076, 5069, 5062, 5055, 5049, 5042, 5035, 5029, 5022, 5016, 5009, 5003, 4997, 4991, 4985, 4979, 4974, 4968, 4963, 4957, 4952, 4947, 4942, 4937, 4932, 4928, 4923, 4918, 4913, 4908, 4903, 4897, 4890, 4884, 4877, 4870, 4862, 4854, 4846, 4837, 4828, 4818, 4808, 4798, 4787, 4776, 4764, 4750, 4745, 4740, 4736, 4733, 4695, 4658, 4622, 4589, 4558, 4533, 4510, 4489, 4470, 4453, 4438, 4425, 4415];
const JUNO_CUT = [-8865, -8438, -8012, -7585, -7159, -6732, -6305, -5878, -5451, -5027, -4602, -4178, -3754, -3327, -2901, -2475, -2049, -1626, -1202, -779, -355, 71, 497, 924, 1350, 1512, 1675, 1838, 2000, 2425, 2850, 3275, 3700, 4062, 4425, 4788, 5150, 5588, 6025, 6462, 6900, 7250, 7600, 7950, 8300, 8712, 9125, 9538, 9950, 10350, 10750, 11150, 11550, 11950, 12350, 12750, 13150, 13538, 13925, 14312, 14700, 15100, 15500, 15900, 16300, 16738, 17175, 17612, 18050, 18462, 18875, 19288, 19700, 20075, 20450, 20825, 21200, 21588, 21975, 22362, 22750, 23156, 23562, 23969, 24375, 24781, 25188, 25594, 26000, 26394, 26788, 27181, 27575, 27969, 28362, 28756, 29150, 29562, 29975, 30388, 30800, 31212, 31625, 32038, 32450, 32780, 33109, 33439, 33768, 34098, 34428, 34757, 35087, 35331, 35576, 35820, 36064, 36309, 36553, 36798, 37042, 37209, 37376, 37543, 37711, 37878, 38045, 38212];
const JUNO_SUBG = [152, 237, 324, 409, 495, 580, 665, 751, 836, 921, 1007, 1092, 1179, 1463, 2213, 2963, 3713, 4463, 5212, 5962, 6712, 7462, 8211, 8961, 9712, 10462, 11287, 12164, 13040, 13917, 14794, 15671, 16546, 17423, 18300, 19177, 20054, 20930, 21806, 22697, 23589, 24482, 25373, 26266, 27159, 28050, 28943, 29835, 30727, 31620, 32512, 33407, 34313, 35220, 36125, 37031, 37938, 38844, 39750, 40656, 41563, 42469, 43375, 44281, 45145, 45966, 46789, 47610, 48431, 49253, 50075, 50896, 51718, 52539, 53360, 54183, 55004, 55881, 56771, 57662, 58551, 59442, 60333, 61223, 62114, 63005, 63894, 64785, 65675, 66565, 67443, 68320, 69199, 70077, 70955, 71833, 72711, 73589, 74468, 75345, 76223, 77102, 78024, 79012, 80000, 80989, 81977, 82966, 83954, 84942, 85931, 86919, 87908, 88896, 89884, 90665, 91356, 92046, 92738, 93429, 94119, 94810, 95502, 96192, 96883, 97574, 98266, 98956];
const JUNO_NZG = [0, 156, 182, 220, 277, 366, 527, 841, 1433, 2311, 3353, 4471, 5626, 6799, 7983, 9175, 10371, 11571, 12772, 13976, 15180, 16386, 17594, 18801, 20009, 21218, 22426, 23635, 24844, 26055, 27265, 28474, 29684, 30895, 32105, 33317, 34527, 35737, 36948, 38160, 39370, 40582, 41792, 43004, 44216, 45426, 46638, 47850, 49060, 50272, 51484, 52696, 53906, 55118, 56330, 57541, 58753, 59965, 61175, 62387, 63599, 64811, 66023, 67234, 68446, 69658, 70870, 72082, 73293, 74505, 75717, 76929, 78141, 79352, 80564, 81776, 82988, 84200, 85412, 86623, 87835, 89047, 90259, 91471, 92682, 93894, 95106, 96318, 97530, 98741, 99953, 101165, 102377, 103589, 104800, 106014, 107226, 108437, 109649, 110861, 112073, 113285, 114496, 115708, 116920, 118132, 119344, 120557, 121769, 122980, 124192, 125404, 126616, 127828, 129040, 130251, 131463, 132676, 133888, 135100, 136312, 137524, 138735, 139947, 141159, 142371, 143584, 144796];
const DCO_CH = ["OFF", "I", "II", "I+II"];
function dcoMix(e, m, { nz = true } = {}) {
  const ls = q15(e[1]), pls = e[0] > 0, sub = (JUNO_SUBG[clamp(e[2], 0, 127)] >> 2) / 8192, n = nz ? (JUNO_NZG[clamp(e[3], 0, 127)] >> 2) / 8192 : 0;
  const pw = frac(pwOf(m) - ((pls ? clamp(e[0], 0, 127) - 1 : 0) * 0x00e60000) / 4294967296), rn = noise(5);   // 50 % .. ~6 %
  return (ph) => {
    let x = ls ? ls * saw(ph) : 0;
    if (pls) x += (pulse(ph, pw) * 53084) / 32768;                    // +3.4 dB over the saw
    if (sub) x += sub * pulse(ph / 2, 0.5);                            // the flip-flop: half the DCO's phase
    if (n) x += n * 0.5 * rn();
    return x;
  };
}
// the HPF's four positions: a one-pole (hl += (y - hl) a) taken away (2, 3) or its bass added (0: + 1.88 x, +9 dB)
function dcoHpf(mode) {
  if (mode === 1) return flat(0);
  const a = [275, 0, 1085, 3337][mode] / 32768;
  return FREQS.map((f) => {
    const w = (2 * Math.PI * Math.min(f, FS / 2)) / FS, dr = 1 - (1 - a) * Math.cos(w), di = (1 - a) * Math.sin(w), d2 = dr * dr + di * di;
    const lr = (a * dr) / d2, li = (-a * di) / d2, g = mode === 0 ? 1.88 : -1;
    return 20 * Math.log10(Math.max(1e-6, Math.hypot(1 + g * lr, g * li)));
  });
}
// the chorus (bbd_juno): 0.74 dry + 1.08 x the two lines' mean (3.30 ms -+ the LFO's depth, through a 2-pole ~9.6 kHz):
// its power averaged over the LFO's sweep (the comb it makes moves; what stays is this)
function dcoChorus(mode) {
  if (!mode) return flat(0);
  const dep = [0, 24037, 19297, 2663][mode] / 256, c = 37255 / 256, a = 24445 / 32768, K = 24;
  const pw = FREQS.map((f) => {
    const w = (2 * Math.PI * Math.min(f, FS / 2)) / FS, dr = 1 - (1 - a) * Math.cos(w), di = (1 - a) * Math.sin(w), d2 = dr * dr + di * di;
    const lr = (a * dr) / d2, li = (-a * di) / d2, l2r = lr * lr - li * li, l2i = 2 * lr * li;
    let p = 0;
    for (let j = 0; j < K; j++) {
      const ph = (j + 0.5) / K, md = dep * (mode === 3 ? sine(ph) : tri(ph)), cs = Math.cos(w * md);
      const wr = Math.cos(w * c) * cs, wi = -Math.sin(w * c) * cs;     // (e^-jw(c+m) + e^-jw(c-m)) / 2
      const hr = 0.742 + 1.081 * (l2r * wr - l2i * wi), hi = 1.081 * (l2r * wi + l2i * wr);
      p += hr * hr + hi * hi;
    }
    return p / K;
  });
  // (its comb, a third of an octave smoothed: what the ear keeps of a sweeping comb is the colour, not the notches)
  return pw.map((_, i) => { let a = 0, n = 0; for (let j = Math.max(0, i - 3); j <= Math.min(RESP_N, i + 3); j++, n++) a += pw[j]; return 10 * Math.log10(Math.max(1e-12, a / n)); });
}
const DCO = {
  pages: ["OSC", "FLT"],
  defaults: [0, 110, 0, 0, 0, 70, 10, 1],
  examples: [
    { name: "DCO PAD", e: [0, 110, 40, 0, 1, 58, 10, 2], p: { [P.ED_FLT]: 14 } }, { name: "DCO BASS", e: [40, 90, 100, 0, 0, 34, 30, 0], p: { [P.ED_FLT]: 50 } },
    { name: "DCO STRING", e: [0, 120, 0, 0, 2, 66, 0, 1], p: { [P.ED_FLT]: 8 } }, { name: "DCO KEYS", e: [64, 60, 30, 0, 1, 50, 16, 3], p: { [P.ED_FLT]: 36 } },
    { name: "HOUSE CHRD", e: [0, 110, 30, 0, 1, 80, 30, 2], p: { [P.ED_FLT]: 60 } }, { name: "SQUARE BAS", e: [64, 0, 100, 0, 0, 30, 20, 0], p: { [P.ED_FLT]: 40 } },
  ],
  osc(e, m) {
    const y = sampleWave(dcoMix(e, m), 2), parts = [];
    if (e[0] > 0) parts.push(`PLS ${Math.round(dcoPw(e, m) * 100)}%`);
    if (e[1] > 0) parts.push(`SAW ${pct(e[1])}`);
    if (e[2] > 0) parts.push(`SUB ${pct(e[2])}`);
    if (e[3] > 0) parts.push(`NOIS ${pct(e[3])}`);
    return wavePicture(y, { label: parts.join(" · ") || "OFF" });
  },
  filter(e, m) {
    const res = clamp(e[6], 0, 127), hpf = e[4] & 3, ch = e[7] & 3;
    // the slider (+ ENV / LFO and half KYBD, in slider steps) through the DAC curve: 3589 an octave, 30 Hz at 0
    const cs = clamp((clamp(e[5], 0, 127) << 8) + m.cutoff + ((64 * ((m.pitch16 || NOTE16_C4) - 60 * 16) * 3) >> 5), 0, (127 << 8) - 1), i = cs >> 8;
    const cut = clamp(JUNO_CUT[i] + Math.trunc(((JUNO_CUT[i + 1] - JUNO_CUT[i]) * (cs & 255)) / 256), -20480, (127 << 8) - 1);
    let g = Math.tan((Math.PI * Math.min(30 * Math.pow(2, cut / 3589), FS * 0.49)) / FS), k = JUNO_K106[res] / 4096;
    const gq = g * 1048576;
    if (gq > 2058000) k = gq >= 6620000 ? 0 : (k * ((6620000 - gq) / 256)) / 17820;   // a peak near Nyquist fades
    g = Math.min(10, (g * JUNO_PULL106[res]) / 4096);                   // the peak-pull compensation
    const fc = (Math.atan(g) * FS) / Math.PI, dbs = sumDb(ladder(fc, k), dcoHpf(hpf), dcoChorus(ch));
    const pic = responsePicture(dbs, { fc, label: `${fmtHz(fc)} · RES ${res} · HPF ${hpf} · ${ch ? "CH " + DCO_CH[ch] : "NO CH"}` });
    return withStems(pic, stemLine(partials(dcoMix(e, m, { nz: false }), f0Of(m)), dbs, -6));
  },
};
const dcoPw = (e, m) => frac(pwOf(m) - ((e[0] > 0 ? clamp(e[0], 0, 127) - 1 : 0) * 0x00e60000) / 4294967296);

// ---- POLYMOD (eng_polymod.c): A (synced to B: SAWS, PLSS) and B, the POLY MOD (the ENV and B bend A's pitch, its
// width or the filter at audio rate), the 4-pole ladder ----------------------------------------------------------------
const PM_WA = ["SAW", "PLS", "SAW SYNC", "PLS SYNC"], PM_WB = ["SAW", "TRI", "PLS", "LOW"], PM_RT = ["E>A", "B>A", "E>PW", "B>PW", "B>FL", "ALL"];
const pmLowHz = (v) => ((Math.trunc((v * v) / 4) + 1) * 24348 * FS) / 4294967296;   // LOW: B's rate 0.25 .. 80 Hz
// A and B as the render runs them (8 steps a point): n samples over `cycles` cycles of A's note
function pmWave(e, m, cycles = 2, n = 400) {
  const wa = e[0] & 3, wb = e[1] & 3, tb = clamp(e[2], 0, 127), rt = (Math.max(0, e[5] | 0)) % 6, low = wb === 3, sync = wa >= 2, pls = wa & 1;
  const mixb = low ? 0 : q15(e[3]), amt = q15(e[4]), env = (m.env || 0) * amt;
  const sa = rt === 0 || rt === 5, sb = rt === 1 || rt === 5, wpe = rt === 2, wpb = rt === 3;
  const sub = 8, steps = n * sub, f0 = f0Of(m), ia = cycles / steps;
  const ib = low ? (pmLowHz(tb) / f0) * ia : (f0Of(m, tb) / f0) * ia;
  const pw0 = pwOf(m) + (wpe ? env / 4 : 0), y = new Float64Array(n + 1);
  let pa = 0, pb = 0;
  for (let i = 0; i <= steps; i++) {
    const b = low || wb === 1 ? tri(pb) : wb === 2 ? pulse(pb, 0.5) : saw(pb), mq = b * amt;
    let inc = ia;
    if (sa || sb) inc = ia * (1 + clamp((sa ? env : 0) + (sb ? mq : 0), -0.5, 1));   // A's pitch: up to an octave either way
    const a = pls ? pulse(pa, frac(pw0 + (wpb ? mq / 4 : 0))) : saw(pa);
    if (i % sub === 0) y[i / sub] = a / 2 + (b * mixb) / 2;
    pa = frac(pa + inc);
    pb += ib;
    if (pb >= 1) { pb -= Math.floor(pb); if (sync) pa = 0; }          // B wrapped: A starts over
  }
  return y;
}
const pmUsesEnv = (e) => q15(e[4]) > 0 && [0, 2, 5].includes(Math.max(0, e[5] | 0) % 6);
const POLYMOD = {
  pages: ["OSC", "FLT"],
  defaults: [0, 0, 7, 60, 0, 0, 70, 20],
  examples: [
    { name: "SYNC SWEEP", e: [2, 0, 7, 0, 90, 0, 84, 30], p: { [P.ED_FLT]: 20 } }, { name: "POLY BRASS", e: [0, 0, 7, 70, 0, 0, 52, 26], p: { [P.ED_FLT]: 44 } },
    { name: "BELL MOD", e: [1, 1, 19, 60, 70, 3, 80, 20], p: { [P.ED_FLT]: 10 } }, { name: "WARM POLY", e: [0, 3, 12, 0, 18, 3, 60, 18], p: { [P.ED_FLT]: 16 } },
    { name: "BELL PAD", e: [0, 1, 19, 40, 50, 4, 66, 20], p: { [P.ED_FLT]: 10 } }, { name: "GROWL BASS", e: [2, 0, 7, 40, 60, 1, 76, 40], p: { [P.ED_FLT]: 50 } },
  ],
  // EDIT 1: A and B as heard, with the POLY MOD of B (at audio rate) in them; the ghost: at the ENV's peak (E>A, E>PW)
  osc(e, m) {
    const y = pmWave(e, m), ghost = pmUsesEnv(e) && !m.env ? pmWave(e, { ...m, env: 1 }) : null;
    const wb = e[1] & 3, tb = clamp(e[2], 0, 127);
    const b = wb === 3 ? `B LOW ${Math.round(pmLowHz(tb) * 10) / 10} HZ` : `B ${PM_WB[wb]} +${tb} · ${pct(e[3])}%`;
    return { lines: waveLines(y, { ghosts: ghost ? [ghost] : [] }), label: `${PM_WA[e[0] & 3]} · ${b}`, grid: { cols: 8, rows: 4 } };
  },
  // EDIT 2: the ladder (B>FL, ALL: B swings the cutoff up to ~16 steps either way: the ghosts), the note's partials
  filter(e, m) {
    const rt = Math.max(0, e[5] | 0) % 6, amt = q15(e[4]), res = clamp(e[7], 0, 127), k = Math.trunc((res * 15600) / 127) / 4096;
    const cut = (e[6] << 8) + m.cutoff + ktr(m), fc = cutoffHz(clamp(cut, 0, 127 << 8)), dbs = ladder(fc, k);
    const pic = responsePicture(dbs, { fc, label: `LP 24 DB · ${fmtHz(fc)} · RES ${res}${amt ? ` · ${PM_RT[rt]} ${e[4]}` : ""}` });
    if (amt && (rt === 4 || rt === 5)) for (const s of [-1, 1]) pic.lines.unshift(ghostOf(ladder(cutoffHz(clamp(cut + s * 4096 * amt, 0, 127 << 8)), k)));
    return withStems(pic, stemLine(partials(pmWave(e, m, 4, DFT_N - 1).subarray(0, DFT_N), f0Of(m)), dbs));
  },
};

// ---- SUPERSAW (eng_supersaw.c): seven saws detuned round the note, a sine an octave down, the note's high-pass, the
// 4-pole ladder ---------------------------------------------------------------------------------------------------------
const SSW_OFF = [-3605, -2061, -640, 0, 652, 2037, 3521], SSW_SET = [[2, 5], [1, 6], [0, 7]];
function sswOf(e) {
  let d = q15(e[0]);
  d *= 0.25 + 0.75 * d * d;                                           // the detune's curve: fine at the bottom
  const x = q15(e[1]), set = SSW_SET[Math.max(0, e[2] | 0) % 3];
  return {
    d, set, sub: (clamp(e[3], 0, 127) * 200) / 32768,
    c: 0.998 - 0.554 * x, sd: 0.0448 + 1.284 * x - 0.738 * x * x,     // the centre's and the sides' levels (the two curves)
    ratio: (k) => 1 + (SSW_OFF[k] / 32768) * d,
  };
}
function sswWave(e, cycles = 4) {
  const s = sswOf(e), ph0 = SSW_OFF.map((_, k) => frac((k + 1) * 0.6180339887)), drv = (256 + clamp(e[7], 0, 127) * 6) / 512;
  return (ph) => {
    let side = 0;
    for (let k = s.set[0]; k < s.set[1]; k++) if (k !== 3) side += saw(ph0[k] + ph * s.ratio(k));
    return soft((saw(ph0[3] + ph) * s.c + (side / 4) * s.sd + sine(ph / 2) * s.sub) * drv);
  };
}
const SUPERSAW = {
  pages: ["SAWS", "FLT"],
  defaults: [50, 60, 2, 0, 64, 100, 0, 0],
  examples: [
    { name: "TRANCE LD", e: [64, 80, 2, 0, 80, 100, 10, 20], p: { [P.ED_FLT]: 10 } }, { name: "EDM PLUCK", e: [50, 70, 2, 0, 60, 72, 20, 10], p: { [P.ED_FLT]: 50 } },
    { name: "HYPER PAD", e: [80, 90, 2, 0, 60, 70, 0, 0] }, { name: "ANTHEM", e: [70, 90, 2, 40, 50, 110, 0, 30] },
    { name: "SUPER BASS", e: [30, 50, 1, 80, 0, 50, 20, 40], p: { [P.ED_FLT]: 40 } }, { name: "DETUNE LD", e: [100, 100, 2, 0, 60, 90, 20, 40], p: { [P.ED_FLT]: 10 } },
  ],
  // EDIT 1: the saws where they sit round the note (cents, -220 .. +220 on a square-root scale) and how loud (dB), the sub an octave down
  osc(e) {
    const s = sswOf(e), X = (ct) => 0.57 + Math.sign(ct) * Math.sqrt(Math.min(Math.abs(ct), 220) / 220) * 0.39, bw = 0.012, bars = [];   // (a square-root scale: the fine detunes apart)
    const H = (a) => 0.08 + clamp((20 * Math.log10(Math.max(a, 1e-6)) + 36) / 36, 0, 1) * 0.84;
    for (let k = s.set[0]; k < s.set[1]; k++) {
      if (k === 3) continue;
      const x = X(1200 * Math.log2(s.ratio(k)));
      bars.push({ x0: x - bw / 2, x1: x + bw / 2, y0: 0.08, y1: H(s.sd / 4) });
    }
    bars.push({ x0: X(0) - bw, x1: X(0) + bw, y0: 0.08, y1: H(s.c) });
    if (s.sub) bars.push({ x0: 0.06 - bw, x1: 0.06 + bw, y0: 0.08, y1: H(s.sub) });
    const spread = Math.round(1200 * Math.log2(s.ratio(s.set[1] - 1)));
    return {
      lines: [], bars, marks: [X(0)], grid: { cols: 0, rows: 4 },
      labels: [{ text: "SUB", x: 0.06, y: 0.02, align: "center" }, { text: "-1 ST", x: X(-100), y: 0.02, align: "center" }, { text: "+1 ST", x: X(100), y: 0.02, align: "center" }],
      label: `${[3, 5, 7][Math.max(0, e[2] | 0) % 3]} SAWS · ±${spread} CT · MIX ${pct(e[1])}%`,
    };
  },
  // EDIT 2: the note's high-pass (a one-pole at the note x HPF), the ladder; DRV in the partials (the saws driven)
  filter(e, m) {
    const f0 = f0Of(m), hk = Math.min(16384, Math.trunc((f0 / FS) * 205887)) / 32768, a = hk * q15(e[4]);
    const cut = clamp((e[5] << 8) + m.cutoff + ktr(m), 0, 127 << 8), fc = cutoffHz(cut), res = clamp(e[6], 0, 127);
    const hp = FREQS.map((f) => {                                       // s - hp, hp += (s - hp) a
      if (!a) return 0;
      const w = (2 * Math.PI * Math.min(f, FS / 2)) / FS, dr = 1 - (1 - a) * Math.cos(w), di = (1 - a) * Math.sin(w), d2 = dr * dr + di * di;
      return 20 * Math.log10(Math.max(1e-6, Math.hypot(1 - (a * dr) / d2, (a * di) / d2)));
    });
    const dbs = sumDb(ladder(fc, Math.trunc((res * 16300) / 127) / 4096), hp);
    const hpHz = a ? (-Math.log(1 - a) * FS) / (2 * Math.PI) : 0;
    const pic = responsePicture(dbs, { fc, label: `LP ${fmtHz(fc)} · RES ${res}${a ? ` · HP ${fmtHz(hpHz)}` : ""}` });
    if (a) pic.marks.push(freqX(hpHz));
    return withStems(pic, stemLine(partials(sswWave(e), f0), dbs, 6));
  },
};

export const CLASSIC = { ANALOG, LADDER, ACID, DCO, POLYMOD, SUPERSAW };
