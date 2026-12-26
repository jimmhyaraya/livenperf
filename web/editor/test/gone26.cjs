// SPDX-License-Identifier: GPL-3.0-only
// (QW-26-22) Send on a unit gone back to 2.5.1 whose banks have presets of 2.6's engines: asked first, in both languages; cancelled, nothing
// is written; accepted, the page says and shows what the unit made of them.   BASE=http://localhost:PORT/editor/ node gone26.cjs   (Playwright)
const { chromium } = require("playwright"), assert = require("node:assert/strict");
const BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const { SONG5, SONG_LAY } = await import("../js/format.js"), b = await chromium.launch(), errs = [];
  for (const [lang, ask, no, done] of [["en", /^Save anyway\?.*PHYS INIT for good.*Banks: \S.*\(J-8, J-FISA\)/s, /^Nothing was saved/, /Saved.*turned its unknown presets into PHYS INIT in: \S.*\(J-8, J-FISA\)/],
    ["es", /^¿Guardar igual\?.*PHYS INIT para siempre.*Bancos: \S.*\(J-8, J-FISA\)/s, /^No se guardó nada/, /Guardado.*dejó como PHYS INIT los presets que no conoce en: \S.*\(J-8, J-FISA\)/]]) {
    const p = await b.newPage({ viewport: { width: 1280, height: 900 } }), asked = []; let yes = false;
    p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => { asked.push(d.message()); return yes ? d.accept() : d.dismiss(); });
    await p.goto(BASE + "?demo&fw=2.5"); await p.waitForTimeout(1500);
    if (await p.evaluate(() => document.documentElement.lang) !== lang) await p.click("#bLang");
    const at = SONG_LAY[5].size + SONG5.place;                    // (the second bank's first two places)
    await p.evaluate(([at, PL]) => { const o = window.__lnpDemo.objs, d = Uint8Array.from(o.get(41)); d.set([1, 3, 27, 255, 128, 0, 0], at); d.set([1, 10, 29, 255, 128, 0, 0], at + PL); o.set(41, d); }, [at, SONG5.PL]);
    await p.click("#bRead"); await p.waitForTimeout(1200);
    const eng = () => p.evaluate(([at, PL]) => { const d = window.__lnpDemo.objs.get(41); return [d[at + 2], d[at + PL + 2]]; }, [at, SONG5.PL]), msg = () => p.textContent("#msg");
    assert.deepEqual(await eng(), [27, 29]); assert.deepEqual(asked, []);
    await p.click('#tabs button[data-tab="set"]'); await p.waitForTimeout(300);
    const bpm = p.locator("input[type=number]:visible").first(); await bpm.fill("121"); await bpm.press("Tab"); await p.waitForTimeout(200);
    await p.click("#bSend"); await p.waitForTimeout(1500);
    assert.equal(asked.length, 1); assert.match(asked[0], ask); assert.match(await msg(), no); assert.deepEqual(await eng(), [27, 29]); assert.ok(await p.isEnabled("#bSend"), "still to send");
    yes = true; await p.click("#bSend"); await p.waitForTimeout(2000);
    assert.equal(asked.length, 2); assert.match(await msg(), done); assert.deepEqual(await eng(), [10, 10]); assert.ok(!(await p.isEnabled("#bSend")), "nothing left to send");
    await bpm.fill("122"); await bpm.press("Tab"); await p.click("#bSend"); await p.waitForTimeout(1500); assert.equal(asked.length, 2, "the next one does not ask"); assert.match(await msg(), /^(Saved|Guardado)/);
    if (process.env.SHOTS) await p.screenshot({ path: `${process.env.SHOTS}/gone26-${lang}.png` });
    console.log("ok -", lang, "|", asked[0].replace(/\n+/g, " / ")); await p.close();
  }
  // (QW-26-23, -24, -25) many banks: three named and "and N more", which follows the language; cancelled, the pending Undo is still there
  { const p = await b.newPage({ viewport: { width: 1280, height: 900 } }), asked = []; let yes = false;
    p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => { asked.push(d.message()); return yes ? d.accept() : d.dismiss(); });
    await p.goto(BASE + "?demo&fw=2.5"); await p.waitForTimeout(1500); if (await p.evaluate(() => document.documentElement.lang) !== "en") await p.click("#bLang");
    const n = await p.evaluate(([size, place]) => { const o = window.__lnpDemo.objs, d = Uint8Array.from(o.get(41)); let n = 0; for (let i = 0; i < 14; i++) if (d[i * size]) { d.set([1, 3, 28, 255, 128, 0, 0], i * size + place); n++; } o.set(41, d); return n; }, [SONG_LAY[5].size, SONG5.place]);
    assert.ok(n > 3, "banks " + n); await p.click("#bRead"); await p.waitForTimeout(1200); await p.click('#tabs button[data-tab="set"]');
    const bpm = p.locator("input[type=number]:visible").first(); await bpm.fill("121"); await bpm.press("Tab"); await p.locator("li button[aria-label^=Remove]:visible").first().click(); await p.waitForTimeout(300);
    assert.equal(await p.locator(".undo:visible").count(), 1, "an Undo pending"); await p.click("#bSend"); await p.waitForTimeout(1500);
    assert.match(asked[0], new RegExp(`Banks: (?:[^,]+ \\(J-OBX\\), ){2}[^,]+ \\(J-OBX\\) and ${n - 3} more\\.$`)); assert.ok(asked[0].length < 380, "short: " + asked[0].length); assert.equal(await p.locator(".undo:visible").count(), 1, "still pending after Cancel");
    yes = true; await p.click("#bSend"); await p.waitForTimeout(2000); assert.equal(await p.locator(".undo:visible").count(), 0); assert.match(await p.textContent("#msg"), new RegExp(`and ${n - 3} more`));
    await p.click("#bLang"); await p.waitForTimeout(300); assert.match(await p.textContent("#msg"), new RegExp(`y ${n - 3} más`)); console.log("ok - many |", asked[0].length, "characters"); await p.close(); }
  assert.deepEqual(errs, []); await b.close(); console.log("gone26 page: OK");
})().catch((e) => { console.log("gone26 page: FAIL", e); process.exit(1); });
