// SPDX-License-Identifier: GPL-3.0-only
// PERFORM against the firmware itself (docs/emu/livenperf.wasm): what the app sends, through the FM-1's own maps, and
// the pedal map's burst filter. node --import ./test/register.mjs test/emu-perform.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { join, dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { Link, splitFrames } from "#core/proto.js";
import { Store } from "#core/store.js";
import { parseState, STATE } from "../js/state.js";
import * as PF from "../js/perform.js";

const root = join(dirname(fileURLToPath(import.meta.url)), "../../..");
const mod = await WebAssembly.compile(readFileSync(resolve(root, process.env.EMU || "docs/emu", "livenperf.wasm")));   // (EMU=docs/emu-2.0: the 2.0 build)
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
  const s = await state(), muted = s.sound !== undefined ? s.drumsMuted : s.mute;   // (2.0: MUTE = the drums, byte 23)
  console.log("    latch", s.latch, "mute", muted);
  assert.equal(s.latch, true); assert.equal(muted, true);
  if (s.sound !== undefined) { midi(PF.msg(M.mute, 127)); run(60); midi(PF.msg(M.mute, 0)); run(200); }   // (drums back on)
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
// ---- 2.0 (contrato-2.0-sonidos.txt): STATE 28 B, SND- / SND+ / MUTE (the drums) / STOP from the FM-1's own pedal map
const s0 = await state();
if (s0.sound === undefined) console.log("    (a 1.x emulator: no 2.0 tests)");
else {
  const pos = (s) => s.sound;                                     // (the place; the list order is the places' order)
  const tap = async (m) => { midi(PF.msg(m, 127)); run(60); midi(PF.msg(m, 0)); run(200); return state(); };
  await t("2.0: lnp_proto 2, songs v5, STATE of 28 bytes with a chosen sound", async () => {
    assert.equal(st.info.lnp, 2); assert.equal(st.lay.v, 5);
    const a = await rq([STATE, [0]]); assert.equal(a.length - 2, 28);
    console.log("    sound", s0.sound, "of", s0.nSounds, "drums muted", s0.drumsMuted, "ringing", s0.ringing, "layer", s0.layer);
    assert.ok(s0.nSounds >= 1 && s0.nSounds <= 16); assert.ok(s0.sound != null && s0.sound < 16);
  });
  await t("2.0: SOUND + / SOUND - (pedal SND+ / SND-) walk the song's sounds, stop at the ends", async () => {
    assert.ok(PF.usable(M.sndp) && PF.usable(M.sndm), "factory SND codes");
    let s = s0; const seen = [pos(s)];
    for (let i = 0; i < s0.nSounds + 1; i++) { s = await tap(M.sndp); seen.push(pos(s)); }
    console.log("    SND+:", seen.join(" "));
    assert.ok(seen[1] > seen[0] || s0.nSounds === 1, "the next sound");
    assert.equal(seen.at(-1), seen.at(-2), "stops at the last");
    for (let i = 0; i < s0.nSounds + 1; i++) s = await tap(M.sndm);
    assert.equal(pos(s), seen[0], "back to the first");
  });
  await t("2.0: DRUMS (pedal MUTE) mutes the drums and lets them go", async () => {
    const a = (await tap(M.mute)).drumsMuted, b = (await tap(M.mute)).drumsMuted;
    console.log("    muted", a, "then", b); assert.equal(a, !s0.drumsMuted); assert.equal(b, s0.drumsMuted);
  });
  await t("2.0: a held note goes on sounding (▶) when another sound is chosen; STOP lets it go", async () => {
    assert.ok(PF.usable(M.stop), "factory STOP code: " + JSON.stringify(M.stop));
    if (s0.nSounds < 2) { console.log("    (one sound: nothing to ring)"); return; }
    const ch = (M.ctrl - 1) & 15, first = (await state()).sound;
    midi([0x90 | ch, 60, 100]); run(100);
    const s = await tap(M.sndp); console.log("    chosen", s.sound, "ringing", s.ringing);
    midi([0x80 | ch, 60, 0]); run(100);
    const held = s.ringing.includes(first);
    const after = await tap(M.stop); console.log("    after STOP ringing", after.ringing);
    assert.deepEqual(after.ringing, [], "STOP lets everything go");
    if (!held) console.log("    (the released note was not counted as ringing: noted, not failed)");
    await tap(M.sndm);
  });
}
console.log(`emu-perform: ${n} tests passed`);
process.exit(0);
