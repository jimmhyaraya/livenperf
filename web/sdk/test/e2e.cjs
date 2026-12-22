// SPDX-License-Identifier: GPL-3.0-only
// web/sdk/index.html (the test host) against the SMK-37's own controller code: firmware/src/lnp_ctl.c in
// tests/lnp_ctl_peer.c, a process, joined to the page by a stand-in for Web MIDI. Real time: the peer steps 16 ms a frame.
// Needs a C compiler and Playwright:   NODE_PATH=$(npm root -g) node web/sdk/test/e2e.cjs
const { chromium } = require("playwright");
const { spawn, execFileSync } = require("node:child_process");
const { mkdtempSync, rmSync } = require("node:fs");
const { join, resolve } = require("node:path");
const { tmpdir } = require("node:os");
const { pathToFileURL } = require("node:url");
const root = resolve(__dirname, "../../..");
const dir = mkdtempSync(join(tmpdir(), "sdk-e2e-")), bin = join(dir, "peer");
execFileSync(process.env.CC || "cc", ["-O2", "-w", "-I" + join(root, "firmware/src"), "-o", bin, join(root, "tests/lnp_ctl_peer.c")], { stdio: "inherit" });

let fails = 0;
const ok = (c, name, more = "") => { console.log(`${c ? "ok  " : "FAIL"} ${name}${c || more === "" ? "" : ": " + more}`); if (!c) fails++; };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function until(f, ms = 3000) { for (const end = Date.now() + ms; ; await sleep(30)) { const v = await f(); if (v || Date.now() > end) return v; } }

/* the peer: a command a line, a reply of lines ended by "." for t and q */
const peer = spawn(bin); let buf = "", want = [];
peer.stdout.on("data", (d) => { buf += d; for (let i; (i = buf.indexOf("\n.\n")) >= 0; buf = buf.slice(i + 3)) want.shift()(buf.slice(0, i)); });
const cmd = (s) => peer.stdin.write(s + "\n");
const ask = (s) => new Promise((r) => { want.push(r); cmd(s); });
async function state() {
  const s = await ask("q"), o = {};
  for (const l of s.split("\n")) if (/^(txt|scr)\d=/.test(l)) o[l.slice(0, 4)] = l.slice(5); else for (const w of l.split(" ")) { const [k, v] = w.split("="); if (v !== undefined) o[k] = v; }
  return o;
}
const messages = (b) => {                                  // (a byte stream -> whole MIDI messages)
  const out = [];
  for (let i = 0; i < b.length;) {
    const n = b[i] === 0xF0 ? b.indexOf(0xF7, i) + 1 - i : (b[i] & 0xE0) === 0xC0 ? 2 : 3;
    out.push(b.slice(i, i + n)); i += n;
  }
  return out;
};

const fake = () => {
  const input = { id: "i", name: "SMK-37 Pro", onmidimessage: null };
  const out = { id: "o", name: "SMK-37 Pro", send(d, at) { window.toPeer(Array.from(d), Math.max(0, (at || 0) - performance.now()), at || performance.now()); } };
  window.fromPeer = (l) => l.forEach((m) => input.onmidimessage && input.onmidimessage({ data: Uint8Array.from(m) }));
  navigator.requestMIDIAccess = async () => ({ inputs: new Map([["i", input]]), outputs: new Map([["o", out]]) });
};

(async () => {
  const b = await chromium.launch(), url = pathToFileURL(join(root, "web/sdk/index.html")).href, errs = [];
  // no Web MIDI: the page says so, no error
  {
    const p = await b.newPage(); p.on("pageerror", (e) => errs.push(e.message));
    await p.addInitScript(() => Object.defineProperty(navigator, "requestMIDIAccess", { value: undefined }));
    await p.goto(url); await p.click("#bConnect");
    ok(await p.isVisible("#noMidi"), "no Web MIDI: said");
    for (const id of ["bRain", "bRand", "bOff", "bScreen", "bCol", "bColOff", "bVal", "bName", "bClear"]) await p.click("#" + id);
    ok(await p.isDisabled("#bWheels"), "no SMK: no wheel calibration");
    await p.close();
  }
  // the ports: only a lone SMK is taken by itself; nothing sent to any other before the person chooses it
  {
    const p = await b.newPage(); p.on("pageerror", (e) => errs.push(e.message));
    await p.addInitScript(() => {
      window.sent = []; const m = { inputs: new Map(), outputs: new Map(), sysexEnabled: true, onstatechange: null };
      window.plug = (...names) => { m.inputs.clear(); m.outputs.clear();
        for (const n of names) { m.inputs.set(n, { id: n, name: n }); m.outputs.set(n, { id: n, name: n, send: (d) => window.sent.push([n, ...d]) }); }
        if (m.onstatechange) m.onstatechange(); };
      navigator.requestMIDIAccess = async () => m;
    });
    await p.goto(url); await p.evaluate(() => window.plug("Piano", "LIVEnPERF FM-1")); await p.click("#bConnect");
    const to = () => p.evaluate(() => [document.getElementById("sOut").value, window.sent.map((x) => x[0]).join()].join("|"));
    await p.click("#bRand"); await sleep(2100);
    ok(await to() === "|" && /Choose/.test(await p.textContent("#stSmk")), "no SMK there: no port taken, nothing sent", await to());
    await p.evaluate(() => window.plug("SMK-37 Pro", "SMK-37 Elite")); ok(await to() === "|", "two SMKs: none taken", await to());
    await p.selectOption("#sOut", "SMK-37 Elite"); ok(await to() === "SMK-37 Elite|", "only the output chosen: no HELLO yet", await to());
    await p.selectOption("#sIn", "SMK-37 Elite"); ok(await to() === "SMK-37 Elite|SMK-37 Elite", "both chosen: one HELLO, to it", await to());
    await p.evaluate(() => window.plug("Piano")); await p.click("#bRand");
    ok(await to() === "|SMK-37 Elite", "it unplugged: not the next port", await to());
    await p.evaluate(() => window.plug("Piano", "LIVEnPERF SMK-37 Pro"));
    ok(await to() === "LIVEnPERF SMK-37 Pro|SMK-37 Elite,LIVEnPERF SMK-37 Pro", "one SMK plugged: taken, one HELLO", await to());
    await p.close();
  }
  const p = await b.newPage(); p.on("pageerror", (e) => errs.push(e.message));
  const sent = [], got = [];
  await p.exposeFunction("toPeer", (d, wait, at) => { sent.push({ d, at }); setTimeout(() => { if (d[0] === 0xF0) cmd("x " + d.slice(1, -1).map((x) => x.toString(16)).join(" ")); }, wait); });
  await p.addInitScript(fake);
  await p.goto(url); await p.click("#bConnect");
  let t0 = Date.now(), frames = 0, stop = false;
  const loop = (async () => {
    while (!stop) {
      await sleep(16);
      const n = Math.floor((Date.now() - t0) / 16) - frames; if (n <= 0) continue;
      frames += n;
      const r = (await ask("t " + Math.min(n, 60))).slice(1).trim(), m = r ? messages(r.split(/\s+/).map((x) => parseInt(x, 16))) : [];
      if (m.length) { got.push(...m); await p.evaluate((l) => window.fromPeer(l), m); }
    }
  })();
  const text = (s) => p.textContent(s), scr = (k, v) => until(async () => (await state())[k] === v);
  const gone = (...m) => got.some((g) => g.length === m.length && g.every((x, i) => x === m[i]));

  cmd("m 1");
  // HELLO, the refresh
  ok(await until(async () => /SMK-37 Pro in CONTROL/.test(await text("#stSmk"))), "HELLO heard: SMK-37 Pro in CONTROL");
  ok(await scr("txt0", "TEST SONG"), "the refresh: song"); let s;
  ok(await until(async () => { s = await state(); return s.hosted === "1" && s.txt1 === "PIANO" && s.txt4 === "1/4"; }), "hosted, sound, place", JSON.stringify(s));
  ok(await scr("scr0", "LIVEnPERF Controls"), "the title");
  ok(await until(async () => /120 BPM\s+REH/.test((await state()).scr5)), "STATE: 120 BPM REH", s.scr5);
  // the knobs: REL, VALUE on the SMK's screen
  cmd("e 4 5");
  ok(await until(() => gone(0xBF, 116, 5)) && await until(async () => /^69 \(\+5\)/.test(await text("#knobs .ctl:nth-child(5) span"))), "KNOB 1 +5: 69 on the page", await text("#knobs .ctl:nth-child(5) span"));
  ok(await scr("scr1", "FILTER") && (await state()).scr2 === "+8%", "VALUE: FILTER +8% on the SMK", JSON.stringify(await state()));
  cmd("e 0 -4");
  ok(await until(async () => /^60 \(-4\)/.test(await text("#knobs .ctl:nth-child(1) span"))), "MASTER -4: 60");
  ok(await until(async () => { const q = await state(); return q.scr1 === "MASTER" && q.scr2 === "47%"; }), "VALUE: MASTER 47%");
  // VALUE by hand: the text's 11 letters, as PROTOCOL.md 4.3 says
  await p.selectOption("#sVid", "0"); await p.fill("#tVt", "GAIN|12345678901"); await p.click("#bVal");
  ok(await until(async () => { const q = await state(); return q.scr1 === "GAIN" && q.scr2 === "12345678901"; }), "VALUE by hand, a text of 11 letters");
  // the number boxes: held to their limits, not wrapped
  { for (const [v, w] of [["200", 127], ["-5", 0], ["", 64], ["63.6", 64]]) {
      const n = sent.length; await p.fill("#nVv", v); await p.click("#bVal");
      const m = await until(() => sent.slice(n).find((x) => x.d[4] === 10)); ok(m && m.d[6] === w && await p.inputValue("#nVv") === String(w), `VALUE "${v}": ${w}`, m && m.d.join(" "));
    }
    await p.fill("#nBpm", "900"); await p.click("#bScreen"); ok(await until(async () => /300 BPM/.test((await state()).scr5), 4000), "BPM 900: 300");
    await p.fill("#nBpm", "120"); await p.click("#bScreen"); await until(async () => /120 BPM/.test((await state()).scr5), 4000); }
  // one VALUE at a time while a knob runs
  { const n0 = sent.length, at = Date.now(); for (let i = 0; i < 40; i++) { cmd("e 4 1"); await sleep(16); }
    const n = sent.slice(n0).filter((x) => x.d[4] === 10).length, sec = (Date.now() - at) / 1000;
    ok(n > 5 && n <= 31 * sec + 2, `a knob running: VALUE at most 30 a second (${n} in ${sec.toFixed(1)} s)`); }
  // the faders and the wheels
  cmd("f 2 77");
  ok(await until(async () => await text("#faders .ctl:nth-child(3) span") === "77"), "fader A3 77");
  ok(await until(async () => { const q = await state(); return q.scr1 === "FADER A3" && q.scr2 === "60%"; }), "its place on the SMK by itself (60%)");
  await p.check("#cValF"); cmd("f 2 127");
  ok(await until(async () => { const q = await state(); return q.scr1 === "VOL 3" && q.scr2 === "0.0 DB"; }), "the fader's VALUE: VOL 3 0.0 DB");
  cmd("b 2"); await sleep(60); cmd("b 0"); await sleep(60); cmd("f 0 10");
  ok(await until(async () => await text("#faders .ctl:nth-child(5) span") === "10"), "FADER BANK: fader B1");
  cmd("w 8192 100");
  ok(await until(async () => await text("#faders .ctl:nth-child(9) span") === "100%" && await text("#faders .ctl:nth-child(10) span") === "79%"), "wheels: bend full up, mod 79%");
  cmd("w 0 0"); ok(await until(() => gone(0xE0, 0, 64) && gone(0xB0, 1, 0)), "wheels back");
  // their calibration: asked first
  { const n9 = () => sent.filter((x) => x.d[4] === 9).length;
    ok(!await p.isVisible("#wAsk"), "calibrate: no question before the button");
    await p.click("#bWheels"); ok(await p.isVisible("#wAsk") && n9() === 0, "calibrate: asked, not sent");
    await p.click("#bWheelsNo"); ok(!await p.isVisible("#wAsk") && n9() === 0, "Cancel: not sent");
    await p.click("#bWheels"); await p.click("#bWheelsGo"); ok(await until(() => n9() === 1) && !await p.isVisible("#wAsk"), "Calibrate: sent once"); }
  // the pads: 8 = bottom left (hardware), notes, pressure, colours
  cmd("p 8 100"); ok(await until(async () => await p.locator(".pad.down small").textContent({ timeout: 100 }).catch(() => "") === "1"), "pad 1 down");
  cmd("r 8 50"); ok(await until(async () => /pad 1 pressure 50/.test(await text("#log"))), "its pressure");
  cmd("p 8 0"); ok(await until(async () => await p.locator(".pad.down").count() === 0), "pad 1 up");
  await p.fill("#cPad", "#ff8000"); await p.locator(".pad", { hasText: /^16$/ }).click();
  ok(await until(async () => (await state()).rgb.endsWith("7f4000")), "a pad's colour on the SMK's pad 16");
  ok(await until(async () => (s = await state()).padled.slice(7 * 6, 8 * 6) === "fe8000"), "its LED: top right", s.padled);
  // the buttons, the lights, the pedal
  cmd("b " + (1 << 12).toString(16));
  ok(await until(async () => await p.locator(".btn.down span").textContent({ timeout: 100 }).catch(() => "") === "HOME"), "HOME down");
  cmd("b 0"); ok(await until(async () => await p.locator(".btn.down").count() === 0), "HOME up");
  await p.selectOption(".btn:nth-child(9) select", "3");
  ok(await until(async () => { const q = await state(); return q.lvl[8] === "3" && q.led[14] === "1"; }), "ARP's light on");
  cmd("b 1"); await sleep(50); cmd("b 3"); await sleep(50); cmd("b 0");
  ok(await until(async () => /PADS MODE down/.test(await text("#log"))), "KNOB BANK + FADER BANK: PADS MODE");
  cmd("d 900"); ok(await until(async () => /PEDAL down/.test(await text("#log"))), "pedal down");
  cmd("d 0"); ok(await until(async () => /PEDAL up/.test(await text("#log"))), "pedal up");
  cmd("v 5 90"); cmd("k 1"); ok(await until(async () => /key 53 on 90/.test(await text("#log"))), "a key");
  cmd("k 0"); ok(await until(async () => /key 53 off/.test(await text("#log"))), "let go");
  // the screen: TEXT, STATE, NAME
  await p.fill("#tSong", "NEW SONG"); await p.fill("#nBpm", "200"); await p.check("#cShow"); await p.check("#fPlay"); await p.check("#fLat"); await p.click("#bScreen");
  ok(await until(async () => { const q = await state(); return q.scr2 === "NEW SONG" && /200 BPM\s+SHOW/.test(q.scr5) && q.scr6 === "PLAY LAT"; }, 4000), "TEXT, STATE: NEW SONG, 200 BPM SHOW, PLAY LAT", JSON.stringify(await state()));
  // NOT SAVED (2.5): the mark, and gone with it
  ok((await state()).mark === "-1", "no NOT SAVED: no mark");
  await p.check("#fNsv"); await p.click("#bScreen"); ok(await until(async () => { const q = await state(); return +q.mark >= 120 && q.scr2 === "NEW SONG" && q.scr6 === "PLAY LAT"; }, 4000), "NOT SAVED: the mark by the name");
  await p.uncheck("#fNsv"); await p.click("#bScreen"); ok(await until(async () => (await state()).mark === "-1", 4000), "saved: the mark gone");
  await p.fill("#tName", "MY BOX"); await p.click("#bName"); ok(await scr("scr0", "MY BOX Controls"), "NAME: MY BOX Controls");
  // the colours: kept by the page, sent again to an SMK that comes back
  await p.selectOption("#sCol", "4"); await p.fill("#cCol", "#0040ff"); await p.click("#bCol");
  ok(await until(() => sent.some(({ d }) => d.join() === [0xF0, 0x7D, 0x4C, 0x50, 11, 4, 0, 32, 127, 0xF7].join())), "COLOR sent: id 4, 7 bits a channel");
  // no HELLO ping-pong: the host's two at most (its Connect, the first HELLO heard), the SMK's every 2 s
  const hh = sent.filter((x) => x.d[4] === 7).length, sh = got.filter((m) => m[4] === 7 && m[0] === 0xF0).length, secs = (Date.now() - t0) / 1000;
  ok(hh <= 2 && sh <= secs / 2 + 3, `HELLOs: ${hh} from the host, ${sh} from the SMK in ${secs.toFixed(0)} s`);
  // 10 ms between SysEx
  let min = 1e9; for (let i = 1; i < sent.length; i++) min = Math.min(min, sent[i].at - sent[i - 1].at);
  ok(min >= 9.99, `at least 10 ms between SysEx (${min.toFixed(2)})`);
  ok(sent.every(({ d }) => d[0] === 0xF0 && d.at(-1) === 0xF7 && d.slice(1, -1).every((x) => x < 128)), "every frame whole, 7 bits");
  // the host gone: 5 s, then CONTROL STATE; not a message from the page, a knob or a HELLO heard
  await p.uncheck("#cHost"); await sleep(300); const quiet = sent.length; cmd("e 4 1");
  await sleep(3000); ok((await state()).hosted === "1", "3 s without the host: still hosted");
  ok(await until(async () => { const q = await state(); return q.hosted === "0" && q.scr2 === "CONTROL STATE"; }, 3500), "5 s: CONTROL STATE");
  ok(sent.length === quiet, "Act as host off: the page sends nothing", String(sent.length - quiet));
  // back: refreshed whole, the colours too
  const n1 = sent.length; await p.check("#cHost");
  ok(await until(async () => (await state()).hosted === "1") && await until(() => sent.slice(n1).some((x) => x.d[4] === 11)), "Act as host on: hosted again, the colours sent again");
  // CONTROL left: HOME + SAVE 2 s; the page sees it gone after 5 s
  cmd("b " + (3 << 12).toString(16)); ok(await until(async () => (await state()).ctl === "0", 3500), "PATCH + PARA 2 s: SYNTH"); cmd("b 0");
  ok(await until(async () => /No SMK heard/.test(await text("#stSmk")), 8000), "the page: No SMK heard");
  ok(!errs.length, "no page error", errs.join(" / "));
  stop = true; await loop; peer.stdin.end(); await b.close(); rmSync(dir, { recursive: true, force: true });
  console.log(fails ? `SDK E2E FAILED (${fails})` : "SDK E2E PASSED"); process.exit(fails ? 1 : 0);
})().catch((e) => { console.error(e); peer.kill(); process.exit(1); });
