// SPDX-License-Identifier: GPL-3.0-only
// QA: the Pedals & play and Grooves tabs against the demo unit (FM-1 and SMK-37): every control changes what it says,
// the change count, the duplicate-code warning, number clamps, Send -> what the demo unit holds, Read -> the same
// screen. Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-set-pedals-grooves.cjs
const L = require("./qa-set-lib.cjs");
const { check } = L;
const pedRow = (p, i) => p.locator(`main section:first-of-type table.ped tbody tr:nth-child(${i + 1})`);
const pedView = (p) => p.$$eval("main section:first-of-type table.ped tbody tr", (rs) => rs.map((r) => {
  const s = r.querySelector("select").value, n = r.querySelector("input");
  return s + (n ? ":" + n.value : "") + (r.classList.contains("dup") ? "!" : "");
}));
const codeOf = (v) => { const [k, n] = v.replace("!", "").split(":"); return k === "off" ? 0x80 : k === "cc" ? +n : 0x80 + +n; };
const grooveView = (p, g) => p.$$eval(`main section:nth-of-type(${g + 1}) .gr button:not(.hlp)`, (bs) => bs.map((x) => x.className.match(/v(\d)/)[1] + (x.disabled ? "x" : "")).join(""));

(async () => {
  const b = await L.launch();
  for (const url of ["/editor/?demo&fw=1.4.1", "/editor/?demo&fw=1.4.1&board=1", "/editor/?demo&fw=0.9"]) {
    const tag = url.includes("board=1") ? "[SMK demo]" : url.includes("fw") ? "[FM-1 1.4.1 demo]" : "[FM-1 demo]";
    const { p, errs } = await L.editor(b, url, { wait: 1800 });
    await L.tab(p, "pedals");
    const ped0 = (await L.demoState(p)).ped;   // (b95e001: the decoded map has 15 entries, 14 STOP ext[7] and 15 MUTE ext[5] are 2.0's; a 1.4.x screen shows 13)
    let v = await pedView(p);
    check(v.length === 13, `${tag} 13 pedal actions`, v.length);
    // SONG- to NOTE (60), SONG+ off, PART- CC 200 -> 127, PART+ = TAP's code (dup)
    await pedRow(p, 0).locator("select").selectOption("note"); await p.waitForTimeout(100);
    await pedRow(p, 1).locator("select").selectOption("off"); await p.waitForTimeout(100);
    await pedRow(p, 2).locator("input").fill("200"); await pedRow(p, 2).locator("input").press("Tab"); await p.waitForTimeout(100);
    await pedRow(p, 3).locator("input").fill("24"); await pedRow(p, 3).locator("input").press("Tab"); await p.waitForTimeout(100);
    await pedRow(p, 5).locator("select").selectOption("note"); await pedRow(p, 5).locator("input").fill("0"); await pedRow(p, 5).locator("input").press("Tab"); await p.waitForTimeout(100);
    v = await pedView(p);
    check(v[0] === "note:60" && v[1] === "off" && v[2] === "cc:127", `${tag} NOTE 60 / OFF / CC 200 clamped to 127`, v.slice(0, 3).join(" "));
    check(v[5] === "note:1", `${tag} NOTE 0 -> 1 (NOTE 0 is OFF's code)`, v[5]);
    check(v[3] === "cc:24!" && v[4] === "cc:24!" && v.filter((x) => x.endsWith("!")).length === 2, `${tag} duplicate CC 24 marked on both rows only`, v.join(" "));
    const banner = await p.$eval("main section:first-of-type", (s) => (s.querySelector("p.banner.err") || {}).textContent || "");
    check(/CC 24/.test(banner), `${tag} duplicate banner names CC 24`, banner);
    let s = await L.sendLabel(p);
    check(s.text === "Send 1 change(s)", `${tag} pedal map counts as 1 change`, s.text);
    // play: quantize 2 BARS, count-in ON, output MONO
    const play = p.locator("main section:last-of-type select");
    await play.nth(0).selectOption("2"); await play.nth(1).selectOption("1"); await play.nth(2).selectOption("1");
    s = await L.sendLabel(p);
    check(s.text === "Send 1 change(s)", `${tag} pedals + play still 1 change (as the count says)`, s.text);
    // SMK: fader A1 -> FILTER, B1 reset
    let fadBefore = null;
    if (tag.includes("SMK")) {
      const fad = p.locator("main table.fad tbody tr");
      check(await fad.count() === 8, `${tag} 8 fader rows A1..B4`);
      await fad.nth(0).locator("td:nth-child(2) select").selectOption("2"); await p.waitForTimeout(100);
      const resetBtn = fad.nth(0).locator("button:not(.hlp)");
      check(await resetBtn.count() === 1, `${tag} a changed fader shows its Reset`);
      fadBefore = await p.$$eval("main table.fad tbody tr td:nth-child(2) select", (xs) => xs.map((x) => +x.value));
      check(fadBefore[0] === 2, `${tag} A1 -> FILTER`, fadBefore.join(","));
    } else check(await p.locator("main table.fad").count() === 0, `${tag} no faders card on an FM-1`);
    // Send, then what the demo unit holds
    await p.click("#bSend"); await p.waitForTimeout(1500);
    check(/^Sent: 1 change/.test(await L.msg(p)), `${tag} sent`, await L.msg(p));
    let st = await L.demoState(p);
    const want = (await pedView(p)).map(codeOf);
    check(JSON.stringify(st.ped.slice(0, want.length)) === JSON.stringify(want), `${tag} the unit's pedal map = the screen (the 13 1.4.x actions)`, JSON.stringify(st.ped) + " vs " + JSON.stringify(want));
    check(JSON.stringify(st.ped.slice(want.length)) === JSON.stringify(ped0.slice(want.length)), `${tag} the 2.0-only entries (STOP ext[7], MUTE ext[5]) not changed by a 1.4.x Send`, JSON.stringify(ped0.slice(want.length)) + " -> " + JSON.stringify(st.ped.slice(want.length)));
    check(st.quant === 2 && st.countIn === 1 && st.mono === 1, `${tag} the unit's quantize / count-in / output`, `${st.quant} ${st.countIn} ${st.mono}`);
    if (fadBefore) {
      const fu = await p.evaluate(async () => { const F = await import("./js/format.js"); return F.decodeSetobj(globalThis.__lnpDemo.objs.get(40)).fad.map((f) => f.dest); });
      check(fu[0] === 2 && JSON.stringify(fu) === JSON.stringify(fadBefore), `${tag} the unit's faders = the screen`, fu.join(","));
    }
    await p.click("#bRead"); await p.waitForTimeout(1500);
    const v2 = await pedView(p);
    check(JSON.stringify(v2) === JSON.stringify(await pedView(p)) && v2.map(codeOf).join() === want.join(), `${tag} read back: the same pedal map`, v2.join(" "));
    check((await L.sendLabel(p)).disabled, `${tag} nothing to send after Read`);

    // grooves
    await L.tab(p, "grooves");
    let g0 = await grooveView(p, 0);
    check(g0.length === 96, `${tag} groove 1: 6 x 16 steps`);
    const step = (g, r, i) => p.locator(`main section:nth-of-type(${g + 1}) .gr button[aria-label="${r + 1}:${i + 1}"]`);
    await step(0, 0, 0).click(); await p.waitForTimeout(100);   // off -> NORM (and length 16)
    await step(0, 0, 4).click(); await step(0, 0, 4).click(); await p.waitForTimeout(100);   // NORM -> HARD
    await step(0, 1, 4).click(); await step(0, 1, 4).click(); await step(0, 1, 4).click(); await p.waitForTimeout(100);   // -> SOFT
    g0 = await grooveView(p, 0);
    check(g0[0] === "1" && g0[4] === "3" && g0[16 + 4] === "2", `${tag} step cycle off -> NORM -> HARD -> SOFT`, g0.slice(0, 21));
    const lenSel = p.locator("main section:nth-of-type(1) h2 select").nth(0), divSel = p.locator("main section:nth-of-type(1) h2 select").nth(1);
    check(await lenSel.inputValue() === "16", `${tag} first step sets the length to 16`, await lenSel.inputValue());
    await lenSel.selectOption("8"); await p.waitForTimeout(100);
    g0 = await grooveView(p, 0);
    const row0 = await p.$$eval(`main section:nth-of-type(1) .gr tr:first-child button`, (bs) => bs.map((x) => x.disabled));
    check(row0.slice(0, 8).every((x) => !x) && row0.slice(8).every((x) => x), `${tag} 8 steps: steps 9-16 disabled, 1-8 enabled`, JSON.stringify(row0));
    await divSel.selectOption("3"); await p.waitForTimeout(100);
    // groove 2: one step then Clear (no question; the count goes back)
    await step(1, 2, 2).click(); await p.waitForTimeout(100);
    s = await L.sendLabel(p);
    check(s.text === "Send 2 change(s)", `${tag} two grooves changed: 2 changes`, s.text);
    await p.locator("main section:nth-of-type(2) h2 button:not(.hlp)").click(); await p.waitForTimeout(100);
    s = await L.sendLabel(p);
    check(s.text === "Send 1 change(s)", `${tag} QW-S6 Clear on groove 2 (never sent): back to 1 change`, s.text);
    await p.click("#bSend"); await p.waitForTimeout(1500);
    st = await L.demoState(p);
    const u = st.ugr[0];
    check(u.len === 8 && u.div === 3 && (u.row[0] & 3) === 1 && ((u.row[0] >>> 8) & 3) === 3 && ((u.row[1] >>> 8) & 3) === 2, `${tag} the unit's groove 1: 8 steps 1/32, NORM, HARD, SOFT`, JSON.stringify(u));
    check(JSON.stringify(u.lane) === JSON.stringify([0, 2, 4, 5, 3, 7]), `${tag} the unit's groove 1 lanes = the ones shown`, JSON.stringify(u.lane));
    check(st.ugr[1].len === 0 && st.ugr[1].row.every((x) => !x), `${tag} groove 2 stays empty on the unit`);
    const shown = await grooveView(p, 0);
    await p.click("#bRead"); await p.waitForTimeout(1500);
    check(await grooveView(p, 0) === shown, `${tag} read back: the same groove 1 on screen`);
    // Clear on a groove the unit has: one change, and Send empties it there
    await p.locator("main section:nth-of-type(1) h2 button:not(.hlp)").click(); await p.waitForTimeout(100);
    s = await L.sendLabel(p);
    check(s.text === "Send 1 change(s)", `${tag} Clear on a stored groove: 1 change, nothing written yet`, s.text);
    check((await L.demoState(p)).ugr[0].len === 8, `${tag} Clear writes nothing by itself`);
    await L.shot(p, `qa-set-grooves${tag.includes("SMK") ? "-smk" : ""}.png`);
    check(errs.length === 0, `${tag} no page / console errors`, errs.join(" | "));
    await p.context().close();
  }
  await b.close();
  L.done("qa-set-pedals-grooves");
})().catch((e) => { console.error(e); process.exit(1); });
