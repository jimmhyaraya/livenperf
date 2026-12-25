// SPDX-License-Identifier: GPL-3.0-only OR MIT
// In-line help on «Pedals & play», «Grooves», «Patterns», «Backup», «Help», the top bar, the footer: EVERY interactive control
// (button, select, input, checkbox, file picker, link, column header with controls under it) has a "?" or sits in a help group
// (a table column whose header has a "?", a row with a "?", a block marked .hg with a "?"). Run in Demo 2.0, 1.4.1, SMK-37,
// EN and ES. The few controls that explain themselves are listed in EXCEPT below (nothing else may be added without a reason).
// Also: the texts exist in EN and ES, the "?" opens its text, and a native title never just repeats the control's name.
// Needs Playwright and the build on :8766 (sh /tmp/build6.sh; python3 -m http.server 8766 in /tmp/pub).
// Run: NODE_PATH=$(npm root -g) node web/editor/test/help-pedals.cjs      (INVENTORY=/path/file.txt also writes the list)
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
const B = "http://localhost:8766/editor/";

// The controls that need no "?" (kept short, on purpose): the ten tab buttons (their name is the page; the hover tip says more),
// the language button, and the status pill is not a control. Everything else needs help.
const EXCEPT = [
  { sel: "#tabs button", why: "tab names: the page's own name; each has a hover tip (tipTab*)" },
  { sel: "#bLang", why: "the language: it names the language it switches to" },
];

// vlq / one-track MIDI file for the import (as complete.cjs)
const vlq = (v) => { const o = [v & 127]; while ((v >>= 7)) o.unshift((v & 127) | 128); return o; };
function smf(ppq, notes) {
  const ev = [], all = [];
  for (const [at, d, nn, v] of notes) { all.push([at, 0x90, nn, v]); all.push([at + d, 0x80, nn, 0]); }
  all.sort((a, z) => a[0] - z[0] || (a[1] === 0x80 ? -1 : 1));
  let tt = 0; for (const [at, st, nn, v] of all) { ev.push(...vlq(at - tt), st, nn, v); tt = at; }
  ev.push(0, 0xFF, 0x2F, 0);
  return Buffer.from([...Buffer.from("MThd"), 0, 0, 0, 6, 0, 0, 0, 1, ppq >> 8, ppq & 255, ...Buffer.from("MTrk"), 0, 0, (ev.length >> 8) & 255, ev.length & 255, ...ev]);
}
const MID = smf(96, Array.from({ length: 24 }, (_, i) => [i * 48, 40, 48 + (i * 5) % 17, 90]));

// In the page: every interactive element under header, #main, footer, #msg, #lnp-help-free banners -> a plain record
function collector({ except, chrome }) {
  const SEL = 'button, select, input:not([type="hidden"]), textarea, a[href], summary, label.btn, [role="button"]:not(.hlp), [tabindex]:not([tabindex="-1"]):not(.hlp)';
  const vis = (e) => { const r = e.getBoundingClientRect(); const cs = getComputedStyle(e); return cs.display !== "none" && cs.visibility !== "hidden"; };
  const out = [];
  const roots = (chrome ? [document.querySelector("header.top"), document.getElementById("tabs"), document.getElementById("msg"), document.querySelector("footer.foot"), document.getElementById("nomidi")] : [document.getElementById("main")]).filter(Boolean);
  const seen = new Set();
  const nameOf = (e) => {
    const lab = e.closest("label");
    let s = (e.getAttribute("aria-label") || "").trim();
    if (!s && lab) { const sp = lab.querySelector(":scope > span:not(.hlp)"); s = (sp ? sp.textContent : lab.textContent).trim(); }
    if (!s) s = (e.textContent || "").trim();
    if (!s) s = (e.getAttribute("placeholder") || e.getAttribute("title") || "").trim();
    if (!s && e.tagName === "TD" || !s) { const td = e.closest("td"); const tr = e.closest("tr"); if (td && tr) { const i = [...tr.children].indexOf(td); const th = e.closest("table") && e.closest("table").querySelector("thead tr") && e.closest("table").querySelector("thead tr").children[i]; s = (tr.firstElementChild ? tr.firstElementChild.textContent.trim() : "") + " / " + (th ? th.textContent.replace(/\?/g, "").trim() : "col " + i); } }
    return s.replace(/\s+/g, " ").slice(0, 70);
  };
  const how = (e) => {
    if (e.closest("[data-help]")) return "hover help on the control";   // (helpOn: another way to give help, used by the Sounds tab's controls)
    const lb = e.closest("label"); if (lb && lb.querySelector(".hlp")) return "label ?";
    const nx = e.nextElementSibling; if (nx && nx.classList && nx.classList.contains("hlp")) return "own ?";
    const hg = e.closest(".hg"); if (hg && hg.querySelector(":scope .hlp")) return "group ?";
    const td = e.closest("td"), tb = td && td.closest("table");
    if (td && tb) { const i = [...td.parentElement.children].indexOf(td), th = tb.querySelector("thead tr") && tb.querySelector("thead tr").children[i]; if (th && th.querySelector(".hlp")) return "column ?"; }
    const tr = e.closest("tr"); if (tr && tr.querySelector(".hlp") && !(td && td.querySelector(".hlp") && false)) return "row ?";
    const sec = e.closest("summary"); if (sec && sec.querySelector(".hlp")) return "own ?";
    for (const x of except) if (e.matches(x.sel)) return "exception";
    return "";
  };
  for (const r of roots) for (const e of r.querySelectorAll(SEL)) {
    if (seen.has(e) || e.classList.contains("hlp") || e.closest("#lnp-help")) continue;
    seen.add(e);
    if (e.tagName === "INPUT" && e.type === "file" && e.closest("label.btn")) continue;    // (its label is the control)
    if (!vis(e) && !(e.tagName === "INPUT" && e.type === "file")) continue;
    out.push({ tag: e.tagName.toLowerCase() + (e.type && e.tagName === "INPUT" ? ":" + e.type : ""), name: nameOf(e), title: e.getAttribute("title") || e.closest("label") && e.closest("label").getAttribute("title") || "", how: how(e), where: e.closest("header.top") ? "top bar" : e.closest("#tabs") ? "tabs" : e.closest("footer") ? "footer" : e.closest("#msg") ? "message" : e.closest("section.card") && e.closest("section.card").querySelector("h2") ? e.closest("section.card").querySelector("h2").firstChild.textContent.trim().slice(0, 40) : "page" });
  }
  // column headers that carry a "?" and the "?" themselves count too
  const ths = [...document.querySelectorAll("#main th")].map((e) => ({ th: e.textContent.replace(/\?/g, "").trim() || "(empty)", hlp: !!e.querySelector(".hlp") }));
  const icons = [...document.querySelectorAll(".hlp")].filter((e) => e.getClientRects().length).map((e) => e.getAttribute("aria-label"));
  return { items: out, ths, icons };
}

(async () => {
  const b = await chromium.launch(), errs = [], inv = [];
  const MODPED = await import("file://" + path.resolve(__dirname, "../js/i18n-pedals.js"));
  const open = async (q, lang, vp) => {
    const ctx = await b.newContext({ locale: lang === "es" ? "es-CL" : "en-US", viewport: vp || { width: 1280, height: 900 }, acceptDownloads: true });
    await ctx.addInitScript((l) => { localStorage.setItem("lnp-ed-lang", l); const ins = new Map(), inp = { name: "Test keys", state: "connected", open: () => Promise.resolve(), addEventListener: (k, f) => ins.set(f, f), removeEventListener: (k, f) => ins.delete(f) }; navigator.requestMIDIAccess = () => Promise.resolve({ inputs: new Map([["k", inp]]), outputs: new Map(), addEventListener() {} }); }, lang || "en");
    const p = await ctx.newPage(); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
    p.on("console", (m) => { if (m.type() === "error" && !/Failed to (load resource|fetch)|status of 4/.test(m.text())) errs.push(m.text()); });
    await p.goto(B + "?" + q); await p.waitForTimeout(1300);
    return p;
  };
  const tab = async (p, k) => { await p.click(`#tabs button[data-tab="${k}"]`); await p.waitForTimeout(700); };
  const scan = async (p, label, { need = true, chrome = false } = {}) => {
    const r = await p.evaluate(collector, { except: EXCEPT, chrome });
    const bad = r.items.filter((x) => !x.how);
    for (const x of r.items) inv.push({ state: label, ...x });
    if (need && !process.env.INV_ONLY) t(bad.length === 0, `${label}: ${r.items.length} controls, ${r.icons.length} ? shown${bad.length ? " — WITHOUT HELP: " + bad.map((x) => `[${x.tag} ${x.name}]`).join(" ") : ""}`);
    return r;
  };

  const QS = ["demo&fw=2.0&engines=all", "demo&fw=1.4.1"];
  const langs = ["en", "es"];
  for (const lang of langs) for (const q of QS) {
    const fw = q.includes("1.4.1") ? "1.4.1" : "2.0", tag = `${lang} ${fw}`;
    const p = await open(q + (fw === "2.0" && lang === "en" ? "" : ""), lang);
    // (the demo's setlist object has no MIDI-channels block: write one into the simulated unit, as help.cjs does, and read again)
    await p.evaluate(() => { const o = globalThis.__lnpDemo.objs.get(40); o[3772] = 0x7E; o[3773] = 1; o[3774] = 0; o[3772 + 54] = 0; });
    await p.click("#bRead"); await p.waitForTimeout(1800);
    // ---- top bar, connected + footer
    await scan(p, `${tag} top bar, tabs, footer (connected)`, { chrome: true });
    // ---- Pedals & play
    await tab(p, "pedals"); await scan(p, `${tag} Pedals & play`);
    // ---- Grooves
    await tab(p, "grooves"); await scan(p, `${tag} Grooves`);
    await p.locator("#main .gr button.st:not([disabled])").first().click(); await p.waitForTimeout(300);
    await p.locator("#main section.card button", { hasText: /^(Clear|Limpiar)$/ }).first().click(); await p.waitForTimeout(400);
    await scan(p, `${tag} Grooves (just emptied: Undo)`);
    // ---- Patterns: list, edit one, record, MIDI import
    await tab(p, "patterns"); await scan(p, `${tag} Patterns (list + grid)`);
    const newBtn = p.locator("#main table.pats tbody tr button.small").first();
    if (await newBtn.count()) { await newBtn.click(); await p.waitForTimeout(400); await scan(p, `${tag} Patterns (another one picked)`); }
    await p.locator("#main .patbar button", { hasText: /Rec|Grab/ }).first().click().catch(() => {}); await p.waitForTimeout(400);
    await scan(p, `${tag} Patterns (step recording)`);
    await p.locator("#main .patrec button", { hasText: /Done|Listo/ }).first().click().catch(() => {}); await p.waitForTimeout(300);
    await p.locator('#main .patbar input[type="file"]').setInputFiles({ name: "t.mid", mimeType: "audio/midi", buffer: MID }); await p.waitForTimeout(700);
    await scan(p, `${tag} Patterns (MIDI import)`);
    // ---- Backup: before, after "take", after a full backup picked back
    await tab(p, "backup"); await scan(p, `${tag} Backup`);
    const take = p.locator("#main button.primary").first(); await take.click(); await p.waitForTimeout(1500);
    await scan(p, `${tag} Backup (taken to move)`);
    const dl = p.waitForEvent("download");
    await p.locator("#main button.primary", { hasText: /Back up|Respaldar/ }).click();
    const file = await (await dl).path(); await p.waitForTimeout(800);
    await p.locator('#main section.card input[type="file"]').last().setInputFiles(file); await p.waitForTimeout(700);
    await scan(p, `${tag} Backup (a backup opened to restore)`);
    // ---- Help tab
    await tab(p, "help"); await scan(p, `${tag} Help tab`);
    await p.context().close();
  }
  // SMK-37: the faders table
  for (const lang of langs) {
    const p = await open("demo&fw=2.0&board=1&engines=all", lang);
    await p.evaluate(() => { const o = globalThis.__lnpDemo.objs.get(40); o[3772] = 0x7E; o[3773] = 1; o[3774] = 0; o[3772 + 54] = 0; }); await p.click("#bRead"); await p.waitForTimeout(1800);
    await tab(p, "pedals"); await scan(p, `${lang} SMK-37 Pedals & play (faders)`);
    t(await p.locator("#main table.fad").count() === 1, `${lang} SMK-37: the faders table is there`);
    await p.context().close();
  }
  // not connected: the three Connect buttons, Open file...
  for (const lang of langs) {
    const p = await open("fw=2.0", lang);
    await scan(p, `${lang} not connected: top bar`, { chrome: true });
    for (const k of ["pedals", "grooves", "patterns", "backup", "help"]) { await tab(p, k); await scan(p, `${lang} not connected: ${k}`); }
    await p.context().close();
  }
  if (process.env.INV_ONLY) { writeInv(); await b.close(); return; }
  // 390 px phone: top bar and pedals tab keep their ? inside the screen
  {
    const p = await open("demo&fw=2.0", "en", { width: 390, height: 844 });
    t(await p.evaluate(() => document.documentElement.scrollWidth <= document.documentElement.clientWidth), "390 px: no sideways scroll (top bar)");
    await tab(p, "pedals");
    t(await p.evaluate(() => document.documentElement.scrollWidth <= document.documentElement.clientWidth), "390 px: no sideways scroll (Pedals)");
    await p.context().close();
  }

  // ---- behaviour on the desktop: hover shows the text; click pins; the texts differ from the names
  {
    const p = await open("demo&fw=2.0&engines=all", "en");
    await tab(p, "pedals");
    const q = p.locator('#main button.hlp[aria-label$=": QUANT"], #main button.hlp[aria-label*="QUANT"]').first();
    await q.hover(); await p.waitForTimeout(400);
    const txt = await p.evaluate(() => (document.getElementById("lnp-help") || {}).textContent || "");
    t(/bar/i.test(txt), "hover on QUANT: its help says what it does (" + txt.slice(0, 60) + "…)");
    await p.screenshot({ path: "/tmp/h-pedals.png" });
    await p.context().close();
  }
  // ---- texts
  {
    const mod = MODPED;
    const ks = (l) => Object.keys(mod.PED_STR[l]).filter((k) => k.startsWith("help.")).sort();
    t(JSON.stringify(ks("en")) === JSON.stringify(ks("es")), `help texts: the same ${ks("en").length} keys in EN and ES`);
    const long = ks("en").filter((k) => mod.PED_STR.en[k].length > 360 || mod.PED_STR.es[k].length > 400);
    t(!long.length, "help texts: short (a sentence or three)" + (long.length ? " — long: " + long.join(", ") : ""));
    const same = ks("en").filter((k) => mod.PED_STR.en[k] === mod.PED_STR.es[k] && mod.PED_STR.en[k].length > 40);
    t(!same.length, "help texts: ES is not a copy of EN" + (same.length ? ": " + same.join(", ") : ""));
    const bad = ks("es").filter((k) => /\b(po|cachai|weón|bacán|al tiro)\b|vosotros|\bvos\b/i.test(mod.PED_STR.es[k]));
    t(!bad.length, "ES texts: no chilenismos, tuteo");
  }
  // ---- native titles that only repeat the name
  {
    const p = await open("demo&fw=2.0&engines=all", "en");
    const rep = [];
    for (const k of ["pedals", "grooves", "patterns", "backup", "help"]) {
      await tab(p, k);
      rep.push(...await p.evaluate(() => [...document.querySelectorAll("#main [title], header.top [title], footer [title]")].filter((e) => !e.closest("#tabs")).map((e) => { const ti = e.getAttribute("title").trim().toLowerCase().replace(/[^a-z0-9]/g, ""), nm = ((e.getAttribute("aria-label") || e.textContent || "").trim().toLowerCase().replace(/[^a-z0-9]/g, "")); return ti && nm && (ti === nm || (nm.length > 2 && ti.length < nm.length + 6 && ti.includes(nm)) || ti.length < 3) ? e.tagName + ": " + e.getAttribute("title") : null; }).filter(Boolean)));
    }
    t(rep.length === 0, "no native title only repeats the name" + (rep.length ? ": " + rep.join(" | ") : ""));
    await p.context().close();
  }
  writeInv();
  assert.deepEqual(errs, []); console.log(`help-pedals ok (${n})`); await b.close();
  function writeInv() {
  if (process.env.INVENTORY) {
    const lines = ["INVENTORY of the controls: Pedals & play, Grooves, Patterns, Backup, Help, top bar, footer (Demo 2.0 / 1.4.1 / SMK-37 / not connected)", "state | where | control | name | how it is covered | native title", ""];
    const seen = new Set();
    for (const x of inv) { const k = [/top bar|tabs|footer/.test(x.where) ? "chrome" : x.state.replace(/^(en|es) /, ""), x.where, x.tag, x.name].join("|"); if (!x.state.startsWith("en") || seen.has(k)) continue; seen.add(k); lines.push([x.state, x.where, x.tag, x.name, x.how || "NO HELP", x.title].join(" | ")); }
    lines.push("", "HELP TEXT BY ID (id: EN / ES): the \"?\" on each control or group above (Backup, Patterns... see the 'how' column: own ? / label ? / column ? / row ? / group ?)", "");
    try { const m = MODPED.PED_STR; for (const k of Object.keys(m.en).filter((k) => k.startsWith("help.")).sort()) lines.push(k.slice(5) + "\n   EN: " + m.en[k] + "\n   ES: " + m.es[k]); } catch {}
    lines.push("", "QUESTIONS (no text invented: to confirm with Jim / the firmware):",
      "1. PART- / PART+ / PART#: the 2.0 and 1.4.1 manuals say = SONG- / SONG+ / set place 1-8. Units older than 1.1 had real parts: the text says \"same as SONG-\" for every non-2.0 unit. Is 1.0 still supported by the editor?",
      "2. STOP and ALL MUTE: the editor offers CC only (and OFF = 0); the manual says STOP may be a NOTE (use notes 1-63). Should the editor allow NOTE for STOP?",
      "3. QUANT: the editor lists NOW / 1 BAR / 2 BARS / 4 BARS as the manual; the 1.x label in the page still says \"parts and songs change on\" (1.x text kept).",
      "4. Pedal CC counted as a press: 2.0 manual says 64 or more; 1.4.1 manual says any value above 0. Both are in the texts (thCode / thCode$20); the editor cannot tell 1.2 or 1.3 units apart.",
      "5. Groove: the manual says the unit's USER groove can have 64 steps and 16 sounds; the editor edits 16 steps and 6 sounds. The text describes the editor's limits.",
      "6. Open set file: asks about the unit's pedal / remote maps only with a unit connected (code: source === device); the text says so.",
      "7. Faders (SMK-37): reset button text says bank A = levels and sends, bank B = FILTER, SPACE, DUST, PUNCH (manual); the editor's own factory table (fadFactory) puts LEVEL on tracks 1-3 / drums: to check against firmware.");
    fs.writeFileSync(process.env.INVENTORY, lines.join("\n") + "\n");
  }
  }
})().catch((e) => { console.error(e); process.exit(1); });
