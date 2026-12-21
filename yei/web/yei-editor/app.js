// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
// LIVEnPERF Yei Edition: the preset editor page (index.html). Web MIDI SysEx with the Yei commands 82..89
// (yei-proto.js). Preset number (the device's key) = group * 64 + bank * 8 + n; groups A B C D M P O E U (names.js,
// generated from the firmware sources by tools/gen_yei_names.py). Yei 0.3: the player sees no groups or banks: each
// synth's presets numbered 1..N in a row (J-106: A B C D, 1..256), the user's slots USER 1..32, as the keyboard shows them
// (jr106.c jr_lin); the list shows the synth and that number.
import { YEI_NAMES } from "./names.js";
import { Link, YeiDevice, rcText, parseTapePack } from "./yei-proto.js";

const $ = (id) => document.getElementById(id);
const GS = YEI_NAMES.gsize, GROUPS = YEI_NAMES.groups;
const SYNTH_COLOR = { "J-106": "var(--g106)", "J-MINI": "var(--gmono)", "J-PRO": "var(--gfive)", "J-FISA": "var(--gcombo)",
  "J-C80": "var(--g80)", "J-CZ1": "var(--gcz1)", "J-B3": "var(--gb3)", "J-BEAT": "var(--gbeat)", "J-TAPE": "var(--gtape)", USER: "var(--guser)" };
const BACKUP_FORMAT = "livenperf-yei-backup";

/* ---- the presets (the firmware's numbering) ---- */
const grp = (p) => GROUPS[Math.floor(p / GS)];
const exists = (p) => p >= 0 && p < GROUPS.length * GS && (p % GS) < grp(p).names.length;
const factoryName = (p) => grp(p).names[p % GS] || "";
// (Yei 0.3.1) the natural order as the firmware's (yei_store.h yei_nat_at): J-MINI's and J-PRO's INIT from their
// 4th / 5th place to their 24th, the ones after it one up (the keys stay)
const NAT_INIT = { 4: 3, 5: 4 }, NAT_N = 24;
const natAt = (k) => {
  const g = Math.floor(k / GS), n = k % GS, i = NAT_INIT[g];
  if (i === undefined || n < i || n >= NAT_N) return k;
  return g * GS + (n === NAT_N - 1 ? i : n + 1);
};
const NATURAL = [];
// (0.4) the groups in the keyboard's list order: J-CZ1 (Z), J-B3 (H) and (0.5) J-BEAT (R) come after U in the numbers,
// USER stays last
const GORDER = GROUPS.map((g, i) => i).sort((a, b) => (GROUPS[a].letter === "U") - (GROUPS[b].letter === "U"));
for (const g of GORDER) for (let n = 0; n < GS; n++) { const p = natAt(g * GS + n); if (exists(p)) NATURAL.push(p); }
const LIN = new Map();                            // preset -> its number in its synth's list, 1..N (USER: its slot)
{ const n = {}; for (const p of NATURAL) { const s = grp(p).synth; n[s] = (n[s] || 0) + 1; LIN.set(p, n[s]); } }
const num = (p) => LIN.get(p);
const label = (p) => `${grp(p).synth} ${num(p)}`;  // "J-106 12", "J-MINI 3", "USER 14"

/* ---- state ---- */
let access = null, dev = null, link = null, port = null;
let info = null, version = "";
let deviceOrder = [], deviceCustom = false;     // the device's whole order (its presets), as read
let order = [], saved = [];                       // what the list shows / what the device has (existing presets only)
const edited = new Map();                         // preset -> {engine, name}
let busy = false;
let tapesOn = false;                              // J-TAPE's tapes in USR1 / USR2 (SMP_INFO)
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
  for (const id of ["resetAll", "backup", "restore", "tapeLoad"]) $(id).disabled = !on;
  $("tapeRemove").disabled = !on || !tapesOn;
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
    nm.textContent = "User slot " + num(p);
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
/* (0.5) J-TAPE's tapes: what USR1 / USR2 hold */
async function readTapes() {
  let s = [];
  try { s = (await dev.smpInfo()).slice(0, 2); } catch (e) {   // (QA ED-05) no answer (cut, unplugged): say so, keep Remove
    $("tapeNow").textContent = /timeout/.test(e.message) ? "(the keyboard did not answer: reconnect it to see its tapes)" : "(this firmware has no tape slots)";
    if (!/timeout/.test(e.message)) tapesOn = false;
    return;
  }
  const set = s.filter((x) => x.zones);
  tapesOn = set.length > 0;
  const name = (x) => x.name.replace(/\d+$/, "");
  $("tapeNow").textContent = !set.length ? "none: J-TAPE plays a sine" :
    `${[...new Set(set.map(name))].join(" + ")} (${set.reduce((n, x) => n + x.zones, 0)} tapes, ${set.reduce((n, x) => n + x.kib, 0)} KiB)` +
    (set.length < 2 || new Set(set.map(name)).size > 1 ? ": half a set (the keyboard says HALF SET), load a whole set again" : "");
}
async function loadTapes(file) {
  let slots;
  try { slots = parseTapePack(new Uint8Array(await file.arrayBuffer())); } catch (e) { status(`Tapes: ${e.message}`, "err"); return; }
  const nm = slots[0].name.replace(/\d+$/, "");
  if (!(await ask(`Load the ${nm} tapes from “${file.name}” (${Math.round(slots.reduce((n, s) => n + s.data.length, 0) / 1024)} KiB) into the keyboard? They replace the tapes it has (and anything else in its user sample area; the stock firmware rebuilds its own if you go back to it). Keep it connected until it finishes.`, "Load tapes"))) return;
  await guarded("Load tapes", async () => {
    const p = $("tapeProg");
    p.hidden = false;
    p.value = 0;
    try {
      await dev.loadTapes(slots, (d, t) => { p.max = t; p.value = d; status(`Loading the ${nm} tapes… ${Math.round(100 * d / t)} %`); });
    } catch (e) {                                  // (QA ED-01 / ED-02) say what the keyboard has now
      p.hidden = true;
      try { await readTapes(); } catch { /* (disconnected: refreshed when it is back) */ }
      throw new Error(`the ${nm} tapes did not finish loading (${e.message}). The keyboard may now have part of a tape set, or none: reconnect if needed and load ${nm} again.`);
    }
    await readTapes();
    p.hidden = true;
    status(`${nm} tapes loaded: J-TAPE plays them.`, "ok");
  });
}
async function removeTapes() {
  if (!(await ask("Remove J-TAPE's tapes from the keyboard? J-TAPE then plays a sine until you load them again.", "Remove"))) return;
  await guarded("Remove tapes", async () => {
    const rc = await dev.removeTapes();
    await readTapes();
    if (rc) throw new Error(`a slot could not be cleared (${rc})`);
    status("Tapes removed.", "ok");
  });
}
async function refresh(keepOrder = false) {
  await readInfo();
  await readTapes();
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
  tapesOn = false;
  $("tapeNow").textContent = "-";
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
const prog = (v, max) => { const p = $("prog"); p.hidden = false; p.max = max || 1; p.value = v; };

async function backup() {
  await guarded("Backup", async () => {
    $("summary").textContent = "";
    const list = await dev.list();
    const presets = [];
    prog(0, list.length + 1);
    for (const [i, e] of list.entries()) {
      status(`Reading ${label(e.preset)} (${i + 1}/${list.length})…`);
      const g = await dev.get(e.preset);
      if (g.used) presets.push({ preset: e.preset, label: label(e.preset), engine: g.engine, name: g.name, rec: hex(g.rec) });
      prog(i + 1, list.length + 1);
    }
    const o = await dev.orderGet();
    prog(list.length + 1, list.length + 1);
    const data = { format: BACKUP_FORMAT, version: 1, created: new Date().toISOString(), firmware: version,
      presets: info.presets, pcount: dev.P, customOrder: o.custom, order: o.custom ? o.order : [], edited: presets };
    const blob = new Blob([JSON.stringify(data, null, 1)], { type: "application/json" });
    const a = document.createElement("a");
    const t = new Date(), z = (n) => String(n).padStart(2, "0");
    a.download = `yei-backup-${t.getFullYear()}${z(t.getMonth() + 1)}${z(t.getDate())}-${z(t.getHours())}${z(t.getMinutes())}.json`;
    a.href = URL.createObjectURL(blob);
    document.body.append(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(a.href), 10000);
    $("summary").textContent = `Backup saved: ${presets.length} edited preset${presets.length === 1 ? "" : "s"}, ${o.custom ? "custom" : "factory"} order.`;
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
  for (const e of d.edited) {
    if (!Number.isInteger(e.preset) || e.preset < 0 || e.preset >= info.keySpace || typeof e.rec !== "string") throw new Error("a preset in the file is not valid");
    e.bytes = unhex(e.rec);
    if (e.bytes.some((v) => v > 127)) throw new Error("a preset record in the file is not valid");
    try { dev.toPut(e.bytes, d.pcount || dev.P); } catch { throw new Error(`${label(e.preset)} in the file does not fit this firmware`); }
    if ((d.pcount || dev.P) !== dev.P) throw new Error(`the file is from a firmware with ${d.pcount} parameters (this one: ${dev.P})`);
  }
  return d;
}
async function restore(file) {
  let d;
  try { d = parseBackup(await file.text()); } catch (e) { status(`Restore: ${e.message}`, "err"); return; }
  const keep = new Set(d.edited.map((e) => e.preset));
  const drop = [...edited.keys()].filter((p) => !keep.has(p));
  if (!(await ask(`Restore ${d.edited.length} edited preset${d.edited.length === 1 ? "" : "s"} and the ${d.customOrder ? "custom" : "factory"} order from “${file.name}”?` +
    (drop.length ? ` ${drop.length} preset${drop.length === 1 ? "" : "s"} edited on the device but not in the file go back to factory.` : ""), "Restore"))) return;
  await guarded("Restore", async () => {
    const total = drop.length + d.edited.length + 1;
    let step = 0, okN = 0;
    const fails = [];
    $("summary").textContent = "";
    prog(0, total);
    for (const p of drop) {
      status(`Factory sound for ${label(p)}…`);
      const rc = await dev.reset(p);
      if (rc) fails.push(`${label(p)} back to factory: ${rcText(rc)}`);
      prog(++step, total);
    }
    for (const e of d.edited) {
      status(`Writing ${label(e.preset)} “${e.name}” (${step - drop.length + 1}/${d.edited.length})…`);
      const rc = await dev.put(e.preset, e.bytes);
      if (rc) fails.push(`${label(e.preset)} “${e.name}”: ${rcText(rc)}`); else okN++;
      prog(++step, total);
    }
    status("Writing the order…");
    let orderOk = true;
    try { await dev.orderSet(d.customOrder ? d.order : []); } catch (e) { orderOk = false; fails.push(`order: ${e.message}`); }
    prog(++step, total);
    await refresh();
    $("summary").textContent = `Restored ${okN} of ${d.edited.length} edited presets` + (drop.length ? `, ${drop.length} back to factory` : "") +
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
$("tapeLoad").onclick = () => $("tapeFile").click();
$("tapeFile").onchange = () => { const f = $("tapeFile").files[0]; $("tapeFile").value = ""; if (f) loadTapes(f); };
$("tapeRemove").onclick = removeTapes;
window.addEventListener("beforeunload", (e) => { if (dev && dirty()) { e.preventDefault(); e.returnValue = ""; } });
setupList();
legend();
saved = NATURAL.slice();
order = NATURAL.slice();
render();
if (navigator.requestMIDIAccess) ensureAccess();
else status("This browser has no Web MIDI. Use Chrome, Edge or Opera.", "err");
