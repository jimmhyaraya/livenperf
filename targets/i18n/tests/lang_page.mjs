// SPDX-License-Identifier: GPL-3.0-only
// The LANGUAGE page (GLO's last), as a player finds it: node lang_page.mjs census.wasm [pictures-dir]
// Reached by PAGE> to the end; KNOB 1 and a touch choose; the page itself stays in English; the choice survives a
// restart; KNOB 1 all the way left is English again; it opens nothing of the page under it.
import fs from 'fs';
import zlib from 'zlib';
const [, , wasm, dir] = process.argv;
const mod = new WebAssembly.Module(fs.readFileSync(wasm)), files = new Map(), dec = new TextDecoder();
if (dir) fs.mkdirSync(dir, { recursive: true });
let writes = 0, bad = 0;
const ok = (c, t) => { console.log((c ? 'ok   ' : 'FAIL ') + t); if (!c) bad++; };
function unit() {
  let e; const inst = new WebAssembly.Instance(mod, { env: { vibe_host_log: () => {}, vibe_host_request: () => {}, vibe_host_store: (op, np, nl, dp, len) => {
    const name = Buffer.from(e.memory.buffer, np, nl).toString(), f = files.get(name);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(e.memory.buffer, dp, n).set(f.subarray(0, n)); return n; }
    if (op === 1) { if (name === 'lang.cfg') writes++; files.set(name, Buffer.from(new Uint8Array(e.memory.buffer, dp, len).slice())); return 0; }
    if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(name); return 0; } return op === 4 ? 0 : -1; } } });
  e = inst.exports; e.vibe_wasm_init(48000);
  let t = 0, fb = 0;
  const u = { e, draw() { e.lg_log_take(); fb = e.vibe_wasm_draw(); const n = e.lg_log_take();
      return dec.decode(new Uint8Array(e.memory.buffer, e.lg_log_ptr(), n).slice()).split('\n').filter((l) => /^[TR]\t/.test(l)).map((l) => l.split('\t')); },
    run(s) { for (let i = Math.round(s * 375); i > 0; i--, t++) { e.vibe_wasm_audio(128, 0); if (t % 12 === 0) u.draw(); } return u.draw(); },
    btn(id, h = 0.06) { e.vibe_wasm_event(3, id, 1, 0, 0); u.run(h); e.vibe_wasm_event(3, id, 0, 0, 0); return u.run(0.1); },
    enc(id, v) { e.vibe_wasm_event(4, id, 0, v, 0); return u.run(0.05); },
    touch(x, y) { e.vibe_wasm_event(16, 0, 1, y * 512 + x, 0); u.run(0.05); e.vibe_wasm_event(16, 2, 0, y * 512 + x, 0); return u.run(0.12); },
    has: (l, en, tr = en) => l.some((c) => c[7] === en && c[8] === tr),
    png(name) { if (!dir) return; u.draw(); const px = new Uint16Array(e.memory.buffer, fb, 480 * 320), raw = Buffer.alloc(320 * 1441);
      for (let y = 0; y < 320; y++) for (let x = 0; x < 480; x++) { const v = px[y * 480 + x], o = y * 1441 + 1 + x * 3; raw[o] = (v >> 11) << 3; raw[o + 1] = ((v >> 5) & 63) << 2; raw[o + 2] = (v & 31) << 3; }
      const ch = (ty, d) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(ty), d]), c = Buffer.alloc(4); c.writeUInt32BE(zlib.crc32(td)); return Buffer.concat([l, td, c]); };
      const ih = Buffer.alloc(13); ih.writeUInt32BE(480, 0); ih.writeUInt32BE(320, 4); ih[8] = 8; ih[9] = 2;
      fs.writeFileSync(`${dir}/${name}.png`, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), ch('IHDR', ih), ch('IDAT', zlib.deflateSync(raw)), ch('IEND', Buffer.alloc(0))])); } };
  u.run(2.5);
  return u;
}
const HOME = 17, LEFT = 18, MENU = 19, RIGHT = 20;
const code = () => (files.get('lang.cfg') || '').toString();
const toPage = (u) => { u.btn(MENU); let l; for (let i = 0; i < 16; i++) l = u.btn(RIGHT); return l; };
let u = unit(); u.btn(HOME);
let l = toPage(u);
ok(u.has(l, 'LANGUAGE') && u.has(l, 'EN') && l.some((c) => c[8] === '\u65e5\u672c\u8a9e'), 'PAGE> to the end: the LANGUAGE page, names in their own letters');
u.png('language-en');
l = u.enc(0, 1); l = u.enc(0, 1);
ok(u.has(l, 'ES') && u.has(l, 'KNOB 1 LEFT: ENGLISH') && u.has(l, 'REH', 'REH') && u.has(l, 'EXIT', 'EXIT'), 'KNOB 1 twice: ES, and the page stays in English');
ok(writes === 0, 'the knob on its way writes nothing');
u.e.lg_test_ctl(1); l = u.run(0.1); ok(u.has(l, 'KNOB 1 LEFT: ENGLISH', 'K5 LEFT: ENGLISH'), 'with a controller: KNOB 1 is K5'); u.e.lg_test_ctl(0);
u.run(1.2); ok(code() === 'es' && writes === 1, 'at rest: written once (' + code() + ', ' + writes + ')');
u.png('language-es');
l = u.btn(LEFT); ok(l.some((c) => c[7] !== c[8]) && !u.has(l, 'LANGUAGE'), '<PAGE: the page before, translated'); u.png('info-es');
l = u.btn(LEFT); u.png('glo-es');
l = u.btn(MENU); ok(u.has(l, 'REH', 'ENSAYO'), 'STAGE in Spanish'); u.png('stage-es');
u = unit(); l = u.run(0.1); if (!l.some((c) => c[7] === 'REH')) l = u.btn(HOME); ok(u.has(l, 'REH', 'ENSAYO'), 'after a restart: Spanish still');
toPage(u); l = u.touch(300, 90); ok(u.has(l, 'KO') || u.has(l, 'JA'), 'a touch chooses (second column)');
u.btn(LEFT); ok(['ja', 'ko', 'it', 'pt'].includes(code()), 'leaving the page writes it: ' + code());
u.btn(RIGHT); for (let i = 0; i < 12; i++) l = u.enc(0, -1);
ok(u.has(l, 'EN') && !u.has(l, 'KNOB 1 LEFT: ENGLISH'), 'KNOB 1 all the way left: English');
l = u.btn(MENU); ok(code() === 'en' && u.has(l, 'REH', 'REH'), 'out of GLO: English, written');
files.clear(); files.set('lang.cfg', Buffer.from('es')); u = unit(); u.e.lg_test_ctl(2); l = u.run(0.1);
ok(u.has(l, 'the bank, from any screen', 'el banco, desde cualquier pantalla') && u.has(l, 'HOME: back', 'MENU: volver') && u.has(l, 'ENTER') && u.has(l, 'MENU') && !l.some((c) => c[8] === 'GUARDAR') && l.length > 22, 'a Launchkey: its own quick start'); u.png('guide-es');
l = u.btn(HOME); ok(u.has(l, 'ENTER: BANK PRESETS', 'ENTER: PRESETS DEL BANCO'), 'a Launchkey: its ENTER, the rest translated');
l = u.btn(HOME); ok(u.has(l, 'IN SHOW', 'EN SHOW'), 'a Launchkey: its own help'); u.png('help-es');
l = u.btn(HOME); u.e.lg_test_lang(0); l = u.run(0.1); ok(u.has(l, 'ENTER: BANK PRESETS', 'ENTER: BANK PRESETS'), 'a Launchkey in English: ENTER');
u.e.lg_test_ctl(1); l = u.run(0.1); ok(u.has(l, 'ENTER: BANK PRESETS', 'ENTER: BANK PRESETS'), 'an SMK-37: ENTER stays');
files.set('lang.cfg', Buffer.from('\xff\xfeXX', 'latin1')); u = unit(); l = u.run(0.1); if (!l.some((c) => c[7] === 'REH')) l = u.btn(HOME); ok(u.has(l, 'REH', 'REH'), 'a damaged lang.cfg: English');
process.exit(bad ? 1 : 0);
