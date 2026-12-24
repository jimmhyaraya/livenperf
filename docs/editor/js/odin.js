// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA
// LIVEnPERF editor: an Odin 2 preset (.odin: a JUCE ValueTree in binary) as a LIVEnPERF sound (js/synthmap.js), for
// Community's library (Odin 2's factory presets are GPL-3.0, as the synth). Odin's values (its source): times in
// seconds, filter frequency in Hz, filter envelope -1..1 = +-64 semitones, oscillator volume in dB.
import { buildSound } from "./synthmap.js?v=eedba4f5";
import { helmName } from "./helm.js?v=eedba4f5";

// JUCE ValueTree::writeToStream: name, properties (name, var), children; ints "compressed" (a byte count, then bytes)
export function parseValueTree(b) {
  let i = 0;
  const dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
  const str = () => { let s = ""; while (i < b.length && b[i]) s += String.fromCharCode(b[i++]); i++; return s; };
  const cint = () => { const n = b[i++]; let v = 0; for (let k = 0; k < n; k++) v |= b[i++] << (8 * k); return v; };
  const val = () => { const n = cint(), at = i, t = b[i]; let v = null;
    if (t === 1) v = dv.getInt32(i + 1, true); else if (t === 2) v = true; else if (t === 3) v = false;
    else if (t === 4) v = dv.getFloat64(i + 1, true); else if (t === 5) v = new TextDecoder().decode(b.subarray(i + 1, at + n - 1));
    i = at + n; return v; };
  const node = () => { const type = str(), props = {}; const np = cint(); for (let k = 0; k < np; k++) { const name = str(); props[name] = val(); }
    const nc = cint(), kids = []; for (let k = 0; k < nc; k++) kids.push(node()); return { type, props, kids }; };
  return node();
}
// -> {name, v: {param or property: value}}
export function parseOdin(bytes) {
  const t = parseValueTree(bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes));
  if (t.type !== "Odin") return null;
  const v = {};
  for (const k of t.kids) { if (k.type === "PARAM") v[k.props.id] = k.props.value; else Object.assign(v, k.props); }
  return { name: String(v.patch_name || ""), v };
}
export const ODIN_KINDS = { Pads: "PAD", "Arps & Sequences": "LEAD", Leads: "LEAD", Stabs: "STAB", Keys: "KEYS", Instruments: "KEYS",
  Bass: "BASS", SFX: "FX", Chiptune: "LEAD", Organ: "ORGN", Chimes: "KEYS", Atmospheres: "PAD" };
export const ODIN_SKIP = new Set(["Drums", "Drones"]);
const AUTHORS = { photonic: "Photonic", rs: "RS", psylion: "psylion", rm: "RM", xr: "XR", tx: "tx", yellowmix: "yellowmix", projektor: "Projektor" };

export function odinToSound(op, hint = {}) {
  const v = (op && op.v) || {}, g = (k, d = 0) => (typeof v[k] === "number" ? v[k] : typeof v[k] === "boolean" ? +v[k] : d);
  const raw = (op && op.name) || String(hint.file || "").replace(/\.odin$/i, "");
  const tag = (/\[([^\]]+)\]\s*$/.exec(raw) || [])[1] || "", clean = raw.replace(/\s*\[[^\]]*\]\s*$/, "");
  const name = helmName(clean), folder = hint.folder || "";
  const no = (why) => ({ ok: false, name, why });
  if (!op) return no("not an Odin preset");
  if (ODIN_SKIP.has(folder)) return no("folder " + folder);
  const cat0 = ODIN_KINDS[folder] || "";
  if (folder === "Atmospheres" && (g("env1_attack") > 1.5 || g("env1_release") > 3)) return no("long atmosphere");
  const WAVE = { 2: null, 3: "wt", 4: "multi", 5: "wt", 6: "chip", 7: "fm", 8: "fm", 15: "noise", 20: "wt", 21: "chip", 22: "wt" };
  const drop = [];
  const oscs = [], semis = [];
  let noise = 0;
  for (const k of [1, 2, 3]) {
    const type = g(`osc${k}_type`, 1), db = g(`osc${k}_vol`, 0);
    if (!(type in WAVE) || db < -30) continue;
    const lvl = 10 ** (db / 20);
    if (type === 15) { noise = Math.max(noise, Math.min(1, lvl)); continue; }
    const wave = type === 2 ? ["saw", "sqr", "tri", "sin"][g(`osc${k}_analog_wave`)] || "saw" : WAVE[type];
    semis.push(g(`osc${k}_oct`) * 12 + g(`osc${k}_semi`) + g(`osc${k}_fine`) / 100);
    oscs.push({ wave, lvl, pw: g(`osc${k}_pulsewidth`, 0.5), cents: g(`osc${k}_fine`), voices: type === 4 ? 4 : 1, detune: type === 4 ? g(`osc${k}_detune`) * 100 : 0,
      pos: g(`osc${k}_position`), wt: "", fm: type === 7 || type === 8 ? { r1: g(`osc${k}_modulator_ratio`, 1) / Math.max(1, g(`osc${k}_carrier_ratio`, 1)), r2: 1, amt: Math.min(1, g(`osc${k}_fm`)), fb: 0 } : null });
    if (type >= 20) drop.push("drawn wave as a wavetable");
  }
  if (!oscs.length) return no("no oscillator");
  const l0 = oscs[0].lvl, s0 = semis[0];
  oscs.forEach((o, k) => { o.lvl = l0 > 0 ? o.lvl / l0 : 1; o.semi = Math.round(semis[k] - s0); o.cents = Math.round((semis[k] - s0 - o.semi) * 100); });
  const uni = g("unison_voices", 1); if (uni > 1) oscs[0].voices = Math.max(oscs[0].voices, uni);
  // the filter: filter 1 when the oscillators go through it, else filter 2
  const which = g("fil1_osc1") || g("fil1_osc2") || g("fil1_osc3") ? 1 : 2, ft = g(`fil${which}_type`, 1);
  const LP = [2, 3, 19, 24], BP = [4, 5], HP = [6, 7, 25];
  let fam = ft === 1 ? "none" : LP.includes(ft) ? "lp" : BP.includes(ft) ? "bp" : HP.includes(ft) ? "hp" : ft === 15 ? (g(`fil${which}_sem_transition`) > 0.3 ? "hp" : g(`fil${which}_sem_transition`) > -0.3 ? "bp" : "lp") : "other";
  const filter = { fam, what: { 30: "comb", 35: "formant", 40: "ring mod" }[ft], hz: g(`fil${which}_freq`, 18000), res: g(`fil${which}_res`), env: g(`fil${which}_env`) * 64 };
  const env = (k) => ({ a: g(`env${k}_attack`), d: g(`env${k}_decay`, 1), s: g(`env${k}_sustain`, 1), r: g(`env${k}_release`, 0.3) });
  const legato = !!v.legato;
  let cat = cat0;
  if (folder === "Arps & Sequences" && g("env1_sustain", 1) < 0.2 && g("env1_decay", 1) < 0.6) cat = "PLCK";
  const d = { name, cat, folder, mono: legato, legato, glide: g("glide"), oscs, noise, filter, amp: env(1), fenv: env(2),
    fx: { delay: g("delay_on"), reverb: g("reverb_on"), chorus: g("chorus_on") || g("flanger_on") || g("phaser_on"), dist: g("dist_on") },
    trans: Math.round(s0), drop };
  if (g("arp_on")) drop.push("Odin's arpeggiator left out");
  const r = buildSound(d);
  if (!r.ok) return r;
  const author = AUTHORS[tag.toLowerCase()] || tag || "";
  const credit = `${author || "Odin 2 factory presets"} - Odin 2 preset '${clean}' - adapted`.slice(0, 200);
  return { ...r, credit, author, license: "GPL-3.0-only" };
}
