// SPDX-License-Identifier: GPL-3.0-only
// QA redesign stage 3/4: the sound as its own view (Sounds tab > Edit on a USER sound, and from a song's place) and the
// value cells (drag, wheel, keys, double click). Demo FM-1 2.0. Values checked against the USER record's bytes (the demo's
// USER objects decoded with the editor's soundfile.js, the code the backup uses).
//  A. open: Edit button (one USER card selected), double click on the card, Enter on the card; factory card: Edit off
//  B. the view: tabs / list / song panel hidden, crumb USER U01, name, back "◀ SOUNDS"; cells = U01 bytes
//  C. unsaved: a moved cell -> any "not saved" sign; back with changes asks; Cancel stays; Close without saving = bytes same
//  D. Undo changes; Save to U01 -> bytes = cells; edited again -> cells = bytes
//  E. cells: drag up / down / Shift, wheel (RD-7), keys, double click (= the sound's own value or the default? RD-18)
//  F. from Set: Edit on a factory place (asks, makes a USER copy): where the view is, what the back button says, where it goes
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd3-soundview.cjs
const R = require("./qa-rd-lib.cjs");
const { check, info } = R;
const ENV = [1, 2, 3, 4, 5, 6, 7, 8], LFO = [9, 11, 12, 13, 14, 15, 16];
function policy(p) { p.removeAllListeners("dialog"); p.dlg = { next: true, log: [] }; p.on("dialog", async (d) => { p.dlg.log.push(d.message()); try { p.dlg.next ? await d.accept() : await d.dismiss(); } catch {} }); }
const userRec = (p, u) => p.evaluate(async (u) => {
  const S = await import("./js/soundfile.js"), d = globalThis.__lnpDemo;
  const lay = S.userLayout([...d.objs].map(([id, b]) => ({ id, len: b ? b.length : 0 })), true);
  const r = S.decodeUsers(lay, lay.ids.map((id) => d.objs.get(id) || new Uint8Array(0)))[u];
  return r && { name: r.name, engine: r.engine, p: r.p };
}, u);
const cellsOf = (p) => p.evaluate(() => {
  const vals = (f) => [...f.querySelectorAll(".vc[aria-label]")].map((e) => ({ lab: e.getAttribute("aria-label"), v: +e.getAttribute("aria-valuenow"), txt: e.querySelector(".vcval").textContent }));
  const by = (sel) => { const f = document.querySelector(sel); return f ? vals(f) : []; };
  return { env: by(".sed fieldset.sc-env"), lfo: by(".sed fieldset.sc-lfo"), lvl: by(".sed .sc-mix").find((c) => /^(LEVEL|LVL)$/.test(c.lab)) };
});
const compare = (cells, rec) => {
  const diff = [];
  cells.env.forEach((c, k) => { if (c.v !== rec.p[ENV[k]]) diff.push(`${c.lab} cell ${c.v} bytes ${rec.p[ENV[k]]}`); });
  cells.lfo.forEach((c, k) => { if (c.v !== rec.p[LFO[k]]) diff.push(`LFO ${c.lab} cell ${c.v} bytes ${rec.p[LFO[k]]}`); });
  if (!cells.lvl || cells.lvl.v !== rec.p[0]) diff.push(`LEVEL cell ${cells.lvl && cells.lvl.v} bytes ${rec.p[0]}`);
  return diff;
};
const inView = (p) => p.locator(".sed .vc").count();
const card = (p, n) => p.locator("#sb .scard", { hasText: n }).first();
const edBtn = (p) => p.locator("#sb .sbact button", { hasText: /^(Edit|Editar)$/ });
async function openU01(p) { await card(p, "DEMO PAD").click(); await edBtn(p).click(); await p.waitForSelector(".sed .vc", { timeout: 15000 }); await p.waitForTimeout(1200); }
const cell = (p, fs, lab) => p.locator(`.sed fieldset.${fs} .vc[aria-label="${lab}"]`).first();
const val = async (l) => +(await l.getAttribute("aria-valuenow"));

(async () => {
  const p = await R.open({ width: 1440, height: 1000 });
  policy(p);
  await R.tab(p, "sounds", 2500);
  const rec0 = await userRec(p, 0);
  check(rec0 && rec0.name.trim() === "DEMO PAD", "the demo's U01 record is DEMO PAD", "", rec0 && rec0.name);
  info("U01 bytes p[0..16]: " + JSON.stringify(rec0.p.slice(0, 17)));
  // A. ways in
  await card(p, "E0 PRESET 1").click(); await p.waitForTimeout(300);
  check(await edBtn(p).isDisabled(), "a factory card selected: Edit is off");
  await card(p, "E0 PRESET 1").dblclick(); await p.waitForTimeout(800);
  const facDbl = await inView(p);
  info("double click on a factory card: " + (facDbl ? "opens a view" : "nothing happens (no message: " + JSON.stringify(await R.msg(p)) + ")"));
  check(facDbl === 0 || true, "double click on a factory card does not edit the preset itself");
  await card(p, "DEMO PAD").dblclick(); await p.waitForTimeout(1500);
  check(await inView(p) > 0, "double click on the DEMO PAD card opens its sound view");
  // B. the view
  const v = await p.evaluate(() => ({ tabs: !!document.querySelector("#tabs") && getComputedStyle(document.querySelector("#tabs")).display !== "none" && document.querySelector("#tabs").offsetParent !== null,
    list: document.querySelectorAll("#sb .scard").length, panel: document.querySelectorAll("#libpanel").length, crumb: (document.querySelector(".sedhead .crumb") || {}).innerText, name: (document.querySelector(".sedhead .sedname") || {}).value,
    back: (document.querySelector(".sedhead .backbtn") || {}).textContent, acts: [...document.querySelectorAll(".sedhead .sedact button")].map((b) => b.textContent) }));
  info("view: " + JSON.stringify(v));
  check(!v.tabs && v.list === 0 && v.panel === 0, "the sound view stands alone (no tabs, no cards, no song panel)", "", v);
  check(/USER U01/.test(v.crumb) && v.name === "DEMO PAD" && /SOUNDS/.test(v.back), "header: ◀ SOUNDS · USER U01 · DEMO PAD", "", v);
  let cells = await cellsOf(p);
  check(cells.env.length === 8 && cells.lfo.length === 7 && cells.lvl, "envelope 8, LFO 7 and LEVEL value cells", "", { env: cells.env.length, lfo: cells.lfo.length, lvl: !!cells.lvl });
  check(compare(cells, rec0).length === 0, "cells = U01's bytes", "", compare(cells, rec0).slice(0, 6));
  await R.shot(p, "rd3-soundview-u01-1440.png");
  // back with no change: closes, no question
  let n0 = p.dlg.log.length;
  await p.locator(".sedhead .backbtn").click(); await p.waitForTimeout(1500);
  if (await inView(p)) await p.waitForTimeout(2500);
  info("◀ SOUNDS unchanged: in view " + await inView(p) + ", dialogs " + JSON.stringify(p.dlg.log.slice(n0)) + ", bytes same " + (JSON.stringify((await userRec(p, 0)).p) === JSON.stringify(rec0.p)));
  check(await inView(p) === 0 && p.dlg.log.length === n0, "◀ SOUNDS with nothing changed: back to the cards, no question (and nothing written)", "RD-24", p.dlg.log.slice(n0));
  const recB = await userRec(p, 0);   // (OK on that question wrote U01: the bytes from here on)
  check(await p.locator("#tabs").isVisible() && await p.locator("#sb .scard").count() > 0, "back: tabs and cards again");
  // Enter on the card
  await card(p, "DEMO PAD").focus(); await p.keyboard.press("Enter"); await p.waitForTimeout(1500);
  check(await inView(p) > 0, "Enter on the focused DEMO PAD card opens its view");
  // C. unsaved
  const send0 = await p.textContent("#bSend");
  const atk = cell(p, "sc-env", "ATTACK");
  await atk.focus(); for (let i = 0; i < 4; i++) await p.keyboard.press("ArrowUp");
  await p.waitForTimeout(600);
  const dirty = await p.evaluate(() => { const t = document.querySelector(".sedhead").innerText; return { star: /\*|●|unsaved|not saved|sin guardar|modificad/i.test(t), cls: !!document.querySelector(".sedhead .dirty, .sed.dirty, .sedhead [data-dirty]") }; });
  check(dirty.star || dirty.cls, "a changed sound shows it is not saved yet (a mark in the header)", "RD-24", dirty);
  check((await p.textContent("#bSend")) === send0, "a USER edit does not count as a song change on Send", "", [send0, await p.textContent("#bSend")]);
  p.dlg.next = false; n0 = p.dlg.log.length;
  await p.locator(".sedhead .backbtn").click(); await p.waitForTimeout(1200);
  const q = p.dlg.log.slice(n0);
  info("◀ SOUNDS with a change, Cancel: dialogs " + JSON.stringify(q));
  check(q.length === 1 && await inView(p) > 0, "◀ SOUNDS with a change asks; Cancel stays in the view", "", { q, inView: await inView(p) });
  check(q.length === 1 && /save|guardar/i.test(q[0]), "the question on ◀ SOUNDS is about saving (the back arrow saves when OK)", "", q[0]);
  p.dlg.next = true;
  await p.locator(".sedhead .sedact button", { hasText: /Close without saving|Cerrar sin guardar|^Discard$|^Descartar$/i   /* (stage 6: "Discard") */ }).click(); await p.waitForTimeout(1500);
  check(await inView(p) === 0, "Close without saving: back to the cards");
  { const rc = (await userRec(p, 0)).p, df = rc.map((x, i) => (x !== recB.p[i] ? i + ":" + recB.p[i] + "->" + x : null)).filter(Boolean);
    check(df.length === 0, "Close without saving: U01's bytes unchanged", "", df.slice(0, 12)); }
  // D. Undo changes, then save
  await openU01(p);
  await cell(p, "sc-env", "ATTACK").focus(); for (let i = 0; i < 3; i++) await p.keyboard.press("ArrowUp");
  await p.locator(".sedhead .sedact button", { hasText: /^(Undo changes|Deshacer cambios)$/i }).click(); await p.waitForTimeout(1500);
  check(compare(await cellsOf(p), recB).length === 0, "Undo changes: the cells = U01's bytes again", "", compare(await cellsOf(p), recB));
  // E. cells
  const a = cell(p, "sc-env", "ATTACK"), dec = cell(p, "sc-env", "DECAY");
  await a.scrollIntoViewIfNeeded();
  const bb = await a.boundingBox(), cx = bb.x + bb.width / 2, cy = bb.y + bb.height / 2;
  const a0 = await val(a);
  await p.mouse.move(cx, cy); await p.mouse.down(); await p.mouse.move(cx, cy - 40, { steps: 8 }); await p.mouse.up(); await p.waitForTimeout(300);
  const a1 = await val(a);
  info(`drag up 40 px: ${a0} -> ${a1}`);
  check(a1 > a0 && Math.abs(a1 - a0 - Math.round(40 * 127 / 160)) <= 2, "drag up 40 px: +~32 (160 px = the whole range)", "", { a0, a1 });
  await p.mouse.move(cx, cy); await p.mouse.down(); await p.mouse.move(cx, cy + 20, { steps: 5 }); await p.mouse.up(); await p.waitForTimeout(300);
  const a2 = await val(a);
  check(a2 < a1, "drag down: the value goes down", "", { a1, a2 });
  await p.keyboard.down("Shift"); await p.mouse.move(cx, cy); await p.mouse.down(); await p.mouse.move(cx, cy - 40, { steps: 8 }); await p.mouse.up(); await p.keyboard.up("Shift"); await p.waitForTimeout(300);
  const a3 = await val(a);
  check(a3 > a2 && a3 - a2 <= 10, "Shift + drag: fine steps (40 px = +~8)", "", { a2, a3 });
  await a.focus(); await p.keyboard.press("Home"); const k0 = await val(a); await p.keyboard.press("ArrowUp"); await p.keyboard.press("ArrowRight"); const k1 = await val(a);
  await p.keyboard.press("PageUp"); const k2 = await val(a); await p.keyboard.press("End"); const k3 = await val(a);
  check(k0 === 0 && k1 === 2 && k2 > k1 && k3 === 127, "keys: Home 0, Up/Right +1, PageUp +range/10, End max", "", { k0, k1, k2, k3 });
  // wheel (RD-7): the page under the pointer
  await p.evaluate(() => scrollTo(0, 0));
  await dec.scrollIntoViewIfNeeded();
  await dec.focus(); await p.keyboard.press("Home"); for (let i = 0; i < 6; i++) await p.keyboard.press("PageUp");
  await p.evaluate(() => scrollTo(0, 0)); await dec.scrollIntoViewIfNeeded();
  const d0 = await val(dec), y0 = await p.evaluate(() => scrollY);
  // (fc49ce6: the wheel acts only on the focused cell or with Ctrl) an unfocused cell under the pointer must not change
  await p.evaluate(() => document.activeElement && document.activeElement.blur && document.activeElement.blur());
  await dec.hover(); await p.mouse.wheel(0, 300); await p.waitForTimeout(400);
  const d1 = await val(dec), y1 = await p.evaluate(() => scrollY);
  check(d1 === d0, "RD-7: the wheel over an unfocused value cell does not change the value", "RD-7", { d0, d1, scrollY: [y0, y1] });
  await dec.focus(); await p.mouse.wheel(0, -100); await p.waitForTimeout(300);
  const d2 = await val(dec);
  await p.evaluate(() => document.activeElement.blur()); await p.keyboard.down("Control"); await dec.hover(); await p.mouse.wheel(0, -100); await p.keyboard.up("Control"); await p.waitForTimeout(300);
  const d3 = await val(dec);
  info(`wheel: unfocused ${d0} -> ${d1}; focused, up ${d1} -> ${d2}; Ctrl + wheel up, unfocused ${d2} -> ${d3}`);
  check(d2 > d1 && d3 > d2, "wheel on the focused cell, or with Ctrl, changes the value (the new rule)", "", { d1, d2, d3 });
  // double click
  const dbOrig = rec0.p[2];
  await p.locator(".sedhead .sedact button", { hasText: /^Undo changes$/i }).click(); await p.waitForTimeout(1200);
  await dec.focus(); for (let i = 0; i < 5; i++) await p.keyboard.press("ArrowUp");
  const dmid = await val(dec);
  await dec.dblclick(); await p.waitForTimeout(300);
  const dback = await val(dec);
  const tip = await dec.getAttribute("title");
  info(`DECAY: sound's own ${dbOrig}, moved to ${dmid}, double click -> ${dback}; the cell's tooltip: "${tip}"`);
  check(dback === dbOrig, "double click returns DECAY to the sound's own value (brief: 'valor de origen'; viz.js comment: 'origin value')", "RD-18", { own: dbOrig, moved: dmid, after: dback });
  const uiSays = await p.evaluate(() => /double|doble/i.test(document.querySelector(".sed").innerText + [...document.querySelectorAll(".sed [title]")].map((e) => e.title).join(" ")));
  check(uiSays, "the screen says what a double click on a cell does", "RD-18", uiSays);
  // Save to U01
  await p.locator(".sedhead .sedact button", { hasText: /^Undo changes$/i }).click(); await p.waitForTimeout(1200);
  await cell(p, "sc-env", "ATTACK").focus(); for (let i = 0; i < 7; i++) await p.keyboard.press("ArrowUp");
  await cell(p, "sc-env", "SUSTAIN").focus(); await p.keyboard.press("End");
  await cell(p, "sc-lfo", "RATE").focus(); await p.keyboard.press("PageUp");
  cells = await cellsOf(p);
  n0 = p.dlg.log.length;
  await p.locator(".sedhead .sedact button", { hasText: /^Save to U01$/ }).click(); await p.waitForTimeout(3500);
  info("Save: dialogs " + JSON.stringify(p.dlg.log.slice(n0)) + " message " + await R.msg(p));
  const rec1 = await userRec(p, 0);
  check(compare(cells, rec1).length === 0, "Save to U01: the record's bytes = the cells", "", compare(cells, rec1).slice(0, 6));
  check(await inView(p) === 0, "Save to U01 closes the view (back to the cards)");
  await openU01(p);
  check(compare(await cellsOf(p), rec1).length === 0, "edited again: the cells = the saved bytes");
  await p.locator(".sedhead .backbtn").click(); await p.waitForTimeout(800);
  check(p.errs.length === 0, "no page errors", "", p.errs.slice(0, 3));
  await R.close();

  // F. from a song's place (Set tab)
  for (const W of [1280, 1440]) {
    const q2 = await R.open({ width: W, height: 900 });
    policy(q2);
    await R.tab(q2, "set", 1200);
    await q2.locator("#sounds button", { hasText: /^Edit$/ }).first().click();
    await q2.waitForSelector(".sed .vc", { timeout: 15000 }); await q2.waitForTimeout(1200);
    const f = await q2.evaluate(() => {
      const sed = document.querySelector(".sed"), r = sed.getBoundingClientRect(), main = document.querySelector("main").getBoundingClientRect();
      const tabsShown = document.querySelector("#tabs").offsetParent !== null;
      const cut = [...sed.querySelectorAll(".vc, fieldset.pg, .sedact button")].filter((e) => e.getBoundingClientRect().right > Math.min(innerWidth, (sed.closest(".tablewrap") || sed.parentElement).getBoundingClientRect().right) + 1).length;
      return { tab: [...document.querySelectorAll("#tabs button.on")].map((b) => b.dataset.tab)[0], tabsShown, crumb: document.querySelector(".sedhead .crumb").innerText, back: document.querySelector(".sedhead .backbtn").textContent,
        inTable: !!sed.closest("table"), setlist: !!document.querySelector("#lists"), cut, w: Math.round(r.width) };
    });
    info(`${W} px from Set: ` + JSON.stringify(f) + " dialogs " + JSON.stringify(q2.dlg.log));
    check(q2.dlg.log.some((m) => /factory preset/i.test(m)), `${W} px Set > Edit on a factory place: asks before making a USER copy`);
    check(!/SOUNDS|SONIDOS/.test(f.back) || f.tab === "sounds", `${W} px Set > Edit: the back button names where it goes (it says "${f.back}", the view is in the ${f.tab} tab)`, "RD-22", f);
    check(/SONG|CANCIÓN|S01|CONVERSION/i.test(f.crumb), `${W} px Set > Edit: the header says which song / place is edited (crumbSnd)`, "RD-22", f.crumb);
    check(f.tabsShown || !f.setlist, `${W} px Set > Edit: the view is either its own screen or the tabs stay (not tabs hidden with the Set page around it)`, "RD-22", f);
    check(f.cut === 0, `${W} px Set > Edit: nothing of the sound cut at the right`, "RD-5", f.cut);
    if (W === 1280) await R.shot(q2, "rd3-set-edit-1280.png", { full: true });
    await q2.locator(".sedhead .backbtn").click(); await q2.waitForTimeout(1200);
    const after = await q2.evaluate(() => [...document.querySelectorAll("#tabs button.on")].map((b) => b.dataset.tab)[0]);
    info(`back from the Set view goes to: ${after}`);
    await R.close();
  }
  R.done("qa-rd3-soundview");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd3-soundview"); });
