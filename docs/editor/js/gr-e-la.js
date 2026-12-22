// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LA's own pictures (eng_la.c, la_attacks.h): a short recorded attack over a synthesised sustain, as the late-80s
// linear-arithmetic synths. What a musician needs to see: (1) the hand-off in time, the attack's own sample (ALVL, cut
// at ALEN with its last quarter faded) over the sustain swelling in (SWEL), beating when DTUN doubles it, at its level
// after the filter; (2) the sustain's harmonics (WAVE) under the 4-pole low-pass (lad4: CUT, RES); (3) the structure:
// the attack goes round the filter, only the AMP ENV takes both. At C4, where the attack lasts its 2048 samples at
// 22050 Hz (92.9 ms). A faithful approximation, not a simulation (the ladder as its analog prototype, prewarped).
import { P, FS, clamp, saw, sine, tri, pulse, cutoffHz, FREQS, freqX, dbY, fmtHz, NOTE16_C4, noteHz } from "./gr-core.js?v=ce248d87";

const ATK = ["BRTH", "MLLT", "BELL", "PLCK", "HAMR", "SLAP", "BOW", "VOX"];
const WAVE = ["SAW", "SQR", "SINE", "TRI"];
const F0 = noteHz(NOTE16_C4), LA_MS = (2048 / 22050) * 1000;
// la_attacks.h in 128 blocks of 16 samples (0.73 ms): each attack's highest and lowest sample, 0..63 a character
const B64 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz+/";
const TAB = [
  "5CLFjYGhbokgZUSVWRURLMGHAGACDCB8A85856577665434423222122122111111111000010000000000000000000000000000000000000000000000000000000",
  "6EGYWZp/WgUlYZYRRPNEMLKJEGGBE8B9AA8867555555453342422321112111111110110100000000000000000000000000000000000000000000000000000000",
  "f00Oig100UQI00LMH00AGD003CB40099500565003540013310022100121001110001100011000000000000000000000000000000000000000000000000000000",
  "Mt/P00IhL00CTR407JK500BE8007A900477101552004430023300122000121001110001100000000000000000000000000000000000000000000000000000000",
  "FSb0IE0ijGG06HE00deN007LI003EF60029980277200786000110011110000000111000000011000000000000000000000000000000000000000000000000000",
  "RGA/jEPE02UU90AUZ503IRP05785003FG8002A9004AA200332002210002210000000110000000011000000000000000000000000000000000000000000000000",
  "mvrtykjhFPjZUCBbTNP7UMKK4ODIG2KEED12GBA81D9791A577084560564500534404323031230322200212102111011110101101101001010000000000000000",
  "xqn/vmiRlfabKVYUUFNNINCIAJJ98DDGE7BBDC598A94767836557535455244441323313223122222021220111101111011110011110100000000000000000000",
  "P0CJMXG0BFNE049GC024CB0108940056500254001330002310012200111000110001100000000000000000000000000000000000000000000000000000000000",
  "0d/J00KhC60EUB706LF400EE3007A210374101551004410023100121000110001100001000000000000000000000000000000000000000000000000000000000",
  "x/i009egU000ISRF0008HHE400049AA5000025654100001233210000001111100000000000000000000000000000000000000000000000000000000000000000",
  "80AnoX002UYU6005KMK60007DDB40000688620000244431000001222100000001111000000000000000000000000000000000000000000000000000000000000",
  "00348BF0DJRH6HRdT0NNbh75NVdM4MQdP0MKZR0I8NTB3DGOE2ABKC088GF066BD5057B70559604378123563033530224302133101232011210111100000000000",
  "013544EIE51RdEP02spR00ZxO80VyLF0T/OK00mrG00MhE50HZB80ETI900JO700AK6308G5405EC4007B3004932048220166200351002411023110012000000000",
  "YdO82dbEK0Nq6S00yWV20/vTS0jpDN0EgAJ00ZLG50UTDE0IO4B03K7900HD850DD5607B1500944008633066230251200422003311023110120100110000000000",
  "PNLHIJAEVWS0LLfV0NIjXaIOfaS1IUXN0F9RJ5CBMEH7BJID09CFB072DA866B772599604575032644235430244302232111322112210122101011000000000000",];
const peakOf = (k, j, lo) => B64.indexOf(TAB[k * 2 + (lo ? 1 : 0)][clamp(j, 0, 127)]) / 63;
const inR = (e) => e.map((v, i) => clamp(v | 0, 0, i === 0 ? 7 : i === 3 ? 3 : 127));
const pct = (v) => Math.round((v * 100) / 127) + "%";
const fmtMs = (ms) => (ms < 1000 ? Math.round(ms) + " MS" : (ms / 1000).toFixed(1) + " S");
const swellMs = (v) => 5 + Math.trunc((v * v * 19) / 100);                    // SWEL: 5 .. ~3070 ms
const endOf = (alen) => (alen >= 127 ? 2047 : Math.floor((2047 * (24 + alen)) / 151));   // the attack's last sample
const osc = (w, ph) => (w === 1 ? pulse(ph, 0.5) : w === 2 ? sine(ph) : w === 3 ? tri(ph) : saw(ph));   // la_osc (SQR ±0.5)
const detune = (e) => 1 + (e[4] * 5) / 32768;                                  // inc1 = inc + inc x DTUN x 5 >> 15
const cents = (e) => Math.round(1200 * Math.log2(detune(e)));

// ---- the sustain: WAVE's harmonics (a DFT of one cycle), through lad4 at CUT (+ the ENV) and RES ----------------------
const NH = 40, harm = [];
for (let w = 0; w < 4; w++) {
  const N = 256, h = [];
  for (let n = 1; n <= NH; n++) {
    let re = 0, im = 0;
    for (let i = 0; i < N; i++) { const v = osc(w, i / N), a = (2 * Math.PI * n * i) / N; re += v * Math.cos(a); im -= v * Math.sin(a); }
    h.push([(2 * re) / N, (2 * im) / N]);                                        // amplitude and phase as a complex
  }
  harm.push(h);
}
// lad_gk: g = tan(pi fc / FS) (SVF_G); four TPT one-poles 1 / (1 + j W), W = tan(pi f / FS) / g; the output fed back by k
const gOf = (cut) => Math.tan((Math.PI * Math.min(cutoffHz(cut), 0.45 * FS)) / FS);
function lad(f, g, k) {
  const W = Math.tan((Math.PI * Math.min(f, 0.499 * FS)) / FS) / g, a = 1 / (1 + W * W);
  let re = 1, im = 0;
  for (let i = 0; i < 4; i++) { const r = re * a - im * -W * a; im = re * -W * a + im * a; re = r; }
  const dr = 1 + k * re, di = k * im, d = dr * dr + di * di;
  return [(re * dr + im * di) / d, (im * dr - re * di) / d];
}
const resK = (res) => Math.trunc((res * 16300) / 127) / 4096;
const cutOf = (e, m) => clamp((e[6] << 8) + (m.cutoff || 0) + ((64 * ((m.pitch16 || NOTE16_C4) - NOTE16_C4)) >> 4), 0, 127 << 8);
// the filtered harmonics (complex amplitudes, full scale 1), the single wave's peak and the weights for its beating
function sustain(e, m) {
  const g = gOf(cutOf(e, m)), k = resK(e[7]);
  const hs = harm[e[3]].map(([a, b], i) => { const [hr, hi] = lad((i + 1) * F0, g, k); return [a * hr - b * hi, a * hi + b * hr]; });
  let pk = 0;
  for (let i = 0; i < 128; i++) { let v = 0; hs.forEach(([a, b], n) => { const t = (2 * Math.PI * (n + 1) * i) / 128; v += a * Math.cos(t) - b * Math.sin(t); }); pk = Math.max(pk, Math.abs(v)); }
  return { hs, pk: Math.min(pk, 1.2), w: hs.map(([a, b]) => a * a + b * b) };
}
// the two oscillators averaged: harmonic n of the second 1/3 of a turn on at the start and drifting by n x f0 x d
function beat(s, e, tMs) {
  if (!e[4]) return 1;
  const d = detune(e) - 1;
  let a = 0, b = 0;
  s.w.forEach((w, i) => { const n = i + 1, ph = 2 * Math.PI * n * (1 / 3 + F0 * d * (tMs / 1000)); a += w * (1 + Math.cos(ph)) / 2; b += w; });
  return b > 0 ? Math.sqrt(a / b) : 1;
}

// ---- 1. the timeline: 0 .. 150 ms even, then 150 ms .. 3.5 s by its log ----------------------------------------------
const TJ = 150, TE = 3500, XJ = 0.5;
const tX = (t) => (t <= TJ ? (XJ * t) / TJ : XJ + ((1 - XJ) * Math.log(t / TJ)) / Math.log(TE / TJ));
const xT = (x) => (x <= XJ ? (x / XJ) * TJ : TJ * Math.pow(TE / TJ, (x - XJ) / (1 - XJ)));
const K = 0.42;
function timeline(e0, m) {
  const e = inR(e0), k = e[0], alvl = (e[1] * 258) / 32768, end = endOf(e[2]), fz = end / 4, ms = swellMs(e[5]);
  const top = [], bot = [];
  for (let j = 0; j <= 128; j++) {                                              // the attack, block by block
    const s = Math.min(j * 16, end);
    let gn = alvl;
    if (end - s < fz) gn *= (end - s) / fz;
    const hi = j < 128 && s < end ? peakOf(k, j, false) * gn : 0, lo = j < 128 && s < end ? peakOf(k, j, true) * gn : 0;
    const x = tX((s / 2048) * LA_MS);
    top.push([x, 0.5 + hi * K]); bot.push([x, 0.5 - lo * K]);
    if (s >= end) break;
  }
  const S = sustain(e, m), st = [], sb = [];
  for (let i = 0; i <= 420; i++) {                                              // the sustain's level, swelling, beating
    const x = i / 420, t = xT(x), sw = e[5] ? Math.min(1, t / ms) : Math.min(1, t / 0.73);
    const v = Math.min(1.1, S.pk * sw * beat(S, e, t));
    st.push([x, 0.5 + v * K]); sb.push([x, 0.5 - v * K]);
  }
  const ticks = [[100, "0.1 S"], [1000, "1 S"]], aEnd = tX((end / 2048) * LA_MS);
  const lines = [...ticks.map(([t]) => ({ pts: [[tX(t), 0], [tX(t), 1]], ghost: true })),
    { pts: st }, { pts: sb }, { pts: top, fill: "mid" }, { pts: bot, fill: "mid" }];
  const marks = [aEnd];
  if (e[5]) marks.push(tX(ms));
  return { lines, marks, grid: { cols: 0, rows: 4 },
    label: `${ATK[k]} ${pct(e[1])} · ${fmtMs((end / 2048) * LA_MS)}${e[5] ? " · SWEL " + fmtMs(ms) : ""}`,
    labels: [{ text: ATK[k], x: Math.max(0.01, aEnd / 2), y: 0.02, align: aEnd < 0.1 ? "left" : "center" },
      { text: WAVE[e[3]] + (e[4] ? " ×2" : ""), x: 0.99, y: 0.02, align: "right" },
      ...ticks.map(([t, s]) => ({ text: s, x: tX(t) + 0.008, y: 1, valign: "top" }))] };
}

// ---- 2. the sustain's harmonics under the low-pass -------------------------------------------------------------------
const dB = (a) => 20 * Math.log10(Math.max(a, 1e-6));
function spectrum(e0, m) {
  const e = inR(e0), cut = cutOf(e, m), g = gOf(cut), k = resK(e[7]), fc = cutoffHz(cut), S = sustain(e, m);
  const curve = FREQS.map((f, i) => [i / (FREQS.length - 1), dbY(dB(Math.hypot(...lad(f, g, k))))]);
  const bars = [];
  harm[e[3]].forEach(([a, b], i) => {
    const f = (i + 1) * F0, x = freqX(f), raw = dbY(dB(Math.hypot(a, b))), y = dbY(dB(Math.hypot(...S.hs[i])));
    if (raw <= 0.01) return;
    bars.push({ x0: x - 0.004, x1: x + 0.004, y0: 0, y1: raw, ghost: true });
    if (y > 0.01) bars.push({ x0: x - 0.004, x1: x + 0.004, y0: 0, y1: y });
  });
  const ct = cents(e);
  return { lines: [{ pts: curve, fill: "bottom" }], bars, marks: [freqX(fc)], grid: { cols: 3, rows: 3, logX: true },
    label: `${WAVE[e[3]]}${ct ? " ×2 " + ct + "CT" : ""} · ${fmtHz(fc)}${e[7] ? " · RES " + e[7] : ""}` };
}

// ---- 3. the structure: ATK round the filter, WAVE (×2) through the LP, both into the AMP ENV --------------------------
function structure(e0, m) {
  const e = inR(e0), fc = cutoffHz(cutOf(e, m)), ya = 0.8, yb = 0.25, on = e[1] > 0;
  const hz = fc >= 1000 ? (fc >= 10000 ? Math.round(fc / 1000) : Math.round(fc / 100) / 10) + "K" : Math.round(fc) + "";
  const boxes = [
    { x0: 0.01, x1: 0.25, y0: ya - 0.17, y1: ya + 0.17, text: ATK[e[0]], ghost: !on },
    { x0: 0.01, x1: 0.25, y0: yb - 0.17, y1: yb + 0.17, text: WAVE[e[3]] + (e[4] ? "×2" : "") },
    { x0: 0.33, x1: 0.6, y0: yb - 0.17, y1: yb + 0.17, text: "LP " + hz },
    { x0: 0.75, x1: 0.99, y0: 0.525 - 0.17, y1: 0.525 + 0.17, text: "AMP", fill: true },
  ];
  const lines = [
    { pts: [[0.25, ya], [0.68, ya], [0.68, 0.525], [0.75, 0.525]], ghost: !on },
    { pts: [[0.25, yb], [0.33, yb]] },
    { pts: [[0.6, yb], [0.68, yb], [0.68, 0.525]] },
  ];
  return { lines, boxes, grid: { cols: 0, rows: 0 } };
}

const DEF = [2, 100, 127, 0, 0, 0, 100, 0];
const ex = (name, e, a, fenv) => ({ name, e, p: { [P.ATK]: a[0], [P.DEC]: a[1], [P.SUS]: a[2], [P.REL]: a[3], ...(fenv ? { [P.ED_FLT]: fenv } : {}) } });
export default {
  pages: ["SOURCE", "SUSTAIN"],
  defaults: DEF,
  examples: [
    ex("DREAM BELL", [2, 110, 127, 0, 40, 60, 70, 10], [0, 90, 110, 80], 10),
    ex("MALLET KEY", [1, 127, 100, 2, 0, 0, 90, 0], [0, 80, 40, 50], 0),
    ex("PICK STRNG", [3, 120, 127, 0, 20, 30, 64, 10], [0, 85, 90, 60], 20),
    ex("THUMB BASS", [5, 110, 80, 0, 0, 0, 56, 30], [0, 70, 80, 20], 30),
    ex("BOW STRING", [6, 110, 127, 0, 40, 50, 58, 0], [6, 90, 120, 70], 0),
    ex("VOX PAD", [7, 100, 127, 3, 30, 70, 54, 20], [10, 90, 120, 80], 0),
  ],
  graphs: [
    { id: "time", title: "ATTACK + SUSTAIN", page: 1, wide: true, h: 160,
      why: "the hand-off in time: the attack's own sample (ALVL, cut at ALEN) over the sustain swelling in (SWEL), beating when DTUN doubles it, at its level after the filter" },
    { id: "spec", title: "SUSTAIN", page: 2,
      why: "the sustain wave's harmonics (faint: as played, bright: after the filter) under the 4-pole low-pass: what CUT and RES leave of WAVE" },
    { id: "route", title: "STRUCTURE", page: 0, h: 88, color: "#6FC2C9",
      why: "the attack goes round the filter: CUT, RES and ENV > FLT touch only the sustain; the AMP ENV shapes both" },
  ],
  draw: { time: timeline, spec: spectrum, route: structure },
};
