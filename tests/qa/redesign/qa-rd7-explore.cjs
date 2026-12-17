// SPDX-License-Identifier: GPL-3.0-only
// QA redesign f98e4e7 (stages 5-7): what is new, on the demo ?demo&fw=2.0&engines=all (and plain ?demo / the Demo button).
//  A. V24 / V25: the Demo button and ?demo; with engines=all: Juno card (DCO), Pedals channels page, the USER sounds' engines
//  B. graph tabs in the panel headers: click and keyboard; the reading in the header
//  C. FM6 (no ENV of its own): the ENV cells dim, the note, and whether they can still be changed (keyboard)
//  D. cards: "+ TYPE" chip on a factory card, the round Hear, "ENGINE · ORIGIN" against the list view; the song panel's title select
//  E. glyphs of the LNP letter on the Sounds tab and in the sound view (Latin-1 fonts, f98e4e7)
//  F. the header at 1000 / 1280 px EN / ES on every tab (RD-29), the library row (RD-30), INS A/B/C values (RD-16)
//  G. the piano on the demo (RD-2: what it says / does)
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 RD_SHOTS=<dir>/ node tests/qa/redesign/qa-rd7-explore.cjs
const R = require("./qa-rd-lib.cjs");
const { check, info } = R;
const ALL = "/editor/?demo&fw=2.0&engines=all";
const LATIN1 = (c) => { const n = c.charCodeAt(0); return (n >= 0x20 && n <= 0x7e) || (n >= 0xa0 && n <= 0xff); };
const lnpMiss = (p, root) => p.evaluate((root) => { const out = new Set();
  document.querySelectorAll(root + " *").forEach((e) => { if (!e.getClientRects().length) return; if (!/LNP/i.test(getComputedStyle(e).fontFamily.split(",")[0])) return;
    const t = [...e.childNodes].filter((n) => n.nodeType === 3).map((n) => n.textContent).join("").trim(); if (!t) return;
    const bad = [...t].filter((c) => { const n = c.charCodeAt(0); return !((n >= 0x20 && n <= 0x7e) || (n >= 0xa0 && n <= 0xff)); });
    if (bad.length) out.add(t.slice(0, 24) + " [" + [...new Set(bad)].join("") + "]"); }); return [...out]; }, root);
async function editDemoPad(p) {
  await R.tab(p, "sounds", 2500);
  await p.locator("#sb .scard", { hasText: "DEMO PAD" }).first().click();
  await p.locator("#sb .sbact button", { hasText: /^(Edit|Editar)$/ }).click();
  await p.waitForSelector(".sed .vc", { timeout: 15000 }); await p.waitForTimeout(1200);
}
(async () => {
  // ---- A. V24 / V25
  {
    const p = await R.open({ url: "/editor/", width: 1280, height: 900 });
    await p.click("#bDemo"); await p.waitForTimeout(2500);
    await R.tab(p, "set", 1000); await p.locator("#lists ol li").first().click().catch(() => {}); await p.waitForTimeout(600);
    const v5 = await p.locator("#sounds table.s5").count();
    info(`Demo button: status "${await p.$eval("#status", (e) => e.textContent)}", 2.0 song view ${v5 > 0}`);
    check(v5 > 0, "V24 the Demo button of /editor/ gives the 2.0 demo", "QW-V20-V24", "old firmware view (7 sounds per song)");
    await R.close();
    const q = await R.open({ url: ALL, width: 1280, height: 900 });
    await q.waitForTimeout(1200);
    await R.tab(q, "users", 2500);
    const juno = await q.evaluate(() => { const s = [...document.querySelectorAll("main section.card")].find((x) => /Juno/.test(x.textContent)); return s ? s.innerText.slice(0, 300) : "(no Juno card)"; });
    check(!/no DCO engine/i.test(juno), "V25 engines=all: the Juno card does not say 'no DCO engine'", "QW-V20-V25", juno.slice(0, 120));
    await R.tab(q, "pedals", 2000);
    const ped = await q.evaluate(() => document.querySelector("main").innerText);
    check(!/firmware is older|anterior a la p/i.test(ped), "V25 engines=all: the Pedals tab shows the MIDI channels page (not 'firmware is older')", "QW-V20-V25", (ped.match(/[^\n]*older[^\n]*/) || [""])[0].slice(0, 140));
    await R.tab(q, "sounds", 2500);
    const engs = await q.evaluate(() => [...document.querySelectorAll("#sb .scard")].map((c) => [c.querySelector(".scn").textContent, c.querySelector(".sco").textContent]));
    const user = engs.filter(([, o]) => / · U\d+$/.test(o));
    const known = await q.evaluate(() => { const s = [...document.querySelectorAll("#sb select")].find((x) => [...x.options].some((o) => /ANALOG/.test(o.textContent))); return s ? [...s.options].map((o) => o.textContent.trim()) : []; });
    info("engines=all USER cards: " + JSON.stringify(user));
    const odd = user.filter(([, o]) => !known.includes(o.split(" · ")[0]));
    check(odd.length === 0, "V25 engines=all: every demo USER sound is on an engine of the list (2.0 real)", "RD-33", odd);
    check(!known.includes("REZO"), "V25 engines=all: REZO (2.1 prototype, LNP_CUERPO 0 in every 2.0 build) is not listed", "RD-33", known.filter((x) => /REZO/.test(x)));
    await R.close();
  }
  // ---- B / C / E (sound view)
  {
    const p = await R.open({ url: ALL, width: 1280, height: 800 });
    await p.waitForTimeout(1200);
    await editDemoPad(p);
    const t0 = await p.evaluate(() => [...document.querySelectorAll(".sed .grh")].map((g) => ({ h: g.querySelector(".grt").textContent, tabs: [...g.querySelectorAll(".grtab[data-g]")].map((t) => t.textContent + (t.classList.contains("on") ? "*" : "")), ro: g.querySelector(".grro").textContent,
      shown: [...g.parentElement.querySelectorAll("canvas.grc")].filter((c) => c.style.display !== "none").map((c) => c.dataset.kind) })));
    info("panel headers: " + JSON.stringify(t0));
    // click the FLT panel's third tab
    const flt = p.locator(".sed fieldset.sc-flt .grtab[data-g]");
    const nt = await flt.count();
    if (nt >= 2) {
      const last = flt.nth(nt - 1), id = await last.getAttribute("data-g");
      await last.click(); await p.waitForTimeout(400);
      const sh = await p.evaluate(() => [...document.querySelectorAll(".sed fieldset.sc-flt canvas.grc")].filter((c) => c.style.display !== "none").map((c) => c.dataset.kind));
      check(sh.includes(id) && sh.length === 2, `a click on the FLT tab "${await last.textContent()}" shows its picture beside the main one`, "", sh);
    }
    const kb = await p.evaluate(() => [...document.querySelectorAll(".sed .grtab[data-g]")].map((t) => ({ t: t.textContent, tab: t.tabIndex, role: t.getAttribute("role"), kd: typeof t.onkeydown })));
    // keyboard: Tab through the view and see if any graph tab gets the focus
    await p.evaluate(() => document.querySelector(".sed .backbtn").focus());
    const seen = new Set();
    for (let i = 0; i < 80; i++) { await p.keyboard.press("Tab"); const c = await p.evaluate(() => { const a = document.activeElement; return a ? (a.className || a.tagName) + ":" + (a.textContent || "").trim().slice(0, 12) : ""; }); seen.add(c); }
    const reached = [...seen].filter((x) => /grtab/.test(x));
    info("graph tabs: " + JSON.stringify(kb) + "; reached by Tab: " + JSON.stringify(reached));
    check(reached.length > 0, "graph tabs (role=button) can be reached with the keyboard", "RD-34", kb.slice(0, 3));
    const miss = await lnpMiss(p, ".sed");
    info("sound view, LNP texts with characters the font lacks: " + JSON.stringify(miss));
    check(miss.length === 0, "sound view: every LNP text has its glyphs (Latin-1 fonts)", "RD-9", miss);
    // C. FM6
    const eng = p.locator(".sed > .sedhead select.chipsel.eng, .sed .sedhead select.eng").first();
    const opts = await eng.evaluate((s) => [...s.options].map((o) => o.text));
    info("engine chip options: " + JSON.stringify(opts));
    check(!opts.some((o) => /^-$|^$/.test(o.trim())), "engine chip: no retired place ('-') offered", "RD-33", opts.filter((o) => /^-$|^$/.test(o.trim())));
    await eng.selectOption({ label: "FM6" }); await p.waitForTimeout(2500);
    const f = await p.evaluate(() => { const c = document.querySelector(".sed fieldset.sc-env .ctls"); const n = document.querySelector(".sed .noenvnote");
      const cells = [...c.querySelectorAll(".vc")]; return { noenv: c.classList.contains("noenv"), aria: c.getAttribute("aria-disabled"), note: n ? n.textContent : null, tab: cells.map((x) => x.tabIndex), labs: cells.map((x) => x.getAttribute("aria-label")), vals: cells.map((x) => x.getAttribute("aria-valuenow")), heads: [...document.querySelectorAll(".sed .grh .grt")].map((x) => x.textContent) }; });
    info("FM6: " + JSON.stringify(f));
    check(f.noenv && f.note, "FM6: the ENV cells are dimmed under 'FM6 USES ITS OPERATOR ENVELOPES'", "", f.note);
    const c0 = p.locator(".sed fieldset.sc-env .vc").first(); const v0 = +(await c0.getAttribute("aria-valuenow"));
    await c0.focus(); const foc = await p.evaluate(() => document.activeElement && document.activeElement.classList.contains("vc"));
    await p.keyboard.press("ArrowUp"); await p.keyboard.press("ArrowUp"); await p.waitForTimeout(300);
    const v1 = +(await c0.getAttribute("aria-valuenow"));
    info(`FM6 ENV ${await c0.getAttribute("aria-label")}: focusable ${foc}, keys ${v0} -> ${v1}`);
    // (04f64dd: tabIndex -1 + aria-disabled: out of the Tab order; .focus() from a script still focuses any tabIndex -1 element,
    // so the check is: not in the Tab order (tabIndex < 0) and no change by the keys)
    check(f.tab.every((t) => t < 0) && v1 === v0, "FM6: the dimmed ENV cells are out of the Tab order and do not change from the keyboard (they are shown as off)", "RD-35", { tab: f.tab, scriptFocus: foc, v0, v1 });
    await R.shot(p, "rd7-fm6-noenv-1280.png");
    await p.locator(".sed .sedhead .sedact button", { hasText: /^(Discard|Descartar)$/ }).click().catch(() => {}); await p.waitForTimeout(1500);
    check(p.errs.length === 0, "sound view: no page errors", "", p.errs.slice(0, 3));
    await R.close();
  }
  // ---- D. cards and the song panel
  for (const lang of ["en", "es"]) {
    const p = await R.open({ url: ALL, width: 1440, height: 900, lang });
    await p.waitForTimeout(1200);
    await R.tab(p, "sounds", 2500);
    const fc = p.locator("#sb .scard", { hasText: "E0 PRESET 2" }).first();
    const chip = await fc.locator(".klab").evaluate((e) => ({ t: e.textContent, title: e.title, cls: e.className, tag: e.firstElementChild ? e.firstElementChild.tagName : "" }));
    const sel0 = await p.evaluate(() => [...document.querySelectorAll("#sb .scard.sel .scn")].map((e) => e.textContent));
    await fc.locator(".klab").click(); await p.waitForTimeout(500);
    const after = await p.evaluate(() => ({ sel: [...document.querySelectorAll("#sb .scard.sel .scn")].map((e) => e.textContent), dlg: !!document.querySelector("dialog[open], .modal") }));
    info(`${lang} factory card chip: ${JSON.stringify(chip)}; click on it: selection ${JSON.stringify(sel0)} -> ${JSON.stringify(after.sel)}`);
    check(!/^\+ /.test(chip.t), `${lang} a factory card (category fixed) does not offer "${chip.t}"`, "RD-36", chip);
    // the round Hear: name for screen readers, size
    const hb = await fc.locator("button.hear").evaluate((b) => ({ t: b.textContent, al: b.getAttribute("aria-label"), w: b.getBoundingClientRect().width, h: b.getBoundingClientRect().height }));
    info(`${lang} round hear: ${JSON.stringify(hb)}`);
    check(hb.al && hb.w >= 24 && hb.h >= 24, `${lang} the round Hear button has a name and is >= 24 px`, "", hb);
    // ENGINE · ORIGIN on the cards = list view
    const cards = await p.evaluate(() => Object.fromEntries([...document.querySelectorAll("#sb .scard")].map((c) => [c.querySelector(".scn").textContent, c.querySelector(".sco").textContent])));
    // the song panel's title select
    const lp = p.locator("#libpanel select.lpname");
    const lp0 = await p.evaluate(() => ({ t: document.querySelector("#libpanel select.lpname").selectedOptions[0].text, names: [...document.querySelectorAll("#libpanel li .nm")].map((e) => e.textContent).join(","), al: document.querySelector("#libpanel select.lpname").getAttribute("aria-label") }));
    await lp.selectOption({ index: 1 }); await p.waitForTimeout(800);
    const lp1 = await p.evaluate(() => ({ t: document.querySelector("#libpanel select.lpname").selectedOptions[0].text, names: [...document.querySelectorAll("#libpanel li .nm")].map((e) => e.textContent).join(",") }));
    info(`${lang} song panel title select: ${JSON.stringify(lp0)} -> ${JSON.stringify(lp1)}`);
    check(lp0.t !== lp1.t && lp0.names !== lp1.names, `${lang} the song panel's title select changes the song it shows`, "", [lp0.t, lp1.t]);
    const miss = await lnpMiss(p, "main");
    info(`${lang} Sounds tab, LNP texts with characters the font lacks: ${JSON.stringify(miss)}`);
    check(miss.length === 0, `${lang} Sounds tab: every LNP text has its glyphs`, "RD-9", miss);
    if (lang === "en") await R.shot(p, "rd7-cards-1440-en.png");
    await p.evaluate(() => localStorage.setItem("lnp.editor.sndview", "list")); await p.reload(); await p.waitForTimeout(2500); await R.tab(p, "sounds", 2500);
    const list = await p.evaluate(() => [...document.querySelectorAll("#sb tbody tr")].map((r) => r.innerText.replace(/\s+/g, " ").slice(0, 140)));
    const bad = [];
    for (const [nm, o] of Object.entries(cards)) { const row = list.find((r) => r.includes(nm)); const [e, src] = o.split(" · "); if (!row || !row.includes(e) || (/^U\d+$/.test(src) && !row.includes(src.replace(/^U0*/, "")))) bad.push({ nm, card: o, row: row || "(none)" }); }
    info(`${lang} cards vs list: ${Object.keys(cards).length} cards, ${bad.length} differ; e.g. ${JSON.stringify(list.slice(0, 2))}`);
    check(bad.length === 0, `${lang} every card's "ENGINE · ORIGIN" agrees with its row of the list view`, "", bad.slice(0, 4));
    await R.close();
  }
  // ---- F. header width on every tab (RD-29), library row (RD-30), INS A/B/C (RD-16)
  for (const lang of ["en", "es"]) for (const W of [1000, 1280]) {
    const p = await R.open({ url: ALL, width: W, height: 900, lang });
    await p.waitForTimeout(1200);
    const worst = [];
    for (const t of ["set", "sounds", "pedals", "device", "grooves", "patterns", "users", "backup", "community", "help"]) {
      await R.tab(p, t, 900);
      const o = await p.evaluate(() => ({ sw: document.documentElement.scrollWidth, lang: Math.round(document.getElementById("bLang").getBoundingClientRect().right) }));
      if (o.sw > W || o.lang > W) worst.push(`${t}: page ${o.sw}, lang button right ${o.lang}`);
    }
    info(`${lang} ${W}: tabs wider than the screen: ${JSON.stringify(worst)}`);
    check(worst.length === 0, `${lang} ${W} px: no tab is wider than the screen; the language button is in sight`, "RD-29", worst);
    if (W === 1280) {
      await R.tab(p, "set", 900);
      const row = p.locator(".songlib li, #lib li, #songs li", { hasText: "S01" }).first();
      const r = await p.evaluate(() => { const li = [...document.querySelectorAll("main li")].find((l) => /S01/.test(l.textContent) && l.querySelector("button")); if (!li) return null; li.scrollIntoView({ block: "center" }); const b = li.getBoundingClientRect(), btn = [...li.querySelectorAll("button")].map((x) => ({ t: x.textContent.trim(), l: Math.round(x.getBoundingClientRect().left - b.left), r: Math.round(x.getBoundingClientRect().right - b.left) })), nm = li.querySelector(".nm");
        return { w: Math.round(b.width), btn, nm: nm ? { t: nm.textContent, cut: nm.scrollWidth > nm.clientWidth + 1, w: nm.clientWidth } : null, mid: ((document.elementFromPoint(b.left + b.width / 2, b.top + b.height / 2) || {}).textContent || "(nothing)").trim().slice(0, 30) }; });
      info(`${lang} 1280 library row S01: ${JSON.stringify(r)}`);
      check(r && !/agregar|add to/i.test(r.mid) && !(r.nm && r.nm.cut), `${lang} 1280: the middle of the library row is not "+ Add to set" and the name is not cut`, "RD-30", r);
      await R.shot(p, `rd7-set-${lang}-1280.png`);
    }
    await R.close();
  }
  {
    const p = await R.open({ url: ALL, width: 1440, height: 900 });
    await p.waitForTimeout(1200);
    await editDemoPad(p);
    const ins = await p.evaluate(() => [...document.querySelectorAll(".sed .vc")].filter((c) => /^INS [ABC]$/.test(c.getAttribute("aria-label"))).map((c) => c.getAttribute("aria-label") + "=" + c.querySelector(".vcval").textContent));
    info("INS cells: " + JSON.stringify(ins));
    check(!ins.some((x) => /^INS ([ABC])=\1$/.test(x)), "RD-16 INS A/B/C do not show their own letter as the value", "RD-16", ins);
    const oscL = await p.evaluate(() => [...document.querySelectorAll(".sed fieldset.sc-osc .vc, .sed fieldset.sc-flt .vc")].map((c) => c.getAttribute("aria-label")));
    info("ANALOG engine cells (demo): " + JSON.stringify(oscL));
    check(!/^WAVE,SHAPE,DETUNE,SUB/.test(oscL.join(",")), "RD-16 the demo's engine cells are the engine's own (not WAVE/SHAPE/DETUNE/SUB for all)", "RD-16", oscL);
    await R.close();
  }
  // ---- G. the piano on the demo
  {
    const p = await R.open({ url: ALL, width: 1280, height: 900 });
    await p.waitForTimeout(1200);
    await R.tab(p, "sounds", 2500);
    await p.locator(".kbfold button.kbtn").click(); await p.waitForTimeout(600);
    const k = await p.evaluate(() => { const b = document.querySelector(".playbox"); return { help: b.querySelector(".pkh").textContent, hint: [...b.querySelectorAll(".phint button")].filter((x) => !x.hidden && !x.closest("[hidden]")).map((x) => x.textContent) }; });
    await p.keyboard.down("KeyA"); await p.waitForTimeout(200);
    const lit = await p.evaluate(() => document.querySelectorAll(".playbox .pkey.on").length);
    await p.keyboard.up("KeyA");
    info(`demo piano: ${JSON.stringify(k)}, key A lights ${lit} key(s); demo log ${await p.evaluate(() => JSON.stringify((globalThis.__lnpDemo && globalThis.__lnpDemo.log || []).slice(-3)))}`);
    check(k.hint.length > 0 || /demo/i.test(k.help), "RD-2 demo: the piano says it does not sound on the demo, or offers a way to hear it", "RD-37", k);
    await R.shot(p, "rd7-demo-piano-1280.png");
    await R.close();
  }
  R.done("qa-rd7-explore");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd7-explore"); });
