// SPDX-License-Identifier: GPL-3.0-only
// A preset from a Yei Edition to a LIVEnPERF and back, and the other way round, by the two pages of the editor (the YE over USB-MIDI against its real
// SysEx code, LIVEnPERF as the demo).   NODE_PATH=$(npm root -g) BASE=http://localhost:PORT/editor/ (/ysx.wasm next to it) node test/transfer.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), path = require("node:path"), fs = require("node:fs"); const BASE = process.env.BASE || "http://localhost:8766/editor/"; let n = 0; const ok = (w) => { n++; console.log("ok -", w); };
(async () => {
  const b = await chromium.launch(), cx = await b.newContext({ viewport: { width: 1360, height: 900 } }), errs = [];
  const page = async (ye) => { const p = await cx.newPage(); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept()); if (ye) await p.addInitScript({ path: path.join(__dirname, "ye-midi.js") }); await p.goto(BASE + (ye ? "" : "?demo&fw=2.7")); if (ye) { await p.waitForTimeout(300); await p.click("#bUsb"); await p.waitForSelector(".yecard", { timeout: 60000 }); } else await p.waitForTimeout(2500); return p; };
  const named = (p, t) => p.waitForFunction((x) => { const e = document.querySelector(".sedname"); return e && e.value === x; }, t, { timeout: 60000 }), said = (p, re) => p.waitForFunction((s) => new RegExp(s).test(document.querySelector("#msg").textContent), re, { timeout: 60000 }), hush = (p) => p.evaluate(() => { const m = document.querySelector("#msg"); if (!m.hidden) m.click(); });
  const file = async (p, l) => { const [d] = await Promise.all([p.waitForEvent("download"), l()]); return JSON.parse(fs.readFileSync(await d.path(), "utf8")); }, up = (o) => ({ name: "x.lnpsound", mimeType: "application/json", buffer: Buffer.from(JSON.stringify(o)) });
  const synth = (p, s) => p.locator(".yesyn button", { hasText: new RegExp(`^${s}$`) }).click(), row = (p, t) => p.locator(".yelist li button", { hasText: t }).first(), give = (p) => file(p, () => p.locator(".yehead button", { hasText: "LIVEnPERF" }).click());
  const vals = (p) => p.evaluate(() => { const e = window.__ye, f = [0xF0, 0x7D, 0x46, 0x4C, 29, 0, 0xF7]; new Uint8Array(e.memory.buffer, e.web_sysex_buf(), f.length).set(f); const k = e.web_sysex(f.length); return Array.from(new Uint8Array(e.memory.buffer, e.web_sysex_out(), k)).slice(8); });
  const idle = (l) => l.waitForFunction(() => { const e = document.querySelector("#sb input[type=file]"); return e && !e.disabled && !document.querySelector("#sb .btn.off, #sb label.dis"); });
  // brought in as a USER preset; -> what it said, and its way out
  const inUser = async (l, f, nm) => { await l.click('#tabs button[data-tab="sounds"]'); await idle(l); await l.waitForTimeout(500); await l.locator("#sb input[type=file]").first().setInputFiles(up(f)); await said(l, "USER"); await l.waitForTimeout(1500); const m = await l.textContent("#msg"); await hush(l);
    await l.fill('#sb input[type=text], #sb input[type=search]', nm); await l.waitForTimeout(400); return { m, out: async () => { await l.locator("#sb [data-hk], #sb .card5, #sb .scard", { hasText: /U\d\d/ }).last().click(); return file(l, () => l.locator("button", { hasText: /Export selected/ }).click()); } }; };
  try {
    const y = await page(true), l = await page(false);
    for (const [s, nm] of [["J-PRO", "Sync Sweep"], ["J-OBX", null], ["J-DX7", "Crystal EP"], ["J-FISA", null], ["J-106", "Brass Swell"]]) {
      await y.bringToFront(); await synth(y, s); await y.waitForFunction((x) => { const e = document.querySelector(".yehead .chip.eng"); return e && e.textContent === x; }, s); if (nm) { await row(y, nm).click(); await named(y, nm); } const name = await y.inputValue(".sedname"), v0 = await vals(y), f = await give(y); await hush(y);
      await l.bringToFront(); const { m, out } = await inUser(l, f, name); if (s === "J-PRO") assert.match(m, /It will not sound the same: GLIDE/); const g = await out(); await hush(l); assert.ok(g.sounds[0].ye, s + ": its passport"); assert.equal(g.sounds[0].ye.home, "ye");
      await y.bringToFront(); await y.locator(".yelist input[type=file]").setInputFiles(up(g)); await y.waitForSelector(".yehead .crumb:has-text('not saved')"); await y.waitForTimeout(400); assert.deepEqual(await vals(y), v0, s + " back as it was"); await hush(y);
    } ok("Yei Edition to LIVEnPERF and back, five synths: value by value as it was");
    // the other way: saved in J-FAV, opened again after a reload
    await l.bringToFront(); const ex = JSON.parse(fs.readFileSync(path.join(__dirname, "data", "lnp-jpro.lnpsound"), "utf8")); const { out } = await inUser(l, ex, ex.sounds[0].name); const a = await out(); assert.ok(!a.sounds[0].ye);
    await y.bringToFront(); await y.locator(".yelist input[type=file]").setInputFiles(up(a)); await named(y, a.sounds[0].name); await y.waitForSelector(".yehead .crumb:has-text('not saved')"); await y.locator(".yehead button.primary").click(); await said(y, "saved in J-FAV 1"); await synth(y, "J-MINI"); await named(y, "Mini Bass"); await synth(y, "J-FAV"); await named(y, a.sounds[0].name); const c = await give(y);
    assert.deepEqual([c.sounds[0].engine, c.sounds[0].p, c.sounds[0].x], [a.sounds[0].engine, a.sounds[0].p, a.sounds[0].x]); ok("LIVEnPERF to the Yei Edition's J-FAV and back: as it was");
    assert.deepEqual(errs, []); console.log(`transfer: ${n} OK`);
  } finally { await b.close(); }
})().catch((e) => { console.error(e.message.slice(0, 1200), "\n", (e.stack || "").split("\n").filter((l) => /transfer\.cjs/.test(l)).join("\n")); process.exit(1); });
