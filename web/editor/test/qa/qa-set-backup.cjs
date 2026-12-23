// SPDX-License-Identifier: GPL-3.0-only
// QA: the Backup tab against the demo units (FM-1, FM-1 on 1.4.1, SMK-37): Back up to a file (what the file holds),
// Restore with the group boxes (only what is ticked is written; the question lists it; Cancel writes nothing), bad /
// foreign / truncated / tampered files (refused, nothing written, no page error) in the three file pickers, SHOW during a
// restore, a backup of one board restored on the other, "Move to another unit" (take, save as a file, open it on the
// other unit, send; the other unit's maps kept). Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-set-backup.cjs
const L = require("./qa-set-lib.cjs");
const { check, fs } = L;
const OUT = fs.mkdtempSync("/tmp/qa-set-bk-");
const sec = (n) => `main section:nth-of-type(${n})`;      // 1 move, 2 backup, 3 restore
const nameInput = (p) => p.locator("#song .grid").first().locator("label.f:nth-child(1) input");

async function backup(p, file) {
  await L.tab(p, "backup");
  const [dl] = await Promise.all([p.waitForEvent("download", { timeout: 15000 }), p.click(`${sec(2)} button.primary`)]);
  await dl.saveAs(file);
  await p.waitForTimeout(300);
  return { name: dl.suggestedFilename(), json: JSON.parse(fs.readFileSync(file, "utf8")) };
}
async function chooseRestore(p, file) { await L.tab(p, "backup"); await p.setInputFiles(`${sec(3)} input[type=file]`, file); await p.waitForTimeout(400); }
const picks = (p) => p.$$eval(`${sec(3)} .picks input`, (xs) => xs.map((x) => (x.checked ? "x" : "-") + (x.disabled ? "d" : "")));
async function rename(p, k, name) { await L.tab(p, "set"); await p.click(`#lists section:nth-child(2) ul.list li:nth-child(${k + 1})`); await nameInput(p).fill(name); await nameInput(p).press("Tab"); }
const crc32 = (buf) => { let c = -1; for (const b of buf) { c ^= b; for (let k = 0; k < 8; k++) c = (c >>> 1) ^ (c & 1 ? 0xEDB88320 : 0); } return ~c >>> 0; };

(async () => {
  const b = await L.launch();
  // ---------------------------------------------------------------- backup + restore on the FM-1 1.4.1 demo
  {
    const tag = "[FM-1 1.4.1 demo]";
    const { p, errs, dlg } = await L.editor(b, "/editor/?demo&fw=1.4.1", { wait: 1800 });
    const f1 = OUT + "/full.json";
    const { name, json } = await backup(p, f1);
    check(/^livenperf-backup-\d{4}-\d\d-\d\d\.json$/.test(name), `${tag} backup file name`, name);
    check(json.format === "livenperf-backup" && json.version === 2 && json.kind === "full", `${tag} file: format / version 2 / kind full`);
    const ok = json.objects.every((o) => { const d = Buffer.from(o.data, "base64"); return d.length === o.len && crc32(d) === o.crc; });
    check(ok, `${tag} every object's length and CRC-32 check`);
    const unitIds = await p.evaluate(() => [...globalThis.__lnpDemo.objs.keys()].sort((a, b) => a - b));
    const ids = json.objects.map((o) => o.id);
    check(!ids.includes(0) && !ids.includes(35) && ![2, 3, 4, 5].some((x) => ids.includes(x)), `${tag} no object 0, 35, 2-5 in the file`, ids.join(","));
    const m = await L.msg(p);
    check(m === `Backup saved: ${json.objects.length} memory blocks, ${Math.round(json.objects.reduce((s, o) => s + o.len, 0) / 1024)} KB.`, `${tag} message counts the file's blocks`, m);
    check(unitIds.filter((x) => [40, 41, 42, 51].includes(x)).every((x) => ids.includes(x)), `${tag} songs, setlist and pattern bank in the file`);

    // a change not sent: the backup asks first; Cancel = no file
    await rename(p, 0, "CAMBIADO");
    dlg.next = false;
    let got = false; p.once("download", () => { got = true; });
    await L.tab(p, "backup"); await p.click(`${sec(2)} button.primary`); await p.waitForTimeout(800);
    check(!got && /not sent/.test((dlg.log.at(-1) || {}).msg || ""), `${tag} backup with changes not sent: asked, Cancel = no file`, (dlg.log.at(-1) || {}).msg);
    dlg.next = true;
    await p.click("#bSend"); await p.waitForTimeout(1500);
    check((await L.demoState(p)).songs[0].name === "CAMBIADO", `${tag} the unit has the change`);

    // restore: the boxes
    await chooseRestore(p, f1);
    let pk = await picks(p);
    check(pk.join(" ") === "x x x -", `${tag} boxes: songs, sounds, samples ticked; settings not`, pk.join(" "));
    const info = await p.$eval(sec(3), (s) => s.querySelector(".restore p.note").textContent);
    check(info.includes("full.json") && info.includes(`${json.objects.length} memory blocks`), `${tag} the file's line: name and blocks`, info);
    // only songs
    await p.locator(`${sec(3)} .picks input`).nth(1).uncheck(); await p.locator(`${sec(3)} .picks input`).nth(2).uncheck();
    const w0 = (await L.demoState(p)).writes;
    dlg.next = false; await p.click(`${sec(3)} .restore button.primary`); await p.waitForTimeout(600);
    let q = (dlg.log.at(-1) || {}).msg || "";
    check(/^Replace on the FM-1: Songs and setlist/.test(q) && !/Sounds|Samples|settings/.test(q.split("?")[0]), `${tag} the question lists only the songs`, q);
    check((await L.demoState(p)).writes === w0, `${tag} Cancel: nothing written`);
    dlg.next = true; await p.click(`${sec(3)} .restore button.primary`); await p.waitForTimeout(2500);
    const st = await L.demoState(p);
    check(st.songs[0].name === "CONVERSION", `${tag} songs restored: S01 back to CONVERSION`, st.songs[0].name);
    const restoredMsg = await L.msg(p);
    check(/^Restored: /.test(restoredMsg) && !/USER|FM6|USR/.test(restoredMsg), `${tag} message lists only songs objects`, restoredMsg);
    await L.tab(p, "set");
    check((await L.libRows(p))[0].nm === "CONVERSION", `${tag} the editor shows what the unit has after the restore`);
    // no box ticked: Restore disabled
    await chooseRestore(p, f1);
    for (let i = 0; i < 3; i++) await p.locator(`${sec(3)} .picks input`).nth(i).uncheck();
    check(await p.$eval(`${sec(3)} .restore button.primary`, (x) => x.disabled), `${tag} nothing ticked: Restore disabled`);
    // SHOW during a restore: refused, said, nothing written
    await p.locator(`${sec(3)} .picks input`).nth(0).check();
    await rename(p, 1, "EN SHOW"); await p.click("#bSend"); await p.waitForTimeout(1200);
    await p.evaluate(() => { globalThis.__lnpDemo.show = true; });
    await L.tab(p, "backup");
    await p.click(`${sec(3)} .restore button.primary`); await p.waitForTimeout(2500);
    const sm = await L.msg(p);
    check(/SHOW/.test(sm) && (await L.demoState(p)).songs[1].name === "EN SHOW", `${tag} restore in SHOW: refused, said, nothing written`, sm);
    await L.shot(p, "qa-set-restore-show.png");
    await p.evaluate(() => { globalThis.__lnpDemo.show = false; });

    // bad files, in the three pickers
    const good = fs.readFileSync(f1, "utf8");
    const j = JSON.parse(good);
    const tamper = JSON.parse(good); tamper.objects.find((o) => o.id === 40).crc ^= 1;
    const lenBad = JSON.parse(good); lenBad.objects.find((o) => o.id === 41).len += 1;
    const b64Bad = JSON.parse(good); b64Bad.objects.find((o) => o.id === 41).data = "@@@@";
    const bads = {
      "not-json.json": "esto no es json", "empty.json": "", "object.json": "{}", "foreign.json": JSON.stringify({ format: "sloop-project", version: 1, objects: [] }),
      "truncated.json": good.slice(0, Math.floor(good.length / 2)), "crc.json": JSON.stringify(tamper), "len.json": JSON.stringify(lenBad), "b64.json": JSON.stringify(b64Bad),
      "array.json": "[1,2,3]", "null.json": "null", "objects-not-array.json": JSON.stringify({ ...j, objects: {} }), "version0.json": JSON.stringify({ ...j, version: 0 }),
    };
    await chooseRestore(p, f1);   // (a good one first: a bad one after it must not leave the good one's panel)
    const before = await L.demoState(p);
    for (const [fname, content] of Object.entries(bads)) {
      const f = OUT + "/" + fname; fs.writeFileSync(f, content);
      await chooseRestore(p, f);
      const panel = await p.locator(`${sec(3)} .restore`).count();
      check(/not a LIVEnPERF backup/.test(await L.msg(p)) && panel === 0, `${tag} Restore picker refuses ${fname}`, await L.msg(p) + " panel=" + panel);
      await L.tab(p, "set");
      await p.setInputFiles("#fOpen", f); await p.waitForTimeout(300);
      check(/not a LIVEnPERF backup/.test(await L.msg(p)), `${tag} Open set file refuses ${fname}`, await L.msg(p));
      check((await L.sendLabel(p)).disabled, `${tag} ${fname}: nothing to send afterwards`);
      await L.tab(p, "backup");
      await p.setInputFiles(`${sec(1)} input[type=file]`, f); await p.waitForTimeout(300);
      check(/not a LIVEnPERF backup/.test(await L.msg(p)) && !(await p.textContent(sec(1))).includes("From the"), `${tag} Move's Open a file refuses ${fname}`, await L.msg(p));
    }
    const after = await L.demoState(p);
    check(after.writes === before.writes, `${tag} bad files: nothing written`);
    // a set-only file (Save set file) in the Restore picker
    await L.tab(p, "set");
    const [dl2] = await Promise.all([p.waitForEvent("download"), p.click("#bSave")]);
    const f2 = OUT + "/set.json"; await dl2.saveAs(f2);
    await chooseRestore(p, f2);
    pk = await picks(p);
    const note = await p.textContent(`${sec(3)} .restore`);
    check(/set and the songs only/.test(note) && pk.join(" ") === "x -d -d -d", `${tag} a set file: only songs offered, said`, pk.join(" "));
    check(errs.length === 0, `${tag} no page / console errors`, errs.join(" | "));
    await p.context().close();
  }

  // ---------------------------------------------------------------- one board's backup on the other
  const pairs = [["/editor/?demo&fw=0.9", "/editor/?demo&fw=1.4.1", "FM-1 (old layout) -> FM-1 1.4.1"], ["/editor/?demo&fw=1.4.1", "/editor/?demo&fw=1.4.1&board=1", "FM-1 1.4.1 -> SMK-37"],
    ["/editor/?demo&fw=1.4.1&board=1", "/editor/?demo&fw=1.4.1", "SMK-37 -> FM-1 1.4.1"]];
  for (const [from, to, tag0] of pairs) {
    const tag = `[${tag0}]`;
    const A = await L.editor(b, from, { wait: 1800 });
    await rename(A.p, 4, "DESDE ORIGEN"); await A.p.click("#bSend"); await A.p.waitForTimeout(1500);
    // a set order of its own: the 5th first
    const f = OUT + `/x-${pairs.indexOf(pairs.find((x) => x[2] === tag0))}.json`;
    await backup(A.p, f);
    const sa = await L.demoState(A.p);
    await A.p.context().close();
    const B = await L.editor(b, to, { wait: 1800 });
    const pedB = (await L.demoState(B.p)).ped;
    await chooseRestore(B.p, f);
    await B.p.click(`${sec(3)} .restore button.primary`); await B.p.waitForTimeout(3500);
    const sb = await L.demoState(B.p), rm = await L.msg(B.p);
    check(/^Restored:/.test(rm), `${tag} restored`, rm);
    const names = (s) => s.songs.map((x) => (x ? x.name : "")).join("|");
    check(names(sb) === names(sa) && JSON.stringify(sb.set) === JSON.stringify(sa.set), `${tag} the same songs and set on the other unit`, names(sb));
    check(JSON.stringify(sb.ped) === JSON.stringify(sa.ped), `${tag} the pedal map comes from the file (a restore, not a move)`);
    await L.tab(B.p, "set");
    check((await L.libRows(B.p))[4].nm === "DESDE ORIGEN", `${tag} the screen shows it`);
    check(B.errs.length === 0, `${tag} no page / console errors`, B.errs.join(" | "));
    await B.p.context().close();
  }

  // ---------------------------------------------------------------- move: FM-1 -> file -> SMK-37
  {
    const tag = "[move FM-1 -> SMK-37]";
    const A = await L.editor(b, "/editor/?demo&fw=1.4.1", { wait: 1800 });
    await rename(A.p, 0, "MUDANZA");
    await L.tab(A.p, "pedals");
    await A.p.locator("main section:first-of-type table.ped tbody tr:nth-child(1) select").selectOption("note");
    await A.p.click("#bSend"); await A.p.waitForTimeout(1500);
    await L.tab(A.p, "backup");
    await A.p.click(`${sec(1)} button.primary`); await A.p.waitForTimeout(2500);
    const have = await A.p.textContent(sec(1));
    check(/Taken from the FM-1/.test(await L.msg(A.p)) && /16 songs/.test(have), `${tag} taken: 16 songs`, (await L.msg(A.p)) + " | " + have.slice(0, 200));
    const sendBtn = await A.p.locator(`${sec(1)} button.primary`).textContent();
    check(sendBtn === "3. Send to this FM-1", `${tag} while still on the FM-1 the button offers to send to this FM-1`, sendBtn);
    const [dl] = await Promise.all([A.p.waitForEvent("download"), A.p.click(`${sec(1)} button:has-text("Save as a file")`)]);
    const mf = OUT + "/move.json"; await dl.saveAs(mf);
    const mj = JSON.parse(fs.readFileSync(mf, "utf8"));
    check(mj.kind === "move" && !mj.objects.some((o) => [1, 10, 11, 96].includes(o.id)), `${tag} move file: no settings`, mj.objects.map((o) => o.id).join(","));
    const sa = await L.demoState(A.p);
    // Discard: the taken copy goes, nothing written
    const w = sa.writes;
    await A.p.click(`${sec(1)} button:has-text("Discard")`); await A.p.waitForTimeout(200);
    check(!(await A.p.textContent(sec(1))).includes("From the") && (await L.demoState(A.p)).writes === w, `${tag} Discard: back to step 1, nothing written`);
    await A.p.context().close();

    const B = await L.editor(b, "/editor/?demo&fw=1.4.1&board=1", { wait: 1800 });
    const pedB = (await L.demoState(B.p)).ped;
    await L.tab(B.p, "backup");
    await B.p.setInputFiles(`${sec(1)} input[type=file]`, mf); await B.p.waitForTimeout(400);
    check(/move\.json opened/.test(await L.msg(B.p)), `${tag} file opened`, await L.msg(B.p));
    const btn = await B.p.locator(`${sec(1)} button.primary`).textContent();
    check(btn === "3. Send to this SMK-37", `${tag} button names the SMK-37`, btn);
    B.dlg.next = false; await B.p.click(`${sec(1)} button.primary`); await B.p.waitForTimeout(800);
    const q = (B.dlg.log.at(-1) || {}).msg || "";
    check(/this SMK-37 with the FM-1's/.test(q) && /SMK-37's pedal map, MIDI remote map, channels and faders stay/.test(q), `${tag} the question: replace this SMK-37's ... with the FM-1's; its maps stay`, q);
    check((await L.demoState(B.p)).songs[0].name === "CONVERSION", `${tag} Cancel: nothing written`);
    B.dlg.next = true; await B.p.click(`${sec(1)} button.primary`); await B.p.waitForTimeout(3500);
    const sb = await L.demoState(B.p);
    check(/^Done: the SMK-37 has it/.test(await L.msg(B.p)), `${tag} done message`, await L.msg(B.p));
    check(sb.songs[0].name === "MUDANZA" && JSON.stringify(sb.set) === JSON.stringify(sa.set), `${tag} songs and set moved`);
    check(JSON.stringify(sb.ped) === JSON.stringify(pedB), `${tag} the SMK-37's pedal map kept (maps box not ticked)`, JSON.stringify(sb.ped));
    await L.shot(B.p, "qa-set-move-smk.png");
    check(B.errs.length === 0, `${tag} no page / console errors`, B.errs.join(" | "));
    await B.p.context().close();
  }
  await b.close();
  L.done("qa-set-backup");
})().catch((e) => { console.error(e); process.exit(1); });
