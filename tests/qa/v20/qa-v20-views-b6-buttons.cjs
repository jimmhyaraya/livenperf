// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0, case B6 (+ every button of the 2.0 song view): opening / closing without changes marks no change; remove /
// erase / clear have Undo; each button does what its label and tip say; counters (setlist n/32, songs, sounds n/16, USER
// used, "Used in") agree with the data.
// Run: NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-views-b6-buttons.cjs
const L = require("./qa-v20-views-lib.cjs");
const { check, info } = L;

(async () => {
  const p = await L.open("2.0", { height: 2200 });
  await L.tab(p, "set");
  const w0 = (await L.unitSongs(p)).writes;
  const zero = async (what) => check(await L.changes(p) === 0 && (await L.sendState(p)).disabled, `B6 ${what}: no change marked`, "QW-V20-V14", (await L.sendState(p)).text);
  await zero("fresh read");
  // ---- open / close without changing
  for (const t of await p.$$eval("#tabs button", (bs) => bs.map((b) => b.dataset.tab))) await L.tab(p, t, 900);
  await L.tab(p, "set"); await zero("every tab visited");
  for (let i = 0; i < 16; i++) await L.songPick(p, i);
  for (const sl of [16, 20]) await L.libPick(p, sl);
  await L.songPick(p, 0); await zero("every song of the setlist and two empty library slots clicked");
  await p.click("#bAdd5"); await p.waitForTimeout(800); await p.click("#bAdd5"); await p.waitForTimeout(400);
  await zero("+ Add sound opened twice (opens / stays)");
  const pickOpen = await p.locator("#sounds .spick").count();
  info("+ Add sound clicked twice: picker open = " + pickOpen);
  await p.locator("#sounds h2 button", { hasText: /^Sounds(…|\.\.\.)$/ }).click(); await p.waitForTimeout(500);
  const catOpen = await p.locator("#sounds .spick").count();
  await p.locator("#sounds h2 button", { hasText: /^Sounds(…|\.\.\.)$/ }).click(); await p.waitForTimeout(400);
  check(catOpen === 1 && await p.locator("#sounds .spick").count() === 0, "Sounds… toggles the catalog open / closed");
  await zero("Sounds… opened and closed");
  await L.rows(p).nth(1).locator("button", { hasText: "Replace" }).click(); await p.waitForTimeout(800);
  await L.rows(p).nth(1).locator("button", { hasText: "Replace" }).click(); await p.waitForTimeout(400);
  const repStill = await p.locator("#sounds .spick").count();
  info("Replace… clicked twice: picker open = " + repStill + " (no Close in the picker: " + (await p.locator("#sounds .spick button", { hasText: /^(Close|Cerrar|✕)$/ }).count() === 0) + ")");
  check(await p.locator("#sounds .spick button", { hasText: /^(Close|Cerrar|✕|Cancel|Cancelar)$/ }).count() > 0, "the picker opened by + Add sound / Replace… has its own Close / Cancel", "QW-V20-V14", "only reopening another picker or choosing closes it");
  await zero("Replace… picker opened");
  // focus and leave every number field without typing
  for (const sel of ["#sounds table.s5 input[type=number]", "#drums5 input[type=number]"]) {
    const n = await p.locator(sel).count();
    for (let i = 0; i < n; i++) { await p.locator(sel).nth(i).focus(); await p.keyboard.press("Tab"); }
  }
  await zero("tabbing through every level / pan / drums field");
  // the select on the value it has
  const lsel = L.rows(p).nth(0).locator("td").nth(6).locator("select");
  await lsel.selectOption(await lsel.inputValue()); await p.waitForTimeout(200);
  await zero("pattern select re-chosen on its own value");
  await p.locator("#song select").first().selectOption({ index: 0 }); await p.waitForTimeout(200);
  await zero("Duplicate to… left on its title");
  // Hear and stop
  await L.rows(p).nth(0).locator("button.hear").click(); await p.waitForTimeout(900);
  const hearing = (await L.rows(p).nth(0).locator("button.hear").textContent()).trim();
  await L.rows(p).nth(0).locator("button.hear").click(); await p.waitForTimeout(700);
  const back = (await L.rows(p).nth(0).locator("button.hear").textContent()).trim();
  check(/Hearing|playing/i.test(hearing) && /^Hear$/.test(back), `Hear -> "${hearing}" -> Hear again (stop)`);
  await zero("Hear + stop");
  await p.click("#bLang"); await p.waitForTimeout(500); await p.click("#bLang"); await p.waitForTimeout(500);
  await zero("language ES -> EN");
  await p.locator("#drums5 button", { hasText: "Edit grooves" }).click(); await p.waitForTimeout(800);
  check(await p.$eval('#tabs button[data-tab="grooves"]', (b) => b.classList.contains("on")), "Edit grooves… opens the Grooves tab (as its tip says)");
  await L.tab(p, "set"); await zero("Edit grooves… and back");
  check((await L.unitSongs(p)).writes === w0, "nothing written to the unit by any of the above", "QW-V20-V14", `writes ${w0} -> ${(await L.unitSongs(p)).writes}`);

  // ---- ▲ / ▼: disabled at the ends, move by one, one change
  check(await L.rows(p).nth(0).locator('button[aria-label="Move up"]').isDisabled() && await L.rows(p).last().locator('button[aria-label="Move down"]').isDisabled(), "▲ off on the first sound, ▼ off on the last");
  const n0 = (await L.table(p)).map((x) => x.name);
  await L.rows(p).nth(2).locator('button[aria-label="Move up"]').click(); await p.waitForTimeout(300);
  const n1 = (await L.table(p)).map((x) => x.name);
  check(n1[1] === n0[2] && n1[2] === n0[1] && await L.changes(p) === 1, "▲ on sound 3: it becomes sound 2, 1 change");
  await L.rows(p).nth(1).locator('button[aria-label="Move down"]').click(); await p.waitForTimeout(300);
  check(JSON.stringify((await L.table(p)).map((x) => x.name)) === JSON.stringify(n0) && await L.changes(p) === 0, "▼ puts it back: the marker returns to 0", "QW-V20-V14", (await L.sendState(p)).text);

  // ---- ✕ (remove a sound): label vs action, confirm, Undo
  const delTip = await L.rows(p).nth(1).locator("button.danger").getAttribute("title");
  check(!/delete|borrar/i.test(delTip), `✕ tip says what it does (removes the sound from this song; the sound itself stays): "${delTip}"`, "QW-V20-V13", delTip);
  p.answers.push(false);
  await L.rows(p).nth(1).locator("button.danger").click(); await p.waitForTimeout(300);
  const cq = p.dialogs.slice(-1)[0];
  check(cq && /Remove .* from this song/.test(cq.msg) && (await L.table(p)).length === n0.length, `✕ asks first ("${cq && cq.msg}"); Cancel keeps it`);
  await L.rows(p).nth(1).locator("button.danger").click(); await p.waitForTimeout(300);
  const t1 = await L.table(p);
  check(t1.length === n0.length - 1 && new RegExp(`${t1.length}/16`).test(await p.textContent("#sounds h2")), `✕ + OK: removed, the counter says ${t1.length}/16`);
  const undo = p.locator("#sounds .undo button, #song .undo button");
  check(await undo.count() === 1, "✕ remove: an Undo appears next to the list (as for the setlist and grooves, QA Web C1)", "QW-V20-V15", "no Undo; only the confirm dialog");
  if (await undo.count()) { await undo.click(); await p.waitForTimeout(300); check((await L.table(p)).length === n0.length && await L.changes(p) === 0, "Undo puts the sound back, no change left"); }
  // Erase a song: Undo?
  await L.songPick(p, 15);
  const nm16 = (await p.locator("#song input").first().inputValue());
  await p.locator("#song button", { hasText: /^Erase$/ }).click(); await p.waitForTimeout(400);
  const und2 = await p.locator(".undo button").count();
  check(und2 >= 1, `Erase ${nm16}: an Undo appears`, "QW-V20-V15", "only a confirm; the song can be brought back only by Read");
  // the setlist ✕ has Undo (control)
  await L.songPick(p, 0);
  await p.locator("#lists ol li").first().locator("button", { hasText: /^(✕|X)$/ } /* (fc49ce6: ✕ -> X, RD-9) */).click(); await p.waitForTimeout(300);
  check(await p.locator("#lists .undo button").count() === 1, "setlist ✕: Undo shown (control, 1.x behaviour kept)");

  // ---- counters vs data
  await p.click("#bRead"); await p.waitForTimeout(3500); await L.tab(p, "set");
  const u = await L.unitSongs(p);
  const used = u.songs.filter(Boolean).length;
  const setN = await p.$eval("#lists section:nth-child(1) h2", (e) => e.textContent);
  const setLi = await p.locator("#lists ol li").count();
  check(new RegExp(`${setLi}/32`).test(setN), `setlist counter ${setN.match(/\d+\/\d+/)} = ${setLi} rows`);
  const libUsed = await p.locator("#lists ul.list li:not(.empty)").count();
  check(libUsed === used, `library: ${libUsed} songs shown = ${used} on the unit`);
  for (let i = 0; i < 3; i++) {
    await L.songPick(p, i);
    const t = await L.table(p), h2 = await p.textContent("#sounds h2"), onUnit = u.songs[i].v5.pl.filter((x) => x.on).length;
    check(new RegExp(`${t.length}/16`).test(h2) && t.length === onUnit, `S0${i + 1}: sounds counter ${h2.match(/\d+\/16/)} = rows ${t.length} = places used on the unit ${onUnit}`);
  }
  // USER used counter (Sounds tab) vs the USER rows listed; "Used in" of a factory preset vs the songs that play it
  await L.tab(p, "sounds", 1500);
  const head = await p.textContent("main");
  const m = head.match(/\((\d+) of (\d+) USER/);
  const urows = await p.locator("#sb tr", { hasText: /User · U\d+/ }).count();
  check(m && +m[1] === urows, `Sounds tab: "${m && m[0]}" = ${urows} USER rows`);
  const e0 = (await p.locator("#sb tr", { hasText: "E0 PRESET 1" }).first().textContent()).replace(/\s+/g, " ");
  const plays = u.songs.map((s, i) => (s && s.v5 && s.v5.pl.some((x) => x.on && !x.user && x.e === 0 && x.p === 0) ? i : -1)).filter((i) => i >= 0);
  const mm = e0.match(/in (S\d\d.*?)(\+(\d+))?\s*Hear/);
  const shown = mm ? mm[1].split(",").length + (mm[3] ? +mm[3] : 0) : 0;
  check(shown === plays.length, `"Used in" of E0 PRESET 1: ${shown} songs shown, ${plays.length} play it`, "QW-V20-V14", e0.slice(0, 120));
  // U02 is played by S01 (place 9) but the USER slot is empty: the list and the song agree
  const u02 = await p.locator("#sb tr", { hasText: "U02" }).count();
  info("Sounds tab rows naming U02: " + u02 + " (S01 place 9 plays USER U02, an empty slot: the song shows 'U02 (empty)')");
  // ---- a USER sound in a song: Export and Edit + Done (unchanged) write nothing and mark nothing more than the place
  await L.tab(p, "sounds", 1500);
  await p.locator("#sb tr", { hasText: "DEMO PAD" }).first().locator("button", { hasText: "To song" }).click(); await p.waitForTimeout(300);
  await p.locator(".uto select").first().selectOption({ index: 1 }); await p.waitForTimeout(200);
  await p.locator(".uto button", { hasText: /Put/ }).click(); await p.waitForTimeout(500);
  await p.click("#bSend"); await p.waitForTimeout(4000);
  await L.tab(p, "set"); await L.songPick(p, 1);
  const ui = (await L.table(p)).findIndex((x) => /DEMO PAD/.test(x.name));
  check(ui >= 0, "To song: DEMO PAD is in S02 after Send");
  if (ui >= 0) {
    const ex = L.rows(p).nth(ui).locator("button", { hasText: /^Export$/ });
    check(await ex.count() === 1, "a USER place has Export");
    if (await ex.count()) {
      const [dl] = await Promise.all([p.waitForEvent("download", { timeout: 5000 }).catch(() => null), ex.click()]);
      const fn = dl ? dl.suggestedFilename() : "";
      let ok = false; if (dl) { const pth = await dl.path(); const j = JSON.parse(L.fs.readFileSync(pth, "utf8")); ok = j.sounds && j.sounds[0] && j.sounds[0].name === "DEMO PAD"; }
      check(/\.lnpsound$/.test(fn) && ok, `Export downloads ${fn} with DEMO PAD in it`);
    }
    await zero("Export");
    const wA = (await L.unitSongs(p)).writes;
    await L.rows(p).nth(ui).locator("button", { hasText: /^Edit$/ }).click(); await p.waitForTimeout(2500);
    const opened = await p.locator("#sounds tr.under").count() || await p.locator(".sed > .sedhead").count();   // (editor redesign 04f64dd, RD-22: Set > Edit opens the sound's own view)
    check(opened === 1, "Edit on a USER place opens the sound editor under it");
    const hearOther = L.rows(p).nth(ui === 0 ? 1 : 0).locator("button.hear");
    if (await hearOther.count() && await hearOther.isVisible()) { await hearOther.click(); await p.waitForTimeout(500); info("Hear another sound while editing: " + await L.msg(p)); }
    // (editor redesign: no Done under the place; the sound's header has ◀ (back = Save to Uxx) and the tabs are hidden until it closes)
    const dn = p.locator("#sounds tr.under button:text-matches('^(Done|Listo)$'), #sounds .sedhead .backbtn, .sed > .sedhead .backbtn").first();
    if (await dn.count()) { await dn.click(); await p.waitForTimeout(1500); }
    await zero("Edit a USER sound + Done without touching it");
    check((await L.unitSongs(p)).writes === wA, "Edit + Done unchanged: nothing written to the unit", "QW-V20-V14", `${wA} -> ${(await L.unitSongs(p)).writes}`);
  }
  // ---- the unit in SHOW: Send writes nothing and says why (rc 6)
  await L.tab(p, "set"); await L.songPick(p, 0);
  await p.evaluate(() => { globalThis.__lnpDemo.show = true; });
  const wS = (await L.unitSongs(p)).writes;
  await L.rows(p).nth(0).locator("td").nth(3).locator("input").fill("33"); await p.waitForTimeout(200);
  await p.click("#bSend"); await p.waitForTimeout(3000);
  const ms = await L.msg(p);
  check((await L.unitSongs(p)).writes === wS && /SHOW/i.test(ms) && await L.changes(p) === 1, `unit in SHOW: Send writes nothing, says so ("${ms.slice(0, 110)}"), the change stays marked`, "QW-V20-V14", ms);
  await p.evaluate(() => { globalThis.__lnpDemo.show = false; });
  check(p.errs.length === 0, "no page errors", "", p.errs.join(" | "));
  await L.close();
  L.done("qa-v20-views-b6-buttons");
})().catch((e) => { console.error(e); process.exit(2); });
