// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: the screens of package 4 PREPARE (SET, BACKUP, MORE). The phone complements, never conditions:
// it reads the FM-1 on every connection, keeps the person's changes on the phone until SEND, backs the FM-1 up
// automatically, and sends nothing on its own. In SHOW the firmware refuses every write (rc 6).
import { STR } from "./i18n.js?v=af40477c";
import { Connection } from "./conn.js?v=af40477c";
import { webMidiBackend } from "./midi/webmidi.js?v=af40477c";
import { nativeBackend } from "./midi/native.js?v=af40477c";
import { emuBackend } from "./midi/emu.js?v=af40477c";
import { demoBackend } from "./midi/demo.js?v=af40477c";
import { idbKv, memoryKv, keepStorage } from "./kv.js?v=af40477c";
import { History, KEEP } from "./history.js?v=af40477c";
import { saveWork, loadWork, readMerged, takeDevice } from "./work.js?v=af40477c";
import { Store } from "#core/store.js";
import { restore } from "#core/backup.js";
import { LNP, NOTE, SCALE, SIG, cleanName } from "#core/format.js";

export const APP_VERSION = "0.1.1";
const $ = (id) => document.getElementById(id);
let lang = localStorage.getItem("lnp-app-lang") || "en";      // (Jim: English by default, Spanish only when chosen)
const T = (k, v) => { let s = STR[lang][k] ?? STR.en[k] ?? k; if (v) for (const [a, b] of Object.entries(v)) s = s.split(`{${a}}`).join(b); return s; };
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
let notes = {};                     // slot -> text (phone only)
let lastSnap = null, backingUp = null, busy = null, conflicts = [];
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
const objName = (id) => (id === LNP.OBJ_SETLIST ? T("setObj") : T("bank", { a: (id - LNP.OBJ_SONG0) * 3 + 1, b: (id - LNP.OBJ_SONG0) * 3 + 3 }));
const keyLabel = (s) => NOTE[s.root] + (s.scale === 2 ? "m" : s.scale === 1 ? "" : " " + SCALE[s.scale]);

// ---------------------------------------------------------------- header ---
function header() {
  document.documentElement.lang = lang;
  const p = $("pill"), s = conn ? conn.state : "off";
  p.className = "pill " + s;
  p.textContent = s === "ready" ? (backend.kind === "demo" ? "DEMO" : backend.kind === "emu" ? "EMU" : "USB") : s === "lost" ? "LOST" : s === "searching" ? "…" : "OFF";
  $("where").textContent = s === "ready" ? conn.name : s === "lost" ? T("stLost") : s === "searching" ? T("stSearching") : T("stOff");
  for (const b of $("tabs").children) { b.textContent = T("tab" + b.dataset.tab[0].toUpperCase() + b.dataset.tab.slice(1)); b.classList.toggle("on", b.dataset.tab === tab); }
}

// ------------------------------------------------------------ connection ---
function pickBackend(m) {
  const nat = nativeBackend();
  if (m === "usb") return nat.available() ? nat : webMidiBackend();
  if (m === "emu") return emuBackend();
  return demoBackend();
}
function connect(m, fromClick) {
  if (conn) { conn.stop(); conn = null; }
  backend = pickBackend(m);
  if (m === "usb" && !backend.available()) { banner("noMidiHere", null, "warn"); backend = null; header(); render(); return; }
  if (m === "emu" && fromClick) { try { backend.launch(); } catch (e) { bannerErr(e); } }
  localStorage.setItem("lnp-app-mode", m);
  conn = new Connection(backend);
  conn.on("state", (s) => {
    header();
    if (backend && backend.kind === "emu" && s !== "ready") banner("emuHint", null, "warn", () => [h("button", { class: "small", onclick: openEmu }, T("openEmu"))]);
    else if (s === "lost") banner("stLost", null, "warn");
    else if (s === "searching" && conn.err && conn.err !== "noDevice") banner(conn.err, null, "warn");
    if (s !== "ready") render();
  });
  conn.on("ready", onReady);
  conn.on("status", onStatus);
  conn.start();
  if (fromClick) tab = "set";
  header(); render();
}
function openEmu() { if (backend && backend.kind === "emu") { try { backend.launch(); } catch (e) { bannerErr(e); } } else connect("emu", true); }
function disconnect() { if (conn) conn.stop(); conn = null; backend = null; localStorage.removeItem("lnp-app-mode"); header(); render(); }

// every connection: read the FM-1 (merged with what the app kept), then back it up. Nothing is written.
// Reading everything (BK_LIST) costs the FM-1 tens of ms of screen and buttons (Core Developer, 2026-12-06): it is
// done only when the FM-1 says it is stopped and not in SHOW; while it plays the app waits; with a firmware that does
// not say (no STATS, cmd 96) only when the person taps READ.
let needRead = false, backedConn = null;
const STATE_KEYS = ["waitStop", "playing", "showMode", "readPlaying", "readShow"];
let lastKey = null;
const stateBanner = () => STATE_KEYS.includes(lastKey) && !$("banner").hidden;
async function onReady() {
  const c = conn;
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
  } catch (e) { if (c.ready && e.key !== "stopped") bannerErr(e); }
  finally { backingUp = null; render(); }
}

// ------------------------------------------------------------------- SET ---
function changed() { saveWork(kv, st).catch(console.error); render(); }
const setSlots = () => st.setobj.set.slot.filter((k) => st.songs[k] && st.songs[k].used);
function songChanged(k) {
  const id = LNP.OBJ_SONG0 + Math.floor(k / 3), base = st.base.get(id), cur = st.objectBytes(id), i = k % 3, S = LNP.SONG_SIZE;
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
    h("h1", {}, T("setlist")), h("p", { class: "sub", id: "sub" }),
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
function songSheet(k) {
  const s = st.songs[k], sh = $("sheet");
  const set = (f, v) => { s[f] = v; changed(); };
  const num = (f, lo, hi) => h("input", { type: "number", inputmode: "numeric", min: lo, max: hi, value: s[f],
    onchange: (e) => { const v = Math.max(lo, Math.min(hi, Math.round(+e.target.value || s[f]))); e.target.value = v; set(f, v); } });
  const close = () => { sh.hidden = true; sh.replaceChildren(); render(); };
  sh.replaceChildren(
    h("div", { class: "hd" }, h("h1", {}, s.name || T("song")), h("button", { class: "small", onclick: close }, T("close"))),
    h("label", { class: "f" }, h("span", {}, T("name")), h("input", { value: s.name, maxlength: 12, autocapitalize: "characters",
      onchange: (e) => { const v = cleanName(e.target.value, 12).trim(); e.target.value = v; set("name", v); } })),
    h("div", { class: "grid2" },
      h("label", { class: "f" }, h("span", {}, T("bpm")), num("bpm", 40, 240)),
      h("label", { class: "f" }, h("span", {}, T("sig")), sel(SIG.map((x, i) => [i, x]), s.sig, (v) => set("sig", v)))),
    h("div", { class: "grid2" },
      h("label", { class: "f" }, h("span", {}, T("key")), sel(NOTE.map((x, i) => [i, x]), s.root, (v) => set("root", v))),
      h("label", { class: "f" }, h("span", {}, T("scale")), sel(SCALE.map((x, i) => [i, x]), s.scale, (v) => set("scale", v)))),
    h("label", { class: "f" }, h("span", {}, T("swing")), num("swing", 0, 100)),
    h("label", { class: "f" }, h("span", {}, T("notes")), h("textarea", { value: notes[k] || "",
      oninput: (e) => { notes[k] = e.target.value; kv.put("notes", notes).catch(console.error); } })),
    h("p", { class: "hint" }, T("notesHint")));
  sh.hidden = false;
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
        h("button", { class: "small", onclick: async () => download(await hist.toFile(s), `livenperf-backup-${new Date(s.date).toISOString().slice(0, 16).replace(/[:T]/g, "-")}.json`) }, T("saveFile")),
        i > 0 || !(conn && conn.ready) ? [
          h("label", { class: "small muted" }, h("input", { type: "checkbox", style: "width:auto;min-height:0", onchange: (e) => { sounds = e.target.checked; } }), " ", T("restoreSounds")),
          h("button", { class: "small outline", disabled: !(conn && conn.ready), onclick: () => doRestore(s, sounds) }, T("restore"))] : null)));
  });
  return [h("h1", {}, T("history")), h("p", { class: "sub" }, T("historyNote", { n: KEEP })),
    h("div", { class: "bar", style: "position:static" }, h("button", { disabled: !(conn && conn.ready) || backingUp != null, onclick: () => autoBackup(conn, true) }, T("backupNow"))), box];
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
    h("h1", {}, T("title")), h("p", { class: "sub" }, T("version", { v: APP_VERSION + " · build af40477c" })),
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
    if (f.companion && f.companion.notes) { notes = { ...notes, ...f.companion.notes }; await kv.put("notes", notes); }
    await saveWork(kv, st);
    tab = "set"; banner("opened", null, "ok"); header(); render();
  } catch { banner("badFile", null, "err"); }
}

// ---------------------------------------------------------------- render ---
let renderN = 0;
async function render() {
  const n = ++renderN, main = $("main");
  const v = tab === "set" ? viewSet() : tab === "backup" ? await viewBackup() : viewMore();
  if (n !== renderN) return;
  main.replaceChildren(...[v].flat(3).filter(Boolean));
  renderSub();
}

// ------------------------------------------------------------------ start ---
async function main() {
  try { kv = await idbKv(); } catch { kv = memoryKv(); }
  keepStorage();
  hist = new History(kv);
  notes = (await kv.get("notes")) || {};
  if (await loadWork(kv, st) && st.dirty) banner("restored", null, "ok");
  lastSnap = await hist.last();
  for (const b of $("tabs").children) b.onclick = () => { tab = b.dataset.tab; ordering = false; header(); render(); };
  // the browser gives no event when the phone wakes up with the cable already out: look again then
  document.addEventListener("visibilitychange", () => { if (!document.hidden && conn && !conn.ready) conn.look(true); });
  setInterval(renderSub, 30000);
  header();
  const m = mode();
  if (m) connect(m, false);                                  // (the emulator: its window needs a click, offered in the banner)
  else if (!st.source) tab = "more";
  header(); render();
}
main();
