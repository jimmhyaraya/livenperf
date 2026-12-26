const { chromium } = require("playwright");
const assert = require("node:assert/strict");
(async () => {
  const b = await chromium.launch(); const p = await b.newPage({ viewport: { width: 1400, height: 900 } });
  const errs = []; p.on("pageerror", (e) => errs.push(e.message));
  // (an old unit, 1.4: SETUP NAMES > BANKS says "bank" everywhere; from 2.1 on there is no choice)
  await p.goto("http://localhost:8766/editor/?demo&fw=1.4"); await p.waitForTimeout(2000);
  await p.selectOption("#sNames", "banks"); await p.waitForTimeout(500);
  const tx = await p.textContent("body"); console.log(tx.match(/Bank list|B01|Banks/g)?.slice(0, 5));
  assert.match(tx, /B01/); assert.doesNotMatch(await p.textContent("#tabs"), /Set & songs/);
  await p.click("#bLang"); await p.waitForTimeout(500); console.log((await p.textContent("#lists")).slice(0, 200));
  await p.selectOption("#sNames", "songs"); await p.waitForTimeout(300); assert.match(await p.textContent("body"), /S01/);
  assert.deepEqual(errs, []); console.log("bk ok"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
