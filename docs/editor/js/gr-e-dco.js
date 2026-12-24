// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// DCO's own pictures (eng_dco.c: Jr-106's voice, the KR-106's curves in dco_tables.h; eng_bbd.c bbd_juno its chorus).
// What a musician needs of an early-80s one-DCO polysynth: what the one oscillator puts out (the pulse's width, the
// sub an octave down), how loud each source really is through the 106's slider curves (the PLS value is a width, not
// a level), the HPF and the 4-pole VCF together (the tone window, the note's partials through it) and the chorus's
// two delay lines over time (I slow and wide, II faster, I+II a fast shimmer). ENV and LFO stay the common ones: the
// 106's ENV and LFO are the sound's (VCF, PWM, vibrato).
import { P, FS, clamp, frac, saw, sine, tri, pulse, sampleWave, waveLines, responsePicture, fmtHz, noise, NOTE16_C4,
  noteHz, ladder, flat, sumDb, FREQS, RESP_N, F_HI, freqX, dbY, barsPicture, lerp } from "./gr-core.js?v=10a9be3f";

// ---- the 106's curves (dco_tables.h, unchanged values) -------------------------------------------------------------
const JUNO_K106 = [0, 150, 303, 457, 614, 772, 932, 1093, 1256, 1420, 1586, 1753, 1921, 2090, 2260, 2431, 2602, 2775, 2948, 3121, 3295, 3469, 3643, 3818, 3992, 4167, 4341, 4516, 4690, 4864, 5037, 5210, 5383, 5555, 5726, 5897, 6067, 6236, 6404, 6571, 6737, 6903, 7067, 7230, 7391, 7552, 7711, 7869, 8025, 8180, 8333, 8485, 8635, 8783, 8930, 9075, 9218, 9360, 9500, 9637, 9773, 9907, 10039, 10169, 10297, 10423, 10547, 10669, 10788, 10906, 11021, 11134, 11245, 11354, 11461, 11565, 11667, 11767, 11864, 11959, 12052, 12143, 12231, 12317, 12401, 12482, 12561, 12638, 12712, 12784, 12858, 12937, 13020, 13107, 13199, 13295, 13396, 13502, 13612, 13727, 13846, 13970, 14098, 14232, 14369, 14512, 14659, 14812, 14968, 15130, 15223, 15248, 15272, 15293, 15313, 15523, 15741, 15957, 16173, 16387, 16599, 16811, 17021, 17229, 17436, 17642, 17847, 18050];
const JUNO_PULL106 = [4547, 4581, 4615, 4650, 4685, 4720, 4755, 4790, 4825, 4860, 4895, 4930, 4964, 4999, 5033, 5067, 5101, 5135, 5168, 5201, 5234, 5266, 5298, 5329, 5360, 5375, 5367, 5358, 5350, 5341, 5333, 5325, 5317, 5308, 5300, 5292, 5284, 5276, 5267, 5259, 5251, 5243, 5235, 5227, 5219, 5211, 5204, 5196, 5188, 5180, 5172, 5165, 5157, 5149, 5142, 5134, 5127, 5119, 5112, 5105, 5098, 5090, 5083, 5076, 5069, 5062, 5055, 5049, 5042, 5035, 5029, 5022, 5016, 5009, 5003, 4997, 4991, 4985, 4979, 4974, 4968, 4963, 4957, 4952, 4947, 4942, 4937, 4932, 4928, 4923, 4918, 4913, 4908, 4903, 4897, 4890, 4884, 4877, 4870, 4862, 4854, 4846, 4837, 4828, 4818, 4808, 4798, 4787, 4776, 4764, 4750, 4745, 4740, 4736, 4733, 4695, 4658, 4622, 4589, 4558, 4533, 4510, 4489, 4470, 4453, 4438, 4425, 4415];
const JUNO_CUT = [-8865, -8438, -8012, -7585, -7159, -6732, -6305, -5878, -5451, -5027, -4602, -4178, -3754, -3327, -2901, -2475, -2049, -1626, -1202, -779, -355, 71, 497, 924, 1350, 1512, 1675, 1838, 2000, 2425, 2850, 3275, 3700, 4062, 4425, 4788, 5150, 5588, 6025, 6462, 6900, 7250, 7600, 7950, 8300, 8712, 9125, 9538, 9950, 10350, 10750, 11150, 11550, 11950, 12350, 12750, 13150, 13538, 13925, 14312, 14700, 15100, 15500, 15900, 16300, 16738, 17175, 17612, 18050, 18462, 18875, 19288, 19700, 20075, 20450, 20825, 21200, 21588, 21975, 22362, 22750, 23156, 23562, 23969, 24375, 24781, 25188, 25594, 26000, 26394, 26788, 27181, 27575, 27969, 28362, 28756, 29150, 29562, 29975, 30388, 30800, 31212, 31625, 32038, 32450, 32780, 33109, 33439, 33768, 34098, 34428, 34757, 35087, 35331, 35576, 35820, 36064, 36309, 36553, 36798, 37042, 37209, 37376, 37543, 37711, 37878, 38045, 38212];
const JUNO_SUBG = [152, 237, 324, 409, 495, 580, 665, 751, 836, 921, 1007, 1092, 1179, 1463, 2213, 2963, 3713, 4463, 5212, 5962, 6712, 7462, 8211, 8961, 9712, 10462, 11287, 12164, 13040, 13917, 14794, 15671, 16546, 17423, 18300, 19177, 20054, 20930, 21806, 22697, 23589, 24482, 25373, 26266, 27159, 28050, 28943, 29835, 30727, 31620, 32512, 33407, 34313, 35220, 36125, 37031, 37938, 38844, 39750, 40656, 41563, 42469, 43375, 44281, 45145, 45966, 46789, 47610, 48431, 49253, 50075, 50896, 51718, 52539, 53360, 54183, 55004, 55881, 56771, 57662, 58551, 59442, 60333, 61223, 62114, 63005, 63894, 64785, 65675, 66565, 67443, 68320, 69199, 70077, 70955, 71833, 72711, 73589, 74468, 75345, 76223, 77102, 78024, 79012, 80000, 80989, 81977, 82966, 83954, 84942, 85931, 86919, 87908, 88896, 89884, 90665, 91356, 92046, 92738, 93429, 94119, 94810, 95502, 96192, 96883, 97574, 98266, 98956];
const JUNO_NZG = [0, 156, 182, 220, 277, 366, 527, 841, 1433, 2311, 3353, 4471, 5626, 6799, 7983, 9175, 10371, 11571, 12772, 13976, 15180, 16386, 17594, 18801, 20009, 21218, 22426, 23635, 24844, 26055, 27265, 28474, 29684, 30895, 32105, 33317, 34527, 35737, 36948, 38160, 39370, 40582, 41792, 43004, 44216, 45426, 46638, 47850, 49060, 50272, 51484, 52696, 53906, 55118, 56330, 57541, 58753, 59965, 61175, 62387, 63599, 64811, 66023, 67234, 68446, 69658, 70870, 72082, 73293, 74505, 75717, 76929, 78141, 79352, 80564, 81776, 82988, 84200, 85412, 86623, 87835, 89047, 90259, 91471, 92682, 93894, 95106, 96318, 97530, 98741, 99953, 101165, 102377, 103589, 104800, 106014, 107226, 108437, 109649, 110861, 112073, 113285, 114496, 115708, 116920, 118132, 119344, 120557, 121769, 122980, 124192, 125404, 126616, 127828, 129040, 130251, 131463, 132676, 133888, 135100, 136312, 137524, 138735, 139947, 141159, 142371, 143584, 144796];

const pwOf = (m) => 0.5 + ((m.shape - (64 << 8)) * 32768) / 4294967296;           // 0x80000000 + (shape - 64 << 8) << 15
// PLS 1..127: the width from 50 % down to ~6 % (0x00E60000 a step), plus SHP (ENV / LFO): a phase fraction
const dcoPw = (e, m, d = 0) => frac(pwOf(m) + d - ((e[0] > 0 ? clamp(e[0], 0, 127) - 1 : 0) * 0x00e60000) / 4294967296);
const subG = (v) => (JUNO_SUBG[clamp(v, 0, 127)] >> 2) / 8192;                    // (x sub) >> 13
const nzG = (v) => (JUNO_NZG[clamp(v, 0, 127)] >> 2) / 8192;
// one voice's mix, f(ph) in the DCO's cycles: the saw (v * 258), the pulse (+3.4 dB, 53084 Q15), the sub (a flip-flop:
// half the DCO's phase, a square), the noise
function dcoMix(e, m, { nz = true, d = 0 } = {}) {
  const ls = (clamp(e[1], 0, 127) * 258) / 32768, pls = e[0] > 0, sub = subG(e[2]), n = nz ? nzG(e[3]) : 0, pw = dcoPw(e, m, d), rn = noise(5);
  return (ph) => {
    let x = ls ? ls * saw(ph) : 0;
    if (pls) x += (pulse(ph, pw) * 53084) / 32768;
    if (e[2] > 0) x += sub * pulse(ph / 2, 0.5);
    if (n) x += n * 0.5 * rn();
    return x;
  };
}

// ---- the VCF: the slider (+ ENV / LFO in slider steps) through the DAC curve, the KR-106's peak-pull, a 4-pole loop --
function dcoVcf(e, m) {
  const res = clamp(e[6], 0, 127);
  const cs = clamp((clamp(e[5], 0, 127) << 8) + m.cutoff + ((64 * ((m.pitch16 || NOTE16_C4) - 60 * 16) * 3) >> 5), 0, (127 << 8) - 1), i = cs >> 8;
  const cut = clamp(JUNO_CUT[i] + Math.trunc(((JUNO_CUT[i + 1] - JUNO_CUT[i]) * (cs & 255)) / 256), -20480, (127 << 8) - 1);
  let g = Math.tan((Math.PI * Math.min(30 * Math.pow(2, cut / 3589), FS * 0.49)) / FS), k = JUNO_K106[res] / 4096;
  const gq = g * 1048576;
  if (gq > 2058000) k = gq >= 6620000 ? 0 : (k * ((6620000 - gq) / 256)) / 17820;   // a peak near Nyquist fades
  g = Math.min(10, (g * JUNO_PULL106[res]) / 4096);
  return { fc: (Math.atan(g) * FS) / Math.PI, k };
}
// the HPF's four positions (a one-pole hl += (y - hl) a, Q15): 2, 3 take it away; 0 adds 1.88 x the bass (+9 dB shelf)
const HPF_A = [275, 0, 1085, 3337], HPF_N = ["BOOST", "FLAT", "236 HZ", "754 HZ"];
function dcoHpf(mode) {
  if (mode === 1) return flat(0);
  const a = HPF_A[mode] / 32768, gg = mode === 0 ? 1.88 : -1;
  return FREQS.map((f) => {
    const w = (2 * Math.PI * Math.min(f, FS / 2)) / FS, dr = 1 - (1 - a) * Math.cos(w), di = (1 - a) * Math.sin(w), d2 = dr * dr + di * di;
    return 20 * Math.log10(Math.max(1e-6, Math.hypot(1 + (gg * a * dr) / d2, (-gg * a * di) / d2)));
  });
}
// the partials of the note (C4) through the response: thin stems (what of the DCO the filters let by)
const DFT_N = 512;
function stems(f, f0, dbs, gainDb = -6) {
  const cycles = 2, y = Float64Array.from({ length: DFT_N }, (_, i) => f((i / DFT_N) * cycles)), pts = [[0, 0]];
  for (let kk = 1; kk < DFT_N / 2; kk++) {
    const hz = (kk * f0) / cycles;
    if (hz > F_HI) break;
    let re = 0, im = 0;
    for (let i = 0; i < DFT_N; i++) { const a = (2 * Math.PI * kk * i) / DFT_N; re += y[i] * Math.cos(a); im += y[i] * Math.sin(a); }
    const amp = (2 * Math.hypot(re, im)) / DFT_N;
    if (amp < 1e-3) continue;
    const u = freqX(hz) * RESP_N, j = Math.min(RESP_N - 1, Math.floor(u)), yy = dbY(20 * Math.log10(amp) + gainDb + lerp(dbs[j], dbs[j + 1], u - j)), x = freqX(hz);
    if (yy > 0.01) pts.push([x, 0], [x, yy], [x, 0]);
  }
  pts.push([1, 0]);
  return { pts, ghost: true };
}

// ---- the chorus (bbd_juno): two MN3009 lines read 3.30 ms back -+ a triangle (I, II) or a sine (I+II), in opposition --
const CH_N = ["OFF", "I", "II", "I+II"], CH_HZ = [0, 0.51, 0.84, 7.85], CH_MS = [0, 2.13, 1.71, 0.24];
const CH_SPAN = 2.5, CH_FULL = 2.4;                                                 // seconds shown; ms at the picture's edge

const pctOf = (v) => Math.round((clamp(v, 0, 127) * 100) / 127);
const dbOf = (x) => 20 * Math.log10(Math.max(x, 1e-6));
const DB_LO = -24, DB_HI = 10;

export default {
  pages: ["OSC", "FLT"],
  defaults: [0, 110, 0, 0, 0, 70, 10, 1],
  examples: [
    { name: "DCO PAD", e: [0, 110, 40, 0, 1, 58, 10, 2], p: { [P.ED_FLT]: 14, [P.LRATE]: 30, [P.LD_SHP]: 30 } },
    { name: "DCO BASS", e: [40, 90, 100, 0, 0, 34, 30, 0], p: { [P.ED_FLT]: 50 } },
    { name: "DCO STRING", e: [0, 120, 0, 0, 2, 66, 0, 1], p: { [P.ED_FLT]: 8 } },
    { name: "DCO KEYS", e: [64, 60, 30, 0, 1, 50, 16, 3], p: { [P.ED_FLT]: 36 } },
    { name: "HOUSE CHRD", e: [0, 110, 30, 0, 1, 80, 30, 2], p: { [P.ED_FLT]: 60 } },
    { name: "PULSE LEAD", e: [30, 0, 40, 0, 1, 66, 30, 1], p: { [P.ED_FLT]: 30 } },
  ],
  graphs: [
    { id: "wave", title: "DCO", page: 1, why: "the one oscillator's output: the pulse's width (and the LFO's PWM sweep), the saw, the sub an octave down and the noise summed" },
    { id: "mix", title: "MIX", page: 1, why: "each source's real level against the saw through the 106's slider curves: PLS is a switch and a width, SUB goes to +8.8 dB" },
    { id: "vcf", title: "HPF + VCF", page: 2, wide: true, why: "the tone window: the HPF's position and the 4-pole VCF with its resonance peak, the note's partials through them" },
    { id: "chorus", title: "CHORUS", page: 2, why: "the two delay lines over time: how fast and how deep each mode sweeps (I slow, II faster, I+II a fast shimmer)" },
  ],
  draw: {
    wave(e, m, ctx) {
      const p = ctx.p || [], pls = e[0] > 0, lfo = pls ? ((p[P.LD_SHP] | 0) * 32767) / 128 / 131072 : 0;
      const y = sampleWave(dcoMix(e, m), 2), gh = lfo ? [sampleWave(dcoMix(e, m, { d: lfo }), 2), sampleWave(dcoMix(e, m, { d: -lfo }), 2)] : [];
      let pk = 1;
      for (const a of [y, ...gh]) for (const v of a) pk = Math.max(pk, Math.abs(v));
      const on = [pls && `PW ${Math.round(dcoPw(e, m) * 100)}%`, lfo && "PWM", !pls && e[1] <= 0 && e[2] <= 0 && e[3] <= 0 && "SILENT"].filter(Boolean);
      return { lines: waveLines(y, { ghosts: gh, scale: pk }), label: on.join(" · "), marks: e[2] > 0 ? [0.5] : [], grid: { cols: 8, rows: 4 } };
    },
    mix(e) {
      // dB against the saw at full: SAW v * 258; PLS +3.4 dB when on; SUB, NOISE their curves to +8.8 / +4.6 dB
      const d = [e[0] > 0 ? 3.4 : null, e[1] > 0 ? dbOf((clamp(e[1], 0, 127) * 258) / 32768) : null,
        e[2] > 0 ? dbOf(JUNO_SUBG[clamp(e[2], 0, 127)] / 98956) + 8.8 : null, e[3] > 0 ? dbOf(JUNO_NZG[clamp(e[3], 0, 127)] / 144796) + 4.6 : null];
      const pic = barsPicture(d.map((v) => (v == null ? 0 : clamp((v - DB_LO) / (DB_HI - DB_LO), 0.03, 1))), { names: ["PLS", "SAW", "SUB", "NOIS"] });
      const z = 0.2 + ((0 - DB_LO) / (DB_HI - DB_LO)) * 0.72;                      // the saw at full: 0 dB
      pic.lines.push({ pts: [[0.02, z], [0.98, z]], ghost: true });
      return pic;
    },
    vcf(e, m) {
      const res = clamp(e[6], 0, 127), hpf = e[4] & 3, { fc, k } = dcoVcf(e, m);
      const dbs = sumDb(ladder(fc, k), dcoHpf(hpf));
      const pic = responsePicture(dbs, { fc, label: `${fmtHz(fc)} · ${k >= 4 ? "SELF OSC" : "RES " + pctOf(res) + "%"} · HPF ${HPF_N[hpf]}` });
      if (hpf >= 2) pic.marks.push(freqX((HPF_A[hpf] / 32768) * FS / (2 * Math.PI)));
      pic.lines.unshift(stems(dcoMix(e, m, { nz: false }), noteHz(m.pitch16 || NOTE16_C4), dbs));
      return pic;
    },
    chorus(e) {
      const mode = e[7] & 3, N = 400, hz = CH_HZ[mode], dep = CH_MS[mode] / CH_FULL;
      const at = (i, sg) => { const ph = (i / N) * CH_SPAN * hz; return 0.5 + sg * 0.44 * dep * (mode === 3 ? sine(ph) : tri(ph)); };
      const l = Array.from({ length: N + 1 }, (_, i) => [i / N, at(i, 1)]), r = Array.from({ length: N + 1 }, (_, i) => [i / N, at(i, -1)]);
      return { lines: [{ pts: r, ghost: true }, { pts: l }],
        labels: mode ? [{ text: "L", x: 0.015, y: l[0][1], align: "left", valign: "top", color: "line" }, { text: "R", x: 0.015, y: r[0][1], align: "left", valign: "bottom" }] : [],
        label: mode ? `${CH_N[mode]} · ${hz} HZ · ±${CH_MS[mode]} MS` : "OFF · DRY", grid: { cols: 5, rows: 4 } };
    },
  },
};
