// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: the MIDI transport, swappable. Everything above this layer (the connection, the protocol, the
// screens) talks only to a Backend and the Ports it opens, so the same code runs on the web today and inside the
// native app later (Capacitor + one small MIDI module per platform: CoreMIDI on iOS, android.media.midi on Android).
//
//   Backend = {
//     kind:        "webmidi" | "native" | "emu" | "demo"
//     available()  -> boolean            can it work here at all (no prompt)
//     async list() -> [{id, name}]       the MIDI ports that have both an input and an output, connected now
//     async open(id) -> Port             opens one (the same id after an unplug/replug opens it again)
//     onchange(cb)                       cb() when a port appears or goes (a hint to look again; may be spurious)
//   }
//   Port = {
//     id, name
//     send(bytes)                        one complete MIDI message (here: a whole SysEx frame F0..F7); throws if gone
//     onmessage = (Uint8Array) => {}     one complete message from the device
//     onclose = () => {}                 the port went away (cable out, device off, app suspended by the system)
//     close()                            idempotent; onclose is not called for a close the app asked for
//   }
// A backend never retries and never keeps state across ports: reconnecting is js/conn.js's job.
export const FM1_PORT = /fm-1|fm1|m-vave|felucca|sloop|livenperf/i;
export const GENERIC_PORT = /usb-midi|composite|sinco|clipper/i;

// the ports worth trying, the FM-1's own names first (the same order as the web editor)
export function candidates(ports) {
  const a = ports.filter((p) => FM1_PORT.test(p.name || ""));
  const b = ports.filter((p) => !a.includes(p) && GENERIC_PORT.test(p.name || ""));
  return a.concat(b);
}

// small helper: a port object with the callbacks wired safely (a throwing handler never breaks the transport)
export function makePort(id, name, sendFn, closeFn) {
  let open = true;
  const port = {
    id, name, onmessage: null, onclose: null,
    get open() { return open; },
    send(bytes) { if (!open) throw Object.assign(new Error("port closed"), { key: "lost" }); sendFn(bytes); },
    close() { if (!open) return; open = false; try { closeFn && closeFn(); } catch { /* already gone */ } },
    // for the backends:
    _rx(bytes) { if (open && port.onmessage) try { port.onmessage(bytes); } catch (e) { console.error(e); } },
    _lost() { if (!open) return; open = false; try { closeFn && closeFn(); } catch { /* */ } if (port.onclose) try { port.onclose(); } catch (e) { console.error(e); } },
  };
  return port;
}
