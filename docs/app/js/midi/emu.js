// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF Companion: the emulator (docs/emu, web only: it never goes inside the native app, GPLv3 vs the stores).
// Same bridge as the web editor (web/editor/PROTOCOL.txt section 3), seen as one MIDI port.
import { makePort } from "./port.js?v=e300e0dd";
import { splitFrames } from "#core/proto.js";

export function emuBackend(win = globalThis.window) {
  let emuWin = null, ready = false, version = "";
  const listeners = new Set();
  let port = null, hello = null;
  const onMsg = (e) => {
    const m = e.data;
    if (e.origin !== win.location.origin || !emuWin || e.source !== emuWin || !m || typeof m.lnp !== "string") return;
    if (m.lnp === "ready") { const was = ready; ready = true; version = m.version || ""; if (!was) for (const cb of listeners) cb(); }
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
      if (!emuWin || emuWin.closed) emuWin = win.open(new URL("../emu/?editor=1", win.location.href).href, "livenperf-emu");
      if (!emuWin) throw Object.assign(new Error("popup"), { key: "popup" });
      watch();
      emuWin.postMessage({ lnp: "hello" }, win.location.origin);
    },
    async list() { return ready && emuWin && !emuWin.closed ? [{ id: "emu", name: "Emulator " + version }] : []; },
    async open() {
      if (!ready) throw Object.assign(new Error("emu off"), { key: "lost" });
      let k = 0;
      port = makePort("emu", "Emulator " + version,
        (d) => emuWin.postMessage({ lnp: "sysex", id: ++k, bytes: Array.from(d) }, win.location.origin), () => { port = null; });
      return port;
    },
    onchange(cb) { listeners.add(cb); return () => listeners.delete(cb); },
  };
}
