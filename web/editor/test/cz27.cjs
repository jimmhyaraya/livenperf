// (2.7) a USER sound of before in the envelopes' bank: shown apart, moved only when asked, the old place emptied after the copy reads back
const assert = require("node:assert"), { chromium } = require("playwright"), BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const b = await chromium.launch(), p = await b.newPage(), errs = [], said = []; p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => { said.push(d.message()); d.accept(); });
  try {
    await p.goto(BASE + "?demo&fw=2.7"); await p.waitForTimeout(1500);
    await p.click('#tabs button[data-tab="users"]'); await p.waitForTimeout(2000);
    await p.evaluate(async () => { const S = await import("./js/soundfile.js"), o = window.__lnpDemo.objs; o.set(64, S.putCzRecords(o.get(64), new Map([[0, Uint8Array.from({ length: 90 }, (_, i) => (i ? 0 : 0xC5))]]))); });
    await p.locator("button", { hasText: /Read again/i }).first().click(); await p.waitForTimeout(2500);
    const old = p.locator("#uOld"); assert.match(await old.innerText(), /U546[\s\S]*DEMO LAST/);
    assert.match(await p.locator("#uSum").innerText(), /USER 1-504/i);
    await old.locator("button", { hasText: "Move to a free slot" }).click(); await p.waitForTimeout(5000);
    assert.equal(await p.locator("#uOld").count(), 0, "moved: " + (await p.textContent("#msg")) + said.join("|"));
    const [n, env] = await p.evaluate(async () => { const S = await import("./js/soundfile.js"), o = window.__lnpDemo.objs; let n = []; for (let id = 52; id < 64; id++) n.push(...S.decodeUpBank3(o.get(id)).filter((r) => r && r.name === "DEMO LAST"));
      return [n.length, S.czRecords([o.get(64)]).size]; });
    assert.equal(n, 1); assert.equal(env, 1, "the envelope beside it stays");
    assert.deepEqual(errs, []);
    console.log("cz27 page: OK");
  } finally { await b.close(); }
})().catch((e) => { console.error(e); process.exit(1); });
