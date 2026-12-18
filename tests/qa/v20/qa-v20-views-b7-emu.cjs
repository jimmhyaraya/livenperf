// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0 (FINAL battery), case B7: the editor 2.0's views against the REAL 2.0 emulator (default /emu-v5e/, firmware
// 629ff74) through the editor's bridge, not the demo. What the editor shows is compared with the unit's own data (BK_GET,
// decoded with songcodec.cjs, independent of format.js) and with the unit's own screens (the same firmware run in node:
// qa-v20-emu-lib.cjs, LCD to PNG). Every edit is then sent and read back from the unit (BK_GET), so the 2.0 unit's own
// checks (lnp_bk_bank_ok) judge what the editor writes.
//   QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-views-b7-emu.cjs
//   env QA_EMU (default /emu-v5e/), EMU_WASM (node firmware, default docs/emu-v5e), QA_SHOTS (default capturas/)
// Prints "ok   - ..." / "FAIL - QW-V20-Vn ..." and "qa-v20-views-b7-emu: N ok, M FAIL". QA only: no product code touched.
process.env.QA_BASE = process.env.QA_BASE || "http://localhost:8767";
process.env.EMU_WASM = process.env.EMU_WASM || "/home/user/wt20/docs/emu-v5e/livenperf.wasm";
const L = require("../../../web/editor/test/qa/qa-set-lib.cjs");
const V = require("./qa-v20-views-lib.cjs");
const C = require("./songcodec.cjs");
const E = require("./qa-v20-emu-lib.cjs");
const fs = require("node:fs");
const SH = process.env.QA_SHOTS || "/mnt/project-files/livenperf/qa/editor-web/capturas/";
const ED = process.env.ED_JS || "/home/user/wt20/web/editor/js";
const EXT = 3764;   // setlist object 40: ext[] (ext[5] ALL MUTE = code ^ 0x80, ext[7] STOP's CC)
let ok = 0, bad = 0;
const check = (c, name, id = "", d) => { if (c) { ok++; console.log("ok   - " + name); } else { bad++; console.log("FAIL - " + (id ? id + " " : "") + name + (d !== undefined ? "  [" + (typeof d === "string" ? d : JSON.stringify(d)) + "]" : "")); } return !!c; };
const note = (s) => console.log("#    " + s);
const shotP = async (p, n) => { try { await p.screenshot({ path: SH + n, fullPage: true }); } catch (e) { note("shot: " + e.message); } };

// the unit's PEDAL MAP as its own screen shows it (GLO 7/11, firmware 629ff74, fresh unit): name, CC (null = OFF)
const UNIT_PED = [["SONG-", 20], ["SONG+", 21], ["PART-", 22], ["PART+", 23], ["TAP", 24], ["PART#", 25], ["SND-", 26], ["SND+", 27],
  ["LATCH", 28], ["DR MUTE", 29], ["PUNCH", 30], ["END", 31], ["DROP", 85], ["STOP", 80], ["ALL MUTE", null]];
// the unit's level as its MIX / SOUNDS pages show it (read on the 629ff74 LCD: 104 -> -4.0DB, 0 -> OFF, 127 -> 7.5DB,
// 64 -> -24DB, 90 -> -11DB, 100 -> -6.0DB; screenshot final-v-unit-mix-db.png)
const UNIT_DB = { 104: "-4.0DB", 0: "OFF", 127: "7.5DB", 64: "-24DB", 90: "-11DB", 100: "-6.0DB" };

(async () => {
  globalThis.btoa ??= (s) => Buffer.from(s, "binary").toString("base64");
  globalThis.atob ??= (s) => Buffer.from(s, "base64").toString("binary");
  const P = await import(ED + "/proto.js");
  const b = await L.launch();
  const { p, ctx, errs, dlg } = await L.editor(b, "/editor/", { wait: 800, viewport: { width: 1400, height: 1400 } });
  p.answers = []; p.dialogs = dlg.log;
  const { emu, eerrs } = await L.withEmu(p, ctx, { emuPath: process.env.QA_EMU || "/emu-v5e/", wait: 7000 });
  await L.emuTap(emu, "SAVE");
  let nid = 0;
  const sx = (bytes) => emu.evaluate(([bytes, id]) => new Promise((res) => {
    const on = (ev) => { const m = ev.data; if (m && m.lnp === "sysex-reply" && m.id === id) { removeEventListener("message", on); res(m.bytes); } };
    addEventListener("message", on); postMessage({ lnp: "sysex", id, bytes }, location.origin); setTimeout(() => res(null), 4000);
  }), [Array.from(bytes), "qb7" + (++nid)]);
  const rq = async ([cmd, args]) => { const out = await sx(P.frame(cmd, args)); for (const f of P.splitFrames(Uint8Array.from(out || []))) { const x = P.unframe(f); if (x && x.cmd === cmd) return x.a; } throw new Error("no answer " + cmd); };
  const obj = async (id) => Buffer.from(await P.bkRead(rq, (await P.bkList(rq)).find((x) => x.id === id)));
  const info = await P.readInfo(rq);
  check(info.lnp === 2 && info.songVer === 5, "bridge INFO from the 2.0 emulator: lnp 2, songVer 5", "", { lnp: info.lnp, songVer: info.songVer });

  // ---------------------------------------------------------------- A. a v5 song with every place value set, put by BK_PUT
  const b41 = await obj(41);
  const r = Buffer.from(C.songsOf(b41)[0]);
  r.fill(0, 12, 24); r.write("QA VIEWS", 12, "ascii");
  const LV = [104, 0, 127, 64, 90, 100, 0xFF, 50], PN = [0, -64, 63, -20, 5, 12, -128, 0];
  for (let n = 0; n < 16; n++) {
    const o = 24 + n * 7;
    if (n < 8) { r[o] = 1; r[o + 3] = LV[n]; r[o + 4] = PN[n] & 255; r[o + 5] = 0; r[o + 6] = 0; } else r.fill(0, o, o + 7);
  }
  r[24 + 1 * 7 + 5] = 5;                                // place 2: pattern P05
  r[24 + 2 * 7 + 6] = 4; r[24 + 3 * 7 + 6] = 3;         // places 3 <-> 4: LAYER (mutual)
  r[24 + 3 * 7] |= 0x80;                                // place 4 muted
  r.fill(0, 136, 199); r[24 + 4 * 7] |= 0x40; r[136] = 5; for (let k = 1; k < 9; k++) r[136 + k] = 0; r[137] = 15;   // place 5: MODE PAT, arp slot 1 (P_AMODE = PAT 15; 0 is refused)
  r[208] = 7; r[210] = 90; r[210 + 39] = (-10) & 255; r[210 + 40] = 1;   // drums: kit 7 (shown 8), level 90, pan -10, muted
  r.copy(b41, 274);
  let put = "ok"; try { await P.bkWrite(rq, 41, Uint8Array.from(b41)); } catch (e) { put = e.key || e.message; }
  check(put === "ok", "song QA VIEWS (S02) put on the 2.0 emulator by BK_PUT, accepted by its checks", "", put);
  const rec0 = C.v5(C.songsOf(await obj(41))[1]);

  // ---------------------------------------------------------------- B. Read: the song view = the unit's record
  await p.click("#bRead"); await L.waitWork(p, 60000); await p.waitForTimeout(1500);
  await V.tab(p, "set");
  await V.libPick(p, 1); await p.waitForTimeout(800);
  let t = await V.table(p);
  note("editor table: " + JSON.stringify(t.map((x) => [x.pos, x.name, x.level, x.pan, x.mute, x.pat, x.layer, x.mpat])));
  const exp = rec0.pl.map((q, n) => ({ n, q })).filter((x) => x.q.kind).map(({ n, q }) => ({ place: n, level: q.level === 0xFF ? "" : String(q.level), pan: q.pan === -128 ? "" : String(q.pan), mute: q.mute, pat: String(q.pattern), layer: q.layer === null ? "0" : String(q.layer + 1), mpat: q.pat }));
  const got = t.map((x) => ({ place: x.place, level: x.level, pan: x.pan, mute: x.mute, pat: x.pat, layer: x.layer, mpat: x.mpat }));
  const dif = exp.map((e, i) => Object.keys(e).filter((k) => String(e[k]) !== String((got[i] || {})[k])).map((k) => `#${i + 1}.${k} unit ${e[k]} / editor ${(got[i] || {})[k]}`)).flat();
  check(t.length === 8 && dif.length === 0, "song view of S02 = the unit's BK_GET record: 8 places, level / pan / mute / pattern / LAYER / MODE PAT", "", dif.join("; "));
  check(/8\/16/.test(await p.textContent("#sounds h2")), "sounds counter says 8/16 (the unit's record has 8 places)", "", (await p.textContent("#sounds h2")).trim());
  check(t[2].layerMark && t[3].layerMark, "places 3 <-> 4 marked as LAYER partners (as the unit's record, mutual)");
  const dr = await V.drums(p);
  check((dr.kitText === null ? dr.kit === "8" : dr.kit === "7") && dr.level === "90" && dr.pan === "-10" && dr.mute === true, "drums card = the unit's record (dkit 7 = the unit's KIT 8, level 90, pan -10, muted)", "", dr);
  note("drums card kit text: " + dr.kitText + " | groove: " + dr.grooveText);
  await shotP(p, "final-v-emu-songview.png");
  // E31 on the editor side: the unit shows these levels in dB on MIX / SOUNDS / EDIT, the editor in 0-127
  const lvTitle = await V.rows(p).nth(0).locator("td").nth(3).locator("input").evaluate((i) => (i.title || "") + " " + (i.placeholder || "") + " " + (i.closest("td").textContent || "") + " " + ((i.closest("table").querySelector("thead") || {}).textContent || ""));
  const shownDb = /dB/i.test(lvTitle);
  check(shownDb, "QW-V20-V18 level per place shown on the unit's scale (dB, as MIX / SOUNDS: 104 = -4.0DB, 0 = OFF, 127 = 7.5DB) or with its dB next to it", "QW-V20-V18",
    `editor ${t.slice(0, 6).map((x) => x.level).join(" / ")} ; unit ${LV.slice(0, 6).map((v) => UNIT_DB[v]).join(" / ")}`);
  // the unit's MIX page for the same record (node, same firmware): evidence
  {
    const u = await E.boot();
    const A = await E.editorApi(u);
    const nb = Buffer.from(await A.bkRead((await A.bkList()).find((x) => x.id === 41)));
    r.copy(nb, 0); await A.bkWrite(41, Uint8Array.from(nb)); u.run(1500);
    u.tap("SAVE"); u.tap("SAVE"); u.knob("PRESETS", 4); u.png(SH + "final-v-unit-mix-db.png");
    u.knob("K1", 1); u.png(SH + "final-v-unit-mix-db-2.png");
  }

  // ---------------------------------------------------------------- C. edits on S02 -> one change -> Send -> the unit
  const rows = V.rows(p), cell = (i, c) => rows.nth(i).locator("td").nth(c);
  const c0 = await V.changes(p);
  await cell(0, 3).locator("input").fill("90"); await cell(0, 3).locator("input").blur();
  await cell(0, 4).locator("input").fill("-30"); await cell(0, 4).locator("input").blur();
  await cell(5, 5).locator("input").check();
  await cell(1, 6).locator("select").selectOption("7");
  await cell(4, 7).locator("select").selectOption("6"); await p.waitForTimeout(300);   // place 5 <-> place 6 LAYER
  await cell(6, 8).locator("input").check(); await p.waitForTimeout(300);
  t = await V.table(p);
  check(t[4].layer === "6" && t[5].layer === "5", "LAYER 5 -> 6 picked: both show each other (mutual)", "", [t[4].layer, t[5].layer]);
  check(c0 === 0 && await V.changes(p) === 1, "six edits on one song: the marker says 1 change", "", `${c0} -> ${(await V.sendState(p)).text}`);
  await p.click("#bSend"); await L.waitWork(p, 60000); await p.waitForTimeout(1500);
  const ms = await L.msg(p);
  check(!/refus|rechaz/i.test(ms) && await V.changes(p) === 0, "Send to the 2.0 emulator: accepted, no change left", "", ms);
  let rec = C.v5(C.songsOf(await obj(41))[1]);
  const pl = rec.pl;
  const mutual = pl.every((q, i) => q.layer === null || (pl[q.layer] && pl[q.layer].layer === i));
  check(rec.ver === 5 && pl[0].level === 90 && pl[0].pan === -30 && pl[5].mute && pl[1].pattern === 7 && pl[4].layer === 5 && pl[5].layer === 4 && pl[6].pat && mutual,
    "unit's record after Send: level 90, pan -30, mute place 6, P07 place 2, LAYER 5<->6, MODE PAT place 7, layers mutual", "", pl.slice(0, 8).map((q) => [q.level, q.pan, q.mute, q.pattern, q.layer, q.pat]));
  check(rec.arp.length === pl.filter((q) => q.kind && q.pat).length && rec.arp.every((a) => pl[a.place].pat), "unit's record: one arp slot per MODE PAT place", "", rec.arp.map((a) => a.place));
  check(rec.dkit === 7 && rec.dp[0] === 90 && rec.dp[39] === -10 && rec.dp[40] === 1, "drums not touched: the unit's drums of S02 kept", "", [rec.dkit, rec.dp[0], rec.dp[39], rec.dp[40]]);

  // ---------------------------------------------------------------- D. drums edit: change marker (V4) and the unit
  await V.libPick(p, 1); await p.waitForTimeout(500);
  const d5 = p.locator("#drums5"), n0 = await V.changes(p);
  const kitIsNum = (await d5.locator("select").count()) === 1;   // (no kit names from the unit: KIT is a number 1-64, as the unit's KIT page shows dkit + 1)
  const num = (i) => d5.locator("input[type=number]").nth(kitIsNum ? i : i - 1);
  check(kitIsNum ? await num(0).inputValue() === "8" : true, "drums KIT shown as the unit's KIT page shows it (dkit 7 -> 8)", "", kitIsNum ? await num(0).inputValue() : "select");
  if (kitIsNum) { await num(0).fill("4"); await num(0).blur(); } else { await d5.locator("select").first().selectOption("3"); }
  await num(1).fill("70"); await num(1).blur();
  await d5.locator("input[type=checkbox]").uncheck(); await p.waitForTimeout(250);
  const n1 = await V.changes(p);
  check(n1 === n0 + 1, "drums of S02 edited (kit, level, mute; groove not touched): the marker grows by exactly 1", "QW-V20-V4", `${n0} -> ${n1}`);
  await d5.locator("select").last().selectOption({ index: 3 }); await p.waitForTimeout(250);
  const n2 = await V.changes(p);
  note(`groove of the same song changed too: marker ${n1} -> ${n2} (the groove lives in the setlist object, part 1)`);
  check(n2 === n1, "drums groove of the same song: still counted as that one song's change", "QW-V20-V4", `${n1} -> ${n2}`);
  await p.click("#bSend"); await L.waitWork(p, 60000); await p.waitForTimeout(1500);
  rec = C.v5(C.songsOf(await obj(41))[1]);
  check(rec.dkit === 3 && rec.dp[0] === 70 && rec.dp[40] === 0, "unit's record after Send: dkit 3 (KIT 4), drums level 70, not muted", "", [rec.dkit, rec.dp[0], rec.dp[40]]);
  // the kit range: the unit has 46 kits (its KIT page stops at 46; a record with dkit 63 shows KIT 46)
  if (kitIsNum) {
    await V.libPick(p, 1); await p.waitForTimeout(400);
    const k = p.locator("#drums5 input[type=number]").nth(0);
    const max = await k.getAttribute("max");
    await k.fill("60"); await k.blur(); await p.waitForTimeout(250);
    const shown = await k.inputValue();
    check(+max <= 46 && +shown <= 46, "drums KIT: the editor offers only the unit's kits (1-46; the unit's KIT page shows 46 for any higher kit)", "QW-V20-V20", `max ${max}, typed 60 -> ${shown}`);
    await p.click("#bSend"); await L.waitWork(p, 60000); await p.waitForTimeout(1500);
    rec = C.v5(C.songsOf(await obj(41))[1]);
    note(`KIT 60 typed and sent: unit's record dkit ${rec.dkit} (shown by the unit as KIT 46: final-v-unit-kit-high.png)`);
    const u = await E.boot(); const A = await E.editorApi(u);
    const kb = Buffer.from(await A.bkRead((await A.bkList()).find((x) => x.id === 41))); kb[208] = rec.dkit; await A.bkWrite(41, Uint8Array.from(kb)); u.run(1500);
    u.tap("SEQ"); u.run(500); u.knob("PRESETS", 2); u.png(SH + "final-v-unit-kit-high.png");
    await V.libPick(p, 1); await p.waitForTimeout(400);
    await p.locator("#drums5 input[type=number]").nth(0).fill("4"); await p.locator("#drums5 input[type=number]").nth(0).blur();
    await p.click("#bSend"); await L.waitWork(p, 60000); await p.waitForTimeout(1500);
  }
  // the drums level: the unit's KIT page shows it in % (100 -> 78.7 %), the editor 0-127
  const dlv = await p.locator("#drums5").evaluate((d) => d.textContent);
  check(/%|dB/i.test(dlv), "drums LEVEL shown on the unit's scale (its KIT page: 100 -> 78.7 %)", "QW-V20-V18", "editor: 0-127 number, no % / dB");

  // ---------------------------------------------------------------- E. MODE PAT max 7 on S01 (15 sounds) -> unit
  await V.libPick(p, 0); await p.waitForTimeout(600);
  t = await V.table(p);
  let refusal = "";
  for (let i = 0; i < t.length; i++) if (!(await cell(i, 8).locator("input").isChecked())) { await cell(i, 8).locator("input").click(); await p.waitForTimeout(150); const m = await L.msg(p); if (!refusal && /MODE PAT/.test(m)) refusal = m; }
  t = await V.table(p);
  check(t.filter((x) => x.mpat).length === 7, "MODE PAT clicked on all 15 sounds of S01: 7 kept (contract: arp[7])", "QW-V20-V3", t.filter((x) => x.mpat).length);
  check(/\b7\b/.test(refusal) && !/\b8\b/.test(refusal), "the refusal on the 8th says 7 (as the tip)", "QW-V20-V3", refusal);
  await p.click("#bSend"); await L.waitWork(p, 60000); await p.waitForTimeout(1500);
  rec = C.v5(C.songsOf(await obj(41))[0]);
  check(rec.pl.filter((q) => q.pat).length === 7 && rec.arp.length === 7, "unit's S01 after Send: 7 MODE PAT places, 7 arp slots (accepted by the unit)", "", [rec.pl.filter((q) => q.pat).length, rec.arp.length, await L.msg(p)]);

  // ---------------------------------------------------------------- F. To song (Sounds tab) and Duplicate, on the unit
  await V.tab(p, "sounds", 1500);
  const trow = p.locator("#sb tr", { hasText: "808 BOOM" }).first();
  if (await trow.count()) {
    await trow.locator("button", { hasText: /^To song$/ }).click(); await p.waitForTimeout(300);
    const uto = p.locator(".uto");
    const opts = await uto.locator("select").first().locator("option").allTextContents();
    const si = opts.findIndex((o) => /QA VIEWS/.test(o));
    await uto.locator("select").first().selectOption({ index: Math.max(0, si) });
    await uto.locator("select").nth(1).selectOption("-1"); await p.waitForTimeout(200);
    await uto.locator("button", { hasText: /Put/ }).click(); await p.waitForTimeout(500);
    note("To song: " + await L.msg(p));
    await p.click("#bSend"); await L.waitWork(p, 60000); await p.waitForTimeout(1500);
    rec = C.v5(C.songsOf(await obj(41))[1]);
    check(rec.pl[8].kind === 1 && rec.pl[8].engine === 0 && rec.pl.filter((q) => q.kind).length === 9, "To song 808 BOOM -> QA VIEWS, first empty place: the unit's record has it in place 9 (9 sounds)", "", rec.pl.map((q) => q.kind ? `${q.engine}/${q.preset}` : "-").join(" "));
    await V.tab(p, "sounds", 1500);
    const used = (await p.locator("#sb tr", { hasText: "808 BOOM" }).first().textContent()).replace(/\s+/g, " ");
    check(/QA VIEWS/.test(used), "Sounds tab: 808 BOOM now says it is used in S02 QA VIEWS", "", used);
  } else check(false, "Sounds tab lists 808 BOOM (factory, unit's list)");
  await V.tab(p, "set");
  await V.libPick(p, 1); await p.waitForTimeout(500);
  const s2t = await V.table(p), s2d = await V.drums(p);
  await p.locator("#song select").first().selectOption({ label: "S05" }); await p.waitForTimeout(600);
  await p.click("#bSend"); await L.waitWork(p, 60000); await p.waitForTimeout(1500);
  const bk = await obj(41);
  const a = C.songsOf(bk)[1], d = C.songsOf(bk)[4];
  check(d[1] === 5 && Buffer.compare(a.slice(24, 274), d.slice(24, 274)) === 0 && C.v5(d).name === "QA VIEWS", "Duplicate S02 -> S05, Send: the unit's S05 is S02 (16 places, arp, drums) byte for byte", "", C.v5(d).name);
  const so = await obj(40);
  const F = await import(ED + "/format.js");
  const sod = F.decodeSetobj(Uint8Array.from(so));
  check(sod.scn[4] && sod.scn[4][0] && sod.scn[1][0] && sod.scn[4][0].drum === sod.scn[1][0].drum, "Duplicate: S05's groove (setlist part 1) = S02's on the unit", "", [sod.scn[1][0] && sod.scn[1][0].drum, sod.scn[4][0] && sod.scn[4][0].drum]);
  note(`S02 had ${s2t.length} sounds, kit ${s2d.kit}`);

  // ---------------------------------------------------------------- G. pedals: the editor vs the unit's PEDAL MAP
  await V.tab(p, "pedals", 1800);
  const ped = await p.$$eval("main table tr", (trs) => trs.map((tr) => { const td = tr.querySelectorAll("td"); if (td.length < 2 || !td[0].querySelector("b")) return null; const s = td[1].querySelector("select"), i = td[1].querySelector("input"); return { nm: td[0].querySelector("b").textContent.trim(), mode: s ? s.selectedOptions[0].textContent.trim() : "", v: i ? i.value : "" }; }).filter(Boolean));
  note("editor pedals: " + ped.map((x) => `${x.nm} ${x.mode}${x.mode === "OFF" ? "" : " " + x.v}`).join(", "));
  const pedRows = ped.slice(0, 15);
  check(pedRows.length === 15 && UNIT_PED.every(([n], i) => pedRows[i].nm === n), "pedal page: 15 actions named and ordered as the unit's GLO > PEDAL MAP (… LATCH, DR MUTE, PUNCH, END, DROP, STOP, ALL MUTE)", "", pedRows.map((x) => x.nm).join(","));
  const ccDiff = UNIT_PED.map(([n, c], i) => { const x = pedRows[i] || {}; const shown = x.mode === "OFF" ? null : x.mode === "CC" ? +x.v : `${x.mode} ${x.v}`; return shown === c ? null : `${n}: unit ${c === null ? "OFF" : "C" + c}, editor ${x.mode} ${x.v}`; }).filter(Boolean);
  check(ccDiff.length === 0, "pedal page: each action's message = the unit's PEDAL MAP (STOP C80, ALL MUTE OFF, DROP C85 ...)", "QW-V20-V19", ccDiff.join("; "));
  // change STOP to CC 81, ALL MUTE to CC 90: Send -> setlist ext[7] / ext[5] -> the unit's own screen
  const prow = (nm) => p.locator("main table tr", { has: p.locator("td:first-child b", { hasText: new RegExp("^" + nm + "$") }) }).first();
  await prow("STOP").locator("input").fill("81"); await prow("STOP").locator("input").blur();
  await prow("ALL MUTE").locator("select").selectOption({ label: "CC" }).catch(() => {});
  await prow("ALL MUTE").locator("input").fill("90"); await prow("ALL MUTE").locator("input").blur(); await p.waitForTimeout(300);
  check(await V.changes(p) === 1, "STOP and ALL MUTE edited: the marker says 1 change (the set object)", "", (await V.sendState(p)).text);
  await p.click("#bSend"); await L.waitWork(p, 60000); await p.waitForTimeout(1500);
  const so2 = await obj(40);
  check(so2[EXT + 7] === 81 && so2[EXT + 5] === (90 ^ 0x80), "Send: the unit's setlist object has STOP CC 81 (ext[7]) and ALL MUTE CC 90 (ext[5] = 90 ^ 0x80)", "", [so2[EXT + 7], so2[EXT + 5]]);
  {
    const u = await E.boot(); const A = await E.editorApi(u);
    await A.bkWrite(40, Uint8Array.from(so2)); u.run(800);
    u.tap("GLO"); u.knob("PRESETS", 6); u.png(SH + "final-v-unit-pedalmap-after-send.png");
    const u0 = await E.boot(); u0.tap("GLO"); u0.knob("PRESETS", 6);
    check(u.hash([120, 100, 240, 230]) !== u0.hash([120, 100, 240, 230]), "the unit's own GLO > PEDAL MAP changes after the editor's Send (STOP C81, ALL MUTE C90: final-v-unit-pedalmap-after-send.png)");
  }
  await shotP(p, "final-v-emu-pedals.png");
  // read again: the editor shows what the unit has
  await p.click("#bRead"); await L.waitWork(p, 60000); await p.waitForTimeout(1500);
  await V.tab(p, "pedals", 1500);
  const st = await prow("STOP").locator("input").inputValue(), am = await prow("ALL MUTE").locator("input").inputValue();
  check(st === "81" && am === "90", "after Read: the pedal page shows STOP 81, ALL MUTE 90 (from the unit)", "", [st, am]);

  // ---------------------------------------------------------------- H. Device page vs GLO > PLAYER CH (fresh unit)
  await V.tab(p, "device", 2500);
  const dev = await V.pageText(p, "main");
  const tch = await p.evaluate(() => { const o = {}; document.querySelectorAll("main label.f").forEach((l) => { const s = l.querySelector("select"), t = (l.querySelector("span") || {}).textContent; if (s && /^(PLAYER [123]|DRUMS)$/.test((t || "").trim())) o[t.trim()] = s.selectedOptions[0].textContent.trim(); }); return o; });
  check(tch["PLAYER 1"] === "1" && tch["PLAYER 2"] === "2" && tch["PLAYER 3"] === "3" && tch.DRUMS === "10", "Device page: PLAYER 1-3 / DRUMS = the unit's PLAYER CH (P1 1, P2 2, P3 3, DR 10)", "QW-V20-V17", tch);
  check(!dev.some((s) => /\bT[123]\b|TRACK/.test(s)), "Device page: no T1-T3 / TRACK wording on 2.0", "QW-V20-V17", dev.filter((s) => /\bT[123]\b|TRACK/.test(s)).join(" | "));
  check(dev.some((s) => /⚠ PLAYER 1/.test(s)), "Device page warns PLAYER 1 = PLAY's channel (unit: \"P1 = PLAY CH: NO OWN INPUT\")", "QW-V20-V17", dev.filter((s) => /⚠/.test(s)).join(" | "));
  await shotP(p, "final-v-emu-device.png");

  // ---------------------------------------------------------------- I. Import .lnpsound into a song, then Read without Send (V10)
  {
    const snd = (name) => ({ name, kind: 1, engine: "ANALOG", np: 71, p: Array.from({ length: 71 }, (_, i) => (i === 0 ? 100 : 0)), cat: "PAD", pat: [] });
    const file = JSON.stringify({ format: "livenperf-sound", version: 1, from: { firmware: "2.0", board: 0, pcount: 71 }, sounds: [snd("QA EMU A"), snd("QA EMU B")] });
    const userCount = async () => { await V.tab(p, "users", 2000); const t = (await V.pageText(p, "main")).find((x) => /USER sound\(s\) on the unit|sonido\(s\) USER en el equipo/.test(x)) || ""; const m = t.match(/(\d+) USER/); return m ? +m[1] : -1; };
    const u0 = await userCount();
    await V.tab(p, "set"); await V.libPick(p, 2); await p.waitForTimeout(500);   // (a song with a sound list; S01 if this one shows none)
    if (!(await p.locator("#sounds label.btn input[type=file]").count())) { await V.libPick(p, 0); await p.waitForTimeout(500); }
    const nA = (await V.table(p)).length;
    await p.locator("#sounds label.btn input[type=file]").setInputFiles({ name: "qa.lnpsound", mimeType: "application/json", buffer: Buffer.from(file) });
    await p.waitForTimeout(6000); await L.waitWork(p, 60000);
    const nB = (await V.table(p)).length, mi = await L.msg(p);
    note(`import on the emulator: ${nA} -> ${nB} sounds ("${mi}")`);
    const ulist = await P.bkList(rq);
    note("unit objects after import (before Send): " + ulist.length);
    dlg.next = true;
    await p.click("#bRead"); await L.waitWork(p, 60000); await p.waitForTimeout(1500);
    const u1 = await userCount();
    await V.tab(p, "sounds", 2000);
    const orphan = ((await p.locator("#sb tr", { hasText: "QA EMU A" }).first().textContent().catch(() => "")) || "").replace(/\s+/g, " ");
    note(`USER on the unit ${u0} -> ${u1}; row of QA EMU A: "${orphan.slice(0, 120)}"`);
    check(!(u1 === u0 + 2 && !/\bin S\d\d|\bIN \d+ SONG/i.test(orphan)),   // (redesign: the row no longer says "not in any song"; unused = no song named)
      "Import into a song, then Read without Send (2.0 emulator): the imported USER sounds are not left on the unit used by no song", "QW-V20-V10", `USER on the unit ${u0} -> ${u1}; ${orphan.slice(0, 80)}`);
  }

  check(!errs.filter((e) => !/Failed to (load resource|fetch)|community|supabase/i.test(e)).length && !eerrs.length, "no page errors (editor, emulator)", "", errs.concat(eerrs).join(" | "));
  console.log(`qa-v20-views-b7-emu: ${ok} ok, ${bad} FAIL`);
  await b.close();
  process.exit(bad ? 1 : 0);
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); console.log(`qa-v20-views-b7-emu: ${ok} ok, ${bad + 1} FAIL`); process.exit(1); });
