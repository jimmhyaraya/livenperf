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
  const add = p.locator('button:has-text("Add to set"):visible:enabled'); if (await add.count()) await add.first().click(); await p.waitForTimeout(300);
  assert.equal(await p.$eval("#bSend", (x) => x.disabled), false, "Send enabled after a new song");
  await p.click("#bSend"); await p.waitForTimeout(2000);
  assert.match(await p.textContent("#msg"), /^Saved to/, "sent");
  await emu.reload(); await emu.click("#go"); await p.waitForTimeout(5000);
  assert.match(await p.textContent("#msg"), /started again/, "the restart said");
  // the Companion app's PERFORM: {lnp: "midi"} (2-3 bytes, 0x80..0xEF); ready says midi: true
  emu.on("pageerror", (e) => errs.push("emu: " + e.message));
  const ready = await p.evaluate(() => new Promise((res) => {
    addEventListener("message", (e) => { if (e.data && e.data.lnp === "ready") res(e.data); });
    window.open("", "livenperf-emu").postMessage({ lnp: "hello" }, location.origin);   // (the open emulator's window)
    setTimeout(() => res(null), 3000);
  }));
  assert.equal(ready && ready.midi, true, "ready says midi");
  await emu.evaluate(() => { postMessage({ lnp: "midi", bytes: [0x90, 60, 100] }, location.origin); postMessage({ lnp: "midi", bytes: [0xF0, 1, 2] }, location.origin); });
  await p.waitForTimeout(500);
  assert.deepEqual(errs, []);
  console.log("bridge: OK (editor + emulator in the browser)");
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
