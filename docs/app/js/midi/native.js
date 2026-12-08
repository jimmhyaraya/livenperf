// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: the native backend, for the app built with Capacitor. The native side is a plugin named
// "LnpMidi" (one per platform: CoreMIDI on iOS, android.media.midi on Android) with this contract (docs: NATIVE.txt):
//   list()                 -> {ports: [{id: string, name: string}]}     ports with an input and an output, connected
//   open({id})             -> {}                                         rejects if the port is not there
//   send({id, data})       -> {}            data: number[] (one complete message, a SysEx frame F0..F7)
//   send({id, words})      -> {}            or, when the module says ump: true in list(): the same as UMP words
//   close({id})            -> {}
//   addListener("message", ({id, data}) => {})     one complete message (the plugin reassembles SysEx)
//   addListener("message", ({id, words}) => {})    or UMP words (MIDI 1.0 protocol), reassembled here (ump.js): iOS
//   addListener("state",   ({id, state}) => {})    state: "connected" | "disconnected"
// Nothing else of the app changes between the web and the native build.
import { makePort } from "./port.js?v=79e7110b";
import { toUmp, UmpReader } from "./ump.js?v=79e7110b";

export function nativeBackend(cap = globalThis.Capacitor) {
  const P = cap && cap.Plugins && cap.Plugins.LnpMidi;
  const opened = new Map();
  const listeners = new Set();
  let wired = false;
  function wire() {
    if (wired || !P) return;
    wired = true;
    P.addListener("message", ({ id, data, words }) => {
      const p = opened.get(id);
      if (!p) return;
      if (words) p._ump.feed(words); else p._rx(Uint8Array.from(data));
    });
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
      const r = await P.list(), info = ((r && r.ports) || []).find((p) => p.id === id) || {};
      const ump = !!(r && r.ump);
      await P.open({ id });
      const port = makePort(id, info.name || "MIDI",
        (d) => { P.send(ump ? { id, words: toUmp(d) } : { id, data: Array.from(d) }).catch(() => port._lost()); },
        () => { opened.delete(id); P.close({ id }).catch(() => {}); });
      port._ump = new UmpReader((b) => port._rx(b));
      opened.set(id, port);
      return port;
    },
    onchange(cb) { wire(); listeners.add(cb); return () => listeners.delete(cb); },
  };
}
