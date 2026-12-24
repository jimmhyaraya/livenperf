// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Jimmhy Araya
// A preset of the Yei Edition (YE) as LIVEnPERF's, and back. (Prototype: nothing in the editor uses it yet.)
// Both firmwares play these synths with one engine (shared/engines/je_*.c); each keeps its values in its own places, and the
// YE has laws of its own for some of them (PM_LAW). So a value is moved to its place, and one with another law is changed to
// the value that sounds the same here; what cannot be said is in notes.
//
// The exchange file is a .lnpsound, which any LIVEnPERF editor opens, with one field more in its sound:
//   ye: { v: 1, home: "ye" | "lnp",          whose preset it is
//         engine, name, values: {P_LEVEL: 93, ...}, note, flags, cat     the YE's record, whole, by the names of its values
//         made: [96 values] | {values} }     the other side's values as the conversion gave them
// Coming home, a value still as "made" has it takes the original's, whole; one that was edited there is converted back.
export const YE_NAMES = ("P_LEVEL P_ATK P_DEC P_SUS P_REL P_ED_FLT P_ED_PIT P_ED_SHP P_ED_FX P_LRATE P_LWAVE P_LPHASE P_LFADE P_LD_PIT P_LD_FLT P_LD_SHP P_LD_AMP " +
  "P_AMODE P_ARATE P_AOCT P_AGATE P_ASWING P_APROB P_AHOLD P_AORDER P_ROOT P_SCALE P_QUANT P_TRANS P_SLEN P_SDIV P_SSWING P_SGATE P_DIST P_CHOR P_DLY P_REV " +
  "P_VOICE P_GLIDE P_PAN P_MUTE P_GLMODE P_PRIO P_ALLOC P_DETUNE P_SLCR P_SLPAT P_SLRATE P_SLDEPTH P_M1SRC P_M1DST P_M1AMT P_M2SRC P_M2DST P_M2AMT P_M3SRC P_M3DST P_M3AMT " +
  "P_M4SRC P_M4DST P_M4AMT P_FM1_ATK P_FM1_DEC P_FM1_SUS P_FM1_REL P_FM1_LEVEL P_FM2_ATK P_FM2_DEC P_FM2_SUS P_FM2_REL P_FM2_LEVEL P_FM3_ATK P_FM3_DEC P_FM3_SUS P_FM3_REL P_FM3_LEVEL " +
  "P_FM4_ATK P_FM4_DEC P_FM4_SUS P_FM4_REL P_FM4_LEVEL P_CHRD P_VOIC P_LN0 P_LN1 P_LN2 P_LN3 P_LN4 P_LN5 P_LN6 P_LN7 P_LSYNC P_LTRIG P_LPOL P_SQNT P_SPRD P_ITYPE P_IA P_IB P_IC P_IMIX " +
  "P_FTYPE P_ESYNC P_E0 P_E1 P_E2 P_E3 P_E4 P_E5 P_E6 P_E7").split(" ");
const DEF = { P_LEVEL: 104, P_ATK: 10, P_DEC: 70, P_SUS: 90, P_REL: 60, P_LRATE: 60, P_ARATE: 2, P_AOCT: 1, P_AGATE: 64, P_APROB: 127, P_SLEN: 16, P_SDIV: 2, P_SGATE: 64, P_DETUNE: 40, P_SLPAT: 1, P_SLRATE: 1,
  P_SLDEPTH: 127, P_SQNT: 1, P_IA: 64, P_IB: 96, P_IC: 96, P_IMIX: 127, ...Object.fromEntries([1, 2, 3, 4].flatMap((k) => [[`P_FM${k}_SUS`, 127], [`P_FM${k}_LEVEL`, 127]])), ...Object.fromEntries(Array.from({ length: 8 }, (_, i) => ["P_LN" + i, 127])) };
export const yeNamed = (p) => Object.fromEntries(YE_NAMES.map((n, i) => [n, p[i]]));
export const yeValues = (o) => YE_NAMES.map((n) => (o[n] ?? DEF[n] ?? 0));

import { J106_LAW } from "./gr-j106.js";
const clamp = (v, a, b) => Math.max(a, Math.min(b, Math.round(v))), LNP_LEVEL = 104, AT0 = 2085, X = (k) => 72 + k;
const near = (f, want, a, b) => { let r = a; for (let i = a; i <= b; i++) if (Math.abs(Math.log(f(i) / want)) < Math.abs(Math.log(f(r) / want)) - 1e-9) r = i; return r; };
// GLIDE, ms an octave: the YE's twice every 15.4 steps (voice.c gl_rate), LIVEnPERF's TIME_MS (tools/gen_tables.py)
const yeGlide = (g) => 192 * 65536 / Math.floor(440 * 2 ** (((1954 - Math.trunc(g * 25 / 2)) / 16 - 69) / 12) / 44100 * 2 ** 32 / 1024) * 32 / 44.1, lnpGlide = (g) => 10000 ** (g / 127);

// ---- the values that both have under other numbers and that mean the same: [YE's name, LIVEnPERF's id, least, most]
const SAME = [["P_ATK", 1], ["P_SUS", 3], ["P_ED_SHP", 7], ["P_LRATE", 9], ["P_LWAVE", 10], ["P_LPHASE", 11], ["P_LFADE", 12], ["P_LD_PIT", 13], ["P_LD_FLT", 14], ["P_LD_SHP", 15], ["P_LD_AMP", 16],
  ["P_AMODE", 17, 0, 14], ["P_ARATE", 18, 0, 5], ["P_AOCT", 19], ["P_AGATE", 20], ["P_ASWING", 21], ["P_APROB", 22], ["P_AHOLD", 23, 0, 1], ["P_AORDER", 24], ["P_ROOT", 25], ["P_SCALE", 26], ["P_QUANT", 27, 0, 2],
  ["P_TRANS", 28], ["P_SLEN", 29], ["P_SDIV", 30, 0, 8], ["P_SSWING", 31], ["P_SGATE", 32], ["P_DIST", 33], ["P_CHOR", 34], ["P_DLY", 35], ["P_REV", 36], ["P_VOICE", 37], ["P_PAN", 39], ["P_MUTE", 40], ["P_GLMODE", 41], ["P_PRIO", 42], ["P_ALLOC", 43],
  ["P_DETUNE", 44], ["P_SLCR", 45], ["P_SLPAT", 46], ["P_SLRATE", 47], ["P_SLDEPTH", 48], ["P_ITYPE", 53], ["P_IA", 54], ["P_IB", 55], ["P_IC", 56], ["P_IMIX", 57], ["P_FTYPE", 58], ["P_ESYNC", 59], ["P_LSYNC", 60], ["P_LTRIG", 61], ["P_LPOL", 62]];
const CHORD = { 0: 0, 1: 1, 2: 2, 8: 4, 9: 5 };                   // (OFF DIA3 DIA7 SUS4 POW)
// what the YE has and LIVEnPERF does not: said when it is in use
const ONLY = [["matrix", ["P_M1SRC", "P_M2SRC", "P_M3SRC", "P_M4SRC"]], ["spread", ["P_SPRD"]], ["envPitch", ["P_ED_PIT"]]];
// a group: {k, ye: [names], lnp: [ids], to(o, x, note), from(x, o, note), on: [ids it depends on]}
const same = SAME.map(([n, id, a, b]) => ({ k: n, ye: [n], lnp: [id], to(o, x, note) { x[id] = a === undefined ? o[n] : clamp(o[n], a, b); if (x[id] !== o[n]) note("range", n, o[n], x[id]); },
  from(x, o, note) { const m = n === "P_AMODE" ? 14 : n === "P_AHOLD" ? 1 : Infinity; o[n] = Math.min(x[id], m); if (o[n] !== x[id]) note("range", n, x[id], o[n]); } }));
const COMMON = [...same,
  { k: "GLIDE", ye: ["P_GLIDE"], lnp: [38], on: [37], to(o, x) { x[38] = o.P_GLIDE ? near(lnpGlide, yeGlide(o.P_GLIDE), 1, 127) : 0; }, from(x, o) { o.P_GLIDE = x[38] ? near(yeGlide, lnpGlide(x[38]), 1, 127) : 0; } },
  { k: "CHORD", ye: ["P_CHRD", "P_VOIC"], lnp: [49], to(o, x, note) { x[49] = CHORD[o.P_CHRD] ?? 0; if (!(o.P_CHRD in CHORD) || o.P_VOIC) note("chord", "P_CHRD", o.P_CHRD, x[49]); },
    from(x, o, note) { const k = Object.keys(CHORD).find((c) => CHORD[c] === x[49]); o.P_CHRD = +(k ?? 0); o.P_VOIC = 0; if (k === undefined) note("chord", "P_CHRD", x[49], 0); } },
  // the sound's level: the YE's LEVEL is the preset's; LIVEnPERF's LEVEL is the part's (104) and the preset has a trim (P_ED_FX), both 1/2 dB a step.
  // LIVEnPERF levels its own presets some 11 dB higher (the 12 that both have: 22 steps, the median)
  { k: "LEVEL", ye: ["P_LEVEL"], lnp: [8], to(o, x, note, up) { const v = o.P_LEVEL - LNP_LEVEL + up; x[8] = clamp(v, -64, 63); if (x[8] !== v) note("most", "LEVEL", o.P_LEVEL, x[8]); }, from(x, o, note, up) { o.P_LEVEL = clamp(LNP_LEVEL - up + x[8], 0, 127); } }];

// ---- J-PRO (YE eng_polymod.c, engine 15; LIVEnPERF 2.7 eng_polymod.c, 13). The YE's laws, by PM_LAW: 1 the shared engine's, as LIVEnPERF;
// 2, 3 the original's programs: longer DECAY / RELEASE, more ENV AMOUNT, LO FREQ and B's bends as measured on the original
const law = (o) => o.P_FM2_ATK, full = (o) => law(o) === 3 && o.P_FM1_LEVEL !== 127, isLow = (w) => (w & 3) === 3;
const FENV3 = (128 + 191) / 256;                                      // (PRO_FENV: 11.2 octaves for 9)
const loHz = (t) => (Math.trunc(t * t / 4) + 1) * 24348 / 2 ** 32 * 44100;
const LO = [[0, 0], [11, 745], [14, 878], [20, 1072], [43, 1908]], yeLoHz = (t) => { let i = 1; while (i < 4 && t > LO[i][0]) i++; const [a, b] = LO[i - 1], [c, d] = LO[i]; return 51227 / 2 ** 32 * 44100 * 2 ** ((b + (d - b) * (t - a) / (c - a)) / 192); };
const bend = (dst) => (dst & 1 ? "pitch" : dst & 4 ? "filter" : dst & 2 ? "pw" : "");      // (B's amount is one for its three destinations: the first that is on, in the order they are heard)
const pmb = (v, dst, low, back) => { const b = bend(dst); if (!b || b === "pitch") return v; if (b === "pw") return back ? v * 142 / 57 : v * 57 / 142;
  return low ? (back ? Math.cbrt(v * 99 * 16129 / 50) : v * 50 * v * v / 16129 / 99) : back ? v * 99 / 160 : v * 160 / 99; };
const T = 165 / 127, stay = (v, note, k, w, a, b) => { const r = clamp(v, a, b); if (Math.round(v) !== r) note("most", k, w, r); return r; };
const time = (k, n, id) => ({ k, ye: [n], lnp: [id], to(o, x, note) { x[id] = law(o) >= 2 ? stay(o[n] * T, note, k, o[n], 0, 127) : o[n]; }, from(x, o) { o[n] = law(o) >= 2 ? clamp(x[id] / T, 0, 127) : x[id]; } });
// RELEASE off (PRO_PMDST's bit 6 with 3): the short one, whatever the two knobs say; LIVEnPERF has no switch: both short
const relOff = (o) => (o.P_FM3_REL & 72) === 72;
const rel = (k, n, id) => { const t = time(k, n, id); return { ...t, ye: [n, "relOff"], to(o, x, note) { t.to(o, x, relOff(o) ? () => {} : note); if (relOff(o) && x[id] > 40) { x[id] = 40; note("relOff", k, o[n], 40); } }, from(x, o) { t.from(x, o); if (x[id] > 40) o.P_FM3_REL &= ~64; } }; };
const one = (n, k, f = (v) => v, g = f) => ({ k: n, ye: [n], lnp: [X(k)], to(o, x) { x[X(k)] = f(o[n]); }, from(x, o) { o[n] = g(x[X(k)]); } });
const PRO = {
  ye: 15, lnp: "J-PRO", own: 24, np: 72, louder: 22,
  groups: [
    ...[0, 1, 4, 5, 7].map((k) => ({ k: "P_E" + k, ye: ["P_E" + k], lnp: [64 + k], to(o, x) { x[64 + k] = o["P_E" + k]; }, from(x, o) { o["P_E" + k] = x[64 + k]; } })),
    { k: "FREQ B", ye: ["P_E2"], lnp: [66], on: [65], to(o, x, note) { const v = o.P_E2; if (isLow(o.P_E1) && full(o)) { x[66] = near(loHz, yeLoHz(v), 0, 36); const c = Math.abs(Math.log2(loHz(x[66]) / yeLoHz(v))); if (c > 1 / 24) note("loFreq", "FREQ B", v, x[66], +(100 * (2 ** c - 1)).toFixed(0)); } else x[66] = stay(v, note, "FREQ B", v, 0, 36); },
      from(x, o) { o.P_E2 = isLow(x[65]) && full(o) ? near(yeLoHz, loHz(x[66]), 0, 43) : x[66]; } },
    // LO FREQ stored before the YE's 0.7: B not in the mixer, a triangle whatever its waves say
    { k: "MIX B", ye: ["P_E3"], lnp: [67], on: [65], to(o, x) { x[67] = isLow(o.P_E1) && o.P_FM1_LEVEL === 127 ? 0 : o.P_E3; }, from(x, o) { o.P_E3 = x[67]; } },
    { k: "CUTOFF", ye: ["P_E6", "P_FM1_LEVEL"], lnp: [70, X(17)], to(o, x) { x[70] = o.P_E6; const n = o.P_FM1_LEVEL; x[X(17)] = law(o) === 3 && ((o.P_E6 === 127 && n >= 1 && n <= 40) || (o.P_E6 === 0 && n >= 41 && n <= 80)) ? n : 0; },
      from(x, o, note) { o.P_E6 = x[70]; o.P_FM1_LEVEL = law(o) === 3 ? x[X(17)] : 0; if (x[X(17)] && law(o) !== 3) note("most", "CUTOFF", x[70] + "+" + x[X(17)], x[70]); } },
    time("DECAY", "P_DEC", 2), rel("RELEASE", "P_REL", 4), time("F DECAY", "P_FM1_DEC", X(9)), rel("F RELEASE", "P_FM1_REL", X(11)),
    { k: "ENV AMT", ye: ["P_ED_FLT"], lnp: [5], to(o, x, note) { x[5] = law(o) === 3 ? stay(o.P_ED_FLT * FENV3, note, "ENV AMT", o.P_ED_FLT, -64, 63) : o.P_ED_FLT; }, from(x, o) { o.P_ED_FLT = law(o) === 3 ? clamp(x[5] / FENV3, -64, 63) : x[5]; } },
    { k: "F ATTACK", ye: ["P_FM1_ATK", "P_FM2_LEVEL"], lnp: [X(8), X(18)], to(o, x) { x[X(8)] = o.P_FM1_ATK; const n = o.P_FM2_LEVEL; x[X(18)] = o.P_FM1_ATK === 127 && n >= 1 && n <= 27 ? n : 0; }, from(x, o) { o.P_FM1_ATK = x[X(8)]; o.P_FM2_LEVEL = x[X(18)] || 127; } },
    one("P_FM1_SUS", 10), one("P_FM2_DEC", 1, (v) => (v === 1 ? 0 : v === 2 ? 2 : 1), (v) => (v === 0 ? 1 : v === 2 ? 2 : 0)), one("P_FM2_SUS", 12, (v) => 127 - v), one("P_FM2_REL", 2), one("P_ED_FX", 0),
    { ...one("P_FM3_ATK", 3), on: [65], to(o, x) { x[X(3)] = isLow(o.P_E1) && o.P_FM1_LEVEL === 127 ? o.P_FM3_ATK & ~14 : o.P_FM3_ATK; } }, one("P_FM3_DEC", 4), one("P_FM4_REL", 7), one("P_FM4_DEC", 13),
    { k: "PM DEST", ye: ["dst"], lnp: [X(5)], to(o, x) { x[X(5)] = o.P_FM3_REL & 63; }, from(x, o) { o.P_FM3_REL = (o.P_FM3_REL & 64) | x[X(5)]; } },
    { k: "PM OSC B", ye: ["P_FM4_ATK"], lnp: [X(6)], on: [X(5), 65], to(o, x, note) { const v = o.P_FM4_ATK, d = o.P_FM3_REL & 7; x[X(6)] = full(o) ? stay(pmb(v, d, isLow(o.P_E1)), note, "PM OSC B", v, 0, 127) : v; if (full(o) && v && [1, 2, 4].filter((b) => d & b).length > 1) note("bends", "PM OSC B", v, x[X(6)]); },
      from(x, o) { o.P_FM4_ATK = full(o) ? clamp(pmb(x[X(6)], x[X(5)] & 7, isLow(x[65]), true), 0, 127) : x[X(6)]; } },
    { k: "LFO SHAPE", ye: ["P_FM3_SUS"], lnp: [X(14)], to(o, x, note) { const v = o.P_FM3_SUS; x[X(14)] = v >= 16 && v <= 63 ? v : 0; if ((v & 0x70) === 0x30 && v & 5 && !full(o)) note("lfoUp", "LFO SHAPE", v, v); }, from(x, o, note) { const v = x[X(14)]; o.P_FM3_SUS = v >= 16 ? v : 127; if ((v & 0x70) === 0x30 && v & 5 && !full(o)) note("lfoUp", "LFO SHAPE", v, v); } },
    one("P_FM4_LEVEL", 16, (v) => (v < 8 ? 8 + v : 0), (v) => (v >= 8 ? v - 8 : 127)), one("P_FM4_SUS", 15, (v) => (v >= 1 && v <= 100 ? v : 0), (v) => v || 127),
  ],
  // (T_GLIDE: the original's programs glide in UNISON only; before PM_LAW the filter had the volume's envelope)
  after(o, x, note) {
    if (law(o) >= 2 && o.P_VOICE !== 3) x[38] = 0;
    if (!law(o)) { note("law0", "PM_LAW", 0, 1); if (!o.P_FM1_ATK && !o.P_FM1_DEC && o.P_FM1_SUS === 127 && !o.P_FM1_REL) [1, 2, 3, 4].forEach((i, k) => { x[X(8 + k)] = x[i]; }); }
    // the original's pulse closes: at the ends of its width, and where the envelope, B or the wheel push it past; LIVEnPERF's stops at 4 %
    const aP = o.P_E0 & 1 || o.P_FM3_ATK & 1, bP = isLow(o.P_E1) ? o.P_FM3_ATK & 8 : o.P_E1 === 2 || o.P_FM3_ATK & 8, wide = (v) => Math.abs(v) > 58, d = o.P_FM3_REL & 2;
    if (full(o) && aP && (wide(o.P_ED_FX) || (d && (o.P_E4 || o.P_FM4_ATK)))) note("pulse", "PW A", o.P_ED_FX, x[X(0)]);
    if (full(o) && bP && o.P_E3 && o.P_FM3_DEC && wide(o.P_FM3_DEC - 64)) note("pulse", "PW B", o.P_FM3_DEC, x[X(4)]);
    if (o.P_VOICE === 3) note("unison", "VOICES", 5, 8);
  },
  born: (o) => { o.P_FM2_ATK = 1; o.P_FM1_LEVEL = 0; },            // (one that LIVEnPERF made: its law is the YE's 1)
};
// ---- J-106 (YE eng_juno.c, engine 13; LIVEnPERF eng_dco.c, 14): the same engine, its values in other places. The YE keeps the patch's model
// where LIVEnPERF has the level's trim (P_ED_FX): 2 the 106, 3 the Juno-60 (its patches 129 to 256), 0 and 1 what was saved before the YE's 0.6.4.
// But for 2, ATK DEC REL, the LFO's RATE and DELAY are times, not the 106's sliders: to the slider that takes as long
const J = (o) => o.P_ED_FX, slid = (o) => J(o) === 2, ms = (v) => 10000 ** (v / 127), hz = (v) => 0.05 * 800 ** (v / 127);
const K60 = [[0, 0], [30, 13], [58, 32], [72, 46], [85, 65], [90, 76], [97, 97], [104, 110], [106, 116], [117, 127], [127, 127]];                                                         // (the 60's RES -> the 106's with as much resonance)
const line = (pt, v, a, b) => { let i = 1; while (i < pt.length - 1 && v > pt[i][a]) i++; const p = pt[i - 1], q = pt[i]; return p[b] + ((q[b] - p[b]) * (v - p[a])) / (q[a] - p[a]); };
const half = (v) => { const [a, b] = J106_LAW.delay(v); return a + b / 2; };       // (DELAY: until the LFO is half way in)
const slider = (k, n, id, of, sync) => ({ k, ye: [n], lnp: [id], on: [sync === "P_ESYNC" ? 59 : 60], to(o, x, note) { const v = o[n]; if (slid(o) || o[sync]) { x[id] = v; return; } x[id] = of.to(v); const c = of.off(v, x[id]); if (c > 1.25) note("time", k, v, x[id], +c.toFixed(1)); },
  from(x, o) { o[n] = slid(o) || x[sync === "P_ESYNC" ? 59 : 60] ? x[id] : of.from(x[id]); } });
const by = (f, g, z = false) => ({ to: (v) => (z && !v ? 0 : near(f, g(v), 0, 127)), from: (v) => (z && !v ? 0 : near(g, f(v), 0, 127)), off: (v, s) => (z && !v ? 1 : Math.exp(Math.abs(Math.log(f(s) / g(v))))) });
const FALL = Array.from({ length: 128 }, (_, i) => J106_LAW.fall(i).ms), fall = by((s) => FALL[s], ms);
const at64 = (k, n, id) => ({ k, ye: [n], lnp: [id], to(o, x, note) { x[id] = clamp(o[n], -64, 63); if (x[id] !== o[n]) note("range", k, o[n], x[id]); }, from(x, o) { o[n] = x[id]; } });
const place = (n, id) => ({ k: n, ye: [n], lnp: [id], to(o, x) { x[id] = o[n]; }, from(x, o) { o[n] = x[id]; } });
const J106 = {
  ye: 13, lnp: "J-106", own: 2, np: 72, louder: 26,
  groups: [
    place("P_E0", 64), place("P_E2", 66), place("P_E3", 67), place("P_E6", 68), place("P_E4", 69), place("P_E7", X(0)), place("P_FTYPE", X(1)), place("P_ED_FLT", 5),
    { k: "RES", ye: ["P_E5"], lnp: [70], to(o, x) { x[70] = J(o) & 1 ? clamp(line(K60, o.P_E5, 0, 1), 0, 127) : o.P_E5; }, from(x, o) { o.P_E5 = J(o) & 1 ? clamp(line(K60, x[70], 1, 0), 0, 127) : x[70]; } },
    { k: "CHORUS", ye: ["P_CHOR"], lnp: [71], to(o, x) { x[71] = o.P_CHOR > 3 ? 2 : o.P_CHOR; }, from(x, o) { o.P_CHOR = x[71]; } },
    // PWM is by hand or by the LFO, as the 106's switch: with the LFO on it, PWM's own value waits; LIVEnPERF adds the two
    { k: "PWM", ye: ["P_E1", "P_LD_SHP"], lnp: [65, 15], to(o, x, note) { const l = o.P_LD_SHP; x[15] = clamp(l, -64, 63); if (x[15] !== l) note("range", "PWM LFO", l, x[15]); x[65] = l ? 0 : o.P_E1; if (l && o.P_E1) note("waits", "PWM", o.P_E1, 0); },
      from(x, o, note) { const l = x[15]; o.P_LD_SHP = l && x[65] ? clamp(l + x[65], -64, 64) : l; if (!l) o.P_E1 = x[65]; else if (x[65]) note("waits", "PWM", x[65], o.P_LD_SHP); } },
    at64("PWM ENV", "P_ED_SHP", 7),
    { k: "VCF LFO", ye: ["P_LD_FLT"], lnp: [14], to(o, x, note) { const v = J(o) & 2 ? o.P_LD_FLT : o.P_LD_FLT / 2; x[14] = clamp(v, -64, 63); if (J(o) & 2 && x[14] !== v) note("range", "VCF LFO", v, x[14]); }, from(x, o) { o.P_LD_FLT = J(o) & 2 ? x[14] : clamp(x[14] * 2, -64, 64); } },
    slider("ATTACK", "P_ATK", 1, by(J106_LAW.atkMs, ms), "P_ESYNC"), slider("DECAY", "P_DEC", 2, fall, "P_ESYNC"), slider("RELEASE", "P_REL", 4, fall, "P_ESYNC"),
    slider("LFO RATE", "P_LRATE", 9, by(J106_LAW.hz, hz), "P_LSYNC"), slider("LFO DELAY", "P_LFADE", 12, by(half, (v) => ms(v) / 2, true), "P_NONE"),
  ],
  after(o, x, note) { if (J(o) === 3) note("sixty", "MODEL", 3, 2); else if (J(o) < 2) note("law0", "MODEL", J(o), 2); },
  born: (o) => { o.P_ED_FX = 2; },
};
export const SYNTHS = { "J-PRO": PRO, "J-106": J106 };
export const synthOf = (yeEngine) => Object.values(SYNTHS).find((s) => s.ye === yeEngine);

const groups = (s) => { const own = new Set(s.groups.flatMap((g) => g.ye)); return [...COMMON.filter((g) => !g.ye.some((n) => own.has(n)) || g.k === "LEVEL"), ...s.groups]; };
const noter = () => { const l = []; return [l, (why, what, was, now, x) => l.push({ why, what, was, now, ...(x === undefined ? {} : { by: x }) })]; };
const copy = (o, y0, n) => { if (n === "relOff") o.P_FM3_REL = (o.P_FM3_REL & ~64) | (y0.P_FM3_REL & 64); else if (n === "dst") o.P_FM3_REL = (o.P_FM3_REL & 64) | (y0.P_FM3_REL & ~64); else o[n] = y0[n]; };

// a YE's values (by name) -> {p: LIVEnPERF's 96, notes}
export function toLnp(s, o) {
  const x = new Array(96).fill(0), [notes, note] = noter(); x[0] = LNP_LEVEL; x[63] = AT0;
  for (const g of groups(s)) g.to(o, x, note, s.louder);
  s.after(o, x, note);
  for (const [why, ns] of ONLY) if (ns.some((n) => o[n])) note("only", why, ns.map((n) => o[n]).join(), 0);
  return { p: x, notes };
}
// LIVEnPERF's 96 -> {values (by name), notes}. ye: the record it came from (its law, what LIVEnPERF has no place for); made: the 96 that were made of it: what is still so goes back as it was
export function toYe(s, x, ye = null, made = null) {
  const o = yeNamed(yeValues(ye || {})), [notes, note] = noter(); if (!ye) s.born(o);
  for (const g of groups(s)) if (!made || [...g.lnp, ...(g.on || [])].some((id) => x[id] !== made[id])) g.from(x, o, note, s.louder);
  if (!ye || (made && x[63] !== made[63])) if (x[63] !== AT0) note("only", "aftertouch", x[63], 0);
  for (const id of [50, 51, 52]) if (x[id] && (!made || x[id] !== made[id])) note("only", ["TONE", "STRUM", "VLEAD"][id - 50], x[id], 0);
  return { values: o, notes };
}
// a LIVEnPERF preset that went to the YE and comes back: x0, its own 96; made, the YE's values that were made of it
export function backToLnp(s, o, x0, made) {
  const x = x0.slice(), t = new Array(96).fill(0), [notes, note] = noter();
  for (const g of groups(s)) { const mv = (n) => (n === "relOff" ? [o.P_FM3_REL & 64, made.P_FM3_REL & 64] : n === "dst" ? [o.P_FM3_REL & 63, made.P_FM3_REL & 63] : [o[n], made[n]]);
    if (g.ye.some((n) => { const [a, b] = mv(n); return a !== b; }) || (g.on || []).some((id) => groups(s).some((h) => h.lnp.includes(id) && h.ye.some((n) => { const [a, b] = mv(n); return a !== b; })))) { g.to(o, t, note, s.louder); for (const id of g.lnp) x[id] = t[id]; } }
  return { p: x, notes };
}

// ---- the exchange file's sound (js/soundfile.js: {name, kind, engine, np, p: 72, x: 24}) with its ye
const snd = (s, name, p, cat) => ({ name, kind: 1, ...(cat ? { cat } : {}), engine: s.lnp, np: s.np, p: p.slice(0, 72), x: p.slice(72) });
export const FILE = (sounds) => ({ format: "livenperf-sound", version: 1, from: { firmware: "2.7", board: 1, pcount: 72, pe0: 64 }, sounds });
// r: the YE's record {engine, name, p, note, flags, cat}
export function fileFromYe(r) {
  const s = synthOf(r.engine); if (!s) return null; const values = yeNamed(r.p), c = toLnp(s, values);
  return { ...snd(s, r.name, c.p), ye: { v: 1, home: "ye", engine: r.engine, name: r.name, values, note: r.note || [], flags: r.flags || [], cat: r.cat || 0, made: c.p }, notes: c.notes };
}
export function fileFromLnp(d) {
  const s = SYNTHS[d.engine]; if (!s) return null; const c = toYe(s, d.p);
  return { ...snd(s, d.name, d.p, d.cat), ye: { v: 1, home: "lnp", engine: s.ye, name: d.name, values: c.values, note: [], flags: [], cat: 0, made: d.p.slice() }, notes: c.notes };
}
// a file's sound (its p and x maybe edited on a LIVEnPERF) as the YE's record
export function yeOfFile(f) {
  const s = SYNTHS[f.engine], x = [...f.p, ...f.x]; const c = f.ye ? (f.ye.home === "ye" ? toYe(s, x, f.ye.values, f.ye.made) : toYe(s, x)) : toYe(s, x);
  return { engine: s.ye, name: f.name, p: yeValues(c.values), note: f.ye ? f.ye.note : [], flags: f.ye ? f.ye.flags : [], cat: f.ye ? f.ye.cat : 0, notes: c.notes };
}
// the YE's record of a preset whose file is f, maybe edited there, as LIVEnPERF's
export function lnpOfYe(r, f = null) {
  const s = synthOf(r.engine), o = yeNamed(r.p);
  return f && f.ye && f.ye.home === "lnp" ? backToLnp(s, o, f.ye.made, f.ye.values) : toLnp(s, o);
}
