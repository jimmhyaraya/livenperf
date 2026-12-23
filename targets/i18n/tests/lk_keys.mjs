// SPDX-License-Identifier: GPL-3.0-only
// A Launchkey on the panel (HELLO's model 3, its messages as lnp-host sends them): the screen draws GLO (its map leaves it to the screen) and not <PAGE
// PAGE>, <BANK BANK> again (STAGE: GLO alone; SHOW: no key at all, the pads' mode said and PUNCH, DROP, LATCH while on), its own GLO, < and > do them on every page, FILES too; unplugged, the keys are back.
//   node targets/i18n/tests/lk_keys.mjs build/i18n/census.wasm [outdir: pictures]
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
const hello = () => { const b = [0xF0, 0x7D, 0x4C, 0x50, 7, 1, 3, 0xF7]; new Uint8Array(e.memory.buffer, e.vibe_wasm_sysex_buf(), 8).set(b); e.vibe_wasm_sysex_in(8); };
const midi = (a, b, c) => e.vibe_wasm_event(5, 0, 0, 0, a | b << 8 | c << 16);
let linked = 0; const wait = (s) => { for (; s > 0; s -= 1) { if (linked) hello(); run(Math.min(s, 1)); } };
const cc = (c, s = 0.06) => { if (linked) hello(); midi(0xBF, c, 127); run(s); midi(0xBF, c, 0); run(0.2); };
const GLO = 107, HOME = 108, L = 90, R = 91, DUP = ['<PAGE', 'PAGE>', '<BANK', 'BANK>', 'TAP', 'PADS'], STG = () => has(/^(SAVE: BANK PRESETS|HOME: BANK ORDER)$/);
const row = () => last.split('\n').filter((l) => l[0] === 'T' || l[0] === 'R').map((l) => l.split('\t')).filter((c) => +c[2] >= 282).map((c) => c[7]);
const clean = (w) => { ok(!row().some((x) => DUP.includes(x)), `${w}: no key of the Launchkey's [${row().join(' ')}]`); pic(w.replace(/\W+/g, '-')); };
let was0; boot(); run(2.5); e.lg_test_ctl(255); btn(B.RETURN); run(0.3);
ok(row().includes('GLO') && row().includes('BANK>'), 'STAGE, nothing plugged: GLO, <BANK BANK>');
linked = 1; hello(); wait(3);
clean('STAGE'); ok(row().join() === 'GLO' && STG() && has(/^PADS: /), 'STAGE: GLO alone, the way and the pads\' mode said');
was0 = texts().find((x) => /^PADS: /.test(x)); cc(92); wait(3); ok(has(/^PADS: /) && !has(was0), `the pads' button: ${was0} to ${texts().find((x) => /^PADS: /.test(x))}`);
let was = texts().join(); touch(200, 300); touch(120, 300); touch(280, 300); wait(1); ok(texts().join() === was, 'STAGE: a touch where TAP, BANK PRESETS and PADS were does nothing'); cc(R); wait(4); ok(texts().join() !== was, 'STAGE: > the next bank'); cc(L); wait(4);
was = texts().join(); touch(440, 300); wait(1); ok(texts().join() === was, 'STAGE: a touch where BANK> was does nothing'); touch(40, 300); wait(1); ok(texts().join() !== was && row().some((x) => /GLO/.test(x)), 'STAGE: GLO by touch'); touch(40, 300); wait(1); ok(STG(), 'and out');
cc(GLO); wait(3); clean('GLO');
const seen = new Set([texts().slice(1, 6).join()]); let fl = 0, lang = 0;
for (let i = 0; i < 40; i++) { cc(R); if (row().some((x) => DUP.includes(x))) ok(0, 'GLO page ' + i); seen.add(texts().join().replace(/\d+/g, '')); fl |= has('FILES') | has(/BACKUP TO FILE/); lang |= has('LANGUAGE'); }
ok(seen.size > 8 && fl && lang, `GLO: > walks ${seen.size} pages, FILES and LANGUAGE among them`); pic('GLO-last');
cc(L); cc(HOME); wait(1); ok(STG(), 'GLO: HOME goes out (GLO again is the next page, as on an FM-1)');
for (const [w, k] of [['EDIT', 106]]) { cc(k); wait(1); clean(w); was = texts().join(); cc(R); ok(texts().join() !== was, `${w}: > the next page`); cc(GLO); wait(1); clean(w + ' then GLO'); cc(HOME); wait(1); cc(HOME); wait(1); if (!STG()) cc(HOME); }
wait(1); btn(B.SEQ); btn(B.SEQ); wait(1);
for (let i = 0; i < 4 && !has(/^ENTER: |^SAVE: /); i++) cc(R);
clean('DRUMS'); was = texts().join(); cc(L); ok(texts().join() !== was, 'DRUMS: < another page'); clean('DRUMS page');
cc(GLO); wait(1); clean('GLO from DRUMS'); ok(!has('KIT'), 'DRUMS: GLO opens GLO'); cc(HOME); wait(1);
cc(HOME, 3.5); wait(3); ok(has('SHOW') && !row().length && has(/^PADS: /), 'SHOW: no key, the pads\' mode said'); pic('SHOW');
for (const [w, k] of [['PUNCH', 102], ['DROP', 103]]) { hello(); midi(0xBF, k, 127); run(0.3); ok(row().includes(w), `SHOW: ${w} held is seen`); pic('SHOW-' + w); midi(0xBF, k, 0); run(3); ok(!row().includes(w), `SHOW: ${w} let go`); }
hello(); midi(0x90, 60, 100); run(0.3); cc(110); midi(0x80, 60, 0); wait(1); ok(row().includes('LATCH'), 'SHOW: LATCH on is seen'); pic('SHOW-LATCH'); cc(110); wait(1); ok(!row().includes('LATCH'), 'SHOW: LATCH off');
cc(HOME); wait(1); pic('SHOW-list'); ok(!row().some((x) => DUP.includes(x)) && row().some((x) => /^PADS: /.test(x)), 'SHOW, BANK ORDER: no key, the pads\' mode said'); cc(HOME); wait(1);
cc(HOME, 3.5); wait(3);
linked = 0; run(7); ok(row().includes('GLO') && row().includes('BANK>'), `unplugged: the keys are back [${row().join(' ')}]`); pic('unplugged');
linked = 1; hello(); run(0.5); ok(!row().includes('BANK>'), 'plugged again: gone');
console.log(fails ? `lk_keys: ${fails} FAILED` : 'lk_keys: PASSED');
process.exit(fails ? 1 : 0);
