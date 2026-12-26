// SPDX-License-Identifier: GPL-3.0-only
// VINTAGE's control in the page: on a unit that has it, not on one that has not; saved in USER.
//   NODE_PATH=$(npm root -g) BASE=http://localhost:PORT/editor/ [SHOTS=dir] node test/vint.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), path = require("node:path");
const BASE = process.env.BASE || "http://localhost:8766/editor/", SHOTS = process.env.SHOTS; let n = 0; const ok = (w) => { n++; console.log("ok -", w); };
(async () => {
  const b = await chromium.launch(), errs = [];
  const page = async (url, o = {}) => { const p = await b.newPage({ viewport: { width: o.w || 1360, height: 900 } }); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept()); await p.addInitScript((l) => localStorage.setItem("lnp-ed-lang", l), o.lang || "en"); if (o.init) await o.init(p); await p.goto(url); return p; };
  const shot = (p, f) => SHOTS && p.screenshot({ path: path.join(SHOTS, f), fullPage: true }), cell = (p) => p.locator('.sed [role=slider][aria-label="VINTAGE"]');
  const openU = async (p, name) => { await p.click('#tabs button[data-tab="sounds"]'); await p.waitForSelector("#sb .scard", { timeout: 60000 }); await p.locator("#sb .scard", { hasText: name }).first().dblclick(); await p.waitForSelector(".uEd .sedstrip", { timeout: 60000 }); };
  const turn = async (p, k) => { await cell(p).focus(); for (let i = 0; i < k; i++) await p.keyboard.press("ArrowUp"); await p.waitForFunction((v) => document.querySelector('.sed [role=slider][aria-label="VINTAGE"]').getAttribute("aria-valuenow") === v, String(k)); await p.waitForTimeout(700); };
  for (const lang of ["en", "es"]) {
    const p = await page(`${BASE}?demo&fw=2.6&vint=1`, { lang, w: lang === "es" ? 390 : 0 }); await openU(p, "DEMO PAD"); assert.equal(await cell(p).count(), 1); assert.deepEqual(await cell(p).evaluate((e) => [e.getAttribute("aria-valuemin"), e.getAttribute("aria-valuemax"), e.getAttribute("aria-valuenow")]), ["0", "10", "0"]);
    await turn(p, 6); assert.equal(await p.evaluate(() => __lnpDemo.trk[0].p[96]), 6); assert.match(await p.locator(".uEd .sed").innerText(), /VINTAGE/); await shot(p, `vint-${lang}.png`);
    await p.locator(".uEd button.primary").first().click(); await p.waitForFunction(() => !document.querySelector(".uEd"), null, { timeout: 60000 }); await p.waitForTimeout(1500);
    assert.ok(await p.evaluate(() => { const o = __lnpDemo.objs.get(52); return ((o[4 + 18 + 42] << 24) >> 24) === -24 + 0; }), "PRIO 0 - 4 x 6"); await openU(p, "DEMO PAD"); assert.equal(await cell(p).getAttribute("aria-valuenow"), "6"); await p.close();
  }
  ok("turned, saved in USER in PRIO's byte, opened again; English, and Spanish on a phone");
  const o = await page(`${BASE}?demo&fw=2.6`); await openU(o, "DEMO PAD"); assert.equal(await cell(o).count(), 0); await o.close(); ok("a unit without it: no control");
  assert.deepEqual(errs, []); console.log(`vint page: ${n} OK`); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
