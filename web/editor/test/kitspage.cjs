// SPDX-License-Identifier: GPL-3.0-only
// The user drum kits' page (js/kitspage.js), Playwright with the demo (?demo&fw=2.5). BASE: where docs/ is served; SHOTS: a folder.
const { chromium } = require("playwright"), assert = require("node:assert/strict");
const BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const b = await chromium.launch(), errs = [], native = [];
  const open = async (q = "?demo&fw=2.5", o = {}) => { const p = await b.newPage({ viewport: { width: 1360, height: 900 }, ...o }); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => { native.push(d.message()); d.accept(); }); await p.goto(BASE + q); await p.waitForTimeout(1500); await p.click('#tabs button[data-tab="kits"]'); return p; };
  const K = (p, k) => p.locator(`[data-kk="${k}"]`), dlg = (p) => p.locator("dialog.ktdlg"), msg = (p) => p.textContent("#msg"), shot = async (p, n) => { if (process.env.SHOTS) await p.screenshot({ path: `${process.env.SHOTS}/${n}.png`, fullPage: true }); };
  const kits = (p) => p.evaluate(() => { const d = window.__lnpDemo.objs.get(100); return Array.from({ length: 16 }, (_, i) => (d.length && d[8 + i * 60] === 0xA5 ? String.fromCharCode(...d.slice(12 + i * 60, 20 + i * 60)).replace(/\0/g, "") : null)); });
  const bank = (p, i) => p.evaluate((i) => { const d = window.__lnpDemo.objs.get(41), o = i * (3836 / 14); return [d[o + 208], d[o + 199], d[o + 200]]; }, i);
  const writes = (p) => p.evaluate(() => window.__lnpDemo.order.slice());
  let p = await open(); await p.evaluate(() => { window.__lnpDemo.order.length = 0; });
  // the list, who uses each kit, an own tuning said
  assert.equal(await p.locator("#kits button.k").count(), 16); assert.match(await K(p, "k0").textContent(), /K1BOOMY1 bank/i); assert.match(await K(p, "k2").textContent(), /K3909MIX1 bank/i);
  await K(p, "k2").click(); assert.match(await p.textContent(".used"), /Used in 1 bank: CONVERSION.*also adds its own TUNE and DECAY/i); assert.ok(!await p.isVisible(".savebar")); await shot(p, "1-list");
  // a value stepped by mouse and keyboard is one step of the undo; the focus stays; the drum, the kit, the list and the bar say it
  for (let i = 0; i < 3; i++) await K(p, "0.tune.up").click(); await p.keyboard.press("ArrowUp"); assert.equal(await p.evaluate(() => document.activeElement.dataset.kk), "0.tune.up");
  assert.equal(await p.locator("table.dr tbody tr").first().locator("output").first().textContent(), "+4");
  assert.equal(await p.locator("table.dr .ktdot").count(), 1); assert.match(await p.textContent(".card.edit .pill"), /not saved/i); assert.equal(await K(p, "k2").locator(".ktdot").count(), 1); assert.match(await p.textContent(".savebar"), /1 change not saved to your FM-1: kit K3 909MIX/i);
  await K(p, "from.2").selectOption({ label: "808" }); await K(p, "undo").click(); assert.equal(await K(p, "from.2").evaluate((e) => e.selectedOptions[0].textContent), "909"); assert.equal(await p.locator("table.dr output").first().textContent(), "+4");
  await K(p, "undo").click(); assert.equal(await p.locator("table.dr output").first().textContent(), "0"); assert.ok(!await p.isVisible(".savebar"));
  // up to the limit: the button goes off and the keyboard passes to the other one
  await K(p, "0.level.up").focus(); for (let i = 0; i < 8; i++) await p.keyboard.press("ArrowUp"); assert.equal(await p.locator("table.dr tbody tr").first().locator("output").nth(2).textContent(), "+6 dB"); assert.equal(await p.evaluate(() => document.activeElement.dataset.kk), "0.level.dn");
  // a name typed: capitals, 8 letters, the field keeps the cursor
  await K(p, "name").click(); await p.keyboard.press("Control+A"); await p.keyboard.type("mi kit añ99"); assert.equal(await K(p, "name").inputValue(), "MI KIT A"); assert.match(await p.textContent(".card.edit h2"), /K3 MI KIT A/); assert.match(await K(p, "k2").textContent(), /MI KIT A/);
  // copied, made, replaced: Cancel has the focus
  await K(p, "dup").click(); assert.match(await msg(p), /K2 MI KIT A made/); await K(p, "new").click(); assert.match(await dlg(p).textContent(), /Copy to K4/); assert.equal(await dlg(p).locator(".pick").first().locator("button").count(), 18); await shot(p, "2-pick");
  await dlg(p).locator('.pick button:text-is("JAZZ")').click(); await p.waitForTimeout(150); assert.match(await K(p, "k3").textContent(), /JAZZnot used/i);
  await K(p, "k0").click(); await K(p, "repl").click(); await dlg(p).locator('.pick button:text-is("808")').click(); await dlg(p).filter({ hasText: "hear the change" }).waitFor(); assert.match(await dlg(p).textContent(), /Replace K1 BOOMY\?.*808.*hear the change.*HUIR DE HORA/i); assert.equal(await p.evaluate(() => document.activeElement.textContent), "Cancel"); await shot(p, "3-replace");
  await p.keyboard.press("Escape"); await p.waitForTimeout(150); assert.match(await K(p, "k0").textContent(), /BOOMY/); assert.equal(await dlg(p).count(), 0);
  // emptied: its bank goes back; the place is not offered; undone with its bank
  await K(p, "kill").click(); assert.match(await dlg(p).textContent(), /Empty K1 BOOMY\?.*go back to DRILL:.*HUIR DE HORA/i); await dlg(p).locator("button.kill").click(); await p.waitForTimeout(150);
  assert.match(await p.textContent(".card.edit"), /This place is free.*Save to FM-1 first/i); assert.equal(await K(p, "here").count(), 0);
  await K(p, "undoK").click(); assert.match(await dlg(p).textContent(), /go back to it:.*HUIR DE HORA/i); await dlg(p).locator("button.kill").click(); await p.waitForTimeout(150); assert.match(await K(p, "k0").textContent(), /BOOMY1 bank/i);
  await K(p, "kill").click(); await dlg(p).locator("button.kill").click(); await p.waitForTimeout(150); assert.match(await p.textContent(".savebar"), /5 changes not saved/i);
  // Send: SHOW and playing stop it with the reason; then one question with the kits and the banks; cancelled, nothing goes
  for (const [k, re] of [["show", /in SHOW/], ["playing", /is playing/]]) { await p.evaluate((k) => { window.__lnpDemo[k] = true; }, k); await p.locator("#bBarSave").click(); await p.waitForTimeout(400); assert.match(await msg(p), re); assert.equal(await dlg(p).count(), 0); await p.evaluate((k) => { window.__lnpDemo[k] = false; }, k); }
  await p.locator("#bBarSave").click(); await dlg(p).waitFor(); let t = await dlg(p).textContent(); await shot(p, "4-send");
  assert.match(t, /K1 BOOMY: emptied.*K2 MI KIT A: new.*K3 MI KIT A: edited, 1 bank.*K4 JAZZ: new.*HUIR DE HORA: drums on DRILL/i); assert.doesNotMatch(t, /changed since/);
  await dlg(p).locator('button:text-is("Cancel")').click(); await p.waitForTimeout(300); assert.deepEqual(await writes(p), []); assert.match(await p.textContent(".savebar"), /5 changes/);
  await p.locator("#bBarSave").click(); await dlg(p).locator('button:text-is("Save")').click(); await p.waitForTimeout(2500); assert.match(await msg(p), /^Saved to your/); assert.ok(!await p.isVisible(".savebar"));
  assert.deepEqual((await kits(p)).slice(0, 4), [null, "MI KIT A", "MI KIT A", "JAZZ"]); assert.equal((await bank(p, 1))[0], 11); const w = await writes(p); assert.equal(w[0], 100); assert.equal(w.at(-1), 100); assert.deepEqual(native, []);
  // a bank erased and not sent, with a kit of its own emptied, changed or a new one made: said as erased, by its name, and all of it goes (Elite, 2026-12-22)
  for (const [n, lang] of [["kill", "en"], ["edit", "en"], ["new", "en"], ["undo", "en"], ["kill", "es"]]) {
    const q = await open(); if (lang === "es") await q.click("#bLang");
    await q.click('#tabs button[data-tab="set"]'); await q.locator("li span.nm").filter({ hasText: "HUIR DE HORA" }).first().click(); await q.locator("#song button.danger").filter({ hasText: /^(Erase|Borrar)$/ }).first().click(); await q.click('#tabs button[data-tab="kits"]');
    await K(q, "k0").click(); assert.match(await K(q, "k0").textContent(), /not used|sin uso/i);
    if (n === "kill" || n === "undo") { await K(q, "kill").click(); await dlg(q).locator("button.kill").click(); await q.waitForTimeout(150); }
    if (n === "undo") { await K(q, "undoK").click(); await dlg(q).locator("button.kill").click(); await q.waitForTimeout(150); await K(q, "0.tune.up").click(); }
    if (n === "edit") await K(q, "0.tune.up").click();
    if (n === "new") await K(q, "dup").click();
    await q.locator("#bBarSave").click(); await dlg(q).waitFor(); const x = await dlg(q).textContent(); assert.match(x, lang === "es" ? /HUIR DE HORA: borrado/i : /HUIR DE HORA: erased/i, n + ": " + x);
    await dlg(q).locator("button.primary").click(); await q.waitForFunction(() => /^(Saved|Guardado)/.test(document.querySelector("#msg").textContent), null, { timeout: 15000 });
    assert.deepEqual([await q.evaluate(() => window.__lnpDemo.objs.get(41)[3836 / 14]), (await kits(q))[0]], [0, n === "kill" ? null : "BOOMY"], n); assert.ok(!await q.isVisible(".savebar")); await q.close();
  }
  native.length = 0;
  // the unit changed since the read: that first, in the same question
  await K(p, "k3").click(); await K(p, "5.decay.dn").click(); await p.evaluate(() => { const o = window.__lnpDemo.objs, d = Uint8Array.from(o.get(100)); d[8 + 3 * 60 + 4] = 88; o.set(100, d); });
  await p.locator("#bBarSave").click(); await dlg(p).waitFor(); t = await dlg(p).textContent(); assert.ok(t.indexOf("The unit changed") < t.indexOf("K4 JAZZ") && t.indexOf("The unit changed") > 0, t); await shot(p, "5-moved");
  await dlg(p).locator('button:text-is("Read again")').click(); await p.waitForTimeout(1500); assert.match(await K(p, "k3").textContent(), /XAZZ/); assert.ok(!await p.isVisible(".savebar")); assert.deepEqual(native, []);
  // a kit with no name is not sent
  await K(p, "name").fill(""); await p.locator("#bBarSave").click(); await p.waitForTimeout(500); assert.match(await msg(p), /K4: the kit needs a name/);
  // a hidden kit in use is shown apart
  await K(p, "undo").click(); await p.evaluate(() => { const o = window.__lnpDemo.objs, d = Uint8Array.from(o.get(100)); d[8 + 3 * 60 + 12] = 29; o.set(100, d); }); await p.click("#bRead"); await p.waitForTimeout(1500); await K(p, "k3").click();
  assert.equal(await K(p, "from.0").evaluate((e) => e.selectedOptions[0].textContent + "|" + e.selectedOptions[0].parentElement.label), "HYPER|Not listed on the unit");
  // no 2.5 emulator: the buttons to hear go, the page says when it is heard
  await p.route("**/emu/livenperf.wasm", (r) => r.abort()); await K(p, "hear.0").click(); await p.waitForTimeout(600); assert.equal(await p.locator("table.dr button.hear").count(), 0); assert.match(await p.textContent(".hearp"), /after saving/);
  // Spanish; every word there
  await p.click("#bLang"); assert.match(await p.textContent("main"), /Kits de usuario 4\/16|Kits de usuario 3\/16/i); assert.doesNotMatch(await p.textContent("main"), /\bkt[A-Z]|undefined|\{\w+\}/); await shot(p, "6-es");
  // 16 full
  p = await open(); for (let i = 0; i < 14; i++) await K(p, "dup").click(); assert.match(await K(p, "new").textContent(), /16 kits full/i); assert.ok(await K(p, "new").isDisabled() && await K(p, "dup").isDisabled());
  // a name being typed while the page is drawn again: its letters, the space at its end and the cursor stay
  p = await open(); await K(p, "k2").click(); await K(p, "name").fill("AB "); const caret = () => p.evaluate(() => { const e = document.activeElement; return [e.dataset.kk, e.value, e.selectionStart]; });
  await K(p, "name").evaluate((e) => { e.setSelectionRange(1, 1); document.getElementById("bLang").click(); }); assert.deepEqual(await caret(), ["name", "AB ", 1]); await p.evaluate(() => document.getElementById("bLang").click());
  // (QW-25-1, -5) a kit emptied here, a bank put on it on the unit: said by name; Cancel leaves the undo as it was
  p = await open(); await K(p, "k2").click(); await K(p, "dup").click(); await p.locator("#bBarSave").click(); await dlg(p).locator('button:text-is("Save")').click(); await p.waitForFunction(() => !document.querySelector(".savebar:not([hidden])")); await p.waitForTimeout(400);
  await K(p, "k1").click(); await K(p, "kill").click(); await dlg(p).locator("button.kill").click(); await p.waitForTimeout(150);
  await p.evaluate(() => { const o = window.__lnpDemo.objs, d = Uint8Array.from(o.get(41)), k = Uint8Array.from(o.get(100)); d[3 * (3836 / 14) + 208] = 47; k[8 + 5 * 60] = 0xA5; k[8 + 5 * 60 + 4] = 85; o.set(41, d); o.set(100, k); });   // (bank 4 on K2; a K6 "U" made there)
  await p.locator("#bBarSave").click(); await dlg(p).waitFor(); t = await dlg(p).textContent(); assert.match(t, /The unit changed/); assert.match(t, /goes back to 909, because K2 is emptied/); await shot(p, "6b-fell");
  await dlg(p).locator('button:text-is("Cancel")').click(); await p.waitForTimeout(300); assert.ok(await K(p, "undo").isEnabled(), "undo after Cancel"); assert.equal((await bank(p, 3))[0], 47);
  await p.locator("#bBarSave").click(); await dlg(p).locator("button.kill").click(); await p.waitForTimeout(1500); assert.equal((await bank(p, 3))[0], 6); assert.equal((await kits(p))[1], null); assert.equal((await kits(p))[5], "U");
  // older units, no unit: said
  p = await open("?demo&fw=2.4"); assert.match(await p.textContent("main"), /need LIVEnPERF 2\.5 or later\. This unit has 2\.4/); p = await open("?x"); assert.match(await p.textContent("main"), /Connect the unit/);
  // a phone: the list, then the kit; a drum at a time; the header scrolls away; nothing wider than the screen
  for (const width of [390, 320]) {
    p = await open("?demo&fw=2.5", { viewport: { width, height: 800 }, hasTouch: true, isMobile: true, deviceScaleFactor: 1 });
    const wide = () => p.evaluate(() => document.documentElement.scrollWidth - innerWidth);
    assert.ok(!await p.isVisible(".card.edit") && await p.isVisible("#kits")); assert.ok(await wide() <= 0, "list wider"); assert.equal(await p.evaluate(() => getComputedStyle(document.querySelector(".top")).position), "static"); await shot(p, "7-phone-list-" + width);
    await K(p, "k2").tap(); assert.ok(await p.isVisible(".card.edit") && !await p.isVisible("#kits")); await K(p, "open.3").tap(); await K(p, "3.tune.dn").tap(); assert.ok(await wide() <= 0, "kit wider"); assert.ok(await p.isVisible(".savebar")); await shot(p, "8-phone-kit-" + width);
    for (const k of ["3.tune.dn", "hear.3", "open.4", "kill"]) { const r = await p.evaluate((q) => { const b = document.querySelector(q).getBoundingClientRect(); return { width: b.width, height: b.height }; }, `[data-kk="${k}"]`);   // (found and measured in one go: the presets still arriving draw the page again)
      assert.ok(r.height >= 40 && r.width >= 30, k + " " + JSON.stringify(r)); }
    await K(p, "back").tap(); assert.ok(await p.isVisible("#kits"));
  }
  assert.deepEqual(errs, []); console.log("kitspage: OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
