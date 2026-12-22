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
import { helmName } from "./helm.js?v=c40b72c2";
import { buildSound } from "./synthmap.js?v=c40b72c2";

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
  Brass: "STAB", Winds: "LEAD", Sequences: "LEAD", FX: "FX", Percussion: "PLCK",
  // (the third-party authors' folders)
  Bass: "BASS", Organs: "KEYS", Mallets: "KEYS", Bells: "KEYS", Guitars: "PLCK", Drums: "PLCK", Strings: "PAD", Synths: "STAB",
  Atmospheres: "PAD", Ambiance: "PAD", Ambiances: "PAD", Soundscapes: "PAD", Textures: "PAD", Drones: "PAD", Vox: "PAD", Vocals: "PAD", Voices: "PAD",
  Woodwinds: "LEAD", Arps: "LEAD", Rhythms: "LEAD",
  // (instatetragrammaton's folders)
  Bell: "KEYS", Effects: "FX", Guitar: "PLCK", NES: "LEAD", Organ: "KEYS", Polysynth: "STAB", Wind: "LEAD" };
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

// hint: {file, folder}; -> { ok: true, name, cat, engine, p, approx, credit, author, license } | { ok: false, name, why }
export function surgeToSound(sp, hint = {}) {
  const v = (sp && sp.v) || {}, g = (k, d = 0) => (typeof v[k] === "number" && !Number.isNaN(v[k]) ? v[k] : d);
  const meta = (sp && sp.meta) || {}, folder = hint.folder || "";
  const name = helmName(meta.name || String(hint.file || "").replace(/\.fxp$/i, ""));
  const no = (why) => ({ ok: false, name, why });
  if (!sp) return no("not a Surge patch");
  if (SURGE_SKIP.has(folder)) return no("folder " + folder);
  if (g("scenemode") !== 0) return no("two scenes");
  const drop = [];
  const all = [1, 2, 3].map((k) => ({ k, type: g(`a_osc${k}_type`), semi: g(`a_osc${k}_octave`) * 12 + g(`a_osc${k}_pitch`), lvl: g(`a_level_o${k}`),
    on: !g(`a_mute_o${k}`) && g(`a_level_o${k}`) > 0.05, q: [0, 1, 2, 3, 4, 5, 6].map((j) => g(`a_osc${k}_param${j}`)), wt: (sp.wt || [])[k - 1] || "" })).filter((o) => o.on);
  if (all.some((o) => o.type === 4)) return no("audio input");
  if (all.some((o) => [9, 10].includes(o.type))) return no("string / twist oscillator");
  if (!all.length) return no("no oscillator");
  const classic = (o) => o.type === 0 || o.type === 8;
  const WAVE = (o) => (classic(o) ? (o.q[0] > 0.5 ? "sqr" : o.q[0] < -0.5 ? "tri" : "saw") : o.type === 1 ? "sin" : o.type === 2 || o.type === 7 ? "wt"
    : o.type === 5 || o.type === 6 ? "fm" : o.type === 11 ? "chip" : o.type === 3 ? "noise" : "saw");
  const o1 = all[0], s0 = o1.semi, l0 = o1.lvl || 1;
  const oscs = all.filter((o) => WAVE(o) !== "noise").map((o) => {
    const w = WAVE(o), semi = o.semi - s0, r = (x) => (o.type === 6 ? Math.max(0.5, x) : Math.max(0.5, 2 ** (x || 0)));
    return { wave: w, semi: Math.round(semi), cents: Math.round((semi - Math.round(semi)) * 100), lvl: Math.min(1, o.lvl / l0), pw: classic(o) ? o.q[1] : null,
      voices: o.type === 0 ? o.q[6] || 1 : 1, detune: o.type === 0 ? Math.abs(o.q[5]) * 100 : 0, wt: o.wt, pos: o.type === 2 ? o.q[0] : 0.5,
      fm: w === "fm" ? { r1: r(o.q[1]), r2: r(o.q[3]), amt: Math.min(1, Math.abs(o.q[0])), fb: Math.min(1, Math.abs(o.q[6] || 0)) } : null };
  });
  if (!oscs.length) return no("noise only");
  if (o1.type === 1 && g("a_fm_switch") > 0) oscs[0] = { ...oscs[0], wave: "fm", fm: { r1: 1, r2: 1, amt: Math.min(1, Math.abs(g("a_fm_depth")) / 24), fb: 0 } };
  if (classic(o1) && o1.q[3] > 0.1) oscs.splice(1, 0, { wave: "sqr", semi: -12, cents: 0, lvl: o1.q[3], voices: 1 });
  const noise = Math.max(!g("a_mute_noise", 1) ? g("a_level_noise") : 0, ...all.filter((o) => WAVE(o) === "noise").map((o) => o.lvl));
  const ft = g("a_filter1_type");
  const fam = ft === 0 ? "none" : LP.has(ft) ? "lp" : HP.has(ft) ? "hp" : BP.has(ft) ? "bp" : "other";
  const filter = { fam, what: NOTCH.has(ft) ? "notch" : "effect / comb", hz: 440 * 2 ** (g("a_filter1_cutoff", 60) / 12), res: g("a_filter1_resonance"), env: g("a_filter1_envmod") };
  const env = (k) => ({ a: g(`a_env${k}_attack`, -8) <= -8 ? 0 : 2 ** g(`a_env${k}_attack`), d: 2 ** g(`a_env${k}_decay`, 0), s: g(`a_env${k}_sustain`, 1), r: 2 ** g(`a_env${k}_release`, -2) });
  const slots = [1, 2, 3, 4, 5, 6, 7, 8].map((k) => g(`fx${k}_type`)).filter((x) => x > 0), has = (l) => slots.some((x) => l.includes(x));
  const lm = (sp.mods || []).find((m) => m.source === 17 && /^(a_filter1_cutoff|a_pitch|a_osc1_pitch|a_volume|a_vca_level)$/.test(m.param));
  const others = (sp.mods || []).length - (lm ? 1 : 0);
  if (others > 0) drop.push(`${others} modulation(s) left out`);
  const d = { name, cat: SURGE_KINDS[folder] || "", folder: folder + " " + (meta.category || ""), mono: g("a_polymode") >= 1 || g("polylimit", 16) === 1,
    legato: [3, 4, 5].includes(g("a_polymode")), glide: g("a_portamento", -8) > -8 ? 2 ** g("a_portamento") : 0, oscs, noise, filter, amp: env(1), fenv: env(2),
    fx: { delay: has(FX.DELAY), reverb: has(FX.REVERB), chorus: has(FX.CHORUS), dist: has(FX.DIST), rotary: has(FX.ROTARY) },
    lfo: lm ? { hz: 2 ** g("a_lfo0_rate", 0), wave: g("a_lfo0_shape") | 0, dest: lm.param === "a_filter1_cutoff" ? "cut" : /pitch/.test(lm.param) ? "pitch" : "amp", depth: lm.depth } : null,
    trans: Math.round(g("a_octave") * 12 + s0), drop };
  const r = buildSound(d);
  if (!r.ok) return r;
  const author = String(meta.author || hint.author || "").trim();
  const credit = `${author || "Surge Synth Team"} - Surge XT preset '${meta.name || name}' - adapted`.slice(0, 200);
  return { ...r, credit, author, license: "GPL-3.0-only" };
}
