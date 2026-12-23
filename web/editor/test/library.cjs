// SPDX-License-Identifier: GPL-3.0-only
// The Library tab and sounds that bring their sample / FM6 patch, in a browser against the demo unit (js/mock.js), as a
// person uses them. Needs Playwright and docs/ served on :8766. Run: NODE_PATH=$(npm root -g) node web/editor/test/library.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const fs = require("node:fs");
// a WAV: 0.5 s of a 220 Hz tone at 44.1 kHz, 16-bit stereo
function wav() {
  const n = 22050, b = Buffer.alloc(44 + n * 4);
  b.write("RIFF", 0); b.writeUInt32LE(36 + n * 4, 4); b.write("WAVE", 8); b.write("fmt ", 12); b.writeUInt32LE(16, 16);
  b.writeUInt16LE(1, 20); b.writeUInt16LE(2, 22); b.writeUInt32LE(44100, 24); b.writeUInt32LE(44100 * 4, 28); b.writeUInt16LE(4, 32); b.writeUInt16LE(16, 34);
  b.write("data", 36); b.writeUInt32LE(n * 4, 40);
  for (let i = 0; i < n; i++) { const v = Math.round(Math.sin(2 * Math.PI * 220 * i / 44100) * 20000); b.writeInt16LE(v, 44 + 4 * i); b.writeInt16LE(v, 46 + 4 * i); }
  return b;
}
(async () => {
  fs.writeFileSync("/tmp/lnp-tone-A3.wav", wav());
  const b = await chromium.launch(); const ctx = await b.newContext({ acceptDownloads: true });
  const p = await ctx.newPage(); const errs = []; p.on("pageerror", (e) => errs.push(e.message));
  const answers = [];                                  // (prompts answered in order; confirms: OK)
  p.on("dialog", (d) => d.accept(d.type() === "prompt" ? (answers.shift() ?? d.defaultValue()) : undefined));
  await p.goto("http://localhost:8766/editor/?demo&fw=0.9"); await p.waitForTimeout(1200);
  await p.click('button[data-tab="users"]'); await p.waitForTimeout(800);
  const msg = () => p.textContent("#msg");
  // a sample to USR2
  await p.locator("section.card", { hasText: "Samples (USR)" }).locator("tr", { hasText: "USR2" }).locator("input[type=file]").setInputFiles("/tmp/lnp-tone-A3.wav");
  await p.waitForTimeout(1500);
  assert.match(await msg(), /USR2: 0\.5 s sent/, "sample sent");
  assert.match(await p.locator("section.card", { hasText: "Samples (USR)" }).locator("tr", { hasText: "USR2" }).textContent(), /LNPTONEA|TONE/i);
  // a DX7 bank -> the FM6 bank (OK: replace from B1)
  const syx = await p.evaluate(async () => { const { FM6 } = await import("./js/fm6.js"); return Array.from(FM6.bankSysex([FM6.factory(0), FM6.factory(2), FM6.factory(5)])); });
  fs.writeFileSync("/tmp/lnp-bank.syx", Buffer.from(syx));
  await p.locator("section.card", { hasText: "FM6 bank" }).locator("input[type=file]").setInputFiles("/tmp/lnp-bank.syx");
  await p.waitForTimeout(1000);
  await p.locator("#fx button", { hasText: "Replace the bank with these" }).click();
  await p.waitForTimeout(1500);
  assert.match(await msg(), /32 FM6 voice|27 FM6 voice|USER sound\(s\) made that play them/, "bank written: " + await msg());
  assert.match(await p.locator("section.card", { hasText: "FM6 bank" }).textContent(), /TINE EP/);
  // a song's sound on SAMPLE playing USR2: Export takes the sample along
  await p.click('button[data-tab="set"]'); await p.waitForTimeout(500);
  await p.locator('#sounds button:has-text("Edit")').first().click(); await p.waitForTimeout(1500);
  await p.locator(".sed select[aria-label=\"Engine\"]").selectOption({ label: "SAMPLE" }); await p.waitForTimeout(1500);
  await p.locator(".sed label:has(> span:text-is(\"SET\")) select").selectOption({ label: "USR2" }); await p.waitForTimeout(800);
  const [dl] = await Promise.all([p.waitForEvent("download"), (async () => { await p.locator(".sed .backbtn").click(); await p.waitForTimeout(1500); await p.locator('#sounds tbody tr button:has-text("Export")').first().click(); })()]);
  await dl.saveAs("/tmp/lnp-with-sample.lnpsound");
  const f = JSON.parse(fs.readFileSync("/tmp/lnp-with-sample.lnpsound", "utf8"));
  assert.equal(f.sounds[0].engine, "SAMPLE"); assert.equal(f.sounds[0].attach.length, 1); assert.equal(f.sounds[0].attach[0].from, "USR2");
  assert.match(await msg(), /With them: USR2/);
  // Done; erase USR2, then import the file into the song: the sample goes to USR3 (the prompt), the sound names USR3
  answers.push("3");   // (the editor was closed with its own back button above: it is a view of its own now)
  await p.locator('#sounds input[type=file]').setInputFiles("/tmp/lnp-with-sample.lnpsound"); await p.waitForTimeout(2500);
  assert.match(await msg(), /placed in USR3/, await msg());
  // the new sound plays USR3 now (relinked): open it
  await p.locator('#sounds button:has-text("Edit")').last().click(); await p.waitForTimeout(2000);
  assert.equal(await p.locator(".sed label:has(> span:text-is(\"SET\")) select").evaluate((e) => e.options[e.selectedIndex].text), "USR3");
  await p.locator('.sed button:has-text("Done")').click(); await p.waitForTimeout(800);
  await p.click('button[data-tab="users"]'); await p.waitForTimeout(1500);
  assert.match(await p.locator("section.card", { hasText: "Samples (USR)" }).locator("tr", { hasText: "USR3" }).textContent(), /TONE/i);
  assert.deepEqual(errs, []);
  console.log("library: OK (samples, FM6 bank, a sound with its sample out and back)");
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
