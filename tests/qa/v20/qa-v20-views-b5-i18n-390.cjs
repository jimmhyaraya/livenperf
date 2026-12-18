// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0, case B5: the new 2.0 screens complete in ES and EN (no raw keys, no English left in Spanish, ES text differs
// from EN) and usable at 390 px (no page-wide overflow, nothing cut past the right edge; a table may scroll inside its box).
// Screens: song view Sounds card (+ picker, Sounds…, Copy to songs…), Drums card, Sounds tab To song panel, Pedals (STOP),
// Device (GLO MIDI, remote map), Help 2.0.
// Run: NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-views-b5-i18n-390.cjs
const L = require("./qa-v20-views-lib.cjs");
const { check, info } = L;
const RAW = /\b(v5[A-Z]\w+|tipV5\w+|uTo[A-Z]\w*|tipImportSong5|\w+\$20)\b/;
// English words that must not be left in a Spanish screen (unit labels such as MODE PAT, LAYER, STOP, SOUNDS, KIT are the unit's)
const EN = /\b(the|and|sound|sounds|song|songs|drums|level|place|empty|add|copy|replace|remove|edit|hear|import|groove|none|own|first|put it|close|move up|move down|change this|use|with|plays|keeps)\b/;
const UNIT = /^(MODE PAT|LAYER|STOP|SOUNDS|SOUND[-+]|DRUMS|KIT|SND[-+]|MUTE|PUNCH|END|DROP|LATCH|TAP|SONG[-+]|PART[-+#]|FACTORY|USER.*|E\d+ PRESET \d+|U\d+.*|P\d\d|ROCK.*|POP|FUNK|DISCO|HOUSE|HIPHOP|BREAK|DEMBOW|REGGAE|CUMBIA|BOSSA|SAMBA|SHUFL|JAZZ|WALTZ|PERC|TOMS|CLICK|BALAD|HALF|6\/8|—.*|\d.*)$/;

async function screens(p) {      // name -> async () => opens it; returns the selector to read
  return [
    ["song view: Sounds + Drums", async () => { await L.tab(p, "set"); return "#song"; }],
    ["song view: + Add sound (picker)", async () => { await L.tab(p, "set"); await p.click("#bAdd5"); await p.waitForTimeout(900); return "#song"; }],
    ["song view: Copy to songs…", async () => { await L.tab(p, "set"); await p.locator("#sounds h2 button").nth(2).click(); await p.waitForTimeout(400); return "#song"; }],
    ["Sounds tab: To song panel", async () => { await L.tab(p, "sounds", 1500); await p.locator("#sb tr button", { hasText: /^(To song|A canción|A la canción)$/ }).first().click().catch(() => {}); await p.waitForTimeout(400); return "main"; }],
    ["Pedals & play", async () => { await L.tab(p, "pedals", 1000); return "main"; }],
    ["Device", async () => { await L.tab(p, "device", 1800); return "main"; }],
    ["Help", async () => { await L.tab(p, "help", 1000); await p.evaluate(() => document.querySelectorAll("details").forEach((d) => { d.open = true; })); return "main"; }],
  ];
}

(async () => {
  const txt = {};
  for (const lang of ["en", "es"]) {
    const p = await L.open("2.0", { lang });
    txt[lang] = {};
    for (const [nm, go] of await screens(p)) {
      const sel = await go();
      const a = await L.pageText(p, sel);
      txt[lang][nm] = a;
      const raw = a.filter((s) => RAW.test(s));
      check(raw.length === 0, `B5 ${lang.toUpperCase()} ${nm}: no raw text keys`, "QW-V20-V11", raw.slice(0, 4).join(" || "));
      if (lang === "es") {
        const left = [...new Set(a.filter((s) => !UNIT.test(s.trim()) && EN.test(s) && !/[áéíóúñ¿¡]/i.test(s) && !/\b(la|el|los|las|de|del|que|con|una?|y|en|para|por)\b/i.test(s)))];
        check(left.length === 0, `B5 ES ${nm}: no English left`, "QW-V20-V11", left.slice(0, 6).join(" || ") + (left.length > 6 ? ` (+${left.length - 6})` : ""));
        left.forEach((x) => info("EN in ES: " + x.slice(0, 120)));
      }
      // the screen is reopened fresh for the next one
      await p.goto(p.url()); await p.waitForTimeout(2000);
    }
    await p.context().close();
  }
  // ES differs from EN on the 2.0 song view's own texts (headers, buttons, notes)
  const enS = new Set(txt.en["song view: Sounds + Drums"]), same = txt.es["song view: Sounds + Drums"].filter((s) => enS.has(s) && s.length > 12 && !UNIT.test(s));
  check(same.length === 0, "B5 song view: every long text is translated (ES != EN)", "QW-V20-V11", same.slice(0, 5).join(" || "));

  // ---- 390 px
  for (const lang of ["en", "es"]) {
    const p = await L.open("2.0", { lang, width: 390, height: 844 });
    for (const [nm, go] of await screens(p)) {
      await go();
      const o = await L.overflow(p);
      check(o.doc <= 1 && o.nbad === 0, `B5 390px ${lang.toUpperCase()} ${nm}: no overflow (page ${o.doc}px, ${o.nbad} element(s) past the edge)`, "QW-V20-V12", o.bad.join(" ; "));
      if ((o.doc > 1 || o.nbad) && lang === "es") await L.shot(p, `v20-b5-390-${nm.replace(/[^a-z0-9]+/gi, "-").toLowerCase()}.png`, false);
      // the 2.0 table: its row buttons reachable (inside the scroll box)
      await p.goto(p.url()); await p.waitForTimeout(2000);
    }
    if (lang === "es") {
      await L.tab(p, "set");
      const box = await p.evaluate(() => { const w = document.querySelector("#sounds .tablewrap"), t = w && w.querySelector("table"); return w ? { box: Math.round(w.getBoundingClientRect().width), table: Math.round(t.getBoundingClientRect().width), scroll: getComputedStyle(w).overflowX } : null; });
      info("390 ES: Sounds table " + JSON.stringify(box));
      check(box && (box.table <= box.box + 1 || box.scroll === "auto"), "390px: the 2.0 sounds table scrolls inside its box", "QW-V20-V12", box);
      const act = await p.evaluate(() => { const b = document.querySelector("#sounds table.s5 tbody tr button.danger"); const r = b.getBoundingClientRect(); return { x: Math.round(r.left), w: innerWidth }; });
      check(act.x < act.w, "390px: a sound's buttons (Hear / Edit / Replace / ✕) are on screen without scrolling the table sideways", "QW-V20-V12", `✕ at x=${act.x}, screen ${act.w}`);
      const brk = await p.evaluate(() => [...document.querySelectorAll("#sounds table.s5 tbody td:nth-child(2) b")].map((b) => { const r = document.createRange(); r.selectNodeContents(b); const lines = new Set([...r.getClientRects()].map((x) => Math.round(x.top))).size; return { t: b.textContent, lines, words: b.textContent.split(/\s+/).length }; }).filter((x) => x.lines > x.words));
      check(brk.length === 0, "390px: sound names wrap between words, not inside a word", "QW-V20-V12", brk.map((x) => `${x.t}: ${x.lines} lines`).join(", "));
      const foot = (await L.pageText(p, "footer")).join(" ");
      check(!/\bEmulator\b/.test(foot), "ES footer translated", "QW-V20-V11", foot);
      await p.locator("#song").scrollIntoViewIfNeeded();
      await p.evaluate(() => document.querySelector("#sounds").scrollIntoView());
      await L.shot(p, "v20-b5-390-cancion-es.png", false);
      await p.evaluate(() => document.querySelector("#drums5").scrollIntoView());
      await L.shot(p, "v20-b5-390-bateria-es.png", false);
    }
    check(p.errs.length === 0, `390 ${lang}: no page errors`, "", p.errs.join(" | "));
    await p.context().close();
  }
  await L.close();
  L.done("qa-v20-views-b5-i18n-390");
})().catch((e) => { console.error(e); process.exit(2); });
