// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Jimmhy Araya
// The firmware (.wasm) in the audio thread: what lnp-host does with it, for Chrome. Events in between the blocks, the
// screen when the page asks, the firmware's MIDI out back to the page. One flow: no locks.
class Lnp extends AudioWorkletProcessor {
  constructor(o) {
    super();
    const { wasm, store } = o.processorOptions, files = new Map(store), say = (m, t) => this.port.postMessage(m, t || []);
    let mem = null; this.say = say; this.dead = false;
    const str = (p, n) => String.fromCharCode(...new Uint8Array(mem.buffer, p, n));
    const env = {
      vibe_host_log: (p, n) => say({ t: 'log', s: str(p, n) }),
      vibe_host_request: (r) => say({ t: 'request', r }),
      vibe_host_store: (op, np, nl, dp, len) => {   // 0 read, 1 write, 2 size, 3 delete, 4 the names, 5 read at an offset; no folders here
        if (op === 6) return 0; if (op > 5) return -1;
        const k = str(np, nl), f = files.get(k), u = () => new Uint8Array(mem.buffer, dp, len);
        if (op === 1) { const c = u().slice(); files.set(k, c); say({ t: 'store', k, v: c.slice() }); return 0; }
        if (op === 3) { const had = files.delete(k); say({ t: 'store', k, v: null }); return had ? 0 : -1; }
        if (op === 4) { const out = u(); let w = 0; for (const n of [...files.keys()].sort()) { if (w + n.length + 1 > len) break; for (const c of n + '\n') out[w++] = c.charCodeAt(0); } return w; }
        if (!f) return -1; if (op === 2) return f.length;
        const at = op === 5 ? new DataView(mem.buffer).getUint32(dp, true) : 0, n = Math.max(0, Math.min(len, f.length - at));
        if (n) u().set(f.subarray(at, at + n)); return n;
      } };
    try {
      this.x = new WebAssembly.Instance(new WebAssembly.Module(wasm), { env }).exports; mem = this.mem = this.x.memory;
      this.x.vibe_wasm_init(sampleRate); this.io = this.x.vibe_wasm_io(); this.mo = this.x.vibe_wasm_midi_out(); say({ t: 'ready' });
    } catch (e) { this.crash(e); }
    this.port.onmessage = ({ data: d }) => {
      if (this.dead) return; const x = this.x;
      try {
        if (d.t === 'midi') {
          const b = d.b;
          if (b[0] === 0xF0) { new Uint8Array(mem.buffer, x.vibe_wasm_sysex_buf(), b.length).set(b); x.vibe_wasm_sysex_in(b.length); this.drain(); }   // (the SDK keeps one SysEx out)
          else x.vibe_wasm_event(5, 0, 0, 0, b[0] | (b[1] || 0) << 8 | (b[2] || 0) << 16);
        } else if (d.t === 'touch') x.vibe_wasm_event(16, d.id, d.down, d.v, 0);
        else if (d.t === 'draw') { const fb = new Uint16Array(mem.buffer, x.vibe_wasm_draw(), 480 * 320).slice(); say({ t: 'fb', fb }, [fb.buffer]); }
      } catch (e) { this.crash(e); }
    };
  }
  crash(e) { this.dead = true; this.say({ t: 'crash', s: String(e && e.message || e) }); }
  drain() {   // w @0, r @4, sysex_len @12, q[256] @16 (frame u16, st, d1, d2, len), sysex[256] @1552
    const v = new DataView(this.mem.buffer), o = this.mo, w = v.getUint32(o, true), out = [];
    for (let r = v.getUint32(o + 4, true); r !== w; r = (r + 1) >>> 0) {
      const q = o + 16 + r % 256 * 6, st = v.getUint8(q + 2), n = v.getUint8(q + 5);
      if (st === 0xF0 && !n) { out.push(new Uint8Array(this.mem.buffer, o + 1552, v.getUint32(o + 12, true)).slice()); v.setUint32(o + 12, 0, true); }
    }   // (its notes and clock: for other instruments, none here)
    v.setUint32(o + 4, w, true);
    if (out.length) this.say({ t: 'sx', out });
  }
  process(_, [out]) {
    if (this.dead) return true;
    try {
      const n = out[0].length; this.x.vibe_wasm_audio(n, 0);
      const f = new Float32Array(this.mem.buffer, this.io, 1024);
      out[0].set(f.subarray(256, 256 + n)); if (out[1]) out[1].set(f.subarray(512, 512 + n));
      this.drain();
    } catch (e) { this.crash(e); }
    return true;
  }
}
registerProcessor('lnp', Lnp);
