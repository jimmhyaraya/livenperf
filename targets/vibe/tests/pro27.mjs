// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF 2.7 on VIBE: J-PRO's panel turned by KNOB 1-4 at random (switches, dials past 127), stored as a USER preset
// (the packed record, lnp_xpack.h), started again from the store, loaded: every value of the sound as it was. The same
// record in 2.6: not shown, and not lost when 2.6 writes.
//   node targets/vibe/tests/pro27.mjs new.wasm [old.wasm]          (both by mem25_build.sh)
import fs from 'fs';
const [, , W, OLD] = process.argv, files = new Map(); let e, fails = 0, seed = 7;
const ok = (c, m) => { if (!c) fails++; console.log(`${c ? 'ok  ' : 'FAIL'} ${m}`); }, rnd = (n) => { seed = (seed * 1664525 + 1013904223) >>> 0; return (seed >>> 8) % n; };
const boot = (w) => { let inst; inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(w)), { env: { vibe_host_log: () => {}, vibe_host_request: () => {},
  vibe_host_store: (op, np, nl, dp, len) => { const name = Buffer.from(inst.exports.memory.buffer, np, nl).toString(), f = files.get(name);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(inst.exports.memory.buffer, dp, n).set(f.subarray(0, n)); return n; }
    if (op === 1) { files.set(name, Buffer.from(new Uint8Array(inst.exports.memory.buffer, dp, len).slice())); return 0; }
    if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(name); return 0; } if (op === 4) return 0; return -1; } } });
  e = inst.exports; e.vibe_wasm_init(48000); run(2.5); btn(16); };
const run = (s) => { for (let i = Math.max(1, Math.round(s * 375)); i > 0; i--) { e.vibe_wasm_audio(128, 0); if (i % 12 === 0) e.vibe_wasm_draw(); } };
const btn = (id) => { e.vibe_wasm_event(3, id, 1, 0, 0); run(0.06); e.vibe_wasm_event(3, id, 0, 0, 0); run(0.12); };
const touch = (x, y) => { e.vibe_wasm_event(16, 0, 1, y * 512 + x, 0); run(0.05); e.vibe_wasm_event(16, 2, 0, y * 512 + x, 0); run(0.15); };
const vals = () => Array.from({ length: e.m_nval() }, (_, i) => e.m_val(i)), uvals = (k) => Array.from({ length: e.m_nval() }, (_, i) => e.m_uval(k, i));
const N = 12, sent = []; boot(W); e.m_engine(13); run(0.3);
touch(240, 100); if ((e.lnp_vibe_view() & 255) !== 3) touch(240, 100);
ok((e.lnp_vibe_view() & 255) === 3, 'J-PRO, EDIT');
for (let k = 0; k < N; k++) {
  for (let r = 0; r < 8; r++) { for (let c = 0; c < 4; c++) for (let n = rnd(4); n > 0; n--) { e.vibe_wasm_event(4, c, 0, rnd(2) ? 1 + rnd(20) : -1 - rnd(20), 0); run(0.02); } btn(2); }
  for (let r = 0; r < 12; r++) btn(1);
  sent.push(vals()); if (e.m_store(k) !== 0) ok(0, `USER ${k + 1} not stored`);
}
ok(new Set(sent.map(String)).size === N, `${N} sounds, each another one`);
run(4); boot(W);
let bad = 0, moved = new Set();
for (let k = 0; k < N; k++) { e.m_load(k); run(0.1); const v = vals(), u = uvals(k); v.forEach((x, i) => { if (x !== sent[0][i]) moved.add(i); if ((x !== sent[k][i] || u[i] !== sent[k][i]) && !(i < 140 && e.m_kept(i))) { bad++; if (bad < 9) console.log(`     USER ${k + 1} value ${i}: ${sent[k][i]} > ${x} (record ${u[i]})`); } }); }
ok(!bad, `started again, loaded: ${bad} values not as stored (${moved.size} of them differ from sound to sound)`);
if (OLD) { const was = Buffer.from(files.get('flash.bin')); boot(OLD); let shown = 0; for (let k = 0; k < N; k++) shown += e.m_load(k) === 0; console.log(`     2.6: ${shown} of the ${N} load (another sound: not known there)`);
  e.m_store(40); run(6); boot(W); let n = 0; for (let k = 0; k < N; k++) uvals(k).forEach((x, i) => { n += x !== sent[k][i] && !(i < 140 && e.m_kept(i)); }); ok(!n, `after 2.6 wrote, back in 2.7: ${n} values lost`); void was; }
console.log(fails ? `pro27: ${fails} FAILED` : 'pro27: PASSED'); process.exit(fails ? 1 : 0);
