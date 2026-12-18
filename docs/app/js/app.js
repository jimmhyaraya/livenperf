// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: the screens of package 4 PREPARE (SET, BACKUP, MORE). The phone complements, never conditions:
// it reads the FM-1 on every connection, keeps the person's changes on the phone until SEND, backs the FM-1 up
// automatically, and sends nothing on its own. In SHOW the firmware refuses every write (rc 6).
import { STR } from "./i18n.js?v=0c26aec6";
import { W21, OLD } from "./words21.js?v=0c26aec6";
import { Connection } from "./conn.js?v=0c26aec6";
import { webMidiBackend } from "./midi/webmidi.js?v=0c26aec6";
import { nativeBackend } from "./midi/native.js?v=0c26aec6";
import * as RC from "./rec.js?v=0c26aec6";
import * as PT from "./pitch.js?v=0c26aec6";
import * as HL from "./help.js?v=0c26aec6";
import { readScreen } from "./state.js?v=0c26aec6";
import { emuBackend } from "./midi/emu.js?v=0c26aec6";
import { demoBackend } from "./midi/demo.js?v=0c26aec6";
import { idbKv, memoryKv, keepStorage } from "./kv.js?v=0c26aec6";
import { History, KEEP } from "./history.js?v=0c26aec6";
import { saveWork, loadWork, readMerged, takeDevice, WORK_IDS } from "./work.js?v=0c26aec6";
import { LiveState } from "./state.js?v=0c26aec6";
import * as NT from "./notes.js?v=0c26aec6";
import * as PF from "./perform.js?v=0c26aec6";
import { Names } from "./names.js?v=0c26aec6";
import { Store } from "#core/store.js";
import { restore } from "#core/backup.js";
import { LNP, NOTE, SCALE, SIG, cleanName } from "#core/format.js";

export const APP_VERSION = "0.6.0";
const $ = (id) => document.getElementById(id);
let lang = localStorage.getItem("lnp-app-lang") || "en";      // (Jim: English by default, Spanish only when chosen)
// (2.1) the unit's words: PRESET / BANK / BANK LIST with a 2.1 unit, or when the last one seen was (kept for offline)
let w21 = localStorage.getItem("lnp-w21") === "1";
function setW21(on) { on = !!on; if (on !== w21) { w21 = on; localStorage.setItem("lnp-w21", on ? "1" : "0"); } }
const T = (k, v) => { let s = (w21 ? W21[lang][k] ?? W21.en[k] : OLD[k]) ?? STR[lang][k] ?? STR.en[k] ?? k; if (v) for (const [a, b] of Object.entries(v)) s = s.split(`{${a}}`).join(b); return s; };
function h(tag, attrs = {}, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs || {})) {
    if (v == null || v === false) continue;
    if (k.startsWith("on")) e.addEventListener(k.slice(2), v);
    else if (k === "class") e.className = v;
    else if (k in e && k !== "list") e[k] = v;
    else e.setAttribute(k, v === true ? "" : v);
  }
  for (const c of kids.flat()) if (c != null && c !== false) e.append(c.nodeType ? c : String(c));
  return e;
}
const sel = (vals, cur, on) => h("select", { onchange: (e) => on(+e.target.value) }, vals.map(([v, l]) => h("option", { value: v, selected: v === cur }, l)));

// ------------------------------------------------------------------ state ---
let kv, hist, conn = null, backend = null, tab = "set", ordering = false;
const st = new Store();
let notes = {};                     // slot -> {name, text} (phone only; js/notes.js: they follow the song, not the slot)
const saveNotes = () => kv.put("notes", notes).catch(console.error);
function noteOf(k) { const r = NT.noteFor(notes, st.songs, k); if (r.state === "moved") saveNotes(); return r; }
const names = new Names();
let lastSnap = null, backingUp = null, busy = null, conflicts = [];
let live = null, lastPart = null, wake = null;
const mode = () => localStorage.getItem("lnp-app-mode");          // "usb" | "emu" | "demo" | null

// ---------------------------------------------------------------- banner ---
let bannerAgain = null;
function banner(k, vars, kind = "", acts) {
  const b = $("banner");
  bannerAgain = k ? () => banner(k, vars, kind, acts) : null;
  lastKey = typeof k === "string" ? k : null;
  b.hidden = !k; b.className = "banner " + kind; b.replaceChildren();
  if (!k) return;
  b.append(typeof k === "function" ? k() : T(k, vars));
  if (acts) b.append(h("div", { class: "acts" }, acts()));
  clearTimeout(banner.t);
  if (kind === "ok" && !acts) banner.t = setTimeout(() => { if (bannerAgain && b.className === "banner ok") banner(null); }, 5000);
}
function bannerErr(e) {
  console.error(e);
  const k = e && e.key;
  if (k && (STR.en[k])) banner(k, { d: e.message }, k === "playing" || k === "showMode" || k === "offline" ? "warn" : "err");
  else banner("write", { d: (e && e.message) || String(e) }, "err");
}
function progress(f) { const p = $("prog"); p.hidden = f == null; if (f != null) p.firstChild.style.width = Math.round(f * 100) + "%"; }
const ago = (t) => { const s = (Date.now() - t) / 1000; return s < 60 ? T("justNow") : s < 3600 ? T("minAgo", { n: Math.floor(s / 60) }) : s < 86400 ? T("hAgo", { n: Math.floor(s / 3600) }) : T("dAgo", { n: Math.floor(s / 86400) }); };
const objName = (id) => (id === LNP.OBJ_SETLIST ? T("setObj") : T("bank", { a: (id - LNP.OBJ_SONG0) * st.lay.perBank + 1, b: Math.min(LNP.SONGS, (id - LNP.OBJ_SONG0 + 1) * st.lay.perBank) }));
const keyLabel = (s) => NOTE[s.root] + (s.scale === 2 ? "m" : s.scale === 1 ? "" : " " + SCALE[s.scale]);

// ---------------------------------------------------------------- header ---
function header() {
  document.documentElement.lang = lang;
  const p = $("pill"), s = conn ? conn.state : "off";
  p.className = "pill " + s;
  p.textContent = s === "ready" ? (backend.kind === "demo" ? "DEMO" : backend.kind === "emu" ? "EMU" : "USB") : s === "lost" ? "LOST" : s === "searching" ? "…" : "OFF";
  $("where").textContent = s === "ready" ? conn.name : s === "lost" ? T("stLost") : s === "searching" ? T("stSearching") : T("stOff");
  const L = s === "ready" && live && live.s;
  $("bpm").textContent = L ? L.bpm + " BPM" : "";
  if (L) {
    p.textContent = L.show ? "SHOW" : "REH"; p.className = "pill " + (L.show ? "show" : "ready");
    $("where").textContent = (L.setPos != null ? `${L.setPos + 1}/${L.setN} ` : "") + (partsShown(L) ? partName(L.song, L.part) : songName(L.song));
  }
  for (const b of $("tabs").children) { b.textContent = T("tab" + b.dataset.tab[0].toUpperCase() + b.dataset.tab.slice(1)); b.classList.toggle("on", b.dataset.tab === tab); }
}

// ------------------------------------------------------------ connection ---
function pickBackend(m) {
  const nat = nativeBackend();
  if (m === "usb") return nat.available() ? nat : webMidiBackend();
  if (m === "emu") return emuBackend();
  return demoBackend(demoUnit(location.search));
}
// the demo's unit (QA, ?unit=): fm1 (default, 9 x 3 songs), 141 (1.4.x: 2 x 14, v4), 20 (2.0: v5, lnp 2, sounds; ?v2 too), 21 (2.0 + the 2.1 words)
export function demoUnit(q) {
  const u = (/[?&]unit=(\w+)/.exec(q) || [])[1] || (/[?&]v2\b/.test(q) ? "20" : "fm1");
  return u === "21" ? { v2: true, v21: true, mock: { s3: 5, u2: true } } : u === "20" ? { v2: true, mock: { s3: 5, u2: true } } : u === "141" ? { mock: { s3: 4, u2: true } } : {};
}
function connect(m, fromClick) {
  if (conn) { conn.stop(); conn = null; }
  backend = pickBackend(m);
  if (m === "usb" && !backend.available()) { banner("noMidiHere", null, "warn"); backend = null; header(); render(); return; }
  if (m === "emu" && fromClick) { try { backend.launch(); } catch (e) { bannerErr(e); } }
  localStorage.setItem("lnp-app-mode", m);
  names.forget(); conn = new Connection(backend);
  conn.on("state", (s) => {
    header();
    if (backend && backend.kind === "emu" && s !== "ready") banner("emuHint", null, "warn", () => [h("button", { class: "small", onclick: openEmu }, T("openEmu"))]);
    else if (s === "lost") banner("stLost", null, "warn");
    else if (s === "searching" && conn.err && conn.err !== "noDevice") banner(conn.err, null, "warn");
    if (s !== "ready") render();
  });
  conn.on("ready", onReady);
  conn.on("status", onStatus);
  live = new LiveState(conn);
  live.on(() => {
    if (rc.rec && rc.rec.on && live.s && rc.rec.mark(recLabel(live.s), true) && tab === "rec") render();
    const hk = live.s ? live.s.page + "|" + live.s.level + "|" + live.s.show : "";
    if (hk !== hp.at) { hp.at = hk; if (hp.open && hp.view == null) { helpPoll(); helpRender(); } }   // (a push is 33 ms: the help only when the screen moved)
    header(); if (tab === "stage") render(); else if (tab === "perform" && !pf.touching && !pf.held.size) render(); });
  conn.start();
  if (fromClick) tab = "set";
  header(); render();
}
function openEmu() { if (backend && backend.kind === "emu") { try { backend.launch(); } catch (e) { bannerErr(e); } } else connect("emu", true); }
function disconnect() { pfReleaseAll(); if (conn) conn.stop(); conn = null; live = null; backend = null; localStorage.removeItem("lnp-app-mode"); header(); render(); }

// every connection: read the FM-1 (merged with what the app kept), then back it up. Nothing is written.
// Reading everything (BK_LIST) costs the FM-1 tens of ms of screen and buttons (Core Developer, 2026-12-06): it is
// done only when the FM-1 says it is stopped and not in SHOW; while it plays the app waits; with a firmware that does
// not say (no STATS, cmd 96) only when the person taps READ.
let needRead = false, backedConn = null;
const STATE_KEYS = ["waitStop", "playing", "showMode", "readPlaying", "readShow"];
let lastKey = null;
const stateBanner = () => STATE_KEYS.includes(lastKey) && !$("banner").hidden;
// (2.1) is this unit 2.1 or later? the demo says; a unit: see unitV21 (Core: how 2.1 tells itself)
function unitV21(c) {
  if (backend && backend.kind === "demo") return !!backend.v21;
  if (c.info && (c.info.rel >= 21 || c.info.lnp >= 3)) return true;   // (INFO's LIVEnPERF release byte, asked of Core)
  return c.info && c.info.lnp >= 2 ? null : false;                     // (a 2.0 or 2.1 unit: its screen names say which)
}
const SCREENS21 = new Set(["PRESETS", "BANKS", "BANK LIST", "SHOW BANK LIST", "PLACES", "BANK"]);
async function onReady() {
  const c = conn;
  { const v = unitV21(c); if (v != null) setW21(v); }   // (null: unknown, the last unit's words stay)
  banner(null);
  needRead = true;
  if (c.quiet) return readNow(c);
  if (c.dev) banner("waitStop", null, "warn");
  render();
}
function onStatus(d) {
  const c = conn;
  if (!c || !c.ready) return;
  if (c.quiet && stateBanner()) banner(null);              // (QA C2: the warning goes when the FM-1 stops / leaves SHOW)
  if (needRead && c.quiet) readNow(c);
  else if (!needRead && c.quiet && backedConn !== c && backingUp == null && !busy) autoBackup(c);
  else if (needRead && d) { banner("waitStop", null, "warn"); render(); }
}
async function readNow(c = conn, manual = false) {
  if (!c || !c.ready || busy) return;
  if (manual) try { await c.status(); } catch { /* unknown */ }
  if (c.dev && !c.quiet) { banner(c.dev.show ? "readShow" : "readPlaying", null, "warn"); return; }
  if (!c.dev && !confirm(T("readAsk"))) return;          // (state unknown: the person confirms it is stopped)
  banner(null);
  try {
    busy = "read";
    const r = await readMerged(c.rq, st, (f) => progress(f));
    progress(null); busy = null; needRead = false;
    conflicts = r.conflicts;
    if (conflicts.length) banner("conflict", { list: conflicts.map(objName).join(", ") }, "warn", () => [
      h("button", { class: "small", onclick: () => { takeDevice(st, conflicts); conflicts = []; changed(); banner(null); } }, T("takeFm1")),
      h("button", { class: "small ghost", onclick: () => { conflicts = []; banner(null); } }, T("keepMine"))]);
    else if (r.took.length) banner("took", { list: r.took.map(objName).join(", ") }, "ok");
    await saveWork(kv, st);
    render();
    await autoBackup(c, manual);
  } catch (e) { progress(null); busy = null; if (conn === c && c.ready) bannerErr(e); render(); }
}
async function autoBackup(c = conn, manual = false) {
  if (!c || !c.ready || backingUp != null) return;
  if (manual) try { await c.status(); } catch { /* unknown */ }
  if (!c.quiet && !(manual && !c.dev)) { if (manual) banner(c.dev && c.dev.show ? "readShow" : "readPlaying", null, "warn"); return; }
  if (manual && !c.dev && busy !== "read" && !confirm(T("readAsk"))) return;
  backingUp = 0; render();
  try {
    // (it stops if the music starts or SHOW comes on: the next quiet moment takes it again)
    const r = await hist.take(c.rq, c.info, c.name, (f) => { backingUp = f; renderSub(); }, async () => !(await c.stillQuiet()));
    lastSnap = r.snap; backedConn = c;
    if (c.info && c.info.lnp >= 2 || st.songs.some((x) => x && x.v5)) {   // (2.0: the sounds' names, while it is quiet)
      names.setUsers(await hist.objects(r.snap).catch(() => null));
      if (await names.fetch(c.rq, c.info, st.songs, () => c.stillQuiet())) render();
    }
    // (QA: songs made on the FM-1 after the app read it: the backup sees them; the app's copy follows, merged)
    const moved = r.snap.objects.filter((o) => WORK_IDS.includes(o.id) && (o.crc >>> 0) !== ((st.devCrc.get(o.id) ?? 0) >>> 0));
    if (moved.length && st.source === "device" && !busy) { backingUp = null; await readNow(c); return; }
  } catch (e) { if (c.ready && e.key !== "stopped") bannerErr(e); }
  finally { backingUp = null; render(); }
}

// ------------------------------------------------------------------- SET ---
function changed() { saveWork(kv, st).catch(console.error); render(); }
const setSlots = () => st.setobj.set.slot.filter((k) => st.songs[k] && st.songs[k].used);
function songChanged(k) {
  const { id, i, size: S } = st.songAt(k), base = st.base.get(id), cur = st.objectBytes(id);
  if (!base) return !!st.source;
  for (let j = i * S; j < (i + 1) * S; j++) if (cur[j] !== base[j]) return true;
  return false;
}
function renderSub() {
  const e = document.querySelector("#sub");
  if (!e) return;
  const n = setSlots().length;
  e.textContent = T(n === 1 ? "songs1" : "songsN", { n }) + " · " + (backingUp != null ? T("backingUp", { p: Math.round(backingUp * 100) }) : lastSnap ? T("backedAgo", { t: ago(lastSnap.seen || lastSnap.date) }) : T("notBacked"));
}
function viewSet() {
  const slots = setSlots(), lib = st.songs.filter((s) => s.used && !slots.includes(s.slot));
  const move = (i, d) => { const a = st.setobj.set.slot.slice(), j = i + d; if (j < 0 || j >= a.length) return; [a[i], a[j]] = [a[j], a[i]]; st.setobj.set.slot = a; changed(); };
  const nChanged = st.source ? st.changeCount() : 0;
  const canSend = conn && conn.ready && nChanged > 0 && !busy;
  return [
    h("h1", {}, T("setlist")), T("setSub") ? h("p", { class: "sub" }, T("setSub")) : null, h("p", { class: "sub", id: "sub" }),
    !st.source && !conn ? h("p", { class: "muted" }, T("choose")) : null,
    conn && conn.ready && needRead && !busy ? h("button", { class: "primary", style: "width:100%;margin-bottom:12px", onclick: () => readNow(conn, true) }, T("readFm1")) : null,
    st.source && !slots.length ? h("p", { class: "muted" }, T("emptySet")) : null,
    h("div", { class: "list" }, slots.map((k, i) => {
      const s = st.songs[k];
      return h("div", { class: "row" + (songChanged(k) ? " changed" : ""), onclick: ordering ? null : () => songSheet(k) },
        h("span", { class: "n" }, i + 1), h("span", { class: "nm" }, s.name || "S" + String(k + 1).padStart(2, "0")),
        ordering ? h("span", { class: "mv" },
          h("button", { title: T("up"), onclick: () => move(st.setobj.set.slot.indexOf(k), -1), disabled: i === 0 }, "▲"),
          h("button", { title: T("down"), onclick: () => move(st.setobj.set.slot.indexOf(k), 1), disabled: i === slots.length - 1 }, "▼"),
          h("button", { title: T("remove"), onclick: () => { st.setobj.set.slot = st.setobj.set.slot.filter((x) => x !== k); changed(); } }, "✕"))
          : [h("span", { class: "b" }, s.bpm), h("span", { class: "k" }, keyLabel(s))]);
    })),
    (ordering || !slots.length) && lib.length ? [h("h2", {}, T("library")), h("div", { class: "list" }, lib.map((s) =>
      h("div", { class: "row lib" }, h("span", { class: "nm" }, s.name || "S" + String(s.slot + 1).padStart(2, "0")), h("span", { class: "b" }, s.bpm),
        h("button", { class: "small", disabled: st.setobj.set.slot.length >= LNP.SETMAX, onclick: () => { st.setobj.set.slot = [...st.setobj.set.slot, s.slot]; changed(); } }, "+ " + T("add")))))] : null,
    st.source ? h("div", { class: "bar" },
      h("button", { class: "outline", onclick: () => { ordering = !ordering; render(); } }, ordering ? T("done") : T("order")),
      h("button", { class: "primary", disabled: !canSend, onclick: send }, nChanged ? T("sendN", { n: nChanged }) : T("send"))) : null,
  ];
}
async function send() {
  if (!conn || !conn.ready) { banner("offline", null, "warn"); return; }
  try { await conn.status(); } catch { /* unknown: the firmware answers rc 3 / 6 itself */ }   // (fresh: QA C3)
  if (conn.dev && !conn.quiet) { banner(conn.dev.show ? "showMode" : "playing", null, "warn"); return; }   // (not even asked)
  busy = "send"; render();
  try {
    await conn.write((rq) => st.send(rq, (f) => progress(f)));
    banner("sent", null, "ok");
    await saveWork(kv, st);
    autoBackup();
  } catch (e) {
    if (e.key === "changedOnDevice") banner("conflict", { list: (e.ids || []).map(objName).join(", ") }, "warn", () => [
      h("button", { class: "small", onclick: async () => { banner(null); busy = "send"; try { await conn.write((rq) => st.send(rq, progress, true)); banner("sent", null, "ok"); } catch (x) { bannerErr(x); } finally { busy = null; progress(null); saveWork(kv, st); render(); } } }, T("keepMine")),
      h("button", { class: "small ghost", onclick: async () => { banner(null); takeDevice(st, e.ids || []); await readMerged(conn.rq, st, progress); progress(null); changed(); } }, T("takeFm1"))]);
    else bannerErr(e);
  } finally { busy = null; progress(null); render(); }
}
// lyrics saved for another song, or for a name two songs share: not shown, said, and the person decides
function noteWarn(k, again) {
  const r = noteOf(k);
  if (r.state === "orphan") return h("div", { class: "banner warn" }, T("lyrOrphan", { name: r.name || "?" }),
    h("div", { class: "acts" }, h("button", { class: "small", onclick: () => { NT.adopt(notes, st.songs, k); saveNotes(); again(); } }, T("lyrAdopt")),
      h("button", { class: "small ghost", onclick: () => { delete notes[k]; saveNotes(); again(); } }, T("lyrDrop"))));
  if (r.state === "ambiguous") return h("div", { class: "banner warn" }, T("lyrAmbig"));
  // (QA E2: every song that shares its name is told, with lyrics or not)
  const nm = (st.songs[k].name || "").trim().toUpperCase();
  if (nm && st.songs.some((x, i) => i !== k && x.used && (x.name || "").trim().toUpperCase() === nm)) return h("div", { class: "banner warn" }, T("lyrDup"));
  return null;
}
function songSheet(k) {
  const s = st.songs[k], sh = $("sheet");
  const set = (f, v) => { s[f] = v; changed(); };
  const num = (f, lo, hi) => h("input", { type: "number", inputmode: "numeric", min: lo, max: hi, value: s[f],
    onchange: (e) => { const v = Math.max(lo, Math.min(hi, Math.round(+e.target.value || s[f]))); e.target.value = v; set(f, v); } });
  const close = () => { sh.hidden = true; sh.replaceChildren(); render(); };
  sh.replaceChildren(...[                                    // (QA E1: no "null" for an absent warning)
    h("div", { class: "hd" }, h("h1", {}, s.name || T("song")), h("button", { class: "small", onclick: close }, T("close"))),
    h("label", { class: "f" }, h("span", {}, T("name")), h("input", { value: s.name, maxlength: 12, autocapitalize: "characters",
      onchange: (e) => { const v = cleanName(e.target.value, 12).trim(); e.target.value = v; NT.renameNote(notes, k, v); saveNotes(); set("name", v); } })),
    h("div", { class: "grid2" },
      h("label", { class: "f" }, h("span", {}, T("bpm")), num("bpm", 40, 240)),
      h("label", { class: "f" }, h("span", {}, T("sig")), sel(SIG.map((x, i) => [i, x]), s.sig, (v) => set("sig", v)))),
    h("div", { class: "grid2" },
      h("label", { class: "f" }, h("span", {}, T("key")), sel(NOTE.map((x, i) => [i, x]), s.root, (v) => set("root", v))),
      h("label", { class: "f" }, h("span", {}, T("scale")), sel(SCALE.map((x, i) => [i, x]), s.scale, (v) => set("scale", v)))),
    h("label", { class: "f" }, h("span", {}, T("swing")), num("swing", 0, 100)),
    noteWarn(k, () => songSheet(k)),
    h("label", { class: "f" }, h("span", {}, T("notes")), h("textarea", { value: noteOf(k).text,
      oninput: (e) => { NT.setNote(notes, st.songs, k, e.target.value); saveNotes(); } })),
    h("p", { class: "hint" }, T("notesHint"))].filter(Boolean));
  sh.hidden = false;
}

// ----------------------------------------------------------------- STAGE ---
// Read only: what the FM-1 confirms (STATE.txt), the song data and lyrics from the app's copy. Nothing here sends.
// parts: gone from the units since 1.1 (only part 1 is used; 2.0 never reads 2..8): shown only on a 1.x song with more than one
function partsShown(L) {
  if (!L || L.sound !== undefined || L.song == null || !st.setobj.scn[L.song]) return false;
  return L.part > 0 || st.setobj.scn[L.song].filter((p) => p.used).length > 1;
}
function songName(slot) {
  const s = slot != null && st.songs[slot];
  return (s && s.used && s.name.trim()) || (slot != null ? T("slotName", { n: slot + 1 }) : "");
}
function partName(slot, k) {
  const sc = slot != null && st.setobj.scn[slot] && st.setobj.scn[slot][k];
  return (sc && sc.name.trim()) || "PART " + (k + 1);
}
// lyrics with sections: a line "[NAME]" starts the part of that name (or "[2]": part 2)
function sections(text, slot) {
  const out = [];
  let cur = { part: null, lines: [] };
  for (const line of String(text || "").split("\n")) {
    const m = line.match(/^\s*\[(.+?)\]\s*$/);
    if (m) {
      out.push(cur);
      const key = m[1].trim().toUpperCase();
      let part = /^\d+$/.test(key) ? +key - 1 : null;
      if (part == null) for (let k = 0; k < LNP.SCN; k++) if (partName(slot, k).toUpperCase() === key) { part = k; break; }
      cur = { part, title: m[1].trim(), lines: [] };
    } else cur.lines.push(line);
  }
  out.push(cur);
  return out.filter((x) => x.title || x.lines.some((l) => l.trim()));
}
// a line of chord symbols only (Dm, Bb, F#m7, Cmaj7, Dsus4, C/G, N.C.); "Final", "Baila", "Dame" are words (QA D2)
const CHORD = /^(?:[A-G](?:#|b)?(?:m|maj|min|dim|aug|sus|add|M)?\d*(?:(?:sus|add|maj|b|#)\d+)*(?:\/[A-G](?:#|b)?)?|N\.?C\.?|[|\-x%])$/;
const isChordLine = (l) => { const t = String(l).trim().split(/\s+/); return !!t[0] && t.every((w) => CHORD.test(w)); };
function viewStage() {
  if (!conn || !conn.ready) return [h("h1", {}, "STAGE"), h("p", { class: "muted" }, T("stageOff"))];
  const L = live && live.s;
  if (!L) return [h("h1", {}, "STAGE"), h("p", { class: "muted" }, live && live.supported === false ? T("stageNoFw") : T("stageWait"))];
  const sg = L.song != null ? st.songs[L.song] : null, slots = setSlots();
  const nParts = L.song != null ? Math.max(1, st.setobj.scn[L.song].filter((p) => p.used).length) : 1;
  const nr = L.song != null ? noteOf(L.song) : { text: "", state: "none" };
  const secs = sections(nr.text, L.song);
  const nextSlot = L.cue != null ? L.cue : L.setPos != null ? slots[L.setPos + 1] : null;
  const ns = nextSlot != null ? st.songs[nextSlot] : null;
  const dots = h("div", { class: "dots" }, [0, 1, 2, 3].map((i) => h("i", { class: L.playing && Math.floor(L.six / 4) === i ? "on" : "" })));
  const demo = backend && backend.kind === "demo" ? h("div", { class: "card demo" }, h("span", { class: "m" }, T("demoCtl")),
    h("div", { class: "acts" },
      h("button", { class: "small", onclick: () => (L.playing ? backend.sim.stop() : backend.sim.play()) }, L.playing ? "STOP" : "PLAY"),
      h("button", { class: "small", onclick: () => backend.sim.nextSong() }, T("demoNextSong")),
      h("button", { class: "small", onclick: () => backend.sim.toggleShow() }, L.show ? "REH" : "SHOW"),
      L.sound !== undefined ? [h("button", { class: "small", onclick: () => backend.sim.soundStep(1) }, T("demoSound")),
        h("button", { class: "small", onclick: () => backend.sim.drums() }, "DRUMS")] : null)) : null;
  const view = [
    dots,
    h("h1", { class: "big" }, sg ? sg.name || "S" + String(L.song + 1).padStart(2, "0") : "—"),
    h("p", { class: "sub" }, sg ? [partsShown(L) ? `${partName(L.song, L.part)} ${L.part + 1} / ${nParts}` : null, keyLabel(sg), SIG[sg.sig] || ""].filter(Boolean).join(" · ") : ""),
    h("div", { class: "card lyrics" }, secs.length ? secs.map((x) => h("div", { class: "sec" + (x.part === L.part ? " on" : ""), "data-part": x.part ?? "" },
      x.title ? h("div", { class: "st" }, x.title) : null, x.lines.map((l) => h("div", { class: isChordLine(l) ? "ch" : "ly" }, l || "\u00a0"))))
      : h("p", { class: "muted" }, L.song == null ? T("noSongOn") : nr.state === "orphan" || nr.state === "ambiguous" ? T("lyrHeld") : T("noLyrics"))),
    L.sound !== undefined ? soundCard(L, sg) : null,
    L.next != null && partsShown(L) ? h("div", { class: "card nx" }, h("span", { class: "m" }, T("nextPart")), h("b", {}, partName(L.song, L.next) + (L.barsLeft != null ? " · " + T(L.barsLeft === 1 ? "inBar1" : "inBars", { n: L.barsLeft }) : ""))) : null,
    ns ? h("div", { class: "card nx" }, h("span", { class: "m" }, T("nextSong")), h("b", {}, `${L.setPos != null && L.cue == null ? L.setPos + 2 + "/" + L.setN + "  " : ""}${ns.name}`), h("span", { class: "b" }, ns.bpm)) : null,
    demo,
  ];
  if (L.part !== lastPart) { lastPart = L.part; setTimeout(() => { const e = document.querySelector(".sec.on"); if (e) e.scrollIntoView({ behavior: "smooth", block: "center" }); }, 30); }
  return view;
}
// 2.0: the chosen sound (its place, of how many), the ones still sounding (▶), its layer (+), the drums' mute
function placeName(sg, p) {
  if (sg && sg.v5) return names.place(sg, p);                // (2.0: references, named by the USER banks or the unit)
  const d = sg && sg.snd && sg.snd[p];
  return (d && d.kind && d.name && d.name.trim()) || "";
}
function soundCard(L, sg) {
  const tag = (p) => String(p + 1).padStart(2, "0") + (placeName(sg, p) ? " " + placeName(sg, p) : "");
  return h("div", { class: "card nx snd" },
    h("span", { class: "m" }, T("sound")),
    h("b", {}, L.sound == null ? "—" : tag(L.sound) + (L.layer != null ? " + " + tag(L.layer) : "")),
    h("span", { class: "b" }, L.sound == null ? "" : T("ofN", { n: L.nSounds })),
    L.ringing.length ? h("div", { class: "ring" }, L.ringing.map((p) => "▶ " + tag(p)).join("   ")) : null,
    h("div", { class: "drums" + (L.drumsMuted ? " muted" : "") }, L.drumsMuted ? T("drumsMuted") : T("drumsOn")));
}
async function keepAwake(on) {
  const N = globalThis.Capacitor && globalThis.Capacitor.Plugins && globalThis.Capacitor.Plugins.LnpMidi;
  if (N && N.keepAwake) { N.keepAwake({ on: !!on }).catch(() => {}); return; }   // (the native app: the system's idle timer)
  try {
    if (on && !wake && navigator.wakeLock) { wake = await navigator.wakeLock.request("screen"); wake.addEventListener("release", () => { wake = null; }); }
    else if (!on && wake) { await wake.release(); wake = null; }
  } catch { wake = null; }
}

// --------------------------------------------------------------- PERFORM ---
// The phone as performance controls (package 1). Interpretive only: allowed in SHOW, nothing saved. Every hold is let
// go when the finger lifts, the touch is cancelled, the app goes to the background or the tab changes.
const pf = { x: 64, y: 0, dust: 0, base: null, touching: false, held: new Set(), snap: true, lastSent: {}, t: 0 };
function pfMap() { return st.source ? PF.mapFrom(st.setobj) : null; }
function pfSend(m, v, key) {
  if (!PF.usable(m) || !conn) return;
  if (key && pf.lastSent[key] === v) return;
  if (conn.midi(PF.msg(m, v)) && key) pf.lastSent[key] = v;
}
// the pedal map's actions (PUNCH, DROP, LATCH, MUTE, END) go paced: the FM-1 drops two pedal codes that come together
const pfPacer = new PF.Pacer((b) => { if (conn) conn.midi(b); });
function pfPedal(m, v) { if (PF.usable(m) && conn) pfPacer.push(m.code, PF.msg(m, v), v > 0); }
function pfReleaseAll() {
  const M = pfMap();
  for (const k of pf.held) if (M) pfPedal(M[k], 0);
  pfPacer.cut();
  pf.held.clear();
  document.querySelectorAll(".hold.on").forEach((e) => e.classList.remove("on"));
}
function viewPerform() {
  if (!conn || !conn.ready) return [h("h1", {}, "PERFORM"), h("p", { class: "muted" }, T("pfOff"))];
  const M = pfMap();
  if (!M || needRead) return [h("h1", {}, "PERFORM"), h("p", { class: "muted" }, T("pfRead"))];
  if (backend && backend.kind === "emu" && !backend.takesMidi) return [h("h1", {}, "PERFORM"), h("p", { class: "muted" }, T("pfNoEmu"))];
  const L = live && live.s;
  if (L && !pf.touching) { pf.x = L.filter; pf.y = L.space; pf.dust = L.dust; }
  const pad = h("div", { class: "xy" }, h("i", { class: "dot" }), h("span", { class: "lx" }, "FILTER"), h("span", { class: "ly" }, "SPACE"));
  const out = h("div", { class: "pfv" });
  const place = () => {
    const d = pad.firstChild; d.style.left = (pf.x / 127 * 100) + "%"; d.style.top = (100 - pf.y / 127 * 100) + "%";
    out.textContent = `FILTER ${pf.x - 64 > 0 ? "+" : ""}${pf.x - 64} · SPACE ${pf.y} · DUST ${pf.dust}`;
  };
  const at = (e) => {
    const r = pad.getBoundingClientRect();
    pf.x = Math.round(Math.max(0, Math.min(1, (e.clientX - r.left) / r.width)) * 127);
    pf.y = Math.round(Math.max(0, Math.min(1, 1 - (e.clientY - r.top) / r.height)) * 127);
    place();
    const now = performance.now();
    if (now - pf.t < 8) return;                                   // (about 120 messages a second at most per axis)
    pf.t = now; pfSend(M.filter, pf.x, "filter"); pfSend(M.space, pf.y, "space");
  };
  pad.addEventListener("pointerdown", (e) => {
    pad.setPointerCapture(e.pointerId); pf.touching = true;
    pf.base = L ? { x: L.filter, y: L.space } : pf.base || { x: pf.x, y: pf.y };   // (where SNAP BACK returns)
    at(e);
  });
  pad.addEventListener("pointermove", (e) => { if (pf.touching) at(e); });
  const up = () => {
    if (!pf.touching) return;
    pf.touching = false; pf.t = 0;
    if (pf.snap && pf.base) { pf.x = pf.base.x; pf.y = pf.base.y; place(); }
    pfSend(M.filter, pf.x, "filter"); pfSend(M.space, pf.y, "space");      // (the last place, never left behind by the throttle)
  };
  pad.addEventListener("pointerup", up); pad.addEventListener("pointercancel", up); pad.addEventListener("lostpointercapture", up);
  const dust = h("input", { type: "range", min: 0, max: 127, value: pf.dust, class: "dust",
    oninput: (e) => { pf.dust = +e.target.value; place(); pfSend(M.dust, pf.dust, "dust"); } });
  const hold = (k, label, lit) => {
    const b = h("button", { class: "hold " + k + (lit ? " lit" : ""), disabled: !PF.usable(M[k]) }, label);
    const on = (e) => { e.preventDefault(); b.setPointerCapture(e.pointerId); if (pf.held.has(k)) return; pf.held.add(k); b.classList.add("on"); pfPedal(M[k], 127); };
    const off = () => { if (!pf.held.has(k)) return; pf.held.delete(k); b.classList.remove("on"); pfPedal(M[k], 0); };
    b.addEventListener("pointerdown", on); b.addEventListener("pointerup", off); b.addEventListener("pointercancel", off); b.addEventListener("lostpointercapture", off);
    b.addEventListener("contextmenu", (e) => e.preventDefault());
    return b;
  };
  const tap = (k, label, lit) => h("button", { class: "tap " + (lit ? "lit" : ""), disabled: !PF.usable(M[k]),
    onclick: () => { pfPedal(M[k], 127); pfPedal(M[k], 0); } }, label);
  const v2 = !!(L && L.sound !== undefined);                  // (2.0: sounds, no tracks; the drums apart)
  const missing = ["filter", "space", "dust", "punch", "drop", "latch", ...(v2 ? ["sndm", "sndp", "stop"] : [])].filter((k) => !PF.usable(M[k]));
  setTimeout(place, 0);
  return [
    h("div", { class: "pfhd" }, h("h1", {}, "PERFORM"), h("label", { class: "snap" }, h("input", { type: "checkbox", checked: pf.snap, onchange: (e) => { pf.snap = e.target.checked; } }), " SNAP BACK")),
    pad, out,
    h("label", { class: "f" }, h("span", {}, "DUST"), dust),
    h("div", { class: "pfb" }, hold("punch", "PUNCH", L && L.punch), hold("drop", "DROP", L && L.drop)),
    h("p", { class: "hint" }, L ? "PUNCH: " + (PF.PUNCH_NAME[L.punchFx] || "?") : ""),
    h("div", { class: "pfb" }, tap("latch", "LATCH", L && L.latch), v2 ? null : tap("mute", "MUTE", L && L.mute), tap("end", "END", false)),
    v2 ? h("div", { class: "pfb" }, tap("sndm", T("pfPrev"), false), tap("sndp", T("pfNext"), false)) : null,
    v2 ? h("div", { class: "pfb" }, tap("stop", "STOP ▶", L.ringing.length > 0), tap("mute", "DRUMS", L.drumsMuted)) : null,
    missing.length ? h("p", { class: "hint" }, T("pfMissing", { list: missing.map((k) => ({ sndm: T("pfPrev"), sndp: T("pfNext"), stop: "STOP ▶" })[k] || k.toUpperCase()).join(", ") })) : null,
    h("p", { class: "hint" }, T("pfNote")),
  ];
}

// ---------------------------------------------------------------- BACKUP ---
async function viewBackup() {
  const all = await hist.list();
  const box = h("div", { class: "list" });
  if (!all.length) box.append(h("p", { class: "muted" }, T("noHistory")));
  all.forEach((s, i) => {
    const kb = Math.round(s.objects.reduce((a, o) => a + o.len, 0) / 1024);
    let sounds = false;
    box.append(h("div", { class: "card snap" },
      h("span", { class: "t" }, new Date(s.date).toLocaleString(lang === "es" ? "es-CL" : "en-US", { dateStyle: "medium", timeStyle: "short" }) + (i === 0 && conn && conn.ready ? " · " + T("current") : "")),
      h("span", { class: "m" }, [s.device, T("objects", { n: s.objects.length, kb })].filter(Boolean).join(" · ")),
      h("div", { class: "acts" },
        h("button", { class: "small", onclick: async () => download({ ...(await hist.toFile(s)), companion: { notes } }, `livenperf-backup-${new Date(s.date).toISOString().slice(0, 16).replace(/[:T]/g, "-")}.json`) }, T("saveFile")),
        i > 0 || !(conn && conn.ready) ? [
          h("label", { class: "small muted" }, h("input", { type: "checkbox", style: "width:auto;min-height:0", onchange: (e) => { sounds = e.target.checked; } }), " ", T("restoreSounds")),
          h("button", { class: "small outline", disabled: !(conn && conn.ready), onclick: () => doRestore(s, sounds) }, T("restore"))] : null)));
  });
  return [h("h1", {}, T("history")), h("p", { class: "sub" }, T("historyNote", { n: KEEP })),
    h("div", { class: "bar", style: "position:static" }, h("button", { disabled: !(conn && conn.ready) || backingUp != null, onclick: () => readNow(conn, true) }, T("backupNow"))), box];
}
async function doRestore(s, sounds) {
  try { await conn.status(); } catch { /* unknown */ }
  if (conn.dev && !conn.quiet) { banner(conn.dev.show ? "showMode" : "playing", null, "warn"); return; }
  if (!confirm(T("restoreAsk"))) return;
  busy = "restore";
  try {
    await autoBackup(conn, true);                             // (what the FM-1 has now is kept first)
    const m = await hist.objects(s);
    const keys = sounds ? ["gSongs", "gSounds", "gSamples"] : ["gSongs"];
    const out = await conn.write((rq) => restore(rq, m, keys, (f) => progress(f)));
    if (out.failed.length || out.skipped.length) banner("restoreFail", { list: [...out.failed, ...out.skipped].map((f) => f.id).join(", ") }, "warn");
    else banner("restoredOk", { n: out.written.length }, "ok");
    st.source = null;                                         // (the app's copy follows the FM-1 again)
    await readMerged(conn.rq, st, progress);
    await saveWork(kv, st);
    await autoBackup();
  } catch (e) { bannerErr(e); }
  finally { busy = null; progress(null); render(); }
}

// ------------------------------------------------------------------ MORE ---
function viewMore() {
  const can = webMidiBackend().available() || nativeBackend().available();
  return [
    h("h1", {}, T("title")), h("p", { class: "sub" }, T("version", { v: APP_VERSION + " · build 0c26aec6" })),
    h("div", { class: "conn" },
      conn ? [backend && backend.kind === "emu" && !conn.ready ? h("button", { class: "primary", onclick: openEmu }, T("openEmu")) : null,
        h("button", { onclick: disconnect }, T("disconnect"))] : [
        h("button", { class: "primary", onclick: () => connect("usb", true), disabled: !can }, T("connectUsb")),
        !can ? h("p", { class: "hint" }, T("noMidiHere")) : null,
        nativeBackend().available() ? null : h("button", { onclick: () => connect("emu", true) }, T("useEmu")),
        h("button", { onclick: () => connect("demo", true) }, T("useDemo"))],
      h("button", { onclick: shareSet, disabled: !st.source }, T("shareSet")),
      h("label", { class: "btn" }, h("button", { onclick: (e) => e.currentTarget.nextSibling.click(), style: "width:100%" }, T("openSet")),
        h("input", { type: "file", accept: ".json,application/json", hidden: true, onchange: openSet })),
      h("button", { onclick: () => { lang = lang === "en" ? "es" : "en"; localStorage.setItem("lnp-app-lang", lang); header(); if (bannerAgain) bannerAgain(); render(); } }, lang === "en" ? "Español" : "English")),
    h("p", {}, T("about")),
    h("p", {}, h("a", { href: "../manual/" }, T("manual")), " · ", h("a", { href: "../editor/" }, T("editor"))),
    h("p", { class: "hint" }, "LIVEnPERF · GPL-3.0 or MIT · © 2026 ARAMAR SpA"),
  ];
}
function download(obj, name) {
  const blob = new Blob([JSON.stringify(obj)], { type: "application/json" });
  const file = typeof File === "function" ? new File([blob], name, { type: "application/json" }) : null;
  if (file && navigator.canShare && navigator.canShare({ files: [file] })) { navigator.share({ files: [file] }).catch(() => {}); return; }
  const a = h("a", { href: URL.createObjectURL(blob), download: name });
  document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}
function shareSet() {
  const f = st.toFile();
  f.companion = { notes };
  download(f, "livenperf-setlist.json");
}
async function openSet(e) {
  const file = e.target.files[0]; e.target.value = "";
  if (!file) return;
  try {
    const f = JSON.parse(await file.text());
    if (!confirm(T("openAsk"))) return;
    st.fromFile(f, true);
    if (f.companion && f.companion.notes) { notes = { ...notes, ...NT.upgrade(f.companion.notes, st.songs) }; await saveNotes(); }
    await saveWork(kv, st);
    tab = "set"; banner("opened", null, "ok"); header(); render();
  } catch { banner("badFile", null, "err"); }
}


// ------------------------------------------------------------------- REC ---
// Package 3 REHEARSAL: records the unit's USB audio (an audio input of the phone / computer) with markers from the
// live state, and a tuner on the phone's microphone. Nothing is sent to the unit.
const rc = { takes: null, rec: null, stream: null, ctx: null, an: [], dev: localStorage.getItem("lnp-rec-dev") || "",
  devs: [], open: null, url: null, err: null, raf: 0, tuner: null, a4: +(localStorage.getItem("lnp-a4") || 440), est: null };
const recOk = () => !!(navigator.mediaDevices && navigator.mediaDevices.getUserMedia && globalThis.MediaRecorder);
function recLabel(L) {
  if (!L) return "";
  if (!L.playing) return "STOP";
  return songName(L.song) + (partsShown(L) ? " · " + partName(L.song, L.part) : "");
}
async function recDevices() {
  try { rc.devs = (await navigator.mediaDevices.enumerateDevices()).filter((d) => d.kind === "audioinput"); } catch { rc.devs = []; }
  return rc.devs;
}
function audioOpts(id) {
  return { audio: { ...(id ? { deviceId: { exact: id } } : {}), echoCancellation: false, noiseSuppression: false, autoGainControl: false,
    channelCount: { ideal: 2 }, sampleRate: { ideal: 48000 } } };
}
// the unit's audio input: the one chosen before, else the one whose name is the unit's, else the default (asked once)
async function recOpen() {
  if (rc.stream) return rc.stream;
  rc.err = null;
  let id = rc.dev;
  try {
    if (!id || !(await recDevices()).some((d) => d.deviceId === id)) {
      let tmp = null;
      if (!(await recDevices()).some((d) => d.label)) tmp = await navigator.mediaDevices.getUserMedia(audioOpts(""));
      const ds = await recDevices(), fm = ds.find((d) => RC.AUDIO_PORT.test(d.label));
      id = fm ? fm.deviceId : "";
      if (tmp && !fm) { rc.stream = tmp; recMeter(); return tmp; }
      if (tmp) tmp.getTracks().forEach((t) => t.stop());
    }
    rc.stream = await navigator.mediaDevices.getUserMedia(audioOpts(id));
    await recDevices();
    rc.stream.getTracks().forEach((t) => { t.onended = () => { if (rc.stream && rc.stream.getTracks().includes(t)) recLost(); }; });
    recMeter();
    return rc.stream;
  } catch (e) { rc.err = e && e.name === "NotAllowedError" ? T("recDenied") : T("recNoInput"); recClose(); throw e; }
}
function recClose() {
  if (rc.rec && rc.rec.on) return;                       // (never while recording)
  if (rc.stream) rc.stream.getTracks().forEach((t) => t.stop());
  rc.stream = null; rc.an = [];
  if (rc.ctx) { rc.ctx.close().catch(() => {}); rc.ctx = null; }
}
function recMeter() {
  try {
    rc.ctx = rc.ctx || new AudioContext();
    rc.ctx.resume().catch(() => {});                       // (created after an await: some browsers start it suspended)
    const src = rc.ctx.createMediaStreamSource(rc.stream), n = Math.min(2, (rc.stream.getAudioTracks()[0].getSettings().channelCount) || 2);
    const split = rc.ctx.createChannelSplitter(2); src.connect(split);
    rc.an = [];
    for (let c = 0; c < n; c++) { const a = rc.ctx.createAnalyser(); a.fftSize = 1024; split.connect(a, c); rc.an.push(a); }
  } catch { rc.an = []; }
  recLoop();
}
function recLoop() {
  cancelAnimationFrame(rc.raf);
  const buf = new Float32Array(1024);
  const step = () => {
    const box = document.getElementById("recmeter");
    if (!box) { rc.raf = 0; return; }
    const bars = box.children;
    rc.an.forEach((a, i) => {
      a.getFloatTimeDomainData(buf);
      let pk = 0; for (const v of buf) pk = Math.max(pk, Math.abs(v));
      const db = pk > 0 ? 20 * Math.log10(pk) : -90, w = Math.max(0, Math.min(1, (db + 60) / 60));
      if (bars[i]) { bars[i].firstChild.style.width = (w * 100) + "%"; bars[i].classList.toggle("clip", pk >= 0.99); }
    });
    const t = document.getElementById("rectime");
    if (t && rc.rec && rc.rec.on) t.textContent = RC.fmtTime(rc.rec.elapsed);
    rc.raf = requestAnimationFrame(step);
  };
  rc.raf = requestAnimationFrame(step);
}
async function recStart() {
  try {
    if (rc.tuner) tunerStop();
    const stream = await recOpen();
    rc.rec = new RC.Recorder({ takes: rc.takes, stream });
    rc.rec.onerror = () => banner("recFail", null, "err");
    const L = live && live.s, s = L && L.song != null && st.songs[L.song];
    await rc.rec.start((s && s.used && s.name.trim()) || "");
    if (L) rc.rec.mark(recLabel(L), true);
    keepAwake(true);
  } catch (e) { console.error(e); if (!rc.err) banner("recFail", null, "err"); rc.rec = null; }
  render();
}
async function recStop() {
  if (!rc.rec) return;
  const t = await rc.rec.stop().catch(() => null);
  rc.rec = null; keepAwake(tab === "stage");
  if (t) rc.open = t.id;
  render();
}
function recLost() {                                     // the unit's audio went away (cable out): what was taken is kept
  if (rc.rec && rc.rec.on) { recStop(); banner("recLost", null, "warn"); }
  else { rc.stream = null; rc.an = []; if (tab === "rec") render(); }
}
async function recShare(t) {
  const blob = await rc.takes.blob(t.id), name = RC.Takes.fileName(t);
  const file = new File([blob], name, { type: blob.type });
  try { if (navigator.canShare && navigator.canShare({ files: [file] })) { await navigator.share({ files: [file], title: name }); return; } }
  catch (e) { if (e && e.name === "AbortError") return; }
  const a = h("a", { href: URL.createObjectURL(blob), download: name }); document.body.append(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 60000);
}
// the tuner: the phone's own microphone (the default input), never while recording
async function tunerStart() {
  try {
    const stream = await navigator.mediaDevices.getUserMedia({ audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false } });
    const ctx = new AudioContext(), src = ctx.createMediaStreamSource(stream), an = ctx.createAnalyser();
    ctx.resume().catch(() => {});
    an.fftSize = 4096; src.connect(an);
    rc.tuner = { stream, ctx, an, hist: [], raf: 0, t: 0 };
    const buf = new Float32Array(an.fftSize);
    const step = (now) => {
      const tu = rc.tuner, box = document.getElementById("tuner");
      if (!tu) return;
      if (!box) { tunerStop(); return; }
      if (now - tu.t > 80) {
        tu.t = now; an.getFloatTimeDomainData(buf);
        const r = PT.detect(buf, ctx.sampleRate);
        if (r) { tu.hist.push(r.freq); if (tu.hist.length > 3) tu.hist.shift(); } else tu.hist = [];
        const f = tu.hist.length ? [...tu.hist].sort((a, b) => a - b)[tu.hist.length >> 1] : 0;
        const n = f ? PT.noteOf(f, rc.a4) : null;
        box.querySelector(".tn").textContent = n ? n.name : "–";
        box.querySelector(".to").textContent = n ? n.octave : "";
        box.querySelector(".tc").textContent = n ? (n.cents > 0 ? "+" : "") + n.cents + "¢ · " + f.toFixed(1) + " Hz" : T("tunerPlay");
        const nd = box.querySelector(".needle");
        nd.style.left = (50 + (n ? Math.max(-50, Math.min(50, n.cents)) : 0)) + "%";
        box.classList.toggle("in", !!n && Math.abs(n.cents) <= 3);
      }
      tu.raf = requestAnimationFrame(step);
    };
    rc.tuner.raf = requestAnimationFrame(step);
  } catch (e) { banner(e && e.name === "NotAllowedError" ? "recDenied" : "recNoInput", null, "err"); rc.tuner = null; }
  render();
}
function tunerStop() {
  const tu = rc.tuner; rc.tuner = null;
  if (!tu) return;
  cancelAnimationFrame(tu.raf); tu.stream.getTracks().forEach((t) => t.stop()); tu.ctx.close().catch(() => {});
}
async function viewRec() {
  if (!rc.takes) rc.takes = new RC.Takes(kv);
  if (!recOk()) return [h("h1", {}, "REC"), h("p", { class: "muted" }, T("recNoApi"))];
  const on = !!(rc.rec && rc.rec.on), L = live && live.s;
  const list = await rc.takes.list();
  if (navigator.storage && navigator.storage.estimate) navigator.storage.estimate().then((e) => { rc.est = e; const x = document.getElementById("recspace"); if (x) x.textContent = recSpace(); }).catch(() => {});
  const devSel = rc.devs.some((d) => d.label) ? h("select", { disabled: on, onchange: (e) => { rc.dev = e.target.value; localStorage.setItem("lnp-rec-dev", rc.dev); recClose(); recOpen().then(render, render); } },
    rc.devs.map((d) => h("option", { value: d.deviceId, selected: rc.stream && rc.stream.getAudioTracks()[0] && rc.stream.getAudioTracks()[0].getSettings().deviceId === d.deviceId }, d.label || d.deviceId.slice(0, 8)))) : null;
  const unitIn = rc.devs.find((d) => RC.AUDIO_PORT.test(d.label));
  const meter = h("div", { id: "recmeter", class: "meter" }, (rc.an.length ? rc.an : [0]).map(() => h("div", { class: "lvl" }, h("i"))));
  if (rc.stream) setTimeout(recLoop, 0);
  const head = [
    h("h1", {}, "REC"),
    h("p", { class: "sub" }, T("recSub")),
    rc.err ? h("p", { class: "hint err" }, rc.err) : null,
    rc.stream ? [h("label", { class: "f" }, h("span", {}, T("recInput")), devSel), unitIn || !rc.devs.some((d) => d.label) ? null : h("p", { class: "hint" }, T("recNoUnit")), meter]
      : h("button", { class: "outline", onclick: () => recOpen().then(render, render) }, T("recListen")),
    h("div", { class: "recbar" },
      on ? h("button", { class: "rec on", onclick: recStop }, "■ " + T("recStop")) : h("button", { class: "rec", onclick: recStart }, "● REC"),
      h("span", { id: "rectime", class: "rt" }, on ? RC.fmtTime(rc.rec.elapsed) : ""),
      on ? h("button", { class: "small outline", onclick: () => { const m = rc.rec.mark(T("recMarkN", { n: rc.rec.take.marks.filter((x) => !x.auto).length + 1 })); if (m) render(); } }, T("recMark")) : null),
    on ? h("p", { class: "hint" }, (L ? recLabel(L) + " · " : "") + T("recKeep")) : null,
    on && rc.rec.take.marks.length ? h("p", { class: "hint" }, rc.rec.take.marks.map((m) => RC.fmtTime(m.t) + " " + m.label).join("  ·  ")) : null,
  ];
  const box = h("div", { class: "list" });
  if (!list.length) box.append(h("p", { class: "muted" }, T("recNone")));
  for (const t of list) {
    if (on && t.id === rc.rec.take.id) continue;
    const open = rc.open === t.id, when = new Date(t.at).toLocaleString(lang === "es" ? "es-CL" : "en-US", { dateStyle: "medium", timeStyle: "short" });
    const card = h("div", { class: "card take" + (open ? " open" : "") },
      h("div", { class: "row", onclick: () => { rc.open = open ? null : t.id; render(); } },
        h("button", { class: "star" + (t.fav ? " on" : ""), onclick: async (e) => { e.stopPropagation(); await rc.takes.fav(t.id, !t.fav); render(); } }, t.fav ? "★" : "☆"),
        h("span", { class: "t" }, t.title || T("recUntitled")),
        h("span", { class: "m" }, when + " · " + (t.done ? RC.fmtTime(t.dur) : T("recRecovered")) + (t.marks.length ? " · " + T(t.marks.length === 1 ? "recMarks1" : "recMarks", { n: t.marks.length }) : ""))));
    if (open) {
      const audio = h("audio", { controls: true, preload: "metadata" });
      rc.takes.blob(t.id).then((b) => { if (rc.url) URL.revokeObjectURL(rc.url); rc.url = URL.createObjectURL(b); audio.src = rc.url; });
      audio.addEventListener("loadedmetadata", () => {         // (a recorder's WebM has no length: scanned once, then seeking works)
        if (audio.duration !== Infinity) return;
        const back = () => { audio.removeEventListener("durationchange", back); audio.currentTime = 0; };
        audio.addEventListener("durationchange", back); audio.currentTime = 1e9;
      }, { once: true });
      card.append(audio,
        t.marks.length ? h("div", { class: "marks" }, t.marks.map((m) => h("button", { class: "small outline" + (m.auto ? "" : " mine"), onclick: () => { audio.currentTime = m.t / 1000; audio.play().catch(() => {}); } }, RC.fmtTime(m.t) + " " + m.label))) : null,
        h("label", { class: "f" }, h("span", {}, T("recTitle")), h("input", { value: t.title || "", maxlength: 60, onchange: async (e) => { await rc.takes.rename(t.id, e.target.value); render(); } })),
        h("div", { class: "acts" },
          h("button", { class: "small", onclick: () => recShare(t) }, T("recShare")),
          h("button", { class: "small outline", onclick: async () => { if (confirm(T("recDelAsk", { t: t.title || when }))) { await rc.takes.del(t.id); rc.open = null; render(); } } }, T("recDel"))));
    }
    box.append(card);
  }
  const tuner = rc.tuner
    ? h("div", { id: "tuner", class: "card tuner" },
        h("div", { class: "tnote" }, h("span", { class: "tn" }, "–"), h("span", { class: "to" })),
        h("div", { class: "scale" }, h("i", { class: "needle" }), h("i", { class: "mid" })),
        h("p", { class: "tc" }, T("tunerPlay")),
        h("div", { class: "acts" },
          h("button", { class: "small outline", onclick: () => { rc.a4 = Math.max(430, rc.a4 - 1); localStorage.setItem("lnp-a4", rc.a4); render(); } }, "−"),
          h("span", { class: "m" }, "A4 = " + rc.a4 + " Hz"),
          h("button", { class: "small outline", onclick: () => { rc.a4 = Math.min(450, rc.a4 + 1); localStorage.setItem("lnp-a4", rc.a4); render(); } }, "+"),
          h("button", { class: "small", onclick: () => { tunerStop(); render(); } }, T("tunerOff"))))
    : h("button", { class: "outline", disabled: on, onclick: tunerStart }, T("tunerOn"));
  return [head, h("h2", {}, T("recTakes")), box, h("p", { id: "recspace", class: "hint" }, recSpace()), h("h2", {}, T("tuner")), tuner, h("p", { class: "hint" }, T("tunerNote"))];
}
function recSpace() {
  const e = rc.est;
  if (!e || !e.quota) return "";
  return T("recSpace", { used: Math.round((e.usage || 0) / 1048576), free: Math.round((e.quota - (e.usage || 0)) / 1048576), min: Math.round((e.quota - (e.usage || 0)) / 1440000) });
}


// ------------------------------------------------------------------ HELP ---
// Package 5 DISCOVER: the "?" in the header opens the manual's page of the screen the FM-1 shows now (the manual's
// "Every screen" annex, Marketing's text, built into help.json), all the screens to browse, and a first-use tour.
const hp = { data: null, open: false, view: null, screen: null, timer: 0, at: null, tour: -1 };
const NATIVE = !!nativeBackend().available();
const WEB_BASE = "https://jimmhyaraya.github.io/livenperf/";
const manualUrl = () => (NATIVE ? WEB_BASE : "../") + (lang === "es" ? "manual/es/" : "manual/");
async function helpData() {
  if (!hp.data) { try { hp.data = await (await fetch("help.json?v=0c26aec6")).json(); } catch { hp.data = { en: [], es: [] }; } }
  return hp.data;
}
function helpWhere() {
  const L = live && live.s, ready = conn && conn.ready;
  if (!ready || !L) return null;
  return HL.locate(hp.data.en, { screen: hp.screen, stage: L.page == null, show: L.show, level: L.level });
}
async function helpPoll() {
  if (!hp.open || !conn || !conn.ready) return;
  const t = await readScreen(conn);
  if (t && SCREENS21.has(t) && !w21) { setW21(true); render(); }   // (only 2.1 says these)
  if (t !== hp.screen) { hp.screen = t; if (hp.open && hp.view == null) helpRender(); }
}
async function helpOpen(on) {
  hp.open = on; hp.view = null; clearInterval(hp.timer);
  $("help").hidden = !on;
  if (!on) return;
  await helpData();
  hp.screen = null; helpPoll();
  hp.timer = setInterval(helpPoll, 1000);
  helpRender();
}
function helpEntry(n) {
  const e = HL.byN(hp.data[lang] || hp.data.en, n) || HL.byN(hp.data.en, n);
  if (!e) return null;
  return h("div", { class: "hentry" },
    h("h2", {}, e.title + (e.sub ? " · " + e.sub : "")), h("p", { class: "m" }, e.grp),
    e.img ? h("img", { src: "help-img/" + e.img, alt: e.title, loading: "lazy" }) : null,
    h("p", {}, e.text));
}
function helpRender() {
  const box = $("help");
  if (!hp.open || !hp.data) return;
  const list = hp.data[lang] || hp.data.en, L = live && live.s;
  const close = h("button", { class: "small outline hclose", onclick: () => helpOpen(false) }, "✕");
  let now;
  if (hp.view != null) now = [h("button", { class: "small outline", onclick: () => { hp.view = null; helpRender(); } }, "‹ " + T("helpBack")), helpEntry(hp.view)];
  else {
    const w = helpWhere();
    const status = !(conn && conn.ready) ? T("helpOff") : !live || live.supported === false ? T("helpNoState")
      : w && w.exact ? T("helpFollow") : T("helpLevel");
    now = [h("p", { class: "hint" }, status)];
    if (w && w.n) now.push(helpEntry(w.n));
    else if (w && w.group) now.push(h("h2", {}, (list.find((x) => w.ns.includes(x.n)) || {}).grp || w.group),
      h("div", { class: "hlist" }, w.ns.map((n) => { const e = HL.byN(list, n); return e && h("button", { class: "small outline", onclick: () => { hp.view = n; helpRender(); } }, e.title); })));
    if (backend && backend.kind === "demo" && conn && conn.ready) now.push(h("label", { class: "f" }, h("span", {}, T("helpDemoScreen")),
      h("select", { onchange: (e) => { backend.sim.screen = e.target.value || null; helpPoll(); } },
        [h("option", { value: "" }, "STAGE")].concat(hp.data.en.map((e) => h("option", { value: e.title, selected: backend.sim.screen === e.title }, e.title))))));
  }
  const groups = [];
  for (const e of list) { let g = groups[groups.length - 1]; if (!g || g.name !== e.grp) groups.push(g = { name: e.grp, items: [] }); g.items.push(e); }
  box.replaceChildren(h("div", { class: "hsheet" },
    h("div", { class: "hhead" }, h("h1", {}, T("help")), close),
    ...[now].flat(2).filter(Boolean),
    h("h2", {}, T("helpAll")),
    ...groups.map((g) => h("details", {}, h("summary", {}, g.name), h("div", { class: "hlist" }, g.items.map((e) => h("button", { class: "small outline", onclick: () => { hp.view = e.n; helpRender(); box.scrollTop = 0; } }, e.title))))),
    h("div", { class: "acts" },
      h("a", { class: "btn small", href: manualUrl(), target: "_blank", rel: "noopener" }, T("helpManual")),
      NATIVE ? null : h("a", { class: "btn small outline", href: "../emu/", target: "_blank", rel: "noopener" }, T("helpEmu")),
      h("button", { class: "small outline", onclick: () => { helpOpen(false); tourShow(0); } }, T("tourAgain")))));
}
// the first-use tour: four cards, once (MORE has it again)
const TOUR = ["tour1", "tour2", "tour3", "tour4"];
function tourShow(i) {
  hp.tour = i;
  const box = $("help");
  if (i < 0 || i >= TOUR.length) { box.hidden = true; localStorage.setItem("lnp-tour", "1"); return; }
  box.hidden = false;
  box.replaceChildren(h("div", { class: "hsheet tour" },
    h("img", { class: "tpick", src: "pick.svg", alt: "", width: 48, height: 48 }),
    h("p", { class: "m" }, (i + 1) + " / " + TOUR.length),
    h("h1", {}, T(TOUR[i] + "t")),
    h("p", {}, T(TOUR[i])),
    i === TOUR.length - 1 && !NATIVE ? h("p", {}, h("a", { href: "../emu/", target: "_blank", rel: "noopener" }, T("helpEmu"))) : null,
    h("div", { class: "acts" },
      h("button", { class: "small outline", onclick: () => tourShow(-1) }, T("tourSkip")),
      h("button", { class: "small primary", onclick: () => tourShow(i + 1) }, i === TOUR.length - 1 ? T("tourDone") : T("tourNext")))));
}

// ---------------------------------------------------------------- render ---
let renderN = 0;
async function render() {
  const n = ++renderN, main = $("main");
  const v = tab === "perform" ? viewPerform() : tab === "stage" ? viewStage() : tab === "set" ? viewSet() : tab === "rec" ? await viewRec() : tab === "backup" ? await viewBackup() : viewMore();
  if (n !== renderN) return;
  main.replaceChildren(...[v].flat(3).filter(Boolean));
  renderSub();
}

// ------------------------------------------------------------------ start ---
async function main() {
  try { kv = await idbKv(); } catch { kv = memoryKv(); }
  keepStorage();
  hist = new History(kv);
  if (await loadWork(kv, st) && st.dirty) banner("restored", null, "ok");
  notes = NT.upgrade((await kv.get("notes")) || {}, st.songs);     // (after the working copy: old notes take its names)
  lastSnap = await hist.last();
  if (lastSnap) names.setUsers(await hist.objects(lastSnap).catch(() => null));
  for (const b of $("tabs").children) b.onclick = () => {
    pfReleaseAll(); tab = b.dataset.tab; ordering = false; lastPart = null; keepAwake(tab === "stage" || !!(rc.rec && rc.rec.on));
    if (tab !== "rec") { tunerStop(); recClose(); }            // (the microphone is let go when REC is left, except while recording)
    header(); render();
  };
  // the browser gives no event when the phone wakes up with the cable already out: look again then
  for (const ev of ["pagehide", "blur"]) window.addEventListener(ev, pfReleaseAll);
  document.addEventListener("visibilitychange", () => { if (document.hidden) pfReleaseAll(); if (!document.hidden) { if (conn && !conn.ready) conn.look(true); if (tab === "stage" || (rc.rec && rc.rec.on)) keepAwake(true); } });
  setInterval(renderSub, 30000);
  $("helpbtn").onclick = () => helpOpen(!hp.open);
  if (!localStorage.getItem("lnp-tour")) setTimeout(() => tourShow(0), 300);
  header();
  const m = mode();
  if (m) connect(m, false);                                  // (the emulator: its window needs a click, offered in the banner)
  else if (!st.source) tab = "more";
  header(); render();
}
main();
