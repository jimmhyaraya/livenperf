// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF Companion: lyrics and notes follow the SONG, not its slot (S01..S27).
// Reordering the set never moves a song's slot, but the FM-1 or the editor can move, erase or replace a song in a
// slot. So each note keeps the song's name with it (slot -> {name, text}) and is shown only when the slot still
// holds a song of that name; if the name now lives in another slot (moved), the note follows it; two songs with
// that name (ambiguous) or none (renamed / erased): the note is NOT shown and the app says why. A wrong lyric on
// stage is worse than none.
const norm = (s) => String(s || "").trim().toUpperCase();

// old notes (slot -> text) become {name, text} with the name the slot has now
export function upgrade(notes, songs) {
  const out = {};
  for (const [k, v] of Object.entries(notes || {})) {
    if (typeof v === "string") { if (v.trim()) out[k] = { name: songs[k] && songs[k].used ? songs[k].name : "", text: v }; }
    else if (v && typeof v.text === "string") out[k] = { name: v.name || "", text: v.text };
  }
  return out;
}
// -> {text, state: "ok" | "none" | "moved" | "ambiguous" | "orphan", from, name}; moved notes are re-keyed in place
export function noteFor(notes, songs, slot) {
  const s = songs[slot];
  if (!s || !s.used) return { text: "", state: "none" };
  const name = norm(s.name), same = songs.filter((x) => x.used && norm(x.name) === name);
  const here = notes[slot];
  if (here && norm(here.name) === name) return same.length > 1 && name ? { text: here.text, state: "ok", dup: true } : { text: here.text, state: "ok" };
  // a note saved for this name in a slot that no longer holds it: the song moved here
  const away = Object.entries(notes).filter(([k, v]) => norm(v.name) === name && !(songs[k] && songs[k].used && norm(songs[k].name) === name));
  if (name && away.length === 1 && same.length === 1) {
    const [k, v] = away[0];
    delete notes[k]; notes[slot] = v;
    return { text: v.text, state: "moved", from: +k };
  }
  if (name && away.length && (away.length > 1 || same.length > 1)) return { text: "", state: "ambiguous" };
  if (here && here.text.trim()) return { text: "", state: "orphan", name: here.name };   // (renamed, or another song now)
  return { text: "", state: "none" };
}
export function setNote(notes, songs, slot, text) {
  if (!text.trim()) delete notes[slot];
  else notes[slot] = { name: songs[slot] ? songs[slot].name : "", text };
}
// the song was renamed in the app: its note keeps up
export function renameNote(notes, slot, name) { if (notes[slot]) notes[slot].name = name; }
// the person says this orphan note belongs to the song now in its slot
export function adopt(notes, songs, slot) { if (notes[slot]) notes[slot].name = songs[slot].name; }
