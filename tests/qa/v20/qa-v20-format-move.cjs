// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0, case A7: "Move to another unit" (Backup tab card) with v5 songs between an FM-1 2.0 (?demo&fw=2.0) and an
// SMK-37 2.0 (?demo&fw=2.0&board=1), through the move file (Take -> Save -> Open on the other unit -> Send). Checked at BK
// level (each unit's backup file decoded): songs byte for byte, the setlist's parts, the destination's maps kept, USER
// banks; an SMK song pointing at USER U600 (an FM-1 has 546) -> the question says so and the song record is kept; the
// card's summary against the file.
//   QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-format-move.cjs
const Q = require("./qa-v20-format-lib.cjs");
const { L, C } = Q;
const FM1 = "/editor/?demo&fw=2.0", SMK = "/editor/?demo&fw=2.0&board=1";
const SO = { scn: [40, 3496], ugr: [3496, 3752], ped: [3752, 3772], rmt: [3772, 3828], fad: [3828, 3840] };
const part = (b, [a, z]) => (b && b.length >= z ? b.subarray(a, z) : Buffer.alloc(0));

async function take(b, url, before = null) {
  const s = await Q.open(b, url);
  if (before) await before(s);
  await L.tab(s.p, "backup");
  const { f: B } = await Q.backup(s.p, "src.json");
  await L.tab(s.p, "backup");
  await s.p.click(`${Q.sec(1)} button.primary`); await L.waitWork(s.p, 60000); await s.p.waitForTimeout(300);
  const tm = await L.msg(s.p);
  const have = await s.p.$eval(Q.sec(1), (x) => x.innerText);
  const [dl] = await Promise.all([s.p.waitForEvent("download"), s.p.locator(`${Q.sec(1)} button`, { hasText: /Save|Guardar/ }).first().click()]);
  const file = L.tmpFile("move.json", ""); await dl.saveAs(file);
  return { ...s, B, file, mvf: Q.loadJson(file), takeMsg: tm, have };
}
async function send(b, url, file, before = null) {
  const s = await Q.open(b, url);
  if (before) await before(s);
  const { f: D0 } = await Q.backup(s.p, "dst0.json");
  await L.tab(s.p, "backup");
  await s.p.setInputFiles(`${Q.sec(1)} input[type=file]`, file); await s.p.waitForTimeout(600);
  const have = await s.p.$eval(Q.sec(1), (x) => x.innerText);
  const n0 = s.dlg.log.length;
  await s.p.click(`${Q.sec(1)} button.primary`); await L.waitWork(s.p, 120000); await s.p.waitForTimeout(400);
  const q = s.dlg.log.slice(n0).map((d) => d.msg).join(" // ");
  const msg = await L.msg(s.p);
  const { f: D1 } = await Q.backup(s.p, "dst1.json");
  return { ...s, D0, D1, have, q, msg };
}

(async () => {
  const b = await L.launch();
  // ------------------------------------------------------------ FM-1 -> SMK-37
  const src = await take(b, FM1);
  const nSongs = [41, 42].reduce((n, id) => n + C.songsOf(Q.objOf(src.B, id)).filter(C.isSong).length, 0);
  L.check(/^\S/.test(src.takeMsg), "FM-1: Take everything", src.takeMsg);
  L.check(new RegExp(`\\b${nSongs} songs`).test(src.have), `the card's summary says ${nSongs} songs (as the data)`, src.have.replace(/\s+/g, " ").slice(0, 160));
  await src.ctx.close();
  const dst = await send(b, SMK, src.file);
  console.log(`   (FM-1 -> SMK question: ${dst.q.replace(/\s+/g, " ")})`);
  console.log(`   (FM-1 -> SMK result: ${dst.msg})`);
  L.check(/Done|Listo|Hecho/.test(dst.msg) && !/Refused|rechaz/i.test(dst.msg), "FM-1 -> SMK: sent", dst.msg);
  const sb = [41, 42].every((id) => Q.objOf(dst.D1, id).equals(Q.objOf(src.B, id)));
  L.check(sb, "FM-1 -> SMK: both v5 song banks arrive byte for byte");
  L.check(part(Q.objOf(dst.D1, 40), SO.scn).equals(part(Q.objOf(src.B, 40), SO.scn)), "FM-1 -> SMK: the setlist's parts (part 1: groove, colour, first sound) as the FM-1's");
  for (const k of ["ped", "rmt", "fad"]) L.check(part(Q.objOf(dst.D1, 40), SO[k]).equals(part(Q.objOf(dst.D0, 40), SO[k])), `FM-1 -> SMK: the SMK's own ${k} map kept (maps not ticked)`);
  const ub = src.B.objects.filter((o) => o.id >= 52 && o.id < 69 && o.len).map((o) => o.id);
  L.check(ub.every((id) => Q.objOf(dst.D1, id).equals(Q.objOf(src.B, id))), `FM-1 -> SMK: the FM-1's USER banks (${ub[0]}..${ub[ub.length - 1]}) arrive`);
  const extra = dst.D0.objects.filter((o) => o.id > ub[ub.length - 1] && o.id < 69).map((o) => o.id);
  L.check(extra.every((id) => Q.objOf(dst.D1, id).equals(Q.objOf(dst.D0, id))), `FM-1 -> SMK: the SMK's USER banks beyond the FM-1's (${extra.join(",")}) left as they were`);
  const bad = []; [41, 42].forEach((id) => C.songsOf(Q.objOf(dst.D1, id)).forEach((r) => { if (C.isSong(r)) bad.push(...Q.check5(r).map((w) => `${C.v5(r).name}: ${w}`)); }));
  L.check(bad.length === 0, "FM-1 -> SMK: the songs pass the contract's checks on the SMK", bad.join(" | "));
  L.check(dst.errs.length === 0, "FM-1 -> SMK: no page errors", dst.errs.join(" | "));
  await dst.ctx.close();

  // ------------------------------------------------------------ SMK-37 -> FM-1 with a song on USER U600
  const prep = async (s) => {
    const { f: B } = await Q.backup(s.p, "smk0.json");
    const f = Q.clone(B), b41 = Buffer.from(Q.objOf(B, 41)), S = C.songsOf(b41);
    const o = 24 + 9 * 7; S[0][o] = 1; S[0][o + 1] = 600 & 255; S[0][o + 2] = 0x80 | (600 >> 8); S[0][o + 3] = 100; S[0][o + 4] = 0; S[0][o + 5] = 0; S[0][o + 6] = 0;   // place 10: USER U600 (slot+1 = 600)
    Q.setObj(f, 41, Buffer.concat(S));
    const last = Buffer.from(Q.objOf(B, 68)), r = last.subarray(4 + 41 * 90, 4 + 42 * 90);   // the SMK demo's last USER (U714)
    const u = Buffer.from(Q.objOf(B, 66)); r.copy(u, 4 + 11 * 90); Q.setObj(f, 66, u);        // into U600 (bank 66, slot 11)
    const rr = await Q.restore(s.p, s.dlg, Q.writeTmp("smk-u600.json", f));
    L.check(/^Restored:/.test(rr.msg) && !/Refused/.test(rr.msg), "SMK: a song with USER U600 on place 10 and the sound U600 restored", rr.msg);
  };
  const s2 = await take(b, SMK, prep);
  const r600 = C.v5(C.songsOf(Q.objOf(s2.B, 41))[0]).pl[9];
  L.check(r600.user === 600, "SMK backup: song 1 place 10 = USER 600", JSON.stringify(r600));
  await s2.ctx.close();
  const d2 = await send(b, FM1, s2.file);
  console.log(`   (SMK -> FM-1 question: ${d2.q.replace(/\s+/g, " ")})`);
  console.log(`   (SMK -> FM-1 result: ${d2.msg})`);
  L.check(/U600|U547/.test(d2.q) && /silent|silencio|mud/i.test(d2.q), "SMK -> FM-1: the question says USER sounds past U546 (U600 incl.) do not fit and songs pointing at them go silent", d2.q.slice(0, 300));
  const z = C.songsOf(Q.objOf(d2.D1, 41))[0];
  L.check(z.equals(C.songsOf(Q.objOf(s2.B, 41))[0]), "SMK -> FM-1: the song record kept byte for byte (its U600 reference too)");
  L.check([41, 42].every((id) => Q.objOf(d2.D1, id).equals(Q.objOf(s2.B, id))), "SMK -> FM-1: both song banks arrive byte for byte");
  for (const k of ["ped", "rmt"]) L.check(part(Q.objOf(d2.D1, 40), SO[k]).equals(part(Q.objOf(d2.D0, 40), SO[k])), `SMK -> FM-1: the FM-1's own ${k} map kept`);
  L.check(Q.objOf(d2.D1, 40).length === Q.objOf(d2.D0, 40).length, "SMK -> FM-1: the setlist object keeps the FM-1's length (no SMK faders added)", `${Q.objOf(d2.D0, 40).length} -> ${Q.objOf(d2.D1, 40).length}`);
  L.check(!/USR3[3-9]/.test(d2.msg), "QW-V20-F13 SMK -> FM-1: the result names no USER bank as a sample slot (USR33..USR37)", (d2.msg.match(/USR3[3-9][^.]*/) || [""])[0]);
  L.check(d2.errs.length === 0, "SMK -> FM-1: no page errors", d2.errs.join(" | "));
  // the card's summary of a move file that mixes v4 and v5 (first song v4): how many songs does it say?
  const mf = Q.clone(s2.mvf), fix = Q.loadJson(Q.FIX27), S = C.songsOf(Buffer.from(Q.objOf(mf, 41)));
  C.songsOf(Q.objOf(fix, 41))[0].copy(S[0]); Q.setObj(mf, 41, Buffer.concat(S));
  const nm = [41, 42].reduce((n, id) => n + C.songsOf(Q.objOf(mf, id)).filter(C.isSong).length, 0);
  await L.tab(d2.p, "backup");
  const dis = d2.p.locator(`${Q.sec(1)} button`, { hasText: /Discard|Descartar|Forget|Olvidar/ });
  if (await dis.count()) await dis.first().click();
  await d2.p.setInputFiles(`${Q.sec(1)} input[type=file]`, Q.writeTmp("move-mixed.json", mf)); await d2.p.waitForTimeout(600);
  await L.shot(d2.p, "qa-v20-format-move-mixed-1song.png");
  const hv = (await d2.p.$eval(Q.sec(1), (x) => x.innerText)).replace(/\s+/g, " ");
  L.check(new RegExp(`\\b${nm} (songs|canciones)`).test(hv), `QW-V20-F9 a move file whose bank 41 starts with a v4 song: the card counts its ${nm} songs`, (hv.match(/From[^.]*\./) || [hv.slice(-200)])[0]);
  await d2.ctx.close();
  await b.close(); L.done("qa-v20-format-move");
})();
