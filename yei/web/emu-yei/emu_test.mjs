// SPDX-License-Identifier: GPL-3.0-only
// The Yei emulator's page driven in Chromium (Playwright): boot, the splash, the J-106 screen, a knob, a pad, > to
// the next patch, SEQ REC round the synths, the PATCH layer (OCT+ through J-106's 64s to J-C80), a note that must sound (the output's peak, read in the
// worklet and on an AnalyserNode), the saved data surviving a reload. Screenshots into SHOTS (default /tmp/emu-yei).
//   python3 -m http.server 8765 --directory build/emu-yei &   node web/emu-yei/emu_test.mjs [URL]
import { createRequire } from "module";
const { chromium } = createRequire(import.meta.url)("playwright");   // (a global install: require finds it, import does not)
import fs from "fs";
const URL = process.argv[2] || "http://localhost:8765/";
const SHOTS = process.env.SHOTS || "/tmp/emu-yei";
fs.mkdirSync(SHOTS, { recursive: true });
let fail = 0;
const check = (ok, what) => { console.log(`emu-yei: ${what.padEnd(70)} ${ok ? "ok" : "FAIL"}`); if (!ok) fail = 1; };

const browser = await chromium.launch({ args: ["--autoplay-policy=no-user-gesture-required"] });
const page = await browser.newPage({ viewport: { width: 1260, height: 1000 }, deviceScaleFactor: 2 });
const errors = [];
page.on("pageerror", (e) => errors.push(String(e)));
page.on("console", (m) => { if (m.type() === "error") errors.push(m.text()); });
await page.goto(URL);
check((await page.title()) === "LIVEnPERF Yei Edition — emulator", "title");
await page.screenshot({ path: `${SHOTS}/emu-0-start.png` });
await page.click("#go");
await page.waitForFunction(() => document.getElementById("start").hidden, null, { timeout: 15000 });
await page.evaluate(() => {
  window.__probe = () => new Promise((res) => { window.__yeiHook = (m) => { if (m.type === "probe") { window.__yeiHook = null; res(m); } };
                                                window.__yei.node.port.postMessage({ type: "probe" }); });
  window.__an = () => { const a = window.__yei.analyser, d = new Float32Array(a.fftSize); a.getFloatTimeDomainData(d);
                        return d.reduce((m, x) => Math.max(m, Math.abs(x)), 0); };
});
const probe = () => page.evaluate(() => window.__probe());
const wait = (ms) => page.waitForTimeout(ms);
const tap = async (sel, ms = 120) => { const b = await page.$(sel); const r = await b.boundingBox();
  await page.mouse.move(r.x + r.width / 2, r.y + r.height / 2); await page.mouse.down(); await wait(ms); await page.mouse.up(); await wait(150); };
const btn = (id, ms) => tap(`[data-b="${id}"]`, ms);
const pad = (p, ms) => tap(`#pads .pad:nth-child(${p})`, ms);
const SEQREC = 17;                                             // the next synth

await wait(150);
await page.screenshot({ path: `${SHOTS}/emu-1-splash.png` });
await wait(1500);
let s = await probe();
check(s.engine === 13 && s.synth === "J-106" && s.panel === 1, `power-on: J-106 panel (${s.synth}, ${s.label})`);
await page.screenshot({ path: `${SHOTS}/emu-2-j106.png` });
await page.locator("#screen").screenshot({ path: `${SHOTS}/emu-screen-j106.png` });

// K1 (FREQ): a few wheel notches down
const k1 = page.locator(".knob").nth(0);
await k1.hover();
for (let i = 0; i < 6; i++) { await page.mouse.wheel(0, 100); await wait(40); }
await wait(300);
const k1lab = await page.locator(".klab span").nth(0).textContent();
check(k1lab.length > 0, `knob labels from the firmware (K1 = ${k1lab})`);
await page.locator("#screen").screenshot({ path: `${SHOTS}/emu-screen-knob.png` });

// pad 4 (PULSE on J-106): its light changes
const bg0 = await page.locator("#pads .pad").nth(3).evaluate((e) => e.style.background);
await pad(4);
await wait(300);
const bg1 = await page.locator("#pads .pad").nth(3).evaluate((e) => e.style.background);
check(bg0 !== bg1, `pad 4 toggles its switch (${bg0} -> ${bg1})`);
// pad 1 (0.6: HPF, not the knobs' page): its light steps, the knobs stay; pad 16, TAP: red
const p1 = page.locator("#pads .pad").nth(0), p16 = page.locator("#pads .pad").nth(15), bgOf = (l) => l.evaluate((e) => e.style.background);
const n1 = await p1.locator("span").textContent(), h0 = await bgOf(p1);
await pad(1);
await wait(200);
const h1 = await bgOf(p1), k1b = await page.locator(".klab span").nth(0).textContent();
check(n1 === "HPF" && h0 !== h1 && k1b === k1lab, `pad 1 ${n1}: its light steps (${h0} -> ${h1}), K1 still ${k1b}`);
for (let i = 0; i < 3; i++) await pad(1);
const tapBg = await bgOf(p16);
check(/^rgb\(2\d\d, 44, 44\)$/.test(tapBg) && (await p16.locator("span").textContent()) === "TAP", `pad 16 TAP: red (${tapBg})`);

// > : the next patch
const before = (await probe()).preset;
await btn(3);
await wait(400);
s = await probe();
check(s.preset === before + 1, `> : the next patch (${before} -> ${s.preset}, ${s.label})`);

// a note on J-106 sounds
await probe();
await page.keyboard.down("KeyA"); await wait(600);
let pk = (await probe()).peak, an = await page.evaluate(() => window.__an());
await page.keyboard.up("KeyA"); await wait(400);
check(pk > 0.003 && an > 0.003, `J-106 note: worklet peak ${pk.toFixed(4)}, analyser ${an.toFixed(4)}`);

// Yei 0.6: SEQ REC (button SEQREC): J-MINI, then round (J-FAV empty) back to J-106 on the preset it left
const left = (await probe()).preset;
await btn(SEQREC);
await wait(300);
s = await probe();
check(s.synth === "J-MINI" && /^J-MINI 1 /.test(s.label), `SEQ REC: J-MINI 1 (${s.label})`);
await page.locator("#screen").screenshot({ path: `${SHOTS}/emu-screen-synth.png` });
for (let i = 0; i < 11; i++) { await btn(SEQREC); await wait(200); }
s = await probe();
check(s.synth === "J-106" && s.preset === left, `SEQ REC x11 more (0.6: eleven synths and J-FAV, empty: a stop): J-106 again, on its preset (${s.label})`);

// PATCH layer: OCT+ through J-106 65-128 .. 193-256, J-MINI, J-PRO, J-FISA to J-C80; page 1, preset 1
await btn(12);
await wait(200);
const seen = [];
for (let i = 0; i < 10; i++) {                                  // the 64 after, the synth after: its preset 1
  await btn(5);
  await pad(1); await pad(9);
  s = await probe();
  seen.push(s.label);
  if (s.synth === "J-C80") break;
}
await page.locator("#screen").screenshot({ path: `${SHOTS}/emu-screen-patch.png` });
console.log("emu-yei: PATCH + OCT+ seen:", seen.join(" | "));
check(s.synth === "J-C80", `PATCH + OCT+ + pads: J-C80 (${s.label})`);
await btn(12);                                                 // back to the switches
await wait(400);
await page.screenshot({ path: `${SHOTS}/emu-3-j80.png` });
await page.locator("#screen").screenshot({ path: `${SHOTS}/emu-screen-j80.png` });
await probe();
await page.mouse.move(0, 0);
const key = page.locator("#kb .white").nth(9);                  // C5 area
const kr = await key.boundingBox();
await page.mouse.move(kr.x + kr.width / 2, kr.y + kr.height - 20);
await page.mouse.down(); await wait(700);
pk = (await probe()).peak; an = await page.evaluate(() => window.__an());
await page.mouse.up(); await wait(300);
check(pk > 0.003 && an > 0.003, `J-C80 note (on-screen key): worklet peak ${pk.toFixed(4)}, analyser ${an.toFixed(4)}`);

// fader 1 (ENV ATTACK) moves
await page.locator("#faders input").nth(0).fill("20");
await wait(400);
await page.locator("#screen").screenshot({ path: `${SHOTS}/emu-screen-fader.png` });

// BT: save in place (0.3.1: the first tap asks, the second saves) -> the flash is written and kept over a reload
const w0 = (await probe()).writes;
await btn(11);
await wait(300);
await btn(11);
await wait(800);
const w1 = (await probe()).writes;
check(w1 > w0, `BT saves (flash writes ${w0} -> ${w1})`);
const stored = await page.evaluate(() => (localStorage.getItem("livenperf-yei-emu-flash-v1") || "").length);
check(stored > 0, `the flash kept in localStorage (${stored} chars)`);
await page.screenshot({ path: `${SHOTS}/emu-4-saved.png` });
await page.locator("#device").screenshot({ path: `${SHOTS}/emu-device.png` });
await page.screenshot({ path: `${SHOTS}/emu-page-full.png`, fullPage: true });

check(errors.length === 0, `no page errors ${errors.length ? errors.join(" | ") : ""}`);
await browser.close();
process.exit(fail);
