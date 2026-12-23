// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0 "without a unit" (Marketing questions, 2026-12-17): shared helpers for tests/qa/v20/qa-v20-offline-*.cjs.
// The editor 2.0 build (Web Developer, docs/ on :8767) with no USB unit: the demo (?demo...), the real 2.0 emulator
// (/emu-v5e/ through the editor's Emulator button and its bridge) and the plain page (/editor/, nothing connected).
// Files the editor downloads are kept in /tmp/qa-off-dl/<run>/ and checked on their own (JSON, CRC, SysEx).
// Prints "ok   - ..." / "FAIL - <finding> ..." and a final "<name>: N ok, M FAIL". QA only: the product is not changed.
process.env.QA_BASE = process.env.QA_BASE || "http://localhost:8767";
const L = require("../../../web/editor/test/qa/qa-set-lib.cjs");
const Q = require("./qa-v20-format-lib.cjs");
const C = require("./songcodec.cjs");
const fs = require("node:fs");
const path = require("node:path");
const BASE = process.env.QA_BASE;
const EMU20 = process.env.QA_EMU || "/emu-v5e/";

let oks = 0, fails = 0;
const failList = [];
function check(cond, name, id = "", detail = "") {
  if (cond) { oks++; console.log("ok   - " + name); }
  else { fails++; failList.push((id ? id + " " : "") + name); console.log("FAIL - " + (id ? id + " " : "") + name + (detail !== "" ? "  [" + (typeof detail === "string" ? detail : JSON.stringify(detail)) + "]" : "")); }
  return !!cond;
}
const info = (s) => console.log("   # " + s);
function done(label) { console.log(`${label}: ${oks} ok, ${fails} FAIL`); process.exit(fails ? 1 : 0); }

const DL = fs.mkdtempSync("/tmp/qa-off-dl-");
// errors: page errors and console errors. "net": the community (supabase, aborted here = offline) failing to load, kept apart
const NET = /Failed to load resource: net::ERR_FAILED|TypeError: Failed to fetch|community\.js/;
async function open(b, url, { lang = "en", width = 1400, height = 1100, wait = 2200 } = {}) {
  const ctx = await b.newContext({ viewport: { width, height }, acceptDownloads: true });
  await ctx.route(/supabase\.co/, (r) => r.abort());
  await ctx.addInitScript((l) => { try { localStorage.setItem("lnp-ed-lang", l); } catch (_) {} }, lang);
  // (editor redesign 2.0 it. 5: cards by default in the Sounds tab; these scripts read its table, the list view, kept per browser)
  await ctx.addInitScript(() => { try { if (localStorage.getItem("lnp.editor.sndview") == null) localStorage.setItem("lnp.editor.sndview", "list"); } catch (_) {} });
  const p = await ctx.newPage();
  p.ctx = ctx; p.errs = []; p.net = []; p.dialogs = []; p.answers = []; p.choosers = 0;
  p.on("pageerror", (e) => p.errs.push("pageerror: " + e.message));
  p.on("console", (m) => { if (m.type() !== "error") return; const t = m.text(); if (NET.test(t)) p.net.push(t.split("\n")[0]); else p.errs.push("console: " + t.split("\n")[0]); });
  p.on("dialog", async (d) => {
    p.dialogs.push({ type: d.type(), msg: d.message() });
    const a = p.answers.length ? p.answers.shift() : true;
    try { if (a === false) await d.dismiss(); else await d.accept(d.type() === "prompt" ? (typeof a === "string" ? a : d.defaultValue()) : undefined); } catch {}
  });
  p.on("filechooser", () => { p.choosers++; });
  p.setDefaultTimeout(10000);
  await p.goto(BASE + url);
  await p.waitForTimeout(wait);
  return p;
}
// the editor + the real 2.0 emulator through its Emulator button (the emulator page served from EMU20 at /emu/)
async function openEmu(b, { lang = "en", height = 1100 } = {}) {
  const p = await open(b, "/editor/", { lang, height, wait: 600 });
  const { emu, eerrs } = await L.withEmu(p, p.ctx, { emuPath: EMU20, wait: 7000 });
  await L.emuTap(emu, "SAVE");
  p.emu = emu; p.eerrs = eerrs;
  // (frames the editor sends to the emulator, counted in the emulator's tab: a click that only talks to the unit is alive)
  await emu.evaluate(() => { window.__qaRx = 0; addEventListener("message", (e) => { if (e.data && e.data.lnp === "sysex") window.__qaRx++; }); });
  return p;
}
const tab = async (p, t, ms = 900) => { await p.click(`#tabs button[data-tab="${t}"]`); await p.waitForTimeout(ms); };
const msg = async (p) => (await p.evaluate(() => { const m = document.getElementById("msg"); return m && !m.hidden ? m.textContent : ""; })).trim();
const sendState = (p) => p.$eval("#bSend", (b) => ({ text: b.textContent.trim(), disabled: b.disabled }));
const busyWait = async (p, ms = 60000) => { const t0 = Date.now(); await p.waitForTimeout(300); while (Date.now() - t0 < ms) { if (!(await p.$eval("#bRead", (x) => x.disabled)) || !(await p.evaluate(() => !!document.querySelector("#prog:not([hidden])")))) return true; await p.waitForTimeout(250); } return false; };
// a download started by act() -> {file, name, buf} (null if none within ms)
let dln = 0;
async function download(p, act, ms = 60000) {
  try {
    const [d] = await Promise.all([p.waitForEvent("download", { timeout: ms }), act()]);
    const name = d.suggestedFilename(), file = path.join(DL, `${++dln}-${name}`);
    await d.saveAs(file);
    return { file, name, buf: fs.readFileSync(file) };
  } catch (e) { return null; }
}
const parseJson = (buf) => { try { return JSON.parse(buf.toString("utf8")); } catch (e) { return null; } };
// a backup / move / set file: every object's length and CRC right -> [] or the bad ones
function objsBad(f) {
  const bad = [];
  for (const o of (f && f.objects) || []) { const d = Buffer.from(o.data || "", "base64"); if (d.length !== o.len || Q.crc32(d) !== o.crc >>> 0) bad.push(o.id); }
  return bad;
}
// two backup files: objects that differ ([{id, why}]); sample padding 480..511 (F17) said apart
function objDiff(a, z, ids = null) {
  const out = [];
  const all = new Set([...a.objects.map((o) => o.id), ...z.objects.map((o) => o.id)]);
  for (const id of [...all].sort((x, y) => x - y)) {
    if (ids && !ids.includes(id)) continue;
    const x = Q.objOf(a, id), y = Q.objOf(z, id);
    if (!x || !y) { out.push({ id, why: !x ? "only in 2nd" : "only in 1st" }); continue; }
    if (x.equals(y)) continue;
    if (x.length !== y.length) {
      // (an empty USER bank the unit never wrote, 0 B, comes back from a restore written as 42 empty records: "UPB3" + zeros)
      const emptyUser = (a, b) => id >= 52 && id <= 68 && !a.length && b.length === 3784 && b.readUInt32LE(0) === 0x33425055 && b.subarray(4).every((v) => !v);
      const eq = emptyUser(x, y) || emptyUser(y, x);
      out.push({ id, why: `len ${x.length} -> ${y.length}${eq ? " (empty USER bank, written empty)" : ""}`, equiv: eq }); continue;
    }
    const at = []; for (let i = 0; i < x.length; i++) if (x[i] !== y[i]) at.push(i);
    const pad = id >= 32 && id <= 34 && at.every((i) => i >= 480 && i < 512);
    out.push({ id, why: `${at.length} bytes @${at[0]}..${at[at.length - 1]}${pad ? " (F17 sample padding)" : ""}`, pad });
  }
  return out;
}
const fmtDiff = (d) => d.map((x) => `${x.id}: ${x.why}`).join(" | ");
// Backup tab buttons (2nd card: back up; 3rd: restore)
const sec = (n) => `main section:nth-of-type(${n})`;
async function backup(p) {
  await tab(p, "backup");
  const r = await download(p, () => p.click(`${sec(2)} button.primary`), 120000);
  await busyWait(p, 60000); await p.waitForTimeout(500);
  return r ? { ...r, f: parseJson(r.buf) } : null;
}
async function restore(p, file, groups = null) {
  await tab(p, "backup");
  await p.setInputFiles(`${sec(3)} input[type=file]`, file); await p.waitForTimeout(600);
  const card = await p.$eval(sec(3), (s) => s.innerText);
  if (groups) {   // tick only these group keys' boxes (by the order gSongs, gSounds, gSamples, gGlobal)
    const keys = ["gSongs", "gSounds", "gSamples", "gGlobal"];
    const boxes = p.locator(`${sec(3)} .picks input[type=checkbox]`);
    for (let i = 0; i < keys.length; i++) { const bx = boxes.nth(i); if (await bx.isDisabled()) continue; const want = groups.includes(keys[i]); if ((await bx.isChecked()) !== want) await bx.click(); await p.waitForTimeout(100); }
  }
  const btn = p.locator(`${sec(3)} .restore button.primary`);
  if (await btn.isDisabled()) return { card, disabled: true, msg: await msg(p) };
  const n0 = p.dialogs.length;
  await btn.click();
  await L.waitWork(p, 240000); await p.waitForTimeout(800);
  return { card, msg: await msg(p), dialogs: p.dialogs.slice(n0).map((d) => d.msg) };
}
// the page's visible + title / aria-label / placeholder text
const pageText = (p, sel = "body") => p.evaluate((sel) => {
  const root = document.querySelector(sel) || document.body, a = [];
  const w = document.createTreeWalker(root, NodeFilter.SHOW_TEXT); let n;
  while ((n = w.nextNode())) { const s = n.textContent.trim(); const pe = n.parentElement; if (s && pe && !["SCRIPT", "STYLE"].includes(pe.tagName) && !pe.closest("[hidden]")) a.push(s); }
  root.querySelectorAll("[title],[aria-label],[placeholder],[data-tip]").forEach((e) => { if (e.closest("[hidden]")) return; for (const k of ["title", "aria-label", "placeholder"]) if (e.getAttribute(k)) a.push(e.getAttribute(k)); });
  return a;
}, sel);
// "no dead buttons": click each distinct enabled, visible button / file label of the tab once (dialogs answered Cancel),
// found again by its text + tip each time (the page is drawn again after a click); alive when something happens: the
// tab's HTML or a field changes, a message, a dialog, a download, a file chooser, a new tab, a frame sent to the unit
// (demo log) or the tab changes. Piano keys and grid steps: one of each kind. -> [{text, alive, what}]
const rx = async (p) => (p.emu ? await p.emu.evaluate(() => window.__qaRx || 0).catch(() => 0) : 0) + await p.evaluate(() => (globalThis.__lnpDemo && globalThis.__lnpDemo.log ? globalThis.__lnpDemo.log.length : 0));
async function sweep(p, t, { max = 40, skip = /Google/ } = {}) {   // (Sign in with Google leaves the page for the sign-in: not clicked)
  await tab(p, t, 700);
  const keys = await p.$$eval("main button:not([disabled]), main label.btn:not(.off)", (a) => {
    const seen = new Set(), out = [];
    for (const e of a) {
      if (!e.offsetParent) continue;
      const tx = e.textContent.trim();
      const note = /^(◀ )?[A-G]#?[0-9]( ▶)?$/.test(tx);
      if (note && seen.has("note")) continue;
      if (note) seen.add("note");
      const k = (tx || e.title || e.getAttribute("aria-label") || "?").slice(0, 40) + "|" + (e.title || "").slice(0, 40);
      if (seen.has(k)) continue;
      seen.add(k); out.push(k);
    }
    return out;
  });
  const sig = () => p.evaluate(() => {
    const m = document.querySelector("main"), H = m ? m.innerHTML : "LEFT THE PAGE " + location.href;
    let h = 7; for (let i = 0; i < H.length; i++) h = (h * 31 + H.charCodeAt(i)) | 0;
    return H.length + ":" + h + "|" + [...document.querySelectorAll("input,select")].map((e) => (e.type === "checkbox" ? e.checked : e.value)).join(",") + "|" + document.getElementById("msg").textContent;
  });
  const res = [];
  for (const k of keys.slice(0, max)) {
    const text = k.split("|")[0];
    if (skip.test(text)) { res.push({ text, alive: null, what: "skipped" }); continue; }
    if ((await p.$eval("#tabs button.on", (b) => b.dataset.tab)) !== t) await tab(p, t, 400);
    const handles = await p.$$("main button:not([disabled]), main label.btn:not(.off)");
    let el = null;
    for (const hd of handles) {
      if (await hd.evaluate((e, k) => !!e.offsetParent && ((e.textContent.trim() || e.title || e.getAttribute("aria-label") || "?").slice(0, 40) + "|" + (e.title || "").slice(0, 40)) === k, k)) { el = hd; break; }
    }
    if (!el) { res.push({ text, alive: null, what: "not there any more" }); continue; }
    const s0 = await sig();
    const st0 = { dg: p.dialogs.length, fc: p.choosers, log: await rx(p), pages: p.ctx.pages().length };
    p.answers.length = 0; p.answers.push(false, false, false);
    let dl = null; const dh = (d) => { dl = d; }; p.on("download", dh);
    try { await el.click({ timeout: 3000, force: true }); }
    catch (e) {   // (drawn again between finding it and the click: found once more)
      let ok = false;
      if (/not attached/.test(e.message)) { await p.waitForTimeout(600); for (const hd of await p.$$("main button:not([disabled]), main label.btn:not(.off)")) { if (await hd.evaluate((x, k) => !!x.offsetParent && ((x.textContent.trim() || x.title || x.getAttribute("aria-label") || "?").slice(0, 40) + "|" + (x.title || "").slice(0, 40)) === k, k)) { try { await hd.click({ timeout: 3000, force: true }); ok = true; } catch (_) {} break; } } }
      if (!ok) { p.off("download", dh); res.push({ text, alive: false, what: "click failed: " + e.message.split("\n")[0] }); continue; }
    }
    await p.waitForTimeout(800);
    p.off("download", dh);
    const s1 = await sig();
    const log1 = await rx(p);
    const tabNow = await p.$eval("#tabs button.on", (b) => b.dataset.tab);
    const what = [s1 !== s0 && "page changed", p.dialogs.length > st0.dg && "dialog: " + p.dialogs[p.dialogs.length - 1].msg.slice(0, 60), dl && "download " + dl.suggestedFilename(),
      p.choosers > st0.fc && "file chooser", log1 > st0.log && "frame to unit", p.ctx.pages().length > st0.pages && "new tab", tabNow !== t && "tab " + tabNow].filter(Boolean);
    p.answers.length = 0;
    res.push({ text, alive: what.length > 0, what: what.join("; ") || "nothing" });
    for (const q of p.ctx.pages()) if (q !== p && q !== p.emu) await q.close().catch(() => {});
  }
  return res;
}
// a valid DX7 bulk (32 voices) / single voice SysEx
const isDx7Bank = (b) => b.length === 4104 && b[0] === 0xF0 && b[1] === 0x43 && b[3] === 0x09 && b[4] === 0x20 && b[5] === 0x00 && b[4103] === 0xF7 && ((128 - (b.slice(6, 4102).reduce((s, x) => s + x, 0) & 127)) & 127) === b[4102];
const isDx7Voice = (b) => b.length === 163 && b[0] === 0xF0 && b[1] === 0x43 && b[3] === 0x00 && b[4] === 0x01 && b[5] === 0x1B && b[162] === 0xF7 && ((128 - (b.slice(6, 161).reduce((s, x) => s + x, 0) & 127)) & 127) === b[161];

module.exports = { L, Q, C, fs, path, BASE, EMU20, DL, check, info, done, open, openEmu, tab, msg, sendState, busyWait, download, parseJson, objsBad, objDiff, fmtDiff, sec, backup, restore, pageText, sweep, isDx7Bank, isDx7Voice, failList };

// ======================================================================================================================
// FLOW: open -> every tab -> edit song / place / drums / setlist / pedals / groove / pattern -> Send -> Read -> USER sound
// (duplicate, export .lnpsound, import it) -> example sample -> FM6 voices (load, write, export bank + one voice .syx,
// load the bank .syx back) -> Device (LIGHTS, VELO) -> Save set file (+ reopen here and on a page with no unit) -> Backup
// (CRC, restore it, back up again: same) -> Move (take, save as file, open it, send). tag: "[demo FM-1 2.0 EN]" ...
// -> {files: {set, bk, bk2, mv, snd, syxBank, syxVoice}, state}
const RX = {
  exp: /^(Export|Exportar)$/, dup: /^(Duplicate|Duplicar)$/, inst: /^(Install selected|Instalar los elegidos) \(\d+\)$/,
  fmEx: /^(Load LIVEnPERF voices|Cargar voces LIVEnPERF)$/, fmWrite: /^(Write \d+ to the bank|Escribir \d+ en el banco)$/,
  fmExport: /^(Export bank|Exportar banco) \(\.syx\)$/, newPat: /^(New pattern|Patrón nuevo)$/, apply: /^(Apply|Aplicar)$/,
  take: /^(1\. Take everything|1\. Tomar todo)/, mvSave: /^(Save as a file|Guardar como archivo)/, mvDiscard: /^(Discard|Descartar)$/,
  mvSend: /^3\. (Send to this|Enviar a este)/,
};
async function flow(p, tag, opt = {}) {
  const { emu = false, lang = "en" } = opt;
  const T = (s) => `${tag} ${s}`;
  const files = {};
  const errs0 = () => p.errs.slice();
  const noErr = (what) => check(p.errs.length === 0, T(`${what}: no page / console errors`), "QW-V20-F25", p.errs.slice(0, 3).join(" || "));
  const st = await p.$eval("#status", (e) => e.textContent);
  check(/Connected|Conectado/.test(st), T(`connected without a USB unit (${st})`), "", st);
  // ---- every tab
  for (const t of ["set", "sounds", "pedals", "device", "grooves", "patterns", "users", "backup", "community", "help"]) {
    await tab(p, t, t === "sounds" || t === "users" ? 1800 : 900);
    const txt = await p.$eval("main", (m) => m.innerText.trim());
    check(txt.length > 40, T(`tab ${t} shows content (${txt.length} chars)`), "", txt.slice(0, 80));
  }
  noErr("every tab browsed");
  // ---- a unit with fewer than 3 songs in the set (the fresh emulator: 1): two new songs, named, added to the set
  await tab(p, "set");
  for (let k = await p.locator("#lists ol li").count(), i = 2; k < 3; k++, i++) {
    await p.click("#bNew"); await p.waitForTimeout(500);
    await p.fill("#song input[type=text]", "QA NEW " + i); await p.press("#song input[type=text]", "Tab"); await p.waitForTimeout(300);
    if (await p.locator("#lists ol li").count() <= k) { const li = p.locator("#lists ul.list li", { hasText: "QA NEW " + i }); await li.hover(); await li.locator("button").first().click({ force: true }); await p.waitForTimeout(300); }
    check(await p.locator("#lists ol li").count() === k + 1, T(`+ New song "QA NEW ${i}" and into the set (${k + 1} in the set)`), "QW-V20-F25");
  }
  if (opt.seedSound) {   // (no USER sound on the unit yet: one from a .lnpsound file, as someone would share it)
    await tab(p, "sounds", 2500);
    if (!(await p.locator("#sb tbody tr", { has: p.locator("button", { hasText: RX.dup }) }).count())) {
      await p.setInputFiles("#sb h2 input[type=file]", opt.seedSound); await p.waitForTimeout(5000); await busyWait(p);
      check(await p.locator("#sb tbody tr", { has: p.locator("button", { hasText: RX.dup }) }).count() > 0, T(`no USER sound yet: Import sound (${path.basename(opt.seedSound)}) makes one ("${(await msg(p)).slice(0, 60)}")`), "QW-V20-F25", await msg(p));
    }
    await tab(p, "set");
  }
  // ---- song edits (song 1 = setlist row 1)
  await p.locator("#lists ol li").first().click(); await p.waitForTimeout(400);
  await p.fill("#song input[type=text]", "QA OFFLINE"); await p.press("#song input[type=text]", "Tab");
  const bpm = p.locator("#song input[type=number]").first(); await bpm.fill("133"); await bpm.press("Tab");
  const lvl = p.locator("#sounds table.s5 tbody tr:not(.under)").first().locator("td").nth(3).locator("input"); await lvl.fill("77"); await lvl.press("Tab");
  const dsel = await p.$$("#drums5 select"); const dnum = p.locator("#drums5 input[type=number]").nth(dsel.length > 1 ? 0 : 1); await dnum.fill("88"); await dnum.press("Tab");
  await p.waitForTimeout(300);
  // setlist: row 2 down one
  const s2 = (await p.locator("#lists ol li").nth(1).locator(".nm").textContent()).trim();
  await p.locator("#lists ol li").nth(1).hover(); await p.locator("#lists ol li").nth(1).locator('button:has-text("▼"), button:has(.ic-dn)').first().click({ force: true }); await p.waitForTimeout(300);   // (▼ text on 0.25, a CSS icon on the redesign)
  const s3now = (await p.locator("#lists ol li").nth(2).locator(".nm").textContent()).trim();
  check(s3now === s2, T(`setlist ▼ moves "${s2}" to row 3`), "", s3now);
  // pedals: action 1 -> CC 50
  await tab(p, "pedals"); const pin = p.locator("table.ped tbody tr").first().locator("input[type=number]"); const ped0 = await pin.inputValue(); await pin.fill("50"); await pin.press("Tab"); await p.waitForTimeout(300);
  // groove 1: one step
  await tab(p, "grooves"); await p.locator("main section.card").first().locator("button.st").nth(2).click(); await p.waitForTimeout(300);
  // pattern P01: new, one note
  await tab(p, "patterns", 1200);
  const np = p.locator("main button", { hasText: RX.newPat }).first();
  let patOk = false;
  if (await np.count()) { await np.click(); await p.waitForTimeout(700); const cell = p.locator('.pgrid [data-s="0"]').nth(12); if (await cell.count()) { await cell.click(); await p.waitForTimeout(400); patOk = /\b[1-9]\d*\/64/.test(await p.$eval("main", (m) => m.innerText)); } }
  check(patOk, T("Patterns: New pattern + a note clicked on step 1 (events counted)"));
  const sb = await sendState(p);
  const nCh = +((sb.text.match(/(\d+)/) || [0, 0])[1]);
  check(!sb.disabled && nCh >= 3, T(`edits counted on Send (${sb.text})`), "", sb.text);
  noErr("edits");
  // ---- Send, Read
  await p.click("#bSend"); await p.waitForTimeout(emu ? 6000 : 3000); await busyWait(p, 60000);
  const sm = await msg(p);
  check(/Sent|Enviad|Done|Listo|written|escrit/i.test(sm) && !/err|fail|refus|rechaz/i.test(sm), T(`Send: "${sm.slice(0, 90)}"`), "QW-V20-F25", sm);
  await p.click("#bRead"); await p.waitForTimeout(emu ? 6000 : 3000); await busyWait(p, 60000);
  await tab(p, "set");
  const names = await p.$$eval("#lists ol li .nm", (a) => a.map((e) => e.textContent.trim()));
  check(names[0] === "QA OFFLINE" && names[2] === s2, T("after Send + Read: the renamed song is row 1 and the moved song row 3 (kept by the unit)"), "QW-V20-F25", names.slice(0, 3));
  await p.locator("#lists ol li").first().click(); await p.waitForTimeout(400);
  const bpmR = await p.locator("#song input[type=number]").first().inputValue();
  const lvlR = await p.locator("#sounds table.s5 tbody tr:not(.under)").first().locator("td").nth(3).locator("input").inputValue();
  check(bpmR === "133" && lvlR === "77", T(`after Read: BPM ${bpmR}, place 1 level ${lvlR}`), "QW-V20-F25");
  await tab(p, "pedals"); const pedR = await p.locator("table.ped tbody tr").first().locator("input[type=number]").inputValue();
  check(pedR === "50", T(`after Read: pedal action 1 = CC ${pedR} (was ${ped0})`), "QW-V20-F25");
  // ---- USER sounds: duplicate, export, import
  await tab(p, "sounds", 2000);
  const usedOf = async () => +(((await p.$eval("main", (m) => m.innerText)).match(/\((\d+) (of|de) \d+ (lugares )?USER/) || [0, -1])[1]);
  const u0 = await usedOf();
  const urow = p.locator("#sb tbody tr", { has: p.locator("button", { hasText: RX.dup }) }).first();
  if (await urow.count()) {
    await urow.locator("button", { hasText: RX.dup }).click(); await p.waitForTimeout(emu ? 4000 : 2000); await busyWait(p);
    check(await usedOf() === u0 + 1, T(`Sounds: Duplicate a USER sound -> USER used ${u0} -> ${await usedOf()}`), "QW-V20-F25", await msg(p));
    const e = await download(p, () => p.locator("#sb tbody tr", { has: p.locator("button", { hasText: RX.exp }) }).first().locator("button", { hasText: RX.exp }).click(), 15000);
    const j = e && parseJson(e.buf);
    check(e && /\.lnpsound$/.test(e.name) && j && j.format === "livenperf-sound" && j.sounds && j.sounds.length === 1 && j.sounds[0].p && j.sounds[0].p.length === j.sounds[0].np,
      T(`Sounds: Export -> ${e && e.name} (livenperf-sound, 1 sound, ${j && j.sounds && j.sounds[0].np} values)`), "QW-V20-F25");
    if (e) {
      files.snd = e.file;
      const u1 = await usedOf();
      await p.setInputFiles("#sb h2 input[type=file]", e.file); await p.waitForTimeout(emu ? 5000 : 2500); await busyWait(p);
      const m2 = await msg(p);
      check(await usedOf() === u1 + 1, T(`Sounds: Import sound (the .lnpsound just exported) -> USER used ${u1} -> ${await usedOf()} ("${m2.slice(0, 70)}")`), "QW-V20-F25", m2);
    }
    // export of several selected
    const boxes = p.locator("#sb tbody input[type=checkbox]");
    if (await boxes.count() >= 2) {
      await boxes.nth(0).check(); await boxes.nth(1).check(); await p.waitForTimeout(300);
      const e2 = await download(p, () => p.locator("#sb h2 button, #sb .sbact button", { hasText: /Export.*\((2)\)|Exportar.*\((2)\)/ }).first().click(), 15000);
      const j2 = e2 && parseJson(e2.buf);
      check(j2 && j2.sounds && j2.sounds.length === 2, T(`Sounds: Export selected (2) -> ${e2 && e2.name} with 2 sounds`), "QW-V20-F25");
      await boxes.nth(0).uncheck(); await boxes.nth(1).uncheck();
    }
  } else check(false, T("Sounds: a USER sound row with Duplicate"), "QW-V20-F25", "none");
  noErr("USER sounds");
  // ---- example sample (USR1)
  await tab(p, "users", 2000);
  const exCard = p.locator("main section.card", { has: p.locator("button", { hasText: RX.inst }) });
  const inst = exCard.locator("button", { hasText: RX.inst });
  if (await inst.count() && await inst.isDisabled()) { const bx = exCard.locator("input[type=checkbox]").first(); if (await bx.count()) { await bx.check(); await p.waitForTimeout(300); } }
  const exName = await exCard.locator("tr", { has: p.locator("input[type=checkbox]:checked") }).first().locator("b").textContent().catch(() => null);
  if (exName && await inst.count() && !(await inst.isDisabled())) {
    await inst.click(); await p.waitForTimeout(1500);
    const t0 = Date.now(); while (Date.now() - t0 < 150000) { await p.waitForTimeout(1000); if (new RegExp(exName).test(await p.locator("main table.snd").first().innerText())) break; }
    const m3 = await msg(p);
    check(new RegExp(exName).test(await p.locator("main table.snd").first().innerText()), T(`Example sample ${exName} installed in a free USR slot ("${m3.slice(0, 60)}")`), "QW-V20-F25", m3);
  } else check(false, T("Example samples: one can be ticked and installed"), "QW-V20-F25");
  // ---- FM6: LIVEnPERF voices -> bank; export bank / one voice; load the bank .syx back
  await p.locator("main button", { hasText: RX.fmEx }).click(); await p.waitForTimeout(2500);
  const wr = p.locator("main button", { hasText: RX.fmWrite }).first();
  if (await wr.count() && !(await wr.isDisabled())) { await wr.click(); await p.waitForTimeout(emu ? 6000 : 3000); await busyWait(p); }
  const fmN = await p.locator("main button", { hasText: /^\.syx$/ }).count();
  check(fmN > 0, T(`FM6: LIVEnPERF voices written to the bank (${fmN} B slots used; "${(await msg(p)).slice(0, 60)}")`), "QW-V20-F25", await msg(p));
  const xb = await download(p, () => p.locator("main button", { hasText: RX.fmExport }).click(), 15000);
  check(xb && /\.syx$/.test(xb.name) && isDx7Bank(xb.buf), T(`FM6: Export bank -> ${xb && xb.name} (${xb && xb.buf.length} B, DX7 32-voice bulk, checksum right)`), "QW-V20-F25", xb && xb.buf.length);
  const xv = fmN ? await download(p, () => p.locator("main button", { hasText: /^\.syx$/ }).first().click(), 15000) : null;
  check(xv && isDx7Voice(xv.buf), T(`FM6: one voice .syx -> ${xv && xv.name} (${xv && xv.buf.length} B, DX7 single voice, checksum right)`), "QW-V20-F25", xv && xv.buf.length);
  if (xb) {
    files.syxBank = xb.file; files.syxVoice = xv && xv.file;
    await p.locator("main label.btn", { hasText: /\.syx/ }).locator("input").setInputFiles(xb.file); await p.waitForTimeout(1500);
    const txt = await p.$eval("main", (m) => m.innerText);
    check(/32|voices|voces/.test(txt) && (await p.locator("main button", { hasText: RX.fmWrite }).count()) > 0, T("FM6: the exported bank .syx opens again (its voices listed to write)"), "QW-V20-F25");
  }
  noErr("samples / FM6");
  // ---- Device: LIGHTS, VELO
  await tab(p, "device", 2500);
  const lights = p.locator("main section.card").nth(1).locator("select").first();
  if (await lights.count()) {
    const v = await lights.inputValue(); await lights.selectOption(v === "2" ? "1" : "2"); await p.waitForTimeout(emu ? 3000 : 1500);
    check(/LIGHTS/.test(await msg(p)), T(`Device: LIGHTS changed and kept ("${await msg(p)}")`), "QW-V20-F25", await msg(p));
  } else check(false, T("Device: LIGHTS shown"), "QW-V20-F25");
  const velSel = p.locator("main section.card", { hasText: "VELO" }).locator("tbody select").first();
  if (await velSel.count()) {
    const v = await velSel.inputValue(); await velSel.selectOption(v === "1" ? "2" : "1"); await p.waitForTimeout(300);
    await p.locator("main section.card", { hasText: "VELO" }).locator("button", { hasText: RX.apply }).click(); await p.waitForTimeout(emu ? 3000 : 1500);
    check(/VELO/.test(await msg(p)), T(`Device: VELO curve of the first engine changed + Apply ("${await msg(p)}")`), "QW-V20-F25", await msg(p));
  } else check(false, T("Device: VELO card with curves"), "QW-V20-F25");
  // header NAMES (1.4.1+: object 96)
  await p.selectOption("#sNames", "banks"); await p.waitForTimeout(emu ? 2500 : 1200);
  const nm96 = await msg(p);
  await p.selectOption("#sNames", "songs"); await p.waitForTimeout(emu ? 2500 : 1200);
  info(`${tag} header Songs/Banks -> banks and back: "${nm96}" / "${await msg(p)}"`);
  noErr("Device");
  // ---- Save set file; reopen here and on a page with no unit
  const sf = await download(p, () => p.click("#bSave"), 15000);
  const sj = sf && parseJson(sf.buf);
  check(sj && /^livenperf-backup/.test(sj.format) && objsBad(sj).length === 0 && sj.objects.some((o) => o.id === 40) && sj.objects.some((o) => o.id === 41),
    T(`Save file -> ${sf && sf.name}: ${sj && sj.format}, objects ${sj && sj.objects.map((o) => o.id).join(",")}, CRC right`), "QW-V20-F25", sj && objsBad(sj));
  if (sf) {
    files.set = sf.file;
    p.answers.push(true);
    await p.setInputFiles("#fOpen", sf.file); await p.waitForTimeout(1500);
    const m4 = await msg(p); await tab(p, "set");
    const n4 = await p.$$eval("#lists ol li .nm", (a) => a.map((e) => e.textContent.trim()));
    check(/loaded|cargad|opened|abierto/i.test(m4) && n4[0] === "QA OFFLINE", T(`Open file (the set file just saved) on the connected editor: "${m4.slice(0, 80)}", row 1 ${n4[0]}`), "QW-V20-F25", m4);
    const q = await open(p.ctx.browser(), "/editor/", { lang });
    await q.setInputFiles("#fOpen", sf.file); await q.waitForTimeout(1500);
    const m5 = await msg(q); await tab(q, "set");
    const n5 = await q.$$eval("#lists ol li .nm", (a) => a.map((e) => e.textContent.trim()));
    check(n5[0] === "QA OFFLINE" && n5.length === names.length, T(`the set file opens on /editor/ with NO unit: "${m5.slice(0, 70)}", ${n5.length} songs in the set`), "QW-V20-F25", { m5, n5: n5.slice(0, 3) });
    check(q.errs.length === 0, T("no errors opening the set file with no unit"), "QW-V20-F25", q.errs.slice(0, 2));
    await q.ctx.close();
  }
  // ---- Backup: file, restore it, back up again
  const bk = await backup(p);
  check(bk && bk.f && /^livenperf-backup/.test(bk.f.format) && bk.f.kind === "full" && objsBad(bk.f).length === 0,
    T(`Backup -> ${bk && bk.name}: ${bk && bk.f && bk.f.format}, kind ${bk && bk.f && bk.f.kind}, ${bk && bk.f && bk.f.objects.length} objects, CRC right ("${(await msg(p)).slice(0, 60)}")`), "QW-V20-F25");
  if (bk) {
    files.bk = bk.file;
    const r = await restore(p, bk.file, ["gSongs", "gSounds", "gSamples", "gGlobal"]);
    check(/Restored|Restaurado/.test(r.msg) && !/Refused|Rechazado|stopped|detuvo/.test(r.msg), T(`Restore that backup (all 4 groups): "${r.msg.slice(0, 120)}"`), "QW-V20-F25", r.msg);
    const bk2 = await backup(p);
    // (10 / 11 written by the restore as the default MIDI part / no theme when the file has none: the demo then lists them)
    const extra = bk2 ? objDiff(bk.f, bk2.f).filter((x) => x.why === "only in 2nd" && (x.id === 11 ? Q.objOf(bk2.f, 11).length === 0 : x.id === 10 && Q.objOf(bk2.f, 10).length === 40 && Q.objOf(bk2.f, 10).subarray(32, 37).join() === "1,2,3,10,2")) : [];
    if (extra.length) info(`${tag} after the restore the unit also lists ${extra.map((x) => x.id).join(", ")} (default MIDI part 40 B / empty theme), written by the restore for a file without them`);
    const dd = bk2 ? objDiff(bk.f, bk2.f) : [];
    if (dd.some((x) => x.equiv)) info(`${tag} after the restore: ${dd.filter((x) => x.equiv).length} empty USER banks (0 B on the unit) are listed as 3,784 B empty banks: same content`);
    if (dd.some((x) => x.pad)) info(`${tag} after the restore: sample padding 480..511 differs (F17): ${dd.filter((x) => x.pad).map((x) => x.id).join(", ")}`);
    const d = bk2 && dd.filter((x) => !x.pad && !x.equiv && !extra.some((y) => y.id === x.id));
    check(bk2 && d.length === 0, T("Backup again after the restore: every object byte for byte (sample padding F17 aside)"), "QW-V20-F25", d && fmtDiff(d));
    files.bk2 = bk2 && bk2.file;
  }
  noErr("Backup / Restore");
  // ---- Move: take, save as file, discard, open it, send it here
  await tab(p, "backup");
  await p.locator(`${sec(1)} button`, { hasText: RX.take }).click(); await p.waitForTimeout(emu ? 8000 : 3000); await busyWait(p, 120000);
  const mf = await download(p, () => p.locator(`${sec(1)} button`, { hasText: RX.mvSave }).click(), 15000);
  const mj = mf && parseJson(mf.buf);
  const mids = mj ? mj.objects.map((o) => o.id) : [];
  check(mj && mj.kind === "move" && objsBad(mj).length === 0 && !mids.includes(1) && !mids.includes(97) && mids.includes(40),
    T(`Move: Take + Save as a file -> ${mf && mf.name}: kind move, objects ${mids.join(",")}, CRC right (no settings 1 / VELO 97)`), "QW-V20-F25", mids);
  if (mf) {
    files.mv = mf.file;
    await p.locator(`${sec(1)} button`, { hasText: RX.mvDiscard }).click(); await p.waitForTimeout(300);
    await p.setInputFiles(`${sec(1)} input[type=file]`, mf.file); await p.waitForTimeout(800);
    const card = await p.$eval(sec(1), (s) => s.innerText);
    check(/From the|Del /.test(card) && (await p.locator(`${sec(1)} button`, { hasText: RX.mvSend }).count()) === 1, T("Move: the saved file opens again (card shows it, Send button)"), "QW-V20-F25", card.slice(0, 120));
    p.answers.push(true);
    await p.locator(`${sec(1)} button`, { hasText: RX.mvSend }).click(); await p.waitForTimeout(emu ? 8000 : 3000); await L.waitWork(p, 180000); await p.waitForTimeout(800);
    const m6 = await msg(p);
    check(/Done|Listo/.test(m6) && !/Refused|Rechaz|stopped|detuvo/.test(m6), T(`Move: Send the opened file to this unit: "${m6.slice(0, 110)}"`), "QW-V20-F25", m6);
  }
  noErr("Move");
  return { files };
}
module.exports.flow = flow; module.exports.RX = RX;
const SHOTS = process.env.QA_SHOTS || "/tmp/qa-off-shots/";
async function shot(p, name) { try { fs.mkdirSync(SHOTS, { recursive: true }); await p.screenshot({ path: path.join(SHOTS, name), fullPage: true }); } catch (e) { info("screenshot failed: " + e.message); } return path.join(SHOTS, name); }
module.exports.shot = shot;
