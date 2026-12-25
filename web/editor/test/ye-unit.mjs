// SPDX-License-Identifier: GPL-3.0-only
// A Yei Edition for the tests: ye-unit.c's wasm.   yeUnit(path) -> {ex, run, dump, name, load, put}
import { readFileSync } from "node:fs"; import { yeAll, VINT } from "../js/ye.js";   // (112 values here, also of a YE of 111)
export async function yeUnit(path) {
  const mod = await WebAssembly.compile(readFileSync(path)), im = {}; for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (im[i.module] ??= {})[i.name] = () => 0;
  const ex = (await WebAssembly.instantiate(mod, im)).exports; ex._initialize(); ex.web_nor_erase(); ex.web_boot();
  const run = (ms) => { for (let k = 0; k < ms * 44.1; k += 512) ex.web_render(512); }; run(3000);
  const buf = () => new Int16Array(ex.memory.buffer, ex.x_buf(), ex.x_np()), str = (o) => { const b = new Uint8Array(ex.memory.buffer, o); let s = ""; for (let i = 0; b[i]; i++) s += String.fromCharCode(b[i]); return s; };
  const load = (i) => { const r = ex.x_load(i); run(400); return r; };
  return { ex, run, load, name: (i) => str(ex.x_name(i)), voice: () => { ex.x_vget(); return Buffer.from(new Uint8Array(ex.memory.buffer, ex.x_vb(), 128)).toString("base64"); }, dump: () => ({ engine: ex.x_dump(), p: yeAll([...buf()]) }),
    put(at, engine, p) { buf().set(p.length > ex.x_np() ? p.filter((_, i) => i !== VINT) : p); const rc = ex.x_store(at, engine); if (rc < 0) throw new Error("store " + rc); return load(at); } };
}
