// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA
// LIVEnPERF editor: a sound on its own, to share (a .lnpsound file, one sound or a pack), and the unit's user presets
// (USER 1..32: backup objects 6 and 7, firmware/src/upreset.c up_bank_t), read and written whole through BK_*.
//
// File (JSON, version 1):
//   { format: "livenperf-sound", version: 1, from: {firmware, board, pcount, pe0}, sounds: [sound...] }
//   sound: { name, kind: 1 synth | 2 drums, engine: its name (ANALOG, FM6, DRUM...), np: how many values, p: [np values]
//            (by count: the last 8 the engine's, as the unit maps a user preset), pat?: PAT bytes (a song's sound),
//            seq?: {note: [16], flags: [16]} (a user preset's), needs?: ["USR1", "FM6 bank", "SYN kits"...],
//            attach?: [{type: "sample" | "fm6", from: "USR1" | "B3", id, value, data (base64)}] (what it uses, with it) }
// A value the target firmware lacks takes its default; one it has more of is left out (said in the warnings).
import { LNP, P_AT, P_AT_DEF } from "./format.js?v=06316ec4";

export const SOUND_FORMAT = "livenperf-sound", SOUND_VERSION = 1;
export const UP = { MAGIC: 0x31425055, RSIZE: 192, NSLOT: 16, BANK: 8 + 16 * 192, SLOTS: 32, USED: 0xA5, VER: 1, PMAX: 72, OBJ0: 6 };

// p (np values, by count) -> np2 values: the first np - 8 stay where they are, the engine's 8 go last, the rest defaults
export function mapByCount(p, np, np2, def = (i) => (i === P_AT ? P_AT_DEF : 0)) {
  const out = new Array(LNP.UP_PMAX).fill(0), nc = np - 8, nc2 = np2 - 8;
  for (let i = 0; i < nc2; i++) out[i] = i < nc ? p[i] : def(i);
  for (let k = 0; k < 8; k++) out[nc2 + k] = p[nc + k];
  return out;
}

// ---- the unit's user presets: up_bank_t {u32 magic, u16 rsize, u16 nslot, up_rec_t r[16]}, up_rec_t 192 B:
//      used, ver, engine, np, name[12], int16 p[72], note[16], flags[16]
const asc = (b, o, n) => { let s = ""; for (let i = 0; i < n && b[o + i]; i++) s += String.fromCharCode(b[o + i]); return s; };
export function decodeUpBank(b) {
  const out = Array.from({ length: UP.NSLOT }, () => null);
  if (!b || b.length !== UP.BANK) return out;
  const v = new DataView(b.buffer, b.byteOffset, b.byteLength);
  if (v.getUint32(0, true) !== UP.MAGIC || v.getUint16(4, true) !== UP.RSIZE || v.getUint16(6, true) !== UP.NSLOT) return out;
  for (let k = 0; k < UP.NSLOT; k++) {
    const o = 8 + k * UP.RSIZE;
    if (b[o] !== UP.USED || b[o + 1] !== UP.VER || b[o + 3] < 8 || b[o + 3] > UP.PMAX || !b[o + 4]) continue;
    const p = Array.from({ length: UP.PMAX }, (_, i) => v.getInt16(o + 16 + 2 * i, true));
    out[k] = { engine: b[o + 2], np: b[o + 3], name: asc(b, o + 4, 12), p,
      seq: { note: Array.from(b.subarray(o + 160, o + 176)), flags: Array.from(b.subarray(o + 176, o + 192)) } };
  }
  return out;
}
// recs: 16 records or null; raw: the bank as it came (a slot left null keeps its bytes)
export function encodeUpBank(recs, raw) {
  const b = new Uint8Array(UP.BANK);
  if (raw && raw.length === UP.BANK) b.set(raw);
  const v = new DataView(b.buffer);
  v.setUint32(0, UP.MAGIC, true); v.setUint16(4, UP.RSIZE, true); v.setUint16(6, UP.NSLOT, true);
  recs.forEach((r, k) => {
    if (r === undefined) return;                                   // (undefined: as it was)
    const o = 8 + k * UP.RSIZE;
    b.fill(0, o, o + UP.RSIZE);
    if (!r) return;                                                // (null: an empty slot)
    b[o] = UP.USED; b[o + 1] = UP.VER; b[o + 2] = r.engine; b[o + 3] = r.np;
    const name = upName(r.name);
    for (let i = 0; i < name.length; i++) b[o + 4 + i] = name.charCodeAt(i);
    for (let i = 0; i < UP.PMAX; i++) v.setInt16(o + 16 + 2 * i, Math.max(-32768, Math.min(32767, r.p[i] | 0)), true);
    if (r.seq) { b.set(r.seq.note.slice(0, 16).map((x) => x & 255), o + 160); b.set(r.seq.flags.slice(0, 16).map((x) => x & 255), o + 176); }
  });
  return b;
}
// a user preset's name: 1..12 printable ASCII, upper case as the unit shows it
export const upName = (s) => {
  const n = String(s || "").normalize("NFD").replace(/[̀-ͯ]/g, "").replace(/[^\x20-\x7e]/g, "").toUpperCase().trim().slice(0, 12);
  return n || "SOUND";
};

// ---- the file
// sounds: [{name, kind, engine (index), np, p, pat?, seq?, needs?}]; info: the unit's INFO (engine names)
export function soundFile(sounds, info) {
  const eng = (d) => (d.kind === 2 ? "DRUM" : (info.engines || [])[d.engine] || "E" + d.engine);
  return { format: SOUND_FORMAT, version: SOUND_VERSION,
    from: { firmware: info.version || "", board: info.board || 0, pcount: info.pcount, pe0: info.pe0 },
    sounds: sounds.map((d) => ({ name: d.name || "", kind: d.kind, engine: eng(d), np: d.np, p: d.p.slice(0, d.np),
      ...(d.pat && d.pat.length ? { pat: d.pat.slice() } : {}), ...(d.seq ? { seq: d.seq } : {}),
      ...(d.needs && d.needs.length ? { needs: d.needs } : {}), ...(d.attach && d.attach.length ? { attach: d.attach } : {}) })) };
}
// -> {sounds: [{name, kind, engine (index on this unit), np: info.pcount, p, pat, seq, needs}], warnings: [key, args]}
// throws Error("badSound" | "soundNewer") for a file this editor cannot take
export function readSoundFile(f, info) {
  if (!f || f.format !== SOUND_FORMAT || !Array.isArray(f.sounds)) throw new Error("badSound");
  if (!(f.version >= 1)) throw new Error("badSound");
  if (f.version > SOUND_VERSION) throw new Error("soundNewer");
  const warnings = [], sounds = [], np2 = info.pcount;
  for (const x of f.sounds) {
    const kind = x && x.kind === 2 ? 2 : x && x.kind === 1 ? 1 : 0;
    const np = x && Number.isInteger(x.np) ? x.np : 0;
    if (!kind || np < 9 || np > LNP.UP_PMAX || !Array.isArray(x.p) || x.p.length !== np || !x.p.every(Number.isInteger)) { warnings.push(["soundBad", { name: (x && x.name) || "?" }]); continue; }
    const engine = kind === 2 ? info.nengines : (info.engines || []).indexOf(String(x.engine));
    if (engine < 0) { warnings.push(["soundNoEngine", { name: x.name || "?", engine: x.engine }]); continue; }
    if (np > np2) warnings.push(["soundNewerParams", { name: x.name || "?" }]);
    const pat = Array.isArray(x.pat) ? x.pat.filter((b) => Number.isInteger(b) && b >= 0 && b < 256 && (b < 128 || b & 63)).slice(0, LNP.ARP_PATN) : [];
    const seq = x.seq && Array.isArray(x.seq.note) && Array.isArray(x.seq.flags) ? { note: x.seq.note.slice(0, 16).map((b) => b & 127), flags: x.seq.flags.slice(0, 16).map((b) => b & 255) } : null;
    const needs = Array.isArray(x.needs) ? x.needs.map(String).slice(0, 8) : [];
    const attach = Array.isArray(x.attach) ? x.attach.filter((a) => a && (a.type === "sample" ? /^USR\d$/.test(a.from) : a.type === "fm6" && /^B\d+$/.test(a.from))
      && Number.isInteger(a.id) && a.id >= np - 8 && a.id < np && Number.isInteger(a.value) && typeof a.data === "string").map((a) => ({ ...a, id: a.id - np + np2 })) : [];
    sounds.push({ name: String(x.name || "").slice(0, 12), kind, engine, np: np2, p: mapByCount(x.p, np, np2), pat, seq, needs, attach,
      engineName: kind === 2 ? "DRUM" : info.engines[engine] });
  }
  if (f.from && f.from.board === 1 && !info.board && sounds.some((d) => d.kind === 1 && d.p[P_AT] !== P_AT_DEF && np2 > P_AT))
    warnings.push(["soundPressure", {}]);
  return { sounds, warnings };
}

// what a sound uses that stays on its unit, from the unit's own names of its engine's values (DESC, while it is on a track):
// a user sample (USR1..), a user drum synth kit (SYN1..), a patch of the FM6 bank (B1..). descs: {id: {label, min, names}}
// -> [{id, value, name}]: the parameter, its value and what it names ("USR3+4": two slots, not one)
export function soundLinks(d, descs, pe0) {
  const out = [];
  for (let k = 0; k < 8; k++) {
    const id = pe0 + k, q = descs[id], v = d.p[id];
    let n = q && q.names && q.names[v - q.min];
    if (q && !n && q.label === "PTCH" && q.max >= 27) { const nf = q.max + 1 - 27; n = v < nf ? "F" + (v + 1) : "B" + (v - nf + 1); }   // (FM6: F1.., then the bank's 27; DESC sends no names for a number)
    if (!n) continue;
    if (/^USR\d/.test(n) || /^SYN\d/.test(n) || (q.label === "PTCH" && /^B\d+$/.test(n))) out.push({ id, value: v, name: n });
  }
  return out;
}
export const linkNeeds = (links) => [...new Set(links.flatMap((l) => (/^USR\d\+\d/.test(l.name) ? ["USR" + l.name[3], "USR" + l.name[5]]
  : /^USR/.test(l.name) ? [l.name] : /^SYN/.test(l.name) ? ["SYN kits"] : ["FM6 bank"])))];
export const soundNeeds = (d, descs, pe0) => linkNeeds(soundLinks(d, descs, pe0));
// what can travel with a sound: a whole user sample slot (USRn, one slot) or one FM6 bank patch (Bn)
//   attach: {type: "sample", from: "USR2", id, value, data: base64 of the slot image}
//           {type: "fm6", from: "B4", id, value, data: base64 of the 128-byte packed voice}
export const attachable = (l) => /^USR\d$/.test(l.name) || /^B\d+$/.test(l.name);
export const slotOf = (name) => +name.replace(/^\D+/, "");      // USR2 -> 2, B14 -> 14
export const b64 = (u8) => { let s = ""; for (let i = 0; i < u8.length; i += 8192) s += String.fromCharCode(...u8.subarray(i, i + 8192)); return btoa(s); };
export const unb64 = (t) => Uint8Array.from(atob(t), (c) => c.charCodeAt(0));
// the value a linked parameter takes when what it names goes to another slot (USR1..USR4 and B1..B27 are named in a row)
export const relink = (value, from, to) => value + (slotOf(to) - slotOf(from));
