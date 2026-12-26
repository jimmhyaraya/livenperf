// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// Example samples (Jim 2026-12-11): the factory recordings left the firmware; the build writes each set as an exact
// slot image (docs/samples/examples/<id>.bin: smp_user_hdr_t, data at +512, CRC in the header, checked by the unit
// at SMP_END) and index.json [{id, name, bytes, zones, sha256, boards: ["fm1","smk"], slots: [0,1,..]}].
// The factory presets find a set by its name (PIANO, BASS...), so the image is written unchanged.
// Rules: only into an empty slot; a set already on the unit is not written again; nothing is replaced here
// (the person frees a slot in Library first). Used by the editor's Library and by the web installer.

import { CMD, req, parse, smpWrite } from "./proto.js?v=f7d56fa0";

export const DEFAULT_ON = ["PIANO", "BREAK"];          // (PO: PIANO, the set Jim's 16 songs use; 2.7: BREAK, the loop SLICE plays: ticked, first)

export const boardKey = (board) => (board === 1 ? "smk" : "fm1");

// the sets this unit can take, PIANO first, then the index's order
// (Core's index: "slots" per board as USR numbers, {fm1: [1,2,3], smk: [1, 2]}; here as slot indexes 0.. for this board)
export function forBoard(index, board) {
  const key = boardKey(board);
  const list = (Array.isArray(index) ? index : (index && index.sets) || []).filter((x) => !x.boards || x.boards.includes(key))
    .map((x) => (x.slots && !Array.isArray(x.slots) ? { ...x, slots: Array.isArray(x.slots[key]) ? x.slots[key].map((n) => n - 1) : undefined } : x));
  return list.sort((a, b) => (DEFAULT_ON.includes(b.name) ? 1 : 0) - (DEFAULT_ON.includes(a.name) ? 1 : 0));
}

// slots: [{k, name|null, cap (bytes the slot holds)}]; want: the ids ticked.
// -> [{x, k|null, why: "ok"|"there"|"noSlot"}]: each set to the first empty slot it fits, USR1 first (Core 2026-12-11: the FM-1's
// USR3 is kept for last), never one that holds something
export function plan(sets, slots, want) {
  const free = slots.filter((s) => !s.name).map((s) => ({ ...s }));
  const out = [];
  const picked = sets.filter((x) => want.has(x.id)).sort((a, b) => b.bytes - a.bytes);   // (big ones first: they fit fewer slots)
  for (const x of picked) {
    const there = slots.find((s) => s.name === x.name);
    if (there) { out.push({ x, k: there.k, why: "there" }); continue; }
    const fit = free.filter((s) => (!x.slots || x.slots.includes(s.k)) && x.bytes <= s.cap).sort((a, b) => a.k - b.k)[0];   // (Core: USR1 first; USR3 left for last)
    if (!fit) { out.push({ x, k: null, why: "noSlot" }); continue; }
    free.splice(free.indexOf(fit), 1);
    out.push({ x, k: fit.k, why: "ok" });
  }
  return sets.map((x) => out.find((o) => o.x === x)).filter(Boolean);
}

async function sha256(u8) {
  const h = new Uint8Array(await crypto.subtle.digest("SHA-256", u8));
  return [...h].map((b) => b.toString(16).padStart(2, "0")).join("");
}

// the image, checked against the index (length, SHA-256, the header's magic and name)
export async function fetchSet(base, x, f = globalThis.fetch.bind(globalThis)) {
  const r = await f(`${base}${encodeURIComponent(x.id)}.bin`, { cache: "no-cache" });
  if (!r.ok) throw new Error(`${x.id}.bin: HTTP ${r.status}`);
  const d = new Uint8Array(await r.arrayBuffer());
  if (x.bytes && d.length !== x.bytes) throw new Error(`${x.id}.bin: ${d.length} B, expected ${x.bytes}`);
  if (x.sha256 && (await sha256(d)) !== String(x.sha256).toLowerCase()) throw new Error(`${x.id}.bin: SHA-256 differs`);
  const v = new DataView(d.buffer, d.byteOffset, d.byteLength);
  const name = String.fromCharCode(...d.subarray(8, 16)).replace(/\0+$/, "");
  if (d.length < 512 || v.getUint32(0, true) !== 0x504d5346 || name !== x.name) throw new Error(`${x.id}.bin: not a sample slot of ${x.name}`);
  return d;
}

export async function fetchIndex(base, f = globalThis.fetch.bind(globalThis)) {
  const r = await f(`${base}index.json`, { cache: "no-cache" });
  if (!r.ok) throw new Error(`index.json: HTTP ${r.status}`);
  return r.json();
}

// the unit's sample slots by SMP_INFO: [{k, name|null, cap (bytes)}], only the slots it has. Before the capacity
// bytes (Core 2026-12-11) the model says: FM-1 USR1-3 (USR3 76 KiB), SMK USR1
const OLD_CAPS = { fm1: [80, 80, 76], smk: [80] };
export async function readSlots(rq, board) {
  const i = parse[CMD.SMP_INFO](await rq(req.smpInfo(), { timeout: 1500, retries: 2 }));
  const caps = i.cap || OLD_CAPS[boardKey(board)];
  return i.slots.filter((s) => caps[s.k] > 0).map((s) => ({ k: s.k, name: s.nz ? s.name || `USR${s.k + 1}` : null, cap: caps[s.k] * 1024 }));
}

// write the ticked sets into the free slots, then read the slots again: [{x, k, why: "ok"|"there"|"noSlot"|"failed", err}]
// progress(fraction); stops at the first refusal (playing, SHOW: the same answer for every slot)
export async function installSets(rq, board, base, sets, want, progress = () => {}, f) {
  const p = plan(sets, await readSlots(rq, board), want);
  const todo = p.filter((q) => q.why === "ok");
  const total = todo.reduce((n, q) => n + q.x.bytes, 0) || 1;
  let done = 0;
  for (const [i, q] of todo.entries()) {
    try {
      const img = await fetchSet(base, q.x, f).catch((e) => { throw Object.assign(e, { file: true }); });
      await smpWrite(rq, q.k, img, (n) => { done += n; progress(done / total); });
      done += 512; progress(done / total);
    } catch (e) {
      q.why = "failed"; q.err = e;
      for (const r of todo.slice(i + 1)) { r.why = "failed"; r.err = Object.assign(new Error("stopped before"), { skipped: true }); }
      break;
    }
  }
  const after = await readSlots(rq, board);
  for (const q of todo) if (q.why === "ok" && !(after.find((s) => s.k === q.k) || {}).name) { q.why = "failed"; q.err = q.err || new Error("not shown after writing"); }
  for (const q of todo) if (q.why === "ok" && after.find((s) => s.k === q.k).name !== q.x.name) { q.why = "failed"; q.err = new Error("another name after writing"); }
  return p;
}
