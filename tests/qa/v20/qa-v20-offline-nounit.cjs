// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0 without a unit, case N: the plain editor page (/editor/, no ?demo, no USB unit, no emulator), EN and ES.
//   N1 every tab: what it shows, which buttons work, which say plainly that they need a unit (and none dead or erroring)
//   N2 a set file (made by the 2.0 demo) opened with no unit: shown, edited (name, BPM), Save file -> the change is in the
//      file, the file opens again; Save file with nothing opened
//   N3 a backup file / a "move" file opened with no unit: the Restore / Send buttons are off and say why
//   N4 the header's Demo button on this page: which unit it simulates (the 2.0 one only with ?demo&fw=2.0)
// Run: QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-offline-nounit.cjs
const O = require("./qa-v20-offline-lib.cjs");
const { check, info } = O;

(async () => {
  const b = await O.L.launch();
  // a 2.0 set file and a 2.0 backup / move file, made by the editor itself on the 2.0 demo
  const d = await O.open(b, "/editor/?demo&fw=2.0");
  const setF = await O.download(d, () => d.click("#bSave"));
  const bk = await O.backup(d);
  await O.tab(d, "backup");
  await d.locator(`${O.sec(1)} button`, { hasText: O.RX.take }).click(); await d.waitForTimeout(3000);
  const mv = await O.download(d, () => d.locator(`${O.sec(1)} button`, { hasText: O.RX.mvSave }).click());
  check(setF && bk && mv, "inputs: a set file, a backup and a move file made on the 2.0 demo");
  await d.ctx.close();

  for (const lang of ["en", "es"]) {
    const T = (s) => `[/editor/ no unit ${lang.toUpperCase()}] ${s}`;
    const p = await O.open(b, "/editor/", { lang });
    // ---------------------------------------------------------------- N1
    const st = await p.$eval("#status", (e) => e.textContent);
    check(/Not connected|Sin conexi|No conectado/.test(st), T(`status says not connected ("${st}")`));
    const hdr = await p.$$eval("header button, header label.btn", (a) => a.map((e) => ({ t: e.textContent.trim(), dis: e.disabled || false, tip: e.title })));
    info(T("header: " + hdr.map((x) => `${x.t}${x.dis ? " (off)" : ""}`).join(" | ")));
    const ver = await p.$eval("header .ver", (e) => e.textContent.trim());
    check(!/0\.25/.test(ver), T(`the header's version label names the 2.0 editor ("${ver}")`), "QW-V20-V26", ver);
    check(hdr.find((x) => x.t.match(/Read|Leer/)).dis && hdr.find((x) => x.t.match(/Send|Enviar/)).dis, T("Read / Send are off with no unit"));
    const needs = {};
    for (const t of ["set", "sounds", "pedals", "device", "grooves", "patterns", "users", "backup", "community", "help"]) {
      await O.tab(p, t, t === "community" ? 1500 : 700);
      const txt = await p.$eval("main", (m) => m.innerText.trim());
      const btns = await p.$$eval("main button, main label.btn", (a) => a.filter((e) => e.offsetParent).map((e) => (e.disabled ? "(off)" : "") + (e.textContent.trim() || e.title).slice(0, 30)));
      const say = (txt.match(/[^\n.]*(Connect|Conecta)[^\n.]*\./g) || []);
      needs[t] = say;
      info(T(`tab ${t}: ${txt.length} chars; buttons: ${[...new Set(btns)].slice(0, 8).join(" | ") || "none"}${btns.length > 8 ? " …" : ""}; says: ${say.join(" / ") || "—"}`));
      check(txt.length > 20, T(`tab ${t} shows something`), "", txt.slice(0, 60));
    }
    check(p.errs.length === 0, T("every tab browsed: no page / console errors"), "QW-V20-F25", p.errs.slice(0, 3));
    if (p.net.length) info(T(`console errors from the community (unreachable here, as offline): ${p.net.length}, e.g. "${p.net[0]}"`));
    // tabs that need a unit must say so; Patterns must speak of patterns
    for (const t of ["sounds", "device", "patterns", "users", "backup"]) check(needs[t].length > 0, T(`tab ${t} says it needs a unit`), "QW-V20-V22", needs[t]);
    check(needs.patterns.every((s) => !/user sounds|sonidos de usuario|sonidos USER/i.test(s)), T(`Patterns tab with no unit speaks of patterns, not of USER sounds ("${needs.patterns.join(" ")}")`), "QW-V20-V22", needs.patterns);
    await O.tab(p, "pedals", 500);
    const ptx = (await p.$eval("main", (m) => m.innerText.trim())).replace(/\s+/g, " ");
    info(T(`pedals with no unit: "${ptx.slice(0, 200)}"`));
    check(!/older|anterior|antiguo/i.test(ptx), T("Pedals tab with no unit does not say the unit's firmware is older"), "QW-V20-V22", ptx.match(/[^.]*(older|anterior|antiguo)[^.]*\./i) && ptx.match(/[^.]*(older|anterior|antiguo)[^.]*\./i)[0]);
    // the "no dead buttons" sweep on every tab
    for (const t of ["set", "sounds", "pedals", "device", "grooves", "patterns", "users", "backup", "community", "help"]) {
      const r = await O.sweep(p, t, { max: 12 });
      const dead = r.filter((x) => x.alive === false && !(t === "grooves" && /^(Clear|Borrar|Limpiar)$/.test(x.text)));
      if (r.some((x) => x.alive === false && !dead.includes(x))) info(T(`${t}: Clear on an empty groove does nothing (boundary)`));
      if (r.some((x) => x.alive === null)) info(T(`${t}: not clicked: ${r.filter((x) => x.alive === null).map((x) => x.text + " (" + x.what + ")").join(", ")}`));
      check(dead.length === 0, T(`tab ${t}: every enabled button does something (${r.length} tried)`), "QW-V20-V23", dead.map((x) => `${x.text}: ${x.what}`));
    }
    // header Save file with nothing opened
    const s0 = await O.download(p, () => p.click("#bSave"), 8000);
    const j0 = s0 && O.parseJson(s0.buf);
    info(T(`Save file with no unit and no file: ${s0 ? `${s0.name}, ${s0.buf.length} B, format ${j0 && j0.format}, objects ${j0 && j0.objects.map((o) => o.id + ":" + o.len).join(",")}` : "no download"}`));
    check(!s0 || (j0 && O.objsBad(j0).length === 0), T("Save file with nothing opened: no download, or a valid file"), "QW-V20-F25");
    // ---------------------------------------------------------------- N2
    await p.setInputFiles("#fOpen", setF.file); await p.waitForTimeout(1500);
    const m1 = await O.msg(p); await O.tab(p, "set");
    const n1 = await p.$$eval("#lists ol li .nm", (a) => a.map((e) => e.textContent.trim()));
    check(n1.length === 16 && n1[0] === "CONVERSION", T(`the 2.0 set file opens with no unit: "${m1}", ${n1.length} songs in the set`), "QW-V20-F25", n1.slice(0, 3));
    await p.locator("#lists ol li").first().click(); await p.waitForTimeout(400);
    const vs = await p.$$eval("#song input, #song select, #song button", (a) => a.map((e) => e.tagName + (e.disabled ? "(off)" : "")).join(","));
    info(T("song view with no unit: " + vs.slice(0, 200)));
    const hasPlaces = await p.locator("#sounds table.s5 tbody tr").count();
    check(hasPlaces > 0, T(`the song's 2.0 list of sounds is shown with no unit (${hasPlaces} rows)`), "QW-V20-F25");
    await p.fill("#song input[type=text]", "SIN EQUIPO"); await p.press("#song input[type=text]", "Tab");
    const bpm = p.locator("#song input[type=number]").first(); await bpm.fill("141"); await bpm.press("Tab"); await p.waitForTimeout(300);
    // a place's level, if it can be edited offline
    const lv = p.locator("#sounds table.s5 tbody tr:not(.under)").first().locator("td").nth(3).locator("input");
    const lvOk = (await lv.count()) && !(await lv.isDisabled());
    if (lvOk) { await lv.fill("66"); await lv.press("Tab"); }
    const sv = await O.download(p, () => p.click("#bSave"), 8000);
    const sj = sv && O.parseJson(sv.buf);
    let song = null;
    if (sj) { const b41 = O.Q.objOf(sj, 41); song = b41 && O.C.v5(O.C.songsOf(b41)[0]); }
    check(sj && O.objsBad(sj).length === 0 && song && song.name === "SIN EQUIPO" && song.bpm === 141 && (!lvOk || song.pl[0].level === 66),
      T(`edited with no unit + Save file: the file has S01 "${song && song.name}" BPM ${song && song.bpm}${lvOk ? ` place 1 level ${song && song.pl[0].level}` : ""} (v${song && song.ver}), CRC right`), "QW-V20-F25", song && { name: song.name, bpm: song.bpm, lv: song.pl[0].level });
    const same = sj && ["40", "42"].every((id) => O.Q.objOf(sj, +id).equals(O.Q.objOf(setF ? O.parseJson(setF.buf) : sj, +id)));
    check(same, T("the rest of the set file (setlist 40, bank 42) saved as it came"), "QW-V20-F25");
    const q = await O.open(b, "/editor/", { lang });
    await q.setInputFiles("#fOpen", sv.file); await q.waitForTimeout(1200); await O.tab(q, "set");
    check((await q.$$eval("#lists ol li .nm", (a) => a.map((e) => e.textContent.trim())))[0] === "SIN EQUIPO", T("the file saved with no unit opens again (S01 SIN EQUIPO)"), "QW-V20-F25");
    await q.ctx.close();
    check(p.errs.length === 0, T("N2: no page / console errors"), "QW-V20-F25", p.errs.slice(0, 3));
    // ---------------------------------------------------------------- N3
    await O.tab(p, "backup");
    await p.setInputFiles(`${O.sec(3)} input[type=file]`, bk.file); await p.waitForTimeout(600);
    const card = await p.$eval(O.sec(3), (s) => s.innerText);
    const rb = p.locator(`${O.sec(3)} .restore button.primary`);
    check(await rb.isDisabled() && /Connect|Conecta/.test(card), T("a backup file opens with no unit: its groups listed, Restore off, says to connect a unit"), "QW-V20-F25", card.slice(0, 200));
    info(T("restore card with no unit: " + card.replace(/\s+/g, " ").slice(0, 400)));
    await p.setInputFiles(`${O.sec(1)} input[type=file]`, mv.file); await p.waitForTimeout(600);
    const mc = await p.$eval(O.sec(1), (s) => s.innerText);
    const sendB = p.locator(`${O.sec(1)} button.primary`);
    check(await sendB.isDisabled() && /Connect|Conecta/.test(mc), T(`a move file opens with no unit: card shown, Send off ("${(await sendB.textContent()).trim()}"), says to connect`), "QW-V20-F25", mc.slice(0, 200));
    const ms = await O.download(p, () => p.locator(`${O.sec(1)} button`, { hasText: O.RX.mvSave }).click(), 8000);
    const mj = ms && O.parseJson(ms.buf);
    check(mj && mj.kind === "move" && O.objsBad(mj).length === 0 && JSON.stringify(mj.objects) === JSON.stringify(O.parseJson(mv.buf).objects), T("the opened move file can be saved again with no unit, same objects"), "QW-V20-F25");
    check(p.errs.length === 0, T("N3: no page / console errors"), "QW-V20-F25", p.errs.slice(0, 3));
    // ---------------------------------------------------------------- N4
    await p.click("#bDemo"); await p.waitForTimeout(2500);
    const dm = await O.msg(p), dst = await p.$eval("#status", (e) => e.textContent);
    const info0 = await p.evaluate(() => { const d = globalThis.__lnpDemo; return d ? { banks: [...d.objs.keys()].filter((id) => id >= 41 && id <= 49).map((id) => id + ":" + d.objs.get(id).length).join(","), has97: d.objs.has(97), users: [...d.objs.keys()].filter((id) => id >= 52).length } : null; });
    await O.tab(p, "set"); await p.locator("#lists ol li").first().click(); await p.waitForTimeout(400);
    const is20 = await p.locator("#sounds table.s5").count() > 0;
    info(T(`Demo button on /editor/: "${dst}" "${dm}"; song banks ${info0 && info0.banks}; VELO ${info0 && info0.has97}; USER banks ${info0 && info0.users}; 2.0 song view ${is20}`));
    check(is20, T("the header's Demo button (on /editor/ without ?demo&fw=2.0) shows a 2.0 unit"), "QW-V20-V24", `old-firmware demo: banks ${info0 && info0.banks}, no VELO, ${info0 && info0.users} USER banks`);
    await O.shot(p, `offline-demo-button-${lang}.png`);
    check(p.errs.length === 0, T("N4: no page / console errors"), "QW-V20-F25", p.errs.slice(0, 3));
    await p.ctx.close();
  }
  await b.close();
  O.done("qa-v20-offline-nounit");
})();
