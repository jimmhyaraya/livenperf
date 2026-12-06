// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: the automatic backup. On every connection the FM-1's objects (the same list as the web
// editor's full backup, file version 2) are kept on the phone, with history:
//   - only what changed is read: each object is stored once per CRC ("blob/<id>/<crc>/<len>"), so a connection that
//     finds nothing new reads nothing but the list;
//   - a snapshot ("snap/<time>") names the objects of one moment; identical to the last one: only its time moves;
//   - the last KEEP snapshots stay (and every blob they use); a snapshot can be saved as the editor's backup file.
// Reading never writes to the FM-1. A restore goes through the editor's own restore (backup.js), and the firmware
// refuses it while playing or in SHOW.
import { bkList, bkRead, crc32 } from "#core/proto.js";
import { IDS as EDITOR_IDS, FORMAT, VERSION } from "#core/backup.js";
import { LNP } from "#core/format.js";

// the editor's list (all 9 song banks since editor 0.2.5), and every bank again in case an older copy is served
export const IDS = [...new Set([...EDITOR_IDS, ...Array.from({ length: LNP.BANKS }, (_, b) => LNP.OBJ_SONG0 + b)])];

export const KEEP = 30;
const blobKey = (o) => `blob/${o.id}/${o.crc >>> 0}/${o.len}`;
const b64 = (d) => { let s = ""; for (let i = 0; i < d.length; i += 4096) s += String.fromCharCode.apply(null, d.subarray(i, i + 4096)); return btoa(s); };
const same = (a, b) => a && b && a.length === b.length && a.every((o, i) => o.id === b[i].id && o.len === b[i].len && o.crc === b[i].crc);

export class History {
  constructor(kv, opts = {}) { this.kv = kv; this.keep = opts.keep || KEEP; this.now = opts.now || (() => Date.now()); }
  async list() {                                   // newest first
    const keys = (await this.kv.keys("snap/")).reverse();
    return Promise.all(keys.map(async (k) => ({ key: k, ...(await this.kv.get(k)) })));
  }
  async last() { const k = (await this.kv.keys("snap/")).pop(); return k ? { key: k, ...(await this.kv.get(k)) } : null; }
  // -> {snap, read: bytes read from the FM-1, changed: a new snapshot was made}
  async take(rq, info, device, progress = () => {}, shouldStop = () => false) {
    for (let pass = 0; ; pass++) {
      try { return await this.take1(rq, info, device, progress, shouldStop); }
      catch (e) { if (e.key !== "stale" || pass) throw e; }     // (it changed while reading: once more from the list)
    }
  }
  async take1(rq, info, device, progress, shouldStop) {
    const items = (await bkList(rq)).filter((it) => IDS.includes(it.id)).map((it) => ({ id: it.id, len: it.len, crc: it.crc >>> 0 }));
    const need = [];
    for (const it of items) if (it.len && !(await this.kv.get(blobKey(it)))) need.push(it);
    const total = need.reduce((s, it) => s + it.len, 0) || 1;
    let done = 0;
    for (const it of need) {
      // (asked before each object, with STATS: the music starting is seen at once)
      if (await shouldStop()) throw Object.assign(new Error("stopped"), { key: "stopped" });
      const d = await bkRead(rq, it, (n) => progress((done += n) / total));
      await this.kv.put(blobKey(it), d);
    }
    const t = this.now(), last = await this.last();
    if (last && same(last.objects, items)) {
      await this.kv.put(last.key, { ...strip(last), seen: t, device, firmware: info ? info.version : last.firmware });
      return { snap: { ...last, seen: t }, read: done, changed: false };
    }
    const snap = { date: t, seen: t, device, firmware: info ? info.version : null, songVer: info ? info.songVer : null,
      setVer: info ? info.setVer : null, objects: items };
    const key = "snap/" + String(t).padStart(15, "0");
    await this.kv.put(key, snap);
    await this.prune();
    return { snap: { key, ...snap }, read: done, changed: true };
  }
  async prune() {
    const keys = await this.kv.keys("snap/");
    for (const k of keys.slice(0, Math.max(0, keys.length - this.keep))) await this.kv.del(k);
    const used = new Set();
    for (const k of keys.slice(-this.keep)) for (const o of (await this.kv.get(k)).objects) used.add(blobKey(o));
    for (const k of await this.kv.keys("blob/")) if (!used.has(k)) await this.kv.del(k);
  }
  // a snapshot's objects -> Map id -> bytes (each checked against its CRC; a missing blob throws)
  async objects(snap) {
    const m = new Map();
    for (const o of snap.objects) {
      const d = o.len ? await this.kv.get(blobKey(o)) : new Uint8Array(0);
      if (!d || d.length !== o.len || crc32(d) !== o.crc) throw Object.assign(new Error("blob " + o.id), { key: "badBackup" });
      m.set(o.id, d);
    }
    return m;
  }
  // the web editor's backup file (version 2, kind "full"): opens in the editor's Backup tab as well
  async toFile(snap) {
    const m = await this.objects(snap);
    return { format: FORMAT, version: VERSION, kind: "full", firmware: snap.firmware, songVer: snap.songVer, setVer: snap.setVer,
      date: new Date(snap.date).toISOString(),
      objects: snap.objects.map((o) => ({ id: o.id, len: o.len, crc: o.crc, data: b64(m.get(o.id)) })) };
  }
  async remove(key) { await this.kv.del(key); await this.prune(); }
}
const strip = (s) => { const { key, ...r } = s; return r; };
