// SPDX-License-Identifier: GPL-3.0-only
// QA: set files (Save set file / Open set file) and the names the messages give the unit's memory blocks:
//   - a set file opened with no unit, then Connect: the file's songs must not vanish without a question
//   - a set file opened on a connected unit: the maps question, Send writes the file's songs, the unit's maps kept
//   - the "ON THE UNIT" tag says where the cards' data is (nothing connected / from a file)
//   - restore messages name USER banks as USER Uxx-Uyy (42 a bank on 1.4.1), never as sample slots "USR33" / "USR65"
// Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-set-files.cjs
const L = require("./qa-set-lib.cjs");
const { check, fs } = L;
const OUT = fs.mkdtempSync("/tmp/qa-set-files-");
const nameInput = (p) => p.locator("#song .grid").first().locator("label.f:nth-child(1) input");

(async () => {
  const b = await L.launch();
  // a set file with S01 renamed and the pedal SONG- on NOTE
  const A = await L.editor(b, "/editor/?demo&fw=1.4.1", { wait: 1800 });
  await A.p.click(`#lists section:nth-child(2) ul.list li:nth-child(1)`); await nameInput(A.p).fill("DEL ARCHIVO"); await nameInput(A.p).press("Tab");
  await L.tab(A.p, "pedals"); await A.p.locator("main section:first-of-type table.ped tbody tr:nth-child(1) select").selectOption("note");
  const [dl] = await Promise.all([A.p.waitForEvent("download"), A.p.click("#bSave")]);
  const f = OUT + "/set.json"; await dl.saveAs(f);
  check(/^livenperf-set-\d{4}-\d\d-\d\d\.json$/.test(dl.suggestedFilename()), "Save set file: file name", dl.suggestedFilename());
  const j = JSON.parse(fs.readFileSync(f, "utf8"));
  check(j.format === "livenperf-backup" && j.version === 1 && j.objects.every((o) => [40, 41, 42, 51].includes(o.id)), "set file: version 1, songs + setlist (+ patterns) only", j.objects.map((o) => o.id).join(","));
  check(!(await L.sendLabel(A.p)).disabled, "Save set file does not send (the change still counts)");
  await A.ctx.close();

  // 1. opened with nothing connected, then Demo
  {
    const { p, dlg } = await L.editor(b, "/editor/?fw=1.4.1", { wait: 800 });
    const tags0 = await p.$$eval("main h2 .src", (xs) => xs.map((x) => x.textContent));
    check(!tags0.includes("ON THE UNIT"), "QW-S5 nothing connected: no card says ON THE UNIT", tags0.join(","));
    await p.setInputFiles("#fOpen", f); await p.waitForTimeout(500);
    check(/^File loaded/.test(await L.msg(p)) && (await p.textContent("#status")) === "From a file", "file opened offline: said, status From a file");
    const tags1 = await p.$$eval("main h2 .src", (xs) => xs.map((x) => x.textContent));
    check(!tags1.includes("ON THE UNIT"), "QW-S5 from a file: no card says ON THE UNIT", tags1.join(","));
    check((await L.libRows(p))[0].nm === "DEL ARCHIVO", "the file's S01 shown");
    await L.shot(p, "qa-set-file-offline.png");
    dlg.next = false;   // (a question, if any: Cancel = keep the file)
    await p.click("#bDemo"); await p.waitForTimeout(2000);
    const asked = dlg.log.length > 0, s01 = (await L.libRows(p))[0].nm;
    check(asked || s01 === "DEL ARCHIVO", "QW-S1 connect after opening a file: asked first, or the file kept", `asked=${asked} S01=${s01} send=${(await L.sendLabel(p)).text}`);
    await L.shot(p, "qa-set-file-offline-connected.png");
    await p.context().close();
  }
  // 2. opened on a connected unit: the maps question; Cancel keeps the unit's maps
  {
    const { p, dlg } = await L.editor(b, "/editor/?demo&fw=1.4.1", { wait: 1800 });
    const ped0 = (await L.demoState(p)).ped;
    dlg.next = false;
    await p.setInputFiles("#fOpen", f); await p.waitForTimeout(500);
    const q = (dlg.log.at(-1) || {}).msg || "";
    check(/pedal map/.test(q), "file on a connected unit: asked about the maps", q);
    check((await L.libRows(p))[0].nm === "DEL ARCHIVO" && (await p.textContent("#status")).startsWith("Connected"), "the file's songs shown, still connected");
    const s = await L.sendLabel(p);
    check(s.text === "Send 1 change(s)", "one change: S01 (the maps kept)", s.text);
    await p.click("#bSend"); await p.waitForTimeout(1500);
    const st = await L.demoState(p);
    check(st.songs[0].name === "DEL ARCHIVO" && JSON.stringify(st.ped) === JSON.stringify(ped0), "sent: S01 from the file, the unit's pedal map kept");
    // OK: the file's maps
    dlg.next = true;
    await p.setInputFiles("#fOpen", f); await p.waitForTimeout(500);
    await p.click("#bSend"); await p.waitForTimeout(1500);
    check((await L.demoState(p)).ped[0] === 0x80 + 60, "maps question OK: the file's pedal map sent");
    // a full backup in Open set file: said
    await L.tab(p, "backup");
    const [d2] = await Promise.all([p.waitForEvent("download"), p.click("main section:nth-of-type(2) button.primary")]);
    const fb = OUT + "/full.json"; await d2.saveAs(fb);
    await p.setInputFiles("#fOpen", fb); await p.waitForTimeout(500);
    check(/full backup/.test(await L.msg(p)), "a full backup in Open set file: said what it did", await L.msg(p));
    await p.context().close();
  }
  // 3. the blocks' names in a restore message (SMK-37 on 1.4.1: USER banks 52..68, NAMES 96)
  {
    const { p } = await L.editor(b, "/editor/?demo&fw=1.4.1&board=1", { wait: 1800 });
    await L.tab(p, "backup");
    const [d3] = await Promise.all([p.waitForEvent("download"), p.click("main section:nth-of-type(2) button.primary")]);
    const fb = OUT + "/smk.json"; await d3.saveAs(fb);
    // reconnected while on the Backup tab (the USER layout not read yet)
    await p.click("#bOff"); await p.waitForTimeout(300); await p.click("#bDemo"); await p.waitForTimeout(2000);
    await p.setInputFiles("main section:nth-of-type(3) input[type=file]", fb); await p.waitForTimeout(400);
    await p.locator("main section:nth-of-type(3) .picks input").nth(3).check();
    await p.click("main section:nth-of-type(3) .restore button.primary"); await p.waitForTimeout(4000);
    const m = await L.msg(p);
    check(/USER U01-U42\b/.test(m), "QW-S3 USER banks named by 42 (U01-U42) on 1.4.1", m.slice(0, 120));
    check(!/\bUSR(3[3-9]|[4-9]\d)\b/.test(m), "QW-S3 no sample slot \"USR33\".. / \"USR65\" in the message (they do not exist)", (m.match(/USR\d+/g) || []).join(","));
    await L.shot(p, "qa-set-restore-labels.png");
    await p.context().close();
  }
  await b.close();
  L.done("qa-set-files");
})().catch((e) => { console.error(e); process.exit(1); });
