// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0, case A8: invalid backup files onto a 2.0 unit (demo ?demo&fw=2.0): a truncated v5 bank (consistent len and
// CRC, and inconsistent), a truncated JSON, a bad CRC, an unknown record version (6) and an unknown file version, a v5
// record that breaks the contract's checks, a factory engine the unit lacks (contract: NOT refused), a mixed v4/v5 file.
// Each: a clear refusal (EN / ES) and nothing written (the demo unit's write counter and its song banks / setlist), or,
// where the contract allows the file, everything kept.
//   QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-format-invalid.cjs
const Q = require("./qa-v20-format-lib.cjs");
const { L, C } = Q;
const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);

(async () => {
  const b = await L.launch();
  const s0 = await Q.open(b, "/editor/?demo&fw=2.0");
  const { f: B } = await Q.backup(s0.p, "base.json");
  await s0.ctx.close();
  const b41 = Q.objOf(B, 41);
  const mk = (name, fn) => { const f = Q.clone(B); fn(f); return [name, Q.writeTmp(name + ".json", typeof f === "string" ? f : f)]; };
  const S = () => C.songsOf(Buffer.from(b41));
  const cases = [
    // [name, file, expect: "badFile" (refused when chosen) | "refuse" (refused, nothing written) | "accept", finding]
    [...mk("truncated-consistent", (f) => Q.setObj(f, 41, b41.subarray(0, 3000))), "refuse", "QW-V20-F14"],
    [...mk("truncated-len", (f) => { Q.setObj(f, 41, b41.subarray(0, 3000)); f.objects.find((o) => o.id === 41).len = 3836; }), "badFile", ""],
    ["truncated-json", Q.writeTmp("truncated-json.json", JSON.stringify(B).slice(0, 40000)), "badFile", ""],
    [...mk("bad-crc", (f) => Q.setObj(f, 41, b41, { badCrc: true })), "badFile", ""],
    [...mk("record-ver6", (f) => { const s = S(); s[0][1] = 6; Q.setObj(f, 41, Buffer.concat(s)); }), "refuse", "QW-V20-F15"],
    [...mk("file-version-99", (f) => { f.version = 99; }), "badFile", "QW-V20-F15"],
    [...mk("v5-pattern-25", (f) => { const s = S(); s[1][24 + 5] = 25; Q.setObj(f, 41, Buffer.concat(s)); }), "refuse", "QW-V20-F15"],
    [...mk("v5-layer-not-mutual", (f) => { const s = S(); s[2][24 + 6] = 2; Q.setObj(f, 41, Buffer.concat(s)); }), "refuse", "QW-V20-F15"],
    [...mk("v5-arp-twice", (f) => { const s = S(); s[3].set([1, 15, 0, 0, 0, 0, 0, 0, 0], 136); s[3].set([1, 15, 0, 0, 0, 0, 0, 0, 0], 145); s[3][24] |= 64; Q.setObj(f, 41, Buffer.concat(s)); }), "refuse", "QW-V20-F15"],
    // (contract v2 section 6 CHECKS the demo unit must apply like a 2.0 does: refused, nothing of bank 41 written)
    [...mk("v5-f-bit2", (f) => { const s = S(); s[5][24] |= 4; Q.setObj(f, 41, Buffer.concat(s)); }), "unitRefuse", "QW-V20-F16"],
    [...mk("v5-layer-self", (f) => { const s = S(); s[6][24 + 6] = 1; Q.setObj(f, 41, Buffer.concat(s)); }), "unitRefuse", "QW-V20-F16"],
    [...mk("v5-arp-on-empty", (f) => { const s = S(); let e = 15; while (e > 0 && (s[7][24 + e * 7] & 3)) e--; s[7].set([e + 1, 15, 0, 0, 0, 0, 0, 0, 0], 136 + 6 * 9); Q.setObj(f, 41, Buffer.concat(s)); }), "unitRefuse", "QW-V20-F16"],
    [...mk("v5-user-beyond", (f) => { const s = S(); const o = 24; s[8][o] = 1; s[8][o + 1] = 900 & 255; s[8][o + 2] = 0x80 | (900 >> 8); Q.setObj(f, 41, Buffer.concat(s)); }), "unitRefuse", "QW-V20-F16"],
    [...mk("v5-engine-beyond", (f) => { const s = S(); s[4][24 + 1] = 3; s[4][24 + 2] = 40; Q.setObj(f, 41, Buffer.concat(s)); }), "accept", "QW-V20-F16"],
    [...mk("mixed-banks-41v4-42v5", (f) => { const fx = Q.loadJson(Q.FIX27); Q.setObj(f, 41, Q.objOf(fx, 41)); }), "accept", ""],
  ];
  for (const lang of ["en", "es"]) {
    const T = `[${lang}]`;
    for (const [name, file, expect, fid] of cases) {
      if (lang === "es" && !["truncated-consistent", "bad-crc", "record-ver6", "v5-pattern-25"].includes(name)) continue;
      const { p, ctx, errs, dlg } = await Q.open(b, "/editor/?demo&fw=2.0", { lang });
      const r0 = await Q.demoRaw(p);
      const card = await Q.chooseRestore(p, file);
      const btn = await p.$(`${Q.sec(3)} .restore button.primary`);
      let msg = await L.msg(p), q = "";
      if (btn) { const n0 = dlg.log.length; dlg.next = true; await btn.click(); await L.waitWork(p, 60000); await p.waitForTimeout(300); msg = await L.msg(p); q = dlg.log.slice(n0).map((d) => d.msg).join(" // "); }
      const r1 = await Q.demoRaw(p);
      if (name === "truncated-consistent" && lang === "es") { await L.tab(p, "set"); await L.shot(p, "qa-v20-format-truncado-borra-S01-S14.png"); }
      const kept = same(r0.objs, r1.objs);
      const tag = `${T} ${name}${fid ? " " + fid : ""}`;
      console.log(`   ${T} ${name}: ${btn ? "restored -> " : "chosen -> "}${msg.replace(/^(Restored|Restaurado): .*?(S01-S14|USR1)/, "$1: …$2")}${r1.refusal && r1.refusal !== r0.refusal ? "  (unit refused: " + r1.refusal + ")" : ""}`);
      if (expect === "badFile") {
        L.check(!btn && (lang === "es" ? /No es un respaldo|dañado/ : /not a LIVEnPERF backup|damaged/).test(msg), `${tag}: refused when chosen, with a clear text`, msg.slice(-170));
        L.check(r1.writes === r0.writes, `${tag}: nothing written`);
      } else if (expect === "refuse") {
        L.check(kept, `${tag}: the unit's songs and setlist untouched`, kept ? "" : `writes ${r0.writes}->${r1.writes}`);
        const clear = lang === "es" ? /(versi|dañad|inválid|no es v[45]|2\.0)/i : /(version|damaged|invalid|truncat|2\.0)/i;
        L.check(clear.test(msg) || !btn, `${tag}: the message says why (damaged / unknown version / invalid), not only "Refused by the FM-1"`, msg.slice(-170));
      } else if (expect === "unitRefuse") {
        L.check(JSON.stringify(r0.objs[41]) === JSON.stringify(r1.objs[41]), `${tag}: the unit refuses the record (contract v2 CHECKS), bank 41 untouched`, r1.refusal ? "" : "accepted by the demo unit (mock.js check5 does not apply this check)");
      } else {
        L.check(/^(Restored|Restaurado):/.test(msg) && !/Refused|Rechaz/i.test(msg), `${tag}: accepted (contract: allowed)`, msg.slice(-170) + (r1.refusal ? " (unit refused: " + r1.refusal + ")" : ""));
        if (name.startsWith("mixed")) {
          const { f: A } = await Q.backup(p, "a.json"), fx = Q.loadJson(Q.FIX27);
          const d = []; C.songsOf(Q.objOf(fx, 41)).forEach((r, i) => { const z = C.songsOf(Q.objOf(A, 41))[i]; if (C.isSong(r)) d.push(...(z[1] === 4 ? (z.equals(r) ? [] : ["v4 changed"]) : C.sameV4V5(r, z))); });
          L.check(d.length === 0 && Q.objOf(A, 42).equals(Q.objOf(B, 42)), `${tag}: bank 41 (v4) and bank 42 (v5) both kept`, d.slice(0, 4).join(" | "));
        }
      }
      L.check(errs.filter((e) => !/badFile/.test(e)).length === 0, `${tag}: no page errors`, errs.join(" | "));
      await ctx.close();
    }
  }
  // Open set file (no unit connected) of a file whose bank 41 starts with a v4 song and holds v5 songs after it
  {
    const { p, ctx, errs } = await Q.open(b, "/editor/");
    const f = Q.clone(B), s = S(), fx = C.songsOf(Q.objOf(Q.loadJson(Q.FIX27), 41));
    fx[0].copy(s[0]); Q.setObj(f, 41, Buffer.concat(s));
    const want = [41, 42].reduce((n, id) => n + C.songsOf(Q.objOf(f, id)).filter(C.isSong).length, 0);
    await p.locator("#fOpen").setInputFiles(Q.writeTmp("open-mixed.json", f)); await p.waitForTimeout(1200);
    await L.tab(p, "set");
    const rows = await L.libRows(p);
    const shown = rows.filter((r) => !r.empty).length;
    L.check(shown === want, `QW-V20-F9 Open set file (no unit) of a bank starting with a v4 song: all ${want} songs listed`, `${shown} listed: ${rows.filter((r) => !r.empty).map((r) => r.nm).join(", ")}`);
    L.check(errs.length === 0, "open mixed: no page errors", errs.join(" | "));
    await ctx.close();
  }
  await b.close(); L.done("qa-v20-format-invalid");
})();
