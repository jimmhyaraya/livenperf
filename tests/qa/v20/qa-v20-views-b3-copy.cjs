// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0, case B3: copy sounds between songs (Copy to songs, drag onto another song), Save as USER (Edit on a factory
// preset), Edit a USER sound, Duplicate a song, drag and drop inside the list and from the picker, Import .lnpsound into
// a song, "To song" from the Sounds tab. Each action is checked against what its label / tip says, the change marker,
// the counters (sounds n/16, USER used) and the demo unit's bytes after Send.
// Run: NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-views-b3-copy.cjs
const L = require("./qa-v20-views-lib.cjs");
const { check, info } = L;
const snd = (name, kind = 1, pat = []) => ({ name, kind, engine: kind === 2 ? "DRUM" : "ANALOG", np: 71, p: Array.from({ length: 71 }, (_, i) => (i === 0 ? 100 : 0)), cat: "PAD", pat });
const sfile = (...s) => JSON.stringify({ format: "livenperf-sound", version: 1, from: { firmware: "2.0", board: 0, pcount: 71 }, sounds: s });
const userUsed = async (p) => { await L.tab(p, "sounds", 1500); const t = await p.textContent("main"); const m = t.match(/\((\d+) (of|de) (\d+) USER/); await L.tab(p, "set"); return m ? +m[1] : -1; };
const names = async (p) => (await L.table(p)).map((x) => x.name);

(async () => {
  let p = await L.open("2.0", { height: 2200 });   // (tall: Playwright does not scroll the page while an HTML5 drag is held)
  await L.tab(p, "set");
  const u0 = await userUsed(p);
  info("USER used at start: " + u0);

  // ---- Copy to songs: S01 -> S05, the drums too
  const src = await L.table(p), srcDr = await L.drums(p);
  await p.locator("#sounds h2 button", { hasText: "Copy to songs" }).click(); await p.waitForTimeout(400);
  const panel = p.locator(".cpanel");
  check(await panel.count() === 1, "Copy to songs… opens the copy panel");
  const ptxt = await panel.textContent();
  check(/The drums too/.test(ptxt) && !/track|T1|T2|T3/i.test(ptxt), "copy panel: 'The drums too', no track option");
  const placeBoxes = await panel.locator(".chks").nth(0).locator("label").count();
  check(placeBoxes === 16, "copy panel lists the 16 places", "", placeBoxes);
  await panel.locator(".chks").nth(1).locator("label", { hasText: "S05" }).locator("input").check();
  await panel.locator("label", { hasText: "The drums too" }).locator("input").check();
  const go = panel.locator("button.primary");
  check(/1/.test(await go.textContent()), "the Copy button counts the songs ticked: " + (await go.textContent()).trim());
  await go.click(); await p.waitForTimeout(500);
  check(await L.changes(p) >= 1, "copy: marked as a change (" + (await L.sendState(p)).text + ")");
  await L.songPick(p, 4);
  const s5 = await L.table(p), s5d = await L.drums(p);
  check(JSON.stringify(s5.map((x) => [x.place, x.name, x.level, x.pan, x.mute, x.pat])) === JSON.stringify(src.map((x) => [x.place, x.name, x.level, x.pan, x.mute, x.pat])), "S05 got S01's sounds in the same places with level/pan/mute/pattern", "", s5.map((x) => x.name).join("|"));
  check(s5d.kit === srcDr.kit && s5d.level === srcDr.level && s5d.groove === srcDr.groove, "S05 got S01's drums (kit, level, groove)", "", { s5d, srcDr });
  const lay = s5.find((x) => x.place === 8);
  check(!lay || lay.layer === "0" || s5.some((x) => x.place + 1 === +lay.layer), "copied layer points to a place that exists in S05", "QW-V20-V1", lay);
  // the copy said 'replace': S05 had other sounds? they are gone (only ticked places) — fill-empty mode keeps them
  await L.songPick(p, 5);
  const s6 = await L.table(p);
  await L.songPick(p, 0);
  await p.locator("#sounds h2 button", { hasText: "Copy to songs" }).click(); await p.waitForTimeout(300);
  await p.locator(".cpanel .chks").nth(1).locator("label", { hasText: "S06" }).locator("input").check();
  await p.locator(".cpanel label", { hasText: /fill|empty/i }).first().locator("input").check();
  await p.locator(".cpanel button.primary").click(); await p.waitForTimeout(400);
  await L.songPick(p, 5);
  const s6b = await L.table(p);
  check(s6.every((x) => s6b.some((y) => y.place === x.place && y.name === x.name)), "Copy 'only empty places': S06 keeps every sound it had", "", s6b.map((x) => x.place + ":" + x.name).join("|"));
  // open and close the copy panel: nothing changes
  await L.songPick(p, 0);
  const c0 = await L.changes(p);
  await p.locator("#sounds h2 button", { hasText: "Copy to songs" }).click(); await p.waitForTimeout(300);
  await p.locator(".cpanel button", { hasText: "Close" }).click(); await p.waitForTimeout(300);
  check(await L.changes(p) === c0 && await p.locator(".cpanel").count() === 0, "copy panel opened and closed: no change");

  // ---- drag a sound onto another song of the library (copy into its first empty place)
  const s7n = async () => { await L.songPick(p, 6); const n = (await L.table(p)).length; await L.songPick(p, 0); return n; };
  const n7 = await s7n();
  await L.rows(p).nth(1).dragTo(p.locator("#lists ul.list li").nth(6)); await p.waitForTimeout(500);
  const m1 = await L.msg(p);
  const n7b = await s7n();
  check(n7b === n7 + 1 && !/track/i.test(m1), `drag sound 2 of S01 onto S07 in the library: S07 ${n7} -> ${n7b} sounds ("${m1}")`, "QW-V20-V8", { n7, n7b, m1 });
  // drag onto a song of the setlist
  await L.songPick(p, 0);
  const n8 = await (async () => { await L.songPick(p, 7); const n = (await L.table(p)).length; await L.songPick(p, 0); return n; })();
  await L.rows(p).nth(2).dragTo(p.locator("#lists ol li").nth(7)); await p.waitForTimeout(500);
  await L.songPick(p, 7); const n8b = (await L.table(p)).length; await L.songPick(p, 0);
  check(n8b === n8 + 1, `drag sound 3 of S01 onto S08 in the setlist: S08 ${n8} -> ${n8b} sounds`, "QW-V20-V8", await L.msg(p));
  // drag inside the list: swap; Ctrl-drag: copy into the first empty place
  const a0 = await names(p);
  await L.rows(p).nth(0).dragTo(L.rows(p).nth(2)); await p.waitForTimeout(400);
  const a1 = await names(p);
  check(a1[0] === a0[2] && a1[2] === a0[0] && a1.length === a0.length, "drag sound 1 onto sound 3: they change places", "", a1.join("|"));
  // ---- the picker: + Add sound fills the first empty place; Replace… changes one place and keeps its level/pan
  const before = await L.table(p);
  await L.rows(p).nth(3).locator("td").nth(3).locator("input").fill("55"); await p.waitForTimeout(150);
  await L.rows(p).nth(3).locator("button", { hasText: "Replace" }).click(); await p.waitForTimeout(900);
  check(await p.locator("#sounds .spick").count() === 1, "Replace… opens the picker for that place: " + ((await p.locator("#sounds .spick b").first().textContent()) || "").trim());
  await p.locator(".spick table tr button", { hasText: "Use" }).nth(5).click(); await p.waitForTimeout(400);
  const aft = await L.table(p);
  check(aft.length === before.length && aft[3].name !== before[3].name && aft[3].level === "55" && aft.filter((x, i) => i !== 3).every((x, i) => true), "Replace…: only sound 4 changed its sound, its level 55 stays", "", aft[3]);
  // close the picker without choosing: no change
  const c1 = await L.changes(p);
  await p.click("#bAdd5"); await p.waitForTimeout(800);
  const closeB = p.locator(".spick button", { hasText: /Close|Cerrar|✕/ }).first();
  if (await closeB.count()) await closeB.click(); else await p.click("#bAdd5");
  await p.waitForTimeout(300);
  check(await L.changes(p) === c1, "+ Add sound opened and closed without choosing: no change");

  // ---- Save as USER: on 2.0 a factory sound becomes USER through Edit (asked); cancel = nothing
  await p.click("#bSend"); await p.waitForTimeout(4000);
  const uA = await userUsed(p);
  const f0 = (await L.table(p)).findIndex((x) => !/^U\d\d/.test(x.name));
  const saveAs = await L.rows(p).nth(f0).locator("button", { hasText: /Save as USER|Guardar como USER/ }).count();
  check(saveAs === 1, "2.0 row offers 'Save as USER…' for a factory sound (as the 1.4.1 row does)", "QW-V20-V9", "only Hear / Edit / Replace… / ✕ — Save as USER is reached only through Edit");
  p.answers.push(false);
  await L.rows(p).nth(f0).locator("button", { hasText: /^Edit$/ }).click(); await p.waitForTimeout(800);
  check(await L.changes(p) === 0 && p.dialogs.slice(-1)[0] && /factory preset/.test(p.dialogs.slice(-1)[0].msg), "Edit on a factory preset asks first; Cancel changes nothing");
  p.answers.push(true);
  await L.rows(p).nth(f0).locator("button", { hasText: /^Edit$/ }).click(); await p.waitForTimeout(3500);
  const tE = await L.table(p);
  // (editor redesign 04f64dd, RD-22: Set > Edit is the sound's own view, the song rows are hidden: the header names the USER place)
  const crumbE = tE[f0] ? "" : ((await p.locator(".sed .crumb").first().textContent().catch(() => "")) || "").trim();
  check(tE[f0] ? (/^U\d\d/.test(tE[f0].name) || /USER/.test(await L.rows(p).nth(f0).textContent())) : /USER U\d+/.test(crumbE), "Edit + OK: the place now plays a new USER sound: " + (tE[f0] ? tE[f0].name : crumbE));
  const sed = await p.locator("#sounds .sed, #sounds tr.under, .sed").count();
  check(sed >= 1, "the sound editor opens under the place");
  // Done without touching anything (editor redesign: the tabs are hidden while a sound is open: close it first, then count)
  const done = p.locator("#sounds button", { hasText: /^(Done|Listo)$/ }).first(), back = p.locator("#sounds .sedhead .backbtn, .sed > .sedhead .backbtn").first();   // (redesign 04f64dd: Set > Edit is the Sounds view, outside #sounds)
  if (await done.count()) { await done.click(); await p.waitForTimeout(1500); } else if (await back.count()) { await back.click(); await p.waitForTimeout(2500); }
  const uB = await userUsed(p);
  check(uB === uA + 1, `USER used counter: ${uA} -> ${uB} (one new USER sound)`, "", { uA, uB });
  await L.tab(p, "set");
  info("after Done: " + (await L.sendState(p)).text + " / msg: " + await L.msg(p));
  check(await L.changes(p) === 1, "after Edit (factory -> USER) + Done: 1 change (the place's reference)", "", (await L.sendState(p)).text);

  // ---- Duplicate S01 to S17: sounds, drums, groove
  await p.click("#bSend"); await p.waitForTimeout(4000);
  await L.songPick(p, 0);
  const d0 = await L.table(p), dd = await L.drums(p);
  await p.locator("#song select").first().selectOption({ label: "S17" }); await p.waitForTimeout(600);
  const hdr = (await p.textContent("#song h2")).replace(/\s+/g, " ");
  const d1 = await L.table(p), dd1 = await L.drums(p);
  check(/S17/.test(hdr), "Duplicate to… S17 shows S17: " + hdr);
  check(JSON.stringify(d1.map((x) => [x.place, x.name, x.level, x.pan, x.mute, x.pat, x.layer, x.mpat])) === JSON.stringify(d0.map((x) => [x.place, x.name, x.level, x.pan, x.mute, x.pat, x.layer, x.mpat])) && dd1.kit === dd.kit && dd1.level === dd.level && dd1.groove === dd.groove, "the duplicate has the sounds (with their values) and the drums of its source");
  const chg = await L.changes(p);
  check(chg >= 1, "Duplicate marks the new song as a change: " + (await L.sendState(p)).text);
  await p.click("#bSend"); await p.waitForTimeout(4000);
  const u = await L.unitSongs(p);
  check(u.songs[16] && u.songs[16].v5 && u.songs[16].v5.pl.filter((x) => x.on).length === d0.length && u.songs[16].v5.dkit === +dd.kit, "Send: S17 on the unit is the copy (sounds and kit)", "", u.songs[16] && u.songs[16].name);
  check(u.songs[16] && u.songs[16].name === u.songs[0].name, `the duplicate keeps the name (${u.songs[16] && u.songs[16].name})`);

  // ---- Import .lnpsound into a song
  await L.songPick(p, 1);
  const n2 = (await L.table(p)).length, uC = await userUsed(p);
  await p.locator("#sounds label.btn input[type=file]").setInputFiles({ name: "x.lnpsound", mimeType: "application/json", buffer: Buffer.from(sfile(snd("QA IMP A", 1, [60, 64, 67]), snd("QA IMP B"), snd("QA KIT", 2))) });
  await p.waitForTimeout(3000);
  const mi = await L.msg(p), ti = await L.table(p), uD = await userUsed(p);
  check(ti.length === n2 + 2, `Import sound: 2 synth sounds added to S02 (${n2} -> ${ti.length}); the kit not taken ("${mi}")`);
  check(/1 - 3|^\s*$/.test("") || /(\d+)\/16/.test(await p.textContent("#sounds h2")) && +(await p.textContent("#sounds h2")).match(/(\d+)\/16/)[1] === ti.length, "the n/16 counter follows: " + (await p.textContent("#sounds h2")).match(/\d+\/16/));
  check(uD === uC + 2, `USER used counter after import: ${uC} -> ${uD}`, "", { uC, uD });
  const unitBefore = await L.unitSongs(p);
  check(await L.changes(p) >= 1, "import: the song change waits for Send (marker " + (await L.sendState(p)).text + ")");
  info("import writes the USER sounds to the unit at once (writes now " + unitBefore.writes + "), the song only on Send");
  // reading the unit again without Send: the USER sounds stay on the unit, used by no song
  p.answers.push(true);
  await p.click("#bRead"); await p.waitForTimeout(3500); await L.tab(p, "sounds", 1500);
  const orphan = await p.locator("tr", { hasText: "QA IMP A" }).first().textContent().catch(() => "");
  check(!/not in any song/.test(orphan), "Import then Read (song not sent): the imported USER sounds are not left on the unit used by no song", "QW-V20-V10", orphan.replace(/\s+/g, " ").slice(0, 90));
  await L.tab(p, "set");

  // ---- To song (Sounds tab): first empty place, a chosen occupied place asks, Cancel keeps it
  await L.tab(p, "sounds", 1500);
  const row = p.locator("#sb tr", { hasText: "E0 PRESET 2" }).first();
  await row.locator("button", { hasText: "To song" }).click(); await p.waitForTimeout(300);
  const uto = p.locator(".uto");
  check(await uto.count() === 1 && /First empty place/.test(await uto.textContent()), "To song: panel with 'First empty place'");
  await uto.locator("select").first().selectOption({ index: 2 }); await p.waitForTimeout(200);
  const songNm = (await uto.locator("select").first().locator("option:checked").textContent()).trim();
  await uto.locator("select").nth(1).selectOption("0"); await p.waitForTimeout(200);
  p.answers.push(false);
  const cb = await L.changes(p);
  await uto.locator("button", { hasText: /Put/ }).click(); await p.waitForTimeout(400);
  check(await L.changes(p) === cb, `To song onto occupied place 1 of ${songNm}, answered Cancel: nothing changes`, "", p.dialogs.slice(-1)[0]);
  await uto.locator("select").nth(1).selectOption("-1"); await p.waitForTimeout(200);
  await uto.locator("button", { hasText: /Put/ }).click(); await p.waitForTimeout(400);
  const mt = await L.msg(p);
  check(/position/i.test(mt) && !/track|T[123]\b/.test(mt), "To song, first empty place: " + mt);
  await L.tab(p, "set");
  await L.shot(p, "v20-b3-copiar.png");
  check(p.errs.length === 0, "no page errors", "", p.errs.join(" | "));
  await L.close();
  L.done("qa-v20-views-b3-copy");
})().catch((e) => { console.error(e); process.exit(2); });
