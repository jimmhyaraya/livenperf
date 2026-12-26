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
    // (QA ED27-3) with a song pointing at it, the old place is emptied only once the song is saved
    await p.reload(); await p.waitForTimeout(1500);
    await p.evaluate(async () => { const F = await import("./js/format.js"), o = window.__lnpDemo.objs, L = F.SONG_LAY[5], songs = F.decodeBank(o.get(41), 0, L).map((x) => x), s = songs[0];
      s.v5.pl[0] = { ...s.v5.pl[0], on: true, user: 546, pat: 0 }; s.used = true; o.set(41, F.encodeBank(songs, L)); });
    await p.locator("#bRead").click(); await p.waitForTimeout(3000);
    const oldThere = () => p.evaluate(async () => { const S = await import("./js/soundfile.js"); return !!S.decodeUpBank3(window.__lnpDemo.objs.get(64))[41]; });
    await p.click('#tabs button[data-tab="users"]'); await p.waitForTimeout(2500);
    await p.locator("#uOld button", { hasText: "Move to a free slot" }).click(); await p.waitForTimeout(5000);
    assert.ok(await oldThere(), "not saved yet: the old place stays " + (await p.textContent("#msg")));
    assert.match(await p.locator("#uOld").innerText(), /waiting for the (songs|banks)/);
    await p.locator("#bSend").click(); await p.waitForTimeout(8000);
    assert.ok(!(await oldThere()), "saved: the old place emptied " + (await p.textContent("#msg")));
    assert.deepEqual(errs, []);
    console.log("cz27 page: OK");
  } finally { await b.close(); }
})().catch((e) => { console.error(e); process.exit(1); });
