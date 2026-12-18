// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// VOICE's own pictures (eng_formant.c): a Klatt-style formant voice, a glottal pulse into four resonators in cascade.
// What a singer's vowel is made of, so four pictures, played at C4 as the firmware sets them:
//   VOWEL   (EDIT 1) the vowel chart, F2 across (front left, back right) and F1 down (closed top, open bottom), as
//           phoneticians draw it: A E I O U where the engine's table puts them, the dot where the note starts, the TALK
//           glide to VOWL2 with time ticks (the ease-out of the C), SHIFT moving the dot off the table, RAND's reach
//   FORMNT  (EDIT 1) the four resonators' response (F1..F4 marked): what the vowel does to any sound; ghost: VOWL2
//   PULSE   (EDIT 2) the glottal source as it enters the resonators: BUZZ's open quotient and tilt, BRTH's noise
//   SPECTRUM(EDIT 2) the sung note's harmonics under its envelope: the source times the resonators times the presence;
//           Q narrows the humps, BUZZ lifts the top, BRTH a noise floor (ghost)
// Modelled: the vowel table and its interpolation, SHIFT / Q / F1-above-F0, the resonators (exact z-domain), the pulse
// shape, tilt and presence. Simplified: the band-limiting of the closure, the soft knee, key tracking (C4 only).
import { P, FS, clamp, frac, noise, timeMs, NOTE16_C4, noteHz } from "./gr-core.js?v=a54225fa";

const F0 = noteHz(NOTE16_C4);
const VOWEL_F = [[768, 1333, 2522], [580, 1799, 2605], [342, 2322, 3000], [497, 910, 2459], [378, 997, 2343]];
const VOWEL_B = [[90, 100, 160], [70, 100, 170], [50, 120, 200], [70, 80, 150], [60, 80, 150]];
const VOWELS = ["A", "E", "I", "O", "U"];
const dbOf = (x) => 20 * Math.log10(Math.max(x, 1e-9));
const pct = (v) => Math.round((clamp(v, 0, 127) * 100) / 127);
const secs = (ms) => (ms < 1000 ? Math.round(ms) + " MS" : Math.round(ms / 100) / 10 + " S");

// vowel_at: pos 0..127 << 8 over A E I O U, linear in Hz between neighbours
function vowelAt(pos) {
  let x = (clamp(pos, 0, 127 << 8) * 33027) / 2 ** 20, i = Math.floor(x / 256), fr = (x - i * 256) / 256;
  if (i >= 4) { i = 3; fr = 1; }
  return { f: [0, 1, 2].map((j) => VOWEL_F[i][j] + (VOWEL_F[i + 1][j] - VOWEL_F[i][j]) * fr),
    b: [0, 1, 2].map((j) => VOWEL_B[i][j] + (VOWEL_B[i + 1][j] - VOWEL_B[i][j]) * fr) };
}
const vowelName = (pos) => { const x = (clamp(pos, 0, 127 << 8) / 256) * 4 / 127, i = Math.round(x); return Math.abs(x - i) < 0.2 ? VOWELS[i] : VOWELS[Math.floor(x)] + "-" + VOWELS[Math.min(4, Math.floor(x) + 1)]; };
// formant_render: SHIFT's ratio on all four, Q's bandwidth factor, F1 kept just above F0 (sung high), F4 3300 Hz
function formants(pos, e) {
  const v = vowelAt(pos), ratio = Math.pow(2, clamp(e[3], -12, 12) / 12), bws = Math.pow(2, ((64 - clamp(e[6], 0, 127)) * 4) / 192);
  const f = [], b = [], lim = F0 * (1 + 1 / 16);
  for (let j = 0; j < 3; j++) {
    let fj = v.f[j] * ratio, bj = v.b[j] * ratio * bws;
    if (j === 0 && fj < lim) { bj = (bj * lim) / fj; fj = lim; }
    f.push(clamp(fj, 60, 7000)); b.push(clamp(bj, 20, 1500));
  }
  f.push(clamp(3300 * ratio, 60, 7000)); b.push(clamp(250 * ratio * bws, 20, 1500));
  return { f, b };
}
// the vowel positions of a held note: VOWL (start), VOWL2 (after TALK); RAND pulls both towards the note's random vowel
const posOf = (e, m, which, rv = null) => {
  let v = clamp(e[which], 0, 127) << 8;
  if (rv != null) v += ((rv - v) * clamp(e[7], 0, 127) * 258) / 32768;
  return v + (m.cutoff | 0);
};

// ---- the resonators: y = A x + B y1 + C y2, as fres_coef -------------------------------------------------------------
const klatt = (f, bw) => { const r = Math.exp((-Math.PI * bw) / FS), B = 2 * r * Math.cos((2 * Math.PI * f) / FS), C = -r * r; return { A: 1 - B - C, B, C }; };
const resMag = (rs, hz) => {
  const w = (2 * Math.PI * Math.min(hz, FS / 2)) / FS;
  return rs.reduce((a, { A, B, C }) => a * (A / Math.hypot(1 - B * Math.cos(w) - C * Math.cos(2 * w), B * Math.sin(w) + C * Math.sin(2 * w))), 1);
};
// the frequency axis of the two spectra: log, 150 Hz .. 7 kHz (the voice's span; F1 needs the room a log axis gives)
const LO = 150, HI = 7000, AX = (hz) => Math.log(clamp(hz, LO, HI) / LO) / Math.log(HI / LO), N = 160;
const AXF = Array.from({ length: N + 1 }, (_, i) => LO * Math.pow(HI / LO, i / N));
const AXIS_LABELS = [[300, "300"], [1000, "1K"], [3000, "3K"]].map(([f, t]) => ({ text: t, x: AX(f), y: 0.02, align: "center" }));

// ---- the source: one cycle of the glottal pulse, BUZZ (+ SHP modulation, + velocity) -> open quotient, tilt --------
function source(e, m) {
  const buzz = clamp((clamp(e[4], 0, 127) << 8) + ((m.shape ?? 64 << 8) - (64 << 8)) + ((m.vel ?? 100) - 96) * 40, 0, 127 << 8);
  const oq = (58982 - (buzz * 284) / 256) / 65536, tp = (oq * 166) / 256;
  const br = clamp(e[5], 0, 127);
  return { buzz, oq, tp, tilt: (2500 + (buzz * 109) / 256) / 16384, gv: (32767 - br * br * 2) / 32768, gn: (br * 258) / 32768,
    kk: (4 + (buzz >> 10)) / 4,
    e: (ph) => (ph < tp ? Math.sin((Math.PI * ph) / tp) * (17644 / 32768) : ph < oq ? -Math.sin(((Math.PI / 2) * (ph - tp)) / (oq - tp)) : 0) };
}
// the source's harmonics (a DFT of one cycle), H = 1 .. up to HI
const SRC_N = 512;
function harmonics(s) {
  const x = Array.from({ length: SRC_N }, (_, i) => s.e(i / SRC_N)), out = [];
  for (let h = 1; h * F0 < HI; h++) {
    let re = 0, im = 0;
    for (let i = 0; i < SRC_N; i++) { const a = (2 * Math.PI * h * i) / SRC_N; re += x[i] * Math.cos(a); im -= x[i] * Math.sin(a); }
    out.push((2 * Math.hypot(re, im)) / SRC_N);
  }
  return out;
}
// tilt (one-pole lp += (e - lp) c) and presence (y + k (y - y[-1])) at hz
const tiltMag = (c, hz) => { const w = (2 * Math.PI * hz) / FS, a = 1 - c; return c / Math.hypot(1 - a * Math.cos(w), a * Math.sin(w)); };
const presMag = (k, hz) => { const w = (2 * Math.PI * hz) / FS; return Math.hypot(1 + k - k * Math.cos(w), k * Math.sin(w)); };

// ---- VOWEL: the F1 / F2 chart -----------------------------------------------------------------------------------------
const F1_LO = 290, F1_HI = 880, F2_LO = 820, F2_HI = 2700;   // the table's span, a margin round it
const cx = (f2) => 0.06 + 0.86 * (1 - Math.log(clamp(f2, F2_LO, F2_HI) / F2_LO) / Math.log(F2_HI / F2_LO));   // front left
const cy = (f1) => 0.9 - 0.8 * (Math.log(clamp(f1, F1_LO, F1_HI) / F1_LO) / Math.log(F1_HI / F1_LO));        // open low
const at = (pos, e) => { const { f } = formants(pos, e); return [cx(f[1]), cy(f[0])]; };
const NOM = [0, 0, 0, 0, 0, 0, 64, 0];                                     // the table itself: no SHIFT, Q at rest
const segment = (a, b, e, n = 24) => Array.from({ length: n + 1 }, (_, i) => at(a + ((b - a) * i) / n, e));

function vowelChart(e, m) {
  const talk = clamp(e[2], 0, 127), p0 = posOf(e, m, 0), p1 = posOf(e, m, 1), r = clamp(e[7], 0, 127);
  const lines = [{ pts: segment(0, 127 << 8, NOM, 64), ghost: true }];                     // the table's path A..U
  if (r) {                                                                                  // RAND: where the note may land
    const lo = posOf(e, m, 0, 0), hi = posOf(e, m, 0, 127 << 8);
    lines.push({ pts: segment(lo, hi, e, 32), ghost: true });
  }
  // TALK: VOWL -> VOWL2, k = u (2 - u) over the time (formant_render's ease-out); no TALK: the note stays on VOWL
  const steps = 24, pts = [], ticks = [];
  for (let i = 0; i <= steps; i++) {
    const u = i / steps, k = talk ? u * (2 - u) : 0, q = at(p0 + (p1 - p0) * k, e);
    pts.push(q);
    if (talk && i % 3 === 0 && i && i < steps) ticks.push(q);
  }
  lines.push({ pts });
  const bars = ticks.map(([x, y]) => ({ x0: x - 0.006, x1: x + 0.006, y0: y - 0.025, y1: y + 0.025 }));
  const labels = VOWELS.map((v, i) => { const [x, y] = at((i * 127 * 256) / 4, NOM); return { text: v, x, y: y > 0.7 ? y - 0.13 : y + 0.13, align: "center", valign: "middle", color: "text" }; });
  labels.push({ text: "F2", x: 0.99, y: 0.97, align: "right", valign: "top" }, { text: "F1", x: 0.01, y: 0.03, align: "left", valign: "bottom" });
  const dots = [pts[0]];
  if (talk) dots.push(pts[steps]);
  const f = formants(p0, e).f, sh = clamp(e[3] | 0, -12, 12);
  const label = (talk ? `${vowelName(p0)} > ${vowelName(p1)} · ${secs(timeMs(talk))}` : `${vowelName(p0)} · ${Math.round(f[0])}/${Math.round(f[1])}`) +
    (sh ? ` · ${sh > 0 ? "+" : ""}${sh}` : "") + (r ? " · RND" : "");
  return { lines, dots, bars, labels, label, grid: { cols: 4, rows: 4 } };
}

// ---- FORMNT: the cascade's response on the voice's axis, F1..F4 marked; ghost: VOWL2 when TALK takes the note there --
function formantResp(e, m) {
  const talk = clamp(e[2], 0, 127), resp = (pos) => { const { f, b } = formants(pos, e), rs = f.map((fj, j) => klatt(fj, b[j])); return { f, d: AXF.map((hz) => dbOf(resMag(rs, hz))) }; };
  const a = resp(posOf(e, m, 0)), g = talk ? resp(posOf(e, m, 1)) : null;
  const top = Math.max(...a.d, ...(g ? g.d : [])), Y = (d) => clamp((d - top + 48) / 51, 0, 1);
  const line = (d) => d.map((v, i) => [i / N, Y(v)]);
  const lines = [...(g ? [{ pts: line(g.d), ghost: true }] : []), { pts: line(a.d), fill: "bottom" }];
  const labels = a.f.map((fj, j) => ({ text: "F" + (j + 1), x: clamp(AX(fj), 0.04, 0.96), y: clamp(Y(a.d[Math.round(AX(fj) * N)]) + 0.06, 0.1, 0.92), align: "center", valign: "bottom", color: "text" }));
  return { lines, marks: a.f.map(AX), labels: [...labels, ...AXIS_LABELS], grid: { cols: 0, rows: 3 },
    label: `${a.f.slice(0, 3).map((x) => Math.round(x)).join(" ")} HZ` };
}

// ---- PULSE: two cycles of the excitation (tilted pulse * voicing + aspiration while open) ---------------------------
function pulse(e, m) {
  const s = source(e, m), n = 320, per = FS / F0, L = Math.round(2 * per), warm = Math.round(4 * per), rn = noise(9);
  const clean = [], wet = [];
  let lp = 0;
  for (let i = -warm; i <= L; i++) {
    const ph = frac(((i + warm) * F0) / FS);
    lp += (s.e(ph) - lp) * s.tilt;
    const nz = rn() * s.gn, x = lp * s.gv + (ph < s.oq ? nz : nz / 2);
    if (i >= 0) { clean.push(lp); wet.push(x); }
  }
  let pk = 0.05;
  for (const v of [...clean, ...wet]) pk = Math.max(pk, Math.abs(v));
  const rs = (buf) => Array.from({ length: n + 1 }, (_, i) => [i / n, 0.5 + (buf[Math.min(buf.length - 1, Math.round((i / n) * (buf.length - 1)))] * 0.44) / pk]);
  const lines = [];
  if (s.gn) lines.push({ pts: rs(clean), ghost: true });
  lines.push({ pts: rs(s.gn ? wet : clean), fill: "mid" });
  const tc = (L / per), marks = [0, 1].flatMap((c) => [(c + s.oq) / tc]).filter((x) => x < 1);
  const labels = [{ text: "OPEN", x: s.oq / tc / 2, y: 0.02, align: "center" }, { text: "SHUT", x: (s.oq + 1) / tc / 2, y: 0.02, align: "center" }];
  return { lines, marks, labels, label: `OPEN ${Math.round(s.oq * 100)}% · BRTH ${pct(e[5])}%`, grid: { cols: 8, rows: 4 } };
}

// ---- SPECTRUM: the harmonics of the sung C4 under their envelope; ghost: the breath's noise floor --------------------
function spectrum(e, m) {
  const s = source(e, m), which = e[2] ? 1 : 0, { f, b } = formants(posOf(e, m, which), e), rs = f.map((fj, j) => klatt(fj, b[j]));
  const chain = (hz) => resMag(rs, hz) * presMag(s.kk, hz);
  const hs = harmonics(s).map((a, i) => { const hz = (i + 1) * F0; return dbOf(a * s.gv * tiltMag(s.tilt, hz) * chain(hz)); });
  // aspiration: white, sigma gn / sqrt(3) (louder while open), in a band one harmonic wide
  const sig = (s.gn / Math.sqrt(3)) * Math.sqrt(s.oq + (1 - s.oq) / 4), nb = sig * Math.sqrt((2 * F0) / FS);
  const nz = s.gn ? AXF.map((hz) => dbOf(nb * chain(hz))) : null;
  const top = Math.max(...hs, ...(nz || [-200])), B0 = 0.12, Y = (d) => B0 + clamp((d - top + 60) / 60, 0, 1) * (0.97 - B0);
  // the envelope through the harmonics' tops (linear in dB between them on the log axis)
  const env = AXF.map((hz, i) => {
    const h = hz / F0, k = Math.floor(h);
    const d = k < 1 ? hs[0] : k >= hs.length ? hs[hs.length - 1] : hs[k - 1] + (hs[k] - hs[k - 1]) * (h - k);
    return [i / N, Y(d)];
  });
  const lines = [...(nz ? [{ pts: nz.map((d, i) => [i / N, Y(d)]), ghost: true }] : []), { pts: env }];
  const bars = hs.map((d, i) => { const x = AX((i + 1) * F0); return { x0: x - 0.004, x1: x + 0.004, y0: B0, y1: Y(d) }; });
  const bright = hs[Math.round(3000 / F0) - 1] - Math.max(...hs);              // the 3 kHz harmonic below the loudest
  return { lines, bars, labels: AXIS_LABELS, grid: { cols: 0, rows: 3 }, label: `C4 · 3K ${Math.round(bright)} DB · Q ${e[6]}` };
}

export default {
  pages: ["VOWL", "TONE"],
  defaults: [0, 64, 0, 0, 64, 10, 64, 0],
  examples: [
    { name: "CHOIR AAH", e: [0, 0, 0, 0, 40, 22, 60, 0], p: { [P.ATK]: 85, [P.DEC]: 90, [P.SUS]: 115, [P.REL]: 95 } },
    { name: "SOUL OOH", e: [110, 0, 0, 0, 30, 30, 55, 0], p: { [P.ATK]: 70, [P.DEC]: 90, [P.SUS]: 115, [P.REL]: 90 } },
    { name: "TALKBOX", e: [32, 95, 60, 0, 100, 4, 75, 0], p: { [P.ATK]: 4, [P.DEC]: 70, [P.SUS]: 110, [P.REL]: 40, [P.GLIDE]: 60, [P.LD_PIT]: 2, [P.LRATE]: 89 } },
    { name: "WOW BASS", e: [95, 0, 68, 0, 100, 0, 80, 0], p: { [P.ATK]: 0, [P.DEC]: 70, [P.SUS]: 70, [P.REL]: 30, [P.TRANS]: -12 } },
    { name: "ROBOT", e: [40, 40, 0, 0, 127, 0, 110, 0], p: { [P.ATK]: 0, [P.DEC]: 60, [P.SUS]: 110, [P.REL]: 20, [P.GLIDE]: 20 } },
    { name: "VOX PAD", e: [20, 100, 110, 0, 50, 30, 60, 10], p: { [P.ATK]: 80, [P.DEC]: 90, [P.SUS]: 118, [P.REL]: 90 } },
  ],
  graphs: [
    { id: "vowel", title: "VOWEL", page: 1, h: 176, why: "where the vowel sits on the singer's F1/F2 chart, and the path TALK sings to VOWL2" },
    { id: "formant", title: "FORMANTS", page: 1, h: 176, why: "the four resonances the vowel puts on the sound (F1..F4), what SHIFT and Q move" },
    { id: "pulse", title: "PULSE", page: 2, why: "the vocal folds' puff: how long they stay open (BUZZ) and how much air leaks (BRTH)" },
    { id: "spectrum", title: "SPECTRUM", page: 2, why: "the note's harmonics shaped by the vowel: how bright, how sharp the formants (Q), the breath floor" },
  ],
  draw: { vowel: vowelChart, formant: formantResp, pulse, spectrum },
};
