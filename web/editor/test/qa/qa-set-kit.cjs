// SPDX-License-Identifier: GPL-3.0-only
// QA: Banks > Drums > Kit against the real firmware (the emulators), not the demo unit: a unit does not answer the drums' names, and the
// editor showed a number there (Jim, on an Elite, 2026-12-22, QW-24-9; the demo answered and hid it). On each emulator: the kit is a list
// with names; every choice is sent and read back; a kit that is not in the list keeps its number through Send, Read and another
// edit of the bank. And the demos of 2.0 / 2.4: the demo is as silent as the unit.
// Run: NODE_PATH=$(npm root -g) node web/editor/test/qa/qa-set-kit.cjs
const L = require("./qa-set-lib.cjs");
const { check } = L;
const K = "#drums5 .grid select", num = /^(kit )?\d+$/i, REAL = ["808", "909", "606"];
const look = (p) => p.evaluate((K) => { const e = document.querySelector(K); return e && [...e.options].some((x) => x.text === "808") && { v: +e.value, t: e.selectedOptions[0].text, o: [...e.options].map((x) => [+x.value, x.text]) }; }, K);
// (a kit the list has not: put in the select by hand, as a bank made on the unit or by another version brings it)
const put = async (p, v) => { await p.evaluate(([K, v]) => { const e = document.querySelector(K); if (![...e.options].some((o) => +o.value === v)) e.add(new Option("x", v)); e.value = String(v); e.dispatchEvent(new Event("change", { bubbles: true })); }, [K, v]); await p.waitForTimeout(150); };
const idle = async (p) => { await p.waitForTimeout(250); await p.waitForFunction(() => !document.querySelector("#bRead").disabled, null, { timeout: 60000 }); await p.waitForTimeout(250); };

async function unit(b, path, T) {
  const { p, ctx, errs } = await L.editor(b, "/editor/", { wait: 500 });
  await L.withEmu(p, ctx, { emuPath: path });
  await L.tab(p, "set"); await p.waitForTimeout(1500);
  let k = await look(p);
  if (!check(!!k, `${T} QW-24-9 the kit is a list, not a number`)) return ctx.close();
  const names = k.o.map((x) => x[1]);
  check(names.length > 18 && names.includes("JAZZ") && names.includes("USR1"), `${T} QW-24-9 the list has the kits' names`, names.join());
  check(!names.some((x) => num.test(x) && !REAL.includes(x)) && new Set(names).size === names.length, `${T} QW-24-9 no bare number, no name twice`, names.join());
  const trip = async (v) => {
    await put(p, v); if (!(await p.$eval("#bSend", (e) => e.disabled))) { await p.click("#bSend"); await idle(p); }
    const m = await L.msg(p); await p.click("#bRead"); await idle(p); return { m, k: await look(p) };
  };
  const lost = [];
  for (const v of [k.o[0][0], k.o[7][0], k.o.at(-1)[0]]) { const r = await trip(v); if (r.k.v !== v) lost.push(`${v}->${r.k.v} ${r.m}`); }
  check(!lost.length, `${T} kits of the list: sent, read back the same`, lost.join(" | "));
  const out = [];
  for (const v of [0, 2, 11, 40, 43]) {   // DEEP.. of 1.0, DRILL (hidden in 2.5), USR4, SYN2
    const r = await trip(v); if (r.k.v !== v || num.test(r.k.t)) { out.push(`${v}->${r.k.v} '${r.k.t}' ${r.m}`); continue; }
    const bpm = p.locator("#song .grid").first().locator("label.f:nth-child(2) input"); await bpm.fill(String(90 + v)); await bpm.press("Tab"); await p.click("#bSend"); await idle(p); await p.click("#bRead"); await idle(p);
    const a = await look(p); if (a.v !== v) out.push(`${v} after another edit->${a.v}`);
  }
  check(!out.length, `${T} kits out of the list: named, never lost`, out.join(" | "));
  check(!errs.length, `${T} no page / console errors`, errs.join(" | ").slice(0, 300));
  await ctx.close();
}
(async () => {
  const b = await L.launch();
  await Promise.all([unit(b, null, "[emu]"), unit(b, "/emu-2.0/", "[emu 2.0]"), ...["2.0", "2.4"].map(async (fw) => {
    const { p, ctx } = await L.editor(b, "/editor/?demo&fw=" + fw, { wait: 2500 });
    const n = await p.evaluate(async () => { const { CMD, frame } = await import("./js/proto.js"), d = globalThis.__lnpDemo, was = d.onmessage; let n = 0; d.onmessage = () => n++; d.send(Uint8Array.from(frame(CMD.NAMES, [40]))); await new Promise((r) => setTimeout(r, 300)); d.onmessage = was; return n; });
    check(n === 0, `[demo ${fw}] QW-24-9 the demo is silent for the drums' names, as the unit`, String(n)); const k = await look(p);
    check(!!k && k.o.length > 18, `[demo ${fw}] QW-24-9 the kit is a list`); await ctx.close();
  })]);
  await b.close(); L.done("qa-set-kit");
})();
