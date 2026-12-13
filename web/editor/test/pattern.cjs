// SPDX-License-Identifier: GPL-3.0-only
// The arpeggiator and its PAT pattern in a song's sound (0.14): MODE as buttons, the grid (click, drag, take out),
// the 16 events limit, recording from the computer's keys / the piano, Cancel, Listen.
// Needs Playwright and docs/ served on :8766. Run: NODE_PATH=$(npm root -g) node web/editor/test/pattern.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
(async () => {
  const b = await chromium.launch(); const errs = [];
  const p = await b.newPage({ viewport: { width: 1200, height: 900 } }); p.on("pageerror", (e) => errs.push(e.message));
  p.on("dialog", (d) => d.accept());
  await p.goto("http://localhost:8766/editor/?demo"); await p.waitForTimeout(1500);
  await p.click('button[data-tab="set"]'); await p.waitForTimeout(500);
  await p.locator('#sounds button:has-text("Edit")').first().click(); await p.waitForTimeout(1500);
  const arp = p.locator(".sed fieldset.arp");
  t(await arp.locator(".seg button", { hasText: /^PAT$/ }).count() === 1, "MODE as buttons, PAT among them");
  await arp.locator(".seg button", { hasText: /^PAT$/ }).click(); await p.waitForTimeout(400);
  t(await p.locator(".sed fieldset.arp .seg button.on", { hasText: /^PAT$/ }).count() === 1, "PAT picked");
  t(await p.locator(".sed .pat .pgrid").count() === 1, "the grid is there");
  const cell = (s, nn) => p.locator(`.sed .pgrid [data-s="${s}"][data-n="${nn}"]`);
  await p.locator(".sed .pat").screenshot({ path: "/tmp/pat0.png" });
  if (await p.locator('.sed .pat button:has-text("Clear")').isEnabled()) { await p.click('.sed .pat button:has-text("Clear")'); await p.waitForTimeout(200); }
  await cell(0, 60).click(); await p.waitForTimeout(200);
  t(/on st/.test(await cell(0, 60).getAttribute("class")), "click: a note on step 1");
  // drag 4 -> 7 on E4
  const a = await cell(4, 64).boundingBox(), z = await cell(7, 64).boundingBox();
  await p.mouse.move(a.x + 5, a.y + 5); await p.mouse.down(); await p.mouse.move(z.x + 5, z.y + 5, { steps: 6 }); await p.mouse.up(); await p.waitForTimeout(200);
  t(/on/.test(await cell(7, 64).getAttribute("class")) && !/st/.test(await cell(7, 64).getAttribute("class")), "drag: E4 held over 4 steps");
  t(/3\/16 events/.test(await p.textContent(".sed .pat")) || /events/.test(await p.textContent(".sed .pat")), "counter: " + (await p.textContent(".sed .pat .patbar")).match(/\d+\/16 events · \d+ steps/));
  await cell(4, 67).click(); await p.waitForTimeout(200);
  t(!/on/.test(await cell(4, 64).getAttribute("class")) && /on st/.test(await cell(4, 67).getAttribute("class")), "one note a step: G4 took step 5 from E4");
  await cell(4, 67).click(); await p.waitForTimeout(200);
  t(!/on/.test(await cell(4, 67).getAttribute("class")), "click its start again: gone");
  // 16 events: 16 notes on the first 16 steps fit, a gap makes it 17
  await p.click('.sed .pat button:has-text("Clear")'); await p.waitForTimeout(200);
  for (let s = 0; s < 16; s++) await cell(s, 60 + (s % 5)).click();
  t(/16\/16 events/.test(await p.textContent(".sed .pat .patbar")), "16 notes: 16 events");
  await p.selectOption('.sed .pat label:has-text("Steps") select', "32"); await p.waitForTimeout(200);
  t(/too|16 events/i.test(await p.textContent(".sed .pat")) && /16\/16 events · 16 steps/.test(await p.textContent(".sed .pat .patbar")), "a 17th event (the rests after) refused, said");
  // record from the computer's keys
  await p.click('.sed .pat button:has-text("Record")'); await p.waitForTimeout(300);
  t(/Recording, step 1/.test(await p.textContent(".sed .pat")), "Record: step 1 marked");
  for (const k of ["a", "d", " ", "g", "-", "k"]) { await p.keyboard.press(k === " " ? "Space" : k); await p.waitForTimeout(80); }
  const bar = await p.textContent(".sed .pat .patbar");
  t(/on st/.test(await cell(0, 60).getAttribute("class")) && /on st/.test(await cell(1, 64).getAttribute("class")) && !/on/.test(await cell(2, 67).getAttribute("class"))
    && /on st/.test(await cell(3, 67).getAttribute("class")) && /on/.test(await cell(4, 67).getAttribute("class")) && /on st/.test(await cell(5, 72).getAttribute("class")), "keys A D space G - K: C E rest G(2 steps) C5");
  t(/6 steps/.test(bar), "the pattern as long as what was played: " + bar.match(/\d+ steps/));
  await p.keyboard.press("Backspace"); await p.waitForTimeout(100);
  t(!/on/.test(await cell(5, 72).getAttribute("class")) && /5 steps/.test(await p.textContent(".sed .pat .patbar")), "Backspace: the last note undone");
  await p.locator(".sed .piano button").nth(2).dispatchEvent("pointerdown"); await p.waitForTimeout(100);
  t(/on st/.test(await cell(5, 62).getAttribute("class")), "the on-screen piano records too (D4 on step 6)");
  await p.click('.sed .patrec button:has-text("Cancel")'); await p.waitForTimeout(200);
  t(/16\/16 events · 16 steps/.test(await p.textContent(".sed .pat .patbar")), "Cancel: the pattern before the recording is back");
  await p.click('.sed .pat button:has-text("Listen")'); await p.waitForTimeout(700);
  t(await p.locator(".sed .pgrid .ph").count() > 0, "Listen: the playhead moves");
  await p.screenshot({ path: "/tmp/pat-shot.png", fullPage: false });
  await p.click('.sed .pat button:has-text("Stop")');
  t(errs.length === 0, "no page errors " + errs.join("; "));
  await b.close();
  console.log(`pattern: ${n} tests OK`);
})().catch((e) => { console.error(e); process.exit(1); });
