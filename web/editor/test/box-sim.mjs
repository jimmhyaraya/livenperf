// SPDX-License-Identifier: GPL-3.0-only
// A box for the tests: it serves the editor on board and answers at /ws as the instrument does (js/box.js), with a real firmware's wasm behind.
//   node test/box-sim.mjs SITE UNIT.wasm [PORT] [PIN] [MODEL] [FW]        makeBox({site, wasm, port, pin, model, fw}) -> {port, pin, cut(), off(), log, close()}
import { createServer } from "node:http"; import { createHash } from "node:crypto"; import { readFileSync, existsSync, statSync } from "node:fs"; import path from "node:path"; import { fileURLToPath } from "node:url"; import { gzipSync } from "node:zlib";
const TYPES = { html: "text/html; charset=utf-8", js: "text/javascript", css: "text/css", svg: "image/svg+xml", ttf: "font/ttf", json: "application/json" };
export const CSP = "default-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data: blob:; connect-src 'self' ws:; object-src 'none'; base-uri 'none'";
export async function makeBox({ site, wasm, port = 0, pin = "123456", model = "LIVEnPERF", fw = "2.7" }) {
  const mod = await WebAssembly.compile(readFileSync(wasm)), im = {}; for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (im[i.module] ??= {})[i.name] = () => 0;
  const ex = (await WebAssembly.instantiate(mod, im)).exports; ex._initialize(); ex.web_nor_erase(); ex.web_master && ex.web_master(700); ex.web_boot(); for (let k = 0; k < 260; k++) ex.web_render(512);
  const log = [], midi = []; let cur = null, bad = 0, until = 0; const all = new Set();
  const sysex = (d) => { new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), d.length).set(d); const n = ex.web_sysex(d.length), o = n ? Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_out(), n)) : [], l = []; let a = 0; for (let i = 0; i < o.length; i++) if (o[i] === 0xF7) { l.push(o.slice(a, i + 1)); a = i + 1; } ex.web_render(512); ex.web_render(512); return l; };
  const pieces = (f) => { if (f.length <= 256) return [f]; const b = f.slice(4, -1), o = []; for (let i = 0; i * 240 < b.length; i++) o.push([0xF0, 0x7D, 0x46, 0x4C, 0x7E, i, (i + 1) * 240 >= b.length ? 1 : 0, ...b.slice(i * 240, i * 240 + 240), 0xF7]); return o; };
  const srv = createServer((q, r) => {
    const u = new URL(q.url, "http://x"); if (u.pathname === "/lnp-box.json") { r.writeHead(200, { "content-type": TYPES.json }); r.end(JSON.stringify({ box: 1, proto: 1, model, fw })); return; }
    const f = path.join(site, path.normalize(u.pathname === "/" ? "/index.html" : decodeURIComponent(u.pathname))); log.push(u.pathname);
    if (!f.startsWith(site) || !existsSync(f) || !statSync(f).isFile()) { r.writeHead(404); r.end(); return; }
    r.writeHead(200, { "content-type": TYPES[f.split(".").pop()] || "application/octet-stream", "content-encoding": "gzip", "content-security-policy": CSP, "cache-control": "no-cache" }); r.end(existsSync(f + ".gz") ? readFileSync(f + ".gz") : gzipSync(readFileSync(f)));
  });
  srv.on("upgrade", (q, s) => {
    s.on("error", () => {}); if (q.url !== "/ws") { s.destroy(); return; }
    s.write(`HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ${createHash("sha1").update(q.headers["sec-websocket-key"] + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest("base64")}\r\n\r\n`);
    const put = (op, b) => { if (s.destroyed) return; const n = b.length; s.write(Buffer.concat([Buffer.from(n < 126 ? [0x80 | op, n] : [0x80 | op, 126, n >> 8, n & 255]), Buffer.from(b)])); };
    const c = { tell: (o) => put(1, Buffer.from(JSON.stringify(o))), bye: (why) => { c.tell({ t: "bye", why }); put(8, []); s.end(); if (cur === c) cur = null; }, kill: () => s.destroy(), on: false }; all.add(c); s.on("close", () => { all.delete(c); if (cur === c) cur = null; }); c.tell({ t: "hello", proto: box.proto, model, fw });
    let buf = Buffer.alloc(0), part = [];
    const msg = (op, b) => {
      if (op === 8) { s.end(); return; }
      if (op === 1) { const m = JSON.parse(b.toString()); if (m.t === "ping") c.tell({ t: "pong" }); if (m.t !== "auth") return;
        if (Date.now() < until) { c.tell({ t: "no", why: "wait", s: Math.ceil((until - Date.now()) / 1000) }); return; } if (m.pin !== box.pin) { if (++bad >= 5) { bad = 0; until = Date.now() + 3000; } c.tell({ t: "no", why: "pin", s: 0 }); return; }
        if (cur && cur !== c) { if (!m.take) { c.tell({ t: "no", why: "busy", s: 0 }); return; } cur.bye("taken"); } bad = 0; cur = c; c.on = true; c.tell({ t: "ok" }); return; }
      if (!c.on || cur !== c) return; if (b.length === 3 && b[0] !== 0xF0) { midi.push([...b]); ex.web_midi(b[0], b[1], b[2]); return; }
      if (b.length > 1024 || b[0] !== 0xF0 || b[1] !== 0x7D || b[2] !== 0x46 || b[3] !== 0x4C || b.at(-1) !== 0xF7) { box.wrong.push([...b.slice(0, 8), b.length]); return; }
      box.cmds.push(b[4]); for (const f of sysex([...b])) for (const p of pieces(f)) put(2, p);
    };
    s.on("data", (d) => { buf = Buffer.concat([buf, d]); for (;;) { if (buf.length < 2) return; let n = buf[1] & 127, o = 2; if (n === 126) { if (buf.length < 4) return; n = buf.readUInt16BE(2); o = 4; } else if (n === 127) { s.destroy(); return; } if (buf.length < o + 4 + n) return; const k = buf.subarray(o, o + 4), b = Buffer.from(buf.subarray(o + 4, o + 4 + n)); for (let i = 0; i < n; i++) b[i] ^= k[i & 3]; const h = buf[0]; buf = buf.subarray(o + 4 + n); part.push(b); if (!(h & 15)) h; if (h & 128) { const w = Buffer.concat(part); part = []; msg(h & 15 || 2, w); } } });
  });
  const box = { proto: 1, pin, log, midi, wrong: [], cmds: [], ex, sysex, cut: () => { for (const c of all) c.kill(); }, off: () => { if (cur) cur.bye("off"); }, idle: () => { if (cur) cur.bye("idle"); }, close: () => { box.cut(); srv.close(); } };
  await new Promise((ok) => srv.listen(port, "127.0.0.1", ok)); box.port = srv.address().port; return box;
}
if (process.argv[1] === fileURLToPath(import.meta.url)) { const [site, wasm, port = "8770", pin, model, fw] = process.argv.slice(2), b = await makeBox({ site: path.resolve(site), wasm, port: +port, pin, model, fw }); console.log(`http://localhost:${b.port}/#pin=${b.pin}`); }
