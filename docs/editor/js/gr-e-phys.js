// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// PHYS's own pictures (eng_phys.c, phys_dsp.c, phys_symp.c): a struck / plucked / bowed body. What a musician edits
// there is not a wave or a filter but an object: where its partials sit (STRC, HARM, CHRD), how long each one rings
// (BRIT, DAMP), where it is hit (POS) and with what (ACC, BOW, EXC). So:
//   MODES   (page 1) the body's partials on a ratio axis (1 = the note), each bar as tall as it rings (T60, log time);
//           faint ticks at the harmonics 1..12 show how far STRC / HARM pull the partials off them
//   STRC    (page 1) where STRC / HARM / CHRD stand on their whole range: the partials' ratios over STRC (MODAL), the
//           bridge buzz and the stiffness (STRNG), ideal to loaded head (MEMB), the chord of sympathetic strings (SYMP)
//   HIT     (page 2) the object and the spot it is hit or plucked (POS), the mode shapes there, and what each of the
//           first modes gets from that spot (MODAL / STRNG / MEMB); SYMP: the curved bridge (BUZZ) and the sympathetic
//           strings ringing along (SYMP)
//   EXCITE  (page 2) the exciter's spectrum (the mallet's / pick's / bow's low-pass, ACC) and what it gives each mode
//           at this POS; filled when EXC mixes it into the output; MEMB's BEND as the strike's start pitch
//   ENV     (the sound) the track's ADSR (faint) times the body's own decay: what is heard while the key is held and
//           after (the presets keep SUS at 127 so the body's ring is the note, REL damps it)
// A faithful approximation of the fixed-point code (the per-block coefficients, in float), not a simulation.
import { P, FS, clamp, lerp, noteHz, NOTE16_C4, timeMs, esyncMs } from "./gr-core.js?v=20984ace";

const VEL = 100;                                                   // the velocity the pictures play
const MODELS = ["MODAL", "STRNG", "MEMB", "SYMP"];
const CHORDS = [[-1200, 1200, 2400], [700, 1200, 1900], [500, 1200, 1700], [400, 700, 1200], [300, 700, 1200], [200, 700, 1400], [400, 700, 1000]];
const CHRD = ["OCT", "5TH", "4TH", "MAJ", "MIN", "SUS", "7TH", "ROOT"];
const dB = (m) => 20 * Math.log10(Math.max(m, 1e-9));
const sec = (t) => (t < 1 ? Math.round(t * 1000) + " MS" : (t < 10 ? Math.round(t * 10) / 10 : Math.round(t)) + " S");
const r2 = (x) => (Math.round(x * 100) / 100).toString();
const lp2 = (f, fc, q) => { const x = f / fc; return 1 / Math.hypot(1 - x * x, x / q); };   // the exciters' 2-pole low-pass
const t60 = (f, q) => (6.91 * q) / (Math.PI * f);                                         // a band-pass mode's ring

// ---- the model, as phys_render / px_*_block read the values ---------------------------------------------------------
function vals(e, m) {
  const model = ((e[0] % 4) + 4) % 4, acc = clamp((e[5] * VEL * 4) / 65536, 0, 1);
  const brightness = clamp((e[2] * 516 + ((m && m.cutoff) || 0) * 2) / 65536, 0, 1), damping = (e[3] * 516) / 65536;
  const withAcc = (x) => x + (acc / 4) * (1 - x);
  return { model, acc, brightness, damping, b: withAcc(brightness), d: withAcc(damping), f0: noteHz((m && m.pitch16) || NOTE16_C4),
    strc: (e[1] * 516) / 65536, bow: model < 2 ? (e[6] * 206) / 65536 : 0, exc: (e[7] * 258) / 32768 };
}
// Resonator::CalcStiff
function stiffOf(s) {
  if (s < 0.25) return -(0.25 - s) / 4;
  if (s < 0.3) return 0;
  if (s < 0.9) return (s - 0.3) / 0.6;
  const t = (s - 0.9) * 10;
  return 1.5 - Math.cos(Math.PI * t * t) / 2;
}
// px_modal_q: the lowest mode's q per cycle and the factor from one mode to the next
const modalQ = (structure, b, d) => { const bb = b * (1 - structure * 0.3) * (1 - d * 0.3); return { q0: 500 * Math.pow(2, d * 13.283), ql: bb * (2 - bb) * 0.85 + 0.15 }; };
// MODAL's 12 modes (px_modal_block): r (ratio to the note), f, lvl (1 - 2 f), q, i
function modalModes(f0, strc, b, d) {
  const stiff = stiffOf(strc), comp = 1 + stiff + stiff * (stiff < 0 ? 0.93 : 0.98), f0c = f0 / FS / comp;
  const { q0, ql } = modalQ(strc, b, d), out = [];
  let stretch = 1, st2 = stiff, harm = f0c, q = q0;
  for (let i = 0; i < 12; i++) {
    const mf = harm * stretch;
    if (mf >= 0.499) break;
    out.push({ i, r: (mf * FS) / f0, f: mf * FS, lvl: 1 - 2 * mf, q: 1 + mf * q });
    stretch += st2; st2 *= st2 < 0 ? 0.93 : 0.98; harm += f0c; q *= ql;
  }
  return out;
}
// MEMB (px_memb_block): Bessel zeros of an ideal head blended by HARM into a loaded head's; m: the nodal diameters
const MEMB_IDEAL = [1, 1.5933, 2.1355, 2.2954, 2.6531, 2.9173, 3.1555, 3.5001, 3.5984, 3.6475];
const MEMB_LOADED = [1, 2, 3, 3.01, 4, 3.99, 5, 5.02, 4.98, 6];
const MEMB_M = [0, 1, 2, 0, 3, 1, 4, 2, 0, 5];
const membW = (pos) => { const w = [1 - pos * 0.6, Math.min(1, pos * 1.5)]; for (let i = 2; i < 6; i++) w[i] = w[i - 1] * w[1]; return w; };
function membModes(f0, harm, b, d) {
  const { q0, ql } = modalQ(0, b, d), out = [];
  let q = q0;
  for (let i = 0; i < 10; i++) {
    const r = lerp(MEMB_IDEAL[i], MEMB_LOADED[i], harm), mf = (f0 * r) / FS;
    if (mf >= 0.499) break;
    out.push({ i, r, f: mf * FS, lvl: 1 - 2 * mf, q: 1 + mf * q, mm: MEMB_M[i] });
    q *= ql;
  }
  return out;
}
// the string's non-linearity (StringVoice::SetStructure): < 0 the curved bridge, > 0 the dispersion
const nlOf = (s) => clamp(s < 0.24 ? (s - 0.24) * 4.1667 : s > 0.26 ? (s - 0.26) * 1.3514 : 0, -1, 1);
// the string (px_string_block): harmonic n rings while the loop's one-pole at f 2^((12 + 60 d^2 + 24 b) / 12) keeps
// it (DAMP from 0.95 crossfades to no loss); the dispersion stretches the partials as a stiff string's (approximated)
function stringModes(f0, strc, b, d, nmax = 32) {
  const nl = nlOf(strc), B = nl > 0 ? 0.0022 * nl * nl : 0;
  let fc = f0 * Math.pow(2, Math.min(84, 12 + 60 * d * d + 24 * b) / 12), ti = 0;
  if (d >= 0.95) { ti = clamp((d - 0.95) * 20, 0, 1); fc += (0.4999 * FS - fc) * ti; }
  fc = Math.min(fc, 0.497 * FS);
  const out = [];
  for (let n = 1; n <= nmax; n++) {
    const f = f0 * n * Math.sqrt(1 + B * n * n);
    if (f >= 0.49 * FS) break;
    const w = Math.tan((Math.PI * f) / FS) / Math.tan((Math.PI * fc) / FS), loss = Math.log(Math.hypot(1, w)) * (1 - ti * 0.97);
    const T = Math.min(30, 6.91 / (f0 * Math.max(loss, 1e-5)));
    out.push({ i: n - 1, n, r: f / f0, f, lvl: 1, q: (Math.PI * f * T) / 6.91 });
  }
  return { modes: out, nl };
}
// SYMP's three strings (phys_symp_pitches), ratios to the note; ROOT: C3 G3 C4 (the track's root taken as C)
function sympRatios(e, m) {
  const c = (e[1] >> 4) & 7, p16 = (m && m.pitch16) || NOTE16_C4;
  return [0, 1, 2].map((k) => { const d = [1, -1, 0][k]; return noteHz(c < 7 ? p16 + d + ((CHORDS[c][k] * 41) >> 8) : (48 + [0, 7, 12][k]) * 16 + d) / noteHz(p16); });
}
const sympT60 = (damping) => { const dd = 0.25 + 0.72 * damping; return 0.07 * Math.pow(2, 8 * dd * (2 - dd)); };
// the body: its modes with their ring times
function body(e, m) {
  const V = vals(e, m);
  let modes, nl = 0;
  if (V.model === 0) modes = modalModes(V.f0, V.strc, V.b, V.d);
  else if (V.model === 2) modes = membModes(V.f0, V.strc, V.b, V.d);
  else ({ modes, nl } = stringModes(V.f0, V.model === 3 ? (16384 - e[6] * 129) / 65536 : V.strc, V.b, V.d));
  for (const md of modes) md.T = Math.min(60, t60(md.f, md.q));
  return { V, modes, nl };
}
// the exciter (px_modal_exciter, px_string_block): its low-pass (cut, q) and its level
function exciter(V) {
  const bb = V.b * (2 - V.b), bowed = V.bow > 0, df = Math.pow(V.brightness, 4);
  if (V.model === 0 || V.model === 2) {
    const cut = Math.min(0.499 * FS, V.f0 * (bowed ? 4 : 2) * Math.pow(2, ((bb - 0.5) * (bowed ? 36 : 60)) / 12));
    // the strike's impulse 2^(2 c^2) / c (c in cycles) keeps the low-passed strike's energy; Dust: gain sqrt(density)
    const lvl = bowed ? (4 - 3 * df) * V.acc * V.bow * Math.pow(2, -3.32 * V.d) * Math.sqrt(0.3 * (3e-5 + df)) * 32
      : ((0.12 + 0.08 * V.acc) * (1 - V.d / 2) * Math.pow(2, 2 * Math.pow(cut / FS, 2))) / (cut / FS) * 0.08;
    return { cut, q: bowed ? 0.7 : 1.5, lvl, bowed, kind: bowed ? "BOW" : "STRIKE" };
  }
  const cut = Math.min(0.499 * FS, V.f0 * 4 * Math.pow(2, (bb - 0.5) * 6));
  const lvl = bowed ? (8 - 6 * df) * V.acc * V.bow * Math.pow(2, -3.32 * V.d) * Math.sqrt(0.3 * (3e-5 + df)) * 0.8 : 0.2;
  return { cut, q: bowed ? 1 : 0.5, lvl, bowed, kind: bowed ? "BOW" : "PLUCK" };
}
// what the spot gives mode md (POS): MODAL cos(2 pi pos i) (pos 0..1/4: an end .. the middle), STRNG the comb
// |1 - e^-j2pi n beta| (beta = pos / 2 of the string; 0 = a plain burst), MEMB w[m] (centre .. rim) / ratio^2
function spotGain(V, e, md) {
  if (V.model === 0) return Math.cos(2 * Math.PI * ((e[4] * 129) / 65536) * md.i);
  if (V.model === 1) { const beta = (e[4] * 516) / 65536 / 2; return beta > 0 ? 2 * Math.abs(Math.sin(Math.PI * md.n * beta)) : 1; }
  if (V.model === 2) return membW((e[4] * 516) / 65536)[md.mm] / (md.r * md.r) * 2;
  return 1;
}

// ---- the ratio axis: 0.5 .. 32 (log), as MODES and EXCITE share it ---------------------------------------------------
const RX = (r) => clamp(Math.log2(r / 0.5) / 6, 0, 1);
const ratioLabels = () => [1, 2, 4, 8, 16].map((r) => ({ text: String(r), x: RX(r), y: 0.02, align: "center" }));
const LO = 0.2;                                                     // (room under the bars for the ratios)
const harmTicks = (n = 12) => Array.from({ length: n }, (_, k) => ({ x0: RX(k + 1) - 0.0015, x1: RX(k + 1) + 0.0015, y0: LO, y1: LO + 0.07, ghost: true }));
const barAt = (r, y, w = 0.006, ghost = false) => ({ x0: RX(r) - w, x1: RX(r) + w, y0: LO, y1: Math.max(LO + 0.012, y), ghost });

// MODES: where the partials sit and how long each rings
const TY = (T) => LO + (1 - LO) * clamp(Math.log(T / 0.02) / Math.log(60 / 0.02), 0, 1);   // 20 ms .. 60 s, log
function drawModes(e, m) {
  const { V, modes, nl } = body(e, m), bars = harmTicks();
  for (const md of modes) if (md.r <= 32) bars.push(barAt(md.r, TY(md.T)));
  let tail = "";
  if (V.model === 3) {                                              // the sympathetic strings: their harmonics, faint
    const T = sympT60(V.damping);
    for (const r of sympRatios(e, m)) for (let n = 1; n <= 8 && r * n <= 32; n++) bars.push(barAt(r * n, TY(T * Math.pow(0.8, n - 1)), 0.004, true));
    tail = ` · ${CHRD[(e[1] >> 4) & 7]} ${sec(T)}`;
  }
  const r1 = modes.length ? modes[0].r : 1, rs = modes.slice(0, 3).map((md) => r2(md.r / r1)).join(" : ");
  const buzz = nl < -0.05 ? " · BUZZ" : "";
  const labels = ratioLabels();
  const guides = [0.1, 1, 10].map((t) => ({ pts: [[0, TY(t)], [1, TY(t)]], ghost: true }));   // (100 ms, 1 s, 10 s)
  return { lines: guides, bars, labels, label: `${rs}${buzz} · ${modes.length ? sec(modes[0].T) : ""}${tail}`, grid: { cols: 0, rows: 0 } };
}

// STRC: the value on its whole range
function drawMap(e, m) {
  const V = vals(e, m), x = e[1] / 127, N = 64, lines = [], dots = [], marks = [], labels = [];
  if (V.model === 3) {                                              // SYMP: CHRD, the eight chords, the one chosen filled
    const c = (e[1] >> 4) & 7, boxes = CHRD.map((t, k) => ({ x0: (k % 4) / 4 + 0.015, x1: (k % 4 + 1) / 4 - 0.015, y0: k < 4 ? 0.74 : 0.42, y1: k < 4 ? 1 : 0.68, text: t, fill: k === c }));
    const iv = c < 7 ? CHORDS[c].map((ct) => (ct > 0 ? "+" : "") + ct / 100).join(" ") : "C3 G3 C4";
    // the strings on a semitone ruler, -12 .. +24 around the note (faint: the note itself)
    const SX = (st) => clamp((st + 12) / 36, 0, 1) * 0.96 + 0.02, bars = [{ x0: SX(0) - 0.008, x1: SX(0) + 0.008, y0: 0.02, y1: 0.3, ghost: true }];
    for (const r of sympRatios(e, m)) { const st = 12 * Math.log2(r); bars.push({ x0: SX(st) - 0.008, x1: SX(st) + 0.008, y0: 0.02, y1: 0.3 }); }
    const ruler = { pts: [[0.02, 0.02], [0.98, 0.02]], ghost: true };
    return { lines: [ruler], bars, boxes, label: iv, grid: { cols: 0, rows: 0 } };
  }
  if (V.model === 1) {                                              // STRNG: the bridge (below 0.24) and the stiffness
    const pts = [];
    for (let i = 0; i <= N; i++) pts.push([i / N, 0.1 + 0.82 * Math.abs(nlOf((i / N) * 127 * 516 / 65536))]);
    lines.push({ pts, fill: "bottom" });
    const nl = nlOf(V.strc);
    dots.push([x, 0.1 + 0.82 * Math.abs(nl)]);
    marks.push(0.24 * 65536 / 516 / 127, 0.26 * 65536 / 516 / 127);
    labels.push({ text: "BUZZ", x: 0.02, y: 0.02, align: "left" }, { text: "STIFF", x: 0.98, y: 0.02, align: "right" });
    return { lines, dots, marks, labels, label: nl < 0 ? `BUZZ ${Math.round(-nl * 100)}%` : nl > 0 ? `STIFF ${Math.round(nl * 100)}%` : "PLAIN", grid: { cols: 4, rows: 4 } };
  }
  // MODAL: the ratios of modes 2..6 over STRC; MEMB: of modes 2..10 from the ideal head (0) to the loaded one (127)
  const top = V.model === 0 ? 32 : 8, Y = (r) => 0.06 + 0.88 * clamp(Math.log(r) / Math.log(top), 0, 1);
  const ratiosAt = (v) => (V.model === 0 ? modalModes(55, (v * 516) / 65536, 0.5, 0.5).map((md, k, a) => md.r / a[0].r) : MEMB_LOADED.map((l, i) => lerp(MEMB_IDEAL[i], l, (v * 516) / 65536)));
  const all = Array.from({ length: N + 1 }, (_, i) => ratiosAt((i / N) * 127)), now = ratiosAt(e[1]);
  const nm = V.model === 0 ? 6 : 10;
  for (let k = 1; k < nm; k++) lines.push({ pts: all.map((rs, i) => [i / N, Y(rs[k] || top)]), ghost: k > 3 });
  for (let k = 1; k < Math.min(nm, 4); k++) dots.push([x, Y(now[k])]);
  if (V.model === 0) {
    marks.push(0.25 * 65536 / 516 / 127, 0.3 * 65536 / 516 / 127);
    labels.push({ text: "HARM", x: 0.28 * 65536 / 516 / 127, y: 0.02, align: "center" });
  } else labels.push({ text: "IDEAL", x: 0.01, y: 0.02, align: "left" }, { text: "LOADED", x: 0.99, y: 0.02, align: "right" });
  const s = V.strc, kind = V.model === 2 ? (s < 0.35 ? "IDEAL HEAD" : s > 0.75 ? "LOADED HEAD" : "MIXED") : s < 0.25 ? "COMPRESSED" : s < 0.3 ? "HARMONIC" : "INHARMONIC";
  return { lines, dots, marks, labels, label: `${kind} · ${r2(now[1])}`, grid: { cols: 0, rows: 0 } };
}

// HIT: the object, the spot, the mode shapes there, what the first modes get
function drawHit(e, m) {
  const V = vals(e, m), N = 96, lines = [], bars = [], dots = [], labels = [];
  const X0 = 0.04, X1 = 0.96, OY = 0.66, A = 0.22, XB = (u) => X0 + (X1 - X0) * u;
  const gifts = (gs) => gs.forEach((g, k) => { const w = 1 / gs.length; bars.push({ x0: k * w + w * 0.2, x1: (k + 1) * w - w * 0.2, y0: 0.02, y1: 0.02 + 0.3 * clamp(Math.abs(g), 0, 1) }); });
  const shape = (f, ghost) => ({ pts: Array.from({ length: N + 1 }, (_, i) => [XB(i / N), OY + A * f(i / N)]), ghost });
  if (V.model === 3) {                                              // SYMP: the bridge's curve (BUZZ), the strings along
    const buzz = e[6] / 127, amt = e[4] / 127;
    lines.push(shape((u) => (u > 0.8 ? -buzz * Math.pow((u - 0.8) / 0.2, 2) * 0.9 : 0), false));   // the bridge under the string
    lines.push(shape((u) => 0.55 * Math.sin(Math.PI * u), false));
    [0.4, 0.15, -0.1].forEach((y0, k) => lines.push({ pts: Array.from({ length: N + 1 }, (_, i) => [XB(i / N), y0 + 0.16 * amt * Math.sin(Math.PI * (i / N) * (k + 1)) + (k ? 0 : 0)]).map(([a, b]) => [a, clamp(b + 0.1, 0, 1)]), ghost: true }));
    return { lines, labels, label: `BUZZ ${e[6]} · SYMP ${e[4]}`, grid: { cols: 0, rows: 0 } };
  }
  let u, txt;
  const { modes } = body(e, m);
  if (V.model === 0) {                                              // a free bar: an end (0) .. the middle (POS 127)
    u = (2 * e[4] * 129) / 65536;
    for (let k = 1; k <= 3; k++) lines.push(shape((x) => Math.cos(Math.PI * k * x) * 0.8, true));
    lines.push(shape(() => 0, false));
    gifts(modes.slice(0, 8).map((md) => spotGain(V, e, md)));
    dots.push([XB(u), OY + A * 0]);
    txt = u < 0.04 ? "AT THE END" : u > 0.47 ? "MID · EVEN OFF" : `${Math.round(u * 100)}% IN`;
  } else if (V.model === 1) {                                       // the string, plucked at beta of its length
    const beta = (e[4] * 516) / 65536 / 2;
    u = beta > 0 ? beta : 0.02;
    for (let k = 1; k <= 3; k++) lines.push(shape((x) => Math.sin(Math.PI * k * x) * 0.8, true));
    lines.push(shape((x) => (x < u ? x / u : (1 - x) / (1 - u)) * 0.9, false));
    gifts(modes.slice(0, 8).map((md) => spotGain(V, e, md) / 2));
    dots.push([XB(u), OY + A * 0.9]);
    txt = beta > 0 ? `PLUCK AT ${Math.round(beta * 100)}%` : "PLAIN BURST";
  } else {                                                          // MEMB: a diameter, the centre (POS 0) .. the rim
    const pos = (e[4] * 516) / 65536;
    u = 0.5 + 0.5 * pos * 0.96;
    lines.push(shape((x) => Math.cos(Math.PI * (x - 0.5)) * 0.8, true));           // (0,1): one hump
    lines.push(shape((x) => Math.sin(2 * Math.PI * (x - 0.5)) * 0.8, true));       // (1,1): one nodal diameter
    lines.push(shape((x) => Math.cos(3 * Math.PI * (x - 0.5)) * 0.8, true));       // (0,2)
    lines.push(shape(() => 0, false));
    gifts(modes.slice(0, 8).map((md) => Math.min(1, spotGain(V, e, md) * md.r * md.r / 2)));
    dots.push([XB(u), OY]);
    txt = pos < 0.05 ? "CENTRE" : pos > 0.95 ? "RIM" : `${Math.round(pos * 100)}% TO RIM`;
  }
  return { lines, bars, dots, labels, label: txt, grid: { cols: 0, rows: 0 } };
}

// EXCITE: the exciter's spectrum and what it gives each mode at this spot
const EY = (d) => LO + (1 - LO) * clamp((d + 42) / 54, 0, 1);      // -42 .. +12 dB
function drawExcite(e, m) {
  const { V, modes } = body(e, m), X = exciter(V), bars = harmTicks(), lines = [], labels = ratioLabels();
  const amp = (md) => {
    let a = Math.abs(spotGain(V, e, md)) * lp2(md.f, X.cut, X.q) * X.lvl * md.lvl;
    if (V.model !== 1 && V.model !== 3) a *= (md.f / FS) * (V.model === 2 ? 180 : 60);       // a band-pass mode takes the strike as pi f
    return a;
  };
  const N = 120, pts = [];
  for (let i = 0; i <= N; i++) { const r = 0.5 * Math.pow(64, i / N); pts.push([i / N, EY(dB(X.lvl * lp2(r * V.f0, X.cut, X.q)) - 6)]); }
  lines.push({ pts, fill: V.exc > 0 ? "bottom" : undefined });
  if (V.model === 2 && e[6] > 0) {                                  // BEND: the strike starts that much higher
    const k = Math.pow(2, (e[6] * 6192) / 65536 / 12);
    for (const md of modes) if (md.r * k <= 32) bars.push(barAt(md.r * k, EY(dB(amp(md))), 0.004, true));
  }
  for (const md of modes) if (md.r <= 32) bars.push(barAt(md.r, EY(dB(amp(md)))));
  if (V.model === 3) for (const r of sympRatios(e, m)) bars.push(barAt(r, EY(dB((e[4] / 127) * lp2(r * V.f0, X.cut, X.q)) - 4), 0.004, true));
  const cutR = X.cut / V.f0;
  const parts = [V.model === 2 && e[6] > 0 ? `BEND ${Math.round(((e[6] * 6192) / 65536) * 10) / 10} ST` : X.bowed ? `BOW ${e[6]}` : X.kind, `ACC ${e[5]}`];
  if (V.exc > 0) parts.push(`EXC ${e[7]}`);
  return { lines, bars, labels, marks: cutR <= 32 ? [RX(cutR)] : [], label: parts.join(" · "), grid: { cols: 0, rows: 4 } };
}

// ENV: the ADSR times the body's own decay (the fundamental's, or a bow holding it), in dB over a square-root time
function drawEnv(e, m, ctx) {
  const p = ctx.p || [], sync = !!p[P.ESYNC], tm = (v) => (sync ? esyncMs(v, ctx.bpm) : timeMs(v)) / 1000;
  const ta = tm(p[P.ATK] | 0), td = tm(p[P.DEC] | 0), tr = tm(p[P.REL] | 0), sus = clamp((p[P.SUS] | 0) / 127, 0, 1);
  const { V, modes } = body(e, m), T = modes.length ? modes[0].T : 1, held = V.bow > 0;
  const H = clamp(Math.max(ta + td * 0.5, Math.min(T * 0.6, 4)), 0.2, 6), span = H + Math.max(tr * 1.2, 0.05);
  const adsr = (t) => {
    if (t < ta) return t / Math.max(ta, 1e-4);
    const g = t < H ? sus + (1 - sus) * Math.exp((-4.6 * (t - ta)) / Math.max(td, 1e-3)) : 0;
    if (t < H) return g;
    const gH = sus + (1 - sus) * Math.exp((-4.6 * (H - ta)) / Math.max(td, 1e-3));
    return gH * Math.exp((-4.6 * (t - H)) / Math.max(tr, 1e-3));
  };
  const bodyAt = (t) => (held ? 1 : Math.exp((-6.91 * t) / T));
  // time: the key held over 3/4 of the width (square root: the strike and a long ring both show), the release after it
  const Y = (a) => 0.04 + 0.9 * clamp((dB(a) + 60) / 60, 0, 1), K = 0.72, N = 120, g = [], s = [], rl = span - H;
  const add = (x, t) => { g.push([x, Y(adsr(t))]); s.push([x, Y(adsr(t) * bodyAt(t))]); };
  for (let i = 0; i <= N; i++) add((K * i) / N, H * Math.pow(i / N, 2));
  for (let i = 1; i <= 40; i++) add(K + ((1 - K) * i) / 40, H + rl * Math.pow(i / 40, 2));
  return { lines: [{ pts: g, ghost: true }, { pts: s, fill: "bottom" }], marks: [K], dots: [],
    labels: [{ text: "KEY UP", x: K + 0.015, y: 0.98, align: "left", valign: "top" }],
    label: `${held ? "BOWED" : "RING " + sec(T)} · R ${sec(tr)}`, grid: { cols: 0, rows: 4 } };
}

export default {
  pages: ["BODY", "EXCT"],
  defaults: [0, 64, 80, 80, 20, 90, 0, 0],
  examples: [                                                       // (eng_phys.c PHYS_PRESETS, with their A D S R)
    { name: "BELL TREE", e: [0, 70, 100, 106, 12, 100, 0, 6], p: { [P.ATK]: 0, [P.DEC]: 100, [P.SUS]: 127, [P.REL]: 96 } },
    { name: "BOWED MTL", e: [0, 98, 70, 112, 10, 80, 90, 0], p: { [P.ATK]: 60, [P.DEC]: 90, [P.SUS]: 127, [P.REL]: 90 } },
    { name: "STEEL GTR", e: [1, 56, 85, 88, 22, 96, 0, 6], p: { [P.ATK]: 0, [P.DEC]: 100, [P.SUS]: 127, [P.REL]: 56 } },
    { name: "HAND DRUM", e: [2, 112, 76, 56, 44, 100, 14, 24], p: { [P.ATK]: 0, [P.DEC]: 100, [P.SUS]: 127, [P.REL]: 64 } },
    { name: "SITAR", e: [3, 127, 80, 88, 64, 100, 92, 0], p: { [P.ATK]: 0, [P.DEC]: 100, [P.SUS]: 127, [P.REL]: 90 } },
    { name: "WOOD BLOCK", e: [0, 116, 30, 35, 40, 110, 0, 60], p: { [P.ATK]: 0, [P.DEC]: 100, [P.SUS]: 127, [P.REL]: 20 } },
  ],
  graphs: [
    { id: "modes", title: "MODES", page: 1, wide: true, why: "where the body's partials sit against the harmonics (STRC, HARM, CHRD) and how long each one rings (BRIT, DAMP)" },
    { id: "map", title: "STRC", page: 1, why: "where STRC / HARM / CHRD stands on its whole range: compressed, harmonic or inharmonic; buzz or stiff; ideal or loaded head; the chord" },
    { id: "hit", title: "HIT", page: 2, why: "the object and the spot it is hit or plucked (POS), and which of its first modes that spot wakes or leaves out" },
    { id: "excite", title: "EXCITE", page: 2, wide: true, why: "the mallet's, pick's or bow's spectrum (ACC, BOW) and what it gives each mode; filled when EXC lets it be heard" },
    { id: "env", title: "ENV", page: 0, why: "what is heard while the key is held and after: the ADSR (faint) times the body's own ring" },
  ],
  draw: { modes: drawModes, map: drawMap, hit: drawHit, excite: drawExcite, env: drawEnv },
};
