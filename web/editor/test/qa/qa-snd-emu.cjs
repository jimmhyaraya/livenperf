// SPDX-License-Identifier: GPL-3.0-only
// QA qa-sonidos: USER sounds, Library and a song's sounds against the emulator 1.4.2 (wasm) through the bridge, as a
// person: Juno patches -> USER, Edit (Save untouched, rename with accents / 13 chars), Type, Read again, Delete, a
// .lnpsound with values out of range, To song + Send + Read, a sound imported into a song, FM6 voices, then the emulator
// closed in the middle of a sample. Needs docs/ on :8766. Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-snd-emu.cjs
const U = require("./qa-snd-util.cjs");
const fs = require("node:fs");
const { check } = U;
const JUNO = `/* made up for the test */
static const preset_t JUNO_PRESETS[2] = {
    {"Test Brass", {2, 40, 10, 0, 50, 20, 1, 64}, {10, 90, 60, 70}, 20, 0, FX(0, 2, 0, 0)},
    {"Test Pad", {1, 126, 0, 5, 80, 40, 3, 64}, {0, 50, 127, 30}, -40, 1, FX(0, 0, 0, 0)},
};
static const juno_x_t JUNO_X[2] = {
    {60, 20, 8, 40, 12, 0, 90, -12, 0},
    {30, 0, 0, 0, 0, 0, 80, 0, 0},
};`;
const counters = async (p) => { const t = await p.textContent("#uSum p.note"); const m = /(\d+) USER (?:sound|preset)\(s\) on the unit, (\d+) place/.exec(t); return m ? [+m[1], +m[2]] : t; };
const urow = (p, n) => p.locator("#sb tbody tr", { hasText: n }).first();
(async () => {
  fs.writeFileSync("/tmp/qa-juno.h", JUNO);
  fs.writeFileSync("/tmp/qa-juno-bad.h", "static const preset_t JUNO_PRESETS[1] = { garbage };");
  fs.writeFileSync("/tmp/qa-long7.wav", U.wav(7, 22050, 1));
  const { b, ctx, p, errs, dialogs, answers } = await U.open("");
  const [emu] = await Promise.all([ctx.waitForEvent("page"), p.click("#bEmu")]);
  await emu.waitForLoadState(); await emu.click("#go"); await p.waitForTimeout(6000);
  check(/^Read:/.test(await U.msg(p)), "connected to the emulator and read", await U.msg(p));
  await U.tab(p, "users", 6000);
  const c0 = await counters(p);
  check(Array.isArray(c0) && c0[0] + c0[1] === 546, "counters: used + free = 546", c0);
  // ---- Juno: a file with none, then two
  await p.locator("#juno input[type=file], section:has-text('Juno patches') input[type=file]").first().setInputFiles("/tmp/qa-juno-bad.h"); await p.waitForTimeout(800);
  const jb = (await U.msg(p)) + " | " + await p.locator("section", { hasText: "Juno patches" }).last().textContent();
  check(/no Juno patches/.test(jb) || !/Make 0 USER/.test(jb), "Juno file without patches: said, no empty list", jb.slice(0, 300));
  await U.shot(p, "emu-juno-bad");
  if (await p.locator("#juno button", { hasText: "Discard" }).count()) { await p.locator("#juno button", { hasText: "Discard" }).click(); await p.waitForTimeout(300); }
  await p.locator("section:has-text('Juno patches') input[type=file]").last().setInputFiles("/tmp/qa-juno.h"); await p.waitForTimeout(800);
  for (const n of ["Test Brass", "Test Pad"]) await p.locator("#juno tr", { hasText: n }).locator("input[type=checkbox]").check();
  await p.locator("#juno button", { hasText: /Make 2 USER (sounds|presets)/ }).click(); await p.waitForTimeout(12000);
  check(/2 Juno patch/.test(await U.msg(p)), "Juno: 2 USER sounds made", await U.msg(p));
  const c1 = await counters(p);
  check(c1[0] === c0[0] + 2 && c1[1] === c0[1] - 2, "counters +2 / -2", [c0, c1]);
  // ---- Sounds tab
  await U.tab(p, "sounds", 8000);
  await p.selectOption("#sb select.origsel", "user"); await p.waitForTimeout(500);
  check(await p.locator("#sb tbody tr").count() === c1[0], "Sounds, User: one row per USER", await p.locator("#sb tbody tr").count());
  check(/\(2 of 546|\(\d+ of 546/.test(await p.textContent("#sb > p.note")) && new RegExp(`\\(${c1[0]} of 546`).test(await p.textContent("#sb > p.note")), "Sounds note = Library counters", await p.textContent("#sb > p.note"));
  // Edit + Save untouched
  let nd = dialogs.length;
  await urow(p, "TEST BRASS").locator("button", { hasText: /^Edit$/ }).click(); await p.waitForTimeout(8000);
  check(await p.locator(".uEd .sed").count() === 1, "Edit open");
  await p.locator(".uEd button", { hasText: /^Save to/ }).click(); await p.waitForTimeout(4000);
  check(dialogs.length === nd, "QW-N1 (emulator) Edit + Save untouched: no question", dialogs.slice(nd).map((d) => d.msg));
  if (await p.locator(".uEd").count()) { await p.locator(".uEd button", { hasText: /^(Close without saving|Discard)$/ } /* (stage 6: "Discard") */).click(); await p.waitForTimeout(3000); }
  // rename with accents, 13 chars
  await urow(p, "TEST BRASS").locator("button", { hasText: /^Edit$/ }).click(); await p.waitForTimeout(8000);
  await p.fill(".uEd .sed input[type=text]", "Árbol Ñandú X");
  await p.locator(".uEd .sed input[type=text]").press("Tab");
  const shown = await p.inputValue(".uEd .sed input[type=text]");
  await p.locator(".uEd button", { hasText: /^Save to/ }).click(); await p.waitForTimeout(5000);
  check(/saved/.test(await U.msg(p)), "rename saved", await U.msg(p));
  await p.locator("#sb h2 button", { hasText: "Read again" }).click(); await p.waitForTimeout(8000);
  check(await urow(p, shown).count() === 1, "Read again: the name the field showed (" + shown + ")", shown);
  check(shown === "ARBOL NANDU", "accents and case as the unit shows them: ARBOL NANDU", shown);
  // Type
  await urow(p, shown).locator("select.kindsel").selectOption({ label: "LEAD" }); await p.waitForTimeout(4000);
  await p.locator("#sb h2 button", { hasText: "Read again" }).click(); await p.waitForTimeout(8000);
  check(await urow(p, shown).locator("select.kindsel").evaluate((e) => e.selectedOptions[0].textContent) === "LEAD", "Type LEAD read back");
  // Export it; a copy with TRANS 300 (out of range) and LEVEL -5 imported
  const [dl] = await Promise.all([p.waitForEvent("download"), urow(p, shown).locator("button", { hasText: /^Export$/ }).click()]);
  const f = JSON.parse(fs.readFileSync(await dl.path(), "utf8"));
  const bad = { ...f, sounds: [{ ...f.sounds[0], name: "OUT OF RANGE", p: f.sounds[0].p.map((v, i) => (i === 28 ? 300 : i === 0 ? -5 : v)) }] };
  fs.writeFileSync("/tmp/qa-snd-oor.lnpsound", JSON.stringify(bad));
  await p.locator("#sb h2 input[type=file]").setInputFiles("/tmp/qa-snd-oor.lnpsound"); await p.waitForTimeout(8000);
  const said = await U.msg(p);
  check(await urow(p, "OUT OF RANGE").count() === 1, "out-of-range file imported (or refused)", said);
  if (await urow(p, "OUT OF RANGE").count()) {
    await urow(p, "OUT OF RANGE").locator("button", { hasText: /^Edit$/ }).click(); await p.waitForTimeout(8000);
    const tv = await p.textContent(".uEd output.tval").catch(() => "?");
    console.log("     (TRANS 300 in the file -> the editor shows: " + tv + "; import said: " + said + ")");
    check(/\+24|24 semi/.test(tv) || /range|out of|fuera/i.test(said), "QW-N5 TRANS 300: clamped to +24 or the file refused/said", [tv, said]);
    await p.locator(".uEd button", { hasText: /^(Close without saving|Discard)$/ } /* (stage 6: "Discard") */).click(); await p.waitForTimeout(3000);
  }
  // (QW-N1 again, on the unit itself) that record holds values the unit clamps: Save untouched asks to save changes
  nd = dialogs.length;
  await urow(p, "OUT OF RANGE").locator("button", { hasText: /^Edit$/ }).click(); await p.waitForTimeout(8000);
  await p.locator(".uEd button", { hasText: /^Save to/ }).click(); await p.waitForTimeout(4000);
  console.log("     (OUT OF RANGE, Edit + Save untouched: " + JSON.stringify(dialogs.slice(nd).map((d) => d.msg)) + ")");
  if (await p.locator(".uEd").count()) { await p.locator(".uEd button", { hasText: /^(Close without saving|Discard)$/ } /* (stage 6: "Discard") */).click(); await p.waitForTimeout(3000); }
  // Delete exactly one
  const nBefore = await p.locator("#sb tbody tr").count();
  await urow(p, "OUT OF RANGE").locator("button.danger").click(); await p.waitForTimeout(6000);
  check(await p.locator("#sb tbody tr").count() === nBefore - 1 && await urow(p, shown).count() === 1, "delete: exactly one less", await p.locator("#sb tbody tr").count());
  // To song S01 place 10, Send, Read
  await urow(p, shown).locator("button", { hasText: /To (song|bank)/ }).click(); await p.waitForTimeout(300);
  await p.selectOption(".uto select >> nth=1", "9"); await p.locator(".uto button", { hasText: "Put it here" }).click(); await p.waitForTimeout(800);
  await p.click("#bSend"); await p.waitForTimeout(5000);
  check(/^Sent/.test(await U.msg(p)), "Send: sent", await U.msg(p));
  await p.click("#bRead"); await p.waitForTimeout(8000);
  await U.tab(p, "set", 3000);
  const r10 = await p.locator("#sounds table.snd > tbody > tr").nth(9).textContent();
  check(new RegExp(shown).test(r10) && /USER U\d+/.test(r10), "S01 place 10 = the USER sound after Read", r10);
  // a sound imported into the song (place 1-7): kept?
  const t7 = { ...f, sounds: [{ ...f.sounds[0], name: "SONGIMP", p: f.sounds[0].p.map((v, i) => (i === 28 ? 7 : v)) }] };
  fs.writeFileSync("/tmp/qa-snd-songimp.lnpsound", JSON.stringify(t7));
  const own = await p.$$eval("#sounds table.snd > tbody > tr:not(.under)", (t) => t.slice(0, 7).map((r) => r.textContent));
  if (!own.some((r) => /\(empty\)/.test(r))) { await p.locator("#sounds table.snd > tbody > tr:not(.under)").nth(6).locator("button.danger").click(); await p.waitForTimeout(500); }
  await p.locator("#sounds h2 input[type=file]").setInputFiles("/tmp/qa-snd-songimp.lnpsound"); await p.waitForTimeout(3000);
  const imp = await U.msg(p);
  const rowsB = await p.$$eval("#sounds table.snd > tbody > tr:not(.under)", (t) => t.map((r) => r.textContent));
  const k = rowsB.findIndex((r) => /SONGIMP/.test(r));
  if (!(await p.$eval("#bSend", (x) => x.disabled))) { await p.click("#bSend"); await p.waitForTimeout(5000); }
  await p.click("#bRead"); await p.waitForTimeout(8000);
  const after = (await p.$$eval("#sounds table.snd > tbody > tr:not(.under)", (t) => t.map((r) => r.textContent)))[k] || "";
  console.log("     (imported into place " + (k + 1) + ", said: " + imp + "; after Send + Read: " + after + ")");
  check(/SONGIMP|USER U/.test(after), "QW-N3 (emulator) a sound imported into a song survives Send + Read", after);
  // ---- FM6: LIVEnPERF voices, 2 written
  await U.tab(p, "users", 6000);
  const u0 = (await counters(p))[0];
  await p.locator("section.card", { hasText: "FM6 bank" }).locator("button", { hasText: "Load LIVEnPERF voices" }).click(); await p.waitForTimeout(2000);
  if (await p.locator("#fx").count()) {
    await p.locator("#fx button", { hasText: "Untick" }).click();
    for (let i = 0; i < 2; i++) await p.locator("#fx tbody input[type=checkbox]").nth(i).check();
    await p.locator("#fx button", { hasText: "Write 2 to the bank" }).click(); await p.waitForTimeout(15000);
    check((await counters(p))[0] === u0 + 2, "FM6: 2 voices -> 2 USER sounds", [u0, await counters(p)]);
    check(await p.locator("section.card", { hasText: "FM6 bank" }).locator("tr:not(.empty)", { hasText: /^B\d/ }).count() >= 2, "FM6 bank lists them");
  } else check(false, "LIVEnPERF voices list opened", await U.msg(p));
  // ---- the emulator closed in the middle of a sample
  answers.push(true);
  const before = await p.locator("section.card", { hasText: "Samples (USR)" }).locator("tr", { hasText: "USR2" }).textContent();
  await p.locator("section.card", { hasText: "Samples (USR)" }).locator("tr", { hasText: "USR2" }).locator("input[type=file]").setInputFiles("/tmp/qa-long7.wav");
  await p.waitForFunction(() => !document.querySelector("#prog").hidden && parseFloat(document.querySelector("#prog i").style.width) > 5, null, { timeout: 20000 }).catch(() => {});
  const at = await p.$eval("#prog i", (x) => x.style.width).catch(() => "?");
  await emu.close();
  const t0 = Date.now();
  await p.waitForFunction(() => document.querySelector("#prog").hidden, null, { timeout: 90000 }).catch(() => {});
  const secs = Math.round((Date.now() - t0) / 1000);
  await p.waitForTimeout(2000);
  const m = await U.msg(p), st = await p.textContent("#status");
  console.log(`     (closed at ${at}; ${secs} s later: "${m}" · status "${st}")`);
  check(await p.$eval("#prog", (x) => x.hidden), "emulator closed mid-sample: the progress bar ends", secs);
  check(/fail|no |not|emulator|answer|lost|Ningún|cerr/i.test(m) && m.length > 0, "emulator closed mid-sample: an error is said", m);
  check(!/Connected/.test(st) || /emulator/i.test(m), "emulator closed: the header does not keep saying Connected without a word", [st, m]);
  await U.shot(p, "emu-closed-mid-sample");
  check(errs.filter((e) => !/DeviceError|timeout|Timeout|no answer to command/.test(e)).length === 0, "no page errors", errs);
  await b.close();
  U.done("qa-snd-emu");
})().catch((e) => { console.error(e); process.exit(1); });
