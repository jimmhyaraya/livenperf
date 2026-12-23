// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor, 2.5: the user drum kits K1..K16 (object 100) and the banks' drum tunings (object 99), and how a bank's drums
// go from one unit (or file) to another. (Product Owner's spec of 2026-12-21, points 1, 2, 7 and 8)
//   100: "UKT1", 16, 60, 0, 0, then 16 kits of 60 B; 0 B while there is none
//        a kit: 0xA5, its origin 0..31 (kit number 5..36), 1, 0, name[8], 16 drums x (FROM, TUNE | DECAY << 4, LEVEL)
//   99:  "DTW2", 32 x (kit + 1, 0 free), 32 rows x 14 B (16 drums, 7 bits each)
// A v5 song record names its row at byte 199 (row + 1, 0 none) and keeps the row's signature at 200
export const KITS = { OBJ: 100, N: 16, REC: 60, HEAD: 8, SIZE: 968, K0: 46, USED: 0xA5, FAC0: 5, NFAC: 32, USR: 37, SYN: 42 };
export const TUNES = { OBJ: 99, N: 32, REC: 14, SIZE: 484, ROW: 199, SIG: 200 };
const tag = (d, s) => d && d.length > 3 && [0, 1, 2, 3].every((i) => d[i] === s.charCodeAt(i));
const put = (d, s) => { for (let i = 0; i < s.length; i++) d[i] = s.charCodeAt(i); };
const eq = (a, b) => a.length === b.length && a.every((x, i) => x === b[i]);
export const isUserKit = (k) => k >= KITS.K0 && k < KITS.K0 + KITS.N;

// object 100 -> its 16 places (60 B, null: free)
export function kitSlots(d) {
  const ok = d && d.length === KITS.SIZE && tag(d, "UKT1") && d[4] === KITS.N && d[5] === KITS.REC;
  return Array.from({ length: KITS.N }, (_, i) => {
    if (!ok) return null;
    const r = d.slice(KITS.HEAD + i * KITS.REC, KITS.HEAD + (i + 1) * KITS.REC);
    return r[0] === KITS.USED && r[1] < KITS.NFAC ? r : null;
  });
}
export function kitBytes(slots) {
  if (!slots.some(Boolean)) return new Uint8Array(0);
  const d = new Uint8Array(KITS.SIZE);
  put(d, "UKT1"); d[4] = KITS.N; d[5] = KITS.REC;
  slots.forEach((r, i) => { if (r) d.set(r, KITS.HEAD + i * KITS.REC); });
  return d;
}
export const kitName = (r) => String.fromCharCode(...r.subarray(4, 12)).replace(/\0.*$/s, "").trim();
// the 32 factory kits a drum can come from (kit numbers 5..36, DS_KITS' order) and the ones the unit lists (its LNP_KIT_SHOWN: 18, chosen
// 2026-12-22; a hidden one that is in use is shown apart, never lost)
export const KIT_NAMES = ["808", "909", "606", "80S", "VINTAGE", "TRAP", "DRILL", "BOOMBAP", "LO-FI", "PHONK", "HOUSE", "D.HOUSE", "TECHNO", "MINIMAL", "ELECTRO", "DISCO", "GARAGE", "JUNGLE", "DUBSTEP", "DEMBOW", "AMAPIANO", "AFRO", "LATIN", "TRIBAL", "SYNTHWV", "CHIP", "ARCADE", "GLITCH", "INDUSTR", "HYPER", "AMBIENT", "JAZZ"];
const SHOWN = 0x9E4295BF;
export const kitShown = (f) => !!((SHOWN >>> f) & 1);
// every kit's name by its number (drums.c DRUM_KIT_NAMES, the same since 2.0). 0..4 were sampled kits: the unit plays a synthesised one (LNP_GM_DS)
export const GM_AS = [31, 7, 4, 3, 8];
export function kitNm(k) {
  if (k < KITS.FAC0) return KIT_NAMES[GM_AS[k]];
  if (k < KITS.USR) return KIT_NAMES[k - KITS.FAC0];
  return ["USR1", "USR2", "USR3", "USR4", "USR3+4", "SYN1", "SYN2", "SYN3", "SYN4"][k - KITS.USR] || (k < KITS.K0 + KITS.N ? `K${k - KITS.K0 + 1}` : null);
}
// the numbers a unit offers (lnp_kit_step): 2.5 the factory ones shown and USR1..USR3 (K1..K16 apart, a SYN only once edited); before, all but USR4 and USR3+4
export const kitList = (v25) => Array.from({ length: KITS.K0 - KITS.FAC0 }, (_, i) => KITS.FAC0 + i)
  .filter((k) => (k < KITS.USR ? !v25 || kitShown(k - KITS.FAC0) : k < KITS.USR + 3 || (!v25 && k >= KITS.SYN)));
// a drum's four values and their limits; a value out of range reads as the unit reads it
export const DRUM_LIM = { tune: [-8, 7], decay: [-4, 3], level: [-12, 6] };
export function kitDrum(r, d) {
  const o = 12 + d * 3, sg = (v, n) => (v >> (n - 1) ? v - (1 << n) : v), level = sg(r[o + 2], 8);
  return { from: r[o] < KITS.NFAC ? r[o] : r[1], tune: sg(r[o + 1] & 15, 4), decay: sg((r[o + 1] >> 4) & 7, 3), level: level < -12 || level > 6 ? 0 : level };
}
export function kitWithDrum(r, d, x) {
  const v = { ...kitDrum(r, d), ...x }, o = 12 + d * 3, out = Uint8Array.from(r);
  for (const k of Object.keys(DRUM_LIM)) v[k] = Math.max(DRUM_LIM[k][0], Math.min(DRUM_LIM[k][1], v[k]));
  out[o] = v.from; out[o + 1] = (v.tune & 15) | ((v.decay & 7) << 4); out[o + 2] = v.level & 255;
  return out;
}
export function kitWithName(r, name) { const out = Uint8Array.from(r); out.fill(0, 4, 12); for (let i = 0; i < Math.min(8, name.length); i++) out[4 + i] = name.charCodeAt(i); return out; }
export function newKit(origin) {
  const r = new Uint8Array(KITS.REC); r[0] = KITS.USED; r[1] = origin; r[2] = 1;
  for (let d = 0; d < 16; d++) r[12 + d * 3] = origin;
  return kitWithName(r, KIT_NAMES[origin]);
}
// kit k (46..61) is emptied: the banks on it (refs, changed in place) go back to the factory kit it was copied from, and so do its
// tunings (rows, changed in place), those at rest too: rows and signatures of the factory kit
export function kitBack(refs, rows, k, origin) {
  const to = KITS.FAC0 + origin, at = refs.map((f) => tuningAt(f, rows)), was = rows.slice();
  refs.forEach((f, q) => {
    const x = at[q];
    if (x && x.kit === k) { f.sig = tuneSig(to, x.v); if (was[f.row - 1].kit === k || !rows[f.row - 1]) rows[f.row - 1] = { kit: to, v: x.v }; }
    if (f.kit === k) f.kit = to;
  });
  rows.forEach((x, r) => { if (x && x.kit === k) rows[r] = { kit: to, v: x.v }; });
}
export const kitLabel = (i, r) => `K${i + 1} ${r ? kitName(r) : "EMPTY"}`;

// object 99 -> its 32 rows ({kit, v: 16 values TUNE | DECAY << 4}, null: free)
export function tuneRows(d) {
  const ok = d && d.length === TUNES.SIZE && tag(d, "DTW2");
  return Array.from({ length: TUNES.N }, (_, r) => {
    if (!ok || !d[4 + r]) return null;
    const o = 4 + TUNES.N + r * TUNES.REC, v = new Array(16).fill(0);
    for (let at = 0; at < 112; at++) if ((d[o + (at >> 3)] >> (at & 7)) & 1) v[Math.floor(at / 7)] |= 1 << (at % 7);
    return { kit: d[4 + r] - 1, v };
  });
}
export function tuneBytes(rows) {
  const d = new Uint8Array(TUNES.SIZE);
  put(d, "DTW2");
  rows.forEach((x, r) => {
    if (!x) return;
    const o = 4 + TUNES.N + r * TUNES.REC;
    d[4 + r] = x.kit + 1;
    for (let at = 0; at < 112; at++) if ((x.v[Math.floor(at / 7)] >> (at % 7)) & 1) d[o + (at >> 3)] |= 1 << (at & 7);
  });
  return d;
}
// a row's signature, 1..255 (project.c lnp_dtw_sig)
export function tuneSig(kit, v) {
  let h = 0x5A + (kit + 1) * 31;
  for (const x of v) h = (Math.imul(h, 33) + x) >>> 0;
  h = (h ^ (h >>> 16)) >>> 0; h = (h ^ (h >>> 8)) >>> 0;
  return h & 255 || 1;
}
// the tuning a song names ({kit, row, sig}), {kit: the row's, v, rest}, null: none. The signature is taken with the row's kit first,
// then with the bank's (a kit deleted there and the power cut before its rows followed). rest: the row is of another kit than the
// bank's (tuned on the 808, stored later on the 909): it does not sound, and is back once the bank is on that kit again
export function tuningAt(ref, rows) {
  const x = ref.row >= 1 && ref.row <= TUNES.N ? rows[ref.row - 1] : null;
  if (!x) return null;
  if (tuneSig(x.kit, x.v) === ref.sig) return { kit: x.kit, v: x.v, rest: x.kit !== ref.kit };
  return tuneSig(ref.kit, x.v) === ref.sig ? { kit: ref.kit, v: x.v, rest: false } : null;
}
// the one its drums play, null: none
export function tuningOf(ref, rows) { const x = tuningAt(ref, rows); return x && !x.rest ? x.v : null; }

// The drums of a whole set (refs: {name, kit, row, sig}, changed in place) from one unit's kits and tunings to another's.
// from / to: {kits: 16 places | null, rows: 32 | null}; null = that side has no such object. A user kit goes to the same place when it
// is free or holds the same kit, else to one that does, else to a free one. A tuning at rest goes with its own kit, and is dropped
// unsaid when that is a user kit that does not come or finds no place (the banks' own kits are placed first).
// -> {kits, rows (what the unit must have; rows only the set's own), down, empty, untuned: the songs' names, resting: the
// "row.signature" of those at rest that keep their reference on a unit without a table}. No free place for a bank's kit: error
// "kitsFull", nothing changed.
export function carryDrums(refs, from, to) {
  const out = { kits: to.kits && to.kits.slice(), rows: to.rows && new Array(TUNES.N).fill(null), down: [], empty: [], untuned: [], resting: [] };
  const srcK = from.kits || to.kits, srcR = from.rows || to.rows, next = refs.map((f) => ({ kit: f.kit, row: f.row, sig: f.sig }));
  const same = (a, b) => a && b && eq(a, b);
  const place = (i, k) => {                                        // (the place of kit k, of place i where it comes from; -1: none free)
    let j = same(out.kits[i], k) ? i : out.kits.findIndex((x) => same(x, k));
    if (j < 0) j = !out.kits[i] ? i : out.kits.findIndex((x) => !x);
    if (j >= 0) out.kits[j] = k;
    return j;
  };
  refs.forEach((f, q) => {
    if (!isUserKit(f.kit)) return;
    const n = next[q], i = f.kit - KITS.K0, k = srcK && srcK[i];
    if (!out.kits) { n.kit = KITS.FAC0 + (k ? k[1] : 0); n.row = n.sig = 0; out.down.push(f.name); return; }
    if (!k) { if (!out.kits[i]) out.empty.push(f.name); return; }
    const j = place(i, k);
    if (j < 0) throw Object.assign(new Error("kitsFull"), { key: "kitsFull", name: kitName(k) });
    n.kit = KITS.K0 + j;
  });
  refs.forEach((f, q) => {
    const n = next[q], x = srcR && n.row ? tuningAt(f, srcR) : null;
    if (!n.row) return;
    if (!out.rows) { if (x && x.rest) out.resting.push(f.row + "." + f.sig); return; }   // (before 2.5 the unit looks for the row itself: the reference stays; store.js send says it)
    if (!x) { n.row = n.sig = 0; out.untuned.push(f.name); return; }
    let kit = x.rest ? x.kit : n.kit;
    if (x.rest && isUserKit(kit)) {
      const i = kit - KITS.K0, k = srcK && srcK[i], j = k && out.kits ? place(i, k) : -1;
      if (j < 0) { n.row = n.sig = 0; return; }
      kit = KITS.K0 + j;
    }
    const is = (y) => y && y.kit === kit && eq(y.v, x.v);
    let r = f.row - 1;
    if (!is(out.rows[r])) { const at = out.rows.findIndex(is); r = at >= 0 ? at : !out.rows[r] ? r : out.rows.findIndex((y) => !y); }
    out.rows[r] = { kit, v: x.v.slice() }; n.row = r + 1; n.sig = tuneSig(kit, x.v);
  });
  refs.forEach((f, i) => Object.assign(f, next[i]));
  return out;
}
