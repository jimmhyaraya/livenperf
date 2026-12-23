// SPDX-License-Identifier: GPL-3.0-only
// A memory whose bank 1 is one engine's sounds: node mk_engine_data.mjs mem25-build.wasm OUTDIR 12 13 ... -> OUTDIR/12/flash.bin
import fs from 'fs';
const [, , w, out, ...ids] = process.argv;
for (const id of ids) {
  const files = new Map(), inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(w)), { env: { vibe_host_log: () => {}, vibe_host_request: () => {},
    vibe_host_store: (op, np, nl, dp, len) => { const m = inst.exports.memory.buffer, name = Buffer.from(m, np, nl).toString(), f = files.get(name);
      if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(m, dp, n).set(f.subarray(0, n)); return n; }
      if (op === 1) { files.set(name, Buffer.from(new Uint8Array(m, dp, len).slice())); return 0; }
      if (op === 2) return f ? f.length : -1; if (op === 3) files.delete(name); return op > 4 ? -1 : 0; } } }), e = inst.exports;
  const run = (s) => { for (let i = Math.round(s * 375); i > 0; i--) { e.vibe_wasm_audio(128, 0); if (i % 12 === 0) e.vibe_wasm_draw(); } };
  e.vibe_wasm_init(48000); run(2.5); e.vibe_wasm_event(3, 16, 1, 0, 0); run(0.06); e.vibe_wasm_event(3, 16, 0, 0, 0); run(1);
  const r = e.m_engine(+id); run(12);
  if (r !== +id) { console.error(`engine ${id}: ${r}`); process.exit(1); }
  fs.mkdirSync(`${out}/${id}`, { recursive: true });
  for (const [k, v] of files) fs.writeFileSync(`${out}/${id}/${k}`, v);
}
