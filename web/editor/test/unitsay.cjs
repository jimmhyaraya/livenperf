// SPDX-License-Identifier: GPL-3.0-only
// The sound editor, the bank and the Device tab say the values as the unit's pages (js/unitsay.js): no cell cut, INSERT's TYPE and ENV SYNC
// change what the others mean, and the number that goes to the unit is the same.
//   NODE_PATH=$(npm root -g) BASE=http://localhost:PORT/editor/ [SHOTS=dir] node test/unitsay.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const b = await chromium.launch(), errs = [];
  await Promise.all([[1360, "2.6", "en"], [390, "2.6&board=1", "es"], [1360, "2.0", "en"]].map(async ([w, fw, lang]) => {
    const p = await b.newPage({ viewport: { width: w, height: 1000 } }), at = `${fw} ${w}: `; p.on("pageerror", (e) => errs.push(at + e.message)); p.on("dialog", (d) => d.accept());
    await p.addInitScript((l) => localStorage.setItem("lnp-ed-lang", l), lang); await p.goto(BASE + "?demo&fw=" + fw); await p.waitForTimeout(1500); await p.waitForFunction(() => !document.querySelector("#bRead").disabled);
    const shot = (n) => process.env.SHOTS && p.screenshot({ path: `${process.env.SHOTS}/${n}-${fw.slice(0, 3)}-${w}.png` });
    // the bank: each preset's level in dB beside its number
    const lv = p.locator("#song .unum").first(); if (await lv.count()) { await lv.locator("input").fill("100"); assert.equal(await lv.locator("output").textContent(), "-6.0 dB"); await lv.scrollIntoViewIfNeeded(); await shot("bank"); }
    await p.click("#tabs [data-tab=sounds]"); await p.waitForTimeout(900); await p.selectOption("select.origsel", "user"); await p.waitForTimeout(500); await p.locator("#sb .scard, #sb tbody tr").first().dblclick(); await p.waitForSelector(".sed .sedgrid"); await p.waitForTimeout(900);
    const cells = () => p.locator(".sed .vc[role=slider]").evaluateAll((x) => x.map((e) => { const l = e.querySelector(".vclab"), t = e.querySelector(".vcval"); return { l: l.textContent, n: +e.getAttribute("aria-valuenow"), t: t ? t.textContent : "", over: !!t && t.scrollWidth > t.clientWidth + 1 }; }));
    const eng = p.locator(".sed select.eng").first(), opts = await eng.locator("option").evaluateAll((x) => x.map((o) => [o.value, o.textContent.trim()])); let n = 0;
    for (const [v, name] of opts) {
      if (!v || name === "-" || /DRUM/i.test(name)) continue; await eng.selectOption(v); await p.waitForTimeout(600); n++; const c = await cells(); 
      assert.ok(c.length > 10, at + name); for (const x of c) assert.ok(x.t && !/undefined|NaN|null/.test(x.t), at + name + " " + x.l + " " + x.n + " [" + x.t + "]"); assert.deepEqual(c.filter((x) => x.over).map((x) => x.l + "=" + x.t), [], at + name + ": whole");
    }
    // the ends too: every knob of the last one at its ends
    for (const k of ["Home", "End"]) { const all = p.locator(".sed .vc[role=slider]"), m = await all.count(); for (let i = 0; i < m; i++) await all.nth(i).press(k).catch(() => {}); await p.waitForTimeout(500); assert.deepEqual((await cells()).filter((x) => x.over).map((x) => x.l + "=" + x.t), [], at + k); }
    const acid = opts.find((o) => /^ANALOG/.test(o[1])) || opts.find((o) => o[0]); await eng.selectOption(acid[0]); await p.waitForTimeout(700);
    const rate = p.locator(".sed .vc", { has: p.locator(".vclab", { hasText: /^(RATE|VELOC\.?|VELOCIDAD)$/i }) }).first(); await shot("sound");
    assert.match(await rate.locator(".vcval").textContent(), / Hz$/); await rate.press("Home"); assert.equal(await rate.locator(".vcval").textContent(), ".050 Hz"); assert.equal(await rate.getAttribute("aria-valuenow"), "0"); for (let i = 0; i < 95; i++) await rate.press("ArrowUp"); assert.equal(await rate.locator(".vcval").textContent(), "7.42 Hz"); assert.equal(await rate.getAttribute("aria-valuenow"), "95");
    // INSERT > TYPE: its three say what the type means; ENV SYNC: the envelope in notes
    const names = async () => (await cells()).map((x) => x.t), type = p.locator(".sed select", { has: p.locator("option", { hasText: "PHASER" }) }).first();
    if (await type.count()) { const has = async (o, l, r) => { await type.selectOption({ label: o }); await p.waitForTimeout(400); assert.ok((await cells()).some((x) => l.test(x.l) && r.test(x.t)), at + o); };
      await has("OFF", /^INS A$/, / %$/); await has("PHASER", /^FEEDB/, / %$/); await has("CRUSH", /^BITS$/, /^\d+$/); await has("SOFT", /^(TONE|TONO)$/i, / k?Hz$/); }
    const es = p.locator(".sed label.vc-sel", { has: p.locator(".vclab", { hasText: /^(ENV SYNC|SYNC ENV)$/i }) }).locator("select").first(); { await es.selectOption({ label: "ON" }); await p.waitForTimeout(400); assert.ok((await names()).some((x) => /^\d+\/\d+[TD]?$/.test(x)), at + "notes"); await es.selectOption({ label: "OFF" }); await p.waitForTimeout(400); assert.ok((await names()).some((x) => / m?s$/.test(x)), at + "times"); }
    // Device: the live values
    await p.goto(BASE + "?demo&fw=" + fw); await p.waitForTimeout(1500); await p.waitForFunction(() => !document.querySelector("#bRead").disabled); await p.click("#tabs [data-tab=device]"); await p.waitForTimeout(1500); const dv = await p.locator(".unum output").allTextContents(); console.log(at, "device", dv.join(", ")); assert.ok(dv.some((x) => / %$/.test(x))); assert.ok(dv.some((x) => / Hz$/.test(x))); await p.locator(".unum").last().scrollIntoViewIfNeeded(); await shot("device");
    console.log("ok -", at + n + " engines"); await p.close();
  }));
  assert.deepEqual(errs, []); console.log("unitsay (page): OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
