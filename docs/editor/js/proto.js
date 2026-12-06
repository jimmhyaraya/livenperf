// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF editor: the SysEx protocol (web/EDITOR_PROTOCOL.md plus the LIVEnPERF contract v1:
// /mnt/project-files/livenperf/editor-web/, mirrored in web/editor/PROTOCOL.txt). Framing, 7-bit packing and the
// request queue are ported from SLOOP's web/editor.html (GPL-3.0, Leo Kuroshita / isod89).
export const HDR = [0x7D, 0x46, 0x4C];
export const CMD = { INFO: 1, GET: 2, SET: 3, DUMP: 4, DESC: 5, PRESET: 8, NAMES: 10, SMP_BEGIN: 11, SMP_WRITE: 12, SMP_END: 13,
  SMP_ERASE: 14, SMP_INFO: 15, WATCH: 22, CHANGED: 23, RELOAD: 24, PING: 25, TRACK: 27, TRACK_DUMP: 29, TRACK_PARAM: 31,
  TRACK_CHANGED: 32, BK_LIST: 34, BK_GET: 35, BK_PUT: 36 };
export const PUSH = new Set([CMD.CHANGED, CMD.RELOAD, 26, CMD.TRACK_CHANGED]);
export const LNP_PROTO = 1;

export function frame(cmd, args = []) {
  for (const b of args) if (!(Number.isInteger(b) && b >= 0 && b <= 0x7F)) throw new Error("bad data byte " + b);
  return [0xF0, ...HDR, cmd & 0x7F, ...args, 0xF7];
}
export function unframe(d) {
  if (!d || d.length < 6 || d[0] !== 0xF0 || d[d.length - 1] !== 0xF7) return null;
  if (d[1] !== HDR[0] || d[2] !== HDR[1] || d[3] !== HDR[2]) return null;
  return { cmd: d[4], a: Array.from(d.slice(5, d.length - 1)) };
}
// several frames back to back (the emulator's reply buffer) -> each F0..F7
export function splitFrames(d) {
  const out = [];
  let s = -1;
  for (let i = 0; i < d.length; i++) {
    if (d[i] === 0xF0) s = i;
    else if (d[i] === 0xF7 && s >= 0) { out.push(Array.from(d.slice(s, i + 1))); s = -1; }
  }
  return out;
}
export function pack7(b) {
  const out = [];
  for (let i = 0; i < b.length; i += 7) {
    const g = Array.from(b.slice(i, i + 7));
    out.push(g.reduce((m, x, j) => m | (((x >> 7) & 1) << j), 0));
    for (const x of g) out.push(x & 0x7F);
  }
  return out;
}
export function unpack7(a) {
  const out = [];
  for (let i = 0; i < a.length; i += 8) {
    const top = a[i];
    for (let j = 0; j < 7 && i + 1 + j < a.length; j++) out.push(a[i + 1 + j] | (((top >> j) & 1) << 7));
  }
  return Uint8Array.from(out);
}
const CRC_TABLE = (() => {
  const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; }
  return t;
})();
export function crc32(b) { let c = 0xFFFFFFFF; for (let i = 0; i < b.length; i++) c = CRC_TABLE[(c ^ b[i]) & 0xFF] ^ (c >>> 8); return (c ^ 0xFFFFFFFF) >>> 0; }
export function u35enc(v) { v >>>= 0; return [0, 1, 2, 3, 4].map((k) => Math.floor(v / 2 ** (7 * k)) & 0x7F); }
export function u35dec(r) { let v = 0; for (let k = 0; k < 5; k++) v += r.b() * 2 ** (7 * k); return v >>> 0; }
export const v14enc = (v) => { const x = (Math.max(-8192, Math.min(8191, v | 0)) + 8192) & 0x3FFF; return [x & 0x7F, x >> 7]; };
export const v14dec = (lo, hi) => (lo | (hi << 7)) - 8192;

export class Reader {
  constructor(a) { this.a = a; this.i = 0; }
  get more() { return this.i < this.a.length; }
  b() { if (this.i >= this.a.length) throw new Error("short reply"); return this.a[this.i++]; }
  v() { const lo = this.b(); return v14dec(lo, this.b()); }
  s() { let s = ""; for (;;) { const c = this.b(); if (!c) return s; s += String.fromCharCode(c); } }
}

export const req = {
  info: () => [CMD.INFO, []],
  ping: () => [CMD.PING, []],
  bkList: () => [CMD.BK_LIST, []],
  bkGet: (id, off, n) => [CMD.BK_GET, [id & 0x7F, ...u35enc(off), n & 0x7F, (n >> 7) & 0x7F]],
  bkBegin: (id, len, crc) => [CMD.BK_PUT, [0, id & 0x7F, ...u35enc(len), ...u35enc(crc)]],
  bkData: (id, off, bytes) => [CMD.BK_PUT, [1, id & 0x7F, ...u35enc(off), ...pack7(bytes)]],
  bkCommit: (id) => [CMD.BK_PUT, [2, id & 0x7F]],
  bkAbort: (id) => [CMD.BK_PUT, [3, id & 0x7F]],
  smpBegin: (k) => [CMD.SMP_BEGIN, [k & 0x7F]],
  smpWrite: (k, off, bytes) => [CMD.SMP_WRITE, [k & 0x7F, off & 0x7F, (off >> 7) & 0x7F, (off >> 14) & 0x7F, ...pack7(bytes)]],
  smpEnd: (k, hdr) => [CMD.SMP_END, [k & 0x7F, ...pack7(hdr)]],
  smpErase: (k) => [CMD.SMP_ERASE, [k & 0x7F]],
};
export const parse = {
  // INFO: the inherited version string ("FELUCCA SLOOP 2.8.5"), counts, engine names, NTRK, protocol, then LIVEnPERF's
  // lnp_proto, song_ver, set_ver (contract v1 section 2). lnp 0: not LIVEnPERF (or older than the contract)
  [CMD.INFO](a) {
    const r = new Reader(a);
    const o = { version: r.s(), nengines: r.b(), pcount: r.b(), gcount: r.b(), nstep: r.b(), pe0: r.b(), engines: [] };
    for (let i = 0; i < o.nengines; i++) o.engines.push(r.s());
    o.ntrk = r.more ? r.b() : 0;
    o.proto = r.more ? r.b() : 0;
    o.lnp = r.more ? r.b() : 0;
    o.songVer = r.more ? r.b() : 0;
    o.setVer = r.more ? r.b() : 0;
    return o;
  },
  [CMD.BK_LIST](a) {
    const r = new Reader(a), rc = r.b(), n = r.b(), items = [];
    for (let i = 0; i < n; i++) items.push({ id: r.b(), len: u35dec(r), crc: u35dec(r) >>> 0 });
    return { rc, items };
  },
  [CMD.BK_GET](a) {
    const r = new Reader(a), id = r.b(), rc = r.b(), off = u35dec(r), count = r.b() | (r.b() << 7);
    return { id, rc, off, count, data: unpack7(a.slice(r.i)) };
  },
  [CMD.BK_PUT](a) { const r = new Reader(a); return { op: r.b(), id: r.b(), rc: r.b() }; },
  [CMD.SMP_BEGIN](a) { return { slot: a[0], rc: a[1] }; },
  [CMD.SMP_END](a) { return { slot: a[0], rc: a[1] }; },
  [CMD.SMP_ERASE](a) { return { slot: a[0], rc: a[1] }; },
  [CMD.SMP_WRITE](a) { return { slot: a[0], off: a[1] | (a[2] << 7) | (a[3] << 14), rc: a[4] }; },
};
export function replyMatches(cmd, args, a) {
  switch (cmd) {
    case CMD.BK_GET: return a[0] === args[0] && [0, 1, 2, 3, 4].every((k) => a[2 + k] === args[1 + k]);
    case CMD.BK_PUT: return a[0] === args[0] && a[1] === args[1];
    case CMD.SMP_BEGIN: case CMD.SMP_END: case CMD.SMP_ERASE: return a[0] === args[0];
    case CMD.SMP_WRITE: return [0, 1, 2, 3].every((k) => a[k] === args[k]);
    default: return true;
  }
}

// one request at a time, each with its timeout and retries (SLOOP's Link, trimmed)
export class Link {
  constructor(send, opts = {}) {
    this.sendRaw = send; this.q = []; this.cur = null; this.closed = false;
    this.timeout = opts.timeout || 400;
    this.onPush = opts.onPush || (() => {});
  }
  request(r, opt = {}) {
    if (this.closed) return Promise.reject(new Error("closed"));
    const [cmd, args] = r;
    let res, rej;
    const promise = new Promise((a, b) => { res = a; rej = b; });
    this.q.push({ cmd, args, res, rej, timeout: opt.timeout || this.timeout, retries: opt.retries ?? 1 });
    this.pump();
    return promise;
  }
  pump() { if (!this.cur && !this.closed && this.q.length) { this.cur = this.q.shift(); this.fire(); } }
  fire() {
    const c = this.cur;
    try { this.sendRaw(frame(c.cmd, c.args)); } catch (e) { this.finish(null, e); return; }
    c.timer = setTimeout(() => {
      if (this.cur !== c) return;
      if (c.retries-- > 0) { this.fire(); return; }
      this.finish(null, new Error("timeout (cmd " + c.cmd + ")"));
    }, c.timeout);
  }
  finish(val, err) {
    const c = this.cur;
    if (!c) return;
    clearTimeout(c.timer); this.cur = null;
    if (err) c.rej(err); else c.res(val);
    this.pump();
  }
  receive(data) {
    const f = unframe(data);
    if (!f) return;
    if (PUSH.has(f.cmd)) { this.onPush(f); return; }
    const c = this.cur;
    if (c && f.cmd === c.cmd && replyMatches(c.cmd, c.args, f.a)) this.finish(f.a);
  }
  close() {
    this.closed = true;
    const all = (this.cur ? [this.cur] : []).concat(this.q);
    if (this.cur) clearTimeout(this.cur.timer);
    this.cur = null; this.q = [];
    for (const r of all) r.rej(new Error("closed"));
  }
}

export class DeviceError extends Error { constructor(key, detail) { super(detail || key); this.key = key; } }

// ------------------------------------------------------------- the device ---
// dev = {rq(r, opt) -> reply args}: what the editor does with an FM-1 (or the emulator, or the demo)
export async function readInfo(rq) {
  const info = parse[CMD.INFO](await rq(req.info(), { timeout: 800, retries: 2 }));
  if (info.lnp !== LNP_PROTO) throw new DeviceError(info.lnp > LNP_PROTO ? "editorOld" : "firmwareOld", `lnp_proto ${info.lnp}`);
  return info;
}
export async function bkList(rq) {
  const L = parse[CMD.BK_LIST](await rq(req.bkList(), { timeout: 5000, retries: 0 }));
  if (L.rc) throw new DeviceError(L.rc === 4 ? "noFlash" : "read", `LIST rc ${L.rc}`);
  return L.items;
}
export async function bkRead(rq, it, progress = () => {}) {
  const data = new Uint8Array(it.len);
  for (let off = 0; off < it.len; off += 256) {
    const n = Math.min(256, it.len - off);
    const g = parse[CMD.BK_GET](await rq(req.bkGet(it.id, off, n), { timeout: 1500, retries: 2 }));
    if (g.rc) throw new DeviceError(g.rc === 5 ? "stale" : "read", `GET ${it.id}+${off} rc ${g.rc}`);
    if (g.data.length !== n) throw new DeviceError("read", `GET ${it.id}+${off}: ${g.data.length} bytes`);
    data.set(g.data, off);
    progress(n);
  }
  if (crc32(data) !== it.crc) throw new DeviceError("stale", `object ${it.id}: CRC`);
  return data;
}
// rc 5 in the middle (the device dropped the transfer: another use of its buffer) -> the object again from its begin, once
export async function bkWrite(rq, id, d, progress = () => {}) {
  try { return await bkWrite1(rq, id, d, progress); }
  catch (e) { if (e.key !== "restart") throw e; return bkWrite1(rq, id, d, progress); }
}
async function bkWrite1(rq, id, d, progress) {
  let r = parse[CMD.BK_PUT](await rq(req.bkBegin(id, d.length, crc32(d)), { timeout: 1500, retries: 1 }));
  if (r.rc) throw new DeviceError(r.rc === 3 ? "playing" : r.rc === 6 ? "showMode" : r.rc === 5 ? "firmwareOld" : "write", `begin ${id} rc ${r.rc}`);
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
