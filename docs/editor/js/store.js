// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor: the working copy. READ everything from the FM-1 -> edit -> SEND only what changed (banks first,
// the setlist last: contract v1 section 3). A file on the computer holds the same objects.
import { keepUnitMaps, LNP, PBANK, decodeBank, encodeBank, decodeSetobj, encodeSetobj, USER_SLOTS, SONG_LAY, songIds, isSongId, songLayOf, convertSongs, checkSongLens, encode5, SONG5 } from "./format.js?v=7d3c68cb";
import { userLayout } from "./soundfile.js?v=7d3c68cb";
import { KITS, TUNES, kitSlots, kitBytes, kitName, tuneRows, tuneBytes, tuningAt, tuningOf, carryDrums, kitBack } from "./kits.js?v=7d3c68cb";
import { readInfo, bkList, bkRead, bkWrite, bkWriteSet, setLeftOut, crc32, DeviceError } from "./proto.js?v=7d3c68cb";

const PATS = 51;                        // (0.9) the pattern bank: read and sent with the songs (before them) when the unit has it
// the objects of a layout's unit (1.4: songs in 41..47; before, 41..49)
const idsOf = (L) => [KITS.OBJ, PATS, ...songIds(L), TUNES.OBJ, LNP.OBJ_SETLIST];   // (2.5: the user drum kits first, the banks' tunings after them all: backup.js)
const ANY_IDS = idsOf(SONG_LAY[2]);     // (every id either layout may have)
const eq = (a, b) => a && b && a.length === b.length && a.every((x, i) => x === b[i]);

// what the editor shows of an object (its decoded fields), to tell a change the person could see from one they could not
// bit by bit: where mine differs from old (the person's change) mine, else theirs (the device's now); no old: theirs
function merge3(old, mine, theirs) {
  if (!theirs) return mine;
  if (!old || !mine || old.length !== theirs.length || mine.length !== theirs.length) return theirs;
  const out = Uint8Array.from(theirs);
  for (let i = 0; i < out.length; i++) { const m = old[i] ^ mine[i]; if (m) out[i] = (theirs[i] & ~m) | (mine[i] & m); }
  return out;
}
// the drums of the working songs as kits.js takes them, and back into the songs (byte 199 / 200 of their v5 record)
const drumsOf = (songs) => songs.filter((s) => s && s.used && s.v5).map((s) => ({ s, name: s.name, kit: s.v5.dkit, row: s.rec5 ? s.rec5[TUNES.ROW] : 0, sig: s.rec5 ? s.rec5[TUNES.SIG] : 0 }));
function drumsBack(refs) {
  for (const f of refs) {
    f.s.v5.dkit = f.kit;
    if (f.s.rec5 && (f.s.rec5[TUNES.ROW] !== f.row || f.s.rec5[TUNES.SIG] !== f.sig)) { f.s.rec5 = Uint8Array.from(f.s.rec5); f.s.rec5[TUNES.ROW] = f.row; f.s.rec5[TUNES.SIG] = f.sig; }
  }
}
function shown(id, d, L) {
  const strip = (o) => JSON.stringify(o, (k, v) => (k === "raw" || k === "len" || k === "rsv" ? undefined : v));
  if (id === PATS || id === KITS.OBJ) return d ? d.join(",") : "";
  return id === LNP.OBJ_SETLIST ? strip(decodeSetobj(d)) : strip(decodeBank(d, id - LNP.OBJ_SONG0, L));
}
// a v4 song shown as v5: its part 1's LINKed tracks (dry bits 3..5) are LAYER partners (the first two, a pair; contract v2 HOW).
// What the editor then writes back is compared with this, so a song nobody changed goes back as the v4 record it was
function link4to5(songs, so) {
  songs.forEach((s) => {
    if (!s || !s.was4 || !s.v5 || s.base5) return;
    const sc = so.scn && so.scn[s.slot] && so.scn[s.slot][0];
    if (sc && sc.used !== false) {
      const ps = [];
      for (let t = 0; t < 3; t++) if (sc.dry & (8 << t) && sc.snd[t] < 16 && s.v5.pl[sc.snd[t]].on && !ps.includes(sc.snd[t])) ps.push(sc.snd[t]);
      if (ps.length >= 2 && !s.v5.pl[ps[0]].layer && !s.v5.pl[ps[1]].layer) { s.v5.pl[ps[0]].layer = ps[1] + 1; s.v5.pl[ps[1]].layer = ps[0] + 1; }
    }
    s.base5 = encode5(s);
  });
}
const encodeOne = (st, s) => { const a = st.songAt(s.slot); return st.bankBytes(a.id - LNP.OBJ_SONG0).subarray(a.i * a.size, (a.i + 1) * a.size); };
export class Store {
  constructor() { this.clear(); }
  clear() {
    this.info = null;
    this.lay = SONG_LAY[2];             // the song banks' layout of the unit (or file) this copy is of: SONG_LAY[2] / [3]
    this.songs = Array.from({ length: LNP.SONGS }, (_, k) => decodeBank(null, Math.floor(k / 3))[k % 3]);
    this.setobj = decodeSetobj(null);
    this.pbank = null;                  // the pattern bank's bytes (null: none yet), pbankOn: the unit has object 51
    this.pbankOn = false;
    this.kits = null;                   // (2.5) the user kits' and the drum tunings' bytes (null: the unit or file has no such object)
    this.tunes = null;
    this.resting = [];                  // the tunings at rest of a file, on a unit without a table (carryDrums)
    this.carried = null;                // what became of the drums of a file opened on a unit: {down, empty, untuned, left: names}
    this.tried = null;                  // the kits (object 100) of the last write to the unit, answered or not
    this.base = new Map();              // id -> the bytes as last read from / sent to the device (or loaded from a file)
    this.source = null;                 // "device" | "file" | null
    this.devCrc = new Map();
    this.devRaw = new Map();            // id -> the device's bytes as read (to see what changed there before a send)            // id -> the CRC the device listed when it was read (sent: what was written)
    this.bad = new Set();               // objects of a length this editor does not know: shown empty, never sent
  }
  get ids() { return idsOf(this.lay); }
  get songIds() { return songIds(this.lay); }
  // a song's bank and its place there, as this unit keeps them
  songAt(k) { return { id: LNP.OBJ_SONG0 + Math.floor(k / this.lay.perBank), i: k % this.lay.perBank, size: this.lay.size }; }
  bankBytes(b) { return encodeBank(this.songs.slice(b * this.lay.perBank, (b + 1) * this.lay.perBank), this.lay); }
  objectBytes(id) { return id === PATS ? this.pbank : id === KITS.OBJ ? this.kits : id === TUNES.OBJ ? this.tunesOver(this.base.get(id)) : id === LNP.OBJ_SETLIST ? encodeSetobj(this.setobj) : this.bankBytes(id - LNP.OBJ_SONG0); }
  // a tuning table with the rows the working songs name in it (the others as they are: the unit frees them itself)
  tunesOver(d) {
    if (!this.tunes) return null;
    const mine = tuneRows(this.tunes), rows = tuneRows(d);
    for (const f of drumsOf(this.songs)) if (tuningAt(f, mine)) rows[f.row - 1] = mine[f.row - 1];
    return tuneBytes(rows);
  }
  // --- (2.5) the user kits' page (kitspage.js). Each change is a new array: the page's undo keeps the old ones
  // the songs on kit place i: [{song, tuned: it adds a tuning of its own}]
  kitUsers(i) {
    const rows = tuneRows(this.tunes);
    return drumsOf(this.songs).filter((f) => f.kit === KITS.K0 + i).map((f) => ({ song: f.s, tuned: !!tuningOf(f, rows) }));
  }
  kitBase(i) { return kitSlots(this.base.get(KITS.OBJ))[i]; }
  kitsChanged() { const b = kitSlots(this.base.get(KITS.OBJ)); return this.kits ? kitSlots(this.kits).flatMap((k, i) => ((k ? eq(k, b[i]) : !b[i]) ? [] : [i])) : []; }
  // the place for a new kit: none that was emptied and not sent (the unit still has a kit there); one that a bank points to last. -1: none
  kitFree() {
    const now = kitSlots(this.kits), base = kitSlots(this.base.get(KITS.OBJ)), free = now.flatMap((k, i) => (k || base[i] ? [] : [i]));
    return free.find((i) => !this.kitUsers(i).length) ?? free[0] ?? -1;
  }
  setKit(i, rec) { const s = kitSlots(this.kits); s[i] = rec; this.kits = kitBytes(s); }
  // place i emptied: its banks back to the kit it was copied from, their tunings with them
  emptyKit(i) {
    const k = kitSlots(this.kits)[i]; if (!k) return;
    const refs = drumsOf(this.songs), rows = tuneRows(this.tunes);
    kitBack(refs, rows, KITS.K0 + i, k[1]);
    drumsBack(refs); if (this.tunes) this.tunes = tuneBytes(rows);
    this.setKit(i, null);
  }
  // place i as the unit has it, and the banks and tunings its emptying moved
  kitAsBase(i) {
    const b = this.kitBase(i), gone = !kitSlots(this.kits)[i];
    if (gone && b) {
      const K = KITS.K0 + i, to = KITS.FAC0 + b[1], refs = drumsOf(this.songs), now = tuneRows(this.tunes), was = tuneRows(this.base.get(TUNES.OBJ));
      for (const f of refs) {
        const at = this.songAt(f.s.slot), d = this.base.get(at.id), o = at.i * at.size;
        if (!d || d[o] !== LNP.USED) continue;
        const w = { kit: d[o + SONG5.dkit], row: d[o + TUNES.ROW], sig: d[o + TUNES.SIG] }, x = tuningAt(w, was), y = tuningAt(f, now);
        if (w.kit === K && f.kit === to) f.kit = K;
        if (x && x.kit === K && y && y.kit === to && f.row === w.row && eq(x.v, y.v)) { f.sig = w.sig; now[f.row - 1] = was[f.row - 1]; }
      }
      drumsBack(refs); if (this.tunes) this.tunes = tuneBytes(now);
    }
    this.setKit(i, b);
  }
  // what the page's undo puts back: the kits, the tunings and the drums' reference of each song
  drumState() { return { kits: this.kits, tunes: this.tunes, refs: drumsOf(this.songs) }; }
  // (only the songs that step changed: one given another kit since, on its own page, keeps it)
  drumRestore(before, after) {
    this.kits = before.kits; this.tunes = before.tunes;
    const now = drumsOf(this.songs), same = (a, b) => a && b && a.kit === b.kit && a.row === b.row && a.sig === b.sig;
    drumsBack(now.flatMap((f) => { const b = before.refs.find((x) => x.s === f.s), a = after.refs.find((x) => x.s === f.s); return b && !same(a, b) && same(f, a) ? [{ ...f, kit: b.kit, row: b.row, sig: b.sig }] : []; }));
  }
  // the songs whose record changed: [song] (as Send writes them)
  songsChanged() {
    return this.songs.filter((s) => { const a = this.songAt(s.slot), id = a.id, cur = encodeOne(this, s), base = this.base.get(id); return !eq(cur, base ? base.subarray(a.i * a.size, (a.i + 1) * a.size) : new Uint8Array(a.size)); });
  }
  // the objects whose bytes differ from what the device has
  changed() { return this.ids.filter((id) => !this.bad.has(id) && (id !== PATS || (this.pbankOn && this.pbank)) && (id !== KITS.OBJ && id !== TUNES.OBJ || (this.objectBytes(id) || []).length + (this.base.get(id) || []).length > 0) && !eq(this.objectBytes(id), this.base.get(id))); }
  // a length the firmware stores: a bank 0 or 3,840; the setlist 0, one of its older sizes, or the current one
  static knownLength(id, len, L = SONG_LAY[2]) {
    const S = LNP.SETOBJ;
    if (id === PATS) return len === 0 || len === PBANK.SIZE;
    if (id === KITS.OBJ) return len === 0 || len === KITS.SIZE;
    if (id === TUNES.OBJ) return len === TUNES.SIZE;
    return len === 0 || (id === LNP.OBJ_SETLIST ? [S.ugr, S.ped, S.ext, S.size, S.sizeRmt, S.sizeFad].includes(len) : len === L.bank);
  }
  get dirty() { return !!this.source && this.changed().length > 0; }   // (nothing read or opened yet: nothing to lose)
  // what the person changed, as they see it: [{t: "song" | "order" | "groove" | "play" | "pats" | "kit", i}]. A song with its parts
  // is one; "order" is the set's order, "play" the pedal map and the play settings
  changes() {
    const out = [];
    if (!this.source) return out;
    const L = this.lay, S = LNP.SETOBJ, songs = new Set();
    for (let b = 0; b < L.banks; b++) {
      const id = LNP.OBJ_SONG0 + b, cur = this.objectBytes(id), base = this.base.get(id) || new Uint8Array(L.bank);
      for (let i = 0; i < L.perBank; i++) if (!eq(cur.subarray(i * L.size, (i + 1) * L.size), base.subarray(i * L.size, (i + 1) * L.size))) songs.add(b * L.perBank + i);
    }
    const cur = this.objectBytes(LNP.OBJ_SETLIST), base = this.base.get(LNP.OBJ_SETLIST), diff = (a, z) => !eq(cur.subarray(a, z), base.subarray(a, z));
    if (base) for (let k = 0; k < LNP.SONGS; k++) if (diff(S.scn + k * 128, S.scn + (k + 1) * 128)) songs.add(k);
    for (const i of [...songs].sort((x, y) => x - y)) out.push({ t: "song", i });
    if (!base || diff(0, 5) || diff(8, 40)) out.push({ t: "order" });
    if (base) for (let g = 0; g < LNP.UGR; g++) if (diff(S.ugr + g * 32, S.ugr + (g + 1) * 32)) out.push({ t: "groove", i: g });
    if (base && (diff(5, 8) || diff(S.ped, cur.length))) out.push({ t: "play" });
    if (this.pbankOn && this.pbank && !eq(this.pbank, this.base.get(PATS))) out.push({ t: "pats" });
    if (this.kits) { const b = kitSlots(this.base.get(KITS.OBJ)); kitSlots(this.kits).forEach((k, i) => { if (!(k ? eq(k, b[i]) : !b[i])) out.push({ t: "kit", i }); }); }
    return out;
  }
  changeCount() { return this.changes().length; }
  // the songs the unit has whose place is empty here: a Send erases them there
  gone() {
    return this.songs.filter((s) => {
      if (s.used || s.bad) return false;
      const at = this.songAt(s.slot), d = this.base.get(at.id);
      return !!(d && d.length) && d[at.i * at.size] === LNP.USED;
    }).map((s) => s.slot);
  }
  // the name a song has on the unit ("" when it has none there): one erased here is said by it
  baseName(i) {
    const at = this.songAt(i), d = this.base.get(at.id);
    return d && d.length ? decodeBank(d, at.id - LNP.OBJ_SONG0, this.lay)[at.i].name || "" : "";
  }
  setObjects(objs, L = this.lay) {      // Map id -> bytes (missing: empty), its song banks in layout L
    this.songs = this.songs.slice();                     // (a new array: read(keep) holds on to the old one)
    for (let b = 0; b < L.banks; b++) {
      const d = objs.get(LNP.OBJ_SONG0 + b);
      decodeBank(d && d.length ? d : null, b, L).forEach((s) => { this.songs[s.slot] = s; });
    }
    const so = objs.get(LNP.OBJ_SETLIST);
    this.setobj = decodeSetobj(so && so.length ? so : null);
    link4to5(this.songs, this.setobj);
    const pb = objs.get(PATS);
    this.pbank = pb && pb.length === PBANK.SIZE ? Uint8Array.from(pb) : null;
    this.kits = objs.has(KITS.OBJ) ? Uint8Array.from(objs.get(KITS.OBJ)) : null;
    this.tunes = objs.has(TUNES.OBJ) ? Uint8Array.from(objs.get(TUNES.OBJ)) : null;
    this.base = new Map(idsOf(L).map((id) => [id, objs.get(id) && objs.get(id).length ? objs.get(id) : null]));
  }
  // keep: the working copy stays (changes not sent yet); only what the device has is read, to compare with
  async read(rq, progress = () => {}, keep = false) {
    const info = await readInfo(rq);
    const all = await bkList(rq), items = all.filter((it) => ANY_IDS.includes(it.id));
    USER_SLOTS.max = userLayout(all).slots;                    // (1.4: a song's USER slot past it reads as before 1.4)
    // (1.4: 7 banks of 3,136 B; INFO's song version 3)
    const L = songLayOf(new Map(items.map((it) => [it.id, { length: it.len }])), info && info.songVer >= 5 ? SONG_LAY[5] : info && info.songVer >= 4 ? SONG_LAY[4] : info && info.songVer >= 3 ? SONG_LAY[3] : null);
    const bad = new Set(items.filter((it) => !Store.knownLength(it.id, it.len, L)).map((it) => it.id));
    // (2.0) the working copy of a 2.0 file (songs with their drums) does not go onto a 1.4.x unit: said, nothing changes
    if (keep && L.v < 5 && this.songs.some((s) => s && s.v5)) throw Object.assign(new Error("songsNewer"), { key: "fileSongsNewer", fw: "2.0" });
    const total = items.reduce((s, it) => s + it.len, 0) || 1;
    let done = 0;
    const objs = new Map();
    for (const it of items) if (it.len && !bad.has(it.id)) objs.set(it.id, await bkRead(rq, it, (n) => progress((done += n) / total)));
    // (2.5) nobody's empty kit object is a unit without one
    for (const it of items) if (it.id === KITS.OBJ && !it.len) objs.set(it.id, new Uint8Array(0));
    // the working copy's drums for this unit (its kits full: said, nothing changes)
    // (the unit it was read from, its kits as they were: the working kits and tunings are already this unit's)
    // (or as a Send cut there left them: QW-25-4)
    const dk = objs.get(KITS.OBJ), dev = keep && this.source === "device" && this.kits && dk;
    const mine = dev && (eq(dk, this.base.get(KITS.OBJ) || new Uint8Array(0)) || eq(dk, this.tried));
    const refs = keep ? drumsOf(this.songs) : [], car = !keep ? null
      : mine ? { kits: kitSlots(this.kits), rows: this.tunes && tuneRows(this.tunes), down: [], empty: [], untuned: [], left: [], resting: this.resting }
      : dev && this.sameUnit(items, dk) ? this.kitsJoin(refs, dk)
      : this.carry(refs, dk, objs.get(TUNES.OBJ), this.source === "device" ? this.kitsChanged() : null);
    this.info = info;
    this.lay = L;
    this.bad = bad;
    this.pbankOn = items.some((it) => it.id === PATS);
    this.devCrc = new Map(this.ids.map((id) => [id, (items.find((it) => it.id === id) || { crc: 0 }).crc]));
    this.devRaw = new Map(this.ids.map((id) => [id, objs.get(id) || null]));
    const work = keep ? { songs: this.songs, setobj: this.setobj, pbank: this.pbank } : null;
    this.setObjects(objs);
    this.source = "device";
    // the base is what the device has, as the editor writes it (its own load fills in the same defaults: a song's
    // parts never stored read as part 1), so only what the person changes counts and is sent
    for (const id of this.ids) this.base.set(id, this.objectBytes(id));
    this.carried = null;
    if (work) { Object.assign(this, work); this.take(refs, car); }
    for (const id of bad) if (isSongId(id)) for (let i = 0; i < L.perBank; i++) { const s = this.songs[(id - LNP.OBJ_SONG0) * L.perBank + i]; if (s) s.bad = true; }
    return info;
  }
  // the working songs' drums from the working kits and tunings to a unit's (its objects 100 and 99, undefined: it has none).
  // places: the kits that go too when no song is on them (null: all); the ones with no place there: left (their names)
  carry(refs, kits, tunes, places = null) {
    const mine = kitSlots(this.kits), used = new Set(refs.map((f) => f.kit - KITS.K0));
    const out = carryDrums(refs, { kits: this.kits && mine, rows: this.tunes && tuneRows(this.tunes) }, { kits: kits ? kitSlots(kits) : null, rows: tunes ? tuneRows(tunes) : null });
    out.left = [];
    mine.forEach((k, i) => {
      if (!k || used.has(i) || (places && !places.includes(i)) || (out.kits && out.kits.some((x) => x && eq(x, k)))) return;
      const j = !out.kits ? -1 : !out.kits[i] ? i : out.kits.findIndex((x) => !x);
      if (j < 0) out.left.push(kitName(k)); else out.kits[j] = k;
    });
    return out;
  }
  // the unit this copy was read from, though its kits changed since: a kit in the place it had, and a song bank or the set untouched
  // (nothing on the wire names a unit)
  sameUnit(items, d) {
    const b = kitSlots(this.base.get(KITS.OBJ)), t = kitSlots(this.tried), n = kitSlots(d);
    return n.some((k, i) => k && (eq(k, b[i]) || eq(k, t[i]))) && items.some((it) => it.len && (isSongId(it.id) || it.id === LNP.OBJ_SETLIST) && it.crc === this.devCrc.get(it.id));
  }
  // the unit's kits (d) with the person's changes on them, place by place. A place emptied there: its songs go back to the kit it came
  // from, as the unit did. The same place changed on both: both kept, the person's in a free place (none: "kitsFull", nothing changed);
  // emptied here and changed there: the unit's stays, said (stays)
  kitsJoin(refs, d) {
    const was = kitSlots(this.base.get(KITS.OBJ)), tried = kitSlots(this.tried), mine = kitSlots(this.kits), kits = kitSlots(d), rows = this.tunes && tuneRows(this.tunes);
    const is = (a, b) => (a ? eq(a, b) : !b), next = refs.map((f) => ({ ...f })), away = [], stays = [];
    mine.forEach((k, i) => {
      const n = kits[i], moved = !is(n, was[i]) && !is(n, tried[i]);
      if (is(k, was[i])) { if (k && !n) kitBack(next, rows || [], KITS.K0 + i, k[1]); }
      else if (!moved || is(k, n) || !n) kits[i] = k;
      else if (k) away.push([k, i]);
      else stays.push(`K${i + 1} ${kitName(n)}`);
    });
    for (const [k, i] of away) {
      const j = kits.findIndex((x, q) => !x && !mine[q]);
      if (j < 0) throw Object.assign(new Error("kitsFull"), { key: "kitsFull", name: kitName(k) });
      kits[j] = k; kitBack(next, rows || [], KITS.K0 + i, KITS.K0 + j - KITS.FAC0);   // (to place j, not to a factory kit)
    }
    refs.forEach((f, q) => Object.assign(f, next[q]));
    return { kits, rows, down: [], empty: [], untuned: [], left: [], stays, resting: this.resting };
  }
  take(refs, car) {
    drumsBack(refs); this.resting = car.resting;
    this.kits = car.kits && kitBytes(car.kits); this.tunes = car.rows && tuneBytes(car.rows);
    this.carried = car.down.length || car.empty.length || car.untuned.length || car.left.length || (car.stays || []).length ? { down: car.down, empty: car.empty, untuned: car.untuned, left: car.left, ...(car.stays && { stays: car.stays }) } : null;
  }
  // banks first, the setlist last; a slot in the set that points to an empty song is dropped (the device does it too)
  // force: write even when the device changed since it was read (W-B1: otherwise error "changedOnDevice").
  // A failure in the middle tells what was written (error.done): banks go before the set, so that state is valid
  // only: stop before the first write (what Send asks first): -> the ids to write, or the same error; the copy stays as it was.
  // error.fell: the banks that leave a kit emptied here or there, [{slot, name, place, origin}]
  // error "enginesGone" (QW-26-22), before the first write: the unit would make presets of engines it does not have PHYS INIT,
  // error.gone says which (goneIn); gone: send all the same
  async send(rq, progress = () => {}, force = false, only = false, gone = false) {
    const back = this.snap();
    try { const r = await this.sendNow(rq, progress, force, only, gone); if (only) back(); return r; }
    catch (e) { if (only || e.key === "changedOnDevice" || e.key === "enginesGone") back(); throw e; }
  }
  // (QW-26-22) a unit gone back to an older firmware keeps the factory presets of engines it does not have, until any bank of their
  // object is written: then its firmware makes them PHYS INIT for good, in every bank of the object. -> [{id, slot, name, engines}]
  goneIn(ids) {
    const n = this.info && this.info.nengines; if (!n || this.lay.v < 5) return [];
    return this.songs.flatMap((s) => {
      if (!s || !s.used || !s.v5) return [];
      const id = this.songAt(s.slot).id, engines = ids.includes(id) ? s.v5.pl.filter((x) => x.on && !x.user && x.e >= n).map((x) => x.e) : [];
      return engines.length ? [{ id, slot: s.slot, name: s.name, engines }] : [];
    });
  }
  // -> a function that undoes what comparing with the unit takes in (QW-25-5: after Cancel nothing changed)
  snap() {
    const { kits, tunes, setobj, songs } = this, base = new Map(this.base), devCrc = new Map(this.devCrc), devRaw = new Map(this.devRaw), raw = setobj.raw, rsv = setobj.set.rsv;
    const list = songs, was = list.map((s) => s && { raw: s.raw, rec5: s.rec5, dkit: s.v5 && s.v5.dkit });
    return () => {
      Object.assign(this, { kits, tunes, setobj, base, devCrc, devRaw, songs: list }); setobj.raw = raw; setobj.set.rsv = rsv;
      list.forEach((s, i) => { if (!s) return; s.raw = was[i].raw; if ("rec5" in s) s.rec5 = was[i].rec5; if (s.v5) s.v5.dkit = was[i].dkit; });
    };
  }
  // the unit's kits taken in before a Send, place by place, and its banks that would be left on an empty place (QW-25-1, -2).
  // items: its list; ids: what would be written -> {ask: ids to ask about, fell}
  async kitsNow(rq, items, ids) {
    const out = { ask: [], fell: [] }, is = (a, b) => (a ? eq(a, b) : !b), item = (id) => items.find((x) => x.id === id) || { id, len: 0, crc: 0 };
    const read = async (it) => { try { return it.len ? await bkRead(rq, it) : null; } catch (e) { if (e.key === "stale") e.key = "staleSend"; throw e; } };
    if (!this.kits || this.bad.has(KITS.OBJ) || !(ids.includes(KITS.OBJ) || drumsOf(this.songs).some((f) => f.kit >= KITS.K0 && ids.includes(this.songAt(f.s.slot).id)))) return out;
    const back = (i, origin) => {
      const refs = drumsOf(this.songs), rows = tuneRows(this.tunes);
      for (const f of refs) if (f.kit === KITS.K0 + i) out.fell.push({ slot: f.s.slot, name: f.name, place: i, origin });
      kitBack(refs, rows, KITS.K0 + i, origin); drumsBack(refs); if (this.tunes) this.tunes = tuneBytes(rows);
    };
    const it = item(KITS.OBJ);
    if (it.crc !== (this.devCrc.get(it.id) ?? 0) && Store.knownLength(it.id, it.len, this.lay)) {
      const d = await read(it), was = kitSlots(this.base.get(it.id)), mine = kitSlots(this.kits), now = kitSlots(d);
      if (now.some((k, i) => !is(k, was[i]) && !is(mine[i], was[i]) && !is(k, mine[i]))) out.ask.push(it.id);   // (the same place changed on both)
      this.kits = kitBytes(now.map((k, i) => (is(mine[i], was[i]) ? k : mine[i])));
      this.devRaw.set(it.id, d); this.devCrc.set(it.id, it.crc); this.base.set(it.id, d);
      now.forEach((k, i) => { if (!k && was[i] && is(mine[i], was[i])) back(i, was[i][1]); });          // (emptied there: its songs here follow, as the unit's did)
    }
    // the banks saved on the unit since the read on a kit that is emptied here: taken in, and back to the kit it came from
    const base = kitSlots(this.base.get(KITS.OBJ)), now = kitSlots(this.kits), gone = base.flatMap((k, i) => (k && !now[i] ? [i] : []));
    if (!gone.length) return out;
    const mine = this.changed();
    for (const id of this.songIds) {
      const b = item(id);
      if (mine.includes(id) || this.bad.has(id) || b.crc === (this.devCrc.get(id) ?? 0) || !Store.knownLength(id, b.len, this.lay)) continue;
      const d = await read(b), got = decodeBank(d, id - LNP.OBJ_SONG0, this.lay);
      if (!got.some((s) => s.used && s.v5 && gone.includes(s.v5.dkit - KITS.K0))) continue;
      this.songs = this.songs.slice(); for (const s of got) this.songs[s.slot] = s;
      this.devRaw.set(id, d); this.devCrc.set(id, b.crc); this.base.set(id, encodeBank(decodeBank(d, id - LNP.OBJ_SONG0, this.lay), this.lay)); out.ask.push(id);
      if (this.tunes) {                                          // (their tunings are in the unit's table of now; a row taken here by another song: a free one)
        const t = await read(item(TUNES.OBJ)), theirs = tuneRows(t), rows = tuneRows(this.tunes), all = drumsOf(this.songs), new1 = all.filter((f) => got.includes(f.s)), others = all.filter((f) => !got.includes(f.s) && tuningAt(f, rows));
        for (const f of new1) {
          const x = tuningAt(f, theirs); if (!x) continue;
          const row = theirs[f.row - 1], same = (y) => y && y.kit === row.kit && eq(y.v, row.v), taken = (r) => others.some((o) => o.row === r + 1);
          let r = f.row - 1; if (!same(rows[r]) && taken(r)) r = rows.findIndex((y, q) => same(y) || !taken(q) && !new1.some((o) => o.row === q + 1) && !theirs[q]);
          if (r < 0) { f.row = f.sig = 0; continue; }
          rows[r] = row; f.row = r + 1;
        }
        drumsBack(new1); this.tunes = tuneBytes(rows); if (t) this.base.set(TUNES.OBJ, t);
      }
    }
    for (const i of gone) back(i, base[i][1]);
    return out;
  }
  async sendNow(rq, progress, force, only, okGone) {
    this.setobj.set.slot = this.setobj.set.slot.filter((k) => this.songs[k] && this.songs[k].used);
    const ord = (id) => (id === KITS.OBJ ? -2 : id === PATS ? -1 : id === TUNES.OBJ ? 0.5 : id === LNP.OBJ_SETLIST ? 1 : 0);   // (the patterns before the songs that name them)
    this.setTrimmed = false;
    // (2.4) a song sent whose drum tuning (its row and signature, bytes 199 / 200 of its record) this unit's banks do not name: the
    // table is not in the file it came from, so its drums may play untuned here
    const tune = (r) => (r && r[0] === LNP.USED && r[1] === 5 && r[199] ? r[199] + "." + r[200] : null), L5 = this.lay, known = new Set(this.resting);   // (one at rest did not sound where it came from either)
    const recs = (d) => (d && L5.v === 5 ? Array.from({ length: L5.perBank }, (_, i) => d.subarray(i * L5.size, (i + 1) * L5.size)) : []);
    for (const id of this.songIds) for (const r of recs(this.base.get(id))) known.add(tune(r));
    this.untuned = false;
    let ids = this.changed();
    if (!ids.length) return ids;
    const items = this.source === "device" ? await bkList(rq) : [], K = this.source === "device" ? await this.kitsNow(rq, items, ids) : null;
    ids = this.changed().sort((a, b) => ord(a) - ord(b));
    this.untuned = this.source === "device" && !this.tunes && ids.filter(isSongId).some((id) => recs(this.objectBytes(id)).some((r) => tune(r) && !known.has(tune(r))));
    if (this.source === "device") {
      const now = new Map(items.map((it) => [it.id, it.crc]));
      let moved = ids.filter((id) => (now.get(id) ?? 0) !== (this.devCrc.get(id) ?? 0));
      // what changed there may be only what the editor does not show (the FM-1 keeps its SHOW state, the PUNCH effect,
      // its own marks in the setlist): taken in silently, the person's edits on top; anything the editor shows: asked
      const quiet = [];
      moved = moved.filter((id) => id !== TUNES.OBJ);            // (the unit frees and fills rows itself; it is read again when its turn comes)
      for (const id of moved) {
        const it = { id, len: items.find((x) => x.id === id)?.len ?? 0, crc: now.get(id) };
        if (!Store.knownLength(id, it.len, this.lay)) continue;
        let d = null;
        try { d = it.len ? await bkRead(rq, it) : null; }
        catch (e) { if (e.key === "stale") e.key = "staleSend"; throw e; }   // (QA: it changed while sending, not reading)
        if (id === KITS.OBJ) continue;                            // (kitsNow)
        if (isSongId(id) && eq(this.objectBytes(id), encodeBank(decodeBank(d, id - LNP.OBJ_SONG0, this.lay), this.lay))) {   // (the same change on both: a kit emptied there)
          this.devRaw.set(id, d); this.devCrc.set(id, it.crc); this.base.set(id, this.objectBytes(id)); quiet.push(id); ids = ids.filter((x) => x !== id); continue;
        }
        if (shown(id, d, this.lay) !== shown(id, this.devRaw.get(id) || null, this.lay)) continue;
        if (id === PATS) { this.devRaw.set(id, d); this.devCrc.set(id, it.crc); quiet.push(id); continue; }   // (the same bytes)
        // (QA Web QW-D1) a 3-way merge, bit by bit: what the person changed since the read (mine vs. as read) stays theirs,
        // the rest is the device's now. Before, the device's raw replaced it all, and what lives only in raw (the Device
        // tab's TAP, PUNCH, TIPS, KNOBS, < >, MODE, PADS, the remote's map) was lost, "Sent" all the same
        const was = this.devRaw.get(id) || null;
        if (id === LNP.OBJ_SETLIST) {
          const so = decodeSetobj(d), old = was ? decodeSetobj(was).raw : null;
          this.setobj.raw = merge3(old, this.setobj.raw, so.raw); this.setobj.set.rsv = so.set.rsv;
        } else {
          const olds = was ? decodeBank(was, id - LNP.OBJ_SONG0, this.lay) : [];
          decodeBank(d, id - LNP.OBJ_SONG0, this.lay).forEach((x, j) => { const s = this.songs[x.slot]; s.raw = merge3(olds[j] && olds[j].raw, s.raw, x.raw); });
        }
        this.devRaw.set(id, d); this.devCrc.set(id, it.crc); quiet.push(id);
        // (QA: the base follows the device, or its marks would count as a change of the person's)
        this.base.set(id, id === LNP.OBJ_SETLIST ? encodeSetobj(decodeSetobj(d)) : encodeBank(decodeBank(d, id - LNP.OBJ_SONG0, this.lay), this.lay));
      }
      const fell = K.fell.filter((f) => ids.includes(this.songAt(f.slot).id));
      moved = [...new Set([...K.ask, ...moved.filter((id) => !quiet.includes(id)), ...fell.map((f) => this.songAt(f.slot).id)])];
      if (moved.length && !force) throw Object.assign(new DeviceError("changedOnDevice", `changed on the device: ${moved.join(", ")}`), { ids: moved, fell });
    }
    if (only) return ids;
    const gone = this.source === "device" ? this.goneIn(ids) : [];
    if (gone.length && !okGone) throw Object.assign(new DeviceError("enginesGone", "presets of engines the unit does not have"), { gone });
    const blobs = ids.map((id) => [id, this.objectBytes(id)]);
    // (2.5) the kits emptied here go last: until their banks are written the unit keeps them, so a cut leaves no bank on an empty place
    if (ids[0] === KITS.OBJ && this.source === "device") {
      const was = kitSlots(this.base.get(KITS.OBJ)), now = kitSlots(this.kits);
      if (was.some((k, i) => k && !now[i])) {
        const both = kitBytes(now.map((k, i) => k || was[i]));
        blobs.push(blobs.shift()); if (!eq(both, this.base.get(KITS.OBJ))) blobs.unshift([KITS.OBJ, both]);
      }
    }
    const total = blobs.reduce((s, [, d]) => s + d.length, 0) || 1;
    let done = 0;
    const written = [];
    for (const [q, [id, d0]] of blobs.entries()) {
      const cut = (e) => { e.done = written; e.left = [...new Set(blobs.slice(q).map(([x]) => x))]; return e; };
      let d = d0;
      if (id === TUNES.OBJ && this.source === "device") {        // (over the table as it is now: the banks just written freed and kept rows of their own)
        try { const it = (await bkList(rq)).find((x) => x.id === id); if (it && it.len) d = this.tunesOver(await bkRead(rq, it)); }
        catch (e) { throw cut(e); }
      }
      if (id === KITS.OBJ) this.tried = d;
      let on = d;                                            // (what the unit has now)
      try {
        if (id === LNP.OBJ_SETLIST) on = await bkWriteSet(rq, d, (n) => progress((done += n) / total));
        else await bkWrite(rq, id, d, (n) => progress((done += n) / total));
      } catch (e) { throw cut(e); }
      if (on !== d) { this.setobj = decodeSetobj(on); this.setTrimmed = setLeftOut(d, on); }   // (a unit before 2.4: what it does not take left out, said)
      if (gone.some((g) => g.id === id)) {                       // (what the unit made of it is what is shown)
        try {
          on = await bkRead(rq, (await bkList(rq)).find((x) => x.id === id));
          const got = decodeBank(on, id - LNP.OBJ_SONG0, this.lay); this.songs = this.songs.slice(); for (const s of got) this.songs[s.slot] = s;
        } catch (e) {                                             // (QW-26-26: written, only not seen; the next Send finds that the unit has something else, and asks)
          this.base.set(id, d); this.devCrc.set(id, crc32(d)); this.devRaw.set(id, d); written.push(id); e.done = written; e.left = blobs.slice(q + 1).map(([x]) => x); throw e;
        }
        this.base.set(id, this.objectBytes(id));
      } else this.base.set(id, on);
      this.devCrc.set(id, crc32(on)); this.devRaw.set(id, on);
      written.push(id);
    }
    return ids;
  }
  toFile() {
    const b64 = (d) => btoa(String.fromCharCode(...d));
    return { format: this.lay.v >= 5 ? "livenperf-backup-v5" : "livenperf-backup", version: 1, firmware: this.info ? this.info.version : null, date: new Date().toISOString(),
      songVer: this.lay.v, objects: this.ids.filter((id) => this.objectBytes(id)).map((id) => { const d = this.objectBytes(id); return { id, len: d.length, crc: crc32(d), data: b64(d) }; }) };
  }
  // keepMaps: the pedal map, the SHOW channel and the MIDI remote's map stay this FM-1's (a set from someone else)
  fromFile(f, keepMaps = false) {
    // (QA E13b: "this FM-1's maps" are the device's, as last read or sent, not the working copy's)
    const devSet = this.source === "device" && this.base.get(LNP.OBJ_SETLIST);
    const prev = devSet ? decodeSetobj(devSet) : this.setobj;
    if (!f || (f.format !== "livenperf-backup" && f.format !== "livenperf-backup-v5") || !(f.version >= 1) || !Array.isArray(f.objects)) throw new Error("badFile");
    const objs = new Map();
    for (const o of f.objects) {
      if (!ANY_IDS.includes(o.id)) continue;               // (SLOOP's objects in a full backup: not this editor's)
      const d = Uint8Array.from(atob(o.data), (c) => c.charCodeAt(0));
      if (d.length !== o.len || crc32(d) !== o.crc) throw new Error("badFile");
      objs.set(o.id, d);
    }
    // a file replaces the working copy, but the device still has what it had: keep the device's base for SEND
    const base = this.base;
    if (!objs.has(PATS) && this.pbank) objs.set(PATS, this.pbank);   // (a file without the bank: the unit's stays)
    // (1.4) a file's songs in either layout; a file opened with no unit takes its own
    checkSongLens(objs);
    const F = songLayOf(objs, this.lay);
    // (1.4.1) songs as references go to no older unit (their sounds are only named there): update the unit first
    // (2.0) likewise v5 (the drums with the song) to a unit with v4 or older; a v4 file onto a v5 unit is converted (v4 -> v5)
    if (this.source === "device" && F.v >= 4 && this.lay.v < F.v) throw Object.assign(new Error("songsNewer"), { key: "fileSongsNewer", fw: F.v >= 5 ? "2.0" : "1.4.1" });
    const was = { ...this };
    const conv = this.source === "device" && F.v !== this.lay.v && this.lay.v === 5 ? convertSongs(objs, this.lay) : objs;
    if (this.source !== "device") this.lay = F;
    this.setObjects(conv, this.source === "device" && conv !== objs ? this.lay : F);
    this.carried = null;
    if (this.source === "device") {
      const refs = drumsOf(this.songs);
      try { this.take(refs, this.carry(refs, was.kits, was.tunes)); }
      catch (e) { Object.assign(this, was); throw e; }           // (16 kits, all taken: nothing changes)
      this.base = base;
    }
    else this.source = "file";
    // a file without the faders (or older) on a unit that has them: the unit's stay (a file never resets what it lacks)
    if (devSet && prev.fad && !this.setobj.fad) {
      const so = this.setobj, raw = new Uint8Array(prev.raw.length);
      raw.set(prev.raw); raw.set(so.raw.subarray(0, Math.min(so.raw.length, prev.raw.length)));
      so.raw = raw; so.fad = prev.fad.map((f) => ({ ...f })); so.orig = { ...so.orig, fad: prev.fad.map((f) => ({ ...f })) };
    }
    if (keepMaps && prev) {
      const had = this.setobj.fad;
      keepUnitMaps(this.setobj, prev);
      if (!prev.fad && had) this.setobj.fad = had;     // (as before: a unit without faders leaves the file's as they were)
    }
  }
}
