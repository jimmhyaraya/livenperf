// SPDX-License-Identifier: GPL-3.0-only
// QA redesign: the PLAY panel (on-screen piano + computer keys, js/play.js wired in e593794).
//  A. demo FM-1 2.0: does a key reach anything, does the panel say the truth while connected
//  B. "Sound in this page": the small emulator frame, which emulator it is, notes reach it after its Power on
//  C. editor + the 2.0 emulator (/emu-v5e/, the Emulator button): notes reach the emulator, the hint goes away while
//     connected, the computer keys play only where the panel is (not in Backup / Patterns / Set without the panel)
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd-play.cjs
const R = require("./qa-rd-lib.cjs");
const { check, info } = R;
const hintShown = (p) => p.evaluate(() => { const h = document.querySelector(".play .phint"); return !!h && !h.hidden; });
const stat = (p) => p.evaluate(() => (document.querySelector(".play .pstat") || {}).textContent || "");
(async () => {
  // ---------- A: demo
  {
    const p = await R.open({ width: 1280, height: 900 });
    await R.tab(p, "sounds", 2500);
    check(await p.locator(".play .pkey").count() === 25, "Sounds tab: the piano has 2 octaves + C (25 keys)", "", await p.locator(".play .pkey").count());
    const sent = await p.evaluate(() => { window.__rdSent = []; const d = globalThis.__lnpDemo; return !!d; });
    await p.locator(".play .pkey:not(.blk)").nth(2).click(); await p.waitForTimeout(500);
    const conn = await p.evaluate(() => document.querySelector("header").innerText);
    info("header: " + conn.replace(/\s+/g, " ").slice(0, 60) + " / panel says: " + await stat(p));
    check(!(await hintShown(p)), "demo connected: a key plays (or the panel does not ask to connect what is already connected)", "RD-2", await stat(p));
    // the octave label vs the notes
    const oct = await p.locator(".play .poct").textContent();
    const low = await p.evaluate(() => +document.querySelector(".play .pkey").dataset.n);
    info(`octave label "${oct}", lowest key note ${low}`);
    await R.shot(p, "rd-play-demo.png");
    // B: the frame
    await p.locator(".play button", { hasText: /Sound in this page/ }).click(); await p.waitForTimeout(3500);
    const src = await p.evaluate(() => (document.querySelector(".play iframe") || {}).src || "");
    check(!!src, "Sound in this page: an emulator frame appears", "", src);
    check(!/\/emu\/(\?|$)/.test(src) || false, "Sound in this page: the frame is the 2.0 emulator of the connected 2.0 unit (not /emu/ = 1.4.2)", "RD-3", src);
    const fr = p.frames().find((f) => /\/emu/.test(f.url()));
    if (fr) {
      await R.emuSpy(fr);
      await fr.click("#go"); await p.waitForTimeout(6000);
      await p.locator(".play .pkey:not(.blk)").nth(4).click(); await p.waitForTimeout(400);
      const got = await R.emuGot(fr);
      check(got.some((m) => m[0] === 0x90) && got.some((m) => m[0] === 0x80), "after its Power on the frame gets note on + note off", "", got);
      check(!(await hintShown(p)), "after Power on the hint goes away");
    }
    await R.close();
  }
  // ---------- C: the 2.0 emulator
  {
    const { p, emu } = await R.withEmu("/emu-v5e/");
    await R.emuSpy(emu);
    await R.tab(p, "sounds", 4000);
    check(!(await hintShown(p)), "emulator connected: the panel does not say 'the emulator has to be open'", "RD-4", await stat(p));
    await p.locator(".play .pkey:not(.blk)").first().click(); await p.waitForTimeout(400);
    let got = await R.emuGot(emu);
    check(got.length === 2 && got[0][0] === 0x90 && got[1][0] === 0x80, "a piano key: note on + note off reach the emulator", "", got);
    await p.locator("body").click({ position: { x: 3, y: 3 } });
    await R.emuSpy(emu); await p.keyboard.press("a"); await p.waitForTimeout(300);
    got = await R.emuGot(emu);
    check(got.length === 2, "computer key A on the Sounds tab plays a note", "", got);
    await R.shot(p, "rd-play-emu.png");
    for (const t of ["backup", "patterns", "set", "device"]) {
      await R.tab(p, t, 1200);
      const panel = await p.locator(".play").count();
      await R.emuSpy(emu); await p.locator("body").click({ position: { x: 3, y: 3 } }).catch(() => {});
      await p.keyboard.press("s"); await p.waitForTimeout(300);
      got = await R.emuGot(emu);
      check(panel > 0 || got.length === 0, `${t} tab (no piano on screen): the key S sends no note to the unit`, "RD-1", { panel, got });
    }
    // Z / X change the octave even where there is no panel
    await R.tab(p, "backup", 600); await p.keyboard.press("x"); await p.keyboard.press("x");
    await R.tab(p, "sounds", 2500);
    const oct = await p.locator(".play .poct").textContent();
    check(/C2/.test(oct), "X pressed twice on the Backup tab does not move the Sounds piano's octave", "RD-1", oct);
    await R.close();
  }
  R.done("qa-rd-play");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd-play"); });
