// SPDX-License-Identifier: GPL-3.0-only
// QA (qa-sonidos) shared helpers for qa-snd-*.cjs: a browser on the demo editor, errors collected, ok/FAIL lines.
// Run any qa-snd-*.cjs with: NODE_PATH=$(npm root -g) node web/editor/test/qa/<file>   (docs/ served on :8766)
const { chromium } = require("playwright");
const fs = require("node:fs");
const BASE = process.env.LNP_BASE || "http://localhost:8766";
const SHOTS = process.env.QA_SHOTS || "/tmp/qa-snd-shots";
let fails = 0, oks = 0;
function check(cond, name, info) {
  if (cond) { oks++; console.log("ok   " + name); }
  else { fails++; console.log("FAIL " + name + (info !== undefined ? "  :: " + (typeof info === "string" ? info : JSON.stringify(info)) : "")); }
  return !!cond;
}
async function open(query = "?demo&fw=1.4.1", { width = 1400, height = 1100, lang = "en" } = {}) {
  const b = await chromium.launch();
  const ctx = await b.newContext({ viewport: { width, height }, acceptDownloads: true });
  await ctx.addInitScript((l) => { try { localStorage.setItem("lnp-ed-lang", l); } catch (_) {} }, lang);
  // (editor redesign 2.0 it. 5: the Sounds tab shows cards by default; these scripts read its table: the list view, a choice
  // the editor keeps per browser. The cards are checked by tests/qa/redesign/qa-rd3-cards.cjs)
  await ctx.addInitScript(() => { try { if (localStorage.getItem("lnp.editor.sndview") == null) localStorage.setItem("lnp.editor.sndview", "list"); } catch (_) {} });
  await ctx.route(/supabase\.co/, (r) => r.abort());   // (Community offline: the QA never touches the real catalog; CI the same as here)
  const p = await ctx.newPage();
  const errs = [], dialogs = [], answers = [];
  p.on("pageerror", (e) => errs.push("pageerror: " + e.message));
  p.on("console", (m) => { if (m.type() === "error" && !/Failed to (load resource|fetch)|ERR_|net::|supabase/i.test(m.text())) errs.push("console: " + m.text()); });
  p.on("dialog", async (d) => {
    dialogs.push({ type: d.type(), msg: d.message() });
    const a = answers.length ? answers.shift() : true;
    if (a === false) await d.dismiss();
    else await d.accept(d.type() === "prompt" ? (typeof a === "string" ? a : d.defaultValue()) : undefined);
  });
  await p.goto(BASE + "/editor/" + query);
  await p.waitForTimeout(1500);
  return { b, ctx, p, errs, dialogs, answers };
}
const tab = async (p, t, ms = 1500) => { await p.click(`#tabs button[data-tab="${t}"]`); await p.waitForTimeout(ms); };
const msg = (p) => p.textContent("#msg");
async function shot(p, name) { fs.mkdirSync(SHOTS, { recursive: true }); await p.screenshot({ path: `${SHOTS}/${name}.png`, fullPage: false }); }
// the demo unit's object bytes (js/mock.js keeps them in __lnpDemo)
const demo = (p, f) => p.evaluate(f);
function wav(seconds = 0.5, rate = 44100, ch = 2, freq = 220) {
  const n = Math.round(seconds * rate), bps = 2 * ch, b = Buffer.alloc(44 + n * bps);
  b.write("RIFF", 0); b.writeUInt32LE(36 + n * bps, 4); b.write("WAVE", 8); b.write("fmt ", 12); b.writeUInt32LE(16, 16);
  b.writeUInt16LE(1, 20); b.writeUInt16LE(ch, 22); b.writeUInt32LE(rate, 24); b.writeUInt32LE(rate * bps, 28); b.writeUInt16LE(bps, 32); b.writeUInt16LE(16, 34);
  b.write("data", 36); b.writeUInt32LE(n * bps, 40);
  for (let i = 0; i < n; i++) { const v = Math.round(Math.sin(2 * Math.PI * freq * i / rate) * 20000); for (let c = 0; c < ch; c++) b.writeInt16LE(v, 44 + bps * i + 2 * c); }
  return b;
}
function done(name) {
  console.log(`${name}: ${oks} ok, ${fails} FAIL`);
  process.exit(fails ? 1 : 0);
}
module.exports = { BASE, check, open, tab, msg, shot, demo, wav, done, get fails() { return fails; } };
if (require.main === module) console.log("qa-snd-util: helpers only (ok)");
