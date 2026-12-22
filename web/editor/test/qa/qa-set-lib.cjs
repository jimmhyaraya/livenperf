// SPDX-License-Identifier: GPL-3.0-only
// QA (Set / Pedals / Grooves / Backup / Help / connect bar / language): shared helpers for web/editor/test/qa/qa-set-*.cjs.
// Needs Playwright (NODE_PATH=$(npm root -g)) and docs/ served on :8766 (cd docs && python3 -m http.server 8766).
const { chromium } = require("playwright");
const fs = require("node:fs");
const path = require("node:path");

const BASE = process.env.QA_BASE || "http://localhost:8766";
const SHOTS = process.env.QA_SHOTS || "/mnt/project-files/livenperf/qa/editor-web/capturas/";
const ROOT = path.join(__dirname, "../../../..");

let fails = 0, oks = 0;
function check(cond, name, detail = "") {
  if (cond) { oks++; console.log("ok   - " + name); }
  else { fails++; console.log("FAIL - " + name + (detail ? "  [" + detail + "]" : "")); }
  return !!cond;
}
function done(label) {
  console.log(`${label}: ${oks} ok, ${fails} FAIL`);
  process.exit(fails ? 1 : 0);
}

// a page with error capture and a dialog policy (dlg.next = true/false/"text"; every dialog's message kept)
async function editor(browser, url = "/editor/?demo&fw=0.9", opt = {}) {
  const ctx = opt.ctx || await browser.newContext({ acceptDownloads: true, viewport: opt.viewport || { width: 1280, height: 900 }, locale: opt.locale || "en-US" });
  if (opt.lang) await ctx.addInitScript((l) => { if (!localStorage.getItem("lnp-ed-lang")) localStorage.setItem("lnp-ed-lang", l); }, opt.lang);
  // (editor redesign 2.0 it. 5: cards by default in the Sounds tab; these scripts read its table, the list view, kept per browser)
  if (!opt.ctx && !opt.cards) await ctx.addInitScript(() => { try { if (localStorage.getItem("lnp.editor.sndview") == null) localStorage.setItem("lnp.editor.sndview", "list"); } catch (_) {} });
  await ctx.route(/supabase\.co/, (r) => r.abort());   // (Community offline: the QA never touches the real catalog; CI the same as here)
  const p = await ctx.newPage();
  const errs = [], dialogs = [];
  const dlg = { next: true, log: dialogs };
  p.on("pageerror", (e) => errs.push("pageerror: " + e.message));
  p.on("console", (m) => { if (m.type() === "error" && !opt.allowConsole && !/^(DeviceError|Error: (closed|no answer|badFile)|SyntaxError: (Unexpected|Unterminated|Expected|Bad)|InvalidCharacterError)/.test(m.text())) errs.push("console: " + m.text()); });
  p.on("dialog", async (d) => { dialogs.push({ type: d.type(), msg: d.message() }); const a = dlg.next; try { if (a === false) await d.dismiss(); else await d.accept(); } catch {} });
  await p.goto(BASE + url);
  await p.waitForTimeout(opt.wait ?? 800);
  return { ctx, p, errs, dlg };
}
const msg = (p) => p.evaluate(() => { const m = document.getElementById("msg"); return m.hidden ? "" : m.textContent; });
const tab = async (p, t) => { await p.click(`#tabs button[data-tab="${t}"]`); await p.waitForTimeout(150); };
const shot = async (p, name) => { const f = path.join(SHOTS, name); try { await p.screenshot({ path: f, fullPage: true }); } catch (e) { console.log("   (screenshot failed: " + e.message + ")"); } return f; };
// the demo unit's objects decoded with the editor's own format.js (in the page)
const demoState = (p) => p.evaluate(async () => {
  const F = await import("./js/format.js");
  const d = globalThis.__lnpDemo; if (!d) return null;
  const objs = d.objs, L = F.songLayOf(new Map([...objs].map(([k, v]) => [k, { length: v.length }])));
  const songs = [];
  for (let b = 0; b < L.banks; b++) { const x = objs.get(41 + b); F.decodeBank(x && x.length ? x : null, b, L).forEach((s) => songs[s.slot] = s.used ? { name: s.name, bpm: s.bpm, root: s.root, scale: s.scale, sig: s.sig, swing: s.swing } : null); }
  const so = F.decodeSetobj(objs.get(40));
  return { songs, set: so.set.slot, ped: so.ped, quant: so.quant, countIn: so.countIn, mono: so.mono, ugr: so.ugr, scn: so.scn.map((r) => r.filter((c) => c.used).map((c) => c.name)), midi: so.midi, writes: d.writes, show: !!d.show };
});
// the editor's song list as shown (library)
const libRows = (p) => p.$$eval("#lists section:nth-child(2) ul.list li", (ls) => ls.map((l) => ({ n: l.querySelector(".n").textContent, nm: l.querySelector(".nm").textContent, inSet: (l.querySelector(".meta") || {}).textContent === "●", empty: l.classList.contains("empty") })));
const setRows = (p) => p.$$eval("#lists section:nth-child(1) ol.list li", (ls) => ls.map((l) => ({ n: l.querySelector(".n").textContent, nm: l.querySelector(".nm").textContent, meta: l.querySelector(".meta").textContent })));
// after Restore: the editor may ask the unit something before it confirms (0.25: the USER places a restore overwrites),
// so the work starts a moment later; wait for it to start (Read off), then for it to end
async function waitWork(p, ms = 120000) { const t0 = Date.now(); while (Date.now() - t0 < 8000) { if (await p.$eval("#bRead", (x) => x.disabled)) break; await p.waitForTimeout(200); } while (Date.now() - t0 < ms) { if (!(await p.$eval("#bRead", (x) => x.disabled))) return true; await p.waitForTimeout(250); } return false; }
const setCount = (p) => p.$eval("#lists section:nth-child(1) h2 .meta", (e) => e.textContent);
const sendLabel = (p) => p.$eval("#bSend", (b) => ({ text: b.textContent, disabled: b.disabled }));

// the emulator through the bridge: click Emulator, Power on in its tab; route: serve another emulator (/emu-2.0/) at /emu/
async function withEmu(p, ctx, { emuPath = null, wait = 6000 } = {}) {
  if (emuPath) await ctx.route(/\/emu\/(\?.*)?$|\/emu\/(index\.html|worklet\.js|livenperf\.wasm)/, async (route) => {
    const u = new URL(route.request().url());
    const f = u.pathname.replace(/\/emu\//, emuPath);
    const r = await route.fetch({ url: BASE + f + (f.endsWith("/") ? "" : "") });
    await route.fulfill({ response: r });
  });
  const [emu] = await Promise.all([ctx.waitForEvent("page"), p.click("#bEmu")]);
  await emu.waitForLoadState();
  const eerrs = []; emu.on("pageerror", (e) => eerrs.push(e.message));
  await emu.click("#go");
  await p.waitForTimeout(wait);
  return { emu, eerrs };
}
// the emulator's tab closes itself on the n-th BK_PUT / SMP frame the editor sends (a cut in the middle of a write)
const emuCloseOn = (emu, n, cmds = [36, 11, 12, 13, 14]) => emu.evaluate(([n, cmds]) => { let k = 0; addEventListener("message", (e) => { const m = e.data; if (m && m.lnp === "sysex" && cmds.includes(m.bytes[4]) && ++k === n) setTimeout(() => window.close(), 0); }); }, [n, cmds]);
// hold HOME 3.5 s on the emulator page (SHOW <-> REH): shift-click latches the button
async function emuTap(emu, name) { const x = emu.locator(`.hit[aria-label="${name}"]`).first(); await x.click({ modifiers: ["Shift"] }); await emu.waitForTimeout(150); await x.click({ modifiers: ["Shift"] }); await emu.waitForTimeout(700); }
// (a fresh emulator shows a hint first, "SAVE: GOT IT  HOME: LATER": SAVE takes it away, then STAGE)
async function emuHoldHome(emu, ms = 3600, dismiss = false) {
  if (dismiss) await emuTap(emu, "SAVE");
  const b = emu.locator('.hit[aria-label="HOME"]').first();
  await b.click({ modifiers: ["Shift"] });
  await emu.waitForTimeout(ms);
  await b.click({ modifiers: ["Shift"] });
  await emu.waitForTimeout(800);
}
async function launch() { return chromium.launch(); }
function tmpFile(name, content) { const d = fs.mkdtempSync("/tmp/qa-set-"); const f = path.join(d, name); fs.writeFileSync(f, content); return f; }

module.exports = { waitWork, BASE, SHOTS, ROOT, check, done, editor, msg, tab, shot, demoState, libRows, setRows, setCount, sendLabel, withEmu, emuHoldHome, emuTap, emuCloseOn, launch, tmpFile, fs, path };
