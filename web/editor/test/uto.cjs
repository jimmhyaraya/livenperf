const { chromium } = require("playwright");
const assert = require("node:assert/strict");
(async () => {
  const b = await chromium.launch(); const p = await b.newPage({ viewport: { width: 1400, height: 1200 } });
  const errs = []; p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
  await p.goto("http://localhost:8766/editor/?demo&fw=1.4"); await p.waitForTimeout(1500);
  await p.click('#tabs button[data-tab="sounds"]'); await p.waitForTimeout(1500);
  await p.locator("#sb .scard", { hasText: "DEMO PAD" }).click(); await p.locator("#sb .sbact button", { hasText: "To song" }).click(); await p.waitForTimeout(300);
  assert.equal(await p.locator(".uto").count(), 1);
  await p.selectOption(".uto select >> nth=1", "9"); await p.waitForTimeout(200);
  await p.screenshot({ path: "/tmp/smk/uto.png", clip: { x: 0, y: 180, width: 1400, height: 260 } });
  await p.locator(".uto button", { hasText: "Put it here" }).click(); await p.waitForTimeout(500);
  console.log(await p.textContent("#msg"));
  assert.match(await p.textContent("#sb .scard:has-text(\"DEMO PAD\") .scin"), /IN 1 SONG/);
  // two selected -> from place 4
  await p.locator("#sb .scard", { hasText: "DEMO PAD" }).click(); await p.locator("#sb .scard", { hasText: "DEMO BASS" }).click({ modifiers: ["Control"] });
  await p.locator("button", { hasText: "To song (2)" }).click(); await p.waitForTimeout(300);
  await p.selectOption(".uto select >> nth=1", "3"); await p.locator(".uto button", { hasText: "Put the 2" }).click(); await p.waitForTimeout(500);
  console.log(await p.textContent("#msg"));
  assert.match(await p.textContent("#sb .scard:has-text(\"DEMO BASS\") .scin"), /IN 1 SONG/);
  assert.match(await p.textContent("header, body"), /Save to .*\(\d+\)/);
  await p.click('#tabs button[data-tab="set"]'); await p.waitForTimeout(1500);
  const rows = p.locator("#sounds table.snd").first().locator(":scope > tbody > tr:not(.under)");
  for (const k of [3, 4, 9]) console.log(k + 1, (await rows.nth(k).textContent()).replace(/\s+/g, " ").slice(0, 60));
  assert.deepEqual(errs, []); console.log("uto ok"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
