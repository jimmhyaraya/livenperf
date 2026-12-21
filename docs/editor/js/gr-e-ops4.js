// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// OPS4's pictures (eng_ops4.c): four sines, eight algorithms, op 4 with feedback, one INDEX for every modulator, shaped by
// the modulator envelope (MDEC: from the INDEX to a quarter of it). What a musician edits here is a routing, three ratios
// and how bright the strike is against how bright it holds; so: the ALGORITHM with its ratios, the SPECTRUM it makes
// (at the strike and held), the INDEX over time beside the loudness, and op 4's own wave under its FEEDBACK.
// (Ideas, not designs, from the 4-op editors' habits: the TX81Z / Reface DX algorithm chart with the ratio by each
// operator, the opsix's spectrum view, the DX-family "brightness decays faster than the level" teaching.)
import { P, FS, clamp, frac, timeMs, esyncMs, noteHz, NOTE16_C4 } from "./gr-core.js?v=65ce05a0";

const TAU = 2 * Math.PI, F0 = noteHz(NOTE16_C4);                          // C4, the pictures' note
const RAT = [0.5, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16], RN = [".5", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "14", "16"];
const MODK = (32768 * 2065) / 4294967296;                                // ops4_mod: Q15 x INDEX -> cycles (127: ~2 cycles)
const msTxt = (x) => (x < 1000 ? Math.round(x) + " MS" : Math.round(x / 100) / 10 + " S");
const ratios = (e) => [1, RAT[e[1] % 15], RAT[e[2] % 15], RAT[e[3] % 15]];

// ---- the voice as ops4_render plays it --------------------------------------------------------------------------------
// the INDEX: E4 x the modulator envelope (me 1 at the strike -> 0.25), FLT + SHP modulation, velocity (vel - 96) / 4
const idxOf = (e, m, me) => clamp(Math.trunc((e[4] * Math.round(me * 32768)) / 32768) + ((m.cutoff + m.shape - (64 << 8)) >> 8) +
  Math.trunc(((m.vel ?? 100) - 96) / 4), 0, 127);
// the modulator envelope (s[4] += ((1 << 22) - s[4]) * ENV_EXP[MDEC] each 32-sample block): 99 % of the way in MDEC
const meAt = (e, ms) => 0.25 + 0.75 * Math.exp((-4.6 * ms) / timeMs(e[5] & 127));
// n samples of the output at a fixed INDEX (the switch of ops4_render; op 4 with its two-sample feedback average)
function run(e, idx, n, warm = 400) {
  const alg = e[0] & 7, r = ratios(e), fb = e[6] & 127, out = new Float32Array(n), ph = [0, 0, 0, 0];
  const sn = (x) => Math.sin(TAU * x), md = (x, k) => x * k * MODK;
  let f1 = 0, f2 = 0;
  for (let i = 0; i < warm + n; i++) {
    let o1, o2, o3, s;
    const o4 = sn(ph[3] + md((f1 + f2) / 2, fb));
    f2 = f1; f1 = o4;
    switch (alg) {
      case 0: o3 = sn(ph[2] + md(o4, idx)); o2 = sn(ph[1] + md(o3, idx)); s = sn(ph[0] + md(o2, idx)); break;
      case 1: o3 = sn(ph[2]); o2 = sn(ph[1] + md((o3 + o4) / 2, idx)); s = sn(ph[0] + md(o2, idx)); break;
      case 2: o3 = sn(ph[2]); o2 = sn(ph[1] + md(o3, idx)); s = sn(ph[0] + md((o2 + o4) / 2, idx)); break;
      case 3: o3 = sn(ph[2] + md(o4, idx)); o2 = sn(ph[1]); s = sn(ph[0] + md((o2 + o3) / 2, idx)); break;
      case 4: o3 = sn(ph[2] + md(o4, idx)); o2 = sn(ph[1]); o1 = sn(ph[0] + md(o2, idx)); s = (o1 + o3) / 2; break;
      case 5: o3 = sn(ph[2] + md(o4, idx)); o2 = sn(ph[1] + md(o4, idx)); o1 = sn(ph[0] + md(o4, idx)); s = (o1 + o2 + o3) / 3; break;
      case 6: o3 = sn(ph[2] + md(o4, idx)); o2 = sn(ph[1]); o1 = sn(ph[0]); s = (o1 + o2 + o3) / 3; break;
      default: s = (sn(ph[0]) + sn(ph[1]) + sn(ph[2]) + o4) / 4;
    }
    for (let j = 0; j < 4; j++) ph[j] = frac(ph[j] + (r[j] * F0) / FS);
    if (i >= warm) out[i - warm] = s;
  }
  return out;
}
// the partials at every half harmonic (the ratios are all multiples of .5): k = 1..NK -> k x F0 / 2, amplitude 0..1
// (8 periods of F0 / 2, a Hann window, one Goertzel per partial)
const NK = 32;
function partials(e, idx) {
  const n = Math.round((8 * 2 * FS) / F0), y = run(e, idx, n), out = new Float32Array(NK);
  for (let i = 0; i < n; i++) y[i] *= 0.5 - 0.5 * Math.cos((TAU * i) / (n - 1));
  for (let k = 1; k <= NK; k++) {
    const w = (TAU * k * F0) / 2 / FS, c = 2 * Math.cos(w);
    let s1 = 0, s2 = 0;
    for (let i = 0; i < n; i++) { const s0 = y[i] + c * s1 - s2; s2 = s1; s1 = s0; }
    out[k - 1] = Math.sqrt(Math.max(0, s1 * s1 + s2 * s2 - c * s1 * s2)) / (n * 0.25);
  }
  return out;
}

// ---- the algorithms (ops4_render's switch): who modulates whom, the carriers -------------------------------------------
const ALG = [
  { mods: { 1: [2], 2: [3], 3: [4] }, car: [1] }, { mods: { 1: [2], 2: [3, 4] }, car: [1] }, { mods: { 1: [2, 4], 2: [3] }, car: [1] },
  { mods: { 1: [2, 3], 3: [4] }, car: [1] }, { mods: { 1: [2], 3: [4] }, car: [1, 3] }, { mods: { 1: [4], 2: [4], 3: [4] }, car: [1, 2, 3] },
  { mods: { 3: [4] }, car: [1, 2, 3] }, { mods: {}, car: [1, 2, 3, 4] }];
// carriers on the bottom row, each modulator above what it modulates (a shared one centred over all it feeds)
function layout(a) {
  const g = ALG[a & 7], pos = {}, seen = new Set();
  let col = 0;
  const place = (op, depth) => {
    seen.add(op);
    const ms = (g.mods[op] || []).filter((x) => !seen.has(x));
    ms.forEach((x) => place(x, depth + 1));
    const xs = ms.map((x) => pos[x].x);
    pos[op] = { x: xs.length ? xs.reduce((s, v) => s + v, 0) / xs.length : col++, y: depth };
  };
  if ((a & 7) === 5) { [1, 2, 3].forEach((c) => (pos[c] = { x: col++, y: 0 })); pos[4] = { x: 1, y: 1 }; }
  else g.car.forEach((c) => place(c, 0));
  return { g, pos, cols: col, rows: Math.max(...Object.values(pos).map((p) => p.y)) + 1 };
}

// ---- the pictures -----------------------------------------------------------------------------------------------------
// ALGORITHM: boxes (carriers filled), the routes down to the output bus, each operator's ratio by it, op 4's loop
function algPic(e) {
  const a = e[0] & 7, L = layout(a), rn = ["1", RN[e[1] % 15], RN[e[2] % 15], RN[e[3] % 15]], bh = 0.17, bw = 0.085;
  const cw = Math.min(0.24, 0.78 / L.cols), xl = 0.5 - (cw * L.cols) / 2;
  const step = L.rows > 1 ? Math.min(0.29, (0.92 - bh - 0.14) / (L.rows - 1)) : 0;
  const at = (op) => { const p = L.pos[op]; return { cx: xl + (p.x + 0.5) * cw, y0: 0.14 + p.y * step, y1: 0.14 + p.y * step + bh }; };
  const lines = [], boxes = [], labels = [];
  for (const [t, ms] of Object.entries(L.g.mods)) for (const mo of ms) {
    const A = at(mo), B = at(+t);
    lines.push({ pts: [[A.cx, A.y0], [B.cx, B.y1]] });
  }
  const cx = L.g.car.map((c) => at(c).cx);
  for (const c of L.g.car) { const b = at(c); lines.push({ pts: [[b.cx, b.y0], [b.cx, 0.04]] }); }
  lines.push({ pts: [[Math.min(...cx) - 0.02, 0.04], [Math.max(...cx) + 0.02, 0.04]] });          // the output
  for (let op = 1; op <= 4; op++) {
    const b = at(op), car = L.g.car.includes(op);
    boxes.push({ x0: b.cx - bw / 2, x1: b.cx + bw / 2, y0: b.y0, y1: b.y1, fill: car, text: String(op) });
    labels.push({ text: "×" + rn[op - 1], x: b.cx - bw / 2 - 0.012, y: (b.y0 + b.y1) / 2, align: "right", valign: "middle", color: car ? "line" : undefined });
  }
  {                                                                     // op 4's feedback: out of its right side and back on top
    const b = at(4), x = b.cx + bw / 2, d = 0.03, ym = (b.y0 + b.y1) / 2, yt = Math.min(0.99, b.y1 + 0.05);
    lines.push({ pts: [[x, ym], [x + d, ym], [x + d, yt], [b.cx, yt], [b.cx, b.y1]], ghost: !(e[6] & 127) });
  }
  return { lines, boxes, labels, label: `ALG ${a + 1} · ${L.g.car.length} OUT`, grid: { cols: 0, rows: 0 } };
}
// SPECTRUM: the partials at every half harmonic, in dB (0 .. -60): held (the INDEX at a quarter) as bars, the strike a line
const DBF = 60;
function specPic(e, m) {
  const i0 = idxOf(e, m, 1), i1 = idxOf(e, m, 0.25), S = partials(e, i0), H = partials(e, i1);
  let pk = 1e-6; for (const v of [...S, ...H]) pk = Math.max(pk, v);
  const lo = 0.1, hi = 0.8, yOf = (v) => lo + clamp(1 + (20 * Math.log10(Math.max(v / pk, 1e-9))) / DBF, 0, 1) * (hi - lo);
  const bars = [], w = 1 / NK, top = [], labels = [], half = [e[1], e[2], e[3]].some((x) => x % 15 === 0);
  for (let k = 0; k < NK; k++) {
    const x0 = k * w + w * (k & 1 ? 0.3 : 0.2), x1 = (k + 1) * w - w * (k & 1 ? 0.3 : 0.2);   // (half harmonics thinner)
    bars.push({ x0, x1, y0: lo, y1: Math.max(lo + 0.005, yOf(H[k])) });
    if (half || k & 1) top.push([(k + 0.5) * w, yOf(S[k])]);              // (no .5 ratio: only whole harmonics sound)
  }
  for (const h of [1, 2, 4, 8, 16]) labels.push({ text: String(h), x: (2 * h - 0.5) * w, y: 0.02, align: "center" });
  labels.push({ text: "STRIKE", x: 0.01, y: 1, valign: "top", color: "line" }, { text: "HOLD", x: 0.13, y: 1, valign: "top" });
  // the brightness, as the partials' centre of mass (in harmonics) held and at the strike
  const ctr = (A) => { let s = 0, t = 0; A.forEach((v, k) => { s += v * v * (k + 1) / 2; t += v * v; }); return t ? s / t : 1; };
  const sub = half && Math.max(S[0], H[0]) > pk * 0.05;
  return { lines: [{ pts: top }], bars, labels, label: `CENTRE ${ctr(S).toFixed(1)}→${ctr(H).toFixed(1)}${sub ? " · SUB" : ""}`, grid: { cols: 8, rows: 3 } };
}
// INDEX: the brightness over time (square-root time to 2 s or the decay), the loudness (ENV) faint behind it
function idxPic(e, m, ctx) {
  const p = ctx.p || [], tm = timeMs(e[5] & 127), sync = !!p[P.ESYNC], T = (v) => (sync ? esyncMs(v, ctx.bpm) : timeMs(v));
  const ta = T(p[P.ATK] | 0), td = T(p[P.DEC] | 0), sus = clamp((p[P.SUS] | 0) / 127, 0, 1);
  const span = clamp(Math.max(tm * 1.3, ta + td * 0.8, 200), 200, 4000), n = 100, I = [], A = [];
  const tOf = (u) => u * u * span, X = (t) => Math.sqrt(t / span);
  for (let i = 0; i <= n; i++) {
    const t = tOf(i / n), amp = t < ta ? t / ta : sus + (1 - sus) * Math.exp((-4.6 * (t - ta)) / td);
    I.push([i / n, 0.06 + (idxOf(e, m, meAt(e, t)) / 127) * 0.84]);
    A.push([i / n, 0.06 + amp * 0.84]);
  }
  const i0 = idxOf(e, m, 1), i1 = idxOf(e, m, 0.25), xm = Math.min(1, X(tm));
  return {
    lines: [{ pts: A, ghost: true }, { pts: [[0, 0.06 + (i1 / 127) * 0.84], [1, 0.06 + (i1 / 127) * 0.84]], ghost: true }, { pts: I, fill: "bottom" }],
    dots: [[0, I[0][1]], [xm, 0.06 + (idxOf(e, m, meAt(e, tm)) / 127) * 0.84]],
    marks: xm < 1 ? [xm] : [],
    labels: [{ text: "IDX", x: 0.02, y: 0.02, color: "line" }, { text: msTxt(span), x: 0.98, y: 0.02, align: "right" }],
    label: `IDX ${i0}→${i1} · ${msTxt(tm)}`, grid: { cols: 4, rows: 4 },
  };
}
// FEEDBACK: op 4 alone, two cycles: a sine at 0, a saw-like wave to ~20, then a buzz that turns to noise (the pure sine faint)
function fbPic(e) {
  const fb = e[6] & 127, per = FS / F0, n = Math.round(per * 2), y = new Float32Array(n + 1), s = new Float32Array(n + 1);
  let ph = 0, f1 = 0, f2 = 0;
  for (let i = -Math.round(per * 4); i <= n; i++) {
    const o = Math.sin(TAU * (ph + ((f1 + f2) / 2) * fb * MODK));
    f2 = f1; f1 = o;
    if (i >= 0) { y[i] = o; s[i] = Math.sin(TAU * ph); }
    ph = frac(ph + F0 / FS);
  }
  const pts = (a) => Array.from(a, (v, i) => [i / n, 0.5 + v * 0.42]);
  const alg = e[0] & 7, tone = fb < 4 ? "SINE" : fb <= 22 ? "SAW" : "BUZZ";
  return { lines: [{ pts: pts(s), ghost: true }, { pts: pts(y), fill: "mid" }], label: `OP4 FB ${fb} · ${tone}${alg === 7 ? " · OUT" : ""}`, grid: { cols: 4, rows: 2 } };
}

const ex = (name, e, a, d, s, r) => ({ name, e, p: { [P.ATK]: a, [P.DEC]: d, [P.SUS]: s, [P.REL]: r } });
export default {
  pages: ["OPS", "MOD"],
  defaults: [0, 1, 1, 1, 60, 60, 0, 0],
  examples: [
    ex("HOUSE BASS", [0, 1, 0, 1, 70, 28, 30, 0], 0, 55, 30, 18),
    ex("SLAP BASS", [3, 1, 3, 5, 85, 18, 24, 0], 0, 50, 30, 16),
    ex("FM EP", [4, 1, 1, 14, 85, 45, 0, 0], 0, 82, 40, 55),
    ex("FM BRASS", [1, 1, 1, 1, 60, 70, 20, 0], 20, 70, 90, 30),
    ex("TUBE BELL", [4, 6, 1, 13, 50, 90, 0, 0], 0, 100, 0, 90),
    ex("MUSIC BOX", [4, 4, 3, 9, 45, 75, 0, 0], 0, 90, 0, 75),
  ],
  graphs: [
    { id: "alg", title: "ALGORITHM", page: 1, h: 160, why: "which operator modulates which, which ones you hear, and each one's ratio to the note" },
    { id: "spec", title: "SPECTRUM", page: 1, h: 160, wide: true, why: "the partials the ratios and the routing make: the line at the strike, the bars where the INDEX holds" },
    { id: "idx", title: "INDEX", page: 2, why: "how bright the strike is and how fast MDEC dims it to a quarter, against the loudness (ENV, faint)" },
    { id: "fb", title: "FEEDBACK", page: 2, h: 88, why: "what op 4 itself feeds the others: a sine, a saw-like wave, then a buzz and noise as FB rises" },
  ],
  draw: { alg: (e) => algPic(e), spec: (e, m) => specPic(e, m), idx: (e, m, ctx) => idxPic(e, m, ctx), fb: (e) => fbPic(e) },
};
