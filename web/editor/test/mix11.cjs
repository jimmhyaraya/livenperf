// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF 1.1 (Core 7a6c4b8 / 0f67c4e): a song keeps only its sounds' level and pan (and the arp on MODE PAT). A song's sound
// edited in the editor: said; Done with other changes asks to keep them as a USER sound the song then plays, or drops them.
// Needs Playwright and docs/ served on :8766. Run: NODE_PATH=$(npm root -g) node web/editor/test/mix11.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
(async () => {
  const b = await chromium.launch(); const errs = [];
  const page = async (q) => {
    const p = await b.newPage(); p.on("pageerror", (e) => errs.push(e.message));
    p.answers = []; p.dialogs = [];
    p.on("dialog", (d) => { p.dialogs.push(d.message()); const a = p.answers.shift(); if (a === false) d.dismiss(); else d.accept(a === undefined || a === true ? undefined : a); });
    await p.goto("http://localhost:8766/editor/?demo" + (/fw=/.test(q) ? "" : "&fw=0.9") + q); await p.waitForTimeout(1500);
    await p.click('button[data-tab="set"]'); await p.waitForTimeout(500);
    return p;
  };
  // (0.19: knobs) the envelope's first knob: its value (aria-valuenow), set with the arrow keys
  const env = (p) => {
    const k = p.locator('.sed .vc[aria-label="ATTACK"]').first();
    return { inputValue: () => k.getAttribute("aria-valuenow"),
      fill: async (v) => { const cur = +(await k.getAttribute("aria-valuenow")); await k.focus(); for (let i = 0; i < Math.abs(+v - cur); i++) await k.press(+v > cur ? "ArrowUp" : "ArrowDown"); } };
  };
  const open = async (p) => { await p.locator('#sounds button:has-text("Edit")').first().click(); await p.waitForTimeout(1500); };
  const done = async (p) => { await p.locator('.sed button:has-text("Done")').click(); await p.waitForTimeout(2500); };
  // 1.1: no parts (Jim 2026-12-11): no Parts card, the sounds say which track plays them
  let p = await page("&fw=1.1");
  t(!(await p.isVisible("text=Add part")) && (await p.locator("section.card h2", { hasText: /^Parts/ }).count()) === 0, "1.1: no Parts card, no 'Add part'");
  t(/used by T1/.test(await p.textContent("#sounds")) && /16 sounds/.test(await p.textContent("#sounds")), "1.1: the sounds list says 'used by T1' and that there are no parts");
  await p.close();
  p = await page("");
  t(await p.isVisible("text=Add part") && /used by P1·T1/.test(await p.textContent("#sounds")), "before 1.1: the Parts card and 'used by P1·T1' as before");
  await p.close();
  // 1.1 (0.22, Jim's way 1): a song's sound shows only what the song keeps; its sound is edited as a USER sound
  p = await page("&fw=1.1");
  await open(p);
  t(/keeps only its level and pan/.test(await p.textContent(".sed")) && await p.locator(".sedmix").count() === 1, "1.1: the song's sound: only level and pan (and the pattern), said");
  t(await p.locator(".sedmix fieldset", { hasText: "ENV" }).count() === 0, "1.1: no envelope, no engine knobs in the song");
  p.answers.push("MY SOUND");
  await p.locator('.sed button:has-text("Save as USER and edit")').click(); await p.waitForTimeout(5000);
  t(/USER/.test(p.dialogs[0] || "") && await p.locator(".uEd .sed").count() === 1 && (await p.inputValue(".uEd input[type=text]")) === "MY SOUND", "Save as USER and edit: named, then open in the Sounds tab: " + p.dialogs.join(" | "));
  await p.locator(".sedid .crumb").first().click(); await p.waitForTimeout(1500);   // (the sound page hides the tabs: back to the list first)
  await p.click('button[data-tab="set"]'); await p.waitForTimeout(1500);
  await open(p);
  t(await p.locator('.sed button', { hasText: /Edit the sound \(U\d\d\)/ }).count() === 1, "opened again: it plays the USER sound, 'Edit the sound (Uxx)'");
  await done(p);
  t(p.dialogs.length === 1, "no change: no question");
  await p.close();
  // before 1.1: no note, no question
  p = await page("");
  await open(p);
  const r3 = env(p), x0 = +(await r3.inputValue());
  await r3.fill(String(x0 > 10 ? x0 - 10 : x0 + 10)); await p.waitForTimeout(600);
  t(!/keeps only/.test(await p.textContent(".sed")), "before 1.1: no note");
  await done(p);
  t(p.dialogs.length === 0, "before 1.1: Done asks nothing (the song keeps it all)");
  await p.close();
  t(errs.length === 0, "no page errors " + errs.join(" | "));
  await b.close();
  console.log(`mix11: ${n} tests OK`);
})().catch((e) => { console.error(e); process.exit(1); });
