// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// BLADE's pictures (eng_blade.c): two layers a voice, I and II, each saw-to-square (blade_osc) through its own 2-pole
// low-pass (tsvf); BAL I against II, II detuned (DTUN) and swelling in (SLOW) with its filter opening as it comes; the
// velocity opens both filters (TCH). What a player needs to see: the two layers and their balance, the beating the
// detune makes, how the touch moves the cutoff, the filter, and how layer II comes in over time. At C4, as the editor plays.
import { P, FS, clamp, saw, svf, svfG, svfK, cutoffHz, responsePicture, responseLines, fmtHz, NOTE16_C4, noteHz } from "./gr-core.js?v=cda1c6b5";

const F0 = noteHz(NOTE16_C4);                                       // C4: (pitch16 - 60 x 16) keytracking is 0 there
const PH2 = 0x6a09e667 / 4294967296;                                // blade_note_on: layer II's start phase
const pct = (v) => Math.round((v * 100) / 127) + "%";
const v127 = (e) => e.map((v) => clamp(v | 0, 0, 127));
const fmtS = (ms) => (ms < 1000 ? Math.round(ms) + " MS" : (ms / 1000).toFixed(1) + " S");
// the values as blade_render reads them
function voice(e0, m = {}) {
  const e = v127(e0), kOf = (v, k) => (v >= 1000 ? WAVES[v - 1000] || WAVES[0] : (k * 258) / 32768), vel = m.vel == null ? 100 : m.vel;
  const b = (e[0] * 258) / 32768;                                   // g2 = BAL x 258, g1 = 32767 - g2
  const ms = 5 + Math.trunc((e[4] * e[4] * 19) / 100);              // SLOW: sw += 23774 / ms a 32-sample block ~ ms
  const at = (v) => (e[6] << 8) + (m.cutoff || 0) + (v - 64) * e[5]; // CUT + ENV/LFO + (vel - 64) x TCH, 0..127 << 8
  return { e, g1: 1 - b, g2: b, k1: kOf(e0[1], e[1]), k2: kOf(e0[2], e[2]), n1: wavName(e0[1]), n2: wavName(e0[2]), r: 1 + (e[3] * 6) / 32768,
    ms: e[4] ? ms : 0, at, cut: at(vel), vel, res: e[7] };
}
// (LIVEnPERF 2.6, J-C80) seven waves instead: [saw, pulse, sine] together, 1000 + which (graphs.js as25)
const WAVES = [[1, 0, 0], [0, 1, 0], [1, 1, 0], [0, 0, 1], [1, 0, 1], [0, 1, 1], [1, 1, 1]], WNAME = ["SAW", "PLS", "S+P", "SIN", "S+SI", "P+SI", "ALL"];
const bladeOsc = (ph, k) => (Array.isArray(k) ? (k[0] * bladeOsc(ph, 0) + k[1] * bladeOsc(ph, 1) - (k[2] * Math.sin(2 * Math.PI * ph)) / 2) / Math.max(1, (k[0] + k[1] + k[2]) * 0.7) : (saw(ph) - k * saw(ph + 0.5)) / 2);     // blade_osc: the saw less k x a saw half a turn on
const wavName = (k) => (k >= 1000 ? WNAME[k - 1000] || "" : k <= 0 ? "SAW" : k >= 127 ? "SQR" : pct(k));
// |H| of tsvf_lp at f (the bilinear prototype, exact)
const lpMag = (f, q8, res) => { const w = Math.tan((Math.PI * Math.min(f, FS * 0.4999)) / FS) / svfG(clamp(q8, 0, 127 << 8)), k = svfK(res); return 1 / Math.hypot(1 - w * w, k * w); };
// harmonic n of blade_osc: -(1/pi) (1 - k (-1)^n) / n (odd ones grow, even ones go as the saw turns square)
const harm = (n, k) => (Array.isArray(k) ? (k[0] * harm(n, 0) + k[1] * harm(n, 1) + (n === 1 ? k[2] / 2 : 0)) / Math.max(1, (k[0] + k[1] + k[2]) * 0.7) : (1 - k * (n & 1 ? -1 : 1)) / (Math.PI * n));
const NH = 24;

// ---- LAYERS (page 1): each layer's wave in its own lane at its level; the ghost the same wave at full level ---------
function layers(e0) {
  const v = voice(e0), X0 = 0.16, N = 160, lines = [];
  const lane = (k, g, yc) => {
    const at = (gg) => Array.from({ length: N + 1 }, (_, i) => [X0 + ((1 - X0) * i) / N, yc + bladeOsc((i / N) * 2, k) * 0.42 * gg]);
    lines.push({ pts: at(1), ghost: true }, { pts: at(g) });
  };
  lane(v.k1, v.g1, 0.76);
  lane(v.k2, v.g2, 0.24);
  const lab = (t, y, c) => ({ text: t, x: 0.01, y, align: "left", valign: "middle", color: c });
  return { lines, grid: { cols: 0, rows: 2 }, label: `BAL ${pct(v.e[0])}`,
    labels: [lab("I", 0.88, "text"), lab(v.n1, 0.64), lab("II", 0.36, "text"), lab(v.n2, 0.12)] };
}

// ---- BEAT (page 1): the sum's level over a second, layer II swelled in: DTUN beats it, BAL sets how deep -----------
// each harmonic of I plus the same of II turning against it at n x (r - 1) x F0, through layer I's filter; RMS
function levelAt(v, t, g1 = v.g1, g2 = v.g2) {
  let pw = 0;
  for (let n = 1; n <= NH; n++) {
    const h = lpMag(n * F0, v.cut, v.res), a = g1 * harm(n, v.k1) * h, b = g2 * harm(n, v.k2) * h;
    const th = 2 * Math.PI * n * (PH2 + (v.r - 1) * F0 * t);
    pw += (a * a + b * b + 2 * a * b * Math.cos(th)) / 2;
  }
  return Math.sqrt(pw);
}
const REF = Math.sqrt(Math.PI * Math.PI / 6) / Math.PI / Math.SQRT2;     // a lone saw's level (blade_osc k 0, gain 1)
function beat(e0, m) {
  const v = voice(e0, m), N = 300, y = (l) => clamp(0.06 + (0.86 * l) / (1.75 * REF), 0, 1);
  const pts = Array.from({ length: N + 1 }, (_, i) => [i / N, y(levelAt(v, i / N))]);
  const solo = Array.from({ length: N + 1 }, (_, i) => [i / N, y(levelAt(v, 0, v.g1, 0))]);
  const ct = Math.round(1200 * Math.log2(v.r)), hz = (v.r - 1) * F0;
  return { lines: [{ pts: solo, ghost: true }, { pts, fill: "bottom" }], grid: { cols: 4, rows: 2 },
    label: ct ? `+${ct} CT · ${hz.toFixed(1)} HZ` : "NO DETUNE", labels: [{ text: "1 S", x: 0.99, y: 0.02, align: "right" }] };
}

// ---- FILTER (page 2): layer I's low-pass at the played velocity; the ghost layer II's as the note starts ----------
function filter(e0, m) {
  const v = voice(e0, m), fc = cutoffHz(clamp(v.cut, 0, 127 << 8)), cur = svf("LP", v.cut, v.res);
  const ghosts = v.ms ? [svf("LP", v.cut - (32 << 8), v.res)] : [];
  const pic = responsePicture(cur, { fc, label: `LP ${fmtHz(fc)}${v.res ? " · RES " + pct(v.res) : ""}` });
  pic.lines = responseLines(cur, { ghosts });
  if (v.ms) pic.labels = [{ text: "II", x: Math.max(0.02, (Math.log(cutoffHz(clamp(v.cut - (32 << 8), 0, 127 << 8)) / 20) / Math.log(1000)) - 0.03), y: 0.62, align: "right", valign: "bottom" }];
  return pic;
}

// ---- TOUCH (page 2): the cutoff by velocity, soft to hard, in octaves about the cutoff at velocity 64 (a row an
// octave, 14 steps of the cutoff scale); the ghost: no TCH. Clamped where the scale ends (30 Hz, 16 kHz)
const OCT = (127 << 8) / Math.log2(16000 / 30);
function touch(e0, m) {
  const v = voice(e0, m), N = 64, mid = v.at(64), C = (q8) => clamp(q8, 0, 127 << 8);
  const Y = (q8) => clamp(0.5 + ((C(q8) - mid) / OCT) * 0.18, 0.02, 0.98);
  const pts = Array.from({ length: N + 1 }, (_, i) => { const vel = 1 + (126 * i) / N; return [i / N, Y(v.at(vel))]; });
  const flat = [[0, Y(C(mid))], [1, Y(C(mid))]];
  const lo = cutoffHz(C(v.at(1))), hi = cutoffHz(C(v.at(127))), oc = Math.log2(hi / lo);
  return { lines: [{ pts: flat, ghost: true }, { pts }], dots: [[(v.vel - 1) / 126, Y(v.cut)]], grid: { cols: 4, rows: 5 },
    label: v.e[5] ? `${fmtHz(lo)} - ${fmtHz(hi)}` : `NO TOUCH · ${fmtHz(lo)}`,
    labels: [{ text: "SOFT", x: 0.01, y: 0.02, align: "left" }, { text: "HARD", x: 0.99, y: 0.02, align: "right" },
      ...(v.e[5] ? [{ text: oc.toFixed(1) + " OCT", x: 0.01, y: 0.9, align: "left", valign: "top" }] : [])] };
}

// ---- SWELL (page 2): the two layers' levels over 3.5 s from the key: I at once, II ramping in over SLOW ------------
const SPAN = 3500;
function swell(e0, m) {
  const v = voice(e0, m), N = 140, Y = (g) => 0.06 + 0.84 * g;
  const sw = (t) => (v.ms ? clamp(t / v.ms, 0, 1) : 1);
  const two = Array.from({ length: N + 1 }, (_, i) => [i / N, Y(v.g2 * sw((i / N) * SPAN))]);
  const one = [[0, Y(v.g1)], [1, Y(v.g1)]];
  const xe = Math.min(1, v.ms / SPAN);
  return { lines: [{ pts: one, ghost: true }, { pts: two, fill: "bottom" }], marks: v.ms ? [xe] : [], grid: { cols: 7, rows: 2 },
    label: v.ms ? `II IN ${fmtS(v.ms)}` : "II AT ONCE",
    labels: [{ text: "I", x: 0.01, y: Y(v.g1), align: "left", valign: "bottom", color: "text" },
      { text: "II", x: 0.99, y: Y(v.g2), align: "right", valign: v.g2 > 0.8 ? "top" : "bottom", color: "line" }] };
}

// presets of eng_blade.c (BLADE_PRESETS): {BAL WAV1 WAV2 DTUN SLOW TCH CUT RES}, {A D S R}, the ENV to the filter
const ex = (name, e, [a, d, s, r], fenv) => ({ name, e, p: { [P.ATK]: a, [P.DEC]: d, [P.SUS]: s, [P.REL]: r, [P.ED_FLT]: fenv } });
export default {
  pages: ["LAYERS", "TOUCH"],
  defaults: [64, 0, 0, 30, 0, 40, 90, 0],
  examples: [
    ex("FILM BRASS", [64, 0, 20, 40, 40, 60, 56, 20], [8, 90, 110, 50], 40),
    ex("BLADE PAD", [70, 10, 60, 50, 90, 30, 60, 10], [50, 100, 120, 100], 10),
    ex("SWELL BRSS", [80, 0, 0, 30, 70, 70, 50, 30], [20, 100, 120, 60], 30),
    ex("DARK STRNG", [60, 0, 0, 60, 60, 20, 48, 0], [40, 100, 120, 90], 0),
    ex("HOLLOW PAD", [64, 127, 100, 40, 80, 20, 64, 10], [40, 100, 120, 90], 0),
    ex("SOLO BRASS", [50, 0, 30, 20, 30, 90, 54, 30], [6, 90, 110, 40], 50),
  ],
  graphs: [
    { id: "layers", title: "LAYERS", page: 1, h: 132, why: "each layer's wave, saw to square, at the level BAL gives it" },
    { id: "beat", title: "DETUNE", page: 1, h: 88, why: "how fast and how deep layer II's detune makes the sound beat" },
    { id: "filter", title: "FILTER", page: 2, h: 132, why: "the low-pass of both layers at the played touch, layer II's as it starts" },
    { id: "touch", title: "TOUCH", page: 2, h: 132, why: "how far the velocity opens the filters, soft to hard" },
    { id: "swell", title: "SWELL", page: 2, h: 88, why: "when layer II comes in after the key, against layer I" },
  ],
  draw: { layers, beat, filter, touch, swell },
};
