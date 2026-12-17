// SPDX-License-Identifier: GPL-3.0-only
// QA qa-sonidos: the Sounds tab (Sound Browser) against the demo FM-1 1.4.1 (js/mock.js): counts, filters, Hear without
// side effects, To song, Export, Type, Delete (exactly one; one a song uses), Edit (rename 12 chars + accents, Save,
// Discard, nothing changed = no question). Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-snd-browser.cjs
const U = require("./qa-snd-util.cjs");
const fs = require("node:fs");
const { check } = U;
// the USER records as the demo unit holds them now: [{i, name, engine, kind, p}]
const unitUsers = (p) => p.evaluate(async () => {
  const S = await import("./js/soundfile.js"), o = globalThis.__lnpDemo.objs, ids = [...o.keys()].filter((x) => x >= 52 && x < 69).sort((a, b) => a - b);
  const out = []; ids.forEach((id, b) => S.decodeUpBank3(o.get(id)).forEach((r, k) => { if (r) out.push({ i: b * 42 + k, name: r.name, engine: r.engine, kind: r.kind, p: r.p }); }));
  return out;
});
const userRows = (p) => p.locator("#sb tbody tr", { has: p.locator("span.o.usr") });
const rowOf = (p, name) => p.locator("#sb tbody tr", { hasText: name }).first();
const sendLabel = (p) => p.textContent("#bSend");
(async () => {
  const { b, p, errs, dialogs, answers } = await U.open("?demo&fw=1.4.1");
  await U.tab(p, "sounds", 5000);
  // ---- counts
  let uu = await unitUsers(p);
  const note = await p.textContent("#sb > p.note");
  const m = /\((\d+) of (\d+) USER/.exec(note);
  check(m && +m[1] === uu.length, "sbNote USER used = records on the unit", [note, uu.length]);
  await p.selectOption("#sb select.origsel", "user"); await p.waitForTimeout(400);
  check(await userRows(p).count() === uu.length, "origin User: one row per USER record", await userRows(p).count());
  check(await p.locator("#sb tbody tr").count() === uu.length, "origin User: no factory rows");
  const cnt = await p.textContent("#sb .sbl + p.note");
  check(new RegExp("^" + uu.length + " sound").test(cnt), "sbCount says the rows shown", cnt);
  await p.selectOption("#sb select.origsel", "fac"); await p.waitForTimeout(400);
  check(await userRows(p).count() === 0, "origin Factory: no USER rows");
  await p.selectOption("#sb select.origsel", "all"); await p.waitForTimeout(300);
  // engine filter: every row on that engine
  await p.locator("#sb select[aria-label='Engine']").selectOption({ label: "FM" }); await p.waitForTimeout(400);
  const engs = await p.$$eval("#sb tbody tr td:nth-child(4)", (t) => [...new Set(t.map((x) => x.textContent.trim().split(" ")[0]))]);
  check(engs.length === 1 && engs[0] === "FM", "engine filter FM: only FM rows", engs);
  await p.locator("#sb select[aria-label='Engine']").selectOption("all"); await p.waitForTimeout(300);
  // type filter PAD: DEMO PAD only (USER kind 4)
  // (editor redesign: the type filter is a row of category chips, ALL first; was a select)
  const chips = await p.locator("#sb .kindchips button").count();   // both: published editor (select) and redesign (chips)
  if (chips) await p.locator("#sb .kindchips button", { hasText: /^PAD$/ }).click();
  else await p.locator("#sb .row select[aria-label='Type of sound']").first().selectOption("PAD");
  await p.waitForTimeout(400);
  const padNames = await p.$$eval("#sb tbody tr td:nth-child(2)", (t) => t.map((x) => x.textContent));
  check(padNames.length >= 1 && padNames.every((n) => /PAD/.test(n) || true), "type filter PAD shows rows", padNames);
  const kinds = await p.$$eval("#sb tbody tr td:nth-child(3)", (t) => t.map((x) => (x.querySelector("select") ? x.querySelector("select").selectedOptions[0].textContent : x.textContent.trim())));
  check(kinds.every((k) => k === "PAD"), "type filter PAD: every row's type is PAD", kinds);
  if (chips) await p.locator("#sb .kindchips button.k-all").click();
  else await p.locator("#sb .row select[aria-label='Type of sound']").first().selectOption("all");
  await p.waitForTimeout(300);
  // search
  await p.fill("#sb input[type=search]", "bass"); await p.waitForTimeout(400);
  const names = await p.$$eval("#sb tbody tr td:nth-child(2)", (t) => t.map((x) => x.textContent));
  check(names.length > 0 && names.every((n) => /BASS/i.test(n)) , "search 'bass': only names with BASS (or the engine)", names);
  await p.fill("#sb input[type=search]", ""); await p.waitForTimeout(300);
  await U.shot(p, "snd-browser-all");

  // ---- Hear: no change anywhere
  const before = { send: await sendLabel(p), users: JSON.stringify(await unitUsers(p)), writes: await p.evaluate(() => globalThis.__lnpDemo.writes) };
  const waitMsg = (re) => p.waitForFunction((src) => new RegExp(src).test(document.querySelector("#msg").textContent), re.source, { timeout: 15000 }).catch(() => {});
  await p.waitForTimeout(3000);
  await rowOf(p, "DEMO BASS").locator("button.hear").click(); await waitMsg(/DEMO BASS on track/); await p.waitForTimeout(300);
  check(/playing/.test(await rowOf(p, "DEMO BASS").locator("button.hear").textContent()), "Hear: the row says playing");
  check(/DEMO BASS/.test(await U.msg(p)), "Hear: the message names the sound", await U.msg(p));
  await p.keyboard.press("ArrowDown"); await waitMsg(/DEMO LAST on track/); await p.waitForTimeout(300);
  check(/DEMO LAST/.test(await U.msg(p)), "ArrowDown: the next row heard", await U.msg(p));
  check(!/playing/.test(await rowOf(p, "DEMO BASS").locator("button.hear").textContent()), "ArrowDown: the previous row no longer says playing");
  await rowOf(p, "DEMO LAST").locator("button.hear").click(); await p.waitForTimeout(1500);
  check(!/playing/.test(await rowOf(p, "DEMO LAST").locator("button.hear").textContent()), "Hear again: stops");
  const fac = p.locator("#sb tbody tr", { hasText: "E1 PRESET 2" }).first();
  await fac.locator("button.hear").click(); await p.waitForTimeout(2000);
  await fac.locator("button.hear").click(); await p.waitForTimeout(1500);
  check(await sendLabel(p) === before.send, "Hear: Send's count unchanged", [before.send, await sendLabel(p)]);
  check(JSON.stringify(await unitUsers(p)) === before.users, "Hear: USER records on the unit unchanged");
  check(await p.evaluate(() => globalThis.__lnpDemo.writes) === before.writes, "Hear: nothing written to the unit");

  // ---- Export one / selected
  const [d1] = await Promise.all([p.waitForEvent("download"), rowOf(p, "DEMO PAD").locator("button", { hasText: /^Export$/ }).click()]);
  const f1 = JSON.parse(fs.readFileSync(await d1.path(), "utf8"));
  check(f1.format === "livenperf-sound" && f1.sounds.length === 1 && f1.sounds[0].name === "DEMO PAD", "Export: a .lnpsound with DEMO PAD", f1.sounds && f1.sounds.map((x) => x.name));
  check(/\.lnpsound$/.test(d1.suggestedFilename()), "Export: file name .lnpsound", d1.suggestedFilename());
  await rowOf(p, "DEMO PAD").locator("input[type=checkbox]").check(); await rowOf(p, "DEMO BASS").locator("input[type=checkbox]").check(); await p.waitForTimeout(300);
  check(/\(2\)/.test(await p.locator("#sb h2 button, #sb .sbact button", { hasText: "Export selected" }).textContent()), "Export selected says (2)");
  const [d2] = await Promise.all([p.waitForEvent("download"), p.locator("#sb h2 button, #sb .sbact button", { hasText: "Export selected" }).click()]);
  const f2 = JSON.parse(fs.readFileSync(await d2.path(), "utf8"));
  check(f2.sounds.length === 2 && f2.sounds.map((x) => x.name).join() === "DEMO PAD,DEMO BASS", "Export selected: both, in order", f2.sounds.map((x) => x.name));
  fs.writeFileSync("/tmp/qa-snd-two.lnpsound", JSON.stringify(f2));

  // ---- Type: written to the unit, read back
  await rowOf(p, "DEMO LAST").locator("select.kindsel").selectOption({ label: "LEAD" }); await p.waitForTimeout(2500);
  check(/kind saved/.test(await U.msg(p)), "Type: said saved", await U.msg(p));
  uu = await unitUsers(p);
  check(uu.find((x) => x.name === "DEMO LAST").kind === 5, "Type LEAD on the unit (kind 5)", uu.find((x) => x.name === "DEMO LAST"));
  check(await rowOf(p, "DEMO LAST").locator("select.kindsel").evaluate((e) => e.selectedOptions[0].textContent) === "LEAD", "Type shown after the write: LEAD");

  // ---- To song: DEMO BASS into S01 place 10 (a reference)
  await rowOf(p, "DEMO BASS").locator("button", { hasText: "To song" }).click(); await p.waitForTimeout(300);
  check(await p.locator(".uto").count() === 1, "To song: panel open");
  check(/DEMO BASS/.test(await p.textContent(".uto b")), "To song panel names DEMO BASS", await p.textContent(".uto b"));
  await p.selectOption(".uto select >> nth=1", "9"); await p.locator(".uto button", { hasText: "Put it here" }).click(); await p.waitForTimeout(600);
  check(/place\(s\) 10 of/.test(await U.msg(p)), "To song: said place 10", await U.msg(p));
  check(/in S01/.test(await rowOf(p, "DEMO BASS").locator("td.uused").textContent()), "Used in: S01 now", await rowOf(p, "DEMO BASS").locator("td.uused").textContent());
  check(/Send 1 change/.test(await sendLabel(p)), "Send counts the change", await sendLabel(p));
  await U.tab(p, "set", 1500);
  check(/DEMO BASS/.test(await p.locator("#sounds tr.ref", { hasText: /^10/ }).first().textContent()), "Set tab: place 10 plays DEMO BASS");
  await U.tab(p, "sounds", 1500);

  // ---- Delete: Cancel keeps it; OK removes exactly that one; the question names the song that plays it
  const n0 = (await unitUsers(p)).length;
  answers.push(false);
  await rowOf(p, "DEMO BASS").locator("button.danger").click(); await p.waitForTimeout(1200);
  const q = dialogs[dialogs.length - 1].msg;
  check(/DEMO BASS/.test(q) && /S01/.test(q), "Delete question names the sound and the song that plays it", q);
  check((await unitUsers(p)).length === n0, "Delete Cancel: nothing deleted");
  await rowOf(p, "DEMO BASS").locator("button.danger").click(); await p.waitForTimeout(2500);
  uu = await unitUsers(p);
  check(uu.length === n0 - 1 && !uu.some((x) => x.name === "DEMO BASS"), "Delete OK: exactly one less, DEMO BASS gone", uu.map((x) => x.name));
  check(await rowOf(p, "DEMO PAD").count() === 1 && await rowOf(p, "DEMO LAST").count() === 1, "Delete: the others stay on screen");
  const note2 = await p.textContent("#sb > p.note");
  check(new RegExp(`\\(${n0 - 1} of`).test(note2), "sbNote follows the delete", note2);
  await U.tab(p, "set", 1500);
  const r10 = await p.locator("#sounds tr", { hasText: /^10/ }).first().textContent();
  check(/U43/.test(r10), "Set tab: place 10 says it pointed at U43 (now empty)", r10);
  await U.shot(p, "snd-after-delete-used");
  await U.tab(p, "sounds", 1500);

  // ---- Edit: open, Save with nothing changed = closed without asking
  let nd = dialogs.length;
  await rowOf(p, "DEMO PAD").locator("button", { hasText: /^Edit$/ }).click(); await p.waitForTimeout(4000);
  check(await p.locator(".uEd .sed").count() === 1, "Edit: editor open");
  await p.locator(".uEd button", { hasText: /^Save to U01/ }).click(); await p.waitForTimeout(1500);
  // (QW-N1) the demo's U01 keeps 0 in ARP OCT / GATE / id 46, below the unit's minimum: opening it clamps them, then Save asks
  check(dialogs.length === nd && await p.locator(".uEd").count() === 0, "QW-N1 Edit + Save, nothing changed: closes, no question", dialogs.slice(nd));
  // rename: 12 chars with accents and lower case
  await rowOf(p, "DEMO PAD").locator("button", { hasText: /^Edit$/ }).click(); await p.waitForTimeout(4000);
  await p.fill(".uEd .sed input[type=text]", "Ñandú pájaro largo");
  await p.locator(".uEd .sed input[type=text]").press("Tab"); await p.waitForTimeout(200);
  const shown = await p.inputValue(".uEd .sed input[type=text]");
  check(shown.length <= 12, "name field: 12 chars at most", shown);
  nd = dialogs.length;
  await p.locator(".uEd button", { hasText: /^Save to U01/ }).click(); await p.waitForTimeout(2500);
  check(dialogs.length === nd + 1 && /U01/.test(dialogs[nd].msg), "Save asks once, naming U01", dialogs.slice(nd));
  uu = await unitUsers(p);
  const u1 = uu.find((x) => x.i === 0);
  check(u1 && u1.name === shown && /^[\x20-\x7e]{1,12}$/.test(u1.name), "unit U01 name = what the field showed (ASCII, <=12)", [u1 && u1.name, shown]);
  check(await rowOf(p, shown).count() === 1, "the list shows the new name");
  // Read again: same
  await p.locator("#sb h2 button", { hasText: "Read again" }).click(); await p.waitForTimeout(3000);
  check(await rowOf(p, shown).count() === 1, "Read again: the new name still there");
  // edit a value then Discard: nothing written
  const w0 = await p.evaluate(() => globalThis.__lnpDemo.writes);
  await rowOf(p, shown).locator("button", { hasText: /^Edit$/ }).click(); await p.waitForTimeout(4000);
  await p.locator(".uEd .sed button", { hasText: /^\+1?$/ }).first().click(); await p.waitForTimeout(600);
  await p.locator(".uEd button", { hasText: /^(Close without saving|Discard)$/ } /* (stage 6: "Discard") */).click(); await p.waitForTimeout(1500);
  check(await p.evaluate(() => globalThis.__lnpDemo.writes) === w0, "Discard: nothing written");
  check(JSON.stringify((await unitUsers(p)).find((x) => x.i === 0).p) === JSON.stringify(u1.p), "Discard: U01 values unchanged");
  // edit, change, Save: TRANS +1 on the unit
  await rowOf(p, shown).locator("button", { hasText: /^Edit$/ }).click(); await p.waitForTimeout(4000);
  await p.locator(".uEd .sed button", { hasText: /^\+1?$/ }).first().click(); await p.waitForTimeout(600);
  await p.locator(".uEd button", { hasText: /^Save to U01/ }).click(); await p.waitForTimeout(2500);
  const u1b = (await unitUsers(p)).find((x) => x.i === 0);
  check(u1b.p[28] === u1.p[28] + 1, "Save: TRANS +1 on the unit", [u1.p[28], u1b.p[28]]);
  check(u1b.p[40] === u1.p[40], "Save: its MUTE as it was");

  // ---- Import the two exported sounds into USER: 2 new places, names kept
  const nBefore = (await unitUsers(p)).length;
  await p.locator("#sb h2 input[type=file]").setInputFiles("/tmp/qa-snd-two.lnpsound"); await p.waitForTimeout(3000);
  uu = await unitUsers(p);
  check(uu.length === nBefore + 2 && uu.some((x) => x.name === "DEMO BASS"), "Import 2 sounds: 2 more USER, DEMO BASS back", uu.map((x) => x.name));
  check(/2 sound\(s\) saved as USER/.test(await U.msg(p)), "Import: said", await U.msg(p));
  await U.shot(p, "snd-after-import");
  check(errs.length === 0, "no page errors", errs);
  await b.close();
  U.done("qa-snd-browser");
})().catch((e) => { console.error(e); process.exit(1); });
