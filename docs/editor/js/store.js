// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF editor: the working copy. READ everything from the FM-1 -> edit -> SEND only what changed (banks first,
// the setlist last: contract v1 section 3). A file on the computer holds the same objects.
import { LNP, decodeBank, encodeBank, decodeSetobj, encodeSetobj } from "./format.js?v=b35210ab";
import { readInfo, bkList, bkRead, bkWrite, crc32 } from "./proto.js?v=b35210ab";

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
  get dirty() { return this.changed().length > 0; }
  setObjects(objs) {                    // Map id -> bytes (missing: empty)
    for (let b = 0; b < LNP.BANKS; b++) {
      const d = objs.get(LNP.OBJ_SONG0 + b);
      decodeBank(d && d.length ? d : null, b).forEach((s, i) => { this.songs[b * 3 + i] = s; });
    }
    const so = objs.get(LNP.OBJ_SETLIST);
    this.setobj = decodeSetobj(so && so.length ? so : null);
    this.base = new Map(ALL_IDS.map((id) => [id, objs.get(id) && objs.get(id).length ? objs.get(id) : null]));
  }
  async read(rq, progress = () => {}) {
    const info = await readInfo(rq);
    const items = (await bkList(rq)).filter((it) => ALL_IDS.includes(it.id));
    const total = items.reduce((s, it) => s + it.len, 0) || 1;
    let done = 0;
    const objs = new Map();
    for (const it of items) if (it.len) objs.set(it.id, await bkRead(rq, it, (n) => progress((done += n) / total)));
    this.info = info;
    this.setObjects(objs);
    this.source = "device";
    // what the device will hold after its own load (defaults filled in): the base is that, so nothing shows as changed
    for (const id of ALL_IDS) if (!this.base.get(id)) this.base.set(id, this.objectBytes(id));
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
