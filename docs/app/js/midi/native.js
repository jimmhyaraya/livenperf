// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: the native backend, for the app built with Capacitor. The native side is a plugin named
// "LnpMidi" (one per platform: CoreMIDI on iOS, android.media.midi on Android) with this contract (docs: NATIVE.txt):
//   list()                 -> {ports: [{id: string, name: string}]}     ports with an input and an output, connected
//   open({id})             -> {}                                         rejects if the port is not there
//   send({id, data})       -> {}            data: number[] (one complete message, a SysEx frame F0..F7)
//   close({id})            -> {}
//   addListener("message", ({id, data}) => {})     one complete message (the plugin reassembles SysEx)
//   addListener("state",   ({id, state}) => {})    state: "connected" | "disconnected"
// Nothing else of the app changes between the web and the native build.
import { makePort } from "./port.js?v=dfa31c35";

export function nativeBackend(cap = globalThis.Capacitor) {
  const P = cap && cap.Plugins && cap.Plugins.LnpMidi;
  const opened = new Map();
  const listeners = new Set();
  let wired = false;
  function wire() {
    if (wired || !P) return;
    wired = true;
    P.addListener("message", ({ id, data }) => { const p = opened.get(id); if (p) p._rx(Uint8Array.from(data)); });
    P.addListener("state", ({ id, state }) => {
      if (state === "disconnected") { const p = opened.get(id); if (p) { opened.delete(id); p._lost(); } }
      for (const cb of listeners) cb();
    });
  }
  return {
    kind: "native",
    available: () => !!P,
    async list() { wire(); const r = await P.list(); return (r && r.ports) || []; },
    async open(id) {
      wire();
      const name = ((await P.list()).ports || []).find((p) => p.id === id)?.name || "MIDI";
      await P.open({ id });
      const port = makePort(id, name, (d) => { P.send({ id, data: Array.from(d) }).catch(() => port._lost()); },
        () => { opened.delete(id); P.close({ id }).catch(() => {}); });
      opened.set(id, port);
      return port;
    },
    onchange(cb) { wire(); listeners.add(cb); return () => listeners.delete(cb); },
  };
}
