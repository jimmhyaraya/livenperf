// QA (no product code): the emulators' web page, both builds (/emu/ 1.4.2 and /emu-2.0/): About box, start,
// errors, fonts, links, layouts, Web MIDI absent / refused, the knobs checkbox, the erase button, the editor's bridge.
//   NODE_PATH=$(npm root -g) node tests/qa/qa-emu-page.cjs        (docs/ served on :8766; EMU_BASE to change it)
// ok / FAIL lines; exit 1 on any FAIL. A FAIL here is a finding of informe-emuladores.txt (QW-E<n> in the line).
const { chromium } = require("playwright");
const L = require("./qa-emu-lib.cjs");
const { check } = L;
const PATHS = (process.env.EMU_PATHS || "emu,emu-2.0").split(",");

async function infoVersion(e) {   // the firmware's own version over the bridge (INFO, as the editor asks it)
  return e.p.evaluate(() => new Promise((res) => {
    const on = (ev) => {
      const m = ev.data;
      if (!m || m.lnp !== "sysex-reply" || m.id !== "qa-info") return;
      removeEventListener("message", on);
      const b = m.bytes, s = [];
      for (let i = 5; i < b.length && b[i] !== 0 && b[i] !== 0xF7; i++) s.push(b[i]);
      res({ head: b.slice(0, 5), version: String.fromCharCode(...s) });
    };
    addEventListener("message", on);
    postMessage({ lnp: "sysex", id: "qa-info", bytes: [0xF0, 0x7D, 0x46, 0x4C, 0x01, 0xF7] }, location.origin);
    setTimeout(() => res(null), 3000);
  }));
}

(async () => {
  const b = await chromium.launch();
  for (const path of PATHS) {
    const tag = `[${path}]`;
    // ---- before power on: links, fonts, About, the bridge says nothing yet
    {
      const e = await L.boot(b, path, { noStart: true });
      const ext = [];
      e.p.on("request", (r) => { if (!r.url().startsWith(L.BASE)) ext.push(r.url()); });
      await e.wait(800);
      const about = (await e.p.locator("#about-h small").textContent()).trim();
      const fonts = await e.p.evaluate(async () => { await document.fonts.ready; await document.fonts.load("16px DotGothic16"); return [...document.fonts].map((f) => f.family.replace(/"/g, "") + ":" + f.status); });
      check(fonts.includes("DotGothic16:loaded"), `${tag} the knob labels' font DotGothic16 loads`, fonts.join(","));
      for (const a of await e.p.evaluate(() => [...document.querySelectorAll("a")].map((x) => x.href).filter((h) => h.startsWith(location.origin)))) {
        const st = (await e.p.request.get(a)).status();
        check(st === 200, `${tag} link ${a.replace(L.BASE, "")} answers 200`, st);
      }
      // About: opens, closes with x, Esc and a click outside
      await e.p.click("#info");
      check(await e.p.evaluate(() => document.getElementById("about").open), `${tag} (i) opens the About box`);
      await e.p.keyboard.press("Escape");
      check(!(await e.p.evaluate(() => document.getElementById("about").open)), `${tag} Esc closes it`);
      await e.p.click("#info"); await e.p.click("#about .close");
      check(!(await e.p.evaluate(() => document.getElementById("about").open)), `${tag} x closes it`);
      await e.p.click("#info"); await e.p.mouse.click(5, 5);
      check(!(await e.p.evaluate(() => document.getElementById("about").open)), `${tag} a click outside closes it`);
      // the bridge before power on: hello -> nothing (ready comes once it is on)
      const early = await e.p.evaluate(() => new Promise((res) => {
        const got = []; addEventListener("message", (ev) => { if (ev.data && ev.data.lnp === "ready") got.push(ev.data); });
        postMessage({ lnp: "hello" }, location.origin); setTimeout(() => res(got), 800);
      }));
      check(early.length === 0, `${tag} bridge: no ready before power on`);
      // power on: Starting..., then hidden, On
      await e.p.click("#go");
      const during = await e.p.evaluate(() => [document.getElementById("go").disabled, document.getElementById("go").textContent]);
      check(during[0] === true, `${tag} Power on is disabled while it starts (${during[1]})`);
      await e.p.waitForFunction(() => document.getElementById("start").hidden, null, { timeout: 15000 });
      check((await e.p.locator("#go").textContent()) === "On", `${tag} after the start the button says On`);
      const late = await e.p.evaluate(() => new Promise((res) => {
        const got = []; addEventListener("message", (ev) => { if (ev.data && ev.data.lnp === "ready") got.push(ev.data); });
        postMessage({ lnp: "hello" }, location.origin); setTimeout(() => res(got), 800);
      }));
      check(late.length >= 1 && late[0].midi === true, `${tag} bridge: hello -> ready, midi: true`, JSON.stringify(late[0]));
      await e.wait(2500);
      const info = await infoVersion(e);
      check(info && info.head.join() === "240,125,70,76,1", `${tag} bridge: SysEx INFO answered with the same id`, info && info.head);
      // the version GLO > INFO draws (splash.c lnp_version: "v" LNP_VERSION, a literal of the wasm)
      const wasm = Buffer.from(await (await e.p.request.get(`${L.BASE}/${path}/livenperf.wasm`)).body()).toString("latin1");
      const m = wasm.match(/\0v(\d+\.\d+(?:\.\d+)?(?:-[A-Za-z]+)?)\0/);
      const fw = m ? m[1] : "?";
      const ab = about.replace(/^v/, "").split(" ")[0];
      const rv = late[0] ? late[0].version : "?";
      console.log(`     ${tag} About "${about}", bridge ready "${rv}", GLO > INFO "v${fw}", SysEx INFO "${info && info.version}"`);
      check(ab.toUpperCase() === fw.toUpperCase(), `${tag} QW-E1 the About box's version (${ab}) is the one GLO > INFO shows (v${fw})`);
      check(rv.toUpperCase() === fw.toUpperCase(), `${tag} QW-E1 the bridge's ready version (${rv}) is the firmware's (v${fw})`);
      if (path === "emu") check(fw === "1.4.2", `${tag} QW-E1 the 1.4.2 emulator's GLO > INFO says 1.4.2 (v${fw})`);
      // bad midi frames over the bridge: dropped, no error; a good one goes in
      await e.p.evaluate(() => { for (const bytes of [[0xF0, 1, 2], [0x90], [0x90, 200, 1], "x", [0x90, 60, 100, 1], [0xFF, 0, 0]]) postMessage({ lnp: "midi", bytes }, location.origin); postMessage({ lnp: "midi", bytes: [0x90, 60, 100] }, location.origin); postMessage({ lnp: "midi", bytes: [0x80, 60, 0] }, location.origin); });
      await e.wait(500);
      check(ext.length === 0, `${tag} the page asks no other host`, ext.join(" "));
      check(e.errs.length === 0, `${tag} no page error through start, About and bridge`, e.errs.join(" | "));
      await e.close();
    }
    // ---- the start fails (the wasm missing): a message, the button back
    {
      const ctx = await b.newContext();
      await ctx.route(/livenperf\.wasm/, (r) => r.fulfill({ status: 404, body: "" }));
      const e = await L.boot(b, path, { context: ctx, noStart: true });
      await e.p.click("#go"); await e.wait(2500);
      const st = await e.p.evaluate(() => [document.getElementById("status").hidden, document.getElementById("status").textContent, document.getElementById("go").disabled, document.getElementById("go").textContent]);
      check(!st[0] && /Could not start/.test(st[1]) && !st[2] && st[3] === "Power on", `${tag} wasm 404: "Could not start ..." and Power on again`, st.join(" / "));
      await ctx.close();
    }
    // ---- no Web MIDI at all; Web MIDI refused
    for (const [name, init] of [["no Web MIDI", () => { delete Navigator.prototype.requestMIDIAccess; delete navigator.requestMIDIAccess; }],
                                ["Web MIDI refused", () => { navigator.requestMIDIAccess = async () => { throw new DOMException("denied", "SecurityError"); }; }]]) {
      const e = await L.boot(b, path, { init });
      check(await e.p.evaluate(() => document.getElementById("start").hidden), `${tag} ${name}: the emulator starts`);
      const h0 = await e.hash(); await e.tap("SAVE"); await e.wait(300);
      check(h0 !== await e.hash(), `${tag} ${name}: the panel still works (SAVE changes the screen)`);
      if (name === "no Web MIDI") check(await e.p.evaluate(() => document.getElementById("midiknobs").hidden), `${tag} no Web MIDI: the MIDI knobs option is hidden`);
      check(e.errs.length === 0, `${tag} ${name}: no page error`, e.errs.join(" | "));
      await e.close();
    }
    // ---- the MIDI knobs checkbox and its mode, kept in this browser
    {
      const e = await L.boot(b, path, { noStart: true, init: () => { navigator.requestMIDIAccess = async () => ({ inputs: new Map(), outputs: new Map(), onstatechange: null }); } });
      await e.p.check("#knobson");
      check(await e.p.isVisible("#knobmode"), `${tag} MIDI knobs on: the mode select appears`);
      await e.p.selectOption("#knobmode", "twos");
      await e.p.reload(); await e.wait(500);
      const kept = await e.p.evaluate(() => [document.getElementById("knobson").checked, document.getElementById("knobmode").value]);
      check(kept[0] && kept[1] === "twos", `${tag} the MIDI knobs choice is kept after a reload`, kept);
      await e.close();
    }
    // ---- layouts: tall (a phone upright) and a switch while on
    {
      const e = await L.boot(b, path, { ctxOpts: { viewport: { width: 390, height: 844 } } });
      const vb = await e.p.evaluate(() => document.getElementById("panel").getAttribute("viewBox"));
      check(vb === "0 0 600 1070", `${tag} tall layout on a 390 x 844 screen`, vb);
      const inside = await e.p.evaluate(() => { const d = document.getElementById("device").getBoundingClientRect(); return [...document.querySelectorAll(".hit")].filter((h) => { const r = h.getBoundingClientRect(); return r.left < d.left - 1 || r.right > d.right + 1 || r.top < d.top - 1 || r.bottom > d.bottom + 1 || r.width < 8; }).map((h) => h.getAttribute("aria-label")); });
      const n = await e.p.evaluate(() => document.querySelectorAll(".hit").length);
      check(n === 14 + 8 + 27 && inside.length === 0, `${tag} tall: 49 controls, all inside the drawing`, `${n} ${inside}`);
      const h0 = await e.hash(); await e.tap("SAVE"); await e.wait(300);
      check(h0 !== await e.hash(), `${tag} tall: the keys drive the firmware (SAVE)`);
      // switch to wide and back: the screen and a latched button stay
      await e.p.click('.hit[aria-label="REC"]', { modifiers: ["Shift"] });
      const before = await e.hash();
      await e.p.setViewportSize({ width: 1100, height: 800 }); await e.wait(500);
      const vb2 = await e.p.evaluate(() => document.getElementById("panel").getAttribute("viewBox"));
      const latched = await e.p.evaluate(() => [...document.querySelectorAll("#panel g.b.latched text")].map((t) => t.textContent).join());
      check(vb2 === "0 0 1000 624", `${tag} turned: wide layout`, vb2);
      check(before === await e.hash(), `${tag} turned: the screen is the same`);
      check(/REC/.test(latched), `${tag} turned: the latched REC stays latched`, latched);
      await e.p.click('.hit[aria-label="REC"]'); await e.wait(200);
      check(e.errs.length === 0, `${tag} layouts: no page error`, e.errs.join(" | "));
      await e.close();
    }
    // ---- Erase the emulator's data: twice within 4 s; once, then later, asks again
    {
      const e = await L.boot(b, path);
      await e.tap("SAVE"); await e.wait(200);
      await e.p.evaluate(() => localStorage.setItem("livenperf-emu-flash", JSON.stringify({ x: "AA==" })));
      await e.p.click("#info"); const wipe = e.p.locator("#wipe, .wipe").last();   // (2.4: also on the page and its start; the last is the text's)
      await wipe.click();
      check((await wipe.textContent()) === "Click again to erase", `${tag} erase: the first click asks again`);
      await e.wait(4500);
      const label = await wipe.textContent();
      check(label !== "Click again to erase", `${tag} QW-E9 erase: 4.5 s later the button no longer says "Click again" (a click there only asks again)`, label);
      await wipe.click();
      check(await e.p.evaluate(() => localStorage.getItem("livenperf-emu-flash") !== null), `${tag} erase: a click after 4 s does not erase`);
      await Promise.all([e.p.waitForEvent("load", { timeout: 8000 }).catch(() => null), wipe.click()]);
      await e.wait(800);
      check(await e.p.evaluate(() => localStorage.getItem("livenperf-emu-flash") === null && !!document.getElementById("go")), `${tag} erase: twice -> erased, the page starts again`);
      await e.close();
    }
  }
  await b.close();
  L.done("qa-emu-page");
})().catch((err) => { console.error("qa-emu-page: FAIL", err); process.exit(1); });
