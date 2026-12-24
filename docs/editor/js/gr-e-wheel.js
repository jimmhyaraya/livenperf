// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// WHEEL's own pictures (firmware/src/eng_drawbar.c): a tonewheel organ (and the 60s' transistor combo organ, REG 16..23).
// What an organist reads off a drawbar organ: the nine drawbars as they stand, which harmonics they make, what a key
// strike does (percussion, single trigger, key click), how the rotary speaker spins and ramps, how the drive bends the
// wave. Played at C4, from the same tables as the C. The engine reads neither m.cutoff nor m.shape: no ENV ghosts.
import { P, FS, clamp, sine, frac, noise, sampleWave, waveLines, noteHz, NOTE16_C4, freqX } from "./gr-core.js?v=3eece782";

const F0 = noteHz(NOTE16_C4);                                    // C4, 261.6 Hz
const CTL = 32, BPS = FS / CTL;                                  // samples a block; blocks a second
const mod = (v, n) => (((v | 0) % n) + n) % n;                   // (uint32_t)p % n
const pct = (v) => Math.round((clamp(v, 0, 127) * 100) / 127);
const sgn = (v) => (v > 0 ? "+" + v : String(v));

// ---- the engine's tables ---------------------------------------------------------------------------------------------
const FT = ["16", "5.3", "8", "4", "2.7", "2", "1.6", "1.3", "1"];             // the footages, 16' .. 1'
const RATIO = [0.5, 1.5, 1, 2, 3, 4, 5, 6, 8];
const OCTAVE = [1, 0, 1, 1, 0, 1, 0, 0, 1];                                    // the white bars (8' octaves); 0: brown / black
const LV = [0, 2920, 4125, 5827, 8231, 11627, 16423, 23198, 32767];           // DRW_LV: 3 dB a step, Q15
const N_REG = ["FLUTE", "MELLOW", "HOLLOW", "SMOOTH", "888", "BLUES", "GOSPEL", "ROCK", "TOPS", "CLARNT", "REED", "STRING",
  "CHAPEL", "BRIGHT", "BASS", "FULL", "FLUTE", "8 4 2", "STRING", "REED", "FULL", "BASS", "MIX", "SOFT"];
const REG = ["008000000", "008400000", "800800000", "838000000", "888000000", "888800000", "888600006", "888000888",
  "800000888", "008080800", "008765432", "006876540", "004432000", "008888000", "858000000", "888888888",
  "008000000", "008808000", "008606060", "008080800", "808888888", "808000000", "008000888", "006400000"];
const N_PERC = ["OFF", "2ND", "3RD", "2 SOFT", "3 SOFT", "2 SLOW", "3 SLOW"], N_ROTR = ["OFF", "SLOW", "FAST"];
const COMBO_H = [0.9156, 0.1099, 0.3022, 0.0549, 0.1831, 0.0275, 0.1282];      // WT_COMBO's harmonics (its DFT)
const comboWave = (ph) => COMBO_H.reduce((a, h, i) => a + h * Math.sin(2 * Math.PI * (i + 1) * ph), 0);
const FOLD = 6000, CMB_LIM = 3000, XOVER = 800;                               // Hz: fold back, combo -> sine, rotor split

// drw_level: the registration's digit plus SUB (16' 5 1/3'), BODY (8' 4'), TOP (2 2/3' .. 1'), 0..8
const baseLv = (e) => REG[mod(e[0], 24)].split("").map(Number);
const levels = (e) => baseLv(e).map((d, k) => clamp(d + (k < 2 ? e[1] : k < 4 ? e[2] : e[3]), 0, 8));
// drawbar_block: each partial's gain (normalised), its frequency at C4 (folded above ~6 kHz), the percussion
function voiceOf(e) {
  const perc = mod(e[4], 7), lv = levels(e);
  if (perc) lv[8] = 0;                                                          // PERC on: the 1' bar is off
  const lin = lv.map((l) => LV[l] / 32768), s = lin.reduce((a, b) => a + b, 0);
  let norm = 2.4 / (s + 1.5);
  const normal = perc === 1 || perc === 2 || perc === 5 || perc === 6;
  if (normal) norm *= 23170 / 32768;                                            // normal percussion: the bars -3 dB
  const fr = RATIO.map((r) => { let x = F0; while (x * r > FOLD) x /= 2; return x * r; });
  return {
    lv, g: lin.map((l) => l * norm), fr, perc, normal, combo: mod(e[0], 24) >= 16,
    pk: perc ? 3 + ((perc - 1) & 1) : -1,                                       // 2ND: the 4' partial, 3RD: the 2 2/3'
    plev: perc === 3 || perc === 4 ? 12000 / 32768 : 24000 / 32768,
    tau: perc >= 5 ? 0.6 : 0.15,                                                // pdec 65457 / 65219 a block
  };
}

// ---- BARS: the nine drawbars, pulled down out of their slots as on the console; the handle shows the number ----------
function barsPic(e) {
  const V = voiceOf(e), base = baseLv(e), w = 1 / 9, top = 0.98, bot = 0.16, hh = 0.2;
  const bars = [], boxes = [], labels = [], end = (l) => top - hh - (l / 8) * (top - hh - bot);
  V.lv.forEach((l, k) => {
    const cx = (k + 0.5) * w, rw = w * 0.07, bw = w * 0.3, y = end(l);
    bars.push({ x0: cx - rw, x1: cx + rw, y0: bot, y1: top, ghost: true });    // the slot
    if (l) bars.push({ x0: cx - rw, x1: cx + rw, y0: y + hh, y1: top });       // the rod pulled out
    const reg = clamp(base[k], 0, 8);
    if (reg !== l && !(V.perc && k === 8)) boxes.push({ x0: cx - bw, x1: cx + bw, y0: end(reg), y1: end(reg) + hh, ghost: true });
    boxes.push({ x0: cx - bw, x1: cx + bw, y0: y, y1: y + hh, fill: !!OCTAVE[k], text: String(l) });
    labels.push({ text: FT[k], x: cx, y: 0.02, align: "center", color: k === 2 ? "text" : undefined });
  });
  const off = [e[1] && "SUB " + sgn(e[1]), e[2] && "BODY " + sgn(e[2]), e[3] && "TOP " + sgn(e[3])].filter(Boolean);
  const label = `${N_REG[mod(e[0], 24)]} ${V.lv.join("")}${off.length ? " · " + off.join(" ") : ""}${V.perc ? " · 1' OFF" : ""}`;
  return { lines: [], bars, boxes, labels, label, grid: { cols: 9, rows: 0 } };
}

// ---- HARMONICS: what the bars make at C4, on a frequency axis: each partial (and COMBO's square harmonics), in dB;
// the dot: the percussion's strike on its partial --------------------------------------------------------------------
const DB0 = -42, dbY = (a) => clamp((20 * Math.log10(Math.max(a, 1e-6)) - DB0) / -DB0, 0, 1) * 0.8 + 0.12;
function specPic(e) {
  const V = voiceOf(e), amp = new Map();
  V.fr.forEach((f, k) => {
    if (!V.g[k]) return;
    const hs = V.combo && f < CMB_LIM ? COMBO_H : [1];
    hs.forEach((h, i) => { const fh = f * (i + 1), key = Math.round(fh); amp.set(key, (amp.get(key) || 0) + V.g[k] * h); });
  });
  const bars = [], dots = [];
  for (const [f, a] of amp) {
    const x = freqX(f), y = dbY(a);
    if (y > 0.03) bars.push({ x0: x - 0.004, x1: x + 0.004, y0: 0.12, y1: y });
  }
  if (V.pk >= 0) {
    const f = V.fr[V.pk], a = (amp.get(Math.round(f)) || 0) + V.plev;
    dots.push([freqX(f), dbY(a)]);
  }
  const n = bars.length;
  return { lines: [], bars, dots, marks: [freqX(F0)], label: `${V.combo ? "COMBO" : "SINES"} · ${n} HARMONICS`, grid: { cols: 3, rows: 3, logX: true } };
}

// ---- STRIKE: a key's first 1.5 s (time on a square-root scale, so the click shows): the bars' steady level (a line),
// the percussion partial decaying (filled: a single trigger, only on a key struck with no other held), the click's
// burst at the key contact (high-passed noise, tau ~2.5 ms) ----------------------------------------------------------
function strikePic(e) {
  const V = voiceOf(e), clk = (clamp(e[5], 0, 127) * 180) / 32768, T = 1.5, N = 200, sc = 0.84;
  const body = Math.sqrt(V.g.reduce((a, g) => a + g * g, 0)), bars = [], perc = [], click = [];
  for (let i = 0; i <= N; i++) {
    const u = i / N, t = u * u * T, blk = Math.floor(t * BPS);
    bars.push([u, 0.04 + body * sc * 0.8]);
    perc.push([u, 0.04 + (V.pk >= 0 ? V.plev * Math.exp(-t / V.tau) : 0) * sc]);
    click.push([u, 0.04 + clk * Math.pow(0.75, blk) * sc]);
  }
  const lines = [{ pts: click }, { pts: bars }];
  if (V.pk >= 0) lines.push({ pts: perc, fill: "bottom" });
  const labels = [{ text: V.normal ? "BARS -3DB" : "BARS", x: 0.99, y: 0.06 + body * sc * 0.8, align: "right", valign: "bottom" }];
  const marks = V.pk >= 0 ? [Math.sqrt(V.tau / T)] : [];
  const pl = V.perc ? `${N_PERC[V.perc]} ${FT[V.pk]}' ${V.tau * 1000} MS` : "PERC OFF";
  return { lines, labels, marks, label: `${pl} · CLICK ${pct(e[5])}%`, grid: { cols: 6, rows: 4 } };
}

// ---- ROTOR: the two rotors' swing over 3 s (each one's amplitude on its partials: the horn above ~800 Hz, the drum
// below), ramping from the other speed, as drawbar_block eases them (horn ~0.37 s, drum ~1.5 s) ----------------------
const ROT_HZ = [[0, 0.8, 6.7], [0, 0.7, 5.8]];                                   // high (horn), low (drum): OFF SLOW FAST
function rotorPic(e) {
  const rot = mod(e[7], 3), from = rot === 1 ? 2 : 1, T = 3, nb = Math.round(T * BPS), N = 360;
  const sp = [ROT_HZ[0][from], ROT_HZ[1][from]], ph = [0, 0.25], dep = [0.4, 0.21];
  let wet = 1;
  const out = [[], []];
  for (let b = 0, j = 0; b <= nb; b++) {
    for (let k = 0; k < 2; k++) { sp[k] += (ROT_HZ[k][rot] - sp[k]) / (k ? 2048 : 512); ph[k] += sp[k] / BPS; }
    wet += ((rot ? 1 : 0) - wet) / 32;
    if (b >= (j * nb) / N) {
      for (let k = 0; k < 2; k++) {
        const am = 1 - wet * dep[k] * (1 - Math.cos(2 * Math.PI * ph[k])) / 2;
        const b0 = k ? 0.06 : 0.54;
        out[k].push([0.14 + (0.86 * j) / N, b0 + (am - 0.55) / 0.45 * 0.38]);
      }
      j++;
    }
  }
  const labels = [{ text: "HORN", x: 0.01, y: 0.8, valign: "middle" }, { text: "DRUM", x: 0.01, y: 0.3, valign: "middle" }];
  const what = rot ? `${N_ROTR[from]}>${N_ROTR[rot]} · ${ROT_HZ[0][rot]} / ${ROT_HZ[1][rot]} HZ` : "OFF · STOPPED";
  return { lines: [{ pts: out[0] }, { pts: out[1] }], labels, label: what, grid: { cols: 6, rows: 2 } };
}

// ---- DRIVE: two cycles of the bars' sum at C4 (sines, or COMBO's soft squares below ~3 kHz) through the per-voice
// overdrive, y = 6 / (2 + g) tanh(g x / 2); the ghost: the clean wave ------------------------------------------------
function drivePic(e) {
  const V = voiceOf(e), drv = clamp(e[6], 0, 127), g = 1 + (drv * 6) / 256, comp = 6 / (2 + g);
  const ph0 = RATIO.map((_, k) => frac(k * 0.6180339887));                      // the wheels' free-running phases
  const clean = sampleWave((ph) => V.g.reduce((a, gk, k) => {
    if (!gk) return a;
    const p = ph * (V.fr[k] / F0) + ph0[k];
    return a + gk * (V.combo && V.fr[k] < CMB_LIM ? comboWave(p) : sine(p));
  }, 0), 2, 480);
  const dirty = drv ? clean.map((x) => Math.tanh(clamp((x * g) / 2, -2, 2)) * comp) : clean;
  const lines = waveLines(dirty, { ghosts: drv ? [clean] : [] });
  return { lines, label: drv ? `DRV ${pct(drv)}% · X${Math.round(g * 10) / 10}` : "DRV OFF · CLEAN", grid: { cols: 8, rows: 4 } };
}

// the presets (DRAWBAR_PRESETS), with their organ gate (A D S R) and, for the combo, its vibrato (LFO > PITCH)
const gate = (a, d, s, r) => ({ [P.ATK]: a, [P.DEC]: d, [P.SUS]: s, [P.REL]: r });
export default {
  pages: ["BARS", "TONE"],
  defaults: [4, 0, 0, 0, 0, 40, 0, 1],
  examples: [
    { name: "SOUL ORGAN", e: [3, 0, 0, 0, 0, 25, 10, 1], p: gate(0, 64, 127, 40) },
    { name: "GOSPEL", e: [6, 0, 0, 0, 1, 60, 40, 2], p: gate(0, 64, 127, 45) },
    { name: "JAZZ ORGAN", e: [4, 0, 0, 0, 2, 50, 8, 1], p: gate(0, 64, 127, 40) },
    { name: "DIRTY B3", e: [5, 0, 0, 0, 0, 60, 90, 2], p: gate(0, 64, 127, 40) },
    { name: "HOUSE ORGN", e: [13, 2, 0, 1, 1, 80, 22, 0], p: gate(0, 60, 96, 22) },
    { name: "PSYCH ORG", e: [22, 0, 0, 0, 0, 30, 30, 2], p: { ...gate(0, 64, 127, 40), [P.LD_PIT]: 3, [P.LRATE]: 94 } },
  ],
  graphs: [
    { id: "bars", title: "DRAWBARS", page: 1, wide: true, h: 150, why: "the nine drawbars as they really stand: the registration (faint handle) moved by SUB, BODY and TOP" },
    { id: "spec", title: "HARMONICS", page: 1, h: 150, why: "which harmonics of the note the bars make and how loud, COMBO's square tones included; the dot is the percussion's strike" },
    { id: "strike", title: "KEY STRIKE", page: 2, h: 150, why: "what a key does in its first moments: the percussion's decay against the bars' level, and the click's burst" },
    { id: "rotor", title: "ROTARY", page: 2, why: "how the horn and the drum swing the sound and how slowly they ramp to the chosen speed" },
    { id: "drive", title: "DRIVE", page: 2, why: "how the overdrive rounds and thickens the organ's wave (faint: clean)" },
  ],
  draw: { bars: barsPic, spec: specPic, strike: strikePic, rotor: rotorPic, drive: drivePic },
  ghost: false,
};
