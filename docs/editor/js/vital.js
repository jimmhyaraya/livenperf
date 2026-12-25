// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA
// LIVEnPERF editor: a Vital preset (.vital: JSON) as a LIVEnPERF sound (js/synthmap.js), for Community's library.
// Vital's values (its source, synth_parameters.cpp): envelope times x -> x^4 seconds; filter cutoff a MIDI note;
// filter blend 0 low-pass, 1 band-pass, 2 high-pass; models 0 analog 1 dirty 2 ladder 3 digital 4 diode 5 formant
// 6 comb 7 phaser; portamento 2^x seconds (-10 = off); oscillator transpose in semitones, tune -1..1 semitone;
// modulation amounts -1..1 of the destination's range (cutoff: 8..136, 128 semitones). Each oscillator's wavetable
// is read: one plain frame is named by its shape (sine, triangle, square, saw); the rest is a wavetable.
import { buildSound } from "./synthmap.js?v=caefe607";
import { helmName } from "./helm.js?v=caefe607";

export function parseVital(text) {
  const d = JSON.parse(typeof text === "string" ? text : new TextDecoder().decode(text));
  return d && d.settings ? d : null;
}
const STYLE = { Bass: "BASS", Lead: "LEAD", Pad: "PAD", Keys: "KEYS", Plucked: "PLCK", Pluck: "PLCK", Sequence: "LEAD", Arp: "LEAD",
  SFX: "FX", Experiment: "FX", Percussion: "PLCK", Drum: "PLCK", Drums: "PLCK", Chords: "STAB", Brass: "STAB", Strings: "PAD" };
const FX_BY_NAME = [[/bass/i, "BASS"], [/lead|solo/i, "LEAD"], [/pad|drone|atmo/i, "PAD"], [/key|piano|epiano|rhodes|organ|bell/i, "KEYS"],
  [/pluck|arp/i, "PLCK"], [/chord|stab|brass/i, "STAB"], [/fx|sfx|riser|whoosh|siren/i, "FX"]];

// one frame (base64 float32) -> {wave, corr}: the plain shape it is closest to
function frameShape(b64) {
  let bin; try { bin = atob(b64); } catch { return null; }
  const n = bin.length >> 2; if (n < 16) return null;
  const dv = new DataView(new ArrayBuffer(n * 4)); for (let i = 0; i < n * 4; i++) dv.setUint8(i, bin.charCodeAt(i));
  const x = new Float64Array(n); let m = 0; for (let i = 0; i < n; i++) { x[i] = dv.getFloat32(i * 4, true); m += x[i]; }
  m /= n; let e = 0; for (let i = 0; i < n; i++) { x[i] -= m; e += x[i] * x[i]; } e = Math.sqrt(e) || 1;
  const R = { sin: (t) => Math.sin(2 * Math.PI * t), saw: (t) => 1 - 2 * t, sqr: (t) => (t < 0.5 ? 1 : -1), tri: (t) => 1 - 4 * Math.abs(t - 0.5) };
  let best = null;
  for (const [w, f] of Object.entries(R)) {
    const r = new Float64Array(n); let er = 0; for (let i = 0; i < n; i++) { r[i] = f(i / n); er += r[i] * r[i]; } er = Math.sqrt(er);
    for (let sh = 0; sh < n; sh += n >> 4) { let cc = 0; for (let i = 0; i < n; i += 4) cc += x[i] * r[(i + sh) % n]; cc = Math.abs((cc * 4) / (e * er));
      if (!best || cc > best.corr) best = { wave: w, corr: cc }; }
  }
  return best;
}
// an oscillator's wavetable at its frame -> {wave: sin|tri|sqr|saw|wt, wt: name, pw}
function tableWave(w, frame) {
  const name = (w && w.name) || "";
  const comps = (w && w.groups && w.groups[0] && w.groups[0].components) || [];
  if (comps.length === 1 && comps[0].type === "Line Source" && /pulse|pwm/i.test(name)) return { wave: "sqr", wt: name, pw: 0.5 };
  if (comps.length === 1 && comps[0].type === "Wave Source") {
    const kf = comps[0].keyframes || [];
    const k = kf.length ? kf.reduce((b, x) => (Math.abs((x.position || 0) - frame) < Math.abs((b.position || 0) - frame) ? x : b), kf[0]) : null;
    const s = k && k.wave_data ? frameShape(k.wave_data) : null;
    if (s && s.corr >= 0.85 && (kf.length === 1 || /basic shapes/i.test(name))) return { wave: s.wave, wt: name };
  }
  return { wave: "wt", wt: name, pos: Math.max(0, Math.min(1, frame / 256)) };
}

// hint: {file, folder}; -> { ok: true, name, cat, engine, p, approx } | { ok: false, name, why }
export function vitalToSound(vp, hint = {}) {
  const s = (vp && vp.settings) || {}, g = (k, d = 0) => (typeof s[k] === "number" && !Number.isNaN(s[k]) ? s[k] : d);
  const raw = (vp && vp.preset_name) || String(hint.file || "").replace(/\.vital$/i, "");
  const name = helmName(raw);
  const no = (why) => ({ ok: false, name, why });
  if (!vp) return no("not a Vital preset");
  const drop = [];
  const W = s.wavetables || [];
  const all = [1, 2, 3].filter((k) => g(`osc_${k}_on`) && g(`osc_${k}_level`, 0.7) > 0.05).map((k) => {
    const dt = g(`osc_${k}_distortion_type`);
    const t = tableWave(W[k - 1], g(`osc_${k}_wave_frame`));
    if (dt === 7 || dt === 8) t.wave = "fm";
    else if (dt) drop.push(`oscillator ${k} warp`);
    return { k, ...t, semi: g(`osc_${k}_transpose`) + g(`osc_${k}_tune`), lvl: g(`osc_${k}_level`, 0.7), voices: g(`osc_${k}_unison_voices`, 1),
      detune: g(`osc_${k}_unison_detune`) * 10, fmAmt: dt === 7 || dt === 8 ? g(`osc_${k}_distortion_amount`, 0.5) : 0 };
  });
  if (!all.length) return no("no oscillator");
  const o1 = all[0], s0 = o1.semi, l0 = o1.lvl || 1;
  const oscs = all.map((o) => {
    const semi = o.semi - s0;
    return { wave: o.wave, semi: Math.round(semi), cents: Math.round((semi - Math.round(semi)) * 100), lvl: Math.min(1, o.lvl / l0), pw: o.pw ?? null,
      voices: o.voices, detune: o.detune, wt: o.wt, pos: o.pos ?? 0.5, fm: o.wave === "fm" ? { r1: 1, r2: 1, amt: Math.min(1, o.fmAmt), fb: 0 } : null };
  });
  const noise = g("sample_on") ? Math.min(1, g("sample_level", 0.7) / l0) : 0;
  // the first filter that is on (1, then 2)
  const fk = g("filter_1_on") ? 1 : g("filter_2_on") ? 2 : 0;
  let filter = { fam: "none", hz: 20000, res: 0, env: 0 };
  if (fk) {
    const model = g(`filter_${fk}_model`), blend = g(`filter_${fk}_blend`);
    const fam = model >= 5 ? "other" : blend < 0.5 ? "lp" : blend > 1.5 ? "hp" : "bp";
    filter = { fam, what: ["formant", "comb", "phaser"][model - 5] || "other", hz: 440 * 2 ** ((g(`filter_${fk}_cutoff`, 60) - 69) / 12), res: g(`filter_${fk}_resonance`), env: 0 };
  }
  // the modulations: an envelope on the cutoff is the filter's envelope, one LFO on cutoff / pitch / level is kept
  const mods = (s.modulations || []).map((m, i) => ({ ...m, amt: g(`modulation_${i + 1}_amount`) })).filter((m) => m.source && m.destination);
  const fe = fk && mods.find((m) => /^env_[2-6]$/.test(m.source) && m.destination === `filter_${fk}_cutoff`);
  if (fe) filter.env = fe.amt * 128;
  const lm = mods.find((m) => /^lfo_\d$/.test(m.source) && (m.destination === `filter_${fk}_cutoff` || /^osc_1_transpose$|^osc_1_tune$|^volume$|^osc_1_level$/.test(m.destination)));
  const others = mods.length - (fe ? 1 : 0) - (lm ? 1 : 0);
  if (others > 0) drop.push(`${others} modulation(s) left out`);
  const env = (k) => ({ a: g(`env_${k}_attack`) ** 4, d: g(`env_${k}_decay`, 1) ** 4, s: g(`env_${k}_sustain`, 1), r: g(`env_${k}_release`, 0.5476) ** 4 });
  const fenvK = fe ? +fe.source.slice(4) : 2;
  const lfo = lm ? (() => { const n = lm.source.slice(4); const f = g(`lfo_${n}_frequency`, 1);
    return { hz: g(`lfo_${n}_sync`, 1) ? 2 ** f / 2 : 2 ** f, wave: 0, dest: /cutoff/.test(lm.destination) ? "cut" : /transpose|tune/.test(lm.destination) ? "pitch" : "amp",
      depth: /cutoff/.test(lm.destination) ? lm.amt * 128 : /transpose/.test(lm.destination) ? lm.amt * 96 : lm.amt }; })() : null;
  const style = String(vp.preset_style || ""), byName = FX_BY_NAME.find(([re]) => re.test(name));
  const d = { name, cat: STYLE[style] || (byName ? byName[1] : ""), folder: `${hint.folder || ""} ${style}`, mono: g("polyphony", 8) <= 1, legato: !!g("legato"),
    glide: g("portamento_time", -10) > -9 ? 2 ** g("portamento_time") : 0, oscs, noise, filter, amp: env(1), fenv: env(fenvK),
    fx: { delay: !!g("delay_on"), reverb: !!g("reverb_on"), chorus: !!g("chorus_on"), dist: !!g("distortion_on"), rotary: false },
    lfo, trans: Math.round(s0), drop };
  return buildSound(d);
}
