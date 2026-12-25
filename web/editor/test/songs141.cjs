// (0.24.0) firmware 1.4.1 (demo fw=1.4.1): songs as references read and shown with their sounds' names (the record keeps
// none), the unit's NAMES (object 96) read and written from the header, no page errors. Served on :8766 as the others
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
(async () => {
  const b = await chromium.launch(); const p = await b.newPage({ viewport: { width: 1400, height: 900 } });
  const errs = []; p.on("pageerror", (e) => errs.push(e.message));
  await p.goto("http://localhost:8766/editor/?demo&fw=1.4.1"); await p.waitForTimeout(2000);
  const dev = () => p.evaluate(() => Array.from(globalThis.__lnpDemo.objs.get(96)));
  assert.deepEqual(await dev(), [0x4E, 0, 0, 0]);
  assert.equal(await p.inputValue("#sNames"), "songs");
  const tx = await p.textContent("#main"); console.log("   ", tx.slice(0, 300).replace(/\s+/g, " "));
  assert.match(tx, /CONVERSION/);
  await p.screenshot({ path: "/tmp/lnp-141.png" });
  await p.selectOption("#sNames", "banks"); await p.waitForTimeout(800);
  assert.deepEqual(await dev(), [0x4E, 1, 0, 0]); assert.match(await p.textContent("body"), /B01/);
  // the unit's choice wins over this browser's on the next read
  await p.evaluate(() => { globalThis.__lnpDemo.objs.set(96, Uint8Array.from([0x4E, 0, 0, 0])); });
  await p.click("#bRead"); await p.waitForTimeout(1500);
  assert.equal(await p.inputValue("#sNames"), "songs"); assert.match(await p.textContent("body"), /S01/);
  assert.deepEqual(errs, []); console.log("songs141: 4 checks OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
