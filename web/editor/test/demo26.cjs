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
      for (const e of await sel.nth(0).evaluate((x) => [...x.options].map((o) => o.textContent))) {   // (QW-26-17: words in every help)
        await sel.nth(0).selectOption({ label: e }); await p.waitForTimeout(700); const l = await s.evaluate((x) => [...x.querySelectorAll("[aria-description]")].map((n) => n.getAttribute("aria-description")));
        assert.ok(l.length > 30, e); assert.deepEqual(l.filter((t) => /^help\.|\.sed\./.test(t)), [], e);
      }
      console.log("ok - helps of every engine"); await sel.nth(0).selectOption({ label: "J-DX7" }); await p.waitForTimeout(900);
      await p.locator(".uEd button", { hasText: "Save to U01" }).click(); await p.waitForTimeout(2500); assert.equal(await p.locator(".uEd").count(), 0, "saved");
      assert.ok(/J-DX7/.test(await p.locator("#sb .scard", { hasText: "DEMO PAD" }).innerText())); console.log("ok - saved in USER");
    }
    if (lang === "en") {                                       // (QW-26-13, -14) a bank's factory preset edited: the USER has that preset's values, 2.5's combos are J-FISA's
      const S = await import("../js/soundfile.js"), { SONG5 } = await import("../js/format.js"), { ENG26 } = await import("../js/mock26.js");
      const want = [[0, 13], [12, 0], [14, 2], [28, 15], [2, 15], ...Array.from({ length: 7 }, (_, i) => [7, 9 + i])];
      await p.evaluate(([w, F]) => { const o = globalThis.__lnpDemo.objs, b = o.get(41).slice(); w.forEach(([e, k], n) => { const q = F.place + n * F.PL; b.set([1, k, e, 255, 128, 0, 0], q); }); o.set(41, b); }, [want, SONG5]);
      await p.click("#bRead"); await p.waitForTimeout(1500);
      for (const [n, [e, k]] of want.entries()) {
        const [e2, k2] = e === 7 ? [29, k - 9] : [e, k], nm = ENG26[e2][1].split("|")[k2], row = p.locator("#main tr:visible").filter({ has: p.locator("button", { hasText: /^edit$/i }) }).nth(n);
        await p.click('#tabs button[data-tab="set"]'); await p.waitForTimeout(500);
        const t = await row.innerText(); assert.ok(t.toUpperCase().includes(nm) && t.includes(ENG26[e2][0]), `row ${n}: ${t}`);
        await row.locator("button", { hasText: /^edit$/i }).click(); await p.waitForSelector(".uEd .sed select.pre"); await p.waitForTimeout(500);
        assert.match(await p.locator(".uEd .sed select.pre").evaluate((x) => x.selectedOptions[0].textContent), /^Start from/, "no preset said as its own (QW-26-15)");
        assert.equal(await p.locator(".uEd .sed select.eng").evaluate((x) => x.selectedOptions[0].textContent), ENG26[e2][0]);
        await p.locator(".uEd button", { hasText: /^\s*discard/i }).first().click(); await p.waitForTimeout(500);
        const raw = await p.evaluate(() => [...globalThis.__lnpDemo.objs.get(52)]), u = S.recsFor({ nengines: 30 }, S.decodeUpBank3(Uint8Array.from(raw))).filter((r) => r && r.name === nm).pop();
        assert.ok(u, nm + " saved"); assert.equal(u.engine, e2); const own = ENG26[e2][3], v = ENG26[e2][4][k2], is = (i) => { const j = v.findIndex((x, q) => !(q & 1) && x === i); return j >= 0 ? v[j + 1] : own[i] ? own[i][3] : null; };
        for (let i = 64; i < 96; i++) if (is(i) != null && !(e2 === 9 && i > 71)) assert.equal(u.p[i], is(i), `${nm} ${i}`);
      }
      console.log("ok - 12 factory presets edited from a bank");
    }
    await p.close();
  }
  assert.deepEqual(errs, []); console.log("demo26: OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
