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
  // (contract v2 / b95e001: a v4 bank received by BK_PUT stays v4 on the unit; the v4 -> v5 conversion happens only
  // (a) on the editor's screen for a v4 song and (b) in the record the editor sends after a v4 song is edited. So:
  // 1) after the restore every crafted record is still the v4 record of the file, byte for byte; 2) the screen of
  // songs 1-10 = conv4() (lib: the contract's rules, independent of format.js); 3) viewing them marks nothing;
  // 4) BPM + 1 on songs 1-10, Send: each of those is now a v5 record = conv4() + the new BPM, passing the checks;
  // songs 11-14 and bank 42, not edited, still the v4 bytes of the file.)
  const cf = crafted(), cfile = Q.writeTmp("v4-crafted.json", cf);
  const { p, errs, back } = await restoreAndRead(b, cfile, "crafted");
  const A = C.songsOf(Q.objOf(cf, 41)), Z = C.songsOf(Q.objOf(back, 41)), so = Q.objOf(cf, 40);
  const E = A.map((r, k) => (C.isSong(r) ? Q.conv4(r, Q.part1(so, k)) : null));
  const kept4 = [];
  for (const id of [41, 42]) C.songsOf(Q.objOf(cf, id)).forEach((r, i) => { const z = C.songsOf(Q.objOf(back, id))[i]; if (!r.equals(z)) kept4.push(`${id}/${i + 1} ${C.isSong(r) ? C.v4(r).name : "empty"}: ver ${r[1]} -> ${z[1]}${z[1] === r[1] ? " (bytes changed)" : ""}`); });
  L.check(kept4.length === 0, "crafted: QW-V20-F1 every record kept as the file's v4 record, byte for byte (BK_PUT of a v4 bank: stays v4)", kept4.slice(0, 6).join(" | "));
  L.check(Q.objOf(cf, 40).equals(Q.objOf(back, 40)), "crafted: the setlist (part 1 LINK bits included) kept byte for byte");

  // ---------------------------------------------------------------- (a) the screen of a v4 song = the contract's conversion
  await L.tab(p, "set");
  const lib = await L.libRows(p);
  const openSong = async (k) => { await p.locator("#lists section:nth-child(2) ul.list li").nth(k).click(); await p.waitForTimeout(500); };
  const shown = async () => p.evaluate(() => {
    const rows = [...document.querySelectorAll("#sounds table.s5 tbody tr:not(.under)")];
    const d = document.querySelector("#drums5"); const inp = d ? [...d.querySelectorAll("input,select")] : [];
    const ks = d && d.querySelector("select");
    return { n: rows.length, rows: rows.map((r) => ({ place: +r.dataset.place, name: r.querySelector("td:nth-child(2) b").textContent, lv: r.querySelector("td:nth-child(4) input").value, pan: r.querySelector("td:nth-child(5) input").value, mute: r.querySelector("td:nth-child(6) input").checked, pat: r.querySelector("td:nth-child(7) select").value, layer: r.querySelector("td:nth-child(8) select").value, mpat: r.querySelector("td:nth-child(9) input").checked })),
      kitVal: ks ? ks.value : null, drums: inp.map((e) => (e.type === "checkbox" ? e.checked : e.tagName === "SELECT" ? e.options[e.selectedIndex] && e.options[e.selectedIndex].text : e.value)) };
  });
  const scr = {}, fail = (k, w) => (scr[k] = scr[k] || []).push(w);
  for (let k = 0; k < 10; k++) {
    if (!lib[k] || lib[k].empty) { fail(k, "missing in the list"); continue; }
    await openSong(k);
    const s = await shown(), e = E[k];
    const on = e.pl.map((q, n) => [q, n]).filter(([q]) => q.kind);
    if (s.n !== on.length) fail(k, `${s.n} rows, conversion ${on.length}`);
    on.forEach(([q, n], i) => {
      const r = s.rows[i]; if (!r) return;
      const want = { place: n, lv: q.level === 255 ? "" : String(q.level), pan: q.pan === -128 ? "" : String(q.pan), mute: q.mute, pat: String(q.pattern), layer: String(q.layer == null ? 0 : q.layer + 1), mpat: q.pat };
      const got = { place: r.place, lv: r.lv, pan: r.pan, mute: r.mute, pat: r.pat, layer: r.layer, mpat: r.mpat };
      if (JSON.stringify(want) !== JSON.stringify(got)) fail(k, `place ${n + 1}: screen ${JSON.stringify(got)} want ${JSON.stringify(want)}`);
    });
    const D = e.drums;
    if (+s.drums[1] !== D.level || +s.drums[2] !== D.pan || s.drums[3] !== !!D.mute) fail(k, `drums card level/pan/mute ${s.drums.slice(1, 4)} want ${D.level}/${D.pan}/${!!D.mute}`);
    if (s.kitVal != null && +s.kitVal !== D.dkit) fail(k, `drums kit ${s.kitVal} ("${s.drums[0]}") want ${D.dkit}`);
    scr[k] = scr[k] || [];
    if (k === 0) console.log(`   (DRUM OVR drums card: ${JSON.stringify(s.drums)})`);
    if (k === 7) console.log(`   (NO DRUMS drums card: ${JSON.stringify(s.drums)} kit value ${s.kitVal})`);
  }
  const ok = (k) => scr[k] && !scr[k].length, why = (k) => (scr[k] || []).slice(0, 4).join(" | ");
  L.check(ok(0), "screen of a v4 song: A2 drums on place 1 leave the list; QW-V20-F2 DRUM OVR drums as 1.4.x plays them (level 60, pan -20, muted from the drum place, contract v2 I1)", why(0));
  L.check(ok(1), "screen: DRUM OWN (place level/pan 'own') -> dp's level/pan kept", why(1));
  L.check(ok(2), "screen: QW-V20-F3 KIT DIFF: the kit 1.4.x plays (the drum place's kit 9, lnp_c_unpack), not dkit 5", why(2));
  L.check(ok(3), "screen: A2 two v4 drum places: both out of the list, the drum place's kit", why(3));
  L.check(ok(4), "screen: QW-V20-F4 LINK 2: part 1's T1+T2 LINK -> places 1 and 2 shown as mutual LAYER", why(4));
  L.check(ok(5), "screen: QW-V20-F4 LINK 3: T1+T2+T3 LINKed -> places 1 and 2 layered (2 at most), mutual", why(5));
  L.check(ok(6), "screen: V4 07 D7 (plain fixture song) = its conversion", why(6));
  L.check(ok(7), "screen: QW-V20-F6 NO DRUMS: factory kit 1 (dkit 0, the card shows dkit + 1), level 104, pan 0, not muted", why(7));
  L.check(ok(8), "screen: A2 an empty song shows no sounds; QW-V20-F6 default drums (factory kit 1)", why(8));
  L.check(ok(9), "screen: USER 700 on place 13 (own level / pan) shown", why(9));
  const sl0 = await L.sendLabel(p);
  L.check(sl0.disabled, "showing v4 songs (converted on screen) marks nothing changed", sl0.text);

  // ---------------------------------------------------------------- (b) the record sent after editing a v4 song
  const bpmIn = () => p.locator("label", { hasText: /^BPM/ }).locator("input[type=number]").first();
  const bpm1 = {};
  for (let k = 0; k < 10; k++) {
    if (!lib[k] || lib[k].empty) continue;
    await openSong(k);
    const v0 = +(await bpmIn().inputValue()); bpm1[k] = v0 + 1;
    await bpmIn().fill(String(v0 + 1)); await bpmIn().press("Tab"); await p.waitForTimeout(150);
  }
  const sl1 = await L.sendLabel(p);
  console.log(`   (after BPM + 1 on songs 1-10: ${sl1.text.trim()})`);
  await p.locator("#bSend").click(); await L.waitWork(p, 60000); await p.waitForTimeout(500);
  const sm = await L.msg(p);
  L.check(/sent/i.test(sm) && !/refus/i.test(sm), "Send of the 10 edited v4 songs accepted by the 2.0 unit", sm);
  const { f: back2 } = await Q.backup(p, "after-edit.json");
  const Z2 = C.songsOf(Q.objOf(back2, 41));
  const sent = {}, sentChk = [];
  for (let k = 0; k < 10; k++) {
    const z = Z2[k];
    if (z[1] !== 5) { sent[k] = [`ver ${z[1]} (not written as v5)`]; continue; }
    sent[k] = Q.diff5(E[k], C.v5(z), { bpm: bpm1[k] });
    sentChk.push(...Q.check5(z).map((w) => `${E[k].name}: ${w}`));
  }
  const sok = (k) => sent[k] && !sent[k].length, swhy = (k) => (sent[k] || ["not checked"]).slice(0, 5).join(" | ");
  L.check(sok(0), "sent after edit: DRUM OVR is v5, drum place out of the list; QW-V20-F2 drums as 1.4.x plays them (60 / -20 / muted)", swhy(0));
  L.check(sok(1), "sent after edit: DRUM OWN = its conversion (dp's level/pan kept)", swhy(1));
  L.check(sok(2), "sent after edit: QW-V20-F3 KIT DIFF: dkit = the drum place's kit 9", swhy(2));
  L.check(sok(3), "sent after edit: TWO DRUMS: both v4 drum places empty, the drum place's kit", swhy(3));
  L.check(sok(4), "sent after edit: QW-V20-F4 LINK 2 -> places 1 <-> 2 LAYER in the v5 record", swhy(4));
  L.check(sok(5), "sent after edit: QW-V20-F4 LINK 3 -> exactly places 1 <-> 2 LAYER", swhy(5));
  L.check(sok(6), "sent after edit: V4 07 D7 = its conversion (every place, MODE PAT arp, drums 64 values)", swhy(6));
  L.check(sok(7), "sent after edit: NO DRUMS: QW-V20-F6 dkit 0 (factory kit 1), level 104; QW-V20-F5 P_AT 2085 (not 0)", swhy(7));
  L.check(sok(8), "sent after edit: EMPTY SONG stays a song with no sounds; QW-V20-F5/F6 default drums (dkit 0, P_AT 2085)", swhy(8));
  L.check(sok(9), "sent after edit: USER 700 on place 13 kept (own level / pan)", swhy(9));
  L.check(sentChk.length === 0, "sent after edit: every v5 record passes the contract's checks (lnp_bk_bank_ok)", sentChk.slice(0, 6).join(" | "));
  const still4 = [];
  for (let k = 10; k < 14; k++) if (!A[k].equals(Z2[k])) still4.push(`${C.isSong(A[k]) ? C.v4(A[k]).name : k + 1}: ver ${Z2[k][1]}`);
  C.songsOf(Q.objOf(cf, 42)).forEach((r, i) => { if (!r.equals(C.songsOf(Q.objOf(back2, 42))[i])) still4.push(`42/${i + 1}: ver ${C.songsOf(Q.objOf(back2, 42))[i][1]}`); });
  L.check(still4.length === 0, "sent after edit: the songs not edited (11-14, bank 42) still the file's v4 records, byte for byte", still4.slice(0, 6).join(" | "));
  await L.shot(p, "qa-v20-format-restore-crafted.png");
  L.check(errs.length === 0, "crafted: no page errors", errs.join(" | "));
  await b.close(); L.done("qa-v20-format-restore");
})();
