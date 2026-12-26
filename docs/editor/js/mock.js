// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor: a simulated FM-1 that answers the contract v1 (INFO, PING, BK_LIST / GET / PUT of objects 40..49) with
// the firmware's structural checks (Developer's reply to the contract, 7a). For the DEMO mode and the tests; the real
// check is the emulator (docs/emu), which runs the firmware itself.
import { XPK } from "./xpack.js?v=f7d56fa0";
import { CMD, Reader, frame, unframe, crc32, u35enc, u35dec, pack7, unpack7 } from "./proto.js?v=f7d56fa0";
import { UP3, encodeUpBank3 } from "./soundfile.js?v=f7d56fa0";
import { KITS, TUNES, kitBytes, tuneSig, tuneRows, tuneBytes, tuningAt } from "./kits.js?v=f7d56fa0";
import { encodeVel, decodeVel } from "./glo.js?v=f7d56fa0";
import { ENGINE_LABELS, ENGINE_NAMES } from "./gr-labels.js?v=f7d56fa0";
import { LNP, OFF, PBANK, PBANK_L, SDIV, SIG, SCALE, encodeSong, encodeBank, encodeSetobj, decodeSetobj, emptySong, SONG_LAY, SONG4, SONG5, songUnpack, song4to5, decodeBank } from "./format.js?v=f7d56fa0";

const PCOUNT = 72, PE0 = 64;                    // (0.6: P_AT 63, before P_E0; NENG: the demo's engines in INFO)
const DEMO_ENGS = ["ANALOG", "FM", "WAVE", "PLUCK", "SAMPLE", "GRAIN", "FM6", "LOFI", "PHYS", "CHIP", "ORGAN", "STRING"];   // (the demo's engines in INFO)
let ENGS = DEMO_ENGS;                                         // (makeMockDevice({ engines: "all" }): the firmware's own 27 places, ?demo&engines=all)
let NENGF = 26;                                              // (the firmware's NENGINES since 1.2.3: what the unit accepts)
const DEMO = [   // Jim's set (2026-12-04): name, BPM, key, minor
  ["CONVERSION", 125, 11, 1], ["HUIR DE HORA", 125, 11, 1], ["PARABIEN", 123, 2, 1], ["MAMA MIRA", 118, 2, 1],
  ["JORNALERO", 100, 0, 0], ["CANSADO", 113, 2, 1], ["HACIA FINAL", 140, 0, 0], ["OPORTUNIDAD", 103, 11, 1],
  ["DE VOLAR", 120, 7, 0], ["QUEDATE", 110, 7, 1], ["VAGA EN TREN", 138, 4, 0], ["INTERMITENC", 130, 11, 1],
  ["BELLEZA", 155, 7, 1], ["COMO SOY YO", 84, 0, 0], ["FUERA DE AQU", 147, 5, 0], ["SE TE HACE T", 126, 0, 1]];

export function demoObjects(board = 0, u2 = false, s3 = false) {   // (s3: 1.4's songs, 7 banks of 4; 4: 1.4.1's, 2 banks of 14 references)
  const songs = [], EN3 = ENGS[1] === "-" ? [0, 2, 3] : [0, 1, 2];   // (the 2.0 table retires place 1: the demo's data use valid engines only)
  for (let k = 0; k < LNP.SONGS; k++) {
    const s = emptySong(k), d = DEMO[k];
    if (d) {
      Object.assign(s, { used: true, ver: LNP.VER, np: PCOUNT, name: d[0], bpm: d[1], root: d[2], scale: d[3] ? 2 : 1, sig: 0, swing: 0 });
      s.snd = s.snd.map((x, i) => ({ kind: i < 3 ? 1 : i === 3 ? 2 : 0, engine: i < 3 ? EN3[i] : 0, preset: i, user: 0,
        name: ["BASS", "PAD", "LEAD", "DRUMS", "", "", ""][i], p: new Array(LNP.UP_PMAX).fill(0) }));
      s.ref = Array.from({ length: LNP.NREF }, (_, i) => (k === 0 && i === 0 ? { kind: LNP.REF_FAC, a: 5, b: 3 } : k === 0 && i === 1 ? { kind: LNP.REF_USR, a: 2, b: 0 } : { kind: 0, a: 0, b: 0 }));
    }
    songs.push(s);
  }
  const objs = new Map();
  const SL = SONG_LAY[s3 >= 4 ? s3 : s3 ? 3 : 2];
  for (let b = 0; b < SL.banks; b++) objs.set(LNP.OBJ_SONG0 + b, encodeBank(songs.slice(b * SL.perBank, (b + 1) * SL.perBank), SL));
  if (s3 === 5) {                                              // (2.0: the songs as v4 became v5; two songs show what only v5 has: places 8..16, a layer, the drums' own kit)
    const b0 = decodeBank(objs.get(LNP.OBJ_SONG0), 0, SL), s = b0[0].v5, f = b0[1].v5;
    s.pl[7] = { ...s.pl[7], on: true, user: 0, e: 3, p: 2, level: 90, pan: -10, pat: 0, layer: 9 };   // (place 8: a sound beyond the old 7; layered with place 9, mutually)
    s.pl[8] = { ...s.pl[8], on: true, user: 2, e: 0, p: 0, level: null, pan: null, pat: 0, layer: 8 };    // (place 9: a user sound layered on place 8)
    s.dkit = 1; s.dp[0] = 96;
    f.dkit = 2; f.dp[0] = 110;
    objs.set(LNP.OBJ_SONG0, encodeBank(b0, SL));
  }
  const so = decodeSetobj(null);
  so.set.slot = DEMO.map((_, i) => i);
  so.scn[0][1] = { used: true, snd: [0, 1, 0xFF], drum: 1, arp: [0, 0, 0], dry: 0, name: "VERSE", col: 2, fill: 0 };
  so.scn[0][2] = { used: true, snd: [0, 1, 7], drum: 1, arp: [0, 0, 0], dry: 0, name: "CHORUS", col: 4, fill: 1 };
  so.scn[0][0].name = "INTRO";
  const set = encodeSetobj(so);
  if (board === 1) { const v5 = new Uint8Array(LNP.SETOBJ.sizeFad); v5.set(set); objs.set(LNP.OBJ_SETLIST, v5); }   // (V5: the faders, the factory's)
  else if (s3 === 5) { const m = new Uint8Array(LNP.SETOBJ.sizeRmt); m.set(set); m[LNP.SETOBJ.rmt] = 0x7E; m[LNP.SETOBJ.rmt + 1] = 1; objs.set(LNP.OBJ_SETLIST, m); }   // (2.0 on: with its MIDI channels, as a unit has them)
  else objs.set(LNP.OBJ_SETLIST, set);
  // the rest of a unit, as BK_LIST names it (full backup): the settings, SLOOP's projects (empty), the preset banks
  // and the FM6 bank (empty), the SYN kits, the sample slots (empty)
  const fill = (n, seed) => Uint8Array.from({ length: n }, (_, i) => (i * 31 + seed) & 255);
  objs.set(1, fill(220, 1));
  for (const id of [2, 3, 4, 5, 6, 7, 8, 32, 33, 34]) objs.set(id, new Uint8Array(0));
  objs.set(9, fill(1464, 9));
  objs.set(50, new Uint8Array(32).fill(0xFF));
  objs.set(51, new Uint8Array(0));                            // (0.9: the pattern bank, never written yet)                // (the LIBRARY favourites: none)
  if (u2 && s3) {                                              // (1.4: USER 336/504 in banks of 42 x 90 B; U01, U43 and the last)
    const nb = s3 >= 4 ? (board === 1 ? 17 : 13) : board === 1 ? 12 : 8, recs = new Array(nb * UP3.NSLOT).fill(null);   // (1.4.1: 546 / 714)
    const r = (name, engine, kind) => ({ engine, np: PCOUNT, name, kind, p: new Array(PCOUNT).fill(0) });
    recs[0] = r("DEMO PAD", 0, 4); recs[42] = r("DEMO BASS", EN3[1], 1); recs[recs.length - 1] = r("DEMO LAST", EN3[2], 0);
    for (let b = 0; b < nb; b++) objs.set(52 + b, encodeUpBank3(recs.slice(b * UP3.NSLOT, (b + 1) * UP3.NSLOT)));
    if (s3 >= 4) objs.set(96, Uint8Array.from([0x4E, 0, 0, 0]));   // (1.4.1: NAMES, SONGS / BANKS)
  } else if (u2) {                                             // (1.0: USER 144/240, Core 2684590; three sounds to see: U01, U33, the last)
    const nb = board === 1 ? 10 : 6, last = nb * 24 - 1;
    const rec = (name, e) => { const r = new Uint8Array(160); r.set([0xA5, 2, e, PCOUNT]); for (let i = 0; i < name.length; i++) r[4 + i] = name.charCodeAt(i); return r; };
    for (let b = 0; b < nb; b++) objs.set(52 + b, new Uint8Array(0));
    const put = (k, name, e) => { const id = 52 + Math.floor(k / 24); if (!objs.get(id).length) objs.set(id, new Uint8Array(3840)); objs.get(id).set(rec(name, e), (k % 24) * 160); };
    put(0, "DEMO PAD", 0); put(32, "DEMO U33", 1); put(last, "DEMO LAST", 2);
  }
  return objs;
}

// (2.0) a v5 record as the firmware checks it (contract section 6)
function check5(c) {
  const F = SONG5, O = OFF.song;
  if (c[0] !== LNP.USED || c[O.ver] !== 5 || c[O.np] !== PCOUNT) return "v5 header";
  if (!c[O.name] || !printable(c, O.name, 12)) return "song name";
  for (let n = 0; n < F.NPL; n++) {
    const q = F.place + n * F.PL, k = c[q] & 3, r = c[q + 1] | (c[q + 2] << 8), pan = (c[q + 4] << 24) >> 24;
    if (k > 1) return "place kind";
    if (!k) continue;
    if (r & 0x8000 ? (r & 0x7FFF) < 1 || (r & 0x7FFF) > 714 : ((r >> 8) & 127) >= NENGF) return "place engine / user";
    if (c[q + 3] > 127 && c[q + 3] !== 0xFF) return "place level";
    if ((pan < -64 || pan > 63) && pan !== -128) return "place pan";
    if (c[q + 5] > 24) return "place pattern";
    if (c[q + 6] > 16) return "place layer";
  }
  for (let n = 0; n < F.NPL; n++) {                           // (contract v2 section 6: LAYER mutual, not itself, no chains)
    const q = F.place + n * F.PL, l = c[q + 6];
    if (!(c[q] & 3) || !l) continue;
    const m = l - 1, w = F.place + m * F.PL;
    if (m === n || !(c[w] & 3) || c[w + 6] !== n + 1) return "place layer";
  }
  const seen = new Set();
  for (let j = 0; j < F.NARP; j++) {                           // (the arp places: unique, each on a non-empty place)
    const a = c[F.arp + j * F.ARPL];
    if (a > 16) return "arp place";
    if (!a) continue;
    if (seen.has(a) || !(c[F.place + (a - 1) * F.PL] & 3)) return "arp place";
    seen.add(a);
  }
  return null;
}
const printable = (b, o, n) => { let i = 0; for (; i < n && b[o + i]; i++) if (b[o + i] < 32 || b[o + i] > 126) return false; for (; i < n; i++) if (b[o + i]) return false; return true; };
// the firmware's structural checks (rc 2), contract 7a
export function validObject(id, d, s3 = false, kindX = false) {
  const v = new DataView(d.buffer, d.byteOffset, d.byteLength);
  if (id === 97) return decodeVel(d) ? null : "VELO";          // (2.0: marked, n, the sum, the ranges)
  if (id === 51) {                             // (0.9) the pattern bank, as lnp_bk_pats_ok checks it
    if (d.length !== PBANK.SIZE) return "pattern bank length";
    const bad = (L) => {                       // (either layout: 24 x 64 before 1.2.3, 16 x 104 from it)
      for (let i = 0; i < L.NPAT; i++) {
        const o = i * L.REC, n = d[o + 1];
        if (!d[o]) continue;
        if (d[o] !== PBANK.USED || !n || n > L.EVN) return "pattern used/len";
        let st = 0;
        for (let j = 0; j < n; j++) { const e = d[o + PBANK.EV + j]; if (e > 127 && !(e & 63)) return "pattern event"; st += e < 128 ? 1 : e & 63; }
        if (st > PBANK.STEPS) return "pattern steps";
      }
      return null;
    };
    return bad(PBANK_L.old) && bad(PBANK_L.v123);
  }
  if (id === 96) return d.length === 4 && d[0] === 0x4E && d[1] <= 1 ? null : "names";
  if (s3 >= 4 && id >= LNP.OBJ_SONG0 && id < LNP.OBJ_SONG0 + 2) {    // (1.4.1, lnp_bk.c: as lnp_song4.h; the 28th place ignored)
    const L = SONG_LAY[4], F = SONG4;
    if (d.length !== L.bank) return "bank length";
    for (let i = 0; i < L.perBank; i++) {
      const c = d.subarray(i * L.size, (i + 1) * L.size), O = OFF.song;
      if (c[0] === 0 || (id - LNP.OBJ_SONG0) * L.perBank + i >= LNP.SONGS) continue;
      // (2.0: a unit on v5 takes a v4 record too and converts it; a 1.4.x unit takes no v5)
      if (s3 === 5 && c[0] === LNP.USED && c[O.ver] === 5) { const w = check5(c); if (w) return w; continue; }
      if (c[0] !== LNP.USED || c[O.ver] !== 4 || c[O.np] !== PCOUNT) return "v4 header";
      if (!c[O.name] || !printable(c, O.name, 12)) return "song name";
      for (let n = 0; n < LNP.SNDS; n++) {
        const q = F.plc + n * F.PLC, k = c[q] & 0x7F, su = c[q + 3] | (c[q + 4] << 8), pan = (c[q + 6] << 24) >> 24;
        if (k > 2 || (k === 2 && n >= LNP.SND)) return "place kind";
        if (k === 1 && (c[q + 1] >= NENGF || su > 714)) return "place engine / user";
        if (c[q + 5] > 127 && c[q + 5] !== 0xFF) return "place level";
        if ((pan < -64 || pan > 63) && pan !== -128) return "place pan";
      }
      for (let n = 0; n < LNP.SND; n++) if (c[O.pref + n] > 24) return "pref";
      if (c[F.drum] !== 0xFF && (c[F.drum] >= LNP.SND || (c[F.plc + c[F.drum] * F.PLC] & 3) !== 2)) return "drum";
    }
    return null;
  }
  if (id >= LNP.OBJ_SONG0 && id < LNP.OBJ_SONG0 + LNP.BANKS) {
    const SL = SONG_LAY[s3 ? 3 : 2];
    if (id - LNP.OBJ_SONG0 >= SL.banks) return "id";
    if (d.length !== SL.bank) return "bank length";
    for (let i = 0; i < SL.perBank; i++) {
      const c = d.subarray(i * SL.size, (i + 1) * SL.size), O = OFF.song;
      if (c[0] === 0) continue;
      if (s3 && (c[0] !== LNP.USED || c[O.ver] !== 3 || c[O.np] !== LNP.UP_PMAX)) return "v3 header";
      const s = s3 ? songUnpack(c) : c;
      if (s[0] !== LNP.USED) return "used";
      if (s[O.ver] !== 1 && s[O.ver] !== 2) return "ver";
      if (s[O.np] < 8 || s[O.np] > LNP.UP_PMAX) return "np";
      if (!printable(s, O.name, 12)) return "song name";
      for (let k = 0; k < LNP.SND; k++) {
        const o = O.snd + k * LNP.SND_SIZE;
        if (s[o] > 2 || (s[o] === 1 && s[o + 1] >= NENGF)) return "sound kind/engine";
        for (let j = 0; j < 8; j++) if (s[o + 4 + j] > 127) return "sound name";
        if (s[O.plen + k] > LNP.ARP_PATN) return "plen";
        for (let j = 0; j < s[O.plen + k]; j++) { const x = s[O.pat + k * LNP.ARP_PATN + j]; if (x >= 128 && !(x & 63)) return "pat run"; }   // (a tie / rest run 1..63)
      }
    }
    return null;
  }
  if (id === LNP.OBJ_SETLIST) {
    const S = LNP.SETOBJ;
    if (d.length !== S.size && d.length !== S.sizeRmt && d.length !== S.sizeFad) return "setlist length";
    if (d.length === S.sizeFad) for (let i = 0; i < 8; i++) {          // (lnp_bk.c: a SOUND PARAM's id as LNP_FD_POK)
      const c = d[S.fad + i] & 31, id = (d[S.fad + i] >> 5) | (((d[S.fad + 8 + (i >> 1)] >> (4 * (i & 1))) & 15) << 3);
      if (c >= 27 && !(id < PCOUNT && (id >= PE0 || (DESC0[id][0] !== 8 && DESC0[id][2] - DESC0[id][1] >= 16 && id !== 29 && id !== 63)))) return "fader param";
    }
    if (v.getUint32(0, true) !== LNP.SET_MAGIC) return "magic";
    if (d[4] > LNP.SETMAX) return "n";
    for (let i = 0; i < d[4]; i++) if (d[8 + i] >= LNP.SONGS) return "slot";
    if (d[6] > 16) return "show channel";
    if (d[S.ped + LNP.PA0] !== LNP.PED_OK) return "ped mark";
    if (d[S.ext] !== LNP.EXT_OK || d[S.ext + 1] > 3 || d[S.ext + 2] > 1) return "ext";
    if (d[S.ext + 5] && d[S.ext + 5] !== 0x5B && d[S.ext + 5] < 0x80) return "pad pressure";   // (cc2d037: SMK GLO > PADS)
    for (let k = 0; k < LNP.SONGS * LNP.SCN; k++) {
      const p = S.scn + k * LNP.SCN_SIZE;
      if (d[p] !== LNP.SCN_USED) continue;
      for (let t = 0; t < 3; t++) if (d[p + 1 + t] >= LNP.SNDS && d[p + 1 + t] !== LNP.NONE) return "scene sound";
      for (let j = 0; j < 6; j++) if (d[p + 9 + j] > 127) return "scene name";
      if ((d[p + 15] & 15) > 8 || (d[p + 15] & 0x70)) return "scene colour";
    }
    for (let g = 0; g < LNP.UGR; g++) { const p = S.ugr + g * LNP.UGR_SIZE; if (d[p] >= 1 && d[p] <= 16 && d[p + 1] >= SDIV.length) return "groove div"; }
    return null;
  }
  if (id === KITS.OBJ) return !d.length || (d.length === KITS.SIZE && String.fromCharCode(...d.subarray(0, 4)) === "UKT1" && d[4] === KITS.N && d[5] === KITS.REC) ? null : "user kits";   // (2.5 spec, point 7)
  if (id === TUNES.OBJ) return d.length === TUNES.SIZE && String.fromCharCode(...d.subarray(0, 4)) === "DTW2" ? null : "tunings";
  if (id === 50) return d.length === 32 ? null : "favourites length";
  if ((id === 6 || id === 7) && d.length && (d.length !== 3080 || v.getUint32(0, true) !== 0x31425055 || v.getUint16(4, true) !== 192 || v.getUint16(6, true) !== 16)) return "user bank";   // (editor.c: up_bank_t)
  if (s3 && id >= 52 && id < (s3 >= 4 ? 69 : 64)) {           // (1.4: "UPB3" + 42 records of 90 B)
    if (d.length !== UP3.BANK || v.getUint32(0, true) !== UP3.MAGIC) return "user bank";
    // (lnp_bk_gone_user, before the check: an engine this firmware has not is made PHYS with the factory's values, and said on the screen only)
    for (let k = 0; !kindX && k < UP3.NSLOT; k++) { const o = 4 + k * UP3.RSIZE; if (d[o] === 0xA5 && d[o + 1] === 3 && d[o + 2] >= NENGF) { d[o + 2] = 10; d[o + 3] = PCOUNT; d[o + 16] &= 0x7F; if (d[o + 16] > 8) d[o + 16] = 0; d.fill(0, o + 17, o + UP3.RSIZE); } }
    for (let k = 0; k < UP3.NSLOT; k++) { const o = 4 + k * UP3.RSIZE; if (d[o] && !(d[o] === 0xC5 && kindX === 27 && (id === 64 || id === 68)) && (d[o] !== 0xA5 || d[o + 1] !== 3 || d[o + 3] !== PCOUNT || !d[o + 4] || (d[o + 16] & (kindX === 27 ? 63 : kindX ? 127 : 255)) > 8)) return "user record"; }
    return null;
  }
  if (id >= 52 && id < 62) {                                   // (1.0 lnp_bk.c: 24 records of 160 B, each empty or whole)
    if (d.length !== 3840) return "user bank length";
    for (let k = 0; k < 24; k++) { const o = k * 160; if (d[o] && (d[o] !== 0xA5 || d[o + 1] !== 2 || d[o + 2] >= NENGF || d[o + 3] < 8 || d[o + 3] > PCOUNT || !d[o + 4] || !printable(d, o + 4, 12))) return "user record"; }
    return null;
  }
  if (id >= 1 && id <= 11) return null;                        // (SLOOP's objects: the firmware's own checks)
  return "id";
}
// a sample header as the firmware checks it at SMP_END (editor.c ed_smp_end): "FSMP", version 1, zones 1..16, the data's CRC
function sampleHeader(h, data) {
  const v = new DataView(h.buffer, h.byteOffset, h.byteLength);
  if (h.length !== 480 || v.getUint32(0, true) !== 0x504D5346 || v.getUint16(4, true) !== 1 || !h[6] || h[6] > 16) return 2;
  const len = v.getUint32(16, true);
  if (len > data.length) return 2;
  return crc32(data.subarray(0, len)) === v.getUint32(20, true) ? 0 : 3;
}

// the sound side, enough for the editor's sound page (js/sound.js): 4 tracks (3 synth + drums), DESC of ids 0..62 as
// the firmware answers them (labels, ranges, enums), the engine's 8 as E1..E8 0..127 (the drum track's first: KIT),
// 6 presets an engine, STATS (index 31 SHOW, 34 playing)
// scope 1 (params.c GP): fmt, min, max, def, label of the ids the Device tab shows
const GDESC = { 2: [8, 0, 2, 0, "CLICK"], 3: [0, -50, 50, 0, "TUNE"], 12: [8, 0, 1, 0, "OUT"], 13: [8, 0, 2, 0, "SYNC"], 24: [8, 0, 16, 10, "CH4"], 28: [1, 0, 127, 0, "DUCK"],
  33: [8, 0, 16, 1, "CH1"], 34: [8, 0, 16, 2, "CH2"], 35: [8, 0, 16, 3, "CH3"], 44: [0, 1, 12, 2, "BEND"], 4: [8, 0, 8, 1, "TIME"], 5: [1, 0, 120, 60, "REPEAT"], 6: [1, 0, 127, 70, "TONE"], 7: [1, 0, 127, 90, "LEVEL"],
  8: [1, 0, 127, 90, "SIZE"], 9: [1, 0, 127, 60, "DARK"], 10: [1, 0, 127, 40, "SPEED"], 11: [1, 0, 127, 60, "DEPTH"], 46: [8, 0, 1, 0, "DRMAP"], 48: [8, 0, 1, 0, "CLOCK"] };
const DESC0 = [[6,0,127,104,"LVL",""],[3,0,127,10,"ATK",""],[3,0,127,70,"DEC",""],[1,0,127,90,"SUS",""],[3,0,127,60,"REL",""],[2,-64,63,0,"FLT",""],[2,-64,63,0,"PIT",""],[2,-64,63,0,"SHP",""],[0,-64,63,0,"TRIM",""],[4,0,127,60,"RATE",""],[8,0,4,0,"WAVE","SIN/TRI/SAW/SQR/S&H"],[0,0,127,0,"PHS",""],[3,0,127,0,"FADE",""],[2,-64,63,0,"PIT",""],[2,-64,63,0,"FLT",""],[2,-64,63,0,"SHP",""],[1,0,127,0,"AMP",""],[8,0,15,0,"MODE",["OFF","UP","DN","UPDN","RND","ORD","REPEAT","DNUP","UP+8","CONV","DIVG","PINKY","THUMB","WALK","CHORD","PAT"]],[8,0,5,2,"RATE",["1/4","1/8","1/16","1/32","8T","16T"]],[0,1,4,1,"OCT",""],[1,1,127,64,"GATE",""],[14,0,100,0,"SWG",""],[1,0,127,127,"PROB",""],[8,0,2,0,"HOLD","OFF/ON/TGL"],[8,0,1,0,"ORD","NOTE/PLAY"],[10,0,11,0,"ROOT",""],[8,0,15,0,"SCL","CHR/MAJ/MIN/DOR/MIX/PEN"],[8,0,2,0,"QNT","OFF/SNAP/WHITE"],[7,-24,24,0,"TRN",""],[13,1,64,16,"LEN",""],[8,0,8,2,"DIV","1/4/1/8/1/16/1/32/8T/16T"],[14,0,100,0,"SWG",""],[1,1,127,64,"GATE",""],[1,0,127,0,"DST",""],[1,0,127,0,"CHO",""],[1,0,127,0,"DLY",""],[1,0,127,0,"REV",""],[8,0,3,0,"VCE","POLY/MONO/LEG/UNI"],[3,0,127,0,"GLD",""],[2,-64,63,0,"PAN",""],[8,0,1,0,"MUTE","OFF/ON"],[8,0,1,0,"GLMOD","RATE/TIME"],[8,0,2,0,"PRIO","LAST/LOW/HIGH"],[8,0,1,0,"ALLOC","ROT/REUSE"],[0,0,127,40,"DTUNE",""],[8,0,2,0,"SLCR","OFF/GATE/STUT"],[0,1,16,1,"PAT",""],[8,0,5,1,"RATE","1/8/1/16/1/32/8T/16T/32T"],[1,0,127,127,"DEPTH",""],[8,0,5,0,"CHORD","OFF/TRIAD/7TH/9TH/SUS4/POWER"],[15,-64,63,0,"FILT",""],[0,-60,60,0,"STRUM",""],[8,0,1,0,"VLEAD","OFF/ON"],[8,0,8,0,"INSRT","OFF/SOFT/HARD/FOLD/FUZZ/CRUSH"],[1,0,127,64,"INS","A"],[1,0,127,96,"INS","B"],[1,0,127,96,"INS","C"],[1,0,127,127,"MIX",""],[8,0,2,0,"TYPE","LP/BP/HP"],[8,0,1,0,"ESYNC","OFF/ON"],[8,0,10,0,"SYNC","OFF/4BAR/2BAR/1BAR/1/2/1/4"],[8,0,1,0,"TRIG","NOTE/FREE"],[8,0,1,0,"POL","BI/UNI"],[0,-8192,8191,2085,"AT",""]];
// engine 4 SAMPLE: E1 SET (two factory sets, then USR1..USR4); engine 6 FM6: E8 PTCH (F1..F8, B1..B27); the kits: USR, SYN
const enumD = (label, names) => ({ fmt: 8, min: 0, max: names.length - 1, def: 0, label, names });
const ENG_LABELS = ["WAVE", "SHAPE", "DETUNE", "SUB", "CUTOFF", "RESO", "ENV AMT", "DRIVE"];
const PHYS_INIT = 5;                                           // (the simulated unit's; a real one's is its own number)
let VINT = false;                                               // (makeMockDevice({ vint }): a unit with VINTAGE, id 96)
let D26 = null;                                                // (makeMockDevice({ d26 }): mock26.js, the engines of 2.6 as its firmware describes them)
const desc26 = (a, id) => (a ? { fmt: a[0], min: a[1], max: a[2], def: a[3], label: a[4], names: a[5] ? a[5].split("|") : [], unit: a[6] } : { fmt: 0, min: 0, max: 0, def: 0, label: "--", names: [] });
const descOf = (t, id, eng) => {
  if (VINT && id === 96) return { fmt: 0, min: 0, max: 10, def: 0, label: "VINTAGE", names: [] };
  if (D26 && t !== 3) return desc26(D26.ENG26[eng][3][id] || (id < PE0 && D26.BASE26[id]), id);
  const en = t === 3 ? "" : ENGS[eng];                        // (the engine of the track, by name: its labels are its own)
  if (en === "SAMPLE" && id === PE0) return enumD("SET", ["PIANO", "STRINGS", "USR1", "USR2", "USR3", "USR4"]);
  if (en === "FM6" && id === PE0 + 7) return enumD("PTCH", [...Array.from({ length: 8 }, (_, i) => "F" + (i + 1)), ...Array.from({ length: 27 }, (_, i) => "B" + (i + 1))]);
  if (id < PE0) { const [fmt, min, max, def, label, n] = DESC0[id]; const names = Array.isArray(n) ? n.slice() : n ? n.split("/") : []; while (fmt === 8 && names.length < max - min + 1) names.push("V" + names.length); return { fmt, min, max, def, label, names }; }
  if (t === 3 && id === PE0) return enumD("KIT", [...Array.from({ length: 10 }, (_, i) => "KIT " + i), "USR1", "USR2", "USR3", "USR4", "USR3+4", "SYN1", "SYN2", "SYN3", "SYN4"]);
  const lb = (ENGINE_LABELS[en] || ENG_LABELS)[(id - PE0) % 8];   // (a real unit says its own: gr-labels.js; "-" = not used by this engine: no label)
  return { fmt: 1, min: 0, max: 127, def: 64, label: lb === "-" ? "" : lb, names: [] };
};
const v14 = (v) => { const x = Math.max(0, Math.min(16383, v + 8192));   // (ed_v clamps)
  return [x & 127, x >> 7]; };
const str = (t) => [...Array.from(t, (c) => c.charCodeAt(0)), 0];
function soundSide(dev) {
  const NP = D26 ? (VINT ? 97 : 96) : PCOUNT, list = (e) => D26.ENG26[e][1].split("|");
  const fresh = (t) => ({ engine: t === 3 ? (D26 ? ENGS.length : 12) : t && D26 ? [0, 2, 12][t] : t, preset: 0, p: Array.from({ length: t === 3 ? PCOUNT : NP }, (_, i) => descOf(t, i, [0, 2, 12][t]).def) });
  dev.trk = [0, 1, 2, 3].map(fresh); dev.sel = 0;
  return (cmd, r, a, reply) => {
    const T = dev.trk;
    if ((cmd === 2 || cmd === 3 || cmd === 5) && a[0] === 1) {   // (scope 1: SLOOP's globals, the Device tab's live values)
      const G = GDESC[a[1]]; if (!G) return true;
      if (cmd === 5) { reply(5, [1, a[1], G[0], ...v14(G[1]), ...v14(G[2]), ...v14(G[3]), ...str(G[4]), 0]); return true; }
      if (cmd === 3 && a.length >= 4) dev.g[a[1]] = Math.max(G[1], Math.min(G[2], (a[2] | (a[3] << 7)) - 8192));
      reply(cmd, [1, a[1], ...v14(dev.g[a[1]] ?? G[3])]); return true;
    }
    switch (cmd) {
      case 27: if (a.length && a[0] < 4) dev.sel = a[0]; reply(27, [dev.sel, 4, ...T.flatMap((x) => [x.engine, x.preset, ...v14(x.p[0]), 0, 0]), 0]); return true;
      case 29: { const x = T[a[0]]; if (!x) return true; reply(29, [a[0], x.engine, x.preset, ...x.p.flatMap(v14)]); return true; }
      case 31: {
        const x = T[a[0]], id = a[1]; if (!x || id >= x.p.length) return true;
        if (a.length >= 4) { const d = descOf(a[0], id, x.engine), v = (a[2] | (a[3] << 7)) - 8192; x.p[id] = Math.max(d.min, Math.min(d.max, v)); }
        reply(31, [a[0], id, ...v14(x.p[id])]); return true;
      }
      case 8: {
        const x = T[dev.sel]; if (a[0] >= ENGS.length || ENGS[a[0]] === "-" || dev.sel === 3) return true;
        if (D26 && ENGS[a[0]] === "J-B3" && a[1] >= 9 && a[1] <= 15) a = [ENGS.indexOf("J-FISA"), a[1] - 9];   // (2.5's combos: the unit plays J-FISA's)
        const keep = [0, 39, 40, 25, 26, 27, 28, 29, 30, 31, 32, 49, 50, 51, 52].map((i) => [i, x.p[i]]);
        x.engine = a[0]; x.preset = Math.min(a[1], D26 ? list(a[0]).length - 1 : 5);
        if (D26) { x.p = x.p.map((_, i) => descOf(0, i, x.engine).def); const v = D26.ENG26[x.engine][4][x.preset]; for (let i = 0; i < v.length; i += 2) x.p[v[i]] = v[i + 1]; }
        else x.p = x.p.map((_, i) => (i >= PE0 ? (x.engine * 7 + x.preset * 11 + i) % 128 : descOf(dev.sel, i).def));
        for (const [i, v] of keep) x.p[i] = v;
        reply(8, [x.engine, x.preset]); return true;
      }
      case 5: { const d = descOf(dev.sel, a[1], T[dev.sel].engine); reply(5, [a[0], a[1], d.fmt, ...v14(d.min), ...v14(d.max), ...v14(d.def), ...str(d.label), ...str(d.unit || ""), ...d.names.flatMap(str)]); return true; }
      case 10: if (a[0] >= ENGS.length) return true;            // (editor.c ED_NAMES: no answer past the engines, so none for the drums)
        if (D26) { const E = D26.ENG26[a[0]], l = E ? list(a[0]) : []; reply(10, [a[0], l.length, ...l.flatMap(str), ...(E ? E[2] : ["", ""]).flatMap(str)]); return true; }
        reply(10, [a[0], 6, ...Array.from({ length: 6 }, (_, i) => str((dev.presets && dev.presets[a[0]] || [])[i] || `E${a[0]} PRESET ${i + 1}`)).flat(), ...str("OSC"), ...str("FLT")]); return true;
      case 101: {                                                  // (TRACK_PUT: 96 values as they are; 72 and a byte 1, a sound of before: here its values, the engine's own at their first)
        const x = T[a[0]]; if (!D26 || !x || a[0] === 3 || !D26.ENG26[a[1]]) return !D26 ? false : (reply(101, [a[0], 1]), true);
        const n = (a.length - 3) >> 1, d = (i) => descOf(0, i, a[1]);
        x.engine = a[1]; x.preset = a[2]; x.p = x.p.map((_, i) => (i < n ? (a[3 + 2 * i] | (a[4 + 2 * i] << 7)) - 8192 : d(i).def));
        reply(101, [a[0], 0]); return true;
      }
      case 96: { const v = new Array(35).fill(0); v[31] = dev.show ? 1 : 0; v[34] = dev.playing ? 1 : 0; reply(96, [1, 35, ...v.flatMap((x) => u35enc(x))]); return true; }
      default: return false;
    }
  };
}

// -> {send(bytes), onmessage}: a MIDI port pair in one object
export function makeMockDevice(opts = {}) {
  VINT = !!(opts.d26 && opts.vint);
  D26 = opts.d26 && opts.d27 ? { ...opts.d26, ENG26: opts.d26.ENG26.map((x) => (x && /^(CHIP|OPS4)$/.test(x[0]) ? null : x && XPK[x[0]] ? [...x.slice(0, 3), { ...Object.fromEntries(XPK[x[0]].flatMap(([k, , min, max, def, y, ymax]) => [[72 + k, [0, min, max, def, "X" + k, "", ""]], ...(y === undefined ? [] : [[72 + y, [0, 0, ymax, 0, "X" + y, "", ""]]])])), ...x[3] }, ...x.slice(4)] : x)) } : opts.d26 || null; NENGF = D26 ? D26.ENG26.length : 26;
  ENGS = D26 ? D26.ENG26.map((x) => (x ? x[0] : "-")) : opts.engines === "all" ? ENGINE_NAMES.slice(0, NENGF) : DEMO_ENGS;   // (2.0: no REZO, the 2.1 prototype; LNP_CUERPO 0)
  const objs = opts.objects || demoObjects(opts.board, opts.u2, opts.s3);
  if (opts.vel && !objs.has(97)) objs.set(97, encodeVel(Array.from({ length: (opts.nengines || (opts.engines === "all" || D26 ? NENGF : 27)) + 1 }, (_, i) => ({ curve: i % 5, min: 1 + i, max: 127 }))));   // (2.0: GLO > VELO)
  if (opts.kits) { if (!objs.has(KITS.OBJ)) objs.set(KITS.OBJ, new Uint8Array(0)); if (!objs.has(TUNES.OBJ)) objs.set(TUNES.OBJ, tuneBytes([])); }   // (2.5)
  // (2.5, lnp_dtw_tidy) every write of the settings frees the rows no stored bank names
  const tidy = () => {
    const rows = tuneRows(objs.get(TUNES.OBJ)), L = SONG_LAY[5], named = new Set();
    for (const id of [41, 42]) for (let o = 0, d = objs.get(id); d && o + L.size <= d.length; o += L.size) {
      const f = { kit: d[o + SONG5.dkit], row: d[o + TUNES.ROW], sig: d[o + TUNES.SIG] };
      if (d[o] === LNP.USED && d[o + 1] === 5 && tuningAt(f, rows)) named.add(f.row - 1);
    }
    objs.set(TUNES.OBJ, tuneBytes(rows.map((x, r) => (named.has(r) ? x : null))));
  };
  if (opts.kits === "demo") {                                  // (?demo&fw=2.5: two user kits, song 1 on K3 with a tuning of its own, song 2 on K1)
    const kit = (name, from) => { const r = new Uint8Array(KITS.REC); r.set([KITS.USED, from, 1]); for (let i = 0; i < name.length; i++) r[4 + i] = name.charCodeAt(i); for (let i = 0; i < 16; i++) r[12 + i * 3] = from; return r; };
    objs.set(KITS.OBJ, kitBytes(Array.from({ length: KITS.N }, (_, i) => (i === 0 ? kit("BOOMY", 6) : i === 2 ? kit("909MIX", 1) : null))));
    const b = objs.get(41), L = SONG_LAY[5].size, v = new Array(16).fill(0); v[0] = 3;
    b[SONG5.dkit] = KITS.K0 + 2; b[TUNES.ROW] = 1; b[TUNES.SIG] = tuneSig(KITS.K0 + 2, v); b[L + SONG5.dkit] = KITS.K0;
    objs.set(TUNES.OBJ, tuneBytes([{ kit: KITS.K0 + 2, v }]));
  }
  const dev = { presets: opts.presets, objs, set54: opts.set54 ?? 127, playing: false, writes: 0, order: [], onmessage: null, put: null, log: [], g: { 2: 0, 3: 0, 12: 0, 13: 0, 24: 10, 28: 0, 33: 1, 34: 2, 35: 3, 44: 2, 46: 0, 48: 0 } };
  const reply = (cmd, args) => setTimeout(() => dev.onmessage && dev.onmessage(Uint8Array.from(frame(cmd, args))), opts.latency ?? 2);
  const sound = soundSide(dev);
  dev.send = (bytes) => {
    const f = unframe(bytes);
    if (!f) return;
    if (sound(f.cmd, null, f.a, reply)) { dev.log.push(f.cmd); return; }
    const r = new Reader(f.a);
    dev.log.push(f.cmd);
    switch (f.cmd) {
      case CMD.INFO: {
        const s = (t) => [...Array.from(t, (c) => c.charCodeAt(0)), 0];
        reply(CMD.INFO, [...s("FELUCCA SLOOP 2.8.5"), ENGS.length, PCOUNT, 45, 64, PE0, ...ENGS.flatMap(s), 4, 12,
          ...(opts.legacy ? [] : [opts.lnp ?? (opts.s3 >= 5 ? 2 : 1), opts.s3 >= 4 ? opts.s3 : opts.s3 ? 3 : LNP.VER, 3, ...(opts.board != null || D26 ? [opts.board || 0] : []), ...(D26 ? [opts.d27 ? 27 : 26] : [])])]);
        return;
      }
      case 103: if (opts.sv) reply(103, [1, Object.keys(opts.sv).length, ...Object.entries(opts.sv).flatMap(([e, v]) => [...str(e), v])]); return;   // (after 2.7: each engine's sound version)
      case 102: {                                                  // (2.5, editor_lang.c: the loaded language)
        if (!opts.kits) return;
        const n7 = (v, n) => Array.from({ length: n }, (_, i) => Math.floor(v / 2 ** (7 * i)) & 127), L = dev.lang ??= { file: null, on: false, at: 0, buf: null, texts: 0xB25E848C, bad: false }, op = f.a[0], stop = dev.playing ? 3 : dev.show ? 6 : 0;
        const u32 = (o) => new DataView(L.file.buffer).getUint32(o, true);
        if (op === 0) { reply(102, [0, L.file ? 1 : L.bad ? 2 : 0, L.on ? 1 : 0, 32, ...n7(L.texts, 5), ...(L.file ? [...L.file.subarray(24, 28).filter((c) => c), 0, ...n7(L.file.length, 3), ...n7(u32(12), 5), ...n7(u32(60), 5)] : [])]); return; }
        if (op === 2) {
          const off = f.a[1] | (f.a[2] << 7) | (f.a[3] << 14), d = unpack7(f.a.slice(4)), rc = stop || (!L.at || off !== L.at ? 5 : off + d.length > 32768 ? 1 : 0);
          L.at = 0; if (!rc) { L.buf.set(d, off); L.at = off + d.length; }
          if (dev.langDrop && dev.langDrop-- === 1) return;          // (a test: this reply is lost)
          reply(102, [2, ...f.a.slice(1, 4), rc]); return;
        }
        let rc = stop;
        if (!rc && (op === 1 || op === 4)) { L.file = null; L.on = L.bad = false; L.at = op === 1 ? 256 : 0; L.buf = new Uint8Array(32768); }
        else if (!rc && op === 3) {
          if (!L.at) rc = 5;
          else {
            L.buf.set(unpack7(f.a.slice(1)), 0); const b = L.buf.slice(0, L.at), v = new DataView(b.buffer); L.at = 0;
            rc = v.getUint32(0, true) !== 0x474E4C4C || v.getUint32(8, true) !== b.length ? 8 : v.getUint32(12, true) !== crc32(b.subarray(64)) ? 7 : 0;
            if (!rc) { L.file = b; L.on = true; }
          }
        } else if (rc) L.at = 0;
        reply(102, [op, rc]); return;
      }
      case CMD.PING: reply(CMD.PING, [0]); return;
      case 69: dev.fm6put = (dev.fm6put || 0) + 1; reply(69, [f.a[0], f.a[1], f.a.length === 130 ? 0 : 1]); return;   // (FM6_PUT; the bank goes by BK_PUT)
      case CMD.SMP_BEGIN: case CMD.SMP_ERASE: {
        const k = r.b();
        if (k >= 3 || (opts.board === 1 && k >= (opts.s3 ? 2 : 1))) return;      // (SMK: USR1 only; USR4: the songs' flash; no reply, as the firmware)
        const rc = dev.playing ? 3 : dev.show ? 6 : 0;
        if (!rc) { objs.set(32 + k, new Uint8Array(0)); dev.smp = f.cmd === CMD.SMP_BEGIN ? { k, data: new Uint8Array(0x14000 - 512).fill(0xFF), max: 0 } : null; }
        reply(f.cmd, [k, rc]); return;
      }
      case CMD.SMP_INFO: {                                         // (with Core's capacity bytes: FM-1 80/80/76/0, SMK 80/0/0/0)
        const caps = opts.board === 1 ? [80, opts.s3 ? 76 : 0, 0, 0] : [80, 80, 76, 0], s = (t) => [...Array.from(t, (c) => c.charCodeAt(0) & 127), 0];
        const per = [0, 1, 2, 3].flatMap((k) => {
          const o = objs.get(32 + k);
          if (!o || o.length < 512 || !caps[k]) return [0, 0, 0];
          const v = new DataView(o.buffer, o.byteOffset, o.byteLength);
          return [o[6], ...s(String.fromCharCode(...o.subarray(8, 16)).replace(/\0+$/, "")), Math.ceil(v.getUint32(16, true) / 1024)];
        });
        reply(CMD.SMP_INFO, [4, 80, ...per, ...(opts.oldSmpInfo ? [] : caps)]); return;
      }
      case CMD.SMP_WRITE: {
        const k = r.b(), a1 = r.b(), a2 = r.b(), a3 = r.b(), off = a1 | (a2 << 7) | (a3 << 14), data = unpack7(f.a.slice(r.i));
        const len = (opts.board !== 1 && k === 2) || (opts.board === 1 && k === 1) ? 0x13000 : 0x14000;   // (0.9 SMP_USER_LEN: the FM-1's USR3 4 KiB shorter)
        const rc = off < 512 || (off & 255) || !data.length || off + data.length > len ? 1 : !dev.smp || dev.smp.k !== k ? 4 : dev.playing || dev.show ? (dev.smp = null, 4) : 0;
        if (!rc) { dev.smp.data.set(data, off - 512); dev.smp.max = Math.max(dev.smp.max, off - 512 + data.length); }
        reply(CMD.SMP_WRITE, [k, a1, a2, a3, rc]); return;
      }
      case CMD.SMP_END: {
        const k = r.b(), hdr = unpack7(f.a.slice(r.i));
        if (!dev.smp || dev.smp.k !== k || dev.playing || dev.show) { dev.smp = null; reply(CMD.SMP_END, [k, 6]); return; }
        const rc = sampleHeader(hdr, dev.smp.data);
        if (!rc) {
          const len = new DataView(hdr.buffer, hdr.byteOffset).getUint32(16, true), o = new Uint8Array(512 + len).fill(0xFF);
          o.set(hdr); o.set(dev.smp.data.subarray(0, len), 512); objs.set(32 + k, o); dev.writes++;
        }
        dev.smp = null; reply(CMD.SMP_END, [k, rc]); return;
      }
      case CMD.BK_LIST: {
        const ids = [...objs.keys()].sort((a, b) => a - b);
        reply(CMD.BK_LIST, [0, ids.length, ...ids.flatMap((id) => [id, ...u35enc(objs.get(id).length), ...u35enc(crc32(objs.get(id)))])]);
        return;
      }
      case CMD.BK_GET: {
        const id = r.b(), off = u35dec(r), n = r.b() | (r.b() << 7), d = objs.get(id);
        if (!d || off + n > d.length) { reply(CMD.BK_GET, [id, 1, ...u35enc(off), n & 127, n >> 7]); return; }
        reply(CMD.BK_GET, [id, 0, ...u35enc(off), n & 127, n >> 7, ...pack7(d.subarray(off, off + n))]);
        return;
      }
      case CMD.BK_PUT: {
        const op = r.b(), id = r.b(), ok = (rc) => reply(CMD.BK_PUT, [op, id, rc]);
        if (op === 0) {
          if (!(id === LNP.OBJ_SETLIST || (id >= LNP.OBJ_SONG0 && id < LNP.OBJ_SONG0 + (opts.s3 >= 4 ? 2 : opts.s3 ? 7 : LNP.BANKS)) || ((id >= 1 && id <= 11 || id === 50 || id === 51 || (opts.s3 >= 4 && id === 96) || (opts.vel && id === 97) || (opts.kits && (id === KITS.OBJ || id === TUNES.OBJ)) || (opts.u2 && id >= 52 && id < (opts.s3 >= 4 ? (opts.board === 1 ? 69 : 65) : opts.s3 ? 64 : 62))) && !(opts.noIds || []).includes(id)))) { ok(5); return; }
          if (dev.show) { ok(6); return; }
          if (id >= 52 && id < 64 && !objs.has(id)) { ok(5); return; }
          const len = u35dec(r), crc = u35dec(r);
          dev.put = { id, len, crc, buf: new Uint8Array(len), pos: 0 };
          ok(0); return;
        }
        if (!dev.put || dev.put.id !== id) { ok(5); return; }
        if (op === 1) {
          const off = u35dec(r), data = unpack7(f.a.slice(r.i));
          if (off !== dev.put.pos || off + data.length > dev.put.len) { ok(1); return; }
          dev.put.buf.set(data, off); dev.put.pos += data.length; ok(0); return;
        }
        if (op === 2) {
          const p = dev.put;
          if (dev.playing) { ok(3); return; }
          if (dev.show) { ok(6); return; }
          dev.put = null;
          if (p.pos !== p.len || crc32(p.buf) !== p.crc) { ok(2); return; }
          // (QW-26-22) a factory preset of an engine this firmware lacks, in any bank of the object: PHYS INIT (lnp_bk_gone_songs)
          if (opts.s3 >= 5 && id >= LNP.OBJ_SONG0 && id < LNP.OBJ_SONG0 + 2) for (let i = 0; i < SONG_LAY[5].perBank; i++) {
            const L = SONG_LAY[5], F = SONG5, c = p.buf.subarray(i * L.size, (i + 1) * L.size); if (c[0] !== LNP.USED || c[OFF.song.ver] !== 5) continue;
            for (let n = 0; n < F.NPL; n++) { const q = F.place + n * F.PL; if ((c[q] & 3) === 1 && !(c[q + 2] & 128) && c[q + 2] >= NENGF) { c[q + 1] = PHYS_INIT; c[q + 2] = 10; } }
          }
          const why = opts.u2 && (id === 6 || id === 7 || (id >= 2 && id <= 5)) ? "1.0: SLOOP's" : validObject(id, p.buf, opts.s3, opts.kindX || (opts.d27 ? 27 : !!D26)) || (opts.panel5 && id === 1 && p.buf.length >= 20 && p.buf[16] === 0x36 && p.buf[17] === 0x4E ? "1.4.1 FM-1: panel PAN6" : null) || (id === LNP.OBJ_SETLIST && p.buf[3826] > dev.set54 ? "rmt[54]" : null);   // (Core 1.4.2: settings_restore of a 1.4.1 FM-1 wants PAN5)
          if (why) { dev.lastRefusal = why; ok(2); return; }
          let buf = p.buf;
          // (contract v2: the 2.0 unit converts nothing at power-on; a v4 bank sent stays v4, a song becomes v5 when saved on the unit)
          objs.set(id, buf); dev.writes++; dev.order.push(id); if (opts.kits && [1, 9, 10, KITS.OBJ, TUNES.OBJ].includes(id)) tidy(); ok(0); return;
        }
        dev.put = null; ok(0); return;
      }
      default: return;                       // (other commands: no reply, as the firmware does for unknown ones)
    }
  };
  return dev;
}
