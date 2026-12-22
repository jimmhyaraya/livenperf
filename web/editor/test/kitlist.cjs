// Banks > Drums > Kit is always a list with names: the unit does not answer NAMES for its drums (found on an Elite, 2.5, 2026-12-22), and
// the demo unit now does not either. NODE_PATH=$(npm root -g) BASE=http://localhost:8766/editor/ node web/editor/test/kitlist.cjs
const assert = require("node:assert/strict"), { chromium } = require("playwright");
const BASE = process.env.BASE || "http://localhost:8766/editor/";
(async () => {
  const b = await chromium.launch(), errs = [];
  const open = async (q) => { const p = await b.newPage(); p.on("pageerror", (e) => errs.push(e.message)); p.on("dialog", (d) => d.accept()); await p.goto(BASE + q); await p.waitForTimeout(2500); return p; };
  const kit = (p) => p.locator("#drums5 .grid select").first(), opts = (p) => kit(p).evaluate((e) => [...e.options].map((o) => o.text)), now = (p) => kit(p).evaluate((e) => e.selectedOptions[0].text);
  // no names asked for the drums, and none answered
  let p = await open("?demo&fw=2.5");
  assert.equal(await p.evaluate(async () => { const { CMD, frame } = await import("./js/proto.js"), d = globalThis.__lnpDemo, was = d.onmessage; let n = 0; d.onmessage = () => n++; d.send(Uint8Array.from(frame(CMD.NAMES, [40]))); await new Promise((r) => setTimeout(r, 300)); d.onmessage = was; return n; }), 0, "the demo unit is silent past its engines, as the firmware");
  let l = await opts(p);
  assert.deepEqual([l.length, l[0], l[18], l[19], l[20]], [23, "808", "K1 BOOMY", "K3 909MIX", "USR1"], l.join());   // (18 factory, 2 of the user's, USR1..3)
  assert.equal(await now(p), "K3 909MIX"); assert.ok(!l.some((x) => /^(Kit )?\d+$/.test(x) && !["808", "909", "606"].includes(x)));
  await kit(p).selectOption({ label: "K1 BOOMY" }); await p.waitForTimeout(200); assert.equal(await now(p), "K1 BOOMY");
  const own = await p.evaluate(async () => { const K = await import("./js/kits.js"), hid = K.KIT_NAMES.findIndex((_, f) => !K.kitShown(f)); return K.KIT_NAMES[hid]; });
  assert.ok(!l.includes(own), "a factory kit off the unit's list is not offered"); await p.close();
  for (const [q, n] of [["?demo&fw=2.4", 39], ["?demo&fw=2.0", 39]]) { p = await open(q); l = await opts(p); assert.equal(l.length, n, l.join()); assert.ok(l.includes("AMBIENT") && l.includes("SYN4") && !l.includes("USR4") && !l.includes("K1")); assert.equal(await now(p), "BOOMBAP", "kit 1 of before: the one that plays for it"); await p.close(); }
  // every kit's number has a name
  p = await open(""); const nm = await p.evaluate(async () => { const K = await import("./js/kits.js"); return Array.from({ length: 62 }, (_, k) => K.kitNm(k)); });
  assert.ok(nm.every(Boolean) && nm[5] === "808" && nm[20] === "DISCO" && nm[36] === "JAZZ" && nm[37] === "USR1" && nm[42] === "SYN1" && nm[46] === "K1" && nm[61] === "K16", nm.join());
  assert.deepEqual(errs, []); console.log("kitlist: OK"); await b.close();
})().catch((e) => { console.error(e); process.exit(1); });
