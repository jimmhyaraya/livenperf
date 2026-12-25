// SPDX-License-Identifier: GPL-3.0-only
// 0.17 drag and drop (Jim's sketch, 2026-12-13): song places between them and onto other songs, the picker onto a place,
// a LIVEnPERF voice onto a B place, a Juno patch onto the USER list. Demo, then the emulator for the bank and USER.
// Needs Playwright and docs/ served on :8766. Run: NODE_PATH=$(npm root -g) node web/editor/test/dnd.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const fs = require("node:fs");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
const FILE = `static const preset_t JUNO_PRESETS[1] = {
    {"Drop Brass", {2, 40, 10, 0, 50, 20, 1, 64}, {10, 90, 60, 70}, 20, 0, FX(0, 2, 0, 0)},
};
static const juno_x_t JUNO_X[1] = {
    {60, 20, 8, 40, 12, 0, 90, -12, 0},
};`;
(async () => {
  fs.writeFileSync("/tmp/juno_dnd.h", FILE);
  const b = await chromium.launch(), errs = [];
  let p = await b.newPage({ viewport: { width: 1400, height: 1000 } }); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
  await p.goto("http://localhost:8766/editor/?demo&fw=1.1"); await p.waitForTimeout(1500);
  await p.click('button[data-tab="set"]'); await p.waitForTimeout(1500);
  const rows = p.locator("#sounds table.snd").first().locator(":scope > tbody > tr:not(.under)");
  const name = async (k) => (await rows.nth(k).locator("td").nth(1).textContent()).trim();
  const n1 = await name(0), n2 = await name(1);
  const use2 = (await rows.nth(1).locator("td").nth(3).textContent()).trim();
  await rows.nth(1).dragTo(rows.nth(4)); await p.waitForTimeout(400);
  t(await name(4) === n2 && /empty/.test(await name(1)) && (await rows.nth(4).locator("td").nth(3).textContent()).trim() === use2 && /moved to place 5/.test(await p.textContent("#msg")),
    `own 2 dragged onto empty 5 in the same song: moved, its tracks with it (${await name(4)}, ${use2})`);
  await rows.nth(0).dragTo(rows.nth(10)); await p.waitForTimeout(800);
  t(/preset|PRESET|#/.test((await rows.nth(10).textContent())) && /8-16 play the preset/.test(await p.textContent("#msg")), "own 1 onto 11: a reference to its preset, said: " + await rows.nth(10).textContent());
  // (a warning stays until it is closed; what comes after it waits for that)
  await p.locator("#msg").click(); await p.waitForTimeout(200);
  // onto another song of the setlist: the same place there
  const li = p.locator("#lists ol li").nth(1);
  await rows.nth(4).dragTo(li); await p.waitForTimeout(400);
  t(/copied to place 5/.test(await p.textContent("#msg")) && await name(4) === n2, "place 5 dropped on the 2nd song of the set: a copy, " + await p.textContent("#msg"));
  await li.click(); await p.waitForTimeout(600);
  t(await name(4) === n2, "the 2nd song's place 5 is it now");
  // the picker: a row dragged onto a place
  await rows.nth(12).locator("button", { hasText: "Choose" }).click(); await p.waitForTimeout(1500);
  await p.selectOption(".spick select >> nth=1", { label: "FM6" }); await p.waitForTimeout(600);
  await p.locator(".spick table tr").nth(3).dragTo(rows.nth(13)); await p.waitForTimeout(400);
  t(/E6 PRESET 4/.test(await rows.nth(13).textContent()), "picker row dragged onto 14: " + await rows.nth(13).textContent());
  t(!errs.length, "no page errors (demo) " + errs.join(" | "));
  await p.close();
  // the emulator: a LIVEnPERF voice onto B, a Juno patch onto USER
  const ctx = await b.newContext({ viewport: { width: 1400, height: 4000 } });
  p = await ctx.newPage(); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
  await p.goto("http://localhost:8766/editor/");
  const [emu] = await Promise.all([ctx.waitForEvent("page"), p.click("#bEmu")]);
  await emu.waitForLoadState(); await emu.click("#go"); await p.waitForTimeout(6000);
  await p.click('button[data-tab="users"]'); await p.waitForTimeout(4000);
  const bank = p.locator("section.card", { hasText: "J-DX7 bank" }).first();
  await bank.locator("button", { hasText: "LIVEnPERF voices" }).click(); await p.waitForTimeout(1500);
  const bRows = bank.locator("table.snd tr"), cnt = await bRows.count();
  t(cnt === 27, "with the catalog open the bank shows its 27 places (the empty ones to drop on): " + cnt);
  const v = (await p.locator("#fx table tr").nth(4).locator("b").textContent()).trim();
  await p.locator("#fx table tr").nth(4).dragTo(bRows.nth(6)); await p.waitForTimeout(9000);
  t(new RegExp(v).test(await bRows.nth(6).textContent()) && await p.locator("#fx").count() === 1, `voice ${v} dropped on B7: written, the catalog still open`);
  t(new RegExp("played by U\\d+ " + v).test(await bRows.nth(6).textContent()), "and its USER sound made: " + (await bRows.nth(6).textContent()).replace(/\s+/g, " "));
  await p.setInputFiles('#juno input[type=file], section:has-text("Juno patches") input[type=file]', "/tmp/juno_dnd.h"); await p.waitForTimeout(500);
  const users = p.locator("section.card", { hasText: "User presets" }).first();
  await p.locator("#juno table tr").first().dragTo(users.locator("h2")); await p.waitForTimeout(6000);
  await p.click('button[data-tab="sounds"]'); await p.waitForTimeout(2500);
  t(/DROP BRASS/.test(await p.textContent("#sb")), "Juno patch dropped on the USER card: a USER sound (in the Sounds tab)");
  t(!errs.length, "no page errors " + errs.join(" | "));
  console.log(`dnd: ${n} tests OK`); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
