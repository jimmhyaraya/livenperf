// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
// LIVEnPERF Yei Edition: the editor's SysEx link and the Yei commands 82..89 (web/EDITOR_PROTOCOL.md, "Yei Edition";
// firmware/src/editor_yei.c). A request is F0 7D 46 4C <cmd> <args> F7; every valid request gets one reply with the
// same header and cmd. A preset number is two 7-bit bytes, LSB first.

export const HDR = [0x7d, 0x46, 0x4c];
export const CMD = { INFO: 1, SMP_BEGIN: 11, SMP_WRITE: 12, SMP_END: 13, SMP_ERASE: 14, SMP_INFO: 15, YEI_INFO: 82, ORDER_GET: 83, ORDER_SET: 84, LIST: 85, GET: 86, PUT: 87, RESET: 88, RESET_ALL: 89 };
export const RC_TEXT = ["ok", "invalid arguments", "flash error", "store full (128 edited presets)", "the transport did not stop"];
export const ORDER_CHUNK = 96;

export const b14 = (v) => [v & 127, (v >> 7) & 127];
export const u14 = (a, i) => (a[i] & 127) | ((a[i + 1] & 127) << 7);
/** a 0-terminated ASCII string at a[i] -> [string, index after the 0] */
export function str(a, i) {
  let s = "";
  while (i < a.length && a[i] !== 0) s += String.fromCharCode(a[i++]);
  return [s, i + 1];
}
export const rcText = (rc) => RC_TEXT[rc] || `error ${rc}`;

/** pack7 (web/EDITOR_PROTOCOL.md): groups of a byte of high bits (bit j: byte j's bit 7), then up to 7 bytes' low 7 bits */
export function pack7(bytes) {
  const out = [];
  for (let i = 0; i < bytes.length; i += 7) {
    const g = bytes.slice(i, i + 7);
    out.push(g.reduce((m, b, j) => m | ((b >> 7) << j), 0), ...g.map((b) => b & 127));
  }
  return out;
}

/** J-TAPE's tapes (0.5): a .yeitape file of tools/gen_tapes.py ("YEITAPE1", then per slot USR1, USR2: u32 header length,
 *  the 480-byte FSMP header, u32 data length, the IMA ADPCM data) -> [{name, zones, hdr, data}, ..] (throws if not one) */
export const TAPE_MAGIC = "YEITAPE1", SLOT_HDR = 480, SLOT_DATA_MAX = 0x14000 - 512;
/** zlib's CRC-32 (the firmware's st_crc32): a slot's data against its header */
const CRC_T = (() => { const t = new Uint32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; } return t; })();
export function crc32(d) { let c = 0xffffffff; for (let i = 0; i < d.length; i++) c = CRC_T[(c ^ d[i]) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; }

/** (0.5 QA ED-01) everything the keyboard will check, checked before anything is sent: a bad file never touches it */
function checkSlot(k, hdr, data) {
  const u32 = (i) => (hdr[i] | (hdr[i + 1] << 8) | (hdr[i + 2] << 16) | (hdr[i + 3] << 24)) >>> 0;
  if (crc32(data) !== u32(20)) throw new Error(`the file is damaged (tapes ${k + 1}: data check)`);
  for (let i = 0; i < hdr[6]; i++) {               // the zones, as the firmware's smp_user_scan
    const z = 32 + 28 * i, off = u32(z), n = u32(z + 4), ls = u32(z + 8), le = u32(z + 12), rate = u32(z + 16);
    const idx = hdr[z + 24], lo = hdr[z + 25], hi = hdr[z + 26];
    if (off > data.length || off + Math.floor((n + 1) / 2) > data.length || idx > 88 || !rate || rate > 4 * 65536 ||
        ls > le || le >= n || lo > hi) throw new Error(`the file is damaged (tapes ${k + 1}, tape ${i + 1})`);
  }
}

export function parseTapePack(buf) {
  const b = buf instanceof Uint8Array ? buf : new Uint8Array(buf);
  const u32 = (i) => (b[i] | (b[i + 1] << 8) | (b[i + 2] << 16) | (b[i + 3] << 24)) >>> 0;
  if (b.length < 8 || String.fromCharCode(...b.slice(0, 8)) !== TAPE_MAGIC) throw new Error("not a J-TAPE tape set (.yeitape)");
  const slots = [];
  let at = 8;
  for (let k = 0; k < 2; k++) {
    const hl = at + 4 <= b.length ? u32(at) : -1;
    if (hl < SLOT_HDR || hl > 512 || at + 4 + hl + 4 > b.length) throw new Error("the tape set is cut short");
    const hdr = b.slice(at + 4, at + 4 + SLOT_HDR);
    at += 4 + hl;
    const dl = u32(at);
    if (dl > SLOT_DATA_MAX || at + 4 + dl > b.length) throw new Error("the tape set is cut short");
    const data = b.slice(at + 4, at + 4 + dl);
    at += 4 + dl;
    const h32 = (i) => (hdr[i] | (hdr[i + 1] << 8) | (hdr[i + 2] << 16) | (hdr[i + 3] << 24)) >>> 0;
    if (h32(0) !== 0x504d5346 || hdr[4] !== 1 || !hdr[6] || hdr[6] > 16 || h32(16) !== dl) throw new Error("a tape header is not valid");
    const name = String.fromCharCode(...hdr.slice(8, 16)).replace(/\0.*$/, "");
    checkSlot(k, hdr, data);
    slots.push({ name, zones: hdr[6], hdr, data });
  }
  if (at !== b.length) throw new Error("this is not a J-TAPE tape set (.yeitape) or it is damaged");
  const base = (s) => s.name.replace(/\d+$/, "");
  if (base(slots[0]) !== base(slots[1])) throw new Error(`the file mixes two tape sets (${base(slots[0])} + ${base(slots[1])})`);
  return slots;
}

/** One request at a time; a reply is the next frame with the same header and cmd. */
export class Link {
  constructor(send, { timeout = 1500 } = {}) {
    this.sendRaw = send;
    this.timeout = timeout;
    this.queue = Promise.resolve();
    this.wait = null;            // {cmd, resolve, reject, timer}
  }
  receive(data) {
    const d = Array.from(data);
    if (d[0] !== 0xf0 || d[d.length - 1] !== 0xf7 || d[1] !== HDR[0] || d[2] !== HDR[1] || d[3] !== HDR[2]) return;
    const w = this.wait;
    if (!w || d[4] !== w.cmd) return;
    clearTimeout(w.timer);
    this.wait = null;
    w.resolve(d.slice(5, -1));
  }
  /** -> the reply's args (after cmd, before F7) */
  request(cmd, args = [], timeout = this.timeout) {
    const run = () => new Promise((resolve, reject) => {
      const timer = setTimeout(() => { this.wait = null; reject(new Error(`timeout (command ${cmd})`)); }, timeout);
      this.wait = { cmd, resolve, reject, timer };
      try { this.sendRaw([0xf0, ...HDR, cmd, ...args.map((v) => v & 127), 0xf7]); }
      catch (e) { clearTimeout(timer); this.wait = null; reject(e); }
    });
    const p = this.queue.then(run, run);
    this.queue = p.catch(() => {});
    return p;
  }
  close() {
    if (this.wait) { clearTimeout(this.wait.timer); this.wait.reject(new Error("disconnected")); this.wait = null; }
  }
}

/** The Yei commands on a Link. */
export class YeiDevice {
  constructor(link) { this.link = link; }

  /** INFO (1): the firmware's version string ("" when it does not answer quickly) */
  async version() {
    try { return str(await this.link.request(CMD.INFO, [], 800), 0)[0]; } catch { return ""; }
  }
  /** YEI_INFO (82) */
  async info() {
    const r = await this.link.request(CMD.YEI_INFO);
    if (r.length < 10) throw new Error("bad YEI_INFO reply");
    return { format: r[0], presets: u14(r, 1), keySpace: u14(r, 3), capacity: u14(r, 5), edited: u14(r, 7), custom: !!r[9] };
  }
  /** YEI_ORDER_GET (83), all of it -> {order: [preset..], custom} */
  async orderGet() {
    const order = [];
    let total = 1, custom = false;
    for (let start = 0; start < total;) {
      const r = await this.link.request(CMD.ORDER_GET, [...b14(start), 64]);
      const cnt = r[2];
      total = u14(r, 3);
      custom = !!r[5];
      for (let i = 0; i < cnt; i++) order.push(u14(r, 6 + 2 * i));
      if (!cnt) break;
      start += cnt;
    }
    return { order, custom };
  }
  /** YEI_ORDER_SET (84): the list in chunks of 96, in use with the last; [] = back to the natural order */
  async orderSet(list, onChunk) {
    const total = list.length, chunks = Math.max(1, Math.ceil(total / ORDER_CHUNK));
    for (let c = 0; c < chunks; c++) {
      const part = list.slice(c * ORDER_CHUNK, (c + 1) * ORDER_CHUNK);
      const r = await this.link.request(CMD.ORDER_SET, [...b14(total), c, part.length, ...part.flatMap(b14)], 3000);
      if (r[0]) throw new Error(`order chunk ${c}: ${rcText(r[0])}`);
      if (onChunk) onChunk(c + 1, chunks);
      if (c === chunks - 1 && !r[2]) throw new Error("the device did not take the order into use");
    }
  }
  /** YEI_LIST (85): the edited presets -> [{preset, engine, name}] */
  async list() {
    const out = [];
    let total = 1;
    for (let start = 0; start < total;) {
      const r = await this.link.request(CMD.LIST, [...b14(start), 32]);
      const cnt = r[2];
      total = u14(r, 3);
      let i = 5;
      for (let k = 0; k < cnt; k++) {
        const preset = u14(r, i), engine = r[i + 2];
        const [name, j] = str(r, i + 3);
        out.push({ preset, engine, name });
        i = j;
      }
      if (!cnt) break;
      start += cnt;
    }
    return out;
  }
  /** YEI_GET (86) -> {preset, used, engine, name, rec: the record's bytes (engine .. category: YEI_PUT's after the preset)} */
  async get(p) {
    const r = await this.link.request(CMD.GET, b14(p));
    const rec = r.slice(3);
    return { preset: u14(r, 0), used: !!r[2], engine: rec[0], name: str(rec, 1)[0], rec };
  }
  /** P_COUNT (the record's number of values), from the YEI_GET of a preset that holds no user's version (the last
   *  number of the key space: a U slot, never stored): engine 0, name "", P_COUNT x v14, 16 x 2, kind 0, category */
  async pcount(keySpace = 576) {
    const g = await this.get(keySpace - 1);
    const n = (g.rec.length - 2 - 34) / 2;
    if (g.used || !Number.isInteger(n) || n < 1) throw new Error("cannot tell the record size (YEI_GET)");
    return (this.P = n);
  }
  /** YEI_GET's record -> YEI_PUT's: the same bytes. YEI_PUT takes a record exactly as YEI_GET sends it
   *  ("kind [, 16 x hi], category"; editor_yei.c), and still UP_PUT's forms (no kind; kind, 16 x hi [, category]).
   *  Checked against P_COUNT here so a record of another firmware is refused before anything is sent. */
  toPut(rec, P = this.P) {
    if (!P) throw new Error("P_COUNT unknown");
    let k = 1;
    while (k < rec.length && rec[k] !== 0) k++;
    const end = k + 1 + 2 * P + 32;                          // the kind byte
    const kind = rec[end];
    if (rec.length === end || (kind === 0 && rec.length === end + 2) ||
        (kind <= 1 && (rec.length === end + 17 || rec.length === end + 18))) return rec.slice();
    throw new Error("a record of another size (another firmware's P_COUNT?)");
  }
  /** YEI_PUT (87) of a YEI_GET record -> rc */
  async put(p, rec) {
    const r = await this.link.request(CMD.PUT, [...b14(p), ...this.toPut(rec)], 3000);
    return r[2];
  }
  /** YEI_RESET (88): back to factory -> rc */
  async reset(p) { return (await this.link.request(CMD.RESET, b14(p), 3000))[2]; }
  /** SMP_INFO (15): the user sample slots -> [{zones, name, kib}] (J-TAPE's tapes: USR1, USR2) */
  async smpInfo() {
    const r = await this.link.request(CMD.SMP_INFO, [], 2000);
    const out = [];
    let i = 2;
    for (let k = 0; k < r[0] && i < r.length; k++) {
      const zones = r[i];
      const [name, j] = str(r, i + 1);
      out.push({ zones, name, kib: r[j] });
      i = j + 1;
    }
    return out;
  }
  /** SMP_BEGIN (11): slot k emptied (its header erased) -> rc */
  async smpBegin(k) { return (await this.link.request(CMD.SMP_BEGIN, [k], 5000))[1]; }
  /** load a tape set (parseTapePack) into USR1 + USR2: per slot BEGIN, the data in 256-byte pieces from offset 512
   *  (each 4 KiB sector erased as reached), END with the header (the device checks the CRC). onProgress(done, total) */
  async loadTapes(slots, onProgress = () => {}) {
    const total = slots.reduce((n, s) => n + s.data.length, 0);
    let done = 0, rc;
    for (let k = 0; k < slots.length; k++) {       // (QA ED-01) both emptied first: a load cut short leaves no tapes
      rc = await this.smpBegin(k);                 // or half the new set (the keyboard says HALF SET), never a mix
      if (rc) throw new Error(`USR${k + 1}: the slot could not be cleared (${rc})`);
    }
    for (let k = 0; k < slots.length; k++) {
      const d = slots[k].data;
      for (let o = 0; o < d.length; o += 256) {
        const off = 512 + o;
        const r = await this.link.request(CMD.SMP_WRITE, [k, off & 127, (off >> 7) & 127, (off >> 14) & 127, ...pack7(Array.from(d.slice(o, o + 256)))], 5000);
        if (r[4]) throw new Error(`USR${k + 1}: writing at ${off}: ${["ok", "arguments", "erase", "write", "slot in use"][r[4]] || r[4]}`);
        done += Math.min(256, d.length - o);
        onProgress(done, total);
      }
      rc = (await this.link.request(CMD.SMP_END, [k, ...pack7(Array.from(slots[k].hdr))], 5000))[1];
      if (rc) throw new Error(`USR${k + 1}: ${["ok", "size", "header", "data check (CRC)", "flash", "zones"][rc] || rc}`);
    }
  }
  /** both tape slots emptied (J-TAPE back to its sine) -> rc of the first that failed, 0 */
  async removeTapes() {
    for (let k = 0; k < 2; k++) { const rc = await this.smpBegin(k); if (rc) return rc; }
    return 0;
  }
  /** YEI_RESET_ALL (89) -> rc */
  async resetAll() { return (await this.link.request(CMD.RESET_ALL, [], 5000))[0]; }
}
