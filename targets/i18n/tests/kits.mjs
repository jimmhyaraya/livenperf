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
let out = 0;
if (outDir) fs.mkdirSync(outDir, { recursive: true }), out = fs.openSync(`${outDir}/log.jsonl`, 'w');
const shot = (name) => {                                   // every language of the screen as it is, then back
  if (!out) return;
  const m = new Uint8Array(e.memory.buffer).slice(), id = String(ns++).padStart(2, '0') + '-' + name, n = e.lg_test_lang(0);
  for (let g = 0; g < n; g++) { e.lg_test_lang(g); e.lg_log_take(); fb = e.vibe_wasm_draw(); fs.writeSync(out, JSON.stringify({ screen: id, path: name, lang: g, log: take() }) + '\n'); png(`${outDir}/${id}-${g}.png`); }
  new Uint8Array(e.memory.buffer).set(m); draw();
};
const knob = (n, v) => enc(n - 1, v);
boot(); run(2.5);
if (process.env.CTL) e.lg_test_ctl(+process.env.CTL);
const toKit = () => { for (let i = 0; i < 6 && !has(/^ENTER: (COPY|EDIT)/) && !has(/^MY KIT/); i++) btn(B.SEQ); };
toKit();
ok(has('ENTER: COPY TO EDIT') && !has('COPY'), 'KIT: a factory kit is copied to edit it');
shot('kit');
btn(B.ENTER);
ok(has(/^COPY KIT .*\?$/) && has(/^16 OF 16 FREE$/), 'ENTER asks');
shot('copy');
btn(B.RETURN);
ok(has('ENTER: COPY TO EDIT'), 'RETURN: no');
btn(B.ENTER); touch(350, 240);
ok(has('ENTER: COPY TO EDIT'), 'a touch on CANCEL: no');
btn(B.ENTER); knob(1, 3); btn(B.PLAY); btn(B.PLAY);
ok(has(/^COPY KIT .*\?$/), 'a question waits for its answer');
touch(100, 240);
ok(has('MY KIT K1') && has('USED IN 1 BANK') && has('THE KIT ITSELF: ALL ITS BANKS'), 'a touch on COPY AND EDIT: in K1');
shot('sound');
knob(3, 2); knob(4, -1); knob(1, 2); knob(2, 1);
ok(has('SNARE') && has('FROM'), 'its knobs');
shot('sound-edited');
btn(B.RETURN); shot('left-edited'); toKit();
if (!has(/^MY KIT/)) shot('kit-mine'), btn(B.ENTER);
ok(has(/^MY KIT/), 'ENTER on a K: in it');
touch(130, 54);
ok(has('NAME') && has('DELETE'), 'a touch on MORE');
shot('more');
btn(B.F4);
ok(has('KIT NAME') && has('DONE'), 'the key NAME');
for (const [x, y] of [[20, 80], [60, 80], [100, 80]]) touch(x, y);
shot('name');
btn(B.ENTER);
ok(has('K1 ABBCO') && has('DELETE'), 'ENTER: the name kept, MORE');
btn(B.DATA, 1.2); run(0.2);
 shot('saved');
run(3); shot('more-saved');
btn(B.F6);
ok(has(/^DELETE K1\?$/), 'the key DELETE asks'); shot('delete');
btn(B.RETURN);
ok(has('MY KIT K1'), 'RETURN: no');
btn(B.F5); ok(has(/^COPY K1\?$/), 'the key COPY asks'); shot('copy-mine'); btn(B.ENTER);
ok(has('MY KIT K2'), 'the copy, K2');
knob(3, 1); touch(130, 54); btn(B.F5); ok(has('EDITS GO TO THE COPY'), 'a copy of an edited kit says where the edits go'); shot('copy-edited'); btn(B.RETURN);
touch(46, 54); knob(3, -1);
knob(3, 1); btn(B.RETURN, 3.4); run(0.3); shot('show'); btn(B.RETURN); run(0.5); btn(B.RETURN); toKit(); knob(3, 1);                          // (what the bank adds; then 16 kits)
btn(B.SEQ); const drum = () => has('TUNE, DECAY: THIS BANK');
for (let i = 0; i < 6 && !drum(); i++) btn(B.SEQ);
if (!drum()) { btn(B.RETURN); for (let i = 0; i < 6 && !drum(); i++) touch(298, 54); }
ok(drum(), 'DRUM: the bank\'s own TUNE, DECAY'); knob(2, 3); knob(3, -2); shot('drum');
touch(214, 54); shot('kit-tuned');
if (has(/^ENTER: EDIT/)) btn(B.ENTER);
ok(has(/^THIS BANK ADDS TUNE \+3 DECAY -2$/), 'in the kit: what the bank adds'); shot('bank-adds');
for (let i = 0; i < 18 && !has('16 KITS FULL'); i++) { if (has(/^MY KIT/)) touch(130, 54); btn(B.F5); if (!has('16 KITS FULL')) btn(B.ENTER); if (has('KIT NOT SAVED: AGAIN')) btn(B.ENTER); }
ok(has('16 KITS FULL'), 'the 17th copy: full'); shot('full');
touch(240, 240); ok(has(/^MY KIT/), 'BACK');
btn(B.F6); btn(B.F1); ok(has(/^DELETE K\d+\?$/), 'F1 (a controller\'s GLO) answers nothing'); btn(B.ENTER); run(0.2);
ok(has('KIT DELETED'), 'deleted'); shot('deleted');
run(4); btn(B.RETURN); run(0.3); e.lg_test_hidden(); run(1); toKit();
ok(has('NOT IN LIST') && has('ENTER: COPY TO KEEP IT'), 'a bank of a hidden kit'); shot('hidden');
knob(1, 1);
ok(has(/^WAS /) && has(/^TURN BACK FOR /), 'turned away from it'); shot('hidden-was');
btn(B.DATA, 1.2); run(0.2);
ok(has(/ LEAVES\?$/) && has(/ IS NOT IN THE LIST$/), 'the bank saved: the kit leaves?'); shot('leaves');
btn(B.RETURN); ok(has(/^WAS /), 'RETURN: not saved');
btn(B.DATA, 1.2); touch(100, 240); run(0.2);
ok(has('BANK SAVED'), 'a touch on SAVE THE BANK');
console.log(fails ? `kits: ${fails} FAILED` : 'kits: PASSED');
process.exit(fails ? 1 : 0);
