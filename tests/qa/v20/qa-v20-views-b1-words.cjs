// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0, case B1: on a 2.0 unit no text, column, filter, tip, help, remote map or Device page names T1/T2/T3 or a
// "track" (EN and ES, FM-1 and SMK-37); the rendered DOM of every tab and of the panels the 2.0 song view opens is
// searched (text + title/aria-label/placeholder). 1.4.1 is the control (tracks are still valid there), and the labels
// the editor shows for the unit's own pages (GLO > MIDI, pedals) are compared with what the unit has.
// Run: NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-views-b1-words.cjs   (FINAL battery: unit facts from emu-v5e = firmware 629ff74; env EMU_WASM)
const L = require("./qa-v20-views-lib.cjs");
const { check, info } = L;
const fs = require("node:fs");
const TRACK = /\bT[123]\b|\btracks?\b|\bpistas?\b|\bTRK\b|\bDR\b|TRACK/i;
const OK_TRACK = [/\.mid file: one of its tracks/i, /archivo \.mid: una de sus pistas/i, /^DR MAP$/, /SONG\+TRACKS/, /^DR MUTE$/];   // (DR MUTE: the 2.0 unit's own pedal action name, GLO > PEDAL MAP, firmware 629ff74)   // (a MIDI file's own tracks; DR MAP = the GM drum map option; SONG+TRACKS = the SMK pad mode's name, kept by the contract 3)
const PLAYER = /\bPLAYER\s*[123]\b|\bplayer\b|reproductor/i;

async function sweep(p, label) {
  const hits = new Map();
  const add = (where, arr) => arr.forEach((s) => { if (TRACK.test(s) && !OK_TRACK.some((r) => r.test(s))) { const k = s.slice(0, 160); if (!hits.has(k)) hits.set(k, where); } });
  const tabs = await p.$$eval("#tabs button", (bs) => bs.map((b) => b.dataset.tab));
  for (const t of tabs) {
    await L.tab(p, t, 1300);
    await p.evaluate(() => document.querySelectorAll("details").forEach((d) => { d.open = true; }));
    await p.waitForTimeout(150);
    add(t, await L.pageText(p));
  }
  // the 2.0 song view's panels
  await L.tab(p, "set");
  if (await p.locator("#bAdd5").count()) {
    await p.click("#bAdd5"); await p.waitForTimeout(900); add("set:+Add sound", await L.pageText(p, "#sounds"));
    await p.locator("#sounds h2 button", { hasText: /Sounds(…|\.\.\.)|Sonidos(…|\.\.\.)/ }).click(); await p.waitForTimeout(900); add("set:Sounds…", await L.pageText(p, "#sounds"));
    await p.locator("#sounds h2 button", { hasText: /Copy to songs|Copiar a canciones/ }).click(); await p.waitForTimeout(500); add("set:Copy to songs", await L.pageText(p, "#sounds"));
    await L.rows(p).nth(0).locator("button.hear").click(); await p.waitForTimeout(900); add("set:Hear msg", [await L.msg(p)]);
    await L.rows(p).nth(0).locator("button.hear").click(); await p.waitForTimeout(500);
    await L.rows(p).nth(1).locator("button", { hasText: /Replace|Cambiar|Reemplazar/ }).click(); await p.waitForTimeout(900); add("set:Replace…", await L.pageText(p, "#sounds"));
  }
  // Sounds tab: To song panel
  await L.tab(p, "sounds", 1500);
  const ts = p.locator("button", { hasText: /^(To song|A canción)$/ }).first();
  if (await ts.count()) { await ts.click(); await p.waitForTimeout(600); add("sounds:To song", await L.pageText(p)); }
  // Library: Edit a USER sound (the sound editor)
  await L.tab(p, "users", 1500);
  const ed = p.locator("button", { hasText: /^(Edit|Editar)$/ }).first();
  if (await ed.count()) { await ed.click(); await p.waitForTimeout(2500); add("users:Edit", await L.pageText(p)); const dn = p.locator("button", { hasText: /^(Done|Listo|Close|Cerrar)$/ }).first(); if (await dn.count()) { await dn.click(); await p.waitForTimeout(800); } }
  return hits;
}

(async () => {
  const all = {};
  for (const [fw, board] of [["2.0", 0], ["2.0", 1], ["1.4.1", 0]]) for (const lang of ["en", "es"]) {
    const p = await L.open(fw, { lang, board });
    const hits = await sweep(p, fw);
    const k = `${fw}${board ? " SMK" : ""} ${lang.toUpperCase()}`;
    all[k] = hits;
    if (fw === "2.0") {
      const list = [...hits].map(([s, w]) => `[${w}] ${s}`);
      check(list.length === 0, `B1 ${k}: no T1/T2/T3/DR/track wording in any tab or 2.0 panel`, "QW-V20-V17", list.slice(0, 8).join(" || ") + (list.length > 8 ? ` (+${list.length - 8})` : ""));
      list.forEach((x) => info(x));
      if (!board && lang === "en") { await L.tab(p, "device", 1500); await L.shot(p, "v20-b1-device-glo-midi.png"); }
    } else {
      check(hits.size > 0, `control ${k}: a 1.4.1 unit still shows its tracks (${hits.size} texts)`);
    }
    check(p.errs.length === 0, `${k}: no page errors`, "", p.errs.join(" | "));
    await p.context().close();
  }

  // ---- GLO > MIDI: the editor's labels vs the unit's own page (the emulators' firmware strings). Unit facts (real 2.0
  // emulator /emu-v5/, build 0ab5938): its page is "PLAYER CH" with P1-P3 and DR (so "PLAYER CH" / players on 2.0 is
  // right); the 1.4 emulator's is "TRACK CH MULTI" with T1-T3 / DR.
  const wasm = (f) => { try { return fs.readFileSync(f).toString("latin1"); } catch { return ""; } };
  const w20 = wasm(process.env.EMU_WASM || "/home/user/wt20/docs/emu-v5e/livenperf.wasm"), w14 = wasm("/home/user/wt20/docs/emu/livenperf.wasm");
  info(`emulator 2.0 (emu-v5) firmware: PLAYER CH ${w20.includes("PLAYER CH")}, TRACK CH MULTI ${w20.includes("TRACK CH MULTI")}, PART- ${w20.includes("PART-")}; emulator 1.4: TRACK CH MULTI ${w14.includes("TRACK CH MULTI")}`);
  for (const fw of ["2.0", "1.4.1"]) {
    const p = await L.open(fw);
    await L.tab(p, "device", 2000);
    const txt = (await L.pageText(p, "main")).join("\n");
    const ed = /PLAYER CH/.test(txt) ? "PLAYER CH" : /TRACK CH MULTI/.test(txt) ? "TRACK CH MULTI" : "?";
    const fields = await p.evaluate(() => [...document.querySelectorAll("main label.f > span:first-child")].map((x) => x.textContent.trim()).filter((t) => /^(T[123]|DR|DRUMS|P[123]|PLAYER [123])$/.test(t)));
    if (fw === "2.0") {
      check(ed === "PLAYER CH" && w20.includes("PLAYER CH"), "B4 2.0 Device: the channels page is named as the unit's (PLAYER CH, emu-v5e 629ff74)", "QW-V20-V5", `editor: ${ed}`);
      check(fields.length >= 4 && !fields.some((t) => /^T[123]$/.test(t)), "B1/B4 2.0 Device: the player channel fields are the unit's players (P1-P3 / PLAYER 1-3, DR / DRUMS), not T1/T2/T3", "QW-V20-V17", fields.join(","));
      const warnT = txt.split("\n").filter((x) => x.trim().length > 3 && /\bT[123]\b/.test(x));
      check(warnT.length === 0, "2.0 Device: no warning / note names T1/T2/T3", "QW-V20-V17", warnT.slice(0, 3).join(" || "));
    } else {
      check(ed === "TRACK CH MULTI", `1.4.1 Device: the editor names GLO > MIDI as the 1.4.1 unit does (TRACK CH MULTI, T1/T2/T3/DR)`, "QW-V20-V5", `editor: ${ed}`);
      check(fields.some((t) => t === "T1") && !fields.some((t) => /PLAYER/.test(t)), "1.4.1 Device: channel fields T1-T3 (the 1.4.x unit's tracks)", "QW-V20-V5", fields.join(","));
      // (1.4 emulator GLO 6/11 TRACK CH MULTI: T1 T2 T3 DR; GLO 10/11: "USB: THE MIX OR EACH TRACK (FULL)")
      check(fields.includes("DR") && !fields.includes("DRUMS"), "1.4.1 Device: the drums' channel named DR as on the 1.4 unit's TRACK CH MULTI page", "QW-V20-V5", fields.join(","));
      const usb = txt.split("\n").filter((x) => /FULL/.test(x));
      check(usb.length > 0 && usb.every((x) => !/player|reproductor/i.test(x)), "1.4.1 Device: the USB FULL note speaks of tracks (unit: EACH TRACK (FULL)), not players", "QW-V20-V5", usb.join(" || "));
    }
    await p.context().close();
  }

  // ---- Pedals. Unit facts (emu-v5 0ab5938, GLO > PEDAL MAP): 15 actions, action 10 = DRUMS (drums mute), 15 = MUTE
  // (the master mute), STOP present (contract 3's "DRUMS MUTE" name is outdated: the unit says DRUMS). 1.4.x: 13 actions,
  // no STOP / DRUMS, MUTE and SND-/+ with their 1.4 meaning.
  for (const fw of ["2.0", "1.4.1"]) {
    const p = await L.open(fw);
    await L.tab(p, "pedals", 1500);
    const names = await p.$$eval("#main table tr td:first-child b, main table tr td:first-child b", (bs) => bs.map((b) => b.textContent.trim()));
    const txt = (await L.pageText(p, "main")).join("\n");
    if (fw === "2.0") {
      check(names.includes("STOP"), "2.0 pedals: STOP (let go the ringing sounds) is offered");
      // (unit 629ff74 GLO > PEDAL MAP: ... LATCH C28, DR MUTE C29, PUNCH C30, END C31, DROP C85, STOP C80, ALL MUTE OFF)
      check(names.length === 15 && names[9] === "DR MUTE" && names[14] === "ALL MUTE" && w20.includes("DR MUTE") && w20.includes("ALL MUTE"), "2.0 pedals: 15 actions as the unit's PEDAL MAP (629ff74): 10 = DR MUTE, 15 = ALL MUTE", "QW-V20-V6", names.join(","));
      const vals = await p.$$eval("main table tr", (trs) => trs.map((tr) => { const td = tr.querySelectorAll("td"); if (td.length < 2 || !td[0].querySelector("b")) return null; const s = td[1].querySelector("select"), i = td[1].querySelector("input"); return [td[0].querySelector("b").textContent.trim(), s ? s.selectedOptions[0].textContent.trim() : "", i ? i.value : ""]; }).filter(Boolean));
      const v = (n) => (vals.find((x) => x[0] === n) || []).slice(1).join(" ");
      check(v("STOP") === "CC 80", "2.0 pedals: STOP's factory message is CC 80 (Core b59bbde, the unit's PEDAL MAP: STOP C80)", "QW-V20-V6", v("STOP"));
      check(/^OFF/.test(v("ALL MUTE")), "2.0 pedals: ALL MUTE shown OFF as on the unit's PEDAL MAP (not 'CC 0')", "QW-V20-V19", v("ALL MUTE"));
      const old = txt.split("\n").filter((x) => /older than the editor's channels page|anterior a la página de canales/.test(x));
      check(old.length === 0, "2.0 pedals (demo 2.0): no note that this unit's firmware is older than the channels page (a 2.0 unit has it; with the 2.0 emulator the channels are shown)", "QW-V20-V21", old.join(" || "));
      check(/master|whole|all sound|todo/i.test(txt) && /drums|batería/i.test(txt), "2.0 pedals: MUTE described as the master mute, DRUMS as the drums' mute", "QW-V20-V6", "");
    } else {
      check(!names.includes("STOP") && !names.includes("DRUMS"), "1.4.1 pedals: no STOP / DRUMS action (1.4.x has neither)", "QW-V20-V6", names.join(","));
      check(names.length === 13 && names.includes("MUTE"), "1.4.1 pedals: the 13 actions of 1.4.x, MUTE among them", "QW-V20-V6", `${names.length}: ${names.join(",")}`);
      check(!/mute \/ unmute the drums|previous sound of the list|master mute/.test(txt), "1.4.1 pedals: MUTE / SND-/+ described as the 1.4.1 unit does them, not the 2.0 meaning", "QW-V20-V6", (txt.match(/(mute \/ unmute the drums|previous sound of the list|master mute)/g) || []).join(", "));
      await L.shot(p, "v20-b1-pedales-141.png");
    }
    await p.context().close();
  }
  // ---- 'parts' wording on a 2.0 unit (no parts since 1.1, contract 6b)
  {
    const p = await L.open("2.0");
    await L.tab(p, "set");
    const top = (await L.pageText(p, "header")).concat(await L.pageText(p, "#tabs"));
    const hit = top.filter((s) => /\bparts?\b/i.test(s));
    check(hit.length === 0, "2.0: Read / Send / Save set / Set tab tips do not promise 'parts' (no parts on 2.0, contract 6b)", "QW-V20-V7", hit.slice(0, 3).join(" || "));
    await L.tab(p, "pedals", 1200);
    const ped = await p.$$eval("main table tr td:first-child b", (bs) => bs.map((b) => b.textContent.trim()).filter((x) => /PART/.test(x)));
    // (the 2.0 unit's own PEDAL MAP still lists PART-/PART+/PART# (emu-v5 0ab5938): the editor must show what the unit has)
    check((ped.length === 3) === w20.includes("PART-"), "2.0 pedals: PART-/PART+/PART# offered exactly when the 2.0 unit's PEDAL MAP has them (629ff74: yes)", "QW-V20-V7", ped.join(","));
    await p.context().close();
  }
  await L.close();
  L.done("qa-v20-views-b1-words");
})().catch((e) => { console.error(e); process.exit(2); });
