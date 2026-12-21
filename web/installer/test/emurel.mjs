// SPDX-License-Identifier: GPL-3.0-only
// The release an emulator build answers in INFO is the version it is published as (QA Web: the 2.4 candidates say 123, 2.3, and
// the editor shows 2.3's pedal actions). The site's emulators are development builds: 100 + X * 10 + Y (lnp_ver.h).   node emurel.mjs livenperf.wasm 2.4
import { readFileSync } from "node:fs";
import { Link, splitFrames, readInfo } from "../../editor/js/proto.js";
const [, , file, ver] = process.argv, [a, b] = ver.split(".").map(Number), want = a * 10 + b;
const mod = await WebAssembly.compile(readFileSync(file)), imports = {};
for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (imports[i.module] ??= {})[i.name] = () => 0;
const ex = (await WebAssembly.instantiate(mod, imports)).exports;
ex._initialize(); ex.web_nor_erase(); ex.web_master(700); ex.web_boot();
const run = (ms) => { for (let k = 0; k < ms * 44.1; k += 512) ex.web_render(512); };
run(3000);
const link = new Link((d) => {
  new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), d.length).set(d);
  const len = ex.web_sysex(d.length), out = len ? Uint8Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_out(), len)) : [];
  setTimeout(() => { for (const f of splitFrames(out)) link.receive(f); run(20); }, 0);
}, { timeout: 3000 });
const { rel } = await readInfo((r, o) => link.request(r, o));
if (rel % 100 !== want) { console.error(`emurel: the emulator answers release ${rel}, not ${want} or ${100 + want} (v${ver})`); process.exit(1); }
console.log(`emurel: release ${rel}, as v${ver}`); process.exit(0);
