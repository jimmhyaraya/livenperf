// SPDX-License-Identifier: GPL-3.0-only
// Two versions of a sound, A and B: the one shown plays, is edited and is saved; in both editions.
//   NODE_PATH=$(npm root -g) BASE=http://localhost:PORT/editor/ (/ysx.wasm next to it) [SHOTS=dir] node test/ab.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), path = require("node:path"); const BASE = process.env.BASE || "http://localhost:8766/editor/", SHOTS = process.env.SHOTS; let n = 0; const ok = (w) => { n++; console.log("ok -", w); };
(async () => {
  const b = await chromium.launch(), cx = await b.newContext({ viewport: { width: 1360, height: 900 } }), errs = [];
  const page = async (ye, q) => { const p = await cx.newPage(); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept()); if (ye) await p.addInitScript({ path: path.join(__dirname, "ye-midi.js") }); await p.goto(BASE + (q || "")); if (ye) { await p.waitForTimeout(300); await p.click("#bUsb"); await p.waitForSelector(".yecard", { timeout: 60000 }); } else await p.waitForTimeout(2500); return p; };
  const turn = async (p, i, key) => { await p.locator(".sed .kn [role=slider], .sed [role=slider]").nth(i).focus(); for (let k = 0; k < 5; k++) await p.keyboard.press(key); await p.waitForTimeout(600); }, abn = (p) => p.textContent(".abn"), go = async (p, x) => { await p.locator(".abctl button", { hasText: new RegExp(`^${x}$`) }).click(); await p.waitForFunction((t) => { const e = document.querySelector(".abctl button.on"); return e && e.textContent === t; }, x); await p.waitForTimeout(300); };
  const run = async (p, vals, who, key = "ArrowDown") => {
    const v0 = await vals(p); assert.equal(await abn(p), "A = B"); await turn(p, 0, key); await turn(p, 1, key); const v1 = await vals(p); assert.notDeepEqual(v1, v0); assert.match(await abn(p), /values? differ/);
    await go(p, "B"); assert.deepEqual(await vals(p), v0, who + ": B is as it was opened"); await go(p, "A"); assert.deepEqual(await vals(p), v1, who + ": A as it was left"); if (SHOTS) await p.screenshot({ path: path.join(SHOTS, `ab-${who}.png`) });
    await p.locator(".abctl button", { hasText: "A > B" }).click(); assert.equal(await abn(p), "A = B"); await go(p, "B"); assert.deepEqual(await vals(p), v1); return { v0, v1 };
  };
  try {
    const y = await page(true), yv = (p) => p.evaluate(() => { const e = window.__ye, f = [0xF0, 0x7D, 0x46, 0x4C, 29, 0, 0xF7]; new Uint8Array(e.memory.buffer, e.web_sysex_buf(), f.length).set(f); const k = e.web_sysex(f.length); return Array.from(new Uint8Array(e.memory.buffer, e.web_sysex_out(), k)).slice(8); });
    for (const s of ["J-PRO", "J-DX7", "J-106"]) { await y.locator(".yesyn button", { hasText: new RegExp(`^${s}$`) }).click(); await y.waitForFunction((x) => { const e = document.querySelector(".yehead .chip.eng"); return e && e.textContent === x; }, s); await y.waitForTimeout(400); await run(y, yv, s); await y.locator(".yehead button", { hasText: "Undo changes" }).first().click(); await y.waitForTimeout(500); } ok("the Yei Edition: three synths, on the unit as on the page");
    const l = await page(false, "?demo&fw=2.7"), lv = (p) => p.evaluate(() => window.__lnpDemo.trk.flatMap((t) => Array.from(t.p)));
    await l.click('#tabs button[data-tab="sounds"]'); await l.waitForTimeout(800); await l.locator("#sb [data-hk], #sb .card5, #sb .scard", { hasText: /U\d\d/ }).first().dblclick(); await l.waitForSelector(".sedhead .abctl"); await l.waitForTimeout(600); await run(l, lv, "USER", "ArrowUp"); ok("a USER preset of LIVEnPERF's");
    assert.deepEqual(errs, []); console.log(`ab: ${n} OK`);
  } finally { await b.close(); }
})().catch((e) => { console.error(e.message.slice(0, 1200), "\n", (e.stack || "").split("\n").filter((l) => /ab\.cjs/.test(l)).join("\n")); process.exit(1); });
