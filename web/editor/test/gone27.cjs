// SPDX-License-Identifier: GPL-3.0-only
// The page with a unit on 2.7 (?demo&fw=2.7: no CHIP, no OPS4): what it offers, a bank's CHIP preset, and a USER of CHIP: said before it is
// written (import, restore), heard as the unit plays it, not opened, exported as it is. On 2.6 nothing of that.
//   NODE_PATH=$(npm root -g) BASE=http://localhost:PORT/editor/ node test/gone27.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), fs = require("node:fs"), BASE = process.env.BASE || "http://localhost:8766/editor/";
const file = (name, o) => ({ name, mimeType: "application/json", buffer: Buffer.from(JSON.stringify(o)) });
(async () => {
  const S = await import("../js/soundfile.js"), { crc32 } = await import("../js/proto.js"), { SONG5 } = await import("../js/format.js"), b = await chromium.launch(), errs = [];
  const p72 = (x) => Array.from({ length: 72 }, (_, i) => (i === 0 ? 100 : i === 63 ? 4133 : i >= 64 ? i - 60 + x : 0));
  const snd = (name, engine, x = 0) => ({ name, kind: 1, engine, np: 72, p: p72(x) }), pack = (...l) => file("x.lnpsound", { format: S.SOUND_FORMAT, version: 1, sounds: l });
  for (const [fw, lang] of [["2.7", "en"], ["2.7", "es"], ["2.6", "en"]]) {
    const es = lang === "es", p = await b.newPage({ viewport: { width: 1400, height: 900 } }), asked = []; let yes = true;
    p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => { asked.push(d.message()); yes ? d.accept() : d.dismiss(); });
    await p.addInitScript((l) => { try { localStorage.setItem("lnp-ed-lang", l); } catch {} }, lang);
    await p.goto(BASE + "?demo&fw=" + fw); await p.waitForFunction(() => globalThis.__lnpDemo && !document.querySelector("#msg.wait")); await p.waitForTimeout(1000);
    const users = () => p.evaluate(() => [...globalThis.__lnpDemo.objs.get(52)].join()), said = () => p.textContent("#msg"), go = (t) => p.click(`#tabs button[data-tab="${t}"]`);
    // a bank with CHIP GAME LEAD, CHIP NOISE and OPS4 FM EP
    await p.evaluate((F) => { const o = globalThis.__lnpDemo.objs, d = o.get(41).slice(); [[3, 0], [3, 7], [19, 3]].forEach(([e, k], n) => d.set([1, k, e, 255, 128, 0, 0], F.place + n * F.PL)); o.set(41, d); }, SONG5);
    await p.click("#bRead"); await p.waitForTimeout(1800); await go("set"); await p.waitForTimeout(1200);
    const main = await p.locator("#sounds").innerText();
    if (fw === "2.7") { for (const t of ["PWM LEAD", "NZ ARCADE", "TINE EP"]) assert.ok(main.includes(t), t); assert.match(main, es ? /era CHIP #8/i : /was CHIP #8/i); assert.match(main, /OPS4 #4/i); }
    else { for (const t of ["GAME LEAD", "CHIP NOISE", "FM EP"]) assert.ok(main.includes(t), t); assert.doesNotMatch(main, /was CHIP/i); }
    await go("sounds"); await p.waitForSelector("#sb .scard"); await p.waitForTimeout(500);
    const off = await p.locator("#sb select").evaluateAll((l) => l.map((s) => [...s.options].map((o) => o.textContent)).find((o) => o.includes("J-MINI")));
    for (const e of ["CHIP", "OPS4"]) assert.equal(off.includes(e), fw === "2.6", e);
    // imported
    await go("users"); await p.waitForTimeout(900); const imp = p.locator('#uSum input[type=file]').first(), before = await users(); asked.length = 0;
    const f = pack(snd("MY CHIP", "CHIP"), snd("MY OPS4", "OPS4"), snd("PLAIN", "ANALOG"), snd("C2", "CHIP", 1), snd("C3", "CHIP", 2));
    if (fw === "2.6") { await imp.setInputFiles(f); await p.waitForTimeout(1500); assert.ok(!asked.some((x) => /CHIP|OPS4/.test(x)), asked.join()); assert.notEqual(await users(), before); await p.close(); console.log("ok - 2.6: as before"); continue; }
    const gone = () => asked.filter((x) => /ANALOG INIT/.test(x));
    p.removeAllListeners("dialog"); p.on("dialog", (d) => { asked.push(d.message()); yes || !/ANALOG INIT/.test(d.message()) ? d.accept() : d.dismiss(); });
    yes = false; await imp.setInputFiles(f); await p.waitForTimeout(1500); assert.equal(gone().length, 1); assert.equal(await users(), before, "cancelled: nothing written"); assert.match(await said(), es ? /No se envió nada/ : /Nothing was sent/);
    const q = gone()[0]; assert.match(q, es ? /^¿Enviar igual\?/ : /^Send anyway\?/); assert.match(q, /U\d+ MY CHIP \(CHIP\), U\d+ MY OPS4 \(OPS4\), U\d+ C2 \(CHIP\) (and 1 more|y 1 más)/); assert.doesNotMatch(q, /PLAIN|undefined|\{/); assert.ok(q.length < 400, q.length);
    yes = true; await imp.setInputFiles(f); await p.waitForTimeout(1800); assert.equal(gone().length, 2); assert.notEqual(await users(), before);
    const recs = S.decodeUpBank3(Uint8Array.from((await users()).split(",").map(Number))), my = recs.find((r) => r && r.name === "MY CHIP"); assert.equal(my.engine, 3); assert.deepEqual(my.p, p72(0), "its own values, whole");
    // in the list
    await go("sounds"); await p.waitForTimeout(900); const card = p.locator("#sb .scard", { hasText: "MY CHIP" }).first(); assert.match(await card.innerText(), es ? /CHIP: suena ANALOG INIT/i : /CHIP: plays ANALOG INIT/i);
    await card.locator("button.hear").click(); await p.waitForTimeout(900); assert.match(await said(), es ? /ya no tiene CHIP: esto es ANALOG INIT/ : /no longer has CHIP: this is ANALOG INIT/);
    const heard = await p.evaluate(() => { const x = globalThis.__lnpDemo.trk[0]; return [x.engine, x.preset]; }), { ENG26 } = await import("../js/mock26.js"); assert.equal(heard[0], 0); assert.equal(ENG26[0][1].split("|")[heard[1]], "INIT");
    await card.locator("button.hear").click(); await p.waitForTimeout(500);
    await card.dblclick(); await p.waitForTimeout(700); assert.equal(await p.locator(".uEd").count(), 0, "not opened"); assert.match(await said(), es ? /MY CHIP se hizo con CHIP/ : /MY CHIP was made with CHIP/);
    asked.length = 0; const act = p.locator("#sb .sbact"), btn = (re) => act.locator("button").filter({ hasText: re }).first(); if (!(await btn(/^(Export|Exportar)/).count())) await card.click();
    const [dl] = await Promise.all([p.waitForEvent("download"), btn(/^(Export|Exportar)/).click()]); assert.equal(JSON.parse(fs.readFileSync(await dl.path())).sounds[0].engine, "CHIP");
    await btn(/^(Duplicate|Duplicar)/).click(); await p.waitForTimeout(1500); assert.equal(gone().length, 0, "the unit has it already"); assert.equal(S.decodeUpBank3(Uint8Array.from((await users()).split(",").map(Number))).filter((r) => r && r.name === "MY CHIP").length, 2);
    // a backup with another one
    const l = Array(42).fill(null); l[4] = { engine: 19, np: 72, name: "OLD FM", p: p72(9), kind: 2 }; const bytes = S.encodeUpBank3(l, null), had = await users();
    const o = { id: 52, len: bytes.length, crc: crc32(bytes) >>> 0, data: Buffer.from(bytes).toString("base64") };
    await go("backup"); await p.waitForTimeout(600); await p.locator('#main input[type=file]').last().setInputFiles(file("b.json", { format: "livenperf-backup", version: 2, kind: "full", objects: [o] })); await p.waitForTimeout(700);
    const run = p.locator('#main .restore button.primary'); yes = false; asked.length = 0; await run.click(); await p.waitForTimeout(1200);
    assert.equal(gone().length, 1); assert.match(gone()[0], /U05 OLD FM \(OPS4\)/); assert.equal(await users(), had, "cancelled: nothing written");
    yes = true; await run.click(); await p.waitForTimeout(2500); assert.equal(gone().length, 2); assert.equal(await users(), [...bytes].join(), "restored byte for byte");
    asked.length = 0; await go("backup"); await p.waitForTimeout(500); await p.locator('#main input[type=file]').last().setInputFiles(file("b.json", { format: "livenperf-backup", version: 2, kind: "full", objects: [o] })); await p.waitForTimeout(700); await run.click(); await p.waitForTimeout(1500); assert.equal(gone().length, 0, "the unit has them");
    // and a set to move, of another unit
    l[5] = { engine: 3, np: 72, name: "MOVED", p: p72(20), kind: 0 }; const by = S.encodeUpBank3(l, null), h2 = await users(), sng = await p.evaluate(() => [...globalThis.__lnpDemo.objs.get(41)]), ob = (id, d) => ({ id, len: d.length, crc: crc32(d) >>> 0, data: Buffer.from(d).toString("base64") });
    await go("backup"); await p.waitForTimeout(500); await p.locator('#main input[type=file]').first().setInputFiles(file("m.json", { format: "livenperf-backup-v5", version: 2, kind: "move", from: "FM-1", songVer: 5, objects: [ob(52, by), ob(41, Uint8Array.from(sng))] })); await p.waitForTimeout(700);
    yes = false; asked.length = 0; await p.locator("#main button.primary").filter({ hasText: /^3\. / }).first().click(); await p.waitForTimeout(1500); assert.equal(gone().length, 1, asked.join("|")); assert.match(gone()[0], /U06 MOVED \(CHIP\)/); assert.doesNotMatch(gone()[0], /OLD FM/); assert.equal(await users(), h2);
    await p.close(); console.log("ok - 2.7", lang);
  }
  assert.deepEqual(errs, []); console.log("gone27 (page): OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
