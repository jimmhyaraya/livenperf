// SPDX-License-Identifier: GPL-3.0-only
// (2.4, DevOps on the Elite) no automatic write in a rest between notes: something edited, then two minutes of phrases by
// MIDI with silent rests of 2 s, the host asking for what is to be stored all the time: nothing. Let alone: 3 s at least
// after the last voice, stored.
//   node targets/vibe/tests/autosave_rest.mjs build/vibe/livenperf.wasm
import fs from 'fs';
const sr = 48000, block = 128, files = new Map(); let e, t = 0, writes = 0, at = 0, fails = 0;
const now = () => t * block / sr;
const inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(process.argv[2])), { env: { vibe_host_log: () => {}, vibe_host_request: () => {},
  vibe_host_store: (op, np, nl, dp, len) => { const mem = e.memory.buffer, name = Buffer.from(mem, np, nl).toString(), f = files.get(name);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(mem, dp, n).set(f.subarray(0, n)); return n; }
    if (op === 1) { files.set(name, Buffer.from(new Uint8Array(mem, dp, len).slice())); if (name === 'flash.bin') writes++, at = now(); return 0; }
    if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(name); return 0; } return op === 4 ? 0 : -1; } } });
e = inst.exports; e.vibe_wasm_init(sr);
const SAVE = 18;
const run = (s) => { for (const end = now() + s; now() < end; t++) { e.vibe_wasm_audio(block, 0); if (t % 6 === 0) e.vibe_wasm_draw(); if (t % 40 === 0) e.vibe_wasm_event(SAVE, 0, 0, 0, 0); } };
const midi = (a, b, c) => e.vibe_wasm_event(5, 0, 0, 0, a | b << 8 | c << 16);
const ok = (c, what) => { if (!c) fails++; console.log(`${c ? 'ok  ' : 'FAIL'} ${what}`); };
const edit = () => { e.vibe_wasm_event(4, 0, 0, 3, 0); };       // FILTER, on STAGE
run(3); e.vibe_wasm_event(3, 16, 1, 0, 0); run(0.1); e.vibe_wasm_event(3, 16, 0, 0, 0); run(40);   // the guide closed; what the start itself writes
writes = 0; edit(); run(40); ok(writes > 0, `an edit, left alone: stored (${writes})`);
run(30); writes = 0; edit();
for (let i = 0; i < 40; i++) { midi(0x90, 60 + i % 5, 100); run(1); midi(0x80, 60 + i % 5, 0); run(2); }
ok(writes === 0, `an edit, two minutes of phrases with rests of 2 s: nothing stored meanwhile (${writes})`);
const t0 = now() - 2; writes = 0; run(30); ok(writes > 0 && at - t0 >= 3, `then let alone: stored (${(at - t0).toFixed(1)} s after the last note let go)`);
console.log(fails ? `autosave_rest: ${fails} FAILED` : 'autosave_rest: PASSED');
process.exit(fails ? 1 : 0);
