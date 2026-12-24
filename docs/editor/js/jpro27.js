// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// (2.7) J-PRO's panel: the original's switches read and set in the sound's values, as the unit does it (shared/engines/je_pro_sw.h
// and eng_polymod.c polymod_swv, whose logic this is), and its cells in the unit's order and words (je_pro_panel.h).
// p: the sound's 96 values. A sound of before shows what it has in these words; the first switch set makes it the original's kind.
const ED_FLT = 5, WAVA = 64, WAVB = 65, TUNB = 66, MIXB = 67, PMOD = 68, ROUT = 69, CUT = 70, RES = 71, LWAVE = 10, LD_PIT = 13, LD_FLT = 14, LD_SHP = 15;
const PW = 72, TRK = 73, NOISE = 74, WMORE = 75, PWB = 76, DST = 77, PMB = 78, FINEB = 79, ACUT = 84, FRQA = 85, LFS = 86, WMIX = 87, WM = 88, CUTP = 89, FATK = 80, FATP = 90;
const clamp = (v, a, b) => Math.max(a, Math.min(b, v)), low = (p) => (p[WAVB] & 3) === 3;

const dst = (p) => (p[DST] ? p[DST] & 7 : p[PMOD] ? [1, 1, 2, 2, 4, 5][p[ROUT] % 6] : 0);   // bit 0 FREQ A, 1 PW A, 2 FILTER
function newKind(p) {
  if (p[DST]) return;
  const rt = p[ROUT], amt = p[PMOD], d = dst(p);
  p[PMB] = rt === 0 || rt === 2 ? 0 : amt;
  if (rt === 1 || rt === 3 || rt === 4) p[PMOD] = 0;
  p[DST] = d | 8;
  if (low(p)) p[MIXB] = 0;                                 // (LO FREQ was not in the mixer: the same sound)
}
const bKbd = (p) => (low(p) ? !!(p[FRQA] & 64) : !(p[FRQA] & 64));
const wa = (p) => (p[DST] & 16 ? 0 : p[WMORE] & 1 ? 3 : p[WAVA] & 1 ? 2 : 1);
const wb = (p) => (p[DST] & 32 ? 0 : low(p) ? p[WMORE] >> 1 & 7 : (p[WMORE] >> 1 & 7) | 1 << (p[WAVB] & 3));
function setWb(p, w, lo) {
  newKind(p); p[WMORE] = (p[WMORE] & ~14) | w << 1; p[DST] = (p[DST] & ~32) | (w ? 0 : 32); p[WAVB] = lo ? 3 : w & 1 ? 0 : w & 2 ? 1 : w & 4 ? 2 : 0;
}
const lfsOn = (p) => (p[LFS] & 0x70) === 0x30;
const lfo = (p) => (lfsOn(p) ? p[LFS] & 7 : [0, 2, 1, 4][p[LWAVE]] || 0);
const lfsBase = (p) => ((p[LFS] & 0x50) === 0x10 ? p[LFS] : 16);
const wmd = (p) => {                                       // bits 0 FREQ A, 1 FREQ B, 2 PW A, 3 PW B, 4 FILTER
  if (p[WM] < 8) return 0;
  const w = p[WM], m = p[WMORE]; let d = 0;
  if (w & 1) d |= m & 64 ? 1 : m & 32 ? 2 : 3;
  if (w & 2) d |= ((p[LFS] & 0x58) === 0x18 ? 0 : 4) | (m & 16 ? 8 : 0);
  return d | (w & 4 ? 16 : 0);
};
function setWmd(p, d) {
  if (p[WM] < 8) { p[WM] = 8; p[LD_PIT] = 6; p[LD_SHP] = 40; p[LD_FLT] = 30; p[WMORE] &= ~112; }   // (the LFO's depths are the wheel's from here on)
  p[WM] = 8 | (d & 3 ? 1 : 0) | (d & 12 ? 2 : 0) | (d & 16 ? 4 : 0);
  p[WMORE] = (p[WMORE] & ~112) | ((d & 3) === 1 ? 64 : (d & 3) === 2 ? 32 : 0) | (d & 8 ? 16 : 0);
  p[LFS] = (lfsBase(p) & ~8) | ((d & 12) === 8 ? 8 : 0);
}
// a group of switches: get(p) the ones on, bit 0 the first; set(p, m); old(p): what a sound of before has that none of them says
const G = {
  dst: { n: ["FRQ A", "PW A", "FILT"], get: dst, set: (p, m) => { newKind(p); p[DST] = (p[DST] & ~7) | m; } },
  shape: { n: ["SAW", "TRI", "SQR"], get: lfo, set: (p, m) => { p[LFS] = (lfsBase(p) & 0x18) | 0x20 | m; } },
  wmF: { n: ["FRQ A", "FRQ B"], get: (p) => wmd(p) & 3, set: (p, m) => setWmd(p, (wmd(p) & ~3) | m) },
  wmR: { n: ["PW A", "PW B", "FILT"], get: (p) => wmd(p) >> 2, set: (p, m) => setWmd(p, (wmd(p) & 3) | m << 2) },
  wa: { n: ["SAW", "PLS"], get: wa, set: (p, m) => { newKind(p); p[WMORE] = (p[WMORE] & ~1) | (m === 3 ? 1 : 0); p[DST] = (p[DST] & ~16) | (m ? 0 : 16); p[WAVA] = (p[WAVA] & 2) | (m === 2 ? 1 : 0); } },
  sync: { n: ["SYNC"], get: (p) => (p[WAVA] & 2 ? 1 : 0), set: (p, m) => { p[WAVA] = (p[WAVA] & 1) | (m ? 2 : 0); } },
  wb: { n: ["SAW", "TRI", "PLS"], get: wb, set: (p, m) => setWb(p, m, low(p)) },
  mode: { n: ["LO FRQ", "KBD"], get: (p) => (low(p) ? 1 : 0) | (bKbd(p) ? 2 : 0), set: (p, m) => { if (low(p) !== !!(m & 1)) setWb(p, wb(p), m & 1); if (bKbd(p) !== !!(m & 2)) p[FRQA] ^= 64; } },
  kbd: { n: ["KBD"], get: (p) => (p[TRK] === 2 ? 1 : 0), set: (p, m) => { p[TRK] = m ? 2 : 0; }, old: (p) => (p[TRK] === 1 ? "1/2" : "") },
};
// CUTOFF's steps past its value: 1 .. 40 over a 127, 41 .. 80 under a 0 (40 - them); anywhere else they do not count
const cutn = (p) => { const n = p[CUTP]; return p[CUT] === 127 && n >= 1 && n <= 40 ? n : p[CUT] === 0 && n >= 41 && n <= 80 ? 40 - n : 0; };
// a dial over more than one value, or over one kept another way: {min (0), max, get, set, text}
// (what they say is what the unit's panel says: 0.0 .. 10 of the whole turn, lnp_ui.c lnp_panel_val; the values themselves stay inside)
const tenths = (a) => (a === 100 ? "10" : a === -100 ? "-10" : (a < 0 ? "-" : "") + Math.trunc(Math.abs(a) / 10) + "." + Math.abs(a) % 10);
const ten = (min, max) => (v) => tenths(Math.trunc((v - min) * 100 / (max - min)));
// a value's knob on that panel: counts and semitones as they are; the rest 0.0 .. 10, a signed one -10 .. 10
export function panelText(q, v) {
  if (q.max - q.min <= 64 && [0, 7].includes(q.fmt)) return v + (q.unit ? " " + q.unit.toUpperCase() : "");
  return tenths(q.min < 0 ? Math.trunc(v * 100 / (v < 0 ? -q.min : q.max)) : Math.trunc((v * 100 + (q.max >> 1)) / q.max));
}
// the values with a knob on the panel that this editor has in its common groups, by the panel's names
export const ONPANEL = { 9: "RATE", 38: "GLIDE", 81: "DECAY", 82: "SUSTAIN", 83: "RELEASE" };
// any other value, on the unit's common pages (params.c param_format): ms and s, Hz, %, dB. null: as the editor shows every engine's
const fix = (n, d) => (n / 10 ** d).toFixed(d).replace(/^(-?)0\./, "$1."), expo = (a, b, v) => a * b ** (v / 127);
export function unitText(q, v) {
  if (q.names && q.names.length) return null;
  const pct = (a) => (a > 0 ? "+" : "") + a + " %";
  switch (q.fmt) {
    case 1: return (q.max > 0 ? Math.trunc((v * 100 + (q.max >> 1)) / q.max) : v) + " %";
    case 2: return pct(Math.trunc((q.min ? v : v - 64) * 100 / 64));
    case 3: { const t = Math.round(expo(1, 10000, v) * 10); return t < 100 ? fix(t, 1) + " ms" : t < 10000 ? Math.trunc((t + 5) / 10) + " ms" : t < 100000 ? fix(Math.trunc(t / 100), 2) + " s" : fix(Math.trunc(t / 1000), 1) + " s"; }
    case 4: { const h = Math.round(expo(0.05, 800, v) * 1000); return (h < 1000 ? fix(h, 3) : h < 9995 ? fix(Math.trunc((h + 5) / 10), 2) : fix(Math.trunc((h + 50) / 100), 1)) + " Hz"; }
    case 6: { const x = (v - 112) * 5; return v <= 0 ? "OFF" : (x > -100 ? fix(x, 1) : String(Math.trunc((x - 5) / 10))) + " dB"; }
    case 15: return !v ? "OPEN" : v < 0 ? "LP" + Math.trunc((-v * 100 + 32) / 64) + " %" : "HP" + Math.trunc((v * 100 + 31) / 63) + " %";
    default: return null;
  }
}
const D = {
  cut: { min: -40, max: 167, get: (p) => clamp(p[CUT], 0, 127) + cutn(p), set: (p, v) => { p[CUT] = clamp(v, 0, 127); p[CUTP] = v > 127 ? v - 127 : v < 0 ? 40 - v : 0; }, text: ten(-40, 167) },
  fatk: { max: 154, get: (p) => p[FATK] + (p[FATK] === 127 ? clamp(p[FATP], 0, 27) : 0), set: (p, v) => { p[FATK] = Math.min(v, 127); p[FATP] = Math.max(v - 127, 0); }, text: ten(0, 154) },
  frqa: { max: 48, get: (p) => clamp(p[FRQA] & 63, 0, 48), set: (p, v) => { p[FRQA] = (p[FRQA] & 64) | v; }, text: (v) => v + " ST" },
  pwa: { max: 127, get: (p) => clamp(p[PW] + 64, 0, 127), set: (p, v) => { p[PW] = v - 64; }, text: ten(0, 127), def: 64 },
  pwb: { max: 127, get: (p) => (p[PWB] ? clamp(p[PWB], 1, 127) : 64), set: (p, v) => { p[PWB] = Math.max(v, 1); }, text: ten(0, 127), def: 64 },
  mixa: { max: 127, get: (p) => 127 - clamp(p[ACUT], 0, 127), set: (p, v) => { p[ACUT] = 127 - v; }, text: ten(0, 127), def: 127 },
};
export const SW = G, DIAL = D;
// the cells, rows of four: [key, label, help]: a group's or a dial's key, or a value's id; null: an empty place. wheel: the unit has one (SMK-37)
export const ROWS = {
  osc: [["A", ["frqa", "FREQ A"], ["wa", "WAVE A"], ["pwa", "WIDTH A"], ["sync", "SYNC"]],
    ["B", [TUNB, "FREQ B"], ["wb", "WAVE B"], ["pwb", "WIDTH B"], [FINEB, "FINE B"]],
    ["MIX", ["mode", "OSC B MODE"], ["mixa", "OSC A"], [MIXB, "OSC B"], [NOISE, "NOISE"]]],
  flt: [["P-M", [PMOD, "FILT ENV"], [PMB, "OSC B"], ["dst", "DEST"], ["shape", "LFO SHAPE"]],
    ["FLT", ["cut", "CUTOFF"], [RES, "RESONANCE"], [ED_FLT, "ENV AMOUNT"], ["kbd", "KEYBOARD"]]],
  wheel: [[WMIX, "SOURCE MIX"], ["wmF", "WHEEL FREQ"], ["wmR", "WHEEL DEST"]],
};
// LFO > WAVE's one wave and the switches are one thing here: the wave as a word when the switches say none or several, and one chosen as the common value
export const lfoWord = (p) => { if (!lfsOn(p)) return null; const m = p[LFS] & 7, w = { 1: 2, 2: 1, 4: 3 }[m]; return w ? { wave: w } : { word: m ? G.shape.n.filter((_, i) => m >> i & 1).join("+") : "OFF", m }; };
export function setWave(p, w) { p[LWAVE] = w; p[LFS] = p[LFS] & 8 ? 24 : 0; }
// what the pictures need (gr-e-polymod.js, gr-core.js's LFO)
export function picture(p) {
  const nk = !!p[DST], d = dst(p), l = low(p), w = wb(p);
  return { pro: {
    env: nk ? { hz: !!(d & 1), pw: !!(d & 2), fl: !!(d & 4) } : null, amtE: clamp(p[PMOD], 0, 127), amtB: nk ? clamp(p[PMB], 0, 127) : clamp(p[PMOD], 0, 127),
    a: wa(p), b: w, low: l, lowB: l && nk, semi: D.frqa.get(p), fine: clamp(p[FINEB], 0, 127) / 127, levelA: D.mixa.get(p) / 127, noise: clamp(p[NOISE], 0, 127) / 127,
    pwb: (0.49 * (D.pwb.get(p) - 64)) / 63, cutx: cutn(p) }, lfoMix: lfsOn(p) ? p[LFS] & 7 : null };
}
