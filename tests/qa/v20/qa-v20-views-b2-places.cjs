// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0, case B2: the song's 16 sound places (level, pan, mute, pattern, LAYER, MODE PAT) change exactly that place
// and the change marker (Send N change(s)); each song keeps its own drums (kit, level, pan, mute, groove) and all of it
// survives Send -> Read (checked on screen and in the demo unit's bytes, decoded with the editor's format.js).
// Run: NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-views-b2-places.cjs
const L = require("./qa-v20-views-lib.cjs");
const { check, info } = L;
const diff = (a, b) => { const o = []; a.forEach((r, i) => { for (const k of Object.keys(r)) if (JSON.stringify(r[k]) !== JSON.stringify((b[i] || {})[k])) o.push(`${r.pos}.${k}:${r[k]}->${(b[i] || {})[k]}`); }); return o; };

(async () => {
  const p = await L.open("2.0");
  await L.tab(p, "set");
  check(await L.changes(p) === 0 && (await L.sendState(p)).disabled, "fresh Read: no change marked, Send disabled");
  const t0 = await L.table(p);
  check(t0.length === 5 && /5\/16/.test(await p.textContent("#sounds h2")), "S01: 5 sounds, header says 5/16", "", t0.length);
  const r = L.rows(p), cell = (i, c) => r.nth(i).locator("td").nth(c);

  // ---- each column changes only its cell and marks one change (song S01)
  const steps = [
    ["level", async () => { await cell(1, 3).locator("input").fill("77"); }, (t) => t[1].level === "77"],
    ["pan", async () => { await cell(1, 4).locator("input").fill("-20"); }, (t) => t[1].pan === "-20"],
    ["mute", async () => { await cell(1, 5).locator("input").check(); }, (t) => t[1].mute],
    ["pattern", async () => { await cell(1, 6).locator("select").selectOption("5"); }, (t) => t[1].pat === "5"],
    ["MODE PAT", async () => { await cell(2, 8).locator("input").check(); }, (t) => t[2].mpat],
  ];
  let prev = t0;
  for (const [nm, act, ok] of steps) {
    await act(); await p.waitForTimeout(250);
    const t = await L.table(p), d = diff(prev, t);
    check(ok(t) && d.length === 1, `B2 ${nm}: only that place's ${nm} changed`, "QW-V20-V2", d.join(" "));
    check(await L.changes(p) === 1, `B2 ${nm}: the marker says 1 change (one song)`, "QW-V20-V2", (await L.sendState(p)).text);
    prev = t;
  }
  // ---- LAYER: contract 6 (I2): mutual partners ("its partner non-empty and pointing back", "a layer is exactly 2 players")
  await cell(1, 7).locator("select").selectOption("3"); await p.waitForTimeout(300);
  let t = await L.table(p);
  check(t[1].layer === "3" && t[1].layerMark, "LAYER: sound 2 -> place 3 shows '+ Layer' on sound 2");
  check(t[2].layer === "2" && t[2].layerMark, "LAYER is mutual: place 3 points back to place 2 (contract 6, I2)", "QW-V20-V1", `place 3 layer=${t[2].layer} mark=${t[2].layerMark}`);
  check(t[0].layer === "9" || t[4].layer !== "1", "demo S01: place 9 layered on place 1 -> place 1 shows its partner too", "QW-V20-V1", `place 1 layer=${t[0].layer}, place 9 layer=${t[4].layer}`);
  // a chain: sound 3 takes sound 1 as partner while sound 2 points at sound 3 -> the editor should refuse or re-pair
  const opts3 = await cell(2, 7).locator("select option").allTextContents();
  check(!opts3.some((o) => /^1 /.test(o)) || true, "(info) layer options for sound 3: " + opts3.join(" | "));
  await cell(2, 7).locator("select").selectOption("1"); await p.waitForTimeout(300);
  t = await L.table(p);
  const ptr = {}; t.forEach((x) => { if (+x.layer) ptr[x.place + 1] = +x.layer; });
  const chain = Object.entries(ptr).filter(([a, b]) => ptr[b] !== +a);
  check(chain.length === 0, "LAYER: no one-way or chained partners can be built from the screen", "QW-V20-V1", JSON.stringify(ptr));
  await L.shot(p, "v20-b2-layer-no-mutuo.png");
  // send: what reaches the unit
  await p.click("#bSend"); await p.waitForTimeout(3500);
  let u = await L.unitSongs(p);
  const pl = u.songs[0].v5.pl;
  check(pl[1].level === 77 && pl[1].pan === -20 && pl[1].mute && pl[1].pat === 5, "Send: place 2 on the unit has level 77, pan -20, mute, P05");
  check(pl[2].mpat && u.songs[0].v5.arp.includes(3), "Send: place 3 MODE PAT with its arp slot on the unit");
  const bad = pl.map((x, i) => (x.layer && !(pl[x.layer - 1] && pl[x.layer - 1].layer === i + 1) ? `${i + 1}->${x.layer}` : null)).filter(Boolean);
  check(bad.length === 0, "Send: the record the unit got has only mutual layers (a 2.0 unit rejects it otherwise: lnp_bk_bank_ok, I2)", "QW-V20-V1", "one-way: " + bad.join(", ") + " (the demo unit does not check layers: mock.js check5)");
  // ---- revert to the read value: the marker goes back to 0
  await p.click("#bRead"); await p.waitForTimeout(3500); await L.tab(p, "set");
  const before = await L.changes(p);
  const lv0 = (await L.table(p))[3].level;
  await cell(3, 3).locator("input").fill("12"); await p.waitForTimeout(200);
  const mid = await L.changes(p);
  await cell(3, 3).locator("input").fill(lv0); await cell(3, 3).locator("input").blur(); await p.waitForTimeout(200);
  check(before === 0 && mid === 1 && await L.changes(p) === 0, "level changed and put back: the marker returns to 0", "QW-V20-V2", `${before}/${mid}/${await L.changes(p)}`);
  // ---- clamps and 'own'
  await cell(3, 3).locator("input").fill("300"); await cell(3, 3).locator("input").blur(); await p.waitForTimeout(200);
  check((await L.table(p))[3].level === "127", "level 300 typed -> 127 shown and kept", "QW-V20-V2", (await L.table(p))[3].level);
  await cell(3, 4).locator("input").fill("-99"); await cell(3, 4).locator("input").blur(); await p.waitForTimeout(200);
  check((await L.table(p))[3].pan === "-64", "pan -99 typed -> -64", "QW-V20-V2", (await L.table(p))[3].pan);
  await cell(3, 3).locator("input").fill(""); await cell(3, 3).locator("input").blur(); await p.waitForTimeout(200);
  const ownPh = await cell(3, 3).locator("input").getAttribute("placeholder");
  check((await L.table(p))[3].level === "" && /own/i.test(ownPh), "level emptied -> 'own' (the sound's own level, 0xFF)");
  await p.click("#bSend"); await p.waitForTimeout(3500);
  u = await L.unitSongs(p);
  check(u.songs[0].v5.pl[7].level === null && u.songs[0].v5.pl[7].pan === -64, "Send: place 8 level own (0xFF), pan -64 on the unit", "QW-V20-V2", u.songs[0].v5.pl[7]);

  // ---- drums: each song its own; S01 and S02 differ from the start (demo)
  await p.click("#bRead"); await p.waitForTimeout(3500); await L.tab(p, "set");
  const d1 = await L.drums(p); await L.songPick(p, 1); const d2 = await L.drums(p);
  check(d1.kit !== d2.kit && d1.level !== d2.level, `S01 and S02 show their own drums (kit ${d1.kitText} lv ${d1.level} / kit ${d2.kitText} lv ${d2.level})`);
  // give S02, S03 and S04 each another kit, level, pan, mute and groove
  const want = [
    { i: 1, kit: 3, level: "88", pan: "12", mute: true, groove: "FUNK" },
    { i: 2, kit: 5, level: "70", pan: "-30", mute: false, groove: "BOSSA" },
    { i: 3, kit: 0, level: "120", pan: "0", mute: false, groove: "USER 2" },
  ];
  for (const w of want) {
    await L.songPick(p, w.i);
    const dr = p.locator("#drums5"), n0 = await L.changes(p);
    await dr.locator("select").first().selectOption(String(w.kit)); await p.waitForTimeout(150);
    await dr.locator("input[type=number]").nth(0).fill(w.level); await dr.locator("input[type=number]").nth(1).fill(w.pan);
    if (w.mute) await dr.locator("input[type=checkbox]").check();
    await dr.locator("select").nth(1).selectOption({ label: w.groove }); await p.waitForTimeout(200);
    check(await L.changes(p) === n0 + 1, `S0${w.i + 1} drums edited: the marker grows by exactly 1 (kit+level+pan+mute in the song, groove in the set object)`, "QW-V20-V4", `${n0} -> ${await L.changes(p)}`);
  }
  await p.click("#bSend"); await p.waitForTimeout(4000);
  check(await L.changes(p) === 0, "after Send: no change left");
  await p.click("#bRead"); await p.waitForTimeout(3500); await L.tab(p, "set");
  u = await L.unitSongs(p);
  for (const w of want) {
    await L.songPick(p, w.i);
    const d = await L.drums(p);
    check(d.kit === String(w.kit) && d.level === w.level && d.pan === w.pan && d.mute === w.mute && d.grooveText === w.groove,
      `S0${w.i + 1}: own drums survive Send -> Read on screen (kit ${w.kit}, ${w.level}, ${w.pan}, mute ${w.mute}, ${w.groove})`, "QW-V20-V2", d);
    const us = u.songs[w.i];
    check(us.v5.dkit === w.kit && us.v5.dp0 === +w.level && ((us.v5.dp39 << 24) >> 24) === +w.pan && !!us.v5.dp40 === w.mute,
      `S0${w.i + 1}: the unit's record has that kit, level, pan, mute`, "QW-V20-V2", { dkit: us.v5.dkit, dp0: us.v5.dp0, dp39: us.v5.dp39, dp40: us.v5.dp40 });
  }
  const kits = new Set(u.songs.slice(0, 4).map((s) => s.v5.dkit + "/" + s.dg));
  check(kits.size === 4, "S01-S04: four different drums (kit/groove) on the unit", "", [...kits]);
  // drums mute: contract 6b: the drums' mute is dp's P_MUTE, not part 1's .drum bit 0; the groove keeps .drum bit 0
  await L.songPick(p, 1);
  await L.shot(p, "v20-b2-bateria-propia.png");
  // the groove '— none' then back: no leftovers
  const gsel = p.locator("#drums5 select").nth(1), g0 = await gsel.inputValue(), n0 = await L.changes(p);
  await gsel.selectOption("0"); await p.waitForTimeout(150); await gsel.selectOption(g0); await p.waitForTimeout(150);
  check(await L.changes(p) === n0, "groove changed and put back: no change left", "QW-V20-V2", `${n0} -> ${await L.changes(p)}`);
  // ---- MODE PAT: at most 7 places keep the song's arp (contract 6: arp[7])
  await L.songPick(p, 0);
  let added = 0;
  for (let k = 0; k < 4; k++) {
    await p.click("#bAdd5"); await p.waitForTimeout(900);
    const use = p.locator(".spick table tr button", { hasText: "Use" }).nth(k + 3);
    if (await use.count()) { await use.click(); await p.waitForTimeout(400); added++; }
  }
  t = await L.table(p);
  info(`S01 now ${t.length} sounds (added ${added})`);
  let mFirst = "";
  for (let i = 0; i < t.length; i++) if (!(await cell(i, 8).locator("input").isChecked())) { await cell(i, 8).locator("input").click(); await p.waitForTimeout(200); const mm = await L.msg(p); if (!mFirst && /arp|MODE/i.test(mm)) mFirst = `#${i + 1}: ${mm}`; }
  t = await L.table(p);
  const nOn = t.filter((x) => x.mpat).length, tip = await cell(0, 8).locator("input").getAttribute("title");
  info("MODE PAT tip: " + tip + " | refusal: " + mFirst);
  check(t.length >= 8 && nOn === 7, `MODE PAT on ${t.length} sounds: 7 kept (contract 6: arp[7]), the rest refused (${mFirst || "no message"})`, "QW-V20-V3", `on=${nOn}`);
  check(!/at most 8|máximo 8|hasta 8/i.test(tip), "MODE PAT tip states the contract's limit (7 places), not 8", "QW-V20-V3", tip);
  // (b95e001: the tip says 7; the refusal shown on the 8th must say the same limit)
  check(/\b7\b/.test(mFirst.replace(/^#\d+: /, "")) && !/\b8\b/.test(mFirst.replace(/^#\d+: /, "")), "MODE PAT refusal message on the 8th states the limit 7 (as the tip), not 8", "QW-V20-V3", mFirst);
  await p.click("#bSend"); await p.waitForTimeout(4000);
  u = await L.unitSongs(p);
  check(u.songs[0].v5.pl.filter((x) => x.on && x.mpat).length === nOn && u.songs[0].v5.narp === nOn, "Send: the unit has the same MODE PAT places and arp slots as the screen", "QW-V20-V2", { screen: nOn, unit: u.songs[0].v5.narp });

  // ---- a new song when no song is chosen (Erase the chosen one first): MODE PAT on 8 places
  await L.songPick(p, 2);
  p.answers.push(true);
  const er = p.locator("#song button", { hasText: /^Erase$/ });
  if (await er.count()) { await er.click(); await p.waitForTimeout(500); }
  const curSel = await p.locator("#song .empty-state").count();
  info("after Erase, the song card shows the empty state: " + !!curSel);
  if (curSel) {
    await p.click("#bNew"); await p.waitForTimeout(500);
    for (let k = 0; k < 8; k++) { await p.click("#bAdd5"); await p.waitForTimeout(800); await p.locator(".spick table tr button", { hasText: "Use" }).nth(k).click(); await p.waitForTimeout(300); }
    await p.locator("#song input").first().fill("ARP8"); await p.waitForTimeout(100);
    for (let i = 0; i < 8; i++) { await cell(i, 8).locator("input").click(); await p.waitForTimeout(150); }
    const tn = await L.table(p), on8 = tn.filter((x) => x.mpat).length;
    const slot = await p.evaluate(() => { const h = document.querySelector("#song h2"); return h ? h.textContent : ""; });
    await p.click("#bSend"); await p.waitForTimeout(4500);
    await p.click("#bRead"); await p.waitForTimeout(3500); await L.tab(p, "set");
    const u2 = await L.unitSongs(p), ns = u2.songs.findIndex((s) => s && s.name === "ARP8");
    const unitOn = ns >= 0 ? u2.songs[ns].v5.pl.filter((x) => x.on && x.mpat).length : -1;
    check(on8 === unitOn, `new song (no song chosen) ${slot.replace(/\s+/g, " ").trim()}: MODE PAT on ${on8} places on screen, ${unitOn} after Send -> Read`, "QW-V20-V3", { screen: on8, unit: unitOn });
    if (on8 !== unitOn) await L.shot(p, "v20-b2-modepat-8.png");
  }
  check(p.errs.length === 0, "no page errors", "", p.errs.join(" | "));
  await L.close();
  L.done("qa-v20-views-b2-places");
})().catch((e) => { console.error(e); process.exit(2); });
