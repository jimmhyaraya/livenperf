// SPDX-License-Identifier: GPL-3.0-only
// (2.5) A turns the pages on every screen that has more than one; B only a list's rows and GLO's, and elsewhere says which
// knob does. A Launchkey's second knob: nothing there; its < > the pages. Exits 1 on a failure.
//   node targets/i18n/tests/select.mjs build/i18n/census.wasm [outdir: pictures]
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
let model = 3; const hello = () => { const b = [0xF0, 0x7D, 0x4C, 0x50, 7, 1, model, 0xF7]; new Uint8Array(e.memory.buffer, e.vibe_wasm_sysex_buf(), 8).set(b); e.vibe_wasm_sysex_in(8); };
const midi = (a, b, c) => e.vibe_wasm_event(5, 0, 0, 0, a | b << 8 | c << 16);
let linked = 0; const wait = (s) => { for (; s > 0; s -= 1) { if (linked) hello(); run(Math.min(s, 1)); } };
const cc = (c, s = 0.06) => { if (linked) hello(); midi(0xBF, c, 127); run(s); midi(0xBF, c, 0); run(0.2); };
const A = 4, BK = 5, K = { ENV: 11, LFO: 12, ARP: 13, FX: 14 };
const all = () => texts().filter((x) => !/^PAGES: /.test(x)).join(), said = (w) => has(w);
const turns = (w, id, yes) => { const a = all(); enc(id, 1); run(0.2); const b = all(), d = a !== b; ok(d === yes, `${w}: ${id === A ? 'A' : 'B'} ${yes ? 'turns the page' : 'changes nothing'}`); };
boot(); run(2.5); e.lg_test_ctl(255); btn(B.RETURN); run(0.3);
{ const st = () => [texts().find((x) => /^BANK \d+\/\d+$/.test(x)), texts().find((x) => /^\d+\/16$/.test(x))].join(' '), only = (w, k, f) => { const x = st().split(' '); f(); run(3); const y = st().split(' '); ok(x[k] !== y[k] && (k === 1 || x[1] === y[1]), `STAGE: ${w} [${x.join(' ')} to ${y.join(' ')}]`); };
  only('> the preset', 2, () => btn(20)); only('< the preset', 2, () => btn(18)); only('B the preset', 2, () => enc(BK, 1)); only('A the bank', 1, () => enc(A, 1)); only('A back', 1, () => enc(A, -1)); }
for (const [w, key] of Object.entries(K)) { btn(key); run(1); turns(w, A, true); run(3); turns(w, BK, false); ok(said('PAGES: A'), `${w}: B says PAGES: A`); pic(w); run(3); ok(!said('PAGES: A'), `${w}: and it goes`); }
const g = e.lg_test_lang(0); for (let i = 0; i < g; i++) { e.lg_test_lang(i); run(1); enc(BK, 1); const m = texts().find((x) => /: A$/.test(x)); ok(!!m, `language ${i}: ${m}`); pic(`lang-${i}`); run(3); } e.lg_test_lang(0);
btn(B.SEQ); run(1); turns('GROOVE', A, true); run(3); turns('GRID', BK, false); ok(said('PAGES: A'), 'GRID: B says so'); run(3);
turns('GRID', A, true); btn(B.ENTER); btn(B.ENTER); run(3); ok(has('MY KIT K1'), 'in a kit of the user\'s'); turns('kit SOUND', BK, false); ok(said('PAGES: A'), 'kit: B says so'); run(3);
turns('kit SOUND', A, true); ok(has('DELETE'), 'kit: MORE'); touch(46, 54); ok(!has('DELETE'), 'a touch on SOUND'); touch(130, 54); ok(has('DELETE'), 'a touch on MORE'); btn(B.RETURN); btn(B.RETURN);
btn(B.RETURN); btn(B.RETURN); run(0.5); btn(B.RETURN); run(3); ok(has(/^(ENTER: BANK PRESETS|NOT SAVED: HOLD DATA PUSH)$/), 'STAGE'); 
btn(B.ENTER); run(1);
turns('BANK PRESETS', BK, true); ok(has('BANK PRESETS') && !said('PAGES: A'), 'B: the rows, nothing said'); turns('BANK PRESETS', A, true); pic('lists');
btn(B.F1); run(1); turns('GLO', A, true); turns('GLO', BK, true); ok(!said('PAGES: A'), 'GLO: nothing said'); btn(B.F1); run(1);
btn(B.RETURN); btn(B.RETURN); btn(K.ENV); run(1);
model = 1; linked = 1; hello(); wait(4); enc(BK, 1); ok(said('PAGES: K2') || said('PAGES: A'), `an SMK: ${texts().find((x) => /^PAGES/.test(x))}`); pic('SMK'); linked = 0; run(12);
model = 3; linked = 1; hello(); wait(4); { const a = all(); midi(0xBF, 93, 1); run(0.2); ok(all() === a && !has(/^PAGES/), "a Launchkey's second knob: nothing"); hello(); cc(91); ok(all() !== a, 'its >: the next page'); pic('Launchkey'); }
console.log(fails ? `select: ${fails} FAILED` : 'select: PASSED');
process.exit(fails ? 1 : 0);
