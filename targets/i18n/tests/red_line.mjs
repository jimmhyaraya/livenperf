// SPDX-License-Identifier: GPL-3.0-only
// (2.5.1, UX's rule of the red mark) STAGE's red line, GLO's THE REST and GROOVE (KNOB 3 LEVEL, no 4th value, SEQ lit) on the VIBE alone, with an
// SMK-37 and with a Launchkey: each names its own buttons; gone when saved; the drums' mute is no edit, kept from GROOVE only.
//   node targets/i18n/tests/red_line.mjs build/i18n/census.wasm [outdir: pictures]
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
const B = { F1: 0, F4: 3, F5: 4, F6: 5, ENTER: 9, SEQ: 15, ENV: 11, RETURN: 16, PLAY: 23, DATA: 24 };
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
const said = () => last.split('\n').filter((l) => l[0] === 'T' || l[0] === 'R').map((l) => l.split('\t')).map((c) => ({ x: +c[1], y: +c[2], w: +c[3], c: +c[6], en: c[7], t: c[8] }));
const line = () => said().filter((x) => x.y === 260 && x.c === RED).map((x) => x.t).join();
const KNOB1 = 0, KNOB3 = 2, RED = 0xE0664A, K = { 0: ['DATA PUSH', 'ENTER'], 1: ['PARA', 'PARA'], 2: ['ENTER', 'ENTER'] }, N = ['VIBE', 'SMK-37', 'Launchkey'];
const stage = () => { for (let i = 0; i < 5; i++) btn(B.RETURN); wait(3); };
const save = () => { btn(B.DATA, 1.3); };
for (const c of [0, 1, 2]) {
  files.clear(); boot(); run(2.5); e.lg_test_ctl(255); linked = c > 0; model = c === 2 ? 3 : 1; if (linked) hello(); wait(2); stage();
  const [HOLD, OPEN] = K[c], w = N[c];
  ok(!line(), `${w}: nothing to save, no red line`); pic(`${w}-stage`);
  // the bank: the drums' level by GROOVE's KNOB 3 (a Launchkey: its knob 4)
  btn(B.SEQ); for (let i = 0; i < 4 && !has('GRV'); i++) btn(B.SEQ); wait(3); ok(has('GRV'), `${w}: GROOVE`); pic(`${w}-groove`);
  const kn = said().filter((x) => x.y >= 222 && x.y < 282 && x.x > 360); ok(!kn.some((x) => x.x > 370), `${w}: GROOVE: no 4th value [${kn.map((x) => x.t).join()}]`);
  ok(has(c === 2 ? 'BPM' : 'LEVEL'), `${w}: KNOB 3 is ${c === 2 ? 'BPM' : 'LEVEL'}`);
  const v = e.lg_test_grvled(); ok((v & 15) === 3 && (v >> 4 & 15) < 3, `${w}: SEQ lit, not SAVE (${v & 15}, ${v >> 4 & 15}; the controller's ${v >> 8 & 15}, ${v >> 12 & 15})`);
  if (c) ok((v >> 8 & 15) === 3 && (v >> 12 & 15) < 3, `${w}: the controller's the same`);
  if (c === 2) { hello(); midi(0xBF, 95, 5); run(0.3); } else enc(KNOB3, -6);
  wait(3); pic(`${w}-level`); if (c < 2) ok(has(/^\d+%$/), `${w}: LEVEL whole [${texts().filter((x) => /%/.test(x)).join()}]`); stage();
  ok(line() === `NOT SAVED: HOLD ${HOLD}`, `${w}: the bank: ${line()}`); pic(`${w}-red-bank`);
  save(); run(0.5); pic(`${w}-saved`); wait(5); ok(!line(), `${w}: held, saved, no red line`);
  // GLO: under SAVING, what saves by itself and the rest
  btn(B.F1); for (let i = 0; i < 12 && !has('SAVING'); i++) enc(4, 1); wait(3); const rest = said().find((x) => /THE REST/.test(x.en));
  ok(rest && rest.t === `GRID, BPM, NAME  THE REST: HOLD ${HOLD}`, `${w}: GLO: ${rest && rest.t}`); pic(`${w}-glo`);
  for (let l = 1; l < 10; l++) { e.lg_test_lang(l); wait(0.4); const r = said().find((x) => /^SAVING$/.test(x.en)), h = r && said().find((x) => x.y === r.y + 17); ok(h && h.t.includes(HOLD) && !/\.\.$/.test(h.t), `${w}: GLO, language ${l}: ${h && h.t}`); if (l === 5) pic(`${w}-glo-lang5`); }
  e.lg_test_lang(0); btn(B.F1); stage();
  // a preset
  btn(B.ENV); wait(1); enc(KNOB1, 4); stage();
  // HOME held to SHOW with it: said, and held again it goes in, at 3 s, however long it is held (UX, 23-dec)
  const home = (s) => { if (!c) return btn(B.RETURN, s); hello(); midi(0xBF, 108, 127); wait(s); midi(0xBF, 108, 0); run(0.3); };
  for (const s2 of [3.4, 6]) { home(3.4); ok(has('PRESET NOT SAVED: AGAIN') && !has('SHOW'), `${w}: held to SHOW: PRESET NOT SAVED: AGAIN`); home(s2); wait(3); ok(has('SHOW'), `${w}: held again ${s2} s: SHOW`); home(3.4); wait(3); ok(!has('SHOW'), `${w}: and back`); if (line() === '') { btn(B.ENV); wait(1); enc(KNOB1, 4); stage(); } }
  ok(line() === `PRESET: ${OPEN}, HOLD ${HOLD}`, `${w}: a preset: ${line()}`); pic(`${w}-red-preset`);
  for (const l of [1, 2, 3, 4, 5, 6, 7, 8, 9]) { e.lg_test_lang(l); wait(0.4); const r = said().filter((x) => x.y === 260), a = r.find((x) => x.c === RED), p = r.find((x) => x.c !== RED);
    ok(a && a.t !== a.en && a.t.includes(HOLD) && a.t.split(OPEN).length - 1 >= (OPEN === HOLD ? 2 : 1) && (c === 1 || !/SAVE|PARA/.test(a.t)) && (!p || a.x + a.w < p.x - p.w), `${w}, language ${l}: ${a && a.t}`); if (l === 2 || l === 9) pic(`${w}-red-lang${l}`); }
  e.lg_test_lang(0); btn(B.ENTER); wait(1); save(); wait(6); stage(); ok(!line(), `${w}: ${OPEN}, ${HOLD} held: saved, no red line [${line()}]`);
  // the drums' mute: no edit; from GROOVE it is saved, and said
  e.lg_test_mute(1); wait(1); ok(!line(), `${w}: the drums muted: no red line`);
  btn(B.SEQ); for (let i = 0; i < 4 && !has('GRV'); i++) btn(B.SEQ); let ms = new Set(); e.vibe_wasm_event(3, B.DATA, 1, 0, 0); for (let i = 0; i < 40; i++) { if (i === 13) e.vibe_wasm_event(3, B.DATA, 0, 0, 0); if (linked && i % 10 === 0) hello(); run(0.1); texts().filter((x) => /IT STARTS|BANK SAVED/.test(x)).forEach((x) => ms.add(x)); if (has('IT STARTS DRUMS MUTED')) pic(`${w}-mute-said`); }
  ok([...ms].join() === 'BANK SAVED,IT STARTS DRUMS MUTED', `${w}: GROOVE, held: ${[...ms].join()}`); e.lg_test_mute(0); stage();
}
console.log(fails ? `red_line: ${fails} FAILED` : 'red_line: PASSED');
process.exit(fails ? 1 : 0);
