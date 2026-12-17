// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF Companion, package 1 PERFORM: the phone plays the FM-1's performance controls through what the firmware
// already listens to (0 bytes of firmware): FILTER, SPACE, DUST on the MIDI remote's direct codes (factory CC 3, 9, 14
// on CONTROL's channel), PUNCH and DROP held, LATCH / MUTE / END tapped, on the pedal map (PEDAL's channel). Both maps
// are the FM-1's own, read from its setlist object, so a LEARNed map works the same. Nothing here saves anything:
// it is interpretive, allowed in SHOW (Jim: in SHOW nothing is destructive).
import { LNP } from "#core/format.js";

const OFF = 0x80;
const RC = { FILTER: 21, SPACE: 22, DUST: 23 };                       // lnp_rmt.c LNP_RCN order
const RC_DEF = { 21: 3, 22: 9, 23: 14 };
const PA = { SNDM: 6, SNDP: 7, LATCH: 8, MUTE: 9, PUNCH: 10, END: 11, DROP: 12, STOP: 13 };   // format.js PED_ACTION order (lnp_song.c); 2.0: MUTE = the drums, STOP = STOP ▶

// the channels as lnp_rmt_get / lnp_rmt_sync make them (1..16; 0 none)
export function mapFrom(setobj) {
  const o = setobj.raw, R = LNP.SETOBJ.rmt;
  const ok = o && o.length >= LNP.SETOBJ.sizeRmt && o[R] === 0x7E && o[R + 1] <= 17 && o[R + 2] <= 2;
  const r = (i) => o[R + i];
  const playSet = ok && r(53) >= 1 && r(53) <= 17 ? r(53) : 2, play = playSet >= 2 ? playSet - 1 : 0;
  const rctl = ok ? r(1) : 1, ctrl = rctl === 1 ? play : rctl ? rctl - 1 : 0;
  const pedset = ok && r(55) >= 1 && r(55) <= 18 ? r(55) - 1 : 1, pedal = pedset === 1 ? ctrl : pedset ? pedset - 1 : 0;
  const ctl = (i) => {
    const code = ok ? r(3 + i) : RC_DEF[i], own = ok && r(3 + 25 + i) <= 16 ? r(3 + 25 + i) : 0;
    return { code: code === OFF ? null : code, ch: own || ctrl };
  };
  const ped = (a) => { const c = setobj.ped[a]; return { code: c === OFF || c == null ? null : c, ch: pedal }; };
  return {
    filter: ctl(RC.FILTER), space: ctl(RC.SPACE), dust: ctl(RC.DUST),
    punch: ped(PA.PUNCH), drop: ped(PA.DROP), latch: ped(PA.LATCH), mute: ped(PA.MUTE), end: ped(PA.END),
    sndm: ped(PA.SNDM), sndp: ped(PA.SNDP), stop: ped(PA.STOP),                     // (stop: null before 2.0)
    ctrl, pedal, factory: !ok,
  };
}
export const usable = (m) => !!(m && m.code != null && m.ch >= 1 && m.ch <= 16);
// one control's message: a CC with a value, or a NOTE (code 129..255 = note code & 127) on at v > 0, off at 0
export function msg(m, v) {
  const ch = (m.ch - 1) & 15;
  if (m.code < 128) return [0xB0 | ch, m.code, Math.max(0, Math.min(127, v | 0))];
  const n = m.code & 127;
  return v > 0 ? [0x90 | ch, n, 127] : [0x80 | ch, n, 0];
}
export const PUNCH_NAME = ["LOOP 4", "LOOP 8", "LOOP 16", "LOOP 32", "STUTTER", "REVERSE", "STOP", "HALF",
  "LOW", "HIGH", "PHONE", "CRUSH", "ALIAS", "GATE", "ECHO", "WOBBLE", "KILL LOW", "KILL MID", "KILL HIGH", "REWIND",
  "OCT UP", "FLANGER", "AUTO-PAN", "FREEZE", "LOOP 8T", "MONO", "FADE OUT"];   // punch.c PUNCH_NAME, PX_* order

// The pedal map's burst filter (lnp_midi.c lnp_midi_poll): what is mapped waits LNP_BURST (20 ms) with nothing new,
// then two different codes waiting together are a burst and their presses are dropped ("MIDI BURST IGNORED"). The
// UI reads that queue once a frame, so two codes a few tens of ms apart can still meet there. The pacer sends a
// pedal-map message with another code than the last one only GAP ms after it; the same code (a press and its release)
// goes at once. cut(): the presses still waiting are dropped and the releases sent now (a burst keeps releases).
export class Pacer {
  constructor(send, { gap = 120, now = () => Date.now(), later = (f, ms) => setTimeout(f, ms) } = {}) {
    this.send = send; this.gap = gap; this.now = now; this.later = later;
    this.q = []; this.code = null; this.t = -1e9; this.timer = false;
  }
  push(code, bytes, press) { this.q.push({ code, bytes, press }); this.flush(); }
  flush() {
    while (this.q.length) {
      const m = this.q[0], wait = this.code !== null && m.code !== this.code ? this.t + this.gap - this.now() : 0;
      if (wait > 0) {
        if (!this.timer) { this.timer = true; this.later(() => { this.timer = false; this.flush(); }, wait); }
        return;
      }
      this.q.shift(); this.send(m.bytes); this.code = m.code; this.t = this.now();
    }
  }
  cut() {
    const rel = this.q.filter((m) => !m.press);
    this.q = [];
    for (const m of rel) { this.send(m.bytes); this.code = m.code; this.t = this.now(); }
  }
}
