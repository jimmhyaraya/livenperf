// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
//
// The FM-1 USB-MIDI update protocol (M-UPGRADE compatible) over WebMIDI.
// Step 1: the running firmware reads parts of the package and stages the update
// loader. Step 2: the loader reads the whole image and writes it. In both steps
// the device sends cmd 0x30 read requests on the logical image and we answer.

const HS_QUERY = [0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7];
const UPGRADE = [0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7];
const MAXDATA = 512;
// (LIVEnPERF, 2026-12-24) the waits, on a worker's clock: a browser holds back the timers of a tab that is not in view (once
// a second, and once a minute after five minutes), so the 10 ms before each answer became 1000 and an install went 90
// times slower, or stopped. A worker's are not held back. The same times; without workers (node, a page that forbids
// them), the page's own timers
let clock;                                                 // the worker, null: none
const ticks = new Map();                                   // id -> what to do
let tickId = 0;
function startClock() {
  clock = null;
  if (typeof Worker === "undefined" || typeof Blob === "undefined" || typeof window === "undefined") return;
  try {
    const u = URL.createObjectURL(new Blob(["onmessage = (e) => { const [id, ms] = e.data; setTimeout(() => postMessage(id), ms); };"], { type: "text/javascript" }));
    const w = new Worker(u);
    w.onmessage = (e) => { const f = ticks.get(e.data); if (f) f(); };
    w.onerror = () => { clock = null; };                   // (it did not start: the page's timers from now on)
    clock = w;
  } catch (_) { clock = null; }
}
// f after ms -> a function that calls it off. The page's own timer stays behind the worker's, later: a wait always ends
export function after(ms, f) {
  if (clock === undefined) startClock();
  const id = ++tickId;
  const off = () => { clearTimeout(tm); ticks.delete(id); };
  const go = () => { off(); f(); };
  const tm = setTimeout(go, clock ? ms + 1000 : ms);
  if (clock) { ticks.set(id, go); clock.postMessage([id, ms]); }
  return off;
}
export const sleep = (ms) => new Promise((r) => after(ms, r));
const IS_OTA = (id) => /^ota-/i.test(id.model);
// the update loader of SLOOP / Felucca packages ("ota-FM-1_9XX"). A device left in the update mode of another
// firmware (the stock updater's loader) is never written: its loader may lay the image out differently.
// LIVEnPERF (DevOps 2026-12-08): the SMK-37 Pro and Elite packages' loaders too.
// (LIVEnPERF 2.3.2, The Firmware Hub) an FM-1 release's loader is "ota-" + its identity, ota-FM-1_567XYZ; up to 2.3.1
// ota-FM-1_900, as Felucca's: both are ours (a unit on 2.3.1 updating starts its new package's loader)
const OUR_APP = /^(FM-1|SMK-37 (Pro|Elite))_(9\d\d|56[78]\d{3})$/i;     // (SLOOP, LIVEnPERF, its Yei Edition)
export const OUR_LOADER = (id) => /^ota-(FM-1|SMK-37 (Pro|Elite))_(9\d\d|567\d{3})$/i.test(id.text);
// the MIDI ports the installer may probe (never other gear): the FM-1 under SLOOP / Felucca ("Felucca"), under
// CLIPPER ("Clipper", its sister firmware), under a firmware named after itself ("SLOOP"), the update loaders, and
// the names Windows / macOS give the stock firmware
// LIVEnPERF: and the SMK-37 ("SMK-37 Pro", "SMK-37 Elite")
export const FM1_PORT = /livenperf|fm-1|smk|felucca|sloop|clipper|ota|composite|sinco|usb-midi/i;   // (1.1: "LIVEnPERF FM-1"…)
// the SMK-37 Pro and Elite: one keyboard under two names (an Elite with an older firmware reports a Pro)
const SMK = /^SMK-37 (Pro|Elite)$/i;
export const sameKeyboard = (a, b) => a === b || (SMK.test(a) && SMK.test(b));

// errors carry a code the pages translate: notfound, model, stopped, noloader, lost, noreturn,
// mismatch (detail: the identity the device reports), badreq, foreign (detail: the loader's identity)
function fail(code, msg, detail = "") { const e = new Error(msg); e.code = code; e.detail = detail; return e; }

export function pack7(data) {
  const out = []; let acc = 0, nb = 0;
  for (const b of data) {
    acc |= b << nb; nb += 8;
    while (nb >= 7) { out.push(acc & 0x7F); acc >>>= 7; nb -= 7; }
  }
  if (nb) out.push(acc & 0x7F);
  return out;
}

export function unpack7(s) {
  const out = []; let acc = 0, nb = 0;
  for (const b of s) {
    acc |= (b & 0x7F) << nb; nb += 7;
    while (nb >= 8) { out.push(acc & 0xFF); acc >>>= 8; nb -= 8; }
  }
  return out;
}

function response(addr, data, fl = 0) {
  const len = data.length;
  const body = [0x00, 0x59, 0x30, (len + 8) & 0xFF, ((len + 8) >> 8) & 0xFF, 0, fl,
    addr & 0xFF, (addr >>> 8) & 0xFF, (addr >>> 16) & 0xFF, (addr >>> 24) & 0xFF,
    len & 0xFF, (len >> 8) & 0xFF, 0, ...data];
  let s = 0;
  for (let i = 6; i < body.length; i++) s += body[i];
  body.push(~s & 0xFF);
  return [0xF0, ...pack7(body), 0xF7];
}

function parseRequest(pkt) {
  if (pkt[0] !== 0xF0 || pkt[pkt.length - 1] !== 0xF7) return null;
  const u = unpack7(pkt.slice(1, -1));
  if (u.length !== 15 || u[0] !== 0 || u[1] !== 0x59 || u[2] !== 0x30) return null;
  let s = 0;
  for (let i = 6; i < 14; i++) s += u[i];
  if ((~s & 0xFF) !== u[14]) return null;
  return { fl: u[6], addr: (u[7] | (u[8] << 8) | (u[9] << 16) | (u[10] << 24)) >>> 0, len: u[11] | (u[12] << 8) | (u[13] << 16) };
}

function parseIdentity(pkt) {
  const d = unpack7(pkt.slice(1, -1));
  if (d.length !== 34 || d[0] !== 0 || d[1] !== 0x59 || d[2] !== 0x11) return null;
  const txt = String.fromCharCode(...d.slice(6, 33)).replace(/\0+$/, "");
  const m = /^([^_]+)_(\d+)$/.exec(txt);
  return m ? { text: txt, model: m[1], version: parseInt(m[2], 10) } : null;
}

// one MIDI in/out pair with a SysEx queue
class Link {
  constructor(input, output) {
    this.input = input; this.output = output; this.q = []; this.waiter = null;
    input.onmidimessage = (ev) => {
      if (ev.data[0] !== 0xF0) return;
      this.q.push(Array.from(ev.data));
      if (this.waiter) { const w = this.waiter; this.waiter = null; w(); }
    };
  }
  get lost() { return this.input.state === "disconnected" || this.output.state === "disconnected"; }
  // false when the port is gone (unplugged): WebMIDI throws on a disconnected output
  send(bytes) {
    try { this.output.send(bytes); return true; } catch (_) { return false; }
  }
  drain() { this.q.length = 0; }
  async read(ms) {
    if (!this.q.length) {
      let tm;
      await Promise.race([new Promise((r) => { this.waiter = r; }), new Promise((r) => { tm = after(ms, r); })]);
      tm();
      this.waiter = null;
    }
    return this.q.shift() || null;
  }
  // detach the callback only; do NOT close the MIDI ports. find()/probe() reuse the same input across
  // several output candidates (e.g. the always-present "Microsoft GS Wavetable Synth" is probed before
  // the FM-1's own output), and closing the input between candidates raced its re-open and broke the
  // handshake with a device that is present ("FM-1 not found" with the port listed). Leaving ports open
  // is the long-standing behaviour.
  close() { this.input.onmidimessage = null; }
}

async function handshake(link, tries = 3) {
  link.drain();
  for (let t = 0; t < tries; t++) {
    if (!link.send(HS_QUERY)) return null;
    const end = Date.now() + 1000;
    while (Date.now() < end) {
      const p = await link.read(end - Date.now());
      if (!p) break;
      const id = parseIdentity(p);
      if (id) return id;
    }
  }
  return null;
}

export class Updater {
  constructor(access, log) {
    this.access = access;
    this.log = log || (() => {});
  }

  // one input against its candidate outputs: the matching port first (same name, or one name contains
  // the other, so input "Felucca" pairs with output "MIDIOUT2 (Felucca)" without probing unrelated
  // outputs like "Microsoft GS Wavetable Synth"), then (the fallback) any live output. A pair counts
  // only when it answers the FM-1 handshake and passes the filter.
  async probe(input, outs, filter) {
    if (input.state === "disconnected") return null;
    const live = outs.filter((o) => o.state !== "disconnected");
    const nm = input.name || "";
    const named = live.filter((o) => o.name === nm || (nm && o.name && (o.name.includes(nm) || nm.includes(o.name))));
    for (const output of (named.length ? named : live)) {
      try { await input.open(); await output.open(); } catch (_) { continue; }
      const link = new Link(input, output);
      const id = await handshake(link, 2);
      if (id && (!filter || filter(id))) return { link, id, name: input.name };
      link.close();
    }
    return null;
  }

  // the FM-1 (or its update loader) among the MIDI ports. Named ports first (fast, and other gear is
  // never touched). With deep=true (hunting the re-enumerated update loader only), if no named port
  // matched, the remaining ports are probed too and accepted SOLELY when they answer the FM-1 handshake
  // (other gear returns no valid identity). Windows often names the update loader generically (e.g.
  // "USB MIDI Device"), so a name filter alone misses it and the loader seems to "not appear": this
  // handshake fallback is what makes the loader reliably found, without probing other gear when looking
  // for the running firmware (which always names itself).
  async find(filter, deep = false) {
    const outs = [...this.access.outputs.values()];
    const inputs = [...this.access.inputs.values()].filter((i) => i.state !== "disconnected");
    for (const input of inputs)
      if (FM1_PORT.test(input.name || "")) {
        const dev = await this.probe(input, outs, filter);
        if (dev) return dev;
      }
    if (deep)
      for (const input of inputs)
        if (!FM1_PORT.test(input.name || "")) {
          const dev = await this.probe(input, outs, filter);
          if (dev) return dev;
        }
    return null;
  }

  // the MIDI inputs there are, for the "not found" message: " (MIDI: a, b)" (a port the installer skipped shows)
  seen() {
    const names = [...this.access.inputs.values()].filter((p) => p.state !== "disconnected").map((p) => p.name || "?");
    return names.length ? ` (MIDI: ${names.join(", ")})` : " (MIDI: none)";
  }

  async waitFor(filter, ms, deep = false) {
    const end = Date.now() + ms;
    while (Date.now() < end) {
      const dev = await this.find(filter, deep);
      if (dev) return dev;
      await sleep(1000);
    }
    return null;
  }

  // serve read requests until the device asks for one of the finish addresses; stops early
  // when the port disappears (lost: true) instead of waiting out idleMs
  async serve(link, image, finishAddr, idleMs, onProgress) {
    let served = 0, last = Date.now();
    for (;;) {
      const pkt = await link.read(1000);
      if (!pkt) {
        if (link.lost) return { served, finished: false, lost: true };
        if (Date.now() - last > idleMs) return { served, finished: false };
        continue;
      }
      const r = parseRequest(pkt);
      if (!r) continue;
      last = Date.now();
      if (r.addr === 0xE0000000 || r.addr === 0xF0000000) {
        link.send(response(r.addr, [...new TextEncoder().encode("success"), 0]));
        if (r.addr === finishAddr) return { served, finished: true };
        continue;
      }
      if (r.len > MAXDATA || r.addr + r.len > image.length) throw fail("badreq", `bad request ${r.addr.toString(16)}+${r.len}`);
      await sleep(10);
      if (!link.send(response(r.addr, Array.from(image.subarray(r.addr, r.addr + r.len)), r.fl))) {
        return { served, finished: false, lost: true };
      }
      served++;
      if (onProgress) onProgress(served, r.addr);
    }
  }

  // full install: running firmware -> loader -> new firmware
  // opts.sameKeyboard (LIVEnPERF): an SMK-37 reporting the other SMK-37 model is accepted (the page asked the user)
  async install(image, product, onStep, opts = {}) {
    const step = onStep || (() => {});
    const dev = await this.find((id) => !IS_OTA(id));
    if (!dev) throw fail("notfound", "FM-1 not found (USB cable, and no other app using it?)", this.seen());
    const [model] = product.split("_");
    if (dev.id.model !== model && !(opts.sameKeyboard && sameKeyboard(dev.id.model, model))) { dev.link.close(); throw fail("model", `the device is ${dev.id.text}, the package is for ${product}`); }
    step("start", dev.id.text);
    dev.link.send(UPGRADE);
    await sleep(2000);
    const s1 = await this.serve(dev.link, image, 0xE0000000, 8000, (n) => step("verify", n));
    dev.link.close();
    if (!s1.finished) throw fail(s1.lost ? "lost" : "stopped", `the device ${s1.lost ? "was disconnected" : "stopped"} after ${s1.served} requests: nothing was written`);
    step("loader");
    await sleep(3000);
    const ota = await this.waitFor(IS_OTA, opts.loaderMs || 60000, true);
    // (Auditor 3 M1) only our loader, and the one of the model of this package: a factory loader, or another model's, in
    // update mode at the same time is never written
    if (ota && (!OUR_LOADER(ota.id) || ota.id.text.replace(/^ota-/i, "").split("_")[0].toLowerCase() !== model.toLowerCase())) {
      ota.link.close();
      throw fail("foreign", `an update loader that is not this package's appeared (${ota.id.text}): nothing was written to it`, ota.id.text);
    }
    if (!ota) throw fail("noloader", "the update loader did not appear. Replug the USB cable and press Install again: the device stays in update mode until it is finished.", this.seen());
    const s2 = await this.write(ota, image, step);
    if (!s2.finished) throw fail(s2.lost ? "lost" : "stopped", `the loader ${s2.lost ? "was disconnected" : "stopped"} after ${s2.served} requests. Replug and press Install again to resume.`);
    step("reboot");
    await sleep(3000);
    // (opts.backMs: macOS may hold a unit with a new USB name until "Allow the accessory to connect?" is answered)
    const back = await this.waitFor((id) => !IS_OTA(id), opts.backMs || 60000);
    if (!back) throw fail("noreturn", "the device did not come back: power-cycle it");
    back.link.close();
    if (back.id.text !== product) throw fail("mismatch", `installed, but the device reports ${back.id.text}`, back.id.text);
    step("done", back.id.text);
    return back.id.text;
  }

  // step 2 with the loader found by find()/waitFor()
  async write(ota, image, step) {
    ota.link.send(UPGRADE);
    await sleep(2000);
    const s2 = await this.serve(ota.link, image, 0xF0000000, 180000, (n) => step("write", n));
    ota.link.close();
    return s2;
  }

  // resume: the device is already in update mode (loader) -> true when the write finished. Only SLOOP's
  // own loader is resumed, except for the return to the official firmware (opts.product: the official
  // package, its identity checked once the FM-1 is back, after Felucca 1.0): that one is the official
  // loader's own image, as M-UPGRADE would write it
  async resume(image, onStep, opts = {}) {
    const ota = await this.find(IS_OTA, true);
    if (!ota) return false;
    // (LIVEnPERF 2.5, DevOps) one of ours waits: finished with ours, never with the official firmware, that covers the place
    // of the loaded language. By any loader of ours, not by its version: an SMK-37's says _900 in every one
    if (OUR_LOADER(ota.id) && opts.product && !OUR_APP.test(opts.product)) {
      ota.link.close();
      throw fail("finish", `the device is in LIVEnPERF's update mode (${ota.id.text}): finish that update with LIVEnPERF first; nothing was written`, ota.id.text);
    }
    // (Auditor 3 M2) opts.model: the model of this package; the loader of another one is not written (OUR_LOADER takes the SMK-37's too)
    if (!opts.product && opts.model && ota.id.text.replace(/^ota-/i, "").split("_")[0].toLowerCase() !== opts.model.toLowerCase()) {
      ota.link.close();
      throw fail("foreign", `the update loader is another model's (${ota.id.text}): nothing was written to it`, ota.id.text);
    }
    if (!OUR_LOADER(ota.id) && !opts.product) {
      ota.link.close();
      throw fail("foreign", `the FM-1 is in the update mode of another firmware (${ota.id.text}): finish that update with its own updater`, ota.id.text);
    }
    const step = onStep || (() => {});
    if (!(await this.write(ota, image, step)).finished) return false;
    if (opts.product) {
      step("reboot");
      await sleep(3000);
      const back = await this.waitFor((id) => !IS_OTA(id), opts.backMs || 60000);
      if (!back) throw fail("noreturn", "the FM-1 did not come back after the write: power-cycle it");
      back.link.close();
      if (back.id.text !== opts.product) throw fail("mismatch", `written, but the FM-1 reports ${back.id.text}`, back.id.text);
      step("done", back.id.text);
    }
    return true;
  }
}
