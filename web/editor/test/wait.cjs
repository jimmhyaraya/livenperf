// SPDX-License-Identifier: GPL-3.0-only
// The result of a restore or a move is on screen by itself (QA Web QW-24-1; Playwright, the demo).   BASE=<.../editor/> node wait.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict");
(async () => {
  const b = await chromium.launch(), p = await b.newPage(), errs = []; p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
  await p.goto((process.env.BASE || "http://localhost:8766/editor/") + "?demo&fw=2.2"); await p.waitForTimeout(1500); await p.click('#tabs button[data-tab="backup"]');
  const [d] = await Promise.all([p.waitForEvent("download"), p.click('main button:has-text("Back up")')]);
  await p.locator("main input[type=file]").last().setInputFiles(await d.path()); await p.waitForTimeout(500);
  await p.click('main button.primary:text-is("Restore")'); await p.waitForTimeout(3500);
  assert.ok(await p.isVisible("#msg")); assert.match(await p.textContent("#msg"), /^Restored/);
  await p.click('button:has-text("Take everything")'); await p.waitForTimeout(1500); await p.click('button:has-text("Send to this")'); await p.waitForTimeout(3500);
  assert.ok(await p.isVisible("#msg")); assert.match(await p.textContent("#msg"), /^Done/);
  // (QW-24-4) an old error does not cover the next action's result; a tab or the language leaves it
  const bad = require("node:path").join(require("node:os").tmpdir(), "lnp-bad.json"), E = /not a LIVEnPERF backup/; require("node:fs").writeFileSync(bad, "{oops");
  await p.setInputFiles("#fOpen", bad); await p.waitForTimeout(900); assert.match(await p.textContent("#msg"), E);
  await p.click('#tabs button[data-tab="backup"]'); await p.click("#bLang"); await p.click("#bLang"); assert.match(await p.textContent("#msg"), E); assert.ok(await p.isVisible("#msg"));
  await p.click('main button:has-text("Back up")'); await p.waitForTimeout(1500); assert.doesNotMatch(await p.textContent("#msg"), E);
  assert.deepEqual(errs, []); console.log("wait: OK"); await b.close();
})().catch((e) => { console.error(e.message); process.exit(1); });
