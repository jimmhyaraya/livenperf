// SPDX-License-Identifier: GPL-3.0-only
// PERFORM against the firmware itself (docs/emu/livenperf.wasm): what the app sends, through the FM-1's own maps, and
// the pedal map's burst filter. node --import ./test/register.mjs test/emu-perform.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { Link, splitFrames } from "#core/proto.js";
import { Store } from "#core/store.js";
import { parseState, STATE } from "../js/state.js";
import * as PF from "../js/perform.js";

const root = join(dirname(fileURLToPath(import.meta.url)), "../../..");
const mod = await WebAssembly.compile(readFileSync(join(root, "docs/emu/livenperf.wasm")));
const imports = {};
for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (imports[i.module] ??= {})[i.name] = () => 0;
const ex = (await WebAssembly.instantiate(mod, imports)).exports;
ex._initialize(); ex.web_nor_erase(); ex.web_master(700); ex.web_boot();
const run = (ms) => { const n = Math.round(ms * 44.1); for (let k = 0; k < n; k += 512) ex.web_render(512); };
run(3000);
const link = new Link((d) => {
  new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), d.length).set(d);
  const len = ex.web_sysex(d.length);
  const out = len ? Uint8Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_out(), len)) : [];
  setTimeout(() => { for (const f of splitFrames(out)) link.receive(f); run(20); }, 0);
}, { timeout: 2000 });
const rq = (r, o) => link.request(r, { ...o, timeout: 3000 });
const state = async () => { const a = await rq([STATE, [0]]); assert.equal(a[1], 0); return parseState(a.slice(2)); };
const midi = (b) => ex.web_midi(b[0], b[1], b[2]);
let n = 0;
const t = async (name, f) => { await f(); n++; console.log("ok -", name); };

const st = new Store(); await st.read(rq);
const M = PF.mapFrom(st.setobj);
await t("the map read from the FM-1: factory CONTROL / PEDAL channel 1, FILTER CC 3, PUNCH CC 30", async () => {
  assert.deepEqual([M.ctrl, M.pedal, M.filter.code, M.punch.code], [1, 1, 3, 30]);
});
await t("FILTER / SPACE / DUST from the pad reach the FM-1's performance knobs", async () => {
  midi(PF.msg(M.filter, 20)); midi(PF.msg(M.space, 90)); midi(PF.msg(M.dust, 50)); run(100);
  const s = await state(); console.log("   ", s.filter, s.space, s.dust);
  assert.deepEqual([s.filter, s.space, s.dust], [20, 90, 50]);
});
await t("LATCH tapped (press + release at once): on, again: off", async () => {
  midi(PF.msg(M.latch, 127)); midi(PF.msg(M.latch, 0)); run(150);
  assert.equal((await state()).latch, true);
  midi(PF.msg(M.latch, 127)); midi(PF.msg(M.latch, 0)); run(150);
  assert.equal((await state()).latch, false);
});
await t("two pedal codes together: the FM-1 drops them (why the app paces them)", async () => {
  midi(PF.msg(M.latch, 127)); midi(PF.msg(M.mute, 127)); run(150);
  const s = await state(); assert.equal(s.latch || s.mute, false);
  midi(PF.msg(M.latch, 0)); midi(PF.msg(M.mute, 0)); run(150);
});
await t("the same two, paced as the app sends them: both taken", async () => {
  let now = 0; const timers = [];
  const p = new PF.Pacer(midi, { now: () => now, later: (f, ms) => timers.push([now + ms, f]) });
  // (MUTE first: MUTE lets go of LATCH, lnp_mute_tgl)
  p.push(M.mute.code, PF.msg(M.mute, 127), true); p.push(M.mute.code, PF.msg(M.mute, 0), false);
  p.push(M.latch.code, PF.msg(M.latch, 127), true); p.push(M.latch.code, PF.msg(M.latch, 0), false);
  for (let k = 0; k < 40; k++) { run(10); now += 10; while (timers.length && timers[0][0] <= now) timers.shift()[1](); }
  const s = await state(); console.log("    latch", s.latch, "mute", s.mute);
  assert.equal(s.latch, true); assert.equal(s.mute, true);
});
await t("PUNCH / DROP held: on while held, off at the release", async () => {
  for (const k of ["punch", "drop"]) {
    midi(PF.msg(M[k], 127)); run(200); const on = (await state())[k];
    midi(PF.msg(M[k], 0)); run(200); const off = (await state())[k];
    console.log("   ", k, on, off); assert.equal(on, true); assert.equal(off, false);
  }
});
await t("SCREEN (STATE sub 3): the screen's name, as the manual's annex has it", async () => {
  const a = await rq([STATE, [3]]);
  assert.equal(a[0], 3);
  if (a[1] !== 0) { console.log("    (this emulator has no SCREEN: rc", a[1] + ")"); return; }
  let s = ""; for (let i = 2; i < a.length && a[i]; i++) s += String.fromCharCode(a[i]);
  console.log("   ", s); assert.match(s, /^[A-Z]/);
});
console.log(`emu-perform: ${n} tests passed`);
process.exit(0);
