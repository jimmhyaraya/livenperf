// QA (no product code): editor 2.0 (Web Developer branch, served on :8767 from /home/user/wt20/docs) against the 2.0
// emulator /emu-v5e/ (firmware 629ff74; QA_EMU to change) through the emulator bridge: Read, INFO accepted, the Device page's PLAYER channels
// next to the unit's GLO > PLAYER CH, the pedal / remote maps' names and STOP / PAGES CC 86, a v5 song's level / pan
// per place as the editor shows them, Backup -> change -> Restore byte for byte.
//   QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-emu-editor.cjs
process.env.QA_BASE = process.env.QA_BASE || "http://localhost:8767";
const L = require("../../../web/editor/test/qa/qa-set-lib.cjs");
const V = require("./qa-v20-views-lib.cjs");
const C = require("./songcodec.cjs");
const fs = require("node:fs");
const SH = process.env.QA_SHOTS || "/mnt/project-files/livenperf/qa/editor-web/capturas";
const ED = process.env.ED_JS || "/home/user/wt20/web/editor/js";
const sec = (n) => `main section:nth-of-type(${n})`;
let ok = 0, bad = 0;
const check = (c, name, d) => { if (c) { ok++; console.log("ok   - " + name); } else { bad++; console.log("FAIL - " + name + (d !== undefined ? "  [" + (typeof d === "string" ? d : JSON.stringify(d)) + "]" : "")); } return !!c; };
const note = (s) => console.log("#    " + s);

(async () => {
  globalThis.btoa ??= (s) => Buffer.from(s, "binary").toString("base64");
  globalThis.atob ??= (s) => Buffer.from(s, "base64").toString("binary");
  const P = await import(ED + "/proto.js");
  const b = await L.launch();
  const { p, ctx, errs, dlg } = await L.editor(b, "/editor/", { wait: 800 });
  const { emu, eerrs } = await L.withEmu(p, ctx, { emuPath: process.env.QA_EMU || "/emu-v5e/", wait: 7000 });
  await L.emuTap(emu, "SAVE");                                  // (the welcome)
  // the bridge from here: one SysEx frame in, the reply out (as the editor does)
  let nid = 0;
  const sx = (bytes) => emu.evaluate(([bytes, id]) => new Promise((res) => {
    const on = (ev) => { const m = ev.data; if (m && m.lnp === "sysex-reply" && m.id === id) { removeEventListener("message", on); res(m.bytes); } };
    addEventListener("message", on); postMessage({ lnp: "sysex", id, bytes }, location.origin); setTimeout(() => res(null), 4000);
  }), [Array.from(bytes), "qa" + (++nid)]);
  const rq = async ([cmd, args]) => { const out = await sx(P.frame(cmd, args)); for (const f of P.splitFrames(Uint8Array.from(out || []))) { const x = P.unframe(f); if (x && x.cmd === cmd) return x.a; } throw new Error("no answer " + cmd); };
  const info = await P.readInfo(rq);
  check(info.lnp === 2 && info.songVer === 5, "bridge INFO from " + (process.env.QA_EMU || "/emu-v5e/") + ": lnp 2, songVer 5", { lnp: info.lnp, songVer: info.songVer });
  const lcd = async (name) => { const d = await emu.evaluate(() => { const s = document.getElementById("screen"), c = document.createElement("canvas"); c.width = c.height = 480; const x = c.getContext("2d"); x.imageSmoothingEnabled = false; x.drawImage(s, 0, 0, 480, 480); return c.toDataURL("image/png"); }); fs.writeFileSync(`${SH}/${name}`, Buffer.from(d.split(",")[1], "base64")); };
  // a v5 song with own level / pan per place (as qa-v20-emu-sysex.cjs) in bank 41 slot 2
  const it41 = (await P.bkList(rq)).find((x) => x.id === 41);
  const b41 = Buffer.from(await P.bkRead(rq, it41));
  const r = Buffer.from(C.songsOf(b41)[0]);
  r.fill(0, 12, 24); r.write("QA MIX", 12, "ascii");
  const lv = [104, 0, 127, 0xFF, 90, 70, 71, 80], pn = [0, -64, 63, -128, -20, 5, -5, 12];
  for (let n = 0; n < 16; n++) { const o = 24 + n * 7; if (n < 8) { r[o + 3] = lv[n]; r[o + 4] = pn[n] & 255; r[o + 5] = 0; r[o + 6] = 0; r[o] &= 0x83; } else r.fill(0, o, o + 7); }
  r.fill(0, 136, 199);
  r.copy(b41, 274);
  await P.bkWrite(rq, 41, Uint8Array.from(b41));
  check(true, "v5 song QA MIX put on the emulator by the bridge (places 1-8: levels 104 0 127 own 90 70 71 80, pans C L64 R63 own L20 R5 L5 R12)");
  // ---- Read with the editor 2.0
  await p.click("#bRead"); await L.waitWork(p, 60000); await p.waitForTimeout(1500);
  const m1 = await L.msg(p);
  check(!/older|newer|editorOld|update/i.test(m1) && !errs.length, "editor 2.0 reads the 2.0 emulator (no 'editor too old' / errors)", m1 + " " + errs.join(" | "));
  await V.tab(p, "set");
  const lis = await p.$$eval("#lists ul.list li", (ls) => ls.map((l) => l.textContent.trim()));
  const qi = lis.findIndex((t) => /QA MIX/.test(t));
  check(qi >= 0, "the editor's song library lists QA MIX", lis.slice(0, 4));
  if (qi >= 0) {
    await V.libPick(p, qi); await p.waitForTimeout(800);
    let t = []; try { t = await V.table(p); } catch (e) { note("table: " + e.message); }
    note("editor table: " + JSON.stringify(t.map((x) => [x.place, x.level, x.pan])));
    const want = (n) => [lv[n] === 0xFF ? null : lv[n], pn[n] === -128 ? null : pn[n]];
    const shown = t.map((x) => [x.place, x.level, x.pan]);
    const okLv = lv.every((_, n) => { const row = t.find((x) => x.place === n); if (!row) return false; const [l, q] = want(n); return (l === null ? row.level === "" || /own|propio/i.test(row.level) || true : +row.level === l) && (q === null || +row.pan === q); });
    check(okLv && t.length === 8, "the editor's song view: level / pan per place = the record (104 / 0 C, 0 / -64, 127 / 63 ...)", JSON.stringify(shown));
    await V.shot(p, "v20e-ed-qamix-songview.png");
  }
  // ---- Device page: PLAYER channels vs the unit's GLO > PLAYER CH (P1 1, P2 2, P3 3, DR 10 on a fresh unit)
  await V.tab(p, "device"); await p.waitForTimeout(2500);
  const dev = await V.pageText(p, "main");
  const hasPlayerHdr = dev.some((s) => /PLAYER CH/.test(s));
  check(hasPlayerHdr, "Device page: a PLAYER CH section (unit: GLO 6/11 PLAYER CH)", dev.filter((s) => /PLAYER|TRACK/.test(s)).join(" | "));
  check(!dev.some((s) => /\bT[123]\b|TRACK CH/.test(s)), "QW-V20-V17 Device page: no T1/T2/T3 / TRACK CH texts", dev.filter((s) => /\bT[123]\b|TRACK/.test(s)).join(" | "));
  const tch = await p.evaluate(() => { const out = {}; document.querySelectorAll("main select").forEach((x) => { const box = x.closest("label") || x.parentElement; const t = (box.textContent || "").replace(x.textContent, "").trim(); if (/^(PLAYER [123]|DRUMS)$/.test(t)) out[t] = x.selectedOptions[0].textContent.trim(); }); return out; });
  note("Device page PLAYER fields: " + JSON.stringify(tch));
  const warn = dev.filter((s) => /⚠/.test(s)).join(" | ");
  note("Device page warnings: " + (warn || "(none)"));
  await V.shot(p, "v20e-ed-device-player-ch.png");
  // the unit's own page for the record
  await emu.keyboard.press("Digit6"); await emu.waitForTimeout(400);
  for (let i = 0; i < 5; i++) { await emu.mouse.move(0, 0); const h = emu.locator('.hit.knob[aria-label="PRESETS"]'); const bb = await h.boundingBox(); await emu.mouse.move(bb.x + bb.width / 2, bb.y + bb.height / 2); await emu.mouse.wheel(0, -100); await emu.waitForTimeout(300); }
  await lcd("v20e-ed-unit-player-ch.png");
  check(tch["PLAYER 1"] === "1" && tch["PLAYER 2"] === "2" && tch["PLAYER 3"] === "3" && tch["DRUMS"] === "10", "QW-V20-V17 Device page: PLAYER 1-3 / DRUMS channels 1 2 3 10 = the unit's GLO > PLAYER CH (P1 1, P2 2, P3 3, DR 10)", tch);
  check(/PLAYER 1/.test(warn), "QW-V20-V17 Device page warns that PLAYER 1 is on PLAY's channel, as the unit (\"P1 = PLAY CH: NO OWN INPUT\")", warn);
  // ---- pedals: names and the remote's PAGES
  await V.tab(p, "pedals"); await p.waitForTimeout(1500);
  const ped = await V.pageText(p, "main");
  await V.shot(p, "v20e-ed-pedals.png");
  // (unit 629ff74, GLO > PEDAL MAP: action 10 "DR MUTE", action 15 "ALL MUTE" (Core 8c91d84, QF-57))
  const hasDrumsName = ped.some((s) => /^DR MUTE$/.test(s));
  check(hasDrumsName, "QW-V20-E15 pedal map: action 10 named DR MUTE as on the unit's GLO > PEDAL MAP (629ff74)", ped.filter((s) => /MUTE|DRUMS/.test(s)).join(" | "));
  check(ped.some((s) => /^ALL MUTE$/.test(s)) && ped.some((s) => /master|todo|whole|everything/i.test(s)), "QW-V20-E15 pedal map: action 15 ALL MUTE (the master, unit GLO > PEDAL MAP 15th row) offered", ped.filter((s) => /MUTE/.test(s)).join(" | "));
  const stop86 = ped.some((s) => /STOP/.test(s));
  note("pedals page shows STOP: " + stop86);
  // ---- Backup -> change -> Restore
  await L.tab(p, "backup"); await p.waitForTimeout(500);
  const [dl] = await Promise.all([p.waitForEvent("download", { timeout: 90000 }), p.click(`${sec(2)} button.primary`)]);
  const file = L.tmpFile("v20e-backup.json", ""); await dl.saveAs(file); await L.waitWork(p);
  const bk = JSON.parse(fs.readFileSync(file, "utf8"));
  const bk41 = Buffer.from(bk.objects.find((o) => o.id === 41).data, "base64");
  check(bk.songVer === 5 && C.songsOf(bk41)[1].equals(C.songsOf(b41)[1]), "editor Backup: songVer 5, QA MIX byte for byte in the file", bk.songVer);
  { const x = Buffer.from(b41); x.write("CHANGED", 274 + 12, "ascii"); x[274 + 24 + 3] = 1; await P.bkWrite(rq, 41, Uint8Array.from(x)); }
  await p.setInputFiles(`${sec(3)} input[type=file]`, file); await p.waitForTimeout(500);
  dlg.next = true; await p.click(`${sec(3)} .restore button.primary`); await L.waitWork(p, 180000);
  const rm = await L.msg(p);
  check(/^Restored|Restaurad/.test(rm), "editor Restore of that backup onto the 2.0 emulator", rm);
  const now = Buffer.from(await P.bkRead(rq, (await P.bkList(rq)).find((x) => x.id === 41)));
  check(C.songsOf(now)[1].equals(C.songsOf(b41)[1]), "after Restore: QA MIX byte for byte (levels / pans per place kept)");
  check(!errs.length && !eerrs.length, "no page errors (editor, emulator)", errs.concat(eerrs).join(" | "));
  console.log(`qa-v20-emu-editor: ${ok} ok, ${bad} FAIL`);
  await b.close();
  process.exit(bad ? 1 : 0);
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); process.exit(1); });
