// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
// LIVEnPERF Yei Edition: the editor's SysEx link and the Yei commands 82..89 (web/EDITOR_PROTOCOL.md, "Yei Edition";
// firmware/src/editor_yei.c). A request is F0 7D 46 4C <cmd> <args> F7; every valid request gets one reply with the
// same header and cmd. A preset number is two 7-bit bytes, LSB first.

export const HDR = [0x7d, 0x46, 0x4c];
export const CMD = { INFO: 1, YEI_INFO: 82, ORDER_GET: 83, ORDER_SET: 84, LIST: 85, GET: 86, PUT: 87, RESET: 88, RESET_ALL: 89,
  VOICE_GET: 94, VOICE_PUT: 95, UP_GET: 17, UP_PUT: 18, FM6_GET: 68, FM6_PUT: 69 };
/** J-FAV: 32 of any synth, preset numbers 512..543, kept in the unit's user slots (UP_*) and not in YEI_LIST */
export const FAV0 = 512, FAV_N = 32;
/** the engines whose sounds have a second half: a J-DX7 voice, a J-CZ1 sound's envelopes */
export const VOICE_ENG = [12, 2];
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
  /** P_COUNT (the record's number of values), from the YEI_GET of a number that never holds a user's version: the last
   *  of J-FAV's group U (512..575; 448..511 in a key space of 512), which the store refuses in every version. (Not the
   *  key space's last: 1023 is J-DX7's 64th preset since 0.6.) Its record: engine 0, name "", P_COUNT x v14, 16 x 2,
   *  kind 0, category */
  async pcount(keySpace = 576) {
    const g = await this.get(Math.min(keySpace, 576) - 1);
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
  /** a record of a version before VINTAGE (111 values) as this one's (112): VINTAGE, just before the engine's eight,
   *  at 0 (a value goes as 8192 + v, low 7 bits first). Any other pair of sizes: null */
  upRec(rec, P) {
    if (P !== 111 || this.P !== 112) return null;
    let k = 1;
    while (k < rec.length && rec[k] !== 0) k++;
    const at = k + 1 + 2 * (P - 8);
    return [...rec.slice(0, at), 0, 0x40, ...rec.slice(at)];
  }
  /** a J-DX7 record whose voice is none of the unit's 64 (its last value, SLOT, is 64): the record alone does not carry it */
  ownVoice(rec) {
    let k = 1;
    while (k < rec.length && rec[k] !== 0) k++;
    return rec[0] === VOICE_ENG[0] && u14(rec, k + 1 + 2 * (this.P - 1)) - 8192 >= 64;
  }
  /** YEI_PUT (87) of a YEI_GET record -> rc */
  async put(p, rec) {
    const r = await this.link.request(CMD.PUT, [...b14(p), ...this.toPut(rec)], 3000);
    return r[2];
  }
  /** YEI_VOICE_GET (94): the other half of a stored sound (p: a preset, or J-FAV's 512..543) -> its 128 bytes, or null
   *  when it has none. A firmware up to 0.8.8 does not answer: voices is false from then on, and it is not asked again.
   *  Once it has answered, no answer is an error: a backup must not lose a voice without saying so */
  async voiceGet(p) {
    const fav = p >= FAV0 && p < FAV0 + FAV_N, n = fav ? 1024 + p - FAV0 : p;
    if (this.voices === false) {                           // (J-FAV's J-DX7 voices have their own command since before: 68, target 3)
      if (!fav) return null;
      const r = await this.link.request(CMD.FM6_GET, [3, p - FAV0]);
      return !r[2] && r.length === 131 ? r.slice(3) : null;
    }
    let r;
    for (let k = 0; !r; k++) {
      try { r = await this.link.request(CMD.VOICE_GET, b14(n), 1000); }
      catch (e) {
        if (!/^timeout/.test(e.message) || (this.voices && k > 1)) throw e;
        if (k > 0 && !this.voices) { this.voices = false; return this.voiceGet(p); }
      }
    }
    this.voices = true;
    if (u14(r, 0) !== n || (r[2] && r.length !== 131)) throw new Error("bad YEI_VOICE_GET reply");
    return r[2] ? r.slice(3) : null;
  }
  /** YEI_VOICE_PUT (95), after the sound's own record -> rc */
  async voicePut(p, v) {
    const fav = p >= FAV0 && p < FAV0 + FAV_N, n = fav ? 1024 + p - FAV0 : p;
    if (this.voices === false) return fav ? (await this.link.request(CMD.FM6_PUT, [3, p - FAV0, ...v], 3000))[2] : 1;
    return (await this.link.request(CMD.VOICE_PUT, [...b14(n), ...v], 3000))[2];
  }
  /** UP_GET (17) of a J-FAV place, as get() */
  async favGet(p) {
    const r = await this.link.request(CMD.UP_GET, [p - FAV0]), rec = r.slice(2);
    return { preset: p, used: !!r[1], engine: rec[0], name: r[1] ? str(rec, 1)[0] : "", rec };
  }
  /** UP_PUT (18) of a favGet record -> rc. UP_PUT takes the tail whole (kind, 16 x hi, category); UP_GET leaves the hi out */
  async favPut(p, rec) {
    let k = 1;
    while (k < rec.length && rec[k] !== 0) k++;
    const end = k + 1 + 2 * this.P + 32, t = rec.slice(end);
    const tail = t.length === 18 ? t : [0, ...new Array(16).fill(0), t.length ? t[t.length - 1] : 0];
    return (await this.link.request(CMD.UP_PUT, [p - FAV0, ...rec.slice(0, end), ...tail], 3000))[1];
  }
  /** YEI_RESET (88): back to factory -> rc */
  async reset(p) { return (await this.link.request(CMD.RESET, b14(p), 3000))[2]; }
  /** YEI_RESET_ALL (89) -> rc */
  async resetAll() { return (await this.link.request(CMD.RESET_ALL, [], 5000))[0]; }
}
