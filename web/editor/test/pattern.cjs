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
  await p.goto("http://localhost:8766/editor/?demo&fw=0.9"); await p.waitForTimeout(1500);
  await p.click('button[data-tab="set"]'); await p.waitForTimeout(500);
  const openSound = async () => { await p.locator('#sounds button:has-text("Edit")').first().click(); await p.waitForTimeout(1500); };
  await openSound();
  // (redesign 0.30: the arpeggiator is one MODE cell with the modes in its menu, no longer a row of buttons)
  const arp = p.locator(".sed select", { has: p.locator("option", { hasText: /^PAT$/ }) }).first();
  t(await arp.count() === 1, "MODE cell, PAT among its modes");
  await arp.selectOption({ label: "PAT" }); await p.waitForTimeout(400);
  t(/PAT/.test(await arp.locator("option:checked").textContent()), "PAT picked");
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
  const row = (i) => p.locator("table.pats tbody tr").nth(i);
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
  // a MIDI file (Jim): two tracks, the one with more notes taken; a step longer; a part too long cut and said
  const smf = (tracks, ppq = 96) => {
    const vlq = (n) => { const o = [n & 127]; while ((n >>= 7)) o.unshift((n & 127) | 128); return o; };
    const trk = (name, notes) => { const ev = [0, 0xFF, 3, name.length, ...Buffer.from(name)]; let t = 0;
      for (const [at, d, nn] of notes) { ev.push(...vlq(at - t), 0x90, nn, 100, ...vlq(d), 0x80, nn, 0); t = at + d; }
      ev.push(0, 0xFF, 0x2F, 0); return [...Buffer.from("MTrk"), 0, 0, (ev.length >> 8) & 255, ev.length & 255, ...ev]; };
    return Buffer.from([...Buffer.from("MThd"), 0, 0, 0, 6, 0, 1, 0, tracks.length, 0, ppq, ...tracks.flatMap(([nm, ns]) => trk(nm, ns))]);
  };
  require("fs").writeFileSync("/tmp/two.mid", smf([["Bass", [[0, 48, 36]]], ["Lead", [[384, 24, 60], [408, 24, 64], [432, 24, 67], [480, 48, 72]]]]));
  await p.evaluate(() => document.querySelector('button[data-tab="patterns"]').click()); await p.waitForTimeout(300);
  await p.locator("table.pats tbody tr").nth(3).locator("button", { hasText: "New pattern" }).click(); await p.waitForTimeout(200);
  await p.setInputFiles('.pat .patbar input[type=file]', "/tmp/two.mid"); await p.waitForTimeout(500);
  const pc = (s, nn) => p.locator(`.pgrid [data-s="${s}"][data-n="${nn}"]`);
  t(/Lead \(4\)/.test(await p.locator(".midrow select").first().locator("option:checked").textContent()) && /on st/.test(await pc(0, 60).getAttribute("class"))
    && /on st/.test(await pc(1, 64).getAttribute("class")) && /on st/.test(await pc(4, 72).getAttribute("class")) && /on/.test(await pc(5, 72).getAttribute("class")), "MIDI: the track with more notes, from its bar, a note a 1/16 step");
  t(/7\/64 events · 8 steps/.test(await p.textContent(".pat .patbar")), "MIDI: 8 steps (to the beat), 7 events");
  await p.locator(".midrow label", { hasText: "A step" }).locator("select").selectOption("1"); await p.waitForTimeout(300);
  t(/4 steps/.test(await p.textContent(".pat .patbar")), "a step = 1/8: half as many steps");
  const long = Array.from({ length: 100 }, (_, i) => [i * 48, 24, 60 + (i % 12)]);
  require("fs").writeFileSync("/tmp/long.mid", smf([["Long", long]]));
  await p.setInputFiles('.pat .patbar input[type=file]', "/tmp/long.mid"); await p.waitForTimeout(500);
  const bar = await p.textContent(".pat .patbar");
  t(/\d+\/64 events/.test(bar) && +bar.match(/(\d+)\/64/)[1] <= 64 && /only its first/.test(await p.textContent(".patmsg")), "a part too long: cut to fit, said: " + bar.match(/\d+\/64 events · \d+ steps/));
  require("fs").writeFileSync("/tmp/bad.mid", Buffer.from("not midi"));
  await p.setInputFiles('.pat .patbar input[type=file]', "/tmp/bad.mid"); await p.waitForTimeout(300);
  t(/not a MIDI file/.test(await p.textContent(".patmsg")), "not a MIDI file: said");
  // a layout with fewer, longer patterns (the editor ready for Core's next bank; ?pl=16x104 only in tests)
  const q = await b.newPage({ viewport: { width: 1200, height: 900 } }); q.on("pageerror", (e) => errs.push(e.message)); q.on("dialog", (d) => d.accept());
  await q.goto("http://localhost:8766/editor/?demo&fw=0.9&pl=16x104"); await q.waitForTimeout(1500);
  await q.click('button[data-tab="patterns"]'); await q.waitForTimeout(400);
  t(/P01-P16/.test(await q.textContent("main")) && await q.locator("table.pats tbody tr").count() === 16 && /up to 104 events/.test(await q.textContent("main")), "1.2.3: P01-P16 of up to 104 events");
  await q.locator("table.pats tbody tr").first().locator("button", { hasText: "New pattern" }).click().catch(() => {});
  await q.selectOption('.pat .patbar label:has-text("Steps") select', "128"); await q.waitForTimeout(200);
  for (let s = 0; s < 104; s += 2) await q.locator(`.pgrid [data-s="${s}"][data-n="60"]`).click();
  const qb = await q.textContent(".pat .patbar b"), qn = +qb.match(/(\d+)\/104/)[1];
  t(qn > 64 && qn <= 104, "1.2.3: more than 64 events in a pattern (" + qb + ")");
  await q.click("#bSend"); await q.waitForTimeout(3500);
  t(!/Send \d/.test(await q.textContent("#bSend")), "1.2.3: sent (the bank of 16 x 104 taken)");
  t(errs.length === 0, "no page errors " + errs.join("; "));
  await b.close();
  console.log(`pattern: ${n} tests OK`);
})().catch((e) => { console.error(e); process.exit(1); });
