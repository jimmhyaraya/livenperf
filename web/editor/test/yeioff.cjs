// SPDX-License-Identifier: GPL-3.0-only
// (0.43.4) Without this browser's "lnp-ed-yei" a Yei Edition is turned away: its page does not open: it is only asked who it is (INFO).
//   NODE_PATH=$(npm root -g) BASE=http://localhost:PORT/editor/ (ye-sysex.c's wasm served at /ysx.wasm) node test/yeioff.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), path = require("node:path");
const BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const b = await chromium.launch(), errs = []; let n = 0;
  try {
    for (const [lang, re] of [["en", /runs the LIVEnPERF Yei Edition.*\/yei\/editor\//], ["es", /tiene la LIVEnPERF Yei Edition.*\/yei\/editor\//]]) {
      const p = await b.newPage(); p.on("pageerror", (e) => errs.push(e.message));
      await p.addInitScript(() => { window.__yeiOff = true; }); await p.addInitScript({ path: path.join(__dirname, "ye-midi.js") }); await p.addInitScript((l) => localStorage.setItem("lnp-ed-lang", l), lang);
      await p.goto(BASE); await p.waitForTimeout(300); await p.click("#bUsb");
      await p.waitForFunction((s) => new RegExp(s).test(document.querySelector("#msg").textContent), re.source, { timeout: 60000 }); await p.waitForTimeout(800);
      assert.equal(await p.locator(".yecard").count(), 0); assert.ok((await p.evaluate(() => window.__yeLog)).every((c) => c === 1), "only INFO, the connection's own hello");
      n++; console.log("ok -", lang + ": turned away with the message; only asked who it is"); await p.close();
    }
    assert.deepEqual(errs, []);
  } finally { await b.close(); }
  console.log(`yeioff: ${n} checks OK`);
})().catch((e) => { console.error(e); process.exit(1); });
