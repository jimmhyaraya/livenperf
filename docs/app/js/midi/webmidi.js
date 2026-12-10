// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: Web MIDI backend (Chrome / Edge on a computer, Chrome on Android; not Safari, not iOS).
import { makePort } from "./port.js?v=1d53b8b2";

export function webMidiBackend(nav = globalThis.navigator) {
  let access = null, ask = null;
  const listeners = new Set();
  const opened = new Map();                     // id -> port
  async function getAccess() {
    if (access) return access;
    if (!ask) ask = nav.requestMIDIAccess({ sysex: true }).then((a) => {
      access = a;
      a.onstatechange = (e) => {
        const p = e.port;
        // an input or output of an open port went away: that port is lost
        if (p && p.state === "disconnected") for (const [id, port] of opened) if (p.id === id || p.name === port.name) { opened.delete(id); port._lost(); }
        for (const cb of listeners) cb();
      };
      return a;
    }, () => { ask = null; throw Object.assign(new Error("denied"), { key: "denied" }); });
    return ask;
  }
  const live = (p) => p.state !== "disconnected";
  return {
    kind: "webmidi",
    available: () => !!(nav && nav.requestMIDIAccess),
    async list() {
      const a = await getAccess();
      const outs = [...a.outputs.values()].filter(live);
      return [...a.inputs.values()].filter(live).map((i) => ({ id: i.id, name: i.name || "MIDI",
        _out: outs.find((o) => o.name === i.name) || (outs.length === 1 ? outs[0] : null) })).filter((p) => p._out);
    },
    async open(id) {
      const a = await getAccess();
      const input = a.inputs.get(id);
      if (!input || !live(input)) throw Object.assign(new Error("gone"), { key: "lost" });
      const outs = [...a.outputs.values()].filter(live);
      const output = outs.find((o) => o.name === input.name) || (outs.length === 1 ? outs[0] : null);
      if (!output) throw Object.assign(new Error("no output"), { key: "lost" });
      const port = makePort(id, input.name, (d) => output.send(d), () => { input.onmidimessage = null; opened.delete(id); });
      input.onmidimessage = (e) => port._rx(e.data);
      opened.set(id, port);
      return port;
    },
    onchange(cb) { listeners.add(cb); return () => listeners.delete(cb); },
  };
}
