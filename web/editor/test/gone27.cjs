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
  for (const [fw, lang] of [["2.7", "en"], ["2.7", "es"], ["2.6", "en"]].filter((x) => !process.env.ONLY || process.env.ONLY === x.join())) {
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
    p.removeAllListeners("dialog"); p.on("dialog", (d) => { asked.push(d.message()); yes ? d.accept() : d.dismiss(); });
    const recsNow = async () => S.decodeUpBank3(Uint8Array.from((await users()).split(",").map(Number))), fm6 = () => p.evaluate(() => [...(globalThis.__lnpDemo.objs.get(8) || [])].join()), b8 = await fm6();
    yes = false; await imp.setInputFiles(f); await p.waitForTimeout(1800); assert.equal(asked.length, 1, asked.join("|")); assert.match(asked[0], es ? /4 de ellos se hicieron con CHIP u OPS4/ : /4 of them were made with CHIP or OPS4/); assert.equal(await users(), before, "cancelled: nothing written"); assert.equal(await fm6(), b8, "no voice either");
    yes = true; asked.length = 0; await imp.setInputFiles(f); await p.waitForTimeout(2200); assert.equal(asked.length, 1, asked.join("|")); assert.equal(gone().length, 0);
    const r1 = await recsNow(), of = (n) => r1.find((r) => r && r.name === n); for (const n of ["MY CHIP", "C2", "C3", "PLAIN"]) assert.equal(of(n).engine, 0, n); assert.deepEqual(of("PLAIN").p, p72(0)); assert.equal(of("MY OPS4").engine, 9);
    const k = of("MY OPS4").p[71] - 8, { FM6 } = await import("../js/fm6.js"), { conv27 } = await import("../js/conv27.js"), b8b = Uint8Array.from((await fm6()).split(",").map(Number));
    assert.ok(k >= 0 && k < 27); assert.deepEqual([...FM6.bankUnobj(b8b)[k].slice(0, 117)], [...conv27("OPS4", p72(0), "MY OPS4").voice.slice(0, 117)], "its voice at the place it names"); assert.match(await said(), new RegExp("B" + (k + 1))); assert.equal(of("MY OPS4").p.length, 96, "with its engine's own values: not a sound of before 2.6, which the unit would change");
    // no room for a voice: that one is left out and said, the others go in
    await p.evaluate((l) => globalThis.__lnpDemo.objs.set(8, Uint8Array.from(l)), [...FM6.bankObj(Array.from({ length: 27 }, (_, i) => { const v = conv27("OPS4", p72(0), "X").voice.slice(); v[0] = i; return v; }))]); asked.length = 0;
    await imp.setInputFiles(pack(snd("NOFIT", "OPS4", 30), snd("FITS", "CHIP", 3))); await p.waitForTimeout(2000); assert.match(await said(), /NOFIT/); { const r = await recsNow(); assert.ok(!r.some((x) => x && x.name === "NOFIT")); assert.ok(r.some((x) => x && x.name === "FITS")); }
    // sounds the unit has from before: kept, offered converted
    const own = Array(42).fill(null); own[0] = { engine: 3, np: 72, name: "MY CHIP", p: p72(0), kind: 1 }; own[2] = { engine: 19, np: 72, name: "MY OPS4", p: p72(0), kind: 3 }; own[7] = { engine: 19, np: 72, name: "MY OPS5", p: p72(4), kind: 0 }; own[3] = { engine: 0, np: 72, name: "PLAIN", p: p72(0), kind: 0 };
    const setUnit = async (free) => { await p.evaluate(([u, v]) => { { const o = globalThis.__lnpDemo.objs; { const x = o.get(64).slice(); x.fill(0, 4 + 41 * 90); o.set(64, x); } } globalThis.__lnpDemo.objs.set(52, Uint8Array.from(u)); globalThis.__lnpDemo.objs.set(8, Uint8Array.from(v)); }, [[...S.encodeUpBank3(own, null)], [...FM6.bankObj(Array.from({ length: 27 }, (_, i) => { if (i < free) return null; const v = conv27("OPS4", p72(0), "X").voice.slice(); v[0] = i; return v; }))]]); await go("users"); await p.waitForTimeout(500); await p.locator("#main button", { hasText: es ? /^Leer de nuevo/i : /^Read again/i }).first().click(); await p.waitForTimeout(1500); await go("sounds"); await p.waitForTimeout(900); };
    await setUnit(1); const had0 = await users(), had8 = await fm6(), cv = p.locator("#cv"); assert.match(await cv.innerText(), /3 /); await cv.locator("button.primary").click(); await p.waitForTimeout(1500);
    assert.equal(await cv.locator("tbody tr").count(), 3); assert.match(await cv.innerText(), es ? /se necesitan 2 y hay 1 libres/i : /2 needed, 1 free/i); assert.ok(await cv.locator("button.primary").isDisabled(), "they do not fit");
    if (process.env.SHOT) await cv.screenshot({ path: process.env.SHOT + lang + ".png" });
    await cv.locator("button.hear").nth(1).click(); if (process.env.DBG) for (let i = 0; i < 8; i++) { await p.waitForTimeout(400); console.log(i, await said()); } await p.waitForTimeout(1200); assert.match(await said(), es ? /Convertido de OPS4 a J-DX7/ : /Converted from OPS4 to J-DX7/); assert.equal(await p.evaluate(() => globalThis.__lnpDemo.trk[0].engine), 9); await cv.locator("button.hear").nth(1).click(); await p.waitForTimeout(500);
    const [orig] = await Promise.all([p.waitForEvent("download"), cv.locator("button", { hasText: es ? /originales/i : /originals/i }).click()]); assert.deepEqual(JSON.parse(fs.readFileSync(await orig.path())).sounds.map((x) => x.engine), ["CHIP", "OPS4", "OPS4"]);
    await cv.locator("tbody input").nth(2).uncheck(); await p.waitForTimeout(300); yes = false; await cv.locator("button.primary").click(); await p.waitForTimeout(900); assert.equal(await users(), had0, "untouched until accepted"); assert.equal(await fm6(), had8);
    yes = true; await cv.locator("button.primary").click(); await p.waitForTimeout(2200); const r3 = await recsNow(); assert.deepEqual([0, 2, 7, 3].map((i) => r3[i].engine), [0, 9, 19, 0]); assert.deepEqual([r3[0].name, r3[0].kind, r3[2].name, r3[2].kind, r3[2].p[71], r3[2].p.length], ["MY CHIP", 1, "MY OPS4", 3, 8, 96]);
    assert.ok(FM6.bankUnobj(Uint8Array.from((await fm6()).split(",").map(Number)))[0], "its voice at B1"); assert.match(await cv.innerText(), /1 /);
    await setUnit(27); asked.length = 0;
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
