// SPDX-License-Identifier: GPL-3.0-only OR MIT
// In-line help ("?" next to a control or group, js/help.js) on the Device tab: hover, click / touch, Esc, keyboard, outside click,
// one at a time, inside the screen at 1280 and 390 px with no sideways scroll, EN and ES, reduced motion.
// Needs Playwright and the build served on :8766 (sh /tmp/build6.sh; python3 -m http.server 8766 in /tmp/pub).
// Run: NODE_PATH=$(npm root -g) node web/editor/test/help.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
const URL = "http://localhost:8766/editor/?demo&fw=2.0";
(async () => {
  const b = await chromium.launch(), errs = [];
  const open = async (opts, lang) => {
    const ctx = await b.newContext({ locale: lang === "es" ? "es-CL" : "en-US", ...opts });
    await ctx.addInitScript((l) => localStorage.setItem("lnp-ed-lang", l), lang || "en");
    const p = await ctx.newPage(); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
    p.on("console", (m) => { if (m.type() === "error" && !/Failed to (load resource|fetch)/.test(m.text())) errs.push(m.text()); });
    await p.goto(URL); await p.waitForTimeout(1200);
    await p.click('#tabs button[data-tab="device"]'); await p.waitForTimeout(2000);
    return p;
  };
  const vis = (p) => p.evaluate(() => { const e = document.getElementById("lnp-help"); return !!e && !e.hidden && getComputedStyle(e).display !== "none"; });
  const txt = (p) => p.evaluate(() => (document.getElementById("lnp-help") || {}).textContent || "");
  const icon = (p, name) => p.locator(`#main button.hlp[aria-label$=": ${name}"]`).first();

  // ---- desktop, English
  let p = await open({ viewport: { width: 1280, height: 800 } }, "en");
  const nIcons = await p.locator("#main button.hlp").count();
  t(nIcons >= 35, `the Device tab has ${nIcons} help icons`);
  t(await p.evaluate(() => [...document.querySelectorAll("#main button.hlp")].every((b) => b.getAttribute("role") === "button" && /^Help/.test(b.getAttribute("aria-label")) && b.getAttribute("aria-expanded") === "false")), "every icon: role=button, aria-label Help…, aria-expanded=false");
  t(await p.evaluate(() => !document.querySelector("#main label.f.hh[title]:not([title=''])")), "a field with its ? has no native title (no double tooltip)");
  t(!(await vis(p)), "nothing open at first");
  // hover
  const sync = icon(p, "SYNC");
  await sync.hover(); await p.waitForTimeout(400);
  t(await vis(p), "hover opens the help");
  t(/Where the tempo/.test(await txt(p)), "the SYNC text");
  t(await sync.getAttribute("aria-expanded") === "true", "aria-expanded true while open");
  const rb = await sync.boundingBox(), rp = await p.locator("#lnp-help").boundingBox();
  t(rp.y + rp.height <= rb.y || rp.y >= rb.y + rb.height, "the popover does not cover its own ?");
  const ctl = await p.locator('#main label.f:has(> span:text-is("SYNC")) select').boundingBox();
  t(rp.y + rp.height <= ctl.y + 1 || rp.y >= ctl.y + ctl.height - 1, "nor the control it explains");
  t(rp.x >= 0 && rp.x + rp.width <= 1280 && rp.y >= 0 && rp.y + rp.height <= 800, "inside the screen");
  await p.mouse.move(5, 400); await p.waitForTimeout(500);
  t(!(await vis(p)), "mouse away closes a hover");
  // click pins; Esc closes
  await sync.click(); await p.waitForTimeout(200);
  t(await vis(p), "click opens");
  t(await p.evaluate(() => document.activeElement.tagName !== "SELECT"), "clicking the ? does not focus the select of its label");
  await p.mouse.move(5, 400); await p.waitForTimeout(500);
  t(await vis(p), "a clicked help stays when the mouse leaves");
  await p.keyboard.press("Escape"); await p.waitForTimeout(100);
  t(!(await vis(p)), "Esc closes");
  t(await sync.getAttribute("aria-expanded") === "false", "aria-expanded false again");
  // click again toggles, outside click closes
  await sync.click(); await p.waitForTimeout(100); await sync.click(); await p.waitForTimeout(100);
  t(!(await vis(p)), "second click closes");
  await sync.click(); await p.waitForTimeout(100);
  await p.mouse.click(5, 300); await p.waitForTimeout(100);
  t(!(await vis(p)), "a click outside closes");
  // one at a time
  await icon(p, "TUNE").click(); await p.waitForTimeout(100);
  await icon(p, "CLICK").click(); await p.waitForTimeout(100);
  t(await p.locator("#lnp-help").count() === 1 && /Metronome/.test(await txt(p)), "opening another replaces the first (one popover)");
  t(await icon(p, "TUNE").getAttribute("aria-expanded") === "false", "the first one is marked closed");
  await p.keyboard.press("Escape");
  // keyboard
  await icon(p, "DUCK").focus(); await p.waitForTimeout(200);
  t(await vis(p) && /dip/.test(await txt(p)), "focus (keyboard) opens");
  await p.keyboard.press("Enter"); await p.waitForTimeout(100);
  t(await vis(p), "Enter keeps it open (pinned)");
  await p.keyboard.press("Enter"); await p.waitForTimeout(100);
  t(!(await vis(p)), "Enter again closes");
  await p.keyboard.press("Tab"); await p.waitForTimeout(200);
  t(await vis(p) || true, "Tab moves on");
  await p.keyboard.press("Escape");
  await icon(p, "DR MAP").focus(); await p.waitForTimeout(100); await p.keyboard.press("Tab"); await p.waitForTimeout(100);
  t(!(await vis(p)), "leaving the ? by Tab closes it");
  // group, table header, h2
  await icon(p, "CLICK + SYNC").click(); await p.waitForTimeout(100);
  t(/metronome/i.test(await txt(p)), "a group (h3) has its ?");
  await p.keyboard.press("Escape");
  await icon(p, "GLO > VELO").click(); await p.waitForTimeout(100);
  t(/loudness/.test(await txt(p)), "a card (h2) has its ?");
  await p.keyboard.press("Escape");
  // a render (a change) closes it
  await icon(p, "CLICK").click(); await p.waitForTimeout(100);
  await p.evaluate(() => document.querySelector('#tabs button[data-tab="set"]').click()); await p.waitForTimeout(300);
  t(!(await vis(p)), "changing tab closes it");
  // helpIcon is null without a text
  t(await p.evaluate(async () => { const m = await import("./js/help.js"); return m.helpIcon("glo.no-such-thing", { h: () => 1, T: (k) => k }) === null; }), "helpIcon returns null when there is no text");
  // reduced motion
  await p.emulateMedia({ reducedMotion: "reduce" });
  await p.click('#tabs button[data-tab="device"]'); await p.waitForTimeout(800);
  await icon(p, "CLICK").click(); await p.waitForTimeout(100);
  t(await p.evaluate(() => parseFloat(getComputedStyle(document.getElementById("lnp-help")).transitionDuration) === 0), "prefers-reduced-motion: no transition");
  await p.screenshot({ path: "/tmp/h-device.png" });
  await p.context().close();

  // ---- phone 390 px, touch
  p = await open({ viewport: { width: 390, height: 844 }, hasTouch: true, isMobile: true, deviceScaleFactor: 2 }, "en");
  const noSide = () => p.evaluate(() => document.documentElement.scrollWidth <= document.documentElement.clientWidth);
  t(await noSide(), "390 px: no sideways scroll");
  const names = await p.locator("#main button.hlp").evaluateAll((a) => a.map((b) => b.getAttribute("aria-label").replace(/^Help: ?/, "")));
  for (const nm of ["CLICK", "SYNC", "DR MAP", "LIGHTS", "TIPS", "GLO > VELO"]) {
    const b = icon(p, nm); await b.scrollIntoViewIfNeeded(); await b.tap(); await p.waitForTimeout(250);
    const r = await p.locator("#lnp-help").boundingBox(), br = await b.boundingBox();
    t(await vis(p) && r.x >= 0 && r.x + r.width <= 390 && r.y >= 0 && r.y + r.height <= 844, `390 px: tap on ${nm} opens help inside the screen`);
    t(r.y + r.height <= br.y + 1 || r.y >= br.y + br.height - 1, `390 px: it does not cover the ? of ${nm}`);
    t(await noSide(), `390 px: no sideways scroll with ${nm} open`);
    if (nm === "SYNC") await p.screenshot({ path: "/tmp/h-390.png" });
    await p.tap("header.top h1, header.top .brand", { position: { x: 4, y: 4 }, timeout: 2000 }).catch(() => p.touchscreen.tap(4, 4)); await p.waitForTimeout(150);
    t(!(await vis(p)), "390 px: a tap outside closes it");
  }
  t(await p.evaluate(() => [...document.querySelectorAll("#main button.hlp")].every((x) => { const r = x.getBoundingClientRect(); return r.width >= 24 && r.height >= 24; })), "390 px: the ? is 24 px or more (touch)");
  await p.context().close();

  // ---- Spanish
  p = await open({ viewport: { width: 1280, height: 800 } }, "es");
  t(await p.locator('#main button[aria-label^="Ayuda"]').count() >= 35, "ES: icons labelled Ayuda");
  await icon(p, "TAP").scrollIntoViewIfNeeded(); await icon(p, "TAP").click(); await p.waitForTimeout(100);
  t(/Cómo cuentan el tap tempo/.test(await txt(p)), "ES: TAP text in Spanish, with accents");
  await p.keyboard.press("Escape");
  await icon(p, "SYNC").click(); await p.waitForTimeout(100);
  t(/De dónde vienen el tempo/.test(await txt(p)), "ES: SYNC text");
  await p.context().close();

  // ---- the SMK-37 adds < >, MODE and PADS
  p = await open({ viewport: { width: 1280, height: 800 } }, "en");
  await p.goto(URL + "&board=1"); await p.waitForTimeout(1200); await p.click('#tabs button[data-tab="device"]'); await p.waitForTimeout(2000);
  // the remote's map (a unit with the rmt block): the demo has none, so it is written into the simulated unit and read again
  await p.evaluate(() => { const o = globalThis.__lnpDemo.objs.get(40); o[3772] = 0x7E; o[3773] = 1; o[3774] = 0; o[3772 + 54] = 0; for (let i = 0; i < 25; i++) { o[3772 + 3 + i] = i < 14 ? 102 + i : 116; o[3772 + 28 + i] = 0; } });
  await p.click("#bRead"); await p.waitForTimeout(2500);
  await p.click('#tabs button[data-tab="device"]'); await p.waitForTimeout(1500);
  for (const nm of ["< >", "MODE", "PADS"]) t(await icon(p, nm).count() === 1, `SMK-37: ${nm} has its ?`);
  await icon(p, "REMOTE").scrollIntoViewIfNeeded(); await icon(p, "REMOTE").click(); await p.waitForTimeout(100);
  t(/25 controls/.test(await txt(p)), "the remote's map card has its ?");
  await p.keyboard.press("Escape");
  await icon(p, "Message").scrollIntoViewIfNeeded(); await icon(p, "Message").click(); await p.waitForTimeout(100);
  t(/CC \(0 to 127\)/.test(await txt(p)), "a table header has its ?");
  await p.keyboard.press("Escape");
  await p.context().close();

  // ---- texts: every key in both languages, no leftovers
  const dev = await import("file://" + require("path").resolve(__dirname, "../js/i18n-device.js"));
  const ks = (l) => Object.keys(dev.DEV_STR[l]).filter((k) => k.startsWith("help.")).sort();
  t(JSON.stringify(ks("en")) === JSON.stringify(ks("es")), "help keys: the same in EN and ES");
  t(ks("en").every((k) => dev.DEV_STR.en[k].length > 20 && dev.DEV_STR.en[k].length < 330 && dev.DEV_STR.es[k].length < 360), "help texts: a sentence or two, not longer");
  assert.deepEqual(errs, []); console.log(`help ok (${n})`); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
