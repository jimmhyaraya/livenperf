// QA (no product code): the 2.0 emulator's firmware (docs/emu-v5/livenperf.wasm, build 0ab5938) driven in node as the
// page's worklet drives it: buttons, keys, knobs, MIDI in, SysEx (INFO, STATE, BK_LIST, BK_GET/PUT), the LCD as PNG.
//   const E = require("./qa-v20-emu-lib.cjs"); const u = await E.boot(); u.tap("SAVE"); u.png("/tmp/x.png"); ...
// WASM env: EMU_WASM (default /home/user/wt20/docs/emu-v5/livenperf.wasm); 1.4.2: /home/user/livenperf/docs/emu/livenperf.wasm
const fs = require("node:fs"), zlib = require("node:zlib");
const WASM20 = process.env.EMU_WASM || "/home/user/wt20/docs/emu-v5/livenperf.wasm";
const WASM14 = process.env.EMU_WASM14 || "/home/user/wt20/docs/emu/livenperf.wasm";   // (1.4.2: docs/emu of the editor 2.0 branch; livenperf's docs/emu is 2.0 since 2026-12-17)
const B = { FX: 0, SEL: 1, ENV: 2, LFO: 3, EDIT: 4, GLO: 5, HOME: 6, SAVE: 7, ARP: 8, SEQ: 9, PLAY: 10, REC: 11, "OCT-": 12, "OCT+": 13 };
// encoder roles (web_enc): by the knob PRINTED on the panel (index.html's EN)
const EN = { SELECT: 2, ALGORITHM: 1, PRESETS: 0, K1: 3, K2: 4, K3: 5, K4: 6 };
const WHITE = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];
let results = { ok: 0, fail: 0, fails: [] };
function check(cond, name, extra) {
  if (cond) { results.ok++; console.log("ok   - " + name); }
  else { results.fail++; results.fails.push(name); console.log("FAIL - " + name + (extra !== undefined ? "  [" + (typeof extra === "string" ? extra : JSON.stringify(extra)) + "]" : "")); }
  return !!cond;
}
function note(s) { console.log("#    " + s); }
function done(tag) { console.log(`${tag}: ${results.ok} ok, ${results.fail} FAIL`); process.exit(results.fail ? 1 : 0); }

// PNG of an RGB565 framebuffer (240x240), upscaled k times
function png565(fb, k = 2) {
  const W = 240 * k, H = 240 * k, raw = Buffer.alloc((W * 3 + 1) * H);
  for (let y = 0; y < H; y++) {
    raw[y * (W * 3 + 1)] = 0;
    for (let x = 0; x < W; x++) {
      const v = fb[Math.floor(y / k) * 240 + Math.floor(x / k)], o = y * (W * 3 + 1) + 1 + x * 3;
      raw[o] = ((v >> 11) & 31) * 255 / 31; raw[o + 1] = ((v >> 5) & 63) * 255 / 63; raw[o + 2] = (v & 31) * 255 / 31;
    }
  }
  const crcT = []; for (let n = 0; n < 256; n++) { let c = n; for (let i = 0; i < 8; i++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; crcT[n] = c >>> 0; }
  const crc = (b) => { let c = 0xFFFFFFFF; for (const x of b) c = crcT[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xFFFFFFFF) >>> 0; };
  const chunk = (t, d) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(t), d]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([l, td, c]); };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(W, 0); ih.writeUInt32BE(H, 4); ih[8] = 8; ih[9] = 2;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ih), chunk("IDAT", zlib.deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]);
}

async function boot(opts = {}) {
  const wasm = opts.wasm || WASM20;
  const mod = await WebAssembly.compile(fs.readFileSync(wasm));
  const imports = {};
  for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (imports[i.module] ??= {})[i.name] = () => 0;
  const ex = (await WebAssembly.instantiate(mod, imports)).exports;
  ex._initialize(); ex.web_nor_erase();
  const nor = () => new Uint8Array(ex.memory.buffer, ex.web_nor(), ex.web_nor_size());
  if (opts.nor) nor().set(opts.nor);
  ex.web_master(700); ex.web_boot();
  let btn = 0, keys = 0;
  const pushes = [];
  const u = {
    ex, wasm, nor,
    run(ms) { const n = Math.round(ms * 44.1); for (let k = 0; k < n; k += 128) { ex.web_render(128); if (ex.web_sysex_idle) { const p = ex.web_sysex_idle(); if (p) pushes.push(Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_out(), p))); } } },
    pushes,
    down(name) { btn |= 1 << B[name]; ex.web_buttons(btn >>> 0); u.run(40); },
    up(name) { btn &= ~(1 << B[name]); ex.web_buttons(btn >>> 0); u.run(40); },
    tap(name, hold = 80, after = 250) { u.down(name); u.run(hold); u.up(name); u.run(after); },
    hold(name, ms) { u.tap(name, ms); },
    combo(a, b, ms = 150) { u.down(a); u.run(100); u.down(b); u.run(ms); u.up(b); u.run(100); u.up(a); u.run(300); },
    keyDown(k) { keys |= 1 << k; ex.web_keys(keys >>> 0); u.run(30); },
    keyUp(k) { keys &= ~(1 << k); ex.web_keys(keys >>> 0); u.run(30); },
    white(i, hold = 150) { u.keyDown(WHITE[i]); u.run(hold); u.keyUp(WHITE[i]); u.run(150); },
    knob(role, n, gap = 60) { const r = typeof role === "string" ? EN[role] : role; for (let i = 0; i < Math.abs(n); i++) { ex.web_enc(r, n > 0 ? 1 : -1); u.run(gap); } u.run(200); },
    midi(st, d1, d2 = 0, after = 120) { ex.web_midi(st, d1, d2); u.run(after); },
    fb() { return new Uint16Array(ex.memory.buffer, ex.web_screen(), 240 * 240).map((v) => ((v >> 8) | (v << 8)) & 0xFFFF); },   // (the panel's byte order -> RGB565, as index.html)
    png(file, k = 2) { fs.writeFileSync(file, png565(u.fb(), k)); return file; },
    hash(r = [0, 0, 240, 240]) { const f = u.fb(); let h = 2166136261; for (let y = r[1]; y < r[3]; y++) for (let x = r[0]; x < r[2]; x++) { h ^= f[y * 240 + x]; h = Math.imul(h, 16777619) >>> 0; } return h; },
    count(r, pred) { const f = u.fb(); let n = 0; for (let y = r[1]; y < r[3]; y++) for (let x = r[0]; x < r[2]; x++) { const v = f[y * 240 + x]; if (pred(((v >> 11) & 31) * 255 / 31, ((v >> 5) & 63) * 255 / 63, (v & 31) * 255 / 31)) n++; } return n; },
    red(r) { return u.count(r, (R, G, Bl) => R > 150 && G < 90 && Bl < 90); },
    green(r) { return u.count(r, (R, G, Bl) => G > 150 && R < 120 && Bl < 120); },
    micLevel() { const f = u.fb(); return [1, 4, 7, 10].filter((y) => ((f[y * 240 + 7] >> 11) & 31) * 255 / 31 > 150).length; },
    lit() { const m = ex.web_lit_buttons(); return Object.fromEntries(Object.entries(B).map(([k, b]) => [k, !!((m >> b) & 1)])); },
    playing() { return ex.web_playing(); },
    // SysEx: one frame in, the reply's bytes out
    sx(bytes) {
      const n = bytes.length; new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), n).set(bytes);
      const len = ex.web_sysex(n); const out = len ? Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_out(), len)) : [];
      u.run(20); return out;
    },
    cmd(c, args = []) { return u.sx([0xF0, 0x7D, 0x46, 0x4C, c, ...args, 0xF7]); },
    state() { const r = u.cmd(99, [0]); return r.slice(7, r.length - 1); },   // the layout (after sub, rc)
    stats() { const r = u.cmd(96); return r; },
  };
  u.run(opts.settle ?? 3000);
  if (opts.welcome !== false) { u.tap("SAVE"); u.run(4500); }
  return u;
}
// STATE layout -> named fields (contract 5)
function stateOf(s) {
  const ring = s.length >= 27 ? (s[24] | s[25] << 7 | s[26] << 14) : 0;
  return { len: s.length, flags: s[1], playing: s[1] & 1, show: (s[1] >> 1) & 1, latch: (s[1] >> 3) & 1, mute: (s[1] >> 6) & 1,
    song: s[4], bpm: s[11] | s[12] << 7, track: s[13], level: s[18], page: s[19], place: s[21], nsounds: s[22], drumsMuted: s[23],
    ring, ringPlaces: [...Array(16).keys()].filter((p) => (ring >> p) & 1), layer: s[27] };
}
module.exports = { boot, check, note, done, results, B, EN, WHITE, WASM20, WASM14, png565, stateOf };
// STATS (cmd 96): {ver, n, v[]} ; LNP_ST_VOICES = 36
function statsOf(r) { const b = r.slice(5, r.length - 1), ver = b[0], n = b[1], v = []; for (let i = 0; i < n; i++) { let x = 0; for (let k = 4; k >= 0; k--) x = x * 128 + b[2 + i * 5 + k]; v.push(x); } return { ver, n, v, voices: v[36] }; }
// the audio's RMS over ms of rendering (any sound at all)
function rms(u, ms = 200) { let s = 0, n = 0; const N = Math.round(ms * 44.1); for (let k = 0; k < N; k += 128) { u.ex.web_render(128); const L = new Float32Array(u.ex.memory.buffer, u.ex.web_out_l(), 128); for (const x of L) { s += x * x; n++; } } return Math.sqrt(s / n); }
module.exports.statsOf = statsOf; module.exports.rms = rms;
// the editor 2.0's own protocol code (wt20, Web Developer branch) over u.sx: rq([cmd,args]) -> the reply's args
const ED = process.env.ED_JS || "/home/user/wt20/web/editor/js";
async function editorApi(u) {
  globalThis.btoa ??= (s) => Buffer.from(s, "binary").toString("base64");
  globalThis.atob ??= (s) => Buffer.from(s, "base64").toString("binary");
  const P = await import(ED + "/proto.js"), F = await import(ED + "/format.js"), BK = await import(ED + "/backup.js"), ST = await import(ED + "/store.js");
  const rq = async ([cmd, args]) => {
    const out = u.sx(P.frame(cmd, args));
    for (const f of P.splitFrames(Uint8Array.from(out))) { const x = P.unframe(f); if (x && x.cmd === cmd) return x.a; }
    throw new Error("no answer to " + cmd);
  };
  const objects = async () => { const L = await P.bkList(rq); const m = new Map(); for (const it of L) m.set(it.id, it.len ? await P.bkRead(rq, it) : new Uint8Array(0)); return { list: L, m }; };
  return { P, F, BK, ST, rq, objects, info: () => P.readInfo(rq), bkList: () => P.bkList(rq), bkRead: (it) => P.bkRead(rq, it), bkWrite: (id, d) => P.bkWrite(rq, id, d) };
}
module.exports.editorApi = editorApi;
// put a backup file's objects (base64) on the unit by BK_PUT, untouched (as editor 0.25 sends a v4 backup)
async function putObjects(u, file, ids) {
  const A = await editorApi(u), f = JSON.parse(fs.readFileSync(file, "utf8")), out = {};
  for (const o of f.objects) if ((!ids || ids.includes(o.id)) && o.data) {
    const d = Uint8Array.from(Buffer.from(o.data, "base64"));
    if (!d.length) continue;
    try { await A.bkWrite(o.id, d); out[o.id] = "ok"; } catch (e) { out[o.id] = "ERR " + (e.key || e.message); }
    u.run(300);
  }
  return out;
}
module.exports.putObjects = putObjects;
