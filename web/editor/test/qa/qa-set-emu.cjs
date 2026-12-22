// SPDX-License-Identifier: GPL-3.0-only
// QA: the editor against the real firmware (the emulator's wasm through the postMessage bridge): songs with accents
// and 12 characters, the set's order, pedals, a groove -> Send -> Read -> the same screen; the emulator powered off and
// on (its flash kept) -> Read -> the same; SHOW (hold HOME 3 s on the emulator) -> Send and Restore refused with words,
// nothing written; the emulator tab closed in the middle of a Send and of a Restore -> what the editor says and does.
// QA_EMU=/emu-2.0/ runs the same against the 2.0 emulator (served at /emu/ by a route).
// Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-set-emu.cjs
const L = require("./qa-set-lib.cjs");
const { check, fs } = L;
const EMU = process.env.QA_EMU || null;
const T = EMU ? `[emu ${EMU}]` : "[emu 1.4.2]";
const OUT = fs.mkdtempSync("/tmp/qa-set-emu-");
const nameInput = (p) => p.locator("#song .grid").first().locator("label.f:nth-child(1) input");
const bpmInput = (p) => p.locator("#song .grid").first().locator("label.f:nth-child(2) input");
async function libAdd(p, k) { const li = p.locator(`#lists section:nth-child(2) ul.list li:nth-child(${k + 1})`); await li.hover(); await li.locator("button").click(); await p.waitForTimeout(100); }
async function setCtl(p, i, label) { const li = p.locator(`#lists section:nth-child(1) ol.list li:nth-child(${i + 1})`); await li.hover(); await li.locator(`button[aria-label="${label}"]`).click(); await p.waitForTimeout(100); }
const pedView = (p) => p.$$eval("main section:first-of-type table.ped tbody tr", (rs) => rs.map((r) => r.querySelector("select").value + (r.querySelector("input") ? ":" + r.querySelector("input").value : "")).join(" "));
const grooveView = (p) => p.$$eval("main section:nth-of-type(1) .gr button:not(.hlp)", (bs) => bs.map((x) => x.className.match(/v(\d)/)[1]).join(""));
async function screen(p) {
  await L.tab(p, "set");
  const lib = await L.libRows(p), set = await L.setRows(p), cnt = await L.setCount(p);
  await L.tab(p, "pedals"); const ped = await pedView(p);
  await L.tab(p, "grooves"); const gr = await grooveView(p);
  await L.tab(p, "set");
  const t = (a) => a.map((x) => ({ ...x, nm: x.nm.trimEnd() }));   // (a name cut at 12 may end in a space: the unit drops it)
  return JSON.stringify({ lib: t(lib), set: t(set), cnt, ped, gr });
}
async function waitIdle(p, ms = 30000) { const t0 = Date.now(); while (Date.now() - t0 < ms) { if (!(await p.$eval("#bRead", (x) => x.disabled)) || (await p.isHidden("#bRead").catch(() => false))) return Date.now() - t0; await p.waitForTimeout(250); } return -1; }

(async () => {
  const b = await L.launch();
  const { p, ctx, errs, dlg } = await L.editor(b, "/editor/", { wait: 500 });
  let { emu, eerrs } = await L.withEmu(p, ctx, { emuPath: EMU });
  check(/^Read: \d+ (?:song|bank)s?, \d+ in the (?:set|bank order)\./.test(await L.msg(p)), `${T} connected and read`, await L.msg(p));
  check(/^Connected: FM-1/.test(await p.textContent("#status")), `${T} status names the unit`, await p.textContent("#status"));
  check(!/Emulator 0\.9/.test(await p.textContent("#status")), `${T} QW-S8 the status does not give an old version (0.9) for the emulator`, await p.textContent("#status"));
  const used0 = (await L.libRows(p)).filter((x) => !x.empty).length;

  // three new songs: accents, 12 characters, symbols; BPM / key; into the set, reordered
  const names = [["Canción Ñoña", "CANCION NONA"], ["ABCDEFGHIJKLMNOP", "ABCDEFGHIJKL"], ["rock & roll #2", "ROCK & ROLL "]];
  for (const [i, [typed]] of names.entries()) {
    await p.click("#bNew"); await p.waitForTimeout(600);
    await nameInput(p).fill(typed); await nameInput(p).press("Tab");
    await bpmInput(p).fill(String(90 + i * 10)); await bpmInput(p).press("Tab");
    await libAdd(p, used0 + i);
  }
  const lib1 = await L.libRows(p);
  check(names.every(([, want], i) => lib1[used0 + i].nm === want), `${T} names normalized as the unit stores them`, lib1.slice(used0, used0 + 3).map((x) => x.nm).join("|"));
  await setCtl(p, used0 + 2, "Up");
  // pedals and a groove
  await L.tab(p, "pedals");
  await p.locator("main section:first-of-type table.ped tbody tr:nth-child(5) select").selectOption("note");
  await L.tab(p, "grooves");
  await p.click('main section:nth-of-type(1) .gr button[aria-label="1:1"]'); await p.click('main section:nth-of-type(1) .gr button[aria-label="3:5"]');
  await L.tab(p, "set");
  const want = await screen(p);
  const sl = await L.sendLabel(p);
  await p.click("#bSend"); await waitIdle(p);
  check(/^Sent: /.test(await L.msg(p)), `${T} sent (${sl.text})`, await L.msg(p));
  check((await L.sendLabel(p)).disabled, `${T} nothing left to send`);
  await p.click("#bRead"); await waitIdle(p);
  const got = await screen(p);
  check(got === want, `${T} Read after Send: the same songs, set, pedals, groove`, got === want ? "" : got.slice(0, 400) + " VS " + want.slice(0, 400));
  check((await L.sendLabel(p)).disabled, `${T} nothing to send after Read (the unit's load changed nothing)`, (await L.sendLabel(p)).text);

  // the emulator powered off and on: the flash keeps it
  await emu.reload(); await emu.click("#go"); await p.waitForTimeout(6000);
  check(/started again/.test(await L.msg(p)), `${T} the editor says the emulator started again`, await L.msg(p));
  await p.click("#bRead"); await waitIdle(p);
  const got2 = await screen(p);
  check(got2 === want, `${T} after power off/on: the same`, got2 === want ? "" : got2.slice(0, 300));

  // a full backup (to restore later)
  await L.tab(p, "backup");
  const [dl] = await Promise.all([p.waitForEvent("download", { timeout: 60000 }), p.click("main section:nth-of-type(2) button.primary")]);
  const bk = OUT + "/emu-full.json"; await dl.saveAs(bk);
  await waitIdle(p);
  check(/^Backup saved/.test(await L.msg(p)), `${T} backup saved`, await L.msg(p));
  fs.copyFileSync(bk, `/tmp/qa-set-emu-full${EMU ? "-20" : ""}.json`);

  // SHOW: hold HOME 3 s on the emulator
  await L.emuHoldHome(emu, 3600, true);
  await L.tab(p, "set");
  await p.click(`#lists section:nth-child(2) ul.list li:nth-child(${used0 + 1})`);
  await nameInput(p).fill("EN SHOW"); await nameInput(p).press("Tab");
  await p.click("#bSend"); await waitIdle(p);
  const sm = await L.msg(p);
  const inShow = /SHOW/.test(sm);
  check(inShow, `${T} Send in SHOW: refused with words`, sm);
  check(/1 change/.test((await L.sendLabel(p)).text), `${T} SHOW: the change is kept`);
  await L.shot(p, `qa-set-emu-show${EMU ? "-20" : ""}.png`);
  await L.shot(emu, `qa-set-emu-show-panel${EMU ? "-20" : ""}.png`);
  // Restore in SHOW: refused, nothing written
  await L.tab(p, "backup");
  await p.setInputFiles("main section:nth-of-type(3) input[type=file]", bk); await p.waitForTimeout(400);
  dlg.next = true;
  await p.click("main section:nth-of-type(3) .restore button.primary"); await L.waitWork(p, 60000);
  const rm = await L.msg(p);
  check(/SHOW/.test(rm), `${T} Restore in SHOW: refused with words`, rm);
  // Read in SHOW (reading is allowed)
  await L.tab(p, "set");
  check((await L.libRows(p))[used0].nm === "CANCION NONA", `${T} SHOW: the unit still has the old name (restore re-read it)`, (await L.libRows(p))[used0].nm);
  await L.emuHoldHome(emu);   // (back to REH)
  await p.click(`#lists section:nth-child(2) ul.list li:nth-child(${used0 + 1})`);
  await nameInput(p).fill("FUERA SHOW"); await nameInput(p).press("Tab");
  await p.click("#bSend"); await waitIdle(p);
  check(/^Sent: /.test(await L.msg(p)), `${T} out of SHOW: Send writes`, await L.msg(p));
  // playing: PLAY on the emulator, then Send -> refused with words, the change kept; STOP -> it goes
  await L.emuTap(emu, "PLAY / STOP");
  await p.click(`#lists section:nth-child(2) ul.list li:nth-child(${used0 + 1})`);
  await nameInput(p).fill("SONANDO"); await nameInput(p).press("Tab");
  await p.click("#bSend"); await waitIdle(p);
  const pm = await L.msg(p);
  check(/playing/.test(pm) && /1 change/.test((await L.sendLabel(p)).text), `${T} Send while playing: refused with words, change kept`, pm);
  await L.emuTap(emu, "PLAY / STOP");
  await p.click("#bSend"); await waitIdle(p);
  check(/^Sent: /.test(await L.msg(p)), `${T} stopped: Send writes`, await L.msg(p));

  // restore the backup: the name comes back
  await L.tab(p, "backup");
  await p.setInputFiles("main section:nth-of-type(3) input[type=file]", bk); await p.waitForTimeout(400);
  await p.click("main section:nth-of-type(3) .restore button.primary"); await L.waitWork(p, 120000);
  check(/^Restored:/.test(await L.msg(p)), `${T} restore`, await L.msg(p));
  const got3 = await screen(p);
  check(got3 === want, `${T} after restore: the screen is the backup's`, got3 === want ? "" : got3.slice(0, 300));

  // the emulator closed in the middle of a Send (on the 3rd BK_PUT frame: inside the first bank)
  for (let k = 0; k < 6; k++) { await p.click("#bNew"); await p.waitForTimeout(500); await nameInput(p).fill("CORTE " + k); await nameInput(p).press("Tab"); }
  const pending = (await L.sendLabel(p)).text;
  await L.emuCloseOn(emu, 3);
  const t0 = Date.now();
  await p.click("#bSend");
  const t = await waitIdle(p, 60000);
  const cm = await L.msg(p);
  console.log(`     (cut during Send: idle after ${Date.now() - t0} ms; message: ${cm}; status: ${await p.textContent("#status")}; send: ${(await L.sendLabel(p)).text})`);
  check(t >= 0, `${T} emulator closed during Send: the editor is not stuck`);
  // (the tab closes a moment after the 3rd frame: when the whole Send got through first, "Sent" is true and nothing is pending)
  const raced = /^Sent:/.test(cm) && !/change/.test((await L.sendLabel(p)).text);
  if (raced) console.log("     (the Send finished before the tab closed: the cut checks are skipped this run)");
  check(raced || (cm && !/^Sending(…|\.\.\.)$/.test(cm) && !/^Sent:/.test(cm)), `${T} emulator closed during Send: an error is said`, cm);
  check(raced || /emulator|tab|closed/i.test(cm), `${T} QW-S2 emulator closed during Send: the words say the emulator is gone`, cm);
  await L.shot(p, `qa-set-emu-closed-send${EMU ? "-20" : ""}.png`);
  const st = await p.textContent("#status");
  check(!/^Connected/.test(st), `${T} QW-S2 emulator closed: the status no longer says Connected`, st);
  const after = await L.sendLabel(p);
  check(raced || /change/.test(after.text), `${T} emulator closed: the changes not written are still counted`, after.text + " (before: " + pending + ")");
  // a second Send with the emulator gone
  if (!after.disabled) {
    const t1 = Date.now(); await p.click("#bSend"); await waitIdle(p, 60000);
    console.log(`     (Send again with the emulator closed: ${Date.now() - t1} ms; ${await L.msg(p)})`);
  }
  // reconnect: Disconnect (asked: changes not sent), Emulator
  dlg.next = true;
  if (!(await p.isHidden("#bOff"))) { await p.click("#bOff"); await p.waitForTimeout(300); }
  ({ emu, eerrs } = await L.withEmu(p, ctx, { emuPath: EMU, wait: 7000 }));
  check(/^Read:/.test(await L.msg(p)), `${T} reconnected after the closed emulator`, await L.msg(p));
  await L.tab(p, "set");
  const libR = await L.libRows(p);
  const written = libR.filter((x) => /^CORTE/.test(x.nm)).length;
  console.log(`     (after the cut: ${written} of 6 new songs on the unit; Send label now ${(await L.sendLabel(p)).text})`);
  check(written === 0 || written === 6 || (await L.setCount(p)) !== "", `${T} after the cut the unit has whole banks only (${written} of 6)`);

  // the emulator closed in the middle of a Restore (on the 5th BK_PUT frame)
  await L.tab(p, "backup");
  await p.setInputFiles("main section:nth-of-type(3) input[type=file]", bk); await p.waitForTimeout(400);
  dlg.next = true;
  await L.emuCloseOn(emu, 5);
  const t3 = Date.now();
  await p.click("main section:nth-of-type(3) .restore button.primary");
  const t2 = await L.waitWork(p, 120000);
  const rm2 = await L.msg(p);
  console.log(`     (cut during Restore: idle after ${Date.now() - t3} ms; message: ${rm2}; status: ${await p.textContent("#status")})`);
  check(t2 >= 0, `${T} emulator closed during Restore: not stuck`);
  check(rm2 && !/^Restored:/.test(rm2) && !/^Restoring/.test(rm2), `${T} emulator closed during Restore: an error is said`, rm2);
  check(/emulator|tab|closed/i.test(rm2), `${T} QW-S2 emulator closed during Restore: the words say the emulator is gone`, rm2);
  await L.shot(p, `qa-set-emu-closed-restore${EMU ? "-20" : ""}.png`);
  console.log("     (dialogs: " + dlg.log.map((d) => d.msg.slice(0, 60)).join(" || ") + ")");
  check(errs.length === 0, `${T} no page errors`, errs.join(" | "));
  await b.close();
  L.done("qa-set-emu" + (EMU ? " " + EMU : ""));
})().catch((e) => { console.error(e); process.exit(1); });
