const { chromium } = require("playwright");
const assert = require("node:assert/strict");
(async () => {
  const b = await chromium.launch(); const p = await b.newPage({ viewport: { width: 1400, height: 1400 } });
  const errs = []; p.on("pageerror", (e) => errs.push(e.message)); const dl = []; p.on("dialog", (d) => { dl.push(d.message()); d.accept(); });
  await p.goto("http://localhost:8766/editor/?demo&fw=1.4"); await p.waitForTimeout(1500);
  // DEMO PAD into song 1 place 10 so the warning names it
  await p.click('#tabs button[data-tab="sounds"]'); await p.waitForTimeout(3000);
  await p.locator("#sb tr", { hasText: "DEMO PAD" }).locator("button", { hasText: "To song" }).click();
  await p.selectOption(".uto select >> nth=1", "9"); await p.locator(".uto button", { hasText: "Put it here" }).click(); await p.waitForTimeout(400);
  await p.locator("#sb tr", { hasText: "DEMO PAD" }).locator("button", { hasText: "Edit" }).click(); await p.waitForTimeout(4000);
  assert.equal(await p.locator(".uEd .sed").count(), 1, "editor open");
  console.log((await p.textContent(".uEd .sed h3")), "|", await p.textContent(".uEd .sed p.note"));
  await p.fill(".uEd .sed input[type=text]", "PAD JIM"); 
  await p.locator(".uEd .sed button", { hasText: "+1" }).first().click(); await p.waitForTimeout(800);
  await p.screenshot({ path: "/tmp/smk/ued.png" });
  await p.locator(".uEd button", { hasText: "Save to U01" }).click(); await p.waitForTimeout(2500);
  console.log(dl); console.log(await p.textContent("#msg"));
  assert.equal(await p.locator(".uEd").count(), 0, "closed");
  assert.match(await p.textContent("#sb tbody"), /PAD JIM/);
  // reopen: TRANS +1 kept
  await p.locator("#sb tr", { hasText: "PAD JIM" }).locator("button", { hasText: "Edit" }).click(); await p.waitForTimeout(4000);
  const tv = await p.textContent(".uEd output.tval"); console.log("trans", tv); assert.match(tv, /\+1/);
  // leave the tab: not changed -> closes silently
  await p.click('#tabs button[data-tab="set"]'); await p.waitForTimeout(1500);
  await p.click('#tabs button[data-tab="sounds"]'); await p.waitForTimeout(800);
  assert.equal(await p.locator(".uEd").count(), 0);
  assert.deepEqual(errs, []); console.log("ued ok"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
