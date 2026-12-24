// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor 2.0: the sound's live pictures, one per panel, from the sound's own values as the engine reads them
// (each engine's file, gr-*.js, follows its firmware source eng_*.c). A faithful picture of what plays, not a recording.
//
//   import { draw, picture, panels } from "./graphs.js?v=10a9be3f";
//   draw(canvas, engine, p, kind, opts)   engine: its name ("ANALOG") or number; p: the sound's values by firmware id
//                                         (the editor's d.p: the engine's 8 at 64..71); kind: "osc" (EDIT page 1),
//                                         "filter" (EDIT page 2), "env", "lfo". false when it has nothing to show.
//   picture(kind, engine, p, opts)        the same as data (gr-core.js: lines, dots, marks, bars, labels), for tests
//   panels(engine)                        the kinds it shows: ["osc", "filter", "env", "lfo"] less the ones it has not
//   graphs(engine)                        (2.0, Jim: "cada motor sus propios gráficos") the engine's own list of pictures:
//                                         [{ id, title, page: 1 | 2 (the EDIT page whose values it shows) | 0 (the sound),
//                                         why, h (a height in px that suits it), home (its panel on the 2 x 2 screen: 1, 2,
//                                         "env", "lfo"), main (shown by default: 2 a panel at most), cells (the EDIT values
//                                         0..7 that move it), trigger (a hidden one's: touching these cells shows it in the
//                                         panel's second place) }] (gr-layout.js); ENV and LFO last unless the engine
//                                         draws its own; draw / picture take an id of it as kind; draw returns { label }
//                                         (the readout, for the panel's header: UX) or false
// opts: { bpm (ENV / LFO SYNC, 120), law (an engine's own times: gr-j106.js), vals (ownOf: its own values), color (the panel's), bg, animate (true: 120 ms between two pictures),
//   data: what the editor knows beyond the sound: { fm6Bank: [27 packed FM6 patches or null] (B1..B27, as read from
//   the unit), samples: { [set index]: { env: [0..1 ...], loop: [a, b] } } (USR slots the editor has the audio of) } }
import { LAYOUT } from "./gr-layout.js?v=10a9be3f";
import { P, PE0, modsOf, sameLines, envPicture, lfoPicture, clamp } from "./gr-core.js?v=10a9be3f";
import ANALOG from "./gr-e-analog.js?v=10a9be3f";
import LADDER from "./gr-e-ladder.js?v=10a9be3f";
import ACID from "./gr-e-acid.js?v=10a9be3f";
import DCO from "./gr-e-dco.js?v=10a9be3f";
import POLYMOD from "./gr-e-polymod.js?v=10a9be3f";
import SUPERSAW from "./gr-e-supersaw.js?v=10a9be3f";
import PHASE from "./gr-e-phase.js?v=10a9be3f";
import WAVE from "./gr-e-wave.js?v=10a9be3f";
import CHIP from "./gr-e-chip.js?v=10a9be3f";
import LA from "./gr-e-la.js?v=10a9be3f";
import BLADE from "./gr-e-blade.js?v=10a9be3f";
import FM6, { voiceFb, voiceName } from "./gr-e-fm6.js?v=10a9be3f";
import OPS4 from "./gr-e-ops4.js?v=10a9be3f";
import TINE from "./gr-e-tine.js?v=10a9be3f";
import CLAV from "./gr-e-clav.js?v=10a9be3f";
import WHEEL from "./gr-e-wheel.js?v=10a9be3f";
import STRINGS from "./gr-e-strings.js?v=10a9be3f";
import REED from "./gr-e-reed.js?v=10a9be3f";
import VOICE from "./gr-e-voice.js?v=10a9be3f";
import PHYS from "./gr-e-phys.js?v=10a9be3f";
import NOISE from "./gr-e-noise.js?v=10a9be3f";
import SAMPLE from "./gr-e-sample.js?v=10a9be3f";
import SLICE from "./gr-e-slice.js?v=10a9be3f";
import REZO from "./gr-e-rezo.js?v=10a9be3f";
import { JU8, JOBX } from "./gr-e-j8obx.js?v=10a9be3f";

// the engine numbers of the editor protocol (gr-labels.js: params.c N_ENGNAME; "-" a retired place)
export { ENGINE_NAMES } from "./gr-labels.js?v=10a9be3f";
import { ENGINE_NAMES } from "./gr-labels.js?v=10a9be3f";
export const ENGINES = { ANALOG, LADDER, ACID, DCO, POLYMOD, SUPERSAW, PHASE, WAVE, CHIP, LA, BLADE, FM6, OPS4, TINE, CLAV, WHEEL, STRINGS, REED, VOICE, PHYS, NOISE, SAMPLE, SLICE, REZO, "J-8": JU8, "J-OBX": JOBX };   // (one file each: gr-e-<name>.js)
export const COLORS = { osc: "#6E9BE0", filter: "#6CBE8C", env: "#E3CF5C", lfo: "#E0664A", fx: "#B77FC4", arp: "#6FC2C9" };
const UI = { well: "#0a0806", line: "#33291d", dim: "#8a6a3a", text: "#ffe2b0" };

export const engineOf = (engine) => {
  const n = typeof engine === "number" ? ENGINE_NAMES[engine] : String(engine || "").toUpperCase();
  return ENGINES[n] ? n : null;
};
export { voiceName };
// (LIVEnPERF 2.6) the pictures are made for the values the engines had: a sound of the engine that took the place, said that way
export const as25 = (name, p, data = {}) => {
  const q = Array.from(p), e = PE0, w = p[e];
  if (name === "J-106") { q[e] = w === 1 || w === 2 ? Math.min(127, p[e + 1] + 1) : 0; q[e + 1] = w === 0 || w === 2 ? 127 : 0; q[P.ED_FLT] = clampB(2 * p[P.ED_FLT]); q[P.LD_FLT] = Math.round(p[P.LD_FLT] / 2); }
  else if (name === "J-C80") { for (const k of [1, 2]) q[e + k] = 1000 + p[e + k]; q[e + 3] = Math.max(0, Math.min(127, Math.round(p[e + 3] * 3.15))); }
  else if (name === "J-FISA") q[e] = w + 16;
  else if (name === "J-DX7") q[e + 1] = p[e + 1] - voiceFb(p[e + 7], data);
  else if (name === "J-CZ1") q[e + 5] = p[e + 5] === 1 ? 1 : 0;
  return q;
};
// what the pictures need of an engine's own values (2.6, ids 72..95): pw (of a cycle, past the half), J-MINI's oscillator 3, J-CZ1's line 2
export const ownOf = (name, p) => (!p || p.length <= 72 ? {}
  : name === "J-MINI" ? { pw: (-0.357 * p[73]) / 63, w3: p[72] & 3, iv3: [-12, 0, 7, 12][(p[72] >> 2) & 3] }
  : name === "J-DX7" ? { off: p[84] & 63 }                                       // (its operators off, a bit each)
  : name === "J-PRO" ? { pw: (0.49 * p[72]) / 63 }
  : name === "J-CZ1" ? { l2: { wave: p[72], semi: p[73], level: p[74] / 127, level1: p[86] / 127 } } : {});
const clampB = (v) => Math.max(-64, Math.min(63, v));
const valuesOf = (p) => (Array.isArray(p) || ArrayBuffer.isView(p) ? p : p && p.p ? p.p : []);

const COMMON = [{ id: "env", title: "ENV", page: 0, h: 132, why: "the amplitude envelope (voice.c env_tick)" },
  { id: "lfo", title: "LFO", page: 0, h: 132, why: "the sound's LFO over time" }];
export function graphs(engine) {
  const n = engineOf(engine), e = n && ENGINES[n];
  if (!e) return COMMON.slice();
  const own = e.graphs ? e.graphs.map((g) => ({ h: 132, page: 0, ...g })) :
    [...(e.osc ? [{ id: "osc", title: (e.pages || [])[0] || "OSC", page: 1, h: 132 }] : []), ...(e.filter ? [{ id: "filter", title: (e.pages || [])[1] || "FLT", page: 2, h: 132 }] : [])];
  const ids = new Set(own.map((g) => g.id)), lay = LAYOUT[n] || {};
  return [...own, ...COMMON.filter((g) => !ids.has(g.id) && !(e.hide || []).includes(g.id))].map((g) =>
    g.id === "env" || g.id === "lfo" ? { ...g, home: g.id, main: true, cells: [] } : { ...g, main: true, home: g.page || 1, cells: [], ...(lay[g.id] || {}) });
}
// (1.0 of this module) the four fixed panels: "osc" = the first picture of EDIT page 1, "filter" of page 2
export function panels(engine) {
  const gs = graphs(engine), out = [];
  if (gs.some((g) => g.page === 1)) out.push("osc");
  if (gs.some((g) => g.page === 2)) out.push("filter");
  return [...out, ...gs.filter((g) => g.id === "env" || g.id === "lfo").map((g) => g.id)];
}
const fnOf = (eng, kind) => {
  if (eng.draw && eng.draw[kind]) return eng.draw[kind];
  if (eng[kind] && typeof eng[kind] === "function" && kind !== "env" && kind !== "lfo") return eng[kind];
  if ((kind === "osc" || kind === "filter") && eng.graphs) {            // the alias: that page's first picture
    const g = eng.graphs.find((x) => x.page === (kind === "osc" ? 1 : 2));
    return g && eng.draw && eng.draw[g.id];
  }
  return null;
};

// the picture of one panel, or null
export function picture(kind, engine, p0, opts = {}) {
  const p = valuesOf(p0), n = engineOf(engine), eng = n ? ENGINES[n] : null, ctx = { p, bpm: opts.bpm || 120, law: opts.law || null, vals: opts.vals || {}, name: n, data: { ...opts.data, ...(opts.vals && opts.vals.off ? { off: opts.vals.off } : {}) } };
  try {
    const e = Array.from({ length: 8 }, (_, i) => p[PE0 + i] | 0), m = modsOf(p);
    if (ctx.vals.pw) for (const x of [m.rest, m.peak]) x.shape += Math.round(ctx.vals.pw * 131072);   // (131072: a whole cycle, pwOf)
    const own = eng && fnOf(eng, kind);
    if (kind === "env" && !own) return (eng && eng.env && eng.env(p, ctx)) || envPicture(p, ctx);
    if (kind === "lfo" && !own) return (eng && eng.lfo && eng.lfo(p, ctx)) || lfoPicture(p, ctx);   // (ctx.vals.lfoMix: J-PRO's shapes)
    if (!own) return null;
    const pic = own(e, m.rest, ctx);
    if (!pic) return null;
    if (eng.ghost !== false && (p[P.ED_FLT] || p[P.ED_SHP])) {           // where the ENV takes it: a ghost of the same
      const pk = own(e, m.peak, ctx);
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
  const style = { color: opts.color || COLORS[kind] || colorOf(engine, kind), bg: opts.bg === undefined ? UI.well : opts.bg };
  if (!pic) { paint(canvas, null, style); last.set(canvas, { pic: null }); return false; }
  const from = st.pic;
  const tween = opts.animate !== false && from && sameShape(from, pic) && !reduced() && typeof requestAnimationFrame === "function";
  if (!tween) { paint(canvas, pic, style); last.set(canvas, { pic }); return { label: pic.label || "" }; }
  const t0 = typeof performance !== "undefined" ? performance.now() : Date.now();
  const step = (t) => {
    const k = clamp((t - t0) / ANIM_MS, 0, 1), e = 1 - Math.pow(1 - k, 3);
    paint(canvas, mix(from, pic, e), style);
    const s = last.get(canvas);
    if (k < 1 && s) s.raf = requestAnimationFrame(step);
    else if (s) s.raf = 0;
  };
  last.set(canvas, { pic, raf: requestAnimationFrame(step) });
  return { label: pic.label || "" };
}
// a picture's colour by the EDIT page it shows: page 1 as OSC, page 2 as FILTER (the UX direction's sections)
const colorOf = (engine, id) => { const g = graphs(engine).find((x) => x.id === id); return g && g.color ? g.color : g && g.page === 2 ? COLORS.filter : COLORS.osc; };
const sameShape = (a, b) => a.lines.length === b.lines.length && a.lines.every((l, i) => l.pts.length === b.lines[i].pts.length && !!l.ghost === !!b.lines[i].ghost) &&
  (a.dots || []).length === (b.dots || []).length && (a.bars || []).length === (b.bars || []).length && (a.marks || []).length === (b.marks || []).length && (a.boxes || []).length === (b.boxes || []).length;
function mix(a, b, k) {
  const L = (x, y) => x + (y - x) * k;
  return { ...b,
    lines: b.lines.map((l, i) => ({ ...l, pts: l.pts.map((q, j) => [q[0], L(a.lines[i].pts[j][1], q[1])]) })),
    boxes: (b.boxes || []).map((r, i) => ({ ...r, x0: L(a.boxes[i].x0, r.x0), x1: L(a.boxes[i].x1, r.x1), y0: L(a.boxes[i].y0, r.y0), y1: L(a.boxes[i].y1, r.y1) })),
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
  // (UX 17-dic) the readout (pic.label) goes in the panel's header, out of the well: drawn here only with readout "inside".
  // Axis words and labels under the picture get a 16 px strip of their own below the trace
  const inside = style.readout === "inside", pad = 8, color = style.color || COLORS.osc;
  const top = pic && pic.label && inside ? 28 : pad;
  const strip = pic && ((pic.grid && pic.grid.logX) || (pic.labels || []).some((t) => !t.valign && t.y < 0.5)) ? 18 : 0;
  ctx.clearRect(0, 0, W, H);
  if (style.bg) { ctx.fillStyle = style.bg; ctx.fillRect(0, 0, W, H); }
  if (!pic) return;
  const X = (x) => x * W, Y = (y) => H - pad - strip - y * (H - pad - strip - top);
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
    if (l.fill === "bottom" && l.pts.length) {                     // (UX: a fill only under responses and envelopes, not waves)
      const base = Y(0) + (strip ? 0 : pad);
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
  // boxes: an outline (a modulator, a slice) or filled (a carrier, the chosen one), their words inside
  ctx.font = "16px LNP, monospace";
  for (const b of pic.boxes || []) {
    const x0 = Math.round(X(b.x0)) + 0.5, x1 = Math.round(X(b.x1)) - 0.5, y0 = Math.round(Y(b.y1)) + 0.5, y1 = Math.round(Y(b.y0)) - 0.5;
    ctx.globalAlpha = b.ghost ? 0.35 : 1;
    if (b.fill) { ctx.fillStyle = color; ctx.fillRect(x0 - 0.5, y0 - 0.5, x1 - x0 + 1, y1 - y0 + 1); }
    else { ctx.fillStyle = UI.well; ctx.fillRect(x0, y0, x1 - x0, y1 - y0); ctx.strokeStyle = color; ctx.lineWidth = 1; ctx.strokeRect(x0, y0, x1 - x0, y1 - y0); }
    if (b.text != null) { ctx.fillStyle = b.fill ? UI.well : UI.text; ctx.textAlign = "center"; ctx.textBaseline = "middle"; ctx.fillText(String(b.text).toUpperCase(), (x0 + x1) / 2, (y0 + y1) / 2 + 1); }
  }
  ctx.globalAlpha = 1;
  // words: the summary top right, the labels where they say; the device's own letters
  ctx.font = "16px LNP, monospace"; ctx.textBaseline = "top"; ctx.fillStyle = UI.dim;
  if (strip) { ctx.fillStyle = style.bg || UI.well; ctx.fillRect(0, H - strip, W, strip); ctx.fillStyle = UI.dim; }
  if (pic.label && inside) { ctx.textAlign = "right"; ctx.fillText(String(pic.label).toUpperCase(), W - 8, 6); }
  for (const t of pic.labels || []) {
    ctx.textAlign = t.align === "center" ? "center" : t.align === "right" ? "right" : "left";
    ctx.fillStyle = t.color === "text" ? UI.text : t.color === "line" ? color : UI.dim;
    if (t.valign) { ctx.textBaseline = t.valign === "middle" ? "middle" : t.valign; ctx.fillText(String(t.text).toUpperCase(), X(t.x), Y(t.y)); continue; }
    ctx.textBaseline = t.y < 0.5 ? "bottom" : "top";               // (no valign: under the picture, or from y down)
    ctx.fillText(String(t.text).toUpperCase(), X(t.x), t.y < 0.5 ? H - 4 : Y(t.y));
  }
  if (g.logX) { ctx.textAlign = "center"; ctx.textBaseline = "bottom"; for (const [f, s] of [[100, "100"], [1000, "1K"], [10000, "10K"]]) ctx.fillText(s, X(Math.log(f / 20) / Math.log(1000)), H - 2); }
  ctx.restore();
}
