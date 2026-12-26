// SPDX-License-Identifier: GPL-3.0-only
// In the page, before its scripts: a Yei Edition on USB-MIDI, its real SysEx code (ye-sysex.c's wasm, served at /ysx.wasm); or another unit (window.__wasm, __yeId).
(() => {
  if (!window.__yeiOff) localStorage.setItem("lnp-ed-yei", "1");   // (0.43.4: the Yei page is off for the public)
  const pack7 = (b) => { const o = []; let a = 0, n = 0; for (const x of b) { a |= x << n; n += 8; while (n >= 7) { o.push(a & 127); a >>>= 7; n -= 7; } } if (n) o.push(a & 127); return o; };
  const idFrame = (t) => { const d = new Uint8Array(34); d[1] = 0x59; d[2] = 0x11; for (let i = 0; i < t.length; i++) d[6 + i] = t.charCodeAt(i); return Uint8Array.from([0xF0, ...pack7(d), 0xF7]); };
  const input = { id: "i", name: "SMK-37 Elite", type: "input", state: "connected", onmidimessage: null, addEventListener() {}, removeEventListener() {}, open: async () => input };
  let ex = null, q = Promise.resolve(); const log = (window.__yeLog = []);
  const start = async () => {
    const mod = await WebAssembly.compile(await (await fetch(window.__wasm || "/ysx.wasm")).arrayBuffer()), im = {}; for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (im[i.module] ??= {})[i.name] = () => 0;
    const e = (await WebAssembly.instantiate(mod, im)).exports; e._initialize(); e.web_nor_erase(); e.web_master && e.web_master(700); e.web_boot(); for (let k = 0; k < 260; k++) e.web_render(512); window.__ye = e; return e;
  };
  const answer = (bytes) => input.onmidimessage && input.onmidimessage({ data: Uint8Array.from(bytes), timeStamp: performance.now() });
  const output = { id: "o", name: "SMK-37 Elite", type: "output", state: "connected", open: async () => output, send(d) {
    d = Array.from(d); if (d[0] !== 0xF0) { if (ex) ex.web_midi(d[0], d[1], d[2]); return; }
    q = q.then(async () => {
      ex = ex || (await start()); if (d[1] === 0 && d[2] === 0x32) { answer(idFrame(window.__yeId || "SMK-37 Elite_568075")); return; }
      log.push(d[4]); new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), d.length).set(d); const n = ex.web_sysex(d.length), out = n ? Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_out(), n)) : [];
      let a = 0; for (let i = 0; i < out.length; i++) if (out[i] === 0xF7) { answer(out.slice(a, i + 1)); a = i + 1; }
      ex.web_render(512); ex.web_render(512);
    });
  } };
  const access = { inputs: new Map([["i", input]]), outputs: new Map([["o", output]]), onstatechange: null, sysexEnabled: true };
  window.__yeGone = () => { input.state = output.state = "disconnected"; access.onstatechange && access.onstatechange({ port: input }); };
  navigator.requestMIDIAccess = async () => access;
})();
