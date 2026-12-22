// SPDX-License-Identifier: GPL-3.0-only
// QA (installer): the buttons and the screen. Double click on Install, Connect / model / language during the download
// and during the write, leaving the page (link, back) while writing, browsers without Web MIDI, permission denied,
// an insecure origin, ES/EN on every screen (also after an error), the beta note, the recovery link per language,
// 390 px (no sideways scroll, the red banner not covering the page). Fake units only (qalib.cjs).
//   NODE_PATH=$(npm root -g) node web/installer/test/qa-ui.cjs PKG_DIR
const { chromium } = require("playwright");
const Q = require("./qalib.cjs");
const { base, clone, ok, text, connect, finish, units, unitFor, trace } = Q;
const STOCK = { fm1: "FM-1_015", pro: "SMK-37 Pro_016", elite: "SMK-37 Elite_017" };
const ONLY = process.env.QA_ONLY ? process.env.QA_ONLY.split(",") : null;
const want = (x) => !ONLY || ONLY.includes(x);
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

(async () => {
  const browser = await chromium.launch();
  const dir = Q.site(base);
  const srv = await Q.serve(dir);
  const slow = await Q.serve(dir, { delay: { "/install/firmware/": 2500 } });   // a slow download (2.5 s)
  const betaMan = clone(base); betaMan.beta = true;
  const beta = await Q.serve(Q.site(betaMan));
  const noBetaMan = clone(base); noBetaMan.beta = false;   // packages.json may have beta on or off: test both on purpose
  const noBeta = await Q.serve(Q.site(noBetaMan));
  const open = (s, us, o) => Q.openPage(browser, s, us, o);

  if (want("dbl")) {   /* double click on Install */
    for (const [s, name] of [[srv, "fast download"], [slow, "slow download (2.5 s)"]]) {
      const { page, ctx } = await open(s, [unitFor("fm1", STOCK.fm1)]);
      await connect(page); await page.check("input[value=fm1]");
      await page.dblclick("#go");
      await finish(page);
      await sleep(1500);
      const u = (await units(page))[0], r = await text(page, "#result");
      ok(u.upgrades === 2 && u.step2 === 1 && u.bad === 0 && /^Done/.test(r), `double click on Install, ${name}: one install (step-1 UPGRADE ${u.upgrades - u.step2}x, loader ${u.step2}x, bad ${u.bad}) -> '${r.slice(0, 50)}'`);
      await ctx.close();
    }
  }
  if (want("during")) {   /* the window between the click and the write (download + checks) */
    const { page, ctx } = await open(slow, [unitFor("fm1", STOCK.fm1)]);
    await connect(page); await page.check("input[value=fm1]");
    await page.click("#go");
    await sleep(300);
    const st = await text(page, "#status");
    const state = { go: await page.isDisabled("#go"), connect: await page.isDisabled("#connect"), radios: await page.$$eval("input[name=model]:disabled", (x) => x.length), busy: await page.isVisible("#busy") };
    ok(/Downloading and checking the package/.test(st), `while downloading: status '${st}'`);
    ok(state.go && state.connect, `while downloading: Install and Connect off (Install ${state.go ? "off" : "ON"}, Connect ${state.connect ? "off" : "ON"}, radios locked ${state.radios}/3, banner ${state.busy})`);
    await finish(page);
    await ctx.close();
  }
  if (want("connectDuring")) {   /* Connect pressed during the download */
    const { page, ctx } = await open(slow, [unitFor("fm1", STOCK.fm1)]);
    await connect(page); await page.check("input[value=fm1]");
    await page.click("#go");
    await sleep(300);
    const could = !(await page.isDisabled("#connect"));
    if (could) await page.click("#connect");
    await finish(page);
    await sleep(2000);
    const u = (await units(page))[0], r = await text(page, "#result");
    const chosen = await page.$$eval("input[name=model]:checked", (x) => x.map((y) => y.value).join());
    const found = await text(page, "#found");
    ok(!could || (u.bad === 0 && /^Done/.test(r) && /runs LIVEnPERF/.test(found)), `Connect pressed during the download (${could ? "possible" : "off"}): result '${r.slice(0, 60)}', found '${found.slice(0, 50)}', model checked '${chosen}', bad ${u.bad}`);
    await Q.shot(page, "inst-connect-durante-descarga.png");
    await ctx.close();
  }
  if (want("radioDuring")) {   /* another model clicked during the download (SMK: Pro chosen, then Elite) */
    const { page, ctx } = await open(slow, [unitFor("pro", STOCK.pro)]);
    await connect(page); await page.check("input[value=pro]");
    await page.click("#go");
    await sleep(300);
    const could = !(await page.isDisabled("input[value=elite]"));
    if (could) await page.check("input[value=elite]");
    const goTxt = await text(page, "#go");
    await finish(page);
    const u = (await units(page))[0], r = await text(page, "#result");
    ok(!could, `model radios locked during the download (Elite clickable: ${could}; button then '${goTxt}'; wrote ${u.completed ? "Pro package, bad " + u.bad : "nothing"}; '${r.slice(0, 50)}')`);
    await ctx.close();
  }
  if (want("write")) {   /* during the write: language, radios, ticks, Connect; then leaving */
    const { page, ctx } = await open(srv, [unitFor("pro", STOCK.pro)]);
    await connect(page); await page.check("input[value=pro]");
    await page.click("#go");
    await page.waitForFunction(() => /Writing… [1-9]/.test(document.getElementById("status").textContent), null, { timeout: 60000 });
    const lock = { go: await page.isDisabled("#go"), connect: await page.isDisabled("#connect"), radios: await page.$$eval("input[name=model]:not(:disabled)", (x) => x.length), lang: await page.isDisabled("#lang") };
    ok(lock.go && lock.connect && lock.radios === 0, `writing: Install off, Connect off, no model radio enabled (${JSON.stringify(lock)})`);
    await Q.shot(page, "inst-escribiendo-en.png");
    await page.click("#lang");
    const st = await text(page, "#status"), busy = await text(page, "#busy"), go = await text(page, "#go");
    ok(/^Escribiendo… \d+%/.test(st) && /^Escribiendo el firmware/.test(busy) && go.startsWith(`Instalar LIVEnPERF ${base.version} en el SMK-37 Pro`) && await page.isDisabled("#go"), `writing, language -> ES: status '${st}', banner and button in ES, Install still off`);
    await Q.shot(page, "inst-escribiendo-es.png");
    const guard = await page.evaluate(() => { const e = new Event("beforeunload", { cancelable: true }); window.dispatchEvent(e); return e.defaultPrevented; });
    ok(guard, "writing: leaving the page is held back (beforeunload)");
    // the Manual link clicked mid-write (same tab): the browser asks; the person stays
    let dialogs = 0; page.on("dialog", () => { dialogs++; });
    await page.click("a[href='../manual/']", { noWaitAfter: true }).catch(() => {});
    await sleep(1500);
    const still = page.url().includes("/install/");
    ok(still, `writing: 'Manual' link clicked -> leave prompt (${dialogs} dialog), dismissed, still on the installer`);
    await page.click("#lang");
    await finish(page);
    const u = (await units(page))[0];
    ok(u.bad === 0 && u.completed === 1 && /^Done/.test(await text(page, "#result")), "writing went on to the end after the language switches and the link (0 wrong bytes)");
    await ctx.close();
  }
  if (want("back")) {   /* browser Back while writing */
    const ctx = await browser.newContext(); const page = await ctx.newPage();
    await page.addInitScript(Q.fakeMidi, { units: [unitFor("fm1", STOCK.fm1)] });
    page.on("dialog", (d) => d.dismiss().catch(() => {}));
    await page.goto(`http://127.0.0.1:${srv.address().port}/install/pick.svg`);
    await page.goto(`http://127.0.0.1:${srv.address().port}/install/`);
    await page.waitForFunction(() => document.getElementById("ver").textContent !== "");
    await connect(page); await page.check("input[value=fm1]");
    await page.click("#go");
    await page.waitForFunction(() => /Writing… [1-9]/.test(document.getElementById("status").textContent), null, { timeout: 60000 });
    await page.goBack({ timeout: 3000 }).catch(() => {});
    await sleep(1000);
    const still = page.url().endsWith("/install/");
    ok(still, `writing: browser Back -> ${still ? "held (prompt dismissed), still on the installer" : "LEFT to " + page.url()}`);
    if (still) { await finish(page); ok(/^Done/.test(await text(page, "#result")), "after Back was refused: the write finished"); }
    await ctx.close();
  }
  if (want("browsers")) {
    {
      const { page, ctx } = await open(srv, [], { midi: false });
      await sleep(500);
      const b = await text(page, "#browser");
      ok(/This browser has no Web MIDI/.test(b) && await page.isDisabled("#connect") && await page.isVisible("#browser"), `no Web MIDI (Chromium without requestMIDIAccess): '${b.slice(0, 60)}', Connect off`);
      await page.click("#lang");
      ok(/Este navegador no tiene Web MIDI/.test(await text(page, "#browser")), "no Web MIDI: message follows the language (ES)");
      await Q.shot(page, "inst-sin-webmidi-es.png");
      await ctx.close();
    }
    {
      const { page, ctx } = await open(srv, [unitFor("fm1", STOCK.fm1)], { midi: "deny", denyTimes: 1 });
      await connect(page);
      const f = await text(page, "#found");
      ok(/MIDI access with SysEx was not allowed/.test(f) && await page.isDisabled("#go") && !(await page.isDisabled("#connect")), `permission denied: '${f.slice(0, 60)}', Connect on to retry`);
      await page.click("#lang");
      const fes = await text(page, "#found");
      ok(/No se permitió MIDI/.test(fes), `permission denied, then ES: the message follows the language ('${fes.slice(0, 50)}')`);
      await connect(page);
      ok(/FM-1_015/.test(await text(page, "#found")), "permission allowed on the 2nd Connect: the unit found");
      await ctx.close();
    }
    {
      const b2 = await chromium.launch({ args: ["--host-resolver-rules=MAP qa-insecure.example 127.0.0.1"] });
      const ctx = await b2.newContext(); const page = await ctx.newPage();
      await page.addInitScript(Q.fakeMidi, { units: [] });
      await page.goto(`http://qa-insecure.example:${srv.address().port}/install/`);
      await sleep(1000);
      ok(/Open this page over https/.test(await text(page, "#browser")) && await page.isDisabled("#connect"), "plain http on a public name (not secure): 'Open this page over https', Connect off");
      await b2.close();
    }
  }
  if (want("lang")) {
    {   /* language switched after an error: is the error re-said? */
      const { page, ctx } = await open(srv, []);
      await connect(page);
      await page.click("#lang");
      const f = await text(page, "#found");
      ok(/No se encontró el equipo/.test(f), `'No unit found', then ES: '${f.slice(0, 50)}'`);
      await ctx.close();
    }
    {
      const { page, ctx } = await open(srv, [unitFor("fm1", STOCK.fm1), unitFor("pro", STOCK.pro)]);
      await connect(page);
      await page.click("#lang");
      const f = await text(page, "#found");
      ok(/Respondió más de un equipo/.test(f), `'More than one unit', then ES: '${f.slice(0, 50)}'`);
      await ctx.close();
    }
    {
      const { page, ctx } = await open(srv, [unitFor("elite", STOCK.elite, { cutWrite: 200 })]);
      await connect(page); await page.check("input[value=elite]");
      await page.click("#go"); await finish(page);
      await page.click("#lang");
      const r = await text(page, "#result");
      ok(/^Se perdió la conexión USB/.test(r), `'connection was lost', then ES: '${r.slice(0, 50)}'`);
      await Q.shot(page, "inst-cortado-luego-es.png");
      await ctx.close();
    }
    {   /* the whole path in Spanish (?lang=es): found, model, warnings, recovery link, button, result */
      const { page, ctx } = await open(srv, [unitFor("pro", STOCK.pro)], { q: "?lang=es", ctx: { viewport: { width: 390, height: 844 } } });
      ok((await text(page, "h1")) === "Instalar LIVEnPERF" && (await page.getAttribute("html", "lang")) === "es", "?lang=es: Spanish, <html lang=es>");
      await connect(page); await page.check("input[value=pro]");
      const w = await text(page, "#warnT"), href = await page.getAttribute("#warnLink", "href"), go = await text(page, "#go");
      ok(/apaga y enciende el teclado/.test(w) && /XIAO/.test(w) && (!base.models.pro.note || w.includes(Q.noteText(base.models.pro.note, true))) && href === "../manual/es/#recovery" && go === `Instalar LIVEnPERF ${base.version} en el SMK-37 Pro`, `ES: warning, recovery link ${href}, button '${go}'`);
      await Q.shot(page, "inst-390-es-pro-aviso.png");
      await page.click("#lang");
      ok((await page.getAttribute("#warnLink", "href")) === "../manual/#recovery" && /switch the keyboard off and on/.test(await text(page, "#warnT")), "switched to EN: recovery link ../manual/#recovery, warning in EN");
      await page.click("#lang");
      await page.click("#go"); await finish(page);
      ok((await text(page, "#result")) === `Listo: el equipo tiene ${base.models.pro.product}. Ya puedes desconectarlo.`, `ES result: '${await text(page, "#result")}'`);
      await ctx.close();
    }
    {   /* remembered language */
      const ctx = await browser.newContext(); const page = await ctx.newPage();
      await page.addInitScript(Q.fakeMidi, { units: [] });
      const u = `http://127.0.0.1:${srv.address().port}/install/`;
      await page.goto(u); await page.waitForFunction(() => document.getElementById("ver").textContent !== "");
      await page.click("#lang"); await page.goto(u); await page.waitForFunction(() => document.getElementById("ver").textContent !== "");
      const es = await text(page, "h1");
      await page.goto(u + "?lang=en"); await page.waitForFunction(() => document.getElementById("ver").textContent !== "");
      const en = await text(page, "h1");
      ok(es === "Instalar LIVEnPERF", "language remembered after reload (ES)");
      ok(en === "Install LIVEnPERF", `?lang=en after choosing ES: '${en}' (only ?lang=es is honoured)`);
      const ctx2 = await browser.newContext({ locale: "es-CL" }); const p2 = await ctx2.newPage();
      await p2.addInitScript(Q.fakeMidi, { units: [] });
      await p2.goto(u); await p2.waitForFunction(() => document.getElementById("ver").textContent !== "");
      ok(true, `(browser in es-CL, first visit: '${await text(p2, "h1")}', title '${await p2.title()}')`);
      await ctx.close(); await ctx2.close();
    }
  }
  if (want("beta")) {
    for (const [s, b] of [[noBeta, false], [beta, true]]) {
      const { page, ctx } = await open(s, []);
      const en = await page.isVisible("#betaBox") ? await text(page, "#betaBox") : "";
      await page.click("#lang");
      const es = await page.isVisible("#betaBox") ? await text(page, "#betaBox") : "";
      ok(b ? (/Beta testers wanted/.test(en) && /Se buscan beta testers/.test(es)) : (!en && !es), `manifest beta=${b}: beta note ${b ? "shown EN+ES" : "hidden"}`);
      if (b) await Q.shot(page, "inst-beta-es.png");
      await ctx.close();
    }
  }
  if (want("390")) {
    for (const lang of ["en", "es"]) {
      const { page, ctx } = await open(srv, [unitFor("elite", STOCK.elite, { cutWrite: 300 })], { q: lang === "es" ? "?lang=es" : "", ctx: { viewport: { width: 390, height: 844 }, deviceScaleFactor: 1 } });
      const sw = async () => page.evaluate(() => document.documentElement.scrollWidth);
      const w0 = await sw();
      await Q.shot(page, `inst-390-${lang}-inicio.png`);
      await connect(page); await page.check("input[value=elite]");
      const w1 = await sw();
      await page.click("#go");
      await page.waitForFunction(() => /(Writing|Escribiendo)… [1-9]/.test(document.getElementById("status").textContent), null, { timeout: 60000 });
      const geo = await page.evaluate(() => { const b = document.getElementById("busy").getBoundingClientRect(), m = getComputedStyle(document.querySelector("main")).paddingTop; return { h: Math.round(b.height), pad: parseFloat(m) }; });
      await page.evaluate(() => window.scrollTo(0, 0));
      await Q.shot(page, `inst-390-${lang}-escribiendo.png`, false);
      const w2 = await sw();
      await finish(page);
      const w3 = await sw();
      await Q.shot(page, `inst-390-${lang}-cortado.png`);
      ok(Math.max(w0, w1, w2, w3) <= 390, `390 px ${lang}: no sideways scroll (start ${w0}, found ${w1}, writing ${w2}, error ${w3})`);
      ok(geo.h <= geo.pad, `390 px ${lang}: the red banner (${geo.h} px) fits in the room left at the top (${geo.pad} px)`);
      await ctx.close();
    }
  }

  if (want("exbar")) {   /* the published copy with the example samples ticked; the unit does not answer the editor afterwards */
    const pub = await Q.serve(require("path").join(Q.ROOT, "docs"));
    const { page, ctx } = await open(pub, [unitFor("fm1", STOCK.fm1)]);
    await connect(page); await page.check("input[value=fm1]");
    await page.click("#go");
    await page.waitForFunction(() => !document.getElementById("exResult").hidden && document.getElementById("busy").hidden, null, { timeout: 300000 });
    const tr = await trace(page);
    const seen100 = tr.some((x) => x.w === "100%");
    const r = await text(page, "#result"), ex = await text(page, "#exResult"), barEnd = await page.evaluate(() => document.getElementById("bar").style.width);
    ok(seen100, `examples ticked: the bar reaches 100 % when the firmware is done (widths seen: ${[...new Set(tr.map((x) => x.w))].slice(-4).join(" ")})`);
    ok(barEnd !== "0%" || !/^Done/.test(r), `examples not written (no editor answer): the screen ends with the bar at ${barEnd} next to '${r.slice(0, 40)}…'`);
    ok(!/keep it connected/.test(r) || /unplug/.test(ex), `examples not written: '${r.slice(-40)}' + '${ex.slice(0, 50)}…' (says whether it can be unplugged: ${/unplug/.test(ex)})`);
    await ctx.close(); pub.close();
  }

  await browser.close();
  for (const s of [srv, slow, beta, noBeta]) s.close();
  const res = Q.result();
  console.log(res.failed ? `QA UI: ${res.failed} FAIL, ${res.passed} ok` : `QA UI: all ${res.passed} ok`);
  process.exit(res.failed ? 1 : 0);
})().catch((e) => { console.error(e); process.exit(1); });
