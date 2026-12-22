// SPDX-License-Identifier: GPL-3.0-only
// The languages' census: a breadth-first walk of the VIBE's controls as targets/vibe/tests/screen_census.mjs, and on
// every screen every language: the frame's texts and boxes (LG_LOG) and, with PNG=1, its picture.
//   node census_i18n.mjs census.wasm outdir [depth] [seconds]      START="GLO(MENU),A+" the walk begins there
// outdir/texts.json: {English: {n, where, draws: [[x, y, w, font, align, room], ..]}}; outdir/log.jsonl: a line a screen
// and language: {screen, path, lang, log}. check_i18n.py reads both.
import fs from 'fs';
import zlib from 'zlib';
const [, , wasmFile, outDir, depthArg = '8', secArg = '50'] = process.argv;
fs.mkdirSync(outDir, { recursive: true });
let inst; const files = new Map();
inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(wasmFile)), { env: { vibe_host_log: () => {}, vibe_host_request: () => {},
  vibe_host_store: (op, np, nl, dp, len) => { const name = Buffer.from(inst.exports.memory.buffer, np, nl).toString(), f = files.get(name);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(inst.exports.memory.buffer, dp, n).set(f.subarray(0, n)); return n; }
    if (op === 1) { files.set(name, Buffer.from(new Uint8Array(inst.exports.memory.buffer, dp, len).slice())); return 0; }
    if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(name); return 0; } if (op === 4) return 0; return -1; } } });
const e = inst.exports, sr = 48000, block = 128, dec = new TextDecoder();
if (process.env.CAPS) files.set('lnp-host.caps', Buffer.from(process.env.CAPS));   // CAPS=din,ped,fw: the box's keys (DIN OUT, PEDAL, FIRMWARE)
e.vibe_wasm_init(sr);
let fb = 0, t = 0;
const texts = new Map(), NL = process.env.LANGS ? process.env.LANGS.split(',').map(Number) : [...Array(e.lg_test_lang(0)).keys()];
let where = '';
const take = () => { const n = e.lg_log_take(); return dec.decode(new Uint8Array(e.memory.buffer, e.lg_log_ptr(), n).slice()); };
const note = (log) => { for (const l of log.split('\n')) { if (l[0] !== 'T') continue; const c = l.split('\t'), k = c[7];
  let r = texts.get(k); if (!r) texts.set(k, r = { n: 0, where, draws: {} }); r.n++; const g = [c[1], c[2], c[3], c[4], c[5]].join(); r.draws[g] = 1; } };
const draw = () => { e.lg_log_take(); fb = e.vibe_wasm_draw(); const l = take(); note(l); return l; };
const run = (s) => { const nb = Math.max(1, Math.round(s * sr / block)); for (let i = 0; i < nb; i++, t++) { e.vibe_wasm_audio(block, 0); if (t % 12 === 0) draw(); } return draw(); };
const B = { F1: 0, F2: 1, F3: 2, F4: 3, F5: 4, F6: 5, ENTER: 9, K1: 10, K2: 11, K3: 12, K4: 13, K5: 14, K6: 15, RETURN: 16, HOME: 17, LEFT: 18, MENU: 19, RIGHT: 20, PLAY: 23, DATA: 24 };
const btn = (id, hold = 0.06) => { e.vibe_wasm_event(3, id, 1, 0, 0); run(hold); e.vibe_wasm_event(3, id, 0, 0, 0); run(0.1); };
const enc = (id, v) => { e.vibe_wasm_event(4, id, 0, v, 0); run(0.1); };
const ACT = { 'RETURN 3s': () => btn(B.RETURN, 3.2), 'SAVE held': () => btn(B.DATA, 1.5) };
for (const [n, l] of [['K1', 'SEL(K1)'], ['K2', 'ENV(K2)'], ['K3', 'LFO(K3)'], ['K4', 'ARP(K4)'], ['K5', 'FX(K5)'], ['K6', 'SEQ(K6)'], ['MENU', 'GLO(MENU)'], ['RETURN', 'RETURN'], ['DATA', 'SAVE(DATA)'], ['F1', 'F1'],
  ['F2', 'F2'], ['F3', 'F3'], ['F4', 'F4'], ['F5', 'F5'], ['F6', 'F6'], ['PLAY', 'PLAY'], ['HOME', 'HOME(host)'], ['RIGHT', 'RIGHT'], ['LEFT', 'LEFT']]) ACT[l] = () => btn(B[n]);
['K1', 'K2', 'K3', 'K4', 'A', 'B', 'DATA'].forEach((n, i) => { ACT[n + '+'] = () => enc(i, 1); ACT[n + '-'] = () => enc(i, -1); });
const touch = (x, y) => { e.vibe_wasm_event(16, 0, 1, y * 512 + x, 0); run(0.05); e.vibe_wasm_event(16, 2, 0, y * 512 + x, 0); run(0.12); };
run(2.5);
const out = fs.openSync(`${outDir}/log.jsonl`, 'w');
let ns = 0;
function png(file) {
  const px = new Uint16Array(e.memory.buffer, fb, 480 * 320), raw = Buffer.alloc(320 * 1441);
  for (let y = 0; y < 320; y++) for (let x = 0; x < 480; x++) { const v = px[y * 480 + x], o = y * 1441 + 1 + x * 3; raw[o] = (v >> 11) << 3; raw[o + 1] = ((v >> 5) & 63) << 2; raw[o + 2] = (v & 31) << 3; }
  const chunk = (ty, d) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(ty), d]); const c = Buffer.alloc(4); c.writeUInt32BE(zlib.crc32(td)); return Buffer.concat([l, td, c]); };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(480, 0); ih.writeUInt32BE(320, 4); ih[8] = 8; ih[9] = 2;
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ih), chunk('IDAT', zlib.deflateSync(raw, { level: 1 })), chunk('IEND', Buffer.alloc(0))]));
}
if (process.env.CTL) e.lg_test_ctl(+process.env.CTL);      // CTL=2: with a Launchkey (1: an SMK-37)
const seen = new Set();
const snap = () => new Uint8Array(e.memory.buffer).slice();
const restore = (m) => new Uint8Array(e.memory.buffer).set(m);
const FULL = process.env.FULL === '1';                 // every new set of texts is a screen, not only a new page
const norm = (l) => l.split('\n').filter((x) => x[0] === 'T').map((x) => x.split('\t')[7].replace(/[0-9.+-]+/g, '#')).sort().join('|');
function record(path) {
  const v = e.lnp_vibe_view(), h = e.lnp_census_state() >>> 0, l = draw();
  const k = FULL ? norm(l) : `${v & 255}:${h & 1 ? 'stage' : v >>> 8}:${h}`;
  if (seen.has(k)) return false;
  seen.add(k);
  const id = 's' + String(ns++).padStart(4, '0'), m = NL.length > 1 || NL[0] ? snap() : null;
  for (const g of NL) { if (g) e.lg_test_lang(g); e.lg_log_take(); fb = e.vibe_wasm_draw();
    fs.writeSync(out, JSON.stringify({ screen: id, path: path.join(' > ') || '(start)', lang: g, log: take() }) + '\n'); if (process.env.PNG) png(`${outDir}/${id}-${g}.png`); }
  if (m) restore(m);
  return true;
}
record(['quick start']); btn(B.HOME);
if (process.env.NAMES) e.lg_test_names(), run(0.1);
for (const a of (process.env.START || '').split(',').filter(Boolean)) { const m = /^T@(\d+):(\d+)$/.exec(a); if (m) touch(+m[1], +m[2]); else { if (!ACT[a]) throw new Error('no action ' + a); ACT[a](); } }
record([]);
let frontier = [{ mem: snap(), path: [] }];
const t0 = Date.now(), LIM = +secArg * 1000;
for (let d = 0; d < +depthArg && frontier.length && Date.now() - t0 < LIM; d++) {
  const next = [];
  for (const s of frontier) { if (Date.now() - t0 > LIM) break;
    for (const [name, f] of Object.entries(ACT)) { restore(s.mem); where = [...s.path, name].join(' > '); f(); if (record([...s.path, name])) next.push({ mem: snap(), path: [...s.path, name] }); } }
  if (next.length > 120) next.length = 120;
  frontier = next;
  process.stderr.write(`depth ${d + 1}: ${ns} screens, ${texts.size} texts, ${((Date.now() - t0) / 1000) | 0} s\n`);
}
fs.writeFileSync(`${outDir}/texts.json`, JSON.stringify(Object.fromEntries([...texts].map(([k, r]) => [k, { n: r.n, where: r.where, draws: Object.keys(r.draws).map((g) => g.split(',').map(Number)) }])), null, 0));
