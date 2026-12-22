// SPDX-License-Identifier: GPL-3.0-only
// The user's kits (2.5) on the VIBE, through its own controls: copied, edited, named, saved, dropped, deleted, the
// questions, the way into SHOW. Reads what is drawn (LG_LOG). Exits 1 on a failure.
//   node targets/i18n/tests/kits.mjs build/i18n/census.wasm [outdir: pictures and log.jsonl for check_i18n.py]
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
const B = { F1: 0, F4: 3, F5: 4, F6: 5, ENTER: 9, SEQ: 15, RETURN: 16, HOME: 17, PLAY: 23, DATA: 24 };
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
let out = 0;
if (outDir) fs.mkdirSync(outDir, { recursive: true }), out = fs.openSync(`${outDir}/log.jsonl`, 'w');
const shot = (name) => {                                   // every language of the screen as it is, then back
  if (!out) return;
  const m = new Uint8Array(e.memory.buffer).slice(), id = String(ns++).padStart(2, '0') + '-' + name, n = e.lg_test_lang(0);
  for (let g = 0; g < n; g++) { e.lg_test_lang(g); e.lg_log_take(); fb = e.vibe_wasm_draw(); fs.writeSync(out, JSON.stringify({ screen: id, path: name, lang: g, log: take() }) + '\n'); png(`${outDir}/${id}-${g}.png`); }
  new Uint8Array(e.memory.buffer).set(m); draw();
};
const knob = (n, v) => enc(n - 1, v);
const kitPage = () => { for (let i = 0; i < 6 && !has(/^KIT /) && !has(/^K\d+ /); i++) btn(B.SEQ); };
boot(); run(2.5); btn(B.HOME);
if (process.env.CTL) e.lg_test_ctl(+process.env.CTL);
btn(B.SEQ); btn(B.SEQ); btn(B.SEQ);
console.log(texts().join(' | '));
shot('kit');
btn(B.ENTER); console.log(texts().join(' | ')); shot('copy');
btn(B.ENTER); console.log(texts().join(' | ')); shot('sound');
