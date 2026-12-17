// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0, case A1/A2/A5: a 1.4.x backup (song v4) restored through the editor onto an emulator; its song banks read
// back (the editor's backup = BK_GET of every object) and compared, song by song, with an independent decoder:
//   on a 1.4.x emulator: the same bytes (the fixture is valid).
//   on 2.0 (contract v2): a v4 BK_PUT is NOT converted, every record comes back v4 byte for byte; a record that is v5
//   (saved on the unit) must keep everything (songcodec.cjs sameV4V5). A bank may mix v4 and v5 records.
//   QA_EMU=/emu-2.0/ NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-convert.cjs [FIXTURE.json]
const L = require("../../../web/editor/test/qa/qa-set-lib.cjs");
const C = require("./songcodec.cjs");
const fs = require("node:fs");
const FIX = process.argv[2] || require("node:path").join(__dirname, "fixture-v4-27.json");
const EMU = process.env.QA_EMU || null, T = EMU ? `[emu ${EMU}]` : "[emu /emu/]";
const sec = (n) => `main section:nth-of-type(${n})`;
(async () => {
  const b = await L.launch();
  const { p, ctx, errs, dlg } = await L.editor(b, "/editor/", { wait: 500 });
  await L.withEmu(p, ctx, { emuPath: EMU });
  await L.tab(p, "backup");
  await p.setInputFiles(`${sec(3)} input[type=file]`, FIX); await p.waitForTimeout(500);
  dlg.next = true; await p.click(`${sec(3)} .restore button.primary`); await L.waitWork(p, 180000);
  const rm = await L.msg(p);
  L.check(/^Restored:/.test(rm), `${T} the v4 backup restored`, rm);
  const [dl] = await Promise.all([p.waitForEvent("download", { timeout: 90000 }), p.click(`${sec(2)} button.primary`)]);
  const out = L.tmpFile("v20-after.json", ""); await dl.saveAs(out); await L.waitWork(p);
  const back = JSON.parse(fs.readFileSync(out, "utf8")), fix = JSON.parse(fs.readFileSync(FIX, "utf8"));
  L.check(true, `${T} the unit says songVer ${back.songVer}`);
  let n = 0, n5 = 0, bad = [];
  for (const id of [41, 42]) {
    const a = Buffer.from(fix.objects.find((o) => o.id === id).data, "base64"), o = back.objects.find((x) => x.id === id);
    if (!o) { bad.push(`bank ${id} missing`); continue; }
    const z = Buffer.from(o.data, "base64"), A = C.songsOf(a), Z = C.songsOf(z);
    for (let i = 0; i < C.PER; i++) {
      if (!C.isSong(A[i])) continue; n++;
      if (Z[i][1] === 4) { if (!A[i].equals(Z[i])) bad.push(`${C.v4(A[i]).name}: v4 bytes changed`); }
      else if (Z[i][1] === 5) { n5++; bad.push(...C.sameV4V5(A[i], Z[i])); }
      else bad.push(`${C.v4(A[i]).name}: song ver ${Z[i][1]} / used ${Z[i][0]}`);
    }
  }
  L.check(n5 === 0, `${T} no song converted on BK_PUT (contract v2: v5 only after SAVE on the unit)`, `${n5} v5`);
  L.check(n === 27, `${T} 27 songs in the fixture`, n);
  L.check(bad.length === 0, `${T} every song kept (v4 -> ${back.songVer}): ${bad.length} difference(s)`, bad.slice(0, 20));
  L.check(errs.length === 0, `${T} no page errors`, errs);
  await b.close(); L.done("qa-v20-convert");
})();
