// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// REZO's own pictures (eng_cuerpo.c, the 2.1 CUERPO: a SOURCE that excites a BODY that rings). What a musician has to
// see in a body-and-exciter instrument is not an oscillator and a filter, but four things:
//   MODES  (EDIT 1)  the body: where its partials sit against the harmonic series (a string's, a closed tube's odd
//                    ones, a bar's 2.76, a bell's minor third) and how loud each is in the body's own tables
//   RING   (EDIT 1)  the note in time: a strike dies away (DAMP, the highs first), a bow / breath / reed builds up and
//                    holds while the key is held, then the body rings on; the track's ENV over it (its REL cuts the ring)
//   EXCITE (EDIT 2)  the exciter's spectrum (BRIT: the mallet's hardness / the bow's brightness; TOUCH: soft and hard
//                    notes as ghosts; AIR: its noise floor) and, as bars, what each partial gets from it at POS
//   POS    (EDIT 2)  the body seen from the side: the shape the strike / pluck leaves at POS, the first modes' shapes
//                    faint, and the one it falls on a node of (a string plucked at 1/3 has no 3rd harmonic)
// The modes follow cuerpo_modes (ratios, levels, PHYS's Q law, the Q held down under a held source); a plucked or struck
// STRNG is PHYS's string (its loop's losses). Approximated: the modes' levels as magnitudes (no phases), a held source as
// its harmonics through the modes' band-passes, AIR's click and the breath as a flat floor.
import { P, FS, clamp, lerp, FREQS, freqX, noteHz, NOTE16_C4, fmtHz, timeMs, esyncMs } from "./gr-core.js?v=7bffa944";

const dB = (x) => 20 * Math.log10(Math.max(x, 1e-9));
const VEL = 100;                                                     // the velocity the pictures play
const hzOf = (m) => noteHz(m && m.pitch16 ? m.pitch16 : NOTE16_C4);
const sec = (s) => (s < 1 ? Math.round(s * 1000) + " MS" : s < 60 ? Math.round(s * 10) / 10 + " S" : "LONG");
const SRC = ["PLUCK", "STRKE", "BOW", "BLOW", "BUZZ"], BODY = ["STRNG", "PLATE", "TUBE", "BOX"];
const lp2 = (f, fc, q) => { const x = f / fc; return 1 / Math.hypot(1 - x * x, x / q); };     // the exciter's SVF low-pass
const bp = (f, fm, q) => { const x = f / fm; return x / Math.hypot(1 - x * x, x / q); };      // a mode's band-pass (peak q)

// ---- the firmware's tables (eng_cuerpo.c, Q12 / Q15 as plain numbers) -----------------------------------------------
const CB_RATIO = [[1, 2.7559, 5.4041, 8.9331, 13.34, 18.628, 24.795, 31.836, 39.763, 48.56, 58.252, 68.799],
  [1, 1.73, 2.3301, 3.9099, 4.1101, 5.3, 6.3, 6.71, 7.34, 8.89, 10, 11.3], [1, 1.19, 1.5, 2, 2.51, 2.66, 3.01, 4, 4.25, 5.36, 6, 6.6]];
const CB_LEVEL = [[32767, 21000, 13000, 8500, 5600, 3800, 2600, 1800, 1200, 900, 600, 400], [32767, 29000, 26000, 22000, 20000, 17000, 15000, 13000, 11000, 9500, 8000, 7000],
  [32767, 26000, 15000, 29000, 15000, 15000, 12000, 9000, 9000, 6000, 6000, 4000]];
const CB_BOXR = [[1, 1.9, 2.7, 3.9, 5.2, 6.8], [1, 1.3, 1.6, 2.1, 2.5, 3]], CB_BOXL = [32767, 24000, 20000, 14000, 10000, 7000];
const CB_QHELD = [120, 44, 160, 60];

// ---- PHYS's laws (phys_dsp.c), as REZO calls them ---------------------------------------------------------------------
// px_modal_q: the lowest mode's q per cycle (q = 1 + f q0) and the factor from one mode to the next
function modalQ(structure, b, d) {
  const bb = b * (1 - structure * 0.3) * (1 - d * 0.3);
  return { q0: 500 * Math.pow(2, d * 13.283), ql: bb * (2 - bb) * 0.85 + 0.15 };
}
const withAcc = (x, acc) => x + (acc / 4) * (1 - x);                  // b, d with the accent (px_string_block)
// px_string_block: STRC's dispersion stretches the partials; the loop's one-pole at f 2^((12 + 60 d^2 + 24 b) / 12),
// DAMP from 0.95 crossfading to no loss: harmonic n rings while the loop's gain at it holds, T60 = 6.91 / (f0 (-ln|H|))
function stringModes(f0, strc, b, d) {
  const nl = strc > 0.26 ? clamp((strc - 0.26) * 1.3514, 0, 1) : 0, B = 0.0022 * nl * nl;
  let dcut = Math.min(84, 12 + 60 * d * d + 24 * b), fc = f0 * Math.pow(2, dcut / 12), ti = 0;
  if (d >= 0.95) { ti = clamp((d - 0.95) * 20, 0, 1); fc += (0.4999 * FS - fc) * ti; }
  fc = Math.min(fc, 0.497 * FS);
  const out = [];
  for (let n = 1; n <= 40; n++) {
    const f = f0 * n * Math.sqrt(1 + B * n * n);
    if (f >= 0.49 * FS) break;
    const w = Math.tan((Math.PI * f) / FS) / Math.tan((Math.PI * fc) / FS), loss = Math.log(Math.hypot(1, w)) * (1 - ti * 0.97);
    const T = Math.min(60, 6.91 / (f0 * Math.max(loss, 1e-5)));
    out.push({ f, n, lvl: 1 / n, q: (Math.PI * f * T) / 6.91 });
  }
  return out;
}

// ---- the voice as cuerpo_render sets it up: the body's modes, where the source touches them, the exciter -----------
// modes: { f, r (ratio to the note), n (the partial's number), lvl (the body's own level x (1 - 2 f)), w (POS's weight,
// signed), q (as it plays: held down under a held source), qf (free: after the key), T (s, free) }
function voice(e, m, vel = VEL) {
  const src = ((e[0] % 5) + 5) % 5, body = ((e[1] % 4) + 4) % 4, held = src >= 2, kar = body === 0 && !held;
  const size = clamp(e[2], 0, 127), pos = clamp(e[5], 0, 127), touch = clamp(e[6], 0, 127), f0 = hzOf(m);
  let brit = clamp((e[4] * 516 + (m.cutoff || 0) * 2) / 65536, 0, 1), damp = (clamp(e[3], 0, 127) * 516) / 65536;
  if (!held) brit = clamp(brit + (touch * (vel - 80) * 8) / 65536, 0, 1);          // TOUCH: a hard note brighter
  let cut = Math.min(0.45 * FS, f0 * Math.pow(2, held ? 1 + 5 * brit : -1 + 7 * brit)), cq = 0.7;
  let modes = [], u0;
  if (kar) {                                                          // PHYS's string: STRC 0.25 .. 1 by SIZE
    const acc = clamp((touch * vel * 4) / 65536, 0, 1), b = withAcc(brit, acc);
    if (src === 0) { cut = Math.min(0.45 * FS, f0 * 4 * Math.pow(2, 6 * (b * (2 - b)) - 3)); cq = 0.5; }   // its own burst
    u0 = pos / 256;                                                   // the comb POS / 2 periods long: a pluck there
    modes = stringModes(f0, 0.25 + (size * 387) / 65536, b, withAcc(damp, acc)).map((md) => ({ ...md, r: md.f / f0,
      w: pos ? Math.sin(Math.PI * md.n * u0) : 1, qf: md.q, T: (6.91 * md.q) / (Math.PI * md.f) }));
  } else {
    let mi = 0, a = 0, mat = 0, bq = brit, str = 0.25, qcap = held ? CB_QHELD[body] : 0, bcap = 0;
    if (body === 1) { mi = size < 64 ? 0 : 1; a = ((size < 64 ? size : size - 64) * 1040) / 65536; mat = size < 64 ? (size * 1040) / 65536 : 1; damp *= 0.55 + 0.45 * mat; bq = brit * (0.5 + mat / 2); str = 1 - mat; }
    else if (body === 2) damp *= 0.85;
    else if (body === 3) { a = (size * 516) / 65536; damp *= 0.45; str = 1; bcap = 20 + damp * 128; qcap = qcap ? Math.min(qcap, bcap) : bcap; }
    const x = body === 0 ? 0.0025 + (pos * 16573645) / 4294967296 : (pos * 8454144) / 4294967296;
    u0 = body === 0 ? x : 2 * x;                                      // the string's point; a bar's place, end .. middle
    const { q0, ql } = modalQ(str, bq, damp), nmax = body === 3 ? 6 : 12;
    let q = q0;
    for (let i = 0; i < nmax; i++) {
      const n = i + 1;
      let r, lv, w = Math.cos(2 * Math.PI * x * i);
      if (body === 1) { r = lerp(CB_RATIO[mi][i], CB_RATIO[mi + 1][i], a); lv = lerp(CB_LEVEL[mi][i], CB_LEVEL[mi + 1][i], a) / 32768; }
      else if (body === 2) { r = n; lv = 1 / (n < 3 ? n : (n + 3) >> 1); if (!(n & 1)) lv *= (size * 516) / 65536; }
      else if (body === 3) { r = lerp(CB_BOXR[0][i], CB_BOXR[1][i], a); lv = CB_BOXL[i] / 32768; }
      else { r = n + (size * size * n * n * n) / 512 / 65536; lv = 1 / n; w = Math.sin(Math.PI * n * x); }
      const mf = (f0 * r) / FS;
      if (mf >= 0.499) break;
      const qq = 1 + mf * q, qf = bcap ? Math.min(qq, bcap) : qq;
      modes.push({ f: mf * FS, r, n: body === 0 || body === 2 ? n : i + 1, i, lvl: lv * (1 - 2 * mf), w, q: qcap ? Math.min(qq, qcap) : qq, qf, T: (6.91 * qf) / (Math.PI * mf * FS) });
      q *= ql;
    }
  }
  const top = Math.max(...modes.map((md) => md.lvl), 1e-9);
  modes = modes.filter((md) => md.lvl >= top / 256);                  // (cuerpo_modes: 48 dB under, not run)
  return { src, body, held, kar, size, pos, touch, air: clamp(e[7], 0, 127) / 127, f0, brit, cut, cq, u0, modes };
}

// what each mode gets at the start of a note: a pluck's burst / a strike's impulse through the low-pass, the mode's
// band-pass answering in proportion to its frequency; a held source: its harmonics through the modes (steady state)
const SRC_SHAPE = { 2: (h) => 1 / h, 3: (h) => (h & 1 ? 1 / (h * h) : 0) };
function heard(V) {
  if (!V.held) return V.modes.map((md) => Math.abs(md.lvl * md.w) * (V.kar ? md.n : md.r) * lp2(md.f, V.cut, V.cq));
  const duty = 0.5 - 0.375 * V.brit, sh = SRC_SHAPE[V.src] || ((h) => Math.abs(Math.sin(Math.PI * h * duty)) / h);
  const out = V.modes.map(() => 0), harm = [];
  for (let h = 1; h <= 48 && h * V.f0 < 0.45 * FS; h++) {
    const s = sh(h) * lp2(h * V.f0, V.cut, V.cq);
    let tot = 0;
    V.modes.forEach((md, k) => { const g = s * Math.abs(md.lvl * md.w) * bp(h * V.f0, md.f, md.q); out[k] += g; tot += g; });
    harm.push({ f: h * V.f0, a: tot });
  }
  out.harm = harm;
  return out;
}
const noiseFloor = (V) => (V.held ? (V.src === 3 ? 0.25 + V.air : V.air) * 0.3 : V.air * 0.3);   // AIR, the breath

// ---- the track's ENV (voice.c env_tick), as gr-core's picture draws it: the attack linear, the decay and the release
// exponential (99 % in their times), the key let go at `gate` s
function envAt(p, t, gate) {
  const tm = (v) => (p[P.ESYNC] ? esyncMs(v, 120) : timeMs(v)) / 1000;
  const ta = tm(p[P.ATK] | 0), td = tm(p[P.DEC] | 0), tr = tm(p[P.REL] | 0), sus = clamp((p[P.SUS] | 0) / 127, 0, 1);
  const on = (s) => (s < ta ? s / Math.max(ta, 1e-4) : sus + (1 - sus) * Math.exp((-4.6 * (s - ta)) / Math.max(td, 1e-4)));
  return t < gate ? on(t) : on(gate) * Math.exp((-4.6 * (t - gate)) / Math.max(tr, 1e-4));
}

// ---- the pictures ---------------------------------------------------------------------------------------------------
const R_LO = Math.log2(0.8), R_HI = Math.log2(48), rX = (r) => (Math.log2(r) - R_LO) / (R_HI - R_LO);
const MAT = (V) => V.body === 1 ? (V.size < 32 ? "WOOD" : V.size < 96 ? "METAL" : "BELL") : V.body === 2 ? (V.size < 24 ? "CLOSED" : V.size > 104 ? "OPEN" : "HALF") :
  V.body === 3 ? (V.size < 64 ? "SMALL" : "LARGE") : V.size < 16 ? "SOFT" : "STIFF";
const fmtR = (r) => (r < 10 ? (Math.round(r * 100) / 100).toString() : Math.round(r).toString());

// MODES: the body's partials on a ratio axis (1 = the note), the harmonic series behind them as faint ticks; each peak
// as high as the body's own level, as wide as its Q (a held source holds it down: wider)
function drawModes(e, m) {
  const V = voice(e, m), md = V.modes, top = Math.max(...md.map((x) => x.lvl), 1e-9), N = 360;
  const pk = md.map((x) => ({ x: rX(x.r), h: 0.05 + 0.82 * clamp((dB(x.lvl / top) + 40) / 40, 0.03, 1), w: Math.max(0.0035, 0.72 / x.q / (R_HI - R_LO)) }));
  const pts = [];
  for (let k = 0; k <= N; k++) {
    const x = k / N;
    let y = 0.03;
    for (const p of pk) { const d = (x - p.x) / p.w; y = Math.max(y, 0.03 + (p.h - 0.03) / (1 + d * d)); }
    pts.push([x, y]);
  }
  const bars = [];
  for (let n = 1; n <= 32; n++) { const x = rX(n); bars.push({ x0: x - 0.0015, x1: x + 0.0015, y0: 0, y1: n <= 8 || n % 4 === 0 ? 0.92 : 0.5, ghost: true }); }
  const labels = [];
  let lastX = -1, cnt = 0;
  md.slice(0, 6).forEach((x, k) => {                                  // the ratios that make the body's character
    if (cnt >= 3 || !k || pk[k].x - lastX < 0.075) return;
    if (V.body === 0) return;                                         // (a string's: its stretch reads in the peaks)
    labels.push({ text: fmtR(x.r), x: pk[k].x, y: Math.min(0.93, pk[k].h + 0.03), align: "center", valign: "bottom", color: "text" });
    lastX = pk[k].x; cnt++;
  });
  return { lines: [{ pts, fill: "bottom" }], bars, labels, marks: [rX(1)], grid: { cols: 0, rows: 4 },
    label: `${BODY[V.body]} · ${MAT(V)}${V.held ? " · HELD Q" : ""}` };
}

// RING: the note's level in dB over 6 s (square-root time), the key let go at 1 s; the main line the body as it rings
// (DAMP, BRIT: the highs die first), a ghost of it under the track's ENV when the ENV cuts it (a short REL)
const T_SPAN = 6, GATE = 1, DB_FLOOR = 60;
function drawRing(e, m, ctx) {
  const V = voice(e, m), L = heard(V), N = 200, p = (ctx && ctx.p) || [];
  const tau = 0.012, body = [], heardL = [];
  const at = (t) => {
    let s = 0;
    V.modes.forEach((md, k) => {
      let a;
      if (!V.held) a = L[k] * Math.exp((-6.91 * t) / md.T);
      else {
        const up = (s1) => (1 - Math.exp(-s1 / tau)) * (1 - Math.exp((-Math.PI * md.f * s1) / md.q));
        a = t < GATE ? L[k] * up(t) : L[k] * up(GATE) * Math.exp((-6.91 * (t - GATE)) / md.T);
      }
      s += a * a;
    });
    return Math.sqrt(s);
  };
  let pk = 1e-9;
  const ts = Array.from({ length: N + 1 }, (_, i) => T_SPAN * (i / N) * (i / N));
  for (const t of ts) { const b = at(t); body.push(b); pk = Math.max(pk, b); }
  ts.forEach((t, i) => heardL.push(body[i] * envAt(p, t, GATE)));
  const y = (a) => 0.04 + 0.86 * clamp((dB(a / pk) + DB_FLOOR) / DB_FLOOR, 0, 1);
  const line = (arr) => arr.map((a, i) => [Math.sqrt(ts[i] / T_SPAN), y(a)]);
  const main = line(body), cutL = line(heardL), lines = [];
  if (cutL.some((q, i) => Math.abs(q[1] - main[i][1]) > 0.02)) lines.push({ pts: cutL, ghost: true });
  lines.push({ pts: main, fill: "bottom" });
  const f1 = V.modes[0], gx = Math.sqrt(GATE / T_SPAN);
  return { lines, marks: [gx], grid: { cols: 0, rows: 3 },
    labels: [{ text: "OFF", x: gx + 0.015, y: 0.01, align: "left", valign: "bottom" }, { text: T_SPAN + " SEC", x: 0.99, y: 0.01, align: "right", valign: "bottom" }],
    label: `${SRC[V.src]} · RING ${f1 ? sec(f1.T) : "-"}` };
}

// EXCITE: the exciter on the frequency axis (its low-pass: BRIT; AIR's floor), soft and hard notes as ghosts (TOUCH),
// the ENV's peak as a ghost (ENV -> FLT); bars: what reaches each partial (a held source: its harmonics, steady)
const EX_LO = 48;
function exCurve(V) {
  const nf = noiseFloor(V), sh = V.held ? (V.src === 3 ? 2 : 1) : 0;
  return FREQS.map((f) => (sh ? Math.pow(f < V.f0 ? f / V.f0 : V.f0 / f, f < V.f0 ? 2 : sh) : 1) * lp2(f, V.cut, V.cq) + nf * (V.held ? lp2(f, V.cut, 0.7) : 1));
}
function drawExcite(e, m, ctx) {
  const V = voice(e, m), L = heard(V), cv = exCurve(V), p = (ctx && ctx.p) || [];
  const cTop = Math.max(...cv), y = (a, t) => 0.04 + 0.86 * clamp((dB(a / t) + EX_LO) / EX_LO, 0, 1);
  const lineOf = (c) => c.map((a, i) => [i / (FREQS.length - 1), y(a, cTop)]);
  const lines = [];
  if (!V.held && V.touch) for (const v of [40, 127]) lines.push({ pts: lineOf(exCurve(voice(e, m, v))), ghost: true });
  if (p[P.ED_FLT]) lines.push({ pts: lineOf(exCurve(voice(e, { ...m, cutoff: Math.trunc((32767 * p[P.ED_FLT]) / 128) }))), ghost: true });
  lines.push({ pts: lineOf(cv), fill: "bottom" });
  const list = V.held ? L.harm : V.modes.map((md, k) => ({ f: md.f, a: L[k] }));
  const bTop = Math.max(...list.map((b) => b.a), 1e-9), bars = [];
  for (const b of list) {
    if (b.f < 20 || b.f > 20000) continue;
    const x = freqX(b.f), h = y(b.a, bTop);
    if (h > 0.045) bars.push({ x0: x - 0.004, x1: x + 0.004, y0: 0, y1: h });
  }
  const tch = V.held ? (V.touch ? ` · PAD ${Math.round((V.touch * 100) / 127)}%` : " · VEL") : "";
  return { lines, bars, marks: [freqX(V.cut)], grid: { cols: 3, rows: 3, logX: true },
    label: `${SRC[V.src]} · ${fmtHz(V.cut)}${tch}${V.air ? " · AIR" : ""}` };
}

// POS: the body from the side, end (0) to end: a string's modes sin(n pi u), a bar's / a tube's / a box's as the
// firmware weighs them, cos(pi i u) (u 0 .. 1/2: the end .. the middle). The main line: the shape the excitation leaves
// (each mode by what it gets, over its ratio); faint: the first three modes; the dot: POS
function drawPos(e, m) {
  const V = voice(e, m), L = heard(V), str = V.body === 0, u0 = clamp(V.u0 || 0.01, 0.005, 0.5), N = 200;
  const phi = (md, u) => (str ? Math.sin(Math.PI * md.n * u) : Math.cos(Math.PI * md.i * u));
  const c = V.modes.map((md, k) => (V.held ? Math.abs(md.lvl) / md.r : (L[k] / Math.max(Math.abs(md.w), 1e-6)) / (md.r * md.r)) * phi(md, u0));
  const raw = Array.from({ length: N + 1 }, (_, j) => V.modes.reduce((s, md, k) => s + (str || md.i ? c[k] * phi(md, j / N) : 0), 0));
  const pk = Math.max(...raw.map(Math.abs), 1e-9), k = 0.4 / pk;
  const lines = [];
  for (const md of V.modes.filter((x) => (str ? x.n <= 3 : x.i >= 1 && x.i <= 3))) lines.push({ pts: Array.from({ length: N + 1 }, (_, j) => [j / N, 0.5 + 0.3 * phi(md, j / N)]), ghost: true });
  lines.push({ pts: raw.map((v, j) => [j / N, 0.5 + v * k]), fill: "mid" });
  const off = V.modes.slice(0, 8).find((md) => (str || md.i) && Math.abs(phi(md, u0)) < 0.12);
  const dy = 0.5 + raw[Math.round(u0 * N)] * k;
  return { lines, dots: [[u0, dy]], marks: [u0], grid: { cols: 4, rows: 2 },
    labels: [{ text: "END", x: 0.01, y: 0.02, align: "left" }, { text: "MID", x: 0.5, y: 0.02, align: "center" }],
    label: `POS ${Math.round(u0 * 200)}%${off ? ` · NO ${str ? "H" : "M"}${off.n}` : ""}` };
}

export default {
  pages: ["BODY", "TOUCH"],
  defaults: [0, 0, 0, 80, 70, 30, 40, 0],
  examples: [                                                          // CUERPO_PRESETS: their EDIT and ENV
    { name: "PSALTERY", e: [1, 0, 30, 100, 80, 20, 60, 20], p: { [P.ATK]: 0, [P.DEC]: 100, [P.SUS]: 127, [P.REL]: 70 } },
    { name: "BOWED STR", e: [2, 0, 4, 110, 60, 18, 0, 30], p: { [P.ATK]: 30, [P.DEC]: 90, [P.SUS]: 127, [P.REL]: 50 } },
    { name: "QUENA", e: [3, 2, 120, 100, 50, 10, 0, 40], p: { [P.ATK]: 20, [P.DEC]: 90, [P.SUS]: 127, [P.REL]: 30 } },
    { name: "BELL", e: [1, 1, 127, 118, 90, 10, 70, 10], p: { [P.ATK]: 0, [P.DEC]: 100, [P.SUS]: 127, [P.REL]: 110 } },
    { name: "SLIT DRUM", e: [1, 3, 50, 100, 50, 20, 70, 20], p: { [P.ATK]: 0, [P.DEC]: 100, [P.SUS]: 127, [P.REL]: 40 } },
    { name: "REED PIPE", e: [4, 2, 0, 100, 50, 8, 0, 10], p: { [P.ATK]: 10, [P.DEC]: 90, [P.SUS]: 127, [P.REL]: 24 } },
  ],
  graphs: [
    { id: "modes", title: "MODES", page: 1, wide: true, why: "where the body's partials sit against the harmonic series and how loud each is: string, plate, tube or box, by SIZE" },
    { id: "ring", title: "RING", page: 1, why: "the note in time: a strike dies away by DAMP, a bow or breath builds and holds, then rings on; the ENV over it" },
    { id: "excite", title: "EXCITE", page: 2, why: "the exciter's brightness, soft and hard notes, its noise, and what each partial gets from it" },
    { id: "pos", title: "POS", page: 2, why: "where the body is struck, plucked or bowed, and which partial that point silences" },
  ],
  draw: { modes: drawModes, ring: drawRing, excite: drawExcite, pos: drawPos },
  ghost: false,
};
