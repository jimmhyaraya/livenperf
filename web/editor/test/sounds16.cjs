// SPDX-License-Identifier: GPL-3.0-only
// 0.17 (Jim 2026-12-13): a song shows all 16 sounds, the empty ones too, in their fixed places; any is chosen or changed
// from PRESETS / USER (engine filter, search). Deleting one leaves its place empty and the tracks' sounds as they were.
// Needs Playwright and docs/ served on :8766. Run: NODE_PATH=$(npm root -g) node web/editor/test/sounds16.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
(async () => {
  const b = await chromium.launch(), errs = [];
  const p = await b.newPage({ viewport: { width: 1400, height: 4000 } }); p.on("pageerror", (e) => errs.push(e.message));
  p.on("dialog", (d) => d.accept());
  await p.goto("http://localhost:8766/editor/?demo&fw=1.1"); await p.waitForTimeout(1500);
  await p.click('button[data-tab="set"]'); await p.waitForTimeout(800);
  const rows = p.locator("#sounds table.snd").first().locator(":scope > tbody > tr:not(.under)");
  const rowText = async (k) => (await rows.nth(k).textContent()).replace(/\s+/g, " ");
  t(await rows.count() === 16, "16 rows: " + await rows.count());
  t(!/1\.1/.test(await p.textContent("#sounds p.note")), "the note names no version");
  await p.waitForTimeout(1200);
  t(/E5 PRESET 4/.test(await rowText(7)) && /U03/.test(await rowText(8)), "8: the factory reference by its name, 9: the USER one: " + await rowText(7) + " | " + await rowText(8));
  t(/empty/i.test(await rowText(9)), "10: empty, with Choose");
  const use0 = await Promise.all([0, 1, 2, 3, 4, 5, 6].map(rowText));
  // delete sound 1: its place stays, the others keep their tracks
  await rows.nth(0).locator("button.danger").click(); await p.waitForTimeout(400);
  t(await rows.count() === 16 && /^1\(empty\)/i.test(await rowText(0)), "sound 1 deleted: row 1 empty, still 16 rows");
  for (const k of [1, 2]) t((await rowText(k)) === use0[k], `row ${k + 1} unchanged: ${use0[k]}`);
  t(/used by T1/.test(use0[0]) && !/T1/.test((await p.textContent("#sounds table.snd")).replace(/used by T1\d/g, "")), "the track that played sound 1 (T1) is silent now: no sound says T1");
  // choose a preset into ref 10 with the engine filter and the search
  await rows.nth(9).locator("button", { hasText: "Choose" }).click(); await p.waitForTimeout(1500);
  t(await p.locator(".spick").count() === 1, "the picker opens");
  await p.selectOption(".spick select >> nth=1", { label: "FM6" }); await p.waitForTimeout(800);
  const all = await p.locator(".spick table tr").count();
  t(all === 6 && /FM6/.test(await p.textContent(".spick table")), "FM6 only: " + all);
  await p.fill(".spick input[type=search]", "preset 2"); await p.waitForTimeout(300);
  t(await p.locator(".spick table tr").count() === 1, "search: one");
  await p.locator(".spick table button", { hasText: "Use" }).click(); await p.waitForTimeout(400);
  t(/E6 PRESET 2/.test(await rowText(9)) && await p.locator(".spick").count() === 0, "10 = FM6 preset 2: " + await rowText(9));
  // USER into own slot 1
  await rows.nth(0).locator("button", { hasText: "Choose" }).click(); await p.waitForTimeout(2500);
  await p.selectOption(".spick select.origsel", "user"); await p.waitForTimeout(400);
  const u = p.locator(".spick table tr").first(); const un = (await u.locator("b").textContent()).trim();
  await u.locator("button", { hasText: "Use" }).click(); await p.waitForTimeout(400);
  t(new RegExp(un.slice(0, 8)).test(await rowText(0)) && /U\d\d/.test(await rowText(0)), "own 1 = USER " + un + ": " + await rowText(0));
  // a preset into own slot 2 (changed): it opens on the unit
  t(await rows.nth(1).locator("button", { hasText: /Replace|Choose/ }).count() === 0, "a used place has no Replace/Choose button (Jim): drag from the catalog");
  await p.locator('#sounds button:has-text("Presets & USER")').click(); await p.waitForTimeout(800);
  await p.selectOption(".spick select >> nth=1", { label: "ANALOG" }); await p.waitForTimeout(800);
  t(await p.locator(".spick table tr button", { hasText: "Use" }).count() === 0 && await p.locator(".spick table tr button", { hasText: "Hear" }).count() > 0, "the catalog: rows to drag and to hear, no Use buttons");
  const dn = (await p.locator(".spick table tr").nth(2).locator("b").textContent()).trim();
  await p.locator(".spick table tr").nth(2).dragTo(rows.nth(1)); await p.waitForTimeout(2000);
  t(await p.locator(".sed").count() === 1 && /E0 PRESE/.test(await rowText(1)) && new RegExp(dn.slice(0, 8)).test(await p.textContent(".sed h3")) && await p.locator(".sedmix").count() === 1, "an ANALOG preset dragged onto own 2 (used: asked), open with the song's own settings only (0.22): " + await rowText(1));
  await p.locator('.sed button:has-text("Done")').click(); await p.waitForTimeout(1500);
  // send and read back
  await p.locator("#bSend").click(); await p.waitForTimeout(4000);
  await p.locator("#bRead").click(); await p.waitForTimeout(4000);
  await p.click('button[data-tab="set"]'); await p.waitForTimeout(1500);
  t(/E6 PRESET 2/.test(await rowText(9)) && new RegExp(un.slice(0, 8)).test(await rowText(0)), "after Send + Read: kept");
  // copy this song's sounds into another (Jim: the same set in every song)
  const all16 = async () => { const o = []; for (let k = 0; k < 16; k++) o.push((await rows.nth(k).locator("td").nth(1).textContent()).trim()); return o; };
  const src = await all16();
  await p.locator('#sounds button:has-text("Copy to songs")').click(); await p.waitForTimeout(300);
  t(await p.locator(".cpanel input[type=checkbox]:checked").count() === 16, "copy: all 16 places ticked by default");
  await p.locator(".cpanel .chks").nth(1).locator("input").first().check(); await p.waitForTimeout(200);
  const target = (await p.locator(".cpanel .chks").nth(1).locator("label").first().textContent()).trim();
  await p.locator('.cpanel button:has-text("Copy into 1 song")').click(); await p.waitForTimeout(400);
  t(/Copied into 1 song/.test(await p.textContent("#msg")), "copied: " + await p.textContent("#msg"));
  await p.locator("#lists li, #lists tr, #lists .item", { hasText: target.split(" ").slice(1).join(" ") || target }).first().click(); await p.waitForTimeout(800);
  const dst = await all16();
  t(/S02/.test(await p.textContent("#song h2")) && JSON.stringify(dst) === JSON.stringify(src), `${target} has the same 16: ${dst.join(",")}`);
  await p.locator("#bSend").click(); await p.waitForTimeout(4000);
  await p.locator("#bRead").click(); await p.waitForTimeout(4000); await p.click('button[data-tab="set"]'); await p.waitForTimeout(800);
  await p.locator("#lists li, #lists tr, #lists .item", { hasText: target.split(" ").slice(1).join(" ") || target }).first().click(); await p.waitForTimeout(800);
  t(/S02/.test(await p.textContent("#song h2")) && JSON.stringify(await all16()) === JSON.stringify(src), "after Send + Read: the copy kept");
  await p.setViewportSize({ width: 390, height: 844 }); await p.waitForTimeout(300);
  await p.screenshot({ path: "/tmp/edt/s16-390.png", fullPage: true });
  await p.setViewportSize({ width: 1400, height: 900 });
  await rows.nth(12).locator("button", { hasText: "Choose" }).click(); await p.waitForTimeout(1500);
  await p.locator("#sounds").screenshot({ path: "/tmp/edt/s16.png" });
  t(!errs.length, "no page errors " + errs.join(" | "));
  console.log(`sounds16: ${n} OK`); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
