// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: the working copy survives everything (the app closed, the phone off, the cable out):
//   saved on the phone after every change, with the FM-1's bytes it was based on;
//   on the next connection, merged object by object (a song bank, or the setlist) with what the FM-1 has:
//     changed only in the app  -> the app's       changed only on the FM-1 -> the FM-1's
//     changed in both          -> the app's, and listed as a conflict for the person to decide
//   nothing is sent to the FM-1 without SEND.
import { LNP, SONG_LAY, isSongId, convertSongs } from "#core/format.js";

// the objects of the working copy: the song banks of the layout in use (1.0: 9 x 3; 1.4: 7 x 4; 1.4.1: 2 x 14) and
// the setlist. All song bank ids of any layout, for the places that only ask "is it one of them"
export const WORK_IDS = [...Array.from({ length: LNP.BANKS }, (_, b) => LNP.OBJ_SONG0 + b), LNP.OBJ_SETLIST];
const workIds = (st) => [...st.songIds, LNP.OBJ_SETLIST];
// a Map of objects in layout F -> the same songs in layout L (the setlist and the rest as they are)
const toLay = (m, L) => convertSongs(new Map([...m].filter(([, d]) => d && d.length)), L);
const eq = (a, b) => (!a || !a.length ? !b || !b.length : !!b && a.length === b.length && a.every((x, i) => x === b[i]));

export async function saveWork(kv, st) {
  if (!st.source) return;
  const work = {}, base = {};
  for (const id of workIds(st)) { work[id] = st.objectBytes(id); base[id] = st.base.get(id) || null; }
  await kv.put("work", { source: st.source, work, base, lay: st.lay.v, date: Date.now(), info: st.info || null });
}
export async function loadWork(kv, st) {
  const w = await kv.get("work");
  if (!w) return false;
  const L = SONG_LAY[w.lay] || SONG_LAY[2], ids = Object.keys(w.work).map(Number);   // (a copy of before 1.4: layout 2)
  st.lay = L; st.setObjects(new Map(ids.map((id) => [id, w.work[id]])), L);
  st.base = new Map(ids.map((id) => [id, w.base[id] || null]));
  st.source = w.source; st.info = w.info;
  st.restored = true;
  return true;
}
// read the FM-1 and merge the saved working copy in. -> {conflicts: [ids], took: [ids from the FM-1]}
export async function readMerged(rq, st, progress) {
  const had = st.source && st.dirty;
  if (!had) { await st.read(rq, progress); return { conflicts: [], took: [] }; }
  let work = new Map(workIds(st).map((id) => [id, st.objectBytes(id)]));
  let old = new Map(st.base);
  const was = st.lay;
  await st.read(rq, progress);                         // st = the FM-1 now; its base = the FM-1 as the app writes it
  if (st.lay.v !== was.v) { work = toLay(work, st.lay); old = toLay(old, st.lay); }   // (the FM-1 was updated meanwhile)
  const dev = new Map(st.base), merged = new Map(), conflicts = [], took = [];
  for (const id of workIds(st)) {
    const w = work.get(id), o = old.get(id), d = dev.get(id);
    if (eq(w, o)) { merged.set(id, d); if (!eq(d, o)) took.push(id); }
    else if (eq(d, o)) merged.set(id, w);
    else { merged.set(id, w); conflicts.push(id); }
  }
  const devCrc = st.devCrc, devRaw = st.devRaw, info = st.info, bad = st.bad;
  st.setObjects(merged);
  Object.assign(st, { base: dev, devCrc, devRaw, info, bad, source: "device" });
  return { conflicts, took };
}
// the person takes the FM-1's version of these objects
export function takeDevice(st, ids) {
  const cur = new Map(workIds(st).map((id) => [id, ids.includes(id) ? st.base.get(id) : st.objectBytes(id)]));
  const keep = { base: st.base, devCrc: st.devCrc, devRaw: st.devRaw, info: st.info, bad: st.bad, source: st.source };
  st.setObjects(cur);
  Object.assign(st, keep);
}
