// SPDX-License-Identifier: GPL-3.0-only
// (QW-26-4) a J-DX7 sound of 2.6 with one of its voices F9..F16, opened on a unit of 2.5 (the demo): the voice comes with it.   BASE=http://localhost:8766/editor/ node test/voices26.cjs
const { chromium } = require("playwright"), assert = require("node:assert/strict");
(async () => {
  const b = await chromium.launch(), p = await b.newPage(), said = []; let slot = "20";
  p.on("dialog", (d) => { said.push(d.message()); d.type() === "prompt" ? (slot ? d.accept(slot) : d.dismiss()) : d.accept(); });
  await p.goto((process.env.BASE || "http://localhost:8766/editor/") + "?demo&fw=2.5"); await p.waitForTimeout(2500);
  await p.click('#tabs button[data-tab="sounds"]'); await p.waitForTimeout(1500);
  const v = new Array(72).fill(0); v[0] = 104; v[71] = 37;                       // F11
  const f = { format: "livenperf-sound", version: 1, from: { firmware: "2.6", board: 0, pcount: 72, pe0: 64 }, sounds: [{ name: "ELEVEN", kind: 1, engine: "J-DX7", np: 72, p: v, x: new Array(24).fill(0) }] };
  const put = async () => { said.length = 0; await p.locator("#sb input[type=file]").first().setInputFiles({ name: "a.lnpsound", mimeType: "application/json", buffer: Buffer.from(JSON.stringify(f)) }); await p.waitForTimeout(2500); return p.textContent("#msg"); };
  const m1 = await put(); assert.ok(said.some((x) => /F11/.test(x) && /B1-B27/.test(x)), said.join("|")); assert.match(m1, /B20/);
  slot = ""; const m2 = await put(); assert.match(m2, /F11/); assert.match(m2, /F1 instead/);
  console.log("voices26: OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
