// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: the connection to the FM-1, built for the stage:
//   - finds the FM-1 among the backend's ports (INFO with the LIVEnPERF door), and keeps it;
//   - notices a lost cable at once (port closed) or within ~4 s (no answer to a PING while idle);
//   - reconnects by itself when the FM-1 comes back (port events, plus a slow look every few seconds), with no click;
//   - one request at a time (the protocol's Link); writes are serialised and never retried behind the person's back.
// It holds no data of its own: the working copy and the backups live elsewhere and survive a reconnect.
//
// states: "off" (not started) | "searching" (no FM-1 yet) | "ready" | "lost" (had one, looking for it again)
import { Link, readInfo, req } from "#core/proto.js";
import { candidates } from "./midi/port.js?v=106bb1b2";

const STATS = 96;

const HEARTBEAT_MS = 2000, HEARTBEAT_MISSES = 2, LOOK_MS = [1000, 2000, 3000, 5000];

export class Connection {
  constructor(backend, opts = {}) {
    this.backend = backend;
    this.state = "off";
    this.info = null; this.port = null; this.link = null; this.name = "";
    this.err = null;                                  // why the last look found nothing (key), for the screen
    this.writing = 0;
    this.inflight = 0;
    this.dev = null;                                  // {playing, show} from PING's status byte; null: firmware without it                                // requests of the app on the wire or queued
    this.lastRx = 0;
    this.opts = { heartbeat: HEARTBEAT_MS, look: LOOK_MS, ...opts };
    this.h = { state: new Set(), push: new Set(), ready: new Set(), status: new Set() };
    this._looking = false; this._timer = null; this._beat = null; this._tries = 0; this._gen = 0;
    this._unsub = null;
  }
  on(ev, cb) { this.h[ev].add(cb); return () => this.h[ev].delete(cb); }
  emit(ev, ...a) { for (const cb of this.h[ev]) try { cb(...a); } catch (e) { console.error(e); } }
  set(state) { if (this.state !== state) { this.state = state; this.emit("state", state); } }
  get ready() { return this.state === "ready"; }

  start() {
    if (this.state !== "off") return;
    this.set("searching");
    this._unsub = this.backend.onchange(() => { if (!this.ready) this.look(true); });
    this.look(true);
  }
  stop() {
    this._gen++;
    clearTimeout(this._timer); clearInterval(this._beat);
    if (this._unsub) { this._unsub(); this._unsub = null; }
    this.drop();
    this.set("off");
  }
  drop() {
    if (this.link) { this.link.close(); this.link = null; }
    if (this.port) { this.port.onclose = null; this.port.onmessage = null; this.port.close(); this.port = null; }
    clearInterval(this._beat); this._beat = null;
  }
  // the next look: soon after a change, then slower (1, 2, 3, 5, 5... s)
  later() {
    clearTimeout(this._timer);
    if (this.state === "off" || this.ready) return;
    const L = this.opts.look, ms = L[Math.min(this._tries, L.length - 1)];
    this._timer = setTimeout(() => this.look(false), ms);
  }
  async look(fresh) {
    if (this.state === "off" || this.ready) return;
    if (this._looking) { this._again = true; return; }
    this._looking = true; this._again = false;
    if (fresh) this._tries = 0;
    const gen = this._gen;
    try {
      const all = await this.backend.list();
      // (USB: the FM-1's port names first; the emulator and the demo are the FM-1 by definition)
      const ports = this.backend.kind === "webmidi" || this.backend.kind === "native" ? candidates(all) : all;
      if (gen !== this._gen) return;
      if (!ports.length) this.err = "noDevice";
      for (const p of ports) {
        if (await this.tryPort(p, gen)) return;
        if (gen !== this._gen) return;
      }
    } catch (e) {
      this.err = e && e.key ? e.key : "noDevice";
      if (this.err === "denied") { this.emit("state", this.state); return; }   // (the person must allow MIDI: no loop)
    } finally { this._looking = false; }
    if (gen !== this._gen || this.ready) return;
    this._tries++;
    this.emit("state", this.state);                   // (the reason may have changed: the screen says it)
    if (this._again) this.look(true); else this.later();
  }
  async tryPort(p, gen) {
    let port;
    try { port = await this.backend.open(p.id); } catch { return false; }
    const link = new Link((d) => port.send(d), { timeout: 400, onPush: (f) => this.emit("push", f) });
    port.onmessage = (d) => { this.lastRx = Date.now(); link.receive(d); };
    port.onclose = () => { if (this.port === port) this.lose(); else link.close(); };
    try {
      const info = await readInfo((r, o) => link.request(r, o));
      if (gen !== this._gen) { link.close(); port.close(); return false; }
      this.port = port; this.link = link; this.info = info; this.name = p.name; this.err = null;
      this.lastRx = Date.now();
      this.hasStats = null; this.dev = null;
      try { await this.status(); } catch { this.dev = null; }     // (no STATS: an older firmware; PING keeps the heartbeat)
      if (gen !== this._gen) { link.close(); port.close(); this.port = this.link = null; return false; }
      this.beat();
      this.set("ready");
      this.emit("ready", info);
      return true;
    } catch (e) {
      link.close(); port.onclose = null; port.close();
      // a LIVEnPERF FM-1 with another protocol: found, but not usable; said, and not tried in a loop
      if (e && (e.key === "firmwareOld" || e.key === "editorOld")) this.err = e.key;
      return false;
    }
  }
  lose() {
    if (!this.ready) return;
    this.drop();
    this.set("lost");
    this.look(true);
  }
  // heartbeat: only when nothing else is talking (a long transfer is proof of life already)
  beat() {
    clearInterval(this._beat);
    let misses = 0;
    this._beat = setInterval(async () => {
      const link = this.link;
      if (!link || this.inflight || this.writing) return;   // (counted here: the Link's insides are not ours)
      // (asked every beat even when pushes arrive: it keeps the FM-1's STATE watch alive, which pushes do not renew)
      try {
        if (this.hasStats) this.setDev(await link.request([STATS, []], { timeout: 800, retries: 0 }));
        else await link.request(req.ping(), { timeout: 800, retries: 0 });
        misses = 0;
      }
      catch { if (this.link === link && ++misses >= HEARTBEAT_MISSES) this.lose(); }
    }, this.opts.heartbeat);
  }
  // the FM-1's state, read with STATS (cmd 96, read only; firmware/src/lnp_stats.c, in every release since 0.5):
  // ver, n, then n u35 values; 31 SHOW, 34 playing. NEVER 97 (STATS_CLR: it clears the diagnostic counters).
  // A firmware without it (no answer): unknown, and the app reads only when the person asks.
  setDev(a) {
    let d = null;
    if (a && a.length >= 2 && a[0] >= 1) {
      const n = a[1], val = (i) => (i < n && a.length >= 2 + 5 * (i + 1) ? [0, 1, 2, 3, 4].reduce((v, k) => v + a[2 + 5 * i + k] * 2 ** (7 * k), 0) : null);
      const show = val(31), play = val(34);
      if (show != null && play != null) d = { playing: !!play, show: !!show };
    }
    const was = JSON.stringify(this.dev);
    this.dev = d;
    if (JSON.stringify(d) !== was) this.emit("status", d);
    return d;
  }
  async status() {
    if (!this.link || this.hasStats === false) return null;
    try { const d = this.setDev(await this.link.request([STATS, []], { timeout: 800, retries: 1 })); this.hasStats = true; return d; }
    catch (e) { if (this.hasStats == null) this.hasStats = false; throw e; }
  }
  // reading everything (LIST) costs the FM-1 tens of ms of screen and buttons: only when it says it is stopped and
  // not in SHOW. Unknown (older firmware): only when the person asks.
  // for long reads: false as soon as the FM-1 plays, goes to SHOW or is gone (asks it: the heartbeat waits while busy)
  async stillQuiet() { if (!this.ready) return false; if (!this.dev) return true; try { await this.status(); } catch { return false; } return this.quiet; }
  get quiet() { return !!this.dev && !this.dev.playing && !this.dev.show; }
  // the request function every module of the editor takes (store.read, bkList, capture...)
  rq = (r, o) => {
    if (!this.link) return Promise.reject(Object.assign(new Error("offline"), { key: "offline" }));
    this.inflight++;
    const done = () => { this.inflight--; };
    const p = this.link.request(r, o);
    p.then(done, done);
    return p;
  };
  // a plain MIDI message (PERFORM): straight to the port, beside the request queue; false when there is no FM-1
  midi(bytes) {
    if (!this.port || !this.ready) return false;
    try { this.port.send(Uint8Array.from(bytes)); return true; } catch { return false; }
  }
  // a write (send, restore): one at a time; the heartbeat waits; if the cable goes, it fails and nothing retries it
  async write(fn) {
    if (!this.ready) throw Object.assign(new Error("offline"), { key: "offline" });
    if (this.writing) throw Object.assign(new Error("busy"), { key: "busy" });
    this.writing++;
    try { return await fn(this.rq); } finally { this.writing--; }
  }
}
