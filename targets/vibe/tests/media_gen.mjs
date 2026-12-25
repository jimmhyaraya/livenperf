// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF on VIBE, Port C's test files: a WAV (1.5 s, 44.1 kHz stereo 16 bit, a decaying chord, named "C3") and a DX7
// bank .syx made only of this repository's own FM6 factory voices (web/editor/js/fm6.js FACTORY_PK, GPL: no third-party
// patches). node media_gen.mjs <dir>
import fs from "fs";
import { FM6 } from "../../../web/editor/js/fm6.js";
const dir = process.argv[2];
fs.mkdirSync(dir, { recursive: true });
const sr = 44100, n = Math.round(1.5 * sr), lead = 2000;   // (a little silence first: the trim)
const wav = Buffer.alloc(44 + (n + lead) * 4);
wav.write("RIFF", 0); wav.writeUInt32LE(36 + (n + lead) * 4, 4); wav.write("WAVEfmt ", 8); wav.writeUInt32LE(16, 16);
wav.writeUInt16LE(1, 20); wav.writeUInt16LE(2, 22); wav.writeUInt32LE(sr, 24); wav.writeUInt32LE(sr * 4, 28);
wav.writeUInt16LE(4, 32); wav.writeUInt16LE(16, 34); wav.write("data", 36); wav.writeUInt32LE((n + lead) * 4, 40);
for (let i = 0; i < n; i++) {
  const t = i / sr, e = Math.exp(-2.5 * t);
  const l = e * (Math.sin(2 * Math.PI * 130.81 * t) + 0.5 * Math.sin(2 * Math.PI * 164.81 * t)) * 0.4;
  const r = e * (Math.sin(2 * Math.PI * 196.0 * t) + 0.3 * Math.sin(2 * Math.PI * 261.6 * t)) * 0.4;
  wav.writeInt16LE(Math.round(l * 32767), 44 + (lead + i) * 4); wav.writeInt16LE(Math.round(r * 32767), 46 + (lead + i) * 4);
}
fs.writeFileSync(`${dir}/test C3.wav`, wav);
// the second: 9 s mono 48 kHz 24 bit, A4 (longer than a slot: the end is cut, the last 441 samples faded)
{
  const r2 = 48000, m = 9 * r2, w = Buffer.alloc(44 + m * 3);
  w.write("RIFF", 0); w.writeUInt32LE(36 + m * 3, 4); w.write("WAVEfmt ", 8); w.writeUInt32LE(16, 16);
  w.writeUInt16LE(1, 20); w.writeUInt16LE(1, 22); w.writeUInt32LE(r2, 24); w.writeUInt32LE(r2 * 3, 28);
  w.writeUInt16LE(3, 32); w.writeUInt16LE(24, 34); w.write("data", 36); w.writeUInt32LE(m * 3, 40);
  for (let i = 0; i < m; i++) {
    const t = i / r2, v = Math.round((Math.sin(2 * Math.PI * 440 * t) * 0.6 + Math.sin(2 * Math.PI * 3 * t) * 0.2) * 8388607);
    w.writeIntLE(v, 44 + i * 3, 3);
  }
  fs.writeFileSync(`${dir}/test2 A4.wav`, w);
}
// a 32-voice bank: the 8 factory voices, renamed 1..32 (the rest of the bank)
const voices = [];
for (let k = 0; k < 32; k++) voices.push(FM6.setName(FM6.factory(k % 8), `LNP TEST${String(k + 1).padStart(2, "0")}`));
fs.writeFileSync(`${dir}/test.syx`, FM6.bankSysex(voices));
console.log("media_gen: test C3.wav, test.syx in", dir);
