// SPDX-License-Identifier: GPL-3.0-only
// QA qa-sonidos: the Patterns tab (PAT grid) against the demo: rows P01.., New, notes by click, Steps, Copy, record from
// the computer's keys (Done / Cancel), the 64-event limit, Clear (a used one says it), Listen; Send + Read again: the
// same patterns, cell for cell. Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-snd-pat.cjs
const U = require("./qa-snd-util.cjs");
const { check } = U;
const rowsOf = (p) => p.$$eval("table.pats tbody tr", (t) => t.map((r) => [...r.querySelectorAll("td")].slice(0, 3).map((c) => c.textContent.trim()).join(" | ")));
const cells = (p) => p.$$eval(".pgrid [data-s]", (c) => c.filter((x) => /\bon\b/.test(x.className)).map((x) => `${x.dataset.s}:${x.dataset.n}${/\bst\b/.test(x.className) ? "*" : ""}`).join(" "));
const bar = (p) => p.textContent(".patbar");
async function run(q) {
  const { b, p, errs, dialogs, answers } = await U.open(q);
  await U.tab(p, "patterns", 2500);
  const nRows = await p.locator("table.pats tbody tr").count();
  check(nRows === 24 || nRows === 16, `${q}: ${nRows} pattern rows`, nRows);
  const r0 = await rowsOf(p);
  const row = (i) => p.locator("table.pats tbody tr").nth(i);
  const firstEmpty = r0.findIndex((r) => /\| empty \|/.test(r) && /—$/.test(r));
  check(firstEmpty >= 0, "an empty pattern slot", r0.slice(0, 4));
  await row(firstEmpty).locator("button", { hasText: "New pattern" }).click(); await p.waitForTimeout(300);
  check(new RegExp(`Editing P${String(firstEmpty + 1).padStart(2, "0")}`).test(await p.textContent("main")), "New: editing that slot");
  const cell = (s, n) => p.locator(`.pgrid [data-s="${s}"][data-n="${n}"]`);
  for (const [s, n] of [[0, 60], [2, 64], [4, 67], [6, 72]]) { await cell(s, n).click(); await p.waitForTimeout(120); }
  check(/^\D*\d+\/\d+ events · 16 steps/.test(await bar(p).then((t) => t.slice(t.indexOf("events") - 6))) || /events · 16 steps/.test(await bar(p)), "4 notes: 16 steps", await bar(p));
  const evs = +(/(\d+)\/(\d+) events/.exec(await bar(p)) || [])[1];
  check(evs >= 4 && evs <= 8, "events counted (notes + rests)", evs);
  check(/[1-9] change/.test(await p.textContent("#bSend")), "Send counts it", await p.textContent("#bSend"));
  check(new RegExp(`${evs} events · 16 steps`).test((await rowsOf(p))[firstEmpty]), "the row says the same as the grid", (await rowsOf(p))[firstEmpty]);
  // Steps 32
  await p.selectOption('.patbar label:has-text("Steps") select', "32"); await p.waitForTimeout(200);
  check(/32 steps/.test(await bar(p)), "Steps 32", await bar(p));
  const mine = await cells(p);
  // record from the keys: a s d, then Cancel: as before
  await p.locator(".patbar button", { hasText: /^\W*Record$/ }).click(); await p.waitForTimeout(300);
  await p.locator("main h2").first().click();
  for (const k of ["a", "s", "d"]) { await p.keyboard.press(k); await p.waitForTimeout(80); }
  await p.locator(".patrec button", { hasText: "Cancel" }).click(); await p.waitForTimeout(300);
  check(await cells(p) === mine, "Record + Cancel: the pattern as before", [mine, await cells(p)]);
  // Copy: to the next free slot, the same summary
  const before = await rowsOf(p);
  await row(firstEmpty).locator("button", { hasText: "Copy" }).click(); await p.waitForTimeout(300);
  const after = await rowsOf(p);
  const changed = after.map((r, i) => (r !== before[i] ? i : -1)).filter((i) => i >= 0);
  check(changed.length === 1 && after[changed[0]].split(" | ")[1] === after[firstEmpty].split(" | ")[1], "Copy: one new slot with the same events", changed.map((i) => after[i]));
  check(new RegExp(`Editing P${String(changed[0] + 1).padStart(2, "0")}`).test(await p.textContent("main")), "Copy: the copy is the one edited now");
  // 64-event limit: a note every step of 128 alternating pitch... (each note an event) -> refused past 64
  await p.selectOption('.patbar label:has-text("Steps") select', "128"); await p.waitForTimeout(200);
  let refused = false;
  for (let s = 0; s < 70 && !refused; s++) { await cell(s, 60 + (s % 2) * 2).click(); if (s > 55) refused = /more than \d+ events/.test(await p.textContent("main")); }
  check(refused, "past the limit: refused with the reason");
  const full = +(/(\d+)\/(\d+) events/.exec(await bar(p)) || [])[1], lim = +(/(\d+)\/(\d+) events/.exec(await bar(p)) || [])[2];
  check(full <= lim, "never more events than the limit", [full, lim]);
  // Listen: toggles
  await p.locator(".patbar button", { hasText: "Listen" }).click(); await p.waitForTimeout(600);
  check(await p.locator(".patbar button", { hasText: "Stop" }).count() === 1, "Listen -> Stop");
  await p.locator(".patbar button", { hasText: "Stop" }).click(); await p.waitForTimeout(300);
  // Send, Read again: the rows and the first one's cells the same
  await row(firstEmpty).locator("button", { hasText: "Edit" }).click(); await p.waitForTimeout(300);
  const mineCells = await cells(p), shown = await rowsOf(p);
  await p.click("#bSend"); await p.waitForTimeout(4000);
  check(/^Sent/.test(await U.msg(p)), "Send: sent", await U.msg(p));
  await p.click("#bRead"); await p.waitForTimeout(5000);
  await U.tab(p, "patterns", 1500);
  check(JSON.stringify(await rowsOf(p)) === JSON.stringify(shown), "Read again: the rows as shown", (await rowsOf(p)).map((r, i) => (r !== shown[i] ? [shown[i], r] : null)).filter(Boolean));
  await row(firstEmpty).locator("button", { hasText: "Edit" }).click(); await p.waitForTimeout(300);
  check(await cells(p) === mineCells, "Read again: the grid cell for cell", [mineCells, await cells(p)]);
  // a used pattern: the demo's songs that play one, if any; Clear says how many
  const used = (await rowsOf(p)).findIndex((r) => !/—$/.test(r));
  if (used >= 0) {
    const nd = dialogs.length; answers.push(false);
    await row(used).locator("button.danger").click(); await p.waitForTimeout(300);
    check(/sound\(s\) play it/.test((dialogs[nd] || {}).msg || ""), "Clear a used pattern: says the sounds that play it", dialogs[nd]);
  } else console.log("     (no pattern played by a song in this demo)");
  // Clear: exactly that one
  const b2 = await rowsOf(p);
  await row(firstEmpty).locator("button.danger").click(); await p.waitForTimeout(300);
  const a2 = await rowsOf(p);
  check(a2.filter((r, i) => r !== b2[i]).length === 1 && /empty/.test(a2[firstEmpty]), "Clear: only that slot emptied");
  await U.shot(p, "pat-" + q.replace(/\W/g, ""));
  check(errs.length === 0, "no page errors", errs);
  await b.close();
}
(async () => {
  await run("?demo&fw=0.9");
  await run("?demo&fw=1.4.1");
  U.done("qa-snd-pat");
})().catch((e) => { console.error(e); process.exit(1); });
