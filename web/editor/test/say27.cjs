// SPDX-License-Identifier: GPL-3.0-only
// Every engine's knobs on a 2.7 (?demo&fw=2.7): the panel's names whole in their cells and its 0.0 .. 10; on a 2.6, as they were.
//   NODE_PATH=$(npm root -g) BASE=http://localhost:PORT/editor/ [SHOT=prefix] node test/say27.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const { PANELS } = await import("../js/panels27.js"), b = await chromium.launch(), errs = [];
  await Promise.all([[1360, "2.7", "en"], [390, "2.7&board=1", "es"], [1360, "2.6", "en"]].map(async ([w, fw, lang]) => {
    const p = await b.newPage({ viewport: { width: w, height: 1000 } }), at = `${fw} ${w}: `; p.on("pageerror", (e) => errs.push(at + e.message)); p.on("dialog", (d) => d.accept());
    await p.addInitScript((l) => localStorage.setItem("lnp-ed-lang", l), lang); await p.goto(BASE + "?demo&fw=" + fw); await p.waitForFunction(() => globalThis.__lnpDemo && !document.querySelector("#msg.wait")); await p.waitForTimeout(900);
    await p.click("#tabs [data-tab=sounds]"); await p.waitForTimeout(900); await p.selectOption("select.origsel", "user"); await p.waitForTimeout(500); await p.locator("#sb .scard, #sb tbody tr").first().dblclick(); await p.waitForSelector(".sed .sedgrid"); await p.waitForTimeout(900);
    const eng = p.locator(".sed select", { has: p.locator("option", { hasText: /^J-PRO/ }) }).first(), opts = await eng.locator("option").evaluateAll((x) => x.map((o) => [o.value, o.textContent.trim()])); let n = 0;
    for (const [v, name] of opts) {
      if (!v || name === "-" || /DRUM/i.test(name)) continue; await eng.selectOption(v); await p.waitForTimeout(700); n++;
      const cells = await p.locator(".sed .vc").evaluateAll((x) => x.map((e) => { const l = e.querySelector(".vclab"), t = e.querySelector(".vcval"); return { l: l.textContent.toUpperCase(), t: t ? t.textContent : "", over: l.scrollWidth > l.clientWidth + 1 || !!t && t.scrollWidth > t.clientWidth + 1, cls: e.closest("[class*=sc-]")?.className || "" }; }));
      assert.ok(cells.length > 10, at + name); for (const c of cells) assert.ok(!/undefined|NaN|null/.test(c.t), at + name + " " + c.l + " " + c.t);
      const labels = cells.map((c) => c.l), cut = cells.filter((c) => c.over).map((c) => c.l + "=" + c.t); assert.deepEqual(cut, [], at + name + ": whole");
      const pn = PANELS[name]; if (pn && fw !== "2.6" && name !== "J-PRO") for (const [id, l] of Object.entries(pn)) if (+id >= 64 && +id < 72) assert.ok(labels.includes(l), at + name + " " + l);
      if (fw === "2.6") assert.ok(!cells.some((c) => /^\d\.\d$/.test(c.t)), at + name);
      if (process.env.SHOT && ["J-106", "J-8", "J-DX7", "J-B3"].includes(name)) await p.screenshot({ path: `${process.env.SHOT}${name}-${fw.slice(0, 3)}-${w}.png` });
    }
    assert.ok(n > 20, at + n); console.log("ok -", at + n + " engines"); await p.close();
  }));
  assert.deepEqual(errs, []); console.log("say27 (page): OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
