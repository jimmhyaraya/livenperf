// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0, case B1: on a 2.0 unit no text, column, filter, tip, help, remote map or Device page names T1/T2/T3 or a
// "track" (EN and ES, FM-1 and SMK-37); the rendered DOM of every tab and of the panels the 2.0 song view opens is
// searched (text + title/aria-label/placeholder). 1.4.1 is the control (tracks are still valid there), and the labels
// the editor shows for the unit's own pages (GLO > MIDI, pedals) are compared with what the unit has.
// Run: NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-views-b1-words.cjs
const L = require("./qa-v20-views-lib.cjs");
const { check, info } = L;
const fs = require("node:fs");
const TRACK = /\bT[123]\b|\btracks?\b|\bpistas?\b|\bTRK\b|\bDR\b|TRACK/i;
const OK_TRACK = [/\.mid file: one of its tracks/i, /archivo \.mid: una de sus pistas/i, /^DR MAP$/, /SONG\+TRACKS/];   // (a MIDI file's own tracks; DR MAP = the GM drum map option; SONG+TRACKS = the SMK pad mode's name, kept by the contract 3)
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
    await p.locator("#sounds h2 button", { hasText: /Sounds…|Sonidos…/ }).click(); await p.waitForTimeout(900); add("set:Sounds…", await L.pageText(p, "#sounds"));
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
      check(list.length === 0, `B1 ${k}: no T1/T2/T3/DR/track wording in any tab or 2.0 panel`, "QW-V20-V5", list.slice(0, 8).join(" || ") + (list.length > 8 ? ` (+${list.length - 8})` : ""));
      list.forEach((x) => info(x));
      if (!board && lang === "en") { await L.tab(p, "device", 1500); await L.shot(p, "v20-b1-device-glo-midi.png"); }
    } else {
      check(hits.size > 0, `control ${k}: a 1.4.1 unit still shows its tracks (${hits.size} texts)`);
    }
    check(p.errs.length === 0, `${k}: no page errors`, "", p.errs.join(" | "));
    await p.context().close();
  }

  // ---- GLO > MIDI: the editor's labels vs the unit's own page (the emulator's firmware strings)
  const wasm = (f) => { try { return fs.readFileSync(f).toString("latin1"); } catch { return ""; } };
  const w20 = wasm("/home/user/wt20/docs/emu-2.0/livenperf.wasm"), w14 = wasm("/home/user/wt20/docs/emu/livenperf.wasm");
  info(`emulator 2.0 firmware: TRACK CH MULTI ${w20.includes("TRACK CH MULTI")}, PLAYER CH MULTI ${w20.includes("PLAYER CH MULTI")}; emulator 1.4: TRACK CH MULTI ${w14.includes("TRACK CH MULTI")}`);
  for (const fw of ["2.0", "1.4.1"]) {
    const p = await L.open(fw);
    await L.tab(p, "device", 2000);
    const txt = (await L.pageText(p, "main")).join("\n");
    const ed = /PLAYER CH MULTI/.test(txt) ? "PLAYER CH MULTI / PLAYER 1-3 / DRUMS" : /TRACK CH MULTI/.test(txt) ? "TRACK CH MULTI / T1-T3 / DR" : "?";
    const unit = (fw === "2.0" ? w20 : w14).includes("PLAYER CH MULTI") ? "PLAYER CH MULTI" : "TRACK CH MULTI";
    if (fw === "2.0") {
      check(!/PLAYER\s*[123]/.test(txt), "B1/B4 2.0 Device > GLO MIDI: no per-player channels named as numbered players (the old T1-T3 under another name)", "QW-V20-V5", ed);
      check(ed.startsWith(unit), `B4 2.0 Device: the page title matches the unit's own (${unit})`, "QW-V20-V5", `editor: ${ed}`);
    } else {
      check(ed.startsWith(unit), `1.4.1 Device: the editor names GLO > MIDI as the 1.4.1 unit does (${unit}, T1/T2/T3/DR)`, "QW-V20-V5", `editor: ${ed}`);
    }
    await p.context().close();
  }

  // ---- Pedals: 2.0 STOP and MUTE = DRUMS MUTE (contract 3); 1.4.1 keeps its own actions
  for (const fw of ["2.0", "1.4.1"]) {
    const p = await L.open(fw);
    await L.tab(p, "pedals", 1500);
    const names = await p.$$eval("#main table tr td:first-child b, main table tr td:first-child b", (bs) => bs.map((b) => b.textContent.trim()));
    const txt = (await L.pageText(p, "main")).join("\n");
    if (fw === "2.0") {
      check(names.includes("STOP"), "2.0 pedals: STOP (let go the ringing sounds) is offered");
      check(names.includes("DRUMS MUTE") || /DRUMS MUTE/.test(txt), "2.0 pedals: MUTE is named DRUMS MUTE (contract 3: 'the editor name MUTE \"DRUMS MUTE\"')", "QW-V20-V6", names.join(","));
    } else {
      check(!names.includes("STOP"), "1.4.1 pedals: no STOP action (1.4.x does not read ext[7]: a STOP pedal there does nothing)", "QW-V20-V6", names.join(","));
      check(!/mute \/ unmute the drums|previous sound of the list/.test(txt), "1.4.1 pedals: MUTE / SND-/+ described as the 1.4.1 unit does them (track mute, the track's sound), not the 2.0 meaning", "QW-V20-V6", (txt.match(/(mute \/ unmute the drums|previous sound of the list)/g) || []).join(", "));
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
    check(ped.length === 0, "2.0 pedals: no PART-/PART+/PART# actions for parts the unit no longer has", "QW-V20-V7", ped.join(","));
    await p.context().close();
  }
  await L.close();
  L.done("qa-v20-views-b1-words");
})().catch((e) => { console.error(e); process.exit(2); });
