// SPDX-License-Identifier: GPL-3.0-only
// USER > NAME (QA S27-08): every synth's sound stored, renamed with its TYPE set, started again from the store, loaded: the
// values it was stored with. The published 2.6 fails here: the record's marks were lost.
//   node targets/vibe/tests/rename27.mjs new.wasm          (by mem25_build.sh)
import fs from 'fs';
const [, , W] = process.argv, files = new Map(); let e, fails = 0;
const ok = (c, m) => { if (!c) fails++; console.log(`${c ? 'ok  ' : 'FAIL'} ${m}`); };
const boot = (w) => { let inst; inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(w)), { env: { vibe_host_log: () => {}, vibe_host_request: () => {},
  vibe_host_store: (op, np, nl, dp, len) => { const name = Buffer.from(inst.exports.memory.buffer, np, nl).toString(), f = files.get(name);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(inst.exports.memory.buffer, dp, n).set(f.subarray(0, n)); return n; }
    if (op === 1) { files.set(name, Buffer.from(new Uint8Array(inst.exports.memory.buffer, dp, len).slice())); return 0; }
    if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(name); return 0; } if (op === 4) return 0; return -1; } } });
  e = inst.exports; e.vibe_wasm_init(48000); run(2.5); btn(16); };
const run = (s) => { for (let i = Math.max(1, Math.round(s * 375)); i > 0; i--) { e.vibe_wasm_audio(128, 0); if (i % 12 === 0) e.vibe_wasm_draw(); } };
const btn = (id) => { e.vibe_wasm_event(3, id, 1, 0, 0); run(0.06); e.vibe_wasm_event(3, id, 0, 0, 0); run(0.12); };
const uvals = (k) => Array.from({ length: e.m_nval() }, (_, i) => e.m_uval(k, i));
const NAME = { 2: 'J-CZ1', 7: 'J-B3', 9: 'J-DX7', 12: 'J-MINI', 13: 'J-PRO', 14: 'J-106', 25: 'J-C80', 27: 'J-8', 28: 'J-OBX', 29: 'J-FISA' };
const ENG = [0, 2, 4, 5, 7, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29], sent = []; boot(W);
for (const en of ENG) { const got = e.m_engine(en); run(0.3); if ((got & 255) !== en || got >>> 8) continue; const k = sent.length;
  if (e.m_store(k) !== 0) ok(0, `engine ${en}: not stored`); sent.push([en, uvals(k)]); }
const cmp = (u, v) => u.filter((x, i) => x !== v[i]).length;
run(1); sent.forEach((_, k) => { if (e.m_rename(k, 3)) ok(0, `USER ${k + 1}: not renamed`); }); run(4); boot(W);
sent.forEach(([en, u], k) => { const n = cmp(uvals(k), u); ok(!n, `${NAME[en] || `engine ${en}`}: renamed, started again: ${n} values off`); });
console.log(fails ? `rename27: ${fails} FAILED` : `rename27: PASSED (${sent.length} engines)`); process.exit(fails ? 1 : 0);
