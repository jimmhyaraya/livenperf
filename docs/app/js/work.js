// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: the working copy survives everything (the app closed, the phone off, the cable out):
//   saved on the phone after every change, with the FM-1's bytes it was based on;
//   on the next connection, merged object by object (a song bank of 3 songs, or the setlist) with what the FM-1 has:
//     changed only in the app  -> the app's       changed only on the FM-1 -> the FM-1's
//     changed in both          -> the app's, and listed as a conflict for the person to decide
//   nothing is sent to the FM-1 without SEND.
import { LNP } from "#core/format.js";

export const WORK_IDS = [...Array.from({ length: LNP.BANKS }, (_, b) => LNP.OBJ_SONG0 + b), LNP.OBJ_SETLIST];
const eq = (a, b) => (!a || !a.length ? !b || !b.length : !!b && a.length === b.length && a.every((x, i) => x === b[i]));

export async function saveWork(kv, st) {
  if (!st.source) return;
  const work = {}, base = {};
  for (const id of WORK_IDS) { work[id] = st.objectBytes(id); base[id] = st.base.get(id) || null; }
  await kv.put("work", { source: st.source, work, base, date: Date.now(), info: st.info || null });
}
export async function loadWork(kv, st) {
  const w = await kv.get("work");
  if (!w) return false;
  st.setObjects(new Map(WORK_IDS.map((id) => [id, w.work[id]])));
  st.base = new Map(WORK_IDS.map((id) => [id, w.base[id] || null]));
  st.source = w.source; st.info = w.info;
  st.restored = true;
  return true;
}
// read the FM-1 and merge the saved working copy in. -> {conflicts: [ids], took: [ids from the FM-1]}
export async function readMerged(rq, st, progress) {
  const had = st.source && st.dirty;
  if (!had) { await st.read(rq, progress); return { conflicts: [], took: [] }; }
  const work = new Map(WORK_IDS.map((id) => [id, st.objectBytes(id)]));
  const old = new Map(st.base);
  await st.read(rq, progress);                         // st = the FM-1 now; its base = the FM-1 as the app writes it
  const dev = new Map(st.base), merged = new Map(), conflicts = [], took = [];
  for (const id of WORK_IDS) {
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
  const cur = new Map(WORK_IDS.map((id) => [id, ids.includes(id) ? st.base.get(id) : st.objectBytes(id)]));
  const keep = { base: st.base, devCrc: st.devCrc, devRaw: st.devRaw, info: st.info, bad: st.bad, source: st.source };
  st.setObjects(cur);
  Object.assign(st, keep);
}
