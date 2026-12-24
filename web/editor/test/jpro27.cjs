// SPDX-License-Identifier: GPL-3.0-only
// A unit on 2.7 (?demo&fw=2.7): J-PRO opened as its panel, its switches one by one, saved whole; VOICE > TYPE only in ANALOG; the card that
// converts, with many USER sounds: all ticked or none, its buttons in sight, and on a phone.
//   NODE_PATH=$(npm root -g) BASE=http://localhost:PORT/editor/ [SHOT=prefix] node test/jpro27.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const S = await import("../js/soundfile.js"), J = await import("../js/jpro27.js"), b = await chromium.launch(), errs = [];
  const l = Array(42).fill(null), p26 = Array(96).fill(0); p26[0] = 100; [2, 1, 12, 50, 60, 1, 90, 30].forEach((v, i) => { p26[64 + i] = v; });
  l[0] = { engine: 13, np: 72, name: "PRO A", p: p26, kind: 0 }; l[1] = { engine: 0, np: 72, name: "AN A", p: p26.slice(0, 72), kind: 0 };
  for (let i = 2; i < 30; i++) l[i] = { engine: i % 3 ? 19 : 3, np: 72, name: "OLD " + i, p: Array.from({ length: 72 }, (_, k) => (k >= 64 ? k - 60 + i : k ? 0 : 100)), kind: 0 };
  for (const [w, q, wheel] of [[1360, "", false], [390, "&board=1", true]]) {
    const p = await b.newPage({ viewport: { width: w, height: 900 } }); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
    await p.addInitScript(() => localStorage.setItem("lnp-ed-lang", "en")); await p.goto(BASE + "?demo&fw=2.7" + q); await p.waitForFunction(() => globalThis.__lnpDemo && !document.querySelector("#msg.wait")); await p.waitForTimeout(900);
    await p.evaluate((u) => globalThis.__lnpDemo.objs.set(52, Uint8Array.from(u)), [...S.encodeUpBank3(l, null)]);
    await p.click("#tabs [data-tab=sounds]"); await p.waitForTimeout(1000); await p.locator("#sb button", { hasText: "Read again" }).click(); await p.waitForTimeout(1300);
    // the card
    const cv = p.locator("#cv"); await cv.locator("button.primary").click(); await p.waitForTimeout(2000); const go = cv.locator("button.primary"), ticks = () => cv.locator("tbody input:checked").count(), n0 = await cv.locator("tbody tr").count(); assert.ok(n0 >= 28);
    assert.equal(await ticks(), n0); await cv.locator("button", { hasText: "Untick all" }).click(); assert.equal(await ticks(), 0); assert.ok(await go.isDisabled()); await cv.locator("button", { hasText: /^Tick all/ }).click(); assert.equal(await ticks(), n0);
    await cv.locator("tbody tr").nth(4).scrollIntoViewIfNeeded(); assert.ok(await go.evaluate((e) => { const r = e.getBoundingClientRect(); return r.top >= 0 && r.bottom <= innerHeight; }), "Convert in sight under the list");
    assert.ok(await cv.locator("tbody tr").first().evaluate((tr) => [...tr.querySelectorAll("button, .orig, b")].every((e) => e.getBoundingClientRect().right <= innerWidth)), "nothing past the edge");
    // J-PRO
    const open = async (n) => { await p.selectOption("select.origsel", "user"); await p.waitForTimeout(500); await p.locator("#sb .scard, #sb tbody tr", { hasText: n }).first().dblclick(); await p.waitForSelector(".sed .sedgrid"); await p.waitForTimeout(1200); };
    await open("PRO A"); const sed = p.locator(".sed"), labels = (await sed.locator(".vclab").allInnerTexts()).map((x) => x.toUpperCase()); for (const t of ["FREQ A", "WAVE A", "WIDTH A", "SYNC", "WAVE B", "FINE B", "OSC B MODE", "NOISE", "FILT ENV", "DEST", "LFO SHAPE", "CUTOFF"]) assert.ok(labels.includes(t), t);
    for (const t of ["WAV+", "LFS", "WMOD", "DEST+", "CUT+", "ACUT", "ROUT"]) assert.ok(!labels.includes(t), t); assert.equal(labels.includes("WHEEL FREQ"), wheel); assert.equal(await sed.locator(".slab", { hasText: "VOICE" }).locator("..").locator(".vclab", { hasText: /^TYPE$/i }).count(), 0, "TYPE: ANALOG's only");
    const says = Object.fromEntries((await sed.locator(".vc:has(.vcval)").evaluateAll((x) => x.map((e) => [e.closest(".ctls, .scells") && e.closest("[class*=sc-]")?.className.match(/sc-\w+/)?.[0] + ":" + e.querySelector(".vclab").textContent.toUpperCase(), e.querySelector(".vcval").textContent])))); if (process.env.SHOT) console.log(JSON.stringify(says));
    { const want = J.DIAL.cut.text(90); assert.equal(says["sc-flt:CUTOFF"], want); assert.equal(want, "6.2"); assert.equal(says["sc-flt:ENV AMOUNT"], "0.0"); assert.equal(says["sc-flt:RESONANCE"], "2.4"); assert.equal(says["sc-osc:OSC A"], "10"); assert.equal(says["sc-lfo:RATE"], "0.0"); assert.ok(!labels.includes("TO FILTER") || labels.filter((t) => t === "TO FILTER").length === 1, "ENV AMOUNT once"); }
    const on = async (k) => (await p.locator(`[data-jp=${k}] .opb`).evaluateAll((x) => x.map((e) => +(e.getAttribute("aria-pressed") === "true")))).reduce((s, v, i) => s | v << i, 0), press = async (k, i) => { await p.locator(`[data-jp=${k}] .opb`).nth(i).click(); await p.waitForTimeout(500); };
    for (const k of ["wa", "sync", "wb", "mode", "dst", "shape", "kbd"]) assert.equal(await on(k), J.SW[k].get(p26), k + ": as the sound has it");
    const want = p26.slice(), did = async (k, i) => { await press(k, i); J.SW[k].set(want, J.SW[k].get(want) ^ 1 << i); assert.equal(await on(k), J.SW[k].get(want), k); };
    await did("dst", 2); await did("wa", 1); await did("wb", 2); await did("shape", 0); await did("shape", 2); await did("mode", 0); await did("sync", 0); await did("kbd", 0); if (wheel) { await did("wmF", 0); await did("wmR", 2); }
    assert.match((await sed.locator(".grro").allInnerTexts()).join(" "), /A FREQ\+FILTER[\s\S]*SAW\+SQR/i); if (process.env.SHOT) await p.screenshot({ path: process.env.SHOT + w + ".png" });
    const cut = sed.locator(".vc", { has: p.locator(".vclab", { hasText: /^CUTOFF$/ }) }); await cut.focus(); await cut.press("End"); J.DIAL.cut.set(want, 167); await p.waitForTimeout(900); assert.match(await cut.locator(".vcval").innerText(), /^10$/);
    const att = sed.locator('.vc:has(.vclab:text-is("ATTACK"))').last(); await att.focus(); await att.press("End"); J.DIAL.fatk.set(want, 154); assert.match(await att.locator(".vcval").innerText(), /^10$/); await p.waitForTimeout(500);
    if (wheel) { await cut.focus(); await cut.press("Home"); J.DIAL.cut.set(want, -40); assert.match(await cut.locator(".vcval").innerText(), /^0\.0$/); await p.waitForTimeout(500); }
    const ids = [10, 13, 14, 15, ...Array.from({ length: 27 }, (_, i) => 64 + i)], live = await p.evaluate(() => globalThis.__lnpDemo.trk[0].p.slice()); assert.deepEqual(ids.map((i) => live[i]), ids.map((i) => want[i]), "the unit has them");
    await p.locator(".sed button", { hasText: /^Save to U01/i }).click(); await p.waitForTimeout(1800); const r = S.decodeUpBank3(Uint8Array.from(await p.evaluate(() => [...globalThis.__lnpDemo.objs.get(52)])))[0]; assert.ok(r.pk); assert.deepEqual(ids.map((i) => r.p[i]), ids.map((i) => want[i]), "saved");
    await open("AN A"); assert.equal(await p.locator(".sed .slab", { hasText: "VOICE" }).locator("..").locator(".vclab", { hasText: /^TYPE$/i }).count(), 1); await p.close(); console.log("ok -", w);
  }
  assert.deepEqual(errs, []); console.log("jpro27 (page): OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
