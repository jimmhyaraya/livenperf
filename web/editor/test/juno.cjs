// SPDX-License-Identifier: GPL-3.0-only
// Juno patches (Jr-106's juno_patches.h, the person's own download) into USER sounds on DCO, against the emulator.
// The file here is made up (two invented patches in the same layout): LIVEnPERF never ships the Jr-106 patches.
// Needs Playwright and docs/ served on :8766. Run: NODE_PATH=$(npm root -g) node web/editor/test/juno.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const fs = require("fs");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
const FILE = `/* made up for the test */
static const preset_t JUNO_PRESETS[2] = {
    {"Test Brass", {2, 40, 10, 0, 50, 20, 1, 64}, {10, 90, 60, 70}, 20, 0, FX(0, 2, 0, 0)},
    {"Test \\"Lead\\"", {1, 126, 0, 5, 80, 40, 3, 64}, {0, 50, 127, 30}, -40, 1, FX(0, 0, 0, 0)},
};
static const juno_x_t JUNO_X[2] = {
    {60, 20, 8, 40, 12, 0, 90, -12, 0},
    {30, 0, 0, 0, 0, 0, 80, 0, 0},
};`;
(async () => {
  fs.writeFileSync("/tmp/juno_test.h", FILE);
  const b = await chromium.launch(); const ctx = await b.newContext();
  const p = await ctx.newPage(); const errs = []; p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
  await p.goto("http://localhost:8766/editor/");
  const [emu] = await Promise.all([ctx.waitForEvent("page"), p.click("#bEmu")]);
  await emu.waitForLoadState(); await emu.click("#go"); await p.waitForTimeout(5000);
  await p.click('button[data-tab="users"]'); await p.waitForTimeout(3000);
  t(/Jr-106/.test(await p.textContent("main")) && await p.locator('a[href="https://github.com/fabiolopesmusic/Jr-106"]').count() === 1, "Library: the Juno card, a link to Jr-106 only");
  await p.setInputFiles('#juno input[type=file], section:has-text("Juno patches") input[type=file]', "/tmp/juno_test.h"); await p.waitForTimeout(500);
  t(/2 patches/.test(await p.textContent("#juno")) && /A02/.test(await p.textContent("#juno")) && /Test "Lead"/.test(await p.textContent("#juno")), "the file read: 2 patches, A01-A02, names");
  await p.locator('#juno tr', { hasText: "Test Brass" }).locator("button", { hasText: "Hear" }).click(); await p.waitForTimeout(4000);
  t(/Test Brass: play the keys/.test(await p.textContent("#msg")) && /♪ playing/.test(await p.textContent("#juno")), "Hear: the patch plays before any USER is made: " + await p.textContent("#msg"));
  await p.locator('#juno button:has-text("Stop")').click(); await p.waitForTimeout(2500);
  t(!/♪ playing/.test(await p.textContent("#juno")), "Stop: the track back");
  await p.selectOption("#juno select", "brass"); await p.waitForTimeout(300);
  t(await p.locator("#juno table tr").count() === 1 && /Test Brass/.test(await p.textContent("#juno table")), "kind Brass: only the brass patch");
  await p.selectOption("#juno select", ""); await p.fill("#juno input[type=search]", "lead"); await p.waitForTimeout(300);
  t(await p.locator("#juno table tr").count() === 1 && /Lead/.test(await p.textContent("#juno table")), "search 'lead': one");
  await p.fill("#juno input[type=search]", ""); await p.waitForTimeout(300);
  const before = (await p.textContent("main")).match(/(\d+) USER slots free/)[1];
  await p.locator('#juno button:has-text("Tick the ones shown")').click();
  await p.locator('#juno button:has-text("Make 2 USER presets")').click(); await p.waitForTimeout(6000);
  t(/2 Juno patch\(es\) are USER presets now/.test(await p.textContent("#msg")), "written: " + await p.textContent("#msg"));
  await p.click('button[data-tab="sounds"]'); await p.waitForTimeout(2500);
  t(/TEST BRASS/i.test(await p.textContent("#sb")) && /J-106/.test(await p.textContent("#sb")), "the USER list (Presets tab) shows them on J-106 (DCO before 2.6)");
  t(errs.length === 0, "no page errors " + errs.join("; "));
  await b.close();
  console.log(`juno: ${n} tests OK (free before: ${before})`);
})().catch((e) => { console.error(e); process.exit(1); });
