// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor: the setlist and song formats, byte for byte as firmware/src/lnp_song.c stores them
// (little-endian, the structs' own layout; test/layout.mjs checks every offset against the C source with gcc).
// The firmware is the single source of truth: change lnp_song.c first, then this table.

export const LNP = {
  SND: 7, PER_BANK: 3, BANKS: 9, SONGS: 27, SETMAX: 32, SCN: 8, UGR: 8, UGRL: 6, PA0: 11, PA: 15,
  USED: 0xA6, VER: 2, SET_MAGIC: 0x3154534C, NONE: 0xFF, SCN_USED: 0x5C, PED_OK: 0xA5, EXT_OK: 0x5E, PED_OFF: 0x80,
  UP_PMAX: 72, ARP_PATN: 16,
  NREF: 9, SNDS: 16, REF_NONE: 0, REF_FAC: 1, REF_USR: 2,   // (0.7) sounds 8..16 of a song, by reference (lnp_ref_t)
  SONG_SIZE: 1280, SND_SIZE: 156, SCN_SIZE: 16, UGR_SIZE: 32, BANK_SIZE: 3840,
  // lnp_setobj_t: set, scn, ugr (7.2), ped (8), ext (v0.3)
  SETOBJ: { set: 0, scn: 40, ugr: 3496, ped: 3752, ext: 3764, size: 3772, rmt: 3772, sizeRmt: 3828, fad: 3828, sizeFad: 3840 },
  // (the MIDI remote's map, rmt[56] after ext: kept byte for byte, the editor does not edit it yet)
  // (V5: the SMK-37's faders, fad[12] after rmt, packed: 3,840 B is the storage's payload; the same object on the FM-1, unused)
  // backup object ids (contract v1 as agreed with the firmware, 2026-12-05: 40 the setlist, 41 + b song bank b)
  OBJ_SETLIST: 40, OBJ_SONG0: 41,
};
// offsets inside the structs (checked by test/layout.mjs)
export const OFF = {
  snd: { kind: 0, engine: 1, preset: 2, user: 3, name: 4, p: 12 },
  song: { used: 0, ver: 1, np: 2, root: 3, scale: 4, sig: 5, bpm: 8, swing: 10, name: 12, pref: 24, snd: 32, pat: 1124, plen: 1236, ref: 1243 },   // (pref: 0.9, each sound's bank pattern, 1 + slot; kept as is)
  set: { magic: 0, n: 4, rsv: 5, slot: 8 },
  scn: { used: 0, snd: 1, drum: 4, arp: 5, dry: 8, name: 9, col: 15 },
  ugr: { len: 0, div: 1, lane: 2, row: 8 },
};

export const SND_KIND = ["EMPTY", "PART", "DRUM"];
// the SMK-37's faders (lnp_setobj_t fad[12], V5, lnp_song.c LNP_FD_CODE / LNP_FD_ARG): position i = A1..A4, B1..B4.
//   fad[i] bits 0-4 its code (0: the factory's), bits 5-7 its number's bits 0-2; fad[8 + i/2] its bits 3-6 (low
//   nibble for an even i). Codes: 1 OFF, 2 FILTER, 3 SPACE, 4 DUST, 5 PUNCH DEPTH, 6 MASTER, 7-10 KNOB 1-4, 11 MIDI CC
//   (the CC), and per track t (0 SEL, 1-3 T1-T3, 4 DR): 12+t LEVEL, 17+t REVERB SEND, 22+t DELAY SEND, 27+t SOUND PARAM
//   (a P_* id). 2.0: there is no T1-T3 for the user: track 0 = the chosen sound, 1-3 are read as the same (kept as stored
//   until the row is edited, then written as 0), 4 = the drums. The editor's model: {on, dest, track, arg}, dest an index of FAD_DEST
export const FAD_DEST = ["OFF", "LEVEL", "FILTER", "SPACE", "DUST", "PUNCH DEPTH", "MASTER", "REVERB SEND", "DELAY SEND",
  "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4", "SOUND PARAM", "MIDI CC"];
export const FAD_TRACK = ["SOUND", "SOUND", "SOUND", "SOUND", "DRUMS"];   // (labels: 0-3 the chosen sound, 4 the drums)
export const FAD_GLOBAL = new Set([0, 2, 3, 4, 5, 6, 9, 10, 11, 12, 14]);   // (no track: KNOB acts on the selected one, CC goes out on CONTROL)
export const FAD_SOUND = 13, FAD_CC = 14, FADERS = 8;
const FAD_PER_TRACK = { 1: 12, 7: 17, 8: 22, 13: 27 };            // dest -> its first code (track 0)
export function fadCode(f) {
  if (!f.on) return 0;
  if (f.dest === 0) return 1;
  if (f.dest >= 2 && f.dest <= 6) return f.dest;
  if (f.dest >= 9 && f.dest <= 12) return f.dest - 2;
  if (f.dest === FAD_CC) return 11;
  return FAD_PER_TRACK[f.dest] + clamp(f.track, 0, 4);
}
export function fadOfCode(c, arg) {
  if (c === 1) return { on: 1, dest: 0, track: 0, arg: 0 };
  if (c >= 2 && c <= 6) return { on: 1, dest: c, track: 0, arg: 0 };
  if (c >= 7 && c <= 10) return { on: 1, dest: c + 2, track: 0, arg: 0 };
  if (c === 11) return { on: 1, dest: FAD_CC, track: 0, arg };
  for (const [d, c0] of Object.entries(FAD_PER_TRACK)) if (c >= c0 && c < c0 + 5) return { on: 1, dest: +d, track: c - c0, arg: +d === FAD_SOUND ? arg : 0 };
  return null;
}
export const fadFactory = (i) => (i < 4 ? { on: 0, dest: 1, track: i + 1, arg: 0 } : { on: 0, dest: [2, 3, 4, 5][i - 4], track: 0, arg: 0 });
export const NOTE = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
export const SCALE = ["CHR", "MAJ", "MIN", "DOR", "MIX", "PEN", "MPEN", "HARM", "PHRY", "LYD", "LOC", "MEL", "BLUES", "WHOLE", "DIMHW", "DIMWH"];
export const SIG = ["4/4", "3/4", "2/4", "5/4", "6/8", "7/8", "12/8", "8/4", "5/8"];   // (1.0.1: 8/4, 5/8; lnp_song.c LNP_SIG)
export const AMODE = ["OFF", "UP", "DN", "UPDN", "RND", "ORD", "REPEAT", "DNUP", "UP+8", "CONV", "DIVG", "PINKY", "THUMB", "WALK", "CHORD", "PAT"];
export const SDIV = ["1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1BAR", "2BAR"];
export const SCOL = ["#6E9BE0", "#6CBE8C", "#E3CF5C", "#E0664A", "#D05470", "#B77FC4", "#6FC2C9", "#D8D0C4"];
export const SCOLN = ["BLUE", "GREEN", "YELLW", "ORANG", "RED", "PINK", "CYAN", "WHITE"];
export const DRUM_LANE = ["KICK", "KICK 2", "SNARE", "CLAP", "HAT", "OPEN HAT", "PEDAL", "RIM",
  "SNARE 2", "LOW TOM", "HI TOM", "CRASH", "RIDE", "SHAKER", "CONGA", "COWBELL"];
export const PED_ACTION = ["SONG-", "SONG+", "PART-", "PART+", "TAP", "PART#", "SND-", "SND+", "LATCH", "DR MUTE", "PUNCH", "END", "DROP", "STOP", "ALL MUTE"];   // (2.0: SND-/SND+ step the sound, MUTE mutes the drums, STOP lets the ringing sounds go; STOP is kept in ext[5])
export const PED_STOP_DEFAULT = 80;   // (2.0: STOP's CC lives in ext[7]: < 0x80 the CC, else (1.x's VEL mark) the default)
export const QUANT = ["NOW", "1 BAR", "2 BARS", "4 BARS"];

const rdStr = (b, o, n) => { let s = ""; for (let i = 0; i < n && b[o + i] >= 32 && b[o + i] < 127; i++) s += String.fromCharCode(b[o + i]); return s; };
const wrStr = (b, o, n, s) => { b.fill(0, o, o + n); const t = cleanName(s, n); for (let i = 0; i < t.length; i++) b[o + i] = t.charCodeAt(i); };
// accents and Ñ become their plain letter (QUÉDATE -> QUEDATE, Ñ -> N), anything else not ASCII goes (the device's font)
export const cleanName = (s, n) => String(s ?? "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toUpperCase().replace(/[^\x20-\x7E]/g, "").slice(0, n);

// ---------------------------------------------------------------- songs ---
// A song keeps its raw bytes (`raw`), so every field the editor does not know survives a round trip.
export function decodeSong(b, slot, any = false) {   // (any: a 1.4.1 record: its USER slots are kept up to UP_SLOTS_ANY, whatever this unit has)
  const v = new DataView(b.buffer, b.byteOffset, b.byteLength), O = OFF.song;
  const used = b[O.used] === LNP.USED && (b[O.ver] === 1 || b[O.ver] === LNP.VER) && b[O.np] >= 8 && b[O.np] <= LNP.UP_PMAX && b[O.name] >= 32 && b[O.name] < 127;
  const s = { slot, used, raw: Uint8Array.from(b), ver: b[O.ver], np: b[O.np], root: b[O.root] % 12, scale: b[O.scale], sig: b[O.sig],
    bpm: v.getInt16(O.bpm, true), swing: v.getInt16(O.swing, true), name: rdStr(b, O.name, 12).replace(/ +$/, ""), snd: [], pat: [] };
  for (let k = 0; k < LNP.SND; k++) {
    const o = O.snd + k * LNP.SND_SIZE, p = [];
    for (let i = 0; i < LNP.UP_PMAX; i++) p.push(v.getInt16(o + OFF.snd.p + 2 * i, true));
    s.snd.push({ kind: b[o], engine: b[o + 1], preset: b[o + 3] ? 0 : b[o + 2], user: userRef(b[o + 3], b[o + 2], any), name: rdStr(b, o + OFF.snd.name, 8), p });
    const plen = Math.min(b[O.plen + k], LNP.ARP_PATN);
    s.pat.push(Array.from(b.subarray(O.pat + k * LNP.ARP_PATN, O.pat + k * LNP.ARP_PATN + plen)));
  }
  // (0.7) sounds 8..16: {kind 0 none / 1 factory (a engine, b preset) / 2 user (a slot)}; read only in a v2 song (lnp_snd_kind)
  s.ref = Array.from({ length: LNP.NREF }, (_, i) => {
    const o = O.ref + 4 * i;
    if (s.ver !== LNP.VER || b[o] > LNP.REF_USR) return { kind: 0, a: 0, b: 0 };
    return b[o] === LNP.REF_USR ? { kind: b[o], a: (b[o + 1] | (b[o + 2] << 8)) < (any ? USER_SLOTS.any : USER_SLOTS.max) ? b[o + 1] | (b[o + 2] << 8) : b[o + 1], b: 0 } : { kind: b[o], a: b[o + 1], b: b[o + 2] };   // (1.4: a USER slot is a | b << 8)
  });
  return s;
}
// a song stored with fewer parameters (np 71, before 0.6's P_AT) -> np (lnp_parts.c, by count as user presets): the first
// np0 - 8 stay, the engine's 8 move to the end, the ones between take their default (P_AT 2085; 4133 before 1.0). The unit does the same
// when it writes a sound into the song; the editor does it before it puts a song's sound on the unit
export const P_AT = 63, P_AT_DEF = 2085, P_E0 = 64;
export function songToNp(s, np) {
  const np0 = s.np;
  if (!s.used || !(np0 < np)) return false;
  for (const d of s.snd) {
    const old = d.p.slice(), p = new Array(LNP.UP_PMAX).fill(0);
    for (let i = 0; i < np0 - 8; i++) p[i] = old[i];
    for (let i = np0 - 8; i < np - 8; i++) p[i] = i === P_AT ? P_AT_DEF : 0;
    for (let k = 0; k < 8; k++) p[np - 8 + k] = old[np0 - 8 + k];
    d.p = p;
  }
  s.np = np;
  return true;
}
// P_AT packed (lnp_core.h LNP_AT_*): SENS 0..10 (bits 0-3, 0 OFF) | DEST << 4 (0 OFF, 1 PITCH, 2 FILTER, 3 SHAPE, 4 VIBRATO) |
// AMOUNT << 7, AMOUNT -64..63 in two's complement: -8192..8191, as v14 carries it (default 2085: SENS 5, FILTER, +16; 4133, +32, before 1.0)
export const AT_DEST = ["OFF", "PITCH", "FILTER", "SHAPE", "VIBRATO"];
export const atUnpack = (v) => ({ sens: Math.min(v & 15, 10), dest: Math.min((v >> 4) & 7, 4), amt: v >> 7 });
export const atPack = (a) => clamp(a.sens, 0, 10) | (clamp(a.dest, 0, 4) << 4) | (clamp(a.amt, -64, 63) * 128);
export function encodeSong(s) {
  if (!s.used) return new Uint8Array(LNP.SONG_SIZE);            // an empty song: zeros (lnp_put erase)
  const b = Uint8Array.from(s.raw ?? new Uint8Array(LNP.SONG_SIZE)), v = new DataView(b.buffer), O = OFF.song;
  b[O.used] = LNP.USED; b[O.ver] = s.ver || LNP.VER; b[O.np] = s.np;
  b[O.root] = s.root % 12; b[O.scale] = s.scale; b[O.sig] = s.sig;
  v.setInt16(O.bpm, clamp(s.bpm, 40, 240), true); v.setInt16(O.swing, clamp(s.swing, 0, 100), true);
  wrStr(b, O.name, 12, s.name || " ");              // (no name: a space, the device shows the slot, S07)
  s.snd.forEach((d, k) => {
    const o = O.snd + k * LNP.SND_SIZE;
    b[o] = d.kind; b[o + 1] = d.engine;
    if (d.user) { b[o + 2] = Math.floor((d.user - 1) / 255); b[o + 3] = ((d.user - 1) % 255) + 1; }   // (1.4: slot + 1 = user + 255 * preset)
    else { b[o + 2] = d.preset; b[o + 3] = 0; }
    wrStr(b, o + OFF.snd.name, 8, d.name);
    d.p.forEach((x, i) => v.setInt16(o + OFF.snd.p + 2 * i, x, true));
    const pat = (s.pat[k] || []).slice(0, LNP.ARP_PATN);
    b.fill(0, O.pat + k * LNP.ARP_PATN, O.pat + (k + 1) * LNP.ARP_PATN);
    pat.forEach((n, i) => { b[O.pat + k * LNP.ARP_PATN + i] = n & 255; });   // (a note 0..127; 0x80 | n a tie, 0xC0 | n a rest of n steps)
    b[O.plen + k] = pat.length;
  });
  if (s.ref && b[O.ver] === LNP.VER) s.ref.forEach((r, i) => { const o = O.ref + 4 * i; b[o] = r.kind; b[o + 1] = r.kind ? r.a & 255 : 0; b[o + 2] = r.kind === LNP.REF_FAC ? r.b : r.kind === LNP.REF_USR ? r.a >> 8 : 0; });
  return b;
}
// (1.4, Core 015ca3f) a song's own sound on USER slot s: user = s % 255 + 1, preset = s / 255 (slot + 1 = user + 255 *
// preset). Before 1.4 preset was meant to be 0, but older editors left the factory preset there: a slot past what the unit
// has (USER_SLOTS.max, set from its BK_LIST) reads as user alone
// (Auditor 3 B2) 1.4.1 and later keep a song's slot as it is up to UP_SLOTS_ANY (714, lnp_bk.c): a song brought from an
// SMK-37 to an FM-1 (546) keeps U601, and editing another song of its bank must not turn it into another sound
export const USER_SLOTS = { max: 420, any: 714 };
export function userRef(u, pr, any = false) { if (!u) return 0; const s = u + 255 * pr; return s - 1 < (any ? USER_SLOTS.any : USER_SLOTS.max) ? s : u; }
export const clamp = (x, lo, hi) => Math.max(lo, Math.min(hi, Math.round(Number(x) || 0)));

// The unit's song banks (1.4, Core c3885cc, Jim 2026-12-13): v2 = 1.0..1.3's 9 banks of 3 songs of 1,280 B (41..49);
// v3 = 1.4's 7 banks of 4 songs of 784 B (41..47; the 28th place always empty). The editor's songs are v2 records in
// memory (raw); a v3 unit's are unpacked on reading and packed on writing (songUnpack / songPack, as lnp_song.c)
export const SONG_LAY = {
  2: { v: 2, perBank: 3, banks: 9, size: 1280, bank: 3840 },
  3: { v: 3, perBank: 4, banks: 7, size: 784, bank: 3136 },
  4: { v: 4, perBank: 14, banks: 2, size: 274, bank: 3836 },     // (1.4.1: songs as references, 41..42; the 28th place ignored)
  5: { v: 5, perBank: 14, banks: 2, size: 274, bank: 3836 },     // (2.0: 16 equal sound places and the song's own drums; the same banks and size as v4)
};
export const songIds = (L) => Array.from({ length: L.banks }, (_, b) => LNP.OBJ_SONG0 + b);
export const isSongId = (id) => id >= LNP.OBJ_SONG0 && id < LNP.OBJ_SONG0 + LNP.BANKS;   // (either layout's)
// a song bank of a length no layout has (a damaged or foreign file) is refused, never read as the oldest layout
export function checkSongLens(objs) {
  const ok = new Set([SONG_LAY[2].bank, SONG_LAY[3].bank, SONG_LAY[4].bank]);
  for (const [id, d] of objs) if (isSongId(id) && d && d.length && !ok.has(d.length)) throw Object.assign(new Error("songBank"), { key: "badFile" });
}
// the layout of a Map id -> bytes (a file, a unit's objects): a bank of 3,136 B, or no bank 48 / 49 among 41..47 -> v3
export function songLayOf(objs, hint = null) {
  // (2.0) a 3,836 B bank is v4 or v5: the version byte of its first song says which (an all-empty bank: the hint)
  const v5 = (d) => { if (!d.subarray) return null; let any = null; for (let i = 0; i < SONG_LAY[5].perBank; i++) { const r = d.subarray(i * SONG_LAY[5].size, (i + 1) * SONG_LAY[5].size); if (r[0] === LNP.USED) { if (r[1] === 5) return true; any = false; } } return any; };   // (a bank may mix v4 and v5 records: one v5 makes it v5)
  for (const [id, d] of objs) if (isSongId(id) && d && d.length) {
    if (d.length === SONG_LAY[4].bank) { const is5 = v5(d); return is5 || (hint && hint.v === 5) ? SONG_LAY[5] : SONG_LAY[4]; }   // (a 2.0 unit: v5 whatever its first songs are)
    return d.length === SONG_LAY[3].bank ? SONG_LAY[3] : SONG_LAY[2];
  }
  const ids = [...objs.keys()].filter(isSongId);
  if (ids.length && hint && hint.v >= 4 && ids.every((id) => id < LNP.OBJ_SONG0 + 2)) return hint;
  if (ids.length) return ids.some((id) => id >= LNP.OBJ_SONG0 + 7) ? SONG_LAY[2] : SONG_LAY[3];
  return hint || SONG_LAY[2];
}
// the v3 record (lnp_song_t, 784 B): the header as v2's (0..31), 7 sounds of 85 B (kind, engine, preset, user, name[8],
// int8 p[72] (p[63] P_AT's low byte), athi), pat[7][16], plen[7], ref[9], rsv2[2]
export const SONG3 = { SND: 85, p: 12, athi: 84, pat: 627, plen: 739, ref: 746, rsv2: 782 };
const s8 = (x) => (x << 24) >> 24;
// v2 record -> v3 (lnp_song_pack: values by count to 72, P_AT its default when the song has none; v1: no pat/ref)
export function songPack(s) {
  const d = new Uint8Array(SONG_LAY[3].size), v = new DataView(s.buffer, s.byteOffset, s.byteLength), O = OFF.song, C = SONG3;
  if (s[O.used] !== LNP.USED || (s[O.ver] !== 1 && s[O.ver] !== 2) || s[O.np] < 8 || s[O.np] > LNP.UP_PMAX || !s[O.name]) return d;
  d.set(s.subarray(0, O.snd));
  d[O.ver] = 3; d[O.np] = LNP.UP_PMAX;
  const nc = s[O.np] - 8;
  for (let n = 0; n < LNP.SND; n++) {
    const o = O.snd + n * LNP.SND_SIZE, w = O.snd + n * C.SND;
    d.set(s.subarray(o, o + 12), w);
    for (let i = 0; i < LNP.UP_PMAX; i++) {
      const x = i >= P_E0 ? v.getInt16(o + 12 + 2 * (nc + i - P_E0), true) : i < nc ? v.getInt16(o + 12 + 2 * i, true) : i === P_AT ? P_AT_DEF : 0;
      if (i === P_AT) { d[w + C.p + i] = x & 255; d[w + C.athi] = (x >> 8) & 255; }
      else d[w + C.p + i] = clamp(x, -128, 127) & 255;
    }
  }
  if (s[O.ver] === 2) {
    d.set(s.subarray(O.pat, O.pat + LNP.SND * LNP.ARP_PATN), C.pat);
    d.set(s.subarray(O.plen, O.plen + LNP.SND), C.plen);
    d.set(s.subarray(O.ref, O.ref + 4 * LNP.NREF), C.ref);
  }
  d[C.rsv2] = s[O.ref + 4 * LNP.NREF];
  return d;
}
// v3 record -> v2 (ver 2, np 72), every byte of it kept
export function songUnpack(c) {
  const s = new Uint8Array(LNP.SONG_SIZE), v = new DataView(s.buffer), O = OFF.song, C = SONG3;
  if (c[O.used] !== LNP.USED || c[O.ver] !== 3 || c[O.np] !== LNP.UP_PMAX) return s;
  s.set(c.subarray(0, O.snd));
  s[O.ver] = LNP.VER;
  for (let n = 0; n < LNP.SND; n++) {
    const o = O.snd + n * LNP.SND_SIZE, w = O.snd + n * C.SND;
    s.set(c.subarray(w, w + 12), o);
    for (let i = 0; i < LNP.UP_PMAX; i++) v.setInt16(o + 12 + 2 * i, i === P_AT ? s8(c[w + C.athi]) * 256 + c[w + C.p + i] : s8(c[w + C.p + i]), true);
  }
  s.set(c.subarray(C.pat, C.pat + LNP.SND * LNP.ARP_PATN), O.pat);
  s.set(c.subarray(C.plen, C.plen + LNP.SND), O.plen);
  s.set(c.subarray(C.ref, C.ref + 4 * LNP.NREF), O.ref);
  s[O.ref + 4 * LNP.NREF] = c[C.rsv2];
  return s;
}
// (1.4.1, Core 23b2467, firmware/src/lnp_song4.h) the v4 record, 274 B: the header as v3's (0..23), pref[7], drum (the
// place whose drums the record keeps, 0xFF none), 16 places of 7 B (kind | 0x80 MUTE, engine, preset (drums: the kit),
// user slot + 1 u16, level (0xFF the sound's), pan (-128 the sound's)), arp[7][8] (P_AMODE.., only for MODE PAT), the
// drums' record (kit, P_AT's high byte, p[0..63]), rsv. The sounds themselves are their USER sound or preset as they are
export const SONG4 = { pref: 24, drum: 31, plc: 32, PLC: 7, arp: 144, NARP: 8, dkit: 200, dathi: 201, dp: 202, NDR: 64, LV_OWN: 0xFF, PAN_OWN: -128, LV_DEF: 104, AM_PAT: 15 };
const P_LEVEL = 0, P_AMODE = 17, P_PAN = 39, P_MUTE = 40;
// v3 record -> v4 (lnp_c_pack; dsnd: the drum place whose values the record keeps, else the first)
export function songPack4(s, dsnd = 0xFF) {
  const c = new Uint8Array(SONG_LAY[4].size), O = OFF.song, C = SONG3, F = SONG4;
  if (s[O.used] !== LNP.USED || (s[O.ver] !== 3 && s[O.ver] !== 4) || s[O.np] !== LNP.UP_PMAX || !s[O.name]) return c;
  c.set(s.subarray(0, F.pref)); c[O.ver] = 4;
  c.set(s.subarray(O.pref, O.pref + LNP.SND), F.pref);
  let dk = 0xFF;
  for (let n = 0; n < LNP.SND; n++) {
    const w = O.snd + n * C.SND, kind = s[w], pv = (i) => s8(s[w + C.p + i]), q = F.plc + n * F.PLC;
    if (kind !== 1 && kind !== 2) continue;
    c[q] = kind | (pv(P_MUTE) ? 0x80 : 0); c[q + 5] = s[w + C.p + P_LEVEL]; c[q + 6] = s[w + C.p + P_PAN];
    if (kind === 2) { c[q + 2] = s[w + C.p + P_E0]; if (dk === 0xFF || n === dsnd) dk = n; continue; }
    c[q + 1] = s[w + 1];
    const su = s[w + 3] ? s[w + 3] + 255 * s[w + 2] : 0;
    if (su) { c[q + 3] = su & 255; c[q + 4] = su >> 8; } else c[q + 2] = s[w + 2];
    if (pv(P_AMODE) === F.AM_PAT) for (let j = 0; j < F.NARP; j++) c[F.arp + n * F.NARP + j] = s[w + C.p + P_AMODE + j];
  }
  if (dk < LNP.SND) {
    const w = O.snd + dk * C.SND;
    c[F.drum] = dk; c[F.dkit] = s[w + C.p + P_E0]; c[F.dathi] = s[w + C.athi]; c.set(s.subarray(w + C.p, w + C.p + F.NDR), F.dp);
  } else c[F.drum] = 0xFF;
  for (let n = 0; n < LNP.NREF; n++) {
    const r = C.ref + 4 * n, q = F.plc + (LNP.SND + n) * F.PLC, su = (s[r + 1] | (s[r + 2] << 8)) + 1;
    if (s[r] !== 1 && s[r] !== 2) continue;
    c[q] = 1; c[q + 5] = F.LV_OWN; c[q + 6] = F.PAN_OWN & 255;
    if (s[r] === 2) { c[q + 3] = su & 255; c[q + 4] = su >> 8; } else { c[q + 1] = s[r + 1]; c[q + 2] = s[r + 2]; }
  }
  return c;
}
// v4 record -> v3 (lnp_c_unpack, ver 3 so that songUnpack takes it): the references, the mix, the PAT arpeggiators, the drums
export function songUnpack4(c) {
  const s = new Uint8Array(SONG_LAY[3].size), O = OFF.song, C = SONG3, F = SONG4;
  if (c[O.used] !== LNP.USED || c[O.ver] !== 4) return s;
  s.set(c.subarray(0, F.pref)); s[O.ver] = 3; s[O.np] = LNP.UP_PMAX;
  s.set(c.subarray(F.pref, F.pref + LNP.SND), O.pref);
  for (let n = 0; n < LNP.SND; n++) {
    const q = F.plc + n * F.PLC, k = c[q] & 3, w = O.snd + n * C.SND;
    if (k !== 1 && k !== 2) continue;
    s[w] = k;
    if (k === 2 && c[F.drum] < LNP.SND) { s.set(c.subarray(F.dp, F.dp + F.NDR), w + C.p); s[w + C.athi] = c[F.dathi]; }
    if (k === 2) s[w + C.p + P_E0] = c[q + 2];
    else {
      s[w + 1] = c[q + 1];
      const su = c[q + 3] | (c[q + 4] << 8);
      if (su) { s[w + 3] = (su - 1) % 255 + 1; s[w + 2] = Math.floor((su - 1) / 255); } else s[w + 2] = c[q + 2];
      if (c[F.arp + n * F.NARP] === F.AM_PAT) for (let j = 0; j < F.NARP; j++) s[w + C.p + P_AMODE + j] = c[F.arp + n * F.NARP + j];
    }
    if (c[q + 5] !== F.LV_OWN) s[w + C.p + P_LEVEL] = c[q + 5] & 127;
    else if (k === 1) s[w + C.p + P_LEVEL] = F.LV_DEF;
    if (s8(c[q + 6]) !== F.PAN_OWN) s[w + C.p + P_PAN] = c[q + 6];
    s[w + C.p + P_MUTE] = c[q] & 0x80 ? 1 : 0;
  }
  for (let n = 0; n < LNP.NREF; n++) {
    const q = F.plc + (LNP.SND + n) * F.PLC, r = C.ref + 4 * n, su = c[q + 3] | (c[q + 4] << 8);
    if ((c[q] & 3) !== 1) continue;
    if (su) { s[r] = 2; s[r + 1] = (su - 1) & 255; s[r + 2] = (su - 1) >> 8; } else { s[r] = 1; s[r + 1] = c[q + 1]; s[r + 2] = c[q + 2]; }
  }
  return s;
}

// ------------------------------------------------------------- 2.0: the v5 record (contract 2.0, Core 17-Dec-2026) ---
// 16 equal sound places (a sound by reference with its own level, pan, mute, pattern and LAYER partner), the arp of the
// places on MODE PAT, and the song's own drums (kit + values). The editor's model of it: s.v5 = {pl[16], arp[8], dkit, dathi, dp[64]}
export const SONG5 = { place: 24, PL: 7, NPL: 16, arp: 136, ARPL: 9, NARP: 7, dkit: 208, dathi: 209, dp: 210, NDR: 64, LV_OWN: 0xFF, PAN_OWN: -128 };
export const emptyPlace = () => ({ on: false, user: 0, e: 0, p: 0, mpat: false, mute: false, level: null, pan: null, pat: 0, layer: 0 });
export const defaultDrums = () => { const dp = new Array(SONG5.NDR).fill(0); dp[P_LEVEL] = SONG4.LV_DEF; dp[63] = 2085 & 255; return { dkit: 0, dathi: 2085 >> 8, dp }; };   // (as the unit saves a song with no drums: kit 1, P_AT 2085)
// the places a v5 record holds, from its bytes
export function unpack5(c) {
  const F = SONG5, pl = [], arp = [];
  for (let n = 0; n < F.NPL; n++) {
    const q = F.place + n * F.PL, f = c[q], on = (f & 3) === 1, r = c[q + 1] | (c[q + 2] << 8), user = on && r & 0x8000 ? (r & 0x7FFF) : 0;
    pl.push(!on ? emptyPlace() : { on, user, e: user ? 0 : (r >> 8) & 127, p: user ? 0 : r & 255, mpat: !!(f & 64), mute: !!(f & 128),
      level: c[q + 3] === F.LV_OWN ? null : c[q + 3] & 127, pan: s8(c[q + 4]) === F.PAN_OWN ? null : s8(c[q + 4]), pat: c[q + 5], layer: c[q + 6] });
  }
  for (let j = 0; j < F.NARP; j++) arp.push(Array.from(c.subarray(F.arp + j * F.ARPL, F.arp + (j + 1) * F.ARPL)));
  return { pl, arp, dkit: c[F.dkit], dathi: c[F.dathi], dp: Array.from(c.subarray(F.dp, F.dp + F.NDR)) };
}
// the model -> into a v5 record (c: its bytes, kept where the editor knows nothing)
export function pack5into(c, m) {
  const F = SONG5;
  m.pl.forEach((x, n) => { if (x.on && x.layer) { const o = m.pl[x.layer - 1]; if (x.layer - 1 === n || !o || !o.on || o.layer !== n + 1) x.layer = 0; } });   // (LAYER: mutual, not itself, no chains: the unit refuses a bank otherwise)
  { const seen = new Set(); m.arp.forEach((a, j) => { if (a && a[0] && (seen.has(a[0]) || !m.pl[a[0] - 1] || !m.pl[a[0] - 1].on)) m.arp[j] = []; else if (a && a[0]) seen.add(a[0]); }); }
  m.pl.forEach((x, n) => {
    const q = F.place + n * F.PL;
    c.fill(0, q, q + F.PL);
    if (!x.on) return;
    c[q] = 1 | (x.mpat ? 64 : 0) | (x.mute ? 128 : 0);
    const r = x.user ? 0x8000 | (x.user & 0x7FFF) : ((x.e & 127) << 8) | (x.p & 255);
    c[q + 1] = r & 255; c[q + 2] = r >> 8;
    c[q + 3] = x.level == null ? F.LV_OWN : clamp(x.level, 0, 127); c[q + 4] = (x.pan == null ? F.PAN_OWN : clamp(x.pan, -64, 63)) & 255;
    c[q + 5] = clamp(x.pat, 0, 24); c[q + 6] = clamp(x.layer, 0, 16);
  });
  for (let j = 0; j < F.NARP; j++) { const a = m.arp[j] || []; for (let i = 0; i < F.ARPL; i++) c[F.arp + j * F.ARPL + i] = a[i] || 0; }
  c[F.dkit] = m.dkit; c[F.dathi] = m.dathi;
  for (let i = 0; i < F.NDR; i++) c[F.dp + i] = (m.dp[i] || 0) & 255;
  return c;
}
// v4 record -> v5 (what the unit does at power-on, lnp_c_conv; the editor needs it to put a v4 song on a v5 store): places keep
// their index; the drum place becomes empty; the bank patterns of places 1..7 -> place.pattern; the PAT arps of places 1..7 ->
// arp slots; the drums' record -> dkit / dathi / dp (no drums: the factory kit, default values)
export function song4to5(c4) {
  const c = new Uint8Array(SONG_LAY[5].size), O = OFF.song, G = SONG4, F = SONG5;
  if (c4[O.used] !== LNP.USED || c4[O.ver] !== 4) return c;
  c.set(c4.subarray(0, G.pref)); c[O.ver] = 5;
  const dr = c4[G.drum] < LNP.SND ? c4[G.drum] : 0xFF, ar = [];
  for (let n = 0; n < F.NPL; n++) {
    const q = G.plc + n * G.PLC, o = F.place + n * F.PL, k = c4[q] & 3;
    if (k !== 1 || n === dr) continue;                                  // (kind 2: the drums leave the list)
    c[o] = 1 | (c4[q] & 0x80) | (c4[F.arp + 0] === 0 ? 0 : 0);
    const su = c4[q + 3] | (c4[q + 4] << 8);
    const r = su ? 0x8000 | su : ((c4[q + 1] & 127) << 8) | c4[q + 2];
    c[o + 1] = r & 255; c[o + 2] = r >> 8;
    c[o + 3] = c4[q + 5]; c[o + 4] = c4[q + 6];
    if (n < LNP.SND) { if (c[o + 3] === F.LV_OWN) c[o + 3] = G.LV_DEF; if (s8(c[o + 4]) === F.PAN_OWN) c[o + 4] = 0; }   // (as the unit saves it: 1.4.x played a place's own level and pan as 104 and 0)
    if (n < LNP.SND) c[o + 5] = c4[G.pref + n];
    if (n < LNP.SND && c4[G.arp + n * G.NARP] === G.AM_PAT && ar.length < F.NARP) { c[o] |= 64; ar.push([1 + n, ...c4.subarray(G.arp + n * G.NARP, G.arp + (n + 1) * G.NARP)]); }
  }
  ar.forEach((a, j) => c.set(a, F.arp + j * F.ARPL));
  if (dr !== 0xFF) {                                              // (the drums' kit and values; their level, pan and mute come from their place, not from dp[])
    const q = G.plc + dr * G.PLC;
    c[F.dkit] = c4[G.dkit]; c[F.dathi] = c4[G.dathi]; c.set(c4.subarray(G.dp, G.dp + G.NDR), F.dp);
    if (!(c4[q + 3] | c4[q + 4])) c[F.dkit] = c4[q + 2];                          // (a factory kit on the place is the kit that plays)
    if (c4[q + 5] !== F.LV_OWN) c[F.dp + P_LEVEL] = c4[q + 5] & 127;               // (own level / pan: the drums' own values stay)
    if (s8(c4[q + 6]) !== F.PAN_OWN) c[F.dp + P_PAN] = c4[q + 6];
    c[F.dp + P_MUTE] = c4[q] & 0x80 ? 1 : 0;
  }
  else { const d = defaultDrums(); c[F.dkit] = d.dkit; c[F.dathi] = d.dathi; c[F.dp] = d.dp[0]; c[F.dp + 63] = d.dp[63]; }
  return c;
}
// v5 -> the editor's legacy v4 projection (for the views that still read s.snd / s.ref): places keep their index, no drum place
export function song5to4(c5) {
  const c = new Uint8Array(SONG_LAY[4].size), O = OFF.song, G = SONG4, F = SONG5;
  if (c5[O.used] !== LNP.USED || c5[O.ver] !== 5) return c;
  c.set(c5.subarray(0, G.pref)); c[O.ver] = 4; c[G.drum] = 0xFF;
  for (let n = 0; n < F.NPL; n++) {
    const q = F.place + n * F.PL, o = G.plc + n * G.PLC;
    if ((c5[q] & 3) !== 1) continue;
    const r = c5[q + 1] | (c5[q + 2] << 8);
    c[o] = 1 | (c5[q] & 0x80);
    if (r & 0x8000) { c[o + 3] = r & 255; c[o + 4] = (r >> 8) & 127; } else { c[o + 1] = (r >> 8) & 127; c[o + 2] = r & 255; }
    c[o + 5] = c5[q + 3]; c[o + 6] = c5[q + 4];
    if (n < LNP.SND) c[G.pref + n] = c5[q + 5];
  }
  return c;
}
// a v5 song's record: the header from the song's fields, the rest from its model; what the editor does not know stays
export function encode5(s) {
  const c = Uint8Array.from(s.rec5 || new Uint8Array(SONG_LAY[5].size)), v = new DataView(c.buffer), O = OFF.song;
  c[O.used] = LNP.USED; c[O.ver] = 5; c[O.np] = s.np; c[O.root] = s.root % 12; c[O.scale] = s.scale; c[O.sig] = s.sig;
  v.setInt16(O.bpm, clamp(s.bpm, 40, 240), true); v.setInt16(O.swing, clamp(s.swing, 0, 100), true);
  wrStr(c, O.name, 12, s.name || " ");
  return pack5into(c, s.v5);
}
// a unit's record (layout L) <-> the editor's (v2, 1,280 B)
const fromUnit = (r, L) => (L.v === 5 ? songUnpack(songUnpack4(song5to4(r))) : L.v === 4 ? songUnpack(songUnpack4(r)) : L.v === 3 ? songUnpack(r) : r);
const toUnit = (r, L) => (L.v === 5 ? song4to5(songPack4(songPack(r))) : L.v === 4 ? songPack4(songPack(r)) : L.v === 3 ? songPack(r) : r);
export function decodeBank(b, bank, L = SONG_LAY[2]) {
  const out = [];
  for (let i = 0; i < L.perBank; i++) {
    const k = bank * L.perBank + i;
    if (k >= LNP.SONGS) break;                                   // (v3: the 28th place)
    let r = b && b.length === L.bank ? b.subarray(i * L.size, (i + 1) * L.size) : null;
    let was4 = null;
    if (r && L.v === 5 && r[0] === LNP.USED && r[1] === 4) { was4 = Uint8Array.from(r); r = song4to5(r); }   // (a v4 record on a v5 unit stays v4 there until saved; the editor shows it as v5 and writes it back as it was unless it is changed)
    const sg = r ? decodeSong(fromUnit(r, L), k, L.v >= 4) : emptySong(k);
    if (r && L.v === 5 && sg.used) { sg.v5 = unpack5(r); sg.rec5 = Uint8Array.from(r); if (was4) sg.was4 = was4; }   // (2.0: the places and the drums are the model's; s.snd / s.ref a projection)
    out.push(sg);
  }
  return out;
}
export function encodeBank(songs, L = SONG_LAY[2]) {
  const b = new Uint8Array(L.bank);
  songs.slice(0, L.perBank).forEach((s, i) => {
    if (L.v === 5 && s.used && s.v5) {
      const c5 = encode5(s);
      if (s.was4) { const o = s.base5 || song4to5(s.was4); if (o.length === c5.length && o.every((x, j) => x === c5[j])) { b.set(s.was4, i * L.size); return; } }   // (not changed: the v4 record as it was)
      b.set(c5, i * L.size); return;
    }
    const r = encodeSong(s); b.set(toUnit(r, L), i * L.size);
  });
  return b;
}
// a Map's song banks (either layout) -> the same songs in layout L (the rest of the Map as it is). A bank absent from the
// Map stays absent when no song of it is there (a file without that bank: the unit's stays)
export function convertSongs(objs, L) {
  const F = songLayOf(objs);
  if (F.v === L.v) return objs;
  if (L.v === 5 && F.v === 4) return objs;                      // (2.0: a v4 bank stays v4; the unit takes it as it is (contract v2) and a song becomes v5 when saved)
  const songs = Array.from({ length: LNP.SONGS }, (_, k) => null);
  for (const [id, d] of objs) if (isSongId(id) && id - LNP.OBJ_SONG0 < F.banks) decodeBank(d && d.length ? d : null, id - LNP.OBJ_SONG0, F).forEach((s) => { songs[s.slot] = s; });
  const out = new Map([...objs].filter(([id]) => !isSongId(id)));
  for (let b = 0; b < L.banks; b++) {
    const ks = Array.from({ length: L.perBank }, (_, i) => b * L.perBank + i).filter((k) => k < LNP.SONGS);
    if (!ks.some((k) => songs[k])) continue;
    out.set(LNP.OBJ_SONG0 + b, encodeBank(ks.map((k) => songs[k] || emptySong(k)), L));
  }
  return out;
}
// PAT (lnp_seq.c): an event a byte: a note 0..127, a tie 0x80 | n or a rest 0xC0 | n (n 1..63 steps); up to 16 events, 64 steps
export const patDur = (b) => (b < 0x80 ? 1 : b & 63 || 1);
export const patSteps = (pat) => pat.reduce((s, b) => s + patDur(b), 0);
export function emptySong(slot) { return decodeSong(new Uint8Array(LNP.SONG_SIZE), slot); }

// --------------------------------------------------------- the setlist ---
// a scene (a PART on the device): snd[t] the song's sound on track t (0xFF silent), drum on/off, arp[t] 0 = the sound's own
// else 1 + arp mode, dry bit t = track t without DLY/REV, bit 3 + t = track t LINKed, col 0 by number / 1..8, fill = bit 7
export function defaultScene(n) {     // as the device makes scene 1 of a new song (lnp_scn_default): parts 1..3, drums on
  return { used: n === 0, snd: [0, 1, 2], drum: 1, dg: 0, arp: [0, 0, 0], dry: 0, name: "", col: 0, fill: 0 };
}
export function decodeSetobj(b) {
  const S = LNP.SETOBJ, len = b ? b.length : 0;
  const o = new Uint8Array(Math.max(S.size, len));               // (all of it: a longer object's tail goes back as it came)
  if (b) o.set(b);
  const v = new DataView(o.buffer);
  const ok = len >= 40 && v.getUint32(0, true) === LNP.SET_MAGIC;
  const n = ok && o[4] <= LNP.SETMAX ? o[4] : 0;
  const set = { n, slot: Array.from(o.subarray(8, 8 + n)), rsv: [o[5], o[6], o[7]] };
  const scn = [];
  for (let k = 0; k < LNP.SONGS; k++) {
    const row = [];
    for (let j = 0; j < LNP.SCN; j++) {
      const p = S.scn + (k * LNP.SCN + j) * LNP.SCN_SIZE;
      row.push(len >= S.ugr ? { used: o[p] === LNP.SCN_USED, snd: [o[p + 1], o[p + 2], o[p + 3]], drum: o[p + 4] & 1, dg: o[p + 4] >> 1,
        arp: [o[p + 5], o[p + 6], o[p + 7]], dry: o[p + 8], name: rdStr(o, p + 9, 6), col: o[p + 15] & 15, fill: o[p + 15] >> 7 } : defaultScene(j));
    }
    scn.push(row[0].used ? row : row.map((_, j) => defaultScene(j)));   // (lnp_scn_read: none stored, the default)
  }
  const ugr = [];
  for (let g = 0; g < LNP.UGR; g++) {
    const p = S.ugr + g * LNP.UGR_SIZE, has = len >= S.ped;
    ugr.push({ len: has ? Math.min(o[p], 16) : 0, div: has ? o[p + 1] : 2, lane: Array.from(o.subarray(p + 2, p + 8)),
      row: [0, 1, 2, 3, 4, 5].map((r) => (has ? v.getUint32(p + 8 + 4 * r, true) : 0)) });
  }
  // the pedal map: defaults CC 20..32 (lnp_boot), the stored one when its mark is there
  const ped = PED_ACTION.map((_, i) => (i === 12 ? 85 : i === 13 ? PED_STOP_DEFAULT : i === 14 ? 0 : 20 + i));   // (DROP CC 85: 32 is the bank select's LSB)
  if (len >= S.ext && o[S.ped + LNP.PA0] === LNP.PED_OK) for (let i = 0; i < LNP.PA0; i++) ped[i] = o[S.ped + i];
  else if (len >= S.ext && o[S.ped + LNP.PA0 - 1] === LNP.PED_OK) for (let i = 0; i < LNP.PA0 - 1; i++) ped[i] = o[S.ped + i];
  let quant = 0, countIn = 0;
  if (len >= S.size && o[S.ext] === LNP.EXT_OK) { quant = o[S.ext + 1] & 3; countIn = o[S.ext + 2] & 1; ped[11] = o[S.ext + 3]; ped[12] = o[S.ext + 4]; const st7 = o[S.ext + 7]; if (st7 >= 1 && st7 < 0x80) ped[13] = st7; else if (st7 === 0x80) ped[13] = 0; const m5 = o[S.ext + 5] ^ 0x80; if (o[S.ext + 5] && m5 < 0x80) ped[14] = m5; }   // (ext[7] STOP: 1..127 its CC, 0x80 OFF, else 86; ext[5] master MUTE = code ^ 0x80, 0 OFF)   // (2.0: ext[7] STOP's CC; 0 or a 1.x mark >= 0x80 = the default)
  const r2 = set.rsv[2];
  const out = { raw: o, len, set, scn, ugr, ped, quant, countIn,
    mono: (r2 >> 1) & 1, midi: decodeMidi(o, set), fad: decodeFad(o, len) };
  out.pcOn = out.midi.ok ? out.midi.pc : 0;                     // (3d699e3: PC ON is rmt[54] bit 1; rsv[2] bit 7 = AMBER, internal)
  out.orig = { pcOn: out.pcOn, mono: out.mono, midi: { ...out.midi }, fad: out.fad && out.fad.map((f) => ({ ...f })) };
  return out;
}
// the faders (V5): null for an object without them (an older firmware); a position the person never set is the factory's
export function decodeFad(o, len = o.length) {
  if (len < LNP.SETOBJ.sizeFad) return null;
  const F = LNP.SETOBJ.fad;
  return Array.from({ length: FADERS }, (_, i) => {
    const c = o[F + i] & 31, arg = (o[F + i] >> 5) | (((o[F + 8 + (i >> 1)] >> (4 * (i & 1))) & 15) << 3);
    return (c && fadOfCode(c, arg)) || fadFactory(i);
  });
}
const fadSame = (x, y) => !!x && !!y && x.on === y.on && x.dest === y.dest && x.track === y.track && x.arg === y.arg;
// 0.5's MIDI channels, in the remote's map (rmt[], after ext): as lnp_rmt_get reads them, 0 = a map of before (migrated)
//   play  1 OFF, 2..17 CH 1..16          pedal 0 OFF, 1 SAME (as PLAY), 2..17 CH 1..16 (stored + 1)
//   ctrl  0 OFF, 1 SAME, 2..17 CH 1..16  multi 0 / 1
function decodeMidi(o, set) {
  const R = LNP.SETOBJ.rmt, ok = o.length >= LNP.SETOBJ.sizeRmt && o[R] === 0x7E && o[R + 1] <= 17 && o[R + 2] <= 2;
  if (!ok) return { ok: false };
  const mch = set.rsv[1] <= 16 ? set.rsv[1] : 0, p = o[R + 53], d = o[R + 55];
  return { ok: true, play: p >= 1 && p <= 17 ? p : 2, multi: o[R + 54] & 1, pc: (o[R + 54] >> 1) & 1,
    pedal: d >= 1 && d <= 18 ? d - 1 : mch ? mch + 1 : 1, ctrl: o[R + 1] };
}
// a setlist from another unit (a file, or "Move to another unit") keeping THIS unit's pedal map, MIDI channels, PC ON,
// the remote's map (rmt[]) and the SMK-37's faders (fad[]): so takes them from prev (the unit's own, decoded) in place
export function keepUnitMaps(so, prev) {
  const S = LNP.SETOBJ;
  so.ped = prev.ped.slice(); so.pcOn = prev.pcOn; so.midi = { ...prev.midi };
  so.fad = prev.fad ? prev.fad.map((f) => ({ ...f })) : null;
  const raw = new Uint8Array(Math.max(S.size, prev.raw.length));
  raw.set(so.raw.subarray(0, S.size)); raw.set(prev.raw.subarray(S.size), S.size);   // (rmt[], fad[]: the unit's)
  raw[6] = prev.raw[6];                                                            // (the old SHOW channel)
  so.raw = raw; so.orig = { ...so.orig, pcOn: so.pcOn, midi: { ...so.midi }, fad: so.fad && so.fad.map((f) => ({ ...f })) };
  return so;
}
export function encodeSetobj(d) {
  const S = LNP.SETOBJ, o = Uint8Array.from(d.raw && d.raw.length >= S.size ? d.raw : new Uint8Array(S.size)), v = new DataView(o.buffer);
  v.setUint32(0, LNP.SET_MAGIC, true);
  const slots = d.set.slot.filter((k) => k < LNP.SONGS).slice(0, LNP.SETMAX);
  o[4] = slots.length; o.fill(0, 8, 40); slots.forEach((k, i) => { o[8 + i] = k; });
  // only what the person changed is written: the FM-1's own bits (and a map of before, 0) stay as they came
  const was = d.orig || {};
  if (d.mono !== was.mono) o[7] = (o[7] & ~2) | ((d.mono & 1) << 1);
  const m = d.midi, mw = was.midi || {}, R = LNP.SETOBJ.rmt;
  if (m && m.ok && o.length >= LNP.SETOBJ.sizeRmt) {
    if (m.play !== mw.play) o[R + 53] = clamp(m.play, 1, 17);
    if (m.multi !== mw.multi || d.pcOn !== was.pcOn) o[R + 54] = (o[R + 54] & ~3 & 0xFF) | (m.multi ? 1 : 0) | (d.pcOn ? 2 : 0);
    if (m.pedal !== mw.pedal) o[R + 55] = clamp(m.pedal, 0, 17) + 1;
    if (m.ctrl !== mw.ctrl) o[R + 1] = clamp(m.ctrl, 0, 17);
  }
  if (d.fad && o.length >= S.sizeFad) d.fad.forEach((f, i) => {     // (only the positions the person changed)
    if (was.fad && fadSame(f, was.fad[i])) return;
    const F = S.fad, c = fadCode(f), arg = c === 11 || c >= 27 ? clamp(f.arg, 0, 127) : 0, n = F + 8 + (i >> 1), sh = 4 * (i & 1);
    o[F + i] = c | ((arg & 7) << 5);
    o[n] = (o[n] & ~(15 << sh) & 0xFF) | ((arg >> 3) << sh);
  });
  d.scn.forEach((row, k) => row.forEach((c, j) => {
    const p = S.scn + (k * LNP.SCN + j) * LNP.SCN_SIZE;
    o.fill(0, p, p + LNP.SCN_SIZE);
    if (!c.used) return;
    o[p] = LNP.SCN_USED; o[p + 1] = c.snd[0]; o[p + 2] = c.snd[1]; o[p + 3] = c.snd[2]; o[p + 4] = (c.drum & 1) | ((c.dg & 127) << 1);   // (bits 1-7: the part's groove, lnp_parts.c: kept, QA Elite B1)
    o[p + 5] = c.arp[0]; o[p + 6] = c.arp[1]; o[p + 7] = c.arp[2]; o[p + 8] = c.dry; wrStr(o, p + 9, 6, c.name); o[p + 15] = clamp(c.col & 15, 0, 8) | (c.fill ? 0x80 : 0);
  }));
  d.ugr.forEach((g, i) => {
    const p = S.ugr + i * LNP.UGR_SIZE;
    o[p] = clamp(g.len, 0, 16); o[p + 1] = clamp(g.div, 0, SDIV.length - 1); g.lane.forEach((x, r) => { o[p + 2 + r] = x; });
    g.row.forEach((x, r) => v.setUint32(p + 8 + 4 * r, x >>> 0, true));
  });
  for (let i = 0; i < LNP.PA0; i++) o[S.ped + i] = d.ped[i];
  o[S.ped + LNP.PA0] = LNP.PED_OK;
  o[S.ext] = LNP.EXT_OK; o[S.ext + 1] = d.quant & 3; o[S.ext + 2] = d.countIn & 1; o[S.ext + 3] = d.ped[11]; o[S.ext + 4] = d.ped[12];
  // (ext[7] STOP: its CC, 0x80 OFF, the default 80 leaves a byte of 0 or >= 0xC0 as it came; ext[5] master MUTE = code ^ 0x80, 0 OFF)
  if (d.ped[13] !== undefined) {
    const v = d.ped[13], b7 = o[S.ext + 7];
    if (v === 0) o[S.ext + 7] = 0x80;
    else if (v !== PED_STOP_DEFAULT) o[S.ext + 7] = v;
    else if (b7 >= 1 && b7 < 0xC0) o[S.ext + 7] = PED_STOP_DEFAULT;
  }
  if (d.ped[14] !== undefined) {
    const v = d.ped[14];
    if (v > 0 && v < 0x80) o[S.ext + 5] = v ^ 0x80; else if (o[S.ext + 5] && (o[S.ext + 5] ^ 0x80) < 0x80) o[S.ext + 5] = 0;
  }
  return o;
}
// a pedal code: 0..127 CC n, 0x81..0xFF NOTE 1..127, 0x80 OFF
export const pedLabel = (c) => (c === LNP.PED_OFF ? "OFF" : c < 128 ? `CC ${c}` : `NOTE ${c - 128}`);

// (0.9 firmware) the pattern bank, object 51 (lnp_song.c lnp_pbank_t): 24 patterns of up to 64 events / 128 steps that
// a song's sound plays when its pref[] names one (1 + slot); then the song's own pat[] holds the first 16 (the unit's
// fallback when the slot is cleared). After them the user grooves' headers and rows, kept as they are
export const PBANK = { NPAT: 24, REC: 80, EV: 16, EVN: 64, STEPS: 128, USED: 0x50, SIZE: 3839 };
// (1.2.3, Jim 2026-12-13) 16 patterns of 104 events in the same 1,920 B (the grooves after them where they were)
export const PBANK_L = { old: { NPAT: 24, REC: 80, EVN: 64 }, v123: { NPAT: 16, REC: 120, EVN: 104 } };
export function decodePats(b, L = PBANK_L.old) {
  return Array.from({ length: L.NPAT }, (_, i) => {
    const o = i * L.REC, used = b && b.length >= PBANK.SIZE && b[o] === PBANK.USED && b[o + 1] > 0 && b[o + 1] <= L.EVN;
    return used ? Array.from(b.subarray(o + PBANK.EV, o + PBANK.EV + b[o + 1])) : null;
  });
}
// a copy of the bank with slot i holding ev (null / []: cleared); a unit without one (0 B): an empty bank made
// (2026-12-16) a pattern edited keeps its name (2..9) and its reserve (10..15: [10] the next pattern, 2.0); cleared: all 0
export function putPat(b, i, ev, L = PBANK_L.old) {
  const o = Uint8Array.from(b && b.length === PBANK.SIZE ? b : new Uint8Array(PBANK.SIZE)), r = i * L.REC;
  const keep = ev && ev.length && o[r] === PBANK.USED ? o.slice(r + 2, r + PBANK.EV) : null;
  o.fill(0, r, r + L.REC);
  if (ev && ev.length) { o[r] = PBANK.USED; o[r + 1] = Math.min(ev.length, L.EVN); o.set(ev.slice(0, L.EVN), r + PBANK.EV); if (keep) o.set(keep, r + 2); }
  return o;
}
// (2.0, Core 2) the pattern that plays after pattern i: its record's rsv[0] (offset 10), 1..NPAT (0: none, it loops).
// Units before 2.0 keep it and play only the first one. → the next slot (0-based) or -1
export const PAT_NEXT = 10;
export function patNext(b, i, L = PBANK_L.old) {
  const r = i * L.REC;
  if (!b || b.length < PBANK.SIZE || b[r] !== PBANK.USED) return -1;
  const n = b[r + PAT_NEXT];
  return n >= 1 && n <= L.NPAT ? n - 1 : -1;
}
export function setPatNext(b, i, j, L = PBANK_L.old) {          // (j: the slot that follows, -1: none) → a copy
  const o = Uint8Array.from(b && b.length === PBANK.SIZE ? b : new Uint8Array(PBANK.SIZE)), r = i * L.REC;
  if (o[r] === PBANK.USED) o[r + PAT_NEXT] = j >= 0 && j < L.NPAT ? j + 1 : 0;
  return o;
}
