// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0 (final battery): the 2.0 FIRMWARE's own v4 -> v5 conversion (emulator 629ff74, docs/emu-v5e/livenperf.wasm in
// node) of the crafted v4 songs, against the contract (lib conv4) and against what the editor 2.0 sends after an edit
// (backup file of qa-v20-format-emu.cjs E2, env QA_E2 = its e2-1.json, optional). Settles whether the editor and the unit
// agree on the drums of a v4 song (QW-V20-F2 / F3 / F5 / F6).
//   The crafted banks go on the unit by BK_PUT (stay v4), the set holds all songs, each song 1-10 is loaded and saved
//   by the SONG page's autosave (BPM +1 -1): the unit writes it v5. Then BK_GET and compare.
//   NODE_PATH=$(npm root -g) [QA_E2=/tmp/.../e2-1.json] node tests/qa/v20/qa-v20-format-fwconv.cjs
process.env.EMU_WASM = process.env.EMU_WASM || "/home/user/wt20/docs/emu-v5e/livenperf.wasm";
const E = require("./qa-v20-emu-lib.cjs");
const Q = require("./qa-v20-format-lib.cjs");
const C = require("./songcodec.cjs");
const fs = require("node:fs");
const { check, note } = E;
const P4 = (n) => 32 + n * 7;
const cc = (u, c, ms = 900) => { u.midi(0xB0, c, 127, 60); u.midi(0xB0, c, 0, ms); };
function goPos(u, k) { for (let i = 0; i < 60 && u.state()[2] !== k; i++) cc(u, u.state()[2] < k ? 21 : 20); u.run(800); return u.state()[2] === k; }
function autosave(u) { u.tap("SAVE"); u.tap("SAVE"); u.knob("K1", 1); u.knob("K1", -1); u.run(2500); u.tap("HOME"); u.tap("HOME"); u.run(500); }
function crafted() {   // (as qa-v20-format-restore.cjs / qa-v20-format-emu.cjs)
  const f = Q.loadJson(Q.FIX27), b = Q.objOf(f, 41), s = Q.objOf(f, 40), S = C.songsOf(b);
  const nm = (r, t) => { r.fill(0, 12, 24); r.write(t, 12, "ascii"); };
  nm(S[0], "DRUM OVR"); S[0][P4(0) + 5] = 60; S[0][P4(0) + 6] = (-20) & 255; S[0][P4(0)] |= 0x80;
  nm(S[1], "DRUM OWN"); S[1][P4(1) + 5] = 0xFF; S[1][P4(1) + 6] = 0x80;
  nm(S[2], "KIT DIFF"); S[2][P4(2) + 2] = 9;
  nm(S[3], "TWO DRUMS"); S[3].fill(0, P4(5), P4(5) + 7); S[3][P4(5)] = 2; S[3][P4(5) + 2] = 3; S[3][P4(5) + 5] = 90;
  nm(S[4], "LINK 2"); nm(S[5], "LINK 3"); nm(S[7], "NO DRUMS");
  nm(S[8], "EMPTY SONG"); S[8].fill(0, 24, 274); S[8][31] = 0xFF;
  nm(S[9], "USER 700"); S[9].fill(0, P4(12), P4(12) + 7); S[9][P4(12)] = 1; S[9][P4(12) + 3] = 700 & 255; S[9][P4(12) + 4] = 700 >> 8; S[9][P4(12) + 5] = 0xFF; S[9][P4(12) + 6] = 0x80;
  Q.setObj(f, 41, Buffer.concat(S));
  const p4 = Q.part1(s, 4).p, p5 = Q.part1(s, 5).p;
  s[p4 + 1] = 0; s[p4 + 2] = 1; s[p4 + 3] = 2; s[p4 + 8] = 0x18;
  s[p5 + 1] = 0; s[p5 + 2] = 1; s[p5 + 3] = 2; s[p5 + 8] = 0x38;
  Q.setObj(f, 40, s);
  return f;
}
const drumsOf = (z) => ({ dkit: z.dkit, level: z.dp[0], pan: z.dp[39], mute: z.dp[40], at: (z.dathi << 8) | (z.dp[63] & 255) });

(async () => {
  const u = await E.boot();
  const cf = crafted(), file = Q.writeTmp("v4-crafted.json", cf);
  const put = await E.putObjects(u, file, [40, 41, 42]);
  check(Object.values(put).every((x) => x === "ok"), "fw 629ff74: BK_PUT of the crafted v4 banks and setlist", put);
  u.run(800);
  const A = await E.editorApi(u);
  const st = new A.ST.Store(); await st.read(A.rq);
  st.setobj.set.slot = [...Array(27).keys()];
  await st.send(A.rq); u.run(1500);
  let { m } = await A.objects();
  const b41 = Buffer.from(m.get(41));
  // (the store's send of the set may re-encode the banks: they must still be the crafted v4 records)
  check(b41.equals(Q.objOf(cf, 41)), "fw: after the set write the crafted bank 41 is still the v4 bytes");
  const so = Q.objOf(cf, 40), RA = C.songsOf(Q.objOf(cf, 41));
  const ed = process.env.QA_E2 && fs.existsSync(process.env.QA_E2) ? C.songsOf(Q.objOf(Q.loadJson(process.env.QA_E2), 41)) : null;
  for (let k = 0; k < 10; k++) {
    const at = goPos(u, k);
    if (!check(at, `fw: song ${k + 1} loaded from the set`)) continue;
    autosave(u);
  }
  u.run(1500);
  ({ m } = await A.objects());
  const Z = C.songsOf(Buffer.from(m.get(41)));
  note(`fw: bank 41 versions after the autosaves: ${Z.map((r) => (r[0] === 0xA6 ? r[1] : "-")).join("")}`);
  const names = ["DRUM OVR", "DRUM OWN", "KIT DIFF", "TWO DRUMS", "LINK 2", "LINK 3", "V4 07 D7", "NO DRUMS", "EMPTY SONG", "USER 700"];
  for (let k = 0; k < 10; k++) {
    const z = Z[k], e = Q.conv4(RA[k], Q.part1(so, k));
    if (!check(z[1] === 5, `fw: ${names[k]} saved on the unit -> v5`, `ver ${z[1]}`)) continue;
    const v = C.v5(z), d = Q.diff5(e, v);
    const fid = k === 0 ? " (QW-V20-F2)" : k === 2 ? " (QW-V20-F3)" : k >= 7 && k <= 8 ? " (QW-V20-F5/F6)" : "";
    check(!d.length, `fw: the UNIT's own conversion of ${names[k]} = contract (conv4)${fid}`, d.slice(0, 4).join(" | "));
    check(!Q.check5(z).length, `fw: ${names[k]} as the unit saved it passes the CHECKS`, Q.check5(z).join(" | "));
    if (ed && ed[k][1] === 5) {
      const w = C.v5(ed[k]), dw = drumsOf(w), dv = drumsOf(v);
      note(`${names[k]} drums: unit ${JSON.stringify(dv)}  editor ${JSON.stringify(dw)}  contract ${JSON.stringify({ dkit: e.drums.dkit, level: e.drums.level, pan: e.drums.pan, mute: e.drums.mute, at: e.drums.at })}`);
      const same = JSON.stringify(dv) === JSON.stringify(dw) && JSON.stringify(v.pl) === JSON.stringify(w.pl) && JSON.stringify(v.arp) === JSON.stringify(w.arp) && JSON.stringify(v.dp.slice(0, 63)) === JSON.stringify(w.dp.slice(0, 63));
      check(same, `editor vs unit: ${names[k]}: the editor's v5 (after a BPM edit) = the unit's own v5 (places, arps, drums)${fid}`, same ? "" : `unit ${JSON.stringify(dv)} editor ${JSON.stringify(dw)}${JSON.stringify(v.pl) !== JSON.stringify(w.pl) ? " (places differ)" : ""}`);
    }
  }
  E.done("qa-v20-format-fwconv");
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); process.exit(1); });
