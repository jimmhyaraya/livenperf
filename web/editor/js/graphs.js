// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor 2.0: the sound's live pictures, one per panel, from the sound's own values as the engine reads them
// (each engine's file, gr-*.js, follows its firmware source eng_*.c). A faithful picture of what plays, not a recording.
//
//   import { draw, picture, panels } from "./graphs.js";
//   draw(canvas, engine, p, kind, opts)   engine: its name ("ANALOG") or number; p: the sound's values by firmware id
//                                         (the editor's d.p: the engine's 8 at 64..71); kind: "osc" (EDIT page 1),
//                                         "filter" (EDIT page 2), "env", "lfo". false when it has nothing to show.
//   picture(kind, engine, p, opts)        the same as data (gr-core.js: lines, dots, marks, bars, labels), for tests
//   panels(engine)                        the kinds it shows: ["osc", "filter", "env", "lfo"] less the ones it has not
// opts: { bpm (ENV / LFO SYNC, 120), color (the panel's), bg, animate (true: 120 ms between two pictures) }
import { P, PE0, modsOf, sameLines, envPicture, lfoPicture, clamp } from "./gr-core.js";
import { CLASSIC } from "./gr-classic.js";
import { DIGITAL } from "./gr-digital.js";
import { FMKEYS } from "./gr-fmkeys.js";
import { ORGANIC } from "./gr-organic.js";
import { PHYSICAL } from "./gr-physical.js";

// the engine numbers of the editor protocol (params.c N_ENGNAME; "-" a retired place)
export const ENGINE_NAMES = ["ANALOG", "-", "PHASE", "CHIP", "SAMPLE", "VOICE", "-", "WHEEL", "-", "FM6", "PHYS", "NOISE",
  "LADDER", "POLYMOD", "DCO", "ACID", "STRINGS", "TINE", "CLAV", "OPS4", "SLICE", "WAVE", "SUPERSAW", "LA", "REED", "BLADE", "REZO"];
export const ENGINES = { ...CLASSIC, ...DIGITAL, ...FMKEYS, ...ORGANIC, ...PHYSICAL };
export const COLORS = { osc: "#6E9BE0", filter: "#6CBE8C", env: "#E3CF5C", lfo: "#E0664A", fx: "#B77FC4", arp: "#6FC2C9" };
const UI = { well: "#0a0806", line: "#33291d", dim: "#8a6a3a", text: "#ffe2b0" };

export const engineOf = (engine) => {
  const n = typeof engine === "number" ? ENGINE_NAMES[engine] : String(engine || "").toUpperCase();
  return ENGINES[n] ? n : null;
};
const valuesOf = (p) => (Array.isArray(p) || ArrayBuffer.isView(p) ? p : p && p.p ? p.p : []);

export function panels(engine) {
  const n = engineOf(engine), e = n && ENGINES[n], out = [];
  if (e && e.osc) out.push("osc");
  if (e && e.filter) out.push("filter");
  out.push("env", "lfo");
  return out;
}

// the picture of one panel, or null
export function picture(kind, engine, p0, opts = {}) {
  const p = valuesOf(p0), n = engineOf(engine), eng = n ? ENGINES[n] : null, ctx = { p, bpm: opts.bpm || 120, name: n };
  try {
    if (kind === "env") return (eng && eng.env && eng.env(p, ctx)) || envPicture(p, ctx);
    if (kind === "lfo") return (eng && eng.lfo && eng.lfo(p, ctx)) || lfoPicture(p, ctx);
    if (!eng || !eng[kind]) return null;
    const e = Array.from({ length: 8 }, (_, i) => p[PE0 + i] | 0), m = modsOf(p);
    const pic = eng[kind](e, m.rest, ctx);
    if (!pic) return null;
    if (eng.ghost !== false && (p[P.ED_FLT] || p[P.ED_SHP])) {           // where the ENV takes it: a ghost of the same
      const pk = eng[kind](e, m.peak, ctx);
      const main = pic.lines.filter((l) => !l.ghost), pm = pk ? pk.lines.filter((l) => !l.ghost) : [];
      if (pk && !sameLines(main, pm)) pic.lines = [...pm.map((l) => ({ pts: l.pts, ghost: true })), ...pic.lines];
    }
    return pic;
  } catch (err) {
    if (typeof console !== "undefined") console.warn("graphs:", n, kind, err);
    return null;
  }
}

// ---- drawing ----------------------------------------------------------------------------------------------------------
const last = new WeakMap();                                               // canvas -> { pic, raf }
const reduced = () => typeof matchMedia === "function" && matchMedia("(prefers-reduced-motion: reduce)").matches;
const ANIM_MS = 120;

export function draw(canvas, engine, p, kind, opts = {}) {
  const pic = picture(kind, engine, p, opts);
  const st = last.get(canvas) || {};
  if (st.raf && typeof cancelAnimationFrame === "function") cancelAnimationFrame(st.raf);
  st.raf = 0;
  const style = { color: opts.color || COLORS[kind] || COLORS.osc, bg: opts.bg === undefined ? UI.well : opts.bg };
  if (!pic) { paint(canvas, null, style); last.set(canvas, { pic: null }); return false; }
  const from = st.pic;
  const tween = opts.animate !== false && from && sameShape(from, pic) && !reduced() && typeof requestAnimationFrame === "function";
  if (!tween) { paint(canvas, pic, style); last.set(canvas, { pic }); return true; }
  const t0 = typeof performance !== "undefined" ? performance.now() : Date.now();
  const step = (t) => {
    const k = clamp((t - t0) / ANIM_MS, 0, 1), e = 1 - Math.pow(1 - k, 3);
    paint(canvas, mix(from, pic, e), style);
    const s = last.get(canvas);
    if (k < 1 && s) s.raf = requestAnimationFrame(step);
    else if (s) s.raf = 0;
  };
  last.set(canvas, { pic, raf: requestAnimationFrame(step) });
  return true;
}
const sameShape = (a, b) => a.lines.length === b.lines.length && a.lines.every((l, i) => l.pts.length === b.lines[i].pts.length && !!l.ghost === !!b.lines[i].ghost) &&
  (a.dots || []).length === (b.dots || []).length && (a.bars || []).length === (b.bars || []).length && (a.marks || []).length === (b.marks || []).length;
function mix(a, b, k) {
  const L = (x, y) => x + (y - x) * k;
  return { ...b,
    lines: b.lines.map((l, i) => ({ ...l, pts: l.pts.map((q, j) => [q[0], L(a.lines[i].pts[j][1], q[1])]) })),
    dots: (b.dots || []).map((q, i) => [L(a.dots[i][0], q[0]), L(a.dots[i][1], q[1])]),
    marks: (b.marks || []).map((x, i) => L(a.marks[i], x)),
    bars: (b.bars || []).map((r, i) => ({ ...r, y0: L(a.bars[i].y0, r.y0), y1: L(a.bars[i].y1, r.y1) })) };
}

// paint a picture on a canvas (or on any 2D context: { ctx, width, height } for tests), the UX direction's way: dotted
// guides, a 2 px line, a 14 % fill, faint ghosts, no glow; the panel's colour
export function paint(target, pic, style = {}) {
  let ctx, W, H;
  if (target && target.getContext) {
    const dpr = (typeof devicePixelRatio === "number" && devicePixelRatio) || 1;
    const cw = target.clientWidth || target.width || 520, ch = target.clientHeight || target.height || 132;
    if (target.width !== Math.round(cw * dpr) || target.height !== Math.round(ch * dpr)) { target.width = Math.round(cw * dpr); target.height = Math.round(ch * dpr); }
    ctx = target.getContext("2d");
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    W = cw; H = ch;
  } else { ctx = target.ctx; W = target.width; H = target.height; }
  const color = style.color || COLORS.osc, pad = 8, top = pic && pic.label ? 28 : pad;   // (room for the summary above)
  ctx.clearRect(0, 0, W, H);
  if (style.bg) { ctx.fillStyle = style.bg; ctx.fillRect(0, 0, W, H); }
  if (!pic) return;
  const X = (x) => x * W, Y = (y) => H - pad - y * (H - pad - top);
  // guides
  const g = pic.grid || { cols: 8, rows: 4 };
  ctx.save();
  ctx.strokeStyle = UI.line; ctx.lineWidth = 1; ctx.setLineDash([1, 4]);
  ctx.beginPath();
  if (g.logX) for (const f of [100, 1000, 10000]) { const x = Math.round(X(Math.log(f / 20) / Math.log(1000))) + 0.5; ctx.moveTo(x, 0); ctx.lineTo(x, H); }
  else for (let i = 1; i < (g.cols || 0); i++) { const x = Math.round((i * W) / g.cols) + 0.5; ctx.moveTo(x, 0); ctx.lineTo(x, H); }
  for (let i = 1; i < (g.rows || 0); i++) { const y = Math.round((i * H) / g.rows) + 0.5; ctx.moveTo(0, y); ctx.lineTo(W, y); }
  ctx.stroke();
  ctx.setLineDash([]);
  // bars
  for (const b of pic.bars || []) {
    ctx.fillStyle = b.ghost ? UI.line : color;
    ctx.globalAlpha = b.ghost ? 0.6 : 0.85;
    const x0 = X(b.x0), x1 = X(b.x1), y0 = Y(b.y1), y1 = Y(b.y0);
    ctx.fillRect(x0, y0, Math.max(1, x1 - x0), Math.max(b.ghost ? 1 : 2, y1 - y0));
  }
  ctx.globalAlpha = 1;
  // lines: ghosts first, then the fill and the line
  ctx.lineJoin = "round"; ctx.lineCap = "round";
  const path = (pts) => { ctx.beginPath(); pts.forEach(([x, y], i) => (i ? ctx.lineTo(X(x), Y(y)) : ctx.moveTo(X(x), Y(y)))); };
  for (const l of pic.lines.filter((l) => l.ghost)) { path(l.pts); ctx.strokeStyle = color; ctx.globalAlpha = 0.35; ctx.lineWidth = 1; ctx.stroke(); }
  ctx.globalAlpha = 1;
  for (const l of pic.lines.filter((l) => !l.ghost)) {
    if (l.fill && l.pts.length) {
      const base = l.fill === "mid" ? Y(0.5) : Y(0) + pad;
      path(l.pts);
      ctx.lineTo(X(l.pts[l.pts.length - 1][0]), base); ctx.lineTo(X(l.pts[0][0]), base); ctx.closePath();
      ctx.fillStyle = color; ctx.globalAlpha = 0.14; ctx.fill(); ctx.globalAlpha = 1;
    }
    path(l.pts); ctx.strokeStyle = color; ctx.lineWidth = 2; ctx.stroke();
  }
  // marks (a dashed upright line), dots
  ctx.strokeStyle = UI.text; ctx.globalAlpha = 0.6; ctx.lineWidth = 1; ctx.setLineDash([3, 3]);
  for (const x of pic.marks || []) { const xx = Math.round(X(x)) + 0.5; ctx.beginPath(); ctx.moveTo(xx, 0); ctx.lineTo(xx, H); ctx.stroke(); }
  ctx.setLineDash([]); ctx.globalAlpha = 1;
  for (const [x, y] of pic.dots || []) { ctx.beginPath(); ctx.arc(X(x), Y(y), 5, 0, 2 * Math.PI); ctx.fillStyle = UI.well; ctx.fill(); ctx.strokeStyle = color; ctx.lineWidth = 2; ctx.stroke(); }
  // words: the summary top right, the labels where they say; the device's own letters
  ctx.font = "16px LNP, monospace"; ctx.textBaseline = "top"; ctx.fillStyle = UI.dim;
  if (pic.label) { ctx.textAlign = "right"; ctx.fillText(String(pic.label).toUpperCase(), W - 8, 6); }
  for (const t of pic.labels || []) {
    ctx.textAlign = t.align === "center" ? "center" : t.align === "right" ? "right" : "left";
    ctx.textBaseline = t.y < 0.5 ? "bottom" : "top";
    ctx.fillText(String(t.text).toUpperCase(), X(t.x), t.y < 0.5 ? H - 4 : Y(t.y));
  }
  if (g.logX) { ctx.textAlign = "center"; ctx.textBaseline = "bottom"; for (const [f, s] of [[100, "100"], [1000, "1K"], [10000, "10K"]]) ctx.fillText(s, X(Math.log(f / 20) / Math.log(1000)), H - 2); }
  ctx.restore();
}
