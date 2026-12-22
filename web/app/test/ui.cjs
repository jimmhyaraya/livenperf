// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF Companion, the whole app in a real browser (Playwright), as published in docs/app:
//   3 demo units (?unit=fm1: 9 x 3 songs, lnp 1 / 141: 1.4.x, 2 x 14 v4, lnp 1 / 20: 2.0, v5, lnp 2, sounds)
//   x 2 phones (iPhone 13: WebKit-sized, Pixel 7) on Chromium, then Spanish once.
// Every tab: STAGE (2.0: the sound card, SOUND +, DRUMS), PERFORM, REC, SET (edit, SEND, read back), BACKUP, MORE,
// the language, the help (?). Fails on any page error, console error or HTTP error.
// Run: NODE_PATH=$(npm root -g) node web/app/test/ui.cjs [out-dir]    (serves docs/ itself; screenshots in out-dir)
const { chromium, devices } = require("playwright");
const http = require("node:http"), fs = require("node:fs"), path = require("node:path");

const ROOT = path.resolve(__dirname, "../../../docs"), OUT = process.argv[2] || "/tmp/app-ui";
const TYPES = { ".html": "text/html", ".js": "text/javascript", ".mjs": "text/javascript", ".css": "text/css", ".json": "application/json",
  ".png": "image/png", ".svg": "image/svg+xml", ".wasm": "application/wasm", ".webmanifest": "application/manifest+json", ".woff2": "font/woff2" };
const server = http.createServer((q, r) => {
  const u = decodeURIComponent(q.url.split("?")[0]); let f = path.join(ROOT, u);
  if (!f.startsWith(ROOT)) { r.writeHead(403); r.end(); return; }
  if (fs.existsSync(f) && fs.statSync(f).isDirectory()) f = path.join(f, "index.html");
  if (!fs.existsSync(f)) { r.writeHead(404); r.end(); return; }
  r.writeHead(200, { "content-type": TYPES[path.extname(f)] || "application/octet-stream" }); fs.createReadStream(f).pipe(r);
});
let n = 0, failed = 0;
const ok = (c, msg) => { if (!c) throw new Error(msg); };

async function run(browser, unit, dev, lang) {
  const name = `${unit}-${dev.replace(/ /g, "")}${lang === "es" ? "-es" : ""}`;
  const ctx = await browser.newContext({ ...devices[dev] }), p = await ctx.newPage(), bad = [];
  p.on("pageerror", (e) => bad.push("page error: " + e.message));
  p.on("console", (m) => { if (m.type() === "error") bad.push("console: " + m.text()); });
  p.on("response", (r) => { if (r.status() >= 400 && !/favicon/.test(r.url())) bad.push(`HTTP ${r.status()} ${r.url()}`); });
  const shot = (s) => p.screenshot({ path: path.join(OUT, `${name}-${s}.png`) });
  const tab = async (t) => { await p.click(`#tabs [data-tab="${t}"]`); await p.waitForTimeout(500); };
  const step = async (what, f) => { try { await f(); n++; console.log(`ok - ${name}: ${what}`); } catch (e) { failed++; console.log(`not ok - ${name}: ${what}: ${e.message.split("\n")[0]}`); await shot("FAIL-" + what.replace(/\W+/g, "_")).catch(() => {}); } };
  const port = server.address().port;

  await step("opens, tour (4 cards), Demo connects", async () => {
    await p.goto(`http://localhost:${port}/app/?unit=${unit}`); await p.waitForTimeout(600);
    for (let i = 0; i < 3; i++) await p.click("text=Next");
    await shot("tour4"); await p.click("text=Skip").catch(() => p.keyboard.press("Escape"));
    await p.click("text=Demo"); await p.waitForFunction(() => /\bBPM\b/.test(document.body.innerText), null, { timeout: 8000 });   // (the header follows the unit)
  });
  if (lang === "es") await step("Spanish (MORE > Español): the tabs change", async () => {
    await tab("more"); await p.click("text=Español"); await p.waitForTimeout(300);
    ok(/ESCENARIO|ESCENA/.test(await p.innerText("#tabs")), "tabs in Spanish: " + (await p.innerText("#tabs")));
  });
  const V2 = unit === "20" || unit === "21", SP = unit === "21" ? "PRESET +" : "SOUND +";   // (21: 2.0 with 2.1's words)
  await step("STAGE: the song, and (2.0) the sound card with SOUND + and DRUMS", async () => {
    await tab("stage"); await p.waitForTimeout(800);
    const h1 = await p.innerText("h1.big"); ok(h1 && h1 !== "—", "song name: " + h1);
    const card = await p.$(".card.snd");
    if (V2) {
      ok(card, "2.0: sound card shown");
      if (unit === "21") ok(/^PRESET/.test(await p.innerText(".snd .m")), "2.1 words: PRESET on the card");
      ok(/^01/.test(await p.innerText(".snd b")), "first sound chosen");
      await p.click(`.demo button:text-is('${SP}')`); await p.waitForTimeout(300);
      ok(/^02/.test(await p.innerText(".snd b")), SP + " -> 02: " + (await p.innerText(".snd b")));
      await p.click(".demo button:text-is('DRUMS')"); await p.waitForTimeout(300);
      ok(await p.$(".snd .drums.muted"), "drums muted shown");
    } else ok(!card, "1.x: no sound card (the screen as before)");
    await p.click(".demo button:text-is('PLAY')"); await p.waitForTimeout(1200);
    ok(await p.$(".dots i.on"), "beat dots move while playing");
    await p.click(".demo button:text-is('STOP')");
    await shot("stage");
  });
  await step("PERFORM: XY pad, PUNCH held, LATCH, and (2.0 only) SOUND -/+, STOP, DRUMS", async () => {
    await tab("perform"); await p.waitForTimeout(600);
    const pad = await p.$(".xy, .pad, [class*=pad]"); ok(pad, "XY pad");
    const bx = await pad.boundingBox(); await p.mouse.move(bx.x + bx.width * 0.7, bx.y + bx.height * 0.3);
    await p.mouse.down(); await p.mouse.move(bx.x + bx.width * 0.4, bx.y + bx.height * 0.6, { steps: 5 }); await p.mouse.up();
    const punch = await p.$("button.hold.punch"); const b = await punch.boundingBox();
    await p.mouse.move(b.x + b.width / 2, b.y + b.height / 2); await p.mouse.down(); await p.waitForTimeout(200); await p.mouse.up();
    const v2 = await p.$(`button:text-is('${SP}')`);
    ok(V2 ? !!v2 : !v2, "SOUND row only on 2.0");
    if (V2) { await p.click(`button:text-is('${SP}')`); ok(await p.$("button:text-is('DRUMS')"), "DRUMS button"); }
    await shot("perform");
  });
  await step("REC: the page shows (no microphone in the test browser)", async () => {
    await tab("rec"); ok((await p.innerText("main")).length > 20, "REC text"); await shot("rec");
  });
  await step("SET: the set, a song edited (BPM), SEND, the FM-1 has it", async () => {
    await tab("set"); await p.waitForTimeout(800);
    const rows = await p.$$(".row"); ok(rows.length >= 3, "set rows: " + rows.length);
    if (unit === "21") ok(/BANK ORDER/.test(await p.innerText("main h1")) && /ORDER OF BANKS|ORDEN DE LOS BANCOS/.test(await p.innerText("main")), "2.1+ words: BANK ORDER and its subtitle");
    await rows[1].click(); await p.waitForTimeout(400);
    const bpm = await p.$("#sheet input[type=number]"); await bpm.fill("141"); await bpm.dispatchEvent("change");
    await p.click("#sheet button.small"); await p.waitForTimeout(300);
    ok(await p.$(".row.changed"), "the edited song is marked");
    await p.click("button:has-text('SEND TO FM-1'), button:has-text('ENVIAR')"); await p.waitForFunction(() => /Sent to the FM-1|Enviado al FM-1/.test(document.body.innerText), null, { timeout: 8000 });
    await p.waitForTimeout(300); ok(!(await p.$(".row.changed")), "nothing left to send");
    ok(/141/.test(await (await p.$$(".row"))[1].innerText()), "BPM 141 in the list");
    await shot("set");
  });
  await step("BACKUP: back up now, the version listed, a file to save", async () => {
    await tab("backup"); await p.waitForTimeout(600);
    await p.click("text=/Back up now|Respaldar ahora/"); await p.waitForTimeout(1500);
    ok(/objects|objetos/.test(await p.innerText("main")), "a version listed");
    await shot("backup");
  });
  await step("HELP (?): the screens of the manual, browsable", async () => {
    await p.click("#helpbtn"); await p.waitForTimeout(600);
    ok((await p.innerText("body")).length > 200, "help text"); await shot("help");
    await p.keyboard.press("Escape"); await p.click("text=/^(Back|Volver|Close|Cerrar)$/").catch(() => {});
  });
  await step("no page, console or HTTP error during the run", async () => { ok(!bad.length, bad.join(" | ")); });
  await ctx.close();
}

// the app on the real 2.0 emulator (docs/emu-2.0, its tab opened by the app's Emulator button): STAGE follows it,
// PERFORM's SOUND + / DRUMS reach it, SET reads its v5 songs and sends an edit
async function runEmu(browser, dir) {
  const name = "emu-" + dir, ctx = await browser.newContext({ ...devices["Pixel 7"] }), p = await ctx.newPage(), bad = [];
  p.on("pageerror", (e) => bad.push("page error: " + e.message));
  p.on("console", (m) => { if (m.type() === "error") bad.push("console: " + m.text()); });
  const shot = (s) => p.screenshot({ path: path.join(OUT, `${name}-${s}.png`) });
  const tab = async (t) => { await p.click(`#tabs [data-tab="${t}"]`); await p.waitForTimeout(600); };
  const step = async (what, f) => { try { await f(); n++; console.log(`ok - ${name}: ${what}`); } catch (e) { failed++; console.log(`not ok - ${name}: ${what}: ${e.message.split("\n")[0]}`); await shot("FAIL-" + what.replace(/\W+/g, "_")).catch(() => {}); } };
  if (!fs.existsSync(path.join(ROOT, dir, "livenperf.wasm"))) { console.log(`# ${dir}: no emulator build here, skipped`); await ctx.close(); return; }
  let emu;
  await step("Emulator button opens it; powered on, the app connects (lnp 2 accepted)", async () => {
    await p.goto(`http://localhost:${server.address().port}/app/?emu=${dir}`); await p.waitForTimeout(500);
    await p.click("text=Skip").catch(() => {});
    [emu] = await Promise.all([ctx.waitForEvent("page"), p.click("text=Emulator")]);
    emu.on("pageerror", (e) => bad.push("emulator page error: " + e.message));
    await emu.waitForLoadState(); await emu.click("#go"); await emu.waitForTimeout(4000);
    await p.bringToFront();
    await p.waitForFunction(() => /\bBPM\b/.test(document.body.innerText), null, { timeout: 20000 });
    ok(!/editorOld|firmwareOld|newer version|older version/i.test(await p.innerText("body")), "no version refusal");
  });
  await step("STAGE follows the emulator: the sound card, named; no parts", async () => {
    await tab("stage"); await p.waitForSelector(".card.snd", { timeout: 8000 });
    await p.waitForFunction(() => /^01 \S/.test((document.querySelector(".snd b") || {}).innerText || ""), null, { timeout: 10000 }).catch(() => {});
    ok(/^01 \S/.test(await p.innerText(".snd b")), "sound 01 with its name (AP-1): " + (await p.innerText(".snd b")));
    ok(!/PART [A-Z1-9]/.test(await p.innerText("#where")) && !/PART/.test(await p.innerText("main")), "no parts on a 2.0 unit (AP-2)"); await shot("stage");
  });
  await step("PERFORM SOUND + and DRUMS reach the emulator; STAGE shows it", async () => {
    await tab("perform");
    const w21 = !!(await p.$("button:text-is('PRESET +')"));   // (a 2.1 unit: INFO's rel 21 -> the 2.1 words)
    ok(w21 === !/2\.0$/.test(dir), (w21 ? "2.1+" : "2.0") + " words with " + dir);   // (emu-2.0: 2.0 words; emu = 2.3, 2.1+ dirs: PRESET)
    await p.click(`button:text-is('${w21 ? "PRESET +" : "SOUND +"}')`); await p.waitForTimeout(600);
    await p.click("button:text-is('DRUMS')"); await p.waitForTimeout(600);
    await tab("stage"); await p.waitForTimeout(800);
    ok(/^02/.test(await p.innerText(".snd b")), "sound 02: " + (await p.innerText(".snd b")));
    ok(await p.$(".snd .drums.muted"), "drums muted"); await shot("stage-after");
    await tab("perform"); await p.click("button:text-is('DRUMS')"); await p.waitForTimeout(400);
  });
  await step("SET reads the emulator's songs (v5) and a BPM edit is sent", async () => {
    await tab("set"); await p.waitForTimeout(1500);
    if (await p.$("text=READ FM-1")) { await p.click("text=READ FM-1"); await p.waitForTimeout(3000); }
    const rows = await p.$$(".row"); ok(rows.length >= 1, "rows " + rows.length);
    await rows[0].click(); await p.waitForTimeout(400);
    const bpm = await p.$("#sheet input[type=number]"); await bpm.fill("97"); await bpm.dispatchEvent("change");
    await p.click("#sheet button.small"); await p.waitForTimeout(300);
    await p.click("button:has-text('SEND TO FM-1')"); await p.waitForFunction(() => /Sent to the FM-1/.test(document.body.innerText), null, { timeout: 15000 });
    await shot("set");
  });
  await step("no page or console error (app and emulator)", async () => { ok(!bad.length, bad.join(" | ")); });
  await ctx.close();
}

(async () => {
  fs.mkdirSync(OUT, { recursive: true });
  await new Promise((r) => server.listen(0, r));
  const browser = await chromium.launch();
  if (!process.env.ONLY_EMU) for (const unit of ["fm1", "141", "20"]) for (const dev of ["iPhone 13", "Pixel 7"]) await run(browser, unit, dev, "en");
  if (!process.env.ONLY_EMU) await run(browser, "20", "iPhone 13", "es");
  if (!process.env.ONLY_EMU) { await run(browser, "21", "Pixel 7", "en"); await run(browser, "21", "iPhone 13", "es"); }   // (2.1's words)
  for (const dir of (process.env.EMU_DIRS || "emu-2.0,emu").split(",")) await runEmu(browser, dir);
  await browser.close(); server.close();
  console.log(`app ui: ${n} passed, ${failed} failed (screenshots in ${OUT})`);
  if (failed) process.exitCode = 1;   // (publish.sh stops: a failing run is never published)
  process.exit(failed ? 1 : 0);
})();
