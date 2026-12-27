// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA
// LIVEnPERF editor: a sound on its own, to share (a .lnpsound file, one sound or a pack), and the unit's user presets
// (USER 1..32: backup objects 6 and 7, firmware/src/upreset.c up_bank_t; 1.0: USER 144/240 in objects 52..), read and
// written whole through BK_*.
//
// File (JSON, version 1):
//   { format: "livenperf-sound", version: 1, from: {firmware, board, pcount, pe0}, sounds: [sound...] }
//   sound: { name, kind: 1 synth | 2 drums, engine: its name (ANALOG, FM6, DRUM...), np: how many values, p: [np values]
//          cat (0.21, optional): its kind, one of USER_KINDS (BASS KEYS ORGN PAD LEAD PLCK STAB FX)
//            (by count: the last 8 the engine's, as the unit maps a user preset), pat?: PAT bytes (a song's sound),
//            seq?: {note: [16], flags: [16]} (a user preset's), needs?: ["USR1", "FM6 bank", "SYN kits"...],
//            attach?: [{type: "sample" | "fm6", from: "USR1" | "B3", id, value, data (base64)}] (what it uses, with it),
//            x?: [24 values] (2.6: the engine's own values past its eight, ids 72..95; none: a sound of before 2.6),
//            vint?: 1..10 (VINTAGE, id 96, any engine's; none: 0) }
// A value the target firmware lacks takes its default; one it has more of is left out (said in the warnings).
import { LNP, P_AT, P_AT_DEF } from "./format.js?v=447d31f9";
import { XPK } from "./xpack.js?v=447d31f9";

export const SOUND_FORMAT = "livenperf-sound", SOUND_VERSION = 1;
export const UP = { MAGIC: 0x31425055, RSIZE: 192, NSLOT: 16, BANK: 8 + 16 * 192, SLOTS: 32, USED: 0xA5, VER: 1, PMAX: 72, OBJ0: 6 };

// ---- (LIVEnPERF 2.6, Core claude/v26-motores: upreset.c) an engine's own values, up to 24 (ids 72..95). Here a sound that has them
// has p[72..95]; one of 72 values is of before 2.6, and a unit of 2.6 turns it into its engine's as it is now (TRACK_PUT with a byte
// 1, or by itself when it is a USER one). A USER record has no room for them: they take the places of values a sound never brings,
// told by the kind's top bit (a place named twice is the last one's: the other is a value that engine has not). XAT: for each engine that has them, those places in order (the last twelve are the engine's own list)
export const OWN = { ID0: 72, N: 24, VINT: 96, BIT: 0x80 };
// VINTAGE (id 96, 0..10, after the engine's own values; up_vint in upreset.c): a USER record keeps it in PRIO's byte, PRIO - 4 x VINTAGE.
// A unit has it when its TRACK_DUMP brings that value (proto.js readInfo: info.vint), whatever its version
const PRIO = 42;
export const vintOf = (b) => (b < 0 ? Math.ceil(-b / 4) : 0);
export const vintByte = (prio, v) => prio - 4 * v;
const XAT0 = [25, 26, 27, 29, 30, 31, 32, 49, 50, 51, 52, 40], X12 = (a, z) => [...XAT0, ...a, ...new Array(12 - a.length).fill(z)];
// (2.7) J-OBX (engine 28): its P_X12 (the switches, 16..31) in FTYPE, the other places of the 12 in PAN (eng_obx.c OBX_XAT). A record
// without that 16 is a 2.6 sound's: its first 12 only, FTYPE and PAN its own
const OBX = 28, OBX_SW = 16;
const XAT = { 2: X12([30, 31, 32, 49, 0, 39, 58, 15, 7], 7), 9: X12([30, 31, 32, 49, 50, 51, 52, 40, 58], 58), 12: XAT0, 13: XAT0, 14: XAT0,
  25: X12([58, 39], 0), 27: XAT0, 28: X12([58], 39) };
const xatOf = (e, sw) => (e === OBX && sw < OBX_SW ? XAT0 : XAT[e]);
const XDEF = { 0: 104, 29: 16, 30: 2, 32: 64 };                   // (those places' defaults, params.c; the others' is 0)
// (2.7, Core lnp_xpack.h) an engine with more of them than those places hold has them packed: the kind's bit 6 with the top one, a stream of
// bits, each value less its least, the first one's lowest bit first, over the 15 places a sound never brings. 2.6 does not know the mark
const PK = { BIT: 0x40, AT: [25, 26, 27, 29, 30, 31, 32, 49, 50, 51, 52, 40, 0, 39, 58], E: { 2: XPK["J-CZ1"], 13: XPK["J-PRO"] } };
// which of them 2.6 did not have (the others go in its places): J-PRO all but PW A, the KEYBOARD and the filter's envelope; J-CZ1 the complete tone's
const NEW27 = { 2: (k) => k >= 4 && k <= 6, 13: (k) => ![0, 1, 8, 9, 10, 11].includes(k) };
function unpack27(e, b, o) {
  const x = new Array(OWN.N).fill(0); let at = 0;
  for (const [k, bits, min, max, , y, ymax] of PK.E[e]) { let v = 0; for (let i = 0; i < bits; i++, at++) v |= (b[o + 18 + PK.AT[at >> 3]] >> (at & 7) & 1) << i; x[k] = Math.min(max, min + v); if (y !== undefined) x[y] = Math.max(0, Math.min(ymax, min + v - max)); }
  return x;
}
function pack27(e, x, b, o) {
  for (const id of PK.AT) b[o + 18 + id] = 0; let at = 0;
  for (const [k, bits, min, max, , y, ymax] of PK.E[e]) { const v = Math.max(min, Math.min(max, x[k] | 0)) - min + (y !== undefined && x[k] >= max ? Math.max(0, Math.min(ymax, x[y] | 0)) : 0); for (let i = 0; i < bits; i++, at++) b[o + 18 + PK.AT[at >> 3]] |= (v >> i & 1) << (at & 7); }
}
// does this sound need the packed form? (the same sound without: 2.6 reads it too)
const needs27 = (e, p) => !!PK.E[e] && PK.E[e].some(([k, , , max, def, y]) => (NEW27[e](k) && (p[OWN.ID0 + k] | 0) !== def) || (y !== undefined && p[OWN.ID0 + k] >= max && p[OWN.ID0 + y] > 0));
export const is27u = (info) => !!info && is26u(info) && (info.engines || [])[3] === "-";
// the connected unit's identity number (567XYZ), said at each connection
let unitFw = 0;
export const setUnitFw = (v) => { unitFw = v >= 567000 && v <= 567999 ? v : 0; };
export const hasOwn = (p) => !!p && p.length > OWN.ID0;
export const cutP = (p, np) => [...p.slice(0, np), ...p.slice(OWN.ID0)];   // (p's np values, and its engine's own when it has them)
// J-FISA (29) is stored as engine 7 (WHEEL, now J-B3) with REG 16..23, as 2.5 plays it
const ORGAN = 7, FISA = 29, REG = 64;
export const is26u = (info) => !!info && info.nengines >= 30;
// the records of a USER as this unit has them: one with own values is a newer firmware's on a unit of before 2.6; on 2.6 the combos are J-FISA's
export const recsFor = (info, recs) => recs.map((r) => (!r ? r : r.own && (!is26u(info) || (r.pk && !is27u(info))) ? { ...r, newer: true }
  : is26u(info) && !r.newer && r.engine === ORGAN && r.np === 72 && r.p[REG] >= 16 ? { ...r, engine: FISA, p: r.p.map((v, i) => (i === REG ? v - 16 : v)) } : r));

// p (np values, by count) -> np2 values: the first np - 8 stay where they are, the engine's 8 go last, the rest defaults
// (QW-26-13: a track of 2.6 answers 96: its np are 72 all the same, the engine's own come after)
export function mapByCount(p, np, np2, def = (i) => (i === P_AT ? P_AT_DEF : 0)) {
  np = Math.min(np, OWN.ID0);
  const out = new Array(LNP.UP_PMAX).fill(0), nc = np - 8, nc2 = np2 - 8;
  for (let i = 0; i < nc2; i++) out[i] = i < nc ? p[i] : def(i);
  for (let k = 0; k < 8; k++) out[nc2 + k] = p[nc + k];
  return np === OWN.ID0 && np2 === OWN.ID0 && hasOwn(p) ? [...out, ...p.slice(OWN.ID0)] : out;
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
// ---- (LIVEnPERF 1.0, Core 2684590) USER 144 (FM-1) / 240 (SMK-37): banks of 24 records of 160 B, no header (3840 B), backup
//      ids 52.. (52..57 FM-1, 52..61 SMK-37; listed with 0 B while a bank is empty); record: used 0xA5, ver 2, engine, np,
//      name[12] (printable, 0s after), int16 LE p[72] from 16: the 0.9 record without its 32 B of pattern. Slot k: id 52 + k/24,
//      record k%24. SLOOP's 6 / 7 are empty there and refused: an older file's are brought over here (slot k stays k).
export const UP2 = { RSIZE: 160, NSLOT: 24, BANK: 24 * 160, VER: 2, OBJ0: 52, MAXB: 17 }   // (1.4: 52..59 FM-1, 52..63 SMK-37; 1.4.1: 52..64 / 52..68);
export const isUserBank2 = (id) => id >= UP2.OBJ0 && id < UP2.OBJ0 + UP2.MAXB;
// how this unit keeps USER, from its BK_LIST: {v: 2, ids: [52..], per: 24, slots} (1.0) or {v: 1, ids: [6, 7], per: 16, slots: 32}
// (1.4) the banks' length says the layout: 3784 B is 1.4's, 3840 B 1.0..1.3's. All empty: v3 (hint true), else 2 (the
// write tries the other on rc 2: unsure)
// (2.7) cz: the unit keeps J-CZ1's envelopes in its last bank (lnp_czt.c): one bank of sounds less. czId: that bank
export function userLayout(items, v3hint = null, cz = false) {
  const its = items.filter((x) => isUserBank2(x.id)), ids = its.map((x) => x.id).sort((a, b) => a - b);
  if (!ids.length) return { v: 1, ids: [UP.OBJ0, UP.OBJ0 + 1], per: UP.NSLOT, slots: UP.SLOTS };
  const v3 = its.some((x) => x.len === UP3.BANK) ? true : its.some((x) => x.len === UP2.BANK) ? false : v3hint;
  const per = v3 === false ? UP2.NSLOT : UP3.NSLOT;
  return v3 === false ? { v: 2, ids, per, slots: ids.length * per } : { v: 3, ids, per, slots: (ids.length - (cz ? 1 : 0)) * per, ...(cz ? { czId: ids[ids.length - 1] } : {}), unsure: v3 == null };
}
// J-CZ1's envelopes in USER banks: a record marked 0xC5 (89 B of them), its place k of the last bank being TREF 41 + k
export const CZT = { USED: 0xC5, REF0: 41, RSIZE: 90 };
export function czRecords(banks) {                                    // -> Map place -> the record's 90 bytes
  const m = new Map();
  for (const b of banks) if (b && b.length === UP3.BANK) for (let k = 0; k < UP3.NSLOT; k++) { const o = 4 + k * UP3.RSIZE; if (b[o] === CZT.USED) m.set(k, b.slice(o, o + UP3.RSIZE)); }
  return m;
}
export function putCzRecords(bank, m) {                               // the envelopes of m into bank (a copy), at their places
  const out = bank && bank.length === UP3.BANK ? Uint8Array.from(bank) : encodeUpBank3([], null);
  for (const [k, r] of m) out.set(r, 4 + k * UP3.RSIZE);
  return out;
}
// a complete J-CZ1 tone's envelopes: TREF 1..40 the factory's, 41.. a record of the store; 0 and 127 none (127: the unit would take
// the picked track's: never written)
export const czRef = (r) => (r && r.engine === 2 && hasOwn(r.p) && r.p[OWN.ID0 + 4] && r.p[OWN.ID0 + 6] >= CZT.REF0 && r.p[OWN.ID0 + 6] < CZT.REF0 + UP3.NSLOT ? r.p[OWN.ID0 + 6] - CZT.REF0 : -1);
const sameBytes = (a, b) => !!a && !!b && a.length === b.length && a.every((x, i) => x === b[i]);
// incoming sounds (by slot) find places for their envelopes in this unit's store. from: the envelopes they come with (place -> record);
// unit: the unit's now; busy: places that may not change (a sound that stays, a part playing, an old sound).
// -> {recs (TREF moved where needed), store (place -> record to write), full: [slots with no place]}. Equal envelopes share a place
export function czPlace(recs, from, unit, busy) {
  const store = new Map([...unit].filter(([k]) => busy.has(k))), full = [], out = recs.slice();
  recs.forEach((r, slot) => {
    const at = czRef(r); if (at < 0) return;
    const env = from.get(at); if (!env) return;             // (no envelopes came with it: its TREF as it is)
    let k = [...store].find(([, v]) => sameBytes(v, env))?.[0];
    if (k === undefined) k = !busy.has(at) && !store.has(at) ? at : Array.from({ length: UP3.NSLOT }, (_, i) => i).find((i) => !busy.has(i) && !store.has(i));
    if (k === undefined) { full.push(slot); return; }
    store.set(k, env);
    if (k !== at) { const p = r.p.slice(); p[OWN.ID0 + 6] = CZT.REF0 + k; out[slot] = { ...r, p }; }
  });
  return { recs: out, store, full };
}
// the same USER in this unit's layout: records by slot (any layout) -> Map id -> bank bytes (a slot past it: in over)
export function userBanksFor(lay, recs) {
  const m = new Map(), over = [];
  if (lay.v !== 3) recs = recs.map((r, k) => (r && (r.newer || r.own) ? (k < lay.slots && over.push(k), null) : r));   // (no such record in an older layout: said, not written wrong)
  lay.ids.forEach((id, b) => m.set(id, encodeUserBank(lay, recs.slice(b * lay.per, (b + 1) * lay.per).concat(new Array(lay.per).fill(null)).slice(0, lay.per), null)));
  // (2.7) a sound in the envelopes' bank is written where it was (the unit keeps it, unlisted) and said by the caller (old)
  const end = lay.ids.length * lay.per, old = [];
  recs.forEach((r, k) => { if (r && k >= end) over.push(k); else if (r && k >= lay.slots) old.push(k); });
  return { m, over, old };
}
export function decodeUpBank2(b) {
  const out = Array.from({ length: UP2.NSLOT }, () => null);
  if (!b || b.length !== UP2.BANK) return out;
  const v = new DataView(b.buffer, b.byteOffset, b.byteLength);
  for (let k = 0; k < UP2.NSLOT; k++) {
    const o = k * UP2.RSIZE;
    if (b[o] !== UP.USED || b[o + 1] !== UP2.VER || b[o + 3] < 8 || b[o + 3] > UP.PMAX || !b[o + 4]) continue;
    out[k] = { engine: b[o + 2], np: b[o + 3], name: asc(b, o + 4, 12), p: Array.from({ length: UP.PMAX }, (_, i) => v.getInt16(o + 16 + 2 * i, true)) };
  }
  return out;
}
// as encodeUpBank: recs[k] undefined = as it was, null = empty; a record's seq is not kept (1.0 has no pattern there)
export function encodeUpBank2(recs, raw) {
  const b = new Uint8Array(UP2.BANK);
  if (raw && raw.length === UP2.BANK) b.set(raw);
  const v = new DataView(b.buffer);
  recs.forEach((r, k) => {
    if (r === undefined || k >= UP2.NSLOT) return;
    const o = k * UP2.RSIZE;
    b.fill(0, o, o + UP2.RSIZE);
    if (!r) return;
    b[o] = UP.USED; b[o + 1] = UP2.VER; b[o + 2] = r.engine; b[o + 3] = r.np;
    const name = upName(r.name);
    for (let i = 0; i < name.length; i++) b[o + 4 + i] = name.charCodeAt(i);
    for (let i = 0; i < UP.PMAX; i++) v.setInt16(o + 16 + 2 * i, Math.max(-32768, Math.min(32767, r.p[i] | 0)), true);
  });
  return b;
}
// ---- (LIVEnPERF 1.4, Core 015ca3f) USER 252 (FM-1) / 420 (SMK-37): banks 52.. of u32 "UPB3" + 42 records of 90 B
//      (3784 B): used 0xA5, ver 3, engine, np (72), name[12], kind (0 unknown, 1..8 BASS..FX), athi (P_AT's high byte),
//      int8 p[72] (P_AT = athi * 256 + (uint8) p[63]). Slot k: bank 52 + k / 42, record k % 42. A 3840 B bank: rc 2
export const UP3 = { MAGIC: 0x33425055, RSIZE: 90, NSLOT: 42, BANK: 4 + 42 * 90, VER: 3, NP: 72, OBJ0: 52 };
// A record in use that this editor does not know (a newer firmware's: a bit it does not have in kind, another version or count) is
// {newer: true, raw: its bytes}: its place is taken, it goes back byte for byte (Send, a restore, a move, a copy), and nothing else is done with it
const LAST_ENG = 26;                                               // (the last engine number a record of before 2.6 can have: REZO, a 2.1 prototype's)
// (2.6's own values, OWN, are known: {own: true}; what a unit of before does with them, recsFor)
const known3 = (b, o) => b[o + 1] === UP3.VER && b[o + 3] === UP3.NP && b[o + 4] && (b[o + 16] <= 8 ? b[o + 2] <= LAST_ENG : (b[o + 16] & 63) <= 8 && !!(b[o + 16] & OWN.BIT) && !!(b[o + 16] & PK.BIT ? PK.E : XAT)[b[o + 2]]);
export const USER_KINDS = ["BASS", "KEYS", "ORGN", "PAD", "LEAD", "PLCK", "STAB", "FX"];
export function decodeUpBank3(b) {
  const out = Array.from({ length: UP3.NSLOT }, () => null);
  if (!b || b.length !== UP3.BANK) return out;
  const v = new DataView(b.buffer, b.byteOffset, b.byteLength);
  if (v.getUint32(0, true) !== UP3.MAGIC) return out;
  for (let k = 0; k < UP3.NSLOT; k++) {
    const o = 4 + k * UP3.RSIZE;
    if (b[o] !== UP.USED) continue;
    const p = Array.from({ length: UP.PMAX }, (_, i) => (i === P_AT ? (v.getInt8(o + 17) * 256 + b[o + 18 + i]) : v.getInt8(o + 18 + i)));
    out[k] = { engine: b[o + 2], np: UP3.NP, name: asc(b, o + 4, 12), kind: b[o + 16], p };
    const vt = vintOf(p[PRIO]), last = (x) => { if (vt) { p[PRIO] += 4 * vt; out[k].p = [...p, ...x, vt]; } };
    if (known3(b, o) && b[o + 16] & OWN.BIT) {
      const pk = !!(b[o + 16] & PK.BIT), at = pk ? PK.AT : xatOf(b[o + 2], b[o + 18 + 58]), x = pk ? unpack27(b[o + 2], b, o) : Array.from({ length: OWN.N }, (_, i) => (at.lastIndexOf(at[i]) === i && i < at.length ? v.getInt8(o + 18 + at[i]) : 0));
      for (const i of at) p[i] = XDEF[i] || 0;
      Object.assign(out[k], { own: true, ...(pk ? { pk } : {}), raw: b.slice(o, o + UP3.RSIZE), kind: b[o + 16] & 63, p: [...p, ...x] }); last(x);
    } else if (!known3(b, o)) Object.assign(out[k], { newer: true, raw: b.slice(o, o + UP3.RSIZE), name: upName(out[k].name || "?"), kind: (b[o + 16] & 15) <= 8 ? b[o + 16] & 15 : 0 });
    else if (!XAT[b[o + 2]] || b[o + 2] === OBX) last(new Array(OWN.N).fill(0));   // (an engine with no own values: its record has no mark)
  }
  return out;
}
export function encodeUpBank3(recs, raw) {
  const b = new Uint8Array(UP3.BANK);
  if (raw && raw.length === UP3.BANK) b.set(raw);
  const v = new DataView(b.buffer);
  v.setUint32(0, UP3.MAGIC, true);
  // a sound nobody changed keeps its bytes as the unit wrote them: saving another one of its bank never rewrites it
  const was = raw && raw.length === UP3.BANK ? decodeUpBank3(raw) : [], same = (a, z) => !!a && !a.newer && a.engine === z.engine && a.kind === z.kind && a.name === z.name && a.np === z.np && a.p.length === z.p.length && a.p.every((x, i) => x === z.p[i]);
  recs.forEach((r, k) => {
    if (r === undefined || k >= UP3.NSLOT) return;
    const o = 4 + k * UP3.RSIZE;
    // (but a J-CZ1 the editor left in the places of before, which a 2.7 misreads, is written again, packed: that puts it right)
    if (r && !r.newer && same(was[k], r) && !(unitFw >= 567270 && r.engine === 2 && r.own && !r.pk)) return;
    b.fill(0, o, o + UP3.RSIZE);
    if (!r) return;
    if (r.newer) { b.set(r.raw, o); return; }
    const p = r.np === UP3.NP ? r.p : mapByCount(r.p, r.np || UP3.NP, UP3.NP);
    const fisa = r.engine === FISA, at = hasOwn(p) ? xatOf(r.engine, p[OWN.ID0 + 12]) : null;
    b[o] = UP.USED; b[o + 1] = UP3.VER; b[o + 2] = fisa ? ORGAN : r.engine; b[o + 3] = UP3.NP;
    const name = upName(r.name);
    for (let i = 0; i < name.length; i++) b[o + 4 + i] = name.charCodeAt(i);
    const vt = p[OWN.VINT] | 0; b[o + 16] = r.kind >= 0 && r.kind <= 8 ? r.kind : 0;
    for (let i = 0; i < UP3.NP; i++) {
      if (i === P_AT) { const a = Math.max(-32768, Math.min(32767, p[i] | 0)); v.setInt8(o + 17, a >> 8); b[o + 18 + i] = a & 255; }
      else v.setInt8(o + 18 + i, Math.max(-128, Math.min(127, (i === PRIO ? vintByte(p[i] | 0, vt) : p[i] | 0) + (fisa && i === REG ? 16 : 0))));
    }
    // J-CZ1 and J-PRO of a 2.7 or later are always packed, as the unit writes them: in the places of before, a 2.7 reads other values
    // of theirs (J-CZ1's mode among them)
    if (at && (needs27(r.engine, p) || ((r.pk || unitFw >= 567270) && PK.E[r.engine]))) { b[o + 16] |= OWN.BIT | PK.BIT; pack27(r.engine, p.slice(OWN.ID0), b, o); }
    else if (at) { b[o + 16] |= OWN.BIT; at.forEach((id, i) => v.setInt8(o + 18 + id, Math.max(-128, Math.min(127, p[OWN.ID0 + i] | 0)))); }
  });
  return b;
}
// a bank with no record of a newer firmware: a unit of before refuses the whole bank for one of them (lnp_bk.c). -> {b, left: ["U02 NAME"]}
export function withoutNewer(b, bank, info = null) {                  // (info: the unit's, one that knows some of them: 2.6 the own values, 2.7 the packed too)
  const left = [], recs = anyUserBank(b).recs, out = Uint8Array.from(b);
  recs.forEach((r, k) => { if (r && (r.newer || (r.own && !is26u(info)) || (r.pk && !is27u(info)))) { left.push(`${uLabel(bank * UP3.NSLOT + k)} ${r.name}`); out.fill(0, 4 + k * UP3.RSIZE, 4 + (k + 1) * UP3.RSIZE); } });
  return { b: out, left };
}
// a bank for a unit without VINTAGE: it would play PRIO as LAST. PRIO as it was, and which presets had it -> {b, left}
export function withoutVint(b, bank) {
  if (!b || b.length !== UP3.BANK) return { b, left: [] };
  const left = [], out = Uint8Array.from(b);
  decodeUpBank3(b).forEach((r, k) => { if (r && !r.newer && r.p[OWN.VINT]) { left.push(`${uLabel(bank * UP3.NSLOT + k)} ${r.name}`); out[4 + k * UP3.RSIZE + 18 + PRIO] = r.p[PRIO] & 255; } });
  return { b: out, left };
}
// (QA Web QW-251-1) ... but one whose engine it does not have it takes, and makes it PHYS with the factory's values, with no word
// (lnp_bk_gone_user, before the check): with such a record in it, the bank goes without the newer ones from the start
export const newerLost = (b, nengines) => b.length === UP3.BANK && anyUserBank(b).recs.some((r) => r && (r.newer || r.own) && r.engine >= nengines);
// a USER bank of any layout -> its records, by the slot of the whole USER (0.9 16 x 192, 1.0 24 x 160, 1.4 42 x 90)
export function anyUserBank(b) {
  if (!b || !b.length) return { per: 0, recs: [] };
  if (b.length === UP3.BANK) return { per: UP3.NSLOT, recs: decodeUpBank3(b) };
  if (b.length === UP2.BANK) return { per: UP2.NSLOT, recs: decodeUpBank2(b) };
  if (b.length === UP.BANK) return { per: UP.NSLOT, recs: decodeUpBank(b) };
  return { per: 0, recs: [] };
}
export const decodeUsers = (lay, raws) => raws.flatMap((b) => (lay.v === 3 ? decodeUpBank3(b) : lay.v === 2 ? decodeUpBank2(b) : decodeUpBank(b)));
export const encodeUserBank = (lay, part, raw) => (lay.v === 3 ? encodeUpBank3(part, raw) : lay.v === 2 ? encodeUpBank2(part, raw) : encodeUpBank(part, raw));
// 0.9's banks 6, 7 (an older backup or move file) -> 1.0's: Map 52 -> slots 1-24, 53 -> 25-32 (the rest of 53 empty)
export function upgradeUserBanks(b6, b7) {
  const recs = [...decodeUpBank(b6), ...decodeUpBank(b7)];
  return new Map([[UP2.OBJ0, encodeUpBank2(recs.slice(0, 24))], [UP2.OBJ0 + 1, encodeUpBank2([...recs.slice(24), ...new Array(16).fill(null)])]]);
}
// a USER slot as the unit shows it: "U07", "U144"
export const uLabel = (k) => "U" + String(k + 1).padStart(2, "0");
// a user preset's name: 1..12 printable ASCII, upper case as the unit shows it
export const upName = (s) => {
  const n = String(s || "").normalize("NFD").replace(/[̀-ͯ]/g, "").replace(/[^\x20-\x7e]/g, "").toUpperCase().trim().slice(0, 12);
  return n || "SOUND";
};

// ---- engines retired in 1.1 (Core 3a0eb69): their places stay, named "-" (DIGITAL 1, TRIO 6, GRAIN 8); LOFI's place 3
// is CHIP (LOFI + TRIO). The unit turns a sound of a retired engine into a factory one when it loads it (lnp_retired)
// 2.7 (Core df63738b, 5db1fd81; Jim 2026-12-23) retires CHIP, with the TRIO it played, and OPS4, the same way
export const RETIRED = { 1: "DIGITAL", 3: "CHIP", 6: "TRIO", 8: "GRAIN", 19: "OPS4", 21: "WAVE" };   // (after 2.7, Jim 2026-12-24: WAVE too, on the FM-1 and the SMK-37)
const isRetired = (info, i) => (info.engines || [])[i] === "-";
// their factory presets, as the unit plays them now, by name (lnp_parts.c LNP_NEAR_CHIP, LNP_NEAR_OPS4) CHIP's 23, TRIO's from 8 on, and OPS4's 11; a number past them: the last
const near = (e, l) => l.split("|").map((x) => (x.includes(":") ? x.split(":") : [e, x]));
export const NEAR_CHIP = near("ANALOG", "PWM LEAD|PLUGG BASS|TRAP PLUCK|SUB BASS|SYN BRASS|G-FUNK LD|FAT LEAD|NOISE:NZ ARCADE|SAW BASS|SUPERSAW:SAW STAB|SUPERSAW:SAW STAB|SUPERSAW:SAW STAB|SUPERSAW:SAW STAB|SUPERSAW:WARM SAWS|HARD SYNC|SUPERSAW:DETUNE LD|REED:MASTER ACC|SUPERSAW:HYPER PAD|SYN BRASS|PWM LEAD|SUPERSAW:SAW STAB|ATMOS PAD|INIT");
export const NEAR_OPS4 = near("FM6", "ROUND BASS|ROUND BASS|FM SLAP|TINE EP|CRYSTAL EP|FM VIBES|BRASS SECT|GLASS BELL|GLASS BELL|WOOD BARS|TINE EP");
export const NEAR_WAVE = near("PHASE", "PHASE PAD|LA:DREAM BELL|RESO LEAD|LA:VOX PAD|RESO PAD|DIGI BASS|LA:GLASS KEYS|DCO:SLOW DAWN|ICE BELL|INIT");   // (LNP_NEAR_WAVE)
// a USER sound of an engine 2.7 retired stays in the unit as it is and plays as a plain sound, without its values (engines.c
// LNP_LIVE_P): {eng, name}; null: the unit plays it. Told by the unit's own list, not its version: 2.6 has CHIP and OPS4
const USER_NOW = { 3: { eng: "ANALOG", name: "INIT" }, 6: { eng: "ANALOG", name: "INIT" }, 19: { eng: "J-DX7", name: "TINE EP" }, 21: { eng: "J-CZ1", name: "INIT" } };
export const userNow = (info, e) => (info && isRetired(info, e) && isRetired(info, e === 6 ? 3 : e) && USER_NOW[e]) || null;
// of these USER records ([slot, record]), the ones the unit would play so and does not have already (mine: its records by slot)
const sameRec = (a, b) => !!a && !!b && a.engine === b.engine && a.p.length === b.p.length && a.p.every((v, i) => v === b.p[i]);
export const usersGone = (info, recs, mine = []) => recs.filter(([, r]) => r && !r.newer && userNow(info, r.engine) && !mine.some((m) => sameRec(m, r)))
  .map(([slot, r]) => ({ slot, name: r.name, engine: RETIRED[r.engine] }));
// the name to show and to write in a file: a "-" place by its old name
export const engineLabel = (info, i) => { const n = (info.engines || [])[i]; return n === "-" ? RETIRED[i] || "-" : n; };
// (2.6, Jim 2026-12-22) the engines the J Edition has take its names: a file or a table with the other name is the same place. WHEEL is
// two now: its 16 organs J-B3, its 8 combos (REG 16..23) J-FISA, in the same place on a unit of before
export const ALIAS = { LADDER: "J-MINI", POLYMOD: "J-PRO", DCO: "J-106", PHASE: "J-CZ1", BLADE: "J-C80", FM6: "J-DX7", WHEEL: "J-B3" };
const OLDN = { ...Object.fromEntries(Object.entries(ALIAS).map(([a, b]) => [b, a])), "J-FISA": "WHEEL" };
export const oldName = (n) => OLDN[n] || n;                        // (the name the editor's tables, pictures and helps go by)
export const engineAt = (info, n) => { const e = (info && info.engines) || [], i = e.indexOf(n); return i >= 0 || !ALIAS[n] ? i : e.indexOf(ALIAS[n]); };
// (UX, paginas-y-perillas-2.6 «Orden de motores») the order they are offered in on 2.6; before, the unit's numbers
const ORDER26 = ["J-MINI", "J-PRO", "J-OBX", "J-8", "J-106", "J-C80", "J-B3", "J-FISA", "J-DX7", "J-CZ1", "ANALOG", "SUPERSAW", "ACID", "STRINGS", "TINE", "CLAV", "REED",
  "OPS4", "WAVE", "LA", "CHIP", "PHYS", "VOICE", "SAMPLE", "SLICE", "NOISE"];
const ordOf = (n) => { const i = ORDER26.indexOf(n); return i < 0 ? 99 : i; };
// (2.6) sounds of 2.5 the unit keeps at their numbers, for the banks that have them, and does not list (ui.c BANK): by name, not to be offered
const UNLISTED = { "J-MINI": ["FAT BRASS", "BOUNCE BAS"], "J-106": ["WIDE STRNG", "CHORUS PAD", "HOUSE CHRD", "SQUARE BAS"], "J-C80": ["SYNC HORNS", "EPIC CHORD"] };
// a factory list as it is offered: [[its number, name]]: INIT last (2.6), J-B3 without the combos, which are J-FISA's, and the unlisted
// ones only when the sound is on it (keep)
export const presetChoices = (info, e, list, keep = -1) => {
  const l = list.map((n, i) => [i, n]);
  if (!is26u(info)) return l;
  const nm = info.engines[e], no = UNLISTED[nm] || [], on = l.filter(([i, n]) => i === keep || !((nm === "J-B3" && i >= 9 && i <= 15) || no.includes(String(n).trim()))), init = ([, n]) => /^\s*INIT\b/i.test(n || "");
  return [...on.filter((x) => !init(x)), ...on.filter(init)];
};
// the engines to offer: no retired place, except the one a sound is on (keep)
export const engineChoices = (info, keep = -1) => (info.engines || []).map((n, i) => [i, engineLabel(info, i)]).filter(([i]) => !isRetired(info, i) || i === keep)
  .sort((a, b) => (is26u(info) ? ordOf(a[1]) - ordOf(b[1]) || a[0] - b[0] : 0));
// an engine name from a file -> its index here (-1 when none): LOFI <-> CHIP at place 3; DIGITAL/TRIO/GRAIN on their old
// place when 1.1 shows it as "-" (the unit converts the sound when it loads it)
export function engineIndex(info, name) {
  const e = info.engines || [], n = String(name), i = e.indexOf(n);
  if (i >= 0 && n !== "-") return i;
  const j = e.indexOf(ALIAS[n] || OLDN[n]);
  if (j >= 0) return j;
  for (const [k, old] of Object.entries(RETIRED)) {
    const j = Number(k);
    if (old === (n === "LOFI" ? "CHIP" : n) && (e[j] === "-" || (j === 3 && (e[j] === "CHIP" || e[j] === "LOFI")))) return j;
  }
  return -1;
}

// a 2.6 sound's eight values said the way the engine had them before, where a number means another thing: the rest stays close (said)
const before26 = (name, e) => (name === "J-106" ? { 0: e[0] === 1 || e[0] === 2 ? Math.min(127, e[1] + 1) : 0, 1: e[0] === 0 || e[0] === 2 ? 127 : 0 }
  : name === "J-C80" ? { 1: [0, 127, 64, 0, 0, 127, 64][e[1]] || 0, 2: [0, 127, 64, 0, 0, 127, 64][e[2]] || 0, 3: Math.min(127, Math.max(0, Math.round(e[3] * 3.15))) }
  : name === "J-DX7" ? { 0: 0, 1: 0 }                              // (0: the voice's own algorithm and feedback)
  : name === "J-CZ1" ? { 5: e[5] > 1 ? 0 : e[5] } : {});

// a J-PRO sound as this unit can have it: of before 2.7, with 2.6's own values only
export const fit26 = (e, p, info) => { if (is27u(info) || !PK.E[e] || !hasOwn(p)) return p; const q = p.slice(); PK.E[e].forEach(([k, , , , def, y]) => { if (NEW27[e](k)) q[OWN.ID0 + k] = def; if (y !== undefined) q[OWN.ID0 + y] = 0; }); return q; };
// ---- the file
// sounds: [{name, kind, engine (index), np, p, pat?, seq?, needs?, credit?, license?}] (credit: who made it and where it
// comes from, as its license asks, e.g. "Matt Tytel - Helm factory preset 'X' - adapted"; license: an SPDX id, none = CC-BY-4.0); info: the unit's INFO (engine names)
export function soundFile(sounds, info) {
  const eng = (d) => (d.kind === 2 ? "DRUM" : engineLabel(info, d.engine) || "E" + d.engine);
  return { format: SOUND_FORMAT, version: SOUND_VERSION,
    from: { firmware: info.version || "", board: info.board || 0, pcount: info.pcount, pe0: info.pe0 },
    sounds: sounds.map((d) => ({ name: d.name || "", kind: d.kind, ...(USER_KINDS.includes(d.cat) ? { cat: d.cat } : {}), engine: eng(d), np: d.np, p: d.p.slice(0, d.np), ...(hasOwn(d.p) ? { x: fit26(d.kind === 1 ? d.engine : -1, d.p, info).slice(OWN.ID0, OWN.ID0 + OWN.N) } : {}), ...(d.kind === 1 && d.p[OWN.VINT] > 0 ? { vint: d.p[OWN.VINT] } : {}),
      ...(d.pat && d.pat.length ? { pat: d.pat.slice() } : {}), ...(d.seq ? { seq: d.seq } : {}),
      ...(d.needs && d.needs.length ? { needs: d.needs } : {}), ...(d.attach && d.attach.length ? { attach: d.attach } : {}),
      ...(d.credit ? { credit: String(d.credit).slice(0, 200) } : {}), ...(d.license ? { license: String(d.license).slice(0, 32) } : {}) })) };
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
    let engine = kind === 2 ? info.nengines : engineIndex(info, x.engine);
    const own = kind === 1 && np === OWN.ID0 && np2 === OWN.ID0 && Array.isArray(x.x) && x.x.length === OWN.N && x.x.every(Number.isInteger);
    if (engine < 0) { warnings.push(["soundNoEngine", { name: x.name || "?", engine: x.engine }]); continue; }
    if (own && !is26u(info)) warnings.push(["soundNewerEngine", { name: x.name || "?", engine: engineLabel(info, engine) }]);
    const p1 = mapByCount(x.p, np, np2), oe = String(x.engine);
    if (oe === "J-FISA" && info.engines[engine] === "WHEEL") p1[np2 - 8] += 16;           // (as 2.5 has them)
    if (info.engines[engine] === "J-B3" && p1[np2 - 8] >= 16) { engine = info.engines.indexOf("J-FISA"); p1[np2 - 8] -= 16; }
    if (own && is26u(info)) {
      p1.push(...x.x);
      if (!is27u(info) && needs27(engine, p1)) { p1.splice(0, p1.length, ...fit26(engine, p1, info)); warnings.push(["soundNewerParams", { name: x.name || "?" }]); }
    }
    if (own && !is26u(info)) Object.entries(before26(oe, p1.slice(np2 - 8))).forEach(([k, v]) => { p1[np2 - 8 + +k] = v; });
    if (np > np2) warnings.push(["soundNewerParams", { name: x.name || "?" }]);
    const byte = kind === 1 && p1[PRIO] < 0 ? vintOf(p1[PRIO]) : 0; if (byte) p1[PRIO] += 4 * byte;   // (a file by an editor of before 0.43: the record's byte as it was, PRIO and VINTAGE in one)
    const vint = kind === 1 ? Math.max(0, Math.min(10, Number.isInteger(x.vint) ? x.vint : byte)) : 0;
    if (vint && !info.vint) warnings.push(["soundNoVint", { name: x.name || "?", v: vint }]);
    else if (info.vint && hasOwn(p1)) p1[OWN.VINT] = vint;
    const pat = Array.isArray(x.pat) ? x.pat.filter((b) => Number.isInteger(b) && b >= 0 && b < 256 && (b < 128 || b & 63)).slice(0, LNP.ARP_PATN) : [];
    const seq = x.seq && Array.isArray(x.seq.note) && Array.isArray(x.seq.flags) ? { note: x.seq.note.slice(0, 16).map((b) => b & 127), flags: x.seq.flags.slice(0, 16).map((b) => b & 255) } : null;
    const needs = Array.isArray(x.needs) ? x.needs.map(String).slice(0, 8) : [];
    const attach = Array.isArray(x.attach) ? x.attach.filter((a) => a && (a.type === "sample" ? /^USR\d$/.test(a.from) : a.type === "fm6" && /^B\d+$/.test(a.from))
      && Number.isInteger(a.id) && a.id >= np - 8 && a.id < np && Number.isInteger(a.value) && typeof a.data === "string").map((a) => ({ ...a, id: a.id - np + np2 })) : [];
    sounds.push({ name: String(x.name || "").slice(0, 12), kind, cat: USER_KINDS.includes(x.cat) ? x.cat : "", engine, np: np2, p: p1, pat, seq, needs, attach,
      engineName: kind === 2 ? "DRUM" : engineLabel(info, engine), ...(kind === 1 && x.ye && typeof x.ye === "object" ? { ye: x.ye } : {}), ...(kind === 1 && Array.isArray(x.p28) ? { p28: x.p28 } : {}),   // (what it is on the Yei Edition; after 2.7, J-PRO's with the original's laws: js/ye.js)
      ...(typeof x.credit === "string" && x.credit ? { credit: x.credit.slice(0, 200) } : {}), ...(typeof x.license === "string" && x.license ? { license: x.license.slice(0, 32) } : {}),
      ...(kind === 1 && typeof x.cze === "string" && x.cze.length <= 124 ? { cze: x.cze } : {}) });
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
    if (q && !n && q.label === "PTCH" && q.max >= 27) { n = v < 8 ? "F" + (v + 1) : v < 35 ? "B" + (v - 7) : "F" + (v - 26); }   // (FM6: F1..F8, the bank's 27, then (2.6) F9..; DESC sends no names for a number)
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
