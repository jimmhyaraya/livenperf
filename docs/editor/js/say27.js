// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// (2.7) What a sound's knob says, and its name, as the unit's screens do (lnp_ui.c lnp_panel_val, params.c param_format): the values
// themselves stay inside. The panels: js/panels27.js.
import { PANELS } from "./panels27.js?v=28a60150";
// (what they say is what the unit's panel says: 0.0 .. 10 of the whole turn, lnp_ui.c lnp_panel_val; the values themselves stay inside)
const tenths = (a) => (a === 100 ? "10" : a === -100 ? "-10" : (a < 0 ? "-" : "") + Math.trunc(Math.abs(a) / 10) + "." + Math.abs(a) % 10);
export const ten = (min, max) => (v) => tenths(Math.trunc((v - min) * 100 / (max - min)));
// words over a count's whole range (params.c param_format's last case: ENV SYNC's notes); undefined: none
const word = (q, v) => (q.names && q.names.length ? (q.fmt === 0 ? q.names[Math.trunc((v - q.min) * q.names.length / (q.max - q.min + 1))] : q.names[v - q.min]) : undefined);
// a value's knob on that panel: words, counts and semitones as they are; the rest 0.0 .. 10, a signed one -10 .. 10. own: an engine with no
// panel of its own (its eight EDIT values): 0 .. 100
export function panelText(q, v, own) {
  const w = word(q, v); if (w !== undefined) return w;
  if (q.fmt === 11) return v ? "ON" : "OFF";
  if (q.max - q.min <= 64 && [0, 7].includes(q.fmt)) return (q.fmt === 7 && v > 0 ? "+" : "") + v + (q.unit ? " " + q.unit.toUpperCase() : "");
  return (own ? String : tenths)(q.min < 0 ? Math.trunc(v * 100 / (v < 0 ? -q.min : q.max)) : Math.trunc((v * 100 + (q.max >> 1)) / q.max));
}
// any other value, on the unit's common pages (params.c param_format): ms and s, Hz, %, dB. null: as the editor shows every engine's
const fix = (n, d) => (n / 10 ** d).toFixed(d).replace(/^(-?)0\./, "$1."), expo = (a, b, v) => a * b ** (v / 127);
// at28: after 2.7 a sound's percentages are 0.0 .. 10 there too, a signed one -10 .. +10
export function unitText(q, v, at28) {
  const w = word(q, v); if (w !== undefined) return w;
  const pct = (a) => (a > 0 ? "+" : "") + a + " %";
  if (at28 && q.fmt === 1) return tenths(q.max > 0 ? Math.trunc((v * 100 + (q.max >> 1)) / q.max) : v);
  if (at28 && q.fmt === 2) { const x = q.min ? v : v - 64; return (x > 0 ? "+" : "") + tenths(Math.trunc((x * 100) / (x < 0 ? 64 : 63))); }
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
// what a value of an engine says: a function of the value, or null (as the editor shows every firmware's). q: its description; p: the sound's.
// Not the INSERT's three, which its TYPE names, nor the times of ENV SYNC when the description has not its notes
export function sayer(eName, id, q, p, pe0 = 64, at28 = false) {
  const pn = PANELS[eName];
  if (pn ? id in pn : id >= pe0 && id < pe0 + 8) return (v) => panelText(q, v, !pn && !at28);
  if ((id >= 54 && id <= 56) || (p[59] && [1, 2, 4].includes(id) && !q.names.length) || unitText(q, p[id], at28) === null) return at28 && (q.fmt === 1 || q.fmt === 2) && !(q.names || []).length ? (v) => unitText(q, v, true) : null;
  return (v) => unitText(q, v, at28);
}
// its name on the panel, without what its group already says (LFO; the filter's envelope: its row); null: not there
export function panelName(eName, id, group) {
  const n = (PANELS[eName] || {})[id]; if (!n) return null;
  return group === "sc-lfo" ? n.replace(/^LFO /, "") : group === "sc-env" && id >= 80 ? n.replace(/^.* /, "") : n;
}
