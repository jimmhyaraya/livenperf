// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0, case A6: a 2.0 backup (songs v5) onto a 1.4.x unit (demo ?demo&fw=1.4.1, songVer 4): the editor says
// what is lost and why (EN and ES), writes no song bank and nothing it should not, and writes the rest; Open set file of
// the same file; a mixed v4/v5 file onto 1.4.x (its v4 songs play there).
//   QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-format-to14.cjs
const Q = require("./qa-v20-format-lib.cjs");
const { L, C } = Q;

(async () => {
  const b = await L.launch();
  // the 2.0 backup (the demo 2.0 unit's own, all v5)
  const s20 = await Q.open(b, "/editor/?demo&fw=2.0");
  const { f: B20, file: F20 } = await Q.backup(s20.p, "bk20.json");
  L.check(B20.songVer === 5 && C.songsOf(Q.objOf(B20, 41)).some((r) => r[1] === 5), "the 2.0 backup says songVer 5, its songs v5");
  await s20.ctx.close();

  for (const lang of ["en", "es"]) {
    const T = `[${lang}]`;
    const { p, ctx, errs, dlg } = await Q.open(b, "/editor/?demo&fw=1.4.1", { lang });
    const { f: B14 } = await Q.backup(p, "bk14.json");
    L.check(B14.songVer === 4, `${T} the 1.4.1 demo unit says songVer 4`, B14.songVer);
    const raw0 = await Q.demoRaw(p);
    const card = await Q.chooseRestore(p, F20);
    console.log(`   ${T} card: ${card.replace(/\s+/g, " ").slice(0, 400)}`);
    const r = await Q.restore(p, dlg, F20);
    const q = (r.dialogs || []).join(" // ");
    console.log(`   ${T} question: ${q}`);
    console.log(`   ${T} result: ${r.msg}`);
    const raw1 = await Q.demoRaw(p);
    L.check(JSON.stringify(raw0.objs[41]) === JSON.stringify(raw1.objs[41]) && JSON.stringify(raw0.objs[42]) === JSON.stringify(raw1.objs[42]), `${T} no song bank written on the 1.4.1 unit (its v4 songs untouched)`);
    L.check(JSON.stringify(raw0.objs[40]) === JSON.stringify(raw1.objs[40]), `${T} the 1.4.1 unit's setlist untouched`);
    const said = lang === "es" ? /canciones/i.test(q) && /canciones/i.test(r.msg) : /songs/i.test(q) && /songs/i.test(r.msg);
    L.check(said, `${T} the question and the result say the songs (and setlist) are not written`, r.msg);
    L.check(!/1\.4\.1 (or later|o posterior)/.test(q + r.msg) && /2\.0/.test(q + r.msg), `${T} QW-V20-F11 the reason names firmware 2.0 (not "from 1.4.1 or later, this unit has an older one": this unit IS 1.4.1)`, (q.match(/[^.]*1\.4\.1[^.]*\./) || [""])[0]);
    L.check(/pedal|pedalera/i.test(q) && /MIDI/.test(q), `${T} the question warns that the setlist's pedals / MIDI channels / remote map are not written either`, q.slice(0, 200));
    // what the editor did write: everything else of the file as it is
    const { f: A } = await Q.backup(p, "after14.json");
    const same = [9, 50].filter((id) => Q.objOf(A, id) && Q.objOf(B20, id) && Q.objOf(A, id).equals(Q.objOf(B20, id)));
    L.check(same.length === 2, `${T} the rest of the file written (SYN kits, LIBRARY favourites equal the file's)`, same.join(","));
    const users = Object.keys(raw1.objs).length >= 0 && B20.objects.filter((o) => o.id >= 52 && o.id <= 64).every((o) => { const a = Q.objOf(A, o.id); return a && a.equals(Q.objOf(B20, o.id)); });
    L.check(users, `${T} the USER banks written as in the file (same layout on 1.4.1 and 2.0)`);
    L.check(!/USR3[3-9]/.test(r.msg), `${T} QW-V20-F13 the result names USER bank 64 as "USER U505-U546", not as a sample slot "USR33"`, (r.msg.match(/[^,]*USR3[3-9][^,]*/) || [""])[0]);
    // Open set file (the songs view) of the v5 file
    await p.locator("#fOpen").setInputFiles(F20); await p.waitForTimeout(1200);
    const om = await L.msg(p);
    console.log(`   ${T} open set file: ${om}`);
    L.check(/2\.0/.test(om) && !/1\.4\.1 (or later|o posterior)/.test(om), `${T} QW-V20-F11 Open set file of a 2.0 file on 1.4.1: the refusal names 2.0`, om);
    const pe = errs.filter((e) => !/Error: songsNewer/.test(e));   // (openFile logs the refusal it shows: console.error by design)
    L.check(pe.length === 0, `${T} no page errors`, pe.join(" | "));
    await ctx.close();
  }

  // a mixed file: bank 41 = the 1.4.1 unit's v4 songs 1-5 + v5 songs 6-14; bank 42 v5 (first record v4 -> "a v4 file")
  {
    const { p, ctx, errs, dlg } = await Q.open(b, "/editor/?demo&fw=1.4.1");
    const { f: B14 } = await Q.backup(p, "bk14.json");
    const mix = Q.clone(B20), S = C.songsOf(Buffer.from(Q.objOf(B20, 41))), V4 = C.songsOf(Q.objOf(B14, 41));
    for (let i = 0; i < 5; i++) V4[i].copy(S[i]);
    for (let i = 0; i < 5; i++) { S[i].fill(0, 12, 24); S[i].write(`MIXV4 ${i + 1}`, 12, "ascii"); }
    Q.setObj(mix, 41, Buffer.concat(S));
    const raw0 = await Q.demoRaw(p);
    const r = await Q.restore(p, dlg, Q.writeTmp("mixed.json", mix));
    console.log(`   mixed onto 1.4.1: question: ${(r.dialogs || []).join(" // ")}`);
    console.log(`   mixed onto 1.4.1: result: ${r.msg}`);
    const raw1 = await Q.demoRaw(p);
    const b41 = Buffer.from(raw1.objs[41]), Z = C.songsOf(b41);
    const v5on14 = Z.filter((x) => x[0] === 0xA6 && x[1] === 5).length;
    const v4kept = Z.slice(0, 5).filter((x) => x[1] === 4 && /^MIXV4/.test(C.v4(x).name)).length;
    console.log(`   (1.4.1 bank 41 after: ${Z.map((x) => x[1]).join("")}; refusal ${raw1.refusal})`);
    L.check(v5on14 === 0, "mixed onto 1.4.1: no v5 record written into the 1.4.x bank", `${v5on14} v5 records`);
    const clear = /2\.0/.test(r.msg) || /v5/.test(r.msg);
    L.check(v4kept === 5 || clear, "QW-V20-F12 mixed onto 1.4.1: its v4 songs written, or a clear refusal naming the 2.0 songs (not a bare 'refused')", `${v4kept} v4 songs written; msg: ${r.msg}`);
    L.check(JSON.stringify(raw0.objs[40]) === JSON.stringify(raw1.objs[40]) || v4kept === 5, "mixed onto 1.4.1: the setlist not written when its songs were not", "setlist changed");
    L.check(errs.length === 0, "mixed: no page errors", errs.join(" | "));
    await ctx.close();
  }
  await b.close(); L.done("qa-v20-format-to14");
})();
