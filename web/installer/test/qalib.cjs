// SPDX-License-Identifier: GPL-3.0-only
// QA helpers for the web installer (qa-*.cjs): sites, a server with delays, and a fake Web MIDI whose units behave
// like the real ones (step 1: the running firmware reads a few parts; step 2: OUR loader, "ota-<model>_900", reads
// the WHOLE image in 512-byte requests, sequentially) and check every byte against the package THEY expect (served
// to them from PKG_DIR at /__expect/, never from the site's manifest). Not a test by itself.
const fs = require("fs"), os = require("os"), path = require("path"), http = require("http");

const HERE = path.join(__dirname, "..");            // web/installer
const ROOT = path.join(HERE, "..", "..");           // repo
const PKG = process.argv[2] || "/mnt/project-files/livenperf/paquetes/v1.4.2/";
let failed = 0, passed = 0;
const log = [];
function info(what) { const l = `${what.padEnd(90)} info`; console.log(l); log.push(l); }
function ok(c, what) { const l = `${what.padEnd(90)} ${c ? "ok" : "FAIL"}`; console.log(l); log.push(l); if (c) passed++; else failed++; return c; }
const result = () => ({ failed, passed });

const base = JSON.parse(fs.readFileSync(path.join(HERE, "packages.json"), "utf8"));
const clone = (o) => JSON.parse(JSON.stringify(o));

// a temp site: /install/ = web/installer (+ fm1ota and editor modules, as publish.sh does), /install/firmware/ from PKG
// (by "src", or override: {file: absolutePathOrBuffer}), /manual/ and /editor/ stubs copied from docs when present
function site(manifest, opts = {}) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "lnp-qa-"));
  const ins = path.join(dir, "install");
  fs.mkdirSync(path.join(ins, "js"), { recursive: true }); fs.mkdirSync(path.join(ins, "firmware"));
  fs.writeFileSync(path.join(ins, "index.html"), fs.readFileSync(path.join(HERE, "index.html"), "utf8").replace(/@BUILD@/g, "qa"));
  for (const f of ["installer.js", "pkg.js"]) fs.copyFileSync(path.join(HERE, "js", f), path.join(ins, "js", f));
  fs.copyFileSync(path.join(HERE, "..", "fm1ota.js"), path.join(ins, "js", "fm1ota.js"));
  for (const f of ["examples.js", "proto.js", "fm6.js", "mock.js", "format.js", "soundfile.js"]) fs.copyFileSync(path.join(HERE, "..", "editor", "js", f), path.join(ins, "js", f));
  fs.copyFileSync(path.join(HERE, "pick.svg"), path.join(ins, "pick.svg"));
  fs.writeFileSync(path.join(ins, "packages.json"), JSON.stringify(manifest));
  fs.writeFileSync(path.join(ins, "manifest.json"), JSON.stringify(manifest));   // (2.3.2: the page reads this one)
  for (const [k, p] of Object.entries(manifest.models)) {
    const o = (opts.files || {})[k];
    const dst = path.join(ins, "firmware", p.file);
    if (o === null) continue;
    if (Buffer.isBuffer(o)) fs.writeFileSync(dst, o);
    else fs.copyFileSync(o || path.join(PKG, p.src), dst);
  }
  if (opts.examples) {
    const ex = path.join(dir, "samples", "examples");
    fs.mkdirSync(ex, { recursive: true });
    for (const f of fs.readdirSync(path.join(ROOT, "docs", "samples", "examples"))) fs.copyFileSync(path.join(ROOT, "docs", "samples", "examples", f), path.join(ex, f));
  }
  return dir;
}

// static server; /__expect/<key> = what each model's unit expects (PKG/<base.models[key].src>); delays per prefix
function serve(dir, opts = {}) {
  const types = { ".html": "text/html", ".js": "text/javascript", ".json": "application/json", ".svg": "image/svg+xml", ".css": "text/css", ".png": "image/png" };
  const srv = http.createServer(async (req, res) => {
    const u = decodeURIComponent(req.url.split("?")[0]);
    if (u.startsWith("/__expect/")) {
      const k = u.slice(10);
      res.writeHead(200, { "content-type": "application/octet-stream" });
      res.end(fs.readFileSync(path.join(PKG, base.models[k].src)));
      return;
    }
    for (const [pre, ms] of Object.entries(opts.delay || {})) if (u.startsWith(pre)) await new Promise((r) => setTimeout(r, ms));
    let f = path.join(dir, u.endsWith("/") ? u + "index.html" : u);
    if (fs.existsSync(f) && fs.statSync(f).isDirectory()) f = path.join(f, "index.html");
    if (!f.startsWith(dir) || !fs.existsSync(f)) { res.writeHead(404); res.end(); return; }
    res.writeHead(200, { "content-type": types[path.extname(f)] || "application/octet-stream" });
    res.end(fs.readFileSync(f));
  });
  return new Promise((r) => srv.listen(0, "127.0.0.1", () => r(srv)));
}

// the fake Web MIDI (runs in the page). cfg.units: [{ key (model whose package the unit expects), identity, name,
// loaderId, loaderName, after, cutWrite (disconnect after serving that many step-2 requests), cutStep1, stallStep1,
// backDelay }]. cfg.midi: false = no requestMIDIAccess at all; "deny" = it throws (permission denied).
// window.__trace: every #bar width and #status text, in order; window.__qa.replug(i, asLoader)
function fakeMidi(cfg) {
  const HS = [0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7], UP = [0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7];
  const eq = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
  const pack7 = (d) => { const o = []; let a = 0, n = 0; for (const b of d) { a |= b << n; n += 8; while (n >= 7) { o.push(a & 127); a >>>= 7; n -= 7; } } if (n) o.push(a & 127); return o; };
  const unpack7 = (s) => { const o = []; let a = 0, n = 0; for (const b of s) { a |= (b & 127) << n; n += 7; while (n >= 8) { o.push(a & 255); a >>>= 8; n -= 8; } } return o; };
  const access = { inputs: new Map(), outputs: new Map(), onstatechange: null, sysexEnabled: true };
  window.__units = [];
  window.__trace = [];
  window.__midiAsked = 0;
  window.__otherGearFrames = 0;
  class Unit {
    constructor(c) {
      Object.assign(this, { served: 0, bad: 0, upgrades: 0, step2: 0, step2Served: 0, completed: 0, sentBytes: 0, image: null, log: [] }, c);
      window.__units.push(this);
      this.ready = c.key ? (async () => {
        const P = await import(new URL("js/pkg.js", location.href).href);
        const raw = new Uint8Array(await (await fetch("/__expect/" + c.key)).arrayBuffer());
        this.image = P.deinterleave(raw).image;
      })() : Promise.resolve();
      this.boot(c.identity, c.name);
    }
    unplug() { for (const p of [this.input, this.output]) if (p) { p.state = "disconnected"; access.inputs.delete(p.id); access.outputs.delete(p.id); } }
    boot(identity, name) {
      this.unplug();
      this.identity = identity; this.waiting = null; this.queue = []; this.phase = identity.startsWith("ota-") ? "loader" : "run";
      const id = Math.random().toString(36).slice(2);
      this.input = { id: "i" + id, name, state: "connected", onmidimessage: null, open: async () => {}, close: async () => {} };
      this.output = { id: "o" + id, name, state: "connected", open: async () => {}, close: async () => {}, send: (d) => {
        if (this.output.state !== "connected") throw new Error("InvalidStateError");
        const a = Array.from(d); setTimeout(() => this.rx(a), 1);
      } };
      access.inputs.set(this.input.id, this.input); access.outputs.set(this.output.id, this.output);
    }
    tx(b) { const i = this.input; setTimeout(() => { if (i.state === "connected" && i.onmidimessage) i.onmidimessage({ data: Uint8Array.from(b) }); }, 1); }
    async rx(d) {
      await this.ready;
      if (this.silent) return;
      if (eq(d, HS)) {
        const t = [...new TextEncoder().encode(this.identity)];
        this.tx([0xF0, ...pack7([0, 0x59, 0x11, 0, 0, 0, ...t, ...new Array(28 - t.length).fill(0)]), 0xF7]);
      } else if (eq(d, UP)) {
        this.upgrades++;
        this.log.push("UP:" + this.phase);
        const n = this.image.length;
        if (this.phase === "loader") {
          this.step2++; this.s2 = 0;
          const q = []; for (let a = 0; a < n; a += 512) q.push([a, Math.min(512, n - a)]);
          q.push([0xF0000000, 8]);
          this.queue = q;
        } else this.queue = [[0, 64], [0x40, 160], [0x1000, 512], [0xE0000000, 8]];
        if (this.stallStep1 && this.phase === "run") return;      // asks nothing: the page waits, then "stopped"
        this.next();
      } else if (this.waiting) {
        const u = unpack7(d.slice(1, -1)), [addr, len] = this.waiting;
        const fin = addr >= 0xE0000000;
        const want = fin ? [...new TextEncoder().encode("success"), 0] : Array.from(this.image.subarray(addr, addr + len));
        if (!eq(u.slice(14, 14 + want.length), want)) { this.bad++; this.log.push("BAD@" + addr.toString(16)); }
        this.waiting = null; this.served++; this.sentBytes += fin ? 0 : len;
        if (this.phase === "loader" && !fin) this.s2++;
        if (this.phase === "run" && this.cutStep1 && this.served >= this.cutStep1) { this.cutStep1 = 0; this.unplug(); return; }
        if (this.phase === "loader" && this.cutWrite && this.s2 >= this.cutWrite) { this.cutWrite = 0; this.unplug(); return; }
        if (addr === 0xE0000000 && this.noLoader) { this.unplug(); return; }       // restarts and never shows up in update mode
        if (addr === 0xF0000000 && this.noReturn) { this.completed++; this.unplug(); return; }   // written, never comes back
        if (addr === 0xE0000000) setTimeout(() => this.boot(this.loaderId, this.loaderName || "Felucca Update"), 300);
        else if (addr === 0xF0000000) {
          this.completed++;
          setTimeout(() => this.boot(this.after, this.runName || this.name), this.backDelay || 300);
        } else this.next();
      }
    }
    next() {
      const r = this.queue.shift(); if (!r) return;
      this.waiting = r;
      const [a, l] = r;
      const u = [0, 0x59, 0x30, 0, 0, 0, 0, a & 255, (a >>> 8) & 255, (a >>> 16) & 255, (a >>> 24) & 255, l & 255, l >> 8, 0];
      let s = 0; for (let i = 6; i < 14; i++) s += u[i]; u.push(~s & 255);
      this.tx([0xF0, ...pack7(u), 0xF7]);
    }
  }
  // other gear: a port that never answers the handshake (counts the SysEx frames it is sent)
  for (const g of cfg.gear || []) {
    const id = "g" + Math.random().toString(36).slice(2);
    access.inputs.set("i" + id, { id: "i" + id, name: g, state: "connected", onmidimessage: null, open: async () => {} });
    access.outputs.set("o" + id, { id: "o" + id, name: g, state: "connected", open: async () => {}, send: () => { window.__otherGearFrames++; } });
  }
  for (const c of cfg.units) new Unit(c);
  window.__qa = {
    replug(i, identity, name) { const u = window.__units[i]; u.boot(identity, name); },
    unplug(i) { window.__units[i].unplug(); },
  };
  if (cfg.midi === false) { try { delete Navigator.prototype.requestMIDIAccess; } catch (_) {} try { Object.defineProperty(navigator, "requestMIDIAccess", { value: undefined }); } catch (_) {} }
  else navigator.requestMIDIAccess = async (o) => {
    window.__midiAsked++;
    if (cfg.midi === "deny" && window.__midiAsked <= (cfg.denyTimes || 99)) throw new DOMException("Permission denied", "NotAllowedError");
    if (!o || !o.sysex) throw new Error("no sysex");
    return access;
  };
  window.__wake = 0;
  try { Object.defineProperty(navigator, "wakeLock", { value: { request: async () => { window.__wake++; return { release() {} }; } } }); } catch (_) {}
  // the trace of what the screen shows while it works
  const start = () => {
    const bar = document.getElementById("bar"), st = document.getElementById("status");
    if (!bar) return setTimeout(start, 5);
    const rec = () => window.__trace.push({ t: Date.now(), w: bar.style.width, s: st.textContent });
    new MutationObserver(rec).observe(bar, { attributes: true, attributeFilter: ["style"] });
    new MutationObserver(rec).observe(st, { childList: true, characterData: true, subtree: true });
  };
  document.addEventListener("DOMContentLoaded", start);
}

const unitFor = (key, identity, extra = {}) => ({
  key, identity, name: identity.startsWith("ota-") ? "Felucca Update" : base.models[key].name,
  loaderId: "ota-" + base.models[key].name + "_900", after: base.models[key].product, ...extra,
});

async function openPage(browser, srv, units, opts = {}) {
  const ctx = await browser.newContext(opts.ctx || {});
  const page = await ctx.newPage();
  page.__errors = [];
  page.on("pageerror", (e) => { page.__errors.push(e.message); console.log("pageerror:", e.message); });
  page.on("dialog", (d) => d.dismiss().catch(() => {}));
  await page.addInitScript(fakeMidi, { units, midi: opts.midi, gear: opts.gear, denyTimes: opts.denyTimes });
  const host = opts.host || "127.0.0.1";
  await page.goto(`http://${host}:${srv.address().port}${opts.path || "/install/"}${opts.q || ""}`);
  await page.waitForFunction(() => document.getElementById("ver").textContent !== "" || !document.getElementById("browser").hidden, null, { timeout: 15000 }).catch(() => {});
  return { page, ctx };
}
const connect = async (page) => { await page.click("#connect"); await page.waitForFunction(() => !document.getElementById("connect").disabled && !/Looking|Buscando/.test(document.getElementById("found").textContent), null, { timeout: 60000 }); };
const text = (page, sel) => page.textContent(sel);
const finish = (page, ms = 240000) => page.waitForFunction(() => !document.getElementById("result").hidden && document.getElementById("busy").hidden, null, { timeout: ms });
const units = (page) => page.evaluate(() => window.__units.map((u) => ({ bad: u.bad, served: u.served, upgrades: u.upgrades, step2: u.step2, s2: u.s2, completed: u.completed, sentBytes: u.sentBytes, identity: u.identity, n: u.image && u.image.length, log: u.log.slice(-6) })));
const trace = (page) => page.evaluate(() => window.__trace);
// widths on the bar as numbers
const widths = (tr) => tr.map((x) => parseFloat(x.w)).filter((x) => !isNaN(x));
const SHOTS = "/mnt/project-files/livenperf/qa/editor-web/capturas/";
async function shot(page, name, full = true) { try { fs.mkdirSync(SHOTS, { recursive: true }); await page.screenshot({ path: path.join(SHOTS, name), fullPage: full }); } catch (e) { console.log("screenshot " + name + ": " + e.message); } }

// the version note a manifest's model names, as js/installer.js says it: English first, then Spanish
const noteText = (key, es = false) => JSON.parse(fs.readFileSync(path.join(HERE, "js/installer.js"), "utf8").match(new RegExp(`\\b${key}: ("(?:[^"\\\\]|\\\\.)*")`, "g"))[es ? 1 : 0].replace(/^\w+: /, ""));
module.exports = { noteText, info, HERE, ROOT, PKG, base, clone, site, serve, fakeMidi, unitFor, openPage, connect, text, finish, units, trace, widths, ok, result, shot, log };
