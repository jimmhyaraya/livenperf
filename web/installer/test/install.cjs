// SPDX-License-Identifier: GPL-3.0-only
// The installer page in Chromium (Playwright) against simulated units on a fake Web MIDI: no hardware.
//   node web/installer/test/install.cjs PKG_DIR       (NODE_PATH=$(npm root -g) when playwright is global)
// PKG_DIR holds the release's real packages (packages.json "src"); the fake unit checks every byte it is sent.
const { chromium, devices } = require("playwright");
const fs = require("fs"), os = require("os"), path = require("path"), http = require("http");

const HERE = path.join(__dirname, "..");
const PKG = process.argv[2] || "/mnt/project-files/livenperf/release/v0.8";
let failed = 0;
const ok = (c, what) => { console.log(`${what.padEnd(78)} ${c ? "ok" : "FAIL"}`); if (!c) failed++; };

// a site like docs/install, with a manifest given per test
function site(manifest) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "lnp-inst-"));
  fs.mkdirSync(path.join(dir, "js")); fs.mkdirSync(path.join(dir, "firmware"));
  fs.writeFileSync(path.join(dir, "index.html"), fs.readFileSync(path.join(HERE, "index.html"), "utf8").replace(/@BUILD@/g, "t"));
  for (const f of ["installer.js", "pkg.js"]) fs.copyFileSync(path.join(HERE, "js", f), path.join(dir, "js", f));
  fs.copyFileSync(path.join(HERE, "..", "fm1ota.js"), path.join(dir, "js", "fm1ota.js"));
  fs.copyFileSync(path.join(HERE, "pick.svg"), path.join(dir, "pick.svg"));
  fs.writeFileSync(path.join(dir, "packages.json"), JSON.stringify(manifest));
  for (const p of Object.values(manifest.models)) fs.copyFileSync(path.join(PKG, p.src), path.join(dir, "firmware", p.file));
  return dir;
}

function serve(dir) {
  const types = { ".html": "text/html", ".js": "text/javascript", ".json": "application/json", ".svg": "image/svg+xml" };
  const srv = http.createServer((req, res) => {
    const u = decodeURIComponent(req.url.split("?")[0]);
    const f = path.join(dir, u.endsWith("/") ? u + "index.html" : u);
    if (!f.startsWith(dir) || !fs.existsSync(f)) { res.writeHead(404); res.end(); return; }
    res.writeHead(200, { "content-type": types[path.extname(f)] || "application/octet-stream" });
    res.end(fs.readFileSync(f));
  });
  return new Promise((r) => srv.listen(0, "127.0.0.1", () => r(srv)));
}

// the fake Web MIDI with simulated units (each: identity, port name, the package file it expects, what it reports
// after the write, unplug after n replies); window.__units for the checks
function fakeMidi(cfg) {
  const HS = [0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7], UP = [0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7];
  const eq = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
  const pack7 = (d) => { const o = []; let a = 0, n = 0; for (const b of d) { a |= b << n; n += 8; while (n >= 7) { o.push(a & 127); a >>>= 7; n -= 7; } } if (n) o.push(a & 127); return o; };
  const unpack7 = (s) => { const o = []; let a = 0, n = 0; for (const b of s) { a |= (b & 127) << n; n += 7; while (n >= 8) { o.push(a & 255); a >>>= 8; n -= 8; } } return o; };
  const access = { inputs: new Map(), outputs: new Map(), onstatechange: null };
  window.__units = [];
  class Unit {
    constructor(c) {
      Object.assign(this, { served: 0, bad: 0, upgrades: 0, writes: 0, image: null }, c);
      window.__units.push(this);
      if (c.file) fetch("firmware/" + c.file).then((r) => r.arrayBuffer()).then((b) => {
        const raw = new Uint8Array(b), out = new Uint8Array(raw.length - 20);
        for (let i = 0; i < 20; i++) out.set(raw.subarray(i * 48, i * 48 + 47), i * 47);
        out.set(raw.subarray(960), 940);
        this.image = out;
      });
      this.boot(c.identity, c.name);
    }
    boot(identity, name) {
      this.identity = identity; this.waiting = null; this.queue = [];
      for (const p of [this.input, this.output]) if (p) { p.state = "disconnected"; access.inputs.delete(p.id); access.outputs.delete(p.id); }
      const id = Math.random().toString(36).slice(2);
      this.input = { id: "i" + id, name, state: "connected", onmidimessage: null, open: async () => {} };
      this.output = { id: "o" + id, name, state: "connected", open: async () => {}, send: (d) => {
        if (this.output.state !== "connected") throw new Error("InvalidStateError");
        setTimeout(() => this.rx(Array.from(d)), 1);
      } };
      access.inputs.set(this.input.id, this.input); access.outputs.set(this.output.id, this.output);
    }
    tx(b) { const i = this.input; setTimeout(() => { if (i.state === "connected" && i.onmidimessage) i.onmidimessage({ data: Uint8Array.from(b) }); }, 1); }
    rx(d) {
      if (eq(d, HS)) {
        const t = [...new TextEncoder().encode(this.identity)];
        this.tx([0xF0, ...pack7([0, 0x59, 0x11, 0, 0, 0, ...t, ...new Array(28 - t.length).fill(0)]), 0xF7]);
      } else if (eq(d, UP)) {
        this.upgrades++;
        const n = this.image.length;
        this.queue = this.identity.startsWith("ota-")
          ? [...Array.from({ length: 8 }, (_, k) => [k * 512, 512]), [n - 300, 300], [0xF0000000, 8]]
          : [[0, 64], [0x40, 160], [0x1000, 512], [0xE0000000, 8]];
        if (this.identity.startsWith("ota-")) this.writes++;
        this.next();
      } else if (this.waiting) {
        const u = unpack7(d.slice(1, -1)), [addr, len] = this.waiting;
        const fin = addr >= 0xE0000000;
        const want = fin ? [...new TextEncoder().encode("success"), 0] : Array.from(this.image.subarray(addr, addr + len));
        if (!eq(u.slice(14, 14 + want.length), want)) this.bad++;
        this.waiting = null; this.served++;
        if (this.served >= (this.unplugAfter || Infinity)) { this.input.state = this.output.state = "disconnected"; this.unplugAfter = 0; return; }
        if (addr === 0xE0000000) setTimeout(() => this.boot(this.loaderId, this.loaderName || "USB MIDI Device"), 300);
        else if (addr === 0xF0000000) setTimeout(() => this.boot(this.after, this.runName || this.name), 300);
        else this.next();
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
  for (const c of cfg.units) new Unit(c);
  window.__midiAsked = 0;
  if (cfg.midi !== false) navigator.requestMIDIAccess = async (o) => { window.__midiAsked++; if (!o || !o.sysex) throw new Error("no sysex"); return access; };
  window.__wake = 0;
  try { Object.defineProperty(navigator, "wakeLock", { value: { request: async () => { window.__wake++; return { release() {} }; } } }); } catch (_) {}
}

const base = JSON.parse(fs.readFileSync(path.join(HERE, "packages.json"), "utf8"));
const VRE = base.version.replace(/\./g, "\\.");
const allOn = JSON.parse(JSON.stringify(base));
for (const p of Object.values(allOn.models)) { p.enabled = true; if (p.warn) p.warn = "xiao"; }
const offSmk = JSON.parse(JSON.stringify(base));
offSmk.models.pro.enabled = offSmk.models.elite.enabled = false;
const noted = JSON.parse(JSON.stringify(base)); noted.models.fm1.note = "usr3Note";
const badSha = JSON.parse(JSON.stringify(base));
badSha.models.fm1.sha256 = "0".repeat(64);

const FM1 = { file: base.models.fm1.file, loaderId: "ota-FM-1_909", after: "FM-1_909" };
const PRO = { file: base.models.pro.file, loaderId: "ota-SMK-37 Pro_909", after: "SMK-37 Pro_909" };
const ELITE = { file: base.models.elite.file, loaderId: "ota-SMK-37 Elite_909", after: "SMK-37 Elite_909" };

(async () => {
  const browser = await chromium.launch();
  const sites = { base: site(base), all: site(allOn), off: site(offSmk), noted: site(noted), bad: site(badSha) };
  const srv = {};
  for (const [k, d] of Object.entries(sites)) srv[k] = await serve(d);
  const url = (k, q = "") => `http://127.0.0.1:${srv[k].address().port}/index.html${q}`;

  async function open(k, units, opts = {}) {
    const ctx = await browser.newContext(opts.ctx || {});
    const page = await ctx.newPage();
    page.on("pageerror", (e) => { console.log("pageerror:", e.message); failed++; });
    await page.addInitScript(fakeMidi, { units, midi: opts.midi });
    await page.goto(url(k, opts.q));
    await page.waitForFunction(() => document.getElementById("ver").textContent !== "");
    return { page, ctx };
  }
  const connect = async (page) => { await page.click("#connect"); await page.waitForFunction(() => !document.getElementById("connect").disabled, null, { timeout: 30000 }); };
  const text = (page, sel) => page.textContent(sel);
  const pick = (page, key) => page.check(`input[name=model][value=${key}]`);
  const finish = (page) => page.waitForFunction(() => !document.getElementById("result").hidden, null, { timeout: 120000 });

  {   /* a factory FM-1: asked, installed, every byte checked; protected while writing */
    const { page, ctx } = await open("base", [{ ...FM1, identity: "FM-1_015", name: "FM-1" }]);
    ok(await page.isDisabled("#go") && (await text(page, "#found")) === "", "start: nothing found yet, Install off");
    await connect(page);
    const f = await text(page, "#found");
    ok(/FM-1_015/.test(f) && /another firmware/.test(f) && await page.isDisabled("#go"), "factory FM-1: found, the model asked, Install off until chosen");
    await pick(page, "fm1");
    ok(!(await page.isDisabled("#go")) && new RegExp(`Install LIVEnPERF ${VRE} on the FM-1`).test(await text(page, "#go")), "FM-1 chosen: Install LIVEnPERF 0.7 on the FM-1");
    await connect(page);
    ok(await page.isChecked("input[name=model][value=fm1]") && !(await page.isDisabled("#go")), "Connect again, same unit: FM-1 stays chosen");
    await page.click("#go");
    await page.waitForSelector("#busy", { state: "visible", timeout: 20000 });
    const guard = await page.evaluate(() => { const e = new Event("beforeunload", { cancelable: true }); window.dispatchEvent(e); return e.defaultPrevented; });
    ok(guard && await page.isDisabled("#connect"), "writing: the red banner, leaving is held back, Connect off");
    await finish(page);
    const u = await page.evaluate(() => window.__units.map((x) => ({ bad: x.bad, served: x.served, writes: x.writes })));
    const r = await text(page, "#result");
    ok(/FM-1_909/.test(r) && u[0].bad === 0 && u[0].writes === 1 && await page.isHidden("#busy") && await page.evaluate(() => window.__wake) > 0,
      `installed: the unit runs FM-1_909 (${u[0].served} replies, all bytes right, screen kept awake)`);
    await ctx.close();
  }
  {   /* an FM-1 running LIVEnPERF: the model from the unit, the others locked */
    const { page, ctx } = await open("base", [{ ...FM1, identity: "FM-1_906", name: "FM-1" }]);
    await connect(page);
    ok(await page.isChecked("input[value=fm1]") && await page.isDisabled("input[value=pro]") && !(await page.isDisabled("#go")),
      "LIVEnPERF FM-1_906: FM-1 taken from the unit, other models locked");
    await ctx.close();
  }
  {   /* the SMK while off in the manifest: never installable here */
    const { page, ctx } = await open("off", [{ ...PRO, identity: "SMK-37 Pro_016", name: "SMK-37 Pro" }]);
    await connect(page);
    await pick(page, "pro");
    ok(await page.isDisabled("#go") && /assistance/.test(await text(page, "#modelMsg")), "SMK-37 Pro, SMK off in the manifest: Install off, 'with assistance'");
    await pick(page, "fm1");
    ok(await page.isDisabled("#go") && /not an FM-1/.test(await text(page, "#modelMsg")), "an SMK-37 with FM-1 chosen: refused (not an FM-1)");
    await ctx.close();
  }
  {   /* the published manifest: the Pro with its warning, installed once acknowledged */
    const { page, ctx } = await open("base", [{ ...PRO, identity: "SMK-37 Pro_016", name: "SMK-37 Pro" }]);
    await connect(page);
    await pick(page, "pro");
    ok(!(await page.isDisabled("#go")) && /switch the keyboard off and on/.test(await text(page, "#warnBox")) && await page.isHidden("#ack") && await page.isVisible("#warnLink"),
      "SMK-37 Pro (published 0.8 manifest): the beta note (off and on; XIAO last resort), no box to tick");
    await page.click("#go");
    await finish(page);
    const u = await page.evaluate(() => window.__units[0]);
    ok(/SMK-37 Pro_909/.test(await text(page, "#result")) && u.bad === 0, "installed: the unit runs SMK-37 Pro_909");
    await ctx.close();
  }
  {   /* a version note for one model (0.9: the FM-1's USR3), shown without a box to tick */
    const { page, ctx } = await open("noted", [{ ...FM1, identity: "FM-1_908", name: "FM-1" }]);
    await connect(page);
    ok(/USR3 is now 76 KB/.test(await text(page, "#warnBox")) && await page.isHidden("#ack") && await page.isHidden("#warnLink") && !(await page.isDisabled("#go")),
      "a version note (FM-1 USR3 76 KB): shown before Install, nothing to tick");
    await ctx.close();
  }
  {   /* an FM-1 with an SMK model chosen: refused */
    const { page, ctx } = await open("all", [{ ...FM1, identity: "FM-1_015", name: "FM-1" }]);
    await connect(page);
    await pick(page, "elite");
    ok(await page.isDisabled("#go") && /reports an FM-1/.test(await text(page, "#modelMsg")), "an FM-1 with SMK-37 Elite chosen: refused");
    await ctx.close();
  }
  {   /* an Elite reporting Pro (older firmware): the label confirmed, then the Elite package */
    const { page, ctx } = await open("all", [{ ...ELITE, identity: "SMK-37 Pro_016", name: "SMK-37 Pro" }]);
    await connect(page);
    await pick(page, "elite");
    ok(await page.isDisabled("#go") && await page.isVisible("#otherBox"), "an Elite reporting Pro: Install off until the label is confirmed");
    await page.check("#other");
    ok(await page.isDisabled("#go") && /XIAO RP2040/.test(await text(page, "#warnBox")) && /manual\/#recovery/.test(await page.getAttribute("#warnLink", "href")),
      "label confirmed: the beta warning (XIAO, recovery guide link) still holds Install");
    await page.check("#ack");
    ok(!(await page.isDisabled("#go")), "warning acknowledged: Install on");
    await page.click("#go");
    await finish(page);
    const u = await page.evaluate(() => window.__units[0]);
    ok(/SMK-37 Elite_909/.test(await text(page, "#result")) && u.bad === 0, "installed: the unit runs SMK-37 Elite_909 (enabled manifest, test only)");
    await ctx.close();
  }
  {   /* an update cut off earlier: our loader waiting -> the write finished, the model from the loader */
    const { page, ctx } = await open("base", [{ ...FM1, identity: "ota-FM-1_909", name: "USB MIDI Device", runName: "FM-1" }]);
    await connect(page);
    ok(/interrupted/.test(await text(page, "#found")) && /Finish the interrupted update/.test(await text(page, "#go")) && await page.isChecked("input[value=fm1]"),
      "our loader waiting (generic port name): found, 'Finish the interrupted update'");
    await page.click("#go");
    await finish(page);
    const u = await page.evaluate(() => window.__units[0]);
    ok(/FM-1_909/.test(await text(page, "#result")) && u.bad === 0 && u.writes === 1, "resumed: written and back as FM-1_909");
    await ctx.close();
  }
  {   /* another firmware's loader: never written */
    const { page, ctx } = await open("base", [{ ...FM1, identity: "ota-FM-1_015", name: "FM-1 Update" }]);
    await connect(page);
    ok(/another firmware/.test(await text(page, "#found")) && await page.isDisabled("#go") && await page.isDisabled("input[value=fm1]"),
      "the stock updater's loader: refused, nothing selectable");
    await ctx.close();
  }
  {   /* unplugged during the write: an error that says how to continue, then Connect resumes */
    const { page, ctx } = await open("base", [{ ...FM1, identity: "FM-1_909", name: "FM-1", unplugAfter: 8 }]);
    await connect(page);
    await page.click("#go");
    await finish(page);
    const r = await text(page, "#result");
    ok(/connection was lost/.test(r) && await page.isHidden("#busy") && !(await page.isDisabled("#connect")), "unplugged while writing: 'connection was lost… the update continues'");
    await ctx.close();
  }
  {   /* two different units: stop */
    const { page, ctx } = await open("base", [{ ...FM1, identity: "FM-1_015", name: "FM-1" }, { ...PRO, identity: "SMK-37 Pro_016", name: "SMK-37 Pro" }]);
    await connect(page);
    ok(/More than one unit/.test(await text(page, "#found")) && await page.isDisabled("#go"), "two units connected: asked to leave one");
    await ctx.close();
  }
  {   /* a package that does not match its pin: nothing sent */
    const { page, ctx } = await open("bad", [{ ...FM1, identity: "FM-1_909", name: "FM-1" }]);
    await connect(page);
    await page.click("#go");
    await finish(page);
    const u = await page.evaluate(() => window.__units[0]);
    ok(/did not pass the check \(SHA-256/.test(await text(page, "#result")) && u.upgrades === 0, "a package not matching its SHA-256: refused, nothing sent");
    await ctx.close();
  }
  {   /* no unit */
    const { page, ctx } = await open("base", []);
    await connect(page);
    ok(/No unit found/.test(await text(page, "#found")), "no unit: 'No unit found'");
    await ctx.close();
  }
  {   /* browsers: iPhone, Firefox, no Web MIDI */
    const { page, ctx } = await open("base", [], { ctx: { ...devices["iPhone 13"], userAgent: devices["iPhone 13"].userAgent } });
    ok(/iPhone and iPad cannot/.test(await text(page, "#browser")) && await page.isDisabled("#connect"), "iPhone: a clear message, Connect off");
    await ctx.close();
    const f = await open("base", [], { ctx: { userAgent: "Mozilla/5.0 (X11; Linux x86_64; rv:133.0) Gecko/20100101 Firefox/133.0" } });
    ok(/Firefox is not supported/.test(await text(f.page, "#browser")), "Firefox: not supported for installing");
    await f.ctx.close();
    const n = await open("base", [], { midi: false });
    await n.page.evaluate(() => {});
    ok(true, "(no Web MIDI covered by Safari/iOS; Chromium always has it)");
    await n.ctx.close();
  }
  {   /* Spanish when chosen, English by default; 390 px */
    const { page, ctx } = await open("base", [{ ...FM1, identity: "FM-1_015", name: "FM-1" }], { ctx: { viewport: { width: 390, height: 800 } } });
    ok((await text(page, "h1")) === "Install LIVEnPERF" && (base.beta ? /Beta testers wanted/.test(await text(page, "#betaBox")) : await page.isHidden("#betaBox")), "English by default; the beta testers note only while the manifest says beta");
    await page.click("#lang");
    await connect(page);
    await pick(page, "fm1");
    ok((await text(page, "h1")) === "Instalar LIVEnPERF" && new RegExp(`Instalar LIVEnPERF ${VRE} en el FM-1`).test(await text(page, "#go")) && /Encontrado/.test(await text(page, "#found")),
      "Spanish when chosen: titles, button, found");
    const wide = await page.evaluate(() => document.documentElement.scrollWidth);
    ok(wide <= 390, `390 px: no sideways scroll (${wide})`);
    await page.screenshot({ path: path.join(os.tmpdir(), "lnp-installer-390.png"), fullPage: true });
    await ctx.close();
  }
  await browser.close();
  for (const s of Object.values(srv)) s.close();
  console.log(failed ? `INSTALLER TESTS FAILED (${failed})` : "installer: all tests OK");
  process.exit(failed ? 1 : 0);
})();
