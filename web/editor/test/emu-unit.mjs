// SPDX-License-Identifier: GPL-3.0-only
// A unit for the tests: the emulator's wasm with its cmd link.   makeUnits(path) -> unit(nor)
import { readFileSync } from "node:fs";
import { Link, splitFrames, bkList, bkRead } from "../js/proto.js";
export async function makeUnits(path) {
  const mod = await WebAssembly.compile(readFileSync(path));
  async function unit(nor = null) {
    const imports = {}; for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (imports[i.module] ??= {})[i.name] = () => 0;
    const ex = (await WebAssembly.instantiate(mod, imports)).exports; ex._initialize();
    const flash = () => new Uint8Array(ex.memory.buffer, ex.web_nor(), ex.web_nor_size());
    if (nor) flash().set(nor); else ex.web_nor_erase();
    ex.web_master && ex.web_master(700); ex.web_boot();
    const run = (ms) => { for (let k = 0; k < ms * 44.1; k += 512) ex.web_render(512); };
    run(3000);
    const u = { puts: [], run, ex };
    const link = new Link((d) => {
      new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), d.length).set(d);
      const n = ex.web_sysex(d.length), out = n ? Uint8Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_out(), n)) : [];
      setTimeout(() => { for (const f of splitFrames(out)) link.receive(f); run(20); }, 0);
    }, { timeout: 3000 });
    u.rq = (r, o) => { if (r[0] === 36 && r[1][0] === 0) u.puts.push(r[1][1]); return link.request(r, { ...o, timeout: u.wait || 3000 }); };   // (BK_PUT begin: id)
    u.get = async (id) => { const it = (await bkList(u.rq)).find((x) => x.id === id); return it && it.len ? bkRead(u.rq, it) : new Uint8Array(0); };
    u.reboot = () => { run(4000); return unit(Uint8Array.from(flash())); };
    return u;
  }
  return unit;
}
