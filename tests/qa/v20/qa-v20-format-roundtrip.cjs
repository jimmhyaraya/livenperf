// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0, case A5: v5 round trip in the editor on a 2.0 unit (demo ?demo&fw=2.0): edit a song's places and drums,
// Send, back up (the editor's backup file decoded with songcodec.cjs), Read, back up again: what was edited is in the
// record, nothing else changed byte for byte, every record passes the contract's checks (layer mutual...), the screen
// says what the data says. Also: a bank that mixes v4 and v5 records (contract v2: allowed) through Restore and Send.
//   QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-format-roundtrip.cjs
const Q = require("./qa-v20-format-lib.cjs");
const { L, C } = Q;
const banks = (f) => [Q.objOf(f, 41), Q.objOf(f, 42)];
const recs = (f) => banks(f).flatMap((x) => C.songsOf(x));

(async () => {
  const b = await L.launch();
  const { p, errs, dlg } = await Q.open(b, "/editor/?demo&fw=2.0", { viewport: { width: 1400, height: 2200 } });
  const { f: B0 } = await Q.backup(p, "b0.json");
  // ---- the demo unit's own data against the contract
  const bad0 = [];
  recs(B0).forEach((r) => { if (C.isSong(r) && r[1] === 5) bad0.push(...Q.check5(r).map((w) => `${C.v5(r).name}: ${w}`)); });
  L.check(bad0.length === 0, "QW-V20-F7 the 2.0 demo unit's songs pass the contract's v5 checks (lnp_bk_bank_ok)", bad0.join(" | "));
  const lv0 = recs(B0).filter((r) => C.isSong(r)).map((r) => C.v5(r)).filter((v) => v.pl.some((q) => q.kind && q.level === 0));
  L.check(lv0.length === 0, "QW-V20-F7 the demo songs' sounds are not at level 0 (silent) / drums kit and level plausible", `${lv0.length} songs with places at level 0: ${lv0.slice(0, 3).map((v) => v.name).join(", ")}`);

  // ---- edit song 1: place 2 level/pan/mute/pattern/layer, place 3 MODE PAT, drums level/pan/mute
  await L.tab(p, "set");
  const rows = () => p.locator("#sounds table.s5 tbody tr:not(.under)");
  const cell = (i, c) => rows().nth(i).locator("td").nth(c);
  const placeOfRow = async (i) => +(await rows().nth(i).getAttribute("data-place"));
  const pl2 = await placeOfRow(1), pl3 = await placeOfRow(2);
  await cell(1, 3).locator("input").fill("77"); await cell(1, 4).locator("input").fill("-20");
  await cell(1, 5).locator("input").check();
  await cell(1, 6).locator("select").selectOption("5");
  // layer: row 2 with row 3's place
  await cell(1, 7).locator("select").selectOption(String(pl3 + 1)); await p.waitForTimeout(200);
  await cell(2, 8).locator("input").check(); await p.waitForTimeout(200);
  const dr = p.locator("#drums5 input[type=number]");
  const nd = await dr.count();
  await dr.nth(nd - 2).fill("90"); await dr.nth(nd - 1).fill("-12");
  await p.locator("#drums5 input[type=checkbox]").check();
  const sl = await L.sendLabel(p);
  L.check(!sl.disabled, "edits mark changes (Send enabled)", sl.text);
  // screen: the partner row says "+ layer" too?
  const mark3 = await cell(2, 1).textContent();
  L.check(/\+/.test(mark3), "QW-V20-F8 after layering place A with B, B's row shows it too (+ layer) and its layer menu names A", `row 3: "${mark3.trim()}", its menu: ${await cell(2, 7).locator("select").inputValue()}`);
  await p.locator("#bSend").click(); await L.waitWork(p, 30000); await p.waitForTimeout(500);
  const sm = await L.msg(p);
  L.check(/Sent|sent/.test(sm), "Send ok", sm);
  const { f: B1 } = await Q.backup(p, "b1.json");
  const r0 = C.songsOf(Q.objOf(B0, 41))[0], r1 = C.songsOf(Q.objOf(B1, 41))[0], a = C.v5(r0), z = C.v5(r1);
  const q = z.pl[pl2];
  L.check(q.level === 77 && q.pan === -20 && q.mute && q.pattern === 5, `place ${pl2 + 1}: level 77, pan -20, muted, pattern 5 in the record`, JSON.stringify(q));
  L.check(q.layer === pl3 && z.pl[pl3].layer === pl2, `QW-V20-F8 layer written mutual: ${pl2 + 1} <-> ${pl3 + 1} (contract: the unit refuses a non-mutual layer)`, `${pl2 + 1} -> ${q.layer == null ? "-" : q.layer + 1}, ${pl3 + 1} -> ${z.pl[pl3].layer == null ? "-" : z.pl[pl3].layer + 1}`);
  const ar = z.arp.find((x) => x.place === pl3);
  L.check(z.pl[pl3].pat && ar && ar.v[0] === 15, `place ${pl3 + 1}: MODE PAT bit + its arp slot (mode PAT)`, JSON.stringify(z.arp));
  L.check(z.dp[0] === 90 && z.dp[39] === -12 && z.dp[40] === 1, "drums: level 90, pan -12, muted in dp[]", `${z.dp[0]} / ${z.dp[39]} / ${z.dp[40]}`);
  // everything else of the record unchanged
  const diff = [];
  for (let i = 0; i < 274; i++) {
    const inPl = i >= 24 && i < 136 && [pl2, pl3].includes(Math.floor((i - 24) / 7)), inArp = i >= 136 && i < 199, inDp = [210, 210 + 39, 210 + 40].includes(i);
    if (r0[i] !== r1[i] && !inPl && !inArp && !inDp) diff.push(`@${i} ${r0[i]}->${r1[i]}`);
  }
  L.check(diff.length === 0, "song 1: no other byte changed (header, other places, kit, other drum values, rsv)", diff.slice(0, 10).join(" "));
  const oth = [];
  recs(B0).forEach((r, i) => { if (i && !r.equals(recs(B1)[i])) oth.push(`${i}: ${C.isSong(r) ? C.v5(r).name : "empty"}`); });
  L.check(oth.length === 0, "the other 26 songs unchanged byte for byte", oth.join(", "));
  const bad1 = []; recs(B1).forEach((r) => { if (C.isSong(r)) bad1.push(...Q.check5(r).map((w) => `${C.v5(r).name}: ${w}`)); });
  L.check(bad1.length === 0, "QW-V20-F8 after Send every record passes the contract's checks", bad1.join(" | "));
  // ---- Read, back up again: the same; nothing marked changed
  await p.locator("#bRead").click(); await L.waitWork(p, 30000); await p.waitForTimeout(500);
  const { f: B2 } = await Q.backup(p, "b2.json");
  L.check(banks(B2).every((x, i) => x.equals(banks(B1)[i])) && Q.objOf(B2, 40).equals(Q.objOf(B1, 40)), "Read + backup again: song banks and setlist identical (stable round trip)");
  await L.tab(p, "set");
  for (const k of [1, 2, 0]) { await p.locator("#lists section:nth-child(2) ul.list li").nth(k).click(); await p.waitForTimeout(300); }
  await L.tab(p, "backup"); await L.tab(p, "set");
  const sl2 = await L.sendLabel(p);
  L.check(sl2.disabled, "opening songs and tabs without editing marks nothing changed", sl2.text);
  const scr = { lv: await cell(1, 3).locator("input").inputValue(), pan: await cell(1, 4).locator("input").inputValue(), mute: await cell(1, 5).locator("input").isChecked(), pat: await cell(1, 6).locator("select").inputValue(), mp: await cell(2, 8).locator("input").isChecked() };
  L.check(scr.lv === "77" && scr.pan === "-20" && scr.mute && scr.pat === "5" && scr.mp, "after Read the screen shows the record's values", JSON.stringify(scr));
  // ---- a mixed v4 / v5 bank (contract v2: a bank may mix). What the EDITOR would send is checked with its own code in
  // the page (format.js convertSongs, what BK.restore runs; decodeBank + encodeBank, what Send writes), then on the demo
  // unit (b95e001: mock.js BK_PUT no longer converts, as contract v2)
  const fix = Q.loadJson(Q.FIX27), v4s = C.songsOf(Q.objOf(fix, 41));
  const mk = (first5) => { const S = C.songsOf(Buffer.from(Q.objOf(B2, 41))); for (let i = 0; i < 14; i++) if (first5 ? i >= 5 : i < 5) v4s[i].copy(S[i]); return Buffer.concat(S); };
  const m5 = mk(true), m4 = mk(false);
  const ed = await p.evaluate(async ([a, b]) => {
    const F = await import("./js/format.js");
    const vers = (d) => Array.from({ length: 14 }, (_, i) => d[i * 274 + 1]).join("");
    const conv = (arr) => vers(F.convertSongs(new Map([[41, Uint8Array.from(arr)]]), F.SONG_LAY[5]).get(41));
    const resend = (arr) => { const d = Uint8Array.from(arr), L = F.songLayOf(new Map([[41, d]]), F.SONG_LAY[5]); const songs = F.decodeBank(d, 0, L); return { lay: L.v, out: vers(F.encodeBank(songs, L)) }; };
    return { r5: conv(a), r4: conv(b), s5: resend(a), s4: resend(b) };
  }, [Array.from(m5), Array.from(m4)]);
  console.log(`   (editor, restore of a mixed bank: v5-first -> ${ed.r5}; v4-first -> ${ed.r4}. Send of the bank as read: v5-first lay ${ed.s5.lay} -> ${ed.s5.out}; v4-first lay ${ed.s4.lay} -> ${ed.s4.out})`);
  L.check(ed.r5.slice(5) === ed.r4.slice(0, 5).padEnd(9, ed.r4[0]), "QW-V20-F1 Restore: the same v4 records are treated the same whatever the bank's first record is", `v4 slots after the editor's conversion: v5-first file ${ed.r5.slice(5)}, v4-first file ${ed.r4.slice(0, 5)}`);
  L.check(/^5{5}4{9}$/.test(ed.s5.out), "QW-V20-F1 Send of a bank read with v4 records: the untouched v4 songs are sent as they are (contract: v5 only for a song saved)", `sent ${ed.s5.out}`);
  L.check(ed.s4.lay === 5, "QW-V20-F9 a 2.0 unit's bank whose first song is v4 is still read as a v5 bank (its v5 songs decoded as v5)", `layout ${ed.s4.lay}`);
  const r = await Q.restore(p, dlg, Q.writeTmp("mix-v4-first.json", (() => { const x = Q.clone(B2); Q.setObj(x, 41, m4); return x; })()));
  L.check(/^Restored:/.test(r.msg), "a mixed bank (v4 first, then v5) restores on 2.0", r.msg);
  const { f: B4 } = await Q.backup(p, "b4.json");
  const Z4 = C.songsOf(Q.objOf(B4, 41)), M4 = C.songsOf(m4);
  // (contract v2 / b95e001: BK_PUT keeps every record as sent: the v4 ones stay v4, byte for byte; the v5 ones too)
  const lost = Z4.map((x, i) => (x.equals(M4[i]) ? null : `${C.isSong(M4[i]) ? (M4[i][1] === 5 ? C.v5(M4[i]).name : C.v4(M4[i]).name) : "slot " + (i + 1)} (ver ${M4[i][1]} -> ${x[1]})`)).filter(Boolean);
  L.check(lost.length === 0, "QW-V20-F1/F9 mixed bank (v4 first): every record kept on the unit byte for byte (v4 stays v4, v5 stays v5)", lost.join(", "));
  // ---- MODE PAT on more than 7 places: the 8th refused with a message (contract: 7 slots); song 1 (V4 01) has 15 sounds
  await L.tab(p, "set");
  await p.locator("#lists section:nth-child(2) ul.list li").nth(0).click(); await p.waitForTimeout(400); await p.evaluate(() => { const m = document.getElementById("msg"); m.hidden = true; m.textContent = ""; });
  const n = await rows().count();
  for (let i = 0; i < n; i++) { const c = cell(i, 8).locator("input"); if (!(await c.isChecked())) { await c.check({ timeout: 2000 }).catch(() => {}); await p.waitForTimeout(80); } }
  const mp = []; for (let i = 0; i < n; i++) mp.push(await cell(i, 8).locator("input").isChecked());
  const mm = await L.msg(p);
  console.log(`   (song 1: ${n} sounds; MODE PAT ticked: ${mp.filter(Boolean).length}; msg: ${mm})`);
  L.check(n >= 8 && mp.filter(Boolean).length === 7 && mm.length > 0, "MODE PAT: at most 7 places, the 8th refused with a message", `${mp.filter(Boolean).length} of ${n}; "${mm}"`);
  L.check(/\b7\b/.test(mm) && !/\b8\b/.test(mm), "QW-V20-F10 the MODE PAT message gives the real limit (7, contract v2 I5)", mm);
  L.check(errs.length === 0, "no page errors", errs.join(" | "));
  await b.close(); L.done("qa-v20-format-roundtrip");
})();
