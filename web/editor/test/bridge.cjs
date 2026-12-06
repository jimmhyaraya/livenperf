// SPDX-License-Identifier: GPL-3.0-only
// The editor and the emulator in a browser (the postMessage bridge), as a person uses them: connect, read, a new
// song, Send enabled; the emulator reloaded -> the editor says so. Needs Playwright and docs/ served on :8766
// (cd docs && python3 -m http.server 8766). Run: node web/editor/test/bridge.cjs  (QA 0.2.7: the bridge broke)
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
(async () => {
  const b = await chromium.launch(); const ctx = await b.newContext();
  const p = await ctx.newPage(); p.on("dialog", (d) => d.accept());
  const errs = []; p.on("pageerror", (e) => errs.push(e.message));
  await p.goto("http://localhost:8766/editor/");
  const [emu] = await Promise.all([ctx.waitForEvent("page"), p.click("#bEmu")]);
  await emu.waitForLoadState(); await emu.click("#go"); await p.waitForTimeout(5000);
  assert.match(await p.textContent("#msg"), /^Read:/, "connected and read");
  await p.click("#bNew"); await p.fill("#song input", "UNO"); await p.press("#song input", "Tab");
  await p.click('button:has-text("Add to set")'); await p.waitForTimeout(300);
  assert.equal(await p.$eval("#bSend", (x) => x.disabled), false, "Send enabled after a new song");
  await p.click("#bSend"); await p.waitForTimeout(2000);
  assert.match(await p.textContent("#msg"), /^Sent:/, "sent");
  await emu.reload(); await emu.click("#go"); await p.waitForTimeout(5000);
  assert.match(await p.textContent("#msg"), /started again/, "the restart said");
  assert.deepEqual(errs, []);
  console.log("bridge: OK (editor + emulator in the browser)");
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
