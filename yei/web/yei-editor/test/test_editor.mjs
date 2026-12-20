// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
// The Yei Edition preset editor (web/yei-editor) in a real browser (Playwright, Chromium) against the mock device
// (mockdev.mjs: the firmware's own handler of the Yei commands on a simulated flash), through a fake
// navigator.requestMIDIAccess injected in the page. Covers: connect, the list, reorder (drag and drop, Top, down) +
// write + read back, back to factory (one), reset all, backup -> reset all -> restore -> identical.
//   node web/yei-editor/test/test_editor.mjs [screenshot.png]
// Playwright: the "playwright" package (or PLAYWRIGHT=/path/to/playwright); the browser: CHROME=/path, else
// /usr/bin/google-chrome when there, else Playwright's own Chromium.
import { readFileSync, existsSync, mkdirSync } from "node:fs";
import { join, extname, dirname } from "node:path";
import { buildMock, startMock, YEI_ROOT } from "./mockdev.mjs";
import { Link, YeiDevice, CMD, b14 } from "../yei-proto.js";

let pw;
try { pw = await import("playwright"); }
catch { pw = await import(join(process.env.PLAYWRIGHT || "/opt/node-tools/node_modules/playwright", "index.mjs")); }
const chrome = process.env.CHROME || (existsSync("/usr/bin/google-chrome") ? "/usr/bin/google-chrome" : undefined);

let fails = 0;
const ok = (c, what) => { console.log(`yei editor: ${what.padEnd(96)} ${c ? "ok" : "FAIL"}`); if (!c) fails++; return c; };

const PAGE_DIR = join(YEI_ROOT, "web", "yei-editor");
const mock = startMock(buildMock());
/* direct requests from the test (seeding, snapshots): only while the page is idle */
let direct = null;
const directDev = new YeiDevice(new Link((d) => mock.send(d), { timeout: 3000 }));
async function viaDirect(f) {
  direct = directDev;
  try { return await f(directDev); } finally { direct = null; }
}
let toPage = () => {};
mock.onFrame((f) => (direct ? direct.link.receive(f) : toPage(f)));

/* the device's state: the whole order and every user's version, byte for byte */
const snapshot = () => viaDirect(async (d) => {
  const o = await d.orderGet(), l = await d.list(), recs = [];
  for (const e of l) recs.push([e.preset, (await d.get(e.preset)).rec.join(",")]);
  return JSON.stringify({ custom: o.custom, order: o.order, recs });
});

/* seed: a few user's versions (the record: YEI_GET's of a preset without one, with its synth's engine and a name) */
const SEED = [[0, 13, "MY BRASS"], [256, 14, "MY BASS"], [386, 7, "MY ORGAN"], [448, 16, "MY DUAL"]];
await viaDirect(async (d) => {
  await d.pcount();
  const blank = (await d.get(1)).rec;                         // engine 0, name "", values, pattern, kind, category
  const tail = blank.slice(2);                                // after engine and the empty name's 0
  const rec = (eng, nm) => [eng, ...[...nm].map((c) => c.charCodeAt(0)), 0, ...tail];
  const raw = await d.link.request(CMD.PUT, [...b14(1), ...rec(13, "RAW")]);
  const rawBack = (await d.get(1)).rec;
  const back = await d.link.request(CMD.PUT, [...b14(1), ...rawBack]);   // (stored: its values in range now)
  ok(raw[2] === 0 && back[2] === 0 && (await d.get(1)).rec.join(",") === rawBack.join(","),
    "protocol: a YEI_GET record sent back as it is (kind 0, category, no hi bytes) is taken (rc 0), read back the same");
  const r0 = rawBack, old = [...r0.slice(0, -1), ...new Array(16).fill(0), r0[r0.length - 1]];
  const oldRc = (await d.link.request(CMD.PUT, [...b14(2), ...old]))[2];
  ok(oldRc === 0 && (await d.get(2)).rec.join(",") === r0.join(","),
    "protocol: UP_PUT's form (kind 0, 16 zero hi bytes, category) still taken, read back as YEI_GET's");
  ok(d.toPut(r0).join(",") === r0.join(","), "toPut: a YEI_GET record goes out as it is");
  ok((await d.reset(1)) === 0 && (await d.reset(2)) === 0, "protocol: those two back to factory (YEI_RESET)");
  for (const [p, e, n] of SEED) ok((await d.put(p, rec(e, n))) === 0, `seed: YEI_PUT ${p} "${n}" (engine ${e})`);
  ok((await d.put(257, rec(13, "WRONG"))) === 1, "seed: a J-106 sound refused on a J-MONO preset (rc 1: the real ys_fits)");
  const inf = await d.info();
  ok(inf.presets === 832 && inf.edited === 4 && !inf.custom, `mock: YEI_INFO presets ${inf.presets}, edited ${inf.edited}, natural order`);
});

const browser = await pw.chromium.launch({ executablePath: chrome, headless: true });
const ctx = await browser.newContext({ acceptDownloads: true, viewport: { width: 1280, height: 900 } });
const page = await ctx.newPage();
page.on("pageerror", (e) => ok(false, "page error: " + e.message));
await page.exposeFunction("__mockSend", (arr) => { mock.send(arr); });
toPage = (f) => { page.evaluate((fr) => window.__mockDeliver(fr), f).catch(() => {}); };
await page.addInitScript(() => {
  const input = { id: "yei-in", name: "LIVEnPERF Yei (mock)", type: "input", state: "connected", onmidimessage: null, open: async () => {} };
  const other = { id: "other-in", name: "Other synth", type: "input", state: "connected", onmidimessage: null };
  const output = { id: "yei-out", name: "LIVEnPERF Yei (mock)", type: "output", state: "connected", send: (d) => window.__mockSend(Array.from(d)) };
  const access = { sysexEnabled: true, inputs: new Map([[other.id, other], [input.id, input]]), outputs: new Map([[output.id, output]]), onstatechange: null };
  window.__mockDeliver = (f) => { if (input.onmidimessage) input.onmidimessage({ data: Uint8Array.from(f) }); };
  Object.defineProperty(navigator, "requestMIDIAccess", { value: async () => access, configurable: true });
});
const TYPES = { ".html": "text/html", ".js": "text/javascript", ".json": "application/json", ".css": "text/css" };
await page.route("http://yei.test/**", (route) => {
  const p = new URL(route.request().url()).pathname.replace(/^\/$/, "/index.html");
  const f = join(PAGE_DIR, p);
  if (!f.startsWith(PAGE_DIR) || !existsSync(f)) return route.fulfill({ status: 404, body: "" });
  route.fulfill({ status: 200, contentType: TYPES[extname(f)] || "application/octet-stream", body: readFileSync(f) });
});

const rows = () => page.$$eval("#list li", (l) => l.map((li) => ({ p: +li.dataset.p, text: li.querySelector(".nm").textContent,
  lbl: li.querySelector(".syn").textContent + " " + li.querySelector(".lbl").textContent, edited: !!li.querySelector(".tag") })));
const statusText = () => page.textContent("#status");
const waitStatus = (re) => page.waitForFunction((s) => new RegExp(s).test(document.getElementById("status").textContent), re.source, { timeout: 20000 });
const confirmDlg = async () => { await page.waitForSelector("dialog[open]"); await page.click("#dlgYes"); };

try {
  /* connect */
  await page.goto("http://yei.test/");
  await page.waitForFunction(() => document.getElementById("inSel").options.length > 1);
  ok(await page.$eval("#inSel", (s) => s.value) === "yei-in", "connect: the device's input port picked by its name (another port listed too)");
  await page.click("#connect");
  await waitStatus(/Connected: 4 edited/);
  ok(/YEI-MOCK/.test(await page.textContent("#iVer")) && /4 of 128/.test(await page.textContent("#iEdited")) &&
     /natural/.test(await page.textContent("#iOrder")), "connect: INFO and YEI_INFO shown (version, 4 of 128 edited, natural order)");

  /* the list */
  let r = await rows();
  ok(r.length === 256 + 8 * 24 + 32, `list: every preset (${r.length}: A-D 256, M P O E Z H R T 24 each, U 32)`);
  ok(r[0].lbl === "J-106 1" && r[63].lbl === "J-106 64" && r[64].lbl === "J-106 65" && r[255].lbl === "J-106 256" &&
     r[256].lbl === "J-MINI 1" && r[256 + 48].lbl === "J-FISA 1" && r[r.length - 1].lbl === "USER 32" && r[r.length - 32].lbl === "USER 1",
     "list (Yei 0.3): each synth numbered 1..N in a row (J-106 1..256), USER 1..32, in the natural order");
  ok(r[1].text === "Brass Swell" && r.find((x) => x.lbl === "J-MINI 2").text === "Mini Lead" && r.find((x) => x.lbl === "J-FISA 1").text === "Garage Org",
     "list: factory names from the firmware (names.js)");
  ok(r.filter((x) => x.edited).map((x) => x.lbl).join() === "J-106 1,J-MINI 1,J-FISA 3,J-C80 1" && /MY BRASS.*EDITED.*factory: Brass/.test(r[0].text),
     "list: the 4 edited presets tagged EDITED with their stored names (YEI_LIST)");

  /* reorder: drag J-MINI 1 onto the top, J-C80 1 "Top", J-106 1 one down; write; read back */
  await page.fill("#filter", "j-mini 2");                     // (the filter: synth and number)
  ok((await page.$$eval("#list li:not(.hidden)", (l) => l.map((li) => li.dataset.p))).join() === "257,276,277,278,279,259",   // (0.3.1: J-MINI 24 = INIT, key 259)
     "filter: \"j-mini 2\" shows J-MINI 2 and 20..24");
  await page.fill("#filter", "my b");                         // (J-106 1 "MY BRASS" and J-MINI 1 "MY BASS" alone on screen)
  ok((await page.$$eval("#list li:not(.hidden)", (l) => l.map((li) => li.dataset.p))).join() === "0,256",
     "filter: \"my b\" shows J-106 1 and J-MINI 1 (their edited names)");
  await page.locator('#list li[data-p="256"] .grip').dragTo(page.locator('#list li[data-p="0"]'), { targetPosition: { x: 20, y: 2 } });
  await page.fill("#filter", "");
  r = await rows();
  ok(r[0].lbl === "J-MINI 1" && r[1].lbl === "J-106 1", "reorder: drag and drop J-MINI 1 before J-106 1") || console.log(r.slice(0, 4).map((x) => x.lbl).join(), r.findIndex((x) => x.lbl === "J-MINI 1"));
  await page.click('#list li[data-p="448"] button[data-act="top"]');
  await page.click('#list li[data-p="0"] button[data-act="down"]');
  await page.click('#list li[data-p="200"] button[data-act="up"]');
  r = await rows();
  const want = r.map((x) => x.p);
  ok(want.slice(0, 4).join() === "448,256,1,0" && /not written/.test(await page.textContent("#dirty")), "reorder: Top, down, up; the list marked changed");
  await page.click("#writeOrder");
  await waitStatus(/Order written and read back/);
  const dev1 = JSON.parse(await snapshot());
  ok(dev1.custom && dev1.order.slice(0, want.length).join() === want.join(), "reorder: YEI_ORDER_SET in chunks: the device's order = the list (custom)");
  await page.reload();
  await page.waitForFunction(() => document.getElementById("inSel").options.length > 1);
  await page.click("#connect");
  await waitStatus(/Connected/);
  ok((await rows()).map((x) => x.p).join() === want.join() && /custom/.test(await page.textContent("#iOrder")),
     "reorder: read back after a new connection (YEI_ORDER_GET), the same order");

  /* back to factory: one */
  await page.click('#list li[data-p="386"] button[data-act="factory"]');
  await confirmDlg();
  await waitStatus(/J-FISA 3 is factory again/);
  r = await rows();
  ok(!r.find((x) => x.p === 386).edited && r.find((x) => x.p === 386).text === "Surf Organ" && r.filter((x) => x.edited).length === 3 &&
     r.map((x) => x.p).join() === want.join(), "reset one: J-FISA 3 factory (Surf Organ), 3 edited left, the order kept");
  const before = await snapshot();

  /* backup */
  const [dl] = await Promise.all([page.waitForEvent("download"), page.click("#backup")]);
  const bk = JSON.parse(readFileSync(await dl.path(), "utf8"));
  ok(bk.format === "livenperf-yei-backup" && bk.edited.length === 3 && bk.customOrder && bk.order.length === 832 &&
     /^yei-backup-\d{8}-\d{4}\.json$/.test(dl.suggestedFilename()), `backup: one JSON file (${dl.suggestedFilename()}): 3 presets + the custom order`);

  /* reset all (confirm dialog: cancel first, then OK) */
  await page.click("#resetAll");
  await page.waitForSelector("dialog[open]");
  await page.click("#dlgNo");
  ok((await rows()).filter((x) => x.edited).length === 3, "reset all: Cancel in the confirm dialog keeps everything");
  await page.click("#resetAll");
  await confirmDlg();
  await waitStatus(/Every preset is factory again/);
  r = await rows();
  ok(r.filter((x) => x.edited).length === 0 && r[0].lbl === "J-C80 1" && /0 of 128/.test(await page.textContent("#iEdited")),
     "reset all: no edited preset left, the order stays");

  /* scramble the order too (Reset order + write: natural), then restore */
  await page.click("#resetOrder");
  await confirmDlg();
  await page.click("#writeOrder");
  await waitStatus(/Order written/);
  ok((await rows())[0].lbl === "J-106 1" && /natural/.test(await page.textContent("#iOrder")), "reset order: the natural order written (total 0)");
  ok((await snapshot()) !== before, "restore: the device differs from the backup before it");
  const file = join(YEI_ROOT, "build", "host", "yei-editor-backup.json");
  (await import("node:fs")).writeFileSync(file, JSON.stringify(bk));
  await page.setInputFiles("#restoreFile", file);
  await confirmDlg();
  await waitStatus(/Restore done/);
  ok(/Restored 3 of 3 edited presets; order written \(custom\)/.test(await page.textContent("#summary")) &&
     await page.$eval("#prog", (p) => p.value === p.max), "restore: YEI_PUT x3 then ORDER_SET; progress full; summary");
  ok((await snapshot()) === before, "restore: the device is identical to before the backup (order + every record byte for byte)");
  r = await rows();
  ok(r.filter((x) => x.edited).map((x) => x.lbl).sort().join() === "J-106 1,J-C80 1,J-MINI 1" && r[0].lbl === "J-C80 1", "restore: the list shows it");
  await page.fill("#filter", "");
  await page.evaluate(() => window.scrollTo(0, 0));
  const shot = process.argv[2] || join(YEI_ROOT, "build", "host", "editor-yei.png");
  mkdirSync(dirname(shot), { recursive: true });
  await page.screenshot({ path: shot });
  console.log(`yei editor: screenshot ${shot}`);

  /* (0.5) J-TAPE's tapes: a set (synthetic, two slots) loaded, shown, removed; a file that is not one refused */
  {
    const crcT = Array.from({ length: 256 }, (_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; return c >>> 0; });
    const crc32 = (b) => { let c = 0xffffffff; for (const x of b) c = crcT[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
    const le = (v, n) => Array.from({ length: n }, (_, i) => (v >>> (8 * i)) & 255);
    const slot = (name, root) => {
      const data = Array.from({ length: 3000 }, (_, i) => (i * 37) & 255);
      const hdr = [...le(0x504d5346, 4), 1, 0, 1, 64, ...[...name.padEnd(8, "\0")].map((c) => c.charCodeAt(0)), ...le(data.length, 4),
        ...le(crc32(data), 4), ...le(0, 8),
        ...le(0, 4), ...le(6000, 4), ...le(1000, 4), ...le(5999, 4), ...le(16384, 4), ...le(root * 16, 2), ...le(0, 2), 0, 0, 127, 1];
      while (hdr.length < 480) hdr.push(0);
      return [...le(480, 4), ...hdr, ...le(data.length, 4), ...data];
    };
    const pack = join(YEI_ROOT, "build", "host", "TEST.yeitape");
    (await import("node:fs")).writeFileSync(pack, Buffer.from([..."YEITAPE1"].map((c) => c.charCodeAt(0)).concat(slot("TEST1", 48), slot("TEST2", 72))));
    ok(/none/.test(await page.textContent("#tapeNow")) && await page.$eval("#tapeRemove", (b) => b.disabled), "tapes: none on the device at first, Remove disabled");
    await page.setInputFiles("#tapeFile", pack);
    await confirmDlg();
    await waitStatus(/TEST tapes loaded/);
    const now = await page.textContent("#tapeNow");
    const inf = await viaDirect((d) => d.smpInfo());
    ok(/^TEST \(2 tapes, \d+ KiB\)$/.test(now) && inf[0].zones === 1 && inf[1].zones === 1 && inf[0].name === "TEST1",
      `tapes: a set loaded into USR1 + USR2 through SMP_BEGIN / WRITE / END, the CRC checked by the device (${now})`);
    await page.click("#tapeRemove");
    await confirmDlg();
    await waitStatus(/Tapes removed/);
    ok(/none/.test(await page.textContent("#tapeNow")) && !(await viaDirect((d) => d.smpInfo()))[0].zones, "tapes: removed (both slots empty)");
    const notPack = join(YEI_ROOT, "build", "host", "not.yeitape");
    (await import("node:fs")).writeFileSync(notPack, "hello");
    await page.setInputFiles("#tapeFile", notPack);
    await waitStatus(/not a J-TAPE tape set/);
    ok(true, "tapes: a file that is not a tape set refused before anything is sent");
    /* (QA ED-01 / ED-03) a damaged file (one data byte changed) and a mixed one refused before anything is sent: the
       set on the device stays */
    await page.setInputFiles("#tapeFile", pack);
    await confirmDlg();
    await waitStatus(/TEST tapes loaded/);
    const fs = await import("node:fs");
    const good = fs.readFileSync(pack), dmg = Buffer.from(good);
    dmg[8 + 4 + 480 + 4 + 100] ^= 1;
    const dmgPath = join(YEI_ROOT, "build", "host", "damaged.yeitape");
    fs.writeFileSync(dmgPath, dmg);
    await page.setInputFiles("#tapeFile", dmgPath);
    await waitStatus(/damaged/);
    ok((await viaDirect((d) => d.smpInfo()))[0].zones === 1, "tapes: a damaged file refused before anything is sent (the set kept)");
    const mixPath = join(YEI_ROOT, "build", "host", "mixed.yeitape");
    fs.writeFileSync(mixPath, Buffer.from([..."YEITAPE1"].map((c) => c.charCodeAt(0)).concat(slot("TEST1", 48), slot("OTHER2", 72))));
    await page.setInputFiles("#tapeFile", mixPath);
    await waitStatus(/mixes two tape sets/);
    ok((await viaDirect((d) => d.smpInfo()))[1].name === "TEST2", "tapes: a file mixing two sets refused (the set kept)");
  }

  /* a bad file */
  const bad = join(YEI_ROOT, "build", "host", "yei-editor-bad.json");
  (await import("node:fs")).writeFileSync(bad, '{"format":"something else"}');
  await page.setInputFiles("#restoreFile", bad);
  await waitStatus(/not a Yei Edition backup/);
  ok(true, "restore: a file that is not a backup refused before anything is written");
} catch (e) {
  ok(false, "exception: " + (e.stack || e.message));
  console.log("status:", await statusText().catch(() => "?"));
} finally {
  await browser.close();
  mock.close();
}
console.log(fails ? `yei editor: ${fails} FAILED` : "yei editor: all ok");
process.exit(fails ? 1 : 0);
