// SPDX-License-Identifier: GPL-3.0-only
// QA qa-sonidos: Spanish texts and a 390 px phone on the Sounds, Library, Patterns, Pedals (SMK faders) and Set tabs,
// and the Community tab offline (no account: it must say it plainly, no error). Demo 1.4.1 FM-1 and SMK-37.
// Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-snd-i18n.cjs
const U = require("./qa-snd-util.cjs");
const { check } = U;
(async () => {
  for (const [q, w] of [["?demo&fw=1.4.1", 1400], ["?demo&fw=1.4.1&board=1", 390]]) {
    const { b, p, errs } = await U.open(q, { width: w, height: 900, lang: "es" });
    const STR = await p.evaluate(async () => (await import("./js/i18n.js")).STR);
    // English strings (buttons, labels) that have a different Spanish one: seen in Spanish = a leftover
    const enOnly = new Set(Object.entries(STR.en).filter(([k, v]) => typeof v === "string" && v.length > 2 && v.length < 40 && !/[{]/.test(v) && STR.es[k] && STR.es[k] !== v).map(([, v]) => v));
    // (editor redesign: "Play" = playTitle and "LEVEL" = sgMix are also the unit's own words, PLAY menu and fader LEVEL,
    // the same in both languages there: not leftovers)
    enOnly.delete("Play"); enOnly.delete("LEVEL");
    for (const t of ["set", "sounds", "users", "patterns", "pedals", "community"]) {
      await U.tab(p, t, t === "sounds" || t === "users" ? 5000 : 2000);
      const texts = await p.$$eval("main button, main label > span, main th, main h2, main option, main legend", (els) => els.filter((e) => e.offsetParent !== null || e.tagName === "OPTION").map((e) => e.childNodes.length ? [...e.childNodes].filter((n) => n.nodeType === 3).map((n) => n.textContent.trim()).join(" ").trim() : e.textContent.trim()).filter(Boolean));
      const left = [...new Set(texts.filter((x) => enOnly.has(x)))];
      check(left.length === 0, `${q} ES ${t}: no English leftovers`, left);
      if (w <= 400) {
        const ov = await p.evaluate(() => ({ sw: document.documentElement.scrollWidth, cw: document.documentElement.clientWidth }));
        check(ov.sw <= ov.cw + 1, `390 px ${t}: no page-wide horizontal scroll`, ov);
        const cut = await p.$$eval("main button", (bs) => bs.filter((x) => x.offsetParent && !x.closest(".tablewrap,.pscroll,.ugrid")).map((x) => { const r = x.getBoundingClientRect(); return r.right > innerWidth + 1 ? x.textContent.trim() : null; }).filter(Boolean));
        check(cut.length === 0, `390 px ${t}: no button cut at the right edge`, [...new Set(cut)].slice(0, 10));
        await U.shot(p, `es390-${t}`);
      }
    }
    await U.tab(p, "community", 4000);
    const ct = await p.textContent("main");
    check(/Muy pronto|No se pudo conectar|conexión/i.test(ct), "Community: 'coming soon' or offline said in Spanish", ct.slice(0, 200));
    check(!/TypeError|Failed to fetch|undefined/.test(ct), "Community: no technical words", ct.slice(0, 300));
    check(errs.length === 0, "no page errors", errs);
    await b.close();
  }
  U.done("qa-snd-i18n");
})().catch((e) => { console.error(e); process.exit(1); });
