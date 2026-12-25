// SPDX-License-Identifier: GPL-3.0-only
// (Jim 2026-12-18) 2.0: a pattern assigned to a place plays only with MODE PAT: both pages set both
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
(async () => {
  const b = await chromium.launch(); const p = await b.newPage({ viewport: { width: 1400, height: 1000 } });
  const errs = []; p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
  await p.goto("http://localhost:8766/editor/?demo&fw=2.0"); await p.waitForTimeout(2500);
  await p.locator("main li", { hasText: "S01" }).first().click().catch(()=>{}); await p.waitForTimeout(800);
  const rows = await p.locator("table tr").count(); console.log("rows", rows);
  console.log((await p.locator("tr", { hasText: /Pattern|Patrón/ }).first().innerText().catch(()=>"?")).slice(0,200));
  const eb = p.locator("table tr button", { hasText: /Edit|Editar/ }); console.log("edit buttons", await eb.count());
  await eb.first().click(); await p.waitForTimeout(3000);
  console.log("pat fieldset", await p.locator("fieldset.pat").count());
  const note = await p.locator("fieldset.pat p.note").first().innerText(); console.log("note:", note);
  const sel = p.locator("fieldset.pat select").first(); console.log("options", await sel.locator("option").count());
  await sel.selectOption({ index: 1 }); await p.waitForTimeout(600);
  console.log("after pick:", await p.locator("fieldset.pat p.note").first().innerText());
  await p.screenshot({ path: "/tmp/pat5-a.png" });
  await p.locator("button", { hasText: /◀|SET/ }).first().click().catch(()=>{}); await p.waitForTimeout(1500);
  const cb = await p.locator("table tr").evaluateAll((rs) => rs.map((r) => { const c = r.querySelector("input[type=checkbox][aria-label*='PAT']"); const s = r.querySelector("select[aria-label*='attern'], select[aria-label*='atrón']"); return c ? [c.checked, s ? s.value : null] : null; }).filter(Boolean));
  assert.deepEqual(cb[0], [true, "1"], "the pattern picked on the sound page: set on the song and MODE PAT on");
  // and the other way: the pattern column of the song page turns MODE PAT on by itself
  await p.locator("table tr").nth(2).locator("select[aria-label*='attern'], select[aria-label*='atrón']").selectOption("2"); await p.waitForTimeout(400);
  const cb2 = await p.locator("table tr").evaluateAll((rs) => rs.map((r) => { const c = r.querySelector("input[type=checkbox][aria-label*='PAT']"); const s = r.querySelector("select[aria-label*='attern'], select[aria-label*='atrón']"); return c ? [c.checked, s ? s.value : null] : null; }).filter(Boolean));
  assert.deepEqual(cb2[1], [true, "2"], "a pattern picked on the song page: MODE PAT on");
  // QW-31-P3: "none" turns MODE PAT off again
  await p.locator("table tr").nth(2).locator("select[aria-label*='attern'], select[aria-label*='atrón']").selectOption("0"); await p.waitForTimeout(400);
  const cb3 = await p.locator("table tr").evaluateAll((rs) => rs.map((r) => { const c = r.querySelector("input[type=checkbox][aria-label*='PAT']"); const s = r.querySelector("select[aria-label*='attern'], select[aria-label*='atrón']"); return c ? [c.checked, s ? s.value : null] : null; }).filter(Boolean));
  assert.deepEqual(cb3[1], [false, "0"], "no pattern: MODE PAT off");
  assert.deepEqual(errs, []); console.log("pat5 ok");
  await b.close();
})();
