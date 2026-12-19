// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA
// LIVEnPERF editor: a Helm patch (.helm, JSON; Matt Tytel's Helm 0.5-0.9) as a LIVEnPERF sound, for Community's
// library (Helm's factory presets are CC BY 4.0, patch by patch) and for anyone's own Helm patches.
// The engine and its values: the common rules in js/synthmap.js (Product Owner's table and Core's scales), the same
// as Surge's and Odin's. helm-1 (the 97 sounds in Community since 2026-12-13) used this file's older rules: LADDER /
// SUPERSAW / DCO only, ENV > FLT at 0.5 a semitone, band / high-pass left out.

import { buildSound } from "./synthmap.js?v=ce5377d3";

// track parameter ids (firmware params.h; the same as juno.js)
const P = { LEVEL: 0, ATK: 1, DEC: 2, SUS: 3, REL: 4, ED_FLT: 5, ED_PIT: 6, ED_SHP: 7, LRATE: 9, LWAVE: 10, LFADE: 12,
  LD_PIT: 13, LD_FLT: 14, LD_SHP: 15, LD_AMP: 16, AMODE: 17, TRANS: 28, DIST: 33, CHOR: 34, DLY: 35, REV: 36, VOICE: 37, GLIDE: 38 };
const c = (v, lo = 0, hi = 127) => Math.max(lo, Math.min(hi, Math.round(v)));
export const HELM_KINDS = { Bass: "BASS", Lead: "LEAD", Pad: "PAD", Keys: "KEYS", Arp: "PLCK", Percussion: "PLCK", Chip: "LEAD", SFX: "FX", Harsh: "FX" };
// Helm's Wave::Type: 0 sine, 1 triangle, 2 square, 3 down saw, 4 up saw, 5-7 steps, 8-10 pyramids, 11 noise
const BASIC = new Set([0, 1, 2, 3, 4]);

// a 12-character name: without the author's initials ("COA ", "SF "...), its number kept at the end
export function helmName(raw) {
  let w = String(raw || "").toUpperCase().replace(/[_]+/g, " ").replace(/[^A-Z0-9 .-]/g, "").trim().split(/\s+/).filter(Boolean);
  if (w.length > 1 && /^[A-Z]{2,3}$/.test(w[0]) && /^(COA|SF|MT|OZ|CM)$/.test(w[0])) w = w.slice(1);
  const num = w.length > 1 && /^\d+$/.test(w[w.length - 1]) ? w.pop() : "";
  const room = 12 - (num ? num.length + 1 : 0);
  let base = w.join(" ");
  if (base.length > room) base = base.slice(0, room).trim();
  return ((base + (num ? " " + num : "")).trim() || "HELM").slice(0, 12);
}
// -> { ok: true, name, cat, engine, p: {id: value...}, approx: [notes], credit } | { ok: false, name, why }
// hint: {file, folder} when the patch came from a file (its name and kind when the patch does not say them)
// Since helm-2: the patch is read into the common description and the engine and its values come from js/synthmap.js
// (Core's scales: ENV > FLT 1.17 a semitone; POLYMOD for a 2nd oscillator at an interval; ANALOG for band / high-pass).
// Helm's own amounts are kept for distortion, delay, reverb and LADDER's drive.
export function helmToSound(h, hint = {}) {
  const s = (h && h.settings) || {}, g = (k, d = 0) => (typeof s[k] === "number" ? s[k] : d);
  const name = helmName((h && h.patch_name) || String(hint.file || "").replace(/\.helm$/i, ""));
  const kindOf = (f) => { const k = Object.keys(HELM_KINDS).find((x) => x.toLowerCase() === String(f || "").toLowerCase()); return k ? HELM_KINDS[k] : ""; };
  const cat = kindOf(hint.folder) || kindOf(h && h.folder_name);
  const author = String((h && h.author) || "").trim();
  const no = (why) => ({ ok: false, name, why });
  const drop = [];
  const w1 = g("osc_1_waveform", 3), w2 = g("osc_2_waveform", 3), v1 = g("osc_1_volume", 0.7), v2 = g("osc_2_volume", 0);
  if (w1 === 11 || (v2 > 0.1 && w2 === 11)) return no("noise oscillator");
  if (!BASIC.has(w1) || (v2 > 0.1 && !BASIC.has(w2))) drop.push("step / pyramid wave as a basic one");
  const wave = (w) => (w === 0 ? "sin" : w === 1 ? "tri" : w === 2 ? "sqr" : "saw");
  const oscs = [{ wave: wave(w1), lvl: 1, semi: 0, cents: 0, pw: 0.5, voices: g("osc_1_unison_voices", 1), detune: g("osc_1_unison_detune") * 1.6 }];
  if (v2 > 0.1) {
    const t = g("osc_2_transpose") + g("osc_2_tune"), semi = Math.round(t);
    oscs.push({ wave: wave(w2), lvl: v1 > 0.01 ? Math.min(1, v2 / v1) : 1, semi, cents: Math.round((t - semi) * 100) + Math.round(g("osc_2_unison_detune") * 0.3), pw: 0.5,
      voices: g("osc_2_unison_voices", 1), detune: 0 });
  }
  const sub = g("sub_volume");
  if (sub > 0.1) {
    oscs.push({ wave: wave(g("sub_waveform", 2)), lvl: Math.min(1, sub / Math.max(v1, 0.01)), semi: -12, cents: 0, pw: 0.5, voices: 1, detune: 0 });
    if (g("sub_octave")) drop.push("sub two octaves below as one");
    if (oscs.length > 2) drop.push("sub left out (two oscillators already)");
  }
  const on = g("filter_on", 1) !== 0, bl = g("filter_blend", 0);
  const filter = { fam: !on ? "none" : bl < 0.5 ? "lp" : bl < 1.5 ? "bp" : "hp", hz: 440 * 2 ** ((g("cutoff", 80) - 69) / 12), res: g("resonance"), env: g("fil_env_depth") };
  const amp = { a: g("amp_attack", 0.01), d: g("amp_decay", 0.5), s: g("amp_sustain", 1), r: g("amp_release", 0.3) };
  const fenv = { a: g("fil_attack", 0.01), d: g("fil_decay", 0.5), s: g("fil_sustain", 1), r: g("fil_release", 0.3) };
  const mods = Array.isArray(s.modulations) ? s.modulations : [];
  const m = mods.find((x) => /^mono_lfo_1$|^poly_lfo$/.test(x.source) && /^(cutoff|pitch|amplitude|osc_1_tune|osc_2_tune)$/.test(x.destination));
  let lfo = null;
  if (m) {
    const src = m.source === "poly_lfo" ? "poly_lfo" : "mono_lfo_1", a = m.amount || 0;
    lfo = { hz: Math.max(0.05, Math.min(40, g(src + "_sync", 0) ? 2 : 2 ** g(src + "_frequency", 1))), wave: g(src + "_waveform") | 0,
      dest: m.destination === "cutoff" ? "cut" : m.destination === "amplitude" ? "amp" : "pitch", depth: m.destination === "cutoff" ? a * 40 : m.destination === "amplitude" ? a : a * 2 };
  }
  if (mods.length > (m ? 1 : 0)) drop.push(`${mods.length - (m ? 1 : 0)} modulation(s) left out`);
  if (g("arp_on")) drop.push("Helm's arpeggiator left out");
  const mono = g("polyphony", 1) === 1;
  const d = { name, cat, folder: hint.folder || "", mono, legato: !!g("legato"), glide: g("portamento_type") > 0 ? 2 ** g("portamento", -9) : 0,
    oscs, noise: Math.min(1, g("noise_volume") / Math.max(v1, 0.01)), filter, amp, fenv, fx: {}, lfo, trans: Math.round(g("osc_1_transpose")), drop };
  const t = buildSound(d);
  if (!t.ok) return no(t.why);
  const p = t.p;
  p[P.DIST] = g("distortion_on") ? c(g("distortion_drive") * 3 * g("distortion_mix", 1)) : 0;
  p[P.DLY] = g("delay_on") ? c(g("delay_dry_wet", 0.5) * 80) : 0;
  p[P.REV] = g("reverb_on") ? c(g("reverb_dry_wet", 0.5) * 90) : 0;
  if (t.engine === "LADDER") p.e[7] = Math.max(c(g("filter_drive") * 4), 10);
  const credit = `${author || "Helm"} - Helm factory preset '${(h && h.patch_name) || name}' - adapted`.slice(0, 200);
  return { ok: true, name, cat, engine: t.engine, p, approx: t.approx, credit, author };
}

// the sound as a .lnpsound sound on top of the engine's INIT values (def: np of them, the engine's 8 last)
export function helmParams(t, def, np) {
  const p = def.slice(0, np), e0 = np - 8;
  for (const [k, v] of Object.entries(t.p)) if (k !== "e") p[+k] = v;
  t.p.e.forEach((v, i) => { if (v != null) p[e0 + i] = v; });          // (null: the INIT's value)
  return p;
}
