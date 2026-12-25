// SPDX-License-Identifier: GPL-3.0-only
// What the page says after a restore, a move and a Send (QA Web QW-24-1, -2, -3): on screen by itself, in both languages (Playwright,
// the demo; BASE: where docs/ is served).   node web/editor/test/notices.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict"), fs = require("node:fs"), os = require("node:os"), path = require("node:path");
const BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const b = await chromium.launch(), errs = [], dir = fs.mkdtempSync(path.join(os.tmpdir(), "notices-"));
  const open = async (q) => { const p = await b.newPage(); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept()); await p.goto(BASE + q); await p.waitForTimeout(1500); return p; };
  const msg = (p) => p.textContent("#msg"), tab = (p, t) => p.click(`#tabs button[data-tab="${t}"]`), shown = (p) => p.isVisible("#msg");
  const save = async (p, s) => { const [d] = await Promise.all([p.waitForEvent("download"), p.click(s)]), f = path.join(dir, Math.random() + ".json"); await d.saveAs(f); return f; };
  const Q = "?demo&fw=2.2", a = await open(Q);
  // a tuned song and the 2.4 options in what is saved; a unit that takes rmt[54] up to 7 only
  await a.evaluate(() => { const o = window.__lnpDemo.objs, s = new Uint8Array(3840); s.set(o.get(40)); s[3826] = 36; o.set(40, s); o.get(41)[199] = 3; o.get(41)[200] = 77; });
  await a.click("#bRead").catch(() => {}); await a.waitForTimeout(800);
  const set = await save(a, "#bSave"); await tab(a, "backup"); const bk = await save(a, 'main button:has-text("Back up")');
  const old = async () => { const p = await open(Q); await p.evaluate(() => { window.__lnpDemo.set54 = 7; }); return p; };
  // a restore ends: its result is on screen with nothing clicked, and stays when something was left out
  let p = await old(); await tab(p, "backup");
  await p.locator("main input[type=file]").last().setInputFiles(bk); await p.waitForTimeout(500);
  await p.locator('main button.primary:text-is("Restore")').last().click(); await p.waitForTimeout(3500);
  assert.ok(await shown(p)); assert.doesNotMatch(await msg(p), /Restoring/); assert.match(await msg(p), /does not take three options.*drum tuning of a bank/i);
  await p.click("#bLang"); assert.match(await msg(p), /afinación de batería/i);
  // a move the same
  p = await open(Q); await tab(p, "backup"); await p.click('button:has-text("Take everything")'); await p.waitForTimeout(1500); await p.click('button:has-text("Send to this")'); await p.waitForTimeout(3500);
  assert.match(await msg(p), /^Done/); assert.ok(await shown(p));
  // Send: a file with a tuned song says so (no code in the text), in both languages; sent again on the unit that has it: only "Sent"
  p = await old(); await p.setInputFiles("#fOpen", set); await p.waitForTimeout(400); await p.click("#bSend"); await p.waitForTimeout(2500);
  assert.doesNotMatch(await msg(p), /=>|T\(/); assert.match(await msg(p), /Saved.*does not take three options.*drum tuning of a bank/i); await p.click("#bLang"); assert.match(await msg(p), /afinación de batería/i);
  p = await open(Q); await p.click('#tabs button[data-tab="set"]').catch(() => {}); await p.setInputFiles("#fOpen", await save(p, "#bSave")); await p.waitForTimeout(300); assert.doesNotMatch(await msg(p), /tuning/);
  // (QW-24-4) an old error does not cover the next action's result; clicks that are no action leave it
  const bad = path.join(dir, "bad.json"); fs.writeFileSync(bad, "{oops"); const E = /not a LIVEnPERF backup/;
  p = await open(Q); const good = await save(p, "#bSave"), fail = async () => { await p.setInputFiles("#fOpen", bad); await p.waitForTimeout(900); assert.match(await msg(p), E); assert.ok(await shown(p)); };
  await fail(); await tab(p, "pedals"); await tab(p, "backup"); await p.click("#bLang"); await p.click("#bLang"); assert.match(await msg(p), E); assert.ok(await shown(p));
  await p.setInputFiles("#fOpen", good); await p.waitForTimeout(900); assert.match(await msg(p), /file/i); assert.doesNotMatch(await msg(p), E); assert.ok(await shown(p));
  await fail(); await p.click('main button:has-text("Back up")'); await p.waitForTimeout(1500); assert.doesNotMatch(await msg(p), E);
  // (QW-24-5) TAP stepped 20 .. 25 on a 2.4: PART- / PART+ keep 22 / 23; left on 22, PART- gives it up
  p = await open("?demo&fw=2.4"); const ped = async () => { const [d] = await Promise.all([p.waitForEvent("download"), p.click("#bSave")]); const f = JSON.parse(fs.readFileSync(await d.path())); return [...Buffer.from(f.objects.find((o) => o.id === 40).data, "base64")]; };
  await tab(p, "pedals"); const row = () => p.locator("table.ped tr", { hasText: "TAP" }).first().locator("input[type=number]"), was = await ped();
  const at = was.findIndex((v, i) => v === 20 && was[i + 1] === 21 && was[i + 2] === 22 && was[i + 3] === 23); assert.ok(at > 0);
  const setTap = async (v) => { await row().fill("" + v); await row().press("Tab"); await p.waitForTimeout(80); };
  for (const v of [21, 22, 23, 25]) await setTap(v);
  assert.deepEqual((await ped()).slice(at + 2, at + 5), [22, 23, 25]);
  await setTap(22); assert.equal((await ped())[at + 4], 22); assert.notEqual((await ped())[at + 2], 22);
  assert.deepEqual(errs, []); fs.rmSync(dir, { recursive: true, force: true }); console.log("notices: OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
