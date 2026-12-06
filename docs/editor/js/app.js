// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF editor: the page. One working copy (js/store.js), drawn again after each structural change.
import { STR } from "./i18n.js?v=4cc5a306";
import { Store } from "./store.js?v=4cc5a306";
import { patDur, patSteps, songToNp, P_AT, AT_DEST, atPack, atUnpack } from "./format.js?v=4cc5a306";
import { LNP, NOTE, SCALE, SIG, AMODE, SDIV, SCOL, SCOLN, DRUM_LANE, PED_ACTION, QUANT, defaultScene, emptySong, cleanName } from "./format.js?v=4cc5a306";
import { FAD_DEST, FAD_GLOBAL, FAD_SOUND, FAD_CC, fadFactory } from "./format.js?v=4cc5a306";
import { hasWebMidi, openUsb, openEmu, openDemo } from "./transport.js?v=4cc5a306";
import * as BK from "./backup.js?v=4cc5a306";
import { SoundEditor, groupsFor } from "./sound.js?v=4cc5a306";

export const EDITOR_VERSION = "0.4.0";
const $ = (id) => document.getElementById(id);
let lang = localStorage.getItem("lnp-ed-lang") || "en";   // (Jim: English by default; Spanish only when chosen)
const T = (k, vars) => { let s = STR[lang][k] ?? STR.en[k] ?? k; if (vars && typeof s === "string") for (const [a, b] of Object.entries(vars)) s = s.replace(`{${a}}`, b); return s; };
function h(tag, attrs = {}, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs || {})) {
    if (v == null || v === false) continue;
    if (k.startsWith("on")) e.addEventListener(k.slice(2), v);
    else if (k === "class") e.className = v;
    else if (k === "style") e.setAttribute("style", v);
    else if (k in e && k !== "list") e[k] = v;
    else e.setAttribute(k, v === true ? "" : v);
  }
  for (const c of kids.flat()) if (c != null && c !== false) e.append(c.nodeType ? c : String(c));
  return e;
}
const opt = (v, label, sel) => h("option", { value: v, selected: v === sel }, label);
const sel = (vals, cur, onchange, attrs = {}) => h("select", { onchange: (e) => onchange(+e.target.value), ...attrs }, vals.map(([v, l]) => opt(v, l, cur)));

const st = new Store();
let dev = null, tab = "set", cur = null, busy = false;   // cur: the song shown (slot)
const keyLabel = (s) => NOTE[s.root] + (s.scale === 2 ? "m" : s.scale === 1 ? "" : " " + SCALE[s.scale]);
const objName = (id) => (id === LNP.OBJ_SETLIST ? T("setObj") : id >= LNP.OBJ_SONG0 && id < LNP.OBJ_SONG0 + LNP.BANKS ? `S${String((id - LNP.OBJ_SONG0) * 3 + 1).padStart(2, "0")}-S${String((id - LNP.OBJ_SONG0) * 3 + 3).padStart(2, "0")}`
  : id === 1 ? T("oSettings") : id <= 5 ? T("oProject", { x: "ABCD"[id - 2] }) : id <= 7 ? T("oPresets", { n: id - 5 }) : id === 8 ? T("oFm6") : id === 9 ? T("oSyn")
  : id === 10 ? T("oMidi") : id === 11 ? T("oTheme") : id === 50 ? T("oFav") : "USR" + (id - 31));
const slotLabel = (k) => "S" + String(k + 1).padStart(2, "0");

// ------------------------------------------------------------- messages ---
let said = null;                                       // (the last message, said again in the other language)
function say(text, kind = "", again) { const m = $("msg"); said = again || null; m.textContent = text; m.className = "banner " + kind; m.hidden = !text; }
const sayK = (k, vars, kind = "") => say(T(k, vars), kind, () => sayK(k, vars, kind));
function sayErr(e) {
  console.error(e);
  const k = e && e.key;
  if (k === "read") say(T("read_", { d: e.message }), "err");
  else if (k && STR.en[k]) sayK(k, { d: e.message }, k === "playing" || k === "showMode" ? "warn" : "err");
  else say(T("write", { d: (e && e.message) || e }), "err");
}
function progress(f) { const p = $("prog"); p.hidden = f == null; if (f != null) p.firstChild.style.width = Math.round(f * 100) + "%"; }

// --------------------------------------------------------------- header ---
function header() {
  document.documentElement.lang = lang;
  for (const e of document.querySelectorAll("[data-t]")) e.textContent = T(e.dataset.t);
  $("bLang").textContent = T("lang");
  const s = $("status");
  s.textContent = dev ? T("connectedTo", { name: dev.name }) : st.source === "file" ? T("fromFile") : T("notConnected");
  s.className = "pill" + (dev ? " on" : "");
  $("bOff").hidden = !dev;
  for (const id of ["bUsb", "bEmu", "bDemo"]) $(id).hidden = !!dev;
  $("bRead").disabled = !dev || busy;
  const n = st.changeCount();
  $("bSend").disabled = !dev || busy || !n;
  $("bSend").textContent = n ? T("sendN", { n }) : T("send");
  $("nomidi").hidden = hasWebMidi();
  for (const b of $("tabs").children) b.classList.toggle("on", b.dataset.tab === tab);
}
const touched = () => header();                       // a value changed: only the counts

// ------------------------------------------------------------ connecting ---
async function connect(how) {
  if (busy) return;
  busy = true; header();
  try {
    const onLost = () => { dev = null; say(T("noDevice"), "err"); header(); };
    dev = how === "usb" ? await openUsb({ onLost }) : how === "emu" ? await openEmu({ onWaiting: () => sayK("emuWaiting", null, "warn"), onRestart: () => sayK("emuRestarted", null, "warn") }) : await openDemo({ board: new URLSearchParams(location.search).get("board") === "1" ? 1 : 0 });
    if (how === "demo") sayK("demoNote", null, "ok"); else say("");
    busy = false;
    await read(true, st.dirty && !confirm(T("confirmRead")));   // (keep: changes not sent stay, compared with this device)
  } catch (e) { dev = null; sayErr(e); }
  finally { busy = false; header(); }
}
function disconnect() { if (dev && st.dirty && !confirm(T("unsaved"))) return; const d0 = dev; sq(async () => { await soundClose1(); if (d0) d0.close(); }); dev = null; fadNames = null; say(""); render(); }
async function read(force, keep = false) {
  if (!dev || busy) return;
  if (!force && st.dirty && !confirm(T("confirmRead"))) return;
  await sq(soundClose1);
  busy = true; header(); sayK("reading"); progress(0);
  try {
    await st.read(dev.rq, progress, keep);
    const used = st.songs.filter((s) => s.used).length;
    if (st.bad.size) sayK("badObjects", { list: [...st.bad].map(objName).join(", ") }, "err");
    else sayK("readOk", { songs: used, set: st.setobj.set.slot.length }, "ok");
    if (cur == null || !st.songs[cur].used) cur = st.setobj.set.slot[0] ?? st.songs.findIndex((s) => s.used);
    if (cur < 0) cur = null;
  } catch (e) { if (!e.key) e.key = "read"; sayErr(e); }   // (QA: a read that fails is said as a read, not a send)
  finally { busy = false; progress(null); render(); }
}
async function send() {
  if (!dev || busy) return;
  busy = true; header(); sayK("sending"); progress(0);
  try {
    const n = st.changeCount();
    let ids;
    try { ids = await st.send(dev.rq, progress); }
    catch (e) {
      if (e.key !== "changedOnDevice") throw e;
      progress(null);
      if (!confirm(T("changedOnDevice"))) { busy = false; await read(true); return; }   // (cancel: read again)
      ids = await st.send(dev.rq, progress, true);
    }
    ids.length ? sayK("sendOk", { n }, "ok") : sayK("nothingToSend", null, "ok");
  } catch (e) {
    if (e.done && e.done.length) sayK("partial", { done: e.done.map(objName).join(", "), left: e.left.map(objName).join(", "), why: T(e.key && STR.en[e.key] ? e.key : "write", { d: e.message }) }, "err");
    else sayErr(e);
  }
  finally { busy = false; progress(null); render(); }
}
function saveFile() {
  const blob = new Blob([JSON.stringify(st.toFile(), null, 1)], { type: "application/json" });
  const a = h("a", { href: URL.createObjectURL(blob), download: `livenperf-set-${new Date().toISOString().slice(0, 10)}.json` });
  document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}
async function openFile(file) {
  try {
    // (Designer: a set from someone else would replace this FM-1's pedal and remote maps: asked)
    await sq(soundClose1);
    const f = JSON.parse(await file.text());
    st.fromFile(f, st.source === "device" && !confirm(T("fileMaps")));
    cur = st.setobj.set.slot[0] ?? null;
    sayK(f.kind === "full" ? "fileFull" : "fileOk", null, "ok");
  } catch (e) { console.error(e); sayK("badFile", null, "err"); }
  render();
}

// ------------------------------------------------------------ the set tab ---
function inSet(k) { return st.setobj.set.slot.includes(k); }
function setlistCard() {
  const slots = st.setobj.set.slot;
  let dragFrom = null;
  const move = (i, j) => { if (j < 0 || j >= slots.length) return; const [x] = slots.splice(i, 1); slots.splice(j, 0, x); render(); };
  const items = slots.map((k, i) => {
    const s = st.songs[k];
    return h("li", { class: k === cur ? "sel" : "", draggable: true, onclick: () => { cur = k; render(); showSong(); },
      ondragstart: (e) => { dragFrom = i; e.currentTarget.classList.add("drag"); e.dataTransfer.effectAllowed = "move"; },
      ondragend: (e) => e.currentTarget.classList.remove("drag"),
      ondragover: (e) => { e.preventDefault(); e.currentTarget.classList.add("over"); },
      ondragleave: (e) => e.currentTarget.classList.remove("over"),
      ondrop: (e) => { e.preventDefault(); if (dragFrom != null) move(dragFrom, i); } },
    h("span", { class: "n" }, i + 1), h("span", { class: "nm", "data-k": k }, s.name || slotLabel(k)), h("span", { class: "meta" }, `${s.bpm} · ${keyLabel(s)}`),
    h("span", { class: "ctl" },
      h("button", { title: T("up"), "aria-label": T("up"), onclick: (e) => { e.stopPropagation(); move(i, i - 1); } }, "▲"),
      h("button", { title: T("down"), "aria-label": T("down"), onclick: (e) => { e.stopPropagation(); move(i, i + 1); } }, "▼"),
      h("button", { title: T("remove"), "aria-label": T("remove"), onclick: (e) => { e.stopPropagation(); slots.splice(i, 1); render(); } }, "✕")));
  });
  return h("section", { class: "card" }, h("h2", {}, T("setlist"), h("span", { class: "sp" }), h("span", { class: "meta" }, `${slots.length}/${LNP.SONGS}`)),
    slots.length ? h("ol", { class: "list" }, items) : h("p", { class: "note" }, T("setEmpty")));
}
function libraryCard() {
  const items = st.songs.map((s, k) => h("li", { class: (k === cur ? "sel " : "") + (s.used ? "" : "empty"), onclick: () => { if (s.used) { cur = k; render(); showSong(); } } },
    h("span", { class: "n" }, slotLabel(k)), h("span", { class: "nm", "data-k": s.bad ? null : k }, s.bad ? T("unreadable") : s.used ? s.name || slotLabel(k) : T("empty")),
    s.used ? h("span", { class: "meta" }, inSet(k) ? "●" : "") : null,
    h("span", { class: "ctl" }, s.used
      ? h("button", { disabled: inSet(k) || st.setobj.set.slot.length >= LNP.SETMAX, onclick: (e) => { e.stopPropagation(); st.setobj.set.slot.push(k); render(); } }, "+ " + T("add"))
      : s.bad ? null : h("button", { onclick: (e) => { e.stopPropagation(); newSong(k); } }, "+ " + T("newSong")))));
  const free = st.songs.findIndex((x) => !x.used && !x.bad);
  return h("section", { class: "card" }, h("h2", {}, T("library"), h("span", { class: "sp" }),
    h("button", { id: "bNew", class: "small", disabled: free < 0, title: free < 0 ? T("noEmpty") : slotLabel(free), onclick: () => newSong(free) }, "+ " + T("newSong"))),
    h("ul", { class: "list" }, items));
}
// one column (a phone): the song is below the lists, so go to it
function showSong() { const c = $("song"); if (c && window.matchMedia("(max-width: 820px)").matches) c.scrollIntoView({ behavior: "smooth", block: "start" }); }
function newSong(k, from) {
  const s = from ? structuredClone(from) : emptySong(k);
  s.slot = k;
  if (!from) {
    Object.assign(s, { used: true, ver: LNP.VER, np: st.info ? st.info.pcount : 71, name: "", bpm: 120, root: 0, scale: 1, sig: 0, swing: 0 });
    // its sounds: the selected song's (as the FM-1 does when a song is saved as another one); none: no sound stored, so
    // the FM-1 keeps what its tracks have when the song loads, and SAVE there stores them
    const src = cur != null && st.songs[cur] && st.songs[cur].used ? st.songs[cur] : null;
    if (src) { s.snd = structuredClone(src.snd); s.pat = structuredClone(src.pat); s.np = src.np; }
  }
  st.songs[k] = s;
  st.setobj.scn[k] = from ? structuredClone(st.setobj.scn[from.slot]) : st.setobj.scn[k].map((_, j) => defaultScene(j));
  cur = k; render(); showSong();
}
function songCard() {
  if (cur == null || !st.songs[cur] || !st.songs[cur].used) return h("section", { class: "card" }, h("p", { class: "empty-state" }, T("selectSong")));
  const s = st.songs[cur], k = cur;
  const f = (label, input) => h("label", { class: "f" }, h("span", {}, label), input);
  const num = (key, lo, hi) => h("input", { type: "number", min: lo, max: hi, value: s[key], oninput: (e) => { s[key] = +e.target.value; touched(); },
    onchange: (e) => { s[key] = Math.max(lo, Math.min(hi, Math.round(+e.target.value || lo))); render(); } });
  const empties = () => st.songs.map((x, i) => (x.used || x.bad ? null : i)).filter((i) => i != null);
  const dup = sel([[-1, T("duplicate")], ...empties().map((i) => [i, slotLabel(i)])], -1, (to) => { if (to >= 0) newSong(to, s); });
  const erase = h("button", { class: "small danger", onclick: () => {
    if (!confirm(T("eraseQ", { name: s.name }))) return;
    st.songs[k] = emptySong(k); st.setobj.set.slot = st.setobj.set.slot.filter((x) => x !== k); cur = st.setobj.set.slot[0] ?? null; render(); } }, T("erase"));
  const head = h("section", { class: "card" },
    h("h2", {}, `${T("song")} · ${slotLabel(k)}`, h("span", { class: "sp" }), dup, erase),
    h("div", { class: "grid" },
      f(T("name"), h("input", { type: "text", maxLength: 12, value: s.name, placeholder: slotLabel(k), oninput: (e) => { s.name = cleanName(e.target.value, 12); touched(); }, onchange: (e) => { e.target.value = s.name; renderLists(); } })),
      f(T("bpm"), num("bpm", 40, 240)),
      f(T("key"), sel(NOTE.map((n, i) => [i, n]), s.root, (v) => { s.root = v; render(); })),
      f(T("scale"), sel(SCALE.map((n, i) => [i, n]), s.scale, (v) => { s.scale = v; render(); })),
      f(T("sig"), sel(SIG.map((n, i) => [i, n]), s.sig, (v) => { s.sig = v; render(); })),
      f(T("swing"), num("swing", 0, 100))));
  return [head, partsCard(k), soundsCard(s)];
}
function soundName(s, i) {
  const d = s.snd[i];
  if (!d || d.kind === 0) return null;
  const eng = d.kind === 2 ? T("drums") : st.info && st.info.engines[d.engine] ? st.info.engines[d.engine] : "ENG " + d.engine;
  return `${i + 1} ${d.name || eng}`;
}
// ------------------------------------------------------------- sounds ---
// A song has up to 7 sounds; its parts say which sound each track plays. A sound is made and edited with the FM-1 (or
// the emulator) as the instrument: it plays on one of its tracks while open (js/sound.js), and Done puts that track back
let sed = null;                                        // the sound open: {slot, k, d, t, se, desc, names, busy, snap}
let sedQ = Promise.resolve(), sedCache = null;         // (one change at a time on the wire; DESC / NAMES kept per device)
const sq = (f) => (sedQ = sedQ.then(f).catch((e) => { console.error(e); if (sed) sed.busy = false; sayErr(e); render(); }));
const usesOf = (slot, k) => (st.songs[slot].snd[k].kind === 2                // (the drums: every part with the drums on)
  ? st.setobj.scn[slot].flatMap((c, j) => (c.used && c.drum ? [`P${j + 1}`] : []))
  : st.setobj.scn[slot].flatMap((c, j) => (c.used ? c.snd.map((x, t) => (x === k ? `P${j + 1}·T${t + 1}` : null)).filter(Boolean) : [])));
const engName = (d) => (d.kind === 2 ? T("drums") : (st.info && st.info.engines[d.engine]) || "ENG " + d.engine);
const blankSound = (kind) => { const p = new Array(LNP.UP_PMAX).fill(0); p[0] = 104; return { kind, engine: kind === 2 ? 12 : 0, preset: 0, user: 0, name: kind === 2 ? "DRUMS" : "", p }; };
function editorFor() {
  if (!sedCache || sedCache.dev !== dev) sedCache = { dev, se: new SoundEditor(dev.rq, st.info) };
  return sedCache.se;
}
async function soundMeta() {
  const d = sed.d, se = sed.se;
  sed.names = d.kind === 1 ? await se.presetNames(d.engine) : null;
  sed.desc = await se.describe(d.kind === 2 ? st.info.nengines : d.engine, groupsFor(d.kind, st.info.pe0, AT_UI && st.info.board === 1).flatMap((g) => g[1]));
}
function soundOpen(s, k, fresh = false, t = null) {
  if (!dev || !st.info) { sayK("soundNeedsDevice", null, "warn"); return; }
  sq(async () => {
    await soundClose1();
    const d = s.snd[k];
    if (t == null) { const u = st.setobj.scn[s.slot].find((c) => c.used && c.snd.includes(k)); t = d.kind === 2 ? 3 : u ? u.snd.indexOf(k) : 0; }
    if (songToNp(s, st.info.pcount)) touched();          // (a song from before 0.6: its sounds to today's parameters, as the unit does)
    d.np = s.np || st.info.pcount;
    sed = { slot: s.slot, k, d, t, se: editorFor(), busy: true, snap: structuredClone(d) };
    render();
    try { await sed.se.open(d, t, fresh); await soundMeta(); if (fresh) { if (d.kind === 1) d.name = cleanName(sed.names.list[d.preset] || "", 8); sed.snap = structuredClone(d); } }
    catch (e) { const x = sed; sed = null; if (fresh) Object.assign(d, blankSound(0), { kind: 0, name: "" }); try { await x.se.close(); } catch {} throw e; }
    sed.busy = false; say(""); render();
  });
}
async function soundClose1() { if (!sed) return; const x = sed; sed = null; try { await x.se.close(); } catch (e) { console.error(e); } }   // (a lost device: nothing to put back)
const soundClose = () => sq(async () => { await soundClose1(); render(); });
function soundsCard(s) {
  const used = s.snd.map((d, k) => [d, k]).filter(([d]) => d.kind);
  const free = s.snd.findIndex((d) => !d.kind), hasDrums = used.some(([d]) => d.kind === 2);
  const rows = used.map(([d, k]) => {
    const u = usesOf(s.slot, k), open = sed && sed.slot === s.slot && sed.k === k;
    return h("tr", { class: open ? "sel" : "" },
      h("td", { class: "n" }, k + 1),
      h("td", {}, h("b", {}, d.name || engName(d))),
      h("td", { class: "note" }, d.kind === 2 ? T("drums") : engName(d)),
      h("td", { class: "note" }, u.length ? T("usedBy", { list: u.join(" ") }) : T("notUsed")),
      h("td", { class: "r" },
        h("button", { class: "small", disabled: !dev || open, title: dev ? "" : T("soundNeedsDevice"), onclick: () => soundOpen(s, k) }, T("editSound")),
        h("button", { class: "small danger", disabled: open, title: T("deleteSound"), "aria-label": T("deleteSound"),
          onclick: () => { if (!confirm(T("deleteSoundQ", { n: k + 1, uses: u.length ? T("usedBy", { list: u.join(" ") }) : T("notUsed") }))) return; s.snd[k] = Object.assign(blankSound(0), { kind: 0, name: "", p: new Array(LNP.UP_PMAX).fill(0) }); render(); } }, "✕")));
  });
  // (a kit goes to the last free slot: the first ones are what new parts play on tracks 1..3)
  const add = (kind) => { const k = kind === 2 ? s.snd.map((d) => !d.kind).lastIndexOf(true) : free; s.snd[k] = blankSound(kind); soundOpen(s, k, kind === 1); };
  return h("section", { class: "card", id: "sounds" },
    h("h2", {}, T("sounds"), h("span", { class: "sp" }),
      h("button", { class: "small", disabled: !dev || free < 0, onclick: () => add(1) }, "+ " + T("newSound")),
      hasDrums ? null : h("button", { class: "small", disabled: !dev || free < 0, onclick: () => add(2) }, "+ " + T("newDrums"))),
    h("p", { class: "note" }, T(dev ? "soundsNote" : "soundsNoteOff")),
    used.length ? h("table", { class: "snd" }, h("tbody", {}, rows)) : h("p", { class: "note" }, T("noSounds")),
    free >= 0 ? h("p", { class: "note" }, T("freeSlots", { n: s.snd.filter((d) => !d.kind).length })) : null,
    sed && sed.slot === s.slot ? soundEditor(s) : null);
}
// PAT: the notes the arpeggiator plays in MODE PAT, as the FM-1 records them in ARP > ARP PAT (a note, a tie or a rest a
// step of RATE; up to 16 events, 64 steps). Kept with the song's sound; the FM-1 plays them once the song is sent and loaded
let patNote = 60;
function patEditor(s, k, d) {
  const pat = (s.pat[k] = s.pat[k] || []), steps = patSteps(pat), full = pat.length >= LNP.ARP_PATN || steps >= 64;
  const lab = (b) => (b < 0x80 ? NOTE[b % 12] + (Math.floor(b / 12) - 1) : ((b & 0xC0) === 0x80 ? "_" : "-") + patDur(b));
  const put = (kind) => {                              // a rest / tie after one of its kind: that run one step longer
    const last = pat[pat.length - 1], base = kind === "tie" ? 0x80 : 0xC0;
    if (kind === "note") { if (!full) pat.push(patNote); }
    else if (last != null && (last & 0xC0) === base && patDur(last) < 63 && steps < 64) pat[pat.length - 1] = base | (patDur(last) + 1);
    else if (!full) pat.push(base | 1);
    render();
  };
  const octs = Array.from({ length: 9 }, (_, o) => [o, String(o - 1)]);
  const on = d.p[17] === 15;                           // (ARP MODE PAT: AM_PAT)
  return h("fieldset", { class: "pg pat" }, h("legend", {}, T("patTitle")),
    h("p", { class: "note" }, T(on ? "patOn" : "patOff"), " ", T("patLive")),
    h("div", { class: "chips" }, pat.length ? pat.map((b, i) => h("span", { class: "chip" + (b >= 0x80 ? " run" : "") }, lab(b),
      h("button", { class: "x", title: T("remove"), "aria-label": T("remove"), onclick: () => { pat.splice(i, 1); render(); } }, "✕"))) : h("span", { class: "note" }, T("patEmpty"))),
    h("div", { class: "row" },
      h("label", { class: "f" }, h("span", {}, T("patNote")), sel(NOTE.map((n, i) => [i, n]), patNote % 12, (v) => { patNote = Math.floor(patNote / 12) * 12 + v; })),
      h("label", { class: "f" }, h("span", {}, T("patOct")), sel(octs, Math.floor(patNote / 12), (v) => { patNote = Math.min(127, v * 12 + (patNote % 12)); })),
      h("button", { class: "small", disabled: full, onclick: () => put("note") }, "+ " + T("patAddNote")),
      h("button", { class: "small", disabled: steps >= 64 || (full && !(pat.length && (pat[pat.length - 1] & 0xC0) === 0xC0)), onclick: () => put("rest") }, "+ " + T("patRest")),
      h("button", { class: "small", disabled: !pat.length || steps >= 64 || (full && !((pat[pat.length - 1] & 0xC0) === 0x80)), onclick: () => put("tie") }, "+ " + T("patTie")),
      h("button", { class: "small", disabled: !pat.length, onclick: () => { pat.length = 0; render(); } }, T("clear")),
      h("span", { class: "note" }, T("patCount", { n: pat.length, s: steps }))));
}
function soundEditor(s) {
  const d = sed.d, se = sed.se, busy = sed.busy;
  if (busy || !sed.desc) return h("div", { class: "sed" }, h("p", { class: "note" }, T("soundLoading")));
  const live = (id, v) => {                              // the latest value of a control goes to the FM-1 (as you move it)
    sed.want = sed.want || {}; sed.fly = sed.fly || new Set();
    sed.want[id] = v;
    if (sed.fly.has(id)) return;
    sed.fly.add(id);
    const x = sed;
    sq(async () => {
      while (x.want[id] !== undefined) { const w = x.want[id]; delete x.want[id]; await x.se.set(x.d, id, w); }
      x.fly.delete(id); touched();
      if (x.d.kind !== 1 || id < st.info.pe0 || sed !== x) return;   // an engine id: the engine may rename or hide its others
      const ids = Array.from({ length: 8 }, (_, i) => st.info.pe0 + i), nd = await x.se.describe(x.d.engine, ids, true);
      if (sed === x && ids.some((i) => JSON.stringify(nd[i]) !== JSON.stringify(x.desc[i]))) { Object.assign(x.desc, nd); render(); }
    });
  };
  const ctl = (id) => {
    if (id === P_AT && st.info.pe0 > P_AT) {               // AFTERTOUCH: one packed value, three fields
      const a = atUnpack(d.p[id]), put = (ch) => { const v = atPack({ ...atUnpack(d.p[id]), ...ch }); d.p[id] = v; live(id, v); };
      const f = (label, input) => h("label", { class: "f" }, h("span", {}, label), input);
      return [f(T("atSens"), sel([[0, T("off")], ...Array.from({ length: 10 }, (_, i) => [i + 1, String(i + 1)])], a.sens, (v) => { put({ sens: v }); })),
        f(T("atDest"), sel(AT_DEST.map((n, i) => [i, n]), a.dest, (v) => { put({ dest: v }); })),
        h("label", { class: "f knob" }, h("span", {}, T("atAmt"), " ", h("output", {}, String(a.amt))),
          h("input", { type: "range", min: -64, max: 63, value: a.amt, oninput: (e) => { e.target.previousSibling.lastChild.textContent = e.target.value; put({ amt: +e.target.value }); } }))];
    }
    const q = sed.desc[id];
    if (!q || !q.label || q.max <= q.min) return null;
    const v = d.p[id];
    if (q.fmt === 8 && q.names.length) return h("label", { class: "f" }, h("span", {}, q.label), sel(q.names.map((n, i) => [q.min + i, n]), v, (x) => live(id, x)));
    const out = h("output", {}, v + (q.unit ? " " + q.unit : ""));
    return h("label", { class: "f knob" }, h("span", {}, q.label, " ", out),
      h("input", { type: "range", min: q.min, max: q.max, value: v, oninput: (e) => { out.textContent = e.target.value + (q.unit ? " " + q.unit : ""); live(id, +e.target.value); } }));
  };
  const titles = sed.names ? sed.names.titles : [];
  const groups = groupsFor(d.kind, st.info.pe0, AT_UI && st.info.board === 1).flatMap(([g, ids]) => (g === "gEngine" ? [[titles[0] || T("gEngine"), ids.slice(0, 4)], [titles[1] || T("gEngine"), ids.slice(4)]] : [[T(g), ids]]));
  const reload = (f) => sq(async () => { sed.busy = true; render(); await f(); await soundMeta(); sed.busy = false; render(); });
  const pick = (engine, preset) => reload(async () => {
    const old = sed.names && sed.names.list[d.preset];
    await se.preset(d, engine, preset);
    const nm = (await se.presetNames(d.engine)).list[d.preset];
    if (!d.name || d.name === cleanName(old || "", 8)) d.name = cleanName(nm || "", 8);
  });
  return h("div", { class: "sed" },
    h("h3", {}, T("soundN", { n: sed.k + 1 })),
    h("p", { class: "note live" }, T("soundLive", { t: sed.t === 3 ? T("drums") : sed.t + 1 })),
    h("div", { class: "row" },
      h("label", { class: "f" }, h("span", {}, T("name")), h("input", { type: "text", maxLength: 8, value: d.name, oninput: (e) => { d.name = cleanName(e.target.value, 8); touched(); }, onchange: (e) => { e.target.value = d.name; renderLists(); } })),
      d.kind === 1 ? h("label", { class: "f" }, h("span", {}, T("engine")), sel(st.info.engines.map((n, i) => [i, n]), d.engine, (e) => pick(e, 0))) : null,
      d.kind === 1 ? h("label", { class: "f" }, h("span", {}, T("preset")), sel(sed.names.list.map((n, i) => [i, n]), d.preset, (p) => pick(d.engine, p))) : null,
      d.kind === 1 ? h("label", { class: "f" }, h("span", {}, T("playsOn")), sel([0, 1, 2].map((t) => [t, T("track", { n: t + 1 })]), sed.t, (t) => { const k = sed.k; sq(async () => { await soundClose1(); }); soundOpen(s, k, false, t); })) : null),
    groups.map(([title, ids]) => { const c = ids.flatMap((id) => ctl(id) || []); return c.length ? h("fieldset", { class: "pg" }, h("legend", {}, title), c) : null; }),
    d.kind === 1 ? patEditor(s, sed.k, d) : null,
    h("div", { class: "row" },
      h("button", { class: "small", onclick: () => reload(async () => { Object.assign(d, structuredClone(sed.snap)); await se.load(d); }) }, T("revert")),
      h("button", { class: "small primary", onclick: soundClose }, T("done"))));
}
function partsCard(k) {
  const s = st.songs[k], row = st.setobj.scn[k];
  let n = 1;
  while (n < LNP.SCN && row[n].used) n++;                    // (parts 1..n in use, as lnp_scn_count)
  const sounds = [[LNP.NONE, "— " + T("silent")], ...s.snd.map((_, i) => [i, soundName(s, i) || `${i + 1} ${T("empty")}`])];
  const arps = [[0, T("own")], ...AMODE.map((m, i) => [i + 1, m])];
  const cards = row.slice(0, n).map((c, j) => {
    const col = c.col >= 1 && c.col <= 8 ? c.col - 1 : j % 8;
    const bit = (b, on) => { c.dry = on ? c.dry | (1 << b) : c.dry & ~(1 << b); touched(); };
    const trk = [0, 1, 2].map((t) => h("tr", {},
      h("td", {}, T("track", { n: t + 1 })),
      h("td", {}, sel(sounds, c.snd[t], (v) => { c.snd[t] = v; render(); })),
      h("td", {}, sel(arps, c.arp[t], (v) => { c.arp[t] = v; touched(); }, { title: T("arp") }))));
    const flags = [0, 1, 2].map((t) => h("div", {}, h("span", { class: "chk" }, T("track", { n: t + 1 }) + ":"),
      h("label", { class: "chk" }, h("input", { type: "checkbox", checked: !!(c.dry & (1 << t)), onchange: (e) => bit(t, e.target.checked) }), T("noFx")),
      h("label", { class: "chk" }, h("input", { type: "checkbox", checked: !!(c.dry & (8 << t)), onchange: (e) => bit(3 + t, e.target.checked) }), T("link"))));
    return h("div", { class: "part", style: `--c:${SCOL[col]}` },
      h("header", {}, h("b", {}, `${T("part")} ${j + 1}`),
        h("input", { type: "text", maxLength: 6, value: c.name, placeholder: `PART ${j + 1}`, oninput: (e) => { c.name = cleanName(e.target.value, 6); touched(); }, onchange: (e) => { e.target.value = c.name; } }),
        j > 0 ? h("button", { class: "small danger", title: T("delPart"), onclick: () => { if (!confirm(T("delPartQ", { n: j + 1 }))) return; row.splice(j, 1); row.push(defaultScene(LNP.SCN)); render(); } }, "✕") : null),
      h("table", {}, h("tbody", {}, trk,
        h("tr", {}, h("td", {}, T("drums")), h("td", { colspan: 2 }, h("label", { class: "chk" }, h("input", { type: "checkbox", checked: !!c.drum, onchange: (e) => { c.drum = e.target.checked ? 1 : 0; render(); } }), "ON"),
          h("label", { class: "chk" + (c.drum ? "" : " off"), title: c.drum ? "" : T("fillNeedsDrums") }, h("input", { type: "checkbox", disabled: !c.drum, checked: !!c.fill, onchange: (e) => { c.fill = e.target.checked ? 1 : 0; touched(); } }), T("fill")))),
        h("tr", {}, h("td", {}, T("colour")), h("td", { colspan: 2 }, sel([[0, T("auto")], ...SCOLN.map((x, i) => [i + 1, x])], c.col, (v) => { c.col = v; render(); }),
          " ", h("span", { class: "swatch", style: `background:${SCOL[col]}` }))))),
      h("details", {}, h("summary", { class: "note" }, `${T("noFx")} / ${T("link")}`), flags));
  });
  return h("section", { class: "card" }, h("h2", {}, T("parts"), h("span", { class: "sp" }),
    h("button", { class: "small", disabled: n >= LNP.SCN, onclick: () => { row[n] = { ...structuredClone(row[n - 1]), used: true, name: "", col: 0, fill: 0 }; render(); } }, "+ " + T("addPart"))),
    h("div", { class: "parts" }, cards));
}

// --------------------------------------------------------- pedals and play ---
// 0.5's channels (GLO > MIDI on the FM-1): PLAY plays the selected track, PEDAL the pedal map, CONTROL the remote; MULTI the
// tracks' own channels. Kept in the remote's map: a setlist object without it (an older FM-1) shows them as set there
function midiChannels(so) {
  const m = so.midi, ch = (from) => Array.from({ length: 16 }, (_, i) => [from + i, "CH " + (i + 1)]);
  if (!m || !m.ok) return [h("p", { class: "note" }, T("chOnDevice"))];
  const f = (label, input) => h("label", { class: "f" }, h("span", {}, label), input);
  return [
    f(T("chPlay"), sel([[1, T("off")], ...ch(2)], m.play, (v) => { m.play = v; render(); })),
    f(T("chPedal"), sel([[0, T("off")], [1, T("sameCtrl")], ...ch(2)], m.pedal, (v) => { m.pedal = v; render(); })),
    f(T("chCtrl"), sel([[0, T("off")], [1, T("same")], ...ch(2)], m.ctrl, (v) => { m.ctrl = v; render(); })),
    h("label", { class: "f row" }, h("input", { type: "checkbox", checked: !!m.multi, onchange: (e) => { m.multi = e.target.checked ? 1 : 0; touched(); } }), h("span", {}, T("chMulti"))),
  ];
}
// the SMK-37's 4 faders x 2 banks (setlist object V5, shown only when INFO says SMK-37): destination, track, number
const AT_UI = true;                                      // (P_AT's three fields; the SMK-37 only)
let fadNames = null;                                     // (SOUND PARAM's choices, from the unit's DESC: once)
const P_SLEN = 29;                                       // (the P_* order never changes: Core Developer)
function fadParamNames() {
  if (fadNames || !dev || !st.info) return;
  fadNames = {};
  const se = editorFor(), ids = Array.from({ length: st.info.pe0 }, (_, i) => i);
  sq(async () => {                                       // (as LNP_FD_POK: no list of names, a range of 16 or more, not LEN)
    const d = await se.describe(0, ids);
    for (const i of ids) if (d[i] && d[i].label && !d[i].names.length && d[i].max - d[i].min >= 16 && i !== P_SLEN && i !== P_AT) fadNames[i] = d[i].label;
    render();
  });
}
function fadersCard(so) {
  if (!so.fad || !st.info || st.info.board !== 1) return null;
  fadParamNames();
  const pe0 = st.info.pe0 || 63;
  const params = (cur) => {                              // the unit's parameters a fader may move, then the engine's 8
    const l = Object.entries(fadNames || {}).map(([i, n]) => [+i, n]);
    for (let k = 0; k < 8; k++) l.push([pe0 + k, "ENGINE " + (k + 1)]);
    if (!l.some(([i]) => i === cur)) l.unshift([cur, "P " + cur]);
    return l;
  };
  const tracks = [[0, T("fadSel")], [1, "T1"], [2, "T2"], [3, "T3"], [4, T("fadDrums")]];
  const rows = so.fad.map((f, i) => {
    const edit = (ch) => { so.fad[i] = { ...f, on: 1, ...ch }; render(); };
    const glob = FAD_GLOBAL.has(f.dest);
    const arg = f.dest === FAD_SOUND ? sel(params(f.arg), f.arg, (v) => edit({ arg: v }))
      : f.dest === FAD_CC ? h("input", { type: "number", min: 0, max: 127, value: f.arg, onchange: (e) => edit({ arg: Math.max(0, Math.min(127, +e.target.value || 0)) }) })
      : "";
    return h("tr", {},
      h("td", {}, h("b", {}, (i < 4 ? "A" : "B") + ((i % 4) + 1)), f.on ? "" : h("span", { class: "note" }, " (" + T("fadFactory") + ")")),
      h("td", {}, sel(FAD_DEST.map((n, k) => [k, k === FAD_SOUND ? T("fadParam") : k === FAD_CC ? T("fadCc") : n]), f.dest,
        (v) => edit({ dest: v, track: FAD_GLOBAL.has(v) ? 0 : f.track, arg: v === FAD_CC ? (f.dest === FAD_CC ? f.arg : 1) : v === FAD_SOUND ? (f.dest === FAD_SOUND ? f.arg : pe0) : 0 }))),
      h("td", {}, glob ? "" : sel(tracks, f.track, (v) => edit({ track: v }))),
      h("td", {}, arg),
      h("td", {}, f.on ? h("button", { class: "small", onclick: () => { so.fad[i] = fadFactory(i); render(); } }, T("fadReset")) : ""));
  });
  return h("section", { class: "card" }, h("h2", {}, T("fadTitle")), h("p", { class: "note" }, T("fadNote")),
    h("table", { class: "ped fad" }, h("thead", {}, h("tr", {}, h("th", {}, T("fadPos")), h("th", {}, T("fadDest")), h("th", {}, T("fadTrack")), h("th", {}, T("fadArg")), h("th", {}, ""))),
      h("tbody", {}, rows)));
}
function pedalsTab() {
  const so = st.setobj;
  const codeEditor = (i) => {
    const c = so.ped[i], kind = c === LNP.PED_OFF ? "off" : c < 128 ? "cc" : "note", val = c === LNP.PED_OFF ? 0 : c & 127;
    const set = (k, v) => { so.ped[i] = k === "off" ? LNP.PED_OFF : k === "cc" ? Math.max(0, Math.min(127, v)) : 0x80 + Math.max(1, Math.min(127, v)); render(); };
    return h("div", { class: "code" },
      h("select", { onchange: (e) => set(e.target.value, e.target.value === "note" ? 60 : 20 + i) },
        opt("off", T("off"), kind), opt("cc", "CC", kind), opt("note", "NOTE", kind)),
      kind === "off" ? null : h("input", { type: "number", min: kind === "cc" ? 0 : 1, max: 127, value: val, onchange: (e) => set(kind, +e.target.value) }));
  };
  const dup = new Set(so.ped.filter((c, i) => c !== LNP.PED_OFF && so.ped.indexOf(c) !== i));
  const rows = PED_ACTION.map((a, i) => h("tr", { class: dup.has(so.ped[i]) ? "dup" : "" }, h("td", {}, h("b", {}, a)), h("td", {}, codeEditor(i)),
    h("td", { class: "h" }, dup.has(so.ped[i]) ? h("span", { class: "dupw" }, "⚠ " + T("pedDup")) : T("pedHelp")[a] || "")));
  return [
    h("section", { class: "card" }, h("h2", {}, T("pedals")),
      h("div", { class: "grid" },
        ...midiChannels(so),
        so.midi && so.midi.ok && h("label", { class: "f row" }, h("input", { type: "checkbox", checked: !!so.pcOn, onchange: (e) => { so.pcOn = e.target.checked ? 1 : 0; touched(); } }), h("span", {}, T("pcOn")))),
      h("table", { class: "ped" }, h("thead", {}, h("tr", {}, h("th", {}, T("action")), h("th", {}, T("code")), h("th", {}, ""))), h("tbody", {}, rows)),
      dup.size ? h("p", { class: "banner err" }, "⚠ " + T("pedDupMsg", { c: [...dup].map((c) => (c < 128 ? "CC " + c : "NOTE " + (c - 128))).join(", ") })) : null),
    fadersCard(so),
    h("section", { class: "card" }, h("h2", {}, T("play")),
      h("div", { class: "grid" },
        h("label", { class: "f" }, h("span", {}, T("quant")), sel(QUANT.map((q, i) => [i, q]), so.quant, (v) => { so.quant = v; touched(); })),
        h("label", { class: "f" }, h("span", {}, T("countIn")), sel([[0, "OFF"], [1, "ON"]], so.countIn, (v) => { so.countIn = v; touched(); })),
        h("label", { class: "f" }, h("span", {}, T("output")), sel([[0, T("stereo")], [1, T("mono")]], so.mono, (v) => { so.mono = v; touched(); })))),
  ];
}

// --------------------------------------------------------------- grooves ---
function groovesTab() {
  const cycle = [0, 1, 3, 2];                                     // off, NORM, HARD, SOFT
  const VNAME = ["—", "NORM", "SOFT", "HARD"];
  const LANES0 = [0, 2, 4, 5, 3, 7];                             // a new groove: KICK SNARE HAT OPEN HAT CLAP RIM
  const cards = st.setobj.ugr.map((g, gi) => {
    const fresh = !g.len && g.row.every((x) => !x) && g.lane.every((x) => !x);   // (shown with LANES0, kept at the first step)
    const lane = fresh ? LANES0 : g.lane;
    const len = g.len || 16;
    const rows = [0, 1, 2, 3, 4, 5].map((r) => h("tr", {},
      h("td", { class: "l" }, sel([[255, "—"], ...DRUM_LANE.map((n, i) => [i, n])], lane[r] < 16 ? lane[r] : 255, (v) => { if (fresh) g.lane = LANES0.slice(); g.lane[r] = v; touched(); })),
      ...Array.from({ length: 16 }, (_, i) => {
        const v = (g.row[r] >>> (2 * i)) & 3, on = i < len;
        return h("td", {}, h("button", { title: VNAME[v], class: `st v${v}${i % 4 === 0 && i ? " b4" : ""}${on ? "" : " off"}`, disabled: !on, "aria-label": `${r + 1}:${i + 1}`,
          onclick: (e) => {
            const nv = cycle[(cycle.indexOf((g.row[r] >>> (2 * i)) & 3) + 1) % 4];
            g.row[r] = ((g.row[r] & ~(3 << (2 * i))) | (nv << (2 * i))) >>> 0;
            if (fresh) g.lane = LANES0.slice();
            if (!g.len) { g.len = 16; render(); return; }
            e.currentTarget.className = `st v${nv}${i % 4 === 0 && i ? " b4" : ""}`; e.currentTarget.title = VNAME[nv]; touched();
          } }));
      })));
    return h("section", { class: "card" },
      h("h2", {}, T("groove", { n: gi + 1 }), h("span", { class: "sp" }),
        h("label", { class: "f row" }, h("span", {}, T("steps")), sel([[0, "—"], ...Array.from({ length: 16 }, (_, i) => [i + 1, String(i + 1)])], g.len, (v) => { g.len = v; render(); })),
        h("label", { class: "f row" }, h("span", {}, T("div")), sel(SDIV.map((d, i) => [i, d]), g.div, (v) => { g.div = v; touched(); })),
        h("button", { class: "small", onclick: () => { g.len = 0; g.row = g.row.map(() => 0); render(); } }, T("clear"))),
      h("div", { class: "gr" }, h("table", {}, h("tbody", {}, rows))));
  });
  return [h("p", { class: "note" }, T("groovesNote")), ...cards];
}
function helpTab() {
  return h("section", { class: "card" }, h("h2", {}, T("help")), h("ol", { class: "help" }, T("helpText").map((t) => h("li", {}, t))),
    h("p", { class: "note" }, hasWebMidi() ? "" : T("noMidi")));
}

// ------------------------------------------------------------ the backup tab ---
let rs = null;                                         // the backup file picked to restore: {name, f, m, sum, pick}
async function backupAll() {
  if (!dev || busy) return;
  if (st.dirty && !confirm(T("bkDirty"))) return;
  busy = true; header(); sayK("bkReading"); progress(0);
  try {
    const f = await BK.capture(dev.rq, st.info, progress);
    const text = JSON.stringify(f);
    const blob = new Blob([text], { type: "application/json" });
    const a = h("a", { href: URL.createObjectURL(blob), download: `livenperf-backup-${new Date().toISOString().slice(0, 10)}.json` });
    document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
    sayK("bkOk", { n: f.objects.length, kb: Math.round(f.objects.reduce((s, o) => s + o.len, 0) / 1024) }, "ok");
  } catch (e) { sayErr(e); }
  finally { busy = false; progress(null); render(); }
}
async function pickRestore(file) {
  try {
    const f = JSON.parse(await file.text()), m = BK.objectsOf(f), sum = BK.summary(m);
    rs = { name: file.name, f, m, sum, pick: new Set(sum.filter((g) => g.on && g.ids.length).map((g) => g.key)) };
    say("");
  } catch (e) { console.error(e); rs = null; sayK("badFile", null, "err"); }
  render();
}
async function restoreNow() {
  if (!dev || busy || !rs || !rs.pick.size) return;
  const keys = BK.ORDER.filter((k) => rs.pick.has(k));
  const list = keys.map((k) => T(k)).join("; ");
  if (!confirm(T("rsConfirm", { list }) + (keys.includes("gSongs") && st.dirty ? "\n\n" + T("rsDirty") : ""))) return;
  busy = true; header(); sayK("rsRunning", null, "warn"); progress(0);
  const names = (a) => a.map((x) => objName(x.id ?? x)).join(", ");
  let text, kind;                                      // (a function: said again in the other language)
  try {
    const r = await BK.restore(dev.rq, rs.m, keys, progress);
    text = () => {
      const parts = [T("rsOk", { list: names(r.written) || T("rsNothing") })];
      const sk = r.skipped.filter((x) => x.why === "notHere");
      if (sk.length) parts.push(T("rsSkipped", { list: names(sk) }));
      if (r.failed.length) parts.push(T("rsFailed", { list: names(r.failed) }));
      if (r.skipped.some((x) => x.why === "songsFailed")) parts.push(T("rsSetSkipped"));
      return parts.join(" ");
    };
    kind = r.failed.length ? "err" : "ok";
  } catch (e) {
    console.error(e);
    const k = e.key === "playing" ? "rsPlaying" : e.key === "showMode" ? "rsShow" : e.key;   // (QA RB-3: restore's words)
    const why = () => T(k && STR.en[k] ? k : "write", { d: e.message });
    text = () => (e.result ? T("rsStopped", { at: objName(e.at), why: why(), done: names(e.result.written) || T("rsNothing") }) : why());
    kind = "err";
  }
  busy = false; progress(null);
  await read(true);                                    // (the editor shows what the FM-1 has now)
  const again = () => say(text(), kind, again);
  again();
}
function backupTab() {
  const pickBox = (g) => h("label", { class: "chk" + (g.ids.length ? "" : " off") },
    h("input", { type: "checkbox", checked: rs.pick.has(g.key), disabled: !g.ids.length,
      onchange: (e) => { e.target.checked ? rs.pick.add(g.key) : rs.pick.delete(g.key); render(); } }),
    h("span", {}, T(g.key), " ", h("span", { class: "note" }, g.ids.length ? `(${g.used ? Math.max(1, Math.round(g.bytes / 1024)) + "\u00a0KB" : T("rsEmpty")})` : `(${T("rsNone")})`)));
  return [
    h("section", { class: "card" }, h("h2", {}, T("bkTitle")), h("p", {}, T("bkText")),
      h("button", { class: "primary", disabled: !dev || busy, onclick: backupAll }, T("bkBtn")),
      dev ? null : h("p", { class: "note" }, T("bkNeedsDevice"))),
    h("section", { class: "card" }, h("h2", {}, T("rsTitle")), h("p", {}, T("rsText")),
      h("label", { class: "btn ghost" }, h("span", {}, T("rsChoose")), h("input", { type: "file", accept: ".json,application/json", hidden: true,
        onchange: (e) => { if (e.target.files[0]) pickRestore(e.target.files[0]); e.target.value = ""; } })),
      rs ? h("div", { class: "restore" },
        h("p", { class: "note" }, T("rsFile", { name: rs.name, date: String(rs.f.date || "?").slice(0, 10), n: rs.m.size })),
        rs.f.kind === "full" ? null : h("p", { class: "note" }, T("rsSetOnly")),
        h("div", { class: "picks" }, rs.sum.map(pickBox)),
        h("p", { class: "note" }, T("rsGlobalNote")),
        h("button", { class: "primary", disabled: !dev || busy || !rs.pick.size, onclick: restoreNow }, T("rsBtn")),
        dev ? null : h("p", { class: "note" }, T("bkNeedsDevice"))) : null),
  ];
}

// ---------------------------------------------------------------- render ---
// (QA W1) leaving a text field must not draw the page again: the click that left it would land on a removed element.
// The field shows its normalized value in place; only the lists are drawn again
// (the elements stay: a click that starts as the field loses focus still lands; only the names change)
function renderLists() {
  for (const e of document.querySelectorAll("#lists .nm[data-k]")) { const x = st.songs[+e.dataset.k]; e.textContent = x.used ? x.name || slotLabel(+e.dataset.k) : T("empty"); }
  header();
}
function render() {
  if (sed && (sed.slot !== cur || tab !== "set")) soundClose();   // (another song or page: the FM-1's track back)
  header();
  const m = $("main");
  const y = window.scrollY;
  m.replaceChildren();
  if (tab === "set") m.append(h("div", { class: "cols" }, h("div", { id: "lists" }, setlistCard(), libraryCard()), h("div", { id: "song" }, songCard())));
  else if (tab === "pedals") m.append(...pedalsTab());
  else if (tab === "grooves") m.append(...groovesTab());
  else if (tab === "backup") m.append(...backupTab());
  else m.append(helpTab());
  window.scrollTo(0, y);
}

$("bUsb").onclick = () => connect("usb");
$("bEmu").onclick = () => connect("emu");
$("bDemo").onclick = () => connect("demo");
$("bOff").onclick = disconnect;
$("bRead").onclick = () => read(false);
$("bSend").onclick = send;
$("bSave").onclick = saveFile;
$("fOpen").onchange = (e) => { if (e.target.files[0]) openFile(e.target.files[0]); e.target.value = ""; };
$("bLang").onclick = () => { lang = lang === "es" ? "en" : "es"; localStorage.setItem("lnp-ed-lang", lang); if (said) said(); render(); };
$("tabs").onclick = (e) => { const t = e.target.dataset.tab; if (t) { tab = t; render(); } };
window.addEventListener("beforeunload", (e) => { if (dev && st.dirty) { e.preventDefault(); e.returnValue = T("unsaved"); } });
if (new URLSearchParams(location.search).has("demo")) connect("demo");
render();
