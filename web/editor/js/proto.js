// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor: the SysEx protocol, written from its specification: web/EDITOR_PROTOCOL.md (framing, pack7,
// v14, u35, the commands) and the LIVEnPERF contract (web/editor/PROTOCOL.txt). Rewritten 2026-12-06 for the
// shared core of the editor and the app (no code taken from SLOOP's web editor).

// ------------------------------------------------------------- the wire ---
export const HDR = [0x7D, 0x46, 0x4C];                    // the non-commercial ID, then "FL"
export const CMD = Object.freeze({
  INFO: 1, GET: 2, SET: 3, DUMP: 4, DESC: 5, PRESET: 8, NAMES: 10,
  SMP_BEGIN: 11, SMP_WRITE: 12, SMP_END: 13, SMP_ERASE: 14, SMP_INFO: 15,
  WATCH: 22, CHANGED: 23, RELOAD: 24, PING: 25, TRACK: 27, TRACK_DUMP: 29, TRACK_PARAM: 31, TRACK_CHANGED: 32,
  BK_LIST: 34, BK_GET: 35, BK_PUT: 36,
  STATE: 99, STATE_PUSH: 100,                            // (the FM-1's state, web/app/STATE.txt v1)
});
export const PUSH = new Set([23, 24, 26, 32, 100]);          // frames the device sends on its own (they answer nothing)
export const LNP_PROTO = 2;                              // the LIVEnPERF contract this editor speaks (2.0: 16 sound places, v5 songs)
export const LNP_PROTO_MIN = 1;                          // ...and the 1.x units' (INFO song_ver says which song record to write)

const SOX = 0xF0, EOX = 0xF7;
const is7 = (x) => Number.isInteger(x) && x >= 0 && x < 128;

// (2.0) a reply longer than a port's MIDI can carry (the VIBE: 256 bytes a SysEx) comes in pieces: 0x7E, no command uses it
export const PIECE = 0x7E;

// [cmd, args] -> the bytes of one request
export function frame(cmd, args = []) {
  const out = new Array(args.length + 6);
  out[0] = SOX; out[1] = HDR[0]; out[2] = HDR[1]; out[3] = HDR[2]; out[4] = cmd & 127;
  args.forEach((x, i) => { if (!is7(x)) throw new Error(`data byte ${x} is not 7 bit`); out[5 + i] = x; });
  out[out.length - 1] = EOX;
  return out;
}
// the bytes of one frame -> {cmd, a: the args} (null: not one of ours)
export function unframe(d) {
  const n = d ? d.length : 0;
  if (n < 6 || d[0] !== SOX || d[n - 1] !== EOX) return null;
  for (let k = 0; k < 3; k++) if (d[1 + k] !== HDR[k]) return null;
  const a = [];
  for (let i = 5; i < n - 1; i++) a.push(d[i]);
  return { cmd: d[4], a };
}
// a buffer holding several frames (the emulator answers in one) -> the frames, each from F0 to F7
export function splitFrames(d) {
  const frames = [];
  let cur = null;
  for (const x of d) {
    if (x === SOX) cur = [x];
    else if (cur) { cur.push(x); if (x === EOX) { frames.push(cur); cur = null; } }
  }
  return frames;
}

// pack7: every 7 bytes go after one byte that carries their top bits (bit j = bit 7 of byte j)
export function pack7(bytes) {
  const out = [];
  let hi = -1;
  for (let i = 0; i < bytes.length; i++) {
    const j = i % 7;
    if (j === 0) { hi = out.length; out.push(0); }
    out[hi] |= ((bytes[i] >> 7) & 1) << j;
    out.push(bytes[i] & 127);
  }
  return out;
}
export function unpack7(a) {
  const out = new Uint8Array(a.length - Math.ceil(a.length / 8));
  let o = 0, hi = 0;
  for (let i = 0; i < a.length; i++) {
    const j = i % 8;
    if (j === 0) hi = a[i];
    else out[o++] = a[i] | (((hi >> (j - 1)) & 1) << 7);
  }
  return out.subarray(0, o);
}

// CRC-32 as zlib computes it (reflected, polynomial 0xEDB88320)
let crcTable = null;
export function crc32(bytes) {
  if (!crcTable) {
    crcTable = new Int32Array(256);
    for (let i = 0; i < 256; i++) { let c = i; for (let k = 8; k--;) c = (c >>> 1) ^ (c & 1 ? 0xEDB88320 : 0); crcTable[i] = c; }
  }
  let c = -1;
  for (const b of bytes) c = crcTable[(c ^ b) & 255] ^ (c >>> 8);
  return ~c >>> 0;
}

// u35: a 32-bit number in 5 bytes of 7 bits, low first
export function u35enc(v) {
  const out = [];
  for (let k = 0, x = v >>> 0; k < 5; k++, x = Math.floor(x / 128)) out.push(x % 128);
  return out;
}
export function u35dec(r) { let v = 0; for (let k = 0, m = 1; k < 5; k++, m *= 128) v += r.b() * m; return v >>> 0; }
// v14: value + 8192 in 2 bytes, low first (-8192..8191)
export const v14enc = (v) => { const x = Math.min(16383, Math.max(0, (v | 0) + 8192)); return [x % 128, x >> 7]; };
export const v14dec = (lo, hi) => lo + hi * 128 - 8192;

// reads a reply's args in order
export class Reader {
  constructor(a) { this.a = a; this.i = 0; }
  get more() { return this.i < this.a.length; }
  b() { if (!this.more) throw new Error("reply too short"); return this.a[this.i++]; }
  v() { return v14dec(this.b(), this.b()); }
  s() { const c = []; for (let x = this.b(); x !== 0; x = this.b()) c.push(x); return String.fromCharCode(...c); }
}

// --------------------------------------------------------- the requests ---
const off3 = (off) => [off & 127, (off >> 7) & 127, (off >> 14) & 127];
export const req = {
  info: () => [CMD.INFO, []],
  ping: () => [CMD.PING, []],
  bkList: () => [CMD.BK_LIST, []],
  bkGet: (id, off, n) => [CMD.BK_GET, [id & 127, ...u35enc(off), n & 127, (n >> 7) & 127]],
  bkBegin: (id, len, crc) => [CMD.BK_PUT, [0, id & 127, ...u35enc(len), ...u35enc(crc)]],
  bkData: (id, off, bytes) => [CMD.BK_PUT, [1, id & 127, ...u35enc(off), ...pack7(bytes)]],
  bkCommit: (id) => [CMD.BK_PUT, [2, id & 127]],
  bkAbort: (id) => [CMD.BK_PUT, [3, id & 127]],
  smpBegin: (k) => [CMD.SMP_BEGIN, [k & 127]],
  smpWrite: (k, off, bytes) => [CMD.SMP_WRITE, [k & 127, ...off3(off), ...pack7(bytes)]],
  smpEnd: (k, hdr) => [CMD.SMP_END, [k & 127, ...pack7(hdr)]],
  smpErase: (k) => [CMD.SMP_ERASE, [k & 127]],
  smpInfo: () => [CMD.SMP_INFO, []],
};
const slotRc = (a) => ({ slot: a[0], rc: a[1] });
export const parse = {
  // INFO: version string, engine count, parameter count, global count, steps, first EDIT parameter, the engines'
  // names, tracks, protocol; then the LIVEnPERF contract's lnp_proto, song_ver, set_ver (0 when absent)
  [CMD.INFO](a) {
    const r = new Reader(a);
    const o = { version: r.s(), nengines: r.b(), pcount: r.b(), gcount: r.b(), nstep: r.b(), pe0: r.b() };
    o.engines = Array.from({ length: o.nengines }, () => r.s());
    for (const k of ["ntrk", "proto", "lnp", "songVer", "setVer", "board", "rel"]) o[k] = r.more ? r.b() : 0;   // (board: 0 FM-1, 1 SMK-37, 2 VIBE; rel: the release, major*10+minor, 21 = 2.1; 0 = 2.0.x or older)
    return o;
  },
  [CMD.BK_LIST](a) {
    const r = new Reader(a), rc = r.b(), n = r.b();
    const items = Array.from({ length: n }, () => ({ id: r.b(), len: u35dec(r), crc: u35dec(r) }));
    return { rc, items };
  },
  [CMD.BK_GET](a) {
    const r = new Reader(a), id = r.b(), rc = r.b(), off = u35dec(r), count = r.b() + r.b() * 128;
    return { id, rc, off, count, data: unpack7(a.slice(r.i)) };
  },
  [CMD.BK_PUT](a) { return { op: a[0], id: a[1], rc: a[2] }; },
  [CMD.SMP_BEGIN]: slotRc, [CMD.SMP_END]: slotRc, [CMD.SMP_ERASE]: slotRc,
  [CMD.SMP_WRITE](a) { return { slot: a[0], off: a[1] + a[2] * 128 + a[3] * 16384, rc: a[4] }; },
  // SMP_INFO: slot count, a slot's KiB; per slot zones (0 = empty), name, data KiB; then (Core, 2026-12-11) per slot
  // its real capacity in KiB (0 = the unit has no such slot). cap null: a firmware before that
  [CMD.SMP_INFO](a) {
    const r = new Reader(a), n = r.b(), kib = r.b();
    const slots = Array.from({ length: n }, (_, k) => ({ k, nz: r.b(), name: r.s(), kib: r.b() }));
    const cap = r.i + n <= a.length ? slots.map(() => r.b()) : null;
    return { n, kib, slots, cap };
  },
};
// does reply args a answer request (cmd, args)? (the same object / slot / offset where the reply echoes them)
const echoes = { [CMD.BK_GET]: [[0, 0], [1, 2], [2, 3], [3, 4], [4, 5], [5, 6]], [CMD.BK_PUT]: [[0, 0], [1, 1]],
  [CMD.SMP_BEGIN]: [[0, 0]], [CMD.SMP_END]: [[0, 0]], [CMD.SMP_ERASE]: [[0, 0]], [CMD.SMP_WRITE]: [[0, 0], [1, 1], [2, 2], [3, 3]] };
export function replyMatches(cmd, args, a) { return (echoes[cmd] || []).every(([q, p]) => args[q] === a[p]); }

// ------------------------------------------------------------ the queue ---
// One request on the wire at a time (the device answers each with exactly one reply, or none when it does not know
// the command): each waits its turn, is sent, and is retried after its timeout as many times as asked.
// wide: how many may be on the wire (a host that hands the replies over every 50 ms, the VIBE's window: one at a time is slow).
export class Link {
  constructor(send, opts = {}) {
    this.sendRaw = send;
    this.timeout = opts.timeout || 400;
    this.onPush = opts.onPush || (() => {});
    this.closed = false;
    this.waiting = [];                                    // requests not sent yet
    this.wide = opts.wide || 1;
    this.active = [];                                     // the ones on the wire, in the order they went
  }
  request([cmd, args], opt = {}) {
    if (this.closed) return Promise.reject(new Error("closed"));
    return new Promise((resolve, reject) => {
      this.waiting.push({ cmd, args, resolve, reject, wait: opt.timeout || this.timeout, tries: 1 + (opt.retries ?? 1) });
      this.next();
    });
  }
  next() {
    while (!this.closed && this.waiting.length && this.active.length < this.wide) { const job = this.waiting.shift(); this.active.push(job); this.transmit(job); }
  }
  transmit(job) {
    job.tries--;
    try { this.sendRaw(frame(job.cmd, job.args)); }
    catch (e) { this.settle(job, e); return; }
    job.timer = setTimeout(() => {
      if (!this.active.includes(job)) return;
      if (job.tries > 0) this.transmit(job);
      else this.settle(job, new Error(`no answer to command ${job.cmd}`));
    }, job.wait);
  }
  settle(job, err, value) {
    if (!this.active.includes(job)) return;
    this.active.splice(this.active.indexOf(job), 1);
    clearTimeout(job.timer);
    if (err) job.reject(err); else job.resolve(value);
    this.next();
  }
  receive(bytes) {
    const f = unframe(bytes);
    if (!f) return;
    if (f.cmd === PIECE) {                                // (2.0, a port: VIBE, Orange Pi) a long reply in pieces
      const whole = this.join(f.a);
      if (whole) this.receive(whole);
      return;
    }
    if (PUSH.has(f.cmd)) { this.onPush(f); return; }
    const job = this.active.find((j) => j.cmd === f.cmd && replyMatches(j.cmd, j.args, f.a));
    if (job) this.settle(job, null, f.a);
  }
  // F0 7D 46 4C 7E seq last <bytes> F7, seq 0, 1, 2... (last 1 on the final one) -> F0 7D 46 4C <the bytes joined> F7;
  // a piece out of order drops what was gathered (the request then times out and is retried, as a lost reply)
  join(a) {
    if (a.length < 2) { this.pieces = null; return null; }
    const [seq, last] = a;
    if (seq === 0) this.pieces = { next: 0, data: [] };
    if (!this.pieces || seq !== this.pieces.next) { this.pieces = null; return null; }
    for (let i = 2; i < a.length; i++) this.pieces.data.push(a[i]);
    this.pieces.next++;
    if (!last) return null;
    const out = [SOX, HDR[0], HDR[1], HDR[2], ...this.pieces.data, EOX];
    this.pieces = null;
    return out;
  }
  close() {
    this.closed = true;
    const all = [...this.active, ...this.waiting];
    for (const job of this.active) clearTimeout(job.timer);
    this.active = []; this.waiting = [];
    for (const job of all) job.reject(new Error("closed"));
  }
}

export class DeviceError extends Error { constructor(key, detail) { super(detail || key); this.key = key; } }

// ------------------------------------------------------------- the device ---
// dev = {rq(r, opt) -> reply args}: what the editor does with an FM-1 (or the emulator, or the demo)
export async function readInfo(rq) {
  const info = parse[CMD.INFO](await rq(req.info(), { timeout: 800, retries: 2 }));
  if (info.lnp < LNP_PROTO_MIN || info.lnp > LNP_PROTO) throw new DeviceError(info.lnp > LNP_PROTO ? "editorOld" : "firmwareOld", `lnp_proto ${info.lnp}`);
  getStep = info.board === 2 ? 192 : 256;
  return info;
}
export async function bkList(rq) {
  const L = parse[CMD.BK_LIST](await rq(req.bkList(), { timeout: 5000, retries: 0 }));
  if (L.rc) throw new DeviceError(L.rc === 4 ? "noFlash" : "read", `LIST rc ${L.rc}`);
  return L.items;
}
// (VIBE, Port Developer e17d387) the host sends no SysEx frame over 256 B, and BK_GET's 256 data bytes come in ~300:
// on a unit whose INFO says board 2 (LIVEnPERF on VIBE) the reads go in 192-byte pieces (~230 B a frame)
let getStep = 256;
export const readStep = () => getStep;
export async function bkRead(rq, it, progress = () => {}) {
  const data = new Uint8Array(it.len), wide = rq.wide || 1;
  const piece = async (off) => {
    const n = Math.min(getStep, it.len - off);
    const g = parse[CMD.BK_GET](await rq(req.bkGet(it.id, off, n), { timeout: 1500, retries: 2 }));
    if (g.rc) throw new DeviceError(g.rc === 5 ? "stale" : "read", `GET ${it.id}+${off} rc ${g.rc}`);
    if (g.data.length !== n) throw new DeviceError("read", `GET ${it.id}+${off}: ${g.data.length} bytes`);
    data.set(g.data, off);
    progress(n);
  };
  for (let off = 0; off < it.len; off += getStep * wide) await Promise.all(Array.from({ length: wide }, (_, i) => off + i * getStep).filter((x) => x < it.len).map(piece));
  if (crc32(data) !== it.crc) throw new DeviceError("stale", `object ${it.id}: CRC`);
  return data;
}
// rc 5 in the middle (the device dropped the transfer: another use of its buffer) -> the object again from its begin, once
export async function bkWrite(rq, id, d, progress = () => {}) {
  try { return await bkWrite1(rq, id, d, progress); }
  catch (e) { if (e.key !== "restart") throw e; return bkWrite1(rq, id, d, progress); }
}
// the setlist (object 40) on a unit older than 2.4: it takes rmt[54] up to 7 and refuses the whole object above that (STOP on
// NOTE 64..127, KNOBS ABS, SAVING MANUAL). Refused so, it is written again without them. -> the bytes the unit has now
// what was left out of it: "lang" (only 2.5's language, on a 2.4), true (2.4's options, on an older unit)
export const setLeftOut = (d, on) => (d === on ? false : (d[3826] & 63) === on[3826] ? "lang" : true);
export async function bkWriteSet(rq, d, progress = () => {}) {
  try { await bkWrite(rq, 40, d, progress); return d; }
  catch (e) {
    if (e.key !== "invalid") throw e;
    let s = d;
    if (d.length > 3826 && d[3826] & 64) {              // (2.5: bit 6, the language; a 2.4 takes up to 63)
      s = Uint8Array.from(d); s[3826] &= 63;
      try { await bkWrite(rq, 40, s); return s; } catch (e2) { if (e2.key !== "invalid") throw e2; }
    }
    s = setForOld(s);
    if (!s) throw e;
    await bkWrite(rq, 40, s);
    return s;
  }
}
const SET_RMT54 = 3772 + 54;                             // (format.js LNP.SETOBJ.rmt + 54)
export function setForOld(d) {
  if (d.length <= SET_RMT54 || d[SET_RMT54] < 8 || d[SET_RMT54] > 63) return null;
  const s = Uint8Array.from(d); s[SET_RMT54] &= 7;
  return s;
}
async function bkWrite1(rq, id, d, progress) {
  let r = parse[CMD.BK_PUT](await rq(req.bkBegin(id, d.length, crc32(d)), { timeout: 1500, retries: 1 }));
  if (r.rc) throw new DeviceError(r.rc === 3 ? "playing" : r.rc === 6 ? "showMode" : r.rc === 5 || (r.rc === 1 && id > 11) ? "objectUnknown" : "write", `begin ${id} rc ${r.rc}`);
  for (let off = 0; off < d.length; off += 256) {
    r = parse[CMD.BK_PUT](await rq(req.bkData(id, off, d.subarray(off, off + 256)), { timeout: 1500, retries: 1 }));
    if (r.rc) throw new DeviceError(r.rc === 5 ? "restart" : "write", `data ${id}+${off} rc ${r.rc}`);
    progress(Math.min(256, d.length - off));
  }
  r = parse[CMD.BK_PUT](await rq(req.bkCommit(id), { timeout: 5000, retries: 0 }));
  if (r.rc === 3) throw new DeviceError("playing", "stop the music first");
  if (r.rc === 6) throw new DeviceError("showMode", "the FM-1 is in SHOW");   // (Jim: in SHOW nothing is saved)
  if (r.rc === 2) throw new DeviceError("invalid", `object ${id} refused (rc 2)`);
  if (r.rc) throw new DeviceError("write", `commit ${id} rc ${r.rc}`);
}

// ------------------------------------------------------- the sample slots ---
// A user sample slot USR1..3 (backup objects 32..34): the header (480 bytes) at 0, the ADPCM data from 512. Written as
// the firmware takes it (editor.c ED_SMP_*): BEGIN (erases the header), the data in 256-byte steps, END with the
// header (checked there, CRC of the data included); an empty object: ERASE. LIVEnPERF answers 3 playing, 6 SHOW at
// BEGIN, 4 when the music started in the middle (BEGIN again), END 6 likewise.
export const SMP = { DATA_OFF: 512, HDR_LEN: 480, SLOTS: 3 };
export async function smpWrite(rq, k, d, progress = () => {}) {
  if (!d.length) {
    const e = parse[CMD.SMP_ERASE](await rq(req.smpErase(k), { timeout: 4000, retries: 0 }));
    if (e.rc) throw new DeviceError(e.rc === 3 ? "playing" : e.rc === 6 ? "showMode" : "write", `USR${k + 1} erase rc ${e.rc}`);
    return;
  }
  let r = parse[CMD.SMP_BEGIN](await rq(req.smpBegin(k), { timeout: 1500, retries: 0 }));
  if (r.rc) throw new DeviceError(r.rc === 3 ? "playing" : r.rc === 6 ? "showMode" : "write", `USR${k + 1} begin rc ${r.rc}`);
  const data = d.subarray(SMP.DATA_OFF);
  for (let off = 0; off < data.length; off += 256) {
    const w = parse[CMD.SMP_WRITE](await rq(req.smpWrite(k, SMP.DATA_OFF + off, data.subarray(off, off + 256)), { timeout: 1500, retries: 1 }));
    if (w.rc) throw new DeviceError(w.rc === 4 ? "busyNow" : "write", `USR${k + 1} write +${off} rc ${w.rc}`);
    progress(Math.min(256, data.length - off));
  }
  r = parse[CMD.SMP_END](await rq(req.smpEnd(k, d.subarray(0, SMP.HDR_LEN)), { timeout: 2500, retries: 0 }));
  if (r.rc) throw new DeviceError(r.rc === 6 ? "busyNow" : r.rc === 2 || r.rc === 3 || r.rc === 5 ? "invalid" : "write", `USR${k + 1} end rc ${r.rc}`);
}
