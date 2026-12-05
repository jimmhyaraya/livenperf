// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF editor: the working copy. READ everything from the FM-1 -> edit -> SEND only what changed (banks first,
// the setlist last: contract v1 section 3). A file on the computer holds the same objects.
import { LNP, decodeBank, encodeBank, decodeSetobj, encodeSetobj } from "./format.js?v=b2584bc2";
import { readInfo, bkList, bkRead, bkWrite, crc32 } from "./proto.js?v=b2584bc2";

const SONG_IDS = Array.from({ length: LNP.BANKS }, (_, b) => LNP.OBJ_SONG0 + b);
const ALL_IDS = [...SONG_IDS, LNP.OBJ_SETLIST];
const eq = (a, b) => a && b && a.length === b.length && a.every((x, i) => x === b[i]);

export class Store {
  constructor() { this.clear(); }
  clear() {
    this.info = null;
    this.songs = Array.from({ length: LNP.SONGS }, (_, k) => decodeBank(null, Math.floor(k / 3))[k % 3]);
    this.setobj = decodeSetobj(null);
    this.base = new Map();              // id -> the bytes as last read from / sent to the device (or loaded from a file)
    this.source = null;                 // "device" | "file" | null
  }
  bankBytes(b) { return encodeBank(this.songs.slice(b * LNP.PER_BANK, (b + 1) * LNP.PER_BANK)); }
  objectBytes(id) { return id === LNP.OBJ_SETLIST ? encodeSetobj(this.setobj) : this.bankBytes(id - LNP.OBJ_SONG0); }
  // the objects whose bytes differ from what the device has
  changed() { return ALL_IDS.filter((id) => !eq(this.objectBytes(id), this.base.get(id))); }
  get dirty() { return !!this.source && this.changed().length > 0; }   // (nothing read or opened yet: nothing to lose)
  // what the person changed, counted as they see it: each song, the set's order, each song's parts, each groove,
  // the pedal map and play settings
  changeCount() {
    let n = 0;
    if (!this.source) return 0;
    for (let b = 0; b < LNP.BANKS; b++) {
      const id = LNP.OBJ_SONG0 + b, cur = this.objectBytes(id), base = this.base.get(id) || new Uint8Array(LNP.BANK_SIZE);
      for (let i = 0; i < LNP.PER_BANK; i++) if (!eq(cur.subarray(i * LNP.SONG_SIZE, (i + 1) * LNP.SONG_SIZE), base.subarray(i * LNP.SONG_SIZE, (i + 1) * LNP.SONG_SIZE))) n++;
    }
    const S = LNP.SETOBJ, cur = this.objectBytes(LNP.OBJ_SETLIST), base = this.base.get(LNP.OBJ_SETLIST);
    if (!base) return n + 1;
    const diff = (a, z) => !eq(cur.subarray(a, z), base.subarray(a, z));
    if (diff(0, 5) || diff(8, 40)) n++;                                       // the order
    for (let k = 0; k < LNP.SONGS; k++) if (diff(S.scn + k * 128, S.scn + (k + 1) * 128)) n++;   // a song's parts
    for (let g = 0; g < LNP.UGR; g++) if (diff(S.ugr + g * 32, S.ugr + (g + 1) * 32)) n++;      // a groove
    if (diff(5, 8) || diff(S.ped, S.size)) n++;                               // pedals and play
    return n;
  }
  setObjects(objs) {                    // Map id -> bytes (missing: empty)
    this.songs = this.songs.slice();                     // (a new array: read(keep) holds on to the old one)
    for (let b = 0; b < LNP.BANKS; b++) {
      const d = objs.get(LNP.OBJ_SONG0 + b);
      decodeBank(d && d.length ? d : null, b).forEach((s, i) => { this.songs[b * 3 + i] = s; });
    }
    const so = objs.get(LNP.OBJ_SETLIST);
    this.setobj = decodeSetobj(so && so.length ? so : null);
    this.base = new Map(ALL_IDS.map((id) => [id, objs.get(id) && objs.get(id).length ? objs.get(id) : null]));
  }
  // keep: the working copy stays (changes not sent yet); only what the device has is read, to compare with
  async read(rq, progress = () => {}, keep = false) {
    const info = await readInfo(rq);
    const items = (await bkList(rq)).filter((it) => ALL_IDS.includes(it.id));
    const total = items.reduce((s, it) => s + it.len, 0) || 1;
    let done = 0;
    const objs = new Map();
    for (const it of items) if (it.len) objs.set(it.id, await bkRead(rq, it, (n) => progress((done += n) / total)));
    this.info = info;
    const work = keep ? { songs: this.songs, setobj: this.setobj } : null;
    this.setObjects(objs);
    this.source = "device";
    // the base is what the device has, as the editor writes it (its own load fills in the same defaults: a song's
    // parts never stored read as part 1), so only what the person changes counts and is sent
    for (const id of ALL_IDS) this.base.set(id, this.objectBytes(id));
    if (work) Object.assign(this, work);
    return info;
  }
  // banks first, the setlist last; a slot in the set that points to an empty song is dropped (the device does it too)
  async send(rq, progress = () => {}) {
    this.setobj.set.slot = this.setobj.set.slot.filter((k) => this.songs[k] && this.songs[k].used);
    const ids = this.changed().sort((a, b) => (a === LNP.OBJ_SETLIST) - (b === LNP.OBJ_SETLIST));
    const blobs = ids.map((id) => [id, this.objectBytes(id)]);
    const total = blobs.reduce((s, [, d]) => s + d.length, 0) || 1;
    let done = 0;
    for (const [id, d] of blobs) {
      await bkWrite(rq, id, d, (n) => progress((done += n) / total));
      this.base.set(id, d);
    }
    return ids;
  }
  toFile() {
    const b64 = (d) => btoa(String.fromCharCode(...d));
    return { format: "livenperf-backup", version: 1, firmware: this.info ? this.info.version : null, date: new Date().toISOString(),
      objects: ALL_IDS.map((id) => { const d = this.objectBytes(id); return { id, len: d.length, crc: crc32(d), data: b64(d) }; }) };
  }
  fromFile(f) {
    if (!f || f.format !== "livenperf-backup" || !(f.version >= 1) || !Array.isArray(f.objects)) throw new Error("badFile");
    const objs = new Map();
    for (const o of f.objects) {
      if (!ALL_IDS.includes(o.id)) continue;               // (SLOOP's objects in a full backup: not this editor's)
      const d = Uint8Array.from(atob(o.data), (c) => c.charCodeAt(0));
      if (d.length !== o.len || crc32(d) !== o.crc) throw new Error("badFile");
      objs.set(o.id, d);
    }
    // a file replaces the working copy, but the device still has what it had: keep the device's base for SEND
    const base = this.base;
    this.setObjects(objs);
    if (this.source === "device") this.base = base;
    else this.source = "file";
  }
}
