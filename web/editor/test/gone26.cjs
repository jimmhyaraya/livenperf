// SPDX-License-Identifier: GPL-3.0-only
// (QW-26-22) Send on a unit gone back to 2.5.1 whose banks have presets of 2.6's engines: asked first, in both languages; cancelled, nothing
// is written; accepted, the page says and shows what the unit made of them.   BASE=http://localhost:PORT/editor/ node gone26.cjs   (Playwright)
const { chromium } = require("playwright"), assert = require("node:assert/strict");
const BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const { SONG5, SONG_LAY } = await import("../js/format.js"), b = await chromium.launch(), errs = [];
  for (const [lang, ask, no, done] of [["en", /factory presets that the unit's firmware does not have: \S.*\(J-8, J-FISA\).*for good.*Send anyway\?/s, /^Nothing was sent/, /Sent.*turned its unknown presets into PHYS INIT in: \S.*\(J-8, J-FISA\)/],
    ["es", /presets de fábrica que el firmware del equipo no tiene: \S.*\(J-8, J-FISA\).*para siempre.*¿Enviar igual\?/s, /^No se envió nada/, /Enviado.*dejó como PHYS INIT los presets que no conoce en: \S.*\(J-8, J-FISA\)/]]) {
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
    await bpm.fill("122"); await bpm.press("Tab"); await p.click("#bSend"); await p.waitForTimeout(1500); assert.equal(asked.length, 2, "the next one does not ask"); assert.match(await msg(), /^(Sent|Enviado)/);
    if (process.env.SHOTS) await p.screenshot({ path: `${process.env.SHOTS}/gone26-${lang}.png` });
    console.log("ok -", lang, "|", asked[0].replace(/\n+/g, " / ")); await p.close();
  }
  assert.deepEqual(errs, []); await b.close(); console.log("gone26 page: OK");
})().catch((e) => { console.log("gone26 page: FAIL", e); process.exit(1); });
