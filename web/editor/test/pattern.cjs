// SPDX-License-Identifier: GPL-3.0-only
// The arpeggiator and its PAT patterns (0.14 grid; 0.15 Jim 2026-12-13: songs keep no patterns, a sound plays one of
// the unit's bank P01-P24, object 51): MODE as buttons, the sound's pattern picker, the grid (click, drag, take out),
// the 64 events limit, recording from the computer's keys / the piano, Listen, the Patterns tab, Send and read back.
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
  const openSound = async () => { await p.locator('#sounds button:has-text("Edit")').first().click(); await p.waitForTimeout(1500); };
  await openSound();
  const arp = p.locator(".sed fieldset.arp");
  t(await arp.locator(".seg button", { hasText: /^PAT$/ }).count() === 1, "MODE as buttons, PAT among them");
  await arp.locator(".seg button", { hasText: /^PAT$/ }).click(); await p.waitForTimeout(400);
  t(await p.locator(".sed fieldset.arp .seg button.on", { hasText: /^PAT$/ }).count() === 1, "PAT picked");
  const pick = p.locator('.sed .pat label:has-text("Pattern") select');
  t(/none/.test(await pick.locator("option:checked").textContent()) && await p.locator(".sed .pgrid").count() === 0, "a sound plays no pattern at first: no grid, no 16-event pattern of its own");
  await pick.selectOption("-2"); await p.waitForTimeout(300);
  t(/^P01/.test(await pick.locator("option:checked").textContent()) && await p.locator(".sed .pat .pgrid").count() === 1, "New pattern: P01, its grid");
  const cell = (s, nn) => p.locator(`.sed .pgrid [data-s="${s}"][data-n="${nn}"]`);
  await cell(0, 60).click(); await p.waitForTimeout(200);
  t(/on st/.test(await cell(0, 60).getAttribute("class")), "click: a note on step 1");
  const a = await cell(4, 64).boundingBox(), z = await cell(7, 64).boundingBox();
  await p.mouse.move(a.x + 5, a.y + 5); await p.mouse.down(); await p.mouse.move(z.x + 5, z.y + 5, { steps: 6 }); await p.mouse.up(); await p.waitForTimeout(200);
  t(/on/.test(await cell(7, 64).getAttribute("class")) && !/st/.test(await cell(7, 64).getAttribute("class")), "drag: E4 held over 4 steps");
  await cell(4, 67).click(); await p.waitForTimeout(200);
  t(!/on/.test(await cell(4, 64).getAttribute("class")) && /on st/.test(await cell(4, 67).getAttribute("class")), "one note a step: G4 took step 5 from E4");
  await cell(4, 67).click(); await p.waitForTimeout(200);
  t(!/on/.test(await cell(4, 67).getAttribute("class")), "click its start again: gone");
  await p.click('.sed .pat .patbar button:has-text("Clear")'); await p.waitForTimeout(200);
  for (let s = 0; s < 16; s++) await cell(s, 60 + (s % 5)).click();
  t(/16\/64 events/.test(await p.textContent(".sed .pat .patbar")), "16 notes: 16 of 64 events");
  await p.selectOption('.sed .pat .patbar label:has-text("Steps") select', "32"); await p.waitForTimeout(200);
  t(/17\/64 events · 32 steps/.test(await p.textContent(".sed .pat .patbar")), "a 17th event (the rests after): fine");
  // record from the computer's keys
  await p.click('.sed .pat button:has-text("Record")'); await p.waitForTimeout(300);
  t(/Recording, step 1/.test(await p.textContent(".sed .pat")), "Record: step 1 marked");
  for (const k of ["a", "d", " ", "g", "-", "k"]) { await p.keyboard.press(k === " " ? "Space" : k); await p.waitForTimeout(80); }
  t(/on st/.test(await cell(0, 60).getAttribute("class")) && /on st/.test(await cell(1, 64).getAttribute("class")) && !/on/.test(await cell(2, 67).getAttribute("class"))
    && /on st/.test(await cell(3, 67).getAttribute("class")) && /on/.test(await cell(4, 67).getAttribute("class")) && /on st/.test(await cell(5, 72).getAttribute("class")), "keys A D space G - K: C E rest G(2 steps) C5");
  t(/6 steps/.test(await p.textContent(".sed .pat .patbar")), "the pattern as long as what was played");
  await p.keyboard.press("Backspace"); await p.waitForTimeout(100);
  t(!/on/.test(await cell(5, 72).getAttribute("class")) && /5 steps/.test(await p.textContent(".sed .pat .patbar")), "Backspace: the last note undone");
  await p.locator(".sed .piano button").nth(2).dispatchEvent("pointerdown"); await p.waitForTimeout(100);
  t(/on st/.test(await cell(5, 62).getAttribute("class")), "the on-screen piano records too (D4 on step 6)");
  await p.click('.sed .patrec button:has-text("Cancel")'); await p.waitForTimeout(200);
  t(/17\/64 events · 32 steps/.test(await p.textContent(".sed .pat .patbar")), "Cancel: the pattern before the recording is back");
  await p.click('.sed .pat button:has-text("Listen")'); await p.waitForTimeout(700);
  t(await p.locator(".sed .pgrid .ph").count() > 0, "Listen: the playhead moves");
  await p.screenshot({ path: "/tmp/pat-shot.png" });
  await p.click('.sed .pat button:has-text("Stop")');
  // the Patterns tab: P01 with who plays it; a copy; cleared
  await p.locator('.sed button:has-text("Done")').click(); await p.waitForTimeout(2000);
  await p.click('button[data-tab="patterns"]'); await p.waitForTimeout(400);
  const row = (i) => p.locator("table.pats tr").nth(i);
  t(/P01/.test(await row(0).textContent()) && /17 events · 32 steps/.test(await row(0).textContent()) && /S01.*Sound 1/.test(await row(0).textContent()), "Patterns: P01, 17 events, played by S01 sound 1");
  await row(0).locator('button:has-text("Copy")').click(); await p.waitForTimeout(300);
  t(/17 events/.test(await row(1).textContent()) && /Editing P02/.test(await p.textContent("main")), "Copy: P02, open in the grid");
  await p.screenshot({ path: "/tmp/pats-tab.png", fullPage: true });
  await row(1).locator("button.danger").click(); await p.waitForTimeout(300);
  t(/empty/.test(await row(1).textContent()), "P02 cleared");
  // sent (51 before the songs), read back
  await p.click("#bSend"); await p.waitForTimeout(3500);
  await p.click("#bRead"); await p.waitForTimeout(3500);
  await p.click('button[data-tab="set"]'); await p.waitForTimeout(500);
  await openSound();
  t(/^P01/.test(await pick.locator("option:checked").textContent()) && /17\/64 events · 32 steps/.test(await p.textContent(".sed .pat .patbar")), "read back from the unit: the sound plays P01, 17 events");
  // the most: 64 events (notes on every other step), one more refused and said next to the grid
  await p.click('.sed .pat .patbar button:has-text("Clear")'); await p.waitForTimeout(200);
  await p.selectOption('.sed .pat .patbar label:has-text("Steps") select', "128"); await p.waitForTimeout(200);
  for (let s = 0; s < 64; s += 2) await cell(s, 60).click();
  t(/6\d\/64 events/.test(await p.textContent(".sed .pat .patbar")) && await p.locator(".sed .patmsg").count() === 1 && /64/.test(await p.textContent(".sed .patmsg")), "near 64 events: what does not fit refused, said by the grid: " + (await p.textContent(".sed .patmsg")).slice(0, 60));
  for (const x of [70, 80, 90, 100, 110]) { await cell(x, 62).click(); await p.waitForTimeout(150); }
  const m = (await p.textContent(".sed .pat .patbar b")).match(/(\d+)\/64/);
  t(+m[1] <= 64 && /more than 64/.test(await p.textContent(".sed .patmsg")), `more notes: never past 64 (${m[1]}), the one that does not fit refused and said`);
  await pick.selectOption("-1"); await p.waitForTimeout(200);
  t(await p.locator(".sed .pgrid").count() === 0 && /no pattern/.test(await p.textContent(".sed .pat")), "none: the sound plays no pattern");
  t(errs.length === 0, "no page errors " + errs.join("; "));
  await b.close();
  console.log(`pattern: ${n} tests OK`);
})().catch((e) => { console.error(e); process.exit(1); });
