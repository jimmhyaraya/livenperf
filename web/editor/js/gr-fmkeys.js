// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// The pictures of the FM and keys engines: FM6 (eng_fm6.c, fm6_core.c), OPS4 (eng_ops4.c), TINE (eng_tine.c), CLAV
// (eng_clav.c). Each engine: { pages, defaults, examples, osc(e, m, ctx), filter(e, m, ctx), env? } (graphs.js). The FM
// pages draw the algorithm (boxes: modulators above what they modulate, the carriers filled on the bottom row with their
// number under them, a bracket on the right of the operator with feedback) beside the carrier's wave, computed by running
// the operators' sines at the sound's ratios, levels and feedback; the keys draw the struck string or tine as it sounds.
import { P, FS, clamp, frac, timeMs, cutoffHz, fmtHz, freqX, noise, noteHz, NOTE16_C4 } from "./gr-core.js";

const TAU = 2 * Math.PI, F0 = noteHz(NOTE16_C4), PER = FS / F0;            // C4, the pictures' note: 168.6 samples
const sc = (x) => Math.tanh(clamp(x, -2, 2));                              // dsp.c softclip (TANH_Q15: tanh, 2 at most)
const msTxt = (x) => (x < 1000 ? Math.round(x) + " MS" : Math.round(x / 100) / 10 + " S");

// ---- picture helpers: a wave or a curve in a part of the width ---------------------------------------------------------
// y samples (any length) -> n + 1 points, linear between them
function resample(src, n = 160) {
  const out = new Float32Array(n + 1), m = src.length - 1;
  for (let i = 0; i <= n; i++) { const u = (i / n) * m, j = Math.min(m - 1, Math.floor(u)), k = u - j; out[i] = src[j] * (1 - k) + src[j + 1] * k; }
  return out;
}
const peakOf = (...ys) => ys.reduce((a, y) => y.reduce((b, v) => Math.max(b, Math.abs(v)), a), 0.05);
// a wave (-1..1 around 0) between x0 and x1, scaled by k (0.44 / the loudest)
const waveIn = (ys, x0, x1, k, o = {}) => ({ pts: Array.from(ys, (v, i) => [x0 + ((x1 - x0) * i) / (ys.length - 1), clamp(0.5 + v * k, 0, 1)]), ...o });
// a curve 0..1 between x0 and x1 (filled to the bottom unless a ghost)
const curveIn = (ys, x0, x1, o = {}) => ({ pts: Array.from(ys, (v, i) => [x0 + ((x1 - x0) * i) / (ys.length - 1), 0.06 + clamp(v, 0, 1) * 0.84]), ...o });
const box = (x0, x1, y0, y1) => ({ pts: [[x0, y0], [x1, y0], [x1, y1], [x0, y1], [x0, y0]] });

// ---- FM algorithm diagrams --------------------------------------------------------------------------------------------
// FM6: the firmware's table (fm6_core.c FM6_ALG, msfa's), per operator, the sixth first: in bus (bits 4-5), out bus (0-1,
// 0 = the output: a carrier), 4 add into the bus, 0xc0 the feedback (fm6_core_render: only on an operator with both bits)
const FM6_ALG = [[0xc1, 0x11, 0x11, 0x14, 0x01, 0x14], [0x01, 0x11, 0x11, 0x14, 0xc1, 0x14], [0xc1, 0x11, 0x14, 0x01, 0x11, 0x14],
  [0xc1, 0x11, 0x94, 0x01, 0x11, 0x14], [0xc1, 0x14, 0x01, 0x14, 0x01, 0x14], [0xc1, 0x94, 0x01, 0x14, 0x01, 0x14],
  [0xc1, 0x11, 0x05, 0x14, 0x01, 0x14], [0x01, 0x11, 0xc5, 0x14, 0x01, 0x14], [0x01, 0x11, 0x05, 0x14, 0xc1, 0x14],
  [0x01, 0x05, 0x14, 0xc1, 0x11, 0x14], [0xc1, 0x05, 0x14, 0x01, 0x11, 0x14], [0x01, 0x05, 0x05, 0x14, 0xc1, 0x14],
  [0xc1, 0x05, 0x05, 0x14, 0x01, 0x14], [0xc1, 0x05, 0x11, 0x14, 0x01, 0x14], [0x01, 0x05, 0x11, 0x14, 0xc1, 0x14],
  [0xc1, 0x11, 0x02, 0x25, 0x05, 0x14], [0x01, 0x11, 0x02, 0x25, 0xc5, 0x14], [0x01, 0x11, 0x11, 0xc5, 0x05, 0x14],
  [0xc1, 0x14, 0x14, 0x01, 0x11, 0x14], [0x01, 0x05, 0x14, 0xc1, 0x14, 0x14], [0x01, 0x14, 0x14, 0xc1, 0x14, 0x14],
  [0xc1, 0x14, 0x14, 0x14, 0x01, 0x14], [0xc1, 0x14, 0x14, 0x01, 0x14, 0x04], [0xc1, 0x14, 0x14, 0x14, 0x04, 0x04],
  [0xc1, 0x14, 0x14, 0x04, 0x04, 0x04], [0xc1, 0x05, 0x14, 0x01, 0x14, 0x04], [0x01, 0x05, 0x14, 0xc1, 0x14, 0x04],
  [0x04, 0xc1, 0x11, 0x14, 0x01, 0x14], [0xc1, 0x14, 0x01, 0x14, 0x04, 0x04], [0x04, 0xc1, 0x11, 0x14, 0x04, 0x04],
  [0xc1, 0x14, 0x04, 0x04, 0x04, 0x04], [0xc4, 0x04, 0x04, 0x04, 0x04, 0x04]];
// walked in the table's order, a bus holds the operators written into it since the last one that did not add: those
// modulate the next one that reads it. -> { n, mods: { op: [ops] }, car: [ops], fb: op }  (ops numbered 1..6)
function fm6Graph(a) {
  const t = FM6_ALG[a & 31], bus = [[], [], []], mods = {}, car = [];
  let fb = null;
  t.forEach((f, k) => {
    const op = 6 - k, inb = (f >> 4) & 3, outb = f & 3;
    mods[op] = inb ? bus[inb].slice() : [];
    if ((f & 0xc0) === 0xc0) fb = op;
    if (!outb) car.push(op);
    else bus[outb] = f & 4 ? [...bus[outb], op] : [op];
  });
  return { n: 6, mods, car, fb };
}
// OPS4 (eng_ops4.c ops4_render's switch): its eight, op 4 with feedback
const OPS4_ALG = [
  { mods: { 1: [2], 2: [3], 3: [4] }, car: [1] }, { mods: { 1: [2], 2: [3, 4] }, car: [1] }, { mods: { 1: [2, 4], 2: [3] }, car: [1] },
  { mods: { 1: [2, 3], 3: [4] }, car: [1] }, { mods: { 1: [2], 3: [4] }, car: [1, 3] }, { mods: { 1: [4], 2: [4], 3: [4] }, car: [1, 2, 3] },
  { mods: { 3: [4] }, car: [1, 2, 3] }, { mods: {}, car: [1, 2, 3, 4] }];
const ops4Graph = (a) => ({ n: 4, ...OPS4_ALG[a & 7], fb: 4 });
// carriers on the bottom row, each modulator above what it modulates (a shared one above the first)
function layout(gr) {
  const pos = {}, seen = new Set();
  let col = 0;
  const place = (op, depth) => {
    seen.add(op);
    const ms = (gr.mods[op] || []).filter((m) => !seen.has(m));
    ms.forEach((m) => place(m, depth + 1));
    const xs = ms.map((m) => pos[m].x);
    pos[op] = { x: xs.length ? xs.reduce((a, b) => a + b, 0) / xs.length : col++, y: depth };
  };
  gr.car.slice().sort((a, b) => a - b).forEach((c) => place(c, 0));
  for (let op = 1; op <= gr.n; op++) if (!pos[op]) pos[op] = { x: col++, y: 0 };
  return { pos, cols: Math.max(1, col), rows: Math.max(...Object.values(pos).map((p) => p.y)) + 1 };
}
// the diagram between x0 and x1 as lines, bars and labels. (A label sits where it says only from y 0.5 up; lower ones go
// to the bottom edge: the modulators' rows are placed by their numbers' heights, the carriers' numbers under them)
const ROW_Y = { 1: [0], 2: [0, 0.75], 3: [0, 0.5, 1], 4: [0, 0.5, 0.75, 1] };
function diagram(gr, x0, x1) {
  const L = layout(gr), ry = ROW_Y[Math.min(4, L.rows)], cw = (x1 - x0) / L.cols, bw = Math.min(cw * 0.62, 0.075);
  const lines = [], bars = [], labels = [];
  const at = (op) => {
    const p = L.pos[op], r = Math.min(p.y, 3), cx = x0 + (p.x + 0.5) * cw;
    return r ? { cx, y0: ry[r] - 0.18, y1: ry[r] + 0.03, r, ly: ry[r] } : { cx, y0: 0.13, y1: 0.27, r: 0 };
  };
  for (const [t, ms] of Object.entries(gr.mods)) for (const m of ms) {
    const A = at(m), B = at(+t);
    lines.push({ pts: [[A.cx, A.y0], [B.cx, B.y1]] });
  }
  for (let op = 1; op <= gr.n; op++) {
    const b = at(op);
    if (b.r) { lines.push(box(b.cx - bw / 2, b.cx + bw / 2, b.y0, b.y1)); labels.push({ text: String(op), x: b.cx, y: b.ly, align: "center" }); }
    else { bars.push({ x0: b.cx - bw / 2, x1: b.cx + bw / 2, y0: b.y0, y1: b.y1 }); labels.push({ text: String(op), x: b.cx, y: 0.02, align: "center" }); }
  }
  if (gr.fb) {                                                    // the feedback: a bracket out of its right side and back
    const b = at(gr.fb), r = b.cx + bw / 2, d = Math.min(cw * 0.3, 0.03), lo = b.y0 + (b.y1 - b.y0) * 0.25, hi = b.y0 + (b.y1 - b.y0) * 0.75;
    lines.push({ pts: [[r, lo], [r + d, lo], [r + d, hi], [r, hi]] });
  }
  return { lines, bars, labels };
}

// ---- FM6 ----------------------------------------------------------------------------------------------------------------
// the factory patches F1..F8 (tools/gen_fm6_patches.py), OP1..OP6; the bank's (B1..B27) live in the unit's flash: the
// picture plays the init voice for them (an empty slot's)
const op = (o = {}) => ({ r: [99, 99, 99, 99], l: [99, 99, 99, 0], ol: 0, fc: 1, ff: 0, det: 7, mode: 0, kvs: 0, rs: 0, ...o });
const FM6_INIT = { name: "INIT VOICE", alg: 1, fb: 0, ops: [op({ ol: 99 }), op(), op(), op(), op(), op()] };
const FM6_PATCHES = [
  { name: "TINE EP", alg: 5, fb: 3, ops: [
    op({ r: [96, 25, 25, 67], l: [99, 75, 0, 0], ol: 98, kvs: 2, rs: 3 }), op({ r: [95, 50, 35, 78], l: [99, 75, 0, 0], ol: 58, kvs: 7, rs: 3 }),
    op({ r: [95, 20, 20, 50], l: [99, 95, 0, 0], ol: 90, kvs: 2, det: 8, rs: 2 }), op({ r: [97, 62, 40, 60], l: [99, 60, 0, 0], ol: 68, fc: 14, kvs: 6, rs: 3 }),
    op({ r: [95, 30, 20, 60], l: [99, 90, 0, 0], ol: 78, det: 6, kvs: 1 }), op({ r: [95, 40, 30, 60], l: [99, 80, 0, 0], ol: 52, kvs: 3 })] },
  { name: "GLASS BELL", alg: 5, fb: 0, ops: [
    op({ r: [99, 40, 25, 35], l: [99, 80, 0, 0], ol: 96, kvs: 1 }), op({ r: [99, 35, 25, 35], l: [99, 70, 0, 0], ol: 78, fc: 3, ff: 50, kvs: 3 }),
    op({ r: [99, 45, 30, 40], l: [99, 70, 0, 0], ol: 84, fc: 2, ff: 38, det: 9, kvs: 1 }), op({ r: [99, 50, 30, 40], l: [99, 60, 0, 0], ol: 70, fc: 5, kvs: 3 }),
    op({ r: [99, 60, 40, 45], l: [99, 50, 0, 0], ol: 78, fc: 5, ff: 40, det: 5 }), op({ r: [99, 60, 40, 45], l: [99, 50, 0, 0], ol: 60 })] },
  { name: "ROUND BASS", alg: 5, fb: 0, ops: [
    op({ r: [99, 40, 30, 75], l: [99, 85, 70, 0], ol: 99, kvs: 2 }), op({ r: [99, 60, 40, 75], l: [99, 72, 55, 0], ol: 80, kvs: 5 }),
    op({ r: [99, 55, 40, 75], l: [99, 70, 50, 0], ol: 80, det: 8, kvs: 1 }), op({ r: [99, 72, 50, 75], l: [99, 65, 40, 0], ol: 78, fc: 2, kvs: 6 }),
    op(), op()] },
  { name: "BRASS SECT", alg: 5, fb: 5, ops: [
    op({ r: [65, 50, 40, 60], l: [99, 92, 90, 0], ol: 98, kvs: 1 }), op({ r: [55, 50, 40, 60], l: [99, 88, 85, 0], ol: 80, kvs: 3 }),
    op({ r: [62, 50, 40, 60], l: [99, 92, 90, 0], ol: 92, det: 9, kvs: 1 }), op({ r: [50, 50, 40, 60], l: [99, 88, 85, 0], ol: 78, kvs: 3 }),
    op({ r: [62, 50, 40, 60], l: [99, 92, 90, 0], ol: 88, det: 5, kvs: 1 }), op({ r: [52, 50, 40, 60], l: [99, 85, 82, 0], ol: 72, kvs: 2 })] },
  { name: "SOFT PAD", alg: 5, fb: 2, ops: [
    op({ r: [40, 30, 40, 40], l: [99, 95, 90, 0], ol: 92, det: 5 }), op({ r: [35, 30, 40, 40], l: [85, 90, 80, 0], ol: 60, kvs: 1 }),
    op({ r: [40, 30, 40, 40], l: [99, 95, 90, 0], ol: 92, det: 10 }), op({ r: [30, 25, 40, 40], l: [80, 90, 85, 0], ol: 55, fc: 2, kvs: 1 }),
    op({ r: [38, 30, 40, 40], l: [99, 95, 90, 0], ol: 80, fc: 2 }), op({ r: [35, 30, 40, 40], l: [85, 90, 85, 0], ol: 50 })] },
  { name: "WOOD BARS", alg: 5, fb: 0, ops: [
    op({ r: [99, 52, 40, 55], l: [99, 0, 0, 0], ol: 99, kvs: 2, rs: 2 }), op({ r: [99, 75, 50, 60], l: [99, 0, 0, 0], ol: 70, fc: 4, kvs: 5, rs: 3 }),
    op({ r: [99, 70, 50, 60], l: [99, 0, 0, 0], ol: 72, fc: 4, kvs: 3, rs: 3 }), op({ r: [99, 80, 50, 60], l: [99, 0, 0, 0], ol: 45, kvs: 3, rs: 3 }),
    op(), op()] },
  { name: "DRAWBARS", alg: 32, fb: 0, ops: [
    op({ r: [99, 99, 99, 85], ol: 90 }), op({ r: [99, 99, 99, 85], ol: 84, fc: 0 }), op({ r: [99, 99, 99, 85], ol: 86, fc: 2 }),
    op({ r: [99, 99, 99, 85], ol: 76, fc: 3 }), op({ r: [99, 99, 99, 85], ol: 78, fc: 4 }), op({ r: [99, 99, 99, 85], ol: 72, fc: 1, ff: 50 })] },
  { name: "NYLON PICK", alg: 5, fb: 0, ops: [
    op({ r: [99, 45, 30, 60], l: [99, 60, 0, 0], ol: 98, kvs: 2, rs: 2 }), op({ r: [99, 70, 40, 60], l: [99, 40, 0, 0], ol: 76, fc: 3, kvs: 4, rs: 2 }),
    op({ r: [99, 60, 40, 60], l: [99, 30, 0, 0], ol: 74, fc: 2, det: 8, kvs: 2, rs: 2 }), op({ r: [99, 75, 40, 60], l: [99, 30, 0, 0], ol: 68, kvs: 3, rs: 2 }),
    op(), op()] },
];
const FM6_NSLOT = 8 + 27;
const slotName = (s) => (s < 8 ? "F" + (s + 1) : "B" + (s - 7));
const carriersOf = (alg) => FM6_ALG[alg & 31].map((f) => !(f & 3));      // by C index k (0 = OP6)

// eng_fm6.c fm6_sync: the patch through E0..E6. -> { name, alg 0..31, fb 0..7, ops (C order: k 0 = OP6), car[k], dt[k] (Q24) }
function fm6Eff(e) {
  const s = clamp(e[7], 0, FM6_NSLOT - 1), pt = s < 8 ? FM6_PATCHES[s] : FM6_INIT;
  const ops = pt.ops.slice().reverse().map((o) => ({ ...o, r: o.r.slice(), l: o.l.slice() }));
  const alg = e[0] >= 1 && e[0] <= 32 ? e[0] - 1 : pt.alg - 1, fb = clamp(pt.fb + e[1], 0, 7), car = carriersOf(alg);
  const meg = Math.trunc((clamp(e[4], -64, 63) * 40) / 64), step = Math.trunc((clamp(e[6], 0, 127) * (12 * 13981)) / 127);
  const SPREAD = [0, 1, -1, 2, -2, 3], dt = [0, 0, 0, 0, 0, 0];
  let n = 0;
  for (let k = 0; k < 6; k++) {
    const ki = 5 - k, o = ops[ki];                                    // OP1 first
    if (car[ki]) { dt[ki] = SPREAD[n++] * step; continue; }
    if (!o.mode) o.fc = clamp(o.fc + e[3], 0, 31);
    o.r = o.r.map((r) => clamp(r - meg, 0, 99));
    o.kvs = clamp(o.kvs + e[5], 0, 7);
  }
  return { name: slotName(s) + " " + (s < 8 ? pt.name : "BANK"), alg, fb, ops, car, dt, mlvl: clamp(e[2], -64, 63) };
}

// msfa's envelope (fm6_core.c fm6_env_*), a block (32 samples) a step, in its own integers
const LEVELLUT = [0, 5, 9, 13, 17, 20, 23, 25, 27, 29, 31, 33, 35, 37, 39, 41, 42, 43, 45, 46];
const scaleout = (ol) => (ol >= 20 ? 28 + ol : LEVELLUT[ol < 0 ? 0 : ol]);
const STATICS = [1764000, 1764000, 1411200, 1411200, 1190700, 1014300, 992250, 882000, 705600, 705600, 584325, 507150, 502740,
  441000, 418950, 352800, 308700, 286650, 253575, 220500, 220500, 176400, 145530, 145530, 125685, 110250, 110250,
  88200, 88200, 74970, 61740, 61740, 55125, 48510, 44100, 37485, 31311, 30870, 27562, 27562, 22050, 18522, 17640,
  15435, 14112, 13230, 11025, 9261, 9261, 7717, 6615, 6615, 5512, 5512, 4410, 3969, 3969, 3439, 2866, 2690, 2249,
  1984, 1896, 1808, 1411, 1367, 1234, 1146, 926, 837, 837, 705, 573, 573, 529, 441, 441];
function envAdvance(v, o, ix) {
  v.ix = ix;
  if (ix >= 4) return;
  const lv = o.l[ix];
  let a = ((scaleout(lv) >> 1) << 6) + v.outlevel - 4256;
  v.target = (a < 16 ? 16 : a) << 16;
  v.rising = v.target > v.level;
  const qrate = Math.min(63, ((o.r[ix] * 41) >> 6) + v.rscale);
  if (v.target === v.level || (ix === 0 && lv === 0)) {
    const sr = Math.min(99, o.r[ix] + v.rscale);
    v.statc = sr < 77 ? STATICS[sr] : 20 * (99 - sr);
    if (sr < 77 && ix === 0 && lv === 0) v.statc = Math.trunc(v.statc / 20);
  } else v.statc = 0;
  v.inc = (4 + (qrate & 3)) << (2 + 5 + (qrate >> 2));
}
function envGet(v, o) {
  if (v.statc) { v.statc -= 32; if (v.statc <= 0) { v.statc = 0; envAdvance(v, o, v.ix + 1); } }
  if ((v.ix < 3 || (v.ix < 4 && !v.down)) && !v.statc) {
    if (v.rising) {
      if (v.level < 1716 << 16) v.level = 1716 << 16;
      v.level += (((17 << 24) - v.level) >> 24) * v.inc;
      if (v.level >= v.target) { v.level = v.target; envAdvance(v, o, v.ix + 1); }
    } else {
      v.level -= v.inc;
      if (v.level <= v.target) { v.level = v.target; envAdvance(v, o, v.ix + 1); }
    }
  }
  return v.level;
}
const VELDATA = [0, 70, 86, 97, 106, 114, 121, 126, 132, 138, 142, 148, 152, 156, 160, 163, 166, 170, 173, 174, 178, 181, 184,
  186, 189, 190, 194, 196, 198, 200, 202, 205, 206, 209, 211, 214, 216, 218, 220, 222, 224, 225, 227, 229, 230,
  232, 233, 235, 237, 238, 240, 241, 242, 243, 244, 246, 246, 248, 249, 250, 251, 252, 253, 254];
const scaleVel = (vel, sens) => (((sens * (VELDATA[clamp(vel, 0, 127) >> 1] - 239) + 7) >> 3) * 16);
const LNP_FM6_KVS = 3;
// fm6_note_init at C4 (the keyboard level scaling is 0 there for every patch here: BP 39, depths 0)
function fm6Envs(eff, vel) {
  return eff.ops.map((o, k) => {
    let ol = Math.min(127, scaleout(o.ol)) << 5;
    ol += scaleVel(vel, eff.car[k] && o.kvs < LNP_FM6_KVS ? LNP_FM6_KVS : o.kvs);
    const v = { level: 0, outlevel: Math.max(0, ol), rscale: (o.rs * clamp(Math.trunc(60 / 3) - 7, 0, 31)) >> 3, down: true, ix: 0 };
    envAdvance(v, o, 0);
    return v;
  });
}
// level (Q24 log2) -> the operator's gain (fm6_exp2(level - 14 << 24): 1.0 = a full cycle of phase; full level 2.0)
const THRESH = 1120 / (1 << 24);
const gainOf = (lv) => { const g = Math.pow(2, clamp(lv, 0, 17 << 24) / (1 << 24) - 14); return g < THRESH ? 0 : g; };
// the operators' frequencies (Hz) at C4: ratio (coarse, fine, detune) or fixed; plus DTUN's spread (fm6_osc_base)
const DET60 = (() => { const lf = 50857777 + ((1 << 24) / 12 | 0) * 60; return Math.round(0.0209 * Math.exp(-0.396 * (lf / (1 << 24))) / 7 * lf); })();
function fm6Freqs(eff) {
  return eff.ops.map((o, k) => {
    if (o.mode) return Math.pow(2, (((4458616 * ((o.fc & 3) * 100 + (o.ff % 100))) >> 3) + (o.det > 7 ? 13457 * (o.det - 7) : 0)) / (1 << 24));
    const lf = DET60 * (o.det - 7) + (o.fc ? Math.log2(o.fc) : -1) * (1 << 24) + (o.ff ? Math.log2(1 + o.ff / 100) * (1 << 24) : 0) + eff.dt[k];
    return F0 * Math.pow(2, lf / (1 << 24));
  });
}
// the note held for `hold` s then let go until `total` s: at n + 1 times, each operator's gain (MLVL on the modulators)
function fm6Run(eff, { vel = 100, hold = 4, total = 4, n = 200, modlvl = 0 } = {}) {
  const envs = fm6Envs(eff, vel), blk = 32 / FS, nb = Math.ceil(total / blk), at = [], ml = (eff.mlvl * 24 + modlvl) << 16;
  let next = 0, up = false;
  for (let b = 0; b <= nb && next <= n; b++) {
    const t = b * blk;
    if (!up && t >= hold) { up = true; envs.forEach((v, k) => { v.down = false; envAdvance(v, eff.ops[k], 3); }); }
    const lv = envs.map((v, k) => envGet(v, eff.ops[k]) + (eff.car[k] ? 0 : ml));
    while (next <= n && (next / n) * total <= t + 1e-9) { at.push(lv.map(gainOf)); next++; }
  }
  while (at.length <= n) at.push(at[at.length - 1]);
  return at;
}
// what the carriers sum to: the ones a few Hz apart beat (DTUN, the operators' DET), the others add as powers
function fm6Amp(eff, freqs, gains, t) {
  let s = 0;
  for (let i = 0; i < 6; i++) if (eff.car[i] && gains[i]) for (let j = 0; j < 6; j++) if (eff.car[j] && gains[j]) {
    const df = freqs[i] - freqs[j];
    if (i === j) s += gains[i] * gains[j];
    else if (Math.abs(df) < 20) s += gains[i] * gains[j] * Math.cos(TAU * df * t);
  }
  return Math.sqrt(Math.max(0, s));
}
const fm6Mod = (eff, gains) => gains.reduce((a, g, k) => a + (eff.car[k] ? 0 : g), 0);
// fm6_core_render, a sample at a time: the six operators at fixed gains through the two buses, the feedback
function fm6Wave(eff, gains, fb, cycles = 2) {
  const t = FM6_ALG[eff.alg], fr = fm6Freqs(eff), ph = [0, 0, 0, 0, 0, 0], shift = fb ? 8 - fb : 16;
  const warm = Math.round(PER * 2), len = Math.round(PER * cycles), out = new Float32Array(len + 1);
  let y0 = 0, y1 = 0;
  for (let i = 0; i <= warm + len; i++) {
    const bus = [0, 0, 0], has = [false, false, false];
    for (let k = 0; k < 6; k++) {
      const f = t[k], inb = (f >> 4) & 3, outb = f & 3, g = gains[k];
      let add = !!(f & 4);
      if (g) {
        if (!has[outb]) add = false;
        let y;
        if (inb === 0 || !has[inb]) {
          if ((f & 0xc0) === 0xc0 && shift < 16) { const s = (y0 + y1) / Math.pow(2, shift + 1); y = g * Math.sin(TAU * (ph[k] + s)); y0 = y1; y1 = y; }
          else y = g * Math.sin(TAU * ph[k]);
        } else y = g * Math.sin(TAU * (ph[k] + bus[inb]));
        bus[outb] = add ? bus[outb] + y : y;
        has[outb] = true;
      } else if (!add) has[outb] = false;
      ph[k] = frac(ph[k] + fr[k] / FS);
    }
    if (i >= warm) out[i - warm] = has[0] ? bus[0] : 0;
  }
  return out;
}
const fm6Fb = (eff, m) => clamp(eff.fb + ((m.shape - (64 << 8)) >> 11), 0, 7);   // SHP moves the feedback
const fm6Modlvl = (m) => clamp(m.cutoff >> 8, -150, 150) * 16;                    // FLT moves MLVL (microsteps)
// the held part: as long as the carriers take to settle (or die away), 4 s at most
function fm6Span(eff) {
  const at = fm6Run(eff, { hold: 4, total: 4, n: 400 }), fr = fm6Freqs(eff), A = at.map((g, i) => fm6Amp(eff, fr, g, (i / 400) * 4));
  const pk = Math.max(...A, 1e-9), last = A.findIndex((a, i) => i > 4 && A.slice(i).every((b) => Math.abs(b - A[i]) < pk * 0.02 || b < pk * 0.01));
  return { span: clamp(last < 0 ? 4 : ((last + 8) / 400) * 4, 0.25, 4), at, A, pk, fr };
}

const FM6 = {
  pages: ["OPS", "PATCH"],
  defaults: [0, 0, 0, 0, 0, 0, 0, 0],
  ghost: false,                                         // (ownenv: the track's ENV moves nothing here)
  examples: [
    { name: "TINE EP", e: [0, 0, 0, 0, 0, 0, 0, 0], p: { [P.ATK]: 0, [P.DEC]: 0, [P.SUS]: 127, [P.REL]: 0 } },
    { name: "GLASS BELL", e: [0, 0, 0, 0, 0, 0, 0, 1], p: { [P.ATK]: 0, [P.DEC]: 0, [P.SUS]: 127, [P.REL]: 0 } },
    { name: "ROUND BASS", e: [0, 0, 0, 0, 0, 0, 0, 2], p: { [P.ATK]: 0, [P.DEC]: 0, [P.SUS]: 127, [P.REL]: 0 } },
    { name: "BRASS SECT", e: [0, 0, 0, 0, 0, 0, 0, 3], p: { [P.ATK]: 0, [P.DEC]: 0, [P.SUS]: 127, [P.REL]: 0 } },
    { name: "SOFT PAD", e: [0, 0, 0, 0, 0, 0, 30, 4], p: { [P.ATK]: 0, [P.DEC]: 0, [P.SUS]: 127, [P.REL]: 0 } },
    { name: "DRAWBARS", e: [0, 0, 0, 0, 0, 0, 0, 6], p: { [P.ATK]: 0, [P.DEC]: 0, [P.SUS]: 127, [P.REL]: 0 } },
  ],
  // OPS: the algorithm, and the carriers' wave at the note's loudest (the operators' envelopes there, ALG FB MLVL MRAT on it)
  osc(e, m) {
    const eff = fm6Eff(e), fb = fm6Fb(eff, m), { at, A } = fm6Span(eff);
    const ml = fm6Modlvl(m), top = A.indexOf(Math.max(...A)), g = ml ? fm6Run(eff, { modlvl: ml, n: 400 })[top] : at[top];
    const y = resample(fm6Wave(eff, g, fb), 400), d = diagram(fm6Graph(eff.alg), 0.01, 0.45);
    return { lines: [...d.lines, waveIn(y, 0.5, 1, 0.44 / peakOf(y), { fill: "mid" })], bars: d.bars, labels: d.labels,
      label: `ALG ${eff.alg + 1}${e[0] >= 1 && e[0] <= 32 ? "" : " PAT"} · FB ${fb}`, grid: { cols: 0, rows: 2 } };
  },
  // PATCH: the note held, as its operator envelopes play it: what is heard (filled: the carriers, DTUN's beating on them)
  // and the modulation over it (the line: the modulators' summed index, the brightness; faint: played softly, VMOD)
  filter(e, m) {
    const eff = fm6Eff(e), { span } = fm6Span(eff), n = 160, ml = fm6Modlvl(m), fr = fm6Freqs(eff);
    const hard = fm6Run(eff, { hold: span, total: span, n, modlvl: ml }), soft = fm6Run(eff, { vel: 40, hold: span, total: span, n, modlvl: ml });
    const A = hard.map((g, i) => fm6Amp(eff, fr, g, (i / n) * span)), pk = Math.max(...A, 1e-9);
    const M = hard.map((g) => fm6Mod(eff, g)), Ms = soft.map((g) => fm6Mod(eff, g));             // (1: a cycle of phase)
    return { lines: [curveIn(Ms, 0, 1, { ghost: true }), curveIn(A.map((a) => a / pk), 0, 1, { fill: "bottom" }), curveIn(M, 0, 1)],
      labels: [{ text: msTxt(span * 1000), x: 0.99, y: 0.86, align: "right" }],
      label: eff.name, grid: { cols: 8, rows: 4 } };
  },
  // the ENV panel: the track's ADSR does nothing here (ownenv); the carriers' own envelopes are the voice's: held, let go
  env(p) {
    const e = Array.from({ length: 8 }, (_, i) => p[P.E0 + i] | 0), eff = fm6Eff(e), { span } = fm6Span(eff);
    const hold = Math.min(span, 2.5), total = hold + 1.5, n = 200, at = fm6Run(eff, { hold, total, n });
    const A = at.map((g) => g.reduce((a, x, k) => a + (eff.car[k] ? x : 0), 0)), pk = Math.max(...A, 1e-9);   // (no beating)
    return { lines: [curveIn(A.map((a) => a / pk), 0, 1, { fill: "bottom" })], marks: [hold / total],
      labels: [{ text: "OFF", x: hold / total + 0.015, y: 0.86 }, { text: msTxt(total * 1000), x: 0.99, y: 0.86, align: "right" }],
      label: "OPERATOR ENV · ADSR OFF", grid: { cols: 8, rows: 4 } };
  },
};

// ---- OPS4: four sines, eight algorithms, op 4 with feedback, one INDEX shaped by the modulator envelope ----------------
const OP4_RAT = [0.5, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16], OP4_RN = [".5", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "14", "16"];
const OP4_K = (32768 * 2065) / 4294967296;                     // ops4_mod: a Q15 output x INDEX -> cycles (127: 2 cycles)
// ops4_render at a fixed INDEX: per sample, as the switch
function ops4Wave(e, idx, cycles = 2) {
  const alg = e[0] & 7, r = [1, OP4_RAT[e[1] % 15], OP4_RAT[e[2] % 15], OP4_RAT[e[3] % 15]], fb = e[6];
  const warm = Math.round(PER * 2), len = Math.round(PER * cycles), out = new Float32Array(len + 1), ph = [0, 0, 0, 0];
  const sn = (x) => Math.sin(TAU * x), md = (x, k) => x * k * OP4_K;
  let f1 = 0, f2 = 0;
  for (let i = 0; i <= warm + len; i++) {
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
// the INDEX as the voice plays it: E4 x the modulator envelope (1 -> 25 % over MDEC), velocity 100, FLT + SHP on it
const ops4Idx = (e, m, me) => clamp(Math.trunc((e[4] * Math.round(me * 32768)) / 32768) + ((m.cutoff + m.shape - (64 << 8)) >> 8) + Math.trunc((100 - 96) / 4), 0, 127);
const ops4Me = (e, t) => 0.25 + 0.75 * Math.exp((-4.6 * t * 1000) / timeMs(e[5] & 127));
const OPS4 = {
  pages: ["OPS", "MOD"],
  defaults: [0, 1, 1, 1, 60, 60, 0, 0],
  examples: [
    { name: "HOUSE BASS", e: [0, 1, 0, 1, 70, 28, 30, 0], p: { [P.ATK]: 0, [P.DEC]: 55, [P.SUS]: 30, [P.REL]: 18 } },
    { name: "SLAP BASS", e: [3, 1, 3, 5, 85, 18, 24, 0], p: { [P.ATK]: 0, [P.DEC]: 50, [P.SUS]: 30, [P.REL]: 16 } },
    { name: "FM EP", e: [4, 1, 1, 14, 85, 45, 0, 0], p: { [P.ATK]: 0, [P.DEC]: 82, [P.SUS]: 40, [P.REL]: 55 } },
    { name: "FM BRASS", e: [1, 1, 1, 1, 60, 70, 20, 0], p: { [P.ATK]: 20, [P.DEC]: 70, [P.SUS]: 90, [P.REL]: 30 } },
    { name: "TUBE BELL", e: [4, 6, 1, 13, 50, 90, 0, 0], p: { [P.ATK]: 0, [P.DEC]: 100, [P.SUS]: 0, [P.REL]: 90 } },
    { name: "MUSIC BOX", e: [4, 4, 3, 9, 45, 75, 0, 0], p: { [P.ATK]: 0, [P.DEC]: 90, [P.SUS]: 0, [P.REL]: 75 } },
  ],
  // OPS: the algorithm, and the wave at the strike (the INDEX in full: the modulator envelope at its start)
  osc(e, m) {
    const alg = e[0] & 7, idx = ops4Idx(e, m, 1), y = resample(ops4Wave(e, idx, 1), 400), d = diagram(ops4Graph(alg), 0.01, 0.45);
    return { lines: [...d.lines, waveIn(y, 0.5, 1, 0.44 / peakOf(y), { fill: "mid" })], bars: d.bars, labels: d.labels,
      label: `ALG ${alg + 1} · ${OP4_RN[e[1] % 15]}:${OP4_RN[e[2] % 15]}:${OP4_RN[e[3] % 15]}`, grid: { cols: 0, rows: 2 } };
  },
  // MOD: the INDEX over 1 s (time on a square-root scale), and the wave it settles to (faint: at the strike); FB in both
  filter(e, m) {
    const n = 120, I = Array.from({ length: n + 1 }, (_, i) => ops4Idx(e, m, ops4Me(e, (i / n) ** 2)) / 127);
    const i0 = ops4Idx(e, m, 1), i1 = ops4Idx(e, m, 0.25), a = resample(ops4Wave(e, i1, 1), 400), b = resample(ops4Wave(e, i0, 1), 400), k = 0.44 / peakOf(a, b);
    return { lines: [curveIn(I, 0, 0.42, { fill: "bottom" }), waveIn(b, 0.5, 1, k, { ghost: true }), waveIn(a, 0.5, 1, k, { fill: "mid" })],
      labels: [{ text: "IDX", x: 0.01, y: 0.02 }],
      label: `IDX ${i0}→${i1} · ${msTxt(timeMs(e[5] & 127))}${e[6] ? " · FB " + e[6] : ""}`, grid: { cols: 0, rows: 2 } };
  },
};

// ---- TINE: a struck tine or reed: the fundamental, the strike's partial, the pickup's drive and offset, TONE, TREMOLO ----
// tine_render from the strike (velocity 100), every sample: the tine, the partial's decay a block, softclip, the DC out, TONE
function tineRun(e, fromS, cycles = 2) {
  const wurl = e[0] & 1, br = wurl ? 3 : 7.25, bl = (e[1] * 200) / 32768, g = (4096 + ((e[2] * 100 * 3) >> 1)) / 4096;
  const off = wurl ? 0 : (e[7] * 90) / 32768, o0 = sc(off * g), tk = (4000 + e[6] * 225) / 32768;
  const dk = (32767 - Math.trunc(23800 / (20 + Math.trunc((e[3] * 46) / 10)))) / 32768;
  const start = Math.round(fromS * FS), len = Math.round(PER * cycles), out = new Float32Array(len + 1);
  let hp = 0, lp = 0, ep = 1;
  for (let i = 0; i <= start + len; i++) {
    if (i && !(i & 31)) ep *= dk;
    const x = 0.5 * Math.sin((TAU * i) / PER) + bl * ep * Math.sin((TAU * br * i) / PER);
    let y = sc((x + off) * g) - o0;
    hp += (y - hp) / 512; y -= hp;
    lp += (y - lp) * tk;
    if (i >= start) out[i - start] = lp;
  }
  return out;
}
// the tone held (the partial gone): its harmonics through the pickup (by phase) and TONE's one-pole, in dB to the first
function tineHarm(e, n = 8) {
  const wurl = e[0] & 1, g = (4096 + ((e[2] * 100 * 3) >> 1)) / 4096, off = wurl ? 0 : (e[7] * 90) / 32768, tk = (4000 + e[6] * 225) / 32768, N = 256;
  const y = Array.from({ length: N }, (_, i) => sc((0.5 * Math.sin((TAU * i) / N) + off) * g));
  const mag = [];
  for (let h = 1; h <= n; h++) {
    let re = 0, im = 0;
    for (let i = 0; i < N; i++) { re += y[i] * Math.cos((TAU * h * i) / N); im += y[i] * Math.sin((TAU * h * i) / N); }
    const w = (TAU * h * F0) / FS, H = tk / Math.hypot(1 - (1 - tk) * Math.cos(w), (1 - tk) * Math.sin(w));
    mag.push(Math.hypot(re, im) * H);
  }
  return mag.map((x) => 20 * Math.log10(Math.max(x, 1e-9) / mag[0]));
}
const TINE = {
  pages: ["TINE", "AMP"],
  defaults: [0, 60, 40, 40, 0, 60, 90, 60],
  examples: [
    { name: "STAGE EP", e: [0, 60, 40, 40, 0, 60, 90, 60], p: { [P.ATK]: 0, [P.DEC]: 112, [P.SUS]: 0, [P.REL]: 50 } },
    { name: "SUITCASE", e: [0, 50, 30, 50, 60, 64, 76, 50], p: { [P.ATK]: 0, [P.DEC]: 112, [P.SUS]: 0, [P.REL]: 56 } },
    { name: "BARK EP", e: [0, 70, 110, 30, 0, 60, 110, 90], p: { [P.ATK]: 0, [P.DEC]: 108, [P.SUS]: 0, [P.REL]: 44 } },
    { name: "BELL EP", e: [0, 120, 20, 90, 20, 50, 100, 30], p: { [P.ATK]: 0, [P.DEC]: 114, [P.SUS]: 0, [P.REL]: 60 } },
    { name: "REED EP", e: [1, 40, 70, 25, 70, 70, 84, 0], p: { [P.ATK]: 0, [P.DEC]: 104, [P.SUS]: 0, [P.REL]: 40 } },
    { name: "FUNKY REED", e: [1, 40, 100, 25, 0, 60, 100, 30], p: { [P.ATK]: 0, [P.DEC]: 104, [P.SUS]: 0, [P.REL]: 36 } },
  ],
  // TINE: the wave at the strike, with the bell's partial; faint: 150 ms on, the partial decayed by DEC
  osc(e) {
    const a = resample(tineRun(e, 0.002), 240), b = resample(tineRun(e, 0.15), 240), k = 0.44 / peakOf(a, b);
    const tau = 20 + Math.trunc((e[3] * 46) / 10);                     // the partial's time constant, ms (a block a step)
    return { lines: [waveIn(b, 0, 1, k, { ghost: true }), waveIn(a, 0, 1, k, { fill: "mid" })],
      label: `${e[0] & 1 ? "REED · BELL ×3" : "TINE · BELL ×7.25"} · ${tau} MS`, grid: { cols: 8, rows: 4 } };
  },
  // AMP: the tremolo over a second (TREM, RATE) and the held tone's harmonics (TONE's brightness, PICK's even ones)
  filter(e) {
    const d = (e[4] * 129) / 32768, hz = 1 + (e[5] * 9) / 127, n = 120;
    const tr = Array.from({ length: n + 1 }, (_, i) => 1 - d * (0.5 + 0.5 * Math.sin((TAU * hz * i) / n)));
    const hs = tineHarm(e), w = 0.5 / hs.length, bars = [], labels = [{ text: "TREM", x: 0.01, y: 0.02 }];
    hs.forEach((db, i) => {
      const x0 = 0.5 + i * w + w * 0.15, x1 = 0.5 + (i + 1) * w - w * 0.15, v = clamp(1 + db / 60, 0, 1);
      bars.push({ x0, x1, y0: 0.15, y1: 0.95, ghost: true }, { x0, x1, y0: 0.15, y1: 0.15 + v * 0.8 });
      labels.push({ text: String(i + 1), x: (x0 + x1) / 2, y: 0.02, align: "center" });
    });
    return { lines: [curveIn(tr, 0, 0.42, { fill: "bottom" })], bars, labels,
      label: e[4] ? `TREM ${Math.round((e[4] * 100) / 127)}% · ${Math.round(hz * 10) / 10} HZ` : "NO TREM", grid: { cols: 0, rows: 4 } };
  },
};

// ---- CLAV: two pickups on a struck string, a resonant low-pass closing after the strike, the tone switches, a drive ----
// clav_render from the strike (velocity vel): the pickups' pulses, the snap, the TSVF, the switch, the DC out, the drive
function clavCut(e, m, vel, br) {
  const tone = e[2] + Math.trunc((e[6] * vel) / 127) - Math.trunc(e[7] / 3);
  return clamp((32 << 8) + ((tone * Math.round(br * 32767)) >> 7) + m.cutoff, 0, 127 << 8);
}
const clavDk = (e) => (32767 - Math.trunc(((60 + e[7] * 4) * 128) / (8 + e[3]))) / 32768;   // the brightness, a block
const pulseAt = (ph, pw) => (2 * frac(ph) - 1 - (2 * frac(ph + pw) - 1)) / 2;
function clavRun(e, m, fromS, cycles = 2, vel = 100) {
  const pk = e[0] & 3, fs = e[1] & 3, drv = (4096 + e[5] * 80) / 4096, dk = clavDk(e), k = (8192 - Math.trunc((40 * 7600) / 127)) / 4096;
  const start = Math.round(fromS * FS), len = Math.round(PER * cycles), out = new Float32Array(len + 1), rn = noise(5);
  let ic1 = 0, ic2 = 0, tl = 0, hp = 0, br = 1, sn = (e[4] * vel * 2) / 32768, a1 = 0, a2 = 0, a3 = 0;
  const coef = () => { const g = Math.tan((Math.PI * Math.min(cutoffHz(clavCut(e, m, vel, br)), 0.45 * FS)) / FS); a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2; };
  coef();
  for (let i = 0; i <= start + len; i++) {
    if (i && !(i & 31)) { br *= dk; coef(); }
    const ph = i / PER, nk = pulseAt(ph, 1 / 3), bd = pulseAt(ph, 0x14000000 / 4294967296);
    let s = pk === 0 ? nk : pk === 1 ? 2 * bd : pk === 2 ? (nk + 2 * bd) / 2 : nk - 2 * bd;
    if (sn > 0) { s += rn() * 0.5 * sn; sn -= sn / 64 + 1 / 32768; }
    const v3 = s / 2 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
    let y = v2;
    tl += (y - tl) / (fs === 3 ? 4 : 16);
    y = fs === 0 ? y - tl + tl / 4 : fs === 1 ? y - tl / 2 : fs === 2 ? y : tl;
    hp += (y - hp) / 512; y -= hp;
    if (i >= start) out[i - start] = sc(y * drv);
  }
  return out;
}
const CLAV_PK = ["NECK", "BRDG", "BOTH", "B-N"], CLAV_F = ["BRIL", "TREB", "MED", "SOFT"];
const CLAV = {
  pages: ["STRING", "TONE"],
  defaults: [0, 1, 90, 50, 60, 20, 40, 0],
  examples: [
    { name: "FUNK CLAV", e: [0, 1, 90, 50, 60, 20, 40, 0], p: { [P.ATK]: 0, [P.DEC]: 86, [P.SUS]: 40, [P.REL]: 14 } },
    { name: "BRDG CLAV", e: [1, 0, 100, 40, 70, 30, 30, 0], p: { [P.ATK]: 0, [P.DEC]: 80, [P.SUS]: 30, [P.REL]: 12 } },
    { name: "QUACK CLAV", e: [3, 2, 96, 60, 50, 40, 50, 0], p: { [P.ATK]: 0, [P.DEC]: 84, [P.SUS]: 40, [P.REL]: 14 } },
    { name: "MUTED CLAV", e: [2, 3, 70, 30, 40, 10, 40, 90], p: { [P.ATK]: 0, [P.DEC]: 60, [P.SUS]: 0, [P.REL]: 8 } },
    { name: "DIRTY CLAV", e: [1, 0, 110, 40, 80, 100, 40, 0], p: { [P.ATK]: 0, [P.DEC]: 80, [P.SUS]: 30, [P.REL]: 12 } },
    { name: "CLAV BASS", e: [0, 2, 70, 40, 50, 30, 40, 30], p: { [P.ATK]: 0, [P.DEC]: 70, [P.SUS]: 30, [P.REL]: 12 } },
  ],
  // STRING: the wave just after the strike; faint: 200 ms on, the brightness faded by DEC
  osc(e, m) {
    const a = resample(clavRun(e, m, 0.01), 240), b = resample(clavRun(e, m, 0.2), 240), k = 0.44 / peakOf(a, b);
    return { lines: [waveIn(b, 0, 1, k, { ghost: true }), waveIn(a, 0, 1, k, { fill: "mid" })],
      label: `${CLAV_PK[e[0] & 3]} · ${CLAV_F[e[1] & 3]} · ${fmtHz(cutoffHz(clavCut(e, m, 100, 1)))}`, grid: { cols: 8, rows: 4 } };
  },
  // TONE: the cutoff closing over 600 ms (played at 100; faint: at 40, VELS), and the strike's first cycles (SNAP, DRV)
  filter(e, m) {
    const n = 120, dk = clavDk(e), blocks = (0.6 * FS) / 32;
    const cv = (vel) => Array.from({ length: n + 1 }, (_, i) => (freqX(cutoffHz(clavCut(e, m, vel, Math.pow(dk, (i / n) * blocks)))) - 0.08) / 0.84);
    const w = resample(clavRun(e, m, 0, 3), 240), tau = (-32 / FS / Math.log(dk)) * 1000;
    return { lines: [curveIn(cv(40), 0, 0.42, { ghost: true }), curveIn(cv(100), 0, 0.42, { fill: "bottom" }), waveIn(w, 0.5, 1, 0.44 / peakOf(w), { fill: "mid" })],
      labels: [{ text: "CUT", x: 0.01, y: 0.02 }],
      label: `${fmtHz(cutoffHz(clavCut(e, m, 100, 1)))} · ${msTxt(tau)}`, grid: { cols: 0, rows: 2 } };
  },
};

export const FMKEYS = { FM6, OPS4, TINE, CLAV };
