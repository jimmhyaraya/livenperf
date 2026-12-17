// SPDX-License-Identifier: GPL-3.0-only
// QA redesign: the value cells and the bytes of the unit agree, both ways (demo FM-1 2.0, its USER bank objects decoded
// with the editor's own soundfile.js, the same code a backup uses).
//  1. Sounds tab > DEMO PAD (U01) > Edit: every envelope / LFO / level cell = the U01 record's bytes.
//  2. Move cells (ATK, SUS, RATE, LVL) by keyboard and by drag, "Save to U01": the record's bytes = the cells.
//  3. Edit again: the cells show the saved bytes; the envelope picture follows a moved cell.
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd-values.cjs
const R = require("./qa-rd-lib.cjs");
const { check, info } = R;
const ENV = [1, 2, 3, 4, 5, 6, 7, 8], LFO = [9, 11, 12, 13, 14, 15, 16];   // (DESC ids of the common block: ATK..TRIM, RATE PHS FADE PIT FLT SHP AMP)
const userRec = (p, u) => p.evaluate(async (u) => {
  const S = await import("./js/soundfile.js"), d = globalThis.__lnpDemo;
  const lay = S.userLayout([...d.objs].map(([id, b]) => ({ id, len: b ? b.length : 0 })), true);
  const r = S.decodeUsers(lay, lay.ids.map((id) => d.objs.get(id) || new Uint8Array(0)))[u];
  return r && { name: r.name, engine: r.engine, p: r.p };
}, u);
const cellsOf = (p) => p.evaluate(() => {
  const fs = [...document.querySelectorAll(".sed fieldset.pg")];
  const vals = (f) => [...f.querySelectorAll(".vc")].map((e) => ({ lab: e.getAttribute("aria-label"), v: +e.getAttribute("aria-valuenow"), txt: e.querySelector(".vcval").textContent }));
  const by = (cls) => { const f = fs.find((x) => x.classList.contains(cls)); return f ? vals(f) : []; };
  return { env: by("sc-env"), lfo: by("sc-lfo"), lvl: fs.flatMap(vals).find((c) => c.lab === "LVL") };
});
const compare = (cells, rec) => {
  const diff = [];
  cells.env.forEach((c, k) => { if (c.v !== rec.p[ENV[k]]) diff.push(`${c.lab} cell ${c.v} bytes ${rec.p[ENV[k]]}`); });
  cells.lfo.forEach((c, k) => { if (c.v !== rec.p[LFO[k]]) diff.push(`LFO ${c.lab} cell ${c.v} bytes ${rec.p[LFO[k]]}`); });
  if (!cells.lvl || cells.lvl.v !== rec.p[0]) diff.push(`LVL cell ${cells.lvl && cells.lvl.v} bytes ${rec.p[0]}`);
  return diff;
};
const editU01 = async (p) => {
  await R.tab(p, "sounds", 2500);
  await p.locator("#sb table.snd tbody tr", { hasText: "DEMO PAD" }).locator("button", { hasText: /^Edit$/ }).click();
  await p.waitForSelector(".sed .vc", { timeout: 15000 }); await p.waitForTimeout(1200);
};
(async () => {
  const p = await R.open({ width: 1440, height: 1000 });
  await R.tab(p, "sounds", 2500);
  const rec0 = await userRec(p, 0);
  check(rec0 && rec0.name.trim() === "DEMO PAD", "the demo's U01 record is DEMO PAD", "", rec0 && rec0.name);
  await editU01(p);
  let cells = await cellsOf(p);
  check(cells.env.length === 8 && cells.lfo.length === 7 && cells.lvl, "envelope (8), LFO (7) and LVL value cells", "", { env: cells.env.length, lfo: cells.lfo.length });
  check(compare(cells, rec0).length === 0, "1. cells = U01's bytes before any change", "RD-VAL", compare(cells, rec0).slice(0, 6));
  check([...cells.env, ...cells.lfo].every((c) => c.txt === String(c.v)), "the big value text = aria-valuenow (numbers)", "RD-VAL");
  // 2. move cells
  const cell = (fs, lab) => p.locator(`.sed fieldset.${fs} .vc[aria-label="${lab}"]`).first();
  const d0 = await p.evaluate(() => document.querySelector(".sed fieldset.sc-env svg .vl").getAttribute("d"));
  await cell("sc-env", "ATK").focus(); for (let k = 0; k < 7; k++) await p.keyboard.press("ArrowUp");
  await cell("sc-env", "SUS").focus(); await p.keyboard.press("End");
  await cell("sc-lfo", "RATE").focus(); await p.keyboard.press("PageUp");
  const lv = p.locator('.sed .vc[aria-label="LVL"]').first(); await lv.scrollIntoViewIfNeeded();
  const bb = await lv.boundingBox(); await p.mouse.move(bb.x + bb.width / 2, bb.y + bb.height / 2); await p.mouse.down(); await p.mouse.move(bb.x + bb.width / 2, bb.y + bb.height / 2 - 60, { steps: 6 }); await p.mouse.up();
  await p.waitForTimeout(1500);
  const d1 = await p.evaluate(() => document.querySelector(".sed fieldset.sc-env svg .vl").getAttribute("d"));
  check(d1 !== d0, "the envelope picture is redrawn after ATK / SUS move");
  cells = await cellsOf(p);
  const moved = { ATK: cells.env[0].v, SUS: cells.env[2].v, RATE: cells.lfo[0].v, LVL: cells.lvl.v };
  info("moved to " + JSON.stringify(moved));
  check(moved.ATK === 7 && moved.SUS === 127 && moved.RATE > 0 && moved.LVL > 0, "keyboard (7 x up, End, PageUp) and drag moved the cells", "", moved);
  await p.locator(".sed button", { hasText: /^Save to U01$/ }).click(); await p.waitForTimeout(3500);
  info("message: " + await R.msg(p));
  const rec1 = await userRec(p, 0);
  check(rec1 && compare(cells, rec1).length === 0, "2. after Save to U01 the record's bytes = the cells", "RD-VAL", rec1 ? compare(cells, rec1).slice(0, 6) : "no record");
  // 3. open again
  if (!(await p.locator(".sed .vc").count())) await editU01(p);
  const cells2 = await cellsOf(p);
  check(compare(cells2, rec1).length === 0, "3. edited again: the cells show the saved bytes", "RD-VAL", compare(cells2, rec1).slice(0, 6));
  await R.shot(p, "rd-values-u01.png");
  check(p.errs.length === 0, "no page errors", "", p.errs.slice(0, 3));
  await R.close();
  R.done("qa-rd-values");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd-values"); });
