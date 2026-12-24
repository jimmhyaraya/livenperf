// SPDX-License-Identifier: GPL-3.0-only
// The Community's WAVE sounds with a unit after 2.7, which has no WAVE: not listed, and how many said; with a 2.7 and without a unit, all there.
// The units are the real firmwares over USB-MIDI, the server a fake one.
//   NODE_PATH=$(npm root -g) BASE=http://localhost:PORT/editor/ (/lnp28.wasm and /lnp27.wasm next to it) node test/community28.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), path = require("node:path"), BASE = process.env.BASE || "http://localhost:8766/editor/", SB = "https://fake.supabase.test";
(async () => {
  const db = Array.from({ length: 95 }, (_, i) => ({ id: i + 1, owner: i === 1 ? "me" : "j", name: `S${i + 1}`, engine: i % 2 ? "WAVE" : "DCO", notes: i > 89 ? "late" : "", board: 0, firmware: "", hidden: false, reports: 0, created_at: new Date().toISOString(), profiles: { name: "x" }, cat: "PAD", credit: null, license: null }));
  const b = await chromium.launch(), errs = [], got = [];
  for (const [w, lang] of [["lnp28", "en"], ["lnp28", "es"], ["lnp27", "en"], [null, "en"]]) {
    const ctx = await b.newContext({ viewport: { width: 1400, height: 900 } }), p = await ctx.newPage(); p.setDefaultTimeout(60000); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
    await p.addInitScript(([u, x, l]) => { window.LNP_SUPABASE = { url: u, key: "anon-key" }; window.__wasm = x; window.__yeId = x === "lnp28" ? "FM-1_567280" : "FM-1_567270"; localStorage.setItem("lnp-ed-lang", l); }, [SB, w && "/" + w + ".wasm", lang]); await p.addInitScript({ path: path.join(__dirname, "ye-midi.js") });
    await ctx.route(/supabase/, (r) => { const q = new URL(r.request().url()).searchParams, e = q.get("engine") || "", s = (/\*(.*)\*/.exec((q.get("or") || "").split(",")[2] || "") || [])[1] || ""; let l = db.filter((x) => (e.startsWith("neq.") ? x.engine !== e.slice(4) : !e || x.engine === e.slice(3)) && x.notes.includes(s)); l = l.slice(+q.get("offset") || 0).slice(0, +q.get("limit")); got.push([w, e]);
      r.fulfill({ status: 200, contentType: "application/json", headers: { "access-control-allow-origin": "*", "access-control-allow-headers": "*" }, body: JSON.stringify(q.get("select") === "id" ? l.map(({ id }) => ({ id })) : l) }); });
    await p.goto(BASE); await p.waitForTimeout(300); if (w) { await p.click("#bUsb"); await p.waitForFunction(() => !document.querySelector("#msg.wait") && document.querySelector("#status.on")); await p.waitForTimeout(1500); }
    await p.click('#tabs button[data-tab="community"]'); await p.waitForSelector(".cmRow"); await p.waitForTimeout(500); const all = async () => { while (await p.locator("#main button", { hasText: /^(More\.\.\.|Más\.\.\.)$/ }).count()) { const n = await p.locator(".cmRow").count(); await p.locator("#main button", { hasText: /^(More\.\.\.|Más\.\.\.)$/ }).click(); await p.waitForFunction((k) => document.querySelectorAll(".cmRow").length > k, n); } return p.locator(".cmRow").count(); };
    const note = p.locator(".cmOut"), n = await all();
    if (w !== "lnp28") { assert.equal(n, 95); assert.equal(await note.count(), 0); console.log("ok -", w || "no unit", "all 95"); await ctx.close(); continue; }
    assert.equal(n, 48); assert.match(await note.innerText(), lang === "es" ? /No se muestran 47 (sonidos|presets) del motor WAVE.*2\.7/ : /47 (sounds|presets) of the WAVE engine are not shown.*2\.7/); assert.ok(!(await p.locator(".cmRow", { hasText: "WAVE" }).count()));
    await p.locator("#main input[type=search]").first().fill("late"); await p.keyboard.press("Enter"); await p.waitForFunction(() => document.querySelectorAll(".cmRow").length === 3); assert.match(await note.innerText(), /\b2\b/); 
    if (process.env.SHOTS && lang === "es") await p.screenshot({ path: process.env.SHOTS + "/com28.png" });
    if (lang === "en") { await p.click('#tabs button[data-tab="sounds"]'); await p.waitForSelector(".sbcom .cmOut"); assert.ok(!(await p.locator(".sbcom tr", { hasText: "WAVE" }).count()));
      await p.click('#tabs button[data-tab="community"]'); await p.locator("#main input[type=search]").first().fill(""); await p.keyboard.press("Enter"); await p.waitForTimeout(600); await p.click("#bOff"); await p.waitForSelector("#bUsb:visible"); await p.waitForTimeout(300); if (await p.locator('#tabs button[data-tab="community"]').isVisible()) { await p.click('#tabs button[data-tab="community"]'); await p.waitForFunction(() => /WAVE/.test(document.querySelector("#main").textContent) && !document.querySelector(".cmOut")); } }
    console.log("ok -", w, lang, "48 of 95, 47 said; a search counts its own"); await ctx.close();
  }
  assert.deepEqual(errs, []); console.log("community28: 4 OK"); await b.close();
})().catch((e) => { console.error(e.message.slice(0, 900), (e.stack || "").split("\n").filter((l) => /community28/.test(l)).join("\n")); process.exit(1); });
