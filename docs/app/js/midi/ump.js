// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// MIDI 1.0 bytes <-> Universal MIDI Packets (MIDI 1.0 protocol, group 0), for the iOS module: CoreMIDI's current API
// (MIDIInputPortCreateWithProtocol / MIDISendEventList) speaks UMP words. Kept here, in JS, so the native code stays a
// thin pipe and this part is tested with the rest (test/app.mjs).
const SIZE = [1, 1, 1, 2, 2, 4, 1, 1, 2, 2, 2, 3, 3, 4, 4, 4];   // words of a UMP, by its type (the top nibble)
export const umpWords = (w0) => SIZE[(w0 >>> 28) & 15];
const sysLen = (s) => (s === 0xF2 ? 3 : s === 0xF1 || s === 0xF3 ? 2 : 1);
const voiceLen = (s) => ((s & 0xF0) === 0xC0 || (s & 0xF0) === 0xD0 ? 2 : 3);

// one complete MIDI 1.0 message (a SysEx F0..F7 whole) -> UMP words (unsigned 32-bit numbers)
export function toUmp(bytes) {
  const b = Array.from(bytes), s = b[0], out = [];
  if (s === 0xF0) {
    const p = b.slice(1, b[b.length - 1] === 0xF7 ? -1 : undefined);
    const n = Math.max(1, Math.ceil(p.length / 6));
    for (let k = 0; k < n; k++) {
      const c = p.slice(k * 6, k * 6 + 6), st = n === 1 ? 0 : k === 0 ? 1 : k === n - 1 ? 3 : 2, x = (i) => (c[i] ?? 0) & 0x7F;
      out.push(((0x3 << 28) | (st << 20) | (c.length << 16) | (x(0) << 8) | x(1)) >>> 0,
        ((x(2) << 24) | (x(3) << 16) | (x(4) << 8) | x(5)) >>> 0);
    }
    return out;
  }
  if (s >= 0x80 && s < 0xF0) return [((0x2 << 28) | (s << 16) | ((b[1] & 0x7F) << 8) | ((voiceLen(s) === 3 ? b[2] : 0) & 0x7F)) >>> 0];
  if (s > 0xF0 && s !== 0xF7) return [((0x1 << 28) | (s << 16) | (((b[1] ?? 0) & 0x7F) << 8) | ((b[2] ?? 0) & 0x7F)) >>> 0];
  return [];
}

// UMP words in (as CoreMIDI hands them, any number of packets) -> complete MIDI 1.0 messages out, SysEx reassembled
export class UmpReader {
  constructor(emit) { this.emit = emit; this.sx = null; }
  feed(words) {
    for (let i = 0; i < words.length; ) {
      const w0 = words[i] >>> 0, n = umpWords(w0), t = w0 >>> 28;
      if (i + n > words.length) break;                       // (a cut packet: dropped, the protocol asks again)
      if (t === 2) { const s = (w0 >>> 16) & 0xFF; this.emit(Uint8Array.from([s, (w0 >>> 8) & 0x7F, w0 & 0x7F].slice(0, voiceLen(s)))); }
      else if (t === 1) { const s = (w0 >>> 16) & 0xFF; this.emit(Uint8Array.from([s, (w0 >>> 8) & 0x7F, w0 & 0x7F].slice(0, sysLen(s)))); }
      else if (t === 3) {
        const w1 = words[i + 1] >>> 0, st = (w0 >>> 20) & 15, c = Math.min(6, (w0 >>> 16) & 15);
        const d = [(w0 >>> 8) & 0x7F, w0 & 0x7F, (w1 >>> 24) & 0x7F, (w1 >>> 16) & 0x7F, (w1 >>> 8) & 0x7F, w1 & 0x7F].slice(0, c);
        if (st === 0 || st === 1) this.sx = [0xF0];
        if (this.sx) {
          this.sx.push(...d);
          if (this.sx.length > 65536) this.sx = null;          // (runaway: dropped)
          else if (st === 0 || st === 3) { this.sx.push(0xF7); this.emit(Uint8Array.from(this.sx)); this.sx = null; }
        }
      }
      i += n;
    }
  }
}
