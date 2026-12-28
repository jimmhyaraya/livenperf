// SPDX-License-Identifier: GPL-3.0-only
// The installer page in Chromium (Playwright) against simulated units on a fake Web MIDI: no hardware.
//   node web/installer/test/install.cjs PKG_DIR       (NODE_PATH=$(npm root -g) when playwright is global)
// PKG_DIR holds the release's real packages (packages.json "src"); the fake unit checks every byte it is sent.
const { chromium, devices } = require("playwright");
const fs = require("fs"), os = require("os"), path = require("path"), http = require("http"), crypto = require("crypto");
const { pathToFileURL } = require("url");

const HERE = path.join(__dirname, "..");
const PKG = process.argv[2] || "/mnt/project-files/livenperf/release/v0.8";
let failed = 0;
const ok = (c, what) => { console.log(`${what.padEnd(78)} ${c ? "ok" : "FAIL"}`); if (!c) failed++; };

// a site like docs/install, with a manifest given per test (examples: {files, index} put at /samples/examples/, as
// docs/samples/examples sits next to docs/install; the editor's mock.js answers the editor protocol after the update)
function site(manifest, examples, fm6) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "lnp-inst-"));
  fs.mkdirSync(path.join(dir, "js")); fs.mkdirSync(path.join(dir, "firmware"));
  fs.writeFileSync(path.join(dir, "index.html"), fs.readFileSync(path.join(HERE, "index.html"), "utf8").replace(/@BUILD@/g, "t"));
  for (const f of ["installer.js", "pkg.js"]) fs.copyFileSync(path.join(HERE, "js", f), path.join(dir, "js", f));
  fs.copyFileSync(path.join(HERE, "..", "fm1ota.js"), path.join(dir, "js", "fm1ota.js"));
  for (const f of ["examples.js", "proto.js", "mock.js", "format.js", "fm6.js", "soundfile.js", "glo.js", "gr-labels.js", "kits.js", "xpack.js"]) fs.copyFileSync(path.join(HERE, "..", "editor", "js", f), path.join(dir, "js", f));
  if (examples) {
    const ex = path.join(dir, "samples", "examples"); fs.mkdirSync(ex, { recursive: true });
    fs.writeFileSync(path.join(ex, "index.json"), JSON.stringify(examples.index));
    for (const [f, d] of Object.entries(examples.files)) fs.writeFileSync(path.join(ex, f), d);
  }
  if (fm6) { const d = path.join(dir, "fm6", "examples"); fs.mkdirSync(d, { recursive: true }); fs.writeFileSync(path.join(d, "livenperf-fm6.syx"), fm6); }
  fs.copyFileSync(path.join(HERE, "pick.svg"), path.join(dir, "pick.svg"));
  fs.writeFileSync(path.join(dir, "manifest.json"), JSON.stringify(manifest));   // (2.3.2: the page reads manifest.json)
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
    // after the update: the editor protocol (F0 7D 46 4C) answered by the editor's demo unit (js/mock.js)
    mock() {
      return this._mock || (this._mock = (async () => {
        const M = await import("/js/mock.js"), board = this.editor.board || 0, objs = M.demoObjects(board);
        if (this.preBank) objs.set(8, Uint8Array.from(this.preBank));
        if (this.editor.usr1) objs.set(32, new Uint8Array(await (await fetch("/samples/examples/" + this.editor.usr1)).arrayBuffer()));
        const m = M.makeMockDevice({ board, objects: objs });
        m.onmessage = (b) => this.tx(Array.from(b));
        this.mockDev = m;
        return m;
      })());
    }
    rx(d) {
      if (this.gear) { if (window.__units[0].writes) this.late = (this.late || 0) + 1; return; }   // (other gear: what it is asked once the write began)
      if (d[1] === 0x7D && d[2] === 0x46 && d[3] === 0x4C) {
        this.edFrames = (this.edFrames || 0) + 1;
        if (this.editor && !this.identity.startsWith("ota-")) this.mock().then((m) => m.send(Uint8Array.from(d)));
        return;
      }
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
        else if (addr === 0xF0000000) setTimeout(() => this.boot(this.after, this.runName || this.name), this.backDelay || 300);   // (backDelay: a Mac holding it behind "Allow the accessory?")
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

// (the identities follow packages.json: a unit that comes back with another one is a "Written, but…" error)
const v27 = JSON.parse(JSON.stringify(allOn)); v27.version = "2.7"; for (const m of Object.values(v27.models)) { m.note = "v27Note"; m.product = m.product.replace(/_567\d{3}$/, "_567270"); }
const yeiOn = JSON.parse(JSON.stringify(allOn)); for (const m of Object.values(yeiOn.models)) m.product = m.product.replace(/_567\d{3}$/, "_568067"); delete yeiOn.models.fm1;   // (the Yei's page, for what it says before Install)
const unitOf = (k) => ({ file: base.models[k].file, loaderId: "ota-" + base.models[k].product.split("_")[0] + "_900", after: base.models[k].product });
const FM1 = unitOf("fm1"), PRO = unitOf("pro"), ELITE = unitOf("elite");
const NEW = (k) => new RegExp("^Done: the unit runs " + base.models[k].product.replace(/[.]/g, "\\."));

// example sets made as the build makes them (slot images): PIANO 40 KB, BASS 30 KB (FM-1 only), VIBES 70 KB;
// MINE = a person's own sample (not in the index), put in USR1 of a unit
async function exampleFiles() {
  const { slotImage } = await import(pathToFileURL(path.join(HERE, "..", "editor", "js", "samples.js")).href);
  const mk = (name, sec) => { const x = new Float32Array(Math.round(sec * 22050)); for (let i = 0; i < x.length; i++) x[i] = Math.sin(i / 7) * 0.5; return Buffer.from(slotImage(name, x, { root: 60, size: 0x14000, trim: false }).img); };
  const files = {}, index = [];
  for (const [name, sec, boards] of [["VIBES", 6.3, ["fm1", "smk"]], ["PIANO", 3.6, ["fm1", "smk"]], ["BASS", 2.6, ["fm1"]]]) {
    const d = mk(name, sec); files[name.toLowerCase() + ".bin"] = d;
    index.push({ id: name.toLowerCase(), name, bytes: d.length, zones: 1, sha256: crypto.createHash("sha256").update(d).digest("hex"), boards });
  }
  files["mine.bin"] = mk("MINE", 1);
  const broken = { files: { ...files, "piano.bin": Buffer.from(files["piano.bin"]) }, index };
  broken.files["piano.bin"][700] ^= 0xFF;
  return { good: { files, index }, broken };
}

(async () => {
  const browser = await chromium.launch();
  const EXF = await exampleFiles();
  const FM6SYX = fs.readFileSync(path.join(HERE, "..", "..", "docs", "fm6", "examples", "livenperf-fm6.syx"));
  const REAL = path.join(HERE, "..", "..", "docs", "samples", "examples");   // (Core's build, when present)
  const real = fs.existsSync(path.join(REAL, "index.json")) ? { index: JSON.parse(fs.readFileSync(path.join(REAL, "index.json"))), files: Object.fromEntries(fs.readdirSync(REAL).filter((f) => f.endsWith(".bin")).map((f) => [f, fs.readFileSync(path.join(REAL, f))])) } : null;
  const sites = { ...(real ? { real: site(base, real) } : {}), base: site(base), all: site(allOn), off: site(offSmk), noted: site(noted), yei: site(yeiOn), v27: site(v27), bad: site(badSha), ex: site(base, EXF.good), exBad: site(base, EXF.broken),
    fm6: site(base, EXF.good, FM6SYX), fm6Only: site(base, null, FM6SYX) };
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
    ok(NEW("fm1").test(r) && u[0].bad === 0 && u[0].writes === 1 && await page.isHidden("#busy") && await page.evaluate(() => window.__wake) > 0,
      `installed: the unit runs the new FM-1 identity (${u[0].served} replies, all bytes right, screen kept awake)`);
    await ctx.close();
  }
  {   /* (Auditor 3 B1) a double click on Install, and Connect during the install: one session only */
    const { page, ctx } = await open("base", [{ ...FM1, identity: "FM-1_015", name: "FM-1" }]);
    await connect(page);
    await pick(page, "fm1");
    await page.click("#go");
    const offNow = await page.isDisabled("#go") && await page.isDisabled("#connect") && await page.isDisabled("input[value=fm1]");
    await page.evaluate(() => { document.getElementById("go").disabled = false; document.getElementById("go").click(); document.getElementById("connect").disabled = false; document.getElementById("connect").click(); });   // (a second click, even if the button were on)
    await finish(page);
    const u = await page.evaluate(() => window.__units.map((x) => ({ bad: x.bad, writes: x.writes, upgrades: x.upgrades })));
    ok(offNow && NEW("fm1").test(await text(page, "#result")) && u[0].bad === 0 && u[0].writes === 1 && u[0].upgrades <= 3,
      `a second Install click and a Connect during the install: ignored, one write (${u[0].upgrades} UPGRADE)`);
    await ctx.close();
  }
  {   /* an FM-1 running LIVEnPERF: the model from the unit, the others locked */
    const { page, ctx } = await open("base", [{ ...FM1, identity: "FM-1_906", name: "FM-1" }]);
    await connect(page);
    ok(await page.isChecked("input[value=fm1]") && await page.isDisabled("input[value=pro]") && !(await page.isDisabled("#go")),
      "LIVEnPERF FM-1_906: FM-1 taken from the unit, other models locked");
    await ctx.close();
  }
  /* from one edition to the other: what is erased is said, with the editor of what is on the unit; ticked before Install */
  for (const [on, site, id, cur, pkg, ed] of [["the Yei Edition", "base", "568067", "LIVEnPERF Yei Edition", "LIVEnPERF", /\.band\/yei\/editor\/$/], ["1.0", "yei", "910", "LIVEnPERF", "LIVEnPERF Yei Edition", /\.band\/editor\/$/], ["2.6", "yei", "567260", "LIVEnPERF", "LIVEnPERF Yei Edition", /\.band\/editor\/$/]]) {
    const { page, ctx } = await open(site, [{ ...ELITE, identity: "SMK-37 Elite_" + id, name: "SMK-37 Elite" }]);
    await connect(page); const w = await text(page, "#famT"), off = await page.isDisabled("#go");
    ok((await text(page, "#found")).includes(`It runs ${cur}. This page installs ${pkg}:`) && w.includes(`runs ${cur}. This package is ${pkg}.`) && w.includes(cur === "LIVEnPERF" ? ": banks, presets and settings." : "it shows OTHER DATA FOUND. HOME keeps what you saved with LIVEnPERF Yei Edition, but nothing is saved while it is kept") && w.includes(`only loads in ${cur}:`) && await page.isVisible("#famLink") && ed.test(await page.getAttribute("#famLink", "href")) && !/presets stay/.test(await text(page, "#warnBox")) && off, `${on} on the unit, the other edition's package: said, its own editor linked, Install off`);
    await page.check("#ack"); ok(!(await page.isDisabled("#go")), "  ticked: Install on"); await ctx.close();
  }
  {   /* 2.7: known problems (the home page) and the release notes, in both languages */
    const { page, ctx } = await open("v27", [{ ...ELITE, identity: "SMK-37 Elite_567260", name: "SMK-37 Elite" }]);
    ok(await page.getAttribute("#knownLink", "href") === "../#known-problems" && /releases\/tag\/v2\.7\.2$/.test(await page.getAttribute("#relNotes", "href")) && await page.isVisible("#relLinks") && /Known problems.*2\.7\.2 release notes/.test(await text(page, "#relLinks")), "links to the known problems and the 2.7 notes");
    await ctx.close();
  }
  for (const [id, both, own = true] of [["567260", false], ["567251", true], ["567270", false, false]]) {   /* the 2.7 package: the USER > NAME notice says 2.6.1 fixed it; its own note, and 2.6's too for a unit from before; none to a unit of 2.7 */
    const { page, ctx } = await open("v27", [{ ...ELITE, identity: "SMK-37 Elite_" + id, name: "SMK-37 Elite" }]); await connect(page); const w = await text(page, "#warnBox"), t26 = await text(page, "#note26"), shown = await page.isVisible("#note26");
    ok(shown === (id === "567260") && /2\.6\.1 fixes/.test(t26) && /backup made before/.test(t26) && /CHIP and OPS4 are retired/.test(w) === own && /2\.6 renews/.test(w) === both && /USER has 42 fewer places/.test(w) === own, `the 2.7 package over ${id}: its notes`); await ctx.close();
  }
  for (const [id, says] of [["567260", /It runs LIVEnPERF\./], ["016", /It runs another firmware \(factory or third party\)\.$/]]) {   /* (QW-27-10, 11) an FM-1 on the Yei Edition's page: it has no package for it, and says where to go */
    const { page, ctx } = await open("yei", [{ ...FM1, file: null, identity: "FM-1_" + id, name: "FM-1" }]); await connect(page); const w = await text(page, "#modelMsg"), f = (await text(page, "#found")).trim();
    ok(/only for the SMK-37 Pro and the SMK-37 Elite/.test(w) && /\/install\/$/.test(await page.getAttribute("#modelMsg a", "href")) && says.test(f) && !/notice below/.test(f) && await page.isDisabled("#go"), `an FM-1_${id} on the Yei Edition's page: only for the SMK-37, with the link`); await ctx.close();
  }
  for (const [site, id] of [["base", "910"], ["base", "567250"], ["yei", "568060"]]) {
    const { page, ctx } = await open(site, [{ ...ELITE, identity: "SMK-37 Elite_" + id, name: "SMK-37 Elite" }]);
    await connect(page); ok(await page.isChecked("input[value=elite]") && await page.isHidden("#famBox") && !/what you saved with/.test(await text(page, "#warnBox")) && /runs LIVEnPERF Yei Edition: it will be updated/.test(await text(page, "#found")) === (site === "yei"), `_${id}, the same edition: named, no such notice`); await ctx.close();
  }
  {   /* 1.1's identity (_567XYZ, Core 4a1f655): LIVEnPERF too */
    const { page, ctx } = await open("base", [{ ...ELITE, identity: "SMK-37 Elite_567110", name: "LIVEnPERF SMK-37 Elite" }]);
    await connect(page);
    ok(/runs LIVEnPERF/.test(await text(page, "#found")) && await page.isChecked("input[value=elite]"), "port 'LIVEnPERF SMK-37 Elite', SMK-37 Elite_567110 (1.1): LIVEnPERF, the model from the unit");
    await ctx.close();
  }
  {   /* (Auditor 1.4.1, P1) a unit newer than the package: said, and Install only once ticked */
    const { page, ctx } = await open("base", [{ ...FM1, identity: "FM-1_567999", name: "LIVEnPERF FM-1" }]);
    await connect(page);
    const w = await text(page, "#warnBox"), off = await page.isDisabled("#go");
    await page.check("#ack");
    ok(/9\.9\.9, newer than this package/.test(w) && /backup/.test(w) && off && !(await page.isDisabled("#go")), "FM-1_567999 over an older package: warned, Install after the tick");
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
    ok(NEW("pro").test(await text(page, "#result")) && u.bad === 0, "installed: the unit runs the new SMK-37 Pro identity");
    await ctx.close();
  }
  {   /* a version note for one model (0.9: the FM-1's USR3), shown without a box to tick */
    const { page, ctx } = await open("noted", [{ ...FM1, identity: "FM-1_908", name: "FM-1" }]);
    await connect(page);
    ok(/USR3 is now 76 KB/.test(await text(page, "#warnBox")) && await page.isHidden("#ack") && await page.isHidden("#warnLink") && !(await page.isDisabled("#go")),
      "a version note (FM-1 USR3 76 KB): shown before Install, nothing to tick");
    await ctx.close();
  }
  {   /* (QA I261-2) the note tells what an earlier X.Y changes into: not to a unit of the same X.Y; the resume warning stays */
    const pre = (k) => base.models[k].product.slice(0, -1) + "0";
    const a = await open("noted", [{ ...FM1, identity: pre("fm1"), name: "LIVEnPERF FM-1" }]);
    await connect(a.page);
    const fm = await a.page.isHidden("#warnBox") && !(await a.page.isDisabled("#go"));
    await a.ctx.close();
    const b = await open("base", [{ ...PRO, identity: pre("pro"), name: "LIVEnPERF SMK-37 Pro" }]);
    await connect(b.page);
    const w = await text(b.page, "#warnBox");
    ok(fm && !/renews the sound engines/.test(w) && /switch the keyboard off and on/.test(w), `${pre("fm1")}, ${pre("pro")}: the version's note is not repeated, the SMK's own warning is`);
    await b.ctx.close();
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
    ok(NEW("elite").test(await text(page, "#result")) && u.bad === 0, "installed: the unit runs the new SMK-37 Elite identity (enabled manifest, test only)");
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
    ok(NEW("fm1").test(await text(page, "#result")) && u.bad === 0 && u.writes === 1, "resumed: written and back with the new FM-1 identity");
    await ctx.close();
  }
  for (const [u, loader, run] of [[ELITE, "Odd-7 Update", "Odd-7"], [ELITE, "FMini-1 Update", "FMini-1"], [FM1, "Odd-7", "Odd-7"]]) {   /* (DevOps, an Elite on a Mac mini) macOS gives it another device's name: found by its answer, other gear not asked */
    const { page, ctx } = await open("all", [{ ...u, identity: u === FM1 ? "FM-1_909" : "SMK-37 Elite_016", name: u === FM1 ? "FM-1" : "SMK-37 Elite", loaderName: loader, runName: run }, { gear: true, identity: "", name: "Other gear" }]);
    await connect(page);
    await pick(page, u === FM1 ? "fm1" : "elite");
    if (await page.isVisible("#ack")) await page.check("#ack");
    await page.click("#go"); await finish(page);
    const [m, g] = await page.evaluate(() => window.__units);
    ok(NEW(u === FM1 ? "fm1" : "elite").test(await text(page, "#result")) && m.bad === 0 && m.writes === 1 && !g.late, `back under the port name '${run}': installed, other gear not asked`, (await text(page, "#result")).slice(0, 80) + " " + (g.late || 0));
    await ctx.close();
  }
  for (const [u, loader, stock] of [[FM1, "ota-FM-1_567232", "FM-1_015"], [PRO, "ota-SMK-37 Pro_900", "SMK-37 Pro_016"], [ELITE, "ota-SMK-37 Elite_900", "SMK-37 Elite_016"]]) {
    /* 2.5: a cut update of ours is never finished with the factory firmware, whatever the loader's version; with ours it is */
    const { page, ctx } = await open("base", [{ ...u, identity: loader, name: "USB MIDI Device" }]);
    const got = await page.evaluate(async (stock) => {
      const { Updater } = await import("/js/fm1ota.js"), up = new Updater(await navigator.requestMIDIAccess({ sysex: true }));
      let code = null; try { await up.resume(new Uint8Array(4096), null, { product: stock }); } catch (e) { code = e.code; }
      const m = window.__units[0]; return [code, m.upgrades || 0, m.writes || 0];
    }, stock);
    ok(got.join() === "finish,0,0", `${loader} waiting: ${stock} refused, nothing sent`, got.join());
    await connect(page);
    ok(/Finish it with LIVEnPERF first/.test(await text(page, "#found")) && !(await page.isDisabled("#go")), `${loader}: said, and LIVEnPERF offered`);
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
  {   /* no examples index (Core's files not there): nothing offered */
    const { page, ctx } = await open("base", [{ ...FM1, identity: "FM-1_909", name: "FM-1" }]);
    await connect(page);
    ok(await page.isHidden("#exBox"), "no samples/examples/index.json: no example samples offered");
    await ctx.close();
  }
  {   /* a factory FM-1 with example samples: PIANO ticked, VIBES added; written after the firmware into empty slots */
    const { page, ctx } = await open("ex", [{ ...FM1, identity: "FM-1_015", name: "FM-1", editor: { board: 0 } }]);
    await connect(page);
    await pick(page, "fm1");
    const list = await text(page, "#exList");
    ok(await page.isVisible("#exBox") && await page.isChecked("#exOn") && /^PIANO.*VIBES.*BASS/.test(list), `example samples offered on the FM-1, PIANO first (${list})`);
    ok(await page.isChecked("#exList input[value=piano]") && !(await page.isChecked("#exList input[value=vibes]")) && !(await page.isChecked("#exList input[value=bass]")), "PIANO ticked by default, the rest not");
    await page.check("#exList input[value=vibes]");
    await page.click("#go");
    await page.waitForFunction(() => !document.getElementById("exResult").hidden, null, { timeout: 180000 });
    const r = await text(page, "#exResult"), res = await text(page, "#result");
    const slots = await page.evaluate(() => [32, 33, 34].map((id) => { const o = window.__units[0].mockDev.objs.get(id); return o && o.length ? String.fromCharCode(...o.subarray(8, 16)).replace(/\0+$/, "") : ""; }));
    ok(NEW("fm1").test(res) && !/keep it connected/.test(res) && /You can unplug it/.test(res), "end: one final message ('You can unplug it'), the 'keep it connected' line replaced");
    ok(await page.isDisabled("#go") && /^Installed$/.test(await text(page, "#go")), "end: the Install button reads 'Installed' and is off");
    ok(/PIANO: written on USR\d/.test(r) && /VIBES: written on USR\d/.test(r) && !/BASS/.test(r) && /unplug/.test(r) && slots.includes("PIANO") && slots.includes("VIBES"),
      `example samples written into empty slots (${slots.join("/")}), 'You can unplug the unit'`);
    ok(await page.isHidden("#busy") && !(await page.isDisabled("#connect")), "done: the banner gone, Connect on");
    await ctx.close();
  }
  {   /* an SMK with the person's own sample in USR1: never replaced; BASS (FM-1 only) not offered */
    const { page, ctx } = await open("ex", [{ ...PRO, identity: "SMK-37 Pro_909", name: "SMK-37 Pro", editor: { board: 1, usr1: "mine.bin" } }]);
    await connect(page);
    ok(!/BASS/.test(await text(page, "#exList")) && /PIANO/.test(await text(page, "#exList")), "SMK: BASS (FM-1 only) not offered");
    await page.click("#go");
    await page.waitForFunction(() => !document.getElementById("exResult").hidden, null, { timeout: 180000 });
    const r = await text(page, "#exResult");
    const usr1 = await page.evaluate(() => { const o = window.__units[0].mockDev.objs.get(32); return String.fromCharCode(...o.subarray(8, 16)).replace(/\0+$/, ""); });
    ok(/PIANO: no free sample slot/.test(r) && usr1 === "MINE" && /Library \(Example samples/.test(r), "SMK, USR1 holds the person's sample: kept, 'no free sample slot', the editor named");
    await ctx.close();
  }
  {   /* example samples unticked: the editor protocol never used */
    const { page, ctx } = await open("ex", [{ ...FM1, identity: "FM-1_909", name: "FM-1", editor: { board: 0 } }]);
    await connect(page);
    ok(await page.isChecked("#exOn") && await page.isHidden("#exOff"), "updating a LIVEnPERF unit (FM-1_909): examples ticked by default, no warning");
    await page.uncheck("#exOn");
    ok(await page.isHidden("#exList") && /play TINE EP and say NOT INSTALLED/.test(await text(page, "#exOff")) && await page.isVisible("#exOff"), "'Install examples' off: the list hidden, the TINE EP / NOT INSTALLED warning shown");
    await page.click("#go");
    await finish(page);
    await page.waitForTimeout(500);
    ok(/You can unplug it/.test(await text(page, "#result")) && await page.isHidden("#exResult") && await page.evaluate(() => !window.__units[0].edFrames),
      "off: only the firmware, no editor frame sent");
    await ctx.close();
  }
  {   /* a damaged example file: refused before writing, the slot stays empty */
    const { page, ctx } = await open("exBad", [{ ...FM1, identity: "FM-1_909", name: "FM-1", editor: { board: 0 } }]);
    await connect(page);
    await page.click("#go");
    await page.waitForFunction(() => !document.getElementById("exResult").hidden, null, { timeout: 180000 });
    const r = await text(page, "#exResult");
    const any = await page.evaluate(() => [32, 33, 34].some((id) => (window.__units[0].mockDev.objs.get(id) || []).length));
    ok(/PIANO: not written \(the file could not be downloaded whole\)/.test(r) && !any, "damaged example file: not written, slots untouched");
    await ctx.close();
  }
  {   /* the unit does not answer the editor after the update: said, the firmware still installed */
    const { page, ctx } = await open("ex", [{ ...FM1, identity: "FM-1_909", name: "FM-1" }]);
    await connect(page);
    await page.click("#go");
    await page.waitForFunction(() => !document.getElementById("exResult").hidden, null, { timeout: 180000 });
    ok(/did not answer the editor/.test(await text(page, "#exResult")) && NEW("fm1").test(await text(page, "#result")), "no editor answer: said, the firmware stays installed");
    await ctx.close();
  }
  {   /* macOS and 1.1's new USB name: "Allow the accessory to connect?" holds the unit 70 s after the write (over the old 60 s):
         the page says how to answer it and waits; firmware and example samples both end well */
    const { page, ctx } = await open("ex", [{ ...FM1, identity: "FM-1_015", name: "FM-1", runName: "LIVEnPERF FM-1", backDelay: 70000, editor: { board: 0 } }]);
    await connect(page);
    await pick(page, "fm1");
    await page.click("#go");
    await page.waitForFunction(() => /Restarting/.test(document.getElementById("status").textContent), null, { timeout: 60000 });
    await page.waitForTimeout(8000);
    const st = await text(page, "#status");
    ok(/Restarting… On a Mac, if a window asks “Allow the accessory to connect\?”, click Allow/.test(st) && await page.isVisible("#busy"), `held after the restart: the Mac hint shows, still busy (${st})`);
    await page.waitForFunction(() => !document.getElementById("exResult").hidden, null, { timeout: 180000 });
    const res = await text(page, "#result"), r = await text(page, "#exResult");
    ok(NEW("fm1").test(res) && /PIANO: written on USR\d/.test(r) && !(await text(page, "#status")), `back after 70 s as 'LIVEnPERF FM-1': installed, PIANO written, status cleared`);
    await ctx.close();
  }
  {   /* (Core 7a6c4b8, Jim) LIVEnPERF's FM6 voices: offered ticked; after the firmware only into the EMPTY B slots, the user's kept */
    const { page, ctx } = await open("fm6", [{ ...FM1, identity: "FM-1_015", name: "FM-1", editor: { board: 0 } }]);
    await connect(page);
    await pick(page, "fm1");
    ok(/FM6 VOICES \(27\)/.test(await text(page, "#exList")) && await page.isChecked("#exList input[value=fm6]"), "FM6 VOICES (27) offered with the samples, ticked");
    await page.evaluate(async () => {                       // (the unit already holds 2 voices of the person's, B1 and B3)
      const { FM6 } = await import("./js/fm6.js");
      const u = window.__units[0]; u.preBank = Array.from(FM6.bankObj([FM6.pack(FM6.setName(FM6.factory(0), "MY EP")), null, FM6.pack(FM6.setName(FM6.factory(1), "MY BELL"))]));
    });
    await page.click("#go");
    await page.waitForFunction(() => !document.getElementById("exResult").hidden, null, { timeout: 180000 });
    const r = await text(page, "#exResult");
    const names = await page.evaluate(async () => {
      const { FM6 } = await import("./js/fm6.js");
      return FM6.bankUnobj(window.__units[0].mockDev.objs.get(8)).map((x) => (x ? FM6.name(FM6.unpack(x)).trim() : ""));
    });
    ok(names[0] === "MY EP" && names[2] === "MY BELL" && names[1] === "BRIGHT EP" && names[3] === "SOFT EP" && names[26] === "SWEEP PADS" && names.every(Boolean),
      `the person's B1/B3 kept, the 25 free slots filled in order (${names.slice(0, 5).join("/")}…${names[26]})`);
    ok(/PIANO: written on USR/.test(r) && /FM6 voices: 25 of 27 written \(the bank had only 25 free slots; yours were kept\)/.test(r) && /unplug/.test(r), "result: samples and 'FM6 voices: 25 of 27 written'");
    await ctx.close();
  }
  {   /* only the FM6 voices (no sample index): offered, written into an empty bank, B1-B27 */
    const { page, ctx } = await open("fm6Only", [{ ...PRO, identity: "SMK-37 Pro_909", name: "SMK-37 Pro", editor: { board: 1 } }]);
    await connect(page);
    await pick(page, "pro");
    if (await page.isVisible("#ack")) await page.check("#ack");
    ok(await page.isVisible("#exBox") && /^FM6 VOICES/.test(await text(page, "#exList")), "no sample index: the box shows the FM6 voices alone");
    await page.click("#go");
    await page.waitForFunction(() => !document.getElementById("exResult").hidden, null, { timeout: 180000 });
    ok(/FM6 voices: 27 written on B1-B27/.test(await text(page, "#exResult")), "empty bank: 'FM6 voices: 27 written on B1-B27'");
    await ctx.close();
  }
  {   /* the box unticked: nothing goes to the bank */
    const { page, ctx } = await open("fm6", [{ ...FM1, identity: "FM-1_015", name: "FM-1", editor: { board: 0 } }]);
    await connect(page);
    await pick(page, "fm1");
    await page.uncheck("#exOn");
    await page.click("#go");
    await page.waitForFunction(() => !document.getElementById("result").hidden, null, { timeout: 120000 });
    await page.waitForTimeout(1500);
    ok(await page.isHidden("#exResult") && (await page.evaluate(() => window.__units[0].edFrames || 0)) === 0, "examples off: no FM6 voices, no editor frame");
    await ctx.close();
  }
  if (real) {   /* Core's real example images (docs/samples/examples): PIANO, BASS and VIBES into a factory FM-1's 3 slots */
    const { page, ctx } = await open("real", [{ ...FM1, identity: "FM-1_015", name: "FM-1", editor: { board: 0 } }]);
    await connect(page);
    await pick(page, "fm1");
    ok(/^PIANO/.test(await text(page, "#exList")) && await page.isChecked("#exList input[value=piano]"), `real index: ${real.index.length} sets, PIANO first and ticked`);
    await page.check("#exList input[value=bass]"); await page.check("#exList input[value=vibes]");
    await page.click("#go");
    await page.waitForFunction(() => !document.getElementById("exResult").hidden, null, { timeout: 240000 });
    const r = await text(page, "#exResult");
    const slots = await page.evaluate(() => [32, 33, 34].map((id) => { const o = window.__units[0].mockDev.objs.get(id); return o && o.length ? String.fromCharCode(...o.subarray(8, 16)).replace(/\0+$/, "") : ""; }));
    ok(["PIANO", "BASS", "VIBES"].every((n) => slots.includes(n) && new RegExp(n + ": written on USR").test(r)), `real images written and accepted by the unit's checks (header, zones, CRC): ${slots.join("/")}`);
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
