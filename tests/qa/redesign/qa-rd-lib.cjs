// SPDX-License-Identifier: GPL-3.0-only
// QA of the editor redesign (branch claude/editor-redesign-p1): shared helpers for tests/qa/redesign/qa-rd-*.cjs.
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd-<x>.cjs
// docs/ of the redesign worktree served on RD_BASE (default :8768) with docs/emu-v5e (the 2.0 emulator) copied in.
// Prints "ok   - ..." / "FAIL - RD-n ..." and a final "<name>: N ok, M FAIL". QA only: nothing in the product is changed.
const { chromium } = require("playwright");
const fs = require("node:fs"), path = require("node:path");
const BASE = process.env.RD_BASE || "http://localhost:8768";
const SHOTS = process.env.RD_SHOTS || "/tmp/rd-shots/";
let oks = 0, fails = 0;
function check(cond, name, id = "", detail = "") {
  if (cond) { oks++; console.log("ok   - " + name); }
  else { fails++; console.log("FAIL - " + (id ? id + " " : "") + name + (detail !== "" ? "  [" + (typeof detail === "string" ? detail : JSON.stringify(detail)) + "]" : "")); }
  return !!cond;
}
const info = (s) => console.log("   # " + s);
function done(label) { console.log(`${label}: ${oks} ok, ${fails} FAIL`); process.exit(fails ? 1 : 0); }
let browser = null;
async function launch() { if (!browser) browser = await chromium.launch(); return browser; }
async function close() { if (browser) await browser.close(); browser = null; }
// the demo editor (fw 2.0 by default); lang "en" | "es"; clean localStorage except the language (and `ls` entries)
async function open({ fw = "2.0", lang = "en", width = 1280, height = 900, url = null, ls = {} } = {}) {
  const b = await launch();
  const ctx = await b.newContext({ viewport: { width, height }, acceptDownloads: true });
  await ctx.route(/supabase\.co/, (r) => r.abort());
  await ctx.addInitScript(([l, ls]) => { try { if (!sessionStorage.getItem("rd-init")) { sessionStorage.setItem("rd-init", "1"); localStorage.setItem("lnp-ed-lang", l); for (const [k, v] of Object.entries(ls)) localStorage.setItem(k, v); } } catch (_) {} }, [lang, ls]);
  const p = await ctx.newPage();
  p.errs = []; p.bad = [];
  p.on("pageerror", (e) => p.errs.push("pageerror: " + e.message));
  p.on("console", (m) => { if (m.type() === "error" && !/Failed to (load resource|fetch)|ERR_|net::|supabase|^DeviceError|community/i.test(m.text())) p.errs.push("console: " + m.text()); });
  p.on("response", (r) => { if (r.status() >= 400 && !/supabase/.test(r.url())) p.bad.push(r.status() + " " + r.url()); });
  p.on("dialog", (d) => d.accept().catch(() => {}));
  await p.goto(url ? BASE + url : `${BASE}/editor/?demo&fw=${fw}`);
  await p.waitForTimeout(url ? 1500 : 2200);
  p.ctx = ctx;
  return p;
}
const tab = async (p, t, ms = 900) => { await p.click(`#tabs button[data-tab="${t}"]`); await p.waitForTimeout(ms); };
const msg = async (p) => (await p.evaluate(() => { const m = document.getElementById("msg"); return m && !m.hidden ? m.textContent : ""; })).trim();
async function shot(p, name, opt = {}) { try { fs.mkdirSync(SHOTS, { recursive: true }); await p.screenshot({ path: path.join(SHOTS, name), fullPage: !!opt.full }); } catch (e) { info("screenshot failed: " + e.message); } }
// the first sound of song 1 in the sound editor (Set tab), or the first USER sound (Sounds tab)
async function openSoundEditor(p) {
  await tab(p, "set", 600);
  await p.locator("#sounds button", { hasText: /^(Edit|Editar)$/ }).first().click();
  await p.waitForSelector(".sed .vc", { timeout: 15000 });
  await p.waitForTimeout(800);
}
// the editor + the 2.0 emulator (default /emu-v5e/) in the tab its Emulator button opens (ctx.route: /emu/ -> emuPath)
async function withEmu(emuPath = "/emu-v5e/", { width = 1280, height = 900, lang = "en" } = {}) {
  const p = await open({ url: "/editor/", width, height, lang });
  await p.ctx.route(/\/emu\/(\?.*)?$|\/emu\/(index\.html|worklet\.js|livenperf\.wasm)/, async (route) => {
    const u = new URL(route.request().url());
    const r = await route.fetch({ url: BASE + u.pathname.replace(/\/emu\//, emuPath) + u.search });
    await route.fulfill({ response: r });
  });
  const [emu] = await Promise.all([p.ctx.waitForEvent("page"), p.click("#bEmu")]);
  await emu.waitForLoadState();
  await emu.click("#go");
  await p.waitForTimeout(9000);
  return { p, emu };
}
// notes the emulator page receives from the editor ({lnp:"midi"} postMessages)
const emuSpy = (frameOrPage) => frameOrPage.evaluate(() => { window.__rdMidi = []; if (!window.__rdSpy) { window.__rdSpy = 1; addEventListener("message", (e) => { if (e.data && e.data.lnp === "midi") window.__rdMidi.push(e.data.bytes); }); } });
const emuGot = (frameOrPage) => frameOrPage.evaluate(() => window.__rdMidi || []);
module.exports = { BASE, SHOTS, check, info, done, launch, close, open, tab, msg, shot, openSoundEditor, withEmu, emuSpy, emuGot, fs, path };
