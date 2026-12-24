// SPDX-License-Identifier: GPL-3.0-only
// lnp-web with lnp-host, no hardware and no Wi-Fi: the pages, the WebSocket, the PIN, one editor at a time, what must not
// pass, SHOW turning it off, and the sound not touched by any of it.
//   node targets/linux/tests/web.mjs [build/linux] [the editor's folder, web/editor] [pictures' folder]
import net from "node:net"; import http from "node:http"; import crypto from "node:crypto";
import fs from "node:fs"; import os from "node:os"; import path from "node:path"; import { spawn } from "node:child_process";
const B = process.argv[2] || "build/linux", WWW = process.argv[3] || "web/editor", PIC = process.argv[4];
const T = fs.mkdtempSync(path.join(os.tmpdir(), "lnpweb-")), PORT = 18000 + process.pid % 2000, HOST = "127.0.0.1:" + PORT;
const HERE = path.dirname(new URL(import.meta.url).pathname), wait = (ms) => new Promise((r) => setTimeout(r, ms));
let bad = 0; const ok = (c, m) => { console.log((c ? "ok    " : "FAIL  ") + m); if (!c) bad++; };
fs.writeFileSync(T + "/net", `#!/bin/sh\necho "$1 $LNP_SSID $LNP_KEY" >> ${T}/net.log\n[ -f ${T}/slow ] && sleep $(cat ${T}/slow)\necho "$1 done" >> ${T}/net.log\n[ -f ${T}/broken ] && [ "$1" = up ] && { echo "NO WI-FI HERE"; exit 1; }\n[ "$1" = up ] && echo 127.0.0.1\nexit 0\n`, { mode: 0o755 });
if (process.getuid && !process.getuid()) fs.chmodSync(T, 0o755);
const run = (cmd, args, log) => { const p = spawn(cmd, args, { stdio: ["ignore", fs.openSync(log, "a"), fs.openSync(log, "a")] }); p.done = new Promise((r) => p.on("exit", r)); return p; };
const web = () => run(B + "/lnp-web", ["--sock", T + "/s", "--www", WWW, "--hook", T + "/net", "--keep", T + "/keep", "--port", "" + PORT, "--pin", "123456"], T + "/web.log");
const host = (script, more = [], data = "data") => { fs.writeFileSync(T + "/s.txt", script);
  return run(B + "/lnp-host", ["--data", T + "/" + data, "--audio", "none", "--no-rt", "--web", T + "/s", "--script", T + "/s.txt", ...more], T + "/host.log"); };
const GLO = "300 btn RETURN 1\n350 btn RETURN 0\n900 btn MENU 1\n950 btn MENU 0\n1500 touch 280 300\n1900 enc DATA 40\n2100 enc DATA -1\n2400 btn DATA_PUSH 1\n2450 btn DATA_PUSH 0\n";
const up = async (s = 8) => { for (let i = 0; i < s * 20; i++) { try { return await get("/lnp-box.json"); } catch { await wait(50); } } return null; };
const get = (p, h = {}, method = "GET") => new Promise((res, rej) => { const q = http.request({ host: "127.0.0.1", port: PORT, path: p, method, headers: { Host: HOST, ...h } }, (r) => { const d = []; r.on("data", (x) => d.push(x)); r.on("end", () => res({ st: r.statusCode, h: r.headers, b: Buffer.concat(d) })); }); q.on("error", rej); q.setTimeout(4000, () => q.destroy(new Error("time"))); q.end(); });
const raw = (s, ms = 600) => new Promise((res) => { const c = net.connect(PORT, "127.0.0.1", () => c.write(s)); let d = ""; c.on("data", (x) => d += x.toString("latin1")); c.on("error", () => res(d)); c.on("close", () => res(d)); setTimeout(() => { c.destroy(); res(d); }, ms); });
class WS {                                           // a browser's side, by hand: also what a browser would never send
  static open(o = {}) { return new Promise((res, rej) => { const w = new WS(), key = crypto.randomBytes(16).toString("base64"); w.msgs = []; w.waiters = []; w.closed = false; w.buf = Buffer.alloc(0);
    w.c = net.connect(PORT, "127.0.0.1", () => w.c.write(`GET /ws HTTP/1.1\r\nHost: ${o.host || HOST}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: ${key}\r\n${o.origin === null ? "" : "Origin: " + (o.origin || "http://" + HOST) + "\r\n"}\r\n`));
    let head = false;
    w.c.on("data", (d) => { w.buf = Buffer.concat([w.buf, d]); if (!head) { const i = w.buf.indexOf("\r\n\r\n"); if (i < 0) return; const h = w.buf.subarray(0, i).toString(); if (!h.startsWith("HTTP/1.1 101")) { rej(new Error(h.split("\r\n")[0])); w.c.destroy(); return; }
      w.accept = /Sec-WebSocket-Accept: (\S+)/.exec(h)[1] === crypto.createHash("sha1").update(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest("base64"); w.buf = w.buf.subarray(i + 4); head = true; res(w); } w.eat(); });
    w.c.on("error", () => {}); w.c.on("close", () => { w.closed = true; w.waiters.splice(0).forEach((f) => f(null)); if (!head) rej(new Error("closed")); }); }); }
  eat() { for (;;) { if (this.buf.length < 2) return; let n = this.buf[1] & 127, h = 2; if (n === 126) { if (this.buf.length < 4) return; n = this.buf.readUInt16BE(2); h = 4; } if (this.buf.length < h + n) return;
    const op = this.buf[0] & 15, d = Buffer.from(this.buf.subarray(h, h + n)); this.buf = this.buf.subarray(h + n); if (op === 9) { if (!this.deaf) this.send(10, d); continue; } if (op === 8 || op === 10) continue; const m = op === 1 ? JSON.parse(d) : d; const f = this.waiters.shift(); f ? f(m) : this.msgs.push(m); } }
  send(op, d, o = {}) { d = Buffer.from(d); const m = crypto.randomBytes(4), n = d.length; const h = n < 126 ? Buffer.from([(o.fin ?? 0x80) | op, (o.mask ?? 128) | n]) : Buffer.from([(o.fin ?? 0x80) | op, (o.mask ?? 128) | 126, n >> 8, n & 255]); this.c.write(Buffer.concat([h, m, d.map((x, i) => x ^ m[i & 3])])); }
  json(o) { this.send(1, JSON.stringify(o)); }
  next(ms = 1500) { return this.msgs.length ? Promise.resolve(this.msgs.shift()) : new Promise((r) => { const f = (m) => { clearTimeout(t); r(m); }; const t = setTimeout(() => { this.waiters = this.waiters.filter((x) => x !== f); r(undefined); }, ms); this.waiters.push(f); }); }
  close() { this.c.destroy(); } }
const F = (cmd, ...a) => [0xF0, 0x7D, 0x46, 0x4C, cmd, ...a, 0xF7], INFO = F(1);
const login = async (o = {}) => { const w = await WS.open(); await w.next(); w.json({ t: "auth", pin: "123456", ...o }); w.r = await w.next(); return w; };

{ // ---- off until asked
  const W = web(), H = host(GLO + "2700 shot " + T + "/off.ppm\n5000 touch 360 300\n5700 shot " + T + "/on.ppm\n");
  await wait(3500);
  ok(await get("/").then(() => 0, () => 1), "off from the start: nothing listens, with GLO > WI-FI open");
  const box = await up();
  ok(box && box.st === 200 && JSON.parse(box.b).box === 1 && JSON.parse(box.b).model === "LIVEnPERF" && !/trawun/i.test(box.b), "on by F5: /lnp-box.json " + (box && box.b.toString().trim()));
  // ---- the files
  const idx = await get("/");
  ok(idx.st === 200 && /html/.test(idx.h["content-type"]) && /default-src 'self'/.test(idx.h["content-security-policy"]), "/ is the editor, with its policy");
  ok((await get("/", { "If-None-Match": idx.h.etag })).st === 304, "the same again: 304");
  ok((await get(fs.existsSync(WWW + "/editor.js") ? "/editor.js" : "/js/app.js")).h["content-type"].startsWith("text/javascript") || fs.existsSync(WWW + "/app.js"), "a script's type");
  for (const p of ["/../../etc/passwd", "/..%2f..%2fetc/passwd", "//etc/passwd", "/%2e%2e/x", "/js/", "/nothing"]) ok((await get(p)).st === 404, "404: " + p);
  ok((await get("/", {}, "POST")).st === 405, "POST: 405");
  ok((await get("/", { Host: "evil.example" })).st === 421, "another site's name that leads here (DNS rebinding): 421");
  ok(/^HTTP\/1.1 400/.test(await raw("GARBAGE\r\n\r\n")), "nonsense: 400");
  ok(/^HTTP\/1.1 400/.test(await raw("GET / HTTP/1.1\r\nHost: " + HOST + "\r\nA: \0\r\n\r\n")), "a zero in the head: 400");
  ok(/^HTTP\/1.1 431/.test(await raw("GET / HTTP/1.1\r\nX: " + "a".repeat(9000) + "\r\n\r\n")), "a head too long: 431");
  ok((await raw("GET /lnp-box.json HTTP/1.1\r\nHost: " + HOST + "\r\n\r\nGET /lnp-box.json HTTP/1.1\r\nHost: " + HOST + "\r\nConnection: close\r\n\r\n")).split("200 OK").length === 3, "two requests at once: both");
  { const cs = Array.from({ length: 60 }, () => { const c = net.connect(PORT, "127.0.0.1"); c.on("error", () => {}); return c; }); await wait(300);
    ok((await get("/lnp-box.json")).st === 200, "60 connections that say nothing: it still answers"); cs.forEach((c) => c.destroy()); }
  // ---- the WebSocket
  for (const [o, m] of [[{ origin: "http://evil.example" }, "another site's page"], [{ origin: null }, "no page at all"], [{ origin: "https://" + HOST }, "another scheme"]])
    ok(await WS.open(o).then(() => 0, (e) => /403/.test(e.message)), "WebSocket from " + m + ": 403");
  const a = await WS.open(); const hello = await a.next();
  ok(a.accept && hello.t === "hello" && hello.proto === 1 && hello.fw, "hello " + JSON.stringify(hello));
  a.send(2, INFO); ok((await a.next(500)) === undefined, "before the PIN nothing passes");
  a.json({ t: "auth", pin: "000000" }); ok((await a.next()).why === "pin", "a wrong PIN");
  a.json({ t: "auth" }); ok((await a.next()).why === "pin", "no PIN");
  a.json({ t: "auth", pin: "1234567" }); ok((await a.next()).why === "pin", "one digit more");
  a.json({ t: "auth", pin: "123456" }); ok((await a.next()).t === "ok", "the right one");
  a.send(2, INFO); const info = await a.next();
  ok(Buffer.isBuffer(info) && info[3] === 0x4C && info[4] === 1 && info[info.length - 1] === 0xF7, "INFO answers: " + (info && info.length) + " bytes");
  a.json({ t: "ping" }); ok((await a.next()).t === "pong", "ping, pong");
  for (const [d, m] of [[[0xF0, 0x7D, 0x4C, 0x50, 7, 0, 1, 0xF7], "a controller's HELLO"], [[0xF0, 0, 0x32, 0x45, 0, 0, 0, 0x40, 0x7F, 0xF7], "the installer's question"], [INFO.slice(0, -1), "no end"], [[...INFO, ...INFO], "two in one"], [[0x9F, 60, 100], "a note on channel 16"], [[0xFF], "a reset"]]) {
    a.send(2, d); ok((await a.next(250)) === undefined, "not passed on: " + m); }
  // ---- one editor at a time
  const b = await login(); ok(b.r.why === "busy", "a second one: busy");
  a.send(2, INFO); ok(Buffer.isBuffer(await a.next()), "the first one goes on");
  b.json({ t: "auth", pin: "123456", take: 1 }); ok((await b.next()).t === "ok", "it takes over");
  { const m = await a.next(); ok(m && m.t === "bye" && m.why === "taken", "the first one is told: taken"); await wait(300); ok(a.closed, "and closed"); }
  b.send(2, INFO); ok(Buffer.isBuffer(await b.next()), "the second one is answered");
  b.close(); await wait(300);
  const c = await login(); ok(c.r.t === "ok", "gone without a word: free for the next one");
  // ---- how long, and a lot of it
  { const t = []; for (let i = 0; i < 200; i++) { const t0 = performance.now(); c.send(2, INFO); await c.next(); t.push(performance.now() - t0); } t.sort((x, y) => x - y);
    ok(t[199] < 200, `200 questions one by one: median ${t[100].toFixed(1)} ms, the worst ${t[199].toFixed(1)} ms`); }
  { let n = 0; for (let i = 0; i < 300; i++) c.send(2, F(25)); while (await c.next(400)) n++; ok(n > 0, `300 at once: ${n} answers, it holds`); c.send(2, INFO); ok(Buffer.isBuffer(await c.next()), "and it answers after them"); }
  for (const [o, d, m] of [[{ mask: 0 }, [1], "not masked"], [{ fin: 0 }, INFO, "a message in parts"], [{}, new Array(3000).fill(1), "too long"]]) { const x = await WS.open(); await x.next(); x.send(2, d, o); await wait(250); ok(x.closed, "let go: " + m); }
  { const x = await WS.open(); await x.next(); for (let i = 0; i < 6; i++) { x.json({ t: "auth", pin: "99999" + i }); x.last = await x.next(); } ok(x.last.why === "wait" && x.last.s > 20, "5 wrong PINs: wait " + x.last.s + " s");
    x.json({ t: "auth", pin: "123456" }); ok((await x.next()).why === "wait", "even with the right one"); x.close(); }
  c.send(2, INFO); ok(Buffer.isBuffer(await c.next()), "the one inside is not touched by it");
  { // the process: not root, nothing to see
    const kids = fs.readFileSync(`/proc/${W.pid}/task/${W.pid}/children`, "utf8").trim().split(/\s+/); const st = fs.readFileSync(`/proc/${kids[0]}/status`, "utf8");
    ok(kids.length === 1, "one server process"); if (!process.getuid()) ok(/^Uid:\s+65534\s+65534/m.test(st) && /^CapEff:\s+0+$/m.test(st) && fs.readdirSync(`/proc/${kids[0]}/root`).length === 0, "nobody, no capabilities, an empty root"); 
    // it falls: the sound goes on, the page says so
    process.kill(+kids[0], "SIGKILL"); await wait(700); ok(await get("/").then(() => 0, () => 1) && H.exitCode === null, "the server killed: off, and the music's program goes on"); }
  H.kill("SIGTERM"); await H.done; W.kill("SIGTERM"); await W.done;
  const log = fs.readFileSync(T + "/net.log", "utf8").trim().split("\n"); ok(log[0].startsWith("down") && log[2].startsWith("up LIVEnPERF-") && log.some((l) => l.startsWith("down")), "the network's script: " + log.map((l) => l.split(" ")[0]).join(" "));
  if (PIC) for (const f of ["off", "on"]) fs.copyFileSync(T + `/${f}.ppm`, PIC + `/wifi-${f}.ppm`);
}
{ // ---- the page's keys sound, and are let go when it leaves; the same name and key as before; SHOW: off
  fs.writeFileSync(T + "/net.log", ""); const key = fs.readFileSync(T + "/keep/ap.txt", "utf8");
  ok((fs.statSync(T + "/keep/ap.txt").mode & 0o77) === 0 && /^LIVEnPERF-[0-9A-F]{4} [a-z2-9]{10}\n$/.test(key), "the network's name and key, kept for root only");
  const W = web(), t0 = Date.now(), H = host(GLO + "2700 touch 360 300\n9000 btn RETURN 1\n9050 btn RETURN 0\n9300 btn RETURN 1\n12800 btn RETURN 0\n", ["--wav", T + "/k.wav", "--seconds", "14"]);
  await up(); const w = await login(); ok(w.r.t === "ok", "on again");
  await wait(300); const tap = (Date.now() - t0) / 1000; w.send(2, [0x90, 67, 100]); w.send(2, [0x80, 67, 0]); await wait(1200); w.send(2, [0x90, 60, 100]); w.send(2, [0x90, 64, 100]); await wait(1500); w.close();
  const v = await login(); let bye; for (let i = 0; i < 40 && !bye; i++) { const m = await v.next(300); if (m === null) break; if (m && m.t === "bye") bye = m; }
  ok(bye && bye.why === "off", "SHOW: the page is told, off"); await wait(400);
  ok(await get("/").then(() => 0, () => 1), "SHOW: nothing listens");
  await H.done; W.kill("SIGTERM"); await W.done;
  ok(fs.readFileSync(T + "/net.log", "utf8").split("\n").filter((l) => l.startsWith("up L")).every((l) => l.includes(key.trim())), "the same name and key at each start");
  const wav = fs.readFileSync(T + "/k.wav"), s = new Int16Array(wav.buffer, wav.byteOffset + 44, (wav.length - 44) >> 1), pk = (a, b) => { let m = 0; for (let i = a * 96000 | 0; i < Math.min(s.length, b * 96000); i++) m = Math.max(m, Math.abs(s[i])); return m; };
  let first = 0; while (first < s.length && Math.abs(s[first]) < 200) first++; first /= 96000;
  ok(first > tap - 0.6 && first < tap + 0.6, `a tap whose on and off come together sounds (${tap.toFixed(1)} s, heard at ${first.toFixed(1)} s)`);
  ok(first > 2 && first < 8, `its keys sound (at ${first.toFixed(1)} s)`); ok(pk(13, 14) < pk(first + 1.2, first + 2.2) / 20, `and stop when it leaves (${pk(first + 1.2, first + 2.2)} -> ${pk(13, 14)})`);
}
{ // ---- no Wi-Fi: said, not hung
  fs.writeFileSync(T + "/broken", ""); const W = web(), H = host(GLO + "2700 touch 360 300\n4000 shot " + T + "/err.ppm\n", ["--seconds", "4.5"], "data2");   // (another folder: the last one was left in SHOW)
  await H.done; ok(fs.readFileSync(T + "/web.log", "utf8").includes("NO WI-FI HERE"), "no adapter: said"); W.kill("SIGTERM"); await W.done;
  if (PIC) fs.copyFileSync(T + "/err.ppm", PIC + "/wifi-err.ppm");
}
{ // ---- (QA AB-01, 03) a slow network: on, off, on, and SHOW: off whatever the page believed; SHOW while it is being made: cut short, not waited for
  fs.rmSync(T + "/broken"); const hold = "btn RETURN 1\n", rel = "btn RETURN 0\n", log = () => fs.readFileSync(T + "/net.log", "utf8").trim().split("\n").map((l) => l.replace(/ L.*/, ""));
  for (const [slow, script, what] of [["0.4", "2700 touch 360 300\n3900 touch 360 300\n4000 touch 360 300\n4500 btn RETURN 1\n4550 btn RETURN 0\n5000 " + hold + "8600 " + rel, "on, off, on and SHOW: off"], ["8", "2700 touch 360 300\n2900 btn RETURN 1\n2950 btn RETURN 0\n3100 " + hold + "6700 " + rel, "SHOW while it starts: cut short"]]) {
    fs.writeFileSync(T + "/net.log", ""); const W = web(); await wait(300); fs.writeFileSync(T + "/slow", slow); const H = host(GLO + script, ["--seconds", "9.6"], "d" + slow); let t = 0, seen = 0; const t0 = Date.now();
    while (Date.now() - t0 < 9000) { const l = log(); if (l.includes("up")) seen = 1; if (seen && !t && l.at(-1) === "down") t = Date.now() - t0; if (l.at(-1) === "up done") t = 0; await wait(50); }
    ok(seen && t && t < 8700 && !(await get("/").then(() => 1, () => 0)) && (slow !== "8" || !log().includes("up done")), `${what} (${log().join(", ")}; ${(t / 1000).toFixed(1)} s)`); fs.rmSync(T + "/slow"); await H.done; W.kill("SIGTERM"); await W.done;
  }
}
console.log(bad ? `web: ${bad} FAILED (${T})` : "web: PASSED"); if (!bad) fs.rmSync(T, { recursive: true });
process.exit(bad ? 1 : 0);
