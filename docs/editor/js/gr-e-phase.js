// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// PHASE's own pictures (eng_phase.c: CrispyZebra's phase distortion). What a phase-distortion sound is made of, as the
// CZ manuals draw it: the phase read through a bent line (DCW the bend) and the cosine that comes out of it, WAVE then
// WAVE2 every other cycle; DCW over the note (the engine's ENV is the amp ADSR's shape, added to DCW); the two lines,
// SUB and FOLD as the voice puts them out; FOLD's sine transfer. At C4, the bends exactly as pd_setup / pd_wave.
import { P, clamp, frac, sine, timeMs, esyncMs, NOTE16_C4, noteHz } from "./gr-core.js?v=4803f62b";

const F0 = noteHz(NOTE16_C4), LATER = 0.25;                                // line 2 drawn 250 ms into the note
const WAVES = ["SAW", "SQR", "PLS", "DSIN", "SPLS", "RSAW", "RTRI", "RTRP"];
const pct = (v) => Math.round((clamp(v, 0, 127) * 100) / 127) + "%";
const ln = (pts, o = {}) => ({ pts, ...o });
const R = [[0, 7], [0, 8], [0, 127], [0, 127], [0, 127], [0, 1], [0, 127], [0, 127]];
const inRange = (e) => e.map((v, i) => clamp(v | 0, R[i][0], R[i][1]));

// ---- eng_phase.c pd_setup / pd_wave (16-bit phase) --------------------------------------------------------------------
const pdCos = (ph16) => -Math.cos((2 * Math.PI * (ph16 & 0xffff)) / 65536);
const slope = (s, l) => Math.floor((s * 65536) / (l || 1));
const M = (a, k) => Math.floor((a * k) / 65536);
function pdSetup(w, dcw) {
  const b = { w, x: 0, k0: 0, k1: 0, peak: 0, rez: 0 };
  let x;
  switch (w) {
    case 0: x = 32768 + M(dcw, 32767); b.k0 = slope(32768, x); b.k1 = slope(32767, 65535 - x); break;
    case 1: x = 32768 - M(dcw, 31120); b.k0 = slope(32768, x); b.k1 = slope(32767, x); break;
    case 2: x = 65535 - M(dcw, 63487); b.k0 = slope(65535, x); break;
    case 3: x = 65535 - M(dcw, 49151); b.k0 = slope(65535, x); b.k1 = slope(65535, 65535 - x); break;
    case 4:
      x = 65535 - M(dcw, 32767);
      b.peak = M(x, 32768 + M(dcw, 29491)) || 1;
      b.k0 = slope(32768, b.peak); b.k1 = slope(32767, x - b.peak); break;
    default: x = 0; b.rez = M(dcw, 44000);
  }
  b.x = x;
  return b;
}
// the bent phase (0..65535) a sample reads the -cos at; RESONANCE: the core's own phase
function pdPhase(b, ph) {
  const x = b.x;
  switch (b.w) {
    case 0: return ph < x ? M(ph, b.k0) : 32768 + M(ph - x, b.k1);
    case 1: return ph < x ? M(ph, b.k0) : ph < 32768 ? 32768 : ph < 32768 + x ? 32768 + M(ph - 32768, b.k1) : 65535;
    case 2: return ph < x ? M(ph, b.k0) : 65535;
    case 3: return ph < x ? M(ph, b.k0) : M(ph - x, b.k1);
    case 4: return ph >= x ? 65535 : ph < b.peak ? M(ph, b.k0) : 32768 + M(ph - b.peak, b.k1);
    default: return (ph + M(ph, b.rez) * 7) & 0xffff;
  }
}
// RESONANCE's window (saw, triangle, trapezoid), 0..1
const pdWin = (w, ph) => Math.min(1, (w === 5 ? 65535 - ph : w === 6 ? (ph < 32768 ? ph * 2 : (65535 - ph) * 2) : ph < 16384 ? ph * 4 : ph > 49152 ? (65535 - ph) * 4 : 65535) / 65535);
const pdWave = (b, ph) => (b.w >= 5 ? (pdCos(pdPhase(b, ph)) * 5) / 8 * pdWin(b.w, ph) : pdCos(pdPhase(b, ph)));

// ---- DCW as phase_loop takes it: (DCW << 8) + m.cutoff + ENV x envq15 + (m.shape - 64 << 8), 0..127 << 8 -------------
// envq15 is the amp ADSR (voice.c), so the ENV page's own ENV, ENV > FLT and ENV > SHP all add the ADSR's shape to DCW
const envK = (e, p) => e[3] + (p[P.ED_FLT] | 0) + (p[P.ED_SHP] | 0);
const depthAt = (e, m, p, env) => clamp((e[2] << 8) + (m.cutoff | 0) + ((m.shape | 0) - (64 << 8)) + Math.floor(env * 256 * envK(e, p)), 0, 127 << 8);
const dcwOf = (depth) => Math.floor((Math.floor((depth * 65535) / (127 << 8)) * 56000) / 65536);   // (no >>: 32 bits overflow)   // the classic range of the bend
const bendsAt = (e, depth) => { const d = dcwOf(depth), w1 = e[0] & 7; return { b1: pdSetup(w1, d), b2: pdSetup(e[1] ? e[1] - 1 : w1, d) }; };
// the levels of the ADSR worth drawing: its sustain (what a held note sounds), its peak (the attack), 0 (the start)
const susOf = (p) => clamp((p[P.SUS] | 0) / 127, 0, 1);
const line1 = ({ b1, b2 }) => (ph) => pdWave(Math.floor(ph) & 1 ? b2 : b1, Math.floor(frac(ph) * 65536) & 0xffff);
const sample = (f, cyc, n) => Array.from({ length: n + 1 }, (_, i) => f((i / n) * cyc));
const peakOf = (y) => y.reduce((a, v) => Math.max(a, Math.abs(v)), 0);
const same = (a, b) => a.length === b.length && a.every((v, i) => Math.abs(v - b[i]) < 1e-4);

// ---- BEND: the phase (above) and the wave it reads (below), two cycles: WAVE, then WAVE2 ------------------------------
const PH_LO = 0.6, PH_HI = 0.98, WV_MID = 0.24, WV_K = 0.23;
function bend(e, m, { p }) {
  const sus = susOf(p), dS = depthAt(e, m, p, sus), dP = depthAt(e, m, p, 1), d0 = depthAt(e, m, p, 0);
  const dG = dP !== dS ? dP : d0 !== dS ? d0 : null;                       // the ghost: the attack's peak, else the start
  const N = 320, at = (u) => { const c = Math.min(1, Math.floor(u * 2)); return [c, Math.min(65535, Math.floor((u * 2 - c) * 65536))]; };
  const cyc = (bs) => (u) => { const [c, ph] = at(u); return [c ? bs.b2 : bs.b1, ph]; };
  const phLine = (bs) => Array.from({ length: N + 1 }, (_, i) => { const u = i / N, [b, ph] = cyc(bs)(u); return [u, PH_LO + (pdPhase(b, ph) / 65535) * (PH_HI - PH_LO)]; });
  const wvLine = (bs) => Array.from({ length: N + 1 }, (_, i) => { const u = i / N, [b, ph] = cyc(bs)(u); return [u, WV_MID + pdWave(b, ph) * WV_K]; });
  const S = bendsAt(e, dS), lines = [];
  // the straight phase (DCW 0 reads a plain cosine): the reference every CZ diagram draws
  lines.push(ln([[0, PH_LO], [0.5, PH_HI]], { ghost: true }), ln([[0.5, PH_LO], [1, PH_HI]], { ghost: true }));
  if (dG != null) { const G = bendsAt(e, dG); lines.push(ln(phLine(G), { ghost: true }), ln(wvLine(G), { ghost: true })); }
  const reso = [S.b1, S.b2].map((b) => b.w >= 5);                          // RESONANCE: its window, as a ghost
  if (reso[0] || reso[1]) lines.push(ln(Array.from({ length: N + 1 }, (_, i) => { const u = i / N, [c, ph] = at(u), b = c ? S.b2 : S.b1; return [u, WV_MID + (b.w >= 5 ? (5 / 8) * pdWin(b.w, ph) * WV_K : 0)]; }), { ghost: true }));
  lines.push(ln(phLine(S)), ln(wvLine(S)));
  const n1 = WAVES[e[0] & 7], n2 = e[1] ? WAVES[e[1] - 1] : n1;
  return { lines, marks: [0.5], grid: { cols: 4, rows: 2 },
    labels: [{ text: n1, x: 0.02, y: PH_HI, valign: "top", color: "text" }, { text: n2, x: 0.52, y: PH_HI, valign: "top", color: "text" }],
    label: `DCW ${pct(dS / 256)}${dG != null ? (dG > dS ? " · PEAK " : " · START ") + pct(dG / 256) : ""}` };
}

// ---- DCW over the note: the ADSR's own times and layout (as the ENV picture), DCW + ENV x the ADSR, clamped ----------
function dcwTime(e, m, { p, bpm }) {
  const sync = !!p[P.ESYNC], t = (v) => (sync ? esyncMs(v, bpm) : timeMs(v));
  const ta = t(p[P.ATK] | 0), td = t(p[P.DEC] | 0), tr = t(p[P.REL] | 0), sus = susOf(p);
  const wOf = (ms) => 0.03 + Math.sqrt(ms / 10000), wa = wOf(ta), wd = wOf(td), wh = 0.35, wr = wOf(tr), tot = wa + wd + wh + wr;
  const X = (u) => 0.02 + (u / tot) * 0.96, Y = (d) => 0.05 + (d / (127 << 8)) * 0.85;
  const env = [];                                                           // [x, ADSR level]
  for (let i = 0; i <= 24; i++) env.push([X((i / 24) * wa), i / 24]);
  for (let i = 1; i <= 40; i++) { const u = i / 40; env.push([X(wa + u * wd), sus + (1 - sus) * Math.exp(-4.6 * u)]); }
  const s = sus + (1 - sus) * Math.exp(-4.6);
  env.push([X(wa + wd + wh), s]);
  for (let i = 1; i <= 40; i++) { const u = i / 40; env.push([X(wa + wd + wh + u * wr), s * Math.exp(-4.6 * u)]); }
  env.push([X(tot), 0]);
  const lines = [ln(env.map(([x, v]) => [x, 0.05 + v * 0.85]), { ghost: true })];   // the amp ADSR, faint
  const lfo = ((p[P.LD_FLT] | 0) + (p[P.LD_SHP] | 0)) * 256;                // the LFO's swing of DCW, either way
  const traj = env.map(([x, v]) => [x, depthAt(e, m, p, v)]);
  if (lfo) for (const sg of [1, -1]) lines.push(ln(traj.map(([x, d]) => [x, Y(clamp(d + sg * Math.abs(lfo), 0, 127 << 8))]), { ghost: true }));
  lines.push(ln(traj.map(([x, d]) => [x, Y(d)]), { fill: "bottom" }));
  const d0 = depthAt(e, m, p, 0), dP = depthAt(e, m, p, 1), dS = depthAt(e, m, p, s);
  return { lines, dots: [[X(wa), Y(dP)], [X(wa + wd + wh), Y(dS)]], marks: [X(wa), X(wa + wd), X(wa + wd + wh)], grid: { cols: 8, rows: 4 },
    label: `${pct(d0 / 256)} > ${pct(dP / 256)} > ${pct(dS / 256)}` };
}

// ---- the voice's output: line 1, line 2 (DTN cents up, 250 ms in) mixed or ring-modulated, FOLD, SUB -------------------
const FOLD_G0 = 163;
const foldGain = (fold, hz = F0) => { if (!fold) return 0; let ext = Math.floor((fold * ((2048 - FOLD_G0) << 4)) / 127); if (hz > 440) ext = ext * 440 / hz; return (FOLD_G0 + (ext >> 4)) / 256; };
function lines2(e, m, p, o = null) {                       // (o: J-CZ1's own line 2: its wave, semitones, and the two levels)
  const sus = susOf(p), dp = depthAt(e, m, p, sus), l1 = line1(bendsAt(e, dp)), det = e[4], ring = !!e[5], semi = o ? o.semi : 0;
  const own2 = !!o && (o.wave > 0 || semi !== 0 || o.level !== 1), two = (det !== 0 || ring || own2) && !(o && !o.level && !ring), a1 = o ? o.level1 : 1, a2 = o ? o.level : 1;
  const l2 = o && o.wave ? line1(bendsAt([o.wave - 1, 0, ...e.slice(2)], dp)) : l1;
  const r2 = Math.pow(2, semi / 12 + det / 1200), off = LATER * F0 * (r2 - 1);
  const mix = (ph) => { let s = l1(ph) * a1; if (two) { const s2 = l2(ph * r2 + off) * a2; s = ring ? s * s2 : (s + s2) / 2; } return s; };
  return { l1, mix, two, ring, det, semi };
}
function out(e, m, { p, vals }) {
  const { l1, mix, two, ring, det, semi } = lines2(e, m, p, vals && vals.l2), g = foldGain(e[7]), sub = (e[6] * 200) / 32768;
  let y = sample((ph) => (g ? Math.sin((Math.PI / 2) * mix(ph) * g) : mix(ph)), 2, g ? 640 : 320);
  if (g) { const mu = y.reduce((a, v) => a + v, 0) / y.length; y = y.map((v) => v - mu); }   // FOLD's DC blocker
  if (sub) y = y.map((v, i) => v + sine(i / (y.length - 1)) * sub);                       // an octave down
  const plain = sample(l1, 2, y.length - 1), k = 0.44 / Math.max(1, peakOf(y), peakOf(plain));
  const pts = (a) => Array.from(a, (v, i) => [i / (a.length - 1), clamp(0.5 + v * k, 0, 1)]);
  const lines = [...(same(y, plain) ? [] : [ln(pts(plain), { ghost: true })]), ln(pts(y), { fill: "mid" })];
  const beat = two && det && semi % 12 === 0 ? F0 * Math.pow(2, semi / 12) * (Math.pow(2, det / 1200) - 1) : 0;
  const parts = [two ? (ring ? "RING" : "MIX") + (semi ? " +" + semi : "") + (det ? " " + det + " CT" : "") : "ONE LINE", sub ? "SUB" : "", g ? "FOLD" : ""].filter(Boolean);
  return { lines, label: parts.join(" · "), grid: { cols: 8, rows: 4 },
    labels: beat ? [{ text: `BEAT ${beat < 10 ? beat.toFixed(1) : Math.round(beat)} HZ`, x: 0.02, y: 0.02 }] : [] };
}

// ---- FOLD: sin(pi/2 x gain), the input -1..1 across, the output up; marks where the lines' mix reaches -----------------
function fold(e, m, { p, vals }) {
  const g = foldGain(e[7]), gHi = foldGain(e[7], noteHz(84 * 16)), N = 240;   // at C4, and at C6 (folds less up there)
  const curve = (gg) => Array.from({ length: N + 1 }, (_, i) => { const x = (i / N) * 2 - 1; return [i / N, 0.5 + (gg ? Math.sin((Math.PI / 2) * x * gg) : x) * 0.44]; });
  const { mix } = lines2(e, m, p, vals && vals.l2), pk = Math.min(1, peakOf(sample(mix, 2, 240)));
  const lines = [];
  if (g && Math.abs(gHi - g) > 0.01) lines.push(ln(curve(gHi), { ghost: true }));
  lines.push(ln(curve(g)));
  return { lines, marks: [0.5 - pk / 2, 0.5 + pk / 2], grid: { cols: 4, rows: 4 },
    label: g ? `${g.toFixed(1)}X AT C4` : "OFF",
    labels: g && Math.abs(gHi - g) > 0.01 ? [{ text: `C6 ${gHi.toFixed(1)}X`, x: 0.02, y: 0.02 }] : [] };
}

const ranged = (f) => (e, m, ctx) => f(inRange(e), m, { ...ctx, p: ctx.p || [] });
const adsr = (a, d, s, r) => ({ [P.ATK]: a, [P.DEC]: d, [P.SUS]: s, [P.REL]: r });
export default {
  pages: ["PHS", "LINE"],
  defaults: [0, 0, 60, 64, 0, 0, 0, 0],
  examples: [
    { name: "PD BASS", e: [5, 0, 36, 70, 0, 0, 72, 0], p: adsr(0, 64, 64, 22) },
    { name: "SOFT KEYS", e: [3, 0, 40, 70, 0, 0, 0, 0], p: adsr(0, 80, 20, 50) },
    { name: "PD STRING", e: [0, 4, 50, 40, 12, 0, 0, 0], p: adsr(50, 90, 105, 75) },
    { name: "PD PAD", e: [1, 4, 45, 30, 14, 0, 0, 0], p: adsr(70, 90, 115, 85) },
    { name: "PD RESO", e: [6, 0, 80, 90, 0, 0, 0, 0], p: adsr(0, 70, 60, 40) },
    { name: "FOLD LEAD", e: [0, 0, 50, 60, 6, 0, 0, 80], p: adsr(2, 70, 110, 30) },
  ],
  graphs: [
    { id: "bend", title: "BEND", page: 1, wide: true, h: 160, why: "how DCW bends the phase read through the cosine, and the wave that comes out: WAVE, then WAVE2 the next cycle (faint: the attack's peak)" },
    { id: "dcw", title: "DCW", page: 1, why: "the brightness over the note: DCW plus ENV times the ADSR, where it peaks, settles and where it clips at 100%" },
    { id: "out", title: "LINES", page: 2, why: "what the voice puts out: line 2 detuned or ring-modulated, the fold and the sub octave on line 1 alone (faint)" },
    { id: "fold", title: "FOLD", page: 2, why: "the wavefolder's curve and how much of it the sound sweeps (marks); higher notes fold less (faint)" },
  ],
  draw: { bend: ranged(bend), dcw: ranged(dcwTime), out: ranged(out), fold: ranged(fold) },
  ghost: false,
};
