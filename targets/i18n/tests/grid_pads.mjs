// SPDX-License-Identifier: GPL-3.0-only
// (2.5) DRUMS > GRID: the VIBE's own pads in reading order, as their lights and as a controller's: the top row (8..15)
// steps 1-8, the bottom 9-16; a pad let go after the page changed leaves no key down; off the GRID, the keys as before.
//   node targets/i18n/tests/grid_pads.mjs build/i18n/census.wasm
import fs from 'fs';
const [, , wasmFile] = process.argv;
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
const hello = () => { const b = [0xF0, 0x7D, 0x4C, 0x50, 7, 1, 3, 0xF7]; new Uint8Array(e.memory.buffer, e.vibe_wasm_sysex_buf(), 8).set(b); e.vibe_wasm_sysex_in(8); };
const midi = (a, b, c) => e.vibe_wasm_event(5, 0, 0, 0, a | b << 8 | c << 16);
let linked = 0; const wait = (s) => { for (; s > 0; s -= 1) { if (linked) hello(); run(Math.min(s, 1)); } };
const cc = (c, s = 0.06) => { if (linked) hello(); midi(0xBF, c, 127); run(s); midi(0xBF, c, 0); run(0.2); };
// n: LIVEnPERF's number, 0..7 the bottom row, 8..15 the top; the VIBE's id counts from the top left
const pad = (n, d) => { e.vibe_wasm_event(1, n ^ 8, d, d ? 0.8 : 0, 0); run(0.1); };
const tap = (n) => { pad(n, 1); pad(n, 0); };
const cell = (s) => new Uint16Array(e.memory.buffer, fb, 480 * 320)[92 * 480 + 74 + 26 * s];   // KICK's row, in the cell
const cells = () => Array.from({ length: 16 }, (_, s) => cell(s));
const diff = (a, b) => a.map((v, i) => (v !== b[i] ? i + 1 : 0)).filter(Boolean).join();
const lit = () => { const f = new Float32Array(e.memory.buffer, e.vibe_wasm_leds(), 16); return Array.from(f); };
const page = (name) => { touch({ GRID: 130, KIT: 226 }[name], 54); run(0.2); return on(name); };
const on = (name) => has({ GRID: 'STEP', KIT: 'REVERB' }[name]);
boot(); run(2.5); e.lg_test_ctl(255); btn(B.RETURN); run(0.3);
for (let i = 0; i < 6 && !(texts().includes('PADS') && texts()[texts().indexOf('PADS') + 1] === 'STAGE'); i++) btn(B.F4);
ok(texts()[texts().indexOf('PADS') + 1] === 'STAGE', 'PADS: STAGE'); run(2);
// (2.5) a function pad: one press, one hit; what bounces, softer, as the finger lifts is not a second one (STAGE's DRUMS)
const hit = (v, on = 0.06, off = 0.012) => { e.vibe_wasm_event(1, 3 ^ 8, 1, v, 0); run(on); e.vibe_wasm_event(1, 3 ^ 8, 0, 0, 0); run(off); };
hit(0.8); hit(0.2); run(0.3); ok(has('MUTED'), 'a pad that bounces: one hit'); run(3);
hit(0.8); run(0.3); ok(!has('MUTED'), 'again: back'); hit(0.8, 0.06, 0.15); hit(0.8, 0.06, 0.3); ok(!has('MUTED'), 'two taps: two hits'); run(3);
btn(B.SEQ); btn(B.SEQ); run(0.5); ok(page('GRID'), 'DRUMS > GRID'); run(3);
let was = cells();
for (const [n, st] of [[0, 9], [8, 1], [15, 8], [7, 16]]) { tap(n); run(0.2); ok(diff(was, cells()) === `${st}`, `the VIBE's own pad ${n}: step ${st} [${diff(was, cells())}]`);
  const l0 = lit(); tap(n); run(0.2); ok(!diff(was, cells()), `again: step ${st} back`); const l1 = lit();
  ok(diff(l0, l1).split(',').includes(`${(n ^ 8) + 1}`), `its light is the same pad's [the VIBE's ${diff(l0, l1)}]`); }
ok(e.lg_test_notes() === 0, 'no key down');
pad(8, 1); ok(e.lg_test_notes() !== 0, 'pad 8 held'); btn(B.RETURN); run(0.3); ok(!on('GRID'), 'the page left with it held'); pad(8, 0); ok(e.lg_test_notes() === 0, 'let go on another page: no key left down');
btn(B.SEQ); if (!has('GROOVE')) btn(B.SEQ); page('KIT'); run(0.3); pad(3, 1); page('GRID'); pad(3, 0); ok(on('GRID') && e.lg_test_notes() === 0, 'pressed on KIT, let go on the GRID: no key left down');
hello(); linked = 1; wait(3); ok(on('GRID'), 'a Launchkey on the GRID'); was = cells();
const step = () => { const x = texts(); return [x[x.indexOf('STEP') + 1], x[x.indexOf('HIT') + 1]].join(' '); };
for (const [note, st] of [[36, 9], [40, 13], [44, 1], [51, 8]]) { const press = () => { hello(); midi(0x9F, note, 100); run(0.1); midi(0x8F, note, 0); run(0.2); return step(); }, a = press(), b = press();
  ok([a, b].sort().join() === `${st} --,${st} ON`, `the contract's pad ${note - 36}: step ${st}, on and off [${a}, ${b}]`); }
ok(e.lg_test_notes() === 0, 'no key down at the end');
// (2.5, QA) a hit that bounces, softer, 10 ms after it was let go: the step changes once; notes end to end, as loud, every
// one counts. The VIBE's own pads (id ^ 8) and a controller's (channel 16, note 36 + n)
for (const [who, ev] of [["the VIBE's", (n, v) => e.vibe_wasm_event(1, n ^ 8, v ? 1 : 0, v / 127, 0)], ["a controller's", (n, v) => { hello(); midi(v ? 0x9F : 0x8F, 36 + n, v); }]]) {
  const p = (v, on, off) => { ev(12, v); run(on); ev(12, 0); if (off) run(off); }, lit5 = () => step() === '5 ON';
  p(100, 0.06, 0.4); let a = lit5();
  p(100, 0.06, 0.01); p(40, 0.03, 0.4); ok(lit5() !== a, `${who}: a bounce changes the step once`);
  for (const [k, on, off, w] of [[7, 0.125, 0, 'end to end'], [8, 0.125, 0, 'end to end'], [7, 0.06, 0.065, 'half as long'], [7, 0.05, 0.05, 'fast']]) {
    a = lit5(); for (let q = 0; q < k; q++) p(100, on, off); run(0.4); ok((lit5() !== a) === !!(k & 1), `${who}: ${k} hits ${w}: every one`); }
}
console.log(fails ? `grid_pads: ${fails} FAILED` : 'grid_pads: PASSED');
process.exit(fails ? 1 : 0);
