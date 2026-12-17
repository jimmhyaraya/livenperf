// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0, cases A1 / A2: a 1.4.x (song v4) backup restored by the editor onto a 2.0 unit (demo ?demo&fw=2.0, INFO
// songVer 5), read back as the editor's own backup file and decoded with songcodec.cjs (independent of format.js).
// Files: the 27-song fixture, the reference v4 backups (emu 1.4.2, emu 2.0-dev, 27 varied) and a crafted v4 file that
// exercises the contract v2 rules the fixture does not (drums as 1.4.x plays them: level/pan/mute of the drum place
// over dp[]; the kit the place names; two drum places; part-1 LINKs -> mutual LAYER; no drums -> defaults; empty song;
// a high USER slot). Per song: v4 or v5 after the restore, every field, and the screen against the data.
//   QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-format-restore.cjs
const Q = require("./qa-v20-format-lib.cjs");
const { L, C } = Q;
const P = (n) => 32 + n * 7;
const P_AT_DEF = 2085;

// the crafted v4 file (from the 27-song fixture): the songs of bank 41 changed, part 1 of two songs linked
function crafted() {
  const f = Q.loadJson(Q.FIX27), b = Q.objOf(f, 41), s = Q.objOf(f, 40), S = C.songsOf(b);
  const nm = (r, t) => { r.fill(0, 12, 24); r.write(t, 12, "ascii"); };
  // 0: drums on place 1; the place says level 60, pan -20, muted; dp says 100 / 0 / not muted (1.4.x plays the place's)
  nm(S[0], "DRUM OVR"); S[0][P(0) + 5] = 60; S[0][P(0) + 6] = (-20) & 255; S[0][P(0)] |= 0x80;
  // 1: drums on place 2 with the place's "own" level / pan (0xFF / -128): dp's values stay
  nm(S[1], "DRUM OWN"); S[1][P(1) + 5] = 0xFF; S[1][P(1) + 6] = 0x80;
  // 2: the drum place names kit 9, dkit says 5 (1.4.x lnp_c_unpack: s->p[P_E0] = the place's preset)
  nm(S[2], "KIT DIFF"); S[2][P(2) + 2] = 9;
  // 3: two drum places (3 and 6): both empty in v5, the kit of the record
  nm(S[3], "TWO DRUMS"); S[3].fill(0, P(5), P(5) + 7); S[3][P(5)] = 2; S[3][P(5) + 2] = 3; S[3][P(5) + 5] = 90;
  // 4: part 1 T1 + T2 LINKed (dry bits 3, 4) on places 1 and 2 -> a mutual LAYER
  nm(S[4], "LINK 2");
  // 5: T1 + T2 + T3 LINKed -> at most 2 places layered, mutual
  nm(S[5], "LINK 3");
  // 7: no drums (already): defaults expected (kit, level 104, P_AT default)
  nm(S[7], "NO DRUMS");
  // 8: an empty song: no place, no drums
  nm(S[8], "EMPTY SONG"); S[8].fill(0, 24, 274); S[8][31] = 0xFF;
  // 9: a USER sound in slot 700 on place 13 (an SMK-37 has 714)
  nm(S[9], "USER 700"); S[9].fill(0, P(12), P(12) + 7); S[9][P(12)] = 1; S[9][P(12) + 3] = 700 & 255; S[9][P(12) + 4] = 700 >> 8; S[9][P(12) + 5] = 0xFF; S[9][P(12) + 6] = 0x80;
  const nb = Buffer.concat(S); Q.setObj(f, 41, nb);
  const p4 = Q.part1(s, 4).p, p5 = Q.part1(s, 5).p;
  s[p4 + 1] = 0; s[p4 + 2] = 1; s[p4 + 3] = 2; s[p4 + 8] = 0x18;
  s[p5 + 1] = 0; s[p5 + 2] = 1; s[p5 + 3] = 2; s[p5 + 8] = 0x38;
  Q.setObj(f, 40, s);
  return f;
}

async function restoreAndRead(b, file, label) {
  const { p, errs, dlg } = await Q.open(b, "/editor/?demo&fw=2.0");
  const r = await Q.restore(p, dlg, file);
  L.check(/^Restored:/.test(r.msg) && /S01-S14/.test(r.msg) && /S15-S27/.test(r.msg), `${label}: restore on 2.0 writes both song banks`, r.msg);
  const { f } = await Q.backup(p, "after.json");
  L.check(f.songVer === 5, `${label}: the 2.0 demo unit's backup says songVer 5`, f.songVer);
  return { p, errs, dlg, back: f };
}

(async () => {
  const b = await L.launch();
  // ---------------------------------------------------------------- A1: every reference v4 file, field by field
  const files = [[Q.FIX27, "fixture-27"], [Q.REF + "respaldo-v4-emu142-completo.json", "emu142"], [Q.REF + "respaldo-v4-emu20-completo.json", "emu20"], [Q.REF + "respaldo-v4-27-canciones-variado.json", "27-variado"]];
  for (const [file, label] of files) {
    const fix = Q.loadJson(file);
    const { p, errs, back } = await restoreAndRead(b, file, label);
    let n = 0, n4 = 0, n5 = 0; const bad = [], badChk = [];
    for (const id of [41, 42]) {
      const A = C.songsOf(Q.objOf(fix, id)), Z = C.songsOf(Q.objOf(back, id));
      for (let i = 0; i < C.PER; i++) {
        if (!C.isSong(A[i])) { if (C.isSong(Z[i])) bad.push(`${id}/${i}: an empty slot came back as a song`); continue; }
        n++;
        if (Z[i][1] === 4) { n4++; if (!A[i].equals(Z[i])) bad.push(`${C.v4(A[i]).name}: v4 bytes changed`); }
        else if (Z[i][1] === 5) { n5++; bad.push(...C.sameV4V5(A[i], Z[i])); badChk.push(...Q.check5(Z[i]).map((w) => `${C.v5(Z[i]).name}: ${w}`)); }
        else bad.push(`${C.v4(A[i]).name}: ver ${Z[i][1]}`);
      }
    }
    console.log(`   (${label}: ${n} songs; after the restore ${n4} v4, ${n5} v5)`);
    L.check(n5 === 0, `${label}: QW-V20-F1 a v4 backup BK_PUT onto 2.0 stays v4 (contract v2: v5 only when saved on the unit; never-saved songs still play on 1.4.x)`, `${n5} of ${n} songs written as v5 by the editor`);
    L.check(bad.length === 0, `${label}: every song kept, every field (header, 16 places, refs, level/pan/mute, patterns, MODE PAT arps, drums kit + 64)`, bad.slice(0, 12).join(" | "));
    L.check(badChk.length === 0, `${label}: every v5 record passes the contract's checks`, badChk.slice(0, 8).join(" | "));
    const s0 = Q.objOf(fix, 40), s1 = Q.objOf(back, 40);
    L.check(s0 && s1 && s0.subarray(40, 3496).equals(s1.subarray(40, 3496)), `${label}: the setlist's parts (incl. part 1: groove, colour, snd[0]) kept byte for byte`);
    L.check(errs.length === 0, `${label}: no page errors`, errs.join(" | "));
    await p.context().close();
  }

  // ---------------------------------------------------------------- A2 + the contract v2 rules on a crafted file
  const cf = crafted(), cfile = Q.writeTmp("v4-crafted.json", cf);
  const { p, errs, back } = await restoreAndRead(b, cfile, "crafted");
  const A = C.songsOf(Q.objOf(cf, 41)), Z = C.songsOf(Q.objOf(back, 41));
  const v = (i) => (Z[i][1] === 5 ? C.v5(Z[i]) : null);
  // 0 DRUM OVR
  let x = v(0);
  L.check(x && !x.pl[0].kind, "A2 drums on place 1: the place leaves the list (empty in v5)", x && JSON.stringify(x.pl[0]));
  L.check(x && x.dp[0] === 60 && x.dp[39] === -20 && x.dp[40] === 1, "QW-V20-F2 DRUM OVR: drums converted as 1.4.x plays them (level 60, pan -20, muted from the drum place, contract v2 I1)", x && `dp level ${x.dp[0]} pan ${x.dp[39]} mute ${x.dp[40]} (dp[] copied raw: 100 / 0 / 0)`);
  // 1 DRUM OWN
  x = v(1);
  L.check(x && x.dp[0] === 100 && x.dp[39] === 0, "DRUM OWN: place level/pan 'own' -> dp's values kept", x && `${x.dp[0]} / ${x.dp[39]}`);
  // 2 KIT DIFF
  x = v(2);
  L.check(x && x.dkit === 9, "QW-V20-F3 KIT DIFF: the kit 1.4.x plays (the drum place's kit 9, lnp_c_unpack) is the v5 kit", x && `dkit ${x.dkit} (record dkit 5)`);
  // 3 TWO DRUMS
  x = v(3);
  L.check(x && !x.pl[3].kind && !x.pl[5].kind && x.dkit === 5, "A2 two v4 drum places: both empty in v5, the record's kit", x && `p4 ${x.pl[3].kind} p6 ${x.pl[5].kind} kit ${x.dkit}`);
  // 4 / 5 LINK
  x = v(4);
  L.check(x && x.pl[0].layer === 1 && x.pl[1].layer === 0, "QW-V20-F4 LINK 2: part 1's T1+T2 LINK -> places 1 and 2 mutual LAYER (contract v2)", x && `layers ${x.pl.map((q) => (q.layer == null ? "-" : q.layer + 1)).join(",")}`);
  x = v(5);
  const nl = x ? x.pl.filter((q) => q.layer != null).length : -1;
  L.check(x && nl === 2 && Q.check5(Z[5]).length === 0, "QW-V20-F4 LINK 3: T1+T2+T3 LINKed -> exactly 2 places layered, mutual", x && `${nl} places layered`);
  // 7 NO DRUMS
  x = v(7);
  const at = x ? (x.dathi << 8) | (x.dp[63] & 255) : -1;
  console.log(`   (NO DRUMS: dkit ${x && x.dkit}, level ${x && x.dp[0]}, P_AT ${at})`);
  L.check(x && x.dp[0] === 104, "A2 no drums: the drums' level is the default 104", x && x.dp[0]);
  L.check(at === P_AT_DEF, "QW-V20-F5 no drums: P_AT is its default (2085, as format.js P_AT_DEF / the unit's songPack), not 0", `P_AT ${at}`);
  // 8 EMPTY SONG
  x = v(8);
  L.check(x && x.name === "EMPTY SONG" && x.pl.every((q) => !q.kind), "A2 an empty song (no places, no drums) stays a song with no sounds", x && x.name);
  // 9 USER 700
  x = v(9);
  L.check(x && x.pl[12].kind === 1 && x.pl[12].user === 700 && x.pl[12].level === 255 && x.pl[12].pan === -128, "USER slot 700 on place 13 kept (own level / pan)", x && JSON.stringify(x.pl[12]));
  // the rest of the crafted bank: what sameV4V5 says, minus the rules tested above
  const rest = [];
  for (const i of [6, 10, 11, 12, 13]) rest.push(...C.sameV4V5(A[i], Z[i]));
  L.check(rest.length === 0, "the untouched songs of the crafted bank kept", rest.slice(0, 6).join(" | "));

  // ---------------------------------------------------------------- the screen against the data (Songs tab)
  await L.tab(p, "set");
  const lib = await L.libRows(p);
  const openSong = async (k) => { await p.locator("#lists section:nth-child(2) ul.list li").nth(k).click(); await p.waitForTimeout(500); };
  const shown = async () => p.evaluate(() => {
    const rows = [...document.querySelectorAll("#sounds table.s5 tbody tr:not(.under)")];
    const d = document.querySelector("#drums5"); const inp = d ? [...d.querySelectorAll("input,select")] : [];
    return { h2: (document.querySelector("#sounds h2") || {}).textContent || "", n: rows.length,
      rows: rows.map((r) => ({ name: r.querySelector("td:nth-child(2) b").textContent, lv: r.querySelector("td:nth-child(4) input").value, pan: r.querySelector("td:nth-child(5) input").value, mute: r.querySelector("td:nth-child(6) input").checked, pat: r.querySelector("td:nth-child(7) select").value, layer: r.querySelector("td:nth-child(8) select").value, mpat: r.querySelector("td:nth-child(9) input").checked })),
      drums: inp.map((e) => (e.type === "checkbox" ? e.checked : e.tagName === "SELECT" ? e.options[e.selectedIndex] && e.options[e.selectedIndex].text : e.value)) };
  });
  const scr = [];
  for (let k = 0; k < 10; k++) {
    if (!lib[k] || lib[k].empty) { scr.push(`song ${k + 1} missing in the list`); continue; }
    await openSong(k);
    const s = await shown(), d = C.v5(Z[k]);
    const on = d.pl.map((q, n) => [q, n]).filter(([q]) => q.kind);
    if (s.n !== on.length) scr.push(`${d.name}: ${s.n} rows, data ${on.length}`);
    on.forEach(([q, n], i) => {
      const r = s.rows[i]; if (!r) return;
      const lv = q.level === 255 ? "" : String(q.level), pn = q.pan === -128 ? "" : String(q.pan);
      if (r.lv !== lv || r.pan !== pn || r.mute !== q.mute || +r.pat !== q.pattern || +r.layer !== (q.layer == null ? 0 : q.layer + 1) || r.mpat !== q.pat) scr.push(`${d.name} place ${n + 1}: screen ${JSON.stringify(r)} data lv ${lv} pan ${pn} mute ${q.mute} pat ${q.pattern} layer ${q.layer} mpat ${q.pat}`);
    });
    if (k === 0) console.log(`   (DRUM OVR drums card: ${JSON.stringify(s.drums)})`);
    if (k === 7) {
      console.log(`   (NO DRUMS drums card: ${JSON.stringify(s.drums)})`);
      L.check(/\b1\b/.test(String(s.drums[0])) && !/\b2\b/.test(String(s.drums[0])), "QW-V20-F6 no drums: the drums card shows the factory kit 1 (contract: 'no drums: factory kit 1')", `kit shown "${s.drums[0]}", record dkit ${d.dkit} (the card shows dkit + 1)`);
    }
    if (+s.drums[1] !== d.dp[0] || +s.drums[2] !== d.dp[39] || s.drums[3] !== !!d.dp[40]) scr.push(`${d.name}: drums card level/pan/mute ${s.drums.slice(1, 4)} data ${d.dp[0]}/${d.dp[39]}/${d.dp[40]}`);
  }
  L.check(scr.length === 0, "screen = data: every place's level/pan/mute/pattern/layer/MODE PAT and the drums card, songs 1-10", scr.slice(0, 6).join(" | "));
  await L.shot(p, "qa-v20-format-restore-crafted.png");
  L.check(errs.length === 0, "crafted: no page errors", errs.join(" | "));
  await b.close(); L.done("qa-v20-format-restore");
})();
