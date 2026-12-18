// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: the demo, a simulated FM-1 in the page (the web editor's js/mock.js, with its checks).
// unplug() / plug() let the tests (and anyone curious) pull the virtual cable.
import { makePort } from "./port.js?v=d7caa96e";
import { makeMockDevice } from "#core/mock.js";
import { decodeSetobj, decodeBank, LNP, songLayOf } from "#core/format.js";
import { encodeState } from "../state.js?v=d7caa96e";

export function demoBackend(opts = {}) {
  const dev = opts.device || makeMockDevice({ latency: opts.latency ?? 3, ...(opts.mock || {}) });
  let plugged = true, port = null, silent = false;
  const listeners = new Set();
  const notify = () => { for (const cb of listeners) cb(); };
  dev.onmessage = (d) => { if (plugged && port) port._rx(d); };
  // a small FM-1 transport for the demo (STATE.txt v1): the set in order, parts every 4 bars, QUANT 1 bar
  const sim = {
    watched: false, screen: null, timer: null, pos: 0, part: 0, next: null, barsLeft: null, six: 0, bar: 0, cue: null,
    sound: 0, nSounds: 9, drumsMuted: false, ringing: [],                // (2.0, opts.v2)
    set() { const so = decodeSetobj(dev.objs.get(LNP.OBJ_SETLIST)); return { so, slots: so.set.slot }; },
    song(slot) {                                         // (the unit's own song layout: 3, 4 or 14 a bank)
      if (slot == null) return null;
      const L = songLayOf(dev.objs), b = Math.floor(slot / L.perBank);
      return decodeBank(dev.objs.get(LNP.OBJ_SONG0 + b), b, L)[slot % L.perBank];
    },
    parts(so, slot) { const n = so.scn[slot].filter((p) => p.used).length; return Math.max(1, n); },
    state() {
      const { slots } = sim.set(), slot = slots[sim.pos] ?? null, sg = sim.song(slot);
      return { playing: dev.playing, show: !!dev.show, setPos: slot == null ? null : sim.pos, setN: slots.length, song: slot, part: sim.part,
        next: sim.next, barsLeft: sim.barsLeft, bar: sim.bar, six: sim.six, bpm: sg ? sg.bpm : 120, cue: sim.cue,
        ...(opts.v2 ? { sound: sim.sound, nSounds: sim.nSounds, drumsMuted: sim.drumsMuted, ringing: sim.ringing, layer: null } : {}) };
    },
    push() { if (sim.watched && plugged && port && !silent) port._rx(Uint8Array.from([0xF0, 0x7D, 0x46, 0x4C, 100, ...encodeState(sim.state()), 0xF7])); },
    cmd(sub) {
      const rep = (args) => setTimeout(() => plugged && port && !silent && port._rx(Uint8Array.from([0xF0, 0x7D, 0x46, 0x4C, 99, ...args, 0xF7])), opts.latency ?? 3);
      if (sub === 1) sim.watched = true;
      if (sub === 2) { sim.watched = false; rep([2, 0]); return; }
      if (sub === 3) {                                     // SCREEN (package 5): the screen's title; opts.noScreen: older
        if (opts.noScreen) { rep([3, 1]); return; }
        const t = sim.screen || (dev.show ? "SHOW STAGE" : "STAGE");
        rep([3, 0, ...[...t].map((c) => c.charCodeAt(0) & 127), 0]); return;
      }
      rep([sub, 0, ...encodeState(sim.state())]);
    },
    tick() {
      const { so, slots } = sim.set(), slot = slots[sim.pos];
      sim.six = (sim.six + 1) % 16;
      if (sim.six === 0) {
        sim.bar++;
        if (sim.next != null) { sim.barsLeft--; if (sim.barsLeft <= 0) { sim.part = sim.next; sim.next = null; sim.barsLeft = null; } }
        else if (sim.bar % 4 === 3 && slot != null) {
          const n = sim.parts(so, slot);
          if (sim.part + 1 < n) { sim.next = sim.part + 1; sim.barsLeft = 1; }
        }
      }
      sim.push();
      const sg = sim.song(slot);
      sim.timer = setTimeout(sim.tick, 60000 / ((sg && sg.bpm) || 120) / 4);
    },
    play() { if (dev.playing) return; dev.playing = true; sim.six = 15; sim.bar = -1; sim.part = 0; sim.next = null; sim.tick(); },
    stop() { dev.playing = false; clearTimeout(sim.timer); sim.six = 0; sim.bar = 0; sim.next = null; sim.barsLeft = null;
      if (sim.cue != null) { sim.pos = sim.cue; sim.cue = null; sim.part = 0; } sim.push(); },   // (QA D1: a new song starts at part 1)
    nextSong() { const n = sim.set().slots.length; if (dev.playing) sim.cue = Math.min(n - 1, sim.pos + 1); else { sim.pos = Math.min(n - 1, sim.pos + 1); sim.part = 0; } sim.push(); },
    toggleShow() { dev.show = !dev.show; sim.push(); },
    soundStep(d) { sim.sound = (sim.sound + d + sim.nSounds) % sim.nSounds; sim.push(); },   // (the demo wraps; the unit stops at the ends)
    drums() { sim.drumsMuted = !sim.drumsMuted; sim.push(); },
    stopRing() { sim.ringing = []; sim.push(); },
  };
  return {
    kind: "demo", device: dev, sim, v21: !!opts.v21,
    available: () => true,
    async list() { return plugged ? [{ id: "demo", name: "Demo FM-1" }] : []; },
    async open() {
      if (!plugged) throw Object.assign(new Error("unplugged"), { key: "lost" });
      // STATS (cmd 96) answered here as the firmware does (ver 1, n 35; 31 SHOW, 34 playing); opts.noStats: older firmware
      port = makePort("demo", "Demo FM-1", (d) => {
        if (!plugged || silent) return;
        if (!opts.noState && d.length === 7 && d[4] === 99) { sim.cmd(d[5]); return; }
        if (opts.noStats && d[4] === 96) return;           // (an older firmware: no answer; the editor's mock has STATS now)
        if (!opts.noStats && d.length === 6 && d[4] === 96) {
          const v = Array(35).fill(0); v[31] = dev.show ? 1 : 0; v[32] = 127; v[34] = dev.playing ? 1 : 0;
          const args = [1, 35, ...v.flatMap((x) => [0, 1, 2, 3, 4].map((k) => (x >> (7 * k)) & 127))];
          setTimeout(() => plugged && port && port._rx(Uint8Array.from([0xF0, 0x7D, 0x46, 0x4C, 96, ...args, 0xF7])), opts.latency ?? 3);
          return;
        }
        dev.send(d);
      }, () => { port = null; });
      return port;
    },
    onchange(cb) { listeners.add(cb); return () => listeners.delete(cb); },
    unplug() { if (!plugged) return; plugged = false; sim.watched = false; if (port) { const p = port; port = null; p._lost(); } notify(); },
    plug() { if (plugged) return; plugged = true; notify(); },
    get plugged() { return plugged; },
    silence(on) { silent = !!on; },                // the port stays, nothing answers (a frozen device)
  };
}
