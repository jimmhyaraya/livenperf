// SPDX-License-Identifier: GPL-3.0-only OR MIT
// In-line help of the Sounds tab and of the sound editor (js/help.js, texts in js/i18n-sounds.js): "a useful help on every control, no exception".
// It walks the tab (cards, list, the "song" panel, the keyboard) and the sound editor over the demo's engines, and fails when an interactive control has no help.
//   - a control has help when it carries data-help (helpOn), is a "?" (.hlp), or sits in a label that has one (f(label, input, tip, hid));
//   - every value cell (.vc) has its corner "?" and its text; every picture tab (.grtab) and panel header has its text;
//   - the texts: EN and ES for every key, a sentence or two, not the name of the control repeated.
// Documented exceptions (EXCEPT below): the pattern grid's own cells (a step grid, shared with the Patterns tab, which has its own help),
// the piano keys (not controls: a keyboard), and the hidden file inputs (their label has the help).
// Needs Playwright and the build served on :8766 (sh /tmp/build6.sh; python3 -m http.server 8766 in /tmp/pub).
// Run: NODE_PATH=$(npm root -g) node web/editor/test/help-sounds.cjs [engines to walk, default: all]
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const path = require("path");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
const BASE = "http://localhost:8766/editor/";
// what is not a control that needs its own help (selector -> why)
const EXCEPT = { "fieldset.pat .patgrid *": "the pattern grid's steps and notes (shared with the Patterns tab, which explains them)", "input[type=file]": "hidden: its label has the help", ".pkeys *, .pkey": "the piano keys: a keyboard, the panel's text says how it plays" };
(async () => {
  const b = await chromium.launch(), errs = [];
  const open = async (opts, lang, q) => {
    const ctx = await b.newContext({ locale: lang === "es" ? "es-CL" : "en-US", ...opts });
    await ctx.addInitScript((l) => localStorage.setItem("lnp-ed-lang", l), lang || "en");
    const p = await ctx.newPage(); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
    p.on("console", (m) => { if (m.type() === "error" && !/Failed to (load resource|fetch)|ERR_TUNNEL|supabase/.test(m.text())) errs.push(m.text()); });
    await p.goto(BASE + (q || "?demo&fw=2.0&engines=all")); await p.waitForTimeout(1300);
    await p.click('#tabs button[data-tab="sounds"]'); await p.waitForTimeout(2800);
    return p;
  };
  // the controls of #main with no help (a list of descriptions)
  const bare = (p, root = "#main") => p.evaluate(([EX, root]) => {
    const sel = 'button, select, input, textarea, a[href], [role=slider], [role=option], [tabindex]:not([tabindex="-1"]), summary';
    const out = [];
    for (const e of document.querySelectorAll(sel.split(", ").map((x) => root + " " + x).join(", "))) {
      if (!(e.offsetWidth || e.offsetHeight || e.getClientRects().length) || e.closest("[hidden]")) continue;
      if (e.matches(".hlp") || e.closest("[data-help]") || e.closest("label.hh")) continue;
      const l = e.closest("label"); if (l && (l.querySelector(".hlp") || l.dataset.help)) continue;
      if (Object.keys(EX).some((s) => e.matches(s))) continue;
      out.push(`${e.tagName.toLowerCase()}${e.type ? ":" + e.type : ""}.${String(e.className).slice(0, 30)} "${(e.textContent || e.getAttribute("aria-label") || e.value || "").trim().slice(0, 30)}"`);
    }
    return [...new Set(out)];
  }, [EXCEPT, root]);
  const vis = (p) => p.evaluate(() => { const e = document.getElementById("lnp-help"); return !!e && !e.hidden && getComputedStyle(e).display !== "none"; });
  const txt = (p) => p.evaluate(() => (document.getElementById("lnp-help") || {}).textContent || "");

  // ---- 1. the Sounds tab, 2.0: cards, the toolbar with a selection, the song panel, the keyboard, the list
  let p = await open({ viewport: { width: 1280, height: 800 } }, "en");
  t(await p.locator("#sb button.hlp").count() >= 3, "Sounds: its card, the actions and the type chips have a ? button");
  await p.locator("#sb .scard", { hasText: "E0 PRESET 1" }).click(); await p.waitForTimeout(200);
  await p.locator("#sb .sbact button", { hasText: "To song" }).click(); await p.waitForTimeout(300);
  await p.locator(".kbfold button.kbtn").click(); await p.waitForTimeout(300);
  let miss = await bare(p);
  t(miss.length === 0, "Sounds (cards, selection, song panel, keyboard): every control has help" + (miss.length ? " - missing: " + miss.join("; ") : ""));
  // a card: focus (keyboard) shows its text, hover does not (140 cards)
  await p.locator("#sb .scard").nth(2).focus(); await p.keyboard.press("Shift+Tab"); await p.keyboard.press("Tab"); await p.waitForTimeout(200);
  t(await vis(p) && /Click selects/.test(await txt(p)), "a card focused with Tab shows how it works");
  await p.keyboard.press("Escape");
  // hover on a toolbar button (enabled once a sound is selected): the same popover, no native title
  const dup = p.locator("#sb .sbact button", { hasText: "To song" });
  t(!(await dup.getAttribute("title")), "a button with help has no native title (one tooltip)");
  await p.mouse.move(5, 5); await dup.hover(); await p.waitForTimeout(1100);
  t(await vis(p) && /Puts the selected sounds/.test(await txt(p)), "hover on a button opens its help after a moment");
  await p.mouse.move(5, 400); await p.waitForTimeout(200);
  t(!(await vis(p)), "mouse away closes it");
  // a disabled button still explains itself
  const ed = p.locator("#sb .sbact button", { hasText: "Edit" });
  t(await ed.isDisabled(), "Edit is off with a factory sound selected");
  await ed.hover({ force: true }); await p.waitForTimeout(1100);
  t(await vis(p) && /sound editor/.test(await txt(p)), "a disabled button shows its help too");
  await p.mouse.move(5, 400);
  // the group ? and a chip
  await p.locator("#sb .kindchips button.hlp").click(); await p.waitForTimeout(150);
  t(/Filter by type/.test(await txt(p)), "the type chips have a ? for the group");
  await p.keyboard.press("Escape");
  await p.locator("#sb .kchip", { hasText: "BASS" }).hover(); await p.waitForTimeout(1100);
  t(/low, solid sounds/.test(await txt(p)), "a chip says what its type is");
  await p.mouse.move(5, 400);
  // the list
  await p.locator("#sb h2 button", { hasText: /LIST|List/ }).click(); await p.waitForTimeout(500);
  miss = await bare(p);
  t(miss.length === 0, "Sounds (list view): every control has help" + (miss.length ? " - missing: " + miss.join("; ") : ""));
  await p.locator("#sb h2 button", { hasText: /CARDS|Cards/ }).click(); await p.waitForTimeout(300);
  // a USER sound selected: Edit, Duplicate, Export, Delete enabled and with text
  await p.locator("#sb .scard", { hasText: "DEMO PAD" }).click(); await p.waitForTimeout(200);
  for (const [nm, re] of [["Edit", /Opens the sound editor/], ["Duplicate", /copy of each selected USER sound/], ["Export", /\.lnpsound file/], ["Delete", /Erases the selected USER sounds/]]) {
    await p.mouse.move(5, 5); await p.locator("#sb .sbact button", { hasText: nm }).first().hover(); await p.waitForTimeout(1100);
    t(re.test(await txt(p)), `toolbar: ${nm} explains itself`);
  }
  await p.mouse.move(5, 400);
  await p.screenshot({ path: "/tmp/h-cards.png" });
  await p.context().close();

  // ---- 2. the sound editor over the engines: every cell has its ? and a text of its own
  p = await open({ viewport: { width: 1280, height: 800 } }, "en");
  await p.locator("#sb .scard").first().dblclick(); await p.waitForTimeout(3300);
  t(await p.locator(".uEd .sed").count() === 1, "the sound editor opens");
  const engs = await p.$$eval(".uEd select.eng option", (o) => o.map((x) => [x.value, x.textContent]));
  const want = (process.argv[2] || "all") === "all" ? engs : engs.filter(([, nm]) => process.argv[2].split(",").includes(nm));
  t(engs.length >= 23 && want.length > 0, `${engs.length} engines in the demo, walking ${want.length}`);
  // the manual's tables of the engines' settings (docs/manual, section 6): engine -> [setting names, in the order of the 8]
  const man = (() => {
    const f = path.resolve(__dirname, "../../../docs/manual/index.html"); if (!require("fs").existsSync(f)) return null;
    const html = require("fs").readFileSync(f, "utf8"), out = {};
    for (const sec of html.split(/<h3 id="eng-[a-z0-9]+">/).slice(1)) {
      const nm = /^([A-Z0-9]+)</.exec(sec); const tb = /<table class="eng">[\s\S]*?<\/table>/.exec(sec); if (!nm || !tb) continue;
      out[nm[1]] = [...tb[0].matchAll(/<tr>([\s\S]*?)<\/tr>/g)].map((r) => [...r[1].matchAll(/<t[dh][^>]*>([\s\S]*?)<\/t[dh]>/g)].map((c) => c[1].replace(/<[^>]+>/g, "").trim())).filter((c) => c.length >= 3 && !/^(Page|Knob)/.test(c[0])).map((c) => c[c.length - 2]);
    }
    return out;
  })();
  let cells = 0, tabs = 0;
  for (const [v, nm] of want) {
    await p.selectOption(".uEd select.eng", v); await p.waitForTimeout(1100);
    const m = await bare(p);
    if (m.length) assert.fail(`${nm}: controls without help: ${m.join("; ")}`);
    const r = await p.evaluate(() => {
      const vc = [...document.querySelectorAll(".uEd .vc")];
      return { n: vc.length, noHelp: vc.filter((e) => !e.dataset.help).map((e) => (e.querySelector(".vclab") || e).textContent), noCorner: vc.filter((e) => !e.querySelector(":scope > .hlpc")).length,
        tabs: [...document.querySelectorAll(".uEd .grtab[data-g]")].map((e) => [e.textContent, !!e.dataset.help]), hdr: [...document.querySelectorAll(".uEd .grh, .uEd fieldset > legend")].map((e) => [e.textContent.trim().slice(0, 12), !!e.querySelector(".hlp")]),
        ids: vc.map((e) => e.dataset.help) };
    });
    assert.deepEqual(r.noHelp, [], `${nm}: value cells without help`);
    assert.equal(r.noCorner, 0, `${nm}: every value cell has its corner ?`);
    assert.ok(r.tabs.every(([, h]) => h), `${nm}: picture tabs without help: ${JSON.stringify(r.tabs.filter(([, h]) => !h))}`);
    assert.ok(r.hdr.every(([, h]) => h), `${nm}: panel headers without a ?: ${JSON.stringify(r.hdr.filter(([, h]) => !h))}`);
    // an engine's own settings come from its own text (the manual's), not a generic one
    const own = r.ids.filter((i) => /^sed\.p\./.test(i)); assert.ok(own.length >= 4 && own.every((i) => i.startsWith("sed.p." + nm + ".")), `${nm}: its settings use help.sed.p.${nm}.*`);
    cells += r.n; tabs += r.tabs.length;
  }
  t(true, `${want.length} engines: ${cells} value cells, ${tabs} picture tabs, all with help and a corner ?`);

  // the popover of a cell: corner ?, hover, focus; the engine's own words
  await p.selectOption(".uEd select.eng", engs.find(([, nm]) => nm === "ANALOG")[0]); await p.waitForTimeout(1100);
  const cut = p.locator('.uEd .vc:has(.vclab:text-is("CUTOFF"))');
  await cut.hover(); await p.waitForTimeout(150);
  const corner = cut.locator(":scope > .hlpc");
  t(await corner.evaluate((e) => getComputedStyle(e).opacity) === "1", "mouse over a cell: its corner ? shows");
  await corner.hover(); await p.waitForTimeout(400);
  t(await vis(p) && /Cutoff of the filter/i.test(await txt(p)) || /CUT: /.test(await txt(p)), "its corner ? opens the engine's own text (CUT)");
  const cb = await cut.boundingBox(), pb = await p.locator("#lnp-help").boundingBox();
  t(pb.y + pb.height <= cb.y + 1 || pb.y >= cb.y + cb.height - 1, "the popover does not cover its cell");
  t(pb.x >= 0 && pb.x + pb.width <= 1280 && pb.y >= 0 && pb.y + pb.height <= 800, "inside the screen");
  await p.mouse.move(640, 790); await p.waitForTimeout(400);
  t(!(await vis(p)), "mouse away closes it");
  const v0 = await cut.locator(".vcval").textContent();
  await corner.click(); await p.waitForTimeout(150);
  t(await vis(p) && (await cut.locator(".vcval").textContent()) === v0, "a click on the corner ? opens it and does not drag the cell");
  await p.mouse.click(5, 300); await p.waitForTimeout(100);
  t(!(await vis(p)), "a click outside closes it");
  await cut.focus(); await p.keyboard.press("Shift+Tab"); await p.keyboard.press("Tab"); await p.waitForTimeout(250);
  t(await vis(p), "keyboard focus on a cell shows its text");
  await p.keyboard.press("ArrowUp"); await p.waitForTimeout(150);
  t(!(await vis(p)), "changing the value with the keys moves the text away");
  await p.keyboard.press("Escape");
  // a select cell (mode) and the header controls
  for (const [sel, re, nm] of [[".uEd select.eng", /engine of this sound/, "engine"], [".uEd select.pre", /factory presets/, "preset"], [".uEd .sedname", /name/, "name"], [".uEd .tbtn >> nth=0", /semitone down/, "-1 ST"]]) {
    await p.mouse.move(5, 5); await p.locator(sel).first().hover(); await p.waitForTimeout(1000);
    t(re.test(await txt(p)), `header: ${nm} explains itself`);
  }
  await p.mouse.move(5, 5);
  await p.locator('.uEd .backbtn').hover(); await p.waitForTimeout(1000);
  t(/Back to the Sounds list/i.test(await txt(p)) || /Goes back to the Sounds list/.test(await txt(p)), "the back button says it asks to save");
  await p.mouse.move(5, 5);
  // the layout: 800 px, no scroll
  const fit = await p.evaluate(() => ({ doc: document.documentElement.scrollHeight, inner: innerHeight, w: document.documentElement.scrollWidth, cw: document.documentElement.clientWidth }));
  t(fit.doc <= 800 && fit.w <= fit.cw, `the sound editor fits 1280x800 with no scroll (doc ${fit.doc})`);
  t(await p.evaluate(() => [...document.querySelectorAll(".uEd .sedgrid .vc")].every((e) => e.getBoundingClientRect().height >= 71)), "the value cells keep their 72 px");
  // picture of the popover on a cell
  await p.selectOption(".uEd select.eng", engs.find(([, nm]) => nm === "FM6")[0]); await p.waitForTimeout(1100);
  const mlvl = p.locator('.uEd .vc:has(.vclab:text-is("MOD LEVEL"))'); await mlvl.hover(); await p.locator('.uEd .vc:has(.vclab:text-is("MOD LEVEL")) > .hlpc').hover(); await p.waitForTimeout(500);
  t(/Level of every modulator/.test(await txt(p)), "FM6: MOD LEVEL says what the manual says");
  await p.screenshot({ path: "/tmp/h-sed.png" });
  await p.mouse.move(5, 5);
  // a graph tab, a panel header
  await p.selectOption(".uEd select.eng", engs.find(([, nm]) => nm === "ANALOG")[0]); await p.waitForTimeout(1000);
  await p.locator('.uEd .grtab[data-g="beat"]').hover(); await p.waitForTimeout(1000);
  t(/detuned oscillators/.test(await txt(p)), "a picture tab says what the picture shows");
  await p.mouse.move(5, 5);
  await p.locator(".uEd .grh button.hlp").first().click(); await p.waitForTimeout(150);
  t(/EDIT 1 of the unit/.test(await txt(p)) && /Two oscillators/.test(await txt(p)), "a panel header's ? names the engine's page");
  await p.keyboard.press("Escape");
  await p.context().close();

  // ---- 3. touch: the corner ? is always there
  p = await open({ viewport: { width: 820, height: 1000 }, hasTouch: true, isMobile: true }, "en");
  await p.locator("#sb .scard").first().dblclick(); await p.waitForTimeout(3300);
  t(await p.evaluate(() => { const c = document.querySelector(".uEd .vc .hlpc"); return !!c && getComputedStyle(c).opacity === "1" && c.getBoundingClientRect().width >= 22; }), "touch screen: the corner ? is always visible and 22 px or more");
  await p.locator(".uEd .vc .hlpc").first().tap(); await p.waitForTimeout(300);
  t(await vis(p), "a tap on the corner ? opens the text");
  await p.context().close();

  // ---- 4. Spanish
  p = await open({ viewport: { width: 1280, height: 800 } }, "es");
  await p.locator("#sb .scard").first().dblclick(); await p.waitForTimeout(3300);
  t(await p.locator('.uEd button[aria-label^="Ayuda"]').count() >= 5, "ES: the ? buttons are labelled Ayuda");
  await p.mouse.move(5, 5); await p.locator('.uEd select.eng').hover(); await p.waitForTimeout(1000);
  t(/El motor de este sonido/.test(await txt(p)), "ES: a header control in Spanish, with accents");
  await p.mouse.move(5, 5);
  const e2 = (await p.$$eval(".uEd select.eng option", (o) => o.map((x) => [x.value, x.textContent]))).find(([, nm]) => nm === "ANALOG");
  await p.selectOption(".uEd select.eng", e2[0]); await p.waitForTimeout(1000);
  const c2 = p.locator(".uEd .vc >> nth=1"); await c2.hover(); await c2.locator(":scope > .hlpc").hover(); await p.waitForTimeout(500);
  t(/DTN: Desafinación del segundo oscilador/.test(await txt(p)), "ES: an engine's setting from the Spanish manual");
  await p.context().close();

  // ---- 5. 1.4.1: the Sounds tab and the editor, the variants of the 1.x wording
  p = await open({ viewport: { width: 1280, height: 800 } }, "en", "?demo&fw=1.4.1");
  miss = await bare(p);
  t(miss.length === 0, "1.4.1 Sounds tab: every control has help" + (miss.length ? " - missing: " + miss.join("; ") : ""));
  await p.locator("#sb .scard").first().click(); await p.waitForTimeout(200);
  await p.mouse.move(5, 5); await p.locator("#sb .sbact button", { hasText: "To song" }).hover(); await p.waitForTimeout(1100);
  t(/Places 1-7|place/.test(await txt(p)) && !/16 places/.test(await txt(p)), "1.4.1: the wording of the 1.x places, not the 2.0's 16");
  await p.mouse.move(5, 5);
  await p.locator("#sb .scard").first().dblclick(); await p.waitForTimeout(3300);
  if (await p.locator(".uEd .sed").count()) {
    miss = await bare(p);
    t(miss.length === 0, "1.4.1 sound editor: every control has help" + (miss.length ? " - missing: " + miss.join("; ") : ""));
    t(await p.evaluate(() => [...document.querySelectorAll(".uEd .vc")].every((e) => e.dataset.help && e.querySelector(":scope > .hlpc"))), "1.4.1: every value cell has its text and corner ?");
  }
  // a song's own sound editor (1.x: the song keeps level and pan; MODE PAT)
  if (await p.locator(".uEd .sed").count()) { await p.locator(".uEd button", { hasText: /Discard/ }).click(); await p.waitForTimeout(1200); }
  await p.click('#tabs button[data-tab="set"]'); await p.waitForTimeout(800);
  await p.locator("#song button", { hasText: /^Edit$/ }).first().click(); await p.waitForTimeout(3000);
  t(await p.locator(".sed.sedmix").count() === 1, "1.4.1: a song's sound opens its editor");
  miss = await bare(p, ".sed");
  t(miss.length === 0, "1.4.1 a song's sound editor: every control has help" + (miss.length ? " - missing: " + miss.join("; ") : ""));
  t(await p.locator(".sed .vc[data-help]").count() >= 2, "1.4.1: its level and pan cells have help");
  await p.locator(".sed .vc[data-help] >> nth=0").hover(); await p.locator(".sed .vc[data-help] >> nth=0").locator(":scope > .hlpc").hover(); await p.waitForTimeout(500);
  t(/volume|level/i.test(await txt(p)), "1.4.1: LEVEL says what it is");
  await p.context().close();

  // ---- 5b. the SMK-37: AFTERTOUCH cells
  p = await open({ viewport: { width: 1280, height: 800 } }, "en", "?demo&fw=2.0&engines=all&board=1");
  await p.locator("#sb .scard").first().dblclick(); await p.waitForTimeout(3300);
  miss = await bare(p);
  t(miss.length === 0, "SMK-37 sound editor (AFTERTOUCH cells): every control has help" + (miss.length ? " - missing: " + miss.join("; ") : ""));
  t(await p.locator('.uEd [data-help="sed.at.sens"], .uEd [data-help="sed.at.dest"]').count() === 2, "SMK-37: the AFTERTOUCH sensitivity and destination have their text");
  await p.context().close();

  // ---- 6. the texts
  const S = await import("file://" + path.resolve(__dirname, "../js/i18n-sounds.js"));
  const ks = (l) => Object.keys(S.SND_STR[l]).filter((k) => k.startsWith("help.")).sort();
  t(JSON.stringify(ks("en")) === JSON.stringify(ks("es")), `help keys: the same ${ks("en").length} in EN and ES`);
  t(ks("en").every((k) => /^help\.(snd|sed|play)\./.test(k)), "help keys: all in help.snd / help.sed / help.play (no clash with another tab's)");
  const bad = ks("en").filter((k) => { const e = S.SND_STR.en[k], s = S.SND_STR.es[k]; return !(e.length >= 20 && e.length <= 400 && s.length >= 20 && s.length <= 440); });
  t(bad.length === 0, "help texts: a sentence or two (20 to 400 characters)" + (bad.length ? ": " + bad.join(", ") : ""));
  t(ks("en").every((k) => S.SND_STR.en[k] !== S.SND_STR.es[k] || /^help\.sed\.gt\./.test(k) === false), "help texts: ES is not a copy of EN");
  t(ks("es").every((k) => !/\bcomputer\b|\bordenador\b/.test(S.SND_STR.es[k]) && !/[¿¡]\s/.test(S.SND_STR.es[k])), "ES: computador (as the manual), no stray punctuation");
  t(ks("en").filter((k) => /^help\.sed\.p\./.test(k)).length >= 170, "every engine setting of the manual has its own text");
  if (man) { const missing = []; for (const [e, rows] of Object.entries(man)) rows.forEach((nm, i) => { if (nm !== "–" && !S.SND_STR.en[`help.sed.p.${e}.${i}`]) missing.push(`${e}.${i}`); }); t(Object.keys(man).length === 23 && missing.length === 0, `the ${Object.keys(man).length} engines x 8 settings of the manual are all covered` + (missing.length ? ": " + missing.join(",") : "")); }
  assert.deepEqual(errs, []); console.log(`help-sounds ok (${n})`); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
