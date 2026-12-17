// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0 (editor views on a 2.0 unit, cases B1-B6): shared helpers for qa-v20-views-*.cjs.
// Run: NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-views-<x>.cjs   (editor build served on :8767, env QA_BASE to change)
// Prints "ok   - ..." / "FAIL - QW-V20-Vn ..." and a final "<name>: N ok, M FAIL". QA only: nothing in the product is changed.
const { chromium } = require("playwright");
const fs = require("node:fs");
const path = require("node:path");

const BASE = process.env.QA_BASE || "http://localhost:8767";
const SHOTS = process.env.QA_SHOTS || "/mnt/project-files/livenperf/qa/editor-web/capturas/";
let oks = 0, fails = 0;
// check(cond, name, id, detail): id = the finding's label (QW-V20-Vn) printed on a FAIL
function check(cond, name, id = "", detail = "") {
  if (cond) { oks++; console.log("ok   - " + name); }
  else { fails++; console.log("FAIL - " + (id ? id + " " : "") + name + (detail ? "  [" + (typeof detail === "string" ? detail : JSON.stringify(detail)) + "]" : "")); }
  return !!cond;
}
const info = (s) => console.log("   # " + s);
function done(label) { console.log(`${label}: ${oks} ok, ${fails} FAIL`); process.exit(fails ? 1 : 0); }

let browser = null;
async function launch() { if (!browser) browser = await chromium.launch(); return browser; }
async function close() { if (browser) await browser.close(); browser = null; }
// a demo editor: fw "2.0" | "1.4.1"; dialogs answered from p.answers (true/false/"text"), else accepted; every message kept
async function open(fw = "2.0", { lang = "en", width = 1400, height = 1000, board = 0, extra = "" } = {}) {
  const b = await launch();
  const ctx = await b.newContext({ viewport: { width, height }, acceptDownloads: true });
  await ctx.route(/supabase\.co/, (r) => r.abort());
  await ctx.addInitScript((l) => { try { localStorage.setItem("lnp-ed-lang", l); } catch (_) {} }, lang);
  // (editor redesign 2.0 it. 5: cards by default in the Sounds tab; these scripts read its table, the list view, kept per browser)
  await ctx.addInitScript(() => { try { if (localStorage.getItem("lnp.editor.sndview") == null) localStorage.setItem("lnp.editor.sndview", "list"); } catch (_) {} });
  const p = await ctx.newPage();
  p.errs = []; p.dialogs = []; p.answers = [];
  p.on("pageerror", (e) => p.errs.push("pageerror: " + e.message));
  p.on("console", (m) => { if (m.type() === "error" && !/Failed to (load resource|fetch)|ERR_|net::|supabase|^DeviceError/i.test(m.text())) p.errs.push("console: " + m.text()); });
  p.on("dialog", async (d) => {
    p.dialogs.push({ type: d.type(), msg: d.message() });
    const a = p.answers.length ? p.answers.shift() : true;
    try { if (a === false) await d.dismiss(); else await d.accept(d.type() === "prompt" ? (typeof a === "string" ? a : d.defaultValue()) : undefined); } catch {}
  });
  await p.goto(`${BASE}/editor/?demo&fw=${fw}${board ? "&board=1" : ""}${extra}`);
  await p.waitForTimeout(2200);
  p.ctx = ctx;
  return p;
}
const tab = async (p, t, ms = 900) => { await p.click(`#tabs button[data-tab="${t}"]`); await p.waitForTimeout(ms); };
const msg = async (p) => (await p.evaluate(() => { const m = document.getElementById("msg"); return m && !m.hidden ? m.textContent : ""; })).trim();
const sendState = (p) => p.$eval("#bSend", (b) => ({ text: b.textContent.trim(), disabled: b.disabled }));
const changes = async (p) => { const s = await sendState(p); const m = s.text.match(/(\d+) (change|cambio)/); return m ? +m[1] : 0; };
async function shot(p, name, full = true) { try { fs.mkdirSync(SHOTS, { recursive: true }); await p.screenshot({ path: path.join(SHOTS, name), fullPage: full }); } catch (e) { info("screenshot failed: " + e.message); } return path.join(SHOTS, name); }
// the song view's list (v5 table)
const rows = (p) => p.locator("#sounds table.s5 tbody tr:not(.under)");
async function table(p) {
  return p.$$eval("#sounds table.s5 tbody tr:not(.under)", (trs) => trs.map((tr) => {
    const td = tr.querySelectorAll("td");
    const sv = (i) => { const s = td[i].querySelector("select"); return s ? s.value : null; };
    return { place: +tr.dataset.place, pos: td[0].textContent.trim(), name: td[1].querySelector("b").textContent.trim(), layerMark: /Layer|Capa/.test(td[1].textContent),
      level: td[3].querySelector("input").value, pan: td[4].querySelector("input").value, mute: td[5].querySelector("input").checked,
      pat: sv(6), layer: sv(7), mpat: td[8].querySelector("input").checked };
  }));
}
async function drums(p) {
  return p.$eval("#drums5", (d) => {
    const sels = d.querySelectorAll("select"), nums = d.querySelectorAll("input[type=number]");
    const kitSel = sels.length > 1 ? sels[0] : null;
    return { kit: kitSel ? kitSel.value : nums[0].value, kitText: kitSel ? kitSel.selectedOptions[0].textContent : null,
      level: (kitSel ? nums[0] : nums[1]).value, pan: (kitSel ? nums[1] : nums[2]).value,
      mute: d.querySelector("input[type=checkbox]").checked, groove: sels[sels.length - 1].value, grooveText: sels[sels.length - 1].selectedOptions[0].textContent };
  });
}
const songPick = async (p, i) => { await p.locator("#lists ol li").nth(i).click(); await p.waitForTimeout(400); };
const libPick = async (p, slot) => { await p.locator("#lists ul.list li").nth(slot).click(); await p.waitForTimeout(400); };
// the demo unit's songs, decoded with the editor's own format.js in the page: per slot {name, ver, v5: {pl, dkit, dp0, dp39, dp40, narp}, dg}
const unitSongs = (p) => p.evaluate(async () => {
  const F = await import("./js/format.js");
  const d = globalThis.__lnpDemo; if (!d) return null;
  const objs = d.objs, L = F.songLayOf(objs);
  const so = F.decodeSetobj(objs.get(40));
  const out = [];
  for (let b = 0; b < L.banks; b++) { const x = objs.get(41 + b); F.decodeBank(x && x.length ? x : null, b, L).forEach((s) => {
    out[s.slot] = s.used ? { name: s.name, ver: s.ver, v5: s.v5 ? { pl: s.v5.pl.map((q) => ({ ...q })), dkit: s.v5.dkit, dp0: s.v5.dp[0], dp39: s.v5.dp[39], dp40: s.v5.dp[40], narp: s.v5.arp.filter((a) => a && a[0]).length, arp: s.v5.arp.map((a) => a && a[0]) } : null, dg: so.scn[s.slot] && so.scn[s.slot][0] ? so.scn[s.slot][0].dg : null } : null;
  }); }
  return { songs: out, writes: d.writes, lastRefusal: d.lastRefusal || null, ped: so.ped };
});
async function sendRead(p) {
  const s = await sendState(p);
  if (!s.disabled) { await p.click("#bSend"); await p.waitForTimeout(3500); }
  await p.click("#bRead"); await p.waitForTimeout(3500);
  await tab(p, "set");
}
// all visible + attribute text of the page (title, aria-label, placeholder, option labels)
const pageText = (p, sel = "body") => p.evaluate((sel) => {
  const root = document.querySelector(sel) || document.body, a = [];
  const w = document.createTreeWalker(root, NodeFilter.SHOW_TEXT); let n;
  while ((n = w.nextNode())) { const s = n.textContent.trim(); const pe = n.parentElement; if (s && pe && !["SCRIPT", "STYLE"].includes(pe.tagName) && !pe.closest("[hidden]")) a.push(s); }
  root.querySelectorAll("[title],[aria-label],[placeholder]").forEach((e) => { if (e.closest("[hidden]")) return; for (const k of ["title", "aria-label", "placeholder"]) if (e.getAttribute(k)) a.push(e.getAttribute(k)); });
  return a;
}, sel);
// elements wider than the viewport / page overflow at the current width
const overflow = (p) => p.evaluate(() => {
  const W = window.innerWidth, doc = document.documentElement.scrollWidth - W, bad = [];
  document.querySelectorAll("body *").forEach((e) => {
    const r = e.getBoundingClientRect(); if (!r.width || e.closest(".tablewrap,[style*='overflow']")) return;
    if (r.right > W + 2 && getComputedStyle(e).position !== "fixed") bad.push((e.id ? "#" + e.id : e.tagName.toLowerCase() + (e.className && typeof e.className === "string" ? "." + e.className.split(" ")[0] : "")) + " r=" + Math.round(r.right) + " «" + (e.textContent || "").trim().slice(0, 30) + "»");
  });
  return { doc, bad: bad.slice(0, 12), nbad: bad.length };
});
module.exports = { BASE, SHOTS, check, info, done, open, close, tab, msg, sendState, changes, shot, rows, table, drums, songPick, libPick, unitSongs, sendRead, pageText, overflow, fs, path };
