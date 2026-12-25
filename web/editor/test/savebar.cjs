// SPDX-License-Identifier: GPL-3.0-only
// (0.38.5) What is not on the unit yet is seen: the bar at the bottom of every tab, NOT SAVED on what changed, the button that writes it.
// Playwright with the demo. BASE: where the editor is served; SHOTS: a folder.
const { chromium } = require("playwright"), assert = require("node:assert/strict");
const BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const b = await chromium.launch(), errs = [];
  for (const [name, o] of [["pc", { viewport: { width: 1280, height: 800 } }], ["phone", { viewport: { width: 390, height: 780 }, hasTouch: true, isMobile: true }]]) for (const lang of ["en", "es"]) {
    const c = await b.newContext({ ...o, deviceScaleFactor: process.env.SHOTS ? 2 : 1 }), p = await c.newPage(), en = lang === "en", asked = []; await c.addInitScript((l) => localStorage.setItem("lnp-ed-lang", l), lang);
    p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => { asked.push(d.message()); d.accept(); });
    const shot = async (n) => { if (process.env.SHOTS) await p.screenshot({ path: `${process.env.SHOTS}/${name}-${lang}-${n}.png` }); };
    const tab = async (t) => { await p.locator(`#tabs button[data-tab="${t}"]`).click(); await p.waitForTimeout(120); }, bar = p.locator("#savebar"), bpm = p.locator("#song input[type=number]").first();
    const src = () => p.locator("#song .src").first().textContent(), text = async () => (await bar.locator(".what").textContent()).replace(/\s+/g, " ").trim();
    await p.goto(BASE + "?demo&fw=2.6"); await p.waitForTimeout(1500); await tab("set"); await p.waitForFunction(() => !document.querySelector("#bRead").disabled);
    assert.ok(!await bar.isVisible(), "nothing changed: no bar"); assert.equal(await src(), en ? "ON THE UNIT" : "EN EL EQUIPO"); assert.equal(await p.locator("#lists .chdot:visible").count(), 0);
    // one change: the bar, the top button, the bank's cards and its two rows say it while it is typed
    await p.locator("#lists .list li", { hasText: "CONVERSION" }).first().click(); await bpm.fill("117");
    assert.equal(await text(), en ? "1 change not saved to your FM-1: bank CONVERSION" : "1 cambio sin guardar en tu FM-1: banco CONVERSION"); assert.equal(await bar.locator("button:visible").textContent(), en ? "Save to FM-1" : "Guardar en el FM-1");
    assert.equal(await p.textContent("#bSend"), en ? "Save to FM-1 (1)" : "Guardar en el FM-1 (1)"); assert.equal(await p.textContent("#bSave"), en ? "Download file" : "Descargar archivo");
    assert.equal(await src(), en ? "NOT SAVED" : "SIN GUARDAR"); assert.equal(await p.locator("#lists .chdot:visible").count(), 2); assert.match(await p.locator("#lists ol.list li").first().locator(".meta").textContent(), /^117 /, "the row too, while it is typed"); await shot("1-one");
    // on every tab, one bar; the last thing of the page can be scrolled over it
    for (const t of ["sounds", "pedals", "device", "grooves", "kits", "patterns", "users", "backup", "community", "help", "set"]) {
      await tab(t); assert.ok(await bar.isVisible(), t); assert.equal(await p.locator(".savebar:visible, .ktbar:visible").count(), 1, t); assert.equal(await p.locator("#bBarUndo").isVisible(), false, t + ": Undo is for a kit's change");
      await p.waitForFunction(() => { scrollTo(0, 1e6); return document.querySelector("footer.foot").getBoundingClientRect().bottom <= document.querySelector("#savebar").getBoundingClientRect().top + 1; }, null, { timeout: 8000 }).catch(() => assert.fail(t + ": the footer is above the bar"));   // (a list may still be loading)
      assert.ok(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), t + ": no wider than the screen");
    }
    // a kit's change: its Undo is there, and gone with it
    await tab("kits"); await p.locator('[data-kk="k0"]').click(); await p.locator('[data-kk="0.tune.up"]').evaluate((e) => e.click()); assert.ok(await p.locator("#bBarUndo").isVisible()); assert.match(await text(), /: \S+ CONVERSION, kit K1 /i); await shot("2-kits"); await p.locator("#bBarUndo").click(); assert.ok(!await p.locator("#bBarUndo").isVisible()); await tab("set");
    // the sound editor has its own Save: no bar there, and it is back after it
    const n1 = await text(); await p.waitForFunction(() => !document.querySelector("#bSend").disabled); await p.locator("#song button", { hasText: en ? /^Edit$/ : /^Editar$/ }).first().click(); await p.waitForSelector("body.editing .sedhead", { timeout: 15000 }); await p.waitForTimeout(500);
    assert.ok(!await bar.isVisible(), "a sound open: no bar over its Save"); assert.equal(await p.evaluate(() => getComputedStyle(document.documentElement).getPropertyValue("--bar-h").trim()), "0px"); assert.ok(!await p.isVisible("#bSend"), "one Save while a sound is open"); await shot("3-sound");
    await p.locator(".sedhead button.primary").first().click(); await p.waitForFunction(() => !document.body.classList.contains("editing"), null, { timeout: 15000 }); await p.waitForTimeout(300); await tab("set"); assert.ok(await bar.isVisible(), "closed: the bar is back"); assert.ok((await text()).startsWith(n1.slice(0, 1)));
    // several: the first three by name and how many more; a notice stands over the bar
    const rows = p.locator("#lists > section").nth(1).locator("li:not(.empty)"); for (let i = 0; i < await rows.count(); i++) { await rows.nth(i).click(); await bpm.fill(String(90 + i)); await bpm.press("Tab"); }
    await bpm.press("Tab"); assert.match(await text(), en ? /^\d+ changes not saved to your FM-1: bank \S.*, bank \S.*, bank \S.* \+\d+$/ : /^\d+ cambios sin guardar en tu FM-1: banco \S.*, banco \S.*, banco \S.* \+\d+$/); await shot("4-many");
    // a field typed and Save clicked at once: the click is not lost; saved: said, no bar, nothing marked
    await bpm.fill("133"); await p.locator("#bBarSave").click(); assert.deepEqual(await p.$eval("#bBarSave", (e) => [e.disabled, e.textContent]), [true, en ? "Saving..." : "Guardando..."]); await p.waitForTimeout(2500);
    assert.equal(await p.textContent("#msg"), en ? "Saved to your FM-1." : "Guardado en tu FM-1."); assert.ok(!await bar.isVisible()); assert.equal(await src(), en ? "ON THE UNIT" : "EN EL EQUIPO"); assert.equal(await p.locator("#lists .chdot:visible").count(), 0); assert.ok(await p.isDisabled("#bSend")); await shot("5-saved");
    // the order alone, and a notice over the bar
    await p.locator("#lists ol.list li").nth(0).locator(".ctl button").nth(1).evaluate((e) => e.click());
    assert.match(await text(), en ? /^1 change .*: bank order$/ : /^1 cambio .*: orden de bancos$/); assert.equal(await p.locator("#lists .src").first().textContent(), en ? "NOT SAVED" : "SIN GUARDAR");
    await p.waitForTimeout(100); if (await p.isVisible("#msg")) { const [m, s] = [await p.locator("#msg").boundingBox(), await bar.boundingBox()]; assert.ok(m.y + m.height <= s.y, "the notice is over the bar"); } else assert.fail("no notice to look at"); await shot("6-notice");
    // a row dragged down to one the bar covers: the bar lets it through, and is back after it
    if (name === "pc") {
      const L = p.locator("#lists ol.list li"), [A, S] = [await L.nth(3).boundingBox(), await bar.boundingBox()], nm = await L.nth(3).locator(".nm").textContent(), x = A.x + 60, y0 = A.y + 12, y1 = S.y + 12;
      await p.mouse.move(x, y0); await p.mouse.down(); for (let i = 1; i <= 20; i++) await p.mouse.move(x, y0 + (y1 - y0) * i / 20); await p.waitForTimeout(150); assert.equal(await bar.evaluate((e) => e.className), "savebar thru"); await p.mouse.up(); await p.waitForTimeout(300);
      assert.notEqual(await L.nth(3).locator(".nm").textContent(), nm, "dropped under the bar: moved"); assert.equal(await bar.evaluate((e) => e.className), "savebar");
    }
    // no unit: the bar offers to connect; what changed stays, and says so on the unit's name being unknown
    const n0 = asked.length; await p.locator("#bOff").click(); await p.waitForTimeout(400); assert.equal(asked.length, n0 + 1, "Disconnect asks"); assert.equal(await text(), en ? "Connect your device to save: bank order" : "Conecta tu equipo para guardar: orden de bancos"); assert.equal(await bar.locator("button:visible").textContent(), en ? "Connect" : "Conectar"); await shot("7-none");
    await c.close();
  }
  // changed while the unit is still being read: the button says so, and goes on by itself
  { const q = await b.newPage(); q.on("pageerror", (e) => errs.push(e.message)); await q.goto(BASE + "?demo&fw=2.6"); await q.waitForFunction(() => document.querySelector("#song input[type=number]")); await q.locator("#song input[type=number]").first().fill("118");
    await q.waitForFunction(() => { const e = document.querySelector("#bBarSave"); return e.disabled && e.textContent === "Reading..."; }, null, { timeout: 5000 }); if (process.env.SHOTS) await q.screenshot({ path: process.env.SHOTS + "/pc-en-8-reading.png" }); await q.waitForFunction(() => { const e = document.querySelector("#bBarSave"); return !e.disabled && e.textContent === "Save to FM-1"; }, null, { timeout: 15000 }); await q.close(); }
  // a file with two banks less than the unit (QA E385-1..3): it is not lost by connecting, and Save asks before it erases them, by name
  for (const lang of ["en", "es"]) {
    const c = await b.newContext({ viewport: { width: 1280, height: 800 } }), en = lang === "en"; await c.addInitScript((l) => localStorage.setItem("lnp-ed-lang", l), lang);
    const q = await c.newPage(), asked = [], yes = []; q.on("pageerror", (e) => errs.push(e.message)); q.on("dialog", (d) => { asked.push(d.message()); (yes.length ? yes.shift() : true) ? d.accept() : d.dismiss(); });
    const ready = () => q.waitForFunction(() => !document.querySelector("#bRead").disabled), row = (n) => q.locator("#lists ol.list li", { hasText: n }).first(), erase = async (n) => { await row(n).click(); await q.locator("#song button.danger").first().click(); };
    const said = () => q.textContent("#msg"), used = () => q.locator("#lists > section").nth(1).locator("li:not(.empty)").count(), what = async () => (await q.textContent("#savebar .what")).trim();
    await q.goto(BASE + "?demo&fw=2.6"); await q.waitForTimeout(1500); await ready(); await erase("CONVERSION"); await erase("PARABIEN"); assert.equal(await used(), 14);
    const [dl] = await Promise.all([q.waitForEvent("download"), q.click("#bSave")]), file = await dl.path();
    // erased here by hand: each was asked then, Save does not ask again
    let n = asked.length; assert.equal(n, 2); await q.click("#bBarSave"); await q.waitForFunction(() => /^(Saved|Guardado)/.test(document.querySelector("#msg").textContent)); assert.equal(asked.length, n);
    // the file with no unit: the bar offers to connect; leaving with it edited asks
    await q.goto(BASE); await q.waitForTimeout(500); await q.setInputFiles("#fOpen", { name: "a.json", mimeType: "application/json", buffer: require("fs").readFileSync(file) }); await q.waitForTimeout(400);
    assert.equal(await what(), en ? "Connect your device to save: the file you opened" : "Conecta tu equipo para guardar: el archivo que abriste"); if (process.env.SHOTS && en) await q.screenshot({ path: process.env.SHOTS + "/pc-en-9-file.png" });
    n = asked.length; yes.push(false); await q.click("#bDemo"); await q.waitForTimeout(1500); await ready(); assert.equal(asked.length, n + 1); assert.match(asked.at(-1), en ? /^You have a file open/ : /^Tienes un archivo abierto/); assert.equal(await used(), 14, "kept: the file's");
    yes.push(false); await q.click("#bBarSave"); await q.waitForTimeout(500); assert.match(asked.at(-1), en ? /^Saving erases from the FM-1 .*: bank CONVERSION, bank PARABIEN\./ : /^Al guardar se borra del FM-1 .*: banco CONVERSION, banco PARABIEN\./); assert.equal(await said(), en ? "Nothing was saved." : "No se guardó nada."); assert.ok(await q.isVisible("#savebar"));
    n = asked.length; await q.click("#bBarSave"); await q.waitForFunction(() => /^(Saved|Guardado)/.test(document.querySelector("#msg").textContent)); assert.equal(asked.length, n + 1, "asked once"); assert.equal(await used(), 14); assert.ok(!await q.isVisible("#savebar"));
    await c.close();
  }
  // leaving the page with changes and no unit asks too
  { const q = await b.newPage(), kinds = []; q.on("dialog", (d) => { kinds.push(d.type()); d.accept(); }); await q.goto(BASE + "?demo&fw=2.6"); await q.waitForTimeout(1500); await q.waitForFunction(() => !document.querySelector("#bRead").disabled); await q.locator("#song input[type=number]").first().click(); await q.locator("#song input[type=number]").first().fill("99"); await q.locator("#bOff").click(); await q.waitForTimeout(300); kinds.length = 0; await q.reload(); assert.deepEqual(kinds, ["beforeunload"]); await q.close(); }
  // an SMK: by its name
  const p = await b.newPage(); await p.goto(BASE + "?demo&fw=2.6&board=1"); await p.waitForTimeout(1500); await p.waitForFunction(() => !document.querySelector("#bRead").disabled); await p.locator("#song input[type=number]").first().fill("99"); assert.match(await p.textContent("#savebar"), /not saved to your SMK-37:.*Save to SMK-37/s); assert.equal(await p.textContent("#bSend"), "Save to SMK-37 (1)");
  assert.deepEqual(errs, []); await b.close(); console.log("savebar OK");
})().catch((e) => { console.error(e.message.slice(0, 900), e.stack.split("\n").filter((x) => /savebar/.test(x)).join()); process.exit(1); });
