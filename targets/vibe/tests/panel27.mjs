// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF 2.7 on VIBE: the synths' panels (v_page.c vp_panel) and SHOW's volumes, with a translated controller hosted
// (a Launchkey by lnp-host: HELLO's model 3). For each engine: every row of its panel is reached and drawn natively,
// each of KNOB 1-4 with something under it says its name and value to the controller (TEXT 5, VALUE), the page's name is
// not the core's "PANEL"; a touch on the other row goes to it. SHOW: a wheel's and a controller's volume said, given back.
//   sh targets/vibe/tests/mem25_build.sh . /tmp/m27.wasm && node targets/vibe/tests/panel27.mjs /tmp/m27.wasm [outdir]
import fs from 'fs';
const [, , wasmFile, dir] = process.argv;
let inst, fails = 0; const files = new Map();
inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(wasmFile)), { env: { vibe_host_log: () => {}, vibe_host_request: () => {},
  vibe_host_store: (op, np, nl, dp, len) => { const name = Buffer.from(inst.exports.memory.buffer, np, nl).toString(), f = files.get(name);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(inst.exports.memory.buffer, dp, n).set(f.subarray(0, n)); return n; }
    if (op === 1) { files.set(name, Buffer.from(new Uint8Array(inst.exports.memory.buffer, dp, len).slice())); return 0; }
    if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(name); return 0; } if (op === 4) return 0; return -1; } } });
const e = inst.exports, ok = (c, m) => { if (!c) fails++; if (!c || process.env.V) console.log(`${c ? 'ok  ' : 'FAIL'} ${m}`); return c; };
const src = fs.readFileSync(`${process.env.VIBE_SDK || '../vibe-fm-sdk'}/tools/wasmtest.mjs`, 'utf8'), sr = 48000, block = 128, midiOut = [];
eval(src.match(/function midiDrain\(b\) \{[\s\S]*?\n\}/)[0].replace('function midiDrain', 'globalThis.midiDrain = function'));
let t = 0; const txt = [], step = (s) => { for (let i = Math.max(1, Math.round(s * 375)); i > 0; i--, t++) { e.vibe_wasm_audio(block, 0); midiDrain(t); if (t % 6 === 0) e.vibe_wasm_draw(); }
  for (const o of midiOut.splice(0)) { const b = o.bytes; if (b[4] === 5) txt[b[5]] = String.fromCharCode(...b.slice(6, -1)); if (b[4] === 10) txt[10] = [b[5], b[6], b[7], String.fromCharCode(...b.slice(8, -1))]; } };
const midi = (a, b, c) => e.vibe_wasm_event(5, 0, 0, 0, a | b << 8 | c << 16), btn = (id, h = 0.06) => { e.vibe_wasm_event(3, id, 1, 0, 0); step(h); e.vibe_wasm_event(3, id, 0, 0, 0); step(0.12); };
const touch = (x, y) => { e.vibe_wasm_event(16, 0, 1, y * 512 + x, 0); step(0.05); e.vibe_wasm_event(16, 2, 0, y * 512 + x, 0); step(0.15); };
const hello = () => { const b = [0xF0, 0x7D, 0x4C, 0x50, 0x07, 0x01, 0x03, 0x03, 0xF7]; new Uint8Array(e.memory.buffer, e.vibe_wasm_sysex_buf(), b.length).set(b); e.vibe_wasm_sysex_in(b.length); };
const view = () => { const v = e.lnp_vibe_view(); return [v & 255, v >>> 8]; };
e.vibe_wasm_init(sr); step(2.5); btn(16); hello(); step(0.4);
const ENG = [0, 2, 4, 5, 7, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29];
let rowsAll = 0, said = 0;
for (const en of ENG) {
  hello(); const got = e.m_engine(en); step(0.3);
  if ((got & 255) !== en || got >>> 8) continue;                 // (not in this build)
  touch(240, 100); if (view()[0] !== 3) touch(240, 100);
  step(0.3);
  if (!ok(view()[0] === 3, `engine ${en}: EDIT opens (view ${view()})`)) continue;
  const names = []; let rows = 0, last = -1;
  for (let i = 0; i < 9; i++) {
    const p = view()[1]; if (p === last || e.m_prow() < 0) break; last = p; rows++;
    names.push(txt[2]); ok(txt[2] && !/PANEL/.test(txt[2]), `engine ${en} row ${rows}: the controller's page name "${txt[2]}"`);
    for (let k = 0; k < 4; k++) {                                 // CC 116-119, channel 16: its KNOB 1-4, relative
      txt[5] = txt[10] = null; midi(0xBF, 116 + k, 1); step(0.13); midi(0xBF, 116 + k, 127); step(0.13);
      if (txt[5]) { said++; ok(txt[10] && txt[10][0] === k + 4 && / /.test(txt[5]) && txt[5].startsWith(txt[10][3].split('|')[0]), `engine ${en}: ${txt[5]} | ${txt[10]}`); }
    }
    hello(); btn(2); step(0.25);                                  // F3: PAGE >
  }
  rowsAll += rows; ok(rows >= 1, `engine ${en}: ${rows} rows: ${[...new Set(names)].join(', ')}`);
  console.log(`engine ${en}: ${rows} rows: ${[...new Set(names)].join(' / ')}`);
  for (let i = 0; i < 4 && view()[0] !== 1; i++) btn(16);
}
ok(said > 100, `the controller told ${said} values`);
// a touch: the other row, and back
hello(); e.m_engine(14); step(0.3); touch(240, 100); if (view()[0] !== 3) touch(240, 100);
{ const a = view()[1]; touch(200, 180); const b = view()[1]; touch(200, 100); ok(b === a + 1 && view()[1] === a, `a touch on the row below: ${a} > ${b} > ${view()[1]}`); }
for (let i = 0; i < 4 && view()[0] !== 1; i++) btn(16);
// SHOW: the preset's and the drums' volume, by the unit and by the controller's left knobs; given back
const lv = () => [e.m_level(0), e.m_level(3)];
e.m_open_bank(0); step(0.3);
const was = lv(); btn(16, 3.3); hello(); step(0.3);
for (const [what, f, i, w] of [['A', () => e.vibe_wasm_event(4, 4, 0, -1, 0), 0, 'PRESET'], ['DATA', () => e.vibe_wasm_event(4, 6, 0, -1, 0), 1, 'DRUMS'],
  ["the controller's third", () => midi(0xBF, 94, 126), 0, 'PRESET'], ["the controller's fourth", () => midi(0xBF, 95, 126), 1, 'DRUMS']]) {
  const a = lv(); txt[3] = txt[5] = ''; f(); step(0.35); const b = lv();
  ok(b[i] < a[i] && b[1 - i] === a[1 - i], `SHOW, ${what}: ${a} > ${b}`); ok([txt[3], txt[5]].includes(`${w} VOL ${Math.trunc(b[i] * 100 / 127)}%`), `  said: "${txt[3]}" / "${txt[5]}"`);
}
for (const [what, f] of [['B', () => e.vibe_wasm_event(4, 5, 0, 1, 0)], ["the controller's second", () => midi(0xBF, 93, 1)], ['>', () => btn(20)], ['<', () => btn(18)]]) {   // (< >: QA S27-09)
  const p = txt[4]; f(); step(0.5); ok(txt[4] !== p, `SHOW, ${what}: the preset, ${p} > ${txt[4]}`);
}
btn(16, 3.3); step(0.3); ok(lv().join() === was.join(), `SHOW left: ${lv()}, as before (${was})`);
ok(was[0] > 0, 'levels read');
console.log(fails ? `panel27: ${fails} FAILED` : `panel27: PASSED (${rowsAll} rows, ${said} values said)`); process.exit(fails ? 1 : 0);
