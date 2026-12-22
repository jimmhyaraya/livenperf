// SPDX-License-Identifier: GPL-3.0-only
// QA qa-sonidos: USER places empty and full, and "free" places a song still points at. Demo FM-1 (32 USER places, none
// used) and demo 1.4.1 (S01's place 9 points at the empty U03). Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-snd-userfull.cjs
const U = require("./qa-snd-util.cjs");
const fs = require("node:fs");
const { check } = U;
const counters = async (p) => { const t = await p.textContent("#uSum p.note"); const m = /(\d+) USER sound\(s\) on the unit, (\d+) place/.exec(t); return m ? [+m[1], +m[2]] : t; };
(async () => {
  // a .lnpsound of 33 synth sounds and one drum sound, made from the unit's own export
  {
    const { b, p, errs, dialogs } = await U.open("?demo&fw=0.9");
    await U.tab(p, "users", 3000);
    check(JSON.stringify(await counters(p)) === "[0,32]", "empty bank: 0 used, 32 free", await counters(p));
    await U.tab(p, "sounds", 4000);
    await p.selectOption("#sb select.origsel", "user"); await p.waitForTimeout(400);
    check(/No sound matches|no match/i.test(await p.textContent("#sb")) || await p.locator("#sb tbody tr").count() <= 1, "empty bank, origin User: an empty list said", await p.locator("#sb tbody").textContent());
    await U.tab(p, "set", 1500);
    const [dl] = await Promise.all([p.waitForEvent("download"), p.locator("#sounds tr").first().locator("button", { hasText: /^Export$/ }).click()]);
    const one = JSON.parse(fs.readFileSync(await dl.path(), "utf8"));
    const big = { ...one, sounds: [...Array.from({ length: 33 }, (_, i) => ({ ...one.sounds[0], name: "FULL " + (i + 1) })), { name: "KIT", kind: 2, engine: "DRUM", np: one.sounds[0].np, p: one.sounds[0].p }] };
    fs.writeFileSync("/tmp/qa-snd-33.lnpsound", JSON.stringify(big));
    await U.tab(p, "users", 1500);
    const nd = dialogs.length;
    await p.locator("#uSum input[type=file]").setInputFiles("/tmp/qa-snd-33.lnpsound"); await p.waitForTimeout(6000);
    check(/Write 32 sound/.test((dialogs[nd] || {}).msg || ""), "33 into 32 free: asks for 32", dialogs[nd]);
    const m = await U.msg(p);
    check(/1 sound\(s\) did not fit/.test(m) && /Drum sounds cannot be USER/.test(m), "said: 1 did not fit, the drums left out", m);
    check(JSON.stringify(await counters(p)) === "[32,0]", "full: 32 used, 0 free", await counters(p));
    check(await p.locator("#uSum h2 label.off").count() === 1, "full: Import sound disabled (Library)");
    await U.tab(p, "sounds", 2500);
    check(await p.locator("#sb h2 label.off").count() === 1, "full: Import sound disabled (Sounds)");
    check(/\(32 of 32 USER/.test(await p.textContent("#sb > p.note")), "Sounds: 32 of 32", await p.textContent("#sb > p.note"));
    // Save as USER from a song with the bank full: said
    await U.tab(p, "set", 1500);
    await p.locator("#sounds tr").first().locator("button", { hasText: "Save as USER" }).click(); await p.waitForTimeout(1500);
    check(await p.locator(".ubox.free").count() === 0, "full: the USER grid offers no free place");
    await U.shot(p, "userfull-grid");
    check(errs.length === 0, "no page errors", errs);
    await b.close();
  }
  {
    // a free place that a song still plays: S01 place 9 -> U03 (empty)
    const { b, p, errs, dialogs } = await U.open("?demo&fw=1.4.1");
    await p.waitForTimeout(2500);
    const r9 = await p.locator("#sounds table.snd > tbody > tr").nth(8).textContent();
    check(/U03 \(empty\)/.test(r9), "S01 place 9 points at the empty U03", r9);
    await U.tab(p, "sounds", 4000);
    const one = { format: "livenperf-sound", version: 1, sounds: [0, 1].map((i) => ({ name: "NEW " + i, kind: 1, engine: "ANALOG", np: 72, p: new Array(72).fill(0).map((_, j) => (j === 0 ? 100 : j === 19 || j === 20 ? 1 : 0)) })) };
    fs.writeFileSync("/tmp/qa-snd-new2.lnpsound", JSON.stringify(one));
    const nd = dialogs.length;
    await p.locator("#sb h2 input[type=file]").setInputFiles("/tmp/qa-snd-new2.lnpsound"); await p.waitForTimeout(4000);
    const q = (dialogs[nd] || {}).msg || "";
    const usedBy = await p.locator("#sb tbody tr", { hasText: "NEW 1" }).locator("td.uused").textContent();
    console.log("     (question: " + JSON.stringify(q) + "; NEW 1 used in: " + usedBy + ")");
    // (QW-N4) a song's reference to an empty USER place: the import takes it (the song now plays NEW 1) and nothing says so
    check(!/in S01/.test(usedBy) || /S01/.test(q), "QW-N4 import into USER: a place a song points at is not taken silently", [q, usedBy]);
    await U.shot(p, "userfree-taken");
    check(errs.length === 0, "no page errors", errs);
    await b.close();
  }
  U.done("qa-snd-userfull");
})().catch((e) => { console.error(e); process.exit(1); });
