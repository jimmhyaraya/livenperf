// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF editor: PLAY (P2), an on-screen piano to hear sounds without the unit.
//
// Wiring (app.js):
//   import { playPanel, attachKeyboard } from "./play.js";   // transport.js now also exports emuMidi(bytes)
//   const el = playPanel({ h, T, send: (b) => PT.emuMidi(b) || (conn && conn.mock ? (conn.mock.send?.(b), true) : false),
//                          channel: () => 0 /* optional: 0-15, e.g. the selected sound's channel */,
//                          onOpen: () => openEmu-flow /* optional: default window.open of ../emu/?editor=1 in the
//                                                         "livenperf-emu" tab, the one transport.js reuses */ });
//   send(bytes) gets one channel message ([0x90|ch, note, vel] / [0x80|ch, note, 0]) and returns true if delivered.
//   Append `el` where wanted. If send returns false the panel offers "Open emulator" and "Sound in this page".
//   Call el.setConnected(bool) when the link changes (hides the hint). el.detach() on removal (keys + all-notes-off).
//   attachKeyboard(sendFn) alone gives the computer keys (A-L, W-P; Z/X octave) without the panel; it returns detach.
// The "Sound in this page" option puts the emulator (../emu/?editor=1) in a small iframe of this page: it is same
// origin, nothing forbids framing it (no X-Frame-Options / CSP in the site), and it answers {lnp:"hello"} with
// {lnp:"ready", midi:true} to any same-origin window. But its audio only starts at ITS "Power on" button, a click
// inside the frame (a gesture of the parent does not count), so the frame is shown, not hidden, until it is on.
const WHITE = [0, 2, 4, 5, 7, 9, 11], BLACK = { 0: 1, 1: 3, 3: 6, 4: 8, 5: 10 };   // (black key after white i: semitone)
// computer key (KeyboardEvent.code) -> semitone from the octave's C
export const KEYMAP = { KeyA: 0, KeyW: 1, KeyS: 2, KeyE: 3, KeyD: 4, KeyF: 5, KeyT: 6, KeyG: 7, KeyY: 8, KeyH: 9, KeyU: 10, KeyJ: 11, KeyK: 12, KeyO: 13, KeyL: 14, KeyP: 15 };
export const noteMsg = (on, ch, note, vel) => [(on ? 0x90 : 0x80) | (ch & 15), note & 127, on ? Math.max(1, Math.min(127, vel | 0)) : 0];

const core = { oct: 3, vel: 100, down: new Map(), sendFn: null, chFn: () => 0, ui: new Set(), off: null };
const base = () => core.oct * 12;                        // (octave 3: C3 = note 48)
const refresh = () => core.ui.forEach((f) => f());
function emit(msg) { return core.sendFn ? core.sendFn(msg) : false; }
export function noteOn(note) {
  if (core.down.has(note)) return;
  const ch = core.chFn() | 0;
  core.down.set(note, ch);
  emit(noteMsg(true, ch, note, core.vel)); refresh();
}
export function noteOff(note) {
  if (!core.down.has(note)) return;
  const ch = core.down.get(note);
  core.down.delete(note);
  emit(noteMsg(false, ch, note, 0)); refresh();
}
export function allOff() {
  for (const [n, ch] of [...core.down]) emit(noteMsg(false, ch, n, 0));
  core.down.clear(); refresh();
}
export function setOctave(o) { allOff(); core.oct = Math.max(0, Math.min(8, o)); refresh(); }

export function attachKeyboard(sendFn, active) {   // active(): optional, the keys act only while it returns true
  if (core.off) core.off();
  core.sendFn = sendFn;
  const typing = (e) => { const t = e.target; return t && (/^(INPUT|TEXTAREA|SELECT)$/.test(t.tagName) || t.isContentEditable) && t.type !== "range" && t.type !== "checkbox"; };
  const held = new Map();                                 // (code -> note, so a key lifted after an octave change still ends its note)
  const dn = (e) => {
    if (typing(e) || e.ctrlKey || e.metaKey || e.altKey) return;
    if (active && !active()) return;
    if (e.code === "KeyZ" || e.code === "KeyX") { if (!e.repeat) setOctave(core.oct + (e.code === "KeyX" ? 1 : -1)); return; }
    const s = KEYMAP[e.code];
    if (s == null || e.repeat) return;
    const n = base() + s;
    if (n > 127) return;
    held.set(e.code, n); noteOn(n); e.preventDefault();
  };
  const up = (e) => { const n = held.get(e.code); if (n != null) { held.delete(e.code); noteOff(n); } };
  const bl = () => { held.clear(); allOff(); };
  window.addEventListener("keydown", dn); window.addEventListener("keyup", up); window.addEventListener("blur", bl);
  core.off = () => { window.removeEventListener("keydown", dn); window.removeEventListener("keyup", up); window.removeEventListener("blur", bl); allOff(); core.sendFn = null; core.off = null; };
  return core.off;
}

const panels = new Set();                                 // (setters of the panels, for the exported setCollapsed)
export function setCollapsed(b) { panels.forEach((f) => f(!!b)); }
// opts.collapsed (optional): true/false adds a "KEYBOARD" toggle; true starts as a single-line bar. Absent: always open.
import { helpOn } from "./help.js";
export function playPanel({ h, T, send, channel, onOpen, collapsed, demo }) {
  core.chFn = channel || (() => 0);
  let frame = null, ok = false, connected = null;
  const route = (m) => {                                  // (the editor's own bridge first, then the frame of this page)
    let r = false;
    try { r = !!send(m); } catch { r = false; }
    if (!r && frame && frame.contentWindow) { try { frame.contentWindow.postMessage({ lnp: "midi", bytes: m }, location.origin); r = frameOn; } catch { /* gone */ } }
    ok = r; show();
    return r;
  };
  let frameOn = false;
  const onMsg = (e) => { if (frame && e.source === frame.contentWindow && e.data && e.data.lnp === "ready") { frameOn = true; show(); } };
  window.addEventListener("message", onMsg);
  let hello = null;

  const keys = h("div", { class: "pkeys", role: "group", "aria-label": T("playKeys") });
  const kEls = new Map();
  const mk = (note, black, left) => {
    const k = h("div", { class: "pkey" + (black ? " blk" : ""), "data-n": note });
    if (left != null) k.style.left = left;
    kEls.set(note, k); keys.append(k);
  };
  const N = innerWidth < 600 ? 8 : 15;                     // white keys: 2 octaves and the top C (a phone: one)
  const build = () => {
    keys.textContent = ""; kEls.clear();
    for (let i = 0; i < N; i++) mk(base() + 12 * Math.floor(i / 7) + WHITE[i % 7], false);
    for (let i = 0; i < N - 1; i++) { const s = BLACK[i % 7]; if (s != null) mk(base() + 12 * Math.floor(i / 7) + s, true, ((i + 1) / N * 100 - 33 / N) + "%"); }
  };
  const nm = (n) => ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"][n % 12] + (Math.floor(n / 12) - 1);
  const octLbl = h("span", { class: "poct" });
  const velIn = helpOn(h("input", { type: "range", min: 1, max: 127, value: core.vel, "aria-label": T("playVel"), oninput: () => { core.vel = +velIn.value; velLbl.textContent = core.vel; } }), "play.vel", { T });
  const velLbl = h("span", { class: "pvel" }, core.vel);
  const helpTxt = h("span", {});
  const openBtn = helpOn(h("button", { type: "button", onclick: () => { if (onOpen) onOpen(); else window.open(new URL("../emu/?editor=1", location.href).href, "livenperf-emu"); } }, T("playOpen")), "play.open", { T });
  const frameBtn = helpOn(h("button", { type: "button", onclick: () => startFrame() }, T("playHere")), "play.here", { T });
  const fbox = h("div", { class: "pframe", hidden: true });
  const hint = h("div", { class: "phint" }, openBtn, frameBtn);
  function show() {
    const live = ok || connected === true || frameOn;
    hint.hidden = live && !(frame && !frameOn);
    helpTxt.textContent = T("playKeysHelp") + (demo && demo() ? " · " + T("playDemoMute") : hint.hidden ? "" : " · " + (frame && !frameOn ? T("playFramePower") : T("playNoBridge")));   // (RD-37: the Demo plays no sound, and says so)
    openBtn.hidden = !!frame && !frameOn; frameBtn.hidden = !!frame;
    fbox.hidden = !frame;
    frame && (frame.style.height = frameOn ? "0" : "");
    if (frame && frameOn) fbox.classList.add("on"); else fbox.classList.remove("on");
  }
  function startFrame() {
    if (frame) return;
    frame = h("iframe", { src: new URL("../emu/?editor=1", location.href).href, title: T("playHere"), allow: "autoplay" });
    fbox.append(frame);
    hello = setInterval(() => { if (frameOn) { clearInterval(hello); return; } try { frame.contentWindow.postMessage({ lnp: "hello" }, location.origin); } catch { /* loading */ } }, 500);
    show();
  }
  const sync = () => {
    octLbl.textContent = nm(base()) + " - " + nm(base() + (N === 8 ? 12 : 24));
    const idle = !kEls.size || kEls.get(base()) == null;
    if (idle) build();
    kEls.forEach((k, n) => k.classList.toggle("on", core.down.has(n)));
  };
  // pointer events: one note per pointer, slide to glide to another key; capture keeps the release
  const ptr = new Map();
  const at = (e) => { const el = document.elementFromPoint(e.clientX, e.clientY); return el && el.classList.contains("pkey") && keys.contains(el) ? +el.dataset.n : null; };
  keys.addEventListener("pointerdown", (e) => { const n = at(e); if (n == null) return; e.preventDefault(); try { keys.setPointerCapture(e.pointerId); } catch { /* touch */ } ptr.set(e.pointerId, n); noteOn(n); });
  keys.addEventListener("pointermove", (e) => { if (!ptr.has(e.pointerId)) return; const n = at(e), o = ptr.get(e.pointerId); if (n != null && n !== o) { noteOff(o); ptr.set(e.pointerId, n); noteOn(n); } });
  const rel = (e) => { if (ptr.has(e.pointerId)) { noteOff(ptr.get(e.pointerId)); ptr.delete(e.pointerId); } };
  keys.addEventListener("pointerup", rel); keys.addEventListener("pointercancel", rel);

  const hasToggle = collapsed != null;
  const el = h("section", { class: "card play playbox" },
    h("div", { class: "prow" },
      hasToggle ? helpOn(h("button", { type: "button", class: "pkb", "aria-expanded": "true", onclick: () => setCol(!el.classList.contains("collapsed")) }, "KEYBOARD"), "play.fold", { T }) : null,
      h("div", { class: "poctg" },
        helpOn(h("button", { type: "button", "aria-label": T("playOctDn"), onclick: () => setOctave(core.oct - 1) }, "-"), "play.octDn", { T }),
        octLbl,
        helpOn(h("button", { type: "button", "aria-label": T("playOctUp"), onclick: () => setOctave(core.oct + 1) }, "+"), "play.octUp", { T })),
      h("label", { class: "pv vc" }, h("span", { class: "vclab" }, T("playVel")), velIn, velLbl),
      h("div", { class: "pact" }, hint)),
    keys, h("p", { class: "muted pkh" }, helpTxt), fbox);
  function setCol(b) { el.classList.toggle("collapsed", !!b); const t = el.querySelector(".pkb"); if (t) t.setAttribute("aria-expanded", b ? "false" : "true"); if (b) allOff(); }
  el.setCollapsed = setCol;
  panels.add(setCol);
  if (collapsed) setCol(true);
  core.ui.add(sync);
  attachKeyboard(route, () => el.isConnected && !el.classList.contains("collapsed") && el.getClientRects().length > 0);
  core.sendFn = route;
  sync(); show();
  el.setConnected = (b) => { connected = !!b; show(); };
  el.detach = () => { core.ui.delete(sync); panels.delete(setCol); window.removeEventListener("message", onMsg); clearInterval(hello); if (core.off) core.off(); el.remove(); };
  return el;
}
