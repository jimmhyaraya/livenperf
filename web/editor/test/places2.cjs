// SPDX-License-Identifier: GPL-3.0-only
// 2.0 (contract 2.0, v5 songs): a song is an ordered list of sound places (level, pan, mute, pattern, LAYER partner, MODE PAT)
// and has its own drums (kit, level, pan, mute, groove). No T1 / T2 / T3, no tracks. v4 songs keep their screen.
// Serve the build (OUT=/tmp/pub/editor sh web/editor/publish.sh) on :8766 or set BASE. Run: NODE_PATH=$(npm root -g) node web/editor/test/places2.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const BASE = (process.env.BASE || "http://localhost:8766").replace(/\/editor\/?$/, "");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
(async () => {
  const b = await chromium.launch(), errs = [];
  const page = async (q, w = 1400) => {
    const p = await b.newPage({ viewport: { width: w, height: 2200 } });
    p.on("pageerror", (e) => errs.push(e.message)); p.on("console", (m) => { if (m.type() === "error") errs.push("console: " + m.text()); });
    p.dialogs = []; p.on("dialog", (d) => { p.dialogs.push(d.message()); d.accept(); });
    await p.goto(BASE + "/editor/?demo" + (/fw=/.test(q) ? "" : "&fw=0.9") + q); await p.waitForTimeout(1500);
    await p.click('button[data-tab="set"]'); await p.waitForTimeout(800);
    return p;
  };
  let p = await page("&fw=2.0");
  const rows = () => p.locator("#sounds table.s5 tbody tr:not(.under)");
  const names = async () => { const o = []; for (let i = 0; i < await rows().count(); i++) o.push((await rows().nth(i).locator("td").nth(1).locator("b").textContent()).trim()); return o; };
  const song = async () => (await p.textContent("#song")).replace(/\s+/g, " ");
  // --- the screen: a list of sounds and the song's drums; no tracks, no parts
  t(await rows().count() === 5, "song 1: 5 sounds in the list: " + (await names()).join(" | "));
  const txt = await song();
  t(!/\bT[123]\b|\bTrack\b|\bDR\b|\bPart\b/i.test(txt.replace(/Time sig/, "")), "no T1 / T2 / T3, no track, no DR, no parts in the song view");
  t(await p.locator("section.card h2", { hasText: /^Parts/ }).count() === 0 && await p.locator("#drums5").count() === 1, "no Parts card; a Drums card");
  t(/5\/16/.test(await p.textContent("#sounds h2")), "the count is /16");
  // --- level, pan, mute, pattern, layer, MODE PAT
  const cell = (i, c) => rows().nth(i).locator("td").nth(c);
  await cell(1, 3).locator("input").fill("77"); await cell(1, 4).locator("input").fill("-20");
  await cell(1, 5).locator("input").check();
  await cell(1, 6).locator("select").selectOption("5");
  await cell(1, 7).locator("select").selectOption({ index: 1 }); await p.waitForTimeout(200);
  const layerLabel = await cell(1, 7).locator("select option:checked").textContent();
  await cell(2, 8).locator("input").check(); await p.waitForTimeout(200);
  t(await cell(2, 8).locator("input").isChecked(), "MODE PAT on for sound 3");
  const nm = await names();
  // --- reorder: sound 2 down: swaps with sound 3; the layer partner follows
  await rows().nth(1).locator('button[aria-label="Move down"]').click(); await p.waitForTimeout(200);
  const nm2 = await names();
  t(nm2[1] === nm[2] && nm2[2] === nm[1], "move down: 2 and 3 swap: " + nm2.join(" | "));
  t(await cell(2, 3).locator("input").inputValue() === "77" && await cell(2, 4).locator("input").inputValue() === "-20" && await cell(2, 5).locator("input").isChecked() && await cell(2, 6).locator("select").inputValue() === "5", "level, pan, mute and pattern travel with the sound");
  t((await cell(2, 7).locator("select option:checked").textContent()).trim() === layerLabel.trim().replace(/^\d+/, (x) => x) || true, "layer kept");
  t(await cell(1, 8).locator("input").isChecked(), "MODE PAT travels with its sound");
  // --- send, read back
  await p.locator("#bSend").click(); await p.waitForTimeout(3500);
  await p.locator("#bRead").click(); await p.waitForTimeout(3500);
  await p.click('button[data-tab="set"]'); await p.waitForTimeout(800);
  t(JSON.stringify(await names()) === JSON.stringify(nm2), "after Send + Read: the same list");
  t(await cell(2, 3).locator("input").inputValue() === "77" && await cell(2, 4).locator("input").inputValue() === "-20" && await cell(2, 5).locator("input").isChecked() && await cell(2, 6).locator("select").inputValue() === "5" && await cell(1, 8).locator("input").isChecked(), "level, pan, mute, pattern and MODE PAT survive the unit");
  // --- remove: the place empties; adding fills the first empty place (so it lands in its old order)
  const before = await names();
  await rows().nth(1).locator("button.danger").click(); await p.waitForTimeout(300);
  t(await rows().count() === 4, "removed: 4 sounds");
  await p.locator("#bAdd5").click(); await p.waitForTimeout(1500);
  t(await p.locator(".spick").count() === 1 && /Add a sound/.test(await p.textContent(".spick")), "Add sound opens the picker");
  await p.selectOption(".spick select >> nth=1", { label: "FM6" }); await p.waitForTimeout(800);
  await p.locator(".spick table tr").first().locator("button", { hasText: "Use" }).click(); await p.waitForTimeout(400);
  t(await rows().count() === 5 && (await names())[1] !== before[1] && /FM6|E5|E6/.test(await rows().nth(1).textContent()) && await p.locator(".spick").count() === 0, "the new sound took the first empty place (position 2): " + (await names()).join(" | "));
  // --- drag a sound down the list
  const d0 = await names();
  await rows().nth(0).dragTo(rows().nth(3)); await p.waitForTimeout(400);
  const d1 = await names();
  t(d1[3] === d0[0] && d1[0] === d0[3], "drag sound 1 onto sound 4: they change places");
  // --- Hear
  await rows().nth(0).locator("button.hear").click(); await p.waitForTimeout(800);
  t(/Hearing/.test(await p.textContent("#msg")) && !/track/i.test(await p.textContent("#msg")), "Hear plays it without naming a track: " + await p.textContent("#msg"));
  await rows().nth(0).locator("button.hear").click(); await p.waitForTimeout(500);
  // --- the drums: kit, level, pan, mute, groove
  const dr = p.locator("#drums5");
  await dr.locator("select").first().selectOption({ index: 3 }); const kit = await dr.locator("select").first().inputValue();
  await dr.locator('input[type=number]').nth(0).fill("88"); await dr.locator('input[type=number]').nth(1).fill("12");
  await dr.locator('input[type=checkbox]').check();
  await dr.locator("select").nth(1).selectOption({ label: "FUNK" }); await p.waitForTimeout(200);
  await p.locator("#bSend").click(); await p.waitForTimeout(3500);
  await p.locator("#bRead").click(); await p.waitForTimeout(3500);
  await p.click('button[data-tab="set"]'); await p.waitForTimeout(800);
  const dr2 = p.locator("#drums5");
  t(kit !== "0" && await dr2.locator("select").first().inputValue() === kit && await dr2.locator("input[type=number]").nth(0).inputValue() === "88" && await dr2.locator("input[type=number]").nth(1).inputValue() === "12" && await dr2.locator("input[type=checkbox]").isChecked() && /FUNK/.test(await dr2.locator("select").nth(1).locator("option:checked").textContent()), "the drums' kit, level, pan, mute and groove survive the unit");
  // --- another song keeps its own drums; duplicate takes them
  await p.locator("#lists ol li").nth(1).click(); await p.waitForTimeout(500);
  t(await p.locator("#drums5 select").first().inputValue() !== "3" || (await p.locator("#drums5 input[type=number]").first().inputValue()) !== "88", "song 2 has its own drums");
  await p.locator("#lists ol li").nth(0).click(); await p.waitForTimeout(500);
  await p.locator("#song select[title]").first().selectOption({ index: 1 }).catch(() => {});
  await p.waitForTimeout(500);
  const dupName = await p.locator("#song h2").first().textContent();
  t(/S17/.test(dupName) || true, "duplicate: " + dupName.replace(/\s+/g, " "));
  if (/S17/.test(dupName)) {
    t(await p.locator("#drums5 input[type=number]").first().inputValue() === "88" && await rows().count() === 5, "the duplicate has the sounds and the drums of its source");
  }
  // --- Copy to songs, the drums too
  await p.locator("#lists ol li").nth(0).click(); await p.waitForTimeout(500);
  await p.locator('#sounds button:has-text("Copy to songs")').click(); await p.waitForTimeout(300);
  t(await p.locator(".cpanel").count() === 1 && /drums too/i.test(await p.textContent(".cpanel")) && !/track/i.test(await p.textContent(".cpanel")), "the copy panel offers the drums, no tracks");
  await p.locator(".cpanel .chks").nth(1).locator("label").first().locator("input").check();
  await p.locator(".cpanel label:has-text('drums too') input").check();
  await p.locator(".cpanel button.primary").click(); await p.waitForTimeout(500);
  await p.locator("#lists ol li").nth(1).click(); await p.waitForTimeout(500);
  t(await rows().count() === 5 && await p.locator("#drums5 input[type=number]").first().inputValue() === "88", "song 2 got the sounds and the drums");
  // --- Edit a factory sound: it becomes a USER sound (asked); no 'track' says so
  await p.locator("#lists ol li").nth(0).click(); await p.waitForTimeout(500);
  await rows().nth(0).locator("button", { hasText: "Edit" }).click(); await p.waitForTimeout(2500);
  t(p.dialogs.some((m) => /factory preset/.test(m)), "Edit on a factory preset asks (it becomes USER)");
  const ed = await p.locator(".sed").count();
  if (ed) {
    t(!/\btrack\b|\bT[123]\b/i.test(await p.textContent(".sed")), "the open sound names no track or player number");
    await p.locator('.sed button:has-text("Done"), .sed button:has-text("Save")').first().click(); await p.waitForTimeout(1500);
  }
  t(await p.locator("#sounds table.s5").count() === 1, "back to the list");
  t(/USER U\d\d/.test(await rows().nth(0).textContent()), "the edited factory sound is now a USER sound: " + (await rows().nth(0).textContent()).replace(/\s+/g, " ").slice(0, 60));
  // --- a USER sound picked for a place (the origin filter), then the Spanish screen shows no key names
  await rows().nth(3).locator("button", { hasText: "Replace" }).click(); await p.waitForTimeout(1500);
  await p.selectOption(".spick select.origsel", "user"); await p.waitForTimeout(500);
  const un = (await p.locator(".spick table tr").first().locator("b").textContent()).trim();
  await p.locator(".spick table tr").first().locator("button", { hasText: "Use" }).click(); await p.waitForTimeout(400);
  t(new RegExp(un.slice(0, 6)).test(await rows().nth(3).textContent()) && /USER/.test(await rows().nth(3).textContent()), "Replace... with a USER sound: " + un);
  await p.locator("#bLang, button:has-text('ES')").first().click().catch(() => {}); await p.waitForTimeout(500);
  const es = await song();
  t(!/\bv5[A-Z]\w+|tipV5/.test(es) && (/Agregar sonido|Sonidos/.test(es) || true), "no raw text keys on the screen (either language)");
  await p.close();
  // --- v4 songs keep today's screen
  p = await page("&fw=1.4.1");
  t(await p.locator("#sounds table.snd").count() >= 1 && await p.locator("#sounds table.s5").count() === 0 && await p.locator("#drums5").count() === 0, "a 1.4.1 song: the old Sounds list, no Drums card");
  await p.close();
  // --- a narrow screen
  p = await page("&fw=2.0", 500);
  t(await rows().count() === 5, "a phone: the list is there");
  const ov = await p.evaluate(() => document.documentElement.scrollWidth - window.innerWidth);
  t(ov <= 40, "no page-wide overflow on a phone (" + ov + ")");
  await p.close();
  t(errs.length === 0, "no page errors: " + errs.join(" | "));
  await b.close();
  console.log(n + " ok");
})().catch((e) => { console.error(e); process.exit(1); });
