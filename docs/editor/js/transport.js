// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF editor: the three ways to reach a device. Each gives {rq(r, opt), close(), name}.
//   usb:  an FM-1 over USB-MIDI (Web MIDI with SysEx: Chrome / Edge on a computer, Chrome on Android)
//   emu:  the LIVEnPERF emulator (docs/emu) in another tab of this site, by postMessage
//   demo: a simulated FM-1 in this page (js/mock.js), with Jim's set
import { Link, splitFrames } from "./proto.js?v=6a4733f8";
import { makeMockDevice } from "./mock.js?v=6a4733f8";

export const hasWebMidi = () => typeof navigator !== "undefined" && !!navigator.requestMIDIAccess;
// the FM-1's own names first; the generic USB names (what some systems call it) only when none of those answers
const FM1_PORT = /fm-1|fm1|smk|m-vave|felucca|sloop|livenperf|yei/i, GENERIC_PORT = /usb-midi|composite|sinco|clipper/i;

// the model and version the unit reports to the update handshake ("SMK-37 Pro_909"), as the installer reads it; null
// when nothing answers (an older firmware, another port). Only that query is sent: it changes nothing on the unit
const HS_QUERY = [0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7];
function unpack7(s) { const o = []; let a = 0, n = 0; for (const b of s) { a |= (b & 127) << n; n += 7; while (n >= 8) { o.push(a & 255); a >>>= 8; n -= 8; } } return o; }
export function parseIdentity(pkt) {
  if (!pkt || pkt[0] !== 0xF0 || pkt[pkt.length - 1] !== 0xF7) return null;
  const d = unpack7(Array.from(pkt).slice(1, -1));
  if (d.length !== 34 || d[0] !== 0 || d[1] !== 0x59 || d[2] !== 0x11) return null;
  const txt = String.fromCharCode(...d.slice(6, 33)).replace(/\0+$/, ""), m = /^([^_]+)_(\d+)$/.exec(txt);
  return m ? { text: txt, model: m[1], version: +m[2] } : null;
}
function identify(input, output) {
  return new Promise((res) => {
    const prev = input.onmidimessage;
    const done = (v) => { clearTimeout(tm); input.onmidimessage = prev; res(v); };
    const tm = setTimeout(() => done(null), 800);
    input.onmidimessage = (e) => { const id = parseIdentity(e.data); if (id) done(id); else if (prev) prev(e); };
    try { output.send(HS_QUERY); } catch { done(null); }
  });
}

function linked(send, onPush) {
  const link = new Link(send, { timeout: 400, onPush });
  return { link, rq: (r, opt) => link.request(r, opt) };
}

// the notes of every MIDI input (the unit's keys if it sends them, any keyboard plugged in): cb(note, vel) on each
// note-on; returns the function that stops listening (null: no Web MIDI or not allowed)
let lastAccess = null;
export async function midiNotes(cb) {
  if (!hasWebMidi()) return null;
  try { lastAccess = lastAccess || (await navigator.requestMIDIAccess()); } catch { return null; }
  const f = (e) => { const d = e.data; if (d && d.length >= 3 && (d[0] & 0xF0) === 0x90 && d[2] > 0) cb(d[1], d[2]); };
  const ins = [...lastAccess.inputs.values()];
  ins.forEach((i) => { i.addEventListener("midimessage", f); if (i.open) i.open().catch(() => {}); });
  return () => ins.forEach((i) => i.removeEventListener("midimessage", f));
}

// (2026-12-16, live recording into a pattern) note-ons and note-offs with their time: cb(note, velocity, on, timeStamp ms)
export async function midiEvents(cb) {
  if (!hasWebMidi()) return null;
  try { lastAccess = lastAccess || (await navigator.requestMIDIAccess()); } catch { return null; }
  const f = (e) => { const d = e.data, k = d && d[0] & 0xF0; if (d && d.length >= 3 && (k === 0x90 || k === 0x80)) cb(d[1], d[2], k === 0x90 && d[2] > 0, e.timeStamp || performance.now()); };
  const ins = [...lastAccess.inputs.values()];
  ins.forEach((i) => { i.addEventListener("midimessage", f); if (i.open) i.open().catch(() => {}); });
  return ins.length ? () => ins.forEach((i) => i.removeEventListener("midimessage", f)) : null;
}

let usbOut = null;
// one MIDI channel message to the FM-1 on USB; false when there is none
export function usbMidi(bytes) {
  if (!usbOut) return false;
  try { usbOut.send(Array.from(bytes)); return true; } catch { return false; }
}

export async function openUsb({ onPush, onLost } = {}) {
  if (!hasWebMidi()) throw Object.assign(new Error("noMidi"), { key: "noMidi" });
  let access;
  try { access = await navigator.requestMIDIAccess({ sysex: true }); }
  catch { throw Object.assign(new Error("denied"), { key: "denied" }); }
  lastAccess = access;
  for (const re of [FM1_PORT, GENERIC_PORT]) {
  const live = (p) => p.state !== "disconnected" && re.test(p.name || "");
  const ins = [...access.inputs.values()].filter(live), outs = [...access.outputs.values()].filter(live);
  for (const input of ins) {
    const nm = input.name || "";                               // (Windows: "MIDIOUT2 (LIVEnPERF FM-1)" pairs with "LIVEnPERF FM-1")
    const output = outs.find((o) => o.name === nm) || outs.find((o) => nm && o.name && (o.name.includes(nm) || nm.includes(o.name))) || (outs.length === 1 ? outs[0] : null);
    if (!output) continue;
    const { link, rq } = linked((d) => output.send(d), onPush);
    input.onmidimessage = (e) => link.receive(e.data);
    try {
      await rq([1, []], { timeout: 500, retries: 3 });          // INFO: the first one that answers is the FM-1
      access.onstatechange = (e) => { if (e.port === input && e.port.state === "disconnected") { if (usbOut === output) usbOut = null; link.close(); onLost && onLost(); } };
      const id = await identify(input, output);
      usbOut = output;
      return { name: input.name, id, rq, close: () => { if (usbOut === output) usbOut = null; link.close(); input.onmidimessage = null; access.onstatechange = null; } };
    } catch { link.close(); input.onmidimessage = null; }
  }
  }
  throw Object.assign(new Error("noDevice"), { key: "noDevice" });
}

// the emulator: opened in a tab of this site (or found already open); it answers {lnp: "ready"} once switched on
let emuWin = null;
export function openEmu({ onPush, onWaiting, onRestart } = {}) {
  const url = new URL("../emu/?editor=1", location.href).href;
  if (!emuWin || emuWin.closed) emuWin = window.open(url, "livenperf-emu");
  if (!emuWin) return Promise.reject(Object.assign(new Error("popup"), { key: "popup" }));
  return new Promise((resolve, reject) => {
    let id = 0, done = false;
    const pend = new Map();
    const { link, rq } = linked((d) => {
      const k = ++id;
      pend.set(k, true);
      emuWin.postMessage({ lnp: "sysex", id: k, bytes: Array.from(d) }, location.origin);
    }, onPush);
    const onMsg = (e) => {
      const m = e.data;
      if (e.origin !== location.origin || e.source !== emuWin || !m || typeof m.lnp !== "string") return;
      if (m.lnp === "ready" && !done) {
        done = Date.now(); clearInterval(hello);
        resolve({ name: "Emulator " + (m.version || ""), rq, close: () => { link.close(); window.removeEventListener("message", onMsg); } });
      } else if (m.lnp === "ready") { if (onRestart && Date.now() - done > 3000) onRestart(); }   // (on again: a reload, GLO > RESET;
                                                       // a late answer to the hellos of the connection is not one)
      else if (m.lnp === "sysex-reply") { pend.delete(m.id); for (const f of splitFrames(m.bytes)) link.receive(f); }
      else if (m.lnp === "push") for (const f of splitFrames(m.bytes)) link.receive(f);
    };
    window.addEventListener("message", onMsg);
    const t0 = Date.now();
    const hello = setInterval(() => {                           // (it may be open already, and on)
      if (emuWin.closed) { clearInterval(hello); window.removeEventListener("message", onMsg); if (!done) reject(Object.assign(new Error("emuClosed"), { key: "emuClosed" })); return; }
      emuWin.postMessage({ lnp: "hello" }, location.origin);
      if (onWaiting && Date.now() - t0 > 1500) onWaiting();
    }, 500);
  });
}

// (2026-12-17, the play panel) one MIDI channel message to the emulator tab; false when there is none open
export function emuMidi(bytes) {
  if (!emuWin || emuWin.closed) return false;
  emuWin.postMessage({ lnp: "midi", bytes: Array.from(bytes) }, location.origin);
  return true;
}

export function openDemo({ onPush, board = 0, u2 = false, s3 = false, vel = false, engines, presets, kits = false, d26 = null, d27 = false, sv = null, vint = false } = {}) {
  const dev = makeMockDevice({ latency: 3, board, u2, s3, vel, engines, presets, kits, d26, d27, sv, vint });
  const { link, rq } = linked((d) => dev.send(d), onPush);
  dev.onmessage = (d) => link.receive(d);
  globalThis.__lnpDemo = dev;                                    // (the tests look at the demo unit)
  return Promise.resolve({ name: board === 1 ? "Demo SMK-37" : "Demo FM-1", rq, close: () => link.close(), mock: dev });
}
