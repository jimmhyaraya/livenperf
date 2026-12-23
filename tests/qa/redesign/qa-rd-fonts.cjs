// SPDX-License-Identifier: GPL-3.0-only
// QA redesign: the LNP letters (fonts/lnp.ttf, lnpbig.ttf) and the typography of stage 1, EN / ES, 1280 / 390 px.
//  - the font files load (200, no 404), document.fonts says loaded, the CSS families used exist
//  - every text drawn in LNP has its glyphs in the font (the files hold 95 ASCII glyphs: an accent falls back)
//  - headings: only the titles take the 32 px letter (not a select or a counter inside the heading)
//  - the Set tab's sounds table keeps the sound names readable at 1280 px (not one letter per line)
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd-fonts.cjs
const R = require("./qa-rd-lib.cjs");
const { check, info } = R;
(async () => {
  for (const [lang, W] of [["en", 1280], ["es", 1280], ["es", 390]]) {
    const p = await R.open({ width: W, height: 900, lang });
    const fontResp = [];
    p.on("response", (r) => { if (/\.ttf/.test(r.url())) fontResp.push(r.status() + " " + r.url().replace(R.BASE, "")); });
    await p.reload(); await p.waitForTimeout(2500);
    await R.openSoundEditor(p);
    const f = await p.evaluate(async () => { await document.fonts.ready; return [...document.fonts].map((x) => x.family.replace(/"/g, "") + ":" + x.status); });
    if (W === 1280 && lang === "en") {
      check(fontResp.length >= 2 && fontResp.every((x) => x.startsWith("200")), "LNP font files load with 200", "", fontResp);
      check(f.includes("LNP:loaded") && f.includes("LNPBig:loaded"), "document.fonts: LNP and LNPBig loaded", "", f);
      check(p.bad.length === 0, "no 4xx/5xx while loading the editor", "", p.bad.slice(0, 4));
      const fam = await p.evaluate(() => getComputedStyle(document.querySelector(".vcval")).fontFamily.split(",")[0].trim());
      const same = await p.evaluate(() => { const c = document.createElement("canvas").getContext("2d"); const w = (f) => { c.font = f; return c.measureText("0123456789").width; }; return w('32px LNPBIG') === w('32px LNPBig') && w('32px LNPBig') !== w('32px monospace'); });
      check(same, "the value cell's family (written LNPBIG in viz2.css) resolves to the LNPBig font", "", fam);
    }
    // glyph coverage: LNP texts with characters outside printable ASCII. (04f64dd: Set > Edit is the sound's own view, without the
    // lists and the song rows: the sound view, the Set tab and the Sounds tab are scanned one after the other)
    for (const view of ["sound view", "Set", "Sounds"]) {
    if (view !== "sound view" && await p.locator(".sed .backbtn").count()) { await p.locator(".sed .backbtn").click(); await p.waitForTimeout(1200); }
    if (view === "Set") await R.tab(p, "set", 1200);
    if (view === "Sounds") await R.tab(p, "sounds", 2500);
    const miss = await p.evaluate(() => {
      const out = new Set();
      document.querySelectorAll("button, th, legend, h1, h2, .vclab, .vcval, #tabs button").forEach((e) => {
        if (e.closest("[hidden]") || !e.offsetParent) return;
        if (!/LNP/i.test(getComputedStyle(e).fontFamily.split(",")[0])) return;
        const t = [...e.childNodes].filter((n) => n.nodeType === 3).map((n) => n.textContent).join("").trim();
        const bad = [...t].filter((c) => { const n = c.charCodeAt(0); return n > 126 && (n < 0xa0 || n > 0xff); });   // (f98e4e7: the LNP fonts hold Latin-1, 0x20-0xff)
        if (bad.length) out.add(t.slice(0, 28) + " [" + [...new Set(bad)].join("") + "]");
      });
      return [...out];
    });
    info(`${lang} ${W} ${view}: ${miss.length} LNP texts with characters the font does not have: ${JSON.stringify(miss.slice(0, 12))}`);
    check(miss.length === 0, `${lang} ${W} px ${view}: every text in the LNP letter has its glyphs in the font (accents, ▲▼✕, −, …)`, "RD-9", miss.slice(0, 8));
    // heading letter only on titles
    const big = await p.evaluate(() => [...document.querySelectorAll("main h2 select, main h2 .sp ~ *, main h2 span:not(.o):not(.sp)")].filter((e) => e.offsetParent && parseFloat(getComputedStyle(e).fontSize) >= 30).map((e) => e.tagName + ":" + (e.textContent || "").trim().slice(0, 20)));
    check(big.length === 0, `${lang} ${W} px ${view}: no control or counter inside a heading in the 32 px letter`, "RD-10", big.slice(0, 6));
    // the Set tab's sounds table: sound names readable
    const nm = await p.evaluate(() => [...document.querySelectorAll("#sounds table tbody tr td:nth-child(2) b")].slice(0, 5).map((b) => { const r = b.getBoundingClientRect(), lh = parseFloat(getComputedStyle(b).lineHeight) || 20; return { t: b.textContent, w: Math.round(r.width), lines: Math.round(r.height / lh) }; }));
    const worst = nm.reduce((m, x) => Math.max(m, x.lines), 0);
    info(`${lang} ${W} ${view}: sound names in the Set table ${JSON.stringify(nm.slice(0, 3))}`);
    if (W === 1280 && view === "Set") check(nm.length > 0 && worst <= 2, `${lang} 1280 px: the Set table's sound names take at most 2 lines`, "RD-8", nm.slice(0, 3));
    // labels styled as buttons: same letter as the buttons
    const odd = await p.evaluate(() => [...document.querySelectorAll("header label, #sb h2 label, #sounds h2 label, header select")].filter((e) => e.offsetParent && !/LNP/.test(getComputedStyle(e).fontFamily)).map((e) => e.textContent.trim().slice(0, 20)));
    check(odd.length === 0, `${lang} ${W} px ${view}: header / card buttons all in the same letter (no file-picker labels in another)`, "RD-10", odd);
    }
    await R.shot(p, `rd-fonts-${lang}-${W}.png`);
    await R.close();
  }
  R.done("qa-rd-fonts");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd-fonts"); });
