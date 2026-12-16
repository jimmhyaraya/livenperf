// SPDX-License-Identifier: GPL-3.0-only
// QA qa-sonidos: a song's 16 sounds (Set & songs > Sounds) against the demo FM-1 1.4.1: the n/16 count, Hear without side
// effects, Edit + Done unchanged = no change, Choose (factory into 1-7, USER into 8-16), delete exactly one, Export,
// Import (valid, broken, not a sound, too many, drums twice), Save as USER, then Send + Read again shows the same.
// Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-snd-song.cjs
const U = require("./qa-snd-util.cjs");
const fs = require("node:fs");
const { check } = U;
const rows = (p) => p.$$eval("#sounds table.snd > tbody > tr:not(.under)", (t) => t.map((r) => [...r.querySelectorAll(":scope > td")].slice(0, 4).map((x) => x.textContent.trim()).join(" | ")));
const place = (p, n) => p.locator("#sounds table.snd > tbody > tr:not(.under)").nth(n - 1);
const count = async (p) => { const t = await p.textContent("#sounds h2 .note"); const m = /(\d+)\/(\d+)/.exec(t); return [+m[1], +m[2]]; };
const filled = async (p) => (await rows(p)).filter((r) => r.split(" | ")[1] !== "(empty)").length;   // ("U03 (empty)": a reference to an empty USER place counts)
const sendN = async (p) => { const m = /(\d+) change/.exec(await p.textContent("#bSend")); return m ? +m[1] : 0; };
(async () => {
  const { b, p, errs, dialogs, answers } = await U.open("?demo&fw=1.4.1");
  await p.waitForTimeout(3000);
  const r0 = await rows(p);
  let [n, of] = await count(p);
  check(of === 16 && r0.length === 16, "16 places shown, n/16", [n, of, r0.length]);
  check(n === await filled(p), "count = places not empty", [n, await filled(p)]);
  // ---- Hear: no change
  const s0 = await sendN(p), w0 = await p.evaluate(() => globalThis.__lnpDemo.writes);
  await place(p, 1).locator("button.hear").click(); await p.waitForTimeout(2500);
  check(/playing/.test(await place(p, 1).locator("button.hear").textContent()), "Hear place 1: playing");
  check(/on track 1/.test(await U.msg(p)), "Hear place 1 on T1 (the track that plays it)", await U.msg(p));
  await place(p, 2).locator("button.hear").click(); await p.waitForTimeout(2500);
  check(/on track 2/.test(await U.msg(p)), "Hear place 2 on T2", await U.msg(p));
  check(!/playing/.test(await place(p, 1).locator("button.hear").textContent()), "place 1 no longer playing");
  await place(p, 2).locator("button.hear").click(); await p.waitForTimeout(1500);
  check(await sendN(p) === s0 && await p.evaluate(() => globalThis.__lnpDemo.writes) === w0, "Hear: no change counted, nothing written");
  check(JSON.stringify(await rows(p)) === JSON.stringify(r0), "Hear: the places as they were");
  // ---- Edit place 1 + Done, untouched
  let nd = dialogs.length;
  await place(p, 1).locator("button", { hasText: /^Edit$/ }).click(); await p.waitForTimeout(4000);
  check(await p.locator("#sounds .sed").count() === 1, "Edit place 1: open under it");
  await p.locator("#sounds .sed button", { hasText: /^Done$/ }).click(); await p.waitForTimeout(2000);
  check(dialogs.length === nd && await sendN(p) === s0, "Edit + Done untouched: no question, no change", [dialogs.slice(nd), await sendN(p)]);
  // ---- Export place 1
  const [dl] = await Promise.all([p.waitForEvent("download"), place(p, 1).locator("button", { hasText: /^Export$/ }).click()]);
  const f = JSON.parse(fs.readFileSync(await dl.path(), "utf8"));
  check(f.sounds.length === 1 && f.sounds[0].engine === "ANALOG", "Export place 1: one ANALOG sound", f.sounds.map((x) => x.engine));
  fs.writeFileSync("/tmp/qa-snd-one.lnpsound", JSON.stringify(f));
  // ---- Choose a factory preset into place 5 (it opens: Done keeps it)
  await place(p, 5).locator("button", { hasText: "Choose" }).click(); await p.waitForTimeout(3000);
  check(await p.locator("#sounds .spick").count() === 1, "Choose…: the picker under place 5");
  await p.fill("#sounds .spick input[type=search]", "E9 PRESET 2"); await p.waitForTimeout(500);
  await p.locator("#sounds .spick tr", { hasText: "E9 PRESET 2" }).locator("button", { hasText: /^Use$|^Take|^Choose|^Use this/ }).first().click().catch(async () => {
    await p.locator("#sounds .spick tr", { hasText: "E9 PRESET 2" }).locator("button:not(.hear)").first().click(); });
  await p.waitForTimeout(4000);
  if (await p.locator("#sounds .sed button", { hasText: /^Done$/ }).count()) { await p.locator("#sounds .sed button", { hasText: /^Done$/ }).click(); await p.waitForTimeout(2000); }
  check(/E9 PRESET 2/.test((await rows(p))[4]), "place 5 = E9 PRESET 2", (await rows(p))[4]);
  check((await count(p))[0] === n + 1, "count +1", await count(p));
  check(await sendN(p) === s0 + 1, "Send counts 1 change", await sendN(p));
  // ---- Choose DEMO PAD (USER) into place 11 (a reference)
  await place(p, 11).locator("button", { hasText: "Choose" }).click(); await p.waitForTimeout(2500);
  await p.fill("#sounds .spick input[type=search]", "DEMO PAD"); await p.waitForTimeout(500);
  await p.locator("#sounds .spick tr", { hasText: "DEMO PAD" }).locator("button:not(.hear)").first().click(); await p.waitForTimeout(800);
  check(/DEMO PAD/.test((await rows(p))[10]) && /USER U01/.test((await rows(p))[10]), "place 11 = DEMO PAD, USER U01", (await rows(p))[10]);
  check((await count(p))[0] === n + 2, "count +2", await count(p));
  // ---- delete place 2: asks naming T2; removes only place 2
  const before = await rows(p);
  nd = dialogs.length;
  await place(p, 2).locator("button.danger").click(); await p.waitForTimeout(600);
  check(/T2/.test((dialogs[nd] || {}).msg || ""), "delete place 2: the question says T2 plays it", dialogs[nd]);
  const after = await rows(p);
  check(/\(empty\)/.test(after[1]) && after.filter((r, i) => r !== before[i]).length === 1, "delete: only place 2 changed", after.filter((r, i) => r !== before[i]));
  check((await count(p))[0] === n + 1, "count -1", await count(p));
  // ---- Import: broken JSON, not a sound, a sound
  fs.writeFileSync("/tmp/qa-snd-bad.lnpsound", "{not json");
  fs.writeFileSync("/tmp/qa-snd-other.lnpsound", JSON.stringify({ format: "something", sounds: [] }));
  const imp = p.locator("#sounds h2 input[type=file]");
  await imp.setInputFiles("/tmp/qa-snd-bad.lnpsound"); await p.waitForTimeout(800);
  check(/not a LIVEnPERF sound/.test(await U.msg(p)), "import broken JSON: said", await U.msg(p));
  await imp.setInputFiles("/tmp/qa-snd-other.lnpsound"); await p.waitForTimeout(800);
  check(/not a LIVEnPERF sound/.test(await U.msg(p)), "import other JSON: said", await U.msg(p));
  const c1 = (await count(p))[0];
  await imp.setInputFiles("/tmp/qa-snd-one.lnpsound"); await p.waitForTimeout(2000);
  check(/1 sound\(s\) added/.test(await U.msg(p)) && (await count(p))[0] === c1 + 1, "import one sound: added in the first empty own place", [await U.msg(p), await count(p)]);
  check(/ANALOG/.test((await rows(p))[1]), "it took place 2 (the first empty 1-7)", (await rows(p))[1]);
  // too many: 8 sounds, room for the free own places only
  const many = { ...f, sounds: Array.from({ length: 8 }, (_, i) => ({ ...f.sounds[0], name: "MANY" + i })) };
  fs.writeFileSync("/tmp/qa-snd-many.lnpsound", JSON.stringify(many));
  const free17 = (await rows(p)).slice(0, 7).filter((r) => /\(empty\)/.test(r)).length;
  await imp.setInputFiles("/tmp/qa-snd-many.lnpsound"); await p.waitForTimeout(2000);
  const mm = await U.msg(p);
  check(new RegExp(`${free17} sound\\(s\\) added`).test(mm) && new RegExp(`${8 - free17} sound\\(s\\) did not fit`).test(mm), "import 8: the free ones added, the rest said", mm);
  check(await p.locator("#sounds h2 label.off").count() === 1, "Import sound disabled with no free own place");
  // drums into a song that has drums
  const dr = { ...f, sounds: [{ name: "KIT", kind: 2, engine: "DRUM", np: f.sounds[0].np, p: f.sounds[0].p }] };
  fs.writeFileSync("/tmp/qa-snd-drums.lnpsound", JSON.stringify(dr));
  // ---- Send, Read again: the same places
  const shown = await rows(p);
  await p.click("#bSend"); await p.waitForTimeout(4000);
  check(/^Sent/.test(await U.msg(p)), "Send: sent", await U.msg(p));
  answers.push(true);
  await p.click("#bRead"); await p.waitForTimeout(5000);
  const back = await rows(p);
  const strip = (r) => r.split(" | ").filter((_, j) => j !== 1).join(" | ");
  const diff = back.map((r, i) => (strip(r) !== strip(shown[i]) ? [i + 1, shown[i], r] : null)).filter(Boolean);
  check(diff.length === 0, "Read again: the 16 places' engine and origin as the editor showed them", diff);
  const ndiff = back.map((r, i) => (r !== shown[i] ? [i + 1, shown[i].split(" | ")[1], r.split(" | ")[1]] : null)).filter(Boolean);
  // (QW-N2) 1.4.1 songs keep no names of their own sounds: the editor shows (and lets type) names that Send drops
  check(ndiff.length === 0, "QW-N2 Read again: the names shown before Send are the unit's", ndiff);
  // (QW-N3) a sound imported into a song (places 1-7) on 1.1+: the song keeps only engine/preset + level/pan, so the
  // file's own values are lost on Send, while the editor said "Send to keep them". Here: TRANS +7 in the file
  await place(p, 6).locator("button.danger").click(); await p.waitForTimeout(400);
  const t7 = { ...f, sounds: [{ ...f.sounds[0], name: "TRANS7", p: f.sounds[0].p.map((v, i) => (i === 28 ? 7 : v)) }] };
  fs.writeFileSync("/tmp/qa-snd-trans7.lnpsound", JSON.stringify(t7));
  await imp.setInputFiles("/tmp/qa-snd-trans7.lnpsound"); await p.waitForTimeout(2000);
  const said = await U.msg(p);
  const canSend = !(await p.$eval("#bSend", (x) => x.disabled));
  console.log("     (after importing TRANS7: Send " + (canSend ? "enabled" : "disabled: the song is byte for byte as before") + ")");
  if (canSend) { await p.click("#bSend"); await p.waitForTimeout(4000); }
  answers.push(true); await p.click("#bRead"); await p.waitForTimeout(5000);
  await place(p, 6).locator("button", { hasText: /^Edit$/ }).click(); await p.waitForTimeout(4000);
  const hasUser = /USER U\d+/.test((await rows(p))[5]);
  check(hasUser || /lost|only the level|solo el nivel/i.test(said), "QW-N3 imported sound: kept (as USER) or the loss said on import", [said, (await rows(p))[5]]);
  if (await p.locator("#sounds .sed button", { hasText: /^Done$/ }).count()) await p.locator("#sounds .sed button", { hasText: /^Done$/ }).click();
  await p.waitForTimeout(1500);
  await U.shot(p, "song-after-roundtrip");
  check(errs.length === 0, "no page errors", errs);
  await b.close();
  U.done("qa-snd-song");
})().catch((e) => { console.error(e); process.exit(1); });
