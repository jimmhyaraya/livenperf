// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: the emulator (docs/emu, web only: it never goes inside the native app, GPLv3 vs the stores).
// Same bridge as the web editor (web/editor/PROTOCOL.txt section 3), seen as one MIDI port.
import { makePort } from "./port.js?v=d7caa96e";
import { splitFrames } from "#core/proto.js";

export function emuBackend(win = globalThis.window) {
  let emuWin = null, ready = false, version = "", midi = false;   // midi: the bridge takes plain MIDI too ({lnp:"midi"})
  const listeners = new Set();
  let port = null, hello = null;
  const onMsg = (e) => {
    const m = e.data;
    if (e.origin !== win.location.origin || !emuWin || e.source !== emuWin || !m || typeof m.lnp !== "string") return;
    if (m.lnp === "ready") { const was = ready; ready = true; version = m.version || ""; midi = !!m.midi; if (!was) for (const cb of listeners) cb(); }
    else if ((m.lnp === "sysex-reply" || m.lnp === "push") && port) for (const f of splitFrames(m.bytes)) port._rx(Uint8Array.from(f));
  };
  function watch() {
    if (hello) return;
    win.addEventListener("message", onMsg);
    hello = setInterval(() => {
      if (!emuWin || emuWin.closed) { if (ready || port) { ready = false; if (port) { const p = port; port = null; p._lost(); } for (const cb of listeners) cb(); } return; }
      emuWin.postMessage({ lnp: "hello" }, win.location.origin);
    }, 700);
  }
  return {
    kind: "emu",
    available: () => !!win,
    // opens the emulator's tab (from a click: browsers block pop-ups otherwise)
    launch() {
      // (an emulator window already open, even from before this page was reloaded, is found by its name and kept
      // as it is: navigating it again would switch it off. QA A1)
      if (!emuWin || emuWin.closed) {
        const w = win.open("", "livenperf-emu");
        let blank = true;
        try { blank = !w || w.location.href === "about:blank"; } catch { /* another site: open ours */ }
        const dir = (/[?&]emu=(emu[\w.-]*)/.exec(win.location.search) || [])[1] || "emu";   // (QA: ?emu=emu-2.0, another build)
        if (w && blank) w.location.href = new URL(`../${dir}/?editor=1`, win.location.href).href;
        emuWin = w;
      }
      if (!emuWin) throw Object.assign(new Error("popup"), { key: "popup" });
      watch();
      emuWin.postMessage({ lnp: "hello" }, win.location.origin);
    },
    async list() { return ready && emuWin && !emuWin.closed ? [{ id: "emu", name: "Emulator " + version }] : []; },
    async open() {
      if (!ready) throw Object.assign(new Error("emu off"), { key: "lost" });
      let k = 0;
      port = makePort("emu", "Emulator " + version, (d) => {
        if (d[0] === 0xF0) emuWin.postMessage({ lnp: "sysex", id: ++k, bytes: Array.from(d) }, win.location.origin);
        else if (midi) emuWin.postMessage({ lnp: "midi", bytes: Array.from(d) }, win.location.origin);
      }, () => { port = null; });
      return port;
    },
    // PERFORM's CC / notes: only an emulator whose bridge says {midi: true} in "ready" takes them
    get takesMidi() { return midi; },
    onchange(cb) { listeners.add(cb); return () => listeners.delete(cb); },
  };
}
