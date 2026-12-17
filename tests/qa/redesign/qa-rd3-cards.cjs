// SPDX-License-Identifier: GPL-3.0-only
// QA redesign stage 3/4: the Sounds tab's cards (default view), selection and action bar, stars, category chips,
// list / cards toggle (RD-15), star focus (RD-13), star key (RD-14), "IN n SONGS" vs the list's Used column.
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd3-cards.cjs
const R = require("./qa-rd-lib.cjs");
const { check, info } = R;
const card = (p, n) => p.locator("#sb .scard", { hasText: n }).first();
const actBtn = (p, re) => p.locator("#sb .sbact button", { hasText: re }).first();
const acts = (p) => p.$$eval("#sb .sbact button", (bs) => bs.map((b) => b.textContent.trim() + (b.disabled ? "(off)" : "")));
const selected = (p) => p.$$eval("#sb .scard.sel .scn", (xs) => xs.map((x) => x.textContent.trim()));
(async () => {
  const p = await R.open({ width: 1440, height: 1000 });
  await R.tab(p, "sounds", 2500);
  check(await p.locator("#sb .sndgrid .scard").count() > 0, "cards are the default view");
  // toggle (RD-15)
  const tg = p.locator("#sb h2 button", { hasText: /^(List|Cards|Lista|Tarjetas)$/ });
  const t0 = { txt: (await tg.textContent()).trim(), pressed: await tg.getAttribute("aria-pressed") };
  info("toggle with cards on: " + JSON.stringify(t0));
  check(!(t0.txt === "List" && t0.pressed === "true"), "RD-15 the toggle's label and aria-pressed agree", "RD-15", t0);
  // selection
  await card(p, "DEMO PAD").click(); await p.waitForTimeout(300);
  check(JSON.stringify(await selected(p)) === '["DEMO PAD"]', "click selects one card", "", await selected(p));
  info("actions, DEMO PAD: " + JSON.stringify(await acts(p)));
  check(!(await actBtn(p, /^Edit$/).isDisabled()) && /To song \(1\)/.test((await acts(p)).join()), "one USER card: Edit on, To song (1)");
  await card(p, "DEMO BASS").click({ modifiers: ["Control"] }); await p.waitForTimeout(300);
  check((await selected(p)).length === 2 && await actBtn(p, /^Edit$/).isDisabled(), "Ctrl+click adds a second; Edit off with two", "", await selected(p));
  await card(p, "E0 PRESET 3").click({ modifiers: ["Shift"] }); await p.waitForTimeout(300);
  const rng = await selected(p);
  info("Shift range from DEMO BASS to E0 PRESET 3: " + JSON.stringify(rng));
  check(rng.length === 5 && rng.includes("DEMO LAST"), "Shift+click selects the range (DEMO BASS .. E0 PRESET 3 = 5)", "", rng);
  const a5 = await acts(p);
  info("actions, 5 selected (3 USER): " + JSON.stringify(a5));
  check(/Export selected \(2\)/i.test(a5.join()) && /To song \(5\)/.test(a5.join()), "counters: To song (5), Export selected (2: the USER ones only)", "", a5);
  await card(p, "E0 PRESET 1").click(); await p.waitForTimeout(300);
  const af = await acts(p);
  check(af.some((x) => /Delete.*\(off\)/.test(x)) && af.some((x) => /^Duplicate\(off\)/.test(x)), "a factory card alone: Delete and Duplicate off", "", af);
  // a click on the card's Hear does not change the selection, and plays
  const sel0 = await selected(p);
  await card(p, "E0 PRESET 2").locator("button.hear").click(); await p.waitForTimeout(1500);
  const heard = await card(p, "E0 PRESET 2").locator("button.hear").evaluate((b) => b.textContent + " " + (b.getAttribute("aria-label") || ""));   // (f98e4e7: a round ▶ / ■ button, its words in aria-label)
  check(JSON.stringify(await selected(p)) === JSON.stringify(sel0), "▶ Hear on another card does not change the selection", "", await selected(p));
  check(/■/.test(heard) && /Playing|Sonando/.test(heard), "▶ Hear turns into ■ (aria-label Playing)", "", heard);
  await card(p, "E0 PRESET 2").locator("button.hear").click(); await p.waitForTimeout(800);
  // stars
  const st = card(p, "E1 PRESET 3").locator("button.star");
  await st.click(); await p.waitForTimeout(300);
  check(await card(p, "E1 PRESET 3").locator("button.star").getAttribute("aria-pressed") === "true", "a star click turns it on (aria-pressed)");
  check(JSON.stringify(await selected(p)) === JSON.stringify(sel0), "the star does not select the card", "", await selected(p));
  const keys = await p.evaluate(() => localStorage.getItem("lnp.editor.stars"));
  info("stars kept as " + keys);
  await card(p, "DEMO LAST").locator("button.star").focus(); await p.keyboard.press("Space"); await p.waitForTimeout(400);
  const foc = await p.evaluate(() => { const e = document.activeElement; return e ? e.tagName + "." + e.className + " " + ((e.closest(".scard") || {}).innerText || "").split("\n").slice(0, 3).join("/") : null; });
  check(/BUTTON\.star/.test(foc) && /DEMO LAST/.test(foc), "RD-13 Space on a star: the focus stays on that star", "RD-13", foc);
  check(/s:u545|s:u\d+/.test(await p.evaluate(() => localStorage.getItem("lnp.editor.stars"))), "RD-14 the star of a USER sound is kept by its place number (s:uN)", "RD-14", await p.evaluate(() => localStorage.getItem("lnp.editor.stars")));
  await p.locator("#sb h2 button", { hasText: /Starred/ }).click(); await p.waitForTimeout(500);
  const starred = await p.$$eval("#sb .scard .scn", (xs) => xs.map((x) => x.textContent.trim()));
  check(starred.length === 2 && starred.includes("E1 PRESET 3") && starred.includes("DEMO LAST"), "Starred shows the 2 starred cards", "", starred);
  await p.locator("#sb h2 button", { hasText: /Starred/ }).click(); await p.waitForTimeout(500);
  // category chips
  const nAll = await p.locator("#sb .scard").count();
  await p.locator("#sb .kindchips button", { hasText: /^BASS$/ }).click(); await p.waitForTimeout(600);
  const bass = await p.$$eval("#sb .scard", (xs) => xs.map((x) => (x.querySelector(".klab select option:checked") || x.querySelector(".klab") || {}).textContent.trim()));
  check(bass.length > 0 && bass.every((k) => k === "BASS"), "chip BASS: only BASS cards", "", bass.slice(0, 8));
  await p.locator("#sb .kindchips button", { hasText: /^BASS$/ }).click(); await p.waitForTimeout(600);
  check(await p.locator("#sb .scard").count() === nAll, "BASS again: all cards", "", nAll);
  // IN n SONGS vs the list view's Used column
  const inCard = await card(p, "E0 PRESET 1").locator(".scin").textContent().catch(() => "");
  await tg.click(); await p.waitForTimeout(800);
  const t1 = { txt: (await tg.textContent()).trim(), pressed: await tg.getAttribute("aria-pressed") };
  const used = await p.locator("#sb table.snd tbody tr", { hasText: "E0 PRESET 1" }).first().locator("td.uused").innerText();
  info(`E0 PRESET 1: card "${inCard}", list Used "${used.replace(/\s+/g, " ")}"; toggle in list view ${JSON.stringify(t1)}`);
  const nCard = +(inCard.match(/\d+/) || [0])[0], nList = (used.match(/S\d\d/g) || []).length + +((used.match(/\+(\d+)/) || [0, 0])[1]);
  check(nCard === nList, "the card's IN n SONGS = the list's Used column", "", { inCard, used });
  await R.shot(p, "rd3-sounds-list-1440.png");
  await p.reload(); await p.waitForTimeout(2500); await R.tab(p, "sounds", 2500);
  check(await p.locator("#sb table.snd").count() === 1, "the list view is kept on reload");
  await tg.click(); await p.waitForTimeout(500);
  check(p.errs.length === 0, "no page errors", "", p.errs.slice(0, 3));
  await R.close();
  // 390 px: cards and the song panel
  for (const lang of ["es", "en"]) {
    const q = await R.open({ width: 390, height: 844, lang });
    await R.tab(q, "sounds", 2500);
    const o = await q.evaluate(() => ({ sw: document.documentElement.scrollWidth, panel: !!document.querySelector("#libpanel"),
      pr: document.querySelector("#libpanel") ? Math.round(document.querySelector("#libpanel").getBoundingClientRect().right) : null,
      pw: document.querySelector("#libpanel") ? Math.round(document.querySelector("#libpanel").getBoundingClientRect().width) : null,
      cw: document.querySelector(".scard") ? Math.round(document.querySelector(".scard").getBoundingClientRect().width) : null,
      main: document.querySelector(".libmain") ? Math.round(document.querySelector(".libmain").getBoundingClientRect().width) : null }));
    info(`390 ${lang}: ` + JSON.stringify(o));
    check(o.sw <= 391, `390 px ${lang}: no sideways scroll of the page`, "", o.sw);
    check(!o.panel || o.pr <= 390, `390 px ${lang}: the song panel fits the screen`, "", o);
    check(!o.main || o.main >= 300, `390 px ${lang}: the cards keep the width of the phone (the panel below, not beside)`, "RD-26", o);
    await R.shot(q, `rd3-sounds-390-${lang}.png`);
    await R.close();
  }
  R.done("qa-rd3-cards");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd3-cards"); });
