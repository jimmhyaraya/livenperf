// SPDX-License-Identifier: GPL-3.0-only
// QA redesign f98e4e7 (stage 6 "800px edit bar"): while a sound is edited at >= 1000 px its header (back, name, engine, preset,
// transposition, Undo / Discard / Save) goes into the top bar, between the connection and the language button (app.js sedBar).
// Checks, EN and ES, 1000 / 1100 / 1200 / 1280 / 1440 x 800: no two controls of that bar overlap, the name field is wide enough
// to read the name, the engine and preset selects show their whole text, no sideways / page scroll, the view fits 800 px.
// Demo ?demo&fw=2.0&engines=all, DEMO PAD (U01). Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd7-editbar.cjs
const R = require("./qa-rd-lib.cjs");
const { check, info } = R;
(async () => {
  for (const lang of ["en", "es"]) for (const W of [1000, 1100, 1200, 1280, 1440]) {
    const p = await R.open({ url: "/editor/?demo&fw=2.0&engines=all", width: W, height: 800, lang });
    await p.waitForTimeout(1500);
    await R.tab(p, "sounds", 2500);
    await p.locator("#sb .scard", { hasText: "DEMO PAD" }).first().click();
    await p.locator("#sb .sbact button", { hasText: /^(Edit|Editar)$/ }).click();
    await p.waitForSelector(".sed .vc", { timeout: 15000 }); await p.waitForTimeout(1200);
    const r = await p.evaluate(() => {
      const vis = (e) => e.getClientRects().length > 0 && getComputedStyle(e).visibility !== "hidden" && getComputedStyle(e).display !== "none";
      const lab = (e) => (e.tagName === "SELECT" ? "select:" + (e.options[e.selectedIndex] || {}).text : e.tagName === "INPUT" ? "name:" + e.value : e.textContent.trim()).slice(0, 24);
      const els = [...document.querySelectorAll("header.top .conn, #bLang, .sed > .sedhead .backbtn, .sed > .sedhead input.sedname, .sed > .sedhead select, .sed > .sedhead .chip.trans, .sed > .sedhead .sedact button")].filter(vis);
      const box = els.map((e) => ({ t: e.id === "bLang" ? "LANG" : e.classList.contains("conn") ? "CONN" : lab(e), r: e.getBoundingClientRect() }));
      const ov = [];
      for (let i = 0; i < box.length; i++) for (let j = i + 1; j < box.length; j++) {
        const a = box[i].r, b = box[j].r, x = Math.min(a.right, b.right) - Math.max(a.left, b.left), y = Math.min(a.bottom, b.bottom) - Math.max(a.top, b.top);
        if (x > 2 && y > 2) ov.push(`${box[i].t} x ${box[j].t} (${Math.round(x)} px)`);
      }
      const c = document.createElement("canvas").getContext("2d");
      const tw = (e, t) => { const cs = getComputedStyle(e); c.font = `${cs.fontSize} ${cs.fontFamily}`; return c.measureText(cs.textTransform === "uppercase" ? t.toUpperCase() : t).width; };
      const nm = document.querySelector(".sed > .sedhead input.sedname");
      const sels = [...document.querySelectorAll(".sed > .sedhead select")].filter(vis).map((s) => { const t = (s.options[s.selectedIndex] || {}).text || "", cs = getComputedStyle(s);
        const room = s.clientWidth - parseFloat(cs.paddingLeft) - parseFloat(cs.paddingRight); return { t, room: Math.round(room), need: Math.round(tw(s, t)) }; });
      return { ov, sw: document.documentElement.scrollWidth, sh: document.documentElement.scrollHeight, ih: innerHeight,
        name: nm ? { v: nm.value, w: Math.round(nm.getBoundingClientRect().width), need: Math.round(tw(nm, nm.value)) } : null, sels };
    });
    info(`${lang} ${W}x800: overlaps ${JSON.stringify(r.ov)}; name ${JSON.stringify(r.name)}; selects ${JSON.stringify(r.sels)}; page ${r.sw}x${r.sh}`);
    check(r.ov.length === 0, `${lang} ${W} px edit bar: no control covers another`, "RD-31", r.ov);
    check(r.name && r.name.w >= r.name.need, `${lang} ${W} px edit bar: the sound's name field shows the whole name (${r.name && r.name.v})`, "RD-31", r.name);
    const cut = r.sels.filter((s) => s.need > s.room + 1);
    check(cut.length === 0, `${lang} ${W} px edit bar: engine and preset selects show their whole text`, "RD-32", cut);
    check(r.sw <= W && r.sh <= r.ih, `${lang} ${W}x800: the sound view fits (no page scroll)`, "", { sw: r.sw, sh: r.sh });
    if ([1000, 1280].includes(W)) await R.shot(p, `rd7-editbar-${lang}-${W}.png`);
    check(p.errs.length === 0, `${lang} ${W}: no page errors`, "", p.errs.slice(0, 3));
    await R.close();
  }
  // Set > Edit (a place of S01) at 1280x800: the view opens scrolled to the sound; are back / Undo / Discard / Save in sight?
  {
    const p = await R.open({ url: "/editor/?demo&fw=2.0&engines=all", width: 1280, height: 800 });
    await R.tab(p, "set", 800);
    await p.locator("#sounds button", { hasText: /^Edit$/ }).first().click();
    await p.waitForSelector(".sed .vc", { timeout: 15000 }); await p.waitForTimeout(1500);
    const f = () => p.evaluate(() => { const h = document.querySelector(".sed > .sedhead"), b = h.getBoundingClientRect();
      const sv = [...h.querySelectorAll(".backbtn, .sedact button")].map((x) => { const r = x.getBoundingClientRect(), e = document.elementFromPoint(r.left + r.width / 2, r.top + r.height / 2); return x.textContent.trim() + (e === x || x.contains(e) ? ":in sight" : ":out of sight"); });
      return { scrollY: Math.round(scrollY), headTop: Math.round(b.top), pos: getComputedStyle(h).position, sv }; });
    const a = await f();
    info("Set > Edit 1280x800, as opened: " + JSON.stringify(a));
    await R.shot(p, "rd7-set-edit-1280x800-top.png");
    check(a.sv.every((x) => /in sight/.test(x)), "Set > Edit 1280x800: back / Undo / Discard / Save are in sight when the view opens", "RD-38", a);
    await p.evaluate(() => scrollTo(0, 0)); await p.waitForTimeout(400);
    info("after scrolling to the top: " + JSON.stringify(await f()));
    await R.close();
  }
  R.done("qa-rd7-editbar");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd7-editbar"); });
