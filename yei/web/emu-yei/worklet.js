// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF Yei Edition in an AudioWorklet: yei.wasm is the whole SMK-37 firmware (Felucca with the Jr-106 /
// Yei panels) against a simulated SMK-37 (web/emu-yei/yei_web.c). Each render quantum asks it for 128 frames,
// which runs the device's clock forward; between quanta the page's input goes in and, about 30 times a second
// (4 when the page is hidden), the screen, the lights, the labels and any changed flash go out.
// After Felucca's web/emu/worklet.js (Leo Kuroshita, GPL-3.0), itself after X0X's (charlesvestal/fm1-x0x, GPL-3.0).

// The flash the page keeps: FL_DATA (0x9D000..0xBAFFF on the SMK-37: settings, user presets, the autosave, the
// FM6 bank, the Yei store), only the sectors that hold something (an erased sector is all 0xFF). {offset: bytes}
export const STORE_AREAS = [[0x9D000, 0xBB000]];
export function storeSectors(nor) {
  const out = {};
  for (const [a, b] of STORE_AREAS)
    for (let off = a; off < b; off += 4096) {
      const s = nor.subarray(off, off + 4096);
      if (s.some((v) => v !== 0xFF)) out[off] = s.slice();
    }
  return out;
}
export function restoreSectors(nor, sectors) {
  for (const [k, v] of Object.entries(sectors || {})) {
    const off = +k, b = v instanceof Uint8Array ? v : new Uint8Array(v);
    if (STORE_AREAS.some(([a, e]) => off >= a && off + 4096 <= e && off % 4096 === 0) && b.length === 4096)
      nor.set(b, off);
  }
}

// a button, key or pad change stays this long (device time) before the next one goes in: the SMK's contacts never
// close for less than its debounce, and the UI reads them once a frame
export const HOLD_MS = 24;

function cstr(mem, p, max = 32) {
  if (!p) return "";
  const b = new Uint8Array(mem, p, max);
  let s = "";
  for (let i = 0; i < max && b[i]; i++) s += String.fromCharCode(b[i]);
  return s;
}

if (typeof registerProcessor === "function") {
  const clock = globalThis.performance ? () => globalThis.performance.now() : () => Date.now();
  class Yei extends AudioWorkletProcessor {
    constructor() {
      super();
      this.ex = null;
      this.sentDraws = -1;
      this.sentWrites = -1;
      this.sentLights = "";
      this.sentLabels = "";
      this.lastFrame = 0;
      this.period = 1 / 30;
      this.busy = 0;
      this.frames = 0;
      this.queue = [];
      this.nextOk = 0;
      this.peak = 0;
      this.port.onmessage = (e) => this.onMessage(e.data);
    }

    async onMessage(m) {
      if (m.type === "load") {
        try {
          let mem = null;
          const wasi = {                                // (the one WASI call the C library makes: its random seed)
            random_get: (p, n) => { const b = new Uint8Array(mem.buffer, p, n); for (let i = 0; i < n; i++) b[i] = (Math.random() * 256) | 0; return 0; },
          };
          const { instance } = await WebAssembly.instantiate(m.wasm, { wasi_snapshot_preview1: wasi });
          const ex = instance.exports;
          mem = ex.memory;
          ex._initialize();
          ex.web_nor_erase();
          restoreSectors(new Uint8Array(ex.memory.buffer, ex.web_nor(), ex.web_nor_size()), m.sectors);
          ex.web_boot();
          this.ex = ex;
          this.sentWrites = ex.web_flash_writes_count();
          this.port.postMessage({ type: "ready", rate: ex.web_sample_rate() });
        } catch (err) {
          this.port.postMessage({ type: "error", message: String(err && err.message || err) });
        }
        return;
      }
      const ex = this.ex;
      if (!ex) return;
      if (m.type === "button" || m.type === "key" || m.type === "pad") this.queue.push(m);
      else if (m.type === "enc") ex.web_enc(m.e | 0, m.n | 0);
      else if (m.type === "fader") ex.web_fader(m.f | 0, m.v | 0);
      else if (m.type === "wheel") ex.web_wheel(m.w | 0, m.raw | 0);
      else if (m.type === "midi") ex.web_midi(m.data[0] | 0, m.data[1] | 0, m.data[2] | 0);
      else if (m.type === "visible") this.period = m.on ? 1 / 30 : 1 / 4;
      else if (m.type === "probe") {                  // (the test: the state, and the output's peak since the last probe)
        const mem = ex.memory.buffer;
        this.port.postMessage({ type: "probe", engine: ex.web_engine(), preset: ex.web_preset(), page: ex.web_page(),
          label: cstr(mem, ex.web_preset_label(), 40), synth: cstr(mem, ex.web_synth()), peak: this.peak,
          ms: ex.web_now_ms(), panel: ex.web_on_panel(), writes: ex.web_flash_writes_count() });
        this.peak = 0;
      }
    }

    publish() {
      const ex = this.ex, mem = ex.memory.buffer;
      const msg = { type: "frame" };
      const pads = [];
      for (let p = 0; p < 16; p++) pads.push(ex.web_pad_rgb(p));
      const lights = ex.web_leds() + ";" + pads.join(",");
      if (lights !== this.sentLights) {
        this.sentLights = lights;
        msg.leds = ex.web_leds();
        msg.pads = pads;
      }
      const labels = { synth: cstr(mem, ex.web_synth()), pads: [], knobs: [], fbank: ex.web_fader_bank() };
      for (let p = 0; p < 16; p++) labels.pads.push(cstr(mem, ex.web_pad_name(p), 16));
      for (let j = 0; j < 8; j++) labels.knobs.push(cstr(mem, ex.web_knob_name(j), 16));
      const lk = JSON.stringify(labels);
      if (lk !== this.sentLabels) {
        this.sentLabels = lk;
        msg.labels = labels;
      }
      if (this.frames >= 44100) {
        msg.load = this.busy / (this.frames / 44.1);
        this.busy = this.frames = 0;
      }
      const transfer = [];
      const draws = ex.web_screen_draws();
      if (draws !== this.sentDraws) {
        this.sentDraws = draws;
        msg.fb = new Uint16Array(mem, ex.web_screen(), 240 * 240).slice();
        transfer.push(msg.fb.buffer);
      }
      const writes = ex.web_flash_writes_count();
      if (writes !== this.sentWrites) {               // a save is done within one main-loop pass: whole here
        this.sentWrites = writes;
        msg.sectors = storeSectors(new Uint8Array(mem, ex.web_nor(), ex.web_nor_size()));
      }
      if (msg.leds !== undefined || msg.labels || msg.fb || msg.sectors || msg.load !== undefined) this.port.postMessage(msg, transfer);
    }

    input() {
      const ex = this.ex, now = ex.web_now_ms();
      while (this.queue.length && now - this.nextOk >= 0) {
        const m = this.queue.shift();
        if (m.type === "button") ex.web_button(m.id | 0, m.down ? 1 : 0);
        else if (m.type === "key") ex.web_key(m.k | 0, m.vel | 0);
        else ex.web_pad(m.p | 0, m.vel | 0);
        this.nextOk = now + HOLD_MS;
      }
    }

    process(inputs, outputs) {
      const ex = this.ex;
      if (!ex) return true;
      if (this.queue.length) this.input();
      const out = outputs[0], n = out[0].length;
      const t0 = clock();
      ex.web_render(n);
      this.busy += clock() - t0;
      this.frames += n;
      const l = new Float32Array(ex.memory.buffer, ex.web_out_l(), n);
      out[0].set(l);
      if (out[1]) out[1].set(new Float32Array(ex.memory.buffer, ex.web_out_r(), n));
      for (let i = 0; i < n; i++) { const a = Math.abs(l[i]); if (a > this.peak) this.peak = a; }
      if (currentTime - this.lastFrame >= this.period) {
        this.lastFrame = currentTime;
        this.publish();
      }
      return true;
    }
  }
  registerProcessor("yei", Yei);
}
