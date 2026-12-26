const { chromium } = require("playwright");
const assert = require("node:assert/strict");
(async () => {
  const b = await chromium.launch(); const p = await b.newPage({ viewport: { width: 1400, height: 1000 } });
  const errs = []; p.on("pageerror", (e) => errs.push(e.message));
  await p.addInitScript(() => localStorage.setItem("lnp.editor.sndview", "list"));   // (the cards say it shorter: "in 16 songs")
  await p.goto("http://localhost:8766/editor/?demo&fw=1.4"); await p.waitForTimeout(1500);
  await p.click('#tabs button[data-tab="sounds"]'); await p.waitForTimeout(5000);
  const used = await p.locator("#sb tbody tr", { hasText: "FACTORY" }).locator("td.uused").allTextContents();
  console.log(used.filter((x) => /S01/.test(x)).length, "factory rows used in S01;", used.filter((x) => !x.trim()).length, "not used");
  assert.ok(used.some((x) => /S01/.test(x)) && used.some((x) => !x.trim()));
  assert.deepEqual(errs, []); console.log("fu ok"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
