// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0 (final battery), formats v4 / v5 against the REAL 2.0 emulator through the bridge (not the demo): editor 2.0
// (Web Developer build, docs/ on :8767) + emulator /emu-v5e/ (build 629ff74) opened by the editor's Emulator button.
// Everything is checked at BK level: the editor's own backup file (BK_GET of every object) decoded with songcodec.cjs and
// the lib's conv4 / diff5 / check5 (contract v2 section 6, independent of format.js).
//   E1  each 1.4.x reference backup + the fixture restored onto 2.0: read back byte for byte (v4 stays v4); viewing marks nothing
//   E2  crafted v4 file (drums on a place, own level, kit differs, two drum places, LINK 2 / 3, no drums, empty song, USER 700):
//       the screen = conv4; one field (BPM) per song type edited and Sent: each record v5 = conv4 + BPM, passes the CHECKS,
//       accepted by the real firmware; the rest stays v4; a v5 song edited (place level/pan, drums level) -> only those bytes;
//       Send -> Read -> backup stable
//   E3  the 2.0 backup (mixed v4/v5) onto the 1.4.2 emulator (/emu/): warnings EN/ES, songs + setlist not written, the rest
//       written; a 2.0 backup whose songs are all v4 (never saved on 2.0) onto 1.4.2: everything restored
//   E4  invalid / truncated / odd files onto the real 2.0 unit: a clear refusal and nothing written (EN, part ES)
//   E5  "Move to another unit": the 2.0 emulator FM-1 -> the demo SMK-37 2.0 and back (the emulator has no SMK board)
//   QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-format-emu.cjs [E1,E2,E3,E4,E5]
const Q = require("./qa-v20-format-lib.cjs");
const { L, C } = Q;
const EMU20 = process.env.QA_EMU || "/emu-v5e/";
const ONLY = (process.argv[2] || "E1,E2,E3,E4,E5").split(",");
const note = (s) => console.log("#    " + s);
const P4 = (n) => 32 + n * 7;
const SMPPAD = [480, 512];   // (sample objects 32-34: bytes 480..511 between the header and the data; see the E1 note)

async function openEmu(b, { emuPath = EMU20, lang = "en", welcome = true } = {}) {
  const s = await L.editor(b, "/editor/", { wait: 500, lang, viewport: { width: 1400, height: 1600 } });
  const { emu, eerrs } = await L.withEmu(s.p, s.ctx, { emuPath, wait: 7000 });
  if (welcome) await L.emuTap(emu, "SAVE");
  return { ...s, emu, eerrs, conn: await L.msg(s.p) };
}
// objects of two backup files that differ: [{id, why}] (sample padding reported apart)
function objDiff(a, z, ids = null, { pad = true } = {}) {
  const out = [];
  for (const o of a.objects) {
    if (ids && !ids.includes(o.id)) continue;
    const x = Q.objOf(a, o.id), y = Q.objOf(z, o.id);
    if (!y) { out.push({ id: o.id, why: "missing" }); continue; }
    if (x.equals(y)) continue;
    if (x.length !== y.length) { out.push({ id: o.id, why: `len ${x.length} -> ${y.length}` }); continue; }
    const at = []; for (let i = 0; i < x.length; i++) if (x[i] !== y[i]) at.push(i);
    const padOnly = o.id >= 32 && o.id <= 34 && at.every((i) => i >= SMPPAD[0] && i < SMPPAD[1]);
    if (padOnly && !pad) continue;
    out.push({ id: o.id, why: `${at.length} bytes @${at[0]}..${at[at.length - 1]}${padOnly ? " (sample padding 480-511)" : ""}`, padOnly });
  }
  return out;
}
const fmt = (d) => d.map((x) => `${x.id}: ${x.why}`).join(" | ");
const vers = (f, id) => C.songsOf(Q.objOf(f, id)).map((r) => (r[0] === 0xA6 ? r[1] : "-")).join("");

// the crafted v4 file (as qa-v20-format-restore.cjs)
function crafted() {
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
const TYPES = ["DRUM OVR (drums on place 1, place's level/pan/mute)", "DRUM OWN (drum place 'own' level/pan)", "KIT DIFF (place kit 9, dkit 5)", "TWO DRUMS (2 v4 drum places)", "LINK 2 (T1+T2)", "LINK 3 (T1+T2+T3)", "V4 07 D7 (plain, MODE PAT arps)", "NO DRUMS", "EMPTY SONG", "USER 700 on place 13"];

let S2 = null, S2file = null, S1v4 = null, S1v4file = null;   // (E2's state after the edits; E1's all-v4 read-back from 2.0)

(async () => {
  const b = await L.launch();
  // ===================================================================================== E1
  if (ONLY.includes("E1")) {
    const files = [[Q.FIX27, "fixture-27"], [Q.REF + "respaldo-v4-emu142-completo.json", "emu142"], [Q.REF + "respaldo-v4-emu20-completo.json", "emu20"], [Q.REF + "respaldo-v4-27-canciones-variado.json", "27-variado"]];
    for (const [file, label] of files) {
      const T = `[emu 2.0] E1 ${label}`;
      const s = await openEmu(b);
      L.check(/^Read:/.test(s.conn), `${T}: the editor connects to the real 2.0 emulator and reads it`, s.conn);
      const fx = Q.loadJson(file);
      const r = await Q.restore(s.p, s.dlg, file);
      note(`${T} restore: ${r.msg}`);
      L.check(/^Restored:/.test(r.msg) && !/Refused|failed/i.test(r.msg), `${T}: restored on the 2.0 unit, nothing refused`, r.msg);
      const { f: back, file: bf } = await Q.backup(s.p, `e1-${label}.json`);
      L.check(back.songVer === 5, `${T}: the 2.0 unit's backup says songVer 5`, back.songVer);
      note(`${T} versions after: 41 ${vers(back, 41)} / 42 ${vers(back, 42)}`);
      const songs = objDiff(fx, back, [40, 41, 42]);
      L.check(!songs.length, `${T}: song banks 41, 42 and the setlist read back byte for byte (v4 stays v4 on BK_PUT, contract v2 WHEN)`, fmt(songs));
      // the groups ticked by default (sounds, songs, samples) byte for byte; settings (1, 96) are not ticked
      const rest = objDiff(fx, back, fx.objects.map((o) => o.id).filter((id) => ![1, 96, 40, 41, 42].includes(id)), { pad: false });
      L.check(!rest.length, `${T}: every other restored object byte for byte (USER banks, SYN kits, LIBRARY, FM6 bank, samples' header + data)`, fmt(rest));
      const pad = objDiff(fx, back, [32, 33, 34]).filter((x) => x.padOnly);
      L.check(!pad.length, `${T}: QW-V20-F17 samples USR1-USR3 byte for byte, the padding 480-511 included`, fmt(pad));
      // viewing every song marks nothing; Send stays off
      await L.tab(s.p, "set");
      const lib = await L.libRows(s.p);
      for (let k = 0; k < Math.min(lib.length, 28); k++) if (!lib[k].empty) { await s.p.locator("#lists section:nth-child(2) ul.list li").nth(k).click(); await s.p.waitForTimeout(120); }
      const sl = await L.sendLabel(s.p);
      L.check(sl.disabled, `${T}: opening every v4 song (converted on screen) marks nothing changed`, sl.text);
      L.check(!s.errs.length && !s.eerrs.length, `${T}: no page errors (editor, emulator)`, [...s.errs, ...s.eerrs].join(" | "));
      if (label === "fixture-27") { S1v4 = back; S1v4file = bf; }
      await s.ctx.close();
    }
  }

  // ===================================================================================== E2
  if (ONLY.includes("E2")) {
    const T = "[emu 2.0] E2";
    const cf = crafted(), cfile = Q.writeTmp("v4-crafted.json", cf);
    const s = await openEmu(b);
    const { p, dlg } = s;
    const r = await Q.restore(p, dlg, cfile);
    L.check(/^Restored:/.test(r.msg) && /S01-S14/.test(r.msg), `${T}: crafted v4 file restored on the 2.0 unit`, r.msg);
    const { f: B0 } = await Q.backup(p, "e2-0.json");
    const k0 = objDiff(cf, B0, [40, 41, 42]);
    L.check(!k0.length, `${T}: crafted records (drum place overrides, 2 drum places, empty song, USER 700, LINK bits) kept as v4 byte for byte`, fmt(k0));
    const A = C.songsOf(Q.objOf(cf, 41)), so = Q.objOf(cf, 40);
    const E = A.map((x, k) => (C.isSong(x) ? Q.conv4(x, Q.part1(so, k)) : null));
    // ---- the screen of each v4 song = conv4
    await L.tab(p, "set");
    const openSong = async (k) => { await p.locator("#lists section:nth-child(2) ul.list li").nth(k).click(); await p.waitForTimeout(400); };
    const shown = () => p.evaluate(() => {
      const rows = [...document.querySelectorAll("#sounds table.s5 tbody tr:not(.under)")];
      const d = document.querySelector("#drums5"); const inp = d ? [...d.querySelectorAll("input,select")] : [];
      const ks = d && d.querySelector("select");
      return { rows: rows.map((r) => ({ place: +r.dataset.place, lv: r.querySelector("td:nth-child(4) input").value, pan: r.querySelector("td:nth-child(5) input").value, mute: r.querySelector("td:nth-child(6) input").checked, pat: r.querySelector("td:nth-child(7) select").value, layer: r.querySelector("td:nth-child(8) select").value, mpat: r.querySelector("td:nth-child(9) input").checked })),
        kitVal: ks ? ks.value : null, drums: inp.map((e) => (e.type === "checkbox" ? e.checked : e.tagName === "SELECT" ? e.options[e.selectedIndex] && e.options[e.selectedIndex].text : e.value)) };
    });
    const scr = [];
    for (let k = 0; k < 10; k++) {
      await openSong(k);
      const v = await shown(), e = E[k], w = [];
      const on = e.pl.map((q, n) => [q, n]).filter(([q]) => q.kind);
      if (v.rows.length !== on.length) w.push(`${v.rows.length} rows, want ${on.length}`);
      on.forEach(([q, n], i) => {
        const x = v.rows[i]; if (!x) return;
        const want = { place: n, lv: q.level === 255 ? "" : String(q.level), pan: q.pan === -128 ? "" : String(q.pan), mute: q.mute, pat: String(q.pattern), layer: String(q.layer == null ? 0 : q.layer + 1), mpat: q.pat };
        if (JSON.stringify(want) !== JSON.stringify({ place: x.place, lv: x.lv, pan: x.pan, mute: x.mute, pat: x.pat, layer: x.layer, mpat: x.mpat })) w.push(`place ${n + 1}: ${JSON.stringify(x)} want ${JSON.stringify(want)}`);
      });
      const D = e.drums;
      if (+v.drums[1] !== D.level || +v.drums[2] !== D.pan || v.drums[3] !== !!D.mute) w.push(`drums ${v.drums.slice(1, 4)} want ${D.level}/${D.pan}/${!!D.mute}`);
      const kn = String(v.drums[0] || "").match(/(\d+)\s*$/);   // (the card shows dkit + 1: "6" on the emulator, "E12 PRESET 6" on the demo)
      if (!kn || +kn[1] - 1 !== D.dkit) w.push(`kit shown "${v.drums[0]}" want kit ${D.dkit + 1} (dkit ${D.dkit})`);
      scr.push(w);
      L.check(!w.length, `${T} screen = conv4: ${TYPES[k]}${[0, 2].includes(k) ? (k ? " QW-V20-F3" : " QW-V20-F2") : [7, 8].includes(k) ? " QW-V20-F6" : ""}`, w.slice(0, 3).join(" | "));
    }
    const sl0 = await L.sendLabel(p);
    L.check(sl0.disabled, `${T}: viewing the converted v4 songs marks nothing`, sl0.text);
    // ---- one field (BPM + 1) per song type, Send
    const bpmIn = () => p.locator("label", { hasText: /^BPM/ }).locator("input[type=number]").first();
    const bpm1 = {};
    for (let k = 0; k < 10; k++) { await openSong(k); const v0 = +(await bpmIn().inputValue()); bpm1[k] = v0 + 1; await bpmIn().fill(String(v0 + 1)); await bpmIn().press("Tab"); await p.waitForTimeout(120); }
    note(`${T} Send label after 10 edits: ${(await L.sendLabel(p)).text.trim()}`);
    await p.locator("#bSend").click(); await L.waitWork(p, 90000); await p.waitForTimeout(800);
    const sm = await L.msg(p);
    L.check(/sent/i.test(sm) && !/refus/i.test(sm), `${T}: Send of the 10 edited v4 songs accepted by the real 2.0 firmware (lnp_bk_bank_ok)`, sm);
    const { f: B1 } = await Q.backup(p, "e2-1.json");
    note(`${T} versions after Send: 41 ${vers(B1, 41)} / 42 ${vers(B1, 42)}`);
    const Z = C.songsOf(Q.objOf(B1, 41));
    const chk = [];
    for (let k = 0; k < 10; k++) {
      const z = Z[k];
      const d = z[1] !== 5 ? [`ver ${z[1]}`] : Q.diff5(E[k], C.v5(z), { bpm: bpm1[k] });
      if (z[1] === 5) chk.push(...Q.check5(z).map((w) => `${E[k].name}: ${w}`));
      const fid = k === 0 ? " QW-V20-F2" : k === 2 ? " QW-V20-F3" : k === 7 || k === 8 ? " QW-V20-F5/F6" : k === 4 || k === 5 ? " (F4)" : "";
      L.check(!d.length, `${T} sent v5 = conv4 + BPM: ${TYPES[k]}${fid}`, d.slice(0, 5).join(" | "));
    }
    L.check(!chk.length, `${T}: every v5 record the editor sent passes the contract's CHECKS`, chk.slice(0, 5).join(" | "));
    const st4 = [];
    for (let k = 10; k < 14; k++) if (!A[k].equals(Z[k])) st4.push(`41/${k + 1}`);
    C.songsOf(Q.objOf(cf, 42)).forEach((x, i) => { if (!x.equals(C.songsOf(Q.objOf(B1, 42))[i])) st4.push(`42/${i + 1}`); });
    L.check(!st4.length, `${T}: songs not edited (41/11-14, bank 42) still the file's v4 records byte for byte (mixed bank on the unit)`, st4.join(", "));
    const setD = objDiff(cf, B1, [40]);
    note(`${T} setlist after Send: ${setD.length ? fmt(setD) : "unchanged"}`);
    // ---- edit a v5 song: place 2 level / pan, drums level; Send; only those bytes
    await L.tab(p, "set"); await openSong(6);
    const rows = () => p.locator("#sounds table.s5 tbody tr:not(.under)");
    const cell = (i, c) => rows().nth(i).locator("td").nth(c);
    const pl2 = +(await rows().nth(1).getAttribute("data-place"));
    await cell(1, 3).locator("input").fill("77"); await cell(1, 3).locator("input").press("Tab");
    await cell(1, 4).locator("input").fill("-20"); await cell(1, 4).locator("input").press("Tab");
    const dr = p.locator("#drums5 input[type=number]"), nd = await dr.count();
    await dr.nth(nd - 2).fill("90"); await dr.nth(nd - 2).press("Tab");
    await p.locator("#bSend").click(); await L.waitWork(p, 60000); await p.waitForTimeout(800);
    const sm2 = await L.msg(p);
    L.check(/sent/i.test(sm2) && !/refus/i.test(sm2), `${T}: Send of a v5 song edit accepted`, sm2);
    const { f: B2 } = await Q.backup(p, "e2-2.json");
    const r0 = C.songsOf(Q.objOf(B1, 41))[6], r1 = C.songsOf(Q.objOf(B2, 41))[6], z1 = C.v5(r1);
    L.check(z1.pl[pl2].level === 77 && z1.pl[pl2].pan === -20 && z1.dp[0] === 90, `${T}: v5 song: place ${pl2 + 1} level 77 / pan -20, drums level 90 in the record`, JSON.stringify({ lv: z1.pl[pl2].level, pan: z1.pl[pl2].pan, dl: z1.dp[0] }));
    const okB = new Set([24 + pl2 * 7 + 3, 24 + pl2 * 7 + 4, 210]), oth = [];
    for (let i = 0; i < 274; i++) if (r0[i] !== r1[i] && !okB.has(i)) oth.push(`@${i} ${r0[i]}->${r1[i]}`);
    L.check(!oth.length, `${T}: v5 song: no other byte of the record changed`, oth.slice(0, 8).join(" "));
    const othS = objDiff(B1, B2, [41, 42]).filter((x) => x.id !== 41 || true);
    const o41 = []; C.songsOf(Q.objOf(B1, 41)).forEach((x, i) => { if (i !== 6 && !x.equals(C.songsOf(Q.objOf(B2, 41))[i])) o41.push(i + 1); });
    L.check(!o41.length && !objDiff(B1, B2, [42]).length, `${T}: the other songs (v4 and v5) unchanged byte for byte`, `41: ${o41.join(",")} ${fmt(othS)}`);
    // ---- Send -> Read -> backup: stable
    await p.locator("#bRead").click(); await L.waitWork(p, 60000); await p.waitForTimeout(800);
    const { f: B3, file: F3 } = await Q.backup(p, "e2-3.json");
    const st = objDiff(B2, B3, null);
    L.check(!st.length, `${T}: Send -> Read -> backup: every object identical (stable round trip)`, fmt(st));
    await L.tab(p, "set");
    for (let k = 0; k < 12; k++) { await openSong(k); }
    const sl3 = await L.sendLabel(p);
    L.check(sl3.disabled, `${T}: after Read, opening v4 and v5 songs marks nothing`, sl3.text);
    // the real firmware's view of the songs (STAGE, sounds count via the emulator's own screen is not read here)
    L.check(!s.errs.length && !s.eerrs.length, `${T}: no page errors`, [...s.errs, ...s.eerrs].join(" | "));
    S2 = B3; S2file = F3;
    await s.ctx.close();
  }
  if (!S2 && (ONLY.includes("E3") || ONLY.includes("E4") || ONLY.includes("E5"))) { S2file = process.env.QA_S2 || null; if (S2file) S2 = Q.loadJson(S2file); }

  // ===================================================================================== E3
  if (ONLY.includes("E3") && S2) {
    for (const lang of ["en", "es"]) {
      const T = `[emu 1.4.2 ${lang}] E3`;
      const s = await openEmu(b, { emuPath: null, lang, welcome: false });
      L.check(/^(Read|Leído|Leido)/i.test(s.conn) || s.conn.length > 0, `${T}: the editor 2.0 connects to the 1.4.2 emulator`, s.conn);
      const { f: D0 } = await Q.backup(s.p, "e3-0.json");
      L.check(D0.songVer === 4, `${T}: the 1.4.2 unit says songVer 4`, D0.songVer);
      const card = (await Q.chooseRestore(s.p, S2file)).replace(/\s+/g, " ");
      const r = await Q.restore(s.p, s.dlg, S2file);
      const q = (r.dialogs || []).join(" // ");
      note(`${T} card: ${card.slice(0, 500)}`);
      note(`${T} question: ${q}`);
      note(`${T} result: ${r.msg}`);
      const { f: D1 } = await Q.backup(s.p, "e3-1.json");
      L.check(!objDiff(D0, D1, [40, 41, 42]).length, `${T}: no song bank / setlist written on 1.4.2 (its songs untouched)`, fmt(objDiff(D0, D1, [40, 41, 42])));
      const re = lang === "es" ? /canciones/i : /songs/i;
      L.check(re.test(q) && re.test(r.msg) && /2\.0/.test(q + r.msg), `${T}: question and result say the songs and setlist are not written because they come from 2.0`, r.msg);
      L.check(/pedal|pedalera/i.test(q) && /MIDI/.test(q), `${T}: the question warns pedals / MIDI channels / remote map (in the setlist) are not written either`, q.slice(0, 240));
      const rest = objDiff(S2, D1, S2.objects.map((o) => o.id).filter((id) => ![1, 96, 40, 41, 42].includes(id)), { pad: false });
      L.check(!rest.length, `${T}: everything else of the 2.0 file written on 1.4.2 (USER banks, SYN kits, LIBRARY, samples)`, fmt(rest));
      L.check(!/USR3[3-9]/.test(r.msg), `${T}: QW-V20-F13 the result names no USER bank as USR33..USR37`, (r.msg.match(/[^,]*USR3[3-9][^,]*/) || [""])[0]);
      L.check(!s.errs.length, `${T}: no page errors`, s.errs.join(" | "));
      await s.ctx.close();
    }
  }
  if (ONLY.includes("E3") && S1v4file) {
    const T = "[emu 1.4.2] E3 all-v4 backup made on 2.0";
    const s = await openEmu(b, { emuPath: null, welcome: false });
    const r = await Q.restore(s.p, s.dlg, S1v4file);
    note(`${T} question: ${(r.dialogs || []).join(" // ")}`); note(`${T} result: ${r.msg}`);
    const { f: D1 } = await Q.backup(s.p, "e3-v4.json");
    const d = objDiff(S1v4, D1, [40, 41, 42]);
    L.check(/^Restored:/.test(r.msg) && !d.length, `${T}: a 2.0 backup whose songs were never saved on 2.0 (all v4) goes back to 1.4.2 whole, songs and setlist byte for byte (contract: they still play on 1.4.x)`, r.msg + " " + fmt(d));
    await s.ctx.close();
  }

  // ===================================================================================== E4
  if (ONLY.includes("E4") && S2) {
    const B = S2, b41 = Q.objOf(B, 41);
    const S = () => C.songsOf(Buffer.from(b41));
    const v5i = S().map((x, i) => (x[1] === 5 ? i : -1)).filter((i) => i >= 0);
    note(`E4 base: the unit's state after E2 (41 ${vers(B, 41)}); v5 records used: ${v5i.map((i) => i + 1).join(",")}`);
    const mk = (name, fn) => { const f = Q.clone(B); const g = fn(f) || f; return [name, Q.writeTmp(name + ".json", typeof g === "string" ? g : g)]; };
    const put = (f, s) => Q.setObj(f, 41, Buffer.concat(s));
    const cases = [
      [...mk("bad-crc", (f) => Q.setObj(f, 41, b41, { badCrc: true })), "badFile", ""],
      [...mk("truncated-consistent", (f) => Q.setObj(f, 41, b41.subarray(0, 3000))), "refuse", "QW-V20-F14"],
      [...mk("truncated-len", (f) => { Q.setObj(f, 41, b41.subarray(0, 3000)); f.objects.find((o) => o.id === 41).len = 3836; }), "badFile", ""],
      [...mk("odd-len-3837", (f) => Q.setObj(f, 41, Buffer.concat([b41, Buffer.from([0])]))), "refuse", "QW-V20-F14"],
      [...mk("bank-15-records", (f) => Q.setObj(f, 41, Buffer.concat([b41, b41.subarray(0, 274)]))), "refuse", "QW-V20-F14"],
      ["truncated-json", Q.writeTmp("truncated-json.json", JSON.stringify(B).slice(0, 30000)), "badFile", ""],
      [...mk("record-ver6", (f) => { const s = S(); s[v5i[0]][1] = 6; put(f, s); }), "refuse", "QW-V20-F15"],
      [...mk("record-ver3-in-3836", (f) => { const s = S(); s[v5i[1]][1] = 3; put(f, s); }), "refuse", "QW-V20-F15"],
      [...mk("file-version-99", (f) => { f.version = 99; }), "badFileOrWarn", "QW-V20-F15"],
      [...mk("file-songVer-9", (f) => { f.songVer = 9; }), "any", ""],
      [...mk("v5-pattern-25", (f) => { const s = S(); const r = s[v5i[6]]; const a = [...Array(16).keys()].find((n) => r[24 + n * 7] & 3); r[24 + a * 7 + 5] = 25; put(f, s); }), "refuse", "QW-V20-F15"],
      // (pattern 25 on an EMPTY place: the contract checks pattern for a sound's place; an empty place's other bytes are not listed)
      [...mk("v5-pattern-25-empty-place", (f) => { const s = S(); const r = s[v5i[0]]; const e = [...Array(16).keys()].find((n) => !(r[24 + n * 7] & 3)); r[24 + e * 7 + 5] = 25; put(f, s); }), "any", ""],
      [...mk("v5-half-layer", (f) => { const s = S(); const r = s[v5i[2]]; const a = [...Array(16).keys()].filter((n) => r[24 + n * 7] & 3); r[24 + a[0] * 7 + 6] = a[1] + 1; r[24 + a[1] * 7 + 6] = 0; put(f, s); }), "refuse", "QW-V20-F15"],
      [...mk("v5-arp-twice", (f) => { const s = S(); const r = s[v5i[3]]; const a = [...Array(16).keys()].find((n) => r[24 + n * 7] & 3); r.set([a + 1, 15, 0, 0, 0, 0, 0, 0, 0], 136); r.set([a + 1, 15, 0, 0, 0, 0, 0, 0, 0], 145); r[24 + a * 7] |= 64; put(f, s); }), "refuse", "QW-V20-F15"],
      [...mk("v5-f-bit2", (f) => { const s = S(); const r = s[v5i[4]]; const a = [...Array(16).keys()].find((n) => r[24 + n * 7] & 3); r[24 + a * 7] |= 4; put(f, s); }), "refuse", "QW-V20-F15"],
      [...mk("v5-layer-self", (f) => { const s = S(); const r = s[v5i[5]]; const a = [...Array(16).keys()].find((n) => r[24 + n * 7] & 3); r[24 + a * 7 + 6] = a + 1; put(f, s); }), "refuse", "QW-V20-F15"],
      [...mk("v5-arp-on-empty", (f) => { const s = S(); const r = s[v5i[6]]; let e = 15; while (e > 0 && (r[24 + e * 7] & 3)) e--; r.set([e + 1, 15, 0, 0, 0, 0, 0, 0, 0], 136 + 6 * 9); put(f, s); }), "refuse", "QW-V20-F15"],
      [...mk("v5-user-beyond-714", (f) => { const s = S(); const r = s[v5i[7]]; r[24] = 1; r[25] = 900 & 255; r[26] = 0x80 | (900 >> 8); put(f, s); }), "refuse", "QW-V20-F15"],
      [...mk("v5-engine-beyond", (f) => { const s = S(); const r = s[v5i[6]]; const a = [...Array(16).keys()].find((n) => (r[24 + n * 7] & 3) && !(r[24 + n * 7 + 2] & 0x80)); r[24 + a * 7 + 1] = 3; r[24 + a * 7 + 2] = 40; put(f, s); }), "accept", ""],
      [...mk("bank42-missing", (f) => { f.objects = f.objects.filter((o) => o.id !== 42); }), "any", ""],
      [...mk("bank41-empty-object", (f) => Q.setObj(f, 41, Buffer.alloc(0))), "any", ""],
    ];
    const runCase = async (lang, name, file, expect, fid) => {
      const T = `[emu 2.0 ${lang}] E4 ${name}${fid ? " " + fid : ""}`;
      const s = await openEmu(b, { lang });
      const r0 = await Q.restore(s.p, s.dlg, S2file);
      if (!/^(Restored|Restaurado)/.test(r0.msg)) note(`${T}: base restore said ${r0.msg}`);
      const { f: U0 } = await Q.backup(s.p, "e4-0.json");
      const card = await Q.chooseRestore(s.p, file);
      const btn = await s.p.$(`${Q.sec(3)} .restore button.primary`);
      let msg = await L.msg(s.p), q = "";
      if (btn) { const n0 = s.dlg.log.length; s.dlg.next = true; await btn.click(); await L.waitWork(s.p, 90000); await s.p.waitForTimeout(500); msg = await L.msg(s.p); q = s.dlg.log.slice(n0).map((d) => d.msg).join(" // "); }
      const { f: U1 } = await Q.backup(s.p, "e4-1.json");
      const d = objDiff(U0, U1, [40, 41, 42]);
      note(`${T}: ${btn ? "restored -> " : "chosen -> "}${msg}${q ? "  {question: " + q.slice(0, 200) + "}" : ""}  [unit: ${d.length ? fmt(d) + "; 41 " + vers(U1, 41) : "songs/setlist unchanged"}]`);
      const why = lang === "es" ? /(versi[oó]n|dañad|inválid|desconocid|patr[oó]n|capa|layer|arp|largo|2\.0)/i : /(version|damaged|invalid|unknown|pattern|layer|arp|length|2\.0)/i;
      if (expect === "badFile") {
        L.check(!btn && (lang === "es" ? /No es un respaldo|dañado/ : /not a LIVEnPERF backup|damaged/).test(msg), `${T}: refused when chosen, with a clear text`, msg.slice(-170));
        L.check(!d.length, `${T}: nothing written`, fmt(d));
      } else if (expect === "refuse") {
        L.check(!d.length, `${T}: the real unit's songs and setlist untouched`, fmt(d));
        L.check(!btn || why.test(msg.replace(/Refused by the FM-1|Rechazado por el FM-1/g, "")), `${T}: the message says why (damaged / unknown version / which check), not only "Refused by the FM-1"`, msg.slice(-200));
      } else if (expect === "badFileOrWarn") {
        L.check(!btn || why.test(q + msg), `${T}: a file of an unknown (newer) version is refused or at least warned about`, `${btn ? "restored without warning: " : ""}${msg.slice(-160)}`);
      } else if (expect === "accept") {
        L.check(/^(Restored|Restaurado):/.test(msg) && !/Refused|Rechaz/i.test(msg) && objDiff(Q.loadJson(file), U1, [41]).length === 0, `${T}: accepted and kept as sent (contract: a factory engine the model lacks is NOT refused, it plays INIT) QW-V20-F21`, msg.slice(-170) + " " + fmt(objDiff(Q.loadJson(file), U1, [41])));
      } else {
        const lost = d.filter((x) => x.id === 42 || x.id === 41);
        L.check(true, `${T}: (behaviour recorded) ${msg.slice(0, 160)}`);
        if (name === "v5-pattern-25-empty-place") note(`${T}: the unit ${d.length ? "KEPT" : "refused"} a record whose empty place holds pattern 25 (the demo refuses it: mock.js check5 "empty but bytes")`);
        if (name === "bank42-missing") L.check(!d.some((x) => x.id === 42), `${T}: a file without bank 42 does not erase the unit's bank 42 silently`, fmt(lost));
        if (name === "bank41-empty-object") L.check(!d.some((x) => x.id === 41) || /S01-S14|empty|vac/i.test(msg), `${T}: an empty bank 41 object: kept, or the message says S01-S14 were emptied`, fmt(lost) + " " + msg.slice(-120));
      }
      L.check(!s.errs.filter((e) => !/badFile/.test(e)).length && !s.eerrs.length, `${T}: no page errors`, [...s.errs, ...s.eerrs].join(" | "));
      await s.ctx.close();
    };
    for (const [name, file, expect, fid] of cases) await runCase("en", name, file, expect, fid);
    for (const [name, file, expect, fid] of cases) if (["bad-crc", "truncated-consistent", "record-ver6", "v5-pattern-25", "v5-half-layer"].includes(name)) await runCase("es", name, file, expect, fid);
  }

  // ===================================================================================== E5
  if (ONLY.includes("E5") && S2) {
    const SO = { scn: [40, 3496], ped: [3752, 3772], rmt: [3772, 3828], fad: [3828, 3840] };
    const part = (x, [a, z]) => (x && x.length >= z ? x.subarray(a, z) : Buffer.alloc(0));
    const take = async (s) => {
      const { f: Bk } = await Q.backup(s.p, "src.json");
      await L.tab(s.p, "backup");
      await s.p.click(`${Q.sec(1)} button.primary`); await L.waitWork(s.p, 60000); await s.p.waitForTimeout(300);
      const tm = await L.msg(s.p), have = await s.p.$eval(Q.sec(1), (x) => x.innerText);
      const [dl] = await Promise.all([s.p.waitForEvent("download"), s.p.locator(`${Q.sec(1)} button`, { hasText: /Save|Guardar/ }).first().click()]);
      const file = L.tmpFile("move.json", ""); await dl.saveAs(file);
      return { Bk, file, tm, have };
    };
    const send = async (s, file) => {
      const { f: D0 } = await Q.backup(s.p, "dst0.json");
      await L.tab(s.p, "backup");
      await s.p.setInputFiles(`${Q.sec(1)} input[type=file]`, file); await s.p.waitForTimeout(600);
      const have = await s.p.$eval(Q.sec(1), (x) => x.innerText);
      const n0 = s.dlg.log.length;
      await s.p.click(`${Q.sec(1)} button.primary`); await L.waitWork(s.p, 120000); await s.p.waitForTimeout(500);
      const q = s.dlg.log.slice(n0).map((d) => d.msg).join(" // "), msg = await L.msg(s.p);
      const { f: D1 } = await Q.backup(s.p, "dst1.json");
      return { D0, D1, have, q, msg };
    };
    // ---- FM-1 2.0 emulator (mixed v4/v5 songs) -> SMK-37 2.0 demo
    {
      const T = "[move emu FM-1 -> demo SMK]";
      const s = await openEmu(b);
      await Q.restore(s.p, s.dlg, S2file);
      const src = await take(s);
      const n = [41, 42].reduce((k, id) => k + C.songsOf(Q.objOf(src.Bk, id)).filter(C.isSong).length, 0);
      note(`${T} take: ${src.tm} | card: ${src.have.replace(/\s+/g, " ").slice(0, 300)}`);
      L.check(new RegExp(`\\b${n} songs`).test(src.have), `${T}: the card counts the ${n} songs (mixed v4/v5 bank)`, src.have.replace(/\s+/g, " ").slice(0, 200));
      await s.ctx.close();
      const d = await Q.open(b, "/editor/?demo&fw=2.0&board=1");
      const r = await send(d, src.file);
      note(`${T} question: ${r.q.replace(/\s+/g, " ").slice(0, 400)}`); note(`${T} result: ${r.msg}`);
      L.check(!/Refused|rechaz/i.test(r.msg), `${T}: sent, nothing refused`, r.msg);
      const sb = objDiff(src.Bk, r.D1, [41, 42]);
      L.check(!sb.length, `${T}: both song banks (v4 and v5 records) arrive on the SMK byte for byte`, fmt(sb));
      L.check(part(Q.objOf(r.D1, 40), SO.scn).equals(part(Q.objOf(src.Bk, 40), SO.scn)), `${T}: the setlist's parts arrive`);
      for (const k of ["ped", "rmt", "fad"]) L.check(part(Q.objOf(r.D1, 40), SO[k]).equals(part(Q.objOf(r.D0, 40), SO[k])), `${T}: the SMK's own ${k} map kept`);
      L.check(!/USR3[3-9]/.test(r.msg), `${T}: QW-V20-F13 no USER bank named USR33..USR37`, (r.msg.match(/[^,]*USR3[3-9][^,]*/) || [""])[0]);
      L.check(!d.errs.length, `${T}: no page errors`, d.errs.join(" | "));
      await d.ctx.close();
    }
    // ---- SMK-37 2.0 demo (a song on USER U600) -> FM-1 2.0 emulator
    for (const lang of ["en", "es"]) {
      const T = `[move demo SMK -> emu FM-1 ${lang}]`;
      const d = await Q.open(b, "/editor/?demo&fw=2.0&board=1", { lang });
      const { f: B } = await Q.backup(d.p, "smk0.json");
      const f = Q.clone(B), S = C.songsOf(Buffer.from(Q.objOf(B, 41)));
      const o = 24 + 9 * 7; S[0][o] = 1; S[0][o + 1] = 600 & 255; S[0][o + 2] = 0x80 | (600 >> 8); S[0][o + 3] = 100; S[0][o + 4] = 0; S[0][o + 5] = 0; S[0][o + 6] = 0;
      // and a v4 song (never saved on 2.0) in slot 14 of bank 41
      C.songsOf(Q.objOf(Q.loadJson(Q.FIX27), 41))[6].copy(S[13]);
      Q.setObj(f, 41, Buffer.concat(S));
      const rr = await Q.restore(d.p, d.dlg, Q.writeTmp("smk-u600.json", f));
      L.check(/^(Restored|Restaurado):/.test(rr.msg), `${T}: SMK demo prepared (song 1 place 10 = USER U600, slot 14 a v4 song)`, rr.msg);
      const src = await take(d);
      await d.ctx.close();
      const s = await openEmu(b, { lang });
      const r = await send(s, src.file);
      note(`${T} question: ${r.q.replace(/\s+/g, " ").slice(0, 500)}`); note(`${T} result: ${r.msg}`);
      L.check(/U600|U547/.test(r.q) && /silent|silencio|mud/i.test(r.q), `${T}: QW-V20-F18 the question says USER sounds past U546 do not fit on an FM-1 and the songs using them go silent (a fresh FM-1 with no USER sound yet)`, r.q.slice(0, 300));
      L.check(!/Refused|Rechazado/.test(r.msg), `${T}: QW-V20-F19 nothing refused by the real FM-1 (the demo's SYN kits object is filler, not a SYN kits block)`, (r.msg.match(/(Refused|Rechazado)[^.]*\./) || [""])[0]);
      L.check(/U5[0-9]{2}-U546|U505-U546/.test(r.msg) && !/U01-U24\b/.test(r.msg), `${T}: QW-V20-F13 the result labels the USER banks by 42 (U01-U42 ... U505-U546), the unit's layout`, (r.msg.match(/USER U01-U\d+/) || [""])[0]);
      const sb = objDiff(src.Bk, r.D1, [41, 42]);
      L.check(!sb.length, `${T}: both song banks arrive on the real 2.0 FM-1 byte for byte (U600 reference and the v4 song included; firmware accepts USER <= 714)`, fmt(sb) + " " + r.msg);
      L.check(Q.objOf(r.D1, 40).length === Q.objOf(r.D0, 40).length, `${T}: the FM-1's setlist keeps its length`);
      for (const k of ["ped", "rmt"]) L.check(part(Q.objOf(r.D1, 40), SO[k]).equals(part(Q.objOf(r.D0, 40), SO[k])), `${T}: the FM-1's own ${k} map kept`);
      L.check(!/USR3[3-9]/.test(r.msg), `${T}: QW-V20-F13 the result names no USER bank USR33..USR37`, (r.msg.match(/[^,]*USR3[3-9][^,]*/) || [""])[0]);
      L.check(!s.errs.length && !s.eerrs.length, `${T}: no page errors`, [...s.errs, ...s.eerrs].join(" | "));
      await s.ctx.close();
    }
  }
  await b.close(); L.done("qa-v20-format-emu");
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); L.done("qa-v20-format-emu"); });
