// SPDX-License-Identifier: GPL-3.0-only
// QA qa-sonidos: the Library tab against the demo FM-1 1.4.1: samples (valid, cancel, not audio, too long, erase), the FM6
// bank (a DX7 bank, broken .syx, one voice, tick fit / all, write + USER sounds made, clear, export), the counters, and
// the unit in SHOW (every write refused and said). Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-snd-library.cjs
const U = require("./qa-snd-util.cjs");
const fs = require("node:fs");
const { check } = U;
const smpRow = (p, k) => p.locator("section.card", { hasText: "Samples (USR)" }).locator("tr", { hasText: "USR" + k }).first();
const fmCard = (p) => p.locator("section.card", { hasText: "FM6 bank" }).first();
const nUsers = (p) => p.evaluate(async () => {
  const S = await import("./js/soundfile.js"), o = globalThis.__lnpDemo.objs;
  return [...o.keys()].filter((x) => x >= 52 && x < 69).reduce((n, id) => n + S.decodeUpBank3(o.get(id)).filter(Boolean).length, 0);
});
const counters = async (p) => { const t = await p.textContent("#uSum p.note"); const m = /(\d+) USER sound\(s\) on the unit, (\d+) place/.exec(t); return m ? [+m[1], +m[2]] : t; };
(async () => {
  fs.writeFileSync("/tmp/qa-tone.wav", U.wav(0.5));
  fs.writeFileSync("/tmp/qa-long.wav", U.wav(10, 22050, 1));
  fs.writeFileSync("/tmp/qa-notaudio.wav", "this is not audio at all, just text pretending to be a wav file");
  fs.writeFileSync("/tmp/qa-empty.wav", U.wav(0));
  const { b, p, errs, dialogs, answers } = await U.open("?demo&fw=1.4.1");
  await U.tab(p, "users", 4000);
  // ---- counters
  let c = await counters(p);
  check(Array.isArray(c) && c[0] === await nUsers(p) && c[0] + c[1] === 546, "Library counters: used = unit's, used + free = 546", c);
  // ---- a sample: Cancel writes nothing
  const w0 = await p.evaluate(() => globalThis.__lnpDemo.writes);
  answers.push(false);
  await smpRow(p, 1).locator("input[type=file]").setInputFiles("/tmp/qa-tone.wav"); await p.waitForTimeout(1500);
  check(await p.evaluate(() => globalThis.__lnpDemo.writes) === w0 && /\(empty\)/.test(await smpRow(p, 1).textContent()), "sample, Cancel: nothing written");
  // valid
  await smpRow(p, 1).locator("input[type=file]").setInputFiles("/tmp/qa-tone.wav"); await p.waitForTimeout(2500);
  check(/USR1: 0\.5 s sent/.test(await U.msg(p)), "sample sent, said", await U.msg(p));
  check(/QATONE/.test(await smpRow(p, 1).textContent()) && /0\.5 s/.test(await smpRow(p, 1).textContent()), "USR1 row: name and 0.5 s", await smpRow(p, 1).textContent());
  // not audio
  await smpRow(p, 2).locator("input[type=file]").setInputFiles("/tmp/qa-notaudio.wav"); await p.waitForTimeout(1500);
  check(/could not be read/.test(await U.msg(p)) && /\(empty\)/.test(await smpRow(p, 2).textContent()), "not audio: said, nothing written", await U.msg(p));
  // empty audio (0 frames)
  const nd0 = dialogs.length;
  await smpRow(p, 2).locator("input[type=file]").setInputFiles("/tmp/qa-empty.wav"); await p.waitForTimeout(2000);
  check(/could not be read|empty|silence|silencio/i.test(await U.msg(p)) || /\(empty\)/.test(await smpRow(p, 2).textContent()), "0-frame WAV: refused or nothing written", [await U.msg(p), dialogs.slice(nd0)]);
  console.log("     (0-frame WAV: " + JSON.stringify([await U.msg(p), dialogs.slice(nd0).map((d) => d.msg)]) + ")");
  // too long: the question says it is cut
  let nd = dialogs.length;
  await smpRow(p, 3).locator("input[type=file]").setInputFiles("/tmp/qa-long.wav"); await p.waitForTimeout(4000);
  check(/only the first 7\.0 s/.test((dialogs[nd] || {}).msg || ""), "10 s WAV to USR3: the question says only 7.0 s go", dialogs[nd]);
  const s3 = await smpRow(p, 3).textContent();
  const sec = +((/(\d+\.\d) s/.exec(s3) || [])[1]);
  check(sec > 0 && sec <= 7.0, "USR3 holds at most 7.0 s", s3);
  // erase: Cancel / OK
  answers.push(false);
  await smpRow(p, 1).locator("button.danger").click(); await p.waitForTimeout(1200);
  check(/QATONE/.test(await smpRow(p, 1).textContent()), "erase, Cancel: kept");
  await smpRow(p, 1).locator("button.danger").click(); await p.waitForTimeout(2500);
  check(/\(empty\)/.test(await smpRow(p, 1).textContent()) && /USR1 erased/.test(await U.msg(p)), "erase OK: USR1 empty, said");
  check(/0\.|[1-7]\.\d s/.test(await smpRow(p, 3).textContent()), "erase USR1 left USR3 alone");
  // ---- FM6: a broken .syx, one voice, a bank
  fs.writeFileSync("/tmp/qa-broken.syx", Buffer.from([0xF0, 0x43, 0x00, 0x09, 0x20, 0x00, 1, 2, 3, 0xF7]));
  fs.writeFileSync("/tmp/qa-random.syx", Buffer.from(Array.from({ length: 5000 }, (_, i) => (i * 37) & 0x7f)));
  for (const f of ["/tmp/qa-broken.syx", "/tmp/qa-random.syx"]) {
    await fmCard(p).locator("input[type=file]").setInputFiles(f); await p.waitForTimeout(1200);
    check(/no DX7 \/ FM6 voice/.test(await U.msg(p)) && await p.locator("#fx").count() === 0, "FM6 import " + f.split("/").pop() + ": said, no list", await U.msg(p));
  }
  const syx32 = await p.evaluate(async () => { const { FM6 } = await import("./js/fm6.js"); return Array.from(FM6.bankSysex(Array.from({ length: 32 }, (_, i) => FM6.factory(i % 8)))); });
  fs.writeFileSync("/tmp/qa-bank32.syx", Buffer.from(syx32));
  const syx1 = await p.evaluate(async () => { const { FM6 } = await import("./js/fm6.js"); return Array.from(FM6.singleSysex(FM6.factory(3))); });
  fs.writeFileSync("/tmp/qa-one.syx", Buffer.from(syx1));
  await fmCard(p).locator("input[type=file]").setInputFiles("/tmp/qa-one.syx"); await p.waitForTimeout(1200);
  check(await p.locator("#fx tbody tr").count() === 1 && await p.locator("#fx tbody input[type=checkbox]").isChecked(), "one voice: listed and ticked");
  check(/Write 1 to the bank/.test(await p.textContent("#fx")), "Write 1");
  await p.locator("#fx button", { hasText: "Discard" }).click(); await p.waitForTimeout(500);
  check(await p.locator("#fx").count() === 0, "Discard: list closed");
  await fmCard(p).locator("input[type=file]").setInputFiles("/tmp/qa-bank32.syx"); await p.waitForTimeout(1200);
  check(await p.locator("#fx tbody tr").count() === 32, "bank: 32 voices listed");
  await p.locator("#fx button", { hasText: "Tick as many as fit" }).click(); await p.waitForTimeout(300);
  const ticked = await p.locator("#fx tbody input[type=checkbox]:checked").count();
  const freeB = 27 - (await fmCard(p).locator("tr:not(.empty)", { hasText: /^B\d/ }).count());
  check(ticked === freeB, "Tick as many as fit = free B places", [ticked, freeB]);
  const tos = await p.$$eval("#fx tbody tr select", (s) => s.map((x) => x.value));
  check(new Set(tos).size === tos.length, "each ticked voice to a different B", tos);
  // write 3 only (untick all, tick 3)
  await p.locator("#fx button", { hasText: "Untick" }).click(); await p.waitForTimeout(200);
  for (let i = 0; i < 3; i++) await p.locator("#fx tbody input[type=checkbox]").nth(i).check();
  await p.waitForTimeout(200);
  const u0 = await nUsers(p);
  nd = dialogs.length;
  await p.locator("#fx button", { hasText: "Write 3 to the bank" }).click(); await p.waitForTimeout(8000);
  check(/Each one becomes a USER sound/.test((dialogs[nd] || {}).msg || "") && /B1.*B2.*B3/.test((dialogs[nd] || {}).msg || ""), "write 3: the question lists the 3 and says each becomes a USER sound", dialogs[nd]);
  check(await nUsers(p) === u0 + 3, "3 USER sounds made on the unit", [u0, await nUsers(p)]);
  c = await counters(p);
  check(c[0] === u0 + 3 && c[0] + c[1] === 546, "counters follow (used +3)", c);
  const bRows = await fmCard(p).locator("tr", { hasText: /^B\d/ }).count();
  check(bRows === 3, "FM6 bank shows 3 voices", bRows);
  check(/played by U\d+/.test(await fmCard(p).locator("tr", { hasText: /^B1/ }).textContent()), "B1 row says which USER sound plays it", await fmCard(p).locator("tr", { hasText: /^B1/ }).textContent());
  check(/24 free|24/.test(await fmCard(p).locator("p.note").last().textContent()), "FM6 free count 24", await fmCard(p).locator("p.note").last().textContent());
  // export the bank: the 3 voices come back
  const [dl] = await Promise.all([p.waitForEvent("download"), fmCard(p).locator("button", { hasText: "Export bank" }).click()]);
  const back = await p.evaluate(async (bytes) => { const { FM6 } = await import("./js/fm6.js"); return FM6.parseSysex(Uint8Array.from(bytes)).voices.map((v) => v.name); }, [...fs.readFileSync(await dl.path())]);
  check(back.filter((n) => !/^INIT VOICE/.test(n)).length === 3, "exported bank: the 3 voices (the rest INIT)", back.slice(0, 5));
  // clear B1: the question names the USER sound that plays it
  nd = dialogs.length;
  await fmCard(p).locator("tr", { hasText: /^B1/ }).locator("button.danger").click(); await p.waitForTimeout(2500);
  check(/U\d+/.test((dialogs[nd] || {}).msg || ""), "clear B1: the question names the USER sound that plays it", dialogs[nd]);
  check(await fmCard(p).locator("tr", { hasText: /^B\d/ }).count() === 2, "clear B1: 2 voices left");
  await U.shot(p, "library-after-fm6");
  // ---- SHOW: every write refused, said
  await p.evaluate(() => { globalThis.__lnpDemo.show = true; });
  const wS = await p.evaluate(() => globalThis.__lnpDemo.writes);
  await smpRow(p, 1).locator("input[type=file]").setInputFiles("/tmp/qa-tone.wav"); await p.waitForTimeout(2500);
  const mS = await U.msg(p);
  check(/SHOW/.test(mS), "SHOW: sample refused, SHOW said", mS);
  await fmCard(p).locator("tr", { hasText: /^B2/ }).locator("button.danger").click(); await p.waitForTimeout(2500);
  check(/SHOW/.test(await U.msg(p)), "SHOW: clear B2 refused, SHOW said", await U.msg(p));
  await U.tab(p, "sounds", 3000);
  await p.locator("#sb tbody tr", { hasText: "DEMO PAD" }).locator("select.kindsel").selectOption({ label: "BASS" }); await p.waitForTimeout(2500);
  check(/SHOW/.test(await U.msg(p)), "SHOW: USER type change refused, SHOW said", await U.msg(p));
  check(await p.locator("#sb tbody tr", { hasText: "DEMO PAD" }).locator("select.kindsel").evaluate((e) => e.selectedOptions[0].textContent) === "PAD", "SHOW: the type shown is still the unit's (PAD)");
  await p.locator("#sb tbody tr", { hasText: "DEMO PAD" }).locator("button.hear").click(); await p.waitForTimeout(2500);
  check(/SHOW/.test(await U.msg(p)), "SHOW: Hear says SHOW", await U.msg(p));
  check(await p.evaluate(() => globalThis.__lnpDemo.writes) === wS, "SHOW: nothing written");
  await U.shot(p, "library-show");
  await p.evaluate(() => { globalThis.__lnpDemo.show = false; });
  check(errs.filter((e) => !/DeviceError|EncodingError/.test(e)).length === 0, "no page errors (the device's refusals are logged on purpose)", errs);
  await b.close();
  U.done("qa-snd-library");
})().catch((e) => { console.error(e); process.exit(1); });
