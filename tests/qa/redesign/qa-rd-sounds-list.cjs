// SPDX-License-Identifier: GPL-3.0-only
// QA redesign: the Sounds tab of P1 / stage 1: kind colours (brief palette), stars (this browser), the Starred filter,
// the list / cards view, EN and ES, keyboard. Demo FM-1 2.0 (3 USER sounds DEMO PAD / BASS / LAST + factory presets).
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd-sounds-list.cjs
const R = require("./qa-rd-lib.cjs");
const { check, info } = R;
const rgb = (h) => { const n = parseInt(h.slice(1), 16); return `rgb(${n >> 16}, ${(n >> 8) & 255}, ${n & 255})`; };
const PAL = { BASS: "#E0664A", KEYS: "#E3CF5C", ORGN: "#D05470", PAD: "#6E9BE0", LEAD: "#6CBE8C", PLCK: "#6FC2C9", STAB: "#B77FC4", FX: "#D8D0C4" };
const row = (p, name) => p.locator("#sb table.snd tbody tr", { hasText: name }).first();
const hdrBtn = (p, re) => p.locator("#sb h2 button", { hasText: re }).first();
(async () => {
  const p = await R.open({ width: 1280, height: 900 });
  await R.tab(p, "sounds", 2500);
  // kind colours: change DEMO LAST's type through every kind, the row colour follows the brief's palette
  for (const k of ["BASS", "KEYS", "ORGN", "PAD", "LEAD", "PLCK", "STAB", "FX"]) {
    const sl = row(p, "DEMO LAST").locator("td.kindc select");
    await p.waitForFunction(() => { const s = [...document.querySelectorAll("#sb td.kindc select")].find((x) => x.closest("tr").textContent.includes("DEMO LAST")); return s && !s.disabled; }, null, { timeout: 15000 });
    await sl.selectOption({ label: k });
    await p.waitForFunction((k) => { const tr = [...document.querySelectorAll("#sb table.snd tbody tr")].find((x) => x.textContent.includes("DEMO LAST")); return tr && tr.classList.contains("k-" + k); }, k, { timeout: 8000 }).catch(() => {});
    const c = await row(p, "DEMO LAST").evaluate((tr) => ({ cls: tr.className, kc: getComputedStyle(tr).getPropertyValue("--kc").trim(), sel: tr.querySelector("td.kindc select").value }));
    check(c.cls.includes("k-" + k) && c.kc.toUpperCase() === PAL[k].toUpperCase(), `type ${k}: the row takes the colour ${PAL[k]}`, "", c);
  }
  check(/saved|guardado/i.test(await R.msg(p)), "the type change says it was saved", "", await R.msg(p));
  // stars
  const s0 = row(p, "E0 PRESET 1").locator("button.star");
  check(await s0.getAttribute("aria-pressed") === "false" && (await s0.textContent()) === "☆", "a sound starts without a star");
  await s0.click(); await p.waitForTimeout(300);
  check(await row(p, "E0 PRESET 1").locator("button.star").getAttribute("aria-pressed") === "true", "clicking the star turns it on (aria-pressed true)");
  const ls = await p.evaluate(() => localStorage.getItem("lnp.editor.stars"));
  info("stars kept as " + ls);
  check(!/hear|playing/i.test(await R.msg(p)) && (await p.locator("#sb tr.hearing").count()) === 0, "the star click does not also hear / pick the row");
  // keyboard: Space on a star keeps the focus on it
  const s2 = row(p, "E0 PRESET 2").locator("button.star");
  await s2.focus(); await p.keyboard.press("Space"); await p.waitForTimeout(300);
  const foc = await p.evaluate(() => { const a = document.activeElement; return a ? a.tagName + "." + a.className : ""; });
  check(/BUTTON\.star/.test(foc), "keyboard: after Space on a star the focus stays on that star", "RD-13", foc);
  // starred filter
  await hdrBtn(p, /Starred/).click(); await p.waitForTimeout(500);
  const names = await p.$$eval("#sb table.snd tbody tr td:nth-child(2) b", (b) => b.map((x) => x.textContent));
  check(names.length === 2 && names.includes("E0 PRESET 1") && names.includes("E0 PRESET 2"), "Starred shows only the 2 starred sounds", "", names);
  check(await hdrBtn(p, /Starred/).getAttribute("aria-pressed") === "true" && /★/.test(await hdrBtn(p, /Starred/).textContent()), "the Starred button shows it is on");
  await hdrBtn(p, /Starred/).click(); await p.waitForTimeout(400);
  // cards view
  await hdrBtn(p, /^Cards$/).click(); await p.waitForTimeout(600);
  check(await p.locator("#sb table.snd.cards").count() === 1, "Cards: the list becomes cards");
  const vb = hdrBtn(p, /^List$/);
  check(await vb.count() === 1, "in cards the button offers List");
  const pressed = await vb.getAttribute("aria-pressed"), lab = await vb.textContent();
  check(!(pressed === "true" && lab === "List"), "the view button does not say 'List, pressed' while the cards are shown (label and aria-pressed agree)", "RD-15", { lab, pressed });
  const card = await row(p, "DEMO PAD").evaluate((tr) => { const r = tr.getBoundingClientRect(); return { w: Math.round(r.width), border: getComputedStyle(tr).borderLeftColor, hear: !!tr.querySelector("button.hear, button"), star: !!tr.querySelector("button.star") }; });
  check(card.w >= 220 && card.star && card.hear, "a card has its star and its buttons visible", "", card);
  await R.shot(p, "rd-cards-1280.png");
  await p.reload(); await p.waitForTimeout(2500); await R.tab(p, "sounds", 2500);
  check(await p.locator("#sb table.snd.cards").count() === 1, "the cards view is kept after a reload");
  check(await row(p, "E0 PRESET 1").locator("button.star").getAttribute("aria-pressed") === "true", "the star is kept after a reload");
  // a star stays with the sound, not with the USER place number: star DEMO BASS (U43), then its place is reused
  await row(p, "DEMO BASS").locator("button.star").click(); await p.waitForTimeout(300);
  const key = await p.evaluate(() => JSON.parse(localStorage.getItem("lnp.editor.stars")).find((k) => /^s:u/.test(k)));
  check(key && !/^s:u\d+$/.test(key), "a USER sound's star is kept by the sound (not only by its place number)", "RD-14", key);
  // ES
  await p.click("#bLang").catch(async () => { await p.locator("header button", { hasText: /^ES$/ }).click(); });
  await p.waitForTimeout(800); await R.tab(p, "sounds", 2500);
  const es = await p.$$eval("#sb h2 button", (b) => b.map((x) => x.textContent + "|" + x.title));
  info("ES header " + JSON.stringify(es.slice(0, 2)));
  check(es.some((x) => /Con estrella\|Mostrar solo/.test(x)) && es.some((x) => /^Lista\|Cambiar entre/.test(x)), "ES: Con estrella / Lista with Spanish tips");
  const playEs = await p.evaluate(() => document.querySelector(".play") && document.querySelector(".play").innerText);
  check(!!playEs && /Teclas del ordenador|Velocidad/.test(playEs) && !/Computer keys|Velocity/.test(playEs), "ES (language switched in the page): the piano panel speaks Spanish", "RD-19", playEs && playEs.slice(0, 80));
  await R.shot(p, "rd-cards-es-1280.png");
  // 390 cards
  await p.setViewportSize({ width: 390, height: 844 }); await p.waitForTimeout(600);
  const ov = await p.evaluate(() => ({ sw: document.documentElement.scrollWidth, cw: document.documentElement.clientWidth }));
  check(ov.sw <= ov.cw + 1, "390 px cards: no page-wide sideways scroll", "", ov);
  await R.shot(p, "rd-cards-390-es.png");
  check(p.errs.length === 0, "no page errors", "", p.errs.slice(0, 3));
  await R.close();
  R.done("qa-rd-sounds-list");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd-sounds-list"); });
