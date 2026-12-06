// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: the demo, a simulated FM-1 in the page (the web editor's js/mock.js, with its checks).
// unplug() / plug() let the tests (and anyone curious) pull the virtual cable.
import { makePort } from "./port.js?v=e1dd6c20";
import { makeMockDevice } from "#core/mock.js";

export function demoBackend(opts = {}) {
  const dev = opts.device || makeMockDevice({ latency: opts.latency ?? 3, ...(opts.mock || {}) });
  let plugged = true, port = null, silent = false;
  const listeners = new Set();
  const notify = () => { for (const cb of listeners) cb(); };
  dev.onmessage = (d) => { if (plugged && port) port._rx(d); };
  return {
    kind: "demo", device: dev,
    available: () => true,
    async list() { return plugged ? [{ id: "demo", name: "Demo FM-1" }] : []; },
    async open() {
      if (!plugged) throw Object.assign(new Error("unplugged"), { key: "lost" });
      // PING answers with the status byte (bit 0 playing, bit 1 SHOW) as proposed to the firmware; opts.oldPing: as today
      port = makePort("demo", "Demo FM-1", (d) => {
        if (!plugged || silent) return;
        if (!opts.oldPing && d.length === 6 && d[4] === 25) { setTimeout(() => plugged && port && port._rx(Uint8Array.from([0xF0, 0x7D, 0x46, 0x4C, 25, 0, (dev.playing ? 1 : 0) | (dev.show ? 2 : 0), 0xF7])), opts.latency ?? 3); return; }
        dev.send(d);
      }, () => { port = null; });
      return port;
    },
    onchange(cb) { listeners.add(cb); return () => listeners.delete(cb); },
    unplug() { if (!plugged) return; plugged = false; if (port) { const p = port; port = null; p._lost(); } notify(); },
    plug() { if (plugged) return; plugged = true; notify(); },
    get plugged() { return plugged; },
    silence(on) { silent = !!on; },                // the port stays, nothing answers (a frozen device)
  };
}
