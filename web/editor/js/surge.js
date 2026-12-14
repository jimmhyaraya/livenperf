// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA
// LIVEnPERF editor: a Surge XT patch (.fxp: an fxp header, then the patch as XML) as a LIVEnPERF sound, for Community's
// library (Surge XT's factory patches are GPL-3.0, as the synth) and for anyone's own Surge patches. Only scene A.
// The engine for each patch: Product Owner's rules (community/spec-surge-odin-es.txt, section 3), the first that fits:
//   organ -> WHEEL; chip -> CHIP; mono resonant short bass -> ACID; FM oscillators -> OPS4; wavetable -> WAVE;
//   saw with 3+ unison voices -> SUPERSAW; mono low-pass -> LADDER; poly with oscillator 2 at an interval -> POLYMOD;
//   the rest, poly low-pass -> DCO. Band / high-pass, notch, comb and effect filters are left out (ANALOG has no
//   filter type yet), as are vocoder, MPE, split and two-scene patches.
// Surge's values: times 2^v seconds; cutoff v semitones from A 440; envmod in semitones; levels 0..1.
import { helmName } from "./helm.js";

const P = { LEVEL: 0, ATK: 1, DEC: 2, SUS: 3, REL: 4, ED_FLT: 5, LRATE: 9, LWAVE: 10, LD_PIT: 13, LD_FLT: 14, LD_AMP: 16,
  TRANS: 28, DIST: 33, CHOR: 34, DLY: 35, REV: 36, VOICE: 37, GLIDE: 38 };
const c = (v, lo = 0, hi = 127) => Math.max(lo, Math.min(hi, Math.round(v)));
const cutIndex = (semi) => { const hz = Math.max(30, 440 * 2 ** (semi / 12)); return c((127 * Math.log(hz / 30)) / Math.log(16000 / 30)); };
const timeIndex = (sec) => (sec <= 0.001 ? 0 : c((127 * Math.log10(sec * 1000)) / 4));
const lfoIndex = (hz) => c((127 * Math.log(Math.max(0.05, hz) / 0.05)) / Math.log(800));
// (Core, escalas-motores-core.txt) 1 ENV > FLT step = 1 CUT step = 0.0713 octave: 1.17 a semitone
const FLT_PER_SEMI = 127 / (12 * Math.log2(16000 / 30));
// DCO's cutoff goes through the 106's DAC curve: Hz at C4, RES 0, by CUT 0, 8 .. 96 (Core)
const DCO_HZ = [5, 10, 19, 38, 60, 108, 196, 373, 676, 1285, 2326, 4424, 8008, 15000];
const dcoCut = (semi) => { const hz = 440 * 2 ** (semi / 12); let k = 0; while (k < DCO_HZ.length - 2 && DCO_HZ[k + 1] < hz) k++;
  const a = DCO_HZ[k], b = DCO_HZ[k + 1], f = Math.max(0, Math.min(1, Math.log(hz / a) / Math.log(b / a))); return c((k + f) * 8); };
export const SURGE_KINDS = { Basses: "BASS", Leads: "LEAD", Pads: "PAD", Keys: "KEYS", Plucks: "PLCK", Polysynths: "STAB", Chords: "STAB",
  Brass: "STAB", Winds: "LEAD", Sequences: "LEAD", FX: "FX", Percussion: "PLCK" };
export const SURGE_SKIP = new Set(["Templates", "MPE", "Splits", "Vocoder", "Tutorials", "LinnStrument MPE", "Exquis MPE"]);
// sst-filters' types by family (src/common/FilterConfiguration.h); a patch before streaming revision 15 uses the
// first 20 in the same order
const LP = new Set([1, 2, 3, 10, 11, 12, 13, 15, 16, 28, 33, 34, 35]), HP = new Set([4, 5, 14, 17, 20, 29]);
const BP = new Set([6, 19, 22, 23, 31]), NOTCH = new Set([7, 18, 21, 24, 30]);
const FX = { DELAY: [1, 30], REVERB: [2, 11, 27, 31], CHORUS: [9, 20, 12], DIST: [5, 25, 18], ROTARY: [4] };

// .fxp bytes (or the XML text) -> {meta: {name, category, author}, v: {param: number}, wt: [names by oscillator], mods: [{param, source, depth}], revision}
export function parseSurge(bytes) {
  const text = typeof bytes === "string" ? bytes : new TextDecoder("latin1").decode(bytes);
  const i = text.indexOf("<?xml");
  if (i < 0) return null;
  const x = text.slice(i);
  const attr = (tag, a) => { const m = new RegExp(`<${tag}\\b[^>]*\\b${a}="([^"]*)"`).exec(x); return m ? m[1] : ""; };
  const v = {}, mods = [];
  const re = /<([a-z][a-z0-9_]*) type="\d+" value="([^"]*)"[^>]*?(\/>|>([\s\S]*?)<\/\1>)/g;
  for (let m; (m = re.exec(x)); ) {
    v[m[1]] = parseFloat(m[2]);
    if (m[4]) for (const r of m[4].matchAll(/<modrouting source="(\d+)" depth="([^"]*)"/g)) mods.push({ param: m[1], source: +r[1], depth: parseFloat(r[2]) });
  }
  const wt = [];
  for (const m of x.matchAll(/<osc_extra_sc(\d)_osc(\d)[^>]*wavetable_display_name="([^"]*)"/g)) if (m[1] === "0") wt[+m[2]] = m[3];
  return { meta: { name: attr("meta", "name"), category: attr("meta", "category"), author: attr("meta", "author") }, v, wt, mods, revision: +attr("patch", "revision") || 0 };
}

// hint: {file, folder}; -> { ok: true, name, cat, engine, p: {id: value, e: [8, null = INIT's]}, approx, credit, author, license } | { ok: false, name, why }
export function surgeToSound(sp, hint = {}) {
  const v = (sp && sp.v) || {}, g = (k, d = 0) => (typeof v[k] === "number" && !Number.isNaN(v[k]) ? v[k] : d);
  const meta = (sp && sp.meta) || {}, folder = hint.folder || "";
  const name = helmName(meta.name || String(hint.file || "").replace(/\.fxp$/i, ""));
  const no = (why) => ({ ok: false, name, why });
  if (!sp) return no("not a Surge patch");
  if (SURGE_SKIP.has(folder)) return no("folder " + folder);
  if (g("scenemode") !== 0) return no("two scenes");
  const cat = SURGE_KINDS[folder] || "";
  const approx = [];
  // scene A's oscillators that sound
  const osc = [1, 2, 3].map((k) => ({ k, type: g(`a_osc${k}_type`), oct: g(`a_osc${k}_octave`), pitch: g(`a_osc${k}_pitch`), lvl: g(`a_level_o${k}`),
    on: !g(`a_mute_o${k}`) && g(`a_level_o${k}`) > 0.05, q: [0, 1, 2, 3, 4, 5, 6].map((j) => g(`a_osc${k}_param${j}`)), wt: (sp.wt || [])[k - 1] || "" })).filter((o) => o.on);
  if (!osc.length) return no("no oscillator");
  if (osc.some((o) => o.type === 4)) return no("audio input");
  if (osc.some((o) => [9, 10].includes(o.type))) return no("string / twist oscillator");
  const noise = !g("a_mute_noise", 1) ? g("a_level_noise") : 0;
  // the filter
  let ft = g("a_filter1_type");
  const fam = ft === 0 ? "none" : LP.has(ft) ? "lp" : HP.has(ft) ? "hp" : BP.has(ft) ? "bp" : NOTCH.has(ft) ? "notch" : "fx";
  if (fam !== "lp" && fam !== "none") return no(`filter: ${fam}`);
  if (noise > 0.5) return no("noise");
  const cut = fam === "none" ? 127 : cutIndex(g("a_filter1_cutoff", 60)), res = fam === "none" ? 0 : c(g("a_filter1_resonance") * 127);
  const envmod = fam === "none" ? 0 : g("a_filter1_envmod");
  const mono = g("a_polymode") >= 1 || g("polylimit", 16) === 1, legato = [3, 4, 5].includes(g("a_polymode"));
  const o1 = osc[0], o2 = osc[1];
  const semi = (o) => Math.round(o.oct * 12 + o.pitch), interval = o2 ? semi(o2) - semi(o1) : 0;
  const classic = (o) => o.type === 0 || o.type === 8, voices = o1.type === 0 ? g(`a_osc${o1.k}_param6`, 1) : 1;
  const shape = (o) => (classic(o) ? (o.q[0] > 0.5 ? "sqr" : o.q[0] < -0.5 ? "tri" : "saw") : o.type === 1 ? "sin" : "saw");
  const nm = (meta.name || "") + " " + (meta.category || "");
  // the engine
  let engine;
  if (/organ/i.test(nm)) engine = "WHEEL";
  else if (/chip|8.?bit|nes\b|gameboy/i.test(nm) || o1.type === 11) engine = "CHIP";
  else if (cat === "BASS" && mono && osc.length === 1 && classic(o1) && res > 64 && Math.abs(envmod) > 12) engine = "ACID";
  else if (osc.some((o) => o.type === 5 || o.type === 6) || (o1.type === 1 && g("a_fm_switch") > 0)) engine = "OPS4";
  else if (o1.type === 2 || o1.type === 7) engine = "WAVE";
  else if (classic(o1) && voices >= 3 && shape(o1) === "saw") engine = "SUPERSAW";
  else if (mono) engine = "LADDER";
  else if (o2 && interval !== 0 && interval >= 0 && interval <= 36 && interval % 12 !== 0) engine = "POLYMOD";
  else engine = "DCO";
  const p = {};
  // the envelope: Surge's amp one; basses, plucks and keys take the filter's when it moves the cutoff
  const useFil = Math.abs(envmod) > 12 && /^(BASS|PLCK|KEYS)$/.test(cat);
  const env = useFil ? "a_env2_" : "a_env1_", t = (k, d) => 2 ** g(env + k, d);
  p[P.ATK] = timeIndex(g(env + "attack", -8) <= -8 ? 0 : t("attack", -8)); p[P.DEC] = timeIndex(t("decay", 0)); p[P.SUS] = c(127 * g(env + "sustain", 1)); p[P.REL] = timeIndex(t("release", -2));
  p[P.ED_FLT] = c(envmod * FLT_PER_SEMI, -64, 63);
  p[P.TRANS] = c(g("a_octave") * 12 + Math.round(o1.oct * 12 + o1.pitch), -24, 24);
  if (Math.abs(g("a_octave") * 12 + o1.oct * 12) > 24) return no("transpose past 2 octaves");
  p[P.VOICE] = mono ? (legato ? 2 : 1) : 0;
  p[P.GLIDE] = g("a_portamento", -8) > -8 ? timeIndex(2 ** g("a_portamento")) : 0;
  // the effects in any slot, by kind
  const slots = [1, 2, 3, 4, 5, 6, 7, 8].map((k) => g(`fx${k}_type`)).filter((x) => x > 0);
  const has = (l) => slots.some((x) => l.includes(x));
  p[P.DLY] = has(FX.DELAY) ? 35 : 0; p[P.REV] = has(FX.REVERB) ? 45 : 0; p[P.CHOR] = has(FX.CHORUS) ? 50 : 0; p[P.DIST] = has(FX.DIST) ? 25 : 0;
  // one LFO (voice LFO 1, source 17) to cutoff, pitch or level
  const lm = (sp.mods || []).find((m) => m.source === 17 && /^(a_filter1_cutoff|a_pitch|a_osc1_pitch|a_volume|a_vca_level)$/.test(m.param));
  if (lm) {
    p[P.LRATE] = lfoIndex(2 ** g("a_lfo0_rate", 0)); p[P.LWAVE] = [0, 1, 3, 2][g("a_lfo0_shape") | 0] ?? 0;
    if (lm.param === "a_filter1_cutoff") p[P.LD_FLT] = c(lm.depth * FLT_PER_SEMI, -64, 63);
    else if (/pitch/.test(lm.param)) p[P.LD_PIT] = c(lm.depth * 16, -64, 63);
    else p[P.LD_AMP] = c(Math.abs(lm.depth) * 64);
  }
  const others = (sp.mods || []).length - (lm ? 1 : 0);
  if (others > 0) approx.push(`${others} modulation(s) left out`);
  const rel = (o) => (o1.lvl > 0.01 ? Math.min(1, o.lvl / o1.lvl) : 1);
  const subOf = (o) => (classic(o) ? o.q[3] : 0);
  // the oscillators, per engine (null: the INIT's)
  if (engine === "WHEEL") {
    const reg = /gospel/i.test(nm) ? 6 : /jazz|smooth/i.test(nm) ? 3 : /rock|dirty|drive/i.test(nm) ? 7 : /church|chapel|pipe/i.test(nm) ? 12 : /full/i.test(nm) ? 15 : 4;
    p.e = [reg, null, null, null, null, null, p[P.DIST] ? 40 : null, has(FX.ROTARY) ? 2 : 1];
  } else if (engine === "CHIP") {
    const w = shape(o1) === "sqr" ? 0 : shape(o1) === "tri" ? 1 : 2;
    p.e = [null, w, classic(o1) ? c(64 + o1.q[1] * 63) : null, null, null, null, null, cut];
  } else if (engine === "ACID") {
    // (Core) ENVM: up to ENVM/2 CUT steps; DEC: time constant 0.203 s * (2 + DEC)
    p.e = [shape(o1) === "sqr" ? 1 : 0, cut, res, c(Math.abs(envmod) * FLT_PER_SEMI * 2), c(2 ** g("a_env2_decay", -1) / 4.6 / 0.203 - 2), null, p[P.DIST] ? 60 : null, 0];
  } else if (engine === "OPS4") {
    const fm = osc.find((o) => o.type === 5 || o.type === 6);
    const RAT = [0.5, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16], near = (r) => RAT.reduce((b, x, i) => (Math.abs(x - r) < Math.abs(RAT[b] - r) ? i : b), 1);
    if (fm) {
      const r1 = fm.type === 6 ? Math.max(0.5, fm.q[1]) : Math.max(0.5, 2 ** (fm.q[1] || 0)), r2 = fm.type === 6 ? Math.max(0.5, fm.q[3]) : Math.max(0.5, 2 ** (fm.q[3] || 0));
      p.e = [null, near(r1), near(r2), null, c(fm.q[0] * 127), null, c(Math.abs(fm.q[6] || 0) * 127), null];
      approx.push("FM ratios to the nearest of OPS4's");
    } else p.e = [null, 1, null, null, c(Math.abs(g("a_fm_depth")) * 3), null, null, null];
  } else if (engine === "WAVE") {
    const n = (o1.wt || "").toLowerCase();
    const tab = /vowel|voice|vox|choir/.test(n) ? 4 : /organ/.test(n) ? 5 : /bell|glass|metal/.test(n) ? 6 : /pwm|pulse|square/.test(n) ? 2 : /sync/.test(n) ? 3 : /reso/.test(n) ? 1 : /digi|harmon|additive/.test(n) ? 7 : 0;
    p.e = [tab, o1.type === 2 ? c(o1.q[0] * 127) : 64, 0, null, 0, null, cut, res];
    if (o1.type === 7) approx.push("window oscillator as a wavetable");
    else if (!o1.wt) approx.push("wavetable without a name");
  } else if (engine === "SUPERSAW") {
    p.e = [c(Math.abs(o1.q[5]) * 127), 60, voices >= 7 ? 2 : voices >= 5 ? 1 : 0, c(subOf(o1) * 127), null, cut, res, null];
  } else if (engine === "LADDER") {
    const W = (o) => ({ saw: 0, tri: 1, sqr: 2, sin: 1 })[shape(o)];
    let osc2 = 0, osc3 = 0, dtn = 8;
    if (o2) { if (interval === 0) { osc2 = c(rel(o2) * 127); dtn = c(Math.abs(o2.pitch - o1.pitch) * 100); } else if (interval === -12) osc3 = c(rel(o2) * 127); else return no(`oscillator 2 at ${interval} semitones`); }
    if (subOf(o1) > 0.1) osc3 = Math.max(osc3, c(subOf(o1) * 127));
    p.e = [W(o1), W(o2 || o1), dtn, osc2, osc3, cut, res, null];
  } else if (engine === "POLYMOD") {
    const A = shape(o1) === "sqr" ? 1 : 0, B = { saw: 0, tri: 1, sqr: 2, sin: 1 }[shape(o2)];
    p.e = [A, B, interval, c(rel(o2) * 100), 0, null, cut, res];
  } else {                                                // DCO: a pulse, a saw, the sub, noise; the chorus for unison
    let pls = 0, saw = 0;
    for (const o of osc.slice(0, 2)) { const s = shape(o), l = rel(o); if (s === "sqr") pls = Math.max(pls, 64); else if (s === "saw") saw = Math.max(saw, c(l * 127)); else saw = Math.max(saw, c(l * 60)); }
    if (o2 && interval !== 0 && interval !== -12 && interval !== 12) return no(`oscillator 2 at ${interval} semitones`);
    const sub = Math.max(subOf(o1), o2 && interval === -12 ? rel(o2) : 0);
    p.e = [pls, saw || (pls ? 0 : 90), c(sub * 127), c(noise * 127), null, fam === "none" ? 127 : dcoCut(g("a_filter1_cutoff", 60)), res, voices > 1 || p[P.CHOR] ? 2 : 0];
  }
  const author = String(meta.author || hint.author || "").trim();
  const credit = `${author || "Surge Synth Team"} - Surge XT preset '${meta.name || name}' - adapted`.slice(0, 200);
  return { ok: true, name, cat, engine, p, approx, credit, author, license: "GPL-3.0-only" };
}
