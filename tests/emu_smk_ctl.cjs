// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF 2.0: the web emulator as the receiver of an SMK-37 in CONTROL, over Web MIDI (web/emu/index.html midiOn,
// ctlFrames). The page gets a stand-in for navigator.requestMIDIAccess: one input and one output named "SMK-37 Pro",
// as the SMK shows on a computer, plus another device's output that must get nothing.
//   1. the SMK's HELLO in: the receiver's frames (F0 7D 4C 50 ...: HELLO, PADS, BUTTONS, STATE, TEXT) to the SMK's
//      output, frame by frame, none to the other output and none to the editor's bridge
//   2. PLAY from the SMK (CC 112 on channel 16): STATE says playing; with MIDI knobs on, channel 16 is still the SMK's
//   3. SysEx refused (permission denied): the page still runs, notes and CCs still go in
// Needs Playwright and the emulator served with docs/ on :8766 (a build of this branch: OUT=... sh web/emu/build.sh).
//   NODE_PATH=$(npm root -g) node tests/emu_smk_ctl.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const fake = (allowSysex) => {
  const listeners = [];
  const out = { name: "SMK-37 Pro", state: "connected", sent: [], send(d) { this.sent.push(Array.from(d)); } };
  const other = { name: "Other Synth", state: "connected", sent: [], send(d) { this.sent.push(Array.from(d)); } };
  const input = { name: "SMK-37 Pro", state: "connected", onmidimessage: null };
  window.__smk = { out, other, input, push: (b) => input.onmidimessage && input.onmidimessage({ data: Uint8Array.from(b) }), editor: [] };
  addEventListener("message", (e) => { if (e.data && (e.data.lnp === "push" || e.data.lnp === "sysex-reply")) window.__smk.editor.push(e.data); });
  navigator.requestMIDIAccess = async (o) => {
    if (o && o.sysex && !allowSysex) throw new DOMException("denied", "SecurityError");
    return { inputs: new Map([["i", input]]), outputs: new Map([["o2", other], ["o", out]]), onstatechange: null };
  };
};
async function page(b, allow) {
  const ctx = await b.newContext();
  await ctx.addInitScript(fake, allow);
  const p = await ctx.newPage();
  const errs = [];
  p.on("pageerror", (e) => errs.push(e.message));
  await p.goto("http://localhost:8766/emu/");
  await p.click("#go");
  await p.waitForTimeout(3000);
  return { p, errs };
}
const frames = (sent) => sent.filter((f) => f[0] === 0xF0);
(async () => {
  const b = await chromium.launch();
  // 1
  let { p, errs } = await page(b, true);
  await p.evaluate(() => window.__smk.push([0xF0, 0x7D, 0x4C, 0x50, 0x07, 0x01, 0x01, 0xF7]));
  await p.waitForTimeout(1500);
  let s = await p.evaluate(() => ({ out: window.__smk.out.sent, other: window.__smk.other.sent, ed: window.__smk.editor }));
  const f = frames(s.out);
  assert.ok(f.length >= 5, `the receiver's frames to the SMK (${f.length})`);
  assert.ok(f.every((x) => x[1] === 0x7D && x[2] === 0x4C && x[3] === 0x50 && x[x.length - 1] === 0xF7), "each one whole, ours");
  const cmds = new Set(f.map((x) => x[4]));
  for (const c of [2, 4, 5, 6, 7]) assert.ok(cmds.has(c), `command ${c} back (${[...cmds]})`);
  assert.equal(s.other.length, 0, "nothing to the other device");
  assert.equal(s.ed.length, 0, "nothing to the editor's bridge");
  // 2
  await p.evaluate(() => { const k = document.getElementById("midiknobs"); const c = k && k.querySelector("input[type=checkbox]"); if (c && !c.checked) c.click(); });
  await p.evaluate(() => { window.__smk.out.sent.length = 0; window.__smk.push([0xBF, 112, 127]); });
  await p.waitForTimeout(200);
  await p.evaluate(() => window.__smk.push([0xBF, 112, 0]));
  await p.waitForTimeout(1500);
  s = await p.evaluate(() => window.__smk.out.sent);
  const st = frames(s).filter((x) => x[4] === 6);
  assert.ok(st.length && (st[st.length - 1][10] & 1), "PLAY from the SMK: STATE playing");
  assert.deepEqual(errs, [], "no page error");
  await p.context().close();
  // 3
  ({ p, errs } = await page(b, false));
  await p.evaluate(() => window.__smk.push([0x90, 60, 100]));
  await p.waitForTimeout(300);
  await p.evaluate(() => window.__smk.push([0xF0, 0x7D, 0x4C, 0x50, 0x07, 0x01, 0x01, 0xF7]));
  await p.waitForTimeout(300);
  assert.deepEqual(errs, [], "SysEx refused: the page still runs");
  await b.close();
  console.log("emu_smk_ctl: ok (an SMK on Web MIDI: its frames back, PLAY, SysEx refused)");
})().catch((e) => { console.error("emu_smk_ctl: FAIL", e.message); process.exit(1); });
