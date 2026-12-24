// SPDX-License-Identifier: GPL-3.0-only
// Does the editor on the box touch the sound? lnp-host in real time as on the box (--cpu 3, lnp-web on 0-2), chords without
// end (--load), three times: the Wi-Fi off, the network on with nobody, and a page that asks without rest while others fetch
// every file. The blocks' times, side by side. A computer's figures: the board's own come from lnp-latency there.
//   node targets/linux/tests/web_load.mjs [build/linux] [web/editor] [seconds, 20]
import fs from "node:fs"; import os from "node:os"; import path from "node:path"; import net from "node:net"; import http from "node:http"; import crypto from "node:crypto"; import { spawn, execFileSync } from "node:child_process";
const B = process.argv[2] || "build/linux", WWW = process.argv[3] || "web/editor", SEC = +(process.argv[4] || 20), PORT = 20000 + process.pid % 2000, HOST = "127.0.0.1:" + PORT;
try { execFileSync("taskset", ["-p", "-c", "0-2", "" + process.pid]); } catch {}
const wait = (ms) => new Promise((r) => setTimeout(r, ms)), F = [0xF0, 0x7D, 0x46, 0x4C, 1, 0xF7];
for (const mode of ["off", "on, nobody", "on, flooded"]) {
  const T = fs.mkdtempSync(path.join(os.tmpdir(), "lnpload-")); fs.writeFileSync(T + "/net", "#!/bin/sh\n[ $1 = up ] && echo 127.0.0.1\nexit 0\n", { mode: 0o755 });
  const nav = "300 btn RETURN 1\n350 btn RETURN 0\n900 btn MENU 1\n950 btn MENU 0\n1500 touch 280 300\n1900 enc DATA 40\n2100 enc DATA -1\n2400 btn DATA_PUSH 1\n2450 btn DATA_PUSH 0\n";
  fs.writeFileSync(T + "/s.txt", nav + (mode === "off" ? "" : "2800 touch 360 300\n"));
  const W = spawn(B + "/lnp-web", ["--sock", T + "/s", "--www", WWW, "--hook", T + "/net", "--keep", T + "/k", "--port", "" + PORT, "--pin", "123456"], { stdio: "ignore" });
  let out = ""; const H = spawn(B + "/lnp-host", ["--data", T + "/d", "--audio", "none", "--cpu", "3", "--load", "--web", T + "/s", "--script", T + "/s.txt", "--seconds", "" + SEC]); H.stdout.on("data", (d) => out += d); H.stderr.on("data", () => {});
  const end = new Promise((r) => H.on("exit", r)); let n = 0, files = 0, live = true; end.then(() => live = false);
  if (mode === "on, flooded") { await wait(3500);
    const c = net.connect(PORT, "127.0.0.1", () => c.write(`GET /ws HTTP/1.1\r\nHost: ${HOST}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: ${crypto.randomBytes(16).toString("base64")}\r\nOrigin: http://${HOST}\r\n\r\n`));
    const send = (op, d) => { d = Buffer.from(d); c.write(Buffer.concat([Buffer.from([0x80 | op, 0x80 | d.length, 0, 0, 0, 0]), d])); };
    c.on("error", () => {}); c.on("data", (d) => { const s = d.toString("latin1"); if (s.includes('"hello"')) send(1, '{"t":"auth","pin":"123456"}'); else { if (s.includes('"ok"')) for (let i = 0; i < 16; i++) send(2, F); for (const x of d) if (x === 0xF7) { n++; if (live) send(2, F); } } });
    const list = []; const walk = (d) => fs.readdirSync(d, { withFileTypes: true }).forEach((e) => e.isDirectory() ? walk(d + "/" + e.name) : list.push(d.slice(WWW.length) + "/" + e.name.replace(/\.gz$/, ""))); walk(WWW);
    for (let k = 0; k < 4; k++) (async () => { for (let i = k; live; i++) await new Promise((r) => { const q = http.get({ host: "127.0.0.1", port: PORT, path: list[i % list.length] }, (x) => { x.on("data", () => {}); x.on("end", () => { files++; r(); }); x.on("error", r); }); q.on("error", r); }); })(); }
  await end; W.kill(); await wait(200);
  console.log(`${mode.padEnd(12)} ${/block avg.*xruns \d+/.exec(out)}${n ? `   (${n} answers, ${files} files)` : ""}`); fs.rmSync(T, { recursive: true });
}
process.exit(0);
