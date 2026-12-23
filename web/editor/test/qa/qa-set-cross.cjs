// SPDX-License-Identifier: GPL-3.0-only
// QA: backups across firmwares and boards, through the editor's Backup tab on the real firmware (emulators):
//   1.4.2 emulator -> backup -> 2.0 emulator (fresh) restore -> the same songs / set / pedals; changed there -> backup ->
//   1.4.2 emulator (fresh) restore -> the same; settings ticked across versions (what is said); a demo FM-1 file (old
//   song layout, 16 songs) and a demo SMK-37 file restored on the 1.4.2 emulator.
// Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-set-cross.cjs
const L = require("./qa-set-lib.cjs");
const { check, fs } = L;
const OUT = fs.mkdtempSync("/tmp/qa-set-cross-");
const nameInput = (p) => p.locator("#song .grid").first().locator("label.f:nth-child(1) input");
const sec = (n) => `main section:nth-of-type(${n})`;
async function waitIdle(p, ms = 120000) { const t0 = Date.now(); while (Date.now() - t0 < ms) { if (!(await p.$eval("#bRead", (x) => x.disabled))) return true; await p.waitForTimeout(250); } return false; }
async function waitMsg(p, re, ms = 120000) { const t0 = Date.now(); while (Date.now() - t0 < ms) { if (re.test(await L.msg(p))) return true; await p.waitForTimeout(250); } return false; }
async function libAdd(p, k) { const li = p.locator(`#lists section:nth-child(2) ul.list li:nth-child(${k + 1})`); await li.hover(); await li.locator("button").click(); await p.waitForTimeout(100); }
// (2.4 does not list PART- / PART+: the other actions, in their order; some are renamed between versions)
const pedView = (p) => p.$$eval("main section:first-of-type table.ped tbody tr", (rs) => rs.filter((r) => !/^PART[-+]/.test(r.textContent.trim()))
  .map((r) => r.querySelector("select").value + (r.querySelector("input") ? ":" + r.querySelector("input").value : "")).join(" "));
async function screen(p) {
  await L.tab(p, "set");
  const t = (a) => a.map((x) => ({ ...x, nm: x.nm.trimEnd() }));
  const lib = t(await L.libRows(p)), set = t(await L.setRows(p));
  await L.tab(p, "pedals"); const ped = await pedView(p);
  await L.tab(p, "set");
  return { lib, set, ped };
}
async function unit(b, emuPath, url = "/editor/") {
  const E = await L.editor(b, url, { wait: 500 });
  const { emu } = await L.withEmu(E.p, E.ctx, { emuPath, wait: 7000 });
  return { ...E, emu };
}
async function backup(p, file) {
  await L.tab(p, "backup");
  const [dl] = await Promise.all([p.waitForEvent("download", { timeout: 120000 }), p.click(`${sec(2)} button.primary`)]);
  await dl.saveAs(file); await waitIdle(p);
  return JSON.parse(fs.readFileSync(file, "utf8"));
}
async function restore(p, file, boxes = null) {
  await L.tab(p, "backup");
  await p.setInputFiles(`${sec(3)} input[type=file]`, file); await p.waitForTimeout(400);
  if (boxes) for (const [i, on] of boxes.entries()) { const x = p.locator(`${sec(3)} .picks input`).nth(i); if (!(await x.isDisabled())) await x.setChecked(on); }
  await p.click(`${sec(3)} .restore button.primary`); await L.waitWork(p);
  return L.msg(p);
}
const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);

(async () => {
  const b = await L.launch();
  // 1. 1.4.2: songs, set, pedal -> backup
  const A = await unit(b, null);
  for (const nm of ["DESDE 142", "ÁRBOL", "Z-12CHARSXYZ"]) {
    await A.p.click("#bNew"); await A.p.waitForTimeout(600); await nameInput(A.p).fill(nm); await nameInput(A.p).press("Tab");
  }
  const n0 = (await L.libRows(A.p)).filter((x) => !x.empty).length;
  await libAdd(A.p, n0 - 1); await libAdd(A.p, n0 - 3);
  await L.tab(A.p, "pedals"); await A.p.locator("main section:first-of-type table.ped tbody tr:nth-child(2) select").selectOption("off");
  await A.p.click("#bSend"); await waitIdle(A.p);
  check(/^Sent:/.test(await L.msg(A.p)), "1.4.2: sent", await L.msg(A.p));
  const sA = await screen(A.p);
  const fA = OUT + "/from-142.json", jA = await backup(A.p, fA);
  // (/emu/ is the published firmware: 1.4.2 until 2026-12-17, 2.0 since; its songs are v5 there)
  const EMU20 = /^2\./.test(String(jA.firmware || "")) || jA.songVer === 5;
  check(jA.kind === "full" && jA.songVer === (EMU20 ? 5 : 4), `emulator backup: full, songVer ${EMU20 ? 5 : 4}`, `${jA.kind} ${jA.songVer} ${jA.firmware}`);
  await A.ctx.close();

  // 2. 2.0 fresh: restore the 1.4.2 backup (settings ticked too)
  const B = await unit(b, "/emu-2.0/");
  const m1 = await restore(B.p, fA, [true, true, true, true]);
  check(/^Restored:/.test(m1), "1.4.2 -> 2.0: restored", m1);
  console.log("     (" + m1 + ")");
  const sB = await screen(B.p);
  check(same(sB.lib, sA.lib) && same(sB.set, sA.set), "1.4.2 -> 2.0: the same songs and set", JSON.stringify(sB.set));
  check(sB.ped === sA.ped, "1.4.2 -> 2.0: the same pedal map", sB.ped);
  check((await L.sendLabel(B.p)).disabled, "1.4.2 -> 2.0: nothing to send after the restore");
  // changed on 2.0 -> backup
  await B.p.click(`#lists section:nth-child(2) ul.list li:nth-child(${n0})`); await nameInput(B.p).fill("DESDE 2.0"); await nameInput(B.p).press("Tab");
  await B.p.click("#bSend"); await waitIdle(B.p);
  const sB2 = await screen(B.p);
  const fB = OUT + "/from-20.json", jB = await backup(B.p, fB);
  check(jB.kind === "full", "2.0 backup: full", `${jB.firmware} songVer ${jB.songVer}`);
  await B.ctx.close();

  // 3. 1.4.2 fresh: restore the 2.0 backup, settings ticked
  const C = await unit(b, null);
  const m2 = await restore(C.p, fB, [true, true, true, true]);
  console.log("     (" + m2 + ")");
  check(/^Restored:/.test(m2), "2.0 -> 1.4.2: restored", m2);
  const sC = await screen(C.p);
  check(same(sC.lib, sB2.lib) && same(sC.set, sB2.set), "2.0 -> 1.4.2: the same songs and set", JSON.stringify(sC.lib.slice(0, 5)));
  check(sC.ped === sB2.ped, "2.0 -> 1.4.2: the same pedal map");
  check(C.errs.length === 0, "no page errors", C.errs.join(" | "));

  // 4. demo files on the real firmware: FM-1 old layout (9 banks of 3), SMK-37 1.4.1
  for (const [url, tag] of [["/editor/?demo&fw=0.9", "demo FM-1 (old layout)"], ["/editor/?demo&fw=1.4.1&board=1", "demo SMK-37"]]) {
    const D = await L.editor(b, url, { wait: 1800 });
    const fD = OUT + "/demo.json"; await backup(D.p, fD);
    const sD = await screen(D.p);
    await D.ctx.close();
    const m3 = await restore(C.p, fD);
    console.log("     (" + m3 + ")");
    check(/^Restored:/.test(m3), `${tag} -> 1.4.2 emulator: restored`, m3);
    check(!/Refused[^.]*the set/.test(m3), `${tag} -> 1.4.2 emulator: QW-S9 the set is not refused by the firmware`, m3);
    const sE = await screen(C.p);
    check(same(sE.lib.map((x) => x.nm), sD.lib.map((x) => x.nm)) && same(sE.set.map((x) => x.nm), sD.set.map((x) => x.nm)), `${tag} -> 1.4.2 emulator: the same 16 song names and set`, sE.lib.slice(0, 4).map((x) => x.nm).join(","));
    check(same(sE.set.map((x) => x.meta), sD.set.map((x) => x.meta)), `${tag} -> 1.4.2 emulator: BPM and key kept`, sE.set.slice(0, 3).map((x) => x.meta).join(","));
  }
  await L.shot(C.p, "qa-set-cross-142.png");
  await C.ctx.close();

  // 5. "Move to another unit" in one page: the 1.4.2 emulator (FM-1) <-> the demo SMK-37, both ways, maps not ticked
  {
    const E = await L.editor(b, `/editor/?fw=${EMU20 ? "2.0" : "1.4.1"}&board=1`, { wait: 500 });   // (the demo SMK-37 on the emulator's firmware)
    const { emu } = await L.withEmu(E.p, E.ctx, { wait: 7000 });
    await E.p.click("#bNew"); await E.p.waitForTimeout(600); await nameInput(E.p).fill("VIAJA AL SMK"); await nameInput(E.p).press("Tab");
    await E.p.click("#bSend"); await waitIdle(E.p);
    const sF = await screen(E.p);
    await L.tab(E.p, "backup");
    await E.p.click(`${sec(1)} button.primary`); await waitMsg(E.p, /^Taken/);
    check(/^Taken from the FM-1/.test(await L.msg(E.p)), "move: taken from the emulator", await L.msg(E.p));
    await E.p.click("#bOff"); await E.p.waitForTimeout(300);
    check(await E.p.$eval(`${sec(1)} button.primary`, (x) => x.disabled && x.textContent === "3. Send to the other unit"), "move: disconnected, Send waits for the other unit");
    await E.p.click("#bDemo"); await E.p.waitForTimeout(2000);
    const pedS = (await L.demoState(E.p)).ped;
    await L.tab(E.p, "backup");
    check(await E.p.locator(`${sec(1)} button.primary`).textContent() === "3. Send to this SMK-37", "move: the button names the SMK-37");
    E.dlg.next = true;
    await E.p.click(`${sec(1)} button.primary`); await waitMsg(E.p, /^(Done|Restore stopped|Sending failed|The )/); await waitIdle(E.p);
    console.log("     (" + await L.msg(E.p) + ")");
    check(/^Done: the SMK-37 has it/.test(await L.msg(E.p)), "move FM-1 emulator -> SMK demo: done", await L.msg(E.p));
    const sS = await screen(E.p);
    check(same(sS.lib.map((x) => x.nm), sF.lib.map((x) => x.nm)) && same(sS.set, sF.set), "move FM-1 emulator -> SMK demo: same songs and set", sS.lib.slice(0, 3).map((x) => x.nm).join(","));
    check(same((await L.demoState(E.p)).ped, pedS), "move FM-1 emulator -> SMK demo: the SMK's pedal map kept");
    // back: take from the SMK demo, send to the emulator
    await L.tab(E.p, "set"); await E.p.click(`#lists section:nth-child(2) ul.list li:nth-child(1)`); await nameInput(E.p).fill("VUELVE AL FM1"); await nameInput(E.p).press("Tab");
    await E.p.click("#bSend"); await waitIdle(E.p);
    const sS2 = await screen(E.p);
    await L.tab(E.p, "backup"); await E.p.click(`${sec(1)} button:has-text("Discard")`);
    await E.p.click(`${sec(1)} button.primary`); await waitMsg(E.p, /^Taken/);
    await E.p.click("#bOff"); await E.p.waitForTimeout(300);
    const [emu2] = await Promise.all([E.ctx.waitForEvent("page").catch(() => null), E.p.click("#bEmu")]);
    await E.p.waitForTimeout(4000);
    await L.tab(E.p, "backup");
    await E.p.click(`${sec(1)} button.primary`); await waitMsg(E.p, /^(Done|Restore stopped|Sending failed|The )/); await waitIdle(E.p);
    const mb = await L.msg(E.p);
    console.log("     (" + mb + ")");
    check(/^Done: the FM-1 has it/.test(mb) && !/Refused/.test(mb), "move SMK demo -> FM-1 emulator: done, nothing refused", mb);
    const sF2 = await screen(E.p);
    check(same(sF2.lib.map((x) => x.nm), sS2.lib.map((x) => x.nm)) && same(sF2.set, sS2.set), "move SMK demo -> FM-1 emulator: same songs and set", sF2.lib.slice(0, 3).map((x) => x.nm).join(","));
    check(E.errs.length === 0, "move: no page errors", E.errs.join(" | "));
  }
  await b.close();
  L.done("qa-set-cross");
})().catch((e) => { console.error(e); process.exit(1); });
