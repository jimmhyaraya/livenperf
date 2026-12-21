// SPDX-License-Identifier: GPL-3.0-only
// 2.5's user drum kits in the page (Playwright, the demo). BASE: where docs/ is served.   node web/editor/test/kits25.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), fs = require("node:fs");
const BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const b = await chromium.launch(), errs = [], asked = [];
  const open = async (q) => { const p = await b.newPage(); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => { asked.push(d.message()); d.accept(); }); await p.goto(BASE + q); await p.waitForTimeout(1500); return p; };
  const tab = (p, t) => p.click(`#tabs button[data-tab="${t}"]`), msg = (p) => p.textContent("#msg");
  const p = await open("?demo&fw=2.5");
  await tab(p, "sounds"); await p.waitForSelector("#drums5"); await p.waitForTimeout(600);
  const sel = p.locator("#drums5 select").first(), opts = await sel.locator("option").allTextContents();
  assert.ok(opts.includes("K1 BOOMY") && opts.includes("K3 909MIX") && !opts.some((o) => /^K2 /.test(o)), opts.join());
  assert.equal(await sel.evaluate((e) => e.selectedOptions[0].textContent), "K3 909MIX");
  if (process.env.SHOT) await p.locator("#drums5").screenshot({ path: process.env.SHOT });
  await sel.selectOption({ label: "K1 BOOMY" }); await p.waitForTimeout(200);
  assert.equal(await p.locator("#drums5 select").first().evaluate((e) => e.selectedOptions[0].textContent), "K1 BOOMY");
  const save = async (q, sel2) => { const [d] = await Promise.all([q.waitForEvent("download"), q.click(sel2)]); return d.path(); };
  const src = await open("?demo&fw=2.5"), set = await save(src, "#bSave"); await tab(src, "backup");
  const bk = await save(src, 'main button:has-text("Back up")');
  for (const [f, ids] of [[set, [99, 100]], [bk, [99, 100]]]) { const o = JSON.parse(fs.readFileSync(f)).objects.map((x) => x.id); assert.ok(ids.every((i) => o.includes(i)), o.join()); }
  const restore = async (q) => { await tab(q, "backup"); await q.locator('input[type=file]').evaluateAll((l) => l.forEach((x, i) => { x.dataset.n = i; }));
    for (const x of await q.locator("main input[type=file]").all()) { await x.setInputFiles(bk).catch(() => {}); await q.waitForTimeout(300); if (await q.locator('main button:has-text("Restore")').count()) break; }
    asked.length = 0; await q.locator('main button:has-text("Restore")').last().click(); await q.waitForTimeout(3500); return msg(q); };
  // onto the same demo: its kits are the file's, nothing asked about them, nothing to say
  let q = await open("?demo&fw=2.5"), m = await restore(q);
  assert.match(m, /user drum kits/); assert.match(m, /drum tuning/); assert.doesNotMatch(m, /untuned|factory kit/); assert.ok(!asked.some((x) => /are replaced\. These are lost/.test(x)), asked.join(" | "));
  // onto a 2.4: the kits they came from
  q = await open("?demo&fw=2.4"); m = await restore(q);
  assert.match(m, /now play the factory kit theirs was copied from.*CONVERSION, HUIR DE HORA/); assert.match(m, /untuned/);
  await q.click("#bLang"); assert.match(await msg(q), /kit de fábrica del que se copió/);
  // a set file on a 2.4: the same, said when it opens
  q = await open("?demo&fw=2.4"); await q.setInputFiles("#fOpen", set).catch(async () => { await q.locator("header input[type=file], input[type=file]").first().setInputFiles(set); }); await q.waitForTimeout(500);
  assert.match(await msg(q), /factory kit theirs was copied from/);
  assert.deepEqual(errs, []); console.log("kits25 (page): OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
