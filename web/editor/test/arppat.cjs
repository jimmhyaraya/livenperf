// SPDX-License-Identifier: GPL-3.0-only
// (P4, 0.31.6) 2.0: a song place with MODE PAT: the sound page's ARP MODE cell shows PAT (from the song) and writes nothing to the sound
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
(async () => {
  const b = await chromium.launch(); const p = await b.newPage({ viewport: { width: 1400, height: 1000 } });
  const errs = []; p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept());
  await p.goto("http://localhost:8766/editor/?demo&fw=2.0"); await p.waitForTimeout(2500);
  await p.locator("main li", { hasText: "S01" }).first().click().catch(() => {}); await p.waitForTimeout(800);
  await p.locator("table tr button", { hasText: /Edit|Editar/ }).first().click(); await p.waitForTimeout(3000);
  const mode = () => p.locator("label.vc-sel[data-song-pat]");
  const state = () => p.evaluate(() => { const l = document.querySelector("label.vc-sel[data-song-pat]") || [...document.querySelectorAll("label.vc-sel")].find((x) => x.querySelector(".vclab").textContent.trim() === "MODE" && x.parentElement.querySelector(".vc-sel select option[value='15']")); return l ? { val: l.querySelector(".vcval").textContent, song: !!l.dataset.songPat, n: l.parentElement.querySelectorAll(".vc").length } : null; });
  const before = await state(); console.log("before", before);
  assert.ok(before && !before.song, "place without MODE PAT: no song mark");
  await p.locator("fieldset.pat select").first().selectOption({ index: 1 }); await p.waitForTimeout(600);
  const after = await state(); console.log("after", after);
  assert.ok(after.song, "song mark"); assert.equal(after.val.trim(), "PAT"); assert.ok(/song|canción/i.test(await mode().locator(".vcnote").innerText()) && /song|canción/i.test(await mode().locator("select").getAttribute("title")), "marked as coming from the song");
  assert.equal(after.n, before.n, "no other arp cell appeared: the sound's own ARP MODE did not change");
  assert.deepEqual(errs, []); console.log("arppat ok"); await b.close();
})();
