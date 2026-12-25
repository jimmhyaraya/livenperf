// The editor doing what the unit does (Jim 2026-12-16): the Device tab (GLO), the MIDI import's part "where the sound
// is", live recording into a pattern, Duplicate on a USER sound, and Save as USER on a 1.4.1 song (QA Elite B3: the
// sound's real values, not the song's zeros). Needs Playwright and the editor served on :8766 (OUT=/tmp/pub/editor sh
// publish.sh, or docs/). Run: NODE_PATH=$(npm root -g) node web/editor/test/complete.cjs
const { chromium } = require("playwright");
const fs = require("node:fs");
const B = "http://localhost:8766/editor/";
let n = 0;
const t = (ok, what) => { if (!ok) { console.error("FAIL -", what); process.exit(1); } n++; console.log("ok -", what); };
const vlq = (v) => { const o = [v & 127]; while ((v >>= 7)) o.unshift((v & 127) | 128); return o; };
function smf(ppq, notes) {                                   // one track: [tick, dur, note, vel]
  const ev = [], all = [];
  for (const [at, d, nn, v] of notes) { all.push([at, 0x90, nn, v]); all.push([at + d, 0x80, nn, 0]); }
  all.sort((a, z) => a[0] - z[0] || (a[1] === 0x80 ? -1 : 1));
  let tt = 0; for (const [at, st, nn, v] of all) { ev.push(...vlq(at - tt), st, nn, v); tt = at; }
  ev.push(0, 0xFF, 0x2F, 0);
  return Buffer.from([...Buffer.from("MThd"), 0, 0, 0, 6, 0, 0, 0, 1, ppq >> 8, ppq & 255, ...Buffer.from("MTrk"), 0, 0, (ev.length >> 8) & 255, ev.length & 255, ...ev]);
}
(async () => {
  const b = await chromium.launch();
  const errs = [];
  const page = async (q, vp = { width: 1400, height: 1600 }) => {
    const p = await b.newPage({ viewport: vp }); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept(d.type() === "prompt" ? "COPY" : undefined));
    await p.addInitScript(() => {                           // (a Web MIDI keyboard the test plays: window.__key(n, on))
      const ins = new Map(), inp = { name: "Test keys", state: "connected", open: () => Promise.resolve(), addEventListener: (k, f) => ins.set(f, f), removeEventListener: (k, f) => ins.delete(f) };
      window.__key = (nn, on, ts) => { for (const f of ins.values()) f({ data: Uint8Array.from([on ? 0x90 : 0x80, nn, on ? 100 : 0]), timeStamp: ts ?? performance.now() }); };
      navigator.requestMIDIAccess = () => Promise.resolve({ inputs: new Map([["k", inp]]), outputs: new Map(), addEventListener() {} });
    });
    await p.goto(B + "?" + q); await p.waitForTimeout(1500); return p;
  };
  // 1. Device
  let p = await page("demo&fw=2.0");
  await p.click('#tabs button[data-tab="device"]'); await p.waitForTimeout(2000);
  const f = (lbl) => p.locator(`#main label.f:has(> span:text-is("${lbl}")) select, main label.f:has(> span:text-is("${lbl}")) select`).first();
  await f("SYNC").selectOption("2"); await p.waitForTimeout(400);
  t(await p.evaluate(() => globalThis.__lnpDemo.g[13]) === 2, "Device: SYNC TRS goes to the unit at once (SET scope 1)");
  await f("TIME").selectOption("6"); await p.waitForTimeout(400);
  t(await p.evaluate(() => globalThis.__lnpDemo.g[4]) === 6, "Device: FX > DLY TIME 1/8D at once");
  await f("LIGHTS").selectOption("3"); await p.waitForTimeout(800);
  t(await p.evaluate(() => { const o = globalThis.__lnpDemo.objs.get(1); return new DataView(o.buffer, o.byteOffset).getUint32(84, true) & 15; }) === 3, "Device: LIGHTS HIGH written in object 1 at once (Elite B13)");
  const vel = p.locator("section", { hasText: "GLO > VELO" });
  await vel.locator("tbody tr").first().locator("select").selectOption("4"); await vel.locator("button", { hasText: "Apply" }).click(); await p.waitForTimeout(800);
  t(await p.evaluate(() => globalThis.__lnpDemo.objs.get(97)[2]) === 4, "Device: VELO first engine FIXED written (object 97)");
  await f("TIPS").selectOption("0"); await p.waitForTimeout(200);
  t(/Save to FM-1 \(1\)/.test(await p.textContent("#bSend")), "Device: TIPS off counts as a change to Send");
  await p.click("#bSend"); await p.waitForTimeout(1500);
  t(await p.evaluate(() => (globalThis.__lnpDemo.objs.get(40)[5] & 2) === 2), "Device: TIPS off sent (rsv[0] bit 1)");
  await p.close();
  // 2. MIDI import: ghost low notes, a long silence, then a dense 16th arpeggio (as Jim's Solo.midi)
  const ppq = 480, notes = [[100, 2000, 34, 20], [8000, 3000, 34, 18], [15000, 1000, 35, 22]];
  const a0 = ppq * 4 * 20 + 90;                               // (bar 21, a little late)
  for (let i = 0; i < 32; i++) notes.push([a0 + i * 120, 110, [67, 71, 74, 78][i % 4], 100]);
  fs.writeFileSync("/tmp/solo-like.mid", smf(ppq, notes));
  p = await page("demo");
  await p.click('#tabs button[data-tab="patterns"]'); await p.waitForTimeout(400);
  await p.locator("table.pats tr").nth(3).locator("button", { hasText: "New pattern" }).click(); await p.waitForTimeout(300);
  await p.setInputFiles(".pat .patbar input[type=file]", "/tmp/solo-like.mid"); await p.waitForTimeout(600);
  const pc = (s, nn) => p.locator(`.pgrid [data-s="${s}"][data-n="${nn}"]`);
  t(/on st/.test(await pc(0, 67).getAttribute("class")) && /on st/.test(await pc(3, 78).getAttribute("class")) && await p.locator(".pgrid [data-n='34'].on").count() === 0,
    "MIDI: the part where the sound is, from its first note; the ghost notes and the silence left out");
  t(/bar 21 to bar 22/.test(await p.textContent(".patmsg")), "MIDI: says which bars it took: " + (await p.textContent(".patmsg")).slice(0, 80));
  await p.locator(".midrow label", { hasText: "Part to import" }).locator("select").selectOption("all"); await p.waitForTimeout(400);
  t(await p.locator(".pgrid [data-n='34'].st").count() + await p.locator(".patmsg").count() >= 1, "MIDI: the whole track still on offer");
  await p.close();
  // 2b. a part longer than 64 events (Solo.midi: 8 bars of 16ths): the first 4 bars here, the rest in a free pattern
  const long = [[100, 2000, 34, 20]], b0 = ppq * 4 * 10;
  for (let i = 0; i < 128; i++) long.push([b0 + i * 120, 110, [67, 71, 74, 78][i % 4] + (i >= 64 ? 12 : 0), 100]);
  fs.writeFileSync("/tmp/solo-long.mid", smf(ppq, long));
  p = await page("demo");
  await p.click('#tabs button[data-tab="patterns"]'); await p.waitForTimeout(400);
  await p.locator("table.pats tr").nth(5).locator("button", { hasText: "New pattern" }).click(); await p.waitForTimeout(300);
  await p.setInputFiles(".pat .patbar input[type=file]", "/tmp/solo-long.mid"); await p.waitForTimeout(800);
  const msg = await p.textContent(".patmsg");
  const m2 = /is in pattern (P\d+)/.exec(msg);
  t(!!m2, "MIDI long: says where the rest went: " + msg.slice(0, 160));
  const rowOf = async (lab) => p.locator("table.pats tr", { hasText: lab }).first().locator("td").nth(1).textContent();
  t(m2 && !/empty/i.test(await rowOf(m2[1])), "MIDI long: the rest pattern " + (m2 && m2[1]) + " is not empty: " + (m2 ? await rowOf(m2[1]) : ""));
  t(m2 && (await p.locator("table.pats tr").nth(5).textContent()).includes("→ " + m2[1]), "MIDI long: the first pattern chains to the rest (next pattern, 2.0)");
  await p.locator(".midrow label", { hasText: "A step" }).locator("select").selectOption({ label: "1/4" }); await p.waitForTimeout(500);
  t(m2 && /empty/i.test(await rowOf(m2[1])), "MIDI long: when all fits again, the rest pattern is emptied");
  await p.locator(".midrow label", { hasText: "A step" }).locator("select").selectOption({ label: "1/16" }); await p.waitForTimeout(500);
  const m3 = /is in pattern (P\d+)/.exec(await p.textContent(".patmsg"));
  t(m3 && m2 && m3[1] === m2[1], "MIDI long: re-importing does not take another pattern");
  await p.close();
  // 2b'. two phrases that repeat (Jim: Solo.midi is 4 bars twice): imported once, no second pattern
  const twice = [[100, 2000, 34, 20]];
  for (let i = 0; i < 128; i++) twice.push([b0 + i * 120, 110, [67, 71, 74, 78][i % 4] + (i % 64 === 9 ? 1 : 0) + (i === 64 + 20 ? 2 : 0), 100]);
  fs.writeFileSync("/tmp/solo-twice.mid", smf(ppq, twice));
  p = await page("demo");
  await p.click('#tabs button[data-tab="patterns"]'); await p.waitForTimeout(400);
  const freeBefore = await p.locator("table.pats tr", { hasText: "empty" }).count();
  await p.locator("table.pats tr").nth(6).locator("button", { hasText: "New pattern" }).click(); await p.waitForTimeout(300);
  await p.setInputFiles(".pat .patbar input[type=file]", "/tmp/solo-twice.mid"); await p.waitForTimeout(800);
  const mt = await p.textContent(".patmsg");
  t(/repeats it with 1 note/.test(mt) && await p.locator("table.pats tr", { hasText: "empty" }).count() === freeBefore - 1, "MIDI twice: the repeat imported once, no second pattern: " + mt.slice(0, 140));
  await p.locator(".midrow input[type=checkbox]").check(); await p.waitForTimeout(500);
  t(/is in pattern P\d+/.test(await p.textContent(".patmsg")), "MIDI twice: 'Keep the variation' chains the rest");
  await p.close();
  // 2c. QA Web: removing from the set / clearing a groove is undone in place; a second song with the same name is said
  p = await page("demo");
  const n0 = await p.locator("ol.list li").count(), first = await p.locator("ol.list li .nm").first().textContent();
  await p.locator("ol.list li").first().locator("button[aria-label^='Remove from']").click(); await p.waitForTimeout(200);
  t(await p.locator("ol.list li").count() === n0 - 1 && /left the (set|bank order)/.test(await p.textContent(".undo")), "Set: removed, with an Undo");
  await p.locator(".undo button").click(); await p.waitForTimeout(200);
  t(await p.locator("ol.list li").count() === n0 && (await p.locator("ol.list li .nm").first().textContent()) === first, "Set: Undo puts it back in its place");
  await p.locator("ol.list li").first().click(); await p.waitForTimeout(200);
  const nm = await p.inputValue("#song input[maxlength=\"12\"]");
  await p.locator("ol.list li").nth(1).click(); await p.waitForTimeout(200);
  await p.fill("#song input[maxlength=\"12\"]", nm); await p.locator("#song input[maxlength=\"12\"]").dispatchEvent("change"); await p.waitForTimeout(200);
  t(/Another (song|bank) is also called/.test(await p.textContent("#song")), "Song: a name another song has is said, not refused");
  await p.click('#tabs button[data-tab="grooves"]'); await p.waitForTimeout(300);
  const gcard = p.locator("section.card").filter({ has: p.locator("h2", { hasText: "Groove 1" }) });
  await gcard.locator("button.st").first().click(); await p.waitForTimeout(100);
  const on0 = await gcard.locator("button.st:not(.v0)").count();
  await gcard.locator("h2 button", { hasText: "Clear" }).click(); await p.waitForTimeout(200);
  t(/cleared/.test(await gcard.locator(".undo").textContent()), "Groove: cleared, with an Undo");
  await gcard.locator(".undo button").click(); await p.waitForTimeout(200);
  t(await gcard.locator("button.st:not(.v0)").count() === on0, "Groove: Undo brings its steps back");
  await p.close();
  // 3. Live recording: four notes on the beat after the count-in
  p = await page("demo");
  await p.click('#tabs button[data-tab="patterns"]'); await p.waitForTimeout(400);
  await p.locator("table.pats tr").nth(4).locator("button", { hasText: "New pattern" }).click(); await p.waitForTimeout(300);
  await p.locator(".pat .patbar button", { hasText: "Record live" }).click(); await p.waitForTimeout(200);
  await p.evaluate(async () => {                              // (120 BPM, 1/16: a step 125 ms; t0 = start + 2 s)
    const t0 = performance.now() + 1800;                       // (≈ the count-in's end: the notes are placed by their time)
    const at = (ms) => new Promise((r) => setTimeout(r, Math.max(0, t0 + ms - performance.now())));
    for (const [s, nn, l] of [[0, 60, 2], [4, 64, 1], [8, 67, 4], [12, 72, 1]]) { await at(s * 125); window.__key(nn, true); await at((s + l) * 125 - 20); window.__key(nn, false); }
  });
  await p.waitForTimeout(300);
  await p.locator(".patrec button", { hasText: "Done" }).click(); await p.waitForTimeout(300);
  const on = await p.$$eval(".pgrid .st", (els) => els.map((e) => e.dataset.n + "@" + e.dataset.s));
  const st = on.map((x) => +x.split("@")[1]).sort((a, z) => a - z);
  t(on.length === 4 && st[1] - st[0] === 4 && st[2] - st[1] === 4 && st[3] - st[2] === 4 && st[0] <= 1, "Live recording: 4 notes on the grid, a beat apart, as played: " + on.join(" "));
  await p.close();
  // 4. Duplicate a USER sound; 5. Save as USER on 1.4.1 = the real sound
  p = await page("demo&fw=1.4");
  await p.evaluate(() => localStorage.setItem("lnp.editor.sndview", "list")); await p.reload(); await p.waitForTimeout(2000);
  await p.click('#tabs button[data-tab="sounds"]'); await p.waitForTimeout(1500);
  const before = await p.locator("#sb tr", { hasText: "DEMO PAD" }).count();
  await p.locator("#sb tr", { hasText: "DEMO PAD" }).first().locator("button", { hasText: "Duplicate" }).click(); await p.waitForTimeout(1500);
  t(await p.locator("#sb tr", { hasText: "DEMO PAD" }).count() === before + 1 && /Copied to/.test(await p.textContent("#msg")), "Duplicate: a second DEMO PAD in a free USER place");
  await p.close();
  p = await page("demo&fw=1.4.1");
  await p.click('#tabs button[data-tab="set"]'); await p.waitForTimeout(1500);
  await p.locator("#sounds button", { hasText: "Save as USER..." }).first().click(); await p.waitForTimeout(800);
  await p.locator(".ubox.free").first().click(); await p.waitForTimeout(2500);
  const rec = await p.evaluate(() => { const D = globalThis.__lnpDemo; for (let id = 52; id < 70; id++) { const o = D.objs.get(id); if (!o || !o.length) continue; for (let r = 0; r < 42; r++) { const q = 4 + r * 90; if (o[q] === 0xA5 && String.fromCharCode(...o.subarray(q + 4, q + 16)).startsWith("COPY")) return Array.from(o.subarray(q + 18, q + 90)); } } return null; });
  t(rec && rec.filter((x) => x !== 0).length > 20, "Save as USER on a 1.4.1 song: the sound's values, not zeros (" + (rec ? rec.filter((x) => x !== 0).length : "none") + " non-zero)");
  await p.close();
  t(errs.length === 0, "no page errors " + errs.join(" | "));
  console.log(`complete: ${n} tests OK`); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
