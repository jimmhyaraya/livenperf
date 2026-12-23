// SPDX-License-Identifier: GPL-3.0-only
// The Device tab's Language card (2.5) in the page, the demo.   NODE_PATH=$(npm root -g) BASE=http://localhost:PORT/editor/ [SHOTS=dir] node test/langcard.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), path = require("node:path");
const BASE = process.env.BASE || "http://localhost:8766/editor/", SHOTS = process.env.SHOTS;
(async () => {
  const b = await chromium.launch(), errs = [];
  try {
    const open = async (q, w = 1360) => { const p = await b.newPage({ viewport: { width: w, height: 900 } }); p.on("pageerror", (e) => errs.push(e.message)); await p.goto(BASE + q); await p.waitForTimeout(1800); await p.click('#tabs button[data-tab="device"]'); await p.waitForTimeout(700); return p; };
    const said = (p, re) => p.waitForFunction((s) => new RegExp(s).test(document.querySelector("#msg").textContent), re, { timeout: 60000 });
    let p = await open("?demo&fw=2.4"); assert.equal(await p.locator("#langcard").count(), 0, "a 2.4: no card"); await p.close();
    p = await open("?demo&fw=2.5"); const card = p.locator("#langcard"), has = async (re) => assert.match(await card.innerText(), re);
    await has(/press GLO and turn SELECT/); const q = await open("?demo&fw=2.5&board=1"); assert.match(await q.locator("#langcard").innerText(), /press GLOBE and turn K2/, "the SMK-37's own names"); await q.close();
    await has(/English only/i); assert.equal(await card.locator("option").count(), 6);
    await card.locator("select").selectOption("ru"); await has(/no native speaker/i); if (SHOTS) await card.screenshot({ path: path.join(SHOTS, "lang-ru.png") });
    await card.locator("select").selectOption("fr"); await has(/no native speaker/i);
    if (SHOTS) await card.screenshot({ path: path.join(SHOTS, "lang-1.png") });
    await card.locator("button.primary").click(); await said(p, "Français is on the unit"); await has(/It shows Français/i);
    // another: asked first; no is no
    await card.locator("select").selectOption("es"); assert.doesNotMatch(await card.innerText(), /no native speaker/i);
    await card.locator("button.primary").click(); const d = p.locator("dialog.ktdlg"); await d.waitFor(); assert.match(await d.innerText(), /Replace Français\?[^]*Español takes its place/i);
    if (SHOTS) await p.screenshot({ path: path.join(SHOTS, "lang-2.png") });
    await d.locator("button").first().click(); await has(/It shows Français/i);
    await card.locator("button.primary").click(); await d.locator("button.kill").click(); await said(p, "Español is on the unit");
    // a damaged file: said, nothing sent
    await card.locator("input[type=file]").setInputFiles({ name: "bad.lnplang", mimeType: "application/octet-stream", buffer: Buffer.alloc(5000) }); await said(p, "not a language file"); await has(/It shows Español/i);
    // one of the person's own
    await card.locator("input[type=file]").setInputFiles(path.join(__dirname, "../lang/it.lnplang")); await has(/Italiano|From a file/i); assert.match(await card.locator("select").evaluate((e) => e.selectedOptions[0].textContent), /it\.lnplang/);
    // it was not a change of the set: Send has nothing to send
    assert.doesNotMatch(await p.textContent("#bSend"), /change/i);
    await p.click("#bLang"); await has(/IDIOMA/i); await has(/Se muestra Español/i); if (SHOTS) await card.screenshot({ path: path.join(SHOTS, "lang-3-es.png") });
    await card.locator("button.danger").click(); await d.locator("button.kill").click(); await said(p, "Quitado"); await has(/solo inglés/i);
    // (QW-25-11) English chosen on the unit meanwhile: seen when the tab is opened again
    const g = await open("?demo&fw=2.5"), gc = g.locator("#langcard"); await gc.locator("button.primary").click(); await said(g, "is on the unit"); assert.match(await gc.innerText(), /It shows (?!English)/i);
    await g.evaluate(() => { window.__lnpDemo.lang.on = false; }); await g.click('#tabs button[data-tab="kits"]'); await g.click('#tabs button[data-tab="device"]'); await g.waitForFunction(() => /It shows English/i.test(document.querySelector("#langcard").innerText), null, { timeout: 8000 }); assert.match(await gc.locator("button.danger").innerText(), /Remove/i); await g.close();
    // each version its own files; a unit updated from 2.5 to 2.5.1 with the language of before: said, and the new file is the one sent
    const v = await open("?demo&fw=2.5"), vc = v.locator("#langcard"), used = () => v.evaluate(() => { const L = window.__lnpDemo.lang; return new DataView(L.file.buffer, L.file.byteOffset).getUint32(60, true) === L.texts; }), again = async () => { await v.click('#tabs button[data-tab="kits"]'); await v.click('#tabs button[data-tab="device"]'); await v.waitForTimeout(500); };
    await vc.locator("select").selectOption("es"); await vc.locator("button.primary").click(); await said(v, "Español is on the unit"); assert.ok(await used());
    const before = await vc.innerText(); await v.evaluate(() => { window.__lnpDemo.lang.texts = 0xB0E1C27A; }); await again(); const after = await vc.innerText(); assert.notEqual(after, before); console.log("     updated unit: " + after.replace(/\s+/g, " ").slice(0, 420));
    await vc.locator("select").selectOption("es"); await vc.locator("button.primary").click(); const vd = v.locator("dialog.ktdlg button.kill"); await v.waitForTimeout(300); if (await vd.count()) await vd.click(); await v.waitForFunction(() => { const L = window.__lnpDemo.lang; return L.file && new DataView(L.file.buffer, L.file.byteOffset).getUint32(60, true) === 0xB0E1C27A; }, null, { timeout: 60000 }); assert.ok(await used()); await v.close();
    // (QW-25-6, -7) the unit slow to answer: said and the button off at once; closing the page meanwhile asks
    const w = await open("?demo&fw=2.5"); await w.evaluate(() => { const f = window.__lnpDemo, s = f.send; f.send = (d) => setTimeout(() => s.call(f, d), 60); }); w.click("#bRead").catch(() => {}); await w.waitForTimeout(50);
    const leave = () => w.evaluate(() => !window.dispatchEvent(new Event("beforeunload", { cancelable: true }))), wc = w.locator("#langcard"); await w.waitForFunction(() => { const x = document.querySelector("#langcard button.primary"); return x && !x.disabled && !document.querySelector("#bRead").disabled; }, null, { timeout: 60000 }); assert.equal(await leave(), false);
    await wc.locator("button.primary").click(); await said(w, "Sending the language"); assert.ok(await wc.locator("button.primary").isDisabled()); assert.equal(await leave(), true);
    await said(w, "is on the unit"); await w.waitForTimeout(300); assert.equal(await leave(), false); assert.ok(await wc.locator("button.primary").isEnabled()); await w.close();
    const m = await open("?demo&fw=2.5", 320); assert.ok(await m.evaluate(() => document.documentElement.scrollWidth <= 320), "320 px: no sideways scroll");
    if (SHOTS) await m.locator("#langcard").screenshot({ path: path.join(SHOTS, "lang-4-320.png") });
    assert.deepEqual(errs, []); console.log("langcard: OK");
  } finally { await b.close(); }
})().catch((e) => { console.error(e); process.exit(1); });
