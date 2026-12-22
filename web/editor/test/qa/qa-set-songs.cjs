// SPDX-License-Identifier: GPL-3.0-only
// QA: the Set tab against the demo unit (js/mock.js): new / rename / BPM / key / duplicate / erase / add to set /
// up / down / remove, the counters, Send and what the demo unit holds afterwards, a full library (27 songs), names
// with accents and 12+ characters, SHOW and playing (writes refused, changes kept), double-click on Send, the
// questions before Read / Disconnect / Erase. Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-set-songs.cjs
const L = require("./qa-set-lib.cjs");
const { check } = L;

async function libLi(p, k) { return p.locator(`#lists section:nth-child(2) ul.list li:nth-child(${k + 1})`); }
async function setLi(p, i) { return p.locator(`#lists section:nth-child(1) ol.list li:nth-child(${i + 1})`); }
async function setCtl(p, i, label) { const li = await setLi(p, i); await li.hover(); await li.locator(`button[aria-label="${label}"]`).click(); await p.waitForTimeout(100); }
async function libAdd(p, k) { const li = await libLi(p, k); await li.hover(); await li.locator("button").click(); await p.waitForTimeout(100); }
const nameInput = (p) => p.locator("#song .grid").first().locator("label.f:nth-child(1) input");
const bpmInput = (p) => p.locator("#song .grid").first().locator("label.f:nth-child(2) input");
const consistent = async (p, label) => {
  const rows = await L.setRows(p), lib = await L.libRows(p), cnt = await L.setCount(p);
  const dots = lib.filter((x) => x.inSet).length;
  check(new RegExp(`^${rows.length}/(27|32)$`).test(cnt) && dots === rows.length, `${label}: setlist counter ${cnt} = rows ${rows.length} = library dots ${dots}`);
  const libNames = new Map(lib.map((x) => [x.n, x.nm]));
  return { rows, lib };
};

(async () => {
  const b = await L.launch();
  for (const fw of ["&fw=0.9", "&fw=1.4.1"]) {
    const tag = fw === "&fw=1.4.1" ? "[1.4.1 layout]" : "[0.9 demo]";
    const { p, errs, dlg } = await L.editor(b, "/editor/?demo" + fw, { wait: 1500 });
    check(/^Read: 16 songs, 16 in the set/.test(await L.msg(p)), `${tag} read message`, await L.msg(p));
    let s = await L.sendLabel(p);
    check(s.disabled && s.text === "Send to FM-1", `${tag} Send disabled with nothing changed`, JSON.stringify(s));
    await consistent(p, tag + " start");

    // New song -> first free place S17, not in the set, 1 change
    const t = await p.getAttribute("#bNew", "title");
    check(/S17/.test(t), `${tag} New song's tip names S17`, t);
    await p.click("#bNew"); await p.waitForTimeout(800);
    check((await p.textContent("#song h2")).includes("S17"), `${tag} New song opens S17`);
    s = await L.sendLabel(p);
    check(!s.disabled && s.text === "Send 1 change(s)", `${tag} 1 change after New song`, JSON.stringify(s));
    // a name with accents, lower case and more than 12 characters
    await nameInput(p).fill("ñandú café con leche"); await nameInput(p).press("Tab"); await p.waitForTimeout(100);
    const nm = await nameInput(p).inputValue();
    check(nm === "NANDU CAFE C", `${tag} name normalized to 12 upper-case ASCII`, nm);
    let lib = await L.libRows(p);
    check(lib[16].nm === nm, `${tag} library shows the new name`, lib[16].nm);
    // BPM out of range -> clamped on change
    await bpmInput(p).fill("300"); await bpmInput(p).press("Tab"); await p.waitForTimeout(100);
    check(await bpmInput(p).inputValue() === "240", `${tag} BPM 300 -> 240`, await bpmInput(p).inputValue());
    await bpmInput(p).fill("5"); await bpmInput(p).press("Tab"); await p.waitForTimeout(100);
    check(await bpmInput(p).inputValue() === "40", `${tag} BPM 5 -> 40`);
    await bpmInput(p).fill("97"); await bpmInput(p).press("Tab");
    await p.locator("#song .grid").first().locator("label.f:nth-child(3) select").selectOption("9");   // A
    await p.locator("#song .grid").first().locator("label.f:nth-child(4) select").selectOption("2");   // MIN
    // add it to the set
    await libAdd(p, 16);
    let c = await consistent(p, tag + " after Add");
    check(c.rows.length === 17 && c.rows[16].nm === nm && c.rows[16].meta === "97 · Am", `${tag} setlist's last row = the new song, 97 · Am`, JSON.stringify(c.rows[16]));
    // move it up twice, the first one down, remove the 2nd
    await setCtl(p, 16, "Up"); await setCtl(p, 15, "Up");
    c = await consistent(p, tag + " after Up x2");
    check(c.rows[14].nm === nm, `${tag} Up x2 -> 15th`, c.rows.map((x) => x.nm).join(","));
    await setCtl(p, 0, "Down");
    c = await consistent(p, tag + " after Down");
    check(c.rows[0].nm === "HUIR DE HORA" && c.rows[1].nm === "CONVERSION", `${tag} Down swaps 1 and 2`);
    await setCtl(p, 0, "Up");   // (Up on the first: nothing)
    c = await consistent(p, tag + " after Up on the first");
    check(c.rows[0].nm === "HUIR DE HORA", `${tag} Up on the first row does nothing`);
    await setCtl(p, 1, "Remove from set");
    c = await consistent(p, tag + " after Remove");
    lib = await L.libRows(p);
    check(c.rows.length === 16 && lib[0].nm === "CONVERSION" && !lib[0].inSet, `${tag} Remove from set keeps the song in the library`);
    // erase: cancel keeps it; OK empties it and takes it out of the set
    await p.click(`#lists section:nth-child(2) ul.list li:nth-child(3)`); await p.waitForTimeout(100);
    dlg.next = false; await p.click("#song h2 button.danger"); await p.waitForTimeout(150);
    lib = await L.libRows(p);
    check(lib[2].nm === "PARABIEN" && /Erase|PARABIEN/.test((dlg.log.at(-1) || {}).msg || ""), `${tag} Erase cancelled keeps PARABIEN`, (dlg.log.at(-1) || {}).msg);
    dlg.next = true; await p.click("#song h2 button.danger"); await p.waitForTimeout(150);
    lib = await L.libRows(p);
    c = await consistent(p, tag + " after Erase");
    check(lib[2].empty && !c.rows.some((x) => x.nm === "PARABIEN"), `${tag} Erase empties S03 and takes it out of the set`);
    // duplicate S01 to S18
    await p.click(`#lists section:nth-child(2) ul.list li:nth-child(1)`); await p.waitForTimeout(100);
    await p.selectOption("#song h2 select", "17"); await p.waitForTimeout(150);
    lib = await L.libRows(p);
    check(lib[17].nm === "CONVERSION" && !lib[17].inSet && (await p.textContent("#song h2")).includes("S18"), `${tag} Duplicate to S18: same name, not in the set, opened`, lib[17].nm);

    // what the editor shows vs what the demo unit gets after Send
    const n = +((await L.sendLabel(p)).text.match(/\d+/) || [0])[0];
    const before = await L.demoState(p);
    await p.dblclick("#bSend"); await p.waitForTimeout(1500);   // (a double-click: one send)
    const m = await L.msg(p);
    check(m === `Sent: ${n} change(s). The FM-1 has them.`, `${tag} Sent message with the count shown on the button (${n})`, m);
    const after = await L.demoState(p);
    lib = await L.libRows(p); const rows = await L.setRows(p);
    const shownSet = rows.map((r) => r.nm), unitSet = after.set.map((k) => after.songs[k] && after.songs[k].name);
    check(JSON.stringify(shownSet) === JSON.stringify(unitSet), `${tag} the unit's set = the editor's set`, unitSet.join(","));
    check(after.songs[16] && after.songs[16].name === nm && after.songs[16].bpm === 97 && after.songs[16].root === 9 && after.songs[16].scale === 2, `${tag} S17 on the unit: name, 97, A minor`, JSON.stringify(after.songs[16]));
    check(after.songs[2] === null && after.songs[17] && after.songs[17].name === "CONVERSION", `${tag} S03 empty, S18 the copy on the unit`);
    s = await L.sendLabel(p);
    check(s.disabled && s.text === "Send to FM-1", `${tag} nothing left to send after Send`, JSON.stringify(s));
    check(after.writes - before.writes <= 3, `${tag} double-click on Send wrote each object once (${after.writes - before.writes} writes)`);
    // Read again: the same
    await p.click("#bRead"); await p.waitForTimeout(1200);
    const lib2 = await L.libRows(p);
    check(JSON.stringify(lib2) === JSON.stringify(lib), `${tag} Read after Send shows the same library`);
    check((await L.msg(p)) === "Read: 17 songs, 15 in the set.", `${tag} read counts`, await L.msg(p));

    // SHOW: Send refused with words, the change kept; then out of SHOW it goes
    await p.click(`#lists section:nth-child(2) ul.list li:nth-child(1)`);
    await nameInput(p).fill("SHOWTEST"); await nameInput(p).press("Tab");
    await p.evaluate(() => { globalThis.__lnpDemo.show = true; });
    await p.click("#bSend"); await p.waitForTimeout(800);
    let mm = await L.msg(p); s = await L.sendLabel(p);
    check(/SHOW/.test(mm) && !s.disabled && /1 change/.test(s.text), `${tag} SHOW: refused, said, change kept`, mm + " / " + s.text);
    check((await L.demoState(p)).songs[0].name === "CONVERSION", `${tag} SHOW: nothing written`);
    await L.shot(p, `qa-set-show-refused${fw === "&fw=1.4.1" ? "-141" : ""}.png`);
    await p.evaluate(() => { globalThis.__lnpDemo.show = false; globalThis.__lnpDemo.playing = true; });
    await p.click("#bSend"); await p.waitForTimeout(800);
    mm = await L.msg(p);
    check(/playing/.test(mm), `${tag} playing: refused and said`, mm);
    await p.evaluate(() => { globalThis.__lnpDemo.playing = false; });
    await p.click("#bSend"); await p.waitForTimeout(800);
    check((await L.demoState(p)).songs[0].name === "SHOWTEST", `${tag} after SHOW/playing, Send writes`);

    // Read with a change: Cancel keeps it, OK drops it
    await nameInput(p).fill("KEEPME"); await nameInput(p).press("Tab");
    dlg.next = false; await p.click("#bRead"); await p.waitForTimeout(600);
    check(await nameInput(p).inputValue() === "KEEPME" && /changes/.test((dlg.log.at(-1) || {}).msg || ""), `${tag} Read asks first; Cancel keeps the change`);
    dlg.next = true; await p.click("#bRead"); await p.waitForTimeout(1200);
    check((await L.libRows(p))[0].nm === "SHOWTEST", `${tag} Read OK: the unit's name back`);
    // Disconnect with a change: Cancel stays connected
    await p.click(`#lists section:nth-child(2) ul.list li:nth-child(1)`);
    await nameInput(p).fill("X1"); await nameInput(p).press("Tab");
    dlg.next = false; await p.click("#bOff"); await p.waitForTimeout(300);
    check(!(await p.isHidden("#bOff")), `${tag} Disconnect cancelled: still connected`);
    dlg.next = true; await p.click("#bOff"); await p.waitForTimeout(300);
    check(await p.isHidden("#bOff") && (await p.textContent("#status")) === "Not connected", `${tag} Disconnect OK: not connected`, await p.textContent("#status"));
    s = await L.sendLabel(p);
    check(s.disabled, `${tag} Send disabled once disconnected`, JSON.stringify(s));
    check(errs.length === 0, `${tag} no page / console errors`, errs.join(" | "));
    await p.context().close();
  }

  // a full library: 27 songs, New song disabled, every song in the set (27/27), sent and read back
  {
    const { p, errs } = await L.editor(b, "/editor/?demo&fw=1.4.1", { wait: 1500 });
    for (let i = 0; i < 11; i++) { await p.click("#bNew"); await nameInput(p).fill(`SONG ${String(i + 17).padStart(2, "0")} ÁÉÍ`); await nameInput(p).press("Tab"); }
    check(await p.$eval("#bNew", (x) => x.disabled), "27 songs: New song disabled");
    check(/no empty|No empty/i.test(await p.getAttribute("#bNew", "title")), "27 songs: its tip says why", await p.getAttribute("#bNew", "title"));
    for (let k = 16; k < 27; k++) await libAdd(p, k);
    check(/^27\/(27|32)$/.test(await L.setCount(p)), "27 in the set: 27/27 (0.25: 27/32)", await L.setCount(p));
    await p.click("#bSend"); await p.waitForTimeout(2500);
    const st = await L.demoState(p);
    check(st.songs.filter(Boolean).length === 27 && st.set.length === 27, "27 songs and a set of 27 on the unit", `${st.songs.filter(Boolean).length} / ${st.set.length}`);
    check(st.songs[26] && st.songs[26].name === "SONG 27 AEI", "the 27th song's name on the unit", st.songs[26] && st.songs[26].name);
    await p.click("#bRead"); await p.waitForTimeout(1500);
    check((await L.msg(p)) === "Read: 27 songs, 27 in the set.", "read back 27/27", await L.msg(p));
    await L.shot(p, "qa-set-27-songs.png");
    check(errs.length === 0, "full library: no errors", errs.join(" | "));
    await p.context().close();
  }
  // the setlist's order by drag and drop (a tall window: no scrolling while dragging)
  {
    const { p, errs } = await L.editor(b, "/editor/?demo&fw=1.4.1", { wait: 1800, viewport: { width: 1280, height: 2400 } });
    const li = (i) => p.locator(`#lists section:nth-child(1) ol.list li:nth-child(${i})`);
    await li(16).waitFor({ timeout: 15000 });
    await p.waitForTimeout(8000);                            // (QW-24-6) while the presets still load, a redraw loses a drag under way
    await li(1).dragTo(li(4)); await p.waitForTimeout(300);
    let r = (await L.setRows(p)).map((x) => x.nm);
    for (let k = 0; k < 3 && r[0] === "CONVERSION"; k++) {   // a slow CI runner can drop the synthetic drag (0.31: a help popup may open under the resting mouse): try again, said in the log
      console.log(`note - drag row 1 onto row 4: nothing moved, try ${k + 2}`);
      await p.mouse.move(5, 5); await p.keyboard.press("Escape"); await p.waitForTimeout(300);
      await li(1).dragTo(li(4), { steps: 10 + 10 * k }); await p.waitForTimeout(800); r = (await L.setRows(p)).map((x) => x.nm);
    }
    check(r[3] === "CONVERSION" && r[0] === "HUIR DE HORA" && r.length === 16, "drag row 1 onto row 4: it is 4th, 16 rows", r.slice(0, 5).join(","));
    check((await L.sendLabel(p)).text === "Send 1 change(s)", "the new order: 1 change");
    await p.click("#bSend"); await p.waitForTimeout(1500);
    const st = await L.demoState(p);
    check(JSON.stringify(st.set.map((k) => st.songs[k].name)) === JSON.stringify(r), "the unit's set in the dragged order");
    check(errs.length === 0, "drag: no errors", errs.join(" | "));
    await p.context().close();
  }
  await b.close();
  L.done("qa-set-songs");
})().catch((e) => { console.error(e); process.exit(1); });
