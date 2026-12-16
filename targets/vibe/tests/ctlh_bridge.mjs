// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF on VIBE: the SMK-37 controller bridge (lnp_ctlh.c) through the SDK. HELLO in by VIBE_EV_SYSEX, CC 107 and
// note 36 on channel 16, then what goes back (HELLO, BUTTONS, STATE, TEXT, PADS) until the 5 s timeout.
//   node targets/vibe/tests/ctlh_bridge.mjs build/vibe/livenperf.wasm [path to the SDK's tools/wasmtest.mjs]
import fs from 'fs';
const [, , wasmFile] = process.argv;
let inst; const files = new Map(), logs = [];
inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(wasmFile)), { env: {
  vibe_host_log: (p, n) => logs.push(Buffer.from(inst.exports.memory.buffer, p, n).toString()),
  vibe_host_request: () => {},
  vibe_host_store: (op, np, nl, dp, len) => { const name = Buffer.from(inst.exports.memory.buffer, np, nl).toString(), f = files.get(name);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(inst.exports.memory.buffer, dp, n).set(f.subarray(0, n)); return n; }
    if (op === 1) { files.set(name, Buffer.from(new Uint8Array(inst.exports.memory.buffer, dp, len))); return 0; }
    if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(name); return 0; } if (op === 4) return 0; return -1; } } });
const e = inst.exports, sr = 48000, block = 128;
e.vibe_wasm_init(sr);
const out = [];
// use wasmtest's drain logic
const src = fs.readFileSync(process.argv[3] || (process.env.VIBE_SDK || '../vibe-fm-sdk') + '/tools/wasmtest.mjs', 'utf8'); const m = src.match(/function midiDrain\(b\) \{[\s\S]*?\n\}/)[0];
const midiOut = []; eval(m.replace('function midiDrain', 'globalThis.midiDrain = function'));
function hello() { const b = [0xF0, 0x7D, 0x4C, 0x50, 0x07, 0x01, 0x01, 0xF7]; new Uint8Array(e.memory.buffer, e.vibe_wasm_sysex_buf(), b.length).set(b); e.vibe_wasm_sysex_in(b.length); }
function midi(a, b, c) { e.vibe_wasm_event(5, 0, 0, 0, a | b << 8 | c << 16); }
let t = 0; const step = (s) => { const nb = Math.round(s * sr / block); for (let i = 0; i < nb; i++, t++) { e.vibe_wasm_audio(block, 0); midiDrain(t); if (t % 12 === 0) e.vibe_wasm_draw(); } };
step(3.0);           // boot
hello(); step(0.5);
const nHello = midiOut.length; console.log('after HELLO, out msgs:', nHello);
const n0 = midiOut.length;
midi(0xBF, 107, 127); step(0.1); midi(0xBF, 107, 0); step(0.5);   // a button by CC on ch 16
const nCC = midiOut.length - n0; console.log('after CC107:', nCC);
midi(0x9F, 36, 100); step(0.2); midi(0x8F, 36, 0); step(0.5);
console.log('kinds:', [...new Set(midiOut.map(o => o.bytes.slice(0, 5).map(x => x.toString(16)).join(' ')))].slice(0, 12));
step(6); console.log('after 6 s more (HELLO not repeated):', midiOut.length);
for (const o of midiOut) { const b = o.bytes; const s = b[4] === 5 ? 'TEXT' + b[5] + ' ' + String.fromCharCode(...b.slice(6, -1)) : b.slice(0, 8).map(x => x.toString(16)).join(' '); console.log(o.t.toFixed(2), s); }
const last = midiOut.length ? midiOut[midiOut.length - 1].t : 0;
const fails = [nHello >= 5 ? 0 : 'HELLO: no answer', nCC >= 1 ? 0 : 'CC 107: nothing back', last < 9 ? 0 : 'still sending after the 5 s timeout'].filter(Boolean);
console.log(fails.length ? 'FAILED: ' + fails.join('; ') : 'PASSED');
process.exit(fails.length ? 1 : 0);
