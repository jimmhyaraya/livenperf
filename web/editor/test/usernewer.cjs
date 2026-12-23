// SPDX-License-Identifier: GPL-3.0-only
// The Library with a USER preset of a newer firmware (usernewer.mjs): listed, its place not free, not opened or exported, copied whole.
// NODE_PATH=$(npm root -g) BASE=http://localhost:PORT/editor/ node test/usernewer.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const b = await chromium.launch(), errs = [];
  for (const lang of ["en", "es"]) {
    const p = await b.newPage({ viewport: { width: 1400, height: 900 } }); p.on("pageerror", (e) => errs.push(e.message)); let files = 0, yes = true; const asked = []; p.on("dialog", (d) => { asked.push(d.message()); yes ? d.accept() : d.dismiss(); }); p.on("download", () => files++);
    await p.goto(BASE + "?demo&fw=2.5"); await p.waitForTimeout(1800); if (lang === "es") await p.click("#bLang");
    const rec = (k) => p.evaluate((k) => [...window.__lnpDemo.objs.get(52).slice(4 + k * 90, 94 + k * 90)], k);
    await p.evaluate(() => { const o = window.__lnpDemo.objs, d = Uint8Array.from(o.get(52)); d.copyWithin(94, 4, 94); d[94 + 2] = 27; d[94 + 16] |= 0x80; [..."JOTA OCHO"].forEach((c, i) => { d[98 + i] = c.charCodeAt(0); }); for (let i = 9; i < 12; i++) d[98 + i] = 0; o.set(52, d); });
    const was = await rec(1); await p.click("#bRead"); await p.waitForTimeout(1500); await p.click('#tabs button[data-tab="sounds"]'); await p.waitForTimeout(1200); await p.locator('#sb button').filter({ hasText: /^(Read again|Leer de nuevo)/i }).first().click(); await p.waitForTimeout(1500);
    const said = () => p.textContent("#msg"), re = lang === "es" ? /JOTA OCHO se guardó con un firmware más nuevo/ : /JOTA OCHO was saved by a newer firmware/;
    const card = p.locator("#sb .scard", { hasText: "JOTA OCHO" }).first(); assert.equal(await card.count(), 1, "listed"); assert.doesNotMatch(await card.textContent(), /undefined/);
    await card.click(); const act = p.locator("#sb .sbact"), btn = (re) => act.locator("button").filter({ hasText: re }).first();
    await btn(/^(Edit|Editar)/).click(); await p.waitForTimeout(300); assert.match(await said(), re, "not opened");
    await btn(/^(Export|Exportar)/).click(); await p.waitForTimeout(400); assert.match(await said(), re, "not exported"); assert.equal(files, 0);
    // a 2.5 with it (the unit gone back from a newer firmware) refuses the bank: asked, no = nothing changed, yes = without it
    const all = () => p.evaluate(() => [...window.__lnpDemo.objs.get(52)].join()), before = await all(); yes = false; await btn(/^(Duplicate|Duplicar)/).click(); await p.waitForTimeout(1800);
    assert.match(asked.at(-1), /U02 JOTA OCHO/); assert.equal(await all(), before); assert.match(await said(), /Nothing changed|No se cambió nada/);
    yes = true; await p.locator("#sb .scard", { hasText: "DEMO PAD" }).first().click(); await btn(/^(Duplicate|Duplicar)/).click(); await p.waitForTimeout(1800); assert.ok((await rec(1)).every((x) => !x), "erased, as said");
    await p.close();
  }
  assert.deepEqual(errs, []); console.log("usernewer (page): OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
