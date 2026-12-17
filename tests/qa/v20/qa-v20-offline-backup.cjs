// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0, case B: what the Backup tab PROMISES against what the backup FILE holds, on a 2.0 demo FM-1, the 2.0 demo
// SMK-37 and the REAL 2.0 emulator (629ff74, /emu-v5e/ through the bridge), and whether restoring each group brings it back
// byte for byte.
//   B1 the promises: every text of the Backup tab (titles, texts, buttons, tips, the group checkboxes once a file is
//      chosen, notes), the tab's tip and the Help tab's backup line, EN and ES, per unit (printed in full: the report's table)
//   B2 the unit filled through the editor (song name / BPM, setlist order, pedal CC, MIDI channel, groove step, remote map,
//      faders on the SMK, pattern P01, Send; a USER sound, an example sample, the FM6 voices, LIGHTS, VELO) -> Backup A; every
//      promised item looked for in A's objects (ids, lengths, CRC; songs with songcodec.cjs, the setlist with format.js) and
//      every object of the unit (BK_LIST) that is or is not in A
//   B3 A + crafted favourites (50), MIDI LEARN part (10, as the firmware keeps it) and one SYN kit byte (9) = A'; on a FRESH
//      unit: restore A' one group at a time (Sounds, Songs, Settings, Samples); after each, a backup: that group's objects
//      = A' byte for byte, the others unchanged; at the end the whole unit = A'
// Run: QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-offline-backup.cjs [fm1,smk,emu]
const O = require("./qa-v20-offline-lib.cjs");
const E = require("./qa-v20-emu-lib.cjs");
const { check, info, Q, C } = O;
const ONLY = (process.argv[2] || "fm1,smk,emu").split(",");
const ED = process.env.ED_JS || "/home/user/wt20/web/editor/js";
const GROUPS = { gSongs: [51, 41, 42, 43, 44, 45, 46, 47, 48, 49, 40], gSounds: [6, 7, ...Array.from({ length: 17 }, (_, i) => 52 + i), 8, 9, 50], gSamples: [32, 33, 34], gGlobal: [11, 10, 1, 96, 97] };
// the promise -> the objects that hold it
const ITEMS = [
  { k: "songs", en: /songs/i, es: /canciones/i, ids: [41, 42] },
  { k: "setlist", en: /setlist/i, es: /setlist/i, ids: [40] },
  { k: "parts", en: /parts/i, es: /partes/i, ids: [40] },
  { k: "grooves", en: /grooves/i, es: /grooves/i, ids: [40] },
  { k: "pedals (pedal map)", en: /pedals|pedal map/i, es: /pedalera/i, ids: [40] },
  { k: "the remote's map (MIDI remote)", en: /remote/i, es: /remoto/i, ids: [40] },
  { k: "MIDI channels", en: /MIDI channels/i, es: /canales MIDI/i, ids: [40] },
  { k: "faders (SMK-37)", en: /faders/i, es: /faders/i, ids: [40] },
  { k: "pattern bank P01-P24", en: /pattern bank/i, es: /banco de patrones/i, ids: [51] },
  { k: "your sound presets / user presets (USER)", en: /sound presets|user presets/i, es: /presets de (sonido|usuario)/i, ids: "user" },
  { k: "favourites (LIBRARY)", en: /favou?rites/i, es: /favoritos/i, ids: [50] },
  { k: "the FM6 bank", en: /FM6 bank/i, es: /banco FM6/i, ids: [8] },
  { k: "the SYN kits", en: /SYN kits/i, es: /kits SYN/i, ids: [9] },
  { k: "the samples USR1-USR3", en: /samples USR1-USR3|Samples USR1-USR3/i, es: /samples USR1-USR3/i, ids: [32, 33, 34] },
  { k: "the settings: panel calibration, colours", en: /calibration/i, es: /calibraci/i, ids: [1] },
  { k: "MIDI LEARN", en: /MIDI LEARN/i, es: /MIDI LEARN/i, ids: [10] },
  { k: "theme", en: /theme/i, es: /tema/i, ids: [11] },
  { k: "VELO curves (GLO > VELO)", en: /VELO|velocity/i, es: /VELO|velocidad/i, ids: [97] },
  { k: "NAMES (Songs / Banks)", en: /NAMES|Banks/i, es: /NAMES|Bancos/i, ids: [96] },
];

async function promises(p, tag, bkFile) {
  await O.tab(p, "backup");
  await p.setInputFiles(`${O.sec(3)} input[type=file]`, bkFile); await p.waitForTimeout(700);
  const txt = (await O.pageText(p, "main")).join("\n");
  const ticks = await p.$$eval(`${O.sec(3)} .picks label`, (a) => a.map((l) => (l.querySelector("input").checked ? "[x] " : "[ ] ") + l.textContent.trim()));
  const tabTip = await p.$eval('#tabs button[data-tab="backup"]', (b) => b.title);
  await O.tab(p, "help");
  const help = (await p.$eval("main", (m) => m.innerText)).split("\n").filter((l) => /Backup|Respaldo/.test(l));
  const all = [txt, tabTip, ...help].join("\n");
  console.log(`   # ${tag} BACKUP TAB TEXT (titles, texts, buttons, tips, groups once a file is chosen):`);
  for (const l of [...new Set(txt.split("\n"))]) console.log("   #   | " + l);
  console.log(`   #   | (tab tip) ${tabTip}`);
  for (const l of help) console.log(`   #   | (Help) ${l}`);
  console.log(`   # ${tag} restore groups as offered (ticked by default):`);
  for (const t of ticks) console.log("   #   " + t);
  return { all, ticks };
}

// the unit filled through the editor (every promised item that the editor can change)
async function fill(p, tag, { emu, smk, seed }) {
  const T = (s) => `${tag} ${s}`;
  const wait = emu ? 5000 : 2500;
  await O.tab(p, "set");
  for (let k = await p.locator("#lists ol li").count(), i = 2; k < 3; k++, i++) {
    await p.click("#bNew"); await p.waitForTimeout(500);
    await p.fill("#song input[type=text]", "QA NEW " + i); await p.press("#song input[type=text]", "Tab"); await p.waitForTimeout(300);
    if (await p.locator("#lists ol li").count() <= k) { const li = p.locator("#lists ul.list li", { hasText: "QA NEW " + i }); await li.hover(); await li.locator("button").first().click({ force: true }); await p.waitForTimeout(300); }
  }
  await p.locator("#lists ol li").first().click(); await p.waitForTimeout(400);
  await p.fill("#song input[type=text]", "QA BACKUP"); await p.press("#song input[type=text]", "Tab");
  const bpm = p.locator("#song input[type=number]").first(); await bpm.fill("134"); await bpm.press("Tab");
  await p.locator("#lists ol li").nth(1).hover(); await p.locator("#lists ol li").nth(1).locator('button:has-text("▼"), button:has(.ic-dn)').first().click({ force: true }); await p.waitForTimeout(300);   // (▼ text on 0.25, a CSS icon on the redesign)
  await O.tab(p, "pedals");
  const pin = p.locator("table.ped tbody tr").first().locator("input[type=number]"); await pin.fill("51"); await pin.press("Tab");
  const chSel = p.locator("main section.card").first().locator(".grid select").first();
  let chWant = null;
  if (await chSel.count()) { const v = await chSel.inputValue(); chWant = v === "5" ? "6" : "5"; await chSel.selectOption(chWant); await p.waitForTimeout(300); }
  let fadDone = false;
  if (smk) { const fs = p.locator("main section.card", { hasText: /A1/ }).locator("tbody tr").first().locator("select").first(); if (await fs.count()) { const v = await fs.inputValue(); await fs.selectOption(v === "1" ? "2" : "1"); fadDone = true; await p.waitForTimeout(300); } }
  await O.tab(p, "grooves"); await p.locator("main section.card").first().locator("button.st").nth(3).click(); await p.waitForTimeout(300);
  await O.tab(p, "device", 2500);
  const rem = p.locator("main section.card", { has: p.locator("table.ped") }).filter({ hasText: /CC|NOTE/ }).last().locator("tbody tr").first().locator("input[type=number]");
  let remDone = false;
  if (await rem.count()) { await rem.fill("90"); await rem.press("Tab"); remDone = true; await p.waitForTimeout(300); }
  await O.tab(p, "patterns", 1200);
  const np = p.locator("main button", { hasText: O.RX.newPat }).first();
  if (await np.count()) { await np.click(); await p.waitForTimeout(700); await p.locator('.pgrid [data-s="0"]').nth(12).click(); await p.waitForTimeout(400); }
  const sb = await O.sendState(p);
  await p.click("#bSend"); await p.waitForTimeout(wait); await O.busyWait(p, 60000);
  check(/Sent|Enviad/i.test(await O.msg(p)), T(`filled: song, setlist, pedal, MIDI channel, groove, remote${smk ? ", faders" : ""}, pattern -> ${sb.text} -> "${(await O.msg(p)).slice(0, 50)}"`), "QW-V20-F25", await O.msg(p));
  // USER sound
  await O.tab(p, "sounds", 2500);
  const dupRow = () => p.locator("#sb tbody tr", { has: p.locator("button", { hasText: O.RX.dup }) });
  if (!(await dupRow().count()) && seed) { await p.setInputFiles("#sb h2 input[type=file]", seed); await p.waitForTimeout(wait); await O.busyWait(p); }
  if (await dupRow().count()) { await dupRow().first().locator("button", { hasText: O.RX.dup }).click(); await p.waitForTimeout(wait); await O.busyWait(p); }
  // example sample
  await O.tab(p, "users", 2500);
  const exCard = p.locator("main section.card", { has: p.locator("button", { hasText: O.RX.inst }) });
  const inst = exCard.locator("button", { hasText: O.RX.inst });
  if (await inst.isDisabled()) { await exCard.locator("input[type=checkbox]").first().check(); await p.waitForTimeout(300); }
  const exName = await exCard.locator("tr", { has: p.locator("input[type=checkbox]:checked") }).first().locator("b").textContent();
  await inst.click(); { const t0 = Date.now(); while (Date.now() - t0 < 150000) { await p.waitForTimeout(1000); if (new RegExp(exName).test(await p.locator("main table.snd").first().innerText())) break; } }
  // FM6 voices
  await p.locator("main button", { hasText: O.RX.fmEx }).click(); await p.waitForTimeout(2500);
  const wr = p.locator("main button", { hasText: O.RX.fmWrite }).first();
  if (await wr.count()) { await wr.click(); await p.waitForTimeout(wait); await O.busyWait(p); }
  // LIGHTS, VELO
  await O.tab(p, "device", 2500);
  const lights = p.locator("main section.card").nth(1).locator("select").first();
  const lv = await lights.inputValue(), lightsWant = lv === "2" ? 1 : 2; await lights.selectOption(String(lightsWant)); await p.waitForTimeout(wait / 2);
  const velSel = p.locator("main section.card", { hasText: "VELO" }).locator("tbody select").first();
  const vv = await velSel.inputValue(), velWant = vv === "1" ? 2 : 1; await velSel.selectOption(String(velWant)); await p.waitForTimeout(300);
  await p.locator("main section.card", { hasText: "VELO" }).locator("button", { hasText: O.RX.apply }).click(); await p.waitForTimeout(wait / 2);
  check(p.errs.length === 0, T("filled through the editor: no page / console errors"), "QW-V20-F25", p.errs.slice(0, 3));
  return { chWant, fadDone, remDone, exName, lightsWant, velWant };
}

// every promised item looked for in the backup's objects
async function coverage(tag, f, unitList, want, prom, { smk }) {
  const T = (s) => `${tag} ${s}`;
  const F = await import(ED + "/format.js"), G = await import(ED + "/glo.js"), S = await import(ED + "/soundfile.js");
  const has = (id) => f.objects.some((o) => o.id === id);
  const obj = (id) => Q.objOf(f, id);
  check(O.objsBad(f).length === 0, T(`backup A: ${f.objects.length} objects, every length and CRC right`), "QW-V20-F25", O.objsBad(f));
  info(T("backup A objects: " + f.objects.map((o) => `${o.id}:${o.len}`).join(" ")));
  info(T("unit BK_LIST:     " + unitList.map((x) => `${x.id}:${x.len}`).join(" ")));
  const so = F.decodeSetobj(obj(40));
  const s1 = C.v5(C.songsOf(obj(41))[0]);
  const users = f.objects.filter((o) => o.id >= 52 && o.id <= 68).reduce((n, o) => n + S.anyUserBank(Q.objOf(f, o.id)).recs.filter(Boolean).length, 0);
  const smpNames = [32, 33, 34].map((id) => { const d = obj(id); return d && d.length > 16 ? String.fromCharCode(...d.subarray(8, 16)).replace(/\0.*$/, "").trim() : ""; });
  const fm6 = obj(8);
  const set1 = G.decodeSettings(obj(1)), vel = G.decodeVel(obj(97)), rem = G.decodeRemote(so.raw);
  const content = {
    songs: [has(41) && has(42) && s1.name === "QA BACKUP" && s1.bpm === 134, `S01 ${s1.name} BPM ${s1.bpm} v${s1.ver}`],
    setlist: [so.set.n >= 3 && so.set.slot.length >= 3, `set of ${so.set.n}: ${so.set.slot.slice(0, 4).join(",")}…`],
    parts: [so.scn.length === 27 || so.scn.length >= 27, `${so.scn.length} songs' parts (song 1: ${so.scn[0].filter((c) => c.used).map((c) => c.name).join(",") || "default"})`],
    grooves: [so.ugr[0].row.some((x) => x), `groove 1 rows ${so.ugr[0].row.map((x) => x.toString(16)).join(",")}`],
    "pedals (pedal map)": [so.ped[0] === 51, `action 1 = CC ${so.ped[0]}`],
    "the remote's map (MIDI remote)": want.remDone ? [rem && rem[0].code === 90, `remote row 1 code ${rem && rem[0].code} (set 90)`] : [!rem, rem ? "remote map in 40 but no Device card to change it" : `this unit's setlist object (40: ${obj(40).length} B) has no remote map`, "na"],
    "MIDI channels": want.chWant ? [so.midi && so.midi.ok && String(so.midi.play) === want.chWant, `play channel ${so.midi && so.midi.play} (set ${want.chWant})`] : [!(so.midi && so.midi.ok), so.midi && so.midi.ok ? "channels in 40 but no select to change them" : `this unit's setlist object (40: ${obj(40).length} B) has no MIDI channels (the Pedals tab says the firmware is older)`, "na"],
    "faders (SMK-37)": [smk ? so.fad && so.fad[0].on === 1 : true, smk ? `fader A1 on ${so.fad && so.fad[0].on} dest ${so.fad && so.fad[0].dest}` : "FM-1: no faders"],
    "pattern bank P01-P24": [has(51) && obj(51).length > 0 && obj(51).some((x) => x), `51: ${has(51) ? obj(51).length : "absent"} B`],
    "your sound presets / user presets (USER)": [users >= 1, `${users} USER sounds in banks ${f.objects.filter((o) => o.id >= 52 && o.id <= 68).map((o) => o.id).join(",")}`],
    "favourites (LIBRARY)": [has(50) && obj(50).length === 32, `50: ${has(50) ? obj(50).length + " B " + obj(50).subarray(0, 4).toString("hex") : "absent"}`],
    "the FM6 bank": [has(8) && fm6.length > 0, `8: ${has(8) ? fm6.length : "absent"} B`],
    "the SYN kits": [has(9) && obj(9).length === 1464, `9: ${has(9) ? obj(9).length : "absent"} B`],
    "the samples USR1-USR3": [[32, 33, 34].every(has) && smpNames.includes(want.exName), `32-34: ${[32, 33, 34].map((id) => (has(id) ? obj(id).length : "absent")).join("/")} B, names ${smpNames.join("/")}`],
    "the settings: panel calibration, colours": [has(1) && set1 && set1.lights === want.lightsWant, `1: ${has(1) ? obj(1).length : "absent"} B, LIGHTS ${set1 && set1.lights}`],
    "MIDI LEARN": [has(10) || !unitList.some((x) => x.id === 10), has(10) ? `10: ${obj(10).length} B` : "10 not listed by the unit (default MIDI part): not in the file"],
    theme: [has(11) || !unitList.some((x) => x.id === 11), has(11) ? `11: ${obj(11).length} B` : "11 not listed by the unit (no theme): not in the file"],
    "VELO curves (GLO > VELO)": [has(97) && vel && vel[0].curve === want.velWant, `97: ${has(97) ? obj(97).length : "absent"} B, engine 1 curve ${vel && vel[0].curve}`],
    "NAMES (Songs / Banks)": [has(96), `96: ${has(96) ? obj(96).toString("hex") : "absent"}`],
  };
  console.log(`   # ${tag} PROMISED vs IN THE FILE:`);
  for (const it of ITEMS) {
    const pe = it.en.test(prom.en.all), ps = it.es.test(prom.es.all);
    const [ok, what, na] = content[it.k];
    const ids = it.ids === "user" ? f.objects.filter((o) => o.id >= 52 && o.id <= 68).map((o) => o.id) : it.ids;
    console.log(`   #   ${(pe || ps ? "PROMISED" : "not said").padEnd(9)} EN ${pe ? "y" : "n"} ES ${ps ? "y" : "n"} | ${it.k.padEnd(44)} | ids ${JSON.stringify(ids)} | ${na ? "N/A" : ok ? "IN FILE" : "NOT IN FILE"}: ${what}`);
    if (it.k === "faders (SMK-37)" && !smk) continue;
    check(ok, T(`${it.k}: in the backup (${what})`), "QW-V20-F23", what);
    if (ok && !na) check(pe && ps, T(`${it.k}: in the file and named by the Backup tab (EN ${pe ? "yes" : "no"}, ES ${ps ? "yes" : "no"})`), "QW-V20-F23", "in the backup and restored, but the Backup tab never says so");
  }
  // the samples promised (USR1-USR3) against the slots this unit has
  if (smk) check(!/USR1-USR3/.test(prom.en.all), T("SMK-37 (2 sample slots in 2.0): the Backup tab does not promise USR1-USR3"), "QW-V20-F23", "says 'Samples USR1-USR3'; the SMK-37 has USR1-USR2 (Users tab: 2 slot(s))");
  // every object the unit lists: in the file or left out
  const ids = new Set(f.objects.map((o) => o.id));
  const out = unitList.filter((x) => !ids.has(x.id));
  info(T("listed by the unit but NOT in the backup: " + (out.map((x) => `${x.id}:${x.len}`).join(" ") || "none")));
  check(out.every((x) => [0, 2, 3, 4, 5, 35].includes(x.id)), T("only 0 (working project), 2-5 (SLOOP, dropped in 1.0) and 35 (USR4 = songs' flash) are left out of the backup"), "QW-V20-F23", out);
}

// restore A' on a fresh unit one group at a time; after each, a backup
async function perGroup(p, tag, Afile, A) {
  const T = (s) => `${tag} ${s}`;
  let prev = (await O.backup(p)).f;
  const done = [];
  for (const g of ["gSounds", "gSongs", "gGlobal", "gSamples"]) {
    const r = await O.restore(p, Afile, [g]);
    const okMsg = /Restored|Restaurado/.test(r.msg) && !/Refused|Rechazado|stopped|detuvo/.test(r.msg);
    check(okMsg, T(`restore ${g} only: "${r.msg.slice(0, 140)}"`), "QW-V20-F23", r.msg);
    const now = (await O.backup(p)).f;
    done.push(g);
    const gIds = GROUPS[g].filter((id) => A.objects.some((o) => o.id === id));
    const d = O.objDiff(A, now, gIds);
    const real = d.filter((x) => !x.pad && !x.equiv && !(x.why === "only in 1st" && [10, 11].includes(x.id)));
    if (d.some((x) => x.pad || x.equiv)) info(T(`${g}: ${d.filter((x) => x.pad || x.equiv).map((x) => `${x.id}: ${x.why}`).join(" | ")}`));
    const lost = d.filter((x) => x.why === "only in 1st" && [10, 11].includes(x.id));
    if (lost.length) info(T(`${g}: ${lost.map((x) => x.id).join(", ")} in the file but not listed by the unit after the restore`));
    check(real.length === 0, T(`after restoring ${g}: its objects ${gIds.join(",")} = the file byte for byte`), "QW-V20-F23", O.fmtDiff(real));
    const others = Object.entries(GROUPS).filter(([k]) => !done.includes(k)).flatMap(([, ids]) => ids);
    const od = O.objDiff(prev, now, others).filter((x) => !x.pad && !x.equiv && !(x.why === "only in 2nd" && [10, 11].includes(x.id)));
    check(od.length === 0, T(`after restoring ${g}: the groups not restored yet are unchanged`), "QW-V20-F22", O.fmtDiff(od));
    prev = now;
  }
  const fin = O.objDiff(A, prev).filter((x) => !x.pad && !x.equiv && !(x.why === "only in 2nd" && x.id === 11 && Q.objOf(prev, 11).length === 0));
  check(fin.length === 0, T("after the 4 groups: the whole unit = the file, byte for byte (F17 padding / empty USER banks aside)"), "QW-V20-F23", O.fmtDiff(fin));
}

(async () => {
  const b = await O.L.launch();
  const seed = process.env.QA_SEED || null;
  const units = [["fm1", "[B demo FM-1 2.0]", "/editor/?demo&fw=2.0", false], ["smk", "[B demo SMK-37 2.0]", "/editor/?demo&fw=2.0&board=1", true], ["emu", "[B emulator 2.0 629ff74]", null, false]];
  let seedFile = seed;
  for (const [key, tag, url, smk] of units) {
    if (!ONLY.includes(key)) continue;
    const emu = key === "emu";
    const openU = (lang = "en") => (emu ? O.openEmu(b, { lang }) : O.open(b, url, { lang }));
    // B1 promises (EN, ES) on a backup of the fresh unit
    const prom = {};
    let fresh = null;
    for (const lang of ["en", "es"]) {
      const p = await openU(lang);
      const bk = await O.backup(p);
      if (lang === "en") fresh = bk;
      prom[lang] = await promises(p, `${tag} ${lang.toUpperCase()}`, bk.file);
      check(prom[lang].ticks.length === 4, `${tag} ${lang.toUpperCase()} B1: the restore card offers 4 groups (${prom[lang].ticks.map((t) => t.slice(0, 4)).join(" ")})`, "", prom[lang].ticks);
      check(/^\[ \]/.test(prom[lang].ticks[3] || ""), `${tag} ${lang.toUpperCase()} B1: the settings group is off by default (as the note says)`, "", prom[lang].ticks[3]);
      if (!seedFile && lang === "en" && !emu) {   // a .lnpsound made here: the fresh emulator has no USER sound to duplicate
        await O.tab(p, "sounds", 2000);
        const e = await O.download(p, () => p.locator("#sb tbody tr", { has: p.locator("button", { hasText: O.RX.exp }) }).first().locator("button", { hasText: O.RX.exp }).click(), 15000);
        if (e) seedFile = e.file;
      }
      await p.ctx.close();
    }
    if (emu && !seedFile) {   // (emu alone: a sound file from the demo)
      const p = await O.open(b, "/editor/?demo&fw=2.0"); await O.tab(p, "sounds", 2000);
      const e = await O.download(p, () => p.locator("#sb tbody tr", { has: p.locator("button", { hasText: O.RX.exp }) }).first().locator("button", { hasText: O.RX.exp }).click(), 15000);
      seedFile = e && e.file; await p.ctx.close();
    }
    // B2 fill, back up, coverage
    const p = await openU("en");
    const want = await fill(p, tag, { emu, smk, seed: seedFile });
    const A0 = await O.backup(p);
    let unitList;
    if (emu) { const u = await E.boot({ wasm: process.env.EMU_WASM || "/home/user/wt20/docs/emu-v5e/livenperf.wasm" }); const api = await E.editorApi(u); unitList = await api.bkList(); info(`${tag} (BK_LIST of the same firmware booted fresh in node; the page's emulator holds the same ids)`); }
    else unitList = await p.evaluate(() => [...globalThis.__lnpDemo.objs.entries()].map(([id, d]) => ({ id, len: d.length })).sort((a, z) => a.id - z.id));
    await coverage(tag, A0.f, unitList, want, prom, { smk });
    await p.ctx.close();
    // B3: A' = A + favourites, MIDI LEARN part, one SYN kit byte
    const A = Q.clone(A0.f);
    const fav = Buffer.alloc(32, 0xFF); fav.writeUInt16LE(0x8000, 0); fav.writeUInt16LE(5, 2); Q.setObj(A, 50, fav);
    const mp = Buffer.alloc(40); mp[0] = 0xB0; mp[1] = 74; mp.set([4, 5, 6, 0x8A, 2], 32); Q.setObj(A, 10, mp);   // (as the 2.0 firmware keeps a MIDI part written with CH 4 5 6, drums 10, LEARN CC 74)
    const k9 = Buffer.from(Q.objOf(A, 9)); k9[100] ^= 1; Q.setObj(A, 9, k9);
    A.objects.sort((x, z) => x.id - z.id);
    const Afile = Q.writeTmp("backup-A-crafted.json", A);
    const q = await openU("en");
    await perGroup(q, tag, Afile, A);
    check(q.errs.length === 0, `${tag} B3: no page / console errors`, "QW-V20-F25", q.errs.slice(0, 3));
    await q.ctx.close();
    O.fs.copyFileSync(A0.file, `/tmp/qa-off-backup-${key}-A.json`); O.fs.copyFileSync(Afile, `/tmp/qa-off-backup-${key}-A-crafted.json`);
    info(`${tag} files kept: /tmp/qa-off-backup-${key}-A.json, /tmp/qa-off-backup-${key}-A-crafted.json`);
  }
  await b.close();
  O.done("qa-v20-offline-backup");
})();
