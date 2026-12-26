// SPDX-License-Identifier: GPL-3.0-only
// The emulator as a hardware-test target: docs/emu/livenperf.wasm (the firmware's own code) driven from
// tools/hil/hil.py over stdin / stdout, one JSON object a line. It answers the editor's SysEx as the unit does
// (web_sysex) and implements the TEST command (cmd 98, TEST-PROTOCOL.txt) on the emulator's exports, so the runner's
// suites run here exactly as they will on an FM-1 test build.
//   {"op":"boot","wasm":path,"nor":base64|null}   -> {"ok":1,"draw_crc":0|1}
//   {"op":"run","ms":n,"audio":0|1}                -> {"ok":1,"now":ms,"pcm":base64 int16 stereo (audio 1)}
//   {"op":"sysex","data":[...]} (F0 .. F7)         -> {"ok":1,"out":[[frame],...]}
//   {"op":"midi","st":n,"d1":n,"d2":n}             -> {"ok":1}
//   {"op":"nor"}                                    -> {"ok":1,"nor":base64}
//   {"op":"fixture"}  a demo setlist (4 songs, parts, grooves) written through the web editor's own Store
//   {"op":"quit"}
import { readFileSync } from "node:fs";
import { createInterface } from "node:readline";

let ex = null, mem = () => new Uint8Array(ex.memory.buffer);
const T = { unlocked: false, last: 0, btn: 0, keys: 0, marks: [], cap: 200, writes0: 0 };
const FS = 44100, WINDOW_MS = 60000, HDR_Y = 20;   // (lnp_dhash.h LNP_DH_HDR)

function crc32(b) {
  let c = 0xFFFFFFFF;
  for (let i = 0; i < b.length; i++) { c ^= b[i]; for (let k = 0; k < 8; k++) c = (c >>> 1) ^ (0xEDB88320 & -(c & 1)); }
  return (c ^ 0xFFFFFFFF) >>> 0;
}
const u35 = (v) => [0, 1, 2, 3, 4].map((i) => Math.floor((v >>> 0) / 2 ** (7 * i)) & 127);
const r35 = (a, o) => { let v = 0; for (let i = 4; i >= 0; i--) v = v * 128 + (a[o + i] & 127); return v >>> 0; };

async function boot(wasm, nor) {
  const mod = await WebAssembly.compile(readFileSync(wasm));
  const imports = {};
  for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (imports[i.module] ??= {})[i.name] = () => 0;
  ex = (await WebAssembly.instantiate(mod, imports)).exports;
  ex._initialize();
  if (nor) mem().set(Buffer.from(nor, "base64").subarray(0, ex.web_nor_size()), ex.web_nor());
  else ex.web_nor_erase();
  ex.web_master?.(700);
  ex.web_boot();
  Object.assign(T, { unlocked: false, btn: 0, keys: 0, marks: [] });
  return { ok: 1, draw_crc: ex.web_draw_crc ? 1 : 0 };
}

function run(ms, audio) {
  const n = Math.round(ms * FS / 1000), pcm = audio ? new Int16Array(n * 2) : null;
  let done = 0;
  while (done < n) {
    const k = Math.min(512, n - done);
    ex.web_render(k);
    if (pcm) {
      const l = new Float32Array(ex.memory.buffer, ex.web_out_l(), k), r = new Float32Array(ex.memory.buffer, ex.web_out_r(), k);
      for (let i = 0; i < k; i++) { pcm[2 * (done + i)] = Math.round(l[i] * 32767); pcm[2 * (done + i) + 1] = Math.round(r[i] * 32767); }
    }
    done += k;
    if (T.unlocked && ex.web_now_ms() - T.last > WINDOW_MS) lock();
  }
  const o = { ok: 1, now: ex.web_now_ms() };
  if (pcm) o.pcm = Buffer.from(pcm.buffer).toString("base64");
  return o;
}

function split(out) {
  const fr = []; let s = -1;
  for (let i = 0; i < out.length; i++) { if (out[i] === 0xF0) s = i; else if (out[i] === 0xF7 && s >= 0) { fr.push(Array.from(out.slice(s, i + 1))); s = -1; } }
  return fr;
}
function sysexFirmware(data) {
  const b = Uint8Array.from(data);
  mem().set(b, ex.web_sysex_buf());
  const len = ex.web_sysex(b.length);
  let out = len ? Uint8Array.from(mem().subarray(ex.web_sysex_out(), ex.web_sysex_out() + len)) : new Uint8Array(0);
  return split(out);
}

function lock() { T.unlocked = false; T.btn = 0; T.keys = 0; ex.web_buttons(0); ex.web_keys(0); }
function screenCrc() {
  if (ex.web_draw_crc) return [ex.web_draw_crc() >>> 0, 1];
  const px = new Uint8Array(ex.memory.buffer, ex.web_screen(), 240 * 240 * 2);
  return [crc32(px.subarray(HDR_Y * 240 * 2)), 0];
}
let drawsAtReset = 0, lastDraws = 0, lastDrawMs = 0;
function test(a) {                                       // a: the bytes after the command (sub, args)
  const sub = a[0], rep = (rc, ...d) => [0xF0, 0x7D, 0x46, 0x4C, 98, sub, rc, ...d.flat(), 0xF7];
  if (sub === 0) {
    if (String.fromCharCode(...a.slice(1, 5)) !== "LNPT") return rep(1);
    T.unlocked = true; T.last = ex.web_now_ms(); T.writes0 = ex.web_flash_writes_count();
    return rep(0, [1, 60, HDR_Y], u35(T.cap));
  }
  if (!T.unlocked) return rep(2);
  T.last = ex.web_now_ms();
  const writes = ex.web_flash_writes_count() - T.writes0;
  switch (sub) {
    case 1: lock(); return rep(0);
    case 2: T.btn = r35(a, 1); ex.web_buttons(T.btn); return rep(0);
    case 3: { const role = a[1], st = r35(a, 2) | 0; if (role > 6) return rep(1); ex.web_enc(role, st); return rep(0); }
    case 4: T.keys = r35(a, 1) & ((1 << 27) - 1); ex.web_keys(T.keys); return rep(0);
    case 5: {
      if (a[1] > 1) return rep(1);
      if (ex.web_draw_crc) {                             // (the firmware's own hash, lnp_dhash.h: the same as the unit's)
        if (a[1] === 0) { ex.web_draw_crc_reset(HDR_Y); return rep(0); }
        return rep(0, u35(ex.web_draw_crc() >>> 0), u35(ex.web_draw_count() >>> 0), u35(ex.web_draw_idle_ms() >>> 0));
      }
      if (a[1] === 0) { drawsAtReset = ex.web_screen_draws(); return rep(0); }
      const d = ex.web_screen_draws(); if (d !== lastDraws) { lastDraws = d; lastDrawMs = ex.web_now_ms(); }
      const [c] = screenCrc();
      return rep(0, u35(c), u35(d - drawsAtReset), u35(ex.web_now_ms() - lastDrawMs));
    }
    case 6: return rep(0, [0]);                          // (no marks in the emulator yet: the firmware's ring)
    case 7: return null;                                 // (STATE: the firmware's; here from STATS, see hil.py)
    case 8: return rep(0);                               // (WDT: the emulator does not reset)
    case 9: T.cap = r35(a, 1); return rep(writes > T.cap ? 4 : 0, u35(writes));
    default: return rep(1);
  }
}

function sysex(data) {
  if (data.length > 5 && data[4] === 98) { const r = test(data.slice(5, -1)); return r ? [r] : []; }
  return sysexFirmware(data);
}

async function fixture() {                              // the web editor's Store, as web/editor/test/emu.mjs drives it
  const base = new URL("../../web/editor/js/", import.meta.url);
  globalThis.btoa ??= (x) => Buffer.from(x, "binary").toString("base64");
  globalThis.atob ??= (x) => Buffer.from(x, "base64").toString("binary");
  const { Link, splitFrames } = await import(new URL("proto.js", base));
  const { Store } = await import(new URL("store.js", base));
  const { LNP } = await import(new URL("format.js", base));
  const link = new Link((d) => {
    const fr = sysexFirmware(Array.from(d));
    setTimeout(() => { for (const f of fr) link.receive(Uint8Array.from(f)); run(20, 0); }, 0);
  }, { timeout: 2000 });
  const rq = (r, o) => link.request(r, { ...o, timeout: 3000 });
  const st = new Store(); const info = await st.read(rq);
  const songs = [[0, "HIL ONE", 120], [1, "HIL TWO", 96], [2, "HIL THREE", 140], [3, "HIL FOUR", 84]];
  for (const [k, name, bpm] of songs) {
    const s = st.songs[k];
    Object.assign(s, { used: true, ver: LNP.VER, np: info.pcount, name, bpm, root: k * 3, scale: 1 + k, sig: 0, swing: k * 5 });
    s.snd = s.snd.map((x) => ({ ...x, kind: 0, name: "" }));   // (EMPTY: each track keeps the sound it has, the factory's;
                                                                 // a PART with its parameters at 0 would be silent)
  }
  st.setobj.set.slot = songs.map((x) => x[0]);
  for (let k = 0; k < songs.length; k++)
    for (let j = 0; j < 4; j++)
      st.setobj.scn[k][j] = { used: true, snd: [0, j % 2 ? 1 : LNP.NONE, j > 1 ? 2 : LNP.NONE], drum: 1 + ((k + j) % 4), arp: [j % 3, 0, 0], dry: 1, name: "P" + (j + 1), col: j, fill: j === 3 ? 1 : 0 };
  const sent = await st.send(rq);
  run(500, 0);
  return { ok: 1, sent };
}

const rl = createInterface({ input: process.stdin });
for await (const line of rl) {
  let m, o;
  try {
    m = JSON.parse(line);
    if (m.op === "boot") o = await boot(m.wasm, m.nor);
    else if (m.op === "run") o = run(m.ms, m.audio);
    else if (m.op === "sysex") o = { ok: 1, out: sysex(m.data) };
    else if (m.op === "midi") { ex.web_midi(m.st, m.d1, m.d2); o = { ok: 1 }; }
    else if (m.op === "nor") o = { ok: 1, nor: Buffer.from(mem().subarray(ex.web_nor(), ex.web_nor() + ex.web_nor_size())).toString("base64") };
    else if (m.op === "screen") o = { ok: 1, px: Buffer.from(new Uint8Array(ex.memory.buffer, ex.web_screen(), 240 * 240 * 2)).toString("base64") };
    else if (m.op === "fixture") o = await fixture();
    else if (m.op === "quit") break;
    else o = { ok: 0, err: "op" };
  } catch (e) { o = { ok: 0, err: String(e && e.stack || e) }; }
  process.stdout.write(JSON.stringify(o) + "\n");
}
