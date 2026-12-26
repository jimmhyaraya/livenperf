// SPDX-License-Identifier: GPL-3.0-only
// What every knob says, against the unit's own pages (js/unitsay.js).
//   node unitsay.mjs                  the formats' ends
//   node unitsay.mjs UNIT.wasm REF    and each value of each knob of each engine, as that unit describes it, compared letter by letter with
//                                     the firmware's C at that git ref (params.c param_format, built with gcc by test/unitsay-c.mjs); and what
//                                     INSERT's TYPE and ENV SYNC mean, compared with the C's tables
import assert from "node:assert/strict"; import { unitText, descNow } from "../js/unitsay.js";
const [W, REF] = process.argv.slice(2), q = (fmt, min, max, o = {}) => ({ fmt, min, max, names: [], unit: "", label: "X", ...o }), say = (d, ...v) => v.map((x) => unitText(d, x));
assert.deepEqual(say(q(4, 0, 127), 0, 63, 95, 127), [".050 Hz", "1.38 Hz", "7.42 Hz", "40.0 Hz"]);     // (Jim's 95)
assert.deepEqual(say(q(3, 0, 127), 0, 63, 127), ["1.0 ms", "96 ms", "10.0 s"]); assert.deepEqual(say(q(5, 0, 127), 0, 63, 127), ["30 Hz", "676 Hz", "16 kHz"]);
assert.deepEqual(say(q(1, 0, 127), 0, 64, 127), ["0 %", "50 %", "100 %"]); assert.deepEqual(say(q(2, -64, 63), -64, 0, 1, 63), ["-100 %", "0 %", "+1 %", "+98 %"]); assert.deepEqual(say(q(2, 0, 127), 0, 64), ["-100 %", "0 %"]);
assert.deepEqual(say(q(6, 0, 127), 0, 63, 127), ["OFF", "-25 dB", "7.5 dB"]); assert.deepEqual(say(q(7, -24, 24), -24, 1), ["-24 st", "+1 st"]); assert.deepEqual(say(q(15, -64, 63), -64, 0, 63), ["LP100 %", "OPEN", "HP100 %"]);
{ const p = Array(96).fill(0), d = q(1, 0, 127, { label: "INS A" }), a = q(3, 0, 127, { label: "ATK" }); p[53] = 6; assert.deepEqual([descNow(d, 54, p).label, unitText(descNow(d, 54, p), 127)], ["SPEED", "40.0 Hz"]); p[59] = 1; assert.equal(unitText(descNow(a, 1, p), 127), "4BAR"); p[59] = 0; assert.equal(descNow(a, 1, p), a); }
// the pictures' captions (gr-core.js): the knobs' words
{ const { fmtHz, fmtTime, fmtLfo } = await import("../js/gr-core.js"), up = (f, v) => unitText(q(f, 0, 127), v).toUpperCase(); for (let v = 0; v < 128; v++) { assert.equal(fmtTime(10000 ** (v / 127)), up(3, v)); assert.equal(fmtLfo(0.05 * 800 ** (v / 127)), up(4, v)); assert.equal(fmtHz(30 * (16000 / 30) ** (v / 127)), up(5, v)); } }
if (W) {
  const { makeUnits } = await import("./emu-unit.mjs"), { readInfo } = await import("../js/proto.js"), { SoundEditor } = await import("../js/sound.js"), { unitSays } = await import("./unitsay-c.mjs");
  const { OWN } = await import("../js/soundfile.js"), u = await (await makeUnits(W))(), info = await readInfo(u.rq), se = new SoundEditor(u.rq, info), L = []; let knobs = 0, kinds = new Set(); await se.borrow(0);
  const fresh = async (e, ids) => { se.descs.clear(); return se.describe(e, ids); }, ALL = Array.from({ length: info.nengines >= 30 ? OWN.VINT + (info.vint ? 1 : 0) : info.pcount }, (_, i) => i).filter((i) => i !== 63);
  for (let e = 0; e < info.nengines; e++) {
    if (info.engines[e] === "-") continue; await se.ask(8, [e, 0, se.seq()], 1500);
    for (const [id, d] of Object.entries(await se.describe(e, ALL))) { if (!d || !d.label || d.none || d.label === "-" || d.max <= d.min || (d.fmt === 8 && d.names.length)) continue; knobs++; kinds.add(d.fmt); for (let v = d.min; v <= d.max; v++) L.push([d, v, info.engines[e] + " " + id + " " + d.label]); }
  }
  // what TYPE and ENV SYNC mean, against the C's tables
  const { execFileSync } = await import("node:child_process"), C = execFileSync("git", ["show", `${REF}:firmware/src/params.c`], { encoding: "utf8", cwd: new URL("..", import.meta.url).pathname });
  const list = (n) => [...C.match(new RegExp(`\\*const ${n}\\[[^\\]]*\\] = \\{([^}]*)\\}`))[1].matchAll(/"([^"]*)"/g)].map((m) => m[1]), FM = { F_INT: 0, F_PCT: 1, F_LFOHZ: 4, F_CUTOFF: 5, F_DB: 6 };
  const rows = [...C.match(/INS_DESC\[3\]\[3\] = \{([\s\S]*?)\n\};/)[1].matchAll(/PU\("(\w+)", (\w+), (\d+), (\w+), (?:"(\w+)"|0)\)/g)].map((m) => [m[1], FM[m[2]], 0, 127, +m[3], m[4] === "0" ? [] : list(m[4]), m[5] || ""]);
  assert.equal(rows.length, 9); assert.equal(list("N_ITYPE").length, 9); assert.match(C, /type < 5 \? 0 : type == 5 \? 1 : 2/); const base = await se.describe(0, [1, 2, 4, 54, 55, 56]);
  for (let t = 1; t < 9; t++) for (let k = 0; k < 3; k++) { const p = Array(96).fill(0); p[53] = t; const m = descNow(base[54 + k], 54 + k, p); assert.deepEqual([m.label, m.fmt, m.min, m.max, m.def, m.names, m.unit], rows[(t < 5 ? 0 : t === 5 ? 1 : 2) * 3 + k]); for (let v = 0; v < 128; v++) L.push([m, v, `TYPE ${t} ${m.label}`]); }
  for (const id of [1, 2, 4]) { const p = Array(96).fill(0); p[59] = 1; const m = descNow(base[id], id, p); assert.deepEqual(m.names, list("ESYNC_NAMES")); for (let v = 0; v < 128; v++) L.push([m, v, "ENV SYNC " + m.label]); }
  const o = unitSays(REF, L.map(([d, v]) => ["u", d, v])); let bad = 0;
  L.forEach(([d, v, w], i) => { const s = unitText(d, v); if (s !== o[i] && bad++ < 20) console.log(w, d.fmt, d.min, d.max, v, "editor", s, "unit", o[i]); });
  console.log(`${knobs} knobs, formats ${[...kinds].sort((a, b) => a - b)}, ${L.length} values, different: ${bad}`); assert.equal(bad, 0);
}
console.log("unitsay: OK"); process.exit(0);
