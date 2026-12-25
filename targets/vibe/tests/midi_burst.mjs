// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF on VIBE: a MIDI burst never leaves a note stuck (QA L1). Eight notes held on channel 1, then, in one
// round (before the next audio block), a burst of CC and the eight note-offs; a second later the output must be
// silent. Also a DAW's panic (2048 note-offs) and a burst past the queue (the note-off waits as a bit).
//   node targets/vibe/tests/midi_burst.mjs build/vibe/livenperf.wasm
import fs from 'fs';
const [, , wasmFile] = process.argv;
const sr = 48000, block = 128;
function boot() {
  let inst; const files = new Map();
  inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(wasmFile)), { env: {
    vibe_host_log: () => {}, vibe_host_request: () => {},
    vibe_host_store: (op, np, nl, dp, len) => { const name = Buffer.from(inst.exports.memory.buffer, np, nl).toString(), f = files.get(name);
      if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(inst.exports.memory.buffer, dp, n).set(f.subarray(0, n)); return n; }
      if (op === 1) { files.set(name, Buffer.from(new Uint8Array(inst.exports.memory.buffer, dp, len))); return 0; }
      if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(name); return 0; } if (op === 4) return 0; return -1; } } });
  const e = inst.exports; e.vibe_wasm_init(sr);
  let t = 0, rms = 0;
  const step = (s) => { const nb = Math.round(s * sr / block); let sum = 0, n = 0;
    for (let i = 0; i < nb; i++, t++) { e.vibe_wasm_audio(block, 0);
      const io = new Float32Array(e.memory.buffer, e.vibe_wasm_io(), 256 * 3);
      if (i >= nb - Math.round(0.3 * sr / block)) for (let k = 0; k < block; k++) { sum += io[256 + k] ** 2 + io[512 + k] ** 2; n += 2; }
      if (t % 12 === 0) e.vibe_wasm_draw(); }
    return Math.sqrt(sum / (n || 1)); };
  const midi = (a, b, c) => e.vibe_wasm_event(5, 0, 0, 0, a | b << 8 | c << 16);
  step(3.0);
  return { step, midi };
}
const NOTES = [48, 52, 55, 59, 60, 64, 67, 71];
function run(name, burst, expectSilent = true) {
  const { step, midi } = boot();
  for (const n of NOTES) midi(0x90, n, 100);
  const held = step(0.5);
  burst(midi);
  const after = step(4.0);
  const ok = held > 1e-3 && (expectSilent ? after < 1e-4 : after > 1e-3);
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}: held rms ${held.toFixed(4)}, after ${after.toFixed(6)}`);
  return ok;
}
const res = [
  run('baseline: the 8 note-offs alone', (m) => { for (const n of NOTES) m(0x80, n, 0); }),
  run('control: no note-off, still sounding', () => {}, false),
  run('300 CC then the 8 note-offs, one round', (m) => { for (let i = 0; i < 300; i++) m(0xB0, 1, i & 127); for (const n of NOTES) m(0x80, n, 0); }),
  run('3000 CC then the 8 note-offs (note-on vel 0)', (m) => { for (let i = 0; i < 3000; i++) m(0xB0, 1, i & 127); for (const n of NOTES) m(0x90, n, 0); }),
  run('6000 CC (past the queue) then the 8 note-offs', (m) => { for (let i = 0; i < 6000; i++) m(0xB0, 1, i & 127); for (const n of NOTES) m(0x80, n, 0); }),
  run("a DAW's panic: 2048 note-offs", (m) => { for (let c = 0; c < 16; c++) for (let n = 0; n < 128; n++) m(0x80 | c, n, 0); }),
];
const fails = res.filter((r) => !r).length;
console.log(fails ? `FAILED ${fails}` : `PASSED ${res.length}`);
process.exit(fails ? 1 : 0);
