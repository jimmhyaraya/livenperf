// SPDX-License-Identifier: GPL-3.0-only
// QA redesign stage 3/4: the "The song" panel of the Sounds tab (16 places + drums) and drag and drop from the cards.
// Checked at BK level: the demo unit's song bank (object 41) decoded with tests/qa/v20/songcodec.cjs (independent of the
// editor's format.js), before and after Send; then the same on the 2.0 emulator through the bridge (backup file = BK_GET).
//  1. the panel = song 1 of the Set tab (names, order, count n/16)
//  2. a USER card dropped on free place 7: it lands in place 7 only; every other place's bytes unchanged; Send counter
//  3. a card dropped on an occupied place 2: a question; Cancel = nothing; OK = the sound changes, level / pan / mute /
//     pattern / layer of place 2 kept
//  4. undo after a drop (button, Ctrl+Z)
//  5. the panel's song selector: a drop on song 2 changes song 2 only
//  6. Send -> the unit's bytes (demo: its objects; emulator: the editor's backup = BK_GET)
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd3-songpanel.cjs  (RD3_EMU=0: demo only)
const R = require("./qa-rd-lib.cjs");
const C = require("../v20/songcodec.cjs");
const { check, info } = R;
const SZ = 274;
const demoSong = (p, slot) => p.evaluate(([slot, SZ]) => { const d = globalThis.__lnpDemo, b = d.objs.get(41 + Math.floor(slot / 14)); const o = (slot % 14) * SZ; return Array.from(b.slice(o, o + SZ)); }, [slot, SZ]);
const pl = (bytes) => C.v5(Uint8Array.from(bytes)).pl;
const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);
const panelNames = (p) => p.$$eval("#libpanel ol li", (ls) => ls.map((l) => (l.querySelector(".nm") || {}).textContent));
const sendTxt = (p) => p.$eval("#bSend", (b) => b.textContent.trim());
function policy(p) { p.removeAllListeners("dialog"); p.dlg = { next: true, log: [] }; p.on("dialog", async (d) => { p.dlg.log.push(d.message()); try { p.dlg.next ? await d.accept() : await d.dismiss(); } catch {} }); }
const card = (p, name) => p.locator("#sb .scard", { hasText: name }).first();
const place = (p, n) => p.locator(`#libpanel ol li[data-place="${n}"]`);
async function drop(p, name, n) { await card(p, name).dragTo(place(p, n)); await p.waitForTimeout(700); }

async function demo() {
  const p = await R.open({ width: 1440, height: 1000 });
  policy(p);
  await R.tab(p, "set", 1200);
  const setNames = await p.$$eval("#sounds table.s5 tbody tr:not(.under)", (rs) => rs.map((r) => r.querySelector("td:nth-child(2) b").textContent.trim()));
  await R.tab(p, "sounds", 2500);
  check(await p.locator("#libpanel").count() === 1, "1440 px Sounds tab: the song panel is there");
  const names0 = await panelNames(p);
  check(names0.length === 16, "the panel has 16 places", "", names0.length);
  const on0 = names0.filter((x) => x && !/^(free|libre)$/i.test(x));
  check(same(on0, setNames), "the panel's places = the Set tab's sound list of song 1 (names, order)", "", { panel: on0, set: setNames });
  const hint0 = await p.textContent("#libpanel p.note:not(.undo)");
  check(/5\/16/.test(hint0), "the count says 5/16", "", hint0);
  const raw0 = await demoSong(p, 0), pl0 = pl(raw0);
  info("song 1 places before: " + pl0.map((x, i) => x.kind ? `${i + 1}:${x.user ? "U" + x.user : "E" + x.engine + "P" + x.preset} L${x.level} P${x.pan} pat${x.pattern} lay${x.layer}` : "").filter(Boolean).join(" | "));
  // 2. DEMO BASS (U43) onto free place 7
  await drop(p, "DEMO BASS", 6);
  const names1 = await panelNames(p);
  check(names1[6] === "DEMO BASS", "DEMO BASS dropped on place 7 lands in place 7", "", names1[6]);
  check(same(names1.filter((_, i) => i !== 6), names0.filter((_, i) => i !== 6)), "the other 15 places unchanged on screen", "", names1);
  check(/1 change/.test(await sendTxt(p)), "Send counter: 1 change (song 1)", "", await sendTxt(p));
  check(/6\/16/.test(await p.textContent("#libpanel p.note:not(.undo)")), "the count goes to 6/16", "", await p.textContent("#libpanel p.note:not(.undo)"));
  await R.shot(p, "rd3-panel-drop-place7.png");
  // 4. undo
  const undoBtn = await p.locator("#libpanel button, #sb button", { hasText: /^(Undo|Deshacer)/ }).count();
  await p.locator("body").click({ position: { x: 5, y: 500 } }).catch(() => {});
  await p.keyboard.press("Control+z"); await p.waitForTimeout(400);
  const afterZ = await panelNames(p);
  check(undoBtn > 0 || afterZ[6] !== "DEMO BASS", "a drop can be undone (an Undo button, or Ctrl+Z)", "RD-25", { undoButtons: undoBtn, place7AfterCtrlZ: afterZ[6] });
  if (afterZ[6] !== "DEMO BASS") { info("Ctrl+Z undid the drop (RD-25, 04f64dd): DEMO BASS dropped on place 7 again for the rest"); await drop(p, "DEMO BASS", 6); }
  // 3. occupied place 2: cancel, then OK
  p.dlg.next = false;
  await drop(p, "DEMO PAD", 1);
  const q1 = p.dlg.log.slice(-1)[0] || "";
  check(/replace|reemplaz/i.test(q1), "a drop on an occupied place asks first", "", q1);
  check((await panelNames(p))[1] === names0[1], "Cancel: place 2 keeps its sound", "", (await panelNames(p))[1]);
  p.dlg.next = true;
  await drop(p, "DEMO PAD", 1);
  check((await panelNames(p))[1] === "DEMO PAD", "OK: place 2 is DEMO PAD", "", (await panelNames(p))[1]);
  // 5. song 2 through the panel's selector
  await p.selectOption("#libpanel select", "1"); await p.waitForTimeout(600);
  const s2names0 = await panelNames(p);
  check(/HUIR/.test(await p.textContent("#libpanel .lpname")), "the panel's selector shows song 2", "", await p.textContent("#libpanel .lpname"));
  const raw2a = await demoSong(p, 1);
  const free2 = s2names0.findIndex((x) => /^(free|libre)$/i.test(x));
  await drop(p, "DEMO LAST", free2);
  check((await panelNames(p))[free2] === "DEMO LAST", `song 2: DEMO LAST lands in its place ${free2 + 1}`);
  check(/2 change/.test(await sendTxt(p)), "Send counter: 2 changes (songs 1 and 2)", "", await sendTxt(p));
  // Set tab agrees
  await R.tab(p, "set", 1200);
  const setNames2 = await p.$$eval("#sounds table.s5 tbody tr:not(.under)", (rs) => rs.map((r) => r.querySelector("td:nth-child(1)").textContent.trim() + " " + r.querySelector("td:nth-child(2) b").textContent.trim()));
  info("Set tab song 1 after: " + setNames2.join(" | "));
  check(setNames2.some((x) => /^7 DEMO BASS/.test(x)) && setNames2.some((x) => /^2 DEMO PAD/.test(x)), "Set tab song 1: place 7 DEMO BASS, place 2 DEMO PAD (the same numbers as the panel)", "RD-23", setNames2);
  // 6. Send -> bytes
  await p.click("#bSend"); await p.waitForTimeout(5000);
  info("after Send: " + await R.msg(p) + " / " + await sendTxt(p));
  const pl1 = pl(await demoSong(p, 0)), pl2b = pl(await demoSong(p, 1)), pl2a = pl(raw2a);
  check(pl1[6].kind === 1 && pl1[6].user === 43, "bytes: song 1 place 7 = USER 43 (U43, DEMO BASS)", "", pl1[6]);
  check(pl1[6].mute === false && pl1[6].layer === null, "bytes: the new place 7 unmuted, no layer", "", pl1[6]);
  check(pl1[1].kind === 1 && pl1[1].user === 1, "bytes: song 1 place 2 = USER 1 (DEMO PAD)", "", pl1[1]);
  const keep = (a, b) => ({ level: a.level === b.level, pan: a.pan === b.pan, mute: a.mute === b.mute, pattern: a.pattern === b.pattern, layer: a.layer === b.layer, pat: a.pat === b.pat });
  const k2 = keep(pl0[1], pl1[1]);
  check(Object.values(k2).every(Boolean), "bytes: place 2 kept its level, pan, mute, pattern, layer, MODE PAT", "", { before: pl0[1], after: pl1[1] });
  const others = [...Array(16).keys()].filter((i) => i !== 1 && i !== 6 && !same(pl0[i], pl1[i]));
  check(others.length === 0, "bytes: the other 14 places of song 1 unchanged", "", others.map((i) => ({ place: i + 1, before: pl0[i], after: pl1[i] })));
  const o2 = [...Array(16).keys()].filter((i) => i !== free2 && !same(pl2a[i], pl2b[i]));
  check(pl2b[free2].user === 546 && o2.length === 0, `bytes: song 2 place ${free2 + 1} = USER 546 (DEMO LAST), the rest unchanged`, "", { pl: pl2b[free2], others: o2 });
  const r1 = C.v5(Uint8Array.from(await demoSong(p, 0))), r0 = C.v5(Uint8Array.from(raw0));
  check(same({ ...r1, pl: 0 }, { ...r0, pl: 0 }), "bytes: song 1's head, arp, drums unchanged", "");
  check(p.errs.length === 0, "no page errors", "", p.errs.slice(0, 3));
  await R.close();
}

async function emu() {
  const { p, emu } = await R.withEmu("/emu-v5e/", { width: 1440, height: 1000 });
  policy(p);
  await R.tab(p, "set", 3000);
  await R.tab(p, "sounds", 4000);
  const has = await p.locator("#libpanel").count();
  info("emulator: panel " + has + ", header " + (await p.textContent("#status")));
  if (!has) { check(false, "emulator 2.0: the song panel is there (needs a v5 song)", "", "no panel"); await R.close(); return; }
  const names0 = await panelNames(p);
  info("emulator song: " + (await p.textContent("#libpanel .lpname")) + " places " + JSON.stringify(names0));
  const cards = await p.$$eval("#sb .scard .scn", (xs) => xs.map((x) => x.textContent.trim()));
  const free = names0.findIndex((x) => /^(free|libre)$/i.test(x));
  const pick = cards.find((n) => !names0.includes(n)) || cards[0];
  const slotTxt = await p.$eval("#libpanel select", (s) => +s.value);
  info(`dropping card "${pick}" on place ${free + 1} of song slot ${slotTxt}`);
  // the unit's bytes before (backup = BK_GET of every object)
  const F = require("../v20/qa-v20-format-lib.cjs");
  const bk0 = await F.backup(p, "rd3-emu-before.json");
  const songOf = (f, slot) => { const b = F.objOf(f.f, 41 + Math.floor(slot / 14)); return b ? Array.from(b.slice((slot % 14) * SZ, (slot % 14 + 1) * SZ)) : null; };
  const a = songOf(bk0, slotTxt);
  await R.tab(p, "sounds", 2500);
  await drop(p, pick, free);
  const names1 = await panelNames(p);
  check(names1[free] === pick, `emulator: "${pick}" lands in place ${free + 1}`, "", names1[free]);
  check(/1 change/.test(await sendTxt(p)), "emulator: Send counter 1 change", "", await sendTxt(p));
  await p.click("#bSend"); await p.waitForTimeout(9000);
  info("after Send: " + await R.msg(p));
  const bk1 = await F.backup(p, "rd3-emu-after.json");
  const b = songOf(bk1, slotTxt);
  if (a && b) {
    const A = pl(a), B = pl(b);
    check(B[free].kind === 1, `emulator BK_GET: place ${free + 1} now holds a sound`, "", B[free]);
    const others = [...Array(16).keys()].filter((i) => i !== free && !same(A[i], B[i]));
    check(others.length === 0, "emulator BK_GET: the other 15 places unchanged", "", others);
    info("emulator place: " + JSON.stringify(B[free]));
  } else check(false, "emulator: the song is in the backup", "", { a: !!a, b: !!b });
  await R.shot(p, "rd3-panel-emu.png");
  check(p.errs.length === 0, "emulator: no page errors", "", p.errs.slice(0, 3));
  await R.close();
}

(async () => {
  await demo();
  if (process.env.RD3_EMU !== "0") await emu();
  R.done("qa-rd3-songpanel");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd3-songpanel"); });
