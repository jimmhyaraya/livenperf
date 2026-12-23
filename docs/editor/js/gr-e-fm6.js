// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA. GPL only: it imports fm6.js (GPL), so the dual licence of the other pictures does not apply here.
// FM6's own pictures (eng_fm6.c, fm6_core.c: msfa's six operators). The sound is the patch (PTCH: F1..F8 the factory
// voices of fm6.js, B1..B27 the unit's bank when the editor has read it) through the eight macros. What an FM
// musician needs to see, as the classic 6-op editors show it (the algorithm's boxes, each operator's envelope and ratio)
// plus what they do not and FM hides: the wave and the spectrum it makes, and how loudness and brightness move in a note.
//   OPS   (ALG FB MLVL MRAT): ALGORITHM, WAVE, SPECTRUM
//   PATCH (MEG VMOD DTUN PTCH): OPERATORS (each one's envelope and ratio), NOTE (loudness, brightness, soft vs hard)
// The track's ADSR does nothing here (engine_t.ownenv): its ENV picture is hidden; the LFO stays (FLT -> MLVL, SHP -> FB).
// Modelled: the algorithms' buses, feedback, the operators' msfa envelopes (rates, levels, rate and level key scaling,
// velocity with LIVEnPERF's carrier floor), ratios / fixed / detune, the macros as fm6_sync applies them, DTUN's beating.
// Simplified: the pitch envelope and the patch's own LFO are left out; the note is C4 (plus the patch's TRANSPOSE).
import { P, FS, clamp, frac, noteHz, NOTE16_C4 } from "./gr-core.js?v=bcff4bda";
import { FM6 as V } from "./fm6.js?v=bcff4bda";

const TAU = 2 * Math.PI, NOTE = NOTE16_C4 / 16;
const msTxt = (x) => (x < 1000 ? Math.round(x) + " MS" : Math.round(x / 100) / 10 + " S");
// voice byte offsets in an operator (fm6_core.c FP_*)
const R1 = 0, L1 = 4, BP = 8, LD = 9, RD = 10, LC = 11, RC = 12, RS = 13, KVS = 15, OL = 16, MODE = 17, FC = 18, FF = 19, DET = 20;

// ---- the algorithm (fm6_core.c FM6_ALG: per operator, the sixth first: in bus, out bus, add, 0xc0 feedback) ----------
const ALG = V.ALG;
const carriersOf = (a) => ALG[a & 31].map((f) => !(f & 3));                 // by C index k (0 = OP6)
// who modulates whom, walked as fm6_core_render: a bus holds what was written to it since the last write that did not add
function graphOf(a) {
  const bus = [[], [], []], mods = {}, car = [];
  let fb = null;
  ALG[a & 31].forEach((f, k) => {
    const op = 6 - k, inb = (f >> 4) & 3, outb = f & 3;
    mods[op] = inb ? bus[inb].slice() : [];
    if ((f & 0xc0) === 0xc0) fb = op;
    if (!outb) car.push(op);
    else bus[outb] = f & 4 ? [...bus[outb], op] : [op];
  });
  return { mods, car, fb };
}
// carriers on the bottom row, each modulator above what it modulates, as the unit draws it (lnp_pages.c lnp_alg_draw, the
// DX7 diagrams' rule): the parent of an operator is the lowest-numbered one it feeds, the row the longest way down to a
// carrier, the children left to right from the lowest number, a parent over the middle of its children
function layout(gr) {
  const ops = [1, 2, 3, 4, 5, 6], tg = {}, dep = {}, par = {}, cx = {}, ord = [], st = [];
  let nl = 0;
  for (const o of ops) tg[o] = ops.filter((t) => (gr.mods[t] || []).includes(o));        // whom o modulates
  for (const o of ops) {                                   // (a target always has a lower number: done before)
    dep[o] = tg[o].reduce((d, t) => Math.max(d, dep[t] + 1), 0);
    par[o] = tg[o].length ? Math.min(...tg[o]) : 0;
  }
  for (let o = 6; o >= 1; o--) if (!par[o]) st.push(o);
  while (st.length) {
    const o = st.pop();
    ord.push(o);
    for (let c = 6; c >= 1; c--) if (par[c] === o) st.push(c);
  }
  for (const o of ord) if (!ops.some((c) => par[c] === o)) cx[o] = nl++ * 2;
  for (let i = ord.length - 1; i >= 0; i--) {
    const o = ord[i], ch = ops.filter((c) => par[c] === o).map((c) => cx[c]);
    if (ch.length) cx[o] = Math.floor((Math.min(...ch) + Math.max(...ch)) / 2);   // (half columns, as the unit)
  }
  const pos = {};
  for (const o of ops) pos[o] = { x: cx[o] / 2, y: dep[o] };
  return { pos, cols: Math.max(1, nl), rows: Math.max(...ops.map((o) => dep[o])) + 1 };
}

// ---- the patch through the macros (eng_fm6.c fm6_slot_get + fm6_sync) ----------------------------------------------
const NSLOT = 8 + 27 + 8, FAC = (s) => s < 8 || s >= 35, SLOT = (s) => (s < 8 ? "F" + (s + 1) : s < 35 ? "B" + (s - 7) : "F" + (s - 26));   // (F9..F16: 2.6)
export const voiceFb = (s, data) => voiceOf(clamp(s | 0, 0, NSLOT - 1), data).v[135];
// the voice at a place of PTCH, as the pictures' header says it: "F2 GLASS BELL", "B3 EMPTY"
export const voiceName = (s, data) => { const { v, note } = voiceOf(clamp(s | 0, 0, NSLOT - 1), data); return (SLOT(s) + (note || " " + V.name(v))).trim(); };
function voiceOf(s, data) {
  if (FAC(s)) return { v: V.factory(s), note: "" };
  const bank = data && data.fm6Bank, pk = bank && bank[s - 8];
  if (pk) return { v: V.unpack(pk), note: "" };
  return { v: V.init(), note: bank && bank.length ? " EMPTY" : " NOT READ" };   // (the unit plays the init voice when empty)
}
function effOf(e, data) {
  const s = clamp(e[7] | 0, 0, NSLOT - 1), { v, note } = voiceOf(s, data);
  const ops = Array.from({ length: 6 }, (_, k) => Array.from(v.slice(k * 21, k * 21 + 21)));   // C order: k 0 = OP6
  const alg = e[0] >= 1 && e[0] <= 32 ? e[0] - 1 : v[134] & 31, fb = clamp(v[135] + (e[1] | 0), 0, 7), car = carriersOf(alg);
  const meg = Math.trunc((clamp(e[4], -64, 63) * 40) / 64), step = Math.trunc((clamp(e[6], 0, 127) * (12 * 13981)) / 127);
  const SPREAD = [0, 1, -1, 2, -2, 3], dt = [0, 0, 0, 0, 0, 0];
  let n = 0;
  for (let i = 0; i < 6; i++) {
    const k = 5 - i, o = ops[k];                                         // OP1 first: the carriers in their order
    if (car[k]) { dt[k] = SPREAD[n++] * step; continue; }
    if (!o[MODE]) o[FC] = clamp(o[FC] + (e[3] | 0), 0, 31);
    for (let j = 0; j < 4; j++) o[R1 + j] = clamp(o[R1 + j] - meg, 0, 99);
    o[KVS] = clamp(o[KVS] + (e[5] | 0), 0, 7);
  }
  const nm = FAC(s) || !note ? V.name(v) : "";
  return { slot: SLOT(s), name: (SLOT(s) + note + (nm ? " " + nm : "")).trim(), alg, fb, ops, car, dt,
    mlvl: clamp(e[2] | 0, -64, 63), note: clamp(NOTE + v[144] - 24, 0, 127) };
}

// ---- msfa's envelope (fm6_core.c fm6_env_*), one step a block of 32 samples, in its own integers ---------------------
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
  const lv = o[L1 + ix], a = ((scaleout(lv) >> 1) << 6) + v.outlevel - 4256;
  v.target = (a < 16 ? 16 : a) << 16;
  v.rising = v.target > v.level;
  const qrate = Math.min(63, ((o[R1 + ix] * 41) >> 6) + v.rscale);
  if (v.target === v.level || (ix === 0 && lv === 0)) {
    const sr = Math.min(99, o[R1 + ix] + v.rscale);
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
      v.level += (((17 << 24) - v.level) / (1 << 24) | 0) * v.inc;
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
const EXPSCALE = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 14, 16, 19, 23, 27, 33, 39, 47, 56, 66, 80, 94, 110, 126, 142, 158, 174, 190, 206, 222, 238, 250];
const scaleVel = (vel, sens) => ((sens * (VELDATA[clamp(vel, 0, 127) >> 1] - 239) + 7) >> 3) * 16;
const scaleCurve = (g, depth, curve) => { const s = curve === 0 || curve === 3 ? (g * depth * 329) >> 12 : (EXPSCALE[Math.min(32, g)] * depth * 329) >> 15; return curve < 2 ? -s : s; };
const scaleLevel = (note, o) => { const off = note - o[BP] - 17; return off >= 0 ? scaleCurve(((off + 1) / 3) | 0, o[RD], o[RC]) : scaleCurve((-(off - 1) / 3) | 0, o[LD], o[LC]); };
const LNP_FM6_KVS = 3;                                                     // (the FM-1's; the SMK-37 build has 5)
function envsOf(eff, vel) {                                                // fm6_note_init
  return eff.ops.map((o, k) => {
    let ol = Math.min(127, scaleout(o[OL]) + scaleLevel(eff.note, o)) << 5;
    ol += scaleVel(vel, eff.car[k] && o[KVS] < LNP_FM6_KVS ? LNP_FM6_KVS : o[KVS]);
    const v = { level: 0, outlevel: Math.max(0, ol), rscale: (o[RS] * clamp(((eff.note / 3) | 0) - 7, 0, 31)) >> 3, down: true, ix: 0 };
    envAdvance(v, o, 0);
    return v;
  });
}
// level (Q24 log2) -> gain (fm6_exp2(level - 14 << 24)): in cycles of phase it adds to what it modulates; full 2.0
const THRESH = 1120 / (1 << 24);
const gainOf = (lv) => { const g = Math.pow(2, clamp(lv, 0, 17 << 24) / (1 << 24) - 14); return g < THRESH ? 0 : g; };
// the operators' frequencies (Hz): ratio (coarse, fine, detune) on the note, or fixed; plus DTUN's spread (fm6_osc_base)
function freqsOf(eff) {
  const lf0 = 50857777 + ((1 << 24) / 12) * eff.note, det = 0.0209 * Math.exp(-0.396 * (lf0 / (1 << 24))) / 7 * lf0, f0 = noteHz(eff.note * 16);
  return eff.ops.map((o, k) => {
    if (o[MODE]) return Math.pow(2, (((4458616 * ((o[FC] & 3) * 100 + (o[FF] % 100))) >> 3) + (o[DET] > 7 ? 13457 * (o[DET] - 7) : 0)) / (1 << 24));
    const lf = det * (o[DET] - 7) + (o[FC] ? Math.log2(o[FC]) : -1) * (1 << 24) + (o[FF] ? Math.log2(1 + (o[FF] % 100) / 100) * (1 << 24) : 0) + eff.dt[k];
    return f0 * Math.pow(2, lf / (1 << 24));
  });
}
const ratioTxt = (o) => {
  if (o[MODE]) { const hz = Math.pow(10, (o[FC] & 3) + (o[FF] % 100) / 100); return hz >= 1000 ? Math.round(hz / 100) / 10 + "K" : String(Math.round(hz)); }
  const r = (o[FC] ? o[FC] : 0.5) * (1 + (o[FF] % 100) / 100);
  return r < 1 ? String(Math.round(r * 100) / 100) : r >= 10 || Math.abs(r - Math.round(r)) < 0.05 ? String(Math.round(r)) : r.toFixed(1);
};
// the note held `hold` s then let go until `total` s: at n + 1 times, each operator's gain (MLVL and FLT on the modulators)
function run(eff, { vel = 100, hold = 4, total = 4, n = 200, modlvl = 0 } = {}) {
  const envs = envsOf(eff, vel), blk = 32 / FS, nb = Math.ceil(total / blk), at = [], ml = (eff.mlvl * 24 + modlvl) * 65536;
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
// what the carriers sum to: those a few Hz apart beat (DTUN, DET), the others add as powers
function ampOf(eff, fr, g, t) {
  let s = 0;
  for (let i = 0; i < 6; i++) if (eff.car[i] && g[i]) for (let j = 0; j < 6; j++) if (eff.car[j] && g[j]) {
    if (i === j) s += g[i] * g[j];
    else if (Math.abs(fr[i] - fr[j]) < 20) s += g[i] * g[j] * Math.cos(TAU * (fr[i] - fr[j]) * t);
  }
  return Math.sqrt(Math.max(0, s));
}
const brightOf = (eff, g) => 1 - Math.exp(-2 * g.reduce((a, x, k) => a + (eff.car[k] ? 0 : x), 0));   // the modulators' summed index
// fm6_core_render a sample at a time, the gains held: the six through the two buses and the feedback
function render(eff, fr, gains, fb, len, warm) {
  const t = ALG[eff.alg], ph = [0, 0, 0, 0, 0, 0], shift = fb ? 8 - fb : 16, out = new Float32Array(len);
  let y0 = 0, y1 = 0;
  for (let i = 0; i < warm + len; i++) {
    const bus = [0, 0, 0], has = [false, false, false];
    for (let k = 0; k < 6; k++) {
      const f = t[k], inb = (f >> 4) & 3, outb = f & 3, g = gains[k];
      let add = !!(f & 4);
      if (g) {
        if (!has[outb]) add = false;
        let y;
        if (inb === 0 || !has[inb]) {
          if ((f & 0xc0) === 0xc0 && shift < 16) { y = g * Math.sin(TAU * (ph[k] + (y0 + y1) / Math.pow(2, shift + 1))); y0 = y1; y1 = y; }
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

// ---- one analysis per sound (the pictures share it) -----------------------------------------------------------------
const cache = new Map();
function analyse(e, m, data) {
  const s = clamp(e[7] | 0, 0, NSLOT - 1), pk = !FAC(s) && data && data.fm6Bank ? data.fm6Bank[s - 8] : null;
  const off = (data && data.off) | 0, mute = (gs) => { if (off) for (const g of gs) for (let k = 0; k < 6; k++) if (off & (1 << (5 - k))) g[k] = 0; return gs; };   // (g: OP6 first; off: OP1 is bit 0)
  const key = [off, ...e, m.cutoff, m.shape, !FAC(s) ? (pk ? Array.from(pk).join(",") : data && data.fm6Bank && data.fm6Bank.length ? "E" : "N") : ""].join("|");
  if (cache.has(key)) return cache.get(key);
  const eff = effOf(e, data), fr = freqsOf(eff), ml = clamp(m.cutoff >> 8, -150, 150) * 16, fb = clamp(eff.fb + ((m.shape - (64 << 8)) >> 11), 0, 7);
  // the held part: until the carriers settle (or die), 3 s at most; then the release, until they are gone, 3 s at most
  const N0 = 300, probe = mute(run(eff, { hold: 3, total: 6, n: N0, modlvl: ml })), A0 = probe.map((g, i) => ampOf(eff, fr, g, (i / N0) * 6));
  const pk0 = Math.max(...A0, 1e-9), h = N0 / 2;
  let set = A0.slice(0, h + 1).findIndex((a, i) => i > 3 && A0.slice(i, h + 1).every((b) => Math.abs(b - a) < pk0 * 0.03 || b < pk0 * 0.01));
  const hold = clamp(set < 0 ? 3 : ((set + 6) / N0) * 6, 0.2, 3);
  let gone = A0.slice(h).findIndex((a) => a < pk0 * 0.01);
  const rel = clamp(gone < 0 ? 3 : (gone / N0) * 6 + 0.1, 0.15, 3), total = hold + rel, n = 240;
  const hard = mute(run(eff, { hold, total, n, modlvl: ml })), soft = mute(run(eff, { vel: 40, hold, total, n, modlvl: ml }));
  const A = hard.map((g, i) => ampOf(eff, fr, g, (i / n) * total)), As = soft.map((g, i) => ampOf(eff, fr, g, (i / n) * total));
  const top = A.indexOf(Math.max(...A));
  const r = { eff, fr, fb, hold, total, n, hard, soft, A, As, top, pk: Math.max(...A, 1e-9) };
  if (cache.size > 24) cache.delete(cache.keys().next().value);
  cache.set(key, r);
  return r;
}

// ---- the pictures ---------------------------------------------------------------------------------------------------
// ALGORITHM: the operators as boxes, modulators above what they modulate, carriers filled at the bottom, the feedback a
// bracket on its operator; an operator silent in this sound (level 0, MLVL all the way down) faint
function drawAlg(e, m, ctx) {
  const a = analyse(e, m, ctx.data), { eff } = a, gr = graphOf(eff.alg), L = layout(gr);
  const pkG = [0, 1, 2, 3, 4, 5].map((k) => Math.max(...a.hard.map((g) => g[k])));
  const x0 = 0.03, x1 = 0.97, cw = (x1 - x0) / L.cols, bw = Math.min(cw * 0.62, 0.13);
  const gap = Math.min(0.42, 0.88 / (L.rows - 0.35)), bh = Math.min(0.26, gap * 0.66);
  const at = (op) => { const p = L.pos[op], cx = x0 + (p.x + 0.5) * cw, y0 = 0.08 + p.y * gap; return { cx, y0, y1: y0 + bh }; };
  const lines = [], boxes = [], cx = gr.car.map((op) => at(op).cx);
  lines.push({ pts: [[Math.min(...cx), 0.02], [Math.max(...cx), 0.02]] }, ...cx.map((x) => ({ pts: [[x, 0.02], [x, 0.08]] })));   // the output
  for (const [t, ms] of Object.entries(gr.mods)) for (const mo of ms) { const A = at(mo), B = at(+t); lines.push({ pts: [[A.cx, A.y0], [B.cx, B.y1]] }); }
  for (let op = 1; op <= 6; op++) {
    const b = at(op), k = 6 - op;
    boxes.push({ x0: b.cx - bw / 2, x1: b.cx + bw / 2, y0: b.y0, y1: b.y1, fill: !!eff.car[k], text: String(op), ghost: pkG[k] < 0.004 });
  }
  if (gr.fb) {                                                  // (the unit draws it always, FB 0 too)
    const b = at(gr.fb), r = b.cx + bw / 2, d = Math.min(cw * 0.3, 0.035);
    lines.push({ pts: [[r, b.y0 + bh * 0.3], [r + d, b.y0 + bh * 0.3], [r + d, b.y1 + 0.04], [b.cx, b.y1 + 0.04], [b.cx, b.y1]] });
  }
  return { lines, boxes, label: `${e[0] >= 1 && e[0] <= 32 ? "ALG" : "PAT"} ${eff.alg + 1} · FB ${a.fb}`, grid: { cols: 0, rows: 0 } };
}
// WAVE: two cycles of the note at its loudest moment, played hard; faint: played softly (VMOD's work)
function drawWave(e, m, ctx) {
  const a = analyse(e, m, ctx.data), per = FS / noteHz(a.eff.note * 16), len = Math.round(per * 2);
  const y = render(a.eff, a.fr, a.hard[a.top], a.fb, len + 1, Math.round(per * 3)), ys = render(a.eff, a.fr, a.soft[a.top], a.fb, len + 1, Math.round(per * 3));
  let pk = 0.05; for (const v of y) pk = Math.max(pk, Math.abs(v));
  const k = 0.44 / pk, pts = (w) => Array.from(w, (v, i) => [i / len, clamp(0.5 + v * k, 0, 1)]);
  return { lines: [{ pts: pts(ys), ghost: true }, { pts: pts(y), fill: "mid" }], label: `FB ${a.fb} · MLVL ${a.eff.mlvl > 0 ? "+" : ""}${Math.round((a.eff.mlvl * 100) / 64)}%`, grid: { cols: 8, rows: 4 } };
}
// SPECTRUM: the same moment's partials, 0 .. 12 times the note, -60 .. 0 dB; the guides on the harmonics (a partial off
// them: an inharmonic ratio, a bell)
const SPEC_H = 12, SPEC_J = 240, SPEC_N = 2048;
function drawSpec(e, m, ctx) {
  const a = analyse(e, m, ctx.data), f0 = noteHz(a.eff.note * 16);
  const x = render(a.eff, a.fr, a.hard[a.top], a.fb, SPEC_N, Math.round(FS / f0) * 2);
  for (let i = 0; i < SPEC_N; i++) x[i] *= 0.5 - 0.5 * Math.cos((TAU * i) / (SPEC_N - 1));
  const mag = new Float32Array(SPEC_J + 1);
  for (let j = 0; j <= SPEC_J; j++) {
    const w = (TAU * (j / SPEC_J) * SPEC_H * f0) / FS, cw = Math.cos(w), sw = Math.sin(w);
    let c = 1, s = 0, re = 0, im = 0;
    for (let i = 0; i < SPEC_N; i++) { re += x[i] * c; im -= x[i] * s; const c2 = c * cw - s * sw; s = s * cw + c * sw; c = c2; }
    mag[j] = Math.hypot(re, im);
  }
  const top = Math.max(...mag, 1e-9), dbs = Array.from(mag, (v) => 20 * Math.log10(Math.max(v / top, 1e-6)));
  let hi = 1;
  for (let h = 1; h <= SPEC_H; h++) { const j = Math.round((h / SPEC_H) * SPEC_J); if (Math.max(...dbs.slice(Math.max(0, j - 3), j + 4)) > -40) hi = h; }
  const pts = dbs.map((d, j) => [j / SPEC_J, 0.1 + clamp((d + 60) / 60, 0, 1) * 0.84]);
  return { lines: [{ pts, fill: "bottom" }], label: hi >= SPEC_H ? "HARM 1..12+" : `HARM 1..${hi}`,
    labels: [1, 2, 4, 8].map((h) => ({ text: String(h), x: h / SPEC_H, y: 0.02, align: "center" })), grid: { cols: SPEC_H, rows: 4 } };
}
// OPERATORS: OP1 .. OP6 side by side, each one's level through the note (held, then let go; dB, 48 dB tall): filled the
// carriers (what is heard), a line the modulators (the brightness they give); under each its ratio (or fixed Hz)
function drawOps(e, m, ctx) {
  const a = analyse(e, m, ctx.data), { eff } = a, lines = [], labels = [], w = 1 / 6;
  for (let op = 1; op <= 6; op++) {
    const k = 6 - op, c0 = (op - 1) * w + 0.012, c1 = op * w - 0.012;
    const pts = a.hard.map((g, i) => [c0 + ((c1 - c0) * i) / a.n, 0.16 + clamp((20 * Math.log10(Math.max(g[k], 1e-6) / 2) + 48) / 60, 0, 1) * 0.66]);
    lines.push(eff.car[k] ? { pts, fill: "bottom" } : { pts });
    labels.push({ text: String(op), x: c0 + 0.006, y: 0.99, valign: "top", color: "line" });
    labels.push({ text: (eff.ops[k][MODE] ? "" : "X") + ratioTxt(eff.ops[k]), x: (c0 + c1) / 2, y: 0.02, align: "center", color: "text" });
  }
  return { lines, labels, marks: [], label: eff.name, grid: { cols: 6, rows: 0 } };
}
// NOTE: a note held then let go, as the six envelopes play it: the area its loudness (DTUN's beating on it), the line its
// brightness (the modulators' index); faint, the brightness played softly
function drawNote(e, m, ctx) {
  const a = analyse(e, m, ctx.data), X = (i) => i / a.n, off = a.hold / a.total;
  const Bh = a.hard.map((g) => brightOf(a.eff, g)), Bs = a.soft.map((g) => brightOf(a.eff, g));
  const Y = (v) => 0.14 + clamp(v, 0, 1) * 0.72;
  return { lines: [{ pts: Bs.map((v, i) => [X(i), Y(v)]), ghost: true }, { pts: a.A.map((v, i) => [X(i), Y(v / a.pk)]), fill: "bottom" },
    { pts: Bh.map((v, i) => [X(i), Y(v)]) }],
    marks: [off], label: "OFF " + msTxt(off * a.total * 1000) + " · END " + msTxt(a.total * 1000) + " · AREA LOUD · LINE BRIGHT",
    grid: { cols: 8, rows: 4 } };
}

const ADSR_OFF = { [P.ATK]: 0, [P.DEC]: 0, [P.SUS]: 127, [P.REL]: 0 };
export default {
  pages: ["OPS", "PATCH"],
  defaults: [0, 0, 0, 0, 0, 0, 0, 0],
  ghost: false,                                         // (the track's ENV moves nothing here: ownenv)
  hide: ["env"],                                        // the operators' envelopes are the voice's: OPERATORS and NOTE show them
  examples: [
    { name: "TINE EP", e: [0, 0, 0, 0, 0, 0, 0, 0], p: ADSR_OFF },
    { name: "GLASS BELL", e: [0, 0, 0, 0, 0, 0, 0, 1], p: ADSR_OFF },
    { name: "ROUND BASS", e: [0, 0, 0, 0, 0, 0, 0, 2], p: ADSR_OFF },
    { name: "BRASS SECT", e: [0, 0, 0, 0, 0, 0, 0, 3], p: ADSR_OFF },
    { name: "SOFT PAD", e: [0, 0, 0, 0, 0, 0, 30, 4], p: ADSR_OFF },
    { name: "DRAWBARS", e: [0, 0, 0, 0, 0, 0, 0, 6], p: ADSR_OFF },
  ],
  graphs: [
    { id: "alg", title: "ALGORITHM", page: 1, h: 132, why: "which operators are heard (filled) and which only colour the ones under them, and where the feedback is" },
    { id: "wave", title: "WAVE", page: 1, why: "the wave the operators make at the note's loudest, hard and (faint) soft: FB and MLVL bend it" },
    { id: "spec", title: "SPECTRUM", page: 1, why: "the partials that wave holds: MLVL adds them, MRAT moves them, partials off the guides ring like a bell" },
    { id: "ops", title: "OPERATORS", page: 2, wide: true, why: "each operator's envelope through a note and its ratio: MEG speeds or slows the modulators, PTCH changes them all" },
    { id: "note", title: "NOTE", page: 2, wide: true, why: "how loud and how bright the note is from the key down to its end, and softer played (VMOD), DTUN's beating" },
  ],
  draw: { alg: drawAlg, wave: drawWave, spec: drawSpec, ops: drawOps, note: drawNote },
};
