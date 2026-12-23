// QA (no product code): helpers for driving the web emulators (/emu/ 1.4.2, /emu-2.0/) with Playwright.
//   const L = require("./qa-emu-lib.cjs"); const e = await L.boot(browser, "emu"); await e.tap("SAVE"); ...
// Keyboard: 1..= the twelve buttons (FX SEL ENV LFO EDIT GLO / HOME SAVE ARP SEQ PLAY REC), Z X OCT-/+.
// Knobs: a wheel notch on the knob's hit area (aria-label) is one step.
const fs = require("node:fs");
const BASE = process.env.EMU_BASE || "http://localhost:8766";
const BTN_KEYS = { FX: "Digit1", SEL: "Digit2", ENV: "Digit3", LFO: "Digit4", EDIT: "Digit5", GLO: "Digit6",
  HOME: "Digit7", SAVE: "Digit8", ARP: "Digit9", SEQ: "Digit0", PLAY: "Minus", REC: "Equal", "OCT-": "KeyZ", "OCT+": "KeyX" };
const WHITE_KEYS = ["KeyA", "KeyS", "KeyD", "KeyF", "KeyG", "KeyH", "KeyJ", "KeyK", "KeyL", "Semicolon", "Quote"];
let results = { ok: 0, fail: 0 };
function check(cond, name, extra) {
  if (cond) { results.ok++; console.log("ok   - " + name); }
  else { results.fail++; console.log("FAIL - " + name + (extra !== undefined ? "  [" + extra + "]" : "")); }
  return !!cond;
}
function done(tag) {
  console.log(`${tag}: ${results.ok} ok, ${results.fail} FAIL`);
  process.exit(results.fail ? 1 : 0);
}
async function boot(browser, path = "emu", opts = {}) {
  const ctx = opts.context || await browser.newContext({ viewport: { width: 1100, height: 800 }, ...(opts.ctxOpts || {}) });
  if (opts.init) await ctx.addInitScript(opts.init, opts.initArg);
  await ctx.route(/supabase\.co/, (r) => r.abort());   // (Community offline: the QA never touches the real catalog; CI the same as here)
  const p = await ctx.newPage();
  const errs = [];
  p.on("pageerror", (e) => errs.push("pageerror: " + e.message));
  p.on("console", (m) => { if (m.type() === "error") errs.push("console.error: " + m.text()); });
  await p.goto(`${BASE}/${path}/`);
  if (opts.noStart) return mk(p, ctx, errs);
  await p.click("#go");
  await p.waitForFunction(() => document.getElementById("start").hidden, null, { timeout: 15000 });
  await p.waitForTimeout(opts.settle ?? 2500);
  const e = mk(p, ctx, errs);
  if (opts.welcome !== false) { await e.tap("SAVE"); await p.waitForTimeout(400); }   // the welcome screen: SAVE: GOT IT
  return e;
}
function mk(p, ctx, errs) {
  const e = {
    p, ctx, errs,
    async tap(btn, ms = 120) { const k = BTN_KEYS[btn]; await p.keyboard.down(k); await p.waitForTimeout(ms); await p.keyboard.up(k); await p.waitForTimeout(250); },
    async hold(btn, ms) { return e.tap(btn, ms); },
    async combo(a, b, ms = 200) {     // hold a, tap b, release a
      await p.keyboard.down(BTN_KEYS[a]); await p.waitForTimeout(150);
      await p.keyboard.down(BTN_KEYS[b]); await p.waitForTimeout(ms); await p.keyboard.up(BTN_KEYS[b]);
      await p.waitForTimeout(150); await p.keyboard.up(BTN_KEYS[a]); await p.waitForTimeout(300);
    },
    async white(i, ms = 150) { const k = WHITE_KEYS[i]; await p.keyboard.down(k); await p.waitForTimeout(ms); await p.keyboard.up(k); await p.waitForTimeout(250); },
    async knob(name, n, gap = 120) {   // n wheel notches (+ clockwise)
      const h = p.locator(`.hit.knob[aria-label="${name}"]`);
      const b = await h.boundingBox();
      await p.mouse.move(b.x + b.width / 2, b.y + b.height / 2);
      for (let i = 0; i < Math.abs(n); i++) { await p.mouse.wheel(0, n > 0 ? -100 : 100); await p.waitForTimeout(gap); }
      await p.mouse.move(5, 5);
      await p.waitForTimeout(250);
    },
    async wait(ms) { await p.waitForTimeout(ms); },
    // the LCD: its 240 x 240 pixels (RGBA) as the page drew them
    async pixels() { return p.evaluate(() => Array.from(document.getElementById("screen").getContext("2d").getImageData(0, 0, 240, 240).data)); },
    async hash(region) {   // [x0,y0,x1,y1] in LCD pixels
      return p.evaluate((r) => {
        const [x0, y0, x1, y1] = r || [0, 0, 240, 240];
        const d = document.getElementById("screen").getContext("2d").getImageData(x0, y0, x1 - x0, y1 - y0).data;
        let h = 2166136261; for (let i = 0; i < d.length; i++) { h ^= d[i]; h = Math.imul(h, 16777619) >>> 0; } return h;
      }, region);
    },
    // red-ish pixels in a region (the unsaved-changes square, red alerts)
    async redCount(region) {
      return p.evaluate((r) => {
        const [x0, y0, x1, y1] = r;
        const d = document.getElementById("screen").getContext("2d").getImageData(x0, y0, x1 - x0, y1 - y0).data;
        let n = 0; for (let i = 0; i < d.length; i += 4) if (d[i] > 150 && d[i + 1] < 90 && d[i + 2] < 90) n++; return n;
      }, region);
    },
    async shot(file) {   // the LCD, upscaled x2 for reading
      const dataUrl = await p.evaluate(() => {
        const s = document.getElementById("screen"), c = document.createElement("canvas"); c.width = c.height = 480;
        const x = c.getContext("2d"); x.imageSmoothingEnabled = false; x.drawImage(s, 0, 0, 480, 480); return c.toDataURL("image/png");
      });
      fs.writeFileSync(file, Buffer.from(dataUrl.split(",")[1], "base64"));
    },
    async micLevel() {   // the mic top left: how many of its four bars are lit (0: STAGE, SHOW, GLO)
      return p.evaluate(() => { const x = document.getElementById("screen").getContext("2d");
        return [1, 4, 7, 10].filter((y) => x.getImageData(7, y, 1, 1).data[0] > 150).length; });
    },
    lights() { return p.evaluate(() => [...document.querySelectorAll("#panel g.b")].map((g) => ({ name: [...g.querySelectorAll("text")].map((t) => t.textContent).join("/"), lit: g.classList.contains("lit"), dim: g.classList.contains("dim"), breath: g.classList.contains("breath"), green: g.classList.contains("green") }))); },
    async close() { await ctx.close(); },
  };
  return e;
}
module.exports = { boot, check, done, BTN_KEYS, BASE, results };
