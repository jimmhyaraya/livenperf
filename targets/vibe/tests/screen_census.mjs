// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF on VIBE: the screen census. A breadth-first walk of the VIBE's controls from the start (the wasm memory is
// saved and restored per state), lnp_vibe_view() after every draw: which screens (PAGES[] index) are native and which
// still show the FM-1's picture (view 0), and the shortest way there. One PNG per screen found.
//   node targets/vibe/tests/screen_census.mjs census.wasm pages.json outdir [depth]   (build_census.sh does it all)
// pages.json: [[title, fam, scope, graph], ...] as compiled (the preprocessed PAGES[] of params.c).
import fs from 'fs';
import zlib from 'zlib';
const [, , wasmFile, pagesFile, outDir = '/tmp/census', depthArg = '7'] = process.argv;
const PAGES = JSON.parse(fs.readFileSync(pagesFile, 'utf8')), MAXD = +depthArg;
fs.mkdirSync(outDir, { recursive: true });
let inst; const files = new Map();
inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(wasmFile)), { env: {
  vibe_host_log: () => {}, vibe_host_request: () => {},
  vibe_host_store: (op, np, nl, dp, len) => { const name = Buffer.from(inst.exports.memory.buffer, np, nl).toString(), f = files.get(name);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(inst.exports.memory.buffer, dp, n).set(f.subarray(0, n)); return n; }
    if (op === 1) { files.set(name, Buffer.from(new Uint8Array(inst.exports.memory.buffer, dp, len))); return 0; }
    if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(name); return 0; } if (op === 4) return 0; return -1; } } });
const e = inst.exports, sr = 48000, block = 128;
e.vibe_wasm_init(sr);
let fb = 0, t = 0;
const run = (s) => { const nb = Math.max(1, Math.round(s * sr / block)); for (let i = 0; i < nb; i++, t++) { e.vibe_wasm_audio(block, 0); if (t % 12 === 0) fb = e.vibe_wasm_draw(); } fb = e.vibe_wasm_draw(); };
const B = { F1: 0, F2: 1, F3: 2, F4: 3, F5: 4, F6: 5, ENTER: 9, K1: 10, K2: 11, K3: 12, K4: 13, K5: 14, K6: 15, RETURN: 16, LEFT: 18, MENU: 19, RIGHT: 20, PLAY: 23, DATA: 24 };
const btn = (id, hold = 0.06) => { e.vibe_wasm_event(3, id, 1, 0, 0); run(hold); e.vibe_wasm_event(3, id, 0, 0, 0); run(0.12); };
const enc = (id, v) => { e.vibe_wasm_event(4, id, 0, v, 0); run(0.12); };
const ACT = {
  'SEL(K1)': () => btn(B.K1), 'ENV(K2)': () => btn(B.K2), 'LFO(K3)': () => btn(B.K3), 'ARP(K4)': () => btn(B.K4), 'FX(K5)': () => btn(B.K5), 'SEQ(K6)': () => btn(B.K6),
  'GLO(MENU)': () => btn(B.MENU), 'RETURN': () => btn(B.RETURN), 'SAVE(DATA)': () => btn(B.DATA), 'ENTER': () => btn(B.ENTER),
  'A+': () => enc(4, 1), 'A-': () => enc(4, -1), 'B+': () => enc(5, 1), 'B-': () => enc(5, -1), 'DATA+': () => enc(6, 1),
  'F1': () => btn(B.F1), 'F2': () => btn(B.F2), 'F3': () => btn(B.F3), 'F4': () => btn(B.F4), 'F5': () => btn(B.F5), 'F6': () => btn(B.F6),
  'RETURN 3s': () => btn(B.RETURN, 3.2),
  'K1+': () => enc(0, 1), 'K1-': () => enc(0, -1), 'K2+': () => enc(1, 1), 'K2-': () => enc(1, -1),
  'K3+': () => enc(2, 1), 'K3-': () => enc(2, -1), 'K4+': () => enc(3, 1), 'K4-': () => enc(3, -1),
  'DATA-': () => enc(6, -1), 'LEFT': () => btn(B.LEFT), 'RIGHT': () => btn(B.RIGHT), 'PLAY': () => btn(B.PLAY),
  'HOME(host)': () => btn(17), 'SAVE held': () => btn(B.DATA, 1.5), 'ENTER held': () => btn(B.ENTER, 1.5),
};
run(3.0);   // boot
btn(17);    // (the first start's quick start: any control closes it)
const touch = (x, y) => { e.vibe_wasm_event(16, 0, 1, y * 512 + x, 0); run(0.06); e.vibe_wasm_event(16, 2, 0, y * 512 + x, 0); run(0.2); };
const PREFIX = (process.env.PREFIX || '').split(',').filter(Boolean);   // ("T@x:y": a touch at x, y)
for (const a of PREFIX) { const m = /^T@(\d+):(\d+)$/.exec(a); if (m) ACT[a] = () => touch(+m[1], +m[2]); }   // a scenario's start: these actions first (the census from there)
for (const a of PREFIX) { if (!ACT[a]) throw new Error('no action ' + a); ACT[a](); }
const view = () => { const v = e.lnp_vibe_view(); return [v & 255, v >>> 8]; };
const head = () => (e.lnp_census_state ? e.lnp_census_state() : 0) >>> 0;   // (census_main.c: the overlays)
function png(file) {
  const px = new Uint16Array(e.memory.buffer, fb, 480 * 320), raw = Buffer.alloc(320 * 1441);
  for (let y = 0; y < 320; y++) for (let x = 0; x < 480; x++) { const v = px[y * 480 + x], o = y * 1441 + 1 + x * 3; raw[o] = (v >> 11) << 3; raw[o + 1] = ((v >> 5) & 63) << 2; raw[o + 2] = (v & 31) << 3; }
  const tab = []; for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; tab[n] = c >>> 0; }
  const crc = (b) => { let r = -1; for (const x of b) r = tab[(r ^ x) & 255] ^ (r >>> 8); return (r ^ -1) >>> 0; };
  const chunk = (ty, d) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(ty), d]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([l, td, c]); };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(480, 0); ih.writeUInt32BE(320, 4); ih[8] = 8; ih[9] = 2;
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ih), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
}
// snapshots: the whole linear memory (the stack pointer is back at its base between calls)
const snap = () => Buffer.from(new Uint8Array(e.memory.buffer).slice());
const restore = (m) => { new Uint8Array(e.memory.buffer).set(m); };
const VIEWS = ['FM-1 picture', 'STAGE/SHOW', 'BROWSE', 'sound page', 'GLO', 'drums/GROOVES', 'SETLIST/SONG', 'NAME', 'PUT ON', 'SOUNDS',
  'PICK/SETLIST/ASK', 'NEW/SEND TO/DR'];   // (livenperf.c v_view; the host's CONTROLS help shows as 0 with 'help')
const SB = ['stage', 'show', 'show-list', 'pick', 'ask', 'guide', 'home', 'menu', 'put-on', 'user-sub', 'user-rename', 'lconf', 'drum', 'help', 'spk', 'sheet'];
const STATE = (h) => SB.filter((_, i) => h >> i & 1).concat(h >>> 16 ? ['browse-g' + (h >>> 16)] : []).join(',');
const found = new Map();      // key -> {view, page, path, head}
const key = (v, p, h) => `${v[0]}:${(h & 1) ? 'stage' : p}:${h}`;   // (in STAGE / SHOW the page under it does not show)
let frontier = [{ mem: snap(), path: [] }];
const record = (path) => { const v = view(), h = head(), k = key(v, v[1], h); if (found.has(k)) return false;
  const n = found.size; found.set(k, { view: v[0], page: v[1], st: h, path: path.slice(), shot: `s${String(n).padStart(3, '0')}` }); png(`${outDir}/s${String(n).padStart(3, '0')}.png`); return true; };
record([]);
for (let d = 0; d < MAXD && frontier.length; d++) {
  const next = [];
  for (const s of frontier) for (const [name, f] of Object.entries(ACT)) {
    restore(s.mem); f();
    if (record([...s.path, name])) next.push({ mem: snap(), path: [...s.path, name] });
  }
  frontier = next;
  process.stderr.write(`depth ${d + 1}: ${found.size} screens, frontier ${next.length}\n`);
}
const rows = [...found.values()].sort((a, b) => a.page - b.page || a.view - b.view);
const out = rows.map((r) => ({ page: r.page, title: PAGES[r.page] ? PAGES[r.page][0] : '?', fam: PAGES[r.page] ? PAGES[r.page][1] : '?', graph: PAGES[r.page] ? PAGES[r.page][3] : '?',
  view: VIEWS[r.view] || 'view ' + r.view, state: STATE(r.st), from: [...PREFIX, ...r.path].join(' > ') || '(start)', shot: r.shot }));
fs.writeFileSync(`${outDir}/census.json`, JSON.stringify(out, null, 1));
const seen = new Set(rows.map((r) => r.page));
const never = PAGES.map((p, i) => [i, p]).filter(([i]) => !seen.has(i)).map(([i, p]) => `${i} ${p[0]} (${p[1]}, ${p[3]})`);
fs.writeFileSync(`${outDir}/never.txt`, never.join('\n') + '\n');
for (const r of out) console.log(`${String(r.page).padStart(2)} ${r.title.padEnd(10)} ${r.view.padEnd(14)} ${r.state.padEnd(22)} ${r.shot}  ${r.from}`);
console.log('never reached:', never.length); for (const n of never) console.log('  ' + n);
