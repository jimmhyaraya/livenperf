// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0 (final battery): the 1.4.x reference backups + the fixture on the OTHER demo units: ?demo&fw=2.0&board=1
// (SMK-37 2.0) and ?demo&fw=1.4.1 (FM-1 1.4.1, songVer 4). Restore, read back byte for byte (v4 stays v4), then one edit
// (BPM + 1 on 3 songs: drums on a place, no drums, MODE PAT) and Send: on the SMK 2.0 the edited songs become v5 = conv4 +
// BPM and pass the CHECKS; on 1.4.1 they stay v4 (only the BPM bytes change). Send -> Read -> backup stable.
//   QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-format-demo-boards.cjs
const Q = require("./qa-v20-format-lib.cjs");
const { L, C } = Q;
const note = (s) => console.log("#    " + s);
const vers = (f, id) => C.songsOf(Q.objOf(f, id)).map((r) => (r[0] === 0xA6 ? r[1] : "-")).join("");
// (sample objects 32-34: bytes 480..511, the padding between header and data, are never sent by the editor: QW-V20-F17,
// counted apart; USER banks listed empty (len 0) in a file: the editor leaves the unit's USER sounds as they are (backup.js
// usersFor, by design since 1.0), so they are not compared)
function objDiff(a, z, ids, { pad = false } = {}) {
  const out = [];
  for (const id of ids) {
    const x = Q.objOf(a, id), y = Q.objOf(z, id); if (!x) continue;
    if (id >= 52 && id <= 68 && !x.length) continue;
    if (!y) { out.push(`${id} missing`); continue; }
    if (x.equals(y)) continue;
    if (!pad && id >= 32 && id <= 34 && x.length === y.length) { let only = true; for (let i = 0; i < x.length; i++) if (x[i] !== y[i] && (i < 480 || i >= 512)) { only = false; break; } if (only) continue; }
    out.push(`${id} differs (${x.length} -> ${y.length})`);
  }
  return out;
}
// what a 1.4.x unit stores of a v4 record (lnp_c_pack / format.js songPack4): places 8-16 are references only, without
// mute / level / pan (0xFF / -128). The fixture is hand-made with a mix on them, so Send on 1.4.x normalises it.
function norm4(r) { const c = Buffer.from(r); if (!C.isSong(c)) return c; for (let n = 7; n < 16; n++) { const q = 32 + n * 7; if ((c[q] & 3) === 1) { c[q] &= 3; c[q + 5] = 0xFF; c[q + 6] = 0x80; } } return c; }
(async () => {
  const b = await L.launch();
  const files = [[Q.FIX27, "fixture-27"], [Q.REF + "respaldo-v4-emu142-completo.json", "emu142"], [Q.REF + "respaldo-v4-emu20-completo.json", "emu20"], [Q.REF + "respaldo-v4-27-canciones-variado.json", "27-variado"]];
  for (const [url, U] of [["/editor/?demo&fw=2.0&board=1", "SMK 2.0"], ["/editor/?demo&fw=1.4.1", "FM-1 1.4.1"]]) {
    for (const [file, label] of files) {
      const T = `[demo ${U}] ${label}`;
      const { p, ctx, errs, dlg } = await Q.open(b, url, { viewport: { width: 1400, height: 1600 } });
      const fx = Q.loadJson(file);
      for (let i = 0; i < 40 && await p.$eval("#bRead", (x) => x.disabled); i++) await p.waitForTimeout(250);
      await p.waitForTimeout(1000);
      let r; try { r = await Q.restore(p, dlg, file); } catch (e) { await p.waitForTimeout(2000); r = await Q.restore(p, dlg, file); }
      L.check(/^Restored:/.test(r.msg) && !/Refused/.test(r.msg), `${T}: restored`, r.msg);
      const { f: B } = await Q.backup(p, "b.json");
      note(`${T}: songVer ${B.songVer}; 41 ${vers(B, 41)} 42 ${vers(B, 42)}`);
      const d = objDiff(fx, B, [40, 41, 42]);
      L.check(!d.length, `${T}: song banks + setlist read back byte for byte (v4 stays v4)`, d.join(" | "));
      const rest = objDiff(fx, B, fx.objects.map((o) => o.id).filter((id) => ![1, 96, 40, 41, 42].includes(id) && !(U === "SMK 2.0" && id >= 33 && id <= 34)));
      L.check(!rest.length, `${T}: the other restored objects byte for byte`, rest.join(" | "));
      if (label === "fixture-27") {
        // one edit per song type: song 1 (drums on a place), song 8 (no drums: fixture V4 08 D-?), song 7 (MODE PAT)
        const A = C.songsOf(Q.objOf(fx, 41)), so = Q.objOf(fx, 40);
        const ks = [0, 6, A.findIndex((x) => C.isSong(x) && C.v4(x).drum >= 16)].filter((k) => k >= 0);
        await L.tab(p, "set");
        const bpmIn = () => p.locator("label", { hasText: /^BPM/ }).locator("input[type=number]").first();
        const bpm1 = {};
        for (const k of ks) { await p.locator("#lists section:nth-child(2) ul.list li").nth(k).click(); await p.waitForTimeout(300); const v0 = +(await bpmIn().inputValue()); bpm1[k] = v0 + 1; await bpmIn().fill(String(v0 + 1)); await bpmIn().press("Tab"); await p.waitForTimeout(120); }
        await p.locator("#bSend").click(); await L.waitWork(p, 60000); await p.waitForTimeout(500);
        const sm = await L.msg(p);
        L.check(/sent/i.test(sm) && !/refus/i.test(sm), `${T}: Send of ${ks.length} edited v4 songs (${ks.map((k) => k + 1).join(",")}) accepted`, sm);
        const { f: B1 } = await Q.backup(p, "b1.json");
        const Z = C.songsOf(Q.objOf(B1, 41));
        for (const k of ks) {
          const nm = C.v4(A[k]).name;
          if (U === "FM-1 1.4.1") {
            const n4 = norm4(A[k]), diff = []; for (let i = 0; i < 274; i++) if (n4[i] !== Z[k][i] && i !== 8 && i !== 9) diff.push(i);
            L.check(Z[k][1] === 4 && !diff.length && C.v4(Z[k]).bpm === bpm1[k], `${T}: ${nm} edited on 1.4.1 stays v4, only the BPM changed (places 8-16 as 1.4.x stores them)`, `ver ${Z[k][1]}, bytes ${diff.slice(0, 8).join(",")}`);
          } else {
            const e = Q.conv4(A[k], Q.part1(so, k)), dd = Z[k][1] === 5 ? Q.diff5(e, C.v5(Z[k]), { bpm: bpm1[k] }) : [`ver ${Z[k][1]}`];
            const fid = C.v4(A[k]).drum >= 16 ? " QW-V20-F5/F6" : "";
            L.check(!dd.length, `${T}: ${nm} edited on the SMK 2.0 -> v5 = conv4 + BPM${fid}`, dd.slice(0, 4).join(" | "));
            L.check(Z[k][1] !== 5 || !Q.check5(Z[k], 714).length, `${T}: ${nm} passes the CHECKS`, Q.check5(Z[k], 714).join(" | "));
          }
        }
        const oth = []; A.forEach((x, i) => { if (!ks.includes(i) && !x.equals(Z[i])) oth.push(i + 1); });
        if (U === "FM-1 1.4.1") {
          const o2 = []; A.forEach((x, i) => { if (!ks.includes(i) && !norm4(x).equals(Z[i])) o2.push(i + 1); });
          note(`${T}: songs not edited re-sent by Send on 1.4.x: ${oth.length} changed vs the file, all of them only on places 8-16's mix (lnp_c_pack) : ${!o2.length}`);
          L.check(!o2.length && Z.every((z) => !C.isSong(z) || z[1] === 4), `${T}: the songs not edited stay v4, equal to the file as 1.4.x stores it (places 8-16 references only)`, o2.join(","));
        } else L.check(!oth.length && Q.objOf(B1, 42).equals(Q.objOf(fx, 42)), `${T}: the songs not edited stay the file's v4 records byte for byte`, oth.join(","));
        await p.locator("#bRead").click(); await L.waitWork(p, 60000); await p.waitForTimeout(500);
        const { f: B2 } = await Q.backup(p, "b2.json");
        const st = objDiff(B1, B2, B1.objects.map((o) => o.id));
        L.check(!st.length, `${T}: Send -> Read -> backup stable (every object)`, st.join(" | "));
      }
      L.check(!errs.length, `${T}: no page errors`, errs.join(" | "));
      await ctx.close();
    }
  }
  // the demo units themselves: fw=2.0 (FM-1, SMK) and 1.4.1 start, read, their own data passes the checks / is v4
  for (const [url, U, ver] of [["/editor/?demo&fw=2.0", "FM-1 2.0", 5], ["/editor/?demo&fw=2.0&board=1", "SMK 2.0", 5], ["/editor/?demo&fw=1.4.1", "FM-1 1.4.1", 4], ["/editor/?demo&fw=1.4.1&board=1", "SMK 1.4.1", 4]]) {
    for (const lang of ["en", "es"]) {
      const T = `[demo ${U} ${lang}]`;
      const { p, ctx, errs } = await Q.open(b, url, { lang });
      const m = await L.msg(p);
      const { f: B } = await Q.backup(p, "own.json");
      const recs = [41, 42].flatMap((id) => C.songsOf(Q.objOf(B, id))).filter(C.isSong);
      const bad = recs.filter((r) => r[1] !== ver).length, chk = ver === 5 ? recs.flatMap((r) => Q.check5(r).map((w) => `${C.v5(r).name}: ${w}`)) : [];
      note(`${T}: ${m} | songVer ${B.songVer}; ${recs.length} songs, versions 41 ${vers(B, 41)} 42 ${vers(B, 42)}`);
      L.check(B.songVer === ver && !bad && recs.length > 0, `${T}: the demo unit says songVer ${ver} and its ${recs.length} songs are v${ver}`, `${bad} songs of another version`);
      if (ver === 5) L.check(!chk.length, `${T}: its v5 songs pass the contract's CHECKS`, chk.slice(0, 4).join(" | "));
      L.check(!errs.length, `${T}: no page errors`, errs.join(" | "));
      await ctx.close();
    }
  }
  await b.close(); L.done("qa-v20-format-demo-boards");
})();
