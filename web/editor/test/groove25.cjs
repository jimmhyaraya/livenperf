// A bank's Groove list is the unit's own (firmware lnp_drum_pick): OFF = drums off, KEYS = on with no groove, then the grooves; what is
// chosen is what is written.   BASE=http://localhost:PORT/editor/ node groove25.cjs   (Playwright, docs/ served)
const { chromium } = require("playwright");
(async () => {
  const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 1280, height: 900 } });
  let bad = 0; const ok = (c, t) => { console.log((c ? "ok   " : "FAIL ") + t); if (!c) bad++; };
  p.on("pageerror", (e) => ok(false, "page error: " + e.message));
  await p.goto((process.env.BASE || "http://localhost:8766/editor/") + "?demo&fw=2.5");
  const S = p.locator("label", { hasText: /^Groove/ }).locator("select").first();
  if (!(await S.count())) { const c = p.getByText("Drums", { exact: true }).first(); if (await c.count()) await c.click(); }
  await S.waitFor({ timeout: 15000 });
  const names = await S.locator("option").allTextContents();
  ok(names[0] === "OFF" && /^KEYS/.test(names[1]) && names.length === 32, "the list: " + names.slice(0, 3).join(", ") + "... " + names.length);
  for (const i of [0, 1, 2, 31, 1, 0]) { await S.selectOption({ index: i }); ok(await S.evaluate((e) => e.selectedIndex) === i, "stays on " + names[i]); }
  await b.close(); console.log(bad ? "groove25: FAIL" : "groove25: OK"); process.exit(bad ? 1 : 0);
})();
