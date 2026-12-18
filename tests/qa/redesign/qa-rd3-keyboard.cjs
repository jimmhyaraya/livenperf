// SPDX-License-Identifier: GPL-3.0-only
// QA redesign stage 3/4: the on-screen keyboard (folded "▸ KEYBOARD" in the Sounds tab and at the end of the sound view).
// Plays only when it should: the 2.0 emulator through the bridge (/emu-v5e/) counts the notes it receives.
//  - folded and never opened: computer keys send nothing; opened: a key / computer A plays; folded again: nothing
//  - other tabs (Backup, Patterns, Set, Device): S sends nothing, X does not move the piano's octave (RD-1)
//  - the hint "the emulator has to be open" while the emulator is connected (RD-4); octave label (RD-20); ES/EN (RD-19)
//  - demo (?demo&fw=2.0): what a key does (RD-2)
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd3-keyboard.cjs
const R = require("./qa-rd-lib.cjs");
const { check, info } = R;
const kbBtn = (p) => p.locator("button.kbtn").first();
const help = (p) => p.evaluate(() => (document.querySelector(".play .pkh") || {}).textContent || "");
const hintShown = (p) => p.evaluate(() => { const h = document.querySelector(".play .phint"); return !!h && !h.hidden; });
async function press(p, emu, key) { await R.emuSpy(emu); await p.locator("body").click({ position: { x: 3, y: 300 } }).catch(() => {}); await p.keyboard.press(key); await p.waitForTimeout(350); return R.emuGot(emu); }
(async () => {
  // ---- demo
  {
    const p = await R.open({ width: 1280, height: 900 });
    await R.tab(p, "sounds", 2500);
    check(await p.locator(".play").count() === 0 && /KEYBOARD/.test(await kbBtn(p).textContent()), "Sounds tab: the keyboard starts folded (▸ KEYBOARD)");
    await kbBtn(p).click(); await p.waitForTimeout(500);
    check(await p.locator(".play .pkey").count() === 25, "opened: 25 keys", "", await p.locator(".play .pkey").count());
    await p.locator(".play .pkey:not(.blk)").nth(2).click(); await p.waitForTimeout(400);
    info("demo, after a key: help says \"" + await help(p) + "\"");
    check(!(await hintShown(p)), "RD-2 demo connected: a key plays on the demo (or the panel does not ask to open the emulator)", "RD-2", await help(p));
    const oct = await p.locator(".play .poct").textContent(), low = await p.evaluate(() => +document.querySelector(".play .pkey").dataset.n);
    info(`octave label "${oct}", lowest note ${low}`);
    check(/C3/.test(oct.split("-")[0]), "RD-20 the octave label starts at C3 (brief 'C3 TO C6'; play.js 'C3 = note 48')", "RD-20", { oct, low });
    await R.shot(p, "rd3-kb-demo-1280.png");
    // RD-19 language
    await p.click("#bLang"); await p.waitForTimeout(800); await R.tab(p, "sounds", 1500);
    const es = await p.evaluate(() => ({ btn: document.querySelector("button.kbtn").textContent, help: (document.querySelector(".play .pkh") || {}).textContent, vel: (document.querySelector(".play .vclab") || {}).textContent, open: [...document.querySelectorAll(".play .phint button")].map((b) => b.textContent) }));
    info("after ES: " + JSON.stringify(es));
    check(/TECLADO/.test(es.btn), "ES: the fold button says TECLADO");
    check(!es.help || (/Teclas/.test(es.help) && /Velocidad/.test(es.vel)), "RD-19 ES: the open panel follows the language (help, Velocity)", "RD-19", es);
    await R.close();
  }
  // ---- 2.0 emulator
  {
    const { p, emu } = await R.withEmu("/emu-v5e/");
    await R.tab(p, "sounds", 4000);
    let got = await press(p, emu, "a");
    check(got.length === 0, "folded, never opened: computer A sends nothing", "", got);
    await kbBtn(p).click(); await p.waitForTimeout(500);
    check(!(await hintShown(p)), "RD-4 emulator connected: the panel does not ask to open the emulator", "RD-4", await help(p));
    await R.emuSpy(emu);
    await p.locator(".play .pkey:not(.blk)").first().click(); await p.waitForTimeout(400);
    got = await R.emuGot(emu);
    check(got.length === 2 && got[0][0] === 0x90 && got[1][0] === 0x80, "a piano key: note on + off reach the emulator", "", got);
    got = await press(p, emu, "a");
    check(got.length === 2, "opened: computer A plays", "", got);
    await R.shot(p, "rd3-kb-emu-open.png");
    await kbBtn(p).click(); await p.waitForTimeout(400);
    got = await press(p, emu, "a");
    check(got.length === 0, "folded again (no piano on screen): computer A sends nothing", "RD-1", got);
    for (const t of ["backup", "patterns", "set", "device"]) {
      await R.tab(p, t, 1200);
      got = await press(p, emu, "s");
      check(got.length === 0, `${t} tab (no piano on screen): S sends no note`, "RD-1", got);
    }
    await R.tab(p, "backup", 600); await p.keyboard.press("x"); await p.keyboard.press("x");
    await R.tab(p, "sounds", 2500); await kbBtn(p).click(); await p.waitForTimeout(400);
    const oct = await p.locator(".play .poct").textContent();
    check(/^C2/.test(oct.trim()), "X twice on the Backup tab does not move the piano's octave", "RD-1", oct);
    // in the sound view (a factory song place -> needs a USER copy; the emulator has no USER sounds: use the card's Edit if any)
    await R.close();
  }
  R.done("qa-rd3-keyboard");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd3-keyboard"); });
