// SPDX-License-Identifier: GPL-3.0-only OR MIT
// In-line help on the tabs "Set & songs", "Library" and "Community" (Jim 2026-12-18: "an inventory of every control and a
// useful help on each, no exception"). Walks those tabs on a Demo unit (2.0, and 1.4.1 / 1.0 for the 1.x variants; with the
// song's sound list, the sound picker, the Copy panel, a DX7 file, a Juno file and a fake Community open) and FAILS when an
// interactive control has no help: its own "?", a "?" in its label or in the header of its column, a "?" next to it, a
// data-help on it (js/help.js helpOn), or a place in a group ([data-hg]) whose card has a "?" in its header.
// Also: every help text exists in EN and ES, is not empty, not just the name, and short enough to read.
// The short list of exceptions (self-explaining, documented here):
//   - the tab buttons (their names are the help; each has a tip too) and the footer links (Manual, Emulator)
//   - the ES / EN language button
//   - a link inside a sentence of a note (the Jr-106 links in the Juno card: the sentence says what each is)
//   - the file inputs hidden inside a button-label (the label is the control)
// Needs Playwright and the build served on :8766 (sh /tmp/build6.sh; python3 -m http.server 8766 in /tmp/pub).
// Run: NODE_PATH=$(npm root -g) node web/editor/test/help-setlib.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const fs = require("fs");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
const BASE = "http://localhost:8766/editor/";

// what is interactive and is not covered, in the page's DOM now: [{where, tag, text}]
const UNCOVERED = () => {
  const SEL = "button, select, input, textarea, th, summary, a[href], label.btn, li[draggable=true]";
  const out = [], all = [];
  const root = [document.querySelector("header.top"), document.getElementById("tabs"), document.getElementById("main")];
  const isQ = (e) => e && e.matches && e.matches("button.hlp");
  for (const r of root) {
    if (!r) continue;
    for (const e of r.querySelectorAll(SEL)) {
      if (e.matches("button.hlp") || e.closest("#lnp-help")) continue;
      if (e.closest("[hidden]")) continue;
      if (e.tagName === "INPUT" && e.type === "file") continue;                                   // (the label is the control)
      const cs = getComputedStyle(e); if (cs.display === "none") continue;
      const text = ((e.tagName === "INPUT" || e.tagName === "SELECT" || e.tagName === "TEXTAREA") ? (e.closest("label") ? (e.closest("label").querySelector("span") || {}).textContent : "") || e.getAttribute("aria-label") || e.placeholder || e.className : e.textContent || "").trim().replace(/\s+/g, " ").slice(0, 40);
      const where = (e.closest("section") && e.closest("section").querySelector("h2") ? e.closest("section").querySelector("h2").firstChild.textContent : e.closest("header") ? "(top bar)" : e.closest("nav") ? "(tabs)" : "?").trim().slice(0, 30);
      const rec = { where, tag: e.tagName.toLowerCase() + (e.tagName === "INPUT" ? ":" + e.type : ""), text };
      all.push(rec);
      // ---- the exceptions
      if (e.closest("#tabs")) continue;
      if (e.id === "bLang") continue;
      if (e.closest("footer")) continue;
      if (e.tagName === "A" && e.closest("p.note, .note")) continue;
      // ---- covered?
      let ok = false;
      if (e.closest("[data-help]")) ok = true;
      if (!ok && e.tagName === "TH" && e.querySelector("button.hlp")) ok = true;
      const lab = e.closest("label");
      if (!ok && lab && lab.querySelector(":scope > button.hlp")) ok = true;
      if (!ok && isQ(e.nextElementSibling)) ok = true;                                            // (a "?" right after it)
      if (!ok && lab && isQ(lab.nextElementSibling)) ok = true;
      if (!ok && e.parentElement && e.parentElement.tagName === "LABEL" && isQ(e.parentElement.nextElementSibling)) ok = true;
      if (!ok) {                                                                                   // (the header "?" of its column)
        const cell = e.closest("td, th");
        if (cell && cell.parentElement) {
          const tb = cell.closest("table"), i = [...cell.parentElement.children].indexOf(cell);
          const th = tb && tb.querySelectorAll("thead th")[i];
          if (th && th.querySelector("button.hlp")) ok = true;
        }
      }
      if (!ok) {                                                                                   // (a group with its "?" in the card)
        const g = e.closest("[data-hg]");
        if (g) { const sec = g.closest("section"); if (sec && sec.querySelector("button.hlp")) ok = true; }
      }
      if (!ok) out.push(rec);
    }
  }
  return { out, count: all.length };
};

(async () => {
  const b = await chromium.launch(), errs = [];
  const open = async (url, lang, tab, opts = {}) => {
    const ctx = await b.newContext({ viewport: { width: 1400, height: 900 }, locale: lang === "es" ? "es-CL" : "en-US", ...opts });
    await ctx.addInitScript((l) => { localStorage.setItem("lnp-ed-lang", l); localStorage.setItem("lnp.editor.sndview", "list"); }, lang || "en");
    const p = await ctx.newPage(); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
    p.on("console", (m) => { if (m.type() === "error" && !/Failed to (load resource|fetch)|net::ERR|supabase|403|404/.test(m.text())) errs.push(m.text()); });
    await p.goto(url); await p.waitForTimeout(2200);
    if (tab && tab !== "set") { await p.click(`#tabs button[data-tab="${tab}"]`); await p.waitForTimeout(1500); }
    return p;
  };
  const check = async (p, what, min = 1) => {
    const r = await p.evaluate(UNCOVERED);
    const q = await p.locator("#main button.hlp").count();
    console.log(`   ${what}: ${r.count} controls, ${q} help icons`);
    t(r.out.length === 0, `${what}: every control has help` + (r.out.length ? " — missing: " + r.out.slice(0, 12).map((x) => `[${x.where}] ${x.tag} "${x.text}"`).join("; ") : ""));
    t(q >= min, `${what}: at least ${min} help icons (${q})`);
    return q;
  };
  const texts = async (p) => p.evaluate(async () => {            // the text of each "?" of the page, opened by a click
    const out = [];
    for (const btn of document.querySelectorAll("#main button.hlp, header.top button.hlp")) {
      btn.click(); await new Promise((r) => setTimeout(r, 15));
      const pop = document.getElementById("lnp-help");
      out.push({ name: btn.getAttribute("aria-label"), text: pop && !pop.hidden ? pop.textContent : "" });
      document.dispatchEvent(new KeyboardEvent("keydown", { key: "Escape", bubbles: true }));
    }
    return out;
  });

  // ================================================================================== Set & songs, 2.0, English
  let p = await open(BASE + "?demo&fw=2.0&engines=all", "en", "set");
  let q = await check(p, "Set & songs 2.0 (song open)", 30);
  await p.click('#sounds button:has-text("Sounds...")'); await p.waitForTimeout(800);
  await check(p, "Set & songs 2.0 + the sound picker", 36);
  await p.click('#sounds button:has-text("Copy to songs")'); await p.waitForTimeout(500);
  await check(p, "Set & songs 2.0 + the picker + the Copy panel", 45);
  const sw = p.locator('#main button.hlp[aria-label$=": Swing"]').first();
  await sw.hover(); await p.waitForTimeout(500);
  t(/straight/.test(await p.textContent("#lnp-help")), "hover on the ? of Swing opens its text");
  await p.screenshot({ path: "/tmp/h-set.png" });
  const tx = await texts(p);
  t(tx.length >= 45 && tx.every((x) => x.text.length > 15), `every ? of Set & songs opens a text (${tx.length})`);
  t(tx.every((x) => x.text.length <= 520), "no help text longer than 520 characters: " + (tx.filter((x) => x.text.length > 520).map((x) => x.name + " " + x.text.length).join(", ") || "ok"));
  t(tx.every((x) => { const nm = (x.name || "").replace(/^Help: /, "").toLowerCase(); return x.text.toLowerCase() !== nm; }), "no text that only repeats the name");
  // the 2.0 words (no tracks, 16 places) and what the 1.x text would have said
  const t20 = tx.find((x) => /Sounds$/.test(x.name));
  t(t20 && /16 places/.test(t20.text) && !/Places 1-7/.test(t20.text), "2.0: the Sounds text speaks of 16 equal places, not of own places 1-7");
  // native title tips that only repeated the name are gone (or rewritten)
  const tips = await p.evaluate(() => [...document.querySelectorAll("#main [title]")].map((e) => [e.title, (e.textContent || e.getAttribute("aria-label") || "").trim()]).filter(([a, b]) => a && b && a.toLowerCase() === b.toLowerCase()));
  t(tips.length === 0, "no native title that only repeats the control's name: " + JSON.stringify(tips.slice(0, 5)));
  // keyboard: Tab reaches a ? and opens it; Esc closes
  await p.keyboard.press("Escape");
  await p.locator('#main button.hlp[aria-label$=": BPM"]').focus(); await p.waitForTimeout(250);
  t(/tempo/i.test(await p.textContent("#lnp-help")), "keyboard focus on the BPM ? opens its text");
  await p.keyboard.press("Escape"); await p.waitForTimeout(100);
  t(await p.evaluate(() => document.getElementById("lnp-help").hidden), "Esc closes it");
  // no sideways scroll, inside the screen at 1280
  t(await p.evaluate(() => document.documentElement.scrollWidth <= document.documentElement.clientWidth + 1), "no sideways scroll");
  await p.context().close();

  // ================================================================================== Set & songs, 2.0, Spanish
  p = await open(BASE + "?demo&fw=2.0&engines=all", "es", "set");
  await p.click('#sounds button:has-text("Sonidos...")'); await p.waitForTimeout(800);
  await p.click('#sounds button:has-text("Copiar a canciones")'); await p.waitForTimeout(500);
  await check(p, "Set y canciones 2.0 (ES)", 45);
  const txEs = await texts(p);
  t(txEs.length >= 45 && txEs.every((x) => x.text.length > 15), `every ? opens a text in Spanish (${txEs.length})`);
  t(txEs.filter((x) => /\b(the|and|your|this song)\b/.test(x.text)).length === 0, "the Spanish texts have no English sentence left: " + txEs.filter((x) => /\b(the|and|your|this song)\b/.test(x.text)).map((x) => x.name).join(", "));
  await p.context().close();

  // ================================================================================== Library
  p = await open(BASE + "?demo&fw=2.0&engines=all", "en", "users");
  await check(p, "Library (USER, samples, examples, FM6 bank, Juno)", 10);
  // a DX7 file and a Juno file open their lists
  const F = await p.evaluate(async () => {
    const { FM6 } = await import("./js/fm6.js");
    const voices = Array.from({ length: 6 }, (_, k) => FM6.setName(FM6.factory(k % 6), "V" + (k + 1)));
    return Array.from(FM6.bankSysex(voices));
  });
  fs.writeFileSync("/tmp/help-setlib.syx", Buffer.from(F));
  fs.writeFileSync("/tmp/help-setlib-juno.h", `static const preset_t JUNO_PRESETS[2] = {
    {"Test Brass", {2, 40, 10, 0, 50, 20, 1, 64}, {10, 90, 60, 70}, 20, 0, FX(0, 2, 0, 0)},
    {"Test Lead", {1, 126, 0, 5, 80, 40, 3, 64}, {0, 50, 127, 30}, -40, 1, FX(0, 0, 0, 0)},
};
static const juno_x_t JUNO_X[2] = {
    {60, 20, 8, 40, 12, 0, 90, -12, 0},
    {30, 0, 0, 0, 0, 0, 80, 0, 0},
};`);
  await p.locator("section.card", { hasText: "FM6 bank" }).locator("input[type=file]").first().setInputFiles("/tmp/help-setlib.syx"); await p.waitForTimeout(1000);
  t(await p.locator("#fx").count() === 1, "the DX7 file opened its list");
  await check(p, "Library + a DX7 file list", 18);
  await p.locator("#fx button", { hasText: /^Tick all$/ }).click(); await p.waitForTimeout(300);
  await check(p, "Library + the DX7 list with voices ticked", 18);
  await p.setInputFiles('#juno input[type=file], section:has-text("Juno patches") input[type=file]', "/tmp/help-setlib-juno.h"); await p.waitForTimeout(700);
  t(await p.locator("#juno tbody tr").count() >= 2, "the Juno file opened its list");
  await check(p, "Library + the Juno list", 22);
  const txL = await texts(p);
  t(txL.every((x) => x.text.length > 15) && txL.length >= 22, `every ? of Library opens a text (${txL.length})` + txL.filter((x) => x.text.length <= 25).map((x) => " [" + x.name + ": " + x.text + "]").join(""));
  t(txL.some((x) => /at once/.test(x.text)), "Library says what is written to the unit at once (no Send)");
  await p.context().close();
  // Spanish
  p = await open(BASE + "?demo&fw=2.0&engines=all", "es", "users");
  await check(p, "Biblioteca (ES)", 10);
  t((await texts(p)).filter((x) => /\b(the|and|your)\b/.test(x.text)).length === 0, "Library: the Spanish texts have no English sentence left");
  await p.context().close();

  // ================================================================================== Community (a fake Supabase)
  const URL0 = "https://fake.supabase.test", KEY = "anon-key";
  const db = { profiles: [{ id: "j", name: "jimmhy" }], sounds: [] };
  const mk = (id, owner, name) => ({ id, owner, name, engine: "ANALOG", notes: "a note", board: 0, firmware: "", data: { format: "livenperf-sound", version: 1, sounds: [{ name, kind: 1, cat: "PAD", engine: "ANALOG", np: 72, p: new Array(72).fill(0) }] }, hidden: false, reports: 0, created_at: "2026-12-11T10:00:00Z" });
  db.sounds.push(mk(1, "j", "MY PAD"), mk(2, "a", "ANA BASS"));
  const route = async (ctx) => {
    await ctx.route("**/editor/js/community-config.js*", (r) => r.fulfill({ contentType: "text/javascript", body: `export const COMMUNITY = { url: "${URL0}", key: "${KEY}" };` }));
    await ctx.route(URL0 + "/**", async (r) => {
      const req = r.request(), u = new URL(req.url()), path = u.pathname, hd = req.headers(), tok = (hd.authorization || "").replace("Bearer ", "");
      const user = tok === "tokJ" ? { id: "j", email: "jim@example.com" } : null;
      let status = 200, body = [];
      if (path === "/auth/v1/user") { if (user) body = user; else { status = 401; body = { message: "no" }; } }
      else if (path === "/rest/v1/rpc/is_admin") body = !!user;
      else if (path === "/rest/v1/profiles") body = db.profiles.filter((x) => x.id === (u.searchParams.get("id") || "").replace("eq.", ""));
      else if (path === "/rest/v1/sounds" && req.method() === "GET") body = db.sounds.map(({ data, ...s }) => ({ ...s, cat: data.sounds[0].cat, credit: null, license: null, profiles: { name: (db.profiles.find((x) => x.id === s.owner) || { name: "ana" }).name } }));
      await r.fulfill({ status, contentType: "application/json", body: JSON.stringify(body) });
    });
  };
  let ctx = await b.newContext({ viewport: { width: 1400, height: 900 } }); await route(ctx);
  await ctx.addInitScript(() => { localStorage.setItem("lnp-ed-lang", "en"); });
  p = await ctx.newPage(); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
  await p.goto(BASE + "?demo&fw=2.0&engines=all"); await p.waitForTimeout(1500);
  await p.click('#tabs button[data-tab="community"]'); await p.waitForTimeout(1500);
  t(await p.locator(".cmRow").count() === 2, "the fake community lists 2 sounds");
  await check(p, "Community signed out", 8);
  await ctx.close();
  ctx = await b.newContext({ viewport: { width: 1400, height: 900 } }); await route(ctx);
  await ctx.addInitScript(() => { localStorage.setItem("lnp-ed-lang", "en"); });
  p = await ctx.newPage(); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
  await p.goto(BASE + "?demo&fw=2.0&engines=all&r=1#access_token=tokJ&refresh_token=r&expires_in=3600"); await p.waitForTimeout(2500);
  t(/Signed in as jimmhy/.test(await p.textContent("#main")) && /admin/.test(await p.textContent("#main")), "signed in as the admin");
  await check(p, "Community signed in (admin): source list, list, admin buttons", 14);
  await p.locator(".cmsrc input[type=checkbox]").first().check(); await p.waitForTimeout(300);
  await p.click('button:has-text("Share 1")'); await p.waitForTimeout(1500);
  t(await p.locator("#cmShare textarea").count() === 1, "the share form opened");
  await check(p, "Community + the share form", 16);
  const txC = await texts(p);
  t(txC.every((x) => x.text.length > 15), `every ? of Community opens a text (${txC.length})`);
  await p.screenshot({ path: "/tmp/h-community.png" });
  await ctx.close();

  // ================================================================================== 1.x units: the variants
  p = await open(BASE + "?demo&fw=1.4.1&engines=all", "en", "set");
  await check(p, "Set & songs 1.4.1", 14);
  await p.click('#sounds button:has-text("Sounds...")'); await p.waitForTimeout(700);
  await p.click('#sounds button:has-text("Copy to songs")'); await p.waitForTimeout(400);
  await check(p, "Set & songs 1.4.1 + picker + Copy panel", 22);
  const t141 = await texts(p);
  const s141 = t141.find((x) => /Sounds$/.test(x.name));
  t(s141 && /Places 1-7/.test(s141.text) && !/16 places/.test(s141.text), "1.x: the Sounds text speaks of the own places 1-7 and the references (the 2.0 wording is not shown)");
  t(t141.every((x) => x.text.length > 15), `1.4.1: every ? opens a text (${t141.length})`);
  await p.context().close();
  p = await open(BASE + "?demo&fw=1.4.1&engines=all", "en", "users");
  await check(p, "Library 1.4.1", 8);
  await p.context().close();
  p = await open(BASE + "?demo&fw=1.0&engines=all", "en", "set");
  const parts = await p.locator("section.card", { hasText: "Parts" }).count();
  await check(p, "Set & songs 1.0 (parts)" + (parts ? "" : " [no parts card in this demo]"), 15);
  if (parts) t(await p.locator('button.hlp[aria-label$=": Parts"]').count() >= 1, "1.0: the Parts card has its ?");
  await p.context().close();

  // ================================================================================== the words
  const { SETLIB_STR } = await (async () => { const m = await import("file:///home/user/livenperf/web/editor/js/i18n-setlib.js"); return m; })();
  const ids = Object.keys(SETLIB_STR.en).filter((k) => k.startsWith("help."));
  t(ids.length >= 100, `${ids.length} help texts in i18n-setlib.js`);
  t(ids.every((k) => typeof SETLIB_STR.es[k] === "string" && SETLIB_STR.es[k].length > 15 && SETLIB_STR.en[k].length > 15), "every help text has EN and ES");
  t(ids.every((k) => SETLIB_STR.es[k] !== SETLIB_STR.en[k]), "no ES text left equal to its EN");
  t(ids.every((k) => !/\b(vos|po|cachai|weón|al tiro|pega)\b/i.test(SETLIB_STR.es[k])), "no slang in the ES texts");
  const app = fs.readFileSync(__dirname + "/../js/app.js", "utf8");
  // (used: its id appears in app.js as hq("set.x") or, for a field helper / a table head, as the string "x")
  const used = new Set();
  for (const k of ids) { const id = k.slice(5).replace(/\$20$/, ""), suf = id.replace(/^(set|lib|com)\./, ""); if (app.includes(`"${id}"`) || (id.startsWith("set.") && app.includes(`"${suf}"`))) used.add(k); }
  const unused = ids.filter((k) => !k.endsWith("$20") && !used.has(k));
  t(unused.length === 0, "every help text is used by app.js: " + (unused.join(", ") || "ok"));
  const missing = [...app.matchAll(/hq\("((?:set|lib|com)\.[a-z0-9]+)"/g)].map((m) => "help." + m[1]).filter((k) => !ids.includes(k));
  t(missing.length === 0, "every hq(...) of app.js has its text: " + (missing.join(", ") || "ok"));

  t(errs.length === 0, "no page errors" + (errs.length ? ": " + errs.slice(0, 3).join(" | ") : ""));
  console.log(`\n${n} checks passed`);
  await b.close();
})().catch((e) => { console.error("FAIL:", e.message); process.exit(1); });
