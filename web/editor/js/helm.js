// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA
// LIVEnPERF editor: a Helm patch (.helm, JSON; Matt Tytel's Helm 0.5-0.9) as a LIVEnPERF sound, for Community's
// library (Helm's factory presets are CC BY 4.0, patch by patch) and for anyone's own Helm patches.
// Product Owner's table (funciones-nuevas/sonidos-comunidad-fuentes-y-carga-es.txt, section 2):
//   mono, low-pass                       -> LADDER (WAVE WAV2 DTN OSC2 OSC3 CUT EMPH DRV)
//   poly, low-pass, many unison voices   -> SUPERSAW (DTUN MIX SAWS SUB HPF CUT RES DRV)
//   poly, low-pass                       -> DCO (PLS SAW SUB NOIS HPF CUT RES CHOR)
// What does not translate (said in skip): band / high-pass, loud noise, an oscillator 2 at an interval other than
// the octave below (LADDER's 2nd oscillator is tuned only in cents; the octave below is its 3rd), very far transposes.
// The firmware's scales (tools/gen_tables.py): CUT 30 Hz .. 16 kHz exponential over 0..127; times 1 ms .. 10 s
// exponential over 0..127. ENV > FLT per semitone and the levels are first guesses: the pack tool renders every sound
// on the emulator and evens the levels; Core checks the first ones.

// track parameter ids (firmware params.h; the same as juno.js)
const P = { LEVEL: 0, ATK: 1, DEC: 2, SUS: 3, REL: 4, ED_FLT: 5, ED_PIT: 6, ED_SHP: 7, LRATE: 9, LWAVE: 10, LFADE: 12,
  LD_PIT: 13, LD_FLT: 14, LD_SHP: 15, LD_AMP: 16, AMODE: 17, TRANS: 28, DIST: 33, CHOR: 34, DLY: 35, REV: 36, VOICE: 37, GLIDE: 38 };
const c = (v, lo = 0, hi = 127) => Math.max(lo, Math.min(hi, Math.round(v)));
export const HELM_KINDS = { Bass: "BASS", Lead: "LEAD", Pad: "PAD", Keys: "KEYS", Arp: "PLCK", Percussion: "PLCK", Chip: "LEAD", SFX: "FX", Harsh: "FX" };
// Helm's Wave::Type: 0 sine, 1 triangle, 2 square, 3 down saw, 4 up saw, 5-7 steps, 8-10 pyramids, 11 noise
const BASIC = new Set([0, 1, 2, 3, 4]);
const cutIndex = (note) => { const hz = 440 * 2 ** ((note - 69) / 12); return c((127 * Math.log(hz / 30)) / Math.log(16000 / 30)); };
const timeIndex = (sec) => (sec <= 0.001 ? 0 : c((127 * Math.log10(sec * 1000)) / 4));
const FLT_PER_SEMI = 0.5;                                // ENV > FLT units per semitone of cutoff (a guess: Core calibrates)
const LFO_HZ = (v) => 0.05 * 800 ** (v / 127);
const lfoIndex = (hz) => c((127 * Math.log(hz / 0.05)) / Math.log(800));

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
export function helmToSound(h, hint = {}) {
  const s = (h && h.settings) || {}, g = (k, d = 0) => (typeof s[k] === "number" ? s[k] : d);
  const name = helmName((h && h.patch_name) || String(hint.file || "").replace(/\.helm$/i, ""));
  const kindOf = (f) => { const k = Object.keys(HELM_KINDS).find((x) => x.toLowerCase() === String(f || "").toLowerCase()); return k ? HELM_KINDS[k] : ""; };
  const cat = kindOf(hint.folder) || kindOf(h && h.folder_name);
  const author = String((h && h.author) || "").trim();
  const no = (why) => ({ ok: false, name, why });
  const approx = [];
  const lp = g("filter_on", 1) === 0 || g("filter_blend", 0) < 0.25;
  if (!lp) return no("filter: band / high-pass");
  if (g("noise_volume") > 0.3) return no("noise");
  const w1 = g("osc_1_waveform", 3), w2 = g("osc_2_waveform", 3), v1 = g("osc_1_volume", 0.7), v2 = g("osc_2_volume", 0), t2 = Math.round(g("osc_2_transpose"));
  if (w1 === 11 || (v2 > 0.1 && w2 === 11)) return no("noise oscillator");
  if (!BASIC.has(w1) || (v2 > 0.1 && !BASIC.has(w2))) approx.push("step / pyramid wave as a basic one");
  const trans = Math.round(g("osc_1_transpose"));
  if (Math.abs(trans) > 24) return no("transpose past 2 octaves");
  const mono = g("polyphony", 1) === 1, uni = g("osc_1_unison_voices", 1);
  const engine = mono ? "LADDER" : uni >= 5 && (w1 === 3 || w1 === 4) ? "SUPERSAW" : "DCO";
  const p = {};
  // the envelopes: one in LIVEnPERF; basses, plucks and keys follow the filter's when it moves the cutoff
  const fdep = g("fil_env_depth"), useFil = Math.abs(fdep) > 12 && /^(BASS|PLCK|KEYS)$/.test(cat);
  const env = useFil ? ["fil_attack", "fil_decay", "fil_sustain", "fil_release"] : ["amp_attack", "amp_decay", "amp_sustain", "amp_release"];
  p[P.ATK] = timeIndex(g(env[0], 0.01)); p[P.DEC] = timeIndex(g(env[1], 0.5)); p[P.SUS] = c(127 * g(env[2], 1)); p[P.REL] = timeIndex(g(env[3], 0.3));
  if (useFil && g("amp_sustain", 1) < g("fil_sustain", 1) - 0.3) approx.push("amp envelope under the filter's");
  p[P.ED_FLT] = c(fdep * FLT_PER_SEMI, -64, 63);
  p[P.TRANS] = trans;
  p[P.VOICE] = mono ? (g("legato") ? 2 : 1) : 0;
  p[P.GLIDE] = g("portamento_type") > 0 ? timeIndex(2 ** g("portamento", -9)) : 0;
  p[P.DIST] = g("distortion_on") ? c(g("distortion_drive") * 3 * g("distortion_mix", 1)) : 0;
  p[P.DLY] = g("delay_on") ? c(g("delay_dry_wet", 0.5) * 80) : 0;
  p[P.REV] = g("reverb_on") ? c(g("reverb_dry_wet", 0.5) * 90) : 0;
  p[P.CHOR] = 0;
  // the filter
  const on = g("filter_on", 1) !== 0, cut = on ? cutIndex(g("cutoff", 80)) : 127, res = on ? c(g("resonance") * 127) : 0;
  const fdrv = c(g("filter_drive") * 4);
  // one LFO with a simple target (Helm's modulations: {source, destination, amount})
  const mods = Array.isArray(s.modulations) ? s.modulations : [];
  const lfo = mods.find((m) => /^mono_lfo_1$|^poly_lfo$/.test(m.source) && /^(cutoff|pitch|amplitude|osc_1_tune|osc_2_tune)$/.test(m.destination));
  if (lfo) {
    const src = lfo.source === "poly_lfo" ? "poly_lfo" : "mono_lfo_1";
    const hz = g(src + "_sync", 0) ? 2 : 2 ** g(src + "_frequency", 1);
    p[P.LRATE] = lfoIndex(Math.max(0.05, Math.min(40, hz))); p[P.LWAVE] = [0, 1, 3, 2][g(src + "_waveform") | 0] ?? 0;
    const a = lfo.amount || 0;
    if (lfo.destination === "cutoff") p[P.LD_FLT] = c(a * 40 * FLT_PER_SEMI, -64, 63);
    else if (lfo.destination === "amplitude") p[P.LD_AMP] = c(Math.abs(a) * 64);
    else p[P.LD_PIT] = c(a * 32, -64, 63);
  }
  if (mods.length > (lfo ? 1 : 0)) approx.push(`${mods.length - (lfo ? 1 : 0)} modulation(s) left out`);
  if (g("arp_on")) approx.push("Helm's arpeggiator left out");
  // the oscillators, per engine
  const W = (w) => (w === 2 ? 2 : w === 3 || w === 4 || (w >= 5 && w <= 7) ? 0 : 1);   // LADDER: SAW 0, TRI 1, SQR 2
  const rel2 = v1 > 0.01 ? Math.min(1, v2 / v1) : 1;
  const cents2 = Math.abs(g("osc_2_tune")) * 100;
  const sub = g("sub_volume");
  if (engine === "LADDER") {
    let osc2 = 0, osc3 = 0, dtn = c(cents2 + g("osc_2_unison_detune") * 0.3);
    if (v2 > 0.1) {
      if (t2 === 0) osc2 = c(rel2 * 127);
      else if (t2 === -12) osc3 = c(rel2 * 127);
      else return no(`oscillator 2 at ${t2} semitones`);
    }
    if (sub > 0.1) { if (osc3) approx.push("sub and oscillator 2 an octave below: one"); osc3 = Math.max(osc3, c(sub / Math.max(v1, 0.01) * 100)); }
    if (g("sub_octave")) approx.push("sub two octaves below as one");
    Object.assign(p, { e: [W(w1), W(v2 > 0.1 ? w2 : w1), dtn, osc2, osc3, cut, res, Math.max(fdrv, 10)] });
  } else if (engine === "SUPERSAW") {
    if (v2 > 0.1 && t2 !== 0 && t2 !== -12 && t2 !== 12) return no(`oscillator 2 at ${t2} semitones`);
    const saws = uni >= 7 ? 2 : uni >= 5 ? 1 : 0;
    p.e = [c(g("osc_1_unison_detune") * 2), 60, saws, c(sub * 127), 0, cut, res, fdrv];
  } else {                                                // DCO: a pulse, a saw, the sub; the chorus for a detuned 2nd
    if (v2 > 0.1 && t2 !== 0 && t2 !== -12 && t2 !== 12) return no(`oscillator 2 at ${t2} semitones`);
    let pls = 0, saw = 0;
    const add = (w, v) => { if (w === 2) pls = Math.max(pls, 64); else if (w === 3 || w === 4 || (w >= 5 && w <= 7)) saw = Math.max(saw, c(v * 127)); else { saw = Math.max(saw, c(v * 60)); approx.push("sine / triangle as a soft saw"); } };
    add(w1, 1); if (v2 > 0.1) add(w2, rel2);
    const chor = cents2 > 3 || uni > 1 || g("osc_2_unison_voices", 1) > 1 ? 2 : 0;
    p.e = [pls, saw, c(Math.max(sub, t2 === -12 && v2 > 0.1 ? rel2 : 0) * 127), 0, 0, cut, res, chor];
  }
  const credit = `${author || "Helm"} - Helm factory preset '${(h && h.patch_name) || name}' - adapted`.slice(0, 200);
  return { ok: true, name, cat, engine, p, approx, credit, author };
}

// the sound as a .lnpsound sound on top of the engine's INIT values (def: np of them, the engine's 8 last)
export function helmParams(t, def, np) {
  const p = def.slice(0, np), e0 = np - 8;
  for (const [k, v] of Object.entries(t.p)) if (k !== "e") p[+k] = v;
  t.p.e.forEach((v, i) => { if (v != null) p[e0 + i] = v; });          // (null: the INIT's value)
  return p;
}
