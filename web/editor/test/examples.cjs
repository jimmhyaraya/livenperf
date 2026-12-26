// SPDX-License-Identifier: GPL-3.0-only
// Library > Example samples against the demo unit (js/mock.js), with a fake samples/examples/ (index.json + slot images
// made by samples.js as the build makes them). Needs Playwright and docs/ served on :8766.
// Run: NODE_PATH=$(npm root -g) node web/editor/test/examples.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const crypto = require("node:crypto");
let n = 0;
const t = (c, m) => { assert.ok(c, m); n++; console.log("ok - " + m); };
(async () => {
  const b = await chromium.launch(); const ctx = await b.newContext();
  const p = await ctx.newPage(); const errs = []; p.on("pageerror", (e) => errs.push(e.message));
  const dialogs = []; p.on("dialog", (d) => { dialogs.push(d.message()); d.accept(); });
  await p.goto("http://localhost:8766/editor/"); await p.waitForTimeout(500);
  // the images: PIANO 40 KB, BASS 30 KB, VIBES 70 KB (only fits an 80 KB slot), BIG 90 KB (fits none); BASS FM-1 only
  const sets = await p.evaluate(async () => {
    const { slotImage } = await import("./js/samples.js");
    const mk = (name, sec) => { const x = new Float32Array(Math.round(sec * 22050)); for (let i = 0; i < x.length; i++) x[i] = Math.sin(i / 7) * 0.5; return Array.from(slotImage(name, x, { root: 60, size: 0x14000, trim: false }).img); };
    return { PIANO: mk("PIANO", 3.6), BASS: mk("BASS", 2.6), VIBES: mk("VIBES", 6.3) };
  });
  const files = {}, index = [];
  for (const [name, arr] of Object.entries(sets)) {
    const d = Buffer.from(arr); files[name.toLowerCase()] = d;
    index.push({ id: name.toLowerCase(), name, bytes: d.length, zones: 1, sha256: crypto.createHash("sha256").update(d).digest("hex"), boards: name === "BASS" ? ["fm1"] : ["fm1", "smk"] });
  }
  index.push({ id: "big", name: "BIG", bytes: 92000, zones: 1, sha256: "00", boards: ["fm1", "smk"] });
  index.unshift(index.splice(2, 1)[0]);                // (VIBES first in the file: the editor still puts PIANO first)
  await ctx.route("**/samples/examples/**", (r) => {
    if (r.request().url().endsWith("?real")) return r.continue();
    const f = r.request().url().split("/").pop().split("?")[0];
    if (f === "index.json") return r.fulfill({ contentType: "application/json", body: JSON.stringify(index) });
    const d = files[f.replace(/\.bin$/, "")];
    return d ? r.fulfill({ contentType: "application/octet-stream", body: d }) : r.fulfill({ status: 404, body: "" });
  });
  const card = () => p.locator("section.card", { hasText: "Example samples" });
  await p.goto("http://localhost:8766/editor/?demo&fw=0.9"); await p.waitForTimeout(1200);
  await p.click('button[data-tab="users"]'); await p.waitForTimeout(1500);
  const txt = await card().textContent();
  t(/PIANO[\s\S]*VIBES[\s\S]*BASS/.test(txt), "the list: PIANO first, then the index's order");
  t(await card().locator("tr", { hasText: "PIANO" }).locator("input").isChecked(), "PIANO ticked by default");
  t(!(await card().locator("tr", { hasText: "VIBES" }).locator("input").isChecked()), "the rest unticked");
  t(/→ USR\d/.test(await card().locator("tr", { hasText: "PIANO" }).textContent()), "PIANO goes to a free slot");
  // USR2 taken by the person: never written over
  const before = await p.locator("section.card", { hasText: "Samples (USR)" }).textContent();
  await card().locator("tr", { hasText: "VIBES" }).locator("input").check(); await p.waitForTimeout(200);
  await card().locator("tr", { hasText: "BIG" }).locator("input").check(); await p.waitForTimeout(200);
  t(/no free slot/.test(await card().locator("tr", { hasText: "BIG" }).textContent()), "a set too big for every slot: said, not written");
  await card().locator("button", { hasText: "Install selected" }).click(); await p.waitForTimeout(6000);
  t(/PIANO → USR\d.*VIBES → USR\d/.test(dialogs.join(" ")) && !/BIG →/.test(dialogs.join(" ")), "asked first, with the slots: " + dialogs.join(" | "));
  t(/Example samples installed: 2/.test(await p.textContent("#msg")), "installed: " + await p.textContent("#msg"));
  const smp = await p.locator("section.card", { hasText: "Samples (USR)" }).textContent();
  t(/PIANO/.test(smp) && /VIBES/.test(smp), "the unit shows PIANO and VIBES in USR slots");
  t(/on USR\d/.test(await card().locator("tr", { hasText: "PIANO" }).textContent()), "PIANO now 'on USRn', no box");
  // the person's samples stayed (the demo's names before)
  for (const m of before.match(/USR\d[A-Z0-9 ]+?\d+\.\d s/g) || []) t(smp.includes(m.split(/\d+\.\d s/)[0].slice(4).trim()), "kept: " + m);
  // a damaged image (SHA-256 differs) is refused before writing
  files.bass = Buffer.from(files.bass); files.bass[600] ^= 0xFF;
  await card().locator("tr", { hasText: "BASS" }).locator("input").check(); await p.waitForTimeout(200);
  const nb = (await p.locator("section.card", { hasText: "Samples (USR)" }).textContent()).length;
  await card().locator("button", { hasText: "Install selected" }).click(); await p.waitForTimeout(2500);
  t(/could not be downloaded whole.*SHA-256/.test(await p.textContent("#msg")) && !/BASS/.test(await p.locator("section.card", { hasText: "Samples (USR)" }).textContent()), "damaged file refused: " + await p.textContent("#msg"));
  // SMK: only USR1, BASS (FM-1 only) not offered
  const p2 = await ctx.newPage(); p2.on("pageerror", (e) => errs.push(e.message)); p2.on("dialog", (d) => d.accept());
  await p2.goto("http://localhost:8766/editor/?demo&fw=0.9&board=1"); await p2.waitForTimeout(1200);
  await p2.click('button[data-tab="users"]'); await p2.waitForTimeout(1500);
  const c2 = await p2.locator("section.card", { hasText: "Example samples" }).textContent();
  t(!/BASS/.test(c2) && /PIANO/.test(c2), "SMK: sets for the SMK only");
  t(!/USR2/.test(c2), "SMK: only USR1 offered");
  // no examples published: said plainly
  // the site's own index on an SMK-37 (Elite, 2026-12-22): USR2 is a place too, where the unit has it (1.4 on)
  const pl = await p.evaluate(async () => { const { plan, forBoard } = await import("./js/examples.js"), ix = forBoard(await (await fetch("../samples/examples/index.json?real")).json(), 1), all = new Set(ix.map((x) => x.id));
    const one = (slots) => plan(ix, slots, new Set(["piano"])).map((o) => [o.k, o.why]).join();
    return [ix.every((x) => x.slots.join() === "0,1") && all.size, one([{ k: 0, name: "MINE", cap: 81920 }, { k: 1, name: null, cap: 77824 }]), one([{ k: 0, name: "MINE", cap: 81920 }])]; });
  t(pl.join("/") === "8/1,ok/,noSlot", "SMK-37, USR1 taken: PIANO to USR2 where there is one: " + pl.join("/"));
  const p3 = await b.newPage(); await p3.route("**/samples/examples/**", (r) => r.fulfill({ status: 404, body: "" }));
  await p3.goto("http://localhost:8766/editor/?demo&fw=0.9"); await p3.waitForTimeout(1200);
  await p3.click('button[data-tab="users"]'); await p3.waitForTimeout(1500);
  t(/No example samples for this version yet/.test(await p3.locator("section.card", { hasText: "Example samples" }).textContent()), "none published: said");
  t(errs.length === 0, "no page errors " + errs.join(" | "));
  await b.close();
  console.log(`examples: ${n} tests OK`);
})().catch((e) => { console.error(e); process.exit(1); });
