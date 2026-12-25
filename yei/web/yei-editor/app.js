// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
// LIVEnPERF Yei Edition: the preset editor page (index.html). Web MIDI SysEx with the Yei commands 82..89
// (yei-proto.js). Preset number (the device's key) = group * 64 + bank * 8 + n; groups A B C D M P O E U (names.js,
// generated from the firmware sources by tools/gen_yei_names.py). Yei 0.3: the player sees no groups or banks: each
// synth's presets numbered 1..N in a row (J-106: A B C D, 1..256), the favourites J-FAV 1..32 (0.6; USER before), as the keyboard shows them
// (jr106.c jr_lin); the list shows the synth and that number.
import { YEI_NAMES } from "./names.js";
import { Link, YeiDevice, rcText, FAV0, FAV_N, VOICE_ENG } from "./yei-proto.js";

const $ = (id) => document.getElementById(id);
const GS = YEI_NAMES.gsize, GROUPS = YEI_NAMES.groups;
const SYNTH_COLOR = { "J-106": "var(--g106)", "J-MINI": "var(--gmono)", "J-PRO": "var(--gfive)", "J-FISA": "var(--gcombo)",
  "J-C80": "var(--g80)", "J-CZ1": "var(--gcz1)", "J-B3": "var(--gb3)", "J-BEAT": "var(--gbeat)", "J-8": "var(--gj8)",
  "J-DX7": "var(--gdx7)", "J-OBX": "var(--gobx)", "J-FAV": "var(--guser)" };   // (0.6: USER is J-FAV, the favourites)
const BACKUP_FORMAT = "livenperf-yei-backup";

/* ---- the presets (the firmware's numbering) ---- */
const grp = (p) => GROUPS[Math.floor(p / GS)];
const exists = (p) => p >= 0 && p < GROUPS.length * GS && (p % GS) < grp(p).names.length;
const factoryName = (p) => grp(p).names[p % GS] || "";
// (Yei 0.3.1) the natural order as the firmware's (yei_store.h yei_nat_at): J-MINI's and J-PRO's INIT from their
// 4th / 5th place to their 24th, the ones after it one up (the keys stay)
// (0.6.9) J-PRO: the original's 35 programs (presets 24 .. 58 of its group) first, then its own 24
const NAT_INIT = { 4: 3, 5: 4 }, NAT_N = 24, NAT_P5 = 35;
const natOwn = (i, n) => (n < i ? n : n === NAT_N - 1 ? i : n + 1);
const natAt = (k) => {
  const g = Math.floor(k / GS), n = k % GS, i = NAT_INIT[g];
  if (g === 5 && n < NAT_P5 + NAT_N) return g * GS + (n < NAT_P5 ? NAT_N + n : natOwn(i, n - NAT_P5));
  if (i === undefined || n >= NAT_N) return k;
  return g * GS + natOwn(i, n);
};
const NATURAL = [];
// (0.4) the groups in the keyboard's list order: J-CZ1 (Z), J-B3 (H) and (0.5) J-BEAT (R) come after U in the numbers,
// USER stays last
const GORDER = GROUPS.map((g, i) => i).sort((a, b) => (GROUPS[a].letter === "U") - (GROUPS[b].letter === "U"));
for (const g of GORDER) for (let n = 0; n < GS; n++) { const p = natAt(g * GS + n); if (exists(p)) NATURAL.push(p); }
const LIN = new Map();                            // preset -> its number in its synth's list, 1..N (USER: its slot)
{ const n = {}; for (const p of NATURAL) { const s = grp(p).synth; n[s] = (n[s] || 0) + 1; LIN.set(p, n[s]); } }
const num = (p) => LIN.get(p);
const label = (p) => `${grp(p).synth} ${num(p)}`;  // "J-106 12", "J-MINI 3", "J-FAV 14"

/* ---- state ---- */
let access = null, dev = null, link = null, port = null;
let info = null, version = "";
let deviceOrder = [], deviceCustom = false;     // the device's whole order (its presets), as read
let order = [], saved = [];                       // what the list shows / what the device has (existing presets only)
const edited = new Map();                         // preset -> {engine, name}
let busy = false;
const synthOff = new Set();

/* ---- small UI helpers ---- */
function status(text, kind = "") { const s = $("status"); s.textContent = text; s.className = kind; }
function ask(text, okText = "OK") {
  const d = $("dlg");
  $("dlgText").textContent = text;
  $("dlgYes").textContent = okText;
  return new Promise((resolve) => {
    const done = (v) => { $("dlgYes").onclick = $("dlgNo").onclick = null; d.onclose = null; if (d.open) d.close(); resolve(v); };
    $("dlgYes").onclick = () => done(true);
    $("dlgNo").onclick = () => done(false);
    d.onclose = () => done(false);
    d.showModal();
  });
}
const same = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
const dirty = () => !same(order, saved);

function updateButtons() {
  const on = !!dev && !busy;
  for (const id of ["resetAll", "backup", "restore"]) $(id).disabled = !on;
  $("resetAll").disabled = !on || edited.size === 0;
  $("writeOrder").disabled = !on || !dirty();
  $("revert").disabled = !on || !dirty();
  $("resetOrder").disabled = !on || same(order, NATURAL);
  $("dirty").textContent = dev && dirty() ? "Order changed, not written yet" : "";
  $("connect").textContent = dev ? "Disconnect" : "Connect";
  $("connect").disabled = busy;
  for (const b of document.querySelectorAll("#list button")) b.disabled = !on;
}
async function guarded(what, f) {
  if (busy) return;
  busy = true;
  updateButtons();
  try { await f(); }
  catch (e) { console.error(e); status(`${what}: ${e.message}`, "err"); }
  finally { busy = false; updateButtons(); }
}

/* ---- the list ---- */
function legend() {
  const l = $("legend");
  l.textContent = "";
  for (const s of Object.keys(SYNTH_COLOR)) {
    const c = document.createElement("span");
    c.className = "chip" + (synthOff.has(s) ? " off" : "");
    c.textContent = s;
    c.style.color = c.style.borderColor = SYNTH_COLOR[s];
    c.title = "Show / hide " + s;
    c.onclick = () => { synthOff.has(s) ? synthOff.delete(s) : synthOff.add(s); legend(); applyFilter(); };
    l.append(c);
  }
}
function rowFor(p, i) {
  const li = document.createElement("li");
  li.dataset.p = p;
  li.draggable = true;
  const g = grp(p), e = edited.get(p);
  const grip = Object.assign(document.createElement("span"), { className: "grip", textContent: "⋮⋮", title: "Drag to move" });
  const pos = Object.assign(document.createElement("span"), { className: "pos", textContent: i + 1 });
  const lbl = Object.assign(document.createElement("span"), { className: "lbl", textContent: num(p), title: label(p) });
  const syn = Object.assign(document.createElement("span"), { className: "syn", textContent: g.synth });
  syn.style.color = syn.style.borderColor = SYNTH_COLOR[g.synth];
  const nm = document.createElement("span");
  nm.className = "nm";
  if (e) {
    nm.append(e.name || "(no name)");
    nm.append(Object.assign(document.createElement("span"), { className: "tag", textContent: "EDITED" }));
    if (factoryName(p)) nm.append(Object.assign(document.createElement("span"), { className: "fac", textContent: "factory: " + factoryName(p) }));
  } else if (g.letter === "U") {
    nm.classList.add("empty");
    nm.textContent = "Favourite slot " + num(p) + " (save one on the keyboard: BT held 2 s)";
  } else nm.textContent = factoryName(p);
  const acts = document.createElement("span");
  acts.className = "acts";
  const btn = (txt, act, title) => { const b = document.createElement("button"); b.textContent = txt; b.dataset.act = act; b.title = title; acts.append(b); };
  btn("↑", "up", "Move up");
  btn("↓", "down", "Move down");
  btn("Top", "top", "Send to the top of the list");
  if (e) btn("Factory", "factory", "Back to the factory sound (deletes your version)");
  li.append(grip, pos, syn, lbl, nm, acts);
  return li;
}
function render() {
  const ol = $("list");
  ol.textContent = "";
  const frag = document.createDocumentFragment();
  order.forEach((p, i) => frag.append(rowFor(p, i)));
  ol.append(frag);
  applyFilter();
  updateButtons();
}
function applyFilter() {
  const q = $("filter").value.trim().toLowerCase();
  for (const li of $("list").children) {
    const p = +li.dataset.p, e = edited.get(p);
    const hay = `${label(p)} ${factoryName(p)} ${e ? e.name + " edited" : ""} ${grp(p).synth}`.toLowerCase();
    li.classList.toggle("hidden", synthOff.has(grp(p).synth) || (q !== "" && !hay.includes(q)));
  }
}
function move(p, to) {
  const from = order.indexOf(p);
  if (from < 0) return;
  to = Math.max(0, Math.min(order.length - 1, to));
  if (to === from) return;
  order.splice(from, 1);
  order.splice(to, 0, p);
  render();
  const li = $("list").querySelector(`li[data-p="${p}"]`);
  if (li && li.scrollIntoView) li.scrollIntoView({ block: "nearest" });
}

/* drag and drop: a row before / after the row under the pointer */
let dragP = -1;
function overRow(ev) { const li = ev.target.closest && ev.target.closest("#list li"); return li && +li.dataset.p !== dragP ? li : null; }
function clearOver() { for (const x of $("list").querySelectorAll(".over-before,.over-after")) x.classList.remove("over-before", "over-after"); }
function setupList() {
  const ol = $("list");
  ol.addEventListener("dragstart", (ev) => {
    const li = ev.target.closest("li");
    if (!li || !dev || busy) { ev.preventDefault(); return; }
    dragP = +li.dataset.p;
    li.classList.add("drag");
    ev.dataTransfer.effectAllowed = "move";
    ev.dataTransfer.setData("text/plain", String(dragP));
  });
  ol.addEventListener("dragend", () => { dragP = -1; clearOver(); for (const x of ol.querySelectorAll(".drag")) x.classList.remove("drag"); });
  ol.addEventListener("dragover", (ev) => {
    const li = overRow(ev);
    if (dragP < 0 || !li) return;
    ev.preventDefault();
    const r = li.getBoundingClientRect(), after = ev.clientY > r.top + r.height / 2;
    clearOver();
    li.classList.add(after ? "over-after" : "over-before");
  });
  ol.addEventListener("drop", (ev) => {
    const li = overRow(ev);
    if (dragP < 0 || !li) return;
    ev.preventDefault();
    const r = li.getBoundingClientRect(), after = ev.clientY > r.top + r.height / 2;
    const p = dragP, target = +li.dataset.p;
    dragP = -1;
    clearOver();
    const from = order.indexOf(p);
    order.splice(from, 1);
    let to = order.indexOf(target) + (after ? 1 : 0);
    order.splice(to, 0, p);
    render();
  });
  ol.addEventListener("click", (ev) => {
    const b = ev.target.closest("button");
    if (!b || !dev || busy) return;
    const p = +b.closest("li").dataset.p, i = order.indexOf(p);
    if (b.dataset.act === "up") move(p, i - 1);
    else if (b.dataset.act === "down") move(p, i + 1);
    else if (b.dataset.act === "top") move(p, 0);
    else if (b.dataset.act === "factory") resetOne(p);
  });
}

/* ---- the device ---- */
async function readEdited() {
  edited.clear();
  for (const e of await dev.list()) edited.set(e.preset, { engine: e.engine, name: e.name });
}
async function readOrder() {
  const r = await dev.orderGet();
  deviceOrder = r.order;
  deviceCustom = r.custom;
  const seen = new Set();
  if (!deviceCustom) {                            // (0.4) no order of the user's: the natural one, USER last
    saved = NATURAL.slice();
    order = saved.slice();
    return;
  }
  saved = deviceOrder.filter((p) => exists(p) && !seen.has(p) && seen.add(p));
  for (const p of NATURAL) if (!seen.has(p)) saved.push(p);   // (a short order: the rest after it, natural)
  order = saved.slice();
}
async function readInfo() {
  info = await dev.info();
  $("info").hidden = false;
  $("iVer").textContent = version || "(unknown)";
  $("iPresets").textContent = `${NATURAL.length} shown (device key space ${info.presets})`;
  $("iEdited").textContent = `${info.edited} of ${info.capacity}`;
  $("iOrder").textContent = info.custom ? "custom" : "natural (factory)";
}
async function refresh(keepOrder = false) {
  await readInfo();
  await readEdited();
  if (!keepOrder) await readOrder();
  render();
}

function listPorts() {
  const fill = (sel, ports) => {
    const was = sel.value;
    sel.textContent = "";
    for (const p of ports) sel.append(new Option(p.name || p.id, p.id));
    // the Yei's port ("LIVEnPERF Yei", "Yei", "Jr-106", Felucca's, the SMK's own name; case ignored), the most specific first
    const guess = ports.find((p) => p.id === was) ||
      [/yei/i, /livenperf/i, /felucca/i, /jr-?106/i, /smk/i].reduce((g, re) => g || ports.find((p) => re.test(p.name || "")), undefined);
    if (guess) sel.value = guess.id;
    if (!ports.length) sel.append(new Option("(no ports)", ""));
  };
  if (!access) return;
  fill($("inSel"), [...access.inputs.values()]);
  fill($("outSel"), [...access.outputs.values()]);
}
async function ensureAccess() {
  if (access) return true;
  if (!navigator.requestMIDIAccess) { status("This browser has no Web MIDI. Use Chrome, Edge or Opera.", "err"); return false; }
  try { access = await navigator.requestMIDIAccess({ sysex: true }); }
  catch (e) { status("MIDI access was refused (SysEx permission is needed).", "err"); return false; }
  access.onstatechange = () => {
    listPorts();
    if (port && port.input.state === "disconnected") { disconnect(); status("The device was disconnected.", "err"); }
  };
  listPorts();
  return true;
}
function disconnect() {
  if (port) port.input.onmidimessage = null;
  if (link) link.close();
  dev = link = port = null;
  info = null;
  edited.clear();
  saved = NATURAL.slice();
  order = NATURAL.slice();
  $("info").hidden = true;
  render();
}
async function connect() {
  if (dev) { disconnect(); status("Disconnected."); return; }
  if (!(await ensureAccess())) return;
  const input = access.inputs.get($("inSel").value), output = access.outputs.get($("outSel").value);
  if (!input || !output) { status("Pick the device's MIDI input and output.", "err"); return; }
  await guarded("Connect", async () => {
    status("Connecting…");
    link = new Link((d) => output.send(d));
    input.onmidimessage = (e) => link && link.receive(e.data);
    if (input.open) await input.open().catch(() => {});
    port = { input, output };
    const d = new YeiDevice(link);
    version = await d.version();
    try { info = await d.info(); }
    catch { input.onmidimessage = null; link = port = null; throw new Error("no Yei Edition reply on this port (is it LIVEnPERF Yei Edition firmware?)"); }
    await d.pcount(info ? info.keySpace : 576);
    dev = d;
    await refresh();
    status(`Connected: ${edited.size} edited preset${edited.size === 1 ? "" : "s"}.`, "ok");
  });
}

/* ---- actions ---- */
async function writeOrder() {
  await guarded("Write order", async () => {
    const natural = same(order, NATURAL);
    status("Writing the order…");
    await dev.orderSet(natural ? [] : order, (c, n) => status(`Writing the order… ${c}/${n}`));
    await refresh();
    status(same(order, saved) && !dirty() ? "Order written and read back." : "Order written, but the read back differs.", dirty() ? "err" : "ok");
  });
}
async function resetOrder() {
  if (!(await ask("Put every preset back in the factory order? The device gets it when you press “Write order”.", "Reset order"))) return;
  order = NATURAL.slice();
  render();
  status("Factory order in the list: press “Write order” to send it.");
}
async function resetOne(p) {
  const e = edited.get(p);
  if (!(await ask(`Bring ${label(p)} “${e ? e.name : ""}” back to its factory sound “${factoryName(p)}”? Your version is deleted.`, "Back to factory"))) return;
  await guarded("Back to factory", async () => {
    const rc = await dev.reset(p);
    if (rc) throw new Error(rcText(rc));
    await refresh(true);
    status(`${label(p)} is factory again.`, "ok");
  });
}
async function resetAll() {
  if (!(await ask(`Bring all ${edited.size} edited presets back to their factory sounds? This cannot be undone (save a backup first). The order stays.`, "Reset all"))) return;
  await guarded("Reset all", async () => {
    const rc = await dev.resetAll();
    if (rc) throw new Error(rcText(rc));
    await refresh(true);
    status("Every preset is factory again.", "ok");
  });
}

const hex = (a) => a.map((v) => v.toString(16).padStart(2, "0")).join("");
const unhex = (s) => { if (!/^([0-9a-f]{2})*$/i.test(s)) throw new Error("bad record"); return s.match(/../g)?.map((h) => parseInt(h, 16)) || []; };
const b64 = (a) => btoa(String.fromCharCode(...a));
/** a backup's voice (base64 of 128 seven-bit bytes, as the LIVEnPERF editor writes it) */
function unb64(s) {
  let a;
  try { a = Array.from(atob(s), (c) => c.charCodeAt(0)); } catch { a = []; }
  if (a.length !== 128 || a.some((v) => v > 127)) throw new Error("a voice in the file is not valid");
  return a;
}
const plural = (n, one, many = one + "s") => `${n} ${n === 1 ? one : many}`;
const isFav = (p) => p >= FAV0 && p < FAV0 + FAV_N;
const prog = (v, max) => { const p = $("prog"); p.hidden = false; p.max = max || 1; p.value = v; };

async function backup() {
  await guarded("Backup", async () => {
    $("summary").textContent = "";
    const list = await dev.list();
    const presets = [], fav = [], total = list.length + FAV_N + 1;
    let step = 0, noVoice = 0;
    const add = async (to, p, g) => {
      const e = { preset: p, label: label(p), engine: g.engine, name: g.name, rec: hex(g.rec) };
      if (VOICE_ENG.includes(g.engine)) {
        const v = await dev.voiceGet(p);
        if (v) e.voice = b64(v);
        else if (dev.ownVoice(g.rec)) { e.noVoice = true; noVoice++; }
      }
      to.push(e);
    };
    prog(0, total);
    for (const [i, e] of list.entries()) {
      status(`Reading ${label(e.preset)} (${i + 1}/${list.length})…`);
      const g = await dev.get(e.preset);
      if (g.used) await add(presets, e.preset, g);
      prog(++step, total);
    }
    for (let p = FAV0; p < FAV0 + FAV_N; p++) {
      status(`Reading ${label(p)}…`);
      const g = await dev.favGet(p);
      if (g.used) await add(fav, p, g);
      prog(++step, total);
    }
    const o = await dev.orderGet();
    prog(total, total);
    const data = { format: BACKUP_FORMAT, version: 1, created: new Date().toISOString(), firmware: version,
      presets: info.presets, pcount: dev.P, customOrder: o.custom, order: o.custom ? o.order : [], edited: presets, fav };
    const blob = new Blob([JSON.stringify(data, null, 1)], { type: "application/json" });
    const a = document.createElement("a");
    const t = new Date(), z = (n) => String(n).padStart(2, "0");
    a.download = `yei-backup-${t.getFullYear()}${z(t.getMonth() + 1)}${z(t.getDate())}-${z(t.getHours())}${z(t.getMinutes())}.json`;
    a.href = URL.createObjectURL(blob);
    document.body.append(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(a.href), 10000);
    $("summary").textContent = `Backup saved: ${plural(presets.length, "edited preset")}, ${plural(fav.length, "favourite")}, ${o.custom ? "custom" : "factory"} order.` +
      (noVoice ? `\n${plural(noVoice, "J-DX7 sound")} went without the voice you sent to the keyboard: this firmware cannot read it back. Keep its .syx file.` : "");
    status("Backup saved.", "ok");
  });
}
function parseBackup(text) {
  let d;
  try { d = JSON.parse(text); } catch { throw new Error("not a JSON file"); }
  if (!d || d.format !== BACKUP_FORMAT || !Array.isArray(d.edited) || !Array.isArray(d.order)) throw new Error("not a Yei Edition backup");
  const seen = new Set();
  for (const p of d.order)
    if (!Number.isInteger(p) || p < 0 || p >= info.presets || seen.has(p) || !seen.add(p)) throw new Error("the order in the file is not valid for this device");
  if (d.fav === undefined) d.fav = [];             // (a file from before the favourites were in it)
  if (!Array.isArray(d.fav) || d.fav.some((e) => !isFav(e.preset))) throw new Error("a favourite in the file is not valid");
  for (const e of [...d.edited, ...d.fav]) {
    e.half = e.voice === undefined ? null : unb64(e.voice);
    if (!Number.isInteger(e.preset) || e.preset < 0 || e.preset >= info.keySpace || typeof e.rec !== "string") throw new Error("a preset in the file is not valid");
    e.bytes = unhex(e.rec);
    if (e.bytes.some((v) => v > 127)) throw new Error("a preset record in the file is not valid");
    try { dev.toPut(e.bytes, d.pcount || dev.P); } catch { throw new Error(`${label(e.preset)} in the file does not fit this firmware`); }
    if ((d.pcount || dev.P) !== dev.P) {
      e.bytes = dev.upRec(e.bytes, d.pcount);
      if (!e.bytes) throw new Error(`the file is from a firmware with ${d.pcount} parameters (this one: ${dev.P})`);
    }
  }
  return d;
}
/** the other half of a sound just written (YEI_VOICE_PUT), read back -> true when the device has it */
async function putHalf(e) {
  try {
    if (dev.voices === undefined) await dev.voiceGet(e.preset);   // (does this firmware have the command?)
    if (await dev.voicePut(e.preset, e.half)) return false;
    const v = await dev.voiceGet(e.preset);               // (envelopes it cannot read, it takes as plain ones and says nothing)
    return !!v && b64(v) === e.voice;
  } catch (x) { console.error(x); return false; }
}
async function restore(file) {
  let d;
  try { d = parseBackup(await file.text()); } catch (e) { status(`Restore: ${e.message}`, "err"); return; }
  const keep = new Set(d.edited.map((e) => e.preset));
  const drop = [...edited.keys()].filter((p) => !keep.has(p));
  const over = [];
  if (d.fav.length) await guarded("Restore", async () => {
    for (const e of d.fav) { const g = await dev.favGet(e.preset); if (g.used && hex(g.rec) !== hex(e.bytes)) over.push(`${label(e.preset)} “${g.name}”`); }
  });
  if (!(await ask(`Restore ${plural(d.edited.length, "edited preset")}${d.fav.length ? `, ${plural(d.fav.length, "favourite")}` : ""} and the ${d.customOrder ? "custom" : "factory"} order from “${file.name}”?` +
    (drop.length ? ` ${drop.length} preset${drop.length === 1 ? "" : "s"} edited on the device but not in the file go back to factory.` : "") +
    (over.length ? ` These favourites on the device are replaced: ${over.join(", ")}.` : ""), "Restore"))) return;
  await guarded("Restore", async () => {
    const sounds = [...d.edited, ...d.fav], total = drop.length + sounds.length + 1;
    let step = 0, okN = 0, favN = 0, half = 0, cz = 0, dx = 0;
    const fails = [];
    $("summary").textContent = "";
    prog(0, total);
    for (const p of drop) {
      status(`Factory sound for ${label(p)}…`);
      const rc = await dev.reset(p);
      if (rc) fails.push(`${label(p)} back to factory: ${rcText(rc)}`);
      prog(++step, total);
    }
    for (const e of sounds) {
      status(`Writing ${label(e.preset)} “${e.name}” (${step - drop.length + 1}/${sounds.length})…`);
      const rc = isFav(e.preset) ? await dev.favPut(e.preset, e.bytes) : await dev.put(e.preset, e.bytes);
      if (rc) fails.push(`${label(e.preset)} “${e.name}”: ${rcText(rc)}`);
      else {
        if (isFav(e.preset)) favN++; else okN++;
        if (e.half && !(await putHalf(e))) { if (e.engine === VOICE_ENG[0]) dx++; else cz++; }
        else if (!e.half && dev.ownVoice(e.bytes)) half++;
      }
      prog(++step, total);
    }
    status("Writing the order…");
    let orderOk = true;
    try { await dev.orderSet(d.customOrder ? d.order : []); } catch (e) { orderOk = false; fails.push(`order: ${e.message}`); }
    prog(++step, total);
    await refresh();
    if (cz) fails.push(`${plural(cz, "J-CZ1 sound")} came back without ${cz === 1 ? "its" : "their"} envelopes`);
    if (dx) fails.push(`${plural(dx, "J-DX7 sound")} came back without ${dx === 1 ? "its" : "their"} own voice`);
    if (half) fails.push(`${plural(half, "J-DX7 sound")}: the backup does not have the voice you had sent to the keyboard`);
    $("summary").textContent = `Restored ${okN} of ${d.edited.length} edited presets` + (d.fav.length ? `, ${favN} of ${plural(d.fav.length, "favourite")}` : "") + (drop.length ? `, ${drop.length} back to factory` : "") +
      `; order ${orderOk ? "written" : "NOT written"} (${d.customOrder ? "custom" : "factory"}).` + (fails.length ? "\nProblems:\n" + fails.join("\n") : "");
    status(fails.length ? `Restore finished with ${fails.length} problem${fails.length === 1 ? "" : "s"}.` : "Restore done.", fails.length ? "err" : "ok");
  });
}

/* ---- wiring ---- */
$("connect").onclick = connect;
$("rescan").onclick = async () => { if (await ensureAccess()) listPorts(); };
$("writeOrder").onclick = writeOrder;
$("revert").onclick = () => { order = saved.slice(); render(); status("Order changes dropped."); };
$("resetOrder").onclick = resetOrder;
$("resetAll").onclick = resetAll;
$("backup").onclick = backup;
$("restore").onclick = () => $("restoreFile").click();
$("restoreFile").onchange = () => { const f = $("restoreFile").files[0]; $("restoreFile").value = ""; if (f) restore(f); };
$("filter").oninput = applyFilter;
window.addEventListener("beforeunload", (e) => { if (dev && dirty()) { e.preventDefault(); e.returnValue = ""; } });
setupList();
legend();
saved = NATURAL.slice();
order = NATURAL.slice();
render();
if (navigator.requestMIDIAccess) ensureAccess();
else status("This browser has no Web MIDI. Use Chrome, Edge or Opera.", "err");
