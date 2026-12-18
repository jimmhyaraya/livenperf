// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0 without a unit, case M: "emulator mode", the editor 2.0 driving the REAL 2.0 emulator (629ff74, /emu-v5e/)
// through its Emulator button and the bridge (no USB unit).
//   M1 the whole FLOW of qa-v20-offline-lib.cjs (as on the demo), EN and ES; the emulator page itself without errors
//   M2 "no dead buttons" on every tab (EN)
//   M3 what the demo 2.0 shows against what the real 2.0 shows (engines, USER places, sample slots, song banks, VELO):
//      the demo is what Marketing may screenshot
//   M4 the Emulator button with no route: the /emu/ this branch serves (1.4.2 here) - what Marketing gets if 2.0 is published
//      without the 2.0 emulator at /emu/
// Run: QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-offline-emu.cjs [M1,M2,M3]
const O = require("./qa-v20-offline-lib.cjs");
const { check, info } = O;
const ONLY = (process.argv[2] || "M1,M2,M3,M4").split(",");
const DEMO2 = process.env.QA_DEMO2 || "/editor/?demo&fw=2.0";
const TABS = ["set", "sounds", "pedals", "device", "grooves", "patterns", "users", "backup", "community", "help"];
const BOUNDARY = { set: /^[▲▼]$/, grooves: /^(Clear|Borrar|Limpiar)$/, patterns: /^(New pattern|Patrón nuevo)$/ };

async function seedSound(b) {   // a .lnpsound made by the editor on the demo: the fresh emulator has no USER sound to start from
  const p = await O.open(b, "/editor/?demo&fw=2.0"); await O.tab(p, "sounds", 2000);
  const e = await O.download(p, () => p.locator("#sb tbody tr", { has: p.locator("button", { hasText: O.RX.exp }) }).first().locator("button", { hasText: O.RX.exp }).click(), 15000);
  await p.ctx.close(); return e && e.file;
}
// what the editor shows of a unit: engines (the Sounds tab's engine filter), USER places, sample slots, banks, VELO rows
async function shows(p) {
  await O.tab(p, "sounds", 2500);
  const engines = await p.$$eval("#sb select", (s) => { const e = s.find((x) => [...x.options].some((o) => /ANALOG/.test(o.textContent))); return e ? [...e.options].map((o) => o.textContent.trim()).filter((t) => t && !/^(All|Todos|—)/.test(t)) : []; });
  const users = ((await p.$eval("main", (m) => m.innerText)).match(/(\d+) (of|de) (\d+) (lugares )?USER/) || [])[3];
  await O.tab(p, "users", 2500);
  const slots = await p.locator("main table.snd").first().locator("tr").count();
  await O.tab(p, "set");
  const banks = await p.locator("#lists ul.list li").count();
  await O.tab(p, "device", 2500);
  const velo = await p.locator("main section.card", { hasText: "VELO" }).locator("tbody tr").count();
  return { engines, users, slots, banks, velo };
}

(async () => {
  const b = await O.L.launch();
  const seed = await seedSound(b);
  if (ONLY.includes("M1")) {
    for (const lang of ["en", "es"]) {
      const tag = `[M1 emulator 2.0 ${lang.toUpperCase()}]`;
      const p = await O.openEmu(b, { lang });
      const conn = await O.msg(p);
      check(/^(Read|Leído|Leíd)/.test(conn), `${tag} the Emulator button opens the 2.0 emulator and the editor reads it ("${conn}")`, "QW-V20-F25", conn);
      const r = await O.flow(p, tag, { emu: true, lang, seedSound: seed });
      info(`${tag} files: ${Object.values(r.files).filter(Boolean).map((f) => O.path.basename(f)).join(", ")}`);
      check(p.errs.length === 0, `${tag} whole flow: no page / console errors (editor)`, "QW-V20-F25", p.errs.slice(0, 3));
      check(p.eerrs.length === 0, `${tag} whole flow: no page errors in the emulator's tab`, "QW-V20-F25", p.eerrs.slice(0, 3));
      await p.ctx.close();
    }
  }
  if (ONLY.includes("M2")) {
    const tag = "[M2 emulator 2.0 EN]";
    const p = await O.openEmu(b);
    // the Sounds tab's ▲ / ▼ (hear the sound above / below): checked on their own, the sweep's single click can land on a stop
    await O.tab(p, "sounds", 3000);
    const hear = async () => [await p.$$eval("#sb tr.hearing b", (a) => a.map((e) => e.textContent).join()), await p.emu.evaluate(() => window.__qaRx)];
    const h0 = await hear(); await p.locator('#sb .row button:has-text("▼"), #sb .row button:has(.ic-dn)').first().click(); await p.waitForTimeout(900);
    const h1 = await hear(); await p.locator('#sb .row button:has-text("▼"), #sb .row button:has(.ic-dn)').first().click(); await p.waitForTimeout(900);
    const h2 = await hear(); await p.locator('#sb .row button:has-text("▲"), #sb .row button:has(.ic-up)').first().click(); await p.waitForTimeout(900);
    const h3 = await hear();
    check(h1[0] && h2[0] && h2[0] !== h1[0] && h3[0] === h1[0] && h3[1] > h2[1] && h2[1] > h1[1] && h1[1] > h0[1], `${tag} Sounds ▼ ▼ ▲: hears ${h1[0]}, ${h2[0]}, ${h3[0]} on the emulator (frames ${h0[1]}->${h3[1]})`, "QW-V20-V23", [h0, h1, h2, h3]);
    for (const t of TABS) {
      const r = await O.sweep(p, t, { max: 30 });
      const dead = r.filter((x) => x.alive === false);
      const bnd = dead.filter((x) => (BOUNDARY[t] && BOUNDARY[t].test(x.text)) || (t === "sounds" && /^([▲▼]|Hear the sound (above|below)|Escuchar el sonido de (arriba|abajo))/.test(x.text))), real = dead.filter((x) => !bnd.includes(x));
      if (bnd.length) info(`${tag} ${t}: no-op on a boundary (a one-song set) or checked on its own above: ${bnd.map((x) => x.text).join(", ")}`);
      check(real.length === 0, `${tag} tab ${t}: ${r.filter((x) => x.alive).length} of ${r.length} distinct enabled buttons do something`, "QW-V20-V23", real.map((x) => `${x.text}: ${x.what}`));
    }
    check(p.errs.length === 0 && p.eerrs.length === 0, `${tag} every button clicked: no page / console errors`, "QW-V20-F25", [...p.errs, ...p.eerrs].slice(0, 3));
    await p.ctx.close();
  }
  if (ONLY.includes("M3")) {
    const e = await O.openEmu(b); const real = await shows(e); await e.ctx.close();
    const d = await O.open(b, DEMO2); const demo = await shows(d); await d.ctx.close();   // (QA_DEMO2: e.g. "/editor/?demo&fw=2.0&engines=all", f98e4e7)
    info(`demo url: ${DEMO2}`);
    info(`real 2.0: ${JSON.stringify(real)}`);
    info(`demo 2.0: ${JSON.stringify(demo)}`);
    const miss = real.engines.filter((x) => !demo.engines.includes(x)), extra = demo.engines.filter((x) => !real.engines.includes(x));
    check(miss.length === 0 && extra.length === 0, `demo 2.0 lists the real 2.0's engines (real ${real.engines.length}, demo ${demo.engines.length})`, "QW-V20-V25", { onlyReal: miss, onlyDemo: extra });
    for (const k of ["users", "slots", "banks", "velo"]) check(String(real[k]) === String(demo[k]), `demo 2.0 ${k} = real 2.0 ${k} (${demo[k]} / ${real[k]})`, "QW-V20-V25");
  }
  if (ONLY.includes("M4")) {   // the Emulator button as this branch ships it: ../emu/ (no route), which is still 1.4.2 here
    const p = await O.open(b, "/editor/", { wait: 600 });
    const { emu } = await O.L.withEmu(p, p.ctx, { wait: 7000 });
    await O.L.emuTap(emu, "SAVE");
    const conn = await O.msg(p), st = await p.$eval("#status", (e) => e.textContent);
    await O.tab(p, "set"); await p.locator("#lists ol li").first().click().catch(() => {}); await p.waitForTimeout(500);
    const v5 = await p.locator("#sounds table.s5").count();
    info(`[M4 Emulator button, /emu/ as served by this branch] "${st}" "${conn}"; emulator page ${emu.url()}; 2.0 song view ${v5 > 0}`);
    for (const t of TABS) await O.tab(p, t, 900);
    check(p.errs.length === 0, "[M4] editor 2.0 + the /emu/ this branch serves (1.4.2): every tab without errors", "QW-V20-F25", p.errs.slice(0, 3));
    check(v5 > 0, "[M4] the editor's Emulator button (as built here, /emu/) gives a 2.0 unit", "QW-V20-V27", `${st}: the /emu/ of this branch is the 1.4.2 emulator (wasm md5 228edc84...)`);
    await p.ctx.close();
  }
  await b.close();
  O.done("qa-v20-offline-emu");
})();
