// SPDX-License-Identifier: GPL-3.0-only
// A BANK ORDER row dragged while the presets are still loading (the card is drawn again under the drag) moves all the same.
//   NODE_PATH=$(npm root -g) BASE=http://localhost:PORT/editor/ node test/dragload.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict");
(async () => {
  const b = await chromium.launch();
  try {
    for (const wait of [1500, 9000]) {
      const p = await b.newPage({ viewport: { width: 1280, height: 2200 } });
      await p.goto((process.env.BASE || "http://localhost:8766/editor/") + "?demo&fw=2.2"); await p.waitForTimeout(wait);
      const L = p.locator("#lists section:nth-child(1) ol.list li"), names = () => L.evaluateAll((x) => x.slice(0, 3).map((e) => e.querySelector(".nm").textContent));
      const was = await names(), a = await L.nth(0).boundingBox(), z = await L.nth(2).boundingBox(), x = a.x + 60, y = a.y + a.height / 2, y2 = z.y + z.height / 2;
      await p.mouse.move(x, y); await p.waitForTimeout(250); await p.mouse.down();
      for (let i = 1; i <= 15; i++) { await p.mouse.move(x, y + (y2 - y) * i / 15); await p.waitForTimeout(30); }
      await p.mouse.move(x + 3, y2 + 2); await p.waitForTimeout(100); await p.mouse.up(); await p.waitForTimeout(500);
      assert.deepEqual(await names(), [was[1], was[2], was[0]], `after ${wait} ms`);
      await p.close();
    }
    console.log("dragload: OK");
  } finally { await b.close(); }
})().catch((e) => { console.error(e); process.exit(1); });
