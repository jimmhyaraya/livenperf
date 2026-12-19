// SPDX-License-Identifier: GPL-3.0-only OR MIT
// QA 0.31.x leftovers (QW-31-H02 H10 H11 T02 T03 T04 P2 P5 P6 S5): the summary line keeps its height, groove ? names differ, a pinned text
// does not hide the ? under it, the notice is wide / leaves room / is not replaced by an ok, undo restores the pattern, 1.4.1 turns ARP MODE PAT.
// Needs Playwright and the build served on :8766. Run: NODE_PATH=$(npm root -g) node web/editor/test/qa-rest.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
const BASE = "http://localhost:8766/editor/";
(async () => {
  const b = await chromium.launch(), errs = [];
  const open = async (q, opts, lang) => {
    const ctx = await b.newContext({ locale: lang === "es" ? "es-CL" : "en-US", ...opts });
    await ctx.addInitScript((l) => localStorage.setItem("lnp-ed-lang", l), lang || "en");
    const p = await ctx.newPage(); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
    await p.goto(BASE + q); await p.waitForTimeout(2200);
    return p;
  };
  const editFirst = async (p, tap) => { const e = p.locator("table tr button", { hasText: /^Edit$/ }).first(); await (tap ? e.tap() : e.click()); await p.waitForTimeout(3500); };
  const helpTxt = (p) => p.evaluate(() => { const e = document.getElementById("lnp-help"); return e && !e.hidden ? e.textContent : ""; });

  // ---- 390 touch: the sound editor
  let p = await open("?demo&fw=2.0", { viewport: { width: 390, height: 844 }, hasTouch: true, isMobile: true });
  await editFirst(p, true);
  const gm = () => p.evaluate(() => [...document.querySelectorAll(".sed .grro")].map((e) => Math.round(e.getBoundingClientRect().height)).join(",") + "|" + Math.round(document.querySelector(".sed .vc[data-help]:nth-of-type(1)") ? 0 : 0));
  const cut = p.locator(".sed .vc", { hasText: "CUTOFF" }).first(); await cut.scrollIntoViewIfNeeded();
  const top0 = await p.evaluate(() => document.querySelectorAll(".sed .vc")[8].getBoundingClientRect().top + scrollY);
  const h0 = await gm(); const cb = await cut.boundingBox(); await p.touchscreen.tap(cb.x + cb.width / 2, cb.y + cb.height / 2); await p.waitForTimeout(400);
  t(h0 === await gm() && /^(\d+,)+\d+/.test(h0) && top0 === await p.evaluate(() => document.querySelectorAll(".sed .vc")[8].getBoundingClientRect().top + scrollY), "H02: the summary lines keep their height when a cell is tapped; nothing below moves");
  const hint = await p.evaluate(() => Math.min(...[...document.querySelectorAll(".sed .grro")].map((e) => e.getBoundingClientRect().height)));
  t(hint >= 40, `H02: the summary line reserves two lines (${hint} px)`);
  // H11: the text of WAVE's ? lies over the cell below: a touch on that cell's ? opens its own text
  await p.reload(); await p.waitForTimeout(2200); await editFirst(p, true);
  const q = (name) => p.locator(".sed .vc", { hasText: name }).first().locator(".hlpc");
  let qb = await q("WAVE").boundingBox(); await p.touchscreen.tap(qb.x + qb.width / 2, qb.y + qb.height / 2); await p.waitForTimeout(400);
  const first = await helpTxt(p); t(first.length > 10, "H11: the ? of WAVE opens its text");
  const mb = await q("MIX").boundingBox(), pb = await p.locator("#lnp-help").boundingBox();
  const covered = mb.y >= pb.y - 2 && mb.y + mb.height <= pb.y + pb.height + 2 && mb.x >= pb.x - 2 && mb.x + mb.width <= pb.x + pb.width + 2;
  await p.touchscreen.tap(mb.x + mb.width / 2, mb.y + mb.height / 2); await p.waitForTimeout(400);
  const second = await helpTxt(p);
  t(second.length > 10 && second !== first, `H11: a touch on the ? under the open text (${covered ? "covered" : "not covered"}) opens that cell's text`);
  await p.context().close();

  // ---- 390 touch: the notice (T03, T02, T04)
  p = await open("?demo&fw=2.0", { viewport: { width: 390, height: 844 }, hasTouch: true, isMobile: true });
  await p.locator('input[type=file]').first().setInputFiles({ name: "bad.json", mimeType: "application/json", buffer: Buffer.from("not a backup") }); await p.waitForTimeout(600);
  const msg = p.locator("#msg");
  t(!(await msg.evaluate((e) => e.hidden)) && (await msg.getAttribute("role")) === "alert", "T01: an error notice is shown (role alert)");
  const mbx = await msg.boundingBox();
  t(mbx.width > 195 + 20 && mbx.x >= 11 && mbx.x + mbx.width <= 379, `T03: the notice is wider than half the window (${Math.round(mbx.width)} px) and inside it`);
  t(await p.evaluate(() => parseFloat(getComputedStyle(document.body).paddingBottom) > 30), "T02: the page gets room under a notice that stays");
  const errText = await msg.innerText();
  await p.locator("#bRead").click(); await p.waitForTimeout(1500);
  t((await msg.innerText()) === errText && !(await msg.evaluate((e) => e.hidden)), "T04: an ok notice does not replace the error");
  await msg.click(); await p.waitForTimeout(300);
  t(/Read/.test(await msg.innerText()) && (await msg.getAttribute("role")) === "status", "T04: closing the error shows the notice that waited");
  await p.keyboard.press("Escape"); await p.waitForTimeout(200);
  t(await p.evaluate(() => parseFloat(getComputedStyle(document.body).paddingBottom) < 2), "T02: the room goes away with the notice");
  await p.context().close();

  // ---- grooves: the two ? of a card have different names (H10)
  p = await open("?demo&fw=2.0", { viewport: { width: 1280, height: 900 } });
  await p.click('#tabs button[data-tab="grooves"]'); await p.waitForTimeout(1500);
  const names = await p.evaluate(() => [...document.querySelectorAll("#main button.hlp")].map((x) => x.getAttribute("aria-label")).filter((x) => /Groove \d/.test(x)));
  t(names.length === 16 && new Set(names).size === 16, `H10: the 16 groove card / grid ? have 16 different names (${names.length})`);
  t(names.includes("Help: Groove 1") && names.includes("Help: Groove 1 grid"), "H10: card ? and grid ? are told apart");
  await p.context().close();
  p = await open("?demo&fw=2.0", { viewport: { width: 1280, height: 900 } }, "es");
  await p.click('#tabs button[data-tab="grooves"]'); await p.waitForTimeout(1500);
  t((await p.locator('#main button.hlp[aria-label="Ayuda: Cuadrícula del Groove 1"]').count()) === 1, "H10: ES name of the grid ?");
  await p.context().close();

  // ---- 2.0: undo / discard put the pattern and MODE PAT back (P2), the texts (P6)
  const pats = (pg) => pg.locator("table tr").evaluateAll((rs) => rs.map((r) => { const c = r.querySelector("input[type=checkbox][aria-label*='PAT']"); const s = r.querySelector("select[aria-label*='attern'], select[aria-label*='atrón']"); return c ? [c.checked, s ? s.value : null] : null; }).filter(Boolean));
  p = await open("?demo&fw=2.0", { viewport: { width: 1400, height: 1000 } });
  await editFirst(p, false);
  t(/Pick a pattern below and it turns on/.test(await p.locator("fieldset.pat p.note.warn").first().innerText()), "P6: no pattern stored: the note says MODE PAT is off and how it turns on");
  const sel = p.locator("fieldset.pat select").first();
  await sel.selectOption({ index: 2 }); await p.waitForTimeout(600);
  t(await p.locator("fieldset.pat.off").count() === 0, "P2: a pattern picked on the sound page turns MODE PAT on");
  await p.locator("button", { hasText: /^Undo changes$/ }).first().click(); await p.waitForTimeout(2500);
  t(await p.locator("fieldset.pat.off").count() === 1 && (await p.locator("fieldset.pat select").first().inputValue()) === "-1", "P2: Undo changes: no pattern and MODE PAT off again on the sound page");
  await sel.selectOption({ index: 3 }); await p.waitForTimeout(600);
  await p.locator("button", { hasText: /Discard/ }).first().click(); await p.waitForTimeout(2500);
  const after = await pats(p);
  t(after[0][0] === false && after[0][1] === "0", "P2: Discard: the song's place has no pattern and MODE PAT off");
  await p.context().close();

  // ---- 1.4.1: a pattern picked turns ARP MODE to PAT (P5)
  p = await open("?demo&fw=1.4.1", { viewport: { width: 1400, height: 1000 } });
  await p.locator("#song button", { hasText: /^Edit$/ }).first().click(); await p.waitForTimeout(3500);
  t(await p.locator("fieldset.pat.off").count() === 1, "P5: 1.4.1: before: the pattern box is off (MODE not PAT)");
  await p.locator("fieldset.pat select").first().selectOption({ index: 1 }); await p.waitForTimeout(900);
  t(await p.locator("fieldset.pat.off").count() === 0, "P5: 1.4.1: picking a pattern turns ARP MODE to PAT");
  await p.context().close();

  const { STR } = await import("file://" + require("path").resolve(__dirname, "../js/i18n.js"));
  t(["1", "29", "31", "34", "36"].every((c) => STR.en["noAnsW" + c] && STR.es["noAnsW" + c] && STR.es["noAnsW" + c] !== STR.en["noAnsW" + c]) && /\{w\}/.test(STR.en.noAnsDo) && /\{w\}/.test(STR.es.noAnsDo), "S5: the no-answer notice names what was being done, EN and ES, for commands 1 29 31 34 36");
  t(STR.en.sedWaitSend && STR.es.sedWaitSend, "S5: the waiting-for-Send line exists in EN and ES");
  t(errs.length === 0, "no page errors" + (errs.length ? ": " + errs.join(" | ") : ""));
  console.log(`qa-rest: ${n} OK`);
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
