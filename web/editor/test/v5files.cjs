// SPDX-License-Identifier: GPL-3.0-only
// 2.0 v5 songs and files: Import (.lnpsound) on the song card, dropping the file on the list, USER sound -> song (To song),
// Save set file / Open set file round trip. Serve the build on :8766 or set BASE.
// Run: NODE_PATH=$(npm root -g) node web/editor/test/v5files.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const BASE = (process.env.BASE || "http://localhost:8766").replace(/\/editor\/?$/, "");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
const snd = (name, kind) => ({ name, kind, engine: kind === 2 ? "DRUM" : "ANALOG", np: 71, p: Array.from({ length: 71 }, (_, i) => (i === 0 ? 100 : i === 39 ? 0 : 0)), cat: "PAD", pat: kind === 1 && name === "IMPA" ? [60, 64, 67] : [] });
const file = (...s) => JSON.stringify({ format: "livenperf-sound", version: 1, from: { firmware: "2.0", board: 0, pcount: 71 }, sounds: s });
(async () => {
  const b = await chromium.launch(), errs = [];
  const p = await b.newPage({ viewport: { width: 1400, height: 2200 } });
  p.on("pageerror", (e) => errs.push(e.message)); p.on("console", (m) => { if (m.type() === "error") errs.push("console: " + m.text()); });
  p.dialogs = []; p.on("dialog", (d) => { p.dialogs.push(d.message()); d.accept(); });
  await p.goto(BASE + "/editor/?demo&fw=2.0"); await p.waitForTimeout(1500);
  await p.click('button[data-tab="set"]'); await p.waitForTimeout(800);
  const rows = () => p.locator("#sounds table.s5 tbody tr:not(.under)");
  const names = async () => { const o = []; for (let i = 0; i < await rows().count(); i++) o.push((await rows().nth(i).locator("td").nth(1).locator("b").textContent()).trim()); return o; };
  const msg = async () => (await p.textContent("#msg")).replace(/\s+/g, " ");
  const n0 = await rows().count();
  t(n0 >= 3 && await p.locator("#sounds label.btn", { hasText: "Import" }).count() === 1, "the v5 card has an Import button (" + n0 + " sounds)");
  // --- Import: two synth sounds + drums
  await p.locator("#sounds label.btn input[type=file]").setInputFiles({ name: "x.lnpsound", mimeType: "application/json", buffer: Buffer.from(file(snd("IMPA", 1), snd("IMPB", 1), snd("KITX", 2))) });
  await p.waitForTimeout(2500);
  t(await rows().count() === n0 + 2, "import: 2 sounds added, the drums not taken: " + await msg());
  const nm = await names();
  t(nm.includes("IMPA") && nm.includes("IMPB"), "the new sounds are in the list: " + nm.join(" | "));
  const ia = nm.indexOf("IMPA");
  t(/USER/.test(await rows().nth(ia).textContent()), "an imported sound is a USER sound");
  t(/drums/i.test(await msg()) && !/\btrack\b|\bT[123]\b/i.test(await msg()), "the drums note, no track wording");
  t(await rows().nth(ia).locator("td").nth(6).locator("select").inputValue() !== "0", "its pattern went to the bank: P" + await rows().nth(ia).locator("td").nth(6).locator("select").inputValue());
  // --- drop a file on the list
  await p.evaluate((txt) => {
    const dt = new DataTransfer(); dt.items.add(new File([txt], "d.lnpsound", { type: "application/json" }));
    const el = document.querySelector("#sounds .tablewrap");
    el.dispatchEvent(new DragEvent("dragover", { dataTransfer: dt, bubbles: true, cancelable: true }));
    el.dispatchEvent(new DragEvent("drop", { dataTransfer: dt, bubbles: true, cancelable: true }));
  }, file(snd("DROPPED", 1)));
  await p.waitForTimeout(2500);
  t((await names()).includes("DROPPED") && await rows().count() === n0 + 3, "a .lnpsound dropped on the list is added: " + (await names()).join("|") + await msg());
  // --- the song's file: Save, change, Open
  const saved = (await names()).join("|");
  const [dl] = await Promise.all([p.waitForEvent("download"), p.locator("#bSave").click()]);
  const path = "/tmp/v5files-set.json"; await dl.saveAs(path);
  const f = JSON.parse(fs.readFileSync(path, "utf8"));
  t(f.songVer === 5 && f.objects.length > 0, "the set file says songs v5");
  await rows().nth(0).locator("button.danger").click(); await p.waitForTimeout(300);
  await rows().nth(0).locator("button.danger").click(); await p.waitForTimeout(300);
  t((await names()).join("|") !== saved, "two sounds removed");
  await p.locator("#fOpen").setInputFiles(path); await p.waitForTimeout(1500);
  await p.click('button[data-tab="set"]'); await p.waitForTimeout(800);
  t((await names()).join("|") === saved, "Open set file: the song comes back as saved: " + (await names()).join(" | "));
  t(!/\bT[123]\b|\bTrack\b|\bDR\b|\bPart\b/i.test((await p.textContent("#song")).replace(/Time sig/, "")), "no track wording in the song view");
  // --- USER sound -> song (Sounds tab, To song)
  const curName = await p.locator("#song input[type=text]").first().inputValue();
  await p.click('#tabs button[data-tab="sounds"]'); await p.waitForTimeout(1500);
  await p.locator("#sb .scard", { hasText: "IMPA" }).first().click();
  await p.locator("#sb .sbact button", { hasText: "To song" }).click(); await p.waitForTimeout(300);
  const before = n0 + 3;
  t(await p.locator(".uto").count() === 1 && /First empty place/.test(await p.textContent(".uto")) && !/\b1-7\b|track/i.test(await p.textContent(".uto")), "To song: first empty place, no places 1-7 / track wording");
  const opt = await p.locator(".uto select").first().locator("option", { hasText: curName }).first().getAttribute("value");
  await p.locator(".uto select").first().selectOption(opt);
  await p.locator(".uto button", { hasText: "Put it here" }).click(); await p.waitForTimeout(500);
  t(/Put at position/.test(await msg()), "put: " + await msg());
  await p.click('#tabs button[data-tab="set"]'); await p.waitForTimeout(1200);
  t(await rows().count() === before + (before < 16 ? 1 : 0), "the song has the new sound: " + await rows().count());
  // --- Spanish: the new texts exist
  await p.locator("#bLang, button:has-text('ES')").first().click().catch(() => {}); await p.waitForTimeout(500);
  t(!/uTo[A-Z]\w*|v5Import\w+|tipImportSong5/.test(await p.textContent("body")), "no raw text keys (ES)");
  const real = errs.filter((e) => !/Failed to fetch|ERR_TUNNEL|Failed to load resource/.test(e));
  t(real.length === 0, "no page errors: " + real.join(" | "));
  await b.close();
  console.log(n + " ok");
})().catch((e) => { console.error(e); process.exit(1); });
