// SPDX-License-Identifier: GPL-3.0-only
// What every knob of every engine says on a 2.7, against the unit's own screens (js/say27.js, js/panels27.js).
//   node say27.mjs                    the panels' names and the scales' ends
//   node say27.mjs 2.7.wasm REF       and with the real unit's descriptions, each value of each knob compared with the firmware's C at that git
//                                     ref (lnp_ui.c lnp_panel_val and params.c param_format, built with gcc by test/say27-c.mjs)
import assert from "node:assert/strict"; import { sayer, panelName, panelText } from "../js/say27.js"; import { PANELS } from "../js/panels27.js";
const [W, REF] = process.argv.slice(2), q = (fmt, min, max, names = []) => ({ fmt, min, max, names, unit: "", label: "X" }), P0 = Array(96).fill(0);
assert.equal(Object.keys(PANELS).length, 10); for (const [n, o] of Object.entries(PANELS)) for (const [id, w] of Object.entries(o)) assert.ok(+id < 96 && /^[A-Z0-9 \/-]{2,18}$/.test(w), n + " " + id + " " + w);
assert.deepEqual([0, 64, 127].map(sayer("J-106", 69, q(1, 0, 127), P0)), ["0.0", "5.0", "10"]); assert.deepEqual([0, 64, 127].map(sayer("WAVE", 69, q(1, 0, 127), P0)), ["0", "50", "100"]);
assert.equal(sayer("WAVE", 1, q(3, 0, 127), P0)(0), "1.0 ms"); assert.equal(sayer("J-106", 9, q(4, 0, 127), P0)(127), "10"); assert.equal(sayer("WAVE", 55, q(1, 0, 127), P0), null);
{ const p = P0.slice(); p[59] = 1; assert.equal(sayer("J-8", 1, q(3, 0, 127), p), null); assert.equal(sayer("J-8", 1, q(0, 0, 127, ["1/32", "1/16", "1/8", "1/4"]), p)(127), "1/4"); }
assert.deepEqual([panelName("J-8", 80, "sc-env"), panelName("J-8", 9, "sc-lfo"), panelName("J-8", 14, "sc-lfo"), panelName("J-8", 1, "sc-env"), panelName("WAVE", 64, "sc-osc")], ["ATTACK", "RATE", "VCF LFO", null, null]); assert.equal(panelText(q(0, 0, 36), 12), "12");
if (W) {
  const { makeUnits } = await import("./emu-unit.mjs"), { readInfo } = await import("../js/proto.js"), { SoundEditor } = await import("../js/sound.js"), { unitSays } = await import("./say27-c.mjs");
  const u = await (await makeUnits(W))(), info = await readInfo(u.rq), se = new SoundEditor(u.rq, info); await se.borrow(0); const L = [], none = new Set(); let knobs = 0;
  for (let e = 0; e < info.nengines; e++) { const n = info.engines[e]; if (n === "-") continue; await se.ask(8, [e, 0, se.seq()], 1500); const ds = await se.describe(e, Array.from({ length: 96 }, (_, i) => i).filter((i) => i !== 63)), p = (await se.dump(0)).p;
    for (const [id, d] of Object.entries(ds)) { if (!d || !d.label || d.label === "-" || d.max <= d.min || d.none || (d.fmt === 8 && d.names.length)) continue; const say = sayer(n, +id, d, p, 64, info.rel % 100 >= 28); if (!say) { none.add(d.label + ":" + d.fmt); continue; }
      const pn = PANELS[n], on = pn ? id in pn : id >= 64 && id < 72; knobs++; for (let v = d.min; v <= d.max; v++) L.push([on ? (pn ? "p" : "o") : "u", d, v, say(v), n + " " + d.label]); } }
  const o = unitSays(REF, L.map(([m, d, v]) => [m, d, v])); let bad = 0; L.forEach(([m, d, v, s, w], i) => { if (![o[i], o[i] + " " + d.unit].some((x) => x.toUpperCase() === s.toUpperCase()) &&   // (a semitone's ST: the panel has no room for it)
    bad++ < 20) console.log(w, d.fmt, d.min, d.max, v, "editor", s, "unit", o[i]); });
  console.log(`${knobs} knobs, ${L.length} values, different: ${bad}; as every firmware's: ${[...none].join(", ")}`); assert.equal(bad, 0);
}
console.log("say27: OK"); process.exit(0);
