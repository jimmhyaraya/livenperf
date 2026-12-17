// SPDX-License-Identifier: GPL-3.0-only
// QA redesign 04f64dd (RD-25 "drop undo"): what the Undo of a drop takes back when other changes were made after the drop.
// Demo ?demo&fw=2.0&engines=all, 1440x1000. Song 1 bytes read from the demo unit (object 41) with tests/qa/v20/songcodec.cjs.
//  1. drop DEMO BASS on a free place of S01 (Sounds tab panel); then, in the Set tab, set place 1's level to 77 and the song's
//     BPM to 99; then Ctrl+Z (focus on the page): the drop goes, are the level and the BPM kept?
//  2. drop, Send, then Ctrl+Z: is the sent drop taken back silently (a change to send again)?
//  3. a drag of a place of S01 onto another song in the setlist (a copy), then Ctrl+Z: both songs as before?
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd8-undo.cjs
const R = require("./qa-rd-lib.cjs");
const C = require("../v20/songcodec.cjs");
const { check, info } = R;
const SZ = 274;
const demoSong = (p, slot) => p.evaluate(([slot, SZ]) => { const d = globalThis.__lnpDemo, b = d.objs.get(41 + Math.floor(slot / 14)); const o = (slot % 14) * SZ; return Array.from(b.slice(o, o + SZ)); }, [slot, SZ]);
const sendTxt = (p) => p.$eval("#bSend", (b) => b.textContent.trim());
const panelNames = (p) => p.$$eval("#libpanel ol li", (ls) => ls.map((l) => (l.querySelector(".nm") || {}).textContent));
const ctrlZ = async (p) => { await p.evaluate(() => document.activeElement && document.activeElement.blur && document.activeElement.blur()); await p.keyboard.press("Control+z"); await p.waitForTimeout(800); };
(async () => {
  const p = await R.open({ url: "/editor/?demo&fw=2.0&engines=all", width: 1440, height: 1000 });
  await R.tab(p, "sounds", 2500);
  const n0 = await panelNames(p), free = n0.findIndex((x) => /^(free|libre)$/i.test(x));
  await p.locator("#sb .scard", { hasText: "DEMO BASS" }).first().dragTo(p.locator(`#libpanel ol li[data-place="${free}"]`)); await p.waitForTimeout(800);
  check((await panelNames(p))[free] === "DEMO BASS", `1. DEMO BASS dropped on place ${free + 1}`);
  await R.tab(p, "set", 1200);
  const lv = p.locator("#sounds table.s5 tbody tr:not(.under)").first().locator("td").nth(3).locator("input");
  await lv.fill("77"); await lv.press("Tab"); await p.waitForTimeout(300);
  const bpm = p.locator("#song input[type=number]").first(); const bpm0 = await bpm.inputValue();
  await bpm.fill("99"); await bpm.press("Tab"); await p.waitForTimeout(300);
  info(`after: level place 1 = ${await lv.inputValue()}, BPM ${bpm0} -> ${await bpm.inputValue()}; undo note: ${await p.evaluate(() => (document.querySelector("p.undo") || {}).textContent || "-")}`);
  await ctrlZ(p);
  const lv1 = await p.locator("#sounds table.s5 tbody tr:not(.under)").first().locator("td").nth(3).locator("input").inputValue();
  const bpm1 = await p.locator("#song input[type=number]").first().inputValue();
  const names = await p.$$eval("#sounds table.s5 tbody tr:not(.under)", (rs) => rs.map((r) => r.querySelector("td:nth-child(2) b").textContent.trim()));
  info(`after Ctrl+Z: level place 1 = ${lv1}, BPM ${bpm1}, sounds ${JSON.stringify(names)}`);
  // (47be189, RD-40: the drop's undo goes off on a change of tab, by design: the drop stays)
  check(names.includes("DEMO BASS"), "1. after a trip to the Set tab, Ctrl+Z no longer takes the drop back (RD-40 by design)", "RD-40", names);
  check(lv1 === "77", "1. Ctrl+Z of the drop keeps the level typed after it (77)", "RD-40", lv1);
  check(bpm1 === "99", "1. Ctrl+Z of the drop keeps the BPM typed after it (99)", "RD-40", bpm1);
  // 1b. drop, then Ctrl+Z on the same tab: the drop goes, the rest of the song stays
  await R.tab(p, "sounds", 1500);
  const nb = await panelNames(p), freeB = nb.findIndex((x) => /^(free|libre)$/i.test(x));
  const before1b = await p.evaluate(() => (document.querySelector("#song input[type=number]") || {}).value);
  await p.locator("#sb .scard", { hasText: "DEMO PAD" }).first().dragTo(p.locator(`#libpanel ol li[data-place="${freeB}"]`)); await p.waitForTimeout(800);
  const mid1b = await panelNames(p);
  await ctrlZ(p);
  const after1b = await panelNames(p);
  info(`1b. place ${freeB + 1}: "${nb[freeB]}" -> "${mid1b[freeB]}" -> Ctrl+Z "${after1b[freeB]}"`);
  check(mid1b[freeB] === "DEMO PAD" && /^(free|libre)$/i.test(after1b[freeB]) && after1b.filter((x, i) => i !== freeB).join() === nb.filter((x, i) => i !== freeB).join(), "1b. Ctrl+Z on the same tab takes back only the dropped place", "RD-40", { mid: mid1b[freeB], after: after1b[freeB] });
  // 2. drop, Send, Ctrl+Z
  await p.click("#bSend"); await p.waitForTimeout(3500);
  await R.tab(p, "sounds", 2000);
  const n2 = await panelNames(p), free2 = n2.findIndex((x) => /^(free|libre)$/i.test(x));
  await p.locator("#sb .scard", { hasText: "DEMO BASS" }).first().dragTo(p.locator(`#libpanel ol li[data-place="${free2}"]`)); await p.waitForTimeout(800);
  await p.click("#bSend"); await p.waitForTimeout(3500);
  const sent = await demoSong(p, 0), s0 = await sendTxt(p);
  await R.tab(p, "set", 1000); await R.tab(p, "patterns", 1000); await R.tab(p, "sounds", 1500);
  const note = await p.evaluate(() => (document.querySelector("p.undo") || {}).textContent || "-");
  await ctrlZ(p);
  const s1 = await sendTxt(p), n3 = await panelNames(p);
  info(`2. after Send and a trip through Set / Patterns: undo note "${note}"; Ctrl+Z -> place ${free2 + 1} "${n3[free2]}", Send "${s0}" -> "${s1}"`);
  check(n3[free2] === "DEMO BASS", "2. after Send (and other tabs), Ctrl+Z no longer takes back a drop that is already on the unit", "RD-40", { place: n3[free2], send: s1 });
  // 3. a place of S01 dragged onto S07 in the library (copy), Ctrl+Z
  await p.click("#bSend").catch(() => {}); await p.waitForTimeout(3000);
  await R.tab(p, "set", 1200);
  const s07 = await demoSong(p, 6), s01 = await demoSong(p, 0);
  const lib = p.locator("#lists ol").first().locator("li").nth(6);   // (the setlist: its 7th song, S07)
  await lib.scrollIntoViewIfNeeded();
  await p.locator("#sounds table.s5 tbody tr:not(.under)").nth(1).dragTo(lib); await p.waitForTimeout(800);
  info("3. msg: " + await R.msg(p) + " / Send: " + await sendTxt(p));
  await ctrlZ(p);
  info("3. after Ctrl+Z: Send: " + await sendTxt(p));
  await p.click("#bSend").catch(() => {}); await p.waitForTimeout(3500);
  const a07 = await demoSong(p, 6), a01 = await demoSong(p, 0);
  const d7 = s07.filter((b, i) => b !== a07[i]).length, d1 = s01.filter((b, i) => b !== a01[i]).length;
  check(d7 === 0 && d1 === 0, "3. a copy onto another song + Ctrl+Z + Send: both songs' bytes as before", "RD-25", { s07diff: d7, s01diff: d1 });
  check(p.errs.length === 0, "no page errors", "", p.errs.slice(0, 3));
  await R.close();
  R.done("qa-rd8-undo");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd8-undo"); });
