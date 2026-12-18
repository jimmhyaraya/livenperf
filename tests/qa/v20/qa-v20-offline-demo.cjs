// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0 without a unit, case D: the editor's DEMO (no USB unit, no emulator).
//   D1 ?demo&fw=2.0 (FM-1) and ?demo&fw=2.0&board=1 (SMK-37), EN and ES: the whole FLOW of qa-v20-offline-lib.cjs (every
//      tab, edits of song / place / drums / setlist / pedals / groove / pattern, Send + Read, USER sound duplicate /
//      export / import, example sample, FM6 voices + bank / voice .syx export + reopen, Device LIGHTS + VELO, Save set file +
//      reopen (here and with no unit), Backup + restore + backup again, Move take / save / open / send)
//   D2 "no dead buttons" on every tab (FM-1 EN, ES; SMK EN): each distinct enabled button clicked once
//   D3 plain ?demo (EN, ES): which unit it simulates; every tab without errors; Save file and Backup valid
//   D4 the other files the editor opens: a WAV into USR2, one exported voice .syx opened again, a MIDI file into a pattern
// Run: QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-offline-demo.cjs [D1,D2,D3]
const O = require("./qa-v20-offline-lib.cjs");
const { check, info } = O;
const ONLY = (process.argv[2] || "D1,D2,D3,D4").split(",");
const TABS = ["set", "sounds", "pedals", "device", "grooves", "patterns", "users", "backup", "community", "help"];
// a click that does nothing on a boundary (not a dead button): ▲ on the first row, Clear on an empty groove, New pattern on
// the empty pattern already open
const BOUNDARY = { set: /^(▲|Up|Subir)$/,   // (redesign 04f64dd: the arrows are CSS icons, the button is named by its aria-label)
  grooves: /^(Clear|Borrar|Limpiar)$/, patterns: /^(New pattern|Patrón nuevo)$/ };

(async () => {
  const b = await O.L.launch();
  if (ONLY.includes("D1")) {
    for (const [url, name] of [["/editor/?demo&fw=2.0", "FM-1"], ["/editor/?demo&fw=2.0&board=1", "SMK-37"]]) {
      for (const lang of ["en", "es"]) {
        const tag = `[D1 demo ${name} 2.0 ${lang.toUpperCase()}]`;
        const p = await O.open(b, url, { lang });
        const r = await O.flow(p, tag, { lang });
        info(`${tag} files: ${Object.values(r.files).filter(Boolean).map((f) => O.path.basename(f)).join(", ")}`);
        if (p.net.length) info(`${tag} console errors from the community (unreachable, as offline): ${p.net.length}`);
        check(p.errs.length === 0, `${tag} whole flow: no page / console errors`, "QW-V20-F25", p.errs.slice(0, 3));
        await p.ctx.close();
      }
    }
  }
  if (ONLY.includes("D2")) {
    for (const [url, tag, lang] of [["/editor/?demo&fw=2.0", "[D2 demo FM-1 2.0 EN]", "en"], ["/editor/?demo&fw=2.0", "[D2 demo FM-1 2.0 ES]", "es"], ["/editor/?demo&fw=2.0&board=1", "[D2 demo SMK-37 2.0 EN]", "en"]]) {
      const p = await O.open(b, url, { lang });
      for (const t of TABS) {
        const r = await O.sweep(p, t, { max: 30 });
        const dead = r.filter((x) => x.alive === false);
        const bnd = dead.filter((x) => BOUNDARY[t] && BOUNDARY[t].test(x.text)), real = dead.filter((x) => !bnd.includes(x));
        if (bnd.length) info(`${tag} ${t}: no-op on a boundary: ${bnd.map((x) => x.text).join(", ")}`);
        check(real.length === 0, `${tag} tab ${t}: ${r.filter((x) => x.alive).length} of ${r.length} distinct enabled buttons do something`, "QW-V20-V23", real.map((x) => `${x.text}: ${x.what}`));
      }
      check(p.errs.length === 0, `${tag} every button clicked: no page / console errors`, "QW-V20-F25", p.errs.slice(0, 3));
      await p.ctx.close();
    }
  }
  if (ONLY.includes("D3")) {
    for (const lang of ["en", "es"]) {
      const tag = `[D3 plain ?demo ${lang.toUpperCase()}]`;
      const p = await O.open(b, "/editor/?demo", { lang });
      const u = await p.evaluate(() => { const d = globalThis.__lnpDemo; return d ? { ids: [...d.objs.keys()].sort((a, z) => a - z).map((id) => id + ":" + d.objs.get(id).length).join(" ") } : null; });
      await O.tab(p, "set"); await p.locator("#lists ol li").first().click(); await p.waitForTimeout(400);
      const v5 = await p.locator("#sounds table.s5").count();
      info(`${tag} the unit it simulates: objects ${u && u.ids}; 2.0 song view (16 places) ${v5 > 0}`);
      check(v5 > 0, `${tag} plain ?demo (what the header's Demo button gives) is a 2.0 unit`, "QW-V20-V24", "an older-firmware unit: 7 sounds per song, no VELO, USER 6/7");
      for (const t of TABS) { await O.tab(p, t, t === "sounds" || t === "users" ? 1600 : 800); }
      check(p.errs.length === 0, `${tag} every tab: no page / console errors`, "QW-V20-F25", p.errs.slice(0, 3));
      const s = await O.download(p, () => p.click("#bSave"), 10000), j = s && O.parseJson(s.buf);
      check(j && O.objsBad(j).length === 0, `${tag} Save file -> ${s && s.name} (${j && j.format}), CRC right`, "QW-V20-F25");
      const bk = await O.backup(p);
      check(bk && bk.f && O.objsBad(bk.f).length === 0 && bk.f.kind === "full", `${tag} Backup -> ${bk && bk.name}, ${bk && bk.f && bk.f.objects.length} objects, CRC right`, "QW-V20-F25");
      await O.shot(p, `offline-plain-demo-${lang}.png`);
      await p.ctx.close();
    }
  }
  if (ONLY.includes("D4")) {   // the other files the editor opens: a WAV into a sample slot, one voice .syx, a MIDI file into a pattern
    const tag = "[D4 demo FM-1 2.0 EN]";
    const p = await O.open(b, "/editor/?demo&fw=2.0");
    // a 1 s 440 Hz WAV (16-bit mono 22050 Hz)
    const n = 22050, wav = Buffer.alloc(44 + n * 2);
    wav.write("RIFF", 0); wav.writeUInt32LE(36 + n * 2, 4); wav.write("WAVEfmt ", 8); wav.writeUInt32LE(16, 16); wav.writeUInt16LE(1, 20); wav.writeUInt16LE(1, 22);
    wav.writeUInt32LE(22050, 24); wav.writeUInt32LE(44100, 28); wav.writeUInt16LE(2, 32); wav.writeUInt16LE(16, 34); wav.write("data", 36); wav.writeUInt32LE(n * 2, 40);
    for (let i = 0; i < n; i++) wav.writeInt16LE(Math.round(12000 * Math.sin(2 * Math.PI * 440 * i / 22050)), 44 + i * 2);
    const wf = O.Q.writeTmp("qatone.wav", ""); O.fs.writeFileSync(wf, wav);
    await O.tab(p, "users", 2000);
    await p.locator("main table.snd").first().locator("tr").nth(1).locator("input[type=file]").setInputFiles(wf);
    await p.waitForTimeout(4000); await O.busyWait(p);
    const row = await p.locator("main table.snd").first().locator("tr").nth(1).innerText();
    check(/QATONE/.test(row), `${tag} Upload audio (a 1 s WAV) into USR2: "${row.replace(/\s+/g, " ")}" ("${(await O.msg(p)).slice(0, 60)}")`, "QW-V20-F25", await O.msg(p));
    // one voice .syx: export B1 after loading the LIVEnPERF voices, then open it again
    await p.locator("main button", { hasText: O.RX.fmEx }).click(); await p.waitForTimeout(2000);
    await p.locator("main button", { hasText: O.RX.fmWrite }).first().click(); await p.waitForTimeout(3000); await O.busyWait(p);
    const xv = await O.download(p, () => p.locator("main button", { hasText: /^\.syx$/ }).first().click(), 15000);
    check(xv && O.isDx7Voice(xv.buf), `${tag} one voice .syx exported (${xv && xv.name}, ${xv && xv.buf.length} B)`, "QW-V20-F25");
    if (xv) {
      await p.locator("main label.btn", { hasText: /\.syx/ }).locator("input").setInputFiles(xv.file); await p.waitForTimeout(1500);
      const txt = await p.$eval("main", (m) => m.innerText);
      check(new RegExp(O.path.basename(xv.name, ".syx").replace(/-/g, ".")).test(txt) && (await p.locator("main button", { hasText: O.RX.fmWrite }).count()) > 0, `${tag} the one-voice .syx opens again (its voice listed to write)`, "QW-V20-F25");
    }
    // a MIDI file (4 notes, 1 bar) into pattern P02
    const vlq = (v) => (v < 128 ? [v] : [0x80 | (v >> 7), v & 127]);
    const bytes = []; [[0, [0x90, 60, 100]], [96, [0x80, 60, 0]], [0, [0x90, 62, 100]], [96, [0x80, 62, 0]], [0, [0x90, 64, 100]], [96, [0x80, 64, 0]], [0, [0x90, 67, 100]], [96, [0x80, 67, 0]], [0, [0xFF, 0x2F, 0]]].forEach(([d, m]) => bytes.push(...vlq(d), ...m));
    const mid = Buffer.concat([Buffer.from("MThd"), Buffer.from([0, 0, 0, 6, 0, 0, 0, 1, 0, 96]), Buffer.from("MTrk"), Buffer.from([0, 0, 0, bytes.length]), Buffer.from(bytes)]);
    const mf = O.Q.writeTmp("qa4notes.mid", ""); O.fs.writeFileSync(mf, mid);
    await O.tab(p, "patterns", 1200);
    await p.locator("main button", { hasText: O.RX.newPat }).nth(1).click(); await p.waitForTimeout(700);
    await p.locator("main label.btn", { hasText: /MIDI/ }).locator("input").setInputFiles(mf); await p.waitForTimeout(1500);
    const evs = ((await p.$eval("main", (m) => m.innerText)).match(/(\d+)\/64/) || [0, 0])[1];
    check(+evs >= 4, `${tag} Import MIDI (4 notes) into a new pattern: ${evs} events`, "QW-V20-F25", evs);
    check(p.errs.length === 0, `${tag} no page / console errors`, "QW-V20-F25", p.errs.slice(0, 3));
    await p.ctx.close();
  }
  await b.close();
  O.done("qa-v20-offline-demo");
})();
