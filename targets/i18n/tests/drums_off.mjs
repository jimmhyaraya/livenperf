// SPDX-License-Identifier: GPL-3.0-only
// (2.5) A bank with its drums OFF says DRUMS OFF on STAGE, on SONG and in LEVELS, and never MUTED; muted, MUTED.
//   node targets/i18n/tests/drums_off.mjs build/i18n/census.wasm [outdir: pictures]
import fs from 'fs';
import zlib from 'zlib';
const [, , wasmFile, outDir] = process.argv;
let inst; const files = new Map();
const boot = () => { inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(wasmFile)), { env: { vibe_host_log: () => {}, vibe_host_request: () => {},
  vibe_host_store: (op, np, nl, dp, len) => { const name = Buffer.from(inst.exports.memory.buffer, np, nl).toString(), f = files.get(name);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(inst.exports.memory.buffer, dp, n).set(f.subarray(0, n)); return n; }
    if (op === 1) { files.set(name, Buffer.from(new Uint8Array(inst.exports.memory.buffer, dp, len).slice())); return 0; }
    if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(name); return 0; } if (op === 4) return 0; return -1; } } });
  e = inst.exports; e.vibe_wasm_init(sr); };
const sr = 48000, block = 128, dec = new TextDecoder();
let e, fb = 0, t = 0, last = '', fails = 0, ns = 0;
const take = () => { const n = e.lg_log_take(); return dec.decode(new Uint8Array(e.memory.buffer, e.lg_log_ptr(), n).slice()); };
const draw = () => { e.lg_log_take(); fb = e.vibe_wasm_draw(); last = take(); };
const run = (s) => { const nb = Math.max(1, Math.round(s * sr / block)); for (let i = 0; i < nb; i++, t++) { e.vibe_wasm_audio(block, 0); if (t % 12 === 0) draw(); } draw(); };
const B = { F1: 0, F4: 3, F5: 4, F6: 5, ENTER: 9, SEQ: 15, RETURN: 16, PLAY: 23, DATA: 24 };
const btn = (id, hold = 0.06) => { e.vibe_wasm_event(3, id, 1, 0, 0); run(hold); e.vibe_wasm_event(3, id, 0, 0, 0); run(0.15); };
const enc = (id, v) => { for (let i = 0; i < Math.abs(v); i++) { e.vibe_wasm_event(4, id, 0, Math.sign(v), 0); run(0.05); } run(0.1); };
const touch = (x, y) => { e.vibe_wasm_event(16, 0, 1, y * 512 + x, 0); run(0.05); e.vibe_wasm_event(16, 2, 0, y * 512 + x, 0); run(0.15); };
const texts = () => last.split('\n').filter((l) => l[0] === 'T' || l[0] === 'R').map((l) => l.split('\t')[7]);
const has = (s) => texts().some((x) => (s instanceof RegExp ? s.test(x) : x === s));
const ok = (c, what) => { if (!c) fails++; console.log(`${c ? 'ok  ' : 'FAIL'} ${what}${c ? '' : '\n     ' + texts().join(' | ')}`); };
function png(file) {
  const px = new Uint16Array(e.memory.buffer, fb, 480 * 320), raw = Buffer.alloc(320 * 1441);
  for (let y = 0; y < 320; y++) for (let x = 0; x < 480; x++) { const v = px[y * 480 + x], o = y * 1441 + 1 + x * 3; raw[o] = (v >> 11) << 3; raw[o + 1] = ((v >> 5) & 63) << 2; raw[o + 2] = (v & 31) << 3; }
  const chunk = (ty, d) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(ty), d]); const c = Buffer.alloc(4); c.writeUInt32BE(zlib.crc32(td)); return Buffer.concat([l, td, c]); };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(480, 0); ih.writeUInt32BE(320, 4); ih[8] = 8; ih[9] = 2;
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ih), chunk('IDAT', zlib.deflateSync(raw, { level: 1 })), chunk('IEND', Buffer.alloc(0))]));
}
if (outDir) fs.mkdirSync(outDir, { recursive: true });
let ns1 = 0; const pic = (n) => { if (outDir) png(`${outDir}/${String(ns1++).padStart(2, '0')}-${n}.png`); };
// (under the tabs, over the knobs)
const row = (to = 222) => last.split('\n').filter((l) => l[0] === 'T' || l[0] === 'R').map((l) => l.split('\t')).filter((c) => +c[2] >= 66 && +c[2] < to).map((c) => c[7]).filter((x) => /^(DRUMS|DRUMS OFF|MUTED|NO GROOVE)$/.test(x)).join('+');
const look = (st, want) => { btn(B.RETURN); btn(B.RETURN); run(3);
  ok(row(282) === want, `${st}: STAGE says ${row(282)}`); pic(st + '-stage');
  for (const [k, n] of [[0, 'BANK'], [1, 'LEVELS']]) { e.lg_test_page(k); run(3); if (k) { enc(0, 20); run(1); } ok(row() === want, `${st}: ${n} says ${row()}`); pic(`${st}-${n}`); }
  for (let i = 0; i < 4 && !has(/BANK PRESETS$/); i++) btn(B.RETURN); };
boot(); run(2.5); look('on', 'DRUMS'); e.lg_test_mute(1); look('muted', 'DRUMS+MUTED'); e.lg_test_mute(0);
btn(B.SEQ); btn(B.SEQ); run(0.5); touch(40, 54); enc(0, -60); ok(has('KNOB 1: PICK A GROOVE'), 'GROOVE: OFF'); look('off', 'DRUMS OFF');
e.lg_test_mute(1); look('off-muted', 'DRUMS OFF');
// (UX on S-9) in Show, SEQ turns them on: they sound from the keys, so not OFF any more; OFF again out of Show
btn(B.RETURN, 3.3); run(3); ok(has('DRUMS OFF'), 'Show, OFF: DRUMS OFF'); pic('show-off');
btn(B.SEQ); run(1); ok(!has('DRUMS OFF') && has('DRUMS') && has('KEYS'), 'Show, turned on by SEQ: DRUMS KEYS'); pic('show-keys');
btn(B.RETURN, 3.3); run(3); ok(has('DRUMS OFF'), 'out of Show: DRUMS OFF again');
if (e.lg_test_lang) for (const l of [2, 6]) { e.lg_test_lang(l); e.lg_test_page(1); run(3); enc(0, 20); run(1); pic(`lang${l}-LEVELS`); e.lg_test_page(0); run(1); pic(`lang${l}-BANK`); btn(B.RETURN); btn(B.RETURN); btn(B.RETURN); run(3); pic(`lang${l}-stage`); }
console.log(fails ? `drums_off: ${fails} FAILED` : 'drums_off: PASSED');
process.exit(fails ? 1 : 0);
