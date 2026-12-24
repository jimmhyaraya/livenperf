// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// STRINGS's own pictures (firmware eng_strings.c + eng_bbd.c bbd_ensemble), played at C4:
//   SECTIONS (page 1) the partials of the four voicings summed, before the TONE: which footages (16' 8' 4') sound, how
//            bright each is (VLN 8' + 4'/2 raw, VLA the 8' through a one-pole ~2.5 kHz, CEL 16' + VLA's 8'/2, BASS the
//            16' through ~1 kHz)
//   TONE     (page 2) the two one-poles' response (TONE, + the ENV / LFO > FLT offset) and the partials it lets through
//   ENSEMBLE (page 2) the three delay taps (5 .. 9.4 ms, a third of a turn apart, a slow + a fast triangle by SPD) over
//            3 s, and the dry / wet levels by ENS
//   SWELL    (replaces ENV) the amplitude: the ADSR times CRSC's linear swell (0 .. 4 s, from the note on, on through
//            the release); its ghost the ADSR alone
// The common LFO stays (FLT moves TONE, PIT and AMP act; SHP does nothing here).
import { P, FS, clamp, frac, timeMs, esyncMs, noteHz, NOTE16_C4 } from "./gr-core.js?v=545111dc";

const F0 = noteHz(NOTE16_C4), FB = F0 / 2;                       // the 8' at C4, the 16' an octave down
const pct = (v) => Math.round((clamp(v, 0, 127) * 100) / 127);
const dB = (x) => 20 * Math.log10(Math.max(x, 1e-9));
const secs = (ms) => (ms < 100 ? Math.round(ms) + " MS" : ms < 1000 ? Math.round(ms / 10) * 10 + " MS" : Math.round(ms / 100) / 10 + " S");
// a one-pole y += (x - y) c, its complex gain at f
const onePole = (c, f) => {
  const w = (2 * Math.PI * Math.min(f, FS / 2)) / FS, a = 1 - c, dr = 1 - a * Math.cos(w), di = a * Math.sin(w), d = dr * dr + di * di;
  return [(c * dr) / d, (-c * di) / d];
};
const cmul = (a, b) => [a[0] * b[0] - a[1] * b[1], a[0] * b[1] + a[1] * b[0]];

// ---- the spectrum axis: 60 Hz .. 16 kHz, log; dB -36 .. 0 over the bars' room ----------------------------------------
const XLO = 60, XHI = 16000, fx = (f) => Math.log(clamp(f, XLO, XHI) / XLO) / Math.log(XHI / XLO);
const DBR = 36, BY0 = 0.13, BY1 = 0.95, dy = (d) => BY0 + clamp((d + DBR) / DBR, 0, 1) * (BY1 - BY0);
const NK = Math.floor(XHI / FB);                                 // the 16' series' harmonics up to 16 kHz
// the mix's partials (k: harmonics of the 16'): saws in phase (the note on resets them), each harmonic n at 1/n
function partials(e) {
  const [lv, la, lc, lb] = e.slice(0, 4).map((v) => (clamp(v, 0, 127) * 129) / 32768);
  const out = [];
  for (let k = 1; k <= NK; k++) {
    const f = k * FB, s16 = 1 / k, s8 = k % 2 ? 0 : 2 / k, s4 = k % 4 ? 0 : 4 / k;
    const a = onePole(1 / 4, f), b = onePole(1 / 8, f);           // the mellow 8', the dark 16'
    // s = (o8 + o4/2) lv + a la + (o16 + a/2) lc + b lb
    const re = (s8 + s4 / 2) * lv + s8 * a[0] * la + (s16 + (s8 * a[0]) / 2) * lc + s16 * b[0] * lb;
    const im = s8 * a[1] * la + ((s8 * a[1]) / 2) * lc + s16 * b[1] * lb;
    out.push([f, Math.hypot(re, im)]);
  }
  return out;
}
// TONE: two one-poles at tk (eng_strings.c: 1500 + TONE x 240 + cutoff >> 3, 800 .. 32000, Q15)
const toneK = (tone, cut) => clamp(1500 + clamp(tone, 0, 127) * 240 + ((cut | 0) >> 3), 800, 32000) / 32768;
const toneMag = (tk, f) => { const [r, i] = onePole(tk, f); return r * r + i * i; };   // |H|^2: two in series
const toneFc = (tk) => (-Math.log(1 - tk) * FS) / (2 * Math.PI);
// partials as thin bars (the loudest at 0 dB), the lowest k sharing an x merged
function partialBars(ps, ref) {
  const bars = [];
  let lastX = -1;
  for (const [f, m] of ps) {
    if (m <= 0) continue;
    const x = fx(f), y = dy(dB(m / ref));
    if (y <= BY0 + 1e-3) continue;
    if (x - lastX < 0.004 && bars.length) { const b = bars[bars.length - 1]; b.y1 = Math.max(b.y1, y); continue; }
    bars.push({ x0: x - 0.0015, x1: x + 0.0015, y0: BY0, y1: y });
    lastX = x;
  }
  return bars;
}
const FEET = [["16'", FB], ["8'", F0], ["4'", 2 * F0]];
const feetOf = (e) => [e[2] > 0 || e[3] > 0, e[0] > 0 || e[1] > 0 || e[2] > 0, e[0] > 0];
const feetLabels = (on) => FEET.map(([t, f], i) => ({ text: t, x: fx(f), y: 0.02, align: "center", color: on[i] ? "text" : undefined }));
const AXIS = [{ text: "1K", x: fx(1000), y: 0.02, align: "center" }, { text: "10K", x: fx(10000), y: 0.02, align: "center" }];
const GRID = { cols: 0, rows: 3 };

function sections(e) {
  const ps = partials(e), ref = Math.max(1e-9, ...ps.map((q) => q[1]));
  const on = feetOf(e);
  if (!ps.some((q) => q[1] > 0)) return { lines: [], labels: [...feetLabels(on), { text: "SILENT", x: 0.5, y: 0.55, align: "center", valign: "middle" }], grid: GRID };
  // the brightness: where the partials fall 20 dB under the loudest's line (a ghost: the 1/n line of a bare saw)
  const bare = { pts: Array.from({ length: 41 }, (_, i) => { const f = XLO * Math.pow(XHI / XLO, i / 40); return [i / 40, dy(dB(FB / Math.max(f, FB)))]; }), ghost: true };
  const lead = ["VLN", "VLA", "CEL", "BASS"][e.slice(0, 4).reduce((b, v, i, a) => (v > a[b] ? i : b), 0)];
  return { lines: [bare], bars: partialBars(ps, ref), marks: FEET.filter((_, i) => on[i]).map(([, f]) => fx(f)),
    labels: [...feetLabels(on), ...AXIS], label: `${FEET.filter((_, i) => on[i]).map((q) => q[0]).join(" ")} · ${lead}`, grid: GRID };
}

function tone(e, m) {
  const tk = toneK(e[4], m.cutoff), fc = toneFc(tk);
  const ps = partials(e), ref = Math.max(1e-9, ...ps.map((q) => q[1]));
  const after = ps.map(([f, a]) => [f, a * Math.sqrt(toneMag(tk, f))]);
  const N = 120, curve = Array.from({ length: N + 1 }, (_, i) => { const f = XLO * Math.pow(XHI / XLO, i / N); return [i / N, dy(10 * Math.log10(toneMag(tk, f)))]; });
  return { lines: [{ pts: curve, fill: "bottom" }], bars: partialBars(after, ref), marks: fc < XHI ? [fx(fc)] : [],
    labels: AXIS.concat({ text: "100", x: fx(100), y: 0.02, align: "center" }),
    label: `TONE ${fc >= XHI ? "OPEN" : fc >= 1000 ? Math.round(fc / 100) / 10 + " KHZ" : Math.round(fc) + " HZ"}`, grid: GRID };
}

// ---- the ENSEMBLE (bbd_ensemble): taps at 220 + tri(slow) x 192 + tri(fast) x 16 samples, a third of a turn apart ----
const triU = (x) => { const f = frac(x); return f < 0.5 ? 2 * f : 2 - 2 * f; };
function ensemble(e) {
  const ens = clamp(e[5], 0, 127), spd = clamp(e[7], 0, 127);
  const slow = 0.3 + (spd * 0.9) / 127, fast = slow * 9 + slow / 3, T = 3, N = 300, X1 = 0.8;
  const wet = (ens * 86) / 32768, Y0 = 0.14, Y1 = 0.92;
  const lines = [0, 1, 2].map((k) => ({
    pts: Array.from({ length: N + 1 }, (_, i) => {
      const t = (i / N) * T, d = 220 + triU(t * slow + k / 3) * 192 + triU(t * fast + k / 3) * 16;
      return [(i / N) * X1, Y0 + ((d - 220) / 208) * (Y1 - Y0)];
    }),
    ghost: !ens,
  }));
  // the levels: dry x (1 - wet/2), the three taps' sum x wet (each a third)
  const dry = 1 - wet / 2, wt = 3 * wet, bx = (i) => [0.85 + i * 0.08, 0.91 + i * 0.08];
  const bars = [dry, wt].flatMap((v, i) => { const [x0, x1] = bx(i); return [{ x0, x1, y0: Y0, y1: Y1, ghost: true }, { x0, x1, y0: Y0, y1: Y0 + v * (Y1 - Y0) }]; });
  const hz = (h) => (h < 10 ? Math.round(h * 10) / 10 : Math.round(h));
  return { lines, bars,
    labels: [{ text: "D", x: 0.88, y: 0.02, align: "center" }, { text: "W", x: 0.96, y: 0.02, align: "center" },
      { text: "5 MS", x: 0.01, y: 0.02, align: "left" }, { text: "3 S", x: X1 - 0.01, y: 0.02, align: "right" }],
    label: ens ? `ENS ${pct(ens)}% · ${hz(slow)} + ${hz(fast)} HZ` : "ENSEMBLE OFF", grid: { cols: 6, rows: 4 } };
}

// ---- SWELL: the ADSR (voice.c env_tick: attack linear, decay and release exponential) x CRSC's ramp ------------------
function swell(e, m, ctx) {
  const p = ctx.p || [], sync = !!p[P.ESYNC], t = (v) => (sync ? esyncMs(v | 0, ctx.bpm) : timeMs(v | 0));
  const ta = t(p[P.ATK]), td = t(p[P.DEC]), tr = t(p[P.REL]), sus = clamp((p[P.SUS] | 0) / 127, 0, 1);
  const crsc = clamp(e[6], 0, 127), tsw = (4000 * crsc) / 127;
  const adsr = (ms) => (ms < ta ? ms / ta : sus + (1 - sus) * Math.exp((-4.6 * (ms - ta)) / td));
  const sw = (ms) => (crsc ? clamp(ms / tsw, 0, 1) : 1);
  const hold = Math.max(ta + td, tsw, 200) * 1.2, XH = 0.7, N = 120, NR = 50, Y = 0.88;
  const main = [], ghost = [];
  for (let i = 0; i <= N; i++) { const ms = (i / N) * hold, a = adsr(ms); main.push([0.02 + (i / N) * (XH - 0.02), a * sw(ms) * Y]); ghost.push([main[i][0], a * Y]); }
  const aOff = adsr(hold);
  for (let i = 1; i <= NR; i++) {
    const u = i / NR, ms = hold + u * tr, a = aOff * Math.exp(-4.6 * u), x = XH + u * (0.98 - XH);
    main.push([x, a * sw(ms) * Y]); ghost.push([x, a * Y]);
  }
  const lines = crsc ? [{ pts: ghost, ghost: true }, { pts: main, fill: "bottom" }] : [{ pts: main, fill: "bottom" }];
  const dots = crsc && tsw < hold ? [[0.02 + (tsw / hold) * (XH - 0.02), adsr(tsw) * Y]] : [];
  return { lines, dots, marks: [XH], labels: [{ text: "OFF", x: XH + 0.01, y: 0.02, align: "left" }],
    label: crsc ? `SWELL ${secs(tsw)} · A ${secs(ta)} · R ${secs(tr)}` : `A ${secs(ta)} · S ${Math.round(sus * 100)}% · R ${secs(tr)}`, grid: { cols: 8, rows: 4 } };
}

export default {
  pages: ["MIX", "TONE"],
  defaults: [110, 60, 40, 0, 80, 110, 0, 50],
  examples: [                                                    // (eng_strings.c STRINGS_PRESETS, with their A D S R)
    { name: "STR MACH", e: [110, 60, 50, 0, 80, 110, 0, 50], p: { [P.ATK]: 40, [P.DEC]: 90, [P.SUS]: 120, [P.REL]: 70 } },
    { name: "BIG STRING", e: [70, 110, 90, 30, 64, 127, 30, 40], p: { [P.ATK]: 60, [P.DEC]: 90, [P.SUS]: 120, [P.REL]: 80 } },
    { name: "VIOLINS 8", e: [127, 0, 0, 0, 100, 100, 0, 60], p: { [P.ATK]: 30, [P.DEC]: 90, [P.SUS]: 120, [P.REL]: 60 } },
    { name: "CELLO BASS", e: [0, 40, 110, 100, 50, 80, 0, 40], p: { [P.ATK]: 30, [P.DEC]: 90, [P.SUS]: 120, [P.REL]: 50 } },
    { name: "SWELL STR", e: [110, 80, 60, 0, 70, 110, 100, 50], p: { [P.ATK]: 60, [P.DEC]: 90, [P.SUS]: 120, [P.REL]: 80 } },
    { name: "BRIGHT STR", e: [127, 90, 0, 0, 127, 90, 0, 60], p: { [P.ATK]: 30, [P.DEC]: 90, [P.SUS]: 120, [P.REL]: 60 } },
  ],
  graphs: [
    { id: "sections", title: "SECTIONS", page: 1, wide: true, why: "which footages (16' 8' 4') the four sections stack and how bright each one's partials are, before the TONE" },
    { id: "tone", title: "TONE", page: 2, why: "how far the TONE's two poles darken the section mix, partial by partial" },
    { id: "ensemble", title: "ENSEMBLE", page: 2, why: "the three swaying delays that make one saw sound like many bows: SPD their speed, ENS how much of them you hear" },
    { id: "env", title: "SWELL", page: 0, color: "#E3CF5C", why: "the note's loudness over time: the ADSR times CRSC's slow crescendo (the ghost: without it)" },
  ],
  draw: { sections, tone, ensemble, env: swell },
};
