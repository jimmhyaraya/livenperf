// SPDX-License-Identifier: GPL-3.0-only
// The firmware's side of our own Editor page (SDK 16): its frames in by vibe_wasm_editor_data_in, the replies out by the
// outbox and not by MIDI; MIDI's own replies still by MIDI; a page that is gone holds nothing back.
//   node targets/vibe/tests/edpage.mjs build/vibe/livenperf.wasm
import fs from "node:fs";
const memory = new WebAssembly.Memory({ initial: 512, maximum: 1024, shared: true });
const mod = new WebAssembly.Module(fs.readFileSync(process.argv[2] || "build/vibe/livenperf.wasm")), imp = {};
for (const i of WebAssembly.Module.imports(mod)) (imp[i.module] ||= {})[i.name] = i.kind === "memory" ? memory : () => -1;
const x = new WebAssembly.Instance(mod, imp).exports, mem = () => new Uint8Array((x.memory || memory).buffer), dv = () => new DataView((x.memory || memory).buffer);
let bad = 0; const ok = (c, m) => { console.log((c ? "ok    " : "FAIL  ") + m); if (!c) bad++; };
x._initialize?.(); x.vibe_wasm_init(48000);
const pages = [], midi = []; let taken = true;
const drain = () => { const o = x.vibe_wasm_editor_outbox(), n = dv().getUint32(o, true); if (n && taken) { pages.push(...mem().slice(o + 4, o + 4 + n).join(" ").split(/(?<= 247) /).map((s) => s.split(" ").map(Number))); dv().setUint32(o, 0, true); }
  const q = x.vibe_wasm_midi_out(), w = dv().getUint32(q, true); let r = dv().getUint32(q + 4, true); for (; r !== w; r = (r + 1) >>> 0) { const m = q + 16 + (r % 256) * 6; if (mem()[m + 2] === 0xF0) { const l = dv().getUint32(q + 12, true); midi.push([...mem().slice(q + 16 + 1536, q + 16 + 1536 + l)]); dv().setUint32(q + 12, 0, true); } } dv().setUint32(q + 4, r, true); };
const run = (s) => { for (let i = 0; i < s * 375; i++) { x.vibe_wasm_audio(128, 0); if (i % 6 === 0) x.vibe_wasm_draw(); drain(); } };
const page = (b) => { mem().set(b, x.vibe_wasm_editor_inbox()); x.vibe_wasm_editor_data_in(b.length); drain(); };
const usb = (b) => { mem().set(b, x.vibe_wasm_sysex_buf()); x.vibe_wasm_sysex_in(b.length); drain(); };
const F = (c, ...a) => [0xF0, 0x7D, 0x46, 0x4C, c, ...a, 0xF7], ed = (l) => l.filter((f) => f[1] === 0x7D && f[2] === 0x46);
run(3); pages.length = midi.length = 0;
page(F(1)); run(0.2); ok(ed(pages).length === 1 && pages[0][4] === 1 && pages[0].at(-1) === 0xF7 && !ed(midi).length, `INFO from the page: ${pages[0]?.length} bytes, by the page`);
pages.length = 0; usb(F(1)); run(0.2); ok(ed(midi).length >= 1 && !pages.length, "INFO by MIDI: by MIDI");
midi.length = 0; page([0xF0, 0x7D, 0x4C, 0x50, 7, 0, 1, 0xF7]); page([1, 2, 3]); page(F(1).slice(0, -1)); run(0.2); ok(!pages.length && !ed(midi).length, "what is not the editor's: nothing");
page(F(22, 1)); run(0.3); pages.length = 0; for (let i = 0; i < 40; i++) { page(F(1)); run(0.03); } ok(ed(pages).filter((f) => f[4] === 1).length === 40, "40 questions, 40 answers");
taken = false; for (let i = 0; i < 6; i++) page(F(1)); run(1.5); midi.length = 0; usb(F(1)); run(0.2); ok(ed(midi).length >= 1, "the page closed with answers waiting: MIDI is answered");
taken = true; run(0.1); pages.length = 0; page(F(1)); run(0.2); ok(ed(pages).some((f) => f[4] === 1), "opened again: answered");
console.log(bad ? `edpage: ${bad} FAILED` : "edpage: PASSED"); process.exit(bad ? 1 : 0);
