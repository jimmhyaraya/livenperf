// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// The pictures of the organic engines: WHEEL (eng_drawbar.c), STRINGS (eng_strings.c + eng_bbd.c), REED (eng_reed.c),
// VOICE (eng_formant.c). Each: { pages, defaults, examples, osc(e, m, ctx) (EDIT page 1), filter(e, m, ctx) (page 2) },
// as gr-classic.js's ANALOG: the same tables, mixes and filters as the C, played at C4.
import {
  P, FS, clamp, sine, saw, pulse, frac, noise, sampleWave, waveLines, svf, cutoffHz, responsePicture,
  fmtHz, timeMs, FREQS, RESP_N, dbY, freqX, NOTE16_C4, noteHz, WAVE_N,
} from "./gr-core.js";

const F0 = noteHz(NOTE16_C4);                                    // the note the pictures play (C4, 261.6 Hz)
const CTL = 32;                                                  // dsp.c: samples a block
const mod = (v, n) => (((v | 0) % n) + n) % n;                   // (uint32_t)p % n of a small value
const dbOf = (x) => 20 * Math.log10(Math.max(x, 1e-6));
const pct = (v) => Math.round((clamp(v, 0, 127) * 100) / 127);
const secs = (ms) => (ms < 1000 ? Math.round(ms) + " MS" : Math.round(ms / 100) / 10 + " S");
// a wave picture with the scale of all its lines (the ghosts' level is meant)
const wavePic = (ys, ghosts, label) => ({ lines: waveLines(ys, { ghosts }), label, grid: { cols: 8, rows: 4 } });
// a strip of time curves in the response's top band (above +7 dB, where the tone curves seldom go): faint lines
const STRIP0 = dbY(7), STRIP1 = 0.98;
const strip = (f, n = 160) => ({ pts: Array.from({ length: n + 1 }, (_, i) => [i / n, STRIP0 + clamp(f(i / n), 0, 1) * (STRIP1 - STRIP0)]), ghost: true });
// samples of a signal simulated at FS (buf), read at WAVE_N + 1 points
const resample = (buf) => sampleWave((_, u) => buf[Math.min(buf.length - 1, Math.round(u * (buf.length - 1)))], 1);

// ---- WHEEL: nine sine partials at the drawbar footages, a registration (REG) + SUB / BODY / TOP, PERC, CLICK, DRIVE, ROTR --
const DRW_FT = ["16", "5.3", "8", "4", "2.7", "2", "1.6", "1.3", "1"];
const DRW_RATIO = [0.5, 1.5, 1, 2, 3, 4, 5, 6, 8];
const DRW_LV = [0, 2920, 4125, 5827, 8231, 11627, 16423, 23198, 32767];             // 3 dB a step, Q15
const N_DRW_REG = ["FLUTE", "MELLO", "HOLLW", "SMOOT", "3BAR", "BLUES", "GOSPL", "ROCK", "TOPS", "CLARI", "REED", "STRNG",
  "CHAPL", "BRITE", "BASS", "FULL", "C-FLT", "C-248", "C-STR", "C-RED", "C-FUL", "C-BAS", "C-MIX", "C-SFT"];
const DRW_REG = ["008000000", "008400000", "800800000", "838000000", "888000000", "888800000", "888600006", "888000888",
  "800000888", "008080800", "008765432", "006876540", "004432000", "008888000", "858000000", "888888888",
  "008000000", "008808000", "008606060", "008080800", "808888888", "808000000", "008000888", "006400000"];
const N_DRW_PERC = ["OFF", "2ND", "3RD", "2SOFT", "3SOFT", "2SLOW", "3SLOW"], N_DRW_ROTR = ["OFF", "SLOW", "FAST"];
const WT_COMBO_H = [0.9157, 0.1099, 0.3022, 0.0549, 0.1831, 0.0275, 0.1282];       // wave_tables.h WT_COMBO, its sines
const combo = (ph) => WT_COMBO_H.reduce((a, h, i) => a + h * Math.sin(2 * Math.PI * (i + 1) * ph), 0);
const drwLevels = (e) => {                                                          // drw_level: 0..8 per bar
  const reg = DRW_REG[mod(e[0], 24)];
  return DRW_FT.map((_, k) => clamp(+reg[k] + (k < 2 ? e[1] : k < 4 ? e[2] : e[3]), 0, 8));
};
// drawbar_block: the bars' gains (normalised), the percussion's partial and level
function drwVoice(e) {
  const perc = mod(e[4], 7), lv = drwLevels(e).map((l, k) => (perc && k === 8 ? 0 : DRW_LV[l] / 32768));
  const s = lv.reduce((a, b) => a + b, 0);
  let norm = 2.4 / (s + 1.5);                                                      // 2 x 1.2 / (s + 1.5)
  if (perc === 1 || perc === 2 || perc === 5 || perc === 6) norm *= 0.7071;        // normal percussion: the bars -3 dB
  const isCombo = mod(e[0], 24) >= 16;
  // each partial's frequency: above ~6 kHz an octave down; the high rotor above ~800 Hz
  const fr = DRW_RATIO.map((r) => { let x = F0; while (x * r > 6000) x /= 2; return x * r; });
  return { g: lv.map((l) => l * norm), perc, pk: perc ? 3 + ((perc - 1) & 1) : -1, plev: perc === 3 || perc === 4 ? 24000 / 32768 * 0.5 : 24000 / 32768,
    isCombo, fr, ratio: fr.map((f) => f / F0) };
}
// the drawbars: nine bars 0..8 standing above their footages (the names under them, clear of the bars)
function drawbars(lv, label) {
  const w = 1 / 9, bars = [], labels = [], y0 = 0.2;
  lv.forEach((l, i) => {
    const x0 = i * w + w * 0.2, x1 = (i + 1) * w - w * 0.2;
    bars.push({ x0, x1, y0, y1: 0.97, ghost: true }, { x0, x1, y0, y1: y0 + (l / 8) * (0.97 - y0) });
    labels.push({ text: DRW_FT[i], x: (x0 + x1) / 2, y: 0.02, align: "center" });
  });
  return { lines: [], bars, labels, label, grid: { cols: 0, rows: 0 } };
}
const WHEEL = {
  pages: ["BARS", "TONE"],
  defaults: [4, 0, 0, 0, 0, 40, 0, 1],
  examples: [
    { name: "SOUL ORGAN", e: [3, 0, 0, 0, 0, 25, 10, 1] }, { name: "GOSPEL", e: [6, 0, 0, 0, 1, 60, 40, 2] },
    { name: "JAZZ ORGAN", e: [4, 0, 0, 0, 2, 50, 8, 1] }, { name: "DIRTY B3", e: [5, 0, 0, 0, 0, 60, 90, 2] },
    { name: "HOUSE ORGN", e: [13, 2, 0, 1, 1, 80, 22, 0] }, { name: "GARAGE ORG", e: [20, 0, 0, 0, 0, 40, 60, 0] },
  ],
  // BARS: the nine drawbars as they stand (the registration plus SUB / BODY / TOP; PERC on silences the 1')
  osc(e) {
    const lv = drwLevels(e), perc = mod(e[4], 7);
    if (perc) lv[8] = 0;
    const r = mod(e[0], 24);
    return drawbars(lv, `${N_DRW_REG[r]} · ${lv.join("")}`);
  },
  // TONE: the summed wave (sines, or COMBO's soft squares below ~3 kHz) through the DRIVE; ghosts: the key's strike
  // (the PERC partial and the CLICK at their start) and the rotor's swing (each rotor's amplitude at its low)
  filter(e) {
    const V = drwVoice(e), clk = (clamp(e[5], 0, 127) * 180) / 32768, drv = clamp(e[6], 0, 127), rot = mod(e[7], 3);
    const dg = 256 + drv * 6, dcomp = (6 * 256 * 256) / (512 + dg) / 256;
    const cycles = 2, L = Math.round((cycles * FS) / F0);
    const part = (k, ph) => (V.isCombo && V.fr[k] < 3000 ? combo(ph * V.ratio[k]) : sine(ph * V.ratio[k]));
    const ph0 = DRW_RATIO.map((_, k) => frac(k * 0.6180339887));                   // the wheels' spread phases
    const drive = (x) => (drv ? Math.tanh(clamp((x * dg) / 512, -2, 2)) * dcomp : x);
    const voice = (amHi, amLo, strike) => {
      const rn = noise(5), buf = new Float32Array(L + 1);
      let hp = 0, ck = 1, ckq = clk;
      for (let i = 0; i <= L; i++) {
        const ph = (i * F0) / FS;
        let acc = 0;
        for (let k = 0; k < 9; k++) {
          let g = V.g[k];
          if (strike && k === V.pk) g += V.plev;                                   // the percussion at its strike
          if (!g) continue;
          acc += g * (V.fr[k] < 800 ? amLo : amHi) * part(k, ph + ph0[k] / V.ratio[k]);
        }
        if (strike && clk) {                                                       // the click: high-passed noise
          if (i && i % CTL === 0) ck *= 0.75;
          ckq = ck * clk;
          const z = rn() * 0.5, y = z - hp;
          hp += y / 8;
          acc += y * ckq;
        }
        buf[i] = drive(acc);
      }
      return resample(buf);
    };
    const y = voice(1, 1, false), ghosts = [];
    if (V.perc || clk) ghosts.push(voice(1, 1, true));
    if (rot) ghosts.push(voice(1 - 13000 / 32767, 1 - 7000 / 32767, false));      // AM: high rotor 40 %, low 21 %
    const label = `PERC ${N_DRW_PERC[V.perc]} · DRV ${pct(drv)}% · ${rot ? N_DRW_ROTR[rot] + (rot === 2 ? " 6.7" : " 0.8") + " HZ" : "ROTR OFF"}`;
    return wavePic(y, ghosts, label);
  },
};

// ---- STRINGS: saws at 16' 8' 4', four voicings (VLN VLA CEL BASS), TONE (two one-poles), the ENSEMBLE (eng_bbd.c) ----
// one-pole y += (x - y) c: its magnitude at f
const onePoleMag = (c, f) => { const w = (2 * Math.PI * Math.min(f, FS / 2)) / FS, a = 1 - c; return c / Math.hypot(1 - a * Math.cos(w), a * Math.sin(w)); };
const STRINGS = {
  pages: ["MIX", "TONE"],
  defaults: [110, 60, 40, 0, 80, 110, 0, 50],
  examples: [
    { name: "STR MACH", e: [110, 60, 50, 0, 80, 110, 0, 50] }, { name: "BIG STRING", e: [70, 110, 90, 30, 64, 127, 30, 40] },
    { name: "VIOLINS 8", e: [127, 0, 0, 0, 100, 100, 0, 60] }, { name: "CELLO BASS", e: [0, 40, 110, 100, 50, 80, 0, 40] },
    { name: "SWELL STR", e: [110, 80, 60, 0, 70, 110, 100, 50] }, { name: "BRIGHT STR", e: [127, 90, 0, 0, 127, 90, 0, 60] },
  ],
  // MIX: the voicings summed, before the TONE: VLN 8' + 4'/2, VLA the 8' through ~2 kHz, CEL 16' + VLA's 8'/2, BASS the
  // 16' through ~800 Hz; two cycles of the 8' (one of the 16')
  osc(e) {
    const [lv, la, lc, lb] = e.slice(0, 4).map((v) => (clamp(v, 0, 127) * 129) / 32768);
    const per = FS / F0, L = Math.round(2 * per), warm = Math.round(4 * per);
    const buf = new Float32Array(L + 1);
    let a = 0, b = 0;
    for (let i = -warm; i <= L; i++) {
      const ph = ((i + warm) * F0) / FS, o8 = saw(ph), o4 = saw(2 * ph), o16 = saw(ph / 2);
      a += (o8 - a) / 4;
      b += (o16 - b) / 8;
      if (i >= 0) buf[i] = (o8 + o4 / 2) * lv + a * la + (o16 + a / 2) * lc + b * lb;
    }
    const ft = [];
    if (lb || lc) ft.push("16'");
    if (lv || la || lc) ft.push("8'");
    if (lv) ft.push("4'");
    const y = resample(buf);
    return wavePic(y, [], ft.length ? `SAWS ${ft.join(" ")}` : "SILENT");
  },
  // TONE: the two one-poles' response with the ENSEMBLE's average (the dry less half the wet, the three delays of 5 ..
  // 9.4 ms averaged over their sweep, through its roll-off); in the top band the three taps' sweep over 4 s (SPD)
  filter(e, m) {
    const tone = clamp(e[4], 0, 127), ens = clamp(e[5], 0, 127), crsc = clamp(e[6], 0, 127), spd = clamp(e[7], 0, 127);
    const tk = clamp(1500 + tone * 240 + ((m.cutoff | 0) >> 3), 800, 32000) / 32768;
    const wet = (ens * 86) / 32768, slow = 0.3 + (spd * 0.9) / 127, fast = slow * 9 + slow / 3;
    const tri = (x) => { const f = frac(x); return f < 0.5 ? 2 * f : 2 - 2 * f; };     // bbd_tri, 0..1
    const delay = (s, f, k) => 220 + tri(s + k / 3) * 192 + tri(f + k / 3) * 16;      // samples
    const SNAP = 24, snaps = Array.from({ length: SNAP }, (_, j) => [0, 1, 2].map((k) => delay(j / SNAP, frac(j * 0.618), k)));
    const dbs = FREQS.map((f) => {
      const t = onePoleMag(tk, f) ** 2;
      if (!ens) return dbOf(t);
      const w = (2 * Math.PI * Math.min(f, FS / 2)) / FS, lpc = { re: 0.5 / (1 - 0.5 * Math.cos(w)), im: 0 };
      // the roll-off lp += (acc - lp) / 2: 0.5 / (1 - 0.5 e^-jw)
      const dr = 1 - 0.5 * Math.cos(w), di = 0.5 * Math.sin(w), dd = dr * dr + di * di;
      lpc.re = (0.5 * dr) / dd; lpc.im = (-0.5 * di) / dd;
      let pw = 0;
      for (const ds of snaps) {
        let sr = 0, si = 0;
        for (const d of ds) { sr += Math.cos(w * d); si -= Math.sin(w * d); }
        const hr = 1 - wet / 2 + wet * (lpc.re * sr - lpc.im * si), hi = wet * (lpc.re * si + lpc.im * sr);
        pw += hr * hr + hi * hi;
      }
      return dbOf(t * Math.sqrt(pw / SNAP));
    });
    const fc = (-Math.log(1 - tk) * FS) / (2 * Math.PI);
    const pic = responsePicture(dbs, { fc: Math.min(fc, 20000), label: `TONE ${fc > 16000 ? "OPEN" : fmtHz(fc)} · ENS ${pct(ens)}%${crsc ? " · SWL " + secs((4000 * crsc) / 127) : ""}` });
    if (ens) {
      const T = 4;                                                                   // seconds across
      pic.lines.unshift(...[0, 1, 2].map((k) => strip((u) => (delay(u * T * slow, u * T * fast, k) - 220) / 208)));
    }
    return pic;
  },
};

// ---- REED: free reeds (narrow pulses) by register, detuned for the musette, air noise, the bellows, the cabinet LP ------
const REED_REG = [
  [[1, 0]], [[0, 0]], [[0, 0], [1, 0]], [[1, -2], [1, 0], [1, 2]], [[0, 0], [1, 0], [1, 2], [2, 0]], [[1, 0], [2, 1]], [[1, 0]],
];
const REED_GAIN = [0, 32767, 23170, 18919, 16384];
const N_REED_REG = ["8'", "16'", "16+8", "MUSET", "MASTR", "BANDO", "HARMO"];
const REED_PR = 18000 + 100 * 115;                                                   // the pressure a held note reaches (vel 100)
function reedWave(e, T) {
  const r = mod(e[0], 7), ranks = REED_REG[r], d = clamp(e[1], 0, 127) * 5, pr = REED_PR;
  const bq = (clamp(e[2], 0, 127) * 258 * (16384 + pr / 2)) / 32768;
  let pw = 0.5 - (bq * 49806) / 4294967296;
  if (r === 6) pw -= pw / 4;
  const g = (REED_GAIN[ranks.length] / 32768) * ((16384 + pr / 2) / 32768);
  let air = clamp(e[3], 0, 127) * 150;
  if (r === 6) air += 6000;
  const fk = ranks.map(([o, s]) => F0 * [0.5, 1, 2][o] * (1 + ((d * s) >> 1) / 32768));
  const ph0 = ranks.map((_, k) => frac((k + 1) * 0.6180339887));
  const L = Math.round((2 * FS) / F0), buf = new Float32Array(L + 1), rn = noise(11);
  let n1 = 0, n2 = 0;
  for (let i = -200; i <= L; i++) {
    const z = rn() * 0.5;
    n1 += (z - n1) / 2;
    n2 += (n1 - n2) / 16;
    if (i < 0) continue;
    const t = T + i / FS;
    let s = 0;
    for (let k = 0; k < ranks.length; k++) s += pulse(ph0[k] + fk[k] * t, pw);
    buf[i] = s * g + (n1 - n2) * (air * pr) / 32768 / 32768;
  }
  return { y: resample(buf), pw, beat: d ? (F0 * d) / 32768 / (r === 5 ? 2 : 1) : 0, r };
}
const REED = {
  pages: ["REEDS", "AIR"],
  defaults: [0, 40, 64, 0, 0, 0, 100, 0],
  examples: [
    { name: "CUMBIA ACC", e: [3, 50, 80, 10, 30, 0, 100, 0] }, { name: "MASTER ACC", e: [4, 40, 80, 8, 30, 0, 104, 0] },
    { name: "BANDONEON", e: [5, 12, 60, 14, 60, 0, 88, 10] }, { name: "BLUES HARP", e: [6, 0, 90, 30, 30, 20, 92, 20] },
    { name: "BASSOON", e: [1, 0, 50, 6, 40, 0, 70, 0] }, { name: "SHAKE ACC", e: [2, 30, 70, 10, 30, 70, 96, 0] },
  ],
  // REEDS: the register's reeds summed (pulses, their width from BRIG and the held note's pressure), with the AIR; the
  // detuned reeds' beating: a ghost half a beat later
  osc(e) {
    const T = 0.2, a = reedWave(e, T), ghosts = [];
    if (a.beat && REED_REG[a.r].some(([, s]) => s)) ghosts.push(reedWave(e, T + 0.5 / a.beat).y);
    const det = REED_REG[a.r].some(([, s]) => s) ? ` · ${Math.round((1200 * Math.log2(1 + (clamp(e[1], 0, 127) * 5) / 32768)) * 10) / 10} CT` : "";
    return wavePic(a.y, ghosts, `${N_REED_REG[a.r]} · PW ${Math.round(a.pw * 100)}%${det}`);
  },
  // AIR: the cabinet's 2-pole low-pass (CUT, RES); in the top band the level over 0.6 s: the bellows' pressure rising
  // (BELW) and the shake's tremolo (SHKE)
  filter(e, m) {
    const cut = (clamp(e[6], 0, 127) << 8) + (m.cutoff | 0), fc = cutoffHz(cut), res = clamp(e[7], 0, 127);
    const belw = clamp(e[4], 0, 127), sh = clamp(e[5], 0, 127);
    const pic = responsePicture(svf("LP", cut, res), { fc, label: `LP ${fmtHz(fc)} · RES ${res}${sh ? " · SHKE" : ""}` });
    if (belw || sh) {
      const kb = Math.floor(32767 / (1 + Math.floor((belw * belw) / 29))) / 32768, blocks = Math.round((0.6 * FS) / CTL), lv = [];   // 0.6 s across
      let pr = 0;
      for (let b = 0; b <= blocks; b++) {
        pr = clamp(pr + (REED_PR - pr) * kb, 0, 32767);
        const t = (b * CTL) / FS, trem = sh ? 1 - ((sh * 120) / 32768) * (0.5 + 0.5 * Math.sin(2 * Math.PI * ((3500 + sh * 35) / 1000) * t)) : 1;
        lv.push((0.5 + pr / 65536) * trem);
      }
      pic.lines.unshift(strip((u) => lv[Math.round(u * blocks)], 240));
    }
    return pic;
  },
};

// ---- VOICE: a glottal pulse into four Klatt resonators (F1 F2 F3 from the vowel position, F4 3300 Hz), Hillenbrand -------
const VOWEL_F = [[768, 1333, 2522], [580, 1799, 2605], [342, 2322, 3000], [497, 910, 2459], [378, 997, 2343]];
const VOWEL_B = [[90, 100, 160], [70, 100, 170], [50, 120, 200], [70, 80, 150], [60, 80, 150]];
const VOWELS = ["A", "E", "I", "O", "U"];
function vowelAt(pos) {                                                             // pos 0..127 << 8, A E I O U
  let x = (clamp(pos, 0, 127 << 8) * 33027) / 2 ** 20, i = Math.floor(x / 256), fr = (x % 256) / 256;
  if (i >= 4) { i = 3; fr = 1; }
  return { f: [0, 1, 2].map((j) => VOWEL_F[i][j] + (VOWEL_F[i + 1][j] - VOWEL_F[i][j]) * fr), b: [0, 1, 2].map((j) => VOWEL_B[i][j] + (VOWEL_B[i + 1][j] - VOWEL_B[i][j]) * fr) };
}
const vowelName = (pos) => { const x = (clamp(pos, 0, 127 << 8) / 256) * 4 / 127, i = Math.round(x); return Math.abs(x - i) < 0.2 ? VOWELS[i] : VOWELS[Math.floor(x)] + "/" + VOWELS[Math.min(4, Math.floor(x) + 1)]; };
// the four resonators (Hz) as formant_render sets them: SHIFT's ratio, Q's bandwidth factor, F1 kept above F0
function formants(pos, e) {
  const v = vowelAt(pos), ratio = Math.pow(2, clamp(e[3], -12, 12) / 12), bws = Math.pow(2, ((64 - clamp(e[6], 0, 127)) * 4) / 192);
  const f = [], b = [];
  for (let j = 0; j < 3; j++) {
    let fj = v.f[j] * ratio, bj = v.b[j] * ratio * bws;
    const lim = F0 * (1 + 1 / 16);
    if (j === 0 && fj < lim) { bj = (bj * lim) / fj; fj = lim; }
    f.push(clamp(fj, 60, 7000)); b.push(clamp(bj, 20, 1500));
  }
  f.push(clamp(3300 * ratio, 60, 7000)); b.push(clamp(250 * ratio * bws, 20, 1500));
  return { f, b };
}
const klatt = (f, bw) => { const r = Math.exp((-Math.PI * bw) / FS), B = 2 * r * Math.cos((2 * Math.PI * f) / FS), C = -r * r; return { A: 1 - B - C, B, C }; };
const klattDb = (rs) => FREQS.map((hz) => {
  const w = (2 * Math.PI * Math.min(hz, FS / 2)) / FS;
  return rs.reduce((a, { A, B, C }) => a + dbOf(A / Math.hypot(1 - B * Math.cos(w) - C * Math.cos(2 * w), B * Math.sin(w) + C * Math.sin(2 * w))), 0);
});
// the vowel positions of a held note: VOWL at the start, VOWL2 once TALK has run (if it runs), RAND's pull towards rv
const vowelPos = (e, m, which, rv = null) => {
  let v = clamp(e[which], 0, 127) << 8;
  if (rv != null) v += ((rv - v) * clamp(e[7], 0, 127) * 258) / 32768;
  return v + (m.cutoff | 0);
};
function voiceWave(e, m, pos) {
  const { f, b } = formants(pos, e), rs = f.map((fj, j) => klatt(fj, b[j]));
  const buzz = clamp((clamp(e[4], 0, 127) << 8) + (m.shape - (64 << 8)) + (100 - 96) * 40, 0, 127 << 8);
  const oq = (58982 - (buzz * 284) / 256) / 65536, tilt = (2500 + (buzz * 109) / 256) / 16384, tp = (oq * 166) / 256;
  const br = clamp(e[5], 0, 127), gv = (32767 - br * br * 2) / 32768, gn = (br * 258) / 32768, kk = (4 + (buzz >> 10)) / 4;
  const per = FS / F0, L = Math.round(2 * per), warm = Math.round(10 * per), buf = new Float32Array(L + 1), rn = noise(9);
  const y1 = [0, 0, 0, 0], y2 = [0, 0, 0, 0];
  let lp = 0, prev = 0;
  for (let i = -warm; i <= L; i++) {
    const ph = frac(((i + warm) * F0) / FS);
    let ex = ph < tp ? Math.sin((Math.PI * ph) / tp) * (17644 / 32768) : ph < oq ? -Math.sin(((Math.PI / 2) * (ph - tp)) / (oq - tp)) : 0;
    lp += (ex - lp) * tilt;
    let x = lp * gv;
    if (gn) { const nz = rn() * gn; x += ph < oq ? nz : nz / 2; }
    let a = x;
    for (let j = 0; j < 4; j++) { const { A, B, C } = rs[j], o = A * a + B * y1[j] + C * y2[j]; y2[j] = y1[j]; y1[j] = o; a = o; }
    if (i >= 0) buf[i] = a + (a - prev) * kk;
    prev = a;
  }
  return resample(buf);
}
const VOICE = {
  pages: ["VOWL", "TONE"],
  defaults: [0, 64, 0, 0, 64, 10, 64, 0],
  examples: [
    { name: "CHOIR AAH", e: [0, 0, 0, 0, 40, 22, 60, 0] }, { name: "SOUL OOH", e: [110, 0, 0, 0, 30, 30, 55, 0] },
    { name: "TALKBOX", e: [32, 95, 60, 0, 100, 4, 75, 0] }, { name: "WOW BASS", e: [95, 0, 68, 0, 100, 0, 80, 0] },
    { name: "ROBOT", e: [40, 40, 0, 0, 127, 0, 110, 0] }, { name: "VOX PAD", e: [20, 100, 110, 0, 50, 30, 60, 10] },
  ],
  // VOWL: the four resonators' response for the vowel the note starts on (F1 F2 F3 marked); with TALK, a ghost of VOWL2
  // where it goes. Normalised: the highest peak at +3 dB
  osc(e, m) {
    const talk = clamp(e[2], 0, 127), p0 = vowelPos(e, m, 0), p1 = vowelPos(e, m, 1);
    const resp = (pos) => { const { f, b } = formants(pos, e); return { f, dbs: klattDb(f.map((fj, j) => klatt(fj, b[j]))) }; };
    const a = resp(p0), g = talk ? resp(p1) : null;
    const top = Math.max(...a.dbs, ...(g ? g.dbs : [])) - 3;
    const sh = (d) => d.map((v) => v - top);
    const pic = responsePicture(sh(a.dbs), { ghost: g ? sh(g.dbs) : null,
      label: talk ? `${vowelName(p0)} > ${vowelName(p1)} · ${secs(timeMs(talk))}` : `VOWEL ${vowelName(p0)} · ${Math.round(a.f[0])} ${Math.round(a.f[1])} HZ` });
    pic.marks = a.f.slice(0, 3).map(freqX);
    const ad = sh(a.dbs);
    pic.labels = a.f.slice(0, 3).map((fj, j) => { const x = freqX(fj); return { text: "F" + (j + 1), x: x + 0.035, y: clamp(dbY(ad[Math.round(x * RESP_N)]) + 0.1, 0.55, 0.95), align: "center" }; });
    return pic;
  },
  // TONE: the sung wave at C4: the glottal pulse (BUZZ: open quotient and tilt; BRTH: noise, the voicing fading) through
  // the resonators (Q their bandwidths) and the presence; the held vowel. RAND: ghosts at the two ends of its pull
  filter(e, m) {
    const which = e[2] ? 1 : 0, y = voiceWave(e, m, vowelPos(e, m, which));
    const ghosts = e[7] > 0 ? [0, 127 << 8].map((rv) => voiceWave(e, m, vowelPos(e, m, which, rv))) : [];
    const buzz = clamp(e[4], 0, 127), oq = (58982 - (((buzz << 8) + 160) * 284) / 256) / 65536;
    return wavePic(y, ghosts, `OPEN ${Math.round(clamp(oq, 0.35, 0.9) * 100)}% · BRTH ${pct(e[5])}% · Q ${e[6]}`);
  },
};

export const ORGANIC = { WHEEL, STRINGS, REED, VOICE };
