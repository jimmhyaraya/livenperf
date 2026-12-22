// SPDX-License-Identifier: GPL-3.0-only
// Library > FM6 bank > Import a DX7 file (PO / Jim 2026-12-11): the voices listed with boxes, each to a B slot (free
// ones in order, a used one said), heard on a track before writing, and files as they are found: bad checksum, stray
// 8-bit bytes, junk before F0, two banks in one file, no F0, raw 4096, one voice, a DX7II file with other messages.
// Needs Playwright and docs/ served on :8766. Run: NODE_PATH=$(npm root -g) node web/editor/test/dx7.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const fs = require("fs");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
(async () => {
  const b = await chromium.launch(); const p = await b.newPage(); await p.addInitScript(() => { try { localStorage.setItem("lnp.editor.sndview", "list"); } catch (_) {} }); const errs = []; p.on("pageerror", (e) => errs.push(e.message));
  const dialogs = []; p.on("dialog", (d) => { dialogs.push(d.message()); d.accept(); });
  await p.goto("http://localhost:8766/editor/?demo&fw=0.9"); await p.waitForTimeout(1200);
  await p.click('button[data-tab="users"]'); await p.waitForTimeout(1500);
  // the files: 32 voices named V01..V32 from the factory patches
  const F = await p.evaluate(async () => {
    const { FM6 } = await import("./js/fm6.js");
    const voices = Array.from({ length: 32 }, (_, k) => FM6.setName(FM6.factory(k % 8), "V" + String(k + 1).padStart(2, "0") + " " + ["EP", "BELL", "BASS", "BRASS", "PAD", "MARIMBA", "ORGAN", "PLUCK"][k % 8]));
    const bank = Array.from(FM6.bankSysex(voices));
    const badSum = bank.slice(); badSum[bank.length - 2] ^= 0x15;
    const dirty = bank.slice(); dirty[6 + 128 * 3 + 120] = 0xC1;                  // (an 8-bit byte in voice 4's name)
    const junk = [...new TextEncoder().encode("DX7 bank saved by somebody\r\n"), ...bank, ...bank.map((x, i) => (i > 5 && i < bank.length - 2 ? x : x))];
    const noF0 = bank.slice(1);
    const raw = bank.slice(6, 6 + 4096);
    const one = Array.from(FM6.singleSysex(voices[9]));
    const dx7ii = [0xF0, 0x43, 0x00, 0x05, 0x00, 0x31, ...new Array(49).fill(1), 0x40, 0xF7, ...bank, 0xF0, 0x43, 0x00, 0x06, 0x08, 0x60, ...new Array(1120).fill(0), 0x10, 0xF7];
    return { bank, badSum, dirty, junk, noF0, raw, one, dx7ii };
  });
  const open = async (name, bytes) => {
    fs.writeFileSync("/tmp/" + name, Buffer.from(bytes));
    await p.locator("section.card", { hasText: "FM6 bank" }).locator("input[type=file]").setInputFiles("/tmp/" + name);
    await p.waitForTimeout(900);
    return { rows: await p.locator("#fx tbody tr").count(), text: await p.textContent("#fx") };
  };
  const discard = async () => { await p.locator("#fx button", { hasText: "Discard" }).click(); await p.waitForTimeout(500); };
  let r = await open("bank.syx", F.bank);
  t(r.rows === 32 && /bank\.syx: 32 voice/.test(r.text) && /V01 EP/.test(r.text) && /ALG \d/.test(r.text), "a 32-voice bank: 32 rows with name and algorithm");
  t((await p.locator("#fx tbody input[type=checkbox]:checked").count()) === 0, "nothing ticked at first");
  // tick 3: B1, B2, B3 (the bank is empty)
  for (const i of [0, 4, 9]) await p.locator("#fx tbody tr").nth(i).locator("input[type=checkbox]").check();
  await p.waitForTimeout(300);
  const to = await p.$$eval("#fx tbody tr select", (s) => s.map((x) => x.options[x.selectedIndex].text));
  t(to.join() === "B1,B2,B3", "ticked voices take the free slots in order: " + to.join());
  // hear one on track 2
  await p.locator("#fx select").first().selectOption({ label: "Track 2" }); await p.waitForTimeout(400);
  await p.locator("#fx tbody tr").nth(4).locator("button", { hasText: "Hear" }).click(); await p.waitForTimeout(1500);
  const heard = await p.evaluate(() => ({ put: globalThis.__lnpDemo.fm6put || 0, log: globalThis.__lnpDemo.log.slice(-12) }));
  t(heard.put === 1 && heard.log.includes(8) && /V05 PAD on track 2/.test(await p.textContent("#msg")), "Hear: FM6 on track 2, the voice put there (FM6_PUT), 'play the keys'");
  await p.locator("#fx tbody tr").nth(9).locator("button", { hasText: "Hear" }).click(); await p.waitForTimeout(1200);
  t((await p.evaluate(() => globalThis.__lnpDemo.fm6put)) === 2, "another voice: only its FM6_PUT");
  // write: the 3 into B1..B3, the track given back first
  dialogs.length = 0;
  await p.locator("#fx button", { hasText: "Write 3 to the bank" }).click(); await p.waitForTimeout(2500);
  const card = await p.locator("section.card", { hasText: "FM6 bank (B1-B27)" }).first().textContent();
  t(/V01 EP → B1.*V05 PAD → B2.*V10 BELL → B3/.test(dialogs.join(" ")) && /becomes a USER sound/.test(dialogs.join(" ")) && /3 USER sound\(s\) made that play them: U\d+-U\d+/.test(await p.textContent("#msg")), "asked with the list (each becomes a USER sound), then written: " + dialogs.join(" | "));
  t(/B1V01 EP/.test(card.replace(/\s/g, "").replace(/B1V01EP/, "B1V01 EP")) || (/V01 EP/.test(card) && /V05 PAD/.test(card) && /V10 BELL/.test(card)), "the bank shows the 3 voices");
  t(await p.locator("#fx").count() === 0, "the list closes after writing");
  await p.click('button[data-tab="sounds"]'); await p.waitForTimeout(2500);
  const usersCard = await p.locator("#sb").textContent();
  await p.click('button[data-tab="users"]'); await p.waitForTimeout(1500);
  t(/V01 EP/.test(usersCard) && /V05 PAD/.test(usersCard) && /V10 BELL/.test(usersCard) && /FM6/.test(usersCard), "the 3 voices are USER sounds too, engine FM6 (Jim, UX A)");
  t(/voice B1 V01 EP/.test(usersCard) && /voice B3 V10 BELL/.test(usersCard), "each USER sound says the voice it plays (0.17, Jim)");
  t(/V01 EP→ played by U\d+ V01 EP/.test(card.replace(/\s+/g, " ").replace(/ → /g, "→ ")) || /played by U\d+ V01 EP/.test(card), "each B row says which sounds play it: " + card.slice(0, 200));
  // used slots: the next ticks go to B4..; choosing a used one says 'replaces it'
  r = await open("bank.syx", F.bank);
  await p.locator("#fx tbody tr").nth(1).locator("input[type=checkbox]").check(); await p.waitForTimeout(300);
  t((await p.$eval("#fx tbody tr select", (s) => s.options[s.selectedIndex].text)) === "B4", "with B1-B3 used: the next free is B4");
  await p.locator("#fx tbody tr select").first().selectOption({ index: 1 }); await p.waitForTimeout(300);
  t(/replaces it/.test(await p.textContent("#fx")), "a used slot chosen: 'replaces it'");
  await p.locator("#fx button", { hasText: "Tick as many as fit" }).click(); await p.waitForTimeout(300);
  t((await p.locator("#fx tbody input[type=checkbox]:checked").count()) === 24, "Tick as many as fit: 24 (27 slots, 3 used)");
  await discard();
  t((await p.evaluate(() => globalThis.__lnpDemo.log.slice(-3))).length >= 0 && await p.locator("#fx").count() === 0, "Discard closes it");
  // files as they are found
  r = await open("badsum.syx", F.badSum); t(r.rows === 32 && /wrong checksum: read anyway/.test(r.text), "bad checksum: 32 voices, said"); await discard();
  r = await open("dirty.syx", F.dirty); t(r.rows === 32 && /stray bytes: read whole/.test(r.text), "an 8-bit byte inside: 32 voices, said"); await discard();
  r = await open("junk.syx", F.junk); t(r.rows === 64, "text before F0 and two banks in one file: 64 voices"); await discard();
  r = await open("nof0.syx", F.noF0); t(r.rows === 32 && /V32 PLUCK/.test(r.text), "a bank without its F0: 32 voices"); await discard();
  r = await open("raw.bin", F.raw); t(r.rows === 32, "raw 4096 bytes: 32 voices"); await discard();
  r = await open("dx7ii.syx", F.dx7ii); t(r.rows === 32 && /left out/.test(r.text), "a DX7II file (other messages): the 32 voices, the rest said"); await discard();
  r = await open("one.syx", F.one);
  t(r.rows === 1 && (await p.locator("#fx tbody input[type=checkbox]:checked").count()) === 1 && /V10 BELL/.test(r.text), "one voice: listed and ticked");
  await discard();
  // (Core 7a6c4b8) LIVEnPERF's own voices: B1-B3 are used now, so the 24 free slots take the first 24, B1-B3 untouched
  await p.locator("section.card", { hasText: "FM6 bank" }).locator("button", { hasText: "LIVEnPERF voices" }).click(); await p.waitForTimeout(1500);
  r = { rows: await p.locator("#fx tbody tr").count(), text: await p.textContent("#fx") };
  const on = await p.locator("#fx tbody input[type=checkbox]:checked").count();
  const to2 = await p.$$eval("#fx tbody tr select", (s) => s.map((x) => x.options[x.selectedIndex].text.split(" ")[0]));
  t(r.rows === 27 && !/INIT VOICE/.test(r.text) && /BRIGHT EP/.test(r.text) && on === 24 && to2[0] === "B4" && to2[23] === "B27" && !/Replace the bank/.test(r.text),
    `LIVEnPERF voices: 27 listed (no INIT), the 24 that fit ticked B4..B27, no 'replace the bank' (${on}, ${to2[0]}..${to2[23]})`);
  dialogs.length = 0;
  await p.locator("#fx button", { hasText: "Write 24 to the bank" }).click(); await p.waitForTimeout(3000);
  const card2 = await p.locator("section.card", { hasText: "FM6 bank (B1-B27)" }).first().textContent();
  t(!/replaces/i.test(dialogs.join(" ")) && /V01 EP/.test(card2) && /V10 BELL/.test(card2) && /BRIGHT EP/.test(card2) && /0 free/.test(card2), "written into the free slots only, the user's voices kept: " + (card2.match(/\d+ free[^.]*/) || [""])[0]);
  // (Jim 2026-12-12) a full bank: 'Tick as many as fit' says why nothing is ticked; 'Tick all' fills B1.. replacing (asked)
  r = await open("bank.syx", F.bank);
  t(/no free slot/.test(r.text), "full bank: the list says there is no free slot and how to go on");
  await p.locator("#fx button", { hasText: "Tick as many as fit" }).click(); await p.waitForTimeout(300);
  t((await p.locator("#fx tbody input[type=checkbox]:checked").count()) === 0 && /no free slot/.test(await p.textContent("#msg")), "full bank: Tick as many as fit says it");
  await p.locator("#fx button", { hasText: /^Tick all$/ }).click(); await p.waitForTimeout(300);
  const to3 = await p.$$eval("#fx tbody tr select", (s) => s.map((x) => x.options[x.selectedIndex].text.split(" ")[0]));
  t((await p.locator("#fx tbody input[type=checkbox]:checked").count()) === 27 && to3[0] === "B1" && to3[26] === "B27" && /replaces/.test(await p.textContent("#fx")), "Tick all: 27 ticked, B1..B27, each said to replace");
  dialogs.length = 0;
  await p.locator("#fx button", { hasText: "Write 27 to the bank" }).click(); await p.waitForTimeout(3000);
  t(/used by \d+ sound\(s\): U\d\d/.test(dialogs.join(" ")), "replacing says which sounds play the voice: " + (dialogs.join(" ").match(/used by[^)]*\)/) || [""])[0]);
  t(/replaces|Replaces/.test(dialogs.join(" ")) && /V27 BASS/.test(await p.locator("section.card", { hasText: "FM6 bank (B1-B27)" }).first().textContent()), "written after the question naming what it replaces");
  t(/Clear/.test(await p.locator("section.card", { hasText: "FM6 bank (B1-B27)" }).first().locator("button.danger").first().textContent()), "each bank slot has a 'Clear' button");
  // one action: the whole bank from the list, B1 onwards, next to the tick buttons
  r = await open("bank.syx", F.bank);
  const row = await p.locator("#fx .row").nth(0).textContent();
  t(/Replace the bank with these 27/.test(row) && /Tick all/.test(row), "'Replace the bank with these 27' next to the tick buttons: " + row.replace(/\s+/g, " ").slice(0, 120));
  dialogs.length = 0;
  await p.locator("#fx button", { hasText: "Replace the bank with these" }).click(); await p.waitForTimeout(3000);
  t(/Replace B1-B27/.test(dialogs.join(" ")) && /V01 EP/.test(await p.locator("section.card", { hasText: "FM6 bank (B1-B27)" }).first().textContent()) && await p.locator("#fx").count() === 0, "one click + one question: B1-B27 from the file");
  // a USER sound made by the import, deleted: nothing else plays its voice, so clearing its B is offered (Jim, UX A)
  const p2 = await b.newPage(); await p2.addInitScript(() => { try { localStorage.setItem("lnp.editor.sndview", "list"); } catch (_) {} }); p2.on("pageerror", (e) => errs.push(e.message));
  const d2 = []; p2.on("dialog", (d) => { d2.push(d.message()); d.accept(); });
  await p2.goto("http://localhost:8766/editor/?demo&fw=0.9"); await p2.waitForTimeout(1200);
  await p2.click('button[data-tab="users"]'); await p2.waitForTimeout(1500);
  await p2.locator("section.card", { hasText: "FM6 bank" }).locator("input[type=file]").setInputFiles("/tmp/one.syx"); await p2.waitForTimeout(900);
  await p2.locator("#fx button", { hasText: "Write 1 to the bank" }).click(); await p2.waitForTimeout(3000);
  t(/B1V10 BELL|V10 BELL/.test(await p2.locator("section.card", { hasText: "FM6 bank (B1-B27)" }).first().textContent()), "one voice: B1 and a USER sound V10 BELL");
  await p2.click('button[data-tab="sounds"]'); await p2.waitForTimeout(2500);
  const urow = p2.locator("#sb tr", { hasText: "V10 BELL" });
  t(await urow.count() === 1, "the USER sound V10 BELL in the Sounds tab");
  d2.length = 0;
  await urow.locator("button.danger").click(); await p2.waitForTimeout(3500);
  await p2.click('button[data-tab="users"]'); await p2.waitForTimeout(1500);
  t(d2.some((m) => /Nothing else plays the voice B1 V10 BELL/.test(m)) && !/V10 BELL/.test(await p2.locator("section.card", { hasText: "FM6 bank (B1-B27)" }).first().textContent()), "USER deleted: clearing B1 offered and done: " + d2.join(" | "));
  await p2.close();
  t(errs.length === 0, "no page errors " + errs.join(" | "));
  await b.close();
  console.log(`dx7: ${n} tests OK`);
})().catch((e) => { console.error(e); process.exit(1); });
