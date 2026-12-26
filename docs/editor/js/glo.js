// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor: the unit's own settings, the GLO pages (Jim 2026-12-16: "the editor does everything the device does,
// the global parameters too"). Three ways in, each the one the firmware already has:
//  - live: SLOOP's global values (song.g[G_*]) with GET / SET scope 1 (editor.c ED_GET/ED_SET). The FM-1 keeps them
//    itself (project.c sections_flush: SYNC, OUT, the channels, BEND, DR MAP, CLOCK OUT into the settings; CLICK, TUNE,
//    DUCK with the working project), exactly as when its knob turns them.
//  - BK object 1, the settings (persist_t): LIGHTS, LOWCUT, USB in its lights word (panel.c lights_from_word), read,
//    changed bit by bit and written back whole (editor.c ed_bk_commit -> settings_restore: applied at once).
//  - BK object 40, the setlist object (lnp_setobj_t): KNOBS, TIPS, TAP, the PUNCH effect, the remote's map and the
//    SMK-37's < >, MODE and pads mode; sent with the songs (Send). Only the bits shown here change.
// GLO > VELO (the curves per engine) lives in the settings' side record: no object reaches it yet (asked of Core).

import { v14enc, v14dec } from "./proto.js?v=f7d56fa0";

// ------------------------------------------------------------------ live ---
// G_* ids (core.h), what GLO shows (params.c GP, lnp_pages.c), the values' names
const MCH = ["OFF", ...Array.from({ length: 16 }, (_, i) => String(i + 1))];
export const G = { CLICK: 2, TUNE: 3, OUT: 12, SYNC: 13, DRCH: 24, DUCK: 28, CH1: 33, CH2: 34, CH3: 35, BEND: 44, DRMAP: 46, CLKOUT: 48 };
export const LIVE = [
  { id: G.CLICK, page: "clock", label: "CLICK", names: ["OFF", "REC", "ON"] },
  { id: G.TUNE, page: "clock", label: "TUNE", min: -50, max: 50, unit: "ct" },
  { id: G.SYNC, page: "clock", label: "SYNC", names: ["INT", "USB", "TRS"] },
  { id: G.CLKOUT, page: "clock", label: "CLOCK OUT", names: ["OFF", "OUT"] },
  { id: G.DUCK, page: "play", label: "DUCK", min: 0, max: 127, fmt: 1 },
  { id: G.OUT, page: "midi", label: "OUT", names: ["KEYS", "SEQ"] },
  { id: G.BEND, page: "midi", label: "BEND", min: 1, max: 12, unit: "st" },
  { id: G.DRMAP, page: "midi", label: "DR MAP", names: ["GM", "1-16"] },
  { id: 4, page: "dly", label: "TIME", names: ["1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/8D", "1/16D", "1/4D"] },
  { id: 5, page: "dly", label: "REPEAT", min: 0, max: 120, fmt: 1 },
  { id: 6, page: "dly", label: "TONE", min: 0, max: 127, fmt: 1 },
  { id: 7, page: "dly", label: "LEVEL", min: 0, max: 127, fmt: 1 },
  { id: 8, page: "rev", label: "SIZE", min: 0, max: 127, fmt: 1 },
  { id: 9, page: "rev", label: "DARK", min: 0, max: 127, fmt: 1 },
  { id: 10, page: "rev", label: "SPEED", min: 0, max: 127, fmt: 4 },
  { id: 11, page: "rev", label: "DEPTH", min: 0, max: 127, fmt: 1 },
  { id: G.CH1, page: "tch", label: "T1", label20: "PLAYER 1", names: MCH },
  { id: G.CH2, page: "tch", label: "T2", label20: "PLAYER 2", names: MCH },
  { id: G.CH3, page: "tch", label: "T3", label20: "PLAYER 3", names: MCH },
  { id: G.DRCH, page: "tch", label: "DRUMS", names: MCH },
];
const lo = (d) => (d.names ? 0 : d.min), hi = (d) => (d.names ? d.names.length - 1 : d.max);
export const clampLive = (d, v) => Math.max(lo(d), Math.min(hi(d), Math.round(+v || 0)));

// the values now (GET scope 1, id) -> {id: value}
export async function readLive(rq, defs = LIVE) {
  const out = {};
  for (const d of defs) { const a = await rq([2, [1, d.id]], { timeout: 800, retries: 1 }); out[d.id] = v14dec(a[2], a[3]); }
  return out;
}
// one value (SET scope 1): -> the value the unit took (it clamps)
export async function writeLive(rq, d, v) {
  const a = await rq([3, [1, d.id, ...v14enc(clampLive(d, v))]], { timeout: 800, retries: 1 });
  return v14dec(a[2], a[3]);
}
// the 4 players' (3 sound players + the drums) channels never on PLAY's, CONTROL's or PEDAL's (lnp_rmt.c lnp_knob_tch skips them, LNP_CH_FREE): the
// channels those three take, 1..16, from the setlist object's decoded midi (format.js decodeMidi)
export function takenChannels(m) {
  if (!m || !m.ok) return new Set();
  const p = m.play >= 2 ? m.play - 1 : 0, c = m.ctrl === 1 ? p : m.ctrl ? m.ctrl - 1 : 0, d = m.pedal === 1 ? c : m.pedal ? m.pedal - 1 : 0;
  return new Set([p, c, d].filter((x) => x >= 1 && x <= 16));
}

// ------------------------------------------------------- object 1 (settings) ---
// persist_t: magic, palette, lowcut, zoom (u32 each), panel, the song order, then the lights word at 84 (88 B on the
// FM-1; the SMK-37's wheels after it, 104 B). lights word: bits 0-3 LIGHTS (OFF LOW MID HIGH), 11 USB FULL, 12-13 SYNC
// (live above: not touched here), the rest SLOOP's menu (kept)
export const SET1 = { LOWCUT: 8, LIGHTS: 84, MIN: 88 };
export const LIGHTS = ["OFF", "LOW", "MID", "HIGH"];
export function decodeSettings(b) {
  if (!b || b.length < SET1.MIN) return null;
  const v = new DataView(b.buffer, b.byteOffset, b.byteLength), w = v.getUint32(SET1.LIGHTS, true);
  return { lights: (w & 15) < 4 ? w & 15 : 0, lowcut: v.getUint32(SET1.LOWCUT, true) ? 1 : 0, usb: (w >> 11) & 1 };
}
export function encodeSettings(b, s) {
  const o = Uint8Array.from(b), v = new DataView(o.buffer);
  let w = v.getUint32(SET1.LIGHTS, true);
  w = (w & ~15 & ~(1 << 11)) | (s.lights & 3) | ((s.usb & 1) << 11);
  v.setUint32(SET1.LIGHTS, w >>> 0, true);
  v.setUint32(SET1.LOWCUT, s.lowcut ? 1 : 0, true);
  return o;
}

// ------------------------------------------------- object 40 (the set's bits) ---
// offsets in lnp_setobj_t (format.js LNP.SETOBJ): rsv[0] at 5, rsv[2] at 7, ext at 3764, rmt at 3772
const RSV0 = 5, RSV2 = 7, EXT = 3764, RMT = 3772;
const R0_TIPOFF = 2, R0_GDONE = 4, R0_TAP8 = 0x20, R0_MK = 0x80;
const r0up = (r) => (r & R0_MK ? r : r | R0_MK | R0_GDONE);   // (lnp_song.c LNP_R0_UP: a set from before 1.0, marked)
export const KNOBS = ["ABS", "REL64", "REL2C"];
export const LR = ["AUTO", "SONGS", "PAGES", "OFF"];
export const MODE = ["SYNTH", "CONTROL"];
export const PADS = ["STAGE", "PLAY", "SOUNDS", "SONG+TRACKS", "ENGINE"];   // (2.0: SOUNDS = pad p is place p; STAGE and SONG+TRACKS: the 4 pads are SOUND-, SOUND+, STOP, DRUMS)
export const PUNCH = ["LOOP 4", "LOOP 8", "LOOP 16", "LOOP 32", "STUTTER", "REVERSE", "STOP", "HALF", "LOW", "HIGH", "PHONE",
  "CRUSH", "ALIAS", "GATE", "ECHO", "WOBBLE", "KILL LOW", "KILL MID", "KILL HIGH", "REWIND", "OCT UP", "FLANGER", "AUTO-PAN",
  "FREEZE", "LOOP 8T", "MONO", "FADE OUT"];                  // (punch.c PUNCH_NAME: the order is the stored number)
const hasRmt = (o) => o.length >= RMT + 56 && o[RMT] === 0x7E;
// the values as the unit reads them (lnp_song.c lnp_set_read, lnp_rmt.c lnp_rmt_get); null where the object has none
export function decodeUnitBits(o) {
  const r0 = o[RSV0], marked = !!(r0 & R0_MK), pf = (o[RSV2] >> 2) & 31;
  return {
    tips: marked ? (r0 & R0_TIPOFF ? 0 : 1) : 1,
    tap8: r0 & R0_TAP8 ? 1 : 0,
    lr: (r0 >> 3) & 3,
    punch: pf < PUNCH.length ? pf : 4,                      // (none stored: STUTTER)
    knobs: hasRmt(o) ? Math.min(o[RMT + 2], 2) : null,
    mode: hasRmt(o) ? (o[RMT + 54] >> 2) & 1 : null,
    pads: (o[EXT + 6] & 0xF8) === 0xA0 && (o[EXT + 6] & 7) < 5 ? o[EXT + 6] & 7 : 0,
  };
}
// write one value into the object's bytes (o: the decoded setlist's raw, changed in place)
export function setUnitBit(o, key, v) {
  if (key === "tips") o[RSV0] = (r0up(o[RSV0]) & ~R0_TIPOFF) | (v ? 0 : R0_TIPOFF);
  else if (key === "tap8") o[RSV0] = (o[RSV0] & ~R0_TAP8) | (v ? R0_TAP8 : 0);
  else if (key === "lr") o[RSV0] = (o[RSV0] & ~0x18) | ((v & 3) << 3);
  else if (key === "punch") o[RSV2] = (o[RSV2] & 0x83) | ((Math.min(v, PUNCH.length - 1) & 31) << 2);
  else if (key === "knobs" && hasRmt(o)) o[RMT + 2] = Math.max(0, Math.min(2, v));
  else if (key === "mode" && hasRmt(o)) o[RMT + 54] = (o[RMT + 54] & ~4) | (v ? 4 : 0);
  else if (key === "pads") o[EXT + 6] = 0xA0 | (v & 7);
  else return false;
  return true;
}

// the remote's map (GLO > REMOTE): 25 controls, each a code (0..127 CC, 0x81..0xFF NOTE 1..127, 0x80 none) and a
// channel (0 SAME = CONTROL's, 1..16)
// (2.0: SEL = previous/next sound, ALGO = tempo; the names are the unit's buttons)
export const RCN = ["FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+",
  "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4", "PAGES", "LEVELS", "ALGO", "FILTER", "SPACE", "DUST", "PUNCH"];
const RDEF = [116, 117, 118, 119, 86, 87, 88, 3, 9, 14, 15];
export const remoteDefault = (i) => (i < 14 ? 102 + i : RDEF[i - 14]);
export function decodeRemote(o) {
  if (!hasRmt(o)) return null;
  return RCN.map((name, i) => ({ name, code: o[RMT + 3 + i], ch: o[RMT + 28 + i] <= 16 ? o[RMT + 28 + i] : 0 }));
}
export function setRemote(o, i, code, ch) {
  if (!hasRmt(o)) return false;
  o[RMT + 3 + i] = code & 255; o[RMT + 28 + i] = Math.max(0, Math.min(16, ch));
  return true;
}
export const remoteLabel = (c) => (c === 0x80 ? "OFF" : c < 128 ? `CC ${c}` : `NOTE ${c - 128}`);
// two controls on the same code and channel: only one acts (the unit's ISR takes the first)
export function remoteClashes(rows) {
  const seen = new Map(), bad = new Set();
  rows.forEach((r, i) => { if (r.code === 0x80) return; const k = `${r.code}/${r.ch}`; if (seen.has(k)) { bad.add(i); bad.add(seen.get(k)); } else seen.set(k, i); });
  return bad;
}

// ------------------------------------------------------ object 97 (VELO) ---
// (Core 1, 2.0) GLO > VELO: 0x76, n, then n triples CURVE MIN MAX (the engines in the unit's order, the last one the
// drums), then a sum (s = 0x5A; s = (s * 31 + b) & 255 over every byte before it). Applied at once, kept with the
// settings; rc 2 if any part is off. A unit without it answers rc 5 at the begin (and does not list it)
export const VEL_ID = 97, VEL_MK = 0x76;
export const VCURVE = ["LINEAR", "SOFT", "HARD", "S", "FIXED"];
const velSum = (b, n) => { let s = 0x5A; for (let i = 0; i < n; i++) s = (s * 31 + b[i]) & 255; return s; };
export function decodeVel(b) {
  if (!b || b.length < 6 || b[0] !== VEL_MK || b.length !== 3 * b[1] + 3 || velSum(b, b.length - 1) !== b[b.length - 1]) return null;
  return Array.from({ length: b[1] }, (_, i) => ({ curve: Math.min(b[2 + 3 * i], 4), min: b[3 + 3 * i], max: b[4 + 3 * i] }));
}
export function encodeVel(rows) {
  const n = rows.length, o = new Uint8Array(3 * n + 3);
  o[0] = VEL_MK; o[1] = n;
  rows.forEach((r, i) => { o[2 + 3 * i] = Math.max(0, Math.min(4, r.curve)); o[3 + 3 * i] = Math.max(1, Math.min(127, r.min)); o[4 + 3 * i] = Math.max(1, Math.min(127, r.max)); });
  o[3 * n + 2] = velSum(o, 3 * n + 2);
  return o;
}
