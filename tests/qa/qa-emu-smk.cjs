// QA (no product code): LIVEnPERF 2.0's emulator (/emu-2.0/) as the receiver of an SMK-37 in CONTROL over Web MIDI,
// with a stand-in navigator.requestMIDIAccess (as tests/emu_smk_ctl.cjs): an input and an output named "SMK-37 Pro"
// and another device's output that must get nothing. Steps: HELLO; the reply frames (07 HELLO, 04 BUTTONS, 06 STATE,
// 05 TEXT, 02 PADS) to the SMK only, never to the editor's bridge; its buttons (CC 102..115 on channel 16: GLO, HOME,
// PLAY); a pad (note 36.. on ch 16) with SEQ held picks a sound; the controller leaving (no HELLO for 5 s): "SMK
// CONTROLLER GONE", its frames stop, what it held is let go; a second HELLO; SysEx refused. Also /emu/ (1.4.2): an SMK
// HELLO there gets nothing back (1.4.2 has no receiver; tests/emu_smk_ctl.cjs targets /emu/ and fails: QW-E8).
//   NODE_PATH=$(npm root -g) node tests/qa/qa-emu-smk.cjs     (docs/ served on :8766)
const { chromium } = require("playwright");
const L = require("./qa-emu-lib.cjs");
const { check } = L;
const fake = (allowSysex) => {
  const out = { name: "SMK-37 Pro", state: "connected", sent: [], send(d) {   // (a browser without SysEx refuses to send it)
    if (!allowSysex && d[0] === 0xF0) throw new DOMException("no sysex", "InvalidAccessError");
    this.sent.push(Array.from(d)); } };
  const other = { name: "Other Synth", state: "connected", sent: [], send(d) { this.sent.push(Array.from(d)); } };
  const input = { name: "SMK-37 Pro", state: "connected", onmidimessage: null };
  window.__smk = { out, other, input, asked: [], push: (b) => input.onmidimessage && input.onmidimessage({ data: Uint8Array.from(b) }), editor: [] };
  addEventListener("message", (e) => { if (e.data && (e.data.lnp === "push" || e.data.lnp === "sysex-reply")) window.__smk.editor.push(e.data); });
  navigator.requestMIDIAccess = async (o) => {
    window.__smk.asked.push(o || null);
    if (o && o.sysex && !allowSysex) throw new DOMException("denied", "SecurityError");
    return { inputs: new Map([["i", input]]), outputs: new Map([["o2", other], ["o", out]]), onstatechange: null };
  };
};
const HELLO = [0xF0, 0x7D, 0x4C, 0x50, 0x07, 0x01, 0x01, 0xF7];
const txt = (f) => String.fromCharCode(...f.slice(6, -1).filter((x) => x >= 32 && x < 127));
const BODY = [0, 14, 240, 175], MSG = [0, 165, 240, 240];   // (2.0 image D: the message bar over the knobs' line, ~y 175-195)

(async () => {
  const b = await chromium.launch();
  const e = await L.boot(b, "emu-2.0", { init: fake, initArg: true });
  await e.wait(4000);
  const push = (m) => e.p.evaluate((h) => window.__smk.push(h), m);
  const sent = () => e.p.evaluate(() => window.__smk.out.sent.slice());
  const clear = () => e.p.evaluate(() => { window.__smk.out.sent.length = 0; });
  const cc = async (n, ms = 150) => { await push([0xBF, n, 127]); await e.wait(ms); await push([0xBF, n, 0]); await e.wait(700); };
  const stage = await e.hash(BODY);
  check((await e.p.evaluate(() => window.__smk.asked)).some((o) => o && o.sysex === true), "[emu-2.0] the page asks Web MIDI with SysEx (2.0 final: first without, then with SysEx once an SMK-37 input is there)");
  // 1. HELLO
  await push(HELLO); await e.wait(1500);
  let f = (await sent()).filter((x) => x[0] === 0xF0);
  const cmds = f.map((x) => x[4]);
  check([7, 4, 6, 5, 2].every((c) => cmds.includes(c)), "[emu-2.0] HELLO: HELLO, BUTTONS, STATE, TEXT, PADS back to the SMK", cmds.join(","));
  check(f.every((x) => x[1] === 0x7D && x[2] === 0x4C && x[3] === 0x50 && x[x.length - 1] === 0xF7), "[emu-2.0] each frame whole: F0 7D 4C 50 ... F7");
  check(cmds.filter((c) => c === 7).length === 1, "[emu-2.0] the receiver's HELLO once");
  const texts = Object.fromEntries(f.filter((x) => x[4] === 5).map((x) => [x[5], txt(x)]));
  check(texts[0] === "MY ATUN" && texts[1] === "TINE EP" && texts[2] === "STAGE" && /^(T1|1\/15)$/.test(texts[4]), "[emu-2.0] TEXT: song, sound, screen, track (2.0 final: the sound's place, 1/15)", JSON.stringify(texts));
  const st = f.filter((x) => x[4] === 6).pop();
  check(st && st[6] === 100 && !(st[10] & 1), "[emu-2.0] STATE: 100 BPM, stopped", st && st.join(","));
  check(await e.p.evaluate(() => window.__smk.other.sent.length) === 0, "[emu-2.0] nothing to the other device");
  check(await e.p.evaluate(() => window.__smk.editor.length) === 0, "[emu-2.0] nothing to the editor's bridge");
  check(await e.hash(BODY) === stage, "[emu-2.0] the screen as before, the message SMK CONTROLLER only");
  // 2. buttons: GLO (CC 107) opens GLO, HOME (CC 108) back to STAGE
  await push(HELLO); await clear();
  await cc(107);
  check(await e.hash(BODY) !== stage && await e.micLevel() === 0, "[emu-2.0] SMK GLO (CC 107): a GLO page");
  f = (await sent()).filter((x) => x[4] === 5 && x[5] === 2);
  check(f.length && /CLICK/.test(txt(f.pop())), "[emu-2.0] TEXT 2 follows the screen (CLICK + SYNC)");
  await cc(108);
  check(await e.hash(BODY) === stage, "[emu-2.0] SMK HOME (CC 108): STAGE again");
  // 3. PLAY / STOP (CC 112)
  await push(HELLO); await clear();
  await cc(112); await e.wait(500);
  f = (await sent()).filter((x) => x[4] === 6);
  check(f.length && (f[f.length - 1][10] & 1), "[emu-2.0] SMK PLAY: STATE playing");
  await clear(); await cc(112); await e.wait(500);
  f = (await sent()).filter((x) => x[4] === 6);
  check(f.length && !(f[f.length - 1][10] & 1), "[emu-2.0] SMK PLAY again: STATE stopped");
  // 4. a pad with SEQ held (REH: SEQ + a white key picks the song's sound): pad 37 = white key 2 = sound 2
  await push(HELLO);
  await push([0xBF, 111, 127]); await e.wait(400);
  await push([0x9F, 37, 100]); await e.wait(300); await push([0x8F, 37, 0]); await e.wait(300);
  await push([0xBF, 111, 0]); await e.wait(800);
  const picked = await e.hash([0, 90, 240, 110]);
  check(picked !== (await (async () => stage)()) && await e.hash(BODY) !== stage, "[emu-2.0] SMK SEQ held + pad 37: T1 gets sound 2 (STAGE EP)");
  // 5. the controller leaves holding SEQ: after 5 s GONE, frames stop, SEQ let go (a panel white key then plays, it does not pick)
  await push(HELLO);
  await push([0xBF, 111, 127]); await e.wait(300);
  await clear();
  let goneSeen = false;
  for (let i = 0; i < 28; i++) { await e.wait(250); const w = await e.p.evaluate((r) => { const d = document.getElementById("screen").getContext("2d").getImageData(r[0], r[1], r[2] - r[0], r[3] - r[1]).data; let n = 0; for (let k = 0; k < d.length; k += 4) if (d[k] > 230 && d[k + 1] > 230 && d[k + 2] > 230) n++; return n; }, MSG); if (i > 16 && w > 200) goneSeen = true; }
  if (process.env.QA_SHOTS) await e.shot(`${process.env.QA_SHOTS}/emu-2.0-smk-gone.png`);
  check(goneSeen, "[emu-2.0] no HELLO for 5 s: a message (SMK CONTROLLER GONE)");
  await clear(); await e.wait(3000);
  check((await sent()).length === 0, "[emu-2.0] gone: no more frames to the SMK");
  const beforeKey = await e.hash([0, 90, 240, 110]);
  await e.white(2); await e.wait(500);
  check(await e.hash([0, 90, 240, 110]) === beforeKey, "[emu-2.0] gone holding SEQ: SEQ let go (a panel key does not pick a sound)");
  // 6. a second HELLO: connected again, HELLO back again
  await clear(); await push(HELLO); await e.wait(1500);
  f = (await sent()).filter((x) => x[0] === 0xF0);
  check(f.some((x) => x[4] === 7) && f.some((x) => x[4] === 5 && x[5] === 3 && /SMK CONTROLLER/.test(txt(x))), "[emu-2.0] HELLO again after it left: HELLO back, SMK CONTROLLER");
  await clear(); await push(HELLO); await e.wait(1200);
  f = (await sent()).filter((x) => x[0] === 0xF0);
  check(!f.some((x) => x[4] === 7) && f.some((x) => x[4] === 6), "[emu-2.0] HELLO while connected: everything again, no second HELLO back (no ping-pong)", f.map((x) => x[4]).join());
  // 7. with MIDI knobs on: channel 16 CC 20 within the HELLO's 5 s is the receiver's, not a panel knob
  await e.p.check("#knobson"); await push(HELLO);
  const h1 = await e.hash(BODY);
  await push([0xBF, 20, 10]); await push([0xBF, 20, 20]); await e.wait(500);
  check(await e.hash(BODY) === h1, "[emu-2.0] MIDI knobs on, SMK there: its channel 16 CC 20 does not turn a knob");
  check(e.errs.length === 0, "[emu-2.0] no page error with the SMK", e.errs.join(" | "));
  await e.close();
  // 8. SysEx refused: the page asks again without it, notes and CCs still go in, no error
  {
    const e2 = await L.boot(b, "emu-2.0", { init: fake, initArg: false });
    await e2.wait(3000);
    const asked = await e2.p.evaluate(() => window.__smk.asked.map((o) => !!(o && o.sysex)));
    check(asked.join() === "true,false" || asked.join() === "false,true", "[emu-2.0] SysEx refused: the access without SysEx kept (final: asked without first)", asked.join());
    await e2.p.evaluate((h) => { window.__smk.push([0x90, 60, 100]); window.__smk.push(h); window.__smk.push([0x80, 60, 0]); }, HELLO);
    await e2.wait(800);
    check((await e2.p.evaluate(() => window.__smk.out.sent.length)) === 0, "[emu-2.0] SysEx refused: nothing reaches the SMK (the browser refuses, the page catches it)");
    check(e2.errs.length === 0, "[emu-2.0] SysEx refused: no page error", e2.errs.join(" | "));
    await e2.close();
  }
  // 9. 1.4.2: an SMK's HELLO gets nothing (no receiver); asked without SysEx
  {
    const e3 = await L.boot(b, "emu", { init: fake, initArg: true });
    await e3.wait(3000);
    await e3.p.evaluate((h) => window.__smk.push(h), HELLO); await e3.wait(1200);
    const asked = await e3.p.evaluate(() => window.__smk.asked.map((o) => !!(o && o.sysex)));
    // (2026-12-17: /emu/ is the published 2.0, the SMK's receiver included: it asks with SysEx and answers the HELLO)
    const is20 = /\bv2\.0\b|"2\.0", midi: true/.test(await e3.p.evaluate(() => document.documentElement.innerHTML));
    if (is20) {
      check(asked.includes(true), "[emu] (2.0) asks Web MIDI with SysEx (once an SMK-37 input is there)", asked.join());
      check((await e3.p.evaluate(() => window.__smk.out.sent.length)) > 0, "[emu] (2.0) an SMK HELLO is answered (the receiver)");
    } else {
      check(asked.join() === "false", "[emu] 1.4.2 asks Web MIDI without SysEx", asked.join());
      check((await e3.p.evaluate(() => window.__smk.out.sent.length)) === 0, "[emu] 1.4.2: an SMK HELLO gets nothing (no receiver: intended)");
    }
    check(e3.errs.length === 0, "[emu] no page error", e3.errs.join(" | "));
    await e3.close();
  }
  // 10. the repo's tests/emu_smk_ctl.cjs points to /emu/: the SMK path exists only in /emu-2.0/
  const src = require("node:fs").readFileSync(require("node:path").join(__dirname, "../emu_smk_ctl.cjs"), "utf8");
  const emu20 = /\bv2\.0\b|"2\.0", midi: true/.test(require("node:fs").readFileSync(require("node:path").join(__dirname, "../../docs/emu/index.html"), "utf8"));
  check(/8766\/emu-2\.0\//.test(src) || (emu20 && /8766\/emu\//.test(src)), "QW-E8 tests/emu_smk_ctl.cjs targets an emulator with the SMK receiver (/emu-2.0/, or /emu/ since it is 2.0)");
  await b.close();
  L.done("qa-emu-smk");
})().catch((err) => { console.error("qa-emu-smk: FAIL", err); process.exit(1); });
