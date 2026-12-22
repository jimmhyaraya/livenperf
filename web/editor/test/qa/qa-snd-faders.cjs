// SPDX-License-Identifier: GPL-3.0-only
// QA qa-sonidos: the SMK-37 faders (Pedals & play > Faders) against the demo: only on the SMK-37; destination, track,
// parameter / CC (clamped 0..127), Factory; Send + Read again shows the same. Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-snd-faders.cjs
const U = require("./qa-snd-util.cjs");
const { check } = U;
const fadRows = (p) => p.$$eval("table.fad tbody tr", (t) => t.map((r) => [...r.querySelectorAll("td")].map((c) => { const s = c.querySelector("select"), i = c.querySelector("input"); return s ? s.selectedOptions[0].textContent : i ? i.value : c.textContent.trim(); }).join(" | ")));
(async () => {
  // the FM-1: no faders
  for (const q of ["?demo&fw=0.9", "?demo&fw=1.4.1"]) {
    const { b, p, errs } = await U.open(q);
    await U.tab(p, "pedals", 1500);
    check(await p.locator("table.fad").count() === 0 && !/Faders/.test(await p.textContent("main")), `FM-1 (${q}): no Faders card`);
    check(errs.length === 0, "no page errors", errs);
    await b.close();
  }
  const { b, p, errs, dialogs, answers } = await U.open("?demo&board=1&fw=1.4.1");
  await U.tab(p, "pedals", 3000);
  check(await p.locator("table.fad tbody tr").count() === 8, "SMK-37: 8 fader rows (A1-A4, B1-B4)");
  const r0 = await fadRows(p);
  check(r0.every((r) => /factory/.test(r)), "all factory at first", r0);
  await U.shot(p, "faders-smk");
  const row = (i) => p.locator("table.fad tbody tr").nth(i);
  // A1: MIDI CC 200 -> 127
  await row(0).locator("td:nth-child(2) select").selectOption({ label: "MIDI CC" }); await p.waitForTimeout(300);
  check(await row(0).locator("td:nth-child(3) select").count() === 0, "MIDI CC: no track (global)");
  await row(0).locator("input[type=number]").fill("200"); await row(0).locator("input[type=number]").press("Tab"); await p.waitForTimeout(300);
  check(await row(0).locator("input[type=number]").inputValue() === "127", "CC 200 -> 127", await row(0).locator("input[type=number]").inputValue());
  await row(0).locator("input[type=number]").fill("-5"); await row(0).locator("input[type=number]").press("Tab"); await p.waitForTimeout(300);
  check(await row(0).locator("input[type=number]").inputValue() === "0", "CC -5 -> 0");
  await row(0).locator("input[type=number]").fill("74"); await row(0).locator("input[type=number]").press("Tab"); await p.waitForTimeout(300);
  check(!/factory/.test((await fadRows(p))[0]), "A1 no longer says factory");
  // A2: sound parameter on T3
  await row(1).locator("td:nth-child(2) select").selectOption({ label: "Sound parameter" }); await p.waitForTimeout(1500);
  const opts = await row(1).locator("td:nth-child(4) select option").allTextContents();
  check(opts.length > 8 && opts.some((o) => /ENGINE 1/.test(o)), "Sound parameter: the unit's names + ENGINE 1..8", opts.slice(0, 12));
  check(!opts.some((o) => /^P \d+$/.test(o)), "Sound parameter: no bare 'P n' entries", opts.filter((o) => /^P \d+$/.test(o)));
  await row(1).locator("td:nth-child(3) select").selectOption({ label: "T3" });
  await row(1).locator("td:nth-child(4) select").selectOption({ index: 2 }); await p.waitForTimeout(300);
  // B1: Factory again after a change
  await row(4).locator("td:nth-child(2) select").selectOption({ label: "LEVEL" }); await p.waitForTimeout(300);
  check(await row(4).locator("button", { hasText: "Factory" }).count() === 1, "B1 changed: a Factory button");
  await row(4).locator("button", { hasText: "Factory" }).click(); await p.waitForTimeout(300);
  check(/factory/.test((await fadRows(p))[4]) && (await fadRows(p))[4] === r0[4], "Factory: B1 as it was", [(await fadRows(p))[4], r0[4]]);
  const shown = await fadRows(p);
  check(/[1-9] change/.test(await p.textContent("#bSend")), "Send counts the faders' change", await p.textContent("#bSend"));
  await p.click("#bSend"); await p.waitForTimeout(4000);
  check(/^Sent/.test(await U.msg(p)), "Send: sent", await U.msg(p));
  await p.click("#bRead"); await p.waitForTimeout(5000);
  const back = await fadRows(p);
  check(JSON.stringify(back) === JSON.stringify(shown), "Read again: the faders as shown", back.map((r, i) => (r !== shown[i] ? [shown[i], r] : null)).filter(Boolean));
  check(errs.length === 0, "no page errors", errs);
  await b.close();
  U.done("qa-snd-faders");
})().catch((e) => { console.error(e); process.exit(1); });
