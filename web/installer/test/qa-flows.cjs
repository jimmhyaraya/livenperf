// SPDX-License-Identifier: GPL-3.0-only
// QA (installer): model choice and package routing. Every model, every state of the unit (factory, LIVEnPERF older /
// same / newer, the wrong model chosen, an unknown or a foreign device, swapped between Connect and Install, a unit
// that comes back with another identity), damaged / truncated / mixed-up packages, and the PUBLISHED copy (docs/).
// Fake units only (qalib.cjs): each checks every byte against the package of ITS model from PKG_DIR.
//   NODE_PATH=$(npm root -g) node web/installer/test/qa-flows.cjs PKG_DIR
const { chromium } = require("playwright");
const fs = require("fs"), path = require("path");
const Q = require("./qalib.cjs");
const { base, clone, ok, text, connect, finish, units, unitFor } = Q;
const V = base.version, SUF = base.models.fm1.product.split("_")[1], EV = esc0(V);
function esc0(x) { return x.replace(/\./g, "\\."); }
const NAMES = { fm1: "FM-1", pro: "SMK-37 Pro", elite: "SMK-37 Elite" };
const STOCK = { fm1: "FM-1_015", pro: "SMK-37 Pro_016", elite: "SMK-37 Elite_017" };
const PREV = { fm1: "FM-1_567141", pro: "SMK-37 Pro_567141", elite: "SMK-37 Elite_567141" };
const NEWER = { fm1: "FM-1_567990", pro: "SMK-37 Pro_567990", elite: "SMK-37 Elite_567990" };
const esc = (s) => s.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");

(async () => {
  const browser = await chromium.launch();
  const srv = {};
  const mk = async (k, man, opts, sopts) => { srv[k] = await Q.serve(Q.site(man, opts), sopts); };
  await mk("base", base);
  // damaged packages for the FM-1 entry
  const fm1raw = fs.readFileSync(path.join(Q.PKG, base.models.fm1.src));
  const proraw = fs.readFileSync(path.join(Q.PKG, base.models.pro.src));
  const flipped = Buffer.from(fm1raw); flipped[300000] ^= 0x01;
  await mk("trunc", base, { files: { fm1: fm1raw.subarray(0, 300000) } });
  await mk("flip", base, { files: { fm1: flipped } });
  await mk("missing", base, { files: { fm1: null } });
  const swapSame = clone(base); swapSame.models.fm1.size = proraw.length; swapSame.models.fm1.sha256 = base.models.pro.sha256;   // a manifest mix-up: the Pro bytes pinned under the FM-1
  await mk("swap", swapSame, { files: { fm1: proraw } });
  const crossPro = clone(base); crossPro.models.pro = { ...clone(base.models.elite), name: "SMK-37 Pro", product: base.models.pro.product };   // Elite file pinned as the Pro
  await mk("cross", crossPro, { files: { pro: path.join(Q.PKG, base.models.elite.src) } });
  srv.pub = await Q.serve(path.join(Q.ROOT, "docs"));   // the published copy, as served

  const open = (k, us, o) => Q.openPage(browser, srv[k], us, o);

  /* ---- 1. every model from factory firmware: asked, the right package, every byte, the right identity back --- */
  for (const k of ["fm1", "pro", "elite"]) {
    const { page, ctx } = await open("base", [unitFor(k, STOCK[k])]);
    ok((await text(page, "#ver")) === "v" + V, `${k}: version shown v${V} = manifest`);
    await connect(page);
    ok(/another firmware/.test(await text(page, "#found")) && await page.isDisabled("#go") && /…$/.test(await text(page, "#go")), `${k} factory (${STOCK[k]}): found, model asked, Install off ('…')`);
    // the other models: refused
    for (const o of ["fm1", "pro", "elite"].filter((x) => x !== k)) {
      await page.check(`input[name=model][value=${o}]`);
      const msg = await text(page, "#modelMsg"), dis = await page.isDisabled("#go");
      const sameKb = k !== "fm1" && o !== "fm1";
      ok(dis && (sameKb ? await page.isVisible("#otherBox") : /not an FM-1|reports an FM-1/.test(msg)), `${k} factory, ${o} chosen: Install off (${sameKb ? "label box" : msg.slice(0, 50)})`);
    }
    await page.check(`input[name=model][value=${k}]`);
    const go = await text(page, "#go");
    ok(go === `Install LIVEnPERF ${V} on the ${NAMES[k]}` && !(await page.isDisabled("#go")), `${k}: button '${go}'`);
    if (k !== "fm1") ok(/switch the keyboard off and on/.test(await text(page, "#warnT")) && /XIAO/.test(await text(page, "#warnT")) && await page.isHidden("#ack"), `${k}: 'resume' warning (off/on, XIAO last resort), nothing to tick`);
    else if (base.models.fm1.note) ok(await page.isVisible("#warnBox") && (await text(page, "#warnT")).includes(Q.noteText(base.models.fm1.note)) && await page.isHidden("#warnLink"), "fm1: version note only (no XIAO link)");
    else ok(await page.isHidden("#warnBox") || !(await text(page, "#warnT")).trim(), "fm1: no note in packages.json, no warning shown");
    await page.click("#go");
    await finish(page);
    const u = (await units(page))[0], r = await text(page, "#result");
    ok(u.bad === 0 && u.step2 === 1 && u.completed === 1 && u.sentBytes >= u.n, `${k}: all ${u.n} B of the ${NAMES[k]} package written, 0 wrong bytes (${u.served} replies)`);
    ok(r === `Done: the unit runs ${base.models[k].product}. You can unplug it.`, `${k}: '${r}'`);
    ok(/runs LIVEnPERF/.test(await text(page, "#found")) && (await text(page, "#found")).includes(base.models[k].product), `${k}: found box updated to the new identity`);
    const radios = await page.$$eval("input[name=model]", (x) => x.map((y) => y.value + (y.disabled ? ":off" : ":ON") + (y.checked ? "*" : "")).join(" "));
    ok((await page.$$eval("input[name=model]:not(:disabled)", (x) => x.length)) === 1, `${k}: after the install the unit runs LIVEnPERF, so the other models are locked as after a Connect (${radios})`);
    await ctx.close();
  }

  /* ---- 2. LIVEnPERF already on it: the model from the unit, others locked ---- */
  for (const k of ["fm1", "pro", "elite"]) {
    const { page, ctx } = await open("base", [unitFor(k, PREV[k])]);
    await connect(page);
    const locked = await page.evaluate(() => [...document.querySelectorAll("input[name=model]")].map((r) => `${r.value}:${r.checked ? "C" : ""}${r.disabled ? "D" : ""}`).join(" "));
    ok(await page.isChecked(`input[value=${k}]`) && (await page.$$eval("input[name=model]:disabled", (x) => x.length)) === 2 && !(await page.isDisabled("#go")), `${k} on ${PREV[k]}: model taken from the unit, the others locked (${locked})`);
    if (k === "pro") {   // only one full write here (the others are in 1.)
      await page.click("#go"); await finish(page);
      const u = (await units(page))[0];
      ok(u.bad === 0 && u.completed === 1 && (await text(page, "#result")).includes(base.models.pro.product), `pro 1.4.1 -> ${V}: written, 0 wrong bytes`);
    }
    await ctx.close();
  }
  {   /* same version already installed */
    const { page, ctx } = await open("base", [unitFor("fm1", base.models.fm1.product)]);
    await connect(page);
    const go = await text(page, "#go"), w = await text(page, "#warnT");
    ok(!/newer than/.test(w), `fm1 already on ${base.models.fm1.product}: no 'older' warning; button '${go}' enabled=${!(await page.isDisabled("#go"))} (no 'already up to date' notice)`);
    await ctx.close();
  }
  for (const k of ["fm1", "elite"]) {   /* newer than the package */
    const { page, ctx } = await open("base", [unitFor(k, NEWER[k])]);
    await connect(page);
    const off = await page.isDisabled("#go"), w = await text(page, "#warnT");
    await page.check("#ack");
    ok(off && new RegExp(`9\\.9\\.0, newer than this package \\(${EV}(\\.0)?\\)`).test(w) && !(await page.isDisabled("#go")), `${k} on ${NEWER[k]}: downgrade warned (9.9.0 vs ${V}), Install only after the tick`);
    if (k === "elite") ok(/switch the keyboard off and on/.test(w), "elite downgrade: the resume warning kept under the downgrade warning");
    await ctx.close();
  }

  /* ---- 3. the Elite reporting a Pro (old firmware) / a Pro chosen as Elite ---- */
  {
    const { page, ctx } = await open("base", [unitFor("elite", "SMK-37 Pro_016")]);
    await connect(page);
    await page.check("input[value=elite]");
    const before = await page.isDisabled("#go");
    const ot = await text(page, "#otherT");
    await page.check("#other");
    ok(before && !(await page.isDisabled("#go")) && /reports SMK-37 Pro\. I checked the label: it is an SMK-37 Elite/.test(ot), "Elite reporting Pro: label box, then Install (" + ot.slice(0, 60) + ")");
    await page.click("#go"); await finish(page);
    const u = (await units(page))[0];
    ok(u.bad === 0 && u.completed === 1 && (await text(page, "#result")).includes(`SMK-37 Elite_${SUF}`), `Elite reporting Pro: the ELITE package written, 0 wrong bytes, back as SMK-37 Elite_${SUF}`);
    await ctx.close();
  }
  {   /* the label box: unticking it, or picking another model, resets it */
    const { page, ctx } = await open("base", [unitFor("pro", "SMK-37 Pro_016")]);
    await connect(page);
    await page.check("input[value=elite]"); await page.check("#other");
    await page.check("input[value=pro]");
    ok(!(await page.isChecked("#other")) && await page.isHidden("#otherBox") && !(await page.isDisabled("#go")), "Pro: Elite+label then Pro: label box hidden and cleared, Install on for the Pro");
    await page.check("input[value=elite]");
    ok(await page.isDisabled("#go") && !(await page.isChecked("#other")), "back to Elite: the label must be confirmed again");
    await ctx.close();
  }

  /* ---- 4. devices that are not ours / not known ---- */
  {   /* a port named after the model alone (MKE-P37): not one of the names the installer probes */
    const { page, ctx } = await open("base", [{ identity: "MKE-P37_015", name: "MKE-P37" }]);
    await connect(page);
    ok(/No unit found/.test(await text(page, "#found")) && /MKE-P37/.test(await text(page, "#found")), "MKE-P37 port: 'No unit found (MIDI: MKE-P37)' (" + (await text(page, "#found")).slice(0, 60) + ")");
    await ctx.close();
  }
  {   /* MKE-P37 identity on a generic port name: found, every model refused */
    const { page, ctx } = await open("base", [{ identity: "MKE-P37_015", name: "USB-MIDI" }]);
    await connect(page);
    const res = [];
    for (const k of ["fm1", "pro", "elite"]) { await page.check(`input[value=${k}]`); res.push(`${k}:${await text(page, "#modelMsg")}|${await page.isDisabled("#go") ? "off" : "ON"}`); }
    ok(res.every((x) => /off$/.test(x)), "MKE-P37 (unknown to the manifest): Install off for every model");
    ok(!/not an FM-1\. Choose its model/.test(res[0]), "MKE-P37 with FM-1 chosen: the message should not send the person to pick another model that is refused too (" + res[0] + ")");
    await ctx.close();
  }
  {
    const { page, ctx } = await open("base", [], { gear: ["Arturia KeyStep 37", "Microsoft GS Wavetable Synth"] });
    await connect(page);
    const f = await text(page, "#found"), frames = await page.evaluate(() => window.__otherGearFrames);
    ok(/No unit found/.test(f) && /Arturia KeyStep 37/.test(f) && await page.isDisabled("#go"), "only other MIDI gear: 'No unit found (MIDI: …)', Install off");
    Q.info(`Connect with no unit: other MIDI gear is sent the handshake SysEx too (deep probe for a generic loader name): ${frames} frames`);
    await ctx.close();
  }
  {   /* a port named like ours that never answers */
    const { page, ctx } = await open("base", [{ identity: "FM-1_015", name: "FM-1", silent: true }]);
    await connect(page);
    ok(/No unit found/.test(await text(page, "#found")) && /MIDI: FM-1/.test(await text(page, "#found")), "an FM-1 port that does not answer: 'No unit found (MIDI: FM-1)'");
    await ctx.close();
  }
  {   /* foreign loader */
    const { page, ctx } = await open("base", [{ identity: "ota-FM-1_015", name: "FM-1 Update" }]);
    await connect(page);
    ok(/update mode of another firmware/.test(await text(page, "#found")) && await page.isDisabled("#go") && (await page.$$eval("input[name=model]:not(:disabled)", (x) => x.length)) === 0, "stock loader (ota-FM-1_015): refused, nothing selectable");
    Q.info("foreign loader: the same sentence shown twice (step 1 and step 2): " + (await page.isVisible("#modelMsg")));
    await ctx.close();
  }

  /* ---- 5. swapped units between Connect and Install ---- */
  {
    const { page, ctx } = await open("base", [unitFor("fm1", STOCK.fm1)]);
    await connect(page);
    await page.check("input[value=fm1]");
    await page.evaluate(() => window.__qa.replug(0, "SMK-37 Pro_016", "SMK-37 Pro"));
    await page.click("#go"); await finish(page);
    const u = (await units(page))[0], r = await text(page, "#result");
    ok(/not the model chosen\. Nothing was written/.test(r) && u.upgrades === 0, `FM-1 chosen, then a Pro plugged in its place: '${r}', nothing sent`);
    await ctx.close();
  }
  {
    const { page, ctx } = await open("base", [unitFor("pro", PREV.pro)]);
    await connect(page);
    await page.evaluate(() => window.__qa.replug(0, "SMK-37 Elite_567141", "SMK-37 Elite"));
    await page.click("#go"); await finish(page);
    const u = (await units(page))[0], r = await text(page, "#result");
    ok(/not the model chosen/.test(r) && u.upgrades === 0, `LIVEnPERF Pro found, swapped for an LIVEnPERF Elite before Install: refused, nothing sent ('${r.slice(0, 60)}')`);
    await ctx.close();
  }

  /* ---- 6. the unit comes back with another identity ---- */
  {
    const { page, ctx } = await open("base", [unitFor("fm1", STOCK.fm1, { after: "FM-1_567141" })]);
    await connect(page); await page.check("input[value=fm1]");
    await page.click("#go"); await finish(page);
    const r = await text(page, "#result");
    ok(/^Written, but the unit reports FM-1_567141/.test(r) && (await page.getAttribute("#result", "class")).includes("err"), `back with the old identity: '${r.slice(0, 70)}' (error style)`);
    await ctx.close();
  }

  /* ---- 7. damaged packages: refused before anything is sent ---- */
  for (const [k, re, what] of [["trunc", new RegExp(`size 300000, expected ${fm1raw.length}`), "truncated (300000 B)"], ["flip", /SHA-256 does not match/, "one bit flipped"],
    ["missing", /HTTP 404/, "missing on the server"], ["swap", new RegExp(`identity SMK-37 Pro_${SUF}, expected FM-1_${SUF}`), "Pro package pinned under the FM-1 (size+sha of the Pro)"]]) {
    const { page, ctx } = await open(k, [unitFor("fm1", STOCK.fm1)]);
    await connect(page); await page.check("input[value=fm1]");
    await page.click("#go"); await finish(page, 60000);
    const u = (await units(page))[0], r = await text(page, "#result");
    ok(re.test(r) && /Nothing was sent/.test(r) && u.upgrades === 0 && u.served === 0 && await page.isHidden("#busy"), `${what}: refused before writing ('${r.slice(0, 80)}')`);
    await ctx.close();
  }
  {   /* the Elite's file pinned (size+sha) as the Pro, with the Pro's product: the identity check stops it */
    const { page, ctx } = await open("cross", [unitFor("pro", STOCK.pro)]);
    await connect(page); await page.check("input[value=pro]");
    await page.click("#go"); await finish(page, 60000);
    const u = (await units(page))[0], r = await text(page, "#result");
    ok(new RegExp(`identity SMK-37 Elite_${SUF}, expected SMK-37 Pro_${SUF}`).test(r) && u.upgrades === 0, `Elite bytes behind the Pro entry: refused ('${r.slice(0, 80)}')`);
    await ctx.close();
  }

  /* ---- 8. the published copy (docs/install as served), the 3 models, real files ---- */
  for (const k of ["fm1", "pro", "elite"]) {
    const { page, ctx } = await open("pub", [unitFor(k, STOCK[k])]);
    await connect(page); await page.check(`input[value=${k}]`);
    ok(await page.isVisible("#exBox"), `published ${k}: example samples offered`);
    await page.uncheck("#exOn");
    await page.click("#go"); await finish(page);
    const u = (await units(page))[0];
    ok(u.bad === 0 && u.completed === 1 && (await text(page, "#result")).includes(base.models[k].product), `published /install/ ${k}: docs/install/firmware package = PKG_DIR ${base.models[k].src}, 0 wrong bytes`);
    await ctx.close();
  }

  await browser.close();
  for (const s of Object.values(srv)) s.close();
  const r = Q.result();
  console.log(r.failed ? `QA FLOWS: ${r.failed} FAIL, ${r.passed} ok` : `QA FLOWS: all ${r.passed} ok`);
  process.exit(r.failed ? 1 : 0);
})().catch((e) => { console.error(e); process.exit(1); });
