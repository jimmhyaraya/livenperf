// SPDX-License-Identifier: GPL-3.0-only
// One drum of a user kit heard in the page: a LIVEnPERF of its own (the site's emulator, ../emu/livenperf.wasm, about 0.85 MB, fetched at the first
// press) with nothing of the person's in it: the kit goes to its K1, its bank 1 plays K1, a note is rendered and played. The unit
// connected is never touched. An emulator before 2.5 has no user kits: error "noKits".
import { Link, splitFrames, bkList, bkRead, bkWrite } from "./proto.js?v=8ce37bbb";
import { SONG5, LNP } from "./format.js?v=8ce37bbb";
import { KITS, kitBytes } from "./kits.js?v=8ce37bbb";
// the note of each drum, in the page's order (drums.c LANE_NOTE); the drums' MIDI channel as it comes: 10
const NOTE = [36, 35, 38, 39, 42, 46, 44, 37, 40, 43, 48, 49, 51, 70, 63, 56], CH = 9, RATE = 44100, BLOCK = 512;
let unit = null, ctx = null, held = null, last = null;
async function boot(url) {
  const res = await fetch(url); if (!res.ok) throw new Error("emulator " + res.status);
  const mod = await WebAssembly.compile(await res.arrayBuffer()), imports = {};
  for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (imports[i.module] ??= {})[i.name] = () => 0;
  const ex = (await WebAssembly.instantiate(mod, imports)).exports;
  ex._initialize(); ex.web_nor_erase(); ex.web_master(700); ex.web_boot();
  const run = (ms) => { for (let k = 0; k < (ms * RATE) / 1000; k += BLOCK) ex.web_render(BLOCK); };
  run(3000);
  const link = new Link((d) => {
    new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), d.length).set(d);
    const n = ex.web_sysex(d.length), out = n ? Uint8Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_out(), n)) : [];
    setTimeout(() => { for (const f of splitFrames(out)) link.receive(f); run(20); }, 0);
  }, { timeout: 3000 });
  const rq = (r, o) => link.request(r, o), list = await bkList(rq), on = (id) => list.find((x) => x.id === id);
  if (!on(KITS.OBJ)) throw Object.assign(new Error("the emulator has no user kits"), { key: "noKits" });
  return { ex, run, rq, bank: Uint8Array.from(await bkRead(rq, on(LNP.OBJ_SONG0))), ready: false };
}
// press: called in the click itself, before anything is awaited (a browser lets the page sound only then)
export function hearDrum(kit, drum, url = new URL("../emu/livenperf.wasm", location.href).href) {
  ctx ??= new (window.AudioContext || window.webkitAudioContext)();
  if (ctx.state !== "running") ctx.resume();
  const job = (last || Promise.resolve()).catch(() => {}).then(async () => {
    const u = await (unit ??= boot(url).catch((e) => { unit = null; throw e; }));
    const id = kit.join();
    if (held !== id) {
      held = null;
      await bkWrite(u.rq, KITS.OBJ, kitBytes([kit, ...new Array(KITS.N - 1).fill(null)]));
      if (!u.ready) { u.bank[SONG5.dkit] = KITS.K0; await bkWrite(u.rq, LNP.OBJ_SONG0, u.bank); u.ready = true; }
      u.run(300); held = id;
    }
    const n = 80, l = new Float32Array(n * BLOCK), r = new Float32Array(n * BLOCK), { ex } = u;
    ex.web_midi(0x90 | CH, NOTE[drum], 110);
    for (let k = 0; k < n; k++) { ex.web_render(BLOCK); l.set(new Float32Array(ex.memory.buffer, ex.web_out_l(), BLOCK), k * BLOCK); r.set(new Float32Array(ex.memory.buffer, ex.web_out_r(), BLOCK), k * BLOCK); }
    ex.web_midi(0x80 | CH, NOTE[drum], 0); u.run(600);
    const b = ctx.createBuffer(2, l.length, RATE), s = ctx.createBufferSource();
    b.copyToChannel(l, 0); b.copyToChannel(r, 1); s.buffer = b; s.connect(ctx.destination); s.start();
    return l.reduce((m, x) => Math.max(m, Math.abs(x)), 0);       // (its peak: for the tests)
  });
  last = job; return job;
}
