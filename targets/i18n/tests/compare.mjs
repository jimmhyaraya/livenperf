// SPDX-License-Identifier: GPL-3.0-only
// node compare.mjs a.wasm b.wasm [lang]: the same presses on two builds: pictures and sound equal? and each one's frame
// time and memory. With a language ("ja": b starts in it) the pictures differ on purpose: only the sound must be equal.
import fs from 'fs';
const [, , A, B, lang] = process.argv;
function play(file, code) {
  let e; const files = new Map(code ? [['lang.cfg', Buffer.from(code)]] : []);
  const inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(file)), { env: { vibe_host_log: () => {}, vibe_host_request: () => {}, vibe_host_store: (op, np, nl, dp, len) => {
    const n = Buffer.from(e.memory.buffer, np, nl).toString(), f = files.get(n);
    if (op === 0) { if (!f) return -1; const k = Math.min(len, f.length); new Uint8Array(e.memory.buffer, dp, k).set(f.subarray(0, k)); return k; }
    if (op === 1) { files.set(n, Buffer.from(new Uint8Array(e.memory.buffer, dp, len).slice())); return 0; }
    return op === 2 ? (f ? f.length : -1) : op === 4 ? 0 : -1; } } });
  e = inst.exports; e.vibe_wasm_init(48000);
  const pics = [], ms = []; let snd = 0, t = 0, seed = 7;
  const rnd = () => (seed = (seed * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff, io = e.vibe_wasm_io();
  const run = (n) => { for (let i = 0; i < n; i++, t++) { e.vibe_wasm_audio(128, 0); const f = new Uint32Array(e.memory.buffer, io + 1024, 256); for (const v of f) snd = (snd * 31 + v) >>> 0;
    if (t % 8 === 0) { const t0 = performance.now(), p = e.vibe_wasm_draw(); ms.push(performance.now() - t0); const u = new Uint32Array(e.memory.buffer, p, 76800); let k = 0; for (const v of u) k = (k * 31 + v) >>> 0; pics.push(k); } } };
  const btn = (id) => { e.vibe_wasm_event(3, id, 1, 0, 0); run(20); e.vibe_wasm_event(3, id, 0, 0, 0); run(30); };
  run(900); btn(17);
  const ids = [0, 1, 2, 3, 4, 5, 9, 10, 11, 12, 13, 14, 15, 16, 18, 19, 20, 23, 24];
  for (let i = 0; i < 250; i++) { if (rnd() < 0.6) btn(ids[Math.floor(rnd() * ids.length)]); else { e.vibe_wasm_event(4, Math.floor(rnd() * 7), 0, rnd() < 0.5 ? 1 : -1, 0); run(20); } }
  ms.splice(0, 120); ms.sort((a, b) => a - b);
  return { pics, snd, ms: ['0.5', '0.99', '1'].map((q) => ms[Math.min(ms.length - 1, Math.floor(ms.length * q))].toFixed(3)), mb: e.memory.buffer.byteLength / 1048576 };
}
const a = play(A), b = play(B, lang), d = a.pics.filter((p, i) => p !== b.pics[i]).length;
console.log(`${a.pics.length} pictures, ${d} differ; sound ${a.snd === b.snd ? 'equal' : 'DIFFERS'}; frame ms (median, 99 %, worst) ${a.ms} -> ${b.ms}; memory ${a.mb.toFixed(1)} -> ${b.mb.toFixed(1)} MB`);
process.exit(a.snd !== b.snd || (!lang && d) ? 1 : 0);
