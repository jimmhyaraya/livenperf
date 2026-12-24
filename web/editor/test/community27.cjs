// SPDX-License-Identifier: GPL-3.0-only
// The Community's CHIP and OPS4 sounds with a unit on 2.7 (?demo&fw=2.7): listed with the engine they will have and the ones that will sound
// different, heard converted, saved as USER converted with the voice in J-DX7's bank. With a unit on 2.6: as they are. The server is a fake one.
//   NODE_PATH=$(npm root -g) BASE=http://localhost:PORT/editor/ node test/community27.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), fs = require("node:fs"), path = require("node:path"), BASE = process.env.BASE || "http://localhost:8766/editor/", SB = "https://fake.supabase.test";
(async () => {
  const S = await import("../js/soundfile.js"), { conv27 } = await import("../js/conv27.js"), { FM6 } = await import("../js/fm6.js"), dir = path.join(__dirname, "../packs"), all = [];
  for (const f of fs.readdirSync(dir).filter((x) => x.endsWith(".json"))) for (const s of JSON.parse(fs.readFileSync(path.join(dir, f))).sounds || []) if (["OPS4", "CHIP"].includes(s.engine)) all.push(s);
  const far = (s) => conv27(s.engine, s.data.sounds[0].p, s.name).far, pick = (e, f) => all.find((s) => s.engine === e && far(s) === f), L = [pick("OPS4", false), pick("OPS4", true), pick("CHIP", false), pick("CHIP", true)];
  const db = L.map((s, i) => ({ id: i + 1, owner: "j", name: s.name, engine: s.engine, notes: "", board: 0, firmware: "", data: s.data, hidden: false, reports: 0, created_at: new Date().toISOString() })), b = await chromium.launch(), errs = [];
  for (const fw of ["2.7", "2.6"]) {
    const ctx = await b.newContext({ viewport: { width: 1400, height: 900 } }), p = await ctx.newPage(), asked = []; p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => { asked.push(d.message()); d.accept(); });
    await p.addInitScript(([u]) => { window.LNP_SUPABASE = { url: u, key: "anon-key" }; }, [SB]);
    await ctx.route(/supabase/, (r) => { const q = new URL(r.request().url()).searchParams, id = +(q.get("id") || "").slice(3);
      const l = /\/sounds$/.test(new URL(r.request().url()).pathname) ? (id ? db.filter((x) => x.id === id).map((x) => ({ data: x.data })) : db.map(({ data, ...x }) => ({ ...x, profiles: { name: "jimmhy" }, cat: data.sounds[0].cat ?? null, credit: null, license: null }))) : [];
      r.fulfill({ status: 200, contentType: "application/json", headers: { "access-control-allow-origin": "*", "access-control-allow-headers": "*" }, body: JSON.stringify(l) }); });
    await p.goto(BASE + "?demo&fw=" + fw); await p.waitForFunction(() => globalThis.__lnpDemo && !document.querySelector("#msg.wait")); await p.waitForTimeout(1000);
    const go = (t) => p.click(`#tabs button[data-tab="${t}"]`), said = () => p.textContent("#msg");
    await go("community"); await p.waitForTimeout(900); const row = (s) => p.locator(".cmRow", { hasText: s.name }).first();
    for (const s of L) { const x = await row(s).innerText(), to = s.engine === "OPS4" ? "J-DX7" : "ANALOG"; if (fw === "2.7") { assert.ok(x.includes(`${s.engine} → ${to}`), x); assert.equal(/DIFFERENT/.test(x), far(s), s.name); } else { assert.ok(x.includes(s.engine) && !/→ |DIFFERENT/.test(x), x); } }
    if (process.env.SHOT && fw === "2.7") await p.locator("#main").screenshot({ path: process.env.SHOT + "community.png" });
    for (const s of [L[1], L[2]]) { await row(s).locator("button", { hasText: "Hear" }).click(); await p.waitForTimeout(900); const m = await said(); if (fw === "2.7") assert.match(m, new RegExp(`Converted from ${s.engine} to ${s === L[1] ? "J-DX7: not like the original" : "ANALOG\\."}`)); else assert.doesNotMatch(m, /Converted/);
      assert.equal(await p.evaluate(() => globalThis.__lnpDemo.trk[0].engine), fw === "2.7" ? (s === L[1] ? 9 : 0) : s === L[1] ? 19 : 3); await row(s).locator("button.hear, button", { hasText: /playing/i }).first().click(); await p.waitForTimeout(500); }
    asked.length = 0; await row(L[0]).locator("button", { hasText: "Save as USER" }).click(); await p.waitForTimeout(1800);
    const [u, v] = await p.evaluate(() => [52, 8].map((k) => [...(globalThis.__lnpDemo.objs.get(k) || [])])), r = S.decodeUpBank3(Uint8Array.from(u)).find((x) => x && x.name === S.upName(L[0].name)), o = L[0].data.sounds[0]; assert.ok(r, "saved"); assert.equal(asked.length, 1, asked.join("|"));
    if (fw === "2.7") { const c = conv27("OPS4", o.p, L[0].name); assert.equal(r.engine, 9); assert.deepEqual([...FM6.bankUnobj(Uint8Array.from(v))[r.p[71] - 8].slice(0, 117)], [...c.voice.slice(0, 117)]); assert.match(asked[0], /1 of them/); }
    else { assert.equal(r.engine, 19); assert.deepEqual(r.p.slice(64, 72), o.p.slice(64, 72)); assert.doesNotMatch(asked[0], /converted/); }
    await go("sounds"); await p.waitForTimeout(500); await p.selectOption("select.origsel", "com"); await p.waitForTimeout(900); const tr = await p.locator("tr", { hasText: L[1].name }).first().innerText(); if (fw === "2.7") assert.match(tr, /OPS4 → J-DX7[\s\S]*DIFFERENT/i); else assert.doesNotMatch(tr, /→ J-DX7|DIFFERENT/);
    await ctx.close(); console.log("ok -", fw);
  }
  assert.deepEqual(errs, []); console.log("community27: OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
