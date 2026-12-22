// SPDX-License-Identifier: GPL-3.0-only
// QA (installer): the cable cut while writing (1 %, 30 %, 99 % of the write) on the FM-1, the SMK-37 Pro and the
// SMK-37 Elite: what the screen says, the progress bar (never backwards, never past 100 %, the same number as the
// status), the buttons left, then the unit coming back in update mode (OUR loader, "ota-<model>_900") and the
// "Finish the interrupted update" path to the end. Also a cut / a stall in step 1 (nothing written yet).
//   NODE_PATH=$(npm root -g) node web/installer/test/qa-cut.cjs PKG_DIR
const { chromium } = require("playwright");
const Q = require("./qalib.cjs");
const { base, ok, text, connect, finish, units, unitFor, trace, widths } = Q;
const NAMES = { fm1: "FM-1", pro: "SMK-37 Pro", elite: "SMK-37 Elite" };
const STOCK = { fm1: "FM-1_015", pro: "SMK-37 Pro_016", elite: "SMK-37 Elite_017" };
const ONLY = process.env.QA_ONLY ? process.env.QA_ONLY.split(",") : null;

// the write's part of the trace (status "Writing… n%"): bar widths and status numbers
function writeTrace(tr) {
  const out = [];
  for (const x of tr) {
    const m = /Writing… (\d+)%/.exec(x.s);
    out.push({ w: parseFloat(x.w), p: m ? +m[1] : null, s: x.s });
  }
  return out;
}
const monotonic = (a) => a.every((v, i) => i === 0 || v >= a[i - 1]);

(async () => {
  const browser = await chromium.launch();
  const srv = await Q.serve(Q.site(base));
  const open = (us, o) => Q.openPage(browser, srv, us, o);

  for (const k of ["fm1", "pro", "elite"]) for (const pct of [1, 30, 99]) {
    if (ONLY && !ONLY.includes(`${k}${pct}`)) continue;
    const tag = `${k} cut at ${pct}%`;
    const n = Math.ceil((base.models[k].size - 20) / 512);            // step-2 requests of 512 B (logical image)
    const cut = Math.max(1, Math.floor(n * pct / 100));
    const { page, ctx } = await open([unitFor(k, STOCK[k], { cutWrite: cut })]);
    await connect(page);
    await page.check(`input[value=${k}]`);
    await page.click("#go");
    // while writing: at the cut, the screen's last percentage
    await finish(page);
    const u = (await units(page))[0];
    const r = await text(page, "#result"), cls = await page.getAttribute("#result", "class");
    const tr = await trace(page), wt = writeTrace(tr), ws = widths(tr);
    const ps = wt.filter((x) => x.p !== null).map((x) => x.p);
    const lastP = ps[ps.length - 1];
    const barNow = parseFloat(await page.evaluate(() => document.getElementById("bar").style.width));
    ok(u.s2 === cut && u.bad === 0, `${tag}: unit cut after ${cut}/${n} write requests, 0 wrong bytes before it`);
    ok(/^The USB connection was lost\./.test(r) && /press Connect, then Install: the update continues/.test(r) && cls.includes("err"), `${tag}: '${r.slice(0, 60)}…' (err)`);
    ok(monotonic(ps) && ps.every((p) => p >= 0 && p <= 100) && ws.every((w) => w >= 0 && w <= 100), `${tag}: progress only forward, 0..100 (last ${lastP}%, bar now ${barNow}%)`);
    ok(Math.abs(lastP - pct) <= 2, `${tag}: last percentage shown ${lastP}% ~ real ${(cut * 100 / n).toFixed(1)}%`);
    const st = await text(page, "#status");
    ok(st === "" && await page.isHidden("#busy") && !(await page.isDisabled("#connect")) && await page.isDisabled("#go"), `${tag}: status cleared, banner gone, Connect on, Install off`);
    ok(barNow === lastP || barNow === 0, `${tag}: the bar left at ${barNow}% next to a 'lost' error (status empty)`);
    const found = await page.isVisible("#found"), warn = await page.isVisible("#warnBox"), xiao = /XIAO/.test(await text(page, "#warnT"));
    if (k !== "fm1") ok(warn && xiao && await page.isVisible("#warnLink"), `${tag}: the resume/XIAO warning and Recovery link still on screen (found box ${found ? "shown" : "hidden"})`);
    else ok(!xiao, `${tag}: FM-1: no XIAO mentioned (found box ${found ? "shown" : "hidden"})`);
    if (pct === 30) await Q.shot(page, `inst-cut-${k}-30-en.png`);
    // the unit comes back in update mode (switched off and on)
    await page.evaluate((id) => window.__qa.replug(0, id, "Felucca Update"), "ota-" + NAMES[k] + "_900");
    await connect(page);
    const f = await text(page, "#found"), go = await text(page, "#go");
    ok(/(?:An earlier|This) update was interrupted/.test(f) && go === `Finish the interrupted update (${NAMES[k]})` && await page.isChecked(`input[value=${k}]`) && !(await page.isDisabled("#go")),
      `${tag}: back in update mode: '${go}', model ${k} fixed`);
    if (k !== "fm1") ok(await page.isVisible("#warnBox") && /switch the keyboard off and on/.test(await text(page, "#warnT")), `${tag}: resume screen keeps the resume warning`);
    if (pct === 30) await Q.shot(page, `inst-resume-${k}-en.png`);
    await page.evaluate(() => { window.__trace.length = 0; });
    await page.click("#go");
    await finish(page);
    const u2 = (await units(page))[0], r2 = await text(page, "#result");
    const ps2 = writeTrace(await trace(page)).filter((x) => x.p !== null).map((x) => x.p);
    ok(u2.bad === 0 && u2.step2 === 2 && u2.completed === 1 && r2 === `Done: the unit runs ${base.models[k].product}. You can unplug it.`, `${tag}: resumed to the end, 0 wrong bytes: '${r2}'`);
    ok(monotonic(ps2) && ps2[0] <= 1 && Math.max(...ps2) === 99 && parseFloat(await page.evaluate(() => document.getElementById("bar").style.width)) === 100,
      `${tag}: resume progress from ${ps2[0]}% to ${Math.max(...ps2)}%, bar 100% at the end`);
    await ctx.close();
  }

  if (!ONLY || ONLY.includes("step1")) {
    /* step 1 cut: the running firmware was reading the package; nothing written yet */
    {
      const { page, ctx } = await open([unitFor("fm1", STOCK.fm1, { cutStep1: 2 })]);
      await connect(page); await page.check("input[value=fm1]");
      await page.click("#go"); await finish(page, 60000);
      const r = await text(page, "#result"), u = (await units(page))[0];
      ok(u.step2 === 0, "step-1 cut (2 replies, before the loader): nothing written");
      ok(!/the update continues/.test(r), `step-1 cut: the message should not say the update continues / that a write happened ('${r.slice(0, 90)}')`);
      // unit back as it was (factory): Connect, the model must be chosen again
      await page.evaluate(() => window.__qa.replug(0, "FM-1_015", "FM-1"));
      await connect(page);
      ok(/another firmware/.test(await text(page, "#found")), "step-1 cut, replugged: still the factory firmware (found as 'another firmware')");
      await ctx.close();
    }
    {
      const { page, ctx } = await open([unitFor("fm1", STOCK.fm1, { stallStep1: true })]);
      await connect(page); await page.check("input[value=fm1]");
      const t0 = Date.now();
      await page.click("#go"); await finish(page, 60000);
      const r = await text(page, "#result");
      ok(/^The unit stopped before writing anything\. Press Connect and try again\./.test(r), `step-1 stall: '${r}' after ${Math.round((Date.now() - t0) / 1000)} s`);
      await ctx.close();
    }
  }

  if (process.env.QA_SLOW) {   /* (about 3 min each: the page waits 180 s) the loader never appears / the unit never comes back */
    const cases = [["pro", { noLoader: true }, /^The unit in update mode did not appear\./, "noloader"], ["elite", { noReturn: true }, /^The unit did not come back after the write\./, "noreturn"]];
    await Promise.all(cases.map(async ([k, extra, re, tag]) => {
      const { page, ctx } = await open([unitFor(k, STOCK[k], extra)]);
      await connect(page); await page.check(`input[value=${k}]`);
      const t0 = Date.now();
      await page.click("#go"); await finish(page, 400000);
      const r = await text(page, "#result"), st = await text(page, "#status");
      ok(re.test(r) && st === "" && await page.isHidden("#busy"), `${k} ${tag}: '${r.slice(0, 100)}' after ${Math.round((Date.now() - t0) / 1000)} s`);
      Q.info(`${k} ${tag}: XIAO / recovery named in the message: ${/XIAO|ecovery/.test(r)}; warning box still visible: ${await page.isVisible("#warnBox")}`);
      await Q.shot(page, `inst-${tag}-${k}-en.png`);
      await ctx.close();
    }));
  }

  await browser.close();
  srv.close();
  const res = Q.result();
  console.log(res.failed ? `QA CUT: ${res.failed} FAIL, ${res.passed} ok` : `QA CUT: all ${res.passed} ok`);
  process.exit(res.failed ? 1 : 0);
})().catch((e) => { console.error(e); process.exit(1); });
