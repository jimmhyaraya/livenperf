// SPDX-License-Identifier: GPL-3.0-only
// "Move to another unit" in the page (Playwright, the demo): take from a demo FM-1, connect a demo SMK-37, send.
// Needs the site served (cd docs && python3 -m http.server 8766). Run: node web/editor/test/move.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
(async () => {
  const b = await chromium.launch(); const p = await b.newPage();
  const errs = []; p.on("pageerror", (e) => errs.push(e.message));
  const dialogs = []; p.on("dialog", (d) => { dialogs.push(d.message()); d.accept(); });
  await p.goto("http://localhost:8766/editor/?demo"); await p.waitForTimeout(1500);
  await p.click('#tabs button[data-tab="backup"]');
  assert.match(await p.textContent("main"), /Take everything from this FM-1/);
  await p.click('button:has-text("Take everything")'); await p.waitForTimeout(1500);
  assert.match(await p.textContent("#msg"), /Taken from the FM-1/);
  await p.click("#bOff"); await p.waitForTimeout(300);
  assert.match(await p.textContent("main"), /Send to the other unit/);
  await p.evaluate(() => history.replaceState(null, "", "?board=1"));
  await p.click("#bDemo"); await p.waitForTimeout(1500);
  await p.click('#tabs button[data-tab="backup"]');
  const btn = p.locator('button:has-text("Send to this SMK-37")'); assert.equal(await btn.count(), 1, "the button names the SMK-37");
  assert.match(await p.textContent("main"), /Taken from the FM-1 at/);
  await btn.click(); await p.waitForTimeout(3000);
  assert.ok(dialogs.some((m) => /Replace the songs.*SMK-37 with the FM-1's/.test(m) && /SMK-37's pedal map.*faders stay/.test(m)), dialogs.join(" | "));
  assert.match(await p.textContent("#msg"), /Done: the SMK-37 has it/);
  await p.click("#bLang");
  assert.match(await p.textContent("main"), /Pasar a otro equipo/);
  assert.deepEqual(errs, []);
  console.log("move: OK (FM-1 demo -> SMK-37 demo, the SMK's maps kept)");
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
