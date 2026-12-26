// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor: the full backup (file version 2). Everything the FM-1 lists in BK_LIST that is the person's,
// read into one file; restored by groups the person picks. The objects (web/EDITOR_PROTOCOL.md v6 + contract v1):
//   1 the settings (persist_t: the panel calibration, colours, lights...)   10 the MIDI part (MIDI LEARN, channels)
//   11 your theme                       (2..5 SLOOP's projects A..D: left out since 2026-12-10)
//   6, 7 the user preset banks          8 the FM6 patch bank           9 the SYN drum kits
//   32..34 the sample slots USR1..3     40 the setlist                 41..49 the song banks (1.4: 41..47, 4 songs of 784 B:
//   a file of either layout is written in the unit's, song k as song k; format.js convertSongs)
//   51 the pattern and groove bank (0.9: 24 patterns of 80 B, 8 grooves; 0 B while there is none: then not written back)
//   52..61 (1.0) the USER banks: 24 x 160 B (52..57 FM-1, 52..61 SMK-37); 6 / 7 then empty and refused (soundfile.js UP2);
//   1.4: 42 x 90 B (UP3, 3784 B): a file of either layout is written in the unit's, slot k as slot k
//   50 the LIBRARY favourites (16 x u16 LE: 0xFFFF none, a factory bank, 0x8000 | a USER slot; Developer 87def75)
//   99 (2.5) the banks' drum tunings and 100 the user drum kits (kits.js), with the songs. The order matters: 100 before the banks;
//   99 after them all (every write of the settings frees the rows no stored bank names) and before anything else of the settings
// Not in it: 0 (the working project: the FM-1 builds it from the song it loads) and 35 (USR4's flash holds the songs).
import { LNP, SONG5, encodeSetobj, decodeSetobj, keepUnitMaps, SONG_LAY, isSongId, songLayOf, convertSongs, checkSongLens } from "./format.js?v=7f93f81f";
import { readInfo, bkList, bkRead, bkWrite, bkWriteSet, setLeftOut, smpWrite, crc32, DeviceError, SMP } from "./proto.js?v=7f93f81f";
import { UP2, UP3, isUserBank2, userLayout, decodeUpBank, encodeUpBank, encodeUpBank3, anyUserBank, userBanksFor, uLabel, czRecords, putCzRecords, czPlace, czRef, withoutNewer, withoutVint, newerLost, usersGone, userNow } from "./soundfile.js?v=7f93f81f";
import { parseDump } from "./sound.js?v=7f93f81f";
import { KITS, TUNES, kitSlots, kitLabel, carryDrums, isUserKit, tuneRows, tuningAt } from "./kits.js?v=7f93f81f";

// does the file's (or move's) songs need a newer unit than songVer? (v4: 1.4.1's, v5: 2.0's; older songs go to any)
export const songsNewer = (m, songVer) => { const F = songLayOf(m); return F.v >= 4 && (songVer || 0) < F.v; };
// this unit's song layout: from its BK_LIST (3,836 B is v4 or v5: INFO's song_ver when the caller has it, else the first
// song there says; a unit whose songs are all empty is taken for the newest the editor knows of v4 / v5 by songVer)
export async function unitSongLay(rq, songVer) {
  if (songVer == null) { try { songVer = ((await readInfo(rq)) || {}).songVer || 0; } catch (e) { songVer = 0; } }   // (INFO says; a unit that does not answer: by its songs)
  const items = (await bkList(rq)).filter((it) => isSongId(it.id));
  const objs = new Map(items.map((it) => [it.id, { length: it.len }]));
  if (songVer >= 4) return songLayOf(objs, SONG_LAY[songVer >= 5 ? 5 : 4]);
  const big = items.find((it) => it.len === SONG_LAY[4].bank);
  if (big) { const d = await bkRead(rq, big); return songLayOf(new Map([[big.id, d]])); }
  return songLayOf(objs);
}

export const FORMAT = "livenperf-backup", VERSION = 2;
const SONGS = Array.from({ length: LNP.BANKS }, (_, b) => LNP.OBJ_SONG0 + b);   // (41..49: S01-S27; App Developer)
// in the order they are written back: sounds before the songs that use them, the songs' banks before the setlist,
// the theme before the settings (the settings say whether it is shown: editor.c ed_bk_commit), the samples last (the slowest)
export const GROUPS = [
  { key: "gSongs", ids: [KITS.OBJ, 51, ...SONGS, TUNES.OBJ, LNP.OBJ_SETLIST], on: true },   // (51 before the songs whose pref[] names its patterns)
  { key: "gSounds", ids: [6, 7, ...Array.from({ length: UP2.MAXB }, (_, b) => UP2.OBJ0 + b), 8, 9, 50], on: true },   // (50: the LIBRARY favourites, after the presets they name)
  { key: "gSamples", ids: [32, 33, 34], on: true },
  { key: "gGlobal", ids: [11, 10, 1, 96, 97, 98], on: false },   // (97: 2.0 VELO curves; 98: 2.3 GLO = CLICK, TUNE, DUCK (Core; only a 2.3 unit lists it); 96: 1.4.1 NAMES, SONGS / BANKS)        // (the panel's calibration is this FM-1's: off by default)
];
// (Jim 2026-12-10, for 1.0: SLOOP's projects A-D, objects 2-5, are neither backed up nor restored: 1.0 drops them and
// may give their flash to more USER sounds. An older backup that has them still opens; 2-5 are left out, never written)
export const ORDER = ["gSounds", "gSongs", "gGlobal", "gSamples"];
export const IDS = GROUPS.flatMap((g) => g.ids);
const isSample = (id) => id >= 32 && id < 32 + SMP.SLOTS;
const b64 = (d) => { let s = ""; for (let i = 0; i < d.length; i += 4096) s += String.fromCharCode.apply(null, d.subarray(i, i + 4096)); return btoa(s); };

// everything from the device -> the file (once more from the LIST if the device changed while it was read)
export async function capture(rq, info, progress = () => {}) {
  for (let pass = 0; ; pass++) {
    try {
      const items = (await bkList(rq)).filter((it) => IDS.includes(it.id));
      const total = items.reduce((s, it) => s + it.len, 0) || 1;
      let done = 0;
      const objects = [];
      for (const it of items) {
        const d = it.len ? await bkRead(rq, it, (n) => progress((done += n) / total)) : new Uint8Array(0);
        objects.push({ id: it.id, len: d.length, crc: crc32(d), data: b64(d) });
      }
      return { format: info && info.songVer >= 5 ? FORMAT + "-v5" : FORMAT, version: VERSION, kind: "full", firmware: info ? info.version : null,
        songVer: info ? info.songVer : null, setVer: info ? info.setVer : null, date: new Date().toISOString(), objects };
    } catch (e) { if (e.key !== "stale" || pass) throw e; }
  }
}

// a file -> Map id -> bytes (every object checked against its length and CRC; ids this editor does not know: left out)
export function objectsOf(f) {
  // (2.0: a VIBE backup holding 2.0 songs says "livenperf-backup-v5", so a VIBE 0.2 refuses all of it)
  if (!f || (f.format !== FORMAT && f.format !== FORMAT + "-v5") || !(f.version >= 1) || !Array.isArray(f.objects)) throw new Error("badFile");
  const m = new Map();
  for (const o of f.objects) {
    if (!IDS.includes(o.id)) continue;
    const d = Uint8Array.from(atob(o.data || ""), (c) => c.charCodeAt(0));
    if (d.length !== o.len || crc32(d) !== o.crc >>> 0) throw new Error("badFile");
    m.set(o.id, d);
  }
  return m;
}
// a song bank's v5 records that play: [record (a view), its drums {name, kit, row, sig}]
function drumRefs(d, id) {
  const L = SONG_LAY[5], out = [];
  if (!isSongId(id) || !d || d.length !== L.bank) return out;
  for (let o = 0; o + L.size <= d.length; o += L.size) {
    const r = d.subarray(o, o + L.size);
    if (r[0] === LNP.USED && r[1] === 5) out.push([r, { name: String.fromCharCode(...r.subarray(12, 24)).replace(/\0.*$/s, ""), kit: r[SONG5.dkit], row: r[TUNES.ROW], sig: r[TUNES.SIG] }]);
  }
  return out;
}
// (2.4) a song bank with a song whose drums are tuned (its row + 1 in the unit's table: object 99, from 2.5 on). Without the
// table, on another unit or once the row was given to another bank, its drums play untuned
export const tunedBank = (d, id) => {
  return drumRefs(d, id).some(([, f]) => f.row);
};
// what a file holds, per group: {key, ids present, bytes}
export function summary(m) {
  return GROUPS.map((g) => {
    const ids = g.ids.filter((id) => m.has(id));
    // (2.3) a backup that holds object 98 was made on a unit that keeps its panel calibration when the settings come back (Core: the
    // PUT of 1 leaves it): the settings are ticked by default; an older backup (no 98) stays unticked, as the calibration is the unit's
    return { key: g.key, on: g.key === "gGlobal" ? m.has(98) : g.on, ids, bytes: ids.reduce((s, id) => s + m.get(id).length, 0),
      used: ids.filter((id) => m.get(id).length).length };
  });
}

// (2.5) this unit's own user kits that a file or move replaces (its object 100, whole), as "K3 909MIX"; [] on an older unit
export async function kitsReplaced(rq, m) {
  if (!m.has(KITS.OBJ)) return [];
  const it = (await bkList(rq)).find((x) => x.id === KITS.OBJ);
  if (!it || !it.len) return [];
  const mine = kitSlots(await bkRead(rq, it)), theirs = kitSlots(m.get(KITS.OBJ));
  return mine.map((k, i) => (k && !theirs.some((x) => x && x.every((b, j) => b === k[j])) ? kitLabel(i, k) : null)).filter(Boolean);
}
// the drums of the songs about to be written, for this unit: before 2.5 it has no user kits (the songs on one go with the kit it was
// copied from) and takes no tunings; from 2.5 on, the songs whose user kit nobody has are told
async function drumsFor(rq, want, drums) {
  const banks = SONGS.filter((id) => want.has(id));
  if (!banks.length) { want.delete(KITS.OBJ); want.delete(TUNES.OBJ); return false; }
  const items = await bkList(rq), on = (id) => items.find((it) => it.id === id);
  let refs = banks.flatMap((id) => drumRefs(want.get(id), id));
  const table = want.has(TUNES.OBJ) && want.get(TUNES.OBJ).length ? tuneRows(want.get(TUNES.OBJ)) : null, rests = (f) => { const x = table && tuningAt(f, table); return !!x && x.rest; };
  const tuned = refs.some(([, f]) => f.row && !rests(f)), src = want.has(KITS.OBJ) ? kitSlots(want.get(KITS.OBJ)) : null;
  if (!on(KITS.OBJ)) {
    if (refs.some(([, f]) => isUserKit(f.kit))) {
      for (const id of banks) want.set(id, Uint8Array.from(want.get(id)));   // (copies: the file's own stay as they are)
      refs = banks.flatMap((id) => drumRefs(want.get(id), id)).filter(([, f]) => isUserKit(f.kit));
      drums.kitsDown = carryDrums(refs.map(([, f]) => f), { kits: src, rows: null }, { kits: null, rows: null }).down;
      for (const [r, f] of refs) { r[SONG5.dkit] = f.kit; r[TUNES.ROW] = f.row; r[TUNES.SIG] = f.sig; }
    }
    drums.kitsGone = src ? src.filter(Boolean).length : 0;
    want.delete(KITS.OBJ);
  } else if (refs.some(([, f]) => isUserKit(f.kit))) {
    const it = on(KITS.OBJ), have = src || kitSlots(it.len ? await bkRead(rq, it) : null);
    drums.kitsEmpty = refs.filter(([, f]) => isUserKit(f.kit) && !have[f.kit - KITS.K0]).map(([, f]) => f.name);
  }
  if (!on(TUNES.OBJ) || (want.has(TUNES.OBJ) && !want.get(TUNES.OBJ).length)) want.delete(TUNES.OBJ);
  return tuned;
}

// write the picked groups back. -> {written: [ids], skipped: [{id, why}], failed: [{id, why}]}
// (2.5) and what became of the drums: kitsDown (songs moved to the kit their user kit was copied from), kitsGone (how many user kits
// this unit cannot hold), kitsEmpty (songs on a user kit nobody has), untuned (a tuned song went without its table)
// Playing / SHOW stop it all (nothing else would be taken); an object the firmware refuses (rc 2) or does not know
// (rc 5 / 1 at its begin) is reported and the rest goes on, except the setlist after a song bank that failed
// (a set that points to songs not written).
// opt.slots: the sample slots this unit has (the SMK-37: 1; Jim 2026-12-10, an FM-1 backup on an Elite stopped at USR2):
// a slot it lacks is skipped ("noSlot"), never sent. A sample the unit does not answer for is reported and the rest goes on.
// (Core, 1.4.2) the settings of an FM-1 on 1.4.2 or later: its panel says "PAN6" (SELECT / PRESETS swapped), which a 1.4.1
// FM-1 refuses whole (rc 2); not a failure: "settingsNewer" (update the unit first). The other way round the unit converts it
const panelNewer = (d) => d && d.length >= 20 && (d[16] | (d[17] << 8) | (d[18] << 16) | (d[19] << 24)) >>> 0 === 0x50414e36;
export async function restore(rq, m, keys, progress = () => {}, opt = {}) {
  let want = new Map(m);
  const newer = [], drums = { kitsDown: [], kitsEmpty: [], kitsGone: 0 };
  let tuned = false;
  // (1.4) the songs in this unit's layout (opt.songLay, else by its BK_LIST: 7 banks of 3,136 B, or 9 of 3,840)
  let SL = SONG_LAY[2];
  if (keys.includes("gSongs") && [...want.keys()].some(isSongId)) {
    try { checkSongLens(want); } catch (e) {                 // (a bank of a length no layout has: not written, the rest goes on; never read as the oldest layout)
      for (const id of [...want.keys()]) if (isSongId(id) || id === LNP.OBJ_SETLIST) { want.delete(id); newer.push({ id, why: "badSongs" }); }
    }
    SL = opt.songLay || await unitSongLay(rq, opt.songVer);
    // (1.4.1, 2.0) songs as references (v4) or with their drums (v5) go to no older unit (their sounds are only named
    // there): the songs and the setlist that orders them are left out, the rest goes on ("songsNewer": update the unit
    // first). A v4 file onto a v5 unit is converted (below); a v5 file onto a 1.4.x unit is refused here
    if (songsNewer(want, SL.v)) {
      for (const id of [...want.keys()]) if (isSongId(id) || id === LNP.OBJ_SETLIST) { want.delete(id); newer.push({ id, why: "songsNewer" }); }
    }
    want = convertSongs(want, SL);
    for (const id of SONGS) if (id - LNP.OBJ_SONG0 >= SL.banks) want.delete(id);
  }
  if (keys.includes("gSongs")) tuned = await drumsFor(rq, want, drums);
  // a bank or a setlist the unit never wrote is listed empty, but the firmware takes no empty one: written as the
  // FM-1 reads an empty one (songs unused; the default set)
  for (const id of SONGS) if (want.has(id) && !want.get(id).length) want.set(id, new Uint8Array(SL.bank));
  if (want.has(LNP.OBJ_SETLIST) && !want.get(LNP.OBJ_SETLIST).length) want.set(LNP.OBJ_SETLIST, encodeSetobj(decodeSetobj(null)));
  if (keys.includes("gGlobal") && want.has(98)) {      // (2.3: a 2.2 unit refuses 98 (rc 1): sent only to a unit whose BK_LIST names it)
    let has98 = false;
    try { has98 = (await bkList(rq)).some((it) => it.id === 98); } catch (e) { has98 = false; }
    if (!has98) { want.delete(98); newer.push({ id: 98, why: "notHere" }); }
  }
  if (keys.includes("gGlobal")) {
    // (BK_LIST leaves out 10 while the MIDI part is the default and 11 while there is no theme (editor.c ed_bk_obj): a
    // backup without them had those; the default as project.c midi_part_fill writes MIDI_SET_DEF: 16 empty LEARN
    // entries, CH 1 2 3, drums 10, BEND 2)
    if (!want.has(10)) { const d = new Uint8Array(40); d.set([1, 2, 3, 10, 2], 32); want.set(10, d); }
    if (!want.has(11)) want.set(11, new Uint8Array(0));
  }
  if (want.has(51) && !want.get(51).length) want.delete(51);   // (no bank in the backup: the unit's stays)
  const out = { written: [], skipped: [...newer], failed: [], usersNewer: [], usersOld: [], vintLeft: [], ...drums };
  if (keys.includes("gSounds")) await usersFor(rq, want, out, opt);
  const ids = ORDER.filter((k) => keys.includes(k)).flatMap((k) => GROUPS.find((g) => g.key === k).ids).filter((id) => want.has(id));
  if (out.czFirst !== undefined && ids.includes(out.czFirst)) { ids.splice(ids.indexOf(out.czFirst), 1); ids.unshift(out.czFirst); }
  const total = ids.reduce((s, id) => s + Math.max(0, want.get(id).length - (isSample(id) ? SMP.DATA_OFF : 0)), 0) || 1;
  let done = 0;
  for (const id of ids) {
    const d = want.get(id);
    if (id === LNP.OBJ_SETLIST && out.failed.some((f) => SONGS.includes(f.id))) { out.skipped.push({ id, why: "songsFailed" }); continue; }
    if (isSample(id) && id - 32 >= (opt.slots ?? SMP.SLOTS)) { out.skipped.push({ id, why: "noSlot" }); continue; }
    try {
      if (isSample(id)) await smpWrite(rq, id - 32, d, (n) => progress((done += n) / total));
      else if (id === LNP.OBJ_SETLIST) out.setTrimmed = setLeftOut(d, await bkWriteSet(rq, d, (n) => progress((done += n) / total)));
      else if (isUserBank2(id)) await userWrite(rq, id, d, (n) => progress((done += n) / total), out);
      else await bkWrite(rq, id, d, (n) => progress((done += n) / total));
      out.written.push(id);
    } catch (e) {
      if (isSample(id) && !(e instanceof DeviceError) && /no answer/.test(e.message)) { out.failed.push({ id, why: "noAnswer" }); continue; }
      if (e.key === "playing" || e.key === "showMode" || e.key === "busyNow" || !(e instanceof DeviceError)) { e.result = out; e.at = id; throw e; }
      if (e.key === "objectUnknown") out.skipped.push({ id, why: "notHere" });
      else if (e.key === "invalid" && id === 1 && panelNewer(d)) out.skipped.push({ id, why: "settingsNewer" });
      else out.failed.push({ id, why: e.key === "invalid" ? "refused" : "write" });
    }
  }
  out.untuned = tuned && !out.written.includes(TUNES.OBJ);
  return out;
}

// a USER bank as it is; refused with presets of a newer firmware in it: without them, and which ones (out.usersNewer)
async function userWrite(rq, id, d, progress, out) {
  const v = withoutVint(d, id - UP3.OBJ0); if (v.left.length && !(await readInfo(rq)).vint) { d = v.b; out.vintLeft.push(...v.left); }   // (only a file with VINTAGE asks the unit)
  const left = async (x) => { await bkWrite(rq, id, x.b); out.usersNewer.push(...x.left); };
  if (newerLost(d, 0) && newerLost(d, (await readInfo(rq)).nengines)) return left(withoutNewer(d, id - UP3.OBJ0));
  try { await bkWrite(rq, id, d, progress); } catch (e) {
    const x = e.key === "invalid" && d.length === UP3.BANK ? withoutNewer(d, id - UP3.OBJ0, await readInfo(rq)) : null; if (!x || !x.left.length) throw e;
    await left(x);
  }
}

// USER on the unit this goes to (Core 2684590). 1.0 (banks 52..): an older file's 6 / 7 brought over, slot k staying k, over
// what the unit has (its USER 33.. stay; a bank the file has empty empties its 16 slots, as restoring it did on 0.9);
// 6 / 7 never sent (refused); a bank listed empty written as 24 empty records (the firmware takes 3840 B only); a bank this
// unit lacks (an SMK-37's 58..61 on an FM-1) skipped. 0.9 (Core, same commit): a 1.0 file's banks 52/53 brought back to 6/7
// (U01-U32, ver 1, no pattern); a bank holding U33.. said ("noSlot"); a 1.0 file with no USER sound leaves 0.9's USER as it is
// (its 6/7 are empty: never sent).
async function usersFor(rq, want, out, opt = {}) {
  const has = (id) => want.has(id) && want.get(id).length;
  if (![6, 7].some((id) => want.has(id)) && ![...want.keys()].some(isUserBank2)) return;
  const items = await bkList(rq);
  let lay = userLayout(items, null, !!opt.cz);
  if (lay.v === 1) {                                           // (a 0.9 unit: banks 6 / 7, 32 slots)
    const v2 = [...want.keys()].filter(isUserBank2).sort((a, b) => a - b);
    if (!v2.length) return;
    const r32 = new Array(32).fill(null);                      // (slot k of a newer file: its bank and record, by its layout)
    const fper = v2.map((id) => anyUserBank(want.get(id)).per).find(Boolean) || UP2.NSLOT, said = new Set();
    for (const [k, r] of fileUsers(want, v2)) { if (r.newer) out.usersNewer.push(`${uLabel(k)} ${r.name}`); else if (k < 32) r32[k] = { ...r, seq: null }; else { const id = UP2.OBJ0 + Math.floor(k / fper); if (!said.has(id)) { said.add(id); out.skipped.push({ id, why: "noSlot" }); } } }
    for (const id of v2) want.delete(id);
    want.delete(6); want.delete(7);
    if (r32.some(Boolean)) { want.set(6, encodeUpBank(r32.slice(0, 16), null)); want.set(7, encodeUpBank(r32.slice(16), null)); }
    return;
  }
  // (1.0..1.4 units) the file's USER by slot, in whichever layout it was saved (0.9's 6 / 7, 1.0's 24 x 160, 1.4's 42 x 90),
  // written in this unit's: slot k stays k (songs and favourites keep pointing at the same sound)
  const fileIds = [...want.keys()].filter(isUserBank2).sort((a, b) => a - b), want0 = new Map(fileIds.map((id) => [id, want.get(id)]));
  let recs;
  if (fileIds.some(has)) recs = fileUsers(want, fileIds, true);
  else if ([6, 7].some(has)) {                                 // (a 0.9 file: its 32 over what the unit has now)
    recs = [];
    for (const id of lay.ids) { const it = items.find((x) => x.id === id); recs.push(...anyUserBank(it && it.len ? await bkRead(rq, it) : null).recs.concat(new Array(lay.per).fill(null)).slice(0, lay.per)); }
    for (const [b, id] of [[0, 6], [1, 7]]) if (want.has(id)) decodeUpBank(want.get(id)).forEach((r, k) => { recs[b * 16 + k] = r; });
    recs.length = Math.ceil(32 / lay.per) * lay.per;           // (only the banks that hold U01..U32)
  }
  want.delete(6); want.delete(7);
  for (const id of fileIds) want.delete(id);
  if (!recs) return;
  if (lay.unsure) lay = await userLayoutOf(rq, items, !!opt.cz);
  let cz = null;
  if (lay.czId !== undefined) {                                // (2.7) J-CZ1's envelopes go with their sounds
    const from = czRecords(fileIds.map((id) => want0.get(id))), end = lay.ids.length * lay.per;
    const mine = [];
    for (const id of lay.ids) { const it = items.find((x) => x.id === id); mine.push(it && it.len ? await bkRead(rq, it) : new Uint8Array(0)); }
    const busy = new Set();                                    // (places that stay as they are: parts playing, sounds not written over, old sounds)
    for (let t = 0; t < 4; t++) try { const d = parseDump(await rq([29, [t]], { timeout: 800, retries: 1 })); const k = czRef({ engine: d.engine, p: d.p }); if (k >= 0) busy.add(k); } catch (_) {}
    mine.forEach((b, i) => { if (i * lay.per >= recs.length) anyUserBank(b).recs.forEach((r, j) => { if (i === lay.ids.length - 1) { if (r) busy.add(j); return; } const k = czRef(r); if (k >= 0) busy.add(k); }); });
    for (let k = lay.slots; k < end; k++) if (recs[k]) busy.add(k - lay.slots);
    // (and, while there is room, the places of the sounds about to be replaced: a cut half way leaves no sound with another's envelopes)
    const all = new Set(busy), unit = czRecords([mine[mine.length - 1]]);
    mine.forEach((b) => { for (const r of anyUserBank(b).recs) { const k = czRef(r); if (k >= 0) all.add(k); } });
    let placed = czPlace(recs.slice(0, lay.slots), from, unit, all);
    if (placed.full.length) placed = czPlace(recs.slice(0, lay.slots), from, unit, busy);
    if (placed.full.length) { const e = new Error("czFull"); e.key = "czFull"; e.n = placed.full.length; throw e; }
    placed.recs.forEach((r, k) => { recs[k] = r; });
    cz = { store: placed.store, unit: mine[mine.length - 1] };
  }
  const { m, over, old } = userBanksFor(lay, recs), fper = fileIds.map((id) => anyUserBank(want0.get(id)).per).find(Boolean) || lay.per;
  const said = new Set();
  for (const k of over) { if (k < lay.slots) { out.usersNewer.push(`${uLabel(k)} ${recs[k].name}`); continue; } const id = UP2.OBJ0 + Math.floor(k / fper); if (!said.has(id)) { said.add(id); out.skipped.push({ id, why: "noSlot" }); } }
  for (const id of fileIds) if (!said.has(id) && !lay.ids.includes(id) && want0.get(id).length) { said.add(id); out.skipped.push({ id, why: "noSlot" }); }
  out.skipped.sort((a, b) => a.id - b.id);
  for (const k of old || []) out.usersOld.push(`${uLabel(k)} ${recs[k].name}`);
  for (const [id, d] of m) if (lay.ids.indexOf(id) * lay.per < recs.length) want.set(id, d);   // (banks past the file's slots: as the unit has them)
  if (cz && cz.store.size) out.czFirst = lay.czId;                // (the envelopes are written before the sounds that name them)
  if (cz && (cz.store.size || want.has(lay.czId))) want.set(lay.czId, putCzRecords(want.has(lay.czId) ? want.get(lay.czId) : cz.unit, cz.store));
}
// a file's USER banks -> [slot, record] (full: an array by slot, empty banks as empty slots)
function fileUsers(want, ids, full = false) {
  const per = ids.map((id) => anyUserBank(want.get(id)).per).find(Boolean) || UP2.NSLOT;
  const recs = [];
  for (const id of ids) { const r = anyUserBank(want.get(id)).recs; for (let i = 0; i < per; i++) recs[(id - UP2.OBJ0) * per + i] = r[i] || null; }
  for (let k = 0; k < recs.length; k++) if (recs[k] === undefined) recs[k] = null;
  return full ? recs : recs.map((r, k) => [k, r]).filter(([, r]) => r);
}
// (1.4) this unit's USER layout; when every bank is empty (lengths say nothing) an empty 1.4 bank is written to the first:
// taken, it is 1.4's; refused (rc 2), 1.0..1.3's. Only before a write (the bank was empty: nothing lost)
// (2.7) a file's or move's USER sounds this unit would play as a plain one (its engine retired, soundfile.js userNow) and does not
// have as they are: [{slot, name, engine}], for the question before writing. The unit's own USER is read only when there are some
export async function usersGoneIn(rq, m, info) {
  const v2 = [...m.keys()].filter(isUserBank2).sort((a, b) => a - b), has = (id) => m.has(id) && m.get(id).length;
  const recs = v2.some(has) ? fileUsers(m, v2) : [6, 7].flatMap((id, b) => (has(id) ? decodeUpBank(m.get(id)).map((r, k) => [b * 16 + k, r]) : []));
  if (!recs.some(([, r]) => r && !r.newer && userNow(info, r.engine))) return [];
  const items = await bkList(rq), lay = userLayout(items), mine = [];
  for (const id of lay.ids) { const it = items.find((x) => x.id === id); if (it && it.len) mine.push(...anyUserBank(await bkRead(rq, it)).recs); }
  return usersGone(info, recs.filter(([k]) => k < lay.slots), mine);
}
// does the unit have nothing of what the file (objectsOf) holds of the person's? By its USER sounds; without any, by its banks and setlist
export async function noneLeft(rq, m) {
  const items = await bkList(rq), read = async (id) => { const it = items.find((x) => x.id === id); return it && it.len ? await bkRead(rq, it) : new Uint8Array(0); }, v2 = [...m.keys()].filter(isUserBank2).sort((a, b) => a - b), one = (r) => JSON.stringify([r.name, r.engine, [...(r.p || [])]]);
  const recs = fileUsers(m, v2).map(([, r]) => one(r));
  if (recs.length) { const mine = new Set(); for (const id of userLayout(items).ids) { const b = await read(id); if (b.length) for (const r of anyUserBank(b).recs) if (r) mine.add(one(r)); } return !recs.some((r) => mine.has(r)); }
  const ids = [...m.keys()].filter((id) => (isSongId(id) || id === LNP.OBJ_SETLIST) && m.get(id).length); if (!ids.length) return false;
  for (const id of ids) if (String(await read(id)) === String(m.get(id))) return false;
  return true;
}
// USER slots a file or move would bring that this unit has no room for (1-based, as "U601"): so the question can list them BEFORE writing
export async function userOver(rq, m) {
  const ids = [...m.keys()].filter(isUserBank2).sort((a, b) => a - b);
  if (!ids.length) return [];
  const lay = userLayout(await bkList(rq));
  if (lay.v === 1 || lay.unsure || !lay.slots) return [];
  const out = [];
  fileUsers(m, ids, true).forEach((r, k) => { if (r && k >= lay.slots) out.push(k + 1); });
  return out;
}
export async function userLayoutOf(rq, items, cz = false) {
  const lay = userLayout(items, null, cz);
  if (!lay.unsure) return lay;
  try { await bkWrite(rq, UP3.OBJ0, encodeUpBank3([])); return userLayout(items, true, cz); }
  catch (e) { if (e.key !== "write" && e.key !== "invalid") throw e; return userLayout(items, false); }
}

// "Move to another unit" (Jim 2026-12-08: set it up on the FM-1, play it on the SMK-37): what another unit's capture
// becomes on this one. src: objectsOf(capture), dst40: this unit's setlist object (BK_GET 40; null: none), opt:
// {maps: take the source's pedal / remote maps and faders too, samples: copy the sample slots, slots: how many this
// unit has (SMK-37: 1), slotLen(k): a slot's bytes here}. -> {m: the objects for restore(), keys, dropped: [{id, why}]}
// Only songs, setlist, parts, grooves, the pattern bank, sounds and (picked) samples: never settings or SLOOP projects.
// What the source has empty is left as this unit has it (a sound bank, a sample slot), except the songs: the same set.
export const MOVE_KEYS = ["gSounds", "gSongs", "gSamples"];
export function moveObjects(src, dst40, opt = {}) {
  const m = new Map(), dropped = [];
  for (const [id, d] of src) {
    if (SONGS.includes(id)) { m.set(id, d); continue; }
    if (id === LNP.OBJ_SETLIST) {
      if (!d.length || opt.maps || !dst40 || !dst40.length) { m.set(id, d); continue; }
      m.set(id, encodeSetobj(keepUnitMaps(decodeSetobj(d), decodeSetobj(dst40))));
      continue;
    }
    if (isSample(id)) {
      const k = id - 32;
      if (!opt.samples || !d.length) continue;
      if (k >= (opt.slots ?? SMP.SLOTS)) { dropped.push({ id, why: "noSlot" }); continue; }
      if (opt.slotLen && d.length > opt.slotLen(k)) { dropped.push({ id, why: "tooLong" }); continue; }
      m.set(id, d); continue;
    }
    if (GROUPS.find((g) => g.key === "gSounds").ids.includes(id) || [51, TUNES.OBJ, KITS.OBJ].includes(id)) { if (d.length) m.set(id, d); }
  }
  return { m, keys: MOVE_KEYS.filter((k) => k !== "gSamples" || opt.samples), dropped };
}
