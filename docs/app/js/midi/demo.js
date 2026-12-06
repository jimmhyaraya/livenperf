// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF Companion: the demo, a simulated FM-1 in the page (the web editor's js/mock.js, with its checks).
// unplug() / plug() let the tests (and anyone curious) pull the virtual cable.
import { makePort } from "./port.js?v=6c1e057a";
import { makeMockDevice } from "#core/mock.js";

export function demoBackend(opts = {}) {
  const dev = opts.device || makeMockDevice({ latency: opts.latency ?? 3, ...(opts.mock || {}) });
  let plugged = true, port = null;
  const listeners = new Set();
  const notify = () => { for (const cb of listeners) cb(); };
  dev.onmessage = (d) => { if (plugged && port) port._rx(d); };
  return {
    kind: "demo", device: dev,
    available: () => true,
    async list() { return plugged ? [{ id: "demo", name: "Demo FM-1" }] : []; },
    async open() {
      if (!plugged) throw Object.assign(new Error("unplugged"), { key: "lost" });
      port = makePort("demo", "Demo FM-1", (d) => { if (plugged) dev.send(d); }, () => { port = null; });
      return port;
    },
    onchange(cb) { listeners.add(cb); return () => listeners.delete(cb); },
    unplug() { if (!plugged) return; plugged = false; if (port) { const p = port; port = null; p._lost(); } notify(); },
    plug() { if (plugged) return; plugged = true; notify(); },
    get plugged() { return plugged; },
  };
}
