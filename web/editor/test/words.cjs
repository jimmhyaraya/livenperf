// The words a first-time visitor reads: no unit, and the plain demo, must say what the published version says
// (PRESET, BANK, BANK ORDER), in every tab, in English and Spanish. A 1.4 unit keeps its own words.
//   NODE_PATH=$(npm root -g) BASE=http://localhost:8766/editor/ node web/editor/test/words.cjs
const { chromium } = require("playwright");
const BASE = process.env.BASE || "http://localhost:8766/editor/";
const OLD = {
  en: /\b(songs?|setlists?|sounds?|parts?|bank list|in the set|the set|to set|set & \w+)\b/i,
  es: /\b(canci[oó]n(es)?|setlists?|sonidos?|partes|lista de bancos|(el|del|al) set|set y \w+)(?![a-zñáéíóú])/i,
};
const FINE = [/takes? .*from this unit|parte (con|como)|con el que parte/i, /set de ejemplo|example set|set of|set de samples/i, /^SONG LEAD$/, /^LIVEnPERF original\. This sound is licensed /];   // (the last: the note written in our own packs, not the page's words)
(async () => {
  const b = await chromium.launch(); let bad = 0;
  const say = (ok, t) => { console.log((ok ? "ok    " : "FAIL  ") + t); if (!ok) bad++; };
  for (const lang of ["en", "es"]) for (const [name, q, old] of [["no unit", "", false], ["demo", "?demo", false], ["demo 1.4", "?demo&fw=1.4", true]]) {
    const p = await b.newPage({ viewport: { width: 1400, height: 900 } }), errs = [], hits = new Set();
    p.on("pageerror", (e) => errs.push(e.message));
    p.on("console", (m) => { if (m.type() === "error" && /Error:/.test(m.text()) && !/Failed to fetch/.test(m.text())) errs.push(m.text().slice(0, 160)); });
    await p.goto(BASE + q); await p.waitForTimeout(q ? 2500 : 900);
    if (await p.evaluate(() => document.documentElement.lang) !== lang) { await p.click("#bLang"); await p.waitForTimeout(400); }
    for (const t of await p.$$eval("#tabs button", (x) => x.filter((e) => e.getClientRects().length).map((e) => e.dataset.tab))) {
      await p.click(`#tabs [data-tab=${t}]`); await p.waitForTimeout(400);
      const L = await p.evaluate(() => {
        document.querySelectorAll("details").forEach((d) => { d.open = true; });
        const L = [], w = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT); let n;
        while ((n = w.nextNode())) { const e = n.parentElement; if (!e.closest("script,style") && e.getClientRects().length && n.data.trim()) L.push(n.data.trim()); }
        for (const e of document.querySelectorAll("[title],[placeholder],[aria-label]")) if (e.getClientRects().length) for (const a of ["title", "placeholder", "aria-label"]) if (e.getAttribute(a)) L.push(e.getAttribute(a));
        return L;
      });
      for (const s of L) if (OLD[lang].test(s) && !FINE.some((r) => r.test(s))) hits.add(`${t}: ${s.slice(0, 160)}`);
    }
    if (old) say(hits.size > 5, `${lang} ${name}: keeps its own words`);
    else { say(!hits.size, `${lang} ${name}: the published version's words`); for (const h of hits) console.log("        " + h); }
    say(!errs.length, `${lang} ${name}: no page errors ${errs.join("; ")}`);
    if (name === "demo") { await p.click("#tabs [data-tab=sounds]"); await p.waitForTimeout(1500); const n = await p.evaluate(() => (document.querySelector("#main").innerText.match(/(FACTORY|FÁBRICA)$/gm) || []).length); say(n > 60, `${lang} demo: the factory presets are listed (${n})`); }
    await p.close();
  }
  await b.close(); console.log(bad ? `${bad} FAILED` : "words: all ok"); process.exit(bad ? 1 : 0);
})();
