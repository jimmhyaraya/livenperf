// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF on VIBE, Port B (v_io.c): FOCUS with DATA + ENTER only, the rings, the buttons' lights.
//   node targets/vibe/tests/io_focus.mjs build/vibe/livenperf.wasm [screenshots dir]
// Through the SDK's exports as a host calls them (vibe_wasm_event / _audio / _draw); exits 1 on a failure.
import fs from 'fs';
const [, , wasmFile, shots] = process.argv;
let inst; const files = new Map();
inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(wasmFile)), { env: {
  vibe_host_log: () => {}, vibe_host_request: () => {},
  vibe_host_store: (op, np, nl, dp, len) => { const name = Buffer.from(inst.exports.memory.buffer, np, nl).toString(), f = files.get(name);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(inst.exports.memory.buffer, dp, n).set(f.subarray(0, n)); return n; }
    if (op === 1) { files.set(name, Buffer.from(new Uint8Array(inst.exports.memory.buffer, dp, len))); return 0; }
    if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(name); return 0; } if (op === 4) return 0; return -1; } } });
const e = inst.exports, sr = 48000, block = 128;
const EV_BUTTON = 3, EV_ENCODER = 4;
const VB = { F1: 0, OCT_DOWN: 7, OCT_UP: 8, ENTER: 9, K1: 10, K6: 15, RETURN: 16, HOME: 17, REC: 21, STOP: 22, PLAY: 23, DATA_PUSH: 24 };
const VE = { K1: 0, A: 4, B: 5, DATA: 6 };
e.vibe_wasm_init(sr);
let fb = null;
const step = (s) => { const nb = Math.max(1, Math.round(s * sr / block)); for (let i = 0; i < nb; i++) { e.vibe_wasm_audio(block, 0); if (i % 12 === 11) fb = e.vibe_wasm_draw(); } fb = e.vibe_wasm_draw(); };
const btn = (id, down) => e.vibe_wasm_event(EV_BUTTON, id, down ? 1 : 0, 0, 0);
const tap = (id, hold = 0.1) => { btn(id, 1); step(hold); btn(id, 0); step(0.15); };
const turn = (id, n) => { for (let i = 0; i < Math.abs(n); i++) { e.vibe_wasm_event(EV_ENCODER, id, 0, Math.sign(n), 0); step(0.05); } step(0.1); };
const view = () => e.lnp_vibe_view() & 255;
const px = () => new Uint16Array(e.memory.buffer, fb, 480 * 320);
const ORANGE = ((0xFF >> 3) << 11) | ((0x8A >> 2) << 5) | (0x1F >> 3);   // the frame, RGB565
function frameBox() {                                   // the orange pixels' bounding box, null = no frame
  const p = px(); let x0 = 1e9, y0 = 1e9, x1 = -1, y1 = -1;
  for (let y = 0; y < 320; y++) for (let x = 0; x < 480; x++) if (p[y * 480 + x] === ORANGE) { x0 = Math.min(x0, x); y0 = Math.min(y0, y); x1 = Math.max(x1, x); y1 = Math.max(y1, y); }
  return x1 < 0 ? null : { x0, y0, x1, y1 };
}
const leds = () => new Float32Array(e.memory.buffer, e.vibe_wasm_leds(), 96);
const btnLvl = (b) => leds()[57 + b], ringOf = (enc) => { const f = leds(); return f[89 + enc] ? { v: f[82 + enc], bip: f[89 + enc] === 3 } : null; };
let fails = 0, n = 0;
function ok(cond, what) { n++; if (cond) console.log('  ok  ', what); else { fails++; console.log('  FAIL', what); } }
function shot(name) {
  if (!shots) return;
  const p = px(), w = 480, h = 320, raw = Buffer.alloc((w * 3 + 1) * h);
  for (let y = 0; y < h; y++) { raw[y * (w * 3 + 1)] = 0; for (let x = 0; x < w; x++) { const v = p[y * w + x], o = y * (w * 3 + 1) + 1 + x * 3; raw[o] = (v >> 11) << 3; raw[o + 1] = ((v >> 5) & 63) << 2; raw[o + 2] = (v & 31) << 3; } }
  fs.mkdirSync(shots, { recursive: true }); fs.writeFileSync(`${shots}/${name}.rgb`, raw);
}

step(3.0);                                               // the boot, the splash
tap(VB.HOME);                                            // (the first start's quick start: any control closes it)
ok(view() === 1, `STAGE after the boot (view ${view()})`);
ok(frameBox() === null, 'no FOCUS frame at the start');
ok(ringOf(VE.K1) && ringOf(VE.K1).bip, 'STAGE: FILTER says where it stands, from the middle');
ok(ringOf(1) && !ringOf(1).bip, 'STAGE: SPACE says where it stands');
ok(ringOf(3) === null, 'STAGE: PUNCH (a chooser) turns free');

turn(VE.DATA, 2);                                        // FOCUS off: DATA is ALGORITHM (the track), nothing framed
ok(frameBox() === null, 'DATA turned with FOCUS off: no frame');
turn(VE.DATA, -2);

tap(VB.ENTER, 0.1);                                      // ENTER tapped: SAVE, no FOCUS
ok(frameBox() === null, 'ENTER tapped: no FOCUS');
tap(VB.RETURN); step(0.4);
ok(view() === 1, `back on STAGE (view ${view()})`);

tap(VB.ENTER, 0.8);                                      // ENTER held 0.6 s: FOCUS on, framed on the first control (A, the pick)
let b = frameBox();
ok(b && b.x0 < 10 && b.y1 < 45, `ENTER held: FOCUS on the pick ${JSON.stringify(b)}`);
shot('focus-stage-pick');
turn(VE.DATA, 1);                                        // B: on STAGE the tempo, top right
b = frameBox();
ok(b && b.x0 > 380 && b.y1 < 45, `DATA: the tempo ${JSON.stringify(b)}`);
turn(VE.DATA, 1);
b = frameBox();
ok(b && b.y0 > 200 && b.y1 < 285 && b.x0 < 20, `DATA: KNOB 1 ${JSON.stringify(b)}`);
shot('focus-stage-knob1');
const f0 = ringOf(VE.K1).v;                              // edit KNOB 1 (FILTER) with DATA alone
tap(VB.DATA_PUSH); turn(VE.DATA, 6); tap(VB.DATA_PUSH);
ok(ringOf(VE.K1).v > f0, `DATA pressed + DATA turned: FILTER up (${f0.toFixed(3)} -> ${ringOf(VE.K1).v.toFixed(3)})`);
tap(VB.DATA_PUSH); turn(VE.DATA, -6); tap(VB.DATA_PUSH);   // (back to 0)
turn(VE.DATA, 4);                                        // KNOB 2-4, then F1 GLO
b = frameBox();
ok(b && b.y0 > 278, `DATA: the row, F1 ${JSON.stringify(b)}`);
turn(VE.DATA, 1);                                        // F2 SOUNDS
tap(VB.ENTER); step(0.4);
ok(view() === 9, `ENTER on F2: BANK PRESETS, the first list (2.2) (view ${view()})`);
shot('focus-sounds');
b = frameBox();
ok(b !== null, `FOCUS stays on in PRESETS ${JSON.stringify(b)}`);
// up a level with A, as a stand-in: the pick, ENTER, DATA turned back
for (let i = 0; i < 20; i++) turn(VE.DATA, -1);
b = frameBox();
ok(b && b.x0 < 10 && b.y1 < 45, `DATA back to the pick ${JSON.stringify(b)}`);
tap(VB.ENTER); turn(VE.DATA, 2); step(0.3); tap(VB.ENTER); step(0.4);   // (2.1: A in the lists, the tabs)
ok(view() === 2, `A by DATA in the lists: ALL PRESETS, the third tab (2.2) (view ${view()})`);
tap(VB.RETURN); step(0.4); tap(VB.RETURN); step(0.4);   // (FOCUS takes the first RETURN, the second goes up)
ok(view() === 1, `RETURN: back to STAGE (view ${view()})`);
if (!frameBox()) { tap(VB.ENTER, 0.8); step(0.2); }   // (FOCUS on again)
// GLO by F1 with FOCUS
turn(VE.DATA, 6); tap(VB.ENTER); step(0.4);
ok(view() === 4, `F1 GLO by FOCUS (view ${view()})`);
shot('focus-glo');
// RETURN: FOCUS off
tap(VB.RETURN); step(0.2);
ok(frameBox() === null, 'RETURN: FOCUS off');
tap(VB.RETURN); step(0.4);

// (QA D-1) SOUNDS opened from STAGE: RETURN back to STAGE at once
tap(VB.F1 + 1); step(0.4); tap(VB.RETURN); step(0.4);
ok(view() === 1, `SOUNDS from STAGE: RETURN back to STAGE (view ${view()})`);
// NAME (SONG > NAME): its touch keyboard with FOCUS, a letter written by DATA + ENTER
tap(VB.F1 + 1); step(0.4); turn(VE.A, 1); step(0.4); tap(VB.ENTER); step(0.4);   // (2.1) PRESETS, BANKS by A, ENTER opens the bank
for (let i = 0; i < 3 && view() !== 7; i++) { turn(VE.A, 1); step(0.3); }   // (2.5: the pages by A everywhere)
ok(view() === 7, `NAME (view ${view()})`);
const nameArea = () => { const p = px(), a = []; for (let y = 36; y < 66; y++) for (let x = 112; x < 376; x++) a.push(p[y * 480 + x]); return a.join(','); };
const before = nameArea();
tap(VB.ENTER, 0.8);
turn(VE.DATA, 2);                                        // the pick, B, then the key A
b = frameBox();
ok(b && b.x0 < 12 && b.y0 >= 66 && b.y1 < 110, `DATA: the keyboard's first key ${JSON.stringify(b)}`);
shot('focus-name');
tap(VB.ENTER); step(0.3);
ok(nameArea() !== before, 'ENTER on a key: the letter written');
tap(VB.RETURN); step(0.2); tap(VB.RETURN); step(0.4);   // FOCUS off, out (the name as the song keeps it)

// the lights: PLAY lit while playing, dark when stopped
tap(VB.PLAY); step(1.0);
let lit = 0; for (let i = 0; i < 20; i++) { step(0.05); lit = Math.max(lit, btnLvl(VB.PLAY)); }
ok(lit > 0.3, `PLAY's light while playing (${lit})`);
tap(VB.STOP); step(0.5);
ok(btnLvl(VB.PLAY) < 0.3, `PLAY's light stopped (${btnLvl(VB.PLAY)})`);
tap(VB.K1 + 1); step(0.3);                               // K2 ENV: its light, as the FM-1 lights the page's button
ok(btnLvl(VB.K1 + 1) > 0.3, `K2 (ENV) lit on its page (${btnLvl(VB.K1 + 1)})`);
// a page of parameters: its knobs say where they stand
ok(ringOf(VE.K1) !== null, 'ENV: KNOB 1 says where it stands');

console.log(fails ? `FAILED ${fails} of ${n}` : `PASSED ${n}`);
process.exit(fails ? 1 : 0);
