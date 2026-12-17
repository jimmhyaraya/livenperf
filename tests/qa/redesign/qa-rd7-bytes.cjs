// SPDX-License-Identifier: GPL-3.0-only
// QA redesign f98e4e7: the cards' numbers against the bytes. Demo ?demo&fw=2.0&engines=all (EN): every card's
// "IN n SONGS" = the number of songs whose places (song banks 41.., decoded with tests/qa/v20/songcodec.cjs, not the editor)
// play that sound; every card's "U<n>" = the USER record of that name in the demo's USER banks (BK objects, 12-byte names);
// the song panel's places = the bytes of the song it shows.
// Run: NODE_PATH=$(npm root -g) RD_BASE=http://localhost:8768 node tests/qa/redesign/qa-rd7-bytes.cjs
const R = require("./qa-rd-lib.cjs");
const C = require("../v20/songcodec.cjs");
const { check, info } = R;
(async () => {
  const p = await R.open({ url: "/editor/?demo&fw=2.0&engines=all", width: 1440, height: 900 });
  await p.waitForTimeout(1200);
  await R.tab(p, "sounds", 2500);
  const banks = await p.evaluate(() => { const d = globalThis.__lnpDemo, out = {}; for (const [k, v] of d.objs) if (k >= 41 && k < 41 + 9) out[k] = Array.from(v); return out; });
  const songs = [];
  for (const [k, b] of Object.entries(banks)) C.songsOf(Uint8Array.from(b)).forEach((s, i) => { if (C.isSong(s) && s[1] === 5) songs.push({ slot: (+k - 41) * C.PER + i, ...C.v5(s) }); });
  info(`songs in the bytes: ${songs.length}`);
  const uses = new Map();
  for (const s of songs) { const keys = new Set(s.pl.filter((x) => x.kind).map((x) => (x.user ? "u" + x.user : `f${x.engine}:${x.preset}`))); for (const k of keys) uses.set(k, (uses.get(k) || 0) + 1); }
  const cards = await p.evaluate(() => [...document.querySelectorAll("#sb .scard")].map((c) => ({ hk: c.dataset.hk, name: c.querySelector(".scn").textContent, o: c.querySelector(".sco").textContent, n: +(((c.querySelector(".scin") || {}).textContent || "").match(/\d+/) || [0])[0] })));
  info(`cards: ${cards.length}; e.g. ${JSON.stringify(cards.slice(0, 2))}`);
  const bad = [];
  for (const c of cards) {
    const m = /^snd:(u(\d+)|f(\d+):(\d+))$/.exec(c.hk || ""); if (!m) { bad.push({ c, why: "data-hk?" }); continue; }
    const key = m[2] != null ? "u" + (+m[2] + 1) : `f${m[3]}:${m[4]}`;   // (the editor's USER index is 0-based, the song bytes 1-based)
    const want = uses.get(key) || 0;
    if (want !== c.n) bad.push({ name: c.name, key, card: c.n, bytes: want });
    if (m[2] != null && !new RegExp(" · U0*" + (+m[2] + 1) + "$").test(c.o)) bad.push({ name: c.name, key, origin: c.o, why: "U number" });
  }
  info(`used in the bytes: ${JSON.stringify([...uses].slice(0, 8))}`);
  check(bad.length === 0, `every card's "IN n SONGS" and "U<n>" agree with the song bytes (${cards.length} cards)`, "", bad.slice(0, 6));
  // the song panel = the bytes of its song (place by place, name or free)
  const panel = await p.$$eval("#libpanel ol li", (ls) => ls.map((l) => ({ n: +l.dataset.place, on: l.classList.contains("on") })));
  const s1 = songs.find((s) => s.slot === 0);
  const diff = panel.filter((x) => !!(s1.pl[x.n] && s1.pl[x.n].kind) !== x.on);
  check(diff.length === 0, "the song panel's used / free places = S01's bytes", "", diff);
  check(p.errs.length === 0, "no page errors", "", p.errs.slice(0, 3));
  await R.close();
  R.done("qa-rd7-bytes");
})().catch(async (e) => { console.log("FAIL - script stopped: " + e.message.split("\n")[0]); await R.close(); R.done("qa-rd7-bytes"); });
