// SPDX-License-Identifier: GPL-3.0-only
// The demo of 2.6 (?demo&fw=2.6, js/mock26.js): the engines and presets of its firmware, each engine opened, edited and saved in USER.
//   NODE_PATH=$(npm root -g) BASE=http://localhost:8766/editor/ node demo26.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict");
const BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const b = await chromium.launch(), errs = [];
  for (const lang of ["en", "es"]) {
    const p = await (await b.newContext({ viewport: { width: 1360, height: 1000 } })).newPage();
    await p.addInitScript((l) => { try { localStorage.setItem("lnp-ed-lang", l); } catch {} }, lang);
    p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
    await p.goto(BASE + "?demo&fw=2.6"); await p.waitForFunction(() => globalThis.__lnpDemo && !document.querySelector("#msg.wait")); await p.waitForTimeout(800);
    await p.click('#tabs button[data-tab="sounds"]'); await p.waitForSelector("#sb .scard");
    const offered = await p.locator("#sb select").evaluateAll((l) => l.map((s) => [...s.options].map((o) => o.textContent)).find((o) => o.includes("J-MINI")) || []);
    for (const n of ["J-MINI", "J-PRO", "J-106", "J-CZ1", "J-C80", "J-DX7", "J-8", "J-OBX", "J-B3", "J-FISA"]) assert.ok(offered.includes(n), n);
    for (const n of ["LADDER", "POLYMOD", "DCO", "PHASE", "BLADE", "FM6", "WHEEL", "-"]) assert.ok(!offered.includes(n), n);
    const all = await p.locator("#sb").innerText(); assert.ok(/ARENA BRS|THICK BASS|808 BOOM/.test(all)); assert.ok(!/FAT BRASS|HOUSE CHRD|EPIC CHORD/.test(all), "an unlisted one is offered");
    console.log("ok -", lang, "engines and presets");
    if (lang === "en") {                                       // (DEMO PAD, a USER of the demo: turned into each of these, looked at, one saved)
      await p.locator("#sb .scard", { hasText: "DEMO PAD" }).dblclick(); await p.waitForSelector(".uEd .sed"); await p.waitForTimeout(800);
      const s = p.locator(".uEd .sed"), sel = s.locator("select.chipsel");
      for (const [e, n, has] of [["J-OBX", "UNI LEAD", "DRIFT"], ["J-8", "VELVET PAD", "ESRC"], ["J-FISA", "TEX MEX", "PERC"], ["J-CZ1", "WIRE KEYS", "WAVE2"], ["J-DX7", "CRYSTAL EP", "OPERATORS"]]) {
        await sel.nth(0).selectOption({ label: e }); await p.waitForTimeout(900); await sel.nth(1).selectOption({ label: n }); await p.waitForTimeout(900);
        const t = await s.innerText(); assert.ok(t.includes(has), n + ": " + has); assert.ok(!/NaN|undefined/.test(t), n);
        console.log("ok -", e, n);
      }
      await p.locator(".uEd button", { hasText: "Save to U01" }).click(); await p.waitForTimeout(2500); assert.equal(await p.locator(".uEd").count(), 0, "saved");
      assert.ok(/J-DX7/.test(await p.locator("#sb .scard", { hasText: "DEMO PAD" }).innerText())); console.log("ok - saved in USER");
    }
    await p.close();
  }
  assert.deepEqual(errs, []); console.log("demo26: OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
