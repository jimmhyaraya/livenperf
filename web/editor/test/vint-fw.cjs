// SPDX-License-Identifier: GPL-3.0-only
// VINTAGE in the page with the real firmware (the emulator's wasm, by the bridge): import, edit another knob, rename, copy, export, backup, restore.
//   NODE_PATH=$(npm root -g) NEW=http://localhost:P1/ OLD=http://localhost:P2/ node test/vint-fw.cjs     (each serves editor/ and emu/: a firmware with VINTAGE, one without)
const { chromium } = require("playwright"), assert = require("node:assert/strict"), fs = require("node:fs"); let n = 0; const ok = (w) => { n++; console.log("ok -", w); };
(async () => {
  const F = await import("../js/soundfile.js"), BK = await import("../js/backup.js"), V = F.OWN.VINT, b = await chromium.launch(), errs = [];
  const unit = async (base) => {
    const c = await b.newContext({ viewport: { width: 1400, height: 1000 } }), p = await c.newPage(), said = []; p.on("dialog", (d) => { said.push(d.message()); d.accept(); }); p.on("pageerror", (e) => errs.push(e.message));
    await p.addInitScript(() => localStorage.setItem("lnp-ed-lang", "en")); await p.goto(base + "editor/"); const [e] = await Promise.all([c.waitForEvent("page"), p.click("#bEmu")]); await e.waitForLoadState(); await e.click("#go");
    const msg = (re, t = 90000) => p.waitForFunction((r) => new RegExp(r).test(document.querySelector("#msg").textContent), re, { timeout: t });
    await msg("^Read:"); const tab = (t) => p.click(`#tabs button[data-tab="${t}"]`), card = (s) => p.locator("#sb .scard", { hasText: s }).first();
    const u = { p, said, msg, tab, card, cell: p.locator('.sed [role=slider][aria-label="VINTAGE"]'), sounds: async () => { await tab("sounds"); await p.waitForSelector("#sb .scard", { timeout: 90000 }); },
      edit: async (s) => { await card(s).dblclick(); await p.waitForSelector(".uEd .sedstrip", { timeout: 90000 }); await p.waitForTimeout(800); },
      save: async () => { await p.locator(".uEd button.primary").first().click(); await p.waitForFunction(() => !document.querySelector(".uEd"), null, { timeout: 60000 }); await p.waitForTimeout(500); },
      act: async (s, name) => { await card(s).click(); await p.locator("#sb .sbact button", { hasText: name }).first().click(); },
      put: async (f) => { await p.locator("#sb input[type=file]").first().setInputFiles({ name: "a.lnpsound", mimeType: "application/json", buffer: Buffer.from(JSON.stringify(f)) }); },
      backup: async () => { await tab("backup"); const [d] = await Promise.all([p.waitForEvent("download", { timeout: 180000 }), p.locator("button.primary", { hasText: "Back up to a file" }).click()]); return JSON.parse(fs.readFileSync(await d.path(), "utf8")); },
      restore: async (f) => { await tab("backup"); await p.locator("label", { hasText: /Choose/ }).locator("input[type=file]").last().setInputFiles({ name: "b.json", mimeType: "application/json", buffer: Buffer.from(JSON.stringify(f)) }); await p.waitForTimeout(500);
        await p.locator("button", { hasText: /^Restore$/ }).click(); await msg("^Restored:", 180000); return p.textContent("#msg"); } };
    return u;
  };
  const users = (f) => { const m = BK.objectsOf(f), l = []; for (let k = 0; k < 9; k++) if (m.get(52 + k) && m.get(52 + k).length) l.push(...F.decodeUpBank3(m.get(52 + k))); return l; }, of = (l, s) => l.find((r) => r && r.name === s);
  const a = await unit(process.env.NEW); await a.sounds();
  const info = { nengines: 30, pcount: 72, pe0: 64, vint: true, engines: Array.from({ length: 30 }, (_, i) => ({ 0: "VA", 13: "J-PRO" }[i] || "E" + i)) }, pro = Object.assign(new Array(96).fill(0), { 0: 104, 1: 18, 2: 86, 3: 103, 4: 46, 5: 22, 9: 60, 18: 2, 19: 1, 20: 64, 22: 127, 34: 20, 42: 2, 44: 40, 46: 1, 47: 1, 48: 127, 54: 64, 55: 96, 56: 96, 57: 127, 63: 2085, 66: 7, 67: 70, 70: 52, 71: 20, 73: 1, 80: 50, 81: 92, 82: 86, 83: 50 });
  const file = JSON.parse(JSON.stringify(F.soundFile([{ name: "V SEVEN", kind: 1, engine: 13, np: 72, p: [...pro, 7], needs: [], attach: [] }, { name: "V ZERO", kind: 1, engine: 13, np: 72, p: [...pro, 0], needs: [], attach: [] }], info)));
  await a.put(file); await a.card("V SEVEN").waitFor({ timeout: 60000 }); await a.p.waitForTimeout(1500); const f0 = await a.backup(), s0 = of(users(f0), "V SEVEN"); assert.deepEqual([s0.p[V], s0.p[42]], [7, 2]); assert.equal(of(users(f0), "V ZERO").p[V] | 0, 0); ok("a file with VINTAGE 7 goes into USER, and one with none stays at 0");
  await a.sounds(); await a.edit("V SEVEN"); assert.equal(await a.cell.getAttribute("aria-valuenow"), "7"); const other = a.p.locator(".sed [role=slider]").nth(3), was = await other.getAttribute("aria-valuenow"), what = await other.getAttribute("aria-label"); await other.focus(); await a.p.keyboard.press("ArrowUp"); await a.p.keyboard.press("ArrowUp"); await a.p.waitForTimeout(700); assert.notEqual(await other.getAttribute("aria-valuenow"), was); await a.save();
  const f1 = await a.backup(), s1 = of(users(f1), "V SEVEN"), dif = s1.p.map((v, i) => (v !== s0.p[i] ? i : -1)).filter((i) => i >= 0); assert.equal(dif.length, 1, what + ": " + dif.map((i) => `${i} ${s0.p[i]}>${s1.p[i]}`)); assert.ok(dif[0] !== V && dif[0] !== 42); assert.equal(s1.p[V], 7); ok(`another knob (${what}) turned and saved: VINTAGE 7 and all the rest as they were`);
  await a.sounds(); await a.edit("V SEVEN"); assert.equal(await a.cell.getAttribute("aria-valuenow"), "7"); await a.p.fill(".uEd .sed input[type=text]", "V NAMED"); await a.save(); await a.act("V NAMED", "Duplicate"); await a.p.waitForTimeout(2500);
  await a.card("V NAMED").click(); await a.p.waitForTimeout(300);
  const f2 = await a.backup(), l2 = users(f2).filter((r) => r && r.name === "V NAMED"); assert.equal(l2.length, 2); for (const r of l2) assert.deepEqual(r.p, s1.p); ok("renamed and copied to another place: both with VINTAGE 7");
  await a.sounds(); await a.p.waitForTimeout(500); const ex = a.p.locator("#sb .sbact button", { hasText: "Export" }).first(); if (await ex.isDisabled()) await a.card("V NAMED").click(); const [d] = await Promise.all([a.p.waitForEvent("download"), ex.click()]), fx = JSON.parse(fs.readFileSync(await d.path(), "utf8")); assert.equal(fx.sounds[0].vint, 7); assert.equal(fx.sounds[0].p[42], 2); ok("exported: VINTAGE apart, PRIO as it is");
  await a.p.waitForTimeout(500); await a.restore(f2); const f3 = await a.backup(); const li = (f) => users(f).flatMap((r, i) => (r ? [[i, r.name, r.p]] : [])); assert.deepEqual(li(f3), li(f2)); ok("the whole backup, back on it: the same");
  const o = await unit(process.env.OLD); const rm = await o.restore(f2); assert.match(rm, /Without their VINTAGE/); const g = await o.backup(), lg = users(g); for (const r of lg.filter((r) => r && r.name === "V NAMED")) assert.deepEqual([r.p.length, r.p[42], r.p.slice(0, 96)], [96, 2, s1.p.slice(0, 96)]); assert.equal(lg.filter((r) => r && r.name === "V NAMED").length, 2); ok("on a firmware without it: every sound, PRIO as it was, no VINTAGE, and it says so");
  await o.sounds(); await o.edit("V NAMED"); assert.equal(await o.cell.count(), 0); await o.p.fill(".uEd .sed input[type=text]", "V OLD"); await o.save(); await o.put(fx); await o.msg("VINTAGE 7 left out"); ok("there: no control; it edits and saves; a file with VINTAGE is told");
  await o.p.waitForTimeout(1500); const h = await o.backup(); await a.restore(h); const f4 = await a.backup(); assert.ok(of(users(f4), "V OLD")); assert.equal(users(f4).filter((r) => r && r.p[V]).length, 0); ok("the older firmware's backup, on the new one: VINTAGE 0");
  assert.deepEqual(errs, []); console.log(`vint-fw: ${n} OK`); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
