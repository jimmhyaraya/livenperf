// SPDX-License-Identifier: GPL-3.0-only
// QA redesign: the sound editor of the UX direction stage 1 (two columns, value cells, section colours, flat graphics).
// Demo FM-1 2.0, song 1 sound 1 (Set tab > Edit); 1000 / 1280 / 1440 / 1920 px and 390 px.
// Expected = the design brief (ux/editor-2.0/index.html, "3. Valores" and "4. Jerarquía"): section colours OSC #6E9BE0,
// FILTER #6CBE8C, ENV #E3CF5C, LFO #E0664A, FX #B77FC4, ARP #6FC2C9; cells >= 72 px, label 16 px, value 32 px, bar 4 px;
// two columns at >= 900 px and nothing cut; at 1280 px the editing fits without scrolling; wheel / drag / arrows / double click.
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd-sound-editor.cjs
const R = require("./qa-rd-lib.cjs");
const { check, info } = R;
const rgb = (h) => { const n = parseInt(h.slice(1), 16); return `rgb(${n >> 16}, ${(n >> 8) & 255}, ${n & 255})`; };
(async () => {
  for (const W of [1000, 1280, 1440, 1920]) {
    const p = await R.open({ width: W, height: 900 });
    await R.openSoundEditor(p);
    const r = await p.evaluate(() => {
      const sed = document.querySelector(".sed"), tw = sed.closest(".tablewrap") || sed.parentElement, tr = tw.getBoundingClientRect();
      const cut = [...sed.querySelectorAll(".vc, fieldset.pg, .play")].filter((e) => e.getBoundingClientRect().right > tr.right + 1)
        .map((e) => (e.tagName === "FIELDSET" ? "[" + e.querySelector("legend, .grh .grt").textContent + "]" : e.classList.contains("play") ? "[piano]" : e.getAttribute("aria-label")));
      const fs = [...sed.querySelectorAll("fieldset.pg")], top = fs[0].getBoundingClientRect().top, bot = fs[fs.length - 1].getBoundingClientRect().bottom;
      const trunc = [...sed.querySelectorAll(".vclab")].filter((e) => e.scrollWidth > e.clientWidth + 1).map((e) => e.textContent);
      return { cols: getComputedStyle(sed.querySelector(".sedgrid")).gridTemplateColumns.split(" ").length, cut, h: Math.round(bot - top), trunc };
    });
    info(`${W}px: ${r.cols} columns, panels ${r.h} px tall, cut ${JSON.stringify(r.cut)}, labels with ellipsis ${JSON.stringify(r.trunc)}`);
    check(r.cols === 2, `${W} px: two columns`);
    check(r.cut.length === 0, `${W} px: no panel or value cell cut at the right of the editor`, "RD-5", r.cut);
    check(r.trunc.length === 0, `${W} px: no value-cell label cut with an ellipsis`, "RD-12", r.trunc);
    if (W === 1280) {
      check(r.h <= 900, "1280 px: the editing panels fit in one 900 px screen (brief: 'cabe sin desplazarse')", "RD-6", r.h + " px");
      await p.locator(".sed").scrollIntoViewIfNeeded(); await R.shot(p, "rd-sed-1280.png", { full: true });
      // section colours
      const leg = await p.evaluate(() => Object.fromEntries([...document.querySelectorAll(".sed fieldset.pg")].map((f) => [f.querySelector("legend, .grh .grt").textContent.trim(), getComputedStyle(f.querySelector("legend, .grh .grt")).color]   /* (stage 5: the panel header .grh replaces the legend) */)));
      info("legend colours " + JSON.stringify(leg));
      const want = { OSC: "#6E9BE0", FLT: "#6CBE8C", Envelope: "#E3CF5C", LFO: "#E0664A", Effects: "#B77FC4", Arpeggiator: "#6FC2C9" };
      // (stage 5: headers "OSC 1/2", "FLT 2/2", "ENV", "LFO"; EFFECTS / ARP are strip labels, checked in qa-rd3-layout)
      const alias = { OSC: /^OSC\b/, FLT: /^(FLT|FILTER)\b/, Envelope: /^(Envelope|ENV)\b/i, LFO: /^LFO\b/ };
      for (const [k, c] of Object.entries(want)) { if (!alias[k]) continue; const key = Object.keys(leg).find((x) => alias[k].test(x)); check(leg[key] === rgb(c), `section colour ${k} (${key}) = ${c}`, "RD-11", leg[key]); }
      // value cell anatomy
      const a = await p.evaluate(() => { const e = document.querySelector(".sed .vc"), cs = (s) => getComputedStyle(e.querySelector(s));
        return { h: e.getBoundingClientRect().height, lab: cs(".vclab").fontSize, val: cs(".vcval").fontSize, bar: e.querySelector(".vcbar").getBoundingClientRect().height, role: e.getAttribute("role"), tab: e.tabIndex,
          vfont: document.fonts.check('32px "' + cs(".vcval").fontFamily.split(",")[0].trim() + '"'), fam: cs(".vcval").fontFamily }; });
      check(a.h >= 72 && a.lab === "16px" && a.val === "32px" && a.bar === 4, "value cell: >= 72 px, label 16 px, value 32 px, bar 4 px", "", a);
      check(a.role === "slider" && a.tab === 0, "value cell: a focusable slider");
      const vt = await p.evaluate(() => { const t = document.querySelector(".sed svg.vz text"); return t ? getComputedStyle(t).fontSize : null; });
      check(!vt || vt === "16px", "graphic labels in the LNP letter only at 16 / 32 px (brief)", "RD-12", vt);
      // OSC picture (WAVE / SHAPE cells in the demo)
      const osc = await p.evaluate(() => { const s = document.querySelector(".sed fieldset.sc-osc svg.vz, .sed fieldset.sc-osc canvas.grc"); return s ? (s.style.display === "none" ? "none" : "shown") : "absent"; });   // (stage 4/5: graphs.js canvas)
      check(osc === "shown", "OSC panel shows its waveform picture (WAVE / SHAPE cells)", "RD-17", osc);
      // the wheel over a cell scrolls the page and does not change the value
      const cell = p.locator(".sed fieldset.sc-env .vc").first(); await cell.scrollIntoViewIfNeeded();
      const v0 = +(await cell.getAttribute("aria-valuenow")), y0 = await p.evaluate(() => scrollY);
      await cell.hover(); await p.mouse.wheel(0, 400); await p.waitForTimeout(500);
      const v1 = +(await cell.getAttribute("aria-valuenow")), y1 = await p.evaluate(() => scrollY);
      check(v1 === v0, "wheel over a value cell while scrolling the page: the value does not change", "RD-7", { v0, v1, scrollY: [y0, y1] });
      // keyboard
      await cell.focus(); await p.keyboard.press("Home"); const k0 = +(await cell.getAttribute("aria-valuenow"));
      await p.keyboard.press("ArrowUp"); await p.keyboard.press("ArrowRight"); const k1 = +(await cell.getAttribute("aria-valuenow"));
      await p.keyboard.press("End"); const k2 = +(await cell.getAttribute("aria-valuenow"));
      check(k1 === k0 + 2 && k2 === +(await cell.getAttribute("aria-valuemax")), "keys: Home, ArrowUp/Right +1, End = max", "", { k0, k1, k2 });
      const outline = await cell.evaluate((e) => getComputedStyle(e).outlineStyle);
      check(outline !== "none", "a focused value cell shows its focus ring");
      // live graphics: the moved cell is marked in the picture (brief)
      const hl = await p.evaluate(() => document.querySelectorAll(".sed svg.vz .on, .sed svg.vz .hl, .sed svg.vz [data-on]").length);
      check(hl > 0, "the graphic marks the point of the cell being moved (brief 'resalta su punto o tramo')", "RD-18", hl);
    }
    if (W === 1440) await R.shot(p, "rd-sed-1440.png", { full: true });
    check(p.errs.length === 0, `${W} px: no page errors`, "", p.errs.slice(0, 3));
    await R.close();
  }
  // double click = the sound's own value (brief: "doble clic vuelve al valor de origen"): DEMO PAD U01 has ATK 0 (DESC default 10)
  {
    const p = await R.open({ width: 1440, height: 1000, ls: { "lnp.editor.sndview": "list" } });   // (7ba2738: cards by default; this block reads the list)
    await R.tab(p, "sounds", 2500);
    await p.locator("#sb table.snd tbody tr", { hasText: "DEMO PAD" }).locator("button", { hasText: /^Edit$/ }).click();
    await p.waitForSelector(".sed .vc", { timeout: 15000 }); await p.waitForTimeout(1000);
    const atk = p.locator('.sed fieldset.sc-env .vc[aria-label="ATK"], .sed fieldset.sc-env .vc[aria-label="ATTACK"]').first();
    const orig = +(await atk.getAttribute("aria-valuenow"));
    await atk.focus(); for (let i = 0; i < 5; i++) await p.keyboard.press("ArrowUp");
    await atk.dblclick(); await p.waitForTimeout(300);
    const back = +(await atk.getAttribute("aria-valuenow"));
    check(back === orig, "double click on ATK of DEMO PAD returns to the sound's own value", "RD-18", { orig, back });
    await R.close();
  }
  // 390 px: one column, nothing out of the screen
  {
    const p = await R.open({ width: 390, height: 844, lang: "es" });
    await R.openSoundEditor(p);
    const r = await p.evaluate(() => { const sed = document.querySelector(".sed"); return { w: Math.round(sed.getBoundingClientRect().width), cols: getComputedStyle(sed.querySelector(".sedgrid")).gridTemplateColumns.split(" ").length }; });
    check(r.cols === 1, "390 px: one column");
    check(r.w <= 390, "390 px: the sound editor fits the screen width (no sideways scroll to reach the cells)", "RD-6", r.w + " px wide");
    await R.shot(p, "rd-sed-390-es.png", { full: true });
    await R.close();
  }
  R.done("qa-rd-sound-editor");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd-sound-editor"); });
