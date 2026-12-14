// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA
// LIVEnPERF editor: another synth's patch, once read into a plain description (js/surge.js, js/odin.js), as a
// LIVEnPERF sound. The engine: Product Owner's rules (community/spec-surge-odin-es.txt, section 3), the first that fits:
//   organ -> WHEEL; chip -> CHIP; mono resonant short bass -> ACID; FM -> OPS4; wavetable -> WAVE; saw with 3+ unison
//   voices -> SUPERSAW; mono low-pass -> LADDER; poly with oscillator 2 at an interval -> POLYMOD; band / high-pass or
//   loud noise -> ANALOG (the track's FTYPE); the rest, poly low-pass -> DCO. Notch, comb, formant: left out.
// The firmware's scales (Core, community/escalas-motores-core.txt): CUT = 127 ln(fc/30) / ln(533.3) at C4; one
// ENV > FLT step = one CUT step (1.17 a semitone); times v = 127 log10(ms) / 4; DCO's cutoff through the 106's curve.
//
// desc: { name, cat, folder, mono, legato, glide (s), oscs: [{ wave: saw|sqr|tri|sin|wt|fm|chip|noise|multi|other,
//   semi (from the first), cents, lvl (0..1 of the first), pw (0..1), voices, detune (cents), wt (table name), pos (0..1),
//   fm: {r1, r2, amt (0..1), fb (0..1)} }], noise (0..1), filter: { fam: none|lp|hp|bp|other, hz, res (0..1), env
//   (semitones) }, amp: {a, d, s, r} (s, 0..1), fenv: {a, d, s, r}, fx: {delay, reverb, chorus, dist, rotary},
//   lfo: {hz, wave (0 sine 1 tri 2 saw 3 square), dest: cut|pitch|amp, depth (semitones for cut / pitch, 0..1 for amp)},
//   trans (semitones), drop: [what is left out] }

const P = { LEVEL: 0, ATK: 1, DEC: 2, SUS: 3, REL: 4, ED_FLT: 5, LRATE: 9, LWAVE: 10, LD_PIT: 13, LD_FLT: 14, LD_AMP: 16,
  TRANS: 28, DIST: 33, CHOR: 34, DLY: 35, REV: 36, VOICE: 37, GLIDE: 38, FTYPE: 58 };
// (1.4.1) LADDER's oscillator 2 at an interval; off for firmware before it (the packs made for 1.4)
export let LADDER_IV = true;
export const setLadderIv = (on) => { LADDER_IV = !!on; };
export const c = (v, lo = 0, hi = 127) => Math.max(lo, Math.min(hi, Math.round(v)));
export const FLT_PER_SEMI = 127 / (12 * Math.log2(16000 / 30));
export const cutHz = (hz) => c((127 * Math.log(Math.max(30, hz) / 30)) / Math.log(16000 / 30));
export const timeIndex = (sec) => (sec <= 0.001 ? 0 : c((127 * Math.log10(sec * 1000)) / 4));
const lfoIndex = (hz) => c((127 * Math.log(Math.max(0.05, hz) / 0.05)) / Math.log(800));
const DCO_HZ = [5, 10, 19, 38, 60, 108, 196, 373, 676, 1285, 2326, 4424, 8008, 15000];
const dcoCut = (hz) => { let k = 0; while (k < DCO_HZ.length - 2 && DCO_HZ[k + 1] < hz) k++;
  const a = DCO_HZ[k], b = DCO_HZ[k + 1], f = Math.max(0, Math.min(1, Math.log(Math.max(1, hz) / a) / Math.log(b / a))); return c((k + f) * 8); };
const RAT = [0.5, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16];
const nearRatio = (r) => RAT.reduce((b, x, i) => (Math.abs(x - r) < Math.abs(RAT[b] - r) ? i : b), 1);

export function chooseEngine(d) {
  const o = d.oscs, o1 = o[0], o2 = o[1], nm = `${d.name} ${d.folder}`, f = d.filter.fam;
  const interval = o2 ? Math.round(o2.semi) : 0;
  if (/organ/i.test(nm)) return "WHEEL";
  if (/chip|8.?bit|gameboy|\bnes\b/i.test(nm) || o1.wave === "chip") return "CHIP";
  if (d.cat === "BASS" && d.mono && o.slice(1).every((x) => x.semi <= -12) && /saw|sqr/.test(o1.wave) && d.filter.res > 0.5 && Math.abs(d.filter.env) > 12 && f === "lp") return "ACID";
  if (o.some((x) => x.wave === "fm")) return "OPS4";
  if (f === "hp" || f === "bp" || d.noise > 0.5) return "ANALOG";
  if (o1.wave === "wt") return "WAVE";
  if (o1.wave === "multi" || (o1.wave === "saw" && (o1.voices || 1) >= 3)) return "SUPERSAW";
  if (d.mono) return "LADDER";
  if (o2 && interval > 0 && interval <= 36 && interval % 12 !== 0) return "POLYMOD";
  return "DCO";
}

// -> { ok: true, name, cat, engine, p: {id: value, e: [8, null = the INIT's]}, approx } | { ok: false, name, why }
export function buildSound(d) {
  const no = (why) => ({ ok: false, name: d.name, why });
  if (!d.oscs.length) return no("no oscillator");
  if (d.filter.fam === "other") return no("filter: " + (d.filter.what || "other"));
  if (Math.abs(d.trans || 0) > 24) return no("transpose past 2 octaves");
  const engine = chooseEngine(d), o = d.oscs, o1 = o[0], o2 = o[1], approx = [...(d.drop || [])];
  const interval = o2 ? Math.round(o2.semi) : 0;
  const f = d.filter, open = f.fam === "none";
  const cut = open ? 127 : cutHz(f.hz), res = open ? 0 : c(f.res * 127), env = open ? 0 : f.env;
  const p = {};
  const useF = Math.abs(env) > 12 && /^(BASS|PLCK|KEYS)$/.test(d.cat) && d.fenv;
  const e = useF ? d.fenv : d.amp;
  p[P.ATK] = timeIndex(e.a); p[P.DEC] = timeIndex(e.d); p[P.SUS] = c(127 * e.s); p[P.REL] = timeIndex(e.r);
  p[P.ED_FLT] = c(env * FLT_PER_SEMI, -64, 63);
  p[P.TRANS] = c(d.trans || 0, -24, 24);
  p[P.VOICE] = d.mono ? (d.legato ? 2 : 1) : 0;
  p[P.GLIDE] = d.glide > 0.001 ? timeIndex(d.glide) : 0;
  const fx = d.fx || {};
  p[P.DLY] = fx.delay ? 35 : 0; p[P.REV] = fx.reverb ? 45 : 0; p[P.CHOR] = fx.chorus ? 50 : 0; p[P.DIST] = fx.dist ? 25 : 0;
  if (d.lfo) {
    p[P.LRATE] = lfoIndex(d.lfo.hz); p[P.LWAVE] = [0, 1, 3, 2][d.lfo.wave | 0] ?? 0;
    if (d.lfo.dest === "cut") p[P.LD_FLT] = c(d.lfo.depth * FLT_PER_SEMI, -64, 63);
    else if (d.lfo.dest === "pitch") p[P.LD_PIT] = c(d.lfo.depth * 16, -64, 63);
    else p[P.LD_AMP] = c(Math.abs(d.lfo.depth) * 64);
  }
  const lv = (x) => Math.max(0, Math.min(1, x.lvl));
  const sub = o2 && interval === -12 ? lv(o2) : 0;
  const shp = (x) => (x.wave === "sqr" ? "sqr" : x.wave === "tri" ? "tri" : x.wave === "sin" ? "sin" : "saw");
  if (engine === "WHEEL") {
    const reg = /gospel/i.test(d.name) ? 6 : /jazz|smooth/i.test(d.name) ? 3 : /rock|dirty|drive|dist/i.test(d.name) ? 7 : /church|chapel|pipe/i.test(d.name) ? 12 : /full/i.test(d.name) ? 15 : 4;
    p.e = [reg, null, null, null, null, null, fx.dist ? 40 : null, fx.rotary || fx.chorus ? 2 : 1];
  } else if (engine === "CHIP") {
    p.e = [null, { sqr: 0, tri: 1, saw: 2, sin: 1 }[shp(o1)], o1.wave === "sqr" && o1.pw != null ? c(o1.pw * 127) : null, null, null, null, null, cut];
  } else if (engine === "ACID") {
    p.e = [shp(o1) === "sqr" ? 1 : 0, cut, res, c(Math.abs(env) * FLT_PER_SEMI * 2), c((d.fenv ? d.fenv.d : 0.5) / 4.6 / 0.203 - 2), null, fx.dist ? 60 : null, 0];
  } else if (engine === "OPS4") {
    const m = o.find((x) => x.wave === "fm");
    p.e = [null, nearRatio(m.fm.r1 || 1), nearRatio(m.fm.r2 || 1), null, c((m.fm.amt || 0) * 127), null, c((m.fm.fb || 0) * 127), null];
    approx.push("FM ratios to the nearest of OPS4's");
  } else if (engine === "ANALOG") {
    p[P.FTYPE] = f.fam === "bp" ? 1 : f.fam === "hp" ? 2 : 0;
    const W = { saw: 0, sqr: o1.pw != null && Math.abs(o1.pw - 0.5) > 0.1 ? 4 : 1, tri: 2, sin: 3 }[shp(o1)];
    p.e = [W, o2 && interval === 0 ? c(Math.abs(o2.cents || 0)) : null, o2 && interval === 0 ? c(64 * lv(o2)) : 0, c(d.noise * 127), cut, res, fx.dist ? 30 : null, null];
    if (o2 && interval !== 0 && interval !== -12) approx.push(`oscillator 2 at ${interval} as a detuned one`);
  } else if (engine === "WAVE") {
    const n = (o1.wt || "").toLowerCase();
    const tab = /vowel|voice|vox|choir/.test(n) ? 4 : /organ/.test(n) ? 5 : /bell|glass|metal/.test(n) ? 6 : /pwm|pulse|square/.test(n) ? 2 : /sync/.test(n) ? 3 : /reso/.test(n) ? 1 : /digi|harmon|additive/.test(n) ? 7 : 0;
    p.e = [tab, c((o1.pos ?? 0.5) * 127), 0, null, 0, null, cut, res];
    if (!o1.wt) approx.push("wavetable without a name: BASIC");
  } else if (engine === "SUPERSAW") {
    const v = o1.voices || 7;
    p.e = [c(Math.min(1, (o1.detune || 20) / 100) * 127), 60, v >= 7 ? 2 : v >= 5 ? 1 : 0, c(sub * 127), null, cut, res, null];
  } else if (engine === "LADDER") {
    const W = (x) => ({ saw: 0, tri: 1, sqr: 2, sin: 1 })[shp(x)];
    let osc2 = 0, osc3 = 0, dtn = 8;
    // (1.4.1, Core fbeb0d7) WAV2 = oscillator 2's wave | its interval << 2: 0, +7, +12, -12, +19, +24 (-12 stays osc 3, the sub)
    const IV = { 7: 1, 12: 2, 19: 4, 24: 5 };
    let iv = 0;
    if (o2) {
      if (interval === 0) { osc2 = c(lv(o2) * 127); dtn = c(Math.abs(o2.cents || 0)); }
      else if (interval === -12) osc3 = c(lv(o2) * 127);
      else if (LADDER_IV && IV[interval]) { osc2 = c(lv(o2) * 127); dtn = c(Math.abs(o2.cents || 0)); iv = IV[interval]; }
      else return no(`oscillator 2 at ${interval} semitones`);
    }
    p.e = [W(o1), W(o2 || o1) + 4 * iv, dtn, osc2, osc3, cut, res, null];
  } else if (engine === "POLYMOD") {
    p.e = [shp(o1) === "sqr" ? 1 : 0, { saw: 0, tri: 1, sqr: 2, sin: 1 }[shp(o2)], interval, c(lv(o2) * 100), 0, null, cut, res];
  } else {
    if (o2 && interval !== 0 && interval !== -12 && interval !== 12) return no(`oscillator 2 at ${interval} semitones`);
    let pls = 0, saw = 0;
    for (const x of o.slice(0, 2)) { if (x === o2 && interval === -12) continue; const s = shp(x); if (s === "sqr") pls = Math.max(pls, 64); else if (s === "saw") saw = Math.max(saw, c(lv(x) * 127)); else saw = Math.max(saw, c(lv(x) * 60)); }
    p.e = [pls, saw || (pls ? 0 : 90), c(sub * 127), c(d.noise * 127), null, open ? 127 : dcoCut(f.hz), res, (o1.voices || 1) > 1 || fx.chorus ? 2 : 0];
  }
  return { ok: true, name: d.name, cat: d.cat, engine, p, approx };
}
