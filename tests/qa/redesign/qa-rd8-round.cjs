// SPDX-License-Identifier: GPL-3.0-only
// QA redesign 04f64dd ("QA round 2"): what the round says it fixed, and what it could have broken, on the demo
// ?demo&fw=2.0&engines=all.
//  A. Edit from the Set (RD-22/38/5/6) and from Sounds (RD-31): 390 / 1000 / 1280 / 1440 / 1700 x 800, EN / ES: the sound's own
//     view (no lists, no song rows), opened at the top, back / Undo / Discard / Save in sight when opened and after scrolling
//     down, no overlaps in the header (top bar at 1700), no sideways scroll, cells out of the screen, cell height (RD-28)
//  B. RD-24: back without changes asks nothing and writes nothing (Sounds and Set); a real change still asks; a change
//     undone by hand asks nothing
//  C. RD-27 / RD-12: Spanish cell labels; labels cut ("..." / scrollWidth) EN and ES
//  D. RD-18: double click = the value the sound had when opened; RD-35: FM6 ENV cells out of the Tab order, no change
//  E. RD-34: graph tabs by Tab + Enter; RD-15: the view button; RD-21: the fonts' ?v=; RD-9: glyphs outside the LNP font on
//     every tab (ES)
//  F. RD-23 numbering: Set table "n" vs panel place vs layer list; RD-25: undo of a drop (bar + Ctrl+Z, bytes, the Send
//     counter, Ctrl+Z in a text field)
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 RD_SHOTS=<dir>/ node tests/qa/redesign/qa-rd8-round.cjs [A B C D E F]
const R = require("./qa-rd-lib.cjs");
const C = require("../v20/songcodec.cjs");
const { check, info } = R;
const ALL = "/editor/?demo&fw=2.0&engines=all";
const ONLY = process.argv.slice(2);
const want = (x) => !ONLY.length || ONLY.includes(x);
function policy(p, accept = true) { p.removeAllListeners("dialog"); p.dlg = { next: accept, log: [] }; p.on("dialog", async (d) => { p.dlg.log.push(d.message().slice(0, 90)); try { p.dlg.next ? await d.accept() : await d.dismiss(); } catch {} }); }
const objsHash = (p) => p.evaluate(() => { const d = globalThis.__lnpDemo; let h = 0, n = 0; for (const [k, v] of [...d.objs].sort((a, b) => a[0] - b[0])) { n++; for (let i = 0; i < v.length; i++) h = (h * 31 + v[i] + k) >>> 0; } return n + ":" + h; });
const sendTxt = (p) => p.$eval("#bSend", (b) => b.textContent.trim());
async function editFromSounds(p, name = "DEMO PAD") {
  await R.tab(p, "sounds", 2500);
  await p.locator("#sb .scard", { hasText: name }).first().click();
  await p.locator("#sb .sbact button", { hasText: /^(Edit|Editar)$/ }).click();
  await p.waitForSelector(".sed .vc", { timeout: 15000 }); await p.waitForTimeout(1200);
}
async function editFromSet(p, row = 0) {
  await R.tab(p, "set", 1000);
  await p.evaluate(() => scrollTo(0, 400));
  await p.locator("#sounds table.s5 tbody tr:not(.under)").nth(row).locator("button", { hasText: /^(Edit|Editar)$/ }).click();
  await p.waitForSelector(".sed .vc", { timeout: 20000 }); await p.waitForTimeout(1500);
}
// the view's measures
const measure = (p) => p.evaluate(() => {
  const vis = (e) => e && e.getClientRects().length > 0 && getComputedStyle(e).visibility !== "hidden" && getComputedStyle(e).display !== "none";
  const h = document.querySelector(".sed > .sedhead");
  const inSight = (x) => { const r = x.getBoundingClientRect(); if (r.bottom <= 0 || r.top >= innerHeight) return false; const e = document.elementFromPoint(r.left + r.width / 2, r.top + r.height / 2); return e === x || x.contains(e); };
  const btns = h ? [...h.querySelectorAll(".backbtn, .sedact button")].filter(vis).map((x) => x.textContent.trim() + (inSight(x) ? "" : ":OUT")) : [];
  const ctl = [...document.querySelectorAll("header.top .conn, #bLang, .sed > .sedhead .backbtn, .sed > .sedhead input.sedname, .sed > .sedhead select, .sed > .sedhead .chip.trans, .sed > .sedhead .sedact button")].filter(vis)
    .map((e) => ({ t: e.id === "bLang" ? "LANG" : e.classList.contains("conn") ? "CONN" : (e.tagName === "SELECT" ? (e.options[e.selectedIndex] || {}).text : e.tagName === "INPUT" ? "name" : e.textContent.trim()).slice(0, 18), r: e.getBoundingClientRect() }));
  const ov = [];
  for (let i = 0; i < ctl.length; i++) for (let j = i + 1; j < ctl.length; j++) { const a = ctl[i].r, b = ctl[j].r, x = Math.min(a.right, b.right) - Math.max(a.left, b.left), y = Math.min(a.bottom, b.bottom) - Math.max(a.top, b.top); if (x > 2 && y > 2) ov.push(`${ctl[i].t} x ${ctl[j].t}`); }
  const cells = [...document.querySelectorAll(".sed .vc, .sed fieldset.pg .ctls > label.f, .sed .sedstrip .scells > label.f")].filter(vis);
  const out = cells.filter((c) => { const r = c.getBoundingClientRect(); return r.right > innerWidth + 1 || r.left < -1; }).map((c) => (c.querySelector(".vclab, span") || c).textContent.trim());
  const hs = cells.map((c) => Math.round(c.getBoundingClientRect().height));
  const cut = [...document.querySelectorAll(".sed .vclab, .sed label.f > span")].filter(vis).filter((l) => l.scrollWidth > l.clientWidth + 1).map((l) => l.textContent.trim());
  const lists = vis(document.querySelector("#lists")), songRows = [...document.querySelectorAll("#sounds table.s5 tbody tr:not(.under)")].filter(vis).length;
  const cr = document.querySelector(".sed .crumb");   // (only the text drawn: at >= 1000 px the crumb's text has font-size 0)
  const crumb = cr ? [...cr.childNodes].filter((n) => n.nodeType === 3 && n.textContent.trim()).filter((n) => { const g = document.createRange(); g.selectNodeContents(n); const q = g.getBoundingClientRect(); return q.width > 0 && q.height > 0; }).map((n) => n.textContent).join(" ") : "";
  return { scrollY: Math.round(scrollY), headTop: h ? Math.round(h.getBoundingClientRect().top) : null, pos: h ? getComputedStyle(h).position : "", btns, ov, sw: document.documentElement.scrollWidth, sh: document.documentElement.scrollHeight, ih: innerHeight,
    out, minH: Math.min(...hs), cells: cells.length, cut, lists, songRows, crumb: crumb.trim().slice(0, 90), tabs: vis(document.querySelector("#tabs")) };
});
const set1 = async (p) => p.evaluate(() => { const d = globalThis.__lnpDemo, b = d.objs.get(41); return Array.from(b.slice(0, 274)); });

(async () => {
  // ---------------------------------------------------------------- A
  if (want("A")) for (const lang of ["en", "es"]) for (const W of [390, 1000, 1280, 1440, 1700]) {
    for (const from of ["set", "sounds"]) {
      const p = await R.open({ url: ALL, width: W, height: 800, lang });
      policy(p, true);
      if (from === "set") await editFromSet(p); else await editFromSounds(p);
      const a = await measure(p);
      info(`${lang} ${W} from ${from}: ${JSON.stringify(a)}`);
      const tag = `${lang} ${W} ${from === "set" ? "Set > Edit" : "Sounds > Edit"}`;
      if (from === "set") {
        check(!a.lists && a.songRows === 0, `${tag}: the sound's own view (no song lists, no song rows)`, "RD-22", { lists: a.lists, rows: a.songRows });
        check(/^(SET)$/i.test((a.btns[0] || "").replace(/:OUT$/, "")), `${tag}: the back button says SET`, "RD-22", a.btns[0]);
        check(/S0?1|CONVERSION|HUIR/i.test(a.crumb) && /1\/16|\b1 (OF|DE) 16\b/i.test(a.crumb), `${tag}: the header shows (drawn, not only in the tooltip) the song and the place`, "RD-22", a.crumb || "(crumb text not drawn)");
      }
      check(a.scrollY === 0 || W < 1000, `${tag}: opens at the top`, "RD-38", a.scrollY);
      check(a.btns.length >= 4 && a.btns.every((x) => !/:OUT$/.test(x)), `${tag}: back / Undo / Discard / Save in sight when opened`, "RD-38", a.btns);
      check(a.ov.length === 0, `${tag}: no two header controls overlap`, "RD-31", a.ov);
      check(a.sw <= W, `${tag}: no sideways scroll`, W < 1000 ? "RD-6" : "RD-5", a.sw);
      check(a.out.length === 0, `${tag}: no cell out of the screen`, W < 1000 ? "RD-6" : "RD-5", a.out.slice(0, 12));
      check(a.minH >= 72, `${tag}: cells >= 72 px high`, "RD-28", a.minH);
      if (W >= 1000) check(a.sh <= a.ih + 2 || from === "set", `${tag}: the view fits 800 px (no page scroll)`, "", { sh: a.sh });
      if (W >= 1000 && a.sh > a.ih + 2) {   // scroll down: the header must stay
        await p.evaluate(() => scrollTo(0, 99999)); await p.waitForTimeout(400);
        const b = await measure(p);
        check(b.btns.every((x) => !/:OUT$/.test(x)), `${tag}: scrolled to the bottom (${b.scrollY}), back / Save still in sight`, "RD-38", b.btns);
        check(b.ov.length === 0, `${tag}: scrolled, no overlaps`, "RD-31", b.ov);
      }
      if ((W === 1000 || W === 1700 || W === 390) && from === "set") await R.shot(p, `rd8-set-edit-${lang}-${W}.png`);
      if ((W === 1440) && from === "sounds" && lang === "es") await R.shot(p, `rd8-sound-es-1440.png`);
      if (from === "set") {   // back to the Set
        const n0 = p.dlg.log.length;
        await p.locator(".sed .backbtn").click(); await p.waitForTimeout(1500);
        const back = await p.evaluate(() => ({ tab: (document.querySelector("#tabs button.on") || {}).dataset?.tab, lists: !!document.querySelector("#lists") && document.querySelector("#lists").getClientRects().length > 0, sed: !!document.querySelector(".sed"), rows: document.querySelectorAll("#sounds table.s5 tbody tr:not(.under)").length }));
        check(back.tab === "set" && back.lists && !back.sed && back.rows > 0, `${tag}: back returns to the Set (lists, song rows)`, "RD-22", back);
        check(p.dlg.log.length === n0, `${tag}: back without changes asks nothing`, "RD-24", p.dlg.log.slice(n0));
      }
      check(p.errs.length === 0, `${tag}: no page errors`, "", p.errs.slice(0, 3));
      await R.close();
    }
  }
  // ---------------------------------------------------------------- B (RD-24)
  if (want("B")) {
    const p = await R.open({ url: ALL, width: 1280, height: 800 });
    policy(p, true);
    await editFromSounds(p);
    const h0 = await objsHash(p), s0 = await sendTxt(p), d0 = p.dlg.log.length;
    await p.locator(".sed .backbtn").click(); await p.waitForTimeout(1500);
    check(p.dlg.log.length === d0, "Sounds > Edit DEMO PAD > back, no change: no question", "RD-24", p.dlg.log.slice(d0));
    check(await objsHash(p) === h0 && await sendTxt(p) === s0, "... and nothing written (demo objects, Send counter)", "RD-24", { s0, s1: await sendTxt(p) });
    // a change, undone by hand: no question
    await editFromSounds(p);
    const cell = p.locator(".sed .vc").first(); await cell.focus();
    await p.keyboard.press("ArrowUp"); await p.keyboard.press("ArrowDown"); await p.waitForTimeout(300);
    const d1 = p.dlg.log.length;
    await p.locator(".sed .backbtn").click(); await p.waitForTimeout(1500);
    check(p.dlg.log.length === d1, "a value moved up and back down: no question", "RD-24", p.dlg.log.slice(d1));
    // a real change: asks (Cancel keeps it open), OK writes
    await editFromSounds(p);
    await p.locator(".sed .vc").first().focus(); await p.keyboard.press("ArrowUp"); await p.keyboard.press("ArrowUp"); await p.waitForTimeout(300);
    const mark = await p.evaluate(() => { const h = document.querySelector(".sed > .sedhead"); return { t: h.innerText.replace(/\s+/g, " ").slice(0, 160), dirty: !!h.querySelector(".dirty, .unsaved, [data-dirty]") }; });
    info("header after a change: " + JSON.stringify(mark));
    check(mark.dirty || /\*|unsaved|sin guardar/i.test(mark.t), "a changed sound shows it is not saved (mark)", "RD-24", mark.t);
    p.dlg.next = false; const d2 = p.dlg.log.length;
    await p.locator(".sed .backbtn").click(); await p.waitForTimeout(1200);
    check(p.dlg.log.length === d2 + 1 && await p.locator(".sed").count() === 1, "a real change: back asks; Cancel keeps the view open", "", p.dlg.log.slice(d2));
    p.dlg.next = true; const h2 = await objsHash(p);
    await p.locator(".sed .backbtn").click(); await p.waitForTimeout(2000);
    check(await objsHash(p) !== h2 && await p.locator(".sed").count() === 0, "... OK writes the USER sound and closes", "", "");
    await R.close();
    // from the Set: a USER copy of a factory place is made (asked), then back without changes: nothing more
    const q = await R.open({ url: ALL, width: 1280, height: 800 });
    policy(q, true);
    await editFromSet(q);
    info("Set > Edit asked: " + JSON.stringify(q.dlg.log));
    const h3 = await objsHash(q), s3 = await sendTxt(q), d3 = q.dlg.log.length;
    await q.locator(".sed .backbtn").click(); await q.waitForTimeout(1500);
    check(q.dlg.log.length === d3, "Set > Edit (USER copy made) > back, no change: no question", "RD-24", q.dlg.log.slice(d3));
    check(await objsHash(q) === h3 && await sendTxt(q) === s3, "... and nothing more written", "RD-24", { s3, s4: await sendTxt(q) });
    // edit the same place again: it is now a USER place, opened directly, back asks nothing
    await editFromSet(q); const d4 = q.dlg.log.length, h4 = await objsHash(q);
    await q.locator(".sed .backbtn").click(); await q.waitForTimeout(1500);
    check(q.dlg.log.length === d4 && await objsHash(q) === h4, "Set > Edit of that USER place again > back: no question, nothing written", "RD-24", q.dlg.log.slice(d4));
    check(q.errs.length === 0, "B: no page errors", "", q.errs.slice(0, 3));
    await R.close();
  }
  // ---------------------------------------------------------------- C (RD-27 / RD-12)
  if (want("C")) for (const lang of ["es", "en"]) for (const W of [390, 1000, 1280, 1440]) {
    const p = await R.open({ url: ALL, width: W, height: 800, lang });
    await editFromSounds(p);
    const r = await p.evaluate(() => {
      const vis = (e) => e.getClientRects().length > 0;
      const labs = [...document.querySelectorAll(".sed .vclab, .sed label.f > span, .sed .grh .grt, .sed .grh .grtab, .sed h3, .sed legend")].filter(vis);
      return { labs: labs.map((l) => l.textContent.trim()), cut: labs.filter((l) => l.scrollWidth > l.clientWidth + 1 || /…|\.\.\.$/.test(l.textContent)).map((l) => l.textContent.trim()) };
    });
    const EN = ["ATTACK", "DECAY", "SUSTAIN", "RELEASE", "TO FILTER", "TO PITCH", "TO SHAPE", "TO AMP", "FADE IN", "LEVEL", "RATE", "WAVE", "PHASE", "MODE", "DELAY", "CHORUS", "VOICE", "INSERT", "TYPE", "POLARITY", "CUTOFF", "RESONANCE", "DETUNE", "ENV SYNC"];
    if (lang === "es") {
      const left = r.labs.filter((x) => EN.includes(x));
      info(`es ${W} labels: ${JSON.stringify(r.labs)}`);
      check(left.length === 0, `es ${W}: no English cell labels left`, "RD-27", left);
    }
    check(r.cut.length === 0, `${lang} ${W}: no cell label cut`, W < 1000 ? "RD-12" : "RD-39", r.cut);
    if (lang === "es" && W === 1000) await R.shot(p, "rd8-sound-es-1000.png", { full: true });
    if (lang === "es" && W === 390) await R.shot(p, "rd8-sound-es-390.png", { full: true });
    await R.close();
  }
  // ---------------------------------------------------------------- D (RD-18 / RD-35)
  if (want("D")) {
    const p = await R.open({ url: ALL, width: 1280, height: 800 });
    policy(p, true);
    await editFromSounds(p);
    const att = p.locator(".sed .vc", { has: p.locator(".vclab", { hasText: /^ATTACK$/ }) }).first();
    const v0 = await att.getAttribute("aria-valuenow");
    await att.focus(); for (let i = 0; i < 5; i++) await p.keyboard.press("ArrowUp");
    const v1 = await att.getAttribute("aria-valuenow");
    await att.dblclick(); await p.waitForTimeout(300);
    const v2 = await att.getAttribute("aria-valuenow");
    info(`ATTACK opened ${v0}, +5 ${v1}, double click ${v2}`);
    check(v2 === v0 && v1 !== v0, "RD-18 double click goes back to the value the sound had when opened", "RD-18", { v0, v1, v2 });
    const tip = await att.getAttribute("title");
    check(/double|doble/i.test(tip || "") || /double|doble/i.test(await p.locator(".sed").innerText()), "RD-18 the screen says what a double click does", "RD-18", tip);
    // FM6
    await p.locator(".sed > .sedhead select.chipsel.eng").selectOption({ label: "FM6" }); await p.waitForTimeout(2500);
    const env = await p.evaluate(() => { const f = [...document.querySelectorAll(".sed fieldset")].find((x) => x.getAttribute("aria-disabled") === "true" || x.querySelector("[aria-disabled=true]"));
      return f ? [...f.querySelectorAll(".vc")].map((c) => ({ t: c.tabIndex, a: c.getAttribute("aria-disabled"), v: c.getAttribute("aria-valuenow") })) : null; });
    info("FM6 ENV cells: " + JSON.stringify(env));
    await p.evaluate(() => document.querySelector(".sed .backbtn").focus());
    const seen = [];
    for (let i = 0; i < 150; i++) { await p.keyboard.press("Tab"); const c = await p.evaluate(() => { const a = document.activeElement; return a && a.getAttribute("aria-disabled") === "true" ? (a.getAttribute("aria-label") || a.tagName) : a && a.closest("[aria-disabled=true]") ? "in:" + (a.getAttribute("aria-label") || a.tagName) : ""; }); if (c) seen.push(c); }
    check(seen.length === 0, "RD-35 FM6: Tab never lands on a dimmed ENV cell", "RD-35", seen.slice(0, 5));
    const fv = await p.evaluate(() => { const c = [...document.querySelectorAll(".sed .vc[aria-disabled=true]")][0]; if (!c) return null; c.focus(); const v0 = c.getAttribute("aria-valuenow"); c.dispatchEvent(new KeyboardEvent("keydown", { key: "ArrowUp", bubbles: true })); c.dispatchEvent(new MouseEvent("dblclick", { bubbles: true })); return [v0, c.getAttribute("aria-valuenow")]; });
    check(fv && fv[0] === fv[1], "RD-35 FM6: a dimmed cell does not change by key or double click", "RD-35", fv);
    // RD-34: Tab to a graph tab and Enter
    await p.locator(".sed > .sedhead select.chipsel.eng").selectOption({ label: "ANALOG" }); await p.waitForTimeout(2500);
    await p.evaluate(() => document.querySelector(".sed .backbtn").focus());
    let hit = null;
    for (let i = 0; i < 80 && !hit; i++) { await p.keyboard.press("Tab"); hit = await p.evaluate(() => { const a = document.activeElement; return a && a.classList.contains("grtab") && !a.classList.contains("on") ? a.dataset.g : null; }); }
    if (hit) { await p.keyboard.press("Enter"); await p.waitForTimeout(300); }
    const shown = hit ? await p.evaluate((g) => [...document.querySelectorAll(`.sed canvas.grc[data-kind="${g}"]`)].some((c) => c.style.display !== "none"), hit) : false;
    check(!!hit && shown, "RD-34 a graph tab reached with Tab and pressed with Enter shows its picture", "RD-34", hit);
    const fo = await p.evaluate(() => { const a = document.activeElement; const cs = getComputedStyle(a); return a.classList.contains("grtab") ? cs.outlineStyle + " " + cs.outlineWidth : "-"; });
    info("focused graph tab outline: " + fo);
    check(p.errs.length === 0, "D: no page errors", "", p.errs.slice(0, 3));
    await R.close();
  }
  // ---------------------------------------------------------------- E (RD-15 / RD-21 / RD-9)
  if (want("E")) {
    const p = await R.open({ url: ALL, width: 1280, height: 900, lang: "es" });
    const fonts = await p.evaluate(() => performance.getEntriesByType("resource").map((e) => e.name).filter((n) => /\.ttf|\.woff/.test(n)));
    const build = await p.$eval(".ver", (e) => (e.textContent.match(/build ([0-9a-f]+)/) || [])[1]);
    info(`build ${build}; fonts fetched: ${JSON.stringify(fonts)}`);
    check(fonts.length >= 1 && fonts.every((u) => u.includes("?v=" + build)), "RD-21 the fonts are fetched with ?v=BUILD", "RD-21", fonts);
    await R.tab(p, "sounds", 2500);
    const vb = await p.evaluate(() => { const b = [...document.querySelectorAll("#sb button")].find((x) => /^(List|Lista|Cards|Tarjetas)$/i.test(x.textContent.trim())); return b ? { t: b.textContent.trim(), ap: b.getAttribute("aria-pressed"), title: b.title } : null; });
    info("view button: " + JSON.stringify(vb));
    check(vb && vb.ap == null, "RD-15 the view button is not a pressed toggle that names the other view", "RD-15", vb);
    // glyphs outside the LNP font, every tab (ES), plus the sound view and the Set edit view
    const miss = {};
    const scan = async (where) => { const m = await p.evaluate(() => { const out = new Set();
      document.querySelectorAll("body *").forEach((e) => { if (!e.getClientRects().length) return; if (!/^\s*"?LNP/i.test(getComputedStyle(e).fontFamily)) return;
        const t = [...e.childNodes].filter((n) => n.nodeType === 3).map((n) => n.textContent).join("").trim(); if (!t) return;
        const bad = [...t].filter((c) => { const n = c.charCodeAt(0); return !((n >= 0x20 && n <= 0x7e) || (n >= 0xa0 && n <= 0xff)); });
        if (bad.length) out.add(t.slice(0, 28) + " [" + [...new Set(bad)].join("") + "]"); }); return [...out]; }); if (m.length) miss[where] = m; };
    for (const t of ["set", "sounds", "pedals", "device", "grooves", "patterns", "users", "backup", "help"]) { await R.tab(p, t, 1800); await scan(t); }
    await R.tab(p, "sounds", 1500);
    await p.locator("button.kbtn").first().click().catch(() => {}); await p.waitForTimeout(500); await scan("sounds+keyboard");
    await editFromSounds(p); await scan("sound view");
    info("LNP texts with glyphs the font lacks: " + JSON.stringify(miss));
    check(Object.keys(miss).length === 0, "RD-9 no LNP text uses a character the font lacks (every tab, ES)", "RD-9", miss);
    check(p.errs.length === 0, "E: no page errors", "", p.errs.slice(0, 3));
    await R.close();
  }
  // ---------------------------------------------------------------- F (RD-23 / RD-25)
  if (want("F")) {
    const p = await R.open({ url: ALL, width: 1440, height: 1000 });
    policy(p, true);
    await R.tab(p, "set", 1200);
    const setRows = await p.$$eval("#sounds table.s5 tbody tr:not(.under)", (rs) => rs.map((r) => ({ n: r.querySelector("td.n").textContent.trim(), place: +r.dataset.place + 1, name: r.querySelector("td:nth-child(2) b").textContent.trim(), layers: [...(r.querySelector("select[aria-label=Layer]") || { options: [] }).options].map((o) => o.textContent) })));
    info("Set rows: " + JSON.stringify(setRows.map((r) => [r.n, r.place, r.name])) + " layer list of row 1: " + JSON.stringify(setRows[0] && setRows[0].layers));
    check(setRows.every((r) => +r.n === r.place), "RD-23 the Set's number column = the place number", "RD-23", setRows.map((r) => [r.n, r.place]));
    const lay = setRows.flatMap((r) => r.layers.slice(1)).filter((t) => { const m = /^(\d+) (.*)$/.exec(t); const x = m && setRows.find((y) => y.place === +m[1]); return !x || x.name !== m[2]; });
    check(lay.length === 0, "RD-23 the layer list names places by their number", "RD-23", lay.slice(0, 4));
    await R.tab(p, "sounds", 2500);
    const panel = await p.$$eval("#libpanel ol li", (ls) => ls.map((l) => ({ place: +l.dataset.place + 1, num: ((l.querySelector(".n, .num") || {}).textContent || l.textContent.trim().match(/^\d+/)?.[0] || "").trim(), name: (l.querySelector(".nm") || {}).textContent })));
    const diff = setRows.filter((r) => { const x = panel.find((y) => y.place === r.place); return !x || x.name !== r.name || (x.num && +x.num !== r.place); });
    info("panel: " + JSON.stringify(panel.slice(0, 10)));
    check(diff.length === 0, "RD-23 the panel shows each sound at the same number as the Set", "RD-23", diff);
    // RD-25 undo: drop DEMO BASS on free place 7, Ctrl+Z
    const raw0 = await set1(p), s0 = await sendTxt(p);
    const free = panel.find((x) => /^(free|libre)$/i.test(x.name || ""));
    await p.locator("#sb .scard", { hasText: "DEMO BASS" }).first().dragTo(p.locator(`#libpanel ol li[data-place="${free.place - 1}"]`)); await p.waitForTimeout(800);
    const bar = await p.evaluate(() => { const u = document.querySelector("p.undo"); return u ? u.textContent.trim() : null; });
    info(`dropped on place ${free.place}; undo note: ${bar}; Send: ${await sendTxt(p)}`);
    check(!!bar, "RD-25 after a drop an Undo note is shown", "RD-25", bar);
    // Ctrl+Z in a text field: the field's own (no undo of the drop)
    const search = p.locator("#sb input[type=search], #sb input[type=text]").first();
    if (await search.count()) { await search.focus(); await p.keyboard.press("Control+z"); await p.waitForTimeout(400);
      check(await p.locator(`#libpanel ol li[data-place="${free.place - 1}"] .nm`).textContent() === "DEMO BASS", "RD-25 Ctrl+Z in the search field does not undo the drop", "RD-25", ""); }
    await p.locator("main").click({ position: { x: 5, y: 5 } }).catch(() => {});
    await p.evaluate(() => document.activeElement && document.activeElement.blur());
    await p.keyboard.press("Control+z"); await p.waitForTimeout(800);
    const nm = await p.locator(`#libpanel ol li[data-place="${free.place - 1}"] .nm`).textContent();
    check(/^(free|libre)$/i.test(nm), "RD-25 Ctrl+Z undoes the drop (place free again)", "RD-25", nm);
    const s1 = await sendTxt(p);
    info(`Send after undo: "${s1}" (before the drop: "${s0}")`);
    check(s1 === s0, "RD-25 after the undo the Send counter is back to what it was (no change to send)", "RD-40", { before: s0, after: s1 });
    // drop again then Undo button, then Send: the bytes = the original
    await p.locator("#sb .scard", { hasText: "DEMO BASS" }).first().dragTo(p.locator(`#libpanel ol li[data-place="${free.place - 1}"]`)); await p.waitForTimeout(800);
    await p.locator("p.undo button").click(); await p.waitForTimeout(600);
    await p.click("#bSend").catch(() => {}); await p.waitForTimeout(3000);
    const raw1 = await set1(p);
    const d = raw0.map((b, i) => (b !== raw1[i] ? i : -1)).filter((i) => i >= 0);
    info(`S01 bytes after drop + Undo + Send: ${d.length} differ ${JSON.stringify(d.slice(0, 12))}`);
    check(d.length === 0, "RD-25 drop + Undo + Send: song 1's bytes on the unit = before", "RD-25", d.slice(0, 12));
    const C1 = C.v5(Uint8Array.from(raw1)).pl.map((x) => (x.kind ? 1 : 0)).join("");
    info("S01 places used after: " + C1);
    check(p.errs.length === 0, "F: no page errors", "", p.errs.slice(0, 3));
    await R.close();
  }
  R.done("qa-rd8-round");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd8-round"); });
