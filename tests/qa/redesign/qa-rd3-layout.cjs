// SPDX-License-Identifier: GPL-3.0-only
// QA redesign stage 3/4: the sound view (Sounds tab > DEMO PAD > Edit) and the Sounds tab at 390 / 1000 / 1280 / 1440 px,
// EN and ES: nothing cut at the right, the view in one screen (brief "Una pantalla"), strip colours (RD-11), cell size,
// labels cut with an ellipsis (RD-12), missing glyphs of the LNP letter in the new texts (RD-9), English left in ES.
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd3-layout.cjs
const R = require("./qa-rd-lib.cjs");
const { check, info } = R;
const rgb = (h) => { const n = parseInt(h.slice(1), 16); return `rgb(${n >> 16}, ${(n >> 8) & 255}, ${n & 255})`; };
const GLYPHS = new Set([..." !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~",
  ...Array.from({ length: 96 }, (_, i) => String.fromCharCode(0xa0 + i))]);   // (f98e4e7: lnp.ttf / lnpbig.ttf hold Latin-1, 0x20-0x7e and 0xa0-0xff)
(async () => {
  for (const lang of ["en", "es"]) for (const W of [390, 1000, 1280, 1440]) {
    const p = await R.open({ width: W, height: W === 390 ? 844 : 900, lang });
    await R.tab(p, "sounds", 2500);
    await p.locator("#sb .scard", { hasText: "DEMO PAD" }).first().click();
    await p.locator("#sb .sbact button", { hasText: /^(Edit|Editar)$/ }).click();
    await p.waitForSelector(".sed .vc", { timeout: 15000 }); await p.waitForTimeout(1200);
    const r = await p.evaluate(() => {
      const sed = document.querySelector(".sed"), vw = document.documentElement.clientWidth;
      const cut = [...sed.querySelectorAll(".vc, fieldset.pg, .sgrp, .sedact button, .kbtn")].filter((e) => e.getBoundingClientRect().right > vw + 1)
        .map((e) => e.getAttribute("aria-label") || (e.querySelector("legend, .slab") || e).textContent.trim().slice(0, 20));
      const trunc = [...sed.querySelectorAll(".vclab, .slab, .pagecap")].filter((e) => e.scrollWidth > e.clientWidth + 1).map((e) => e.textContent);
      const vc = sed.querySelector(".sedgrid .vc").getBoundingClientRect();
      const lnp = [...sed.querySelectorAll("*")].filter((e) => e.childElementCount === 0 && e.textContent.trim() && /LNP/.test(getComputedStyle(e).fontFamily.split(",")[0])).map((e) => e.textContent.trim());
      return { sw: document.documentElement.scrollWidth, cut, trunc, h: Math.round(sed.getBoundingClientRect().height), vh: innerHeight, vcH: Math.round(vc.height), vcW: Math.round(vc.width),
        strip: Object.fromEntries([...sed.querySelectorAll(".sgrp")].map((g) => [g.querySelector(".slab").textContent, getComputedStyle(g.querySelector(".slab")).color])), lnp,
        text: sed.innerText };
    });
    const miss = [...new Set(r.lnp.filter((t) => [...t].some((c) => !GLYPHS.has(c))))];
    info(`${lang} ${W}: page width ${r.sw}, view ${r.h} px tall (screen ${r.vh}), cell ${r.vcW}x${r.vcH}, cut ${JSON.stringify(r.cut)}, ellipsis ${JSON.stringify(r.trunc)}, missing glyphs ${JSON.stringify(miss)}`);
    check(r.sw <= W + 1 && r.cut.length === 0, `${lang} ${W} px sound view: nothing cut at the right, no sideways scroll`, "RD-5", { sw: r.sw, cut: r.cut });
    if (W >= 1280) check(r.h <= r.vh, `${lang} ${W} px sound view fits one screen (brief)`, "RD-6", r.h);
    check(r.trunc.length === 0, `${lang} ${W} px: no label cut with an ellipsis`, "RD-12", r.trunc);
    check(miss.length === 0, `${lang} ${W} px: the LNP letter has every character of the view's texts`, "RD-9", miss);
    if (lang === "es") {
      const eng = (r.text.match(/\b(Undo changes|Close without saving|Discard|Save to|SOUNDS|ATTACK|DECAY|RELEASE|SUSTAIN|LEVEL|EFFECTS|KEYBOARD|TO FILTER|TO PITCH|FADE IN)\b/g) || []);
      check(eng.length === 0, `es ${W} px: no English in the sound view`, "RD-27", [...new Set(eng)]);
    }
    if (W === 1440 && lang === "en") {
      const want = { ARP: "#6FC2C9", EFFECTS: "#B77FC4" };
      for (const [k, c] of Object.entries(want)) check(r.strip[k] === rgb(c), `RD-11 strip label ${k} = ${c}`, "RD-11", r.strip[k]);
      info("strip colours " + JSON.stringify(r.strip));
      check(r.vcH >= 72, "value cell height >= 72 px (brief; stage 2 'compact layout')", "RD-28", r.vcH);
    }
    await R.shot(p, `rd3-soundview-${lang}-${W}.png`, { full: true });
    check(p.errs.length === 0, `${lang} ${W}: no page errors`, "", p.errs.slice(0, 3));
    await R.close();
  }
  // the Sounds tab with the song panel at 1280 / 1000
  for (const W of [1000, 1280]) {
    const p = await R.open({ width: W, height: 900 });
    await R.tab(p, "sounds", 2500);
    const o = await p.evaluate(() => ({ sw: document.documentElement.scrollWidth, panel: !!document.querySelector("#libpanel"), pr: document.querySelector("#libpanel") ? Math.round(document.querySelector("#libpanel").getBoundingClientRect().right) : 0,
      nmCut: [...document.querySelectorAll("#libpanel li .nm")].filter((e) => e.getBoundingClientRect().right > document.querySelector("#libpanel").getBoundingClientRect().right).map((e) => e.textContent) }));
    info(`Sounds tab ${W}: ` + JSON.stringify(o));
    check(o.sw <= W + 1 && o.pr <= W, `Sounds tab ${W} px: cards + song panel fit`, "", o);
    check(o.nmCut.length === 0, `Sounds tab ${W} px: the panel's sound names are not cut`, "", o.nmCut);
    await R.shot(p, `rd3-sounds-${W}.png`);
    await R.close();
  }
  R.done("qa-rd3-layout");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd3-layout"); });
