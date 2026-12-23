// SPDX-License-Identifier: GPL-3.0-only
// QA: what a visitor sees first. With no unit connected and in the plain demo the editor speaks as the published firmware
// (PRESET, BANK, BANK ORDER), in every tab, its "?" helps and its messages, EN / ES, at 1280 and 390 px; the demo lists its
// factory presets and says nothing on the console; an old unit keeps its own words, also after it is disconnected; and the
// work with no unit: a new bank, its name, Save, Open again with no unit and in the demo, Send.
// Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-set-names.cjs
const L = require("./qa-set-lib.cjs");
const { check, fs } = L;
const OLD = {
  en: /\b(songs?|setlists?|sounds?|parts|tracks?|bank list|the set|set & \w+|units? before 1\.\d|1\.\d or later)\b/i,
  es: /\b(canci[oó]n(es)?|setlists?|sonidos?|pistas?|lista de bancos|(el|del|al) set|set y \w+|presets y partes|partes de|equipos anteriores a 1\.\d)(?![a-zñáéíóú])/i,
};
// ("banco" took the place of "canción": a word left in the feminine)
const FEM = /\b(una|esa|esta|otra|misma|la) banco\b|\bbanco (nueva|pedida|vacía|elegida|sola|abierta)\b|banco que tenías elegida|banco para editarla|\bcrea una ahí|\by la abre\b|\bla saca del orden|\bmarca las que están|\bversión de ella\b|\bbancos (nuevas|vacías)\b|(B01\.\.\.) o \1/i;
// (hidden controls are not read: only what is on the screen, and the texts of what is on the screen)
const texts = (p) => p.evaluate(() => {
  document.querySelectorAll("details").forEach((d) => { d.open = true; });
  const out = new Set(), w = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT); let n;
  while ((n = w.nextNode())) { const e = n.parentElement, t = n.data.replace(/\s+/g, " ").trim(); if (t && !e.closest("script,style") && e.getClientRects().length) out.add(t); }
  for (const e of document.querySelectorAll("[title],[placeholder],[aria-label]")) if (e.getClientRects().length) for (const a of ["title", "placeholder", "aria-label"]) if (e.getAttribute(a)) out.add(e.getAttribute(a));
  return [...out];
});
const TABS = (p) => p.$$eval("#tabs button[data-tab]", (x) => x.filter((e) => e.getClientRects().length).map((e) => e.dataset.tab));
// (Community is kept offline here: its two console lines are the QA's own doing)
const real = (errs) => errs.filter((e) => !/net::ERR_|Failed to fetch/.test(e));
// (a .mid file has tracks: that word is its own)
const FINE = /\.mid\b/;
// (QW-26-6) the drums of a kit are "drum sounds", not presets: taken out before a text is looked at
const DRUMS = /\bdrum sounds?\b|\bsonidos? de batería/gi;
const names = (p) => p.evaluate(() => [...document.querySelectorAll("#tabs button")].slice(0, 2).map((e) => e.textContent.trim()).join(" | "));

(async () => {
  const b = await L.launch();
  const open = async (q, opt = {}) => L.editor(b, "/editor/" + q, { wait: q ? 2200 : 900, ...opt });
  const cases = [["no unit", ""], ["demo", "?demo"], ["SMK demo", "?demo&board=1"]].flatMap(([t, q]) => ["en", "es"].flatMap((l) => [1280, 390].map((w) => [t, q, l, w])));
  const one = async ([tag, q, lang, width]) => {
    const T = `[${tag}, ${lang}, ${width} px]`, { ctx, p, errs } = await open(q, { lang, viewport: { width, height: 900 } });
    const old = new Set(), fem = new Set(), tabs = await TABS(p);
    const look = (t, list) => { for (const s of list) { if (OLD[lang].test(s.replace(DRUMS, "")) && !FINE.test(s)) old.add(`${t}: ${s.slice(0, 110)}`); if (lang === "es" && FEM.test(s)) fem.add(`${t}: ${s.match(FEM)[0]}`); } };
    check(tabs.length >= 9, `${T} its tabs are there`, String(tabs));
    for (const t of tabs) {
      await L.tab(p, t); await p.waitForTimeout(450); look(t, await texts(p));
      if (width === 1280) {   // the "?" helps
        const hs = p.locator("button.hlp:visible"), k = await hs.count();
        for (let i = 0; i < k; i++) { try { await hs.nth(i).click({ timeout: 800 }); } catch { continue; } await p.waitForTimeout(30); look(t + " ?", await p.evaluate(() => [...document.querySelectorAll("[role=dialog],[role=tooltip],.pop,.help-pop")].filter((e) => e.getClientRects().length).map((e) => e.textContent.replace(/\s+/g, " ").trim()))); }
        await p.keyboard.press("Escape");
      }
      if (t === "sounds" && q) { await p.waitForTimeout(600); const n = await p.evaluate(() => +((document.querySelector("main").innerText.match(/(\d+) (?:preset|sound|sonido)\(s\)\./) || [])[1] || 0)); check(n >= 70, `${T} the demo lists its factory presets`, String(n)); }
    }
    check(!old.size, `${T} the published version's words`, `${old.size}: ${[...old].slice(0, 6).join(" // ")}`);
    if (lang === "es") check(!fem.size, `${T} "banco" in the masculine`, `${fem.size}: ${[...fem].slice(0, 12).join(" // ")}`);
    check(!real(errs).length, `${T} no page / console errors`, real(errs).slice(0, 2).join(" | ").slice(0, 200));
    await ctx.close();
  };
  await Promise.all([0, 1, 2].map(async () => { for (let c; (c = cases.shift());) await one(c); }));
  // the choices of the SMK-37's selects and the pads' help (an <option> has no box of its own: texts() does not see it)
  for (const lang of ["en", "es"]) {
    const { ctx, p } = await open("?demo&board=1", { lang }); await L.tab(p, "device"); await p.waitForTimeout(900);
    const o = await p.$$eval("main option", (x) => [...new Set(x.map((e) => e.textContent.trim()))].filter((t) => /\b(SONGS?|SOUNDS?|SETLIST|PARTS?)\b/i.test(t)));
    check(!o.length, `[SMK demo, ${lang}] QW-25-15: the selects' choices as the unit says them`, o.join(", "));
    const hs = p.locator("main button.hlp:visible"), k = await hs.count(), bad = new Set();
    for (let i = 0; i < k; i++) { try { await hs.nth(i).click({ timeout: 800 }); } catch { continue; } await p.waitForTimeout(30); for (const t of await p.evaluate(() => [...document.querySelectorAll("[role=dialog],[role=tooltip],.pop,.help-pop")].filter((e) => e.getClientRects().length).map((e) => e.textContent))) if (/\bSOUNDS\b|\bSONGS\b/.test(t)) bad.add(t.slice(0, 80)); }
    check(!bad.size, `[SMK demo, ${lang}] QW-25-16: the helps name the modes as the unit`, [...bad].join(" // ")); await ctx.close();
  }
  // each version its own words, the same after Disconnect
  for (const [fw, re] of [["0.9", /song.* \| Sounds$/i], ["1.4.1", /song.* \| Sounds$/i], ["2.0", /song.* \| Sounds$/i], ["2.1", /banks \| Presets$/i], ["2.2", /banks \| Presets$/i], ["2.4", /banks \| Presets$/i], ...(parseFloat(require("../../../../docs/install/manifest.json").version) >= 2.5 ? [["2.5", /banks \| Presets$/i]] : [])]) {
    const { ctx, p } = await open("?demo&fw=" + fw), a = await names(p);
    check(re.test(a), `[demo ${fw}] its own words`, a);
    await p.click("#bOff"); await p.waitForTimeout(400);
    check((await names(p)) === a, `[demo ${fw}] the same words after Disconnect`, await names(p)); await ctx.close();
  }
  // the work with no unit
  const file = fs.mkdtempSync("/tmp/qa-set-names-") + "/banks.json";
  const row1 = (p) => p.$eval("#lists section:nth-child(2) ul.list li:nth-child(1)", (e) => e.textContent.trim());
  {
    const { ctx, p, errs } = await open("");
    await p.click("#bNew"); await p.waitForTimeout(500);
    const nm = p.locator("#song .grid").first().locator("label.f:nth-child(1) input"); await nm.fill("SIN EQUIPO"); await nm.press("Tab"); await p.waitForTimeout(200);
    check(/^B01.*SIN EQUIPO/.test(await row1(p)), "[no unit] a new bank, B01, with its name", await row1(p));
    for (const t of await TABS(p)) { await L.tab(p, t); await p.waitForTimeout(200); }
    const [dl] = await Promise.all([p.waitForEvent("download", { timeout: 15000 }), p.click("#bSave")]); await dl.saveAs(file);
    check(!real(errs).length, "[no unit] every tab with a bank made: no errors", real(errs).join(" | ").slice(0, 300)); await ctx.close();
  }
  for (const [tag, q] of [["no unit", ""], ["demo", "?demo"]]) {
    const { ctx, p, errs } = await open(q);
    await p.setInputFiles("#fOpen", file); await p.waitForTimeout(900);
    check(/SIN EQUIPO/.test(await row1(p)), `[${tag}] the file saved with no unit opens`, `${await row1(p)} / ${await L.msg(p)}`);
    if (q) { await p.click("#bSend"); await L.waitWork(p); check(/^Sent:/.test(await L.msg(p)), "[demo] and it is sent", await L.msg(p)); await p.click("#bRead"); await L.waitWork(p); check(/SIN EQUIPO/.test(await row1(p)), "[demo] read back, the unit has it", await row1(p)); }
    check(!real(errs).length, `[${tag}] no errors`, real(errs).join(" | ").slice(0, 300)); await ctx.close();
  }
  await b.close();
  L.done("qa-set-names");
})();
