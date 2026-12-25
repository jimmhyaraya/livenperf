// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// What a preset was on the other edition (its exchange file's "ye", js/ye.js), kept in this browser under the values it has here: neither
// unit has room for it, and with it the way back is exact. Without it (another computer) the way back is by its values alone.
const KEY = "lnp-ed-passport", MAX = 400;
let map = null;
const all = () => { if (!map) { try { map = new Map(JSON.parse(localStorage.getItem(KEY) || "[]")); } catch { map = new Map(); } } return map; };
const store = () => { for (let n = 0; n < 6; n++) { try { localStorage.setItem(KEY, JSON.stringify([...map])); return; } catch { for (const k of [...map.keys()].slice(0, Math.ceil(map.size / 3))) map.delete(k); } } };
// a sound's key: where it is, its engine and its values (MUTE, LIVEnPERF's 40, is not the
// sound's; an engine with no values of its own has 72, not 96)
export const lnpKey = (engine, p) => `L:${engine}:${Array.from({ length: 96 }, (_, i) => (i === 40 ? 0 : p[i] | 0)).join()}${p[96] ? ":v" + p[96] : ""}`;   // (VINTAGE, when there is)
export const yeKey = (r) => `Y:${r.engine}:${r.p.join()}:${r.voice || ""}`;
export const get = (k) => all().get(k) || null;
export function put(k, v) { if (!v) return; const m = all(); m.delete(k); m.set(k, v); while (m.size > MAX) m.delete(m.keys().next().value); store(); }
