// SPDX-License-Identifier: GPL-3.0-only
// QA: the language switch (ES / EN) and a 390 px wide screen, on the Set, Pedals, Grooves, Backup and Help tabs, the
// header and the messages: the button switches every text and tip, the last message is said again in the new
// language, the choice survives a reload, no "{placeholder}" left, no words of the other language, the questions
// (Erase, Restore) in the page's language and naming the connected unit, nothing wider than a 390 px phone.
// Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-set-i18n.cjs
const L = require("./qa-set-lib.cjs");
const { check, fs } = L;
const TABS = ["set", "pedals", "grooves", "backup", "help"];
// words that give the other language away (whole words, case-sensitive where it matters)
const EN_WORDS = /\b(the|and|song|songs|Send|Read|empty|Add to set|New song|Erase|Remove|Steps|Clear|Backup|Restore|Choose|Connected|changes?)\b/;
const ES_WORDS = /\b(el|la|los|las|canción|canciones|Enviar|Leer|vacío|Agregar|Borrar|Pasos|Limpiar|Respaldo|Restaurar|Elegir|Conectado|cambios?)\b/;
const UNIT_WORDS = /^(SONG[-+]|PART[-+#]|SND[-+]|TAP|LATCH|MUTE|PUNCH|END|DROP|PLAY|QUANT|COUNT IN|NOW|\d BARS?|STEREO|MONO|OFF|ON|CC|NOTE|KICK.*|SNARE.*|HAT|OPEN HAT|PEDAL|RIM|CLAP|LOW TOM|HI TOM|CRASH|RIDE|SHAKER|CONGA|COWBELL|BPM|Swing|GROOVE \d|SETLIST)$/;
async function visibleText(p) {
  return p.evaluate(() => {
    const out = [];
    const w = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT);
    for (let n = w.nextNode(); n; n = w.nextNode()) {
      const e = n.parentElement; if (!e || !e.offsetParent && e.tagName !== "BODY") continue;
      if (e.closest("option, .nm, .ver, footer, .meta, #lists .n")) continue;
      const t = n.textContent.trim(); if (t) out.push(t);
    }
    for (const e of document.querySelectorAll("[title]")) if (e.offsetParent && e.title.trim()) out.push("tip: " + e.title.trim());
    return out;
  });
}
const otherLang = (lines, lang) => lines.filter((t) => !UNIT_WORDS.test(t.replace(/^tip: /, "")) && (lang === "es" ? EN_WORDS : ES_WORDS).test(t.replace(/LIVEnPERF|SHOW|USER|SAVE|HOME|GLO|EDIT|MIDI|USB|SysEx|FM-1|SMK-37/g, "")));

// 0.31.0: the help popup replaces the title (help.js takes it away and sets aria-description)
const tipOf = async (p, sel) => {   // the title, else the control's aria-description, else the text of the "?" right after it
  const t = (await p.getAttribute(sel, "title")) || (await p.getAttribute(sel, "aria-description"));
  if (t) return t;
  const q = p.locator(`${sel} + button.hlp`); if (!(await q.count())) return "";
  await q.click(); await p.waitForTimeout(150);
  const x = (await p.textContent("#lnp-help")) || ""; await q.click(); await p.waitForTimeout(100); return x;
};
(async () => {
  const b = await L.launch();
  // ------------------------------------------------------------ the switch
  {
    const { p, errs, dlg } = await L.editor(b, "/editor/?demo&fw=1.4.1", { wait: 1800, lang: "en" });
    check(await p.textContent("#bLang") === "ES", "EN page: the switch offers ES");
    const m1 = await L.msg(p);
    await p.click("#bLang"); await p.waitForTimeout(200);
    check(await p.textContent("#bLang") === "EN" && await p.getAttribute("html", "lang") === "es", "click: Spanish, html lang es");
    const m2 = await L.msg(p);
    check(m1 !== m2 && /^Leído: 16 canciones, 16 en el set/.test(m2), "the last message said again in Spanish", m2);
    check(/^Enviar( al FM-1)?$/.test(await p.textContent("#bSend")) && /* (f98e4e7: shorter ES header labels, "Enviar") */ /Escribe|escribe|Enviar|cambios|envía|Envía/.test(await tipOf(p, "#bSend")), "header button and its tip in Spanish", await tipOf(p, "#bSend"));
    await p.reload(); await p.waitForTimeout(1800);
    check(await p.textContent("#bLang") === "EN", "the choice survives a reload");
    // the questions in Spanish
    await p.click(`#lists section:nth-child(2) ul.list li:nth-child(1) .nm`);   // (redesign: the selected row's "+ Add to set" button sits in its middle in ES: take the row by its name)
    dlg.next = false; await p.click("#song h2 button.danger"); await p.waitForTimeout(200);
    const q = (dlg.log.at(-1) || {}).msg || "";
    check(/^¿Borrar/.test(q) && /CONVERSION/.test(q), "Erase's question in Spanish, with the song's name", q);
    await L.tab(p, "backup");
    const [dl] = await Promise.all([p.waitForEvent("download"), p.click("main section:nth-of-type(2) button.primary")]);
    const f = L.tmpFile("x.json", ""); await dl.saveAs(f);
    await p.setInputFiles("main section:nth-of-type(3) input[type=file]", f); await p.waitForTimeout(400);
    await p.click("main section:nth-of-type(3) .restore button.primary"); await p.waitForTimeout(300);
    const rq = (dlg.log.at(-1) || {}).msg || "";
    check(/^¿Reemplazar en el FM-1: /.test(rq) && !EN_WORDS.test(rq.replace(/FM6|SYN|USER|LIBRARY|SHOW/g, "")), "Restore's question in Spanish", rq);
    // switch while a confirm-free message is up, again and again: no error, no mixed text
    for (let i = 0; i < 6; i++) { await p.click("#bLang"); await p.waitForTimeout(50); }
    check(await p.textContent("#bLang") === "EN" && errs.length === 0, "6 quick switches: back to Spanish, no errors", errs.join(" | "));
    await p.context().close();
  }
  // SMK-37: the words name the SMK-37, not the FM-1
  {
    const { p, dlg } = await L.editor(b, "/editor/?demo&fw=1.4.1&board=1", { wait: 1800, lang: "en" });
    const head = await p.$eval("header", (h) => h.innerText);
    check(!/FM-1/.test(head), "SMK-37 header: no FM-1", head.replace(/\n/g, " / "));
    const all = [];
    for (const t of TABS) { await L.tab(p, t); all.push(...(await visibleText(p)).filter((x) => /FM-1/.test(x) && !/an FM-1 and an SMK-37|un FM-1 y un SMK-37|FM-1 or|FM-1 o /.test(x)).map((x) => `${t}: ${x.slice(0, 90)}`)); }
    check(all.length === 0, "SMK-37: no text says FM-1 where it means this unit", all.slice(0, 6).join(" || "));
    await L.tab(p, "backup");
    const [dl] = await Promise.all([p.waitForEvent("download"), p.click("main section:nth-of-type(2) button.primary")]);
    const f = L.tmpFile("y.json", ""); await dl.saveAs(f);
    await p.setInputFiles("main section:nth-of-type(3) input[type=file]", f); await p.waitForTimeout(400);
    dlg.next = false; await p.click("main section:nth-of-type(3) .restore button.primary"); await p.waitForTimeout(300);
    const rq = (dlg.log.at(-1) || {}).msg || "";
    check(/SMK-37/.test(rq) && !/FM-1/.test(rq), "SMK-37: Restore's question names the SMK-37", rq);
    await p.context().close();
  }
  // ------------------------------------------------------------ texts per tab and language, wide and at 390 px
  for (const lang of ["en", "es"]) for (const width of [1280, 390]) {
    const { p, errs } = await L.editor(b, "/editor/?demo&fw=1.4.1", { wait: 1800, lang, viewport: { width, height: 844 } });
    for (const t of TABS) {
      await L.tab(p, t); await p.waitForTimeout(150);
      const lines = await visibleText(p);
      const ph = lines.filter((x) => /\{[a-z]+\}/i.test(x));
      check(ph.length === 0, `[${lang} ${width}] ${t}: no {placeholder} left`, ph.slice(0, 3).join(" | "));
      if (width === 1280) {
        const bad = otherLang(lines, lang);
        check(bad.length === 0, `[${lang}] ${t}: no ${lang === "es" ? "English" : "Spanish"} words`, bad.slice(0, 5).map((x) => x.slice(0, 80)).join(" || "));
      } else {
        const over = await p.evaluate((W) => {
          const out = [];
          const sw = document.documentElement.scrollWidth;
          for (const e of document.querySelectorAll("body *")) {
            if (!e.offsetParent) continue;
            const r = e.getBoundingClientRect();
            if (r.width && r.right > W + 1) {
              let s = e.parentElement, clipped = false;
              for (; s && s !== document.body; s = s.parentElement) { const o = getComputedStyle(s).overflowX; if (o === "auto" || o === "scroll" || o === "hidden") { clipped = true; break; } }
              if (!clipped) out.push(`${e.tagName.toLowerCase()}${e.id ? "#" + e.id : ""}.${[...e.classList].join(".")} "${(e.textContent || "").trim().slice(0, 30)}" right=${Math.round(r.right)}`);
            }
          }
          return { sw, out };
        }, width);
        check(over.sw <= width && over.out.length === 0, `QW-S4 [${lang} 390px] ${t}: nothing wider than the screen (page ${over.sw} px)`, over.out.slice(0, 4).join(" || "));
        await L.shot(p, `qa-set-390-${lang}-${t}.png`);
      }
    }
    check(errs.length === 0, `[${lang} ${width}] no errors`, errs.join(" | "));
    await p.context().close();
  }
  // the counts' words: 1 song
  {
    const { p } = await L.editor(b, "/editor/?demo&fw=1.4.1", { wait: 1800, lang: "en" });
    await p.evaluate(async () => {   // (the demo unit with a single song)
      const F = await import("./js/format.js"); const d = globalThis.__lnpDemo.objs;
      const L4 = F.SONG_LAY[4]; const songs = F.decodeBank(d.get(41), 0, L4); for (const s of songs.slice(1)) s.used = false;
      d.set(41, F.encodeBank(songs, L4)); d.set(42, new Uint8Array(L4.bank));
      const so = F.decodeSetobj(d.get(40)); so.set.slot = [0]; d.set(40, F.encodeSetobj(so));
    });
    await p.click("#bRead"); await p.waitForTimeout(1500);
    const m = await L.msg(p);
    check(!/\b1 songs\b/.test(m), "QW-S7 one song: not \"1 songs\"", m);
    await p.click("#bLang"); await p.waitForTimeout(100);
    const m2 = await L.msg(p);
    check(!/\b1 canciones\b/.test(m2), "QW-S7 one song: not \"1 canciones\"", m2);
    await p.context().close();
  }
  await b.close();
  L.done("qa-set-i18n");
})().catch((e) => { console.error(e); process.exit(1); });
