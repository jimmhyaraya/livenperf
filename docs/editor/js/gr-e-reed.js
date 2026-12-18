// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// REED's pictures (firmware/src/eng_reed.c): the free reeds of the accordion, the bandoneon and the harmonica.
//   REGISTER  the register switch as accordionists read it: a round button in three bands (4' above, 8' in the middle,
//             16' below), one dot a reed; the 8' tremolo reeds sit left (tuned low) and right (tuned high) of the
//             centre, further apart the more DTUN beats them
//   REED      the reeds summed at C4: narrow pulses (BRIG and the held note's pressure set the width) with the AIR;
//             a ghost half a beat later where reeds beat
//   CABINET   the 2-pole low-pass (CUT, RES) over the register's harmonics: which of the reed's partials it keeps
//   BELLOWS   one held note's loudness over 1.5 s: the pressure swelling in (BELW), the reeds' beating (DTUN) and the
//             bellows shaken (SHKE); the pressure itself faint
// A faithful approximation played at C4, velocity 100: the same register table, widths, gains and follower as the C.
import { P, FS, clamp, pulse, frac, noise, sampleWave, waveLines, svf, cutoffHz, fmtHz, FREQS, RESP_N, dbY, freqX, NOTE16_C4, noteHz } from "./gr-core.js?v=0fc976e0";

const F0 = noteHz(NOTE16_C4);                                    // C4, 261.6 Hz
const CTL = 32;                                                  // dsp.c: samples a block (the follower's step)
const mod = (v, n) => (((v | 0) % n) + n) % n;
const dbOf = (x) => 20 * Math.log10(Math.max(x, 1e-6));
// eng_reed.c REED_REG: each reed an octave code (0: 16', 1: 8', 2: 4') and a detune sign in half DTUNs
const REED_REG = [
  [[1, 0]], [[0, 0]], [[0, 0], [1, 0]], [[1, -2], [1, 0], [1, 2]], [[0, 0], [1, 0], [1, 2], [2, 0]], [[1, 0], [2, 1]], [[1, 0]],
];
const REED_GAIN = [0, 32767, 23170, 18919, 16384];               // 1 / sqrt(reeds)
const N_REED_REG = ["8'", "16'", "16+8", "MUSET", "MASTR", "BANDO", "HARMO"];
const OCT = [0.5, 1, 2];
const reedsOf = (e) => REED_REG[mod(e[0], 7)];
const detQ = (e) => clamp(e[1], 0, 127) * 5;                     // d = DTUN x 5 (Q15 of the frequency)
const ratioOf = (e, [o, s]) => OCT[o] * (1 + ((detQ(e) * s) >> 1) / 32768);
const cents = (e) => Math.round(1200 * Math.log2(1 + detQ(e) / 32768) * 10) / 10;
const beats = (e) => reedsOf(e).some(([, s]) => s) && detQ(e) > 0;
// the pulse's width (reed_render): BRIG, more with the pressure pr (Q15); HARMO a quarter narrower
function widthOf(e, pr) {
  const bq = Math.trunc((clamp(e[2], 0, 127) * 258 * (16384 + (pr >> 1))) / 32768);
  let pw = 0x80000000 - bq * 49806;
  if (mod(e[0], 7) === 6) pw -= Math.floor(pw / 4);
  return pw / 4294967296;
}
const prOf = (vel) => 18000 + clamp(vel, 0, 127) * 115;          // the pressure a held note reaches
const gainOf = (n, pr) => (REED_GAIN[n] / 32768) * ((16384 + (pr >> 1)) / 32768);

// ---- REGISTER: the switch symbol --------------------------------------------------------------------------------------
const CX = 0.3, CY = 0.5, RX = 0.15, RY = 0.48, BAND = RY / 3;
const ell = (a) => [CX + RX * Math.cos(a), CY + RY * Math.sin(a)];
const chord = (y) => { const w = RX * Math.sqrt(Math.max(0, 1 - ((y - CY) / RY) ** 2)); return { pts: [[CX - w, y], [CX + w, y]], ghost: true }; };
function register(e) {
  const r = mod(e[0], 7), ranks = REED_REG[r], bandY = [CY - 2 * BAND, CY, CY + 2 * BAND];   // 16' 8' 4'
  const spread = 0.035 + (0.075 * clamp(e[1], 0, 127)) / 127;  // how far the tremolo reeds stand off the centre
  const dots = [], by = [[], [], []];
  for (const [o, s] of ranks) by[o].push(s);
  by.forEach((ss, o) => ss.forEach((s, i) => {
    const off = s ? (s / 2) * spread : ss.length > 1 && ss.every((x) => !x) ? (i - (ss.length - 1) / 2) * 0.05 : 0;
    dots.push([CX + off, bandY[o]]);
  }));
  const outline = { pts: Array.from({ length: 73 }, (_, i) => ell((i / 72) * 2 * Math.PI)) };
  const feet = ["16'", "8'", "4'"], labels = [];
  const words = by.map((ss, o) => {
    if (!ss.length) return "";
    const n = ss.length, det = ss.some((s) => s) && detQ(e);
    if (o === 1) return n > 1 ? `${n} REEDS${det ? " ±" + cents(e) + " CT" : ""}` : r === 6 ? "HARP REED" : "1 REED";
    return (o === 0 ? "SUB" : "OCTAVE") + (det ? ` +${Math.round(cents(e) / 2 * 10) / 10} CT` : "");
  });
  feet.forEach((f, o) => {
    labels.push({ text: f, x: CX - RX - 0.03, y: bandY[o], align: "right", valign: "middle", color: by[o].length ? "text" : undefined });
    if (words[o]) labels.push({ text: words[o], x: CX + RX + 0.04, y: bandY[o], align: "left", valign: "middle", color: "line" });
  });
  return { lines: [chord(CY - BAND), chord(CY + BAND), outline], dots, labels, label: N_REED_REG[r], grid: { cols: 0, rows: 0 } };
}

// ---- REED: the reeds summed, two cycles of C4 -------------------------------------------------------------------------
function reedWave(e, T, pr) {
  const r = mod(e[0], 7), ranks = REED_REG[r], pw = widthOf(e, pr), g = gainOf(ranks.length, pr);
  const air = clamp(e[3], 0, 127) * 150 + (r === 6 ? 6000 : 0);
  const fk = ranks.map((k) => F0 * ratioOf(e, k)), ph0 = ranks.map((_, k) => frac((k + 1) * 0.6180339887));
  const L = Math.round((2 * FS) / F0), buf = new Float32Array(L + 1), rn = noise(11);
  let n1 = 0, n2 = 0;
  for (let i = -200; i <= L; i++) {                             // the air: noise, band-passed by two one-poles
    const z = rn() * 0.5;
    n1 += (z - n1) / 2;
    n2 += (n1 - n2) / 16;
    if (i < 0) continue;
    const t = T + i / FS;
    let s = 0;
    for (let k = 0; k < ranks.length; k++) s += pulse(ph0[k] + fk[k] * t, pw);
    buf[i] = s * g + ((n1 - n2) * air * pr) / 32768 / 32768;
  }
  return { y: sampleWave((_, u) => buf[Math.min(L, Math.round(u * L))], 1), pw };
}
function reedPic(e, m) {
  const pr = prOf(m.vel ?? 100), a = reedWave(e, 0.2, pr), ghosts = [];
  if (beats(e)) ghosts.push(reedWave(e, 0.2 + 0.5 / ((F0 * detQ(e)) / 32768), pr).y);
  const air = clamp(e[3], 0, 127) || mod(e[0], 7) === 6;
  return { lines: waveLines(a.y, { ghosts }), label: `PW ${Math.round(a.pw * 100)}%${air ? " · AIR" : ""}`, grid: { cols: 8, rows: 4 } };
}

// ---- CABINET: the low-pass over the register's partials ---------------------------------------------------------------
function cabinet(e, m) {
  const cut = (clamp(e[6], 0, 127) << 8) + (m.cutoff | 0) + ((48 * ((m.pitch16 ?? NOTE16_C4) - 60 * 16)) >> 4);
  const fc = cutoffHz(cut), res = clamp(e[7], 0, 127), resp = svf("LP", cut, res), pw = widthOf(e, prOf(m.vel ?? 100));
  const at = (hz) => resp[clamp(Math.round((Math.log(hz / 20) / Math.log(1000)) * RESP_N), 0, RESP_N)];
  const bars = [], seen = new Set(), a1 = Math.sin(Math.PI * pw);
  for (const k of reedsOf(e)) {
    const f = F0 * OCT[k[0]];
    if (seen.has(k[0])) continue;                                // (detuned 8' reeds share their partials' places)
    seen.add(k[0]);
    for (let n = 1; f * n < 16000 && n <= 48; n++) {
      const lv = dbOf(Math.abs(Math.sin(Math.PI * n * pw)) / (n * a1)) + at(f * n), x = freqX(f * n);
      if (lv > -36) bars.push({ x0: x - 0.003, x1: x + 0.003, y0: 0, y1: dbY(lv) });
    }
  }
  return { lines: [{ pts: resp.map((v, i) => [i / RESP_N, dbY(v)]), fill: "bottom" }], bars, marks: [freqX(fc)],
    label: `LP ${fmtHz(fc)} · RES ${res}`, grid: { cols: 3, rows: 3, logX: true } };
}

// ---- BELLOWS: a held note's loudness over 1.5 s --------------------------------------------------------------------------
const SPAN = 1.5;
function bellows(e, m) {
  const ranks = reedsOf(e), n = ranks.length, tgt = prOf(m.vel ?? 100), belw = clamp(e[4], 0, 127), sh = clamp(e[5], 0, 127);
  const kb = Math.trunc(32767 / (1 + Math.trunc((belw * belw) / 29))) / 32768;
  const shHz = (3500 + sh * 35) / 1000, depth = (sh * 120) / 32768;
  const per = FS / F0, W = 2 * per, N = Math.floor((SPAN * FS) / W);   // a window of two C4 periods (one of 16')
  const inc = ranks.map((k) => (F0 * ratioOf(e, k)) / FS), ph = ranks.map((_, k) => frac((k + 1) * 0.6180339887));
  const loud = [], press = [];
  let pr = 0, blk = -1, pw = 0.5, g = 0, trem = 1, i = 0;
  for (let w = 0; w <= N; w++) {
    let acc = 0, c = 0;
    const end = Math.round((w + 1) * W);
    for (; i < end; i++) {
      const b = Math.floor(i / CTL);
      if (b !== blk) {                                             // per block, as reed_render: the follower, width, gain
        blk = b;
        pr = clamp(Math.trunc(pr + (tgt - pr) * kb), 0, 32767);
        pw = widthOf(e, pr);
        trem = sh ? 1 - depth * (0.5 + 0.5 * Math.sin((2 * Math.PI * shHz * b * CTL) / FS)) : 1;
        g = gainOf(n, pr) * trem;
      }
      let s = 0;
      for (let k = 0; k < n; k++) s += pulse(ph[k] + inc[k] * i, pw);
      s *= g;
      acc += s * s; c++;
    }
    loud.push(Math.sqrt(acc / Math.max(1, c)));
    press.push(pr / 32767);
  }
  const top = 0.62;                                                // (an 8' reed at full pressure, its width ~35 %)
  const X = (w) => w / N;
  const lines = [{ pts: press.map((v, w) => [X(w), 0.04 + v * 0.9]), ghost: true },
    { pts: loud.map((v, w) => [X(w), 0.04 + clamp(v / top, 0, 1) * 0.9]), fill: "bottom" }];
  let t99 = 0;                                                     // the swell: 90 % of the way
  for (let w = 0; w <= N; w++) if (press[w] < 0.9 * (tgt / 32767)) t99 = w;
  const sw = belw ? (t99 * W) / FS : 0, bt = beats(e) ? (F0 * detQ(e)) / 32768 : 0;
  const parts = [belw ? `SWELL ${sw < 1 ? Math.round(sw * 1000) + " MS" : sw.toFixed(1) + " S"}` : "AT ONCE"];
  if (bt) parts.push(`BEAT ${bt.toFixed(1)} HZ`);
  if (sh) parts.push(`SHAKE ${shHz.toFixed(1)} HZ`);
  return { lines, marks: belw ? [X(t99)] : [], label: parts.join(" · "), grid: { cols: 6, rows: 4 } };
}

// the presets of eng_reed.c (ADSR as their p)
const ex = (name, e, [a, d, s, r]) => ({ name, e, p: { [P.ATK]: a, [P.DEC]: d, [P.SUS]: s, [P.REL]: r } });
export default {
  pages: ["REEDS", "BELLOWS"],
  defaults: [0, 40, 64, 0, 0, 0, 100, 0],
  examples: [
    ex("CUMBIA ACC", [3, 50, 80, 10, 30, 0, 100, 0], [4, 64, 127, 14]), ex("MASTER ACC", [4, 40, 80, 8, 30, 0, 104, 0], [4, 64, 127, 14]),
    ex("BANDONEON", [5, 12, 60, 14, 60, 0, 88, 10], [14, 64, 127, 24]), ex("BLUES HARP", [6, 0, 90, 30, 30, 20, 92, 20], [6, 64, 127, 18]),
    ex("SHAKE ACC", [2, 30, 70, 10, 30, 70, 96, 0], [4, 64, 127, 14]), ex("REED ORGAN", [2, 20, 40, 4, 80, 0, 76, 0], [20, 64, 127, 30]),
  ],
  graphs: [
    { id: "reg", title: "REGISTER", page: 1, why: "which reeds sound, as an accordion's register switch: 16' 8' 4' and the tremolo reeds' detune" },
    { id: "reed", title: "REED", page: 1, why: "the reeds' summed wave: BRIG narrows the pulse, AIR adds breath, the beating reeds drift" },
    { id: "cab", title: "CABINET", page: 2, why: "which of the register's harmonics the low-pass (CUT, RES) lets through" },
    { id: "bellows", title: "BELLOWS", page: 2, wide: true, why: "a held note over 1.5 s: the bellows' swell (BELW), the musette's beating and the shake (SHKE)" },
  ],
  draw: { reg: register, reed: reedPic, cab: cabinet, bellows },
};
