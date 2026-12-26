// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor: in-line help (Jim 2026-12-18: "it is hard to know what the controls are for"). A small "?" button next
// to a control or a group opens a short explanation: with the mouse over it, with the keyboard focus on it, and with a click
// or a touch (phones have no hover). One popover for the whole page (so opening one closes the other); Esc, a click outside
// or Tab closes it; it stays inside the screen and does not cover the "?" it belongs to.
//   helpIcon("glo.click", { h, T, name: "CLICK" })  -> the button, or null when the words have no text "help.glo.click"
// (so a tab is covered a piece at a time). The words are STR "help.<id>" in i18n.js / i18n-device.js, EN and ES, with a
// "help.<id>$20" variant for a 2.0 unit when the 1.x wording differs (T does that).
let passAt = 0, pop = null, cur = null, pinned = false, tOpen = 0, tClose = 0, lastDown = 0, downBtn = null, wired = false;

function popover() {
  if (pop) return pop;
  pop = document.createElement("div");
  pop.id = "lnp-help"; pop.className = "hlp-pop"; pop.setAttribute("role", "tooltip"); pop.hidden = true;
  pop.addEventListener("pointerenter", () => clearTimeout(tClose));
  pop.addEventListener("pointerleave", (e) => { if (!pinned && e.pointerType !== "touch") later(close, 220); });
  document.body.append(pop);
  return pop;
}
const later = (fn, ms) => { clearTimeout(tClose); tClose = setTimeout(fn, ms); };

function place() {
  if (!cur || !pop || pop.hidden) return;
  if (!cur.btn.isConnected) { close(); return; }              // (the tab was drawn again: its button is gone)
  const vw = document.documentElement.clientWidth, vh = window.innerHeight, m = 8, gap = 8;
  const r = (cur.anchor || cur.btn).getBoundingClientRect();   // (a cell's corner ? or a control with data-help: the text goes beside the whole control)
  pop.style.maxHeight = ""; pop.style.left = "0px"; pop.style.top = "0px";
  const w = pop.offsetWidth, hh = pop.offsetHeight;
  const room = { top: r.top - gap - m, bottom: vh - r.bottom - gap - m };
  let side = cur.side || (cur.anchor ? "bottom" : cur.btn.closest("label, th, td") ? "top" : "bottom");   // (a field's "?" is above its control: the text goes up, not over it)
  if (room[side] < hh && room[side === "top" ? "bottom" : "top"] > room[side]) side = side === "top" ? "bottom" : "top";
  const tight = room[side] < hh;                              // (taller than the room: it scrolls inside)
  pop.style.overflowY = tight ? "auto" : "";
  if (tight) pop.style.maxHeight = Math.max(80, room[side]) + "px";
  const h2 = Math.min(hh, Math.max(80, room[side]));
  const left = Math.max(m, Math.min(vw - w - m, r.left + r.width / 2 - w / 2));
  const top = side === "top" ? r.top - gap - h2 : r.bottom + gap;
  pop.style.left = Math.round(left) + "px"; pop.style.top = Math.round(Math.max(m, top)) + "px";
  pop.style.setProperty("--ax", Math.round(Math.max(10, Math.min(w - 10, r.left + r.width / 2 - left))) + "px");
  pop.dataset.side = side;
}

function open(btn, text, side, pin, anchor) {
  clearTimeout(tClose); clearTimeout(tOpen);
  if (cur && cur.btn !== btn) release(cur.btn);
  const p = popover();
  cur = { btn, side, anchor }; pinned = !!pin;
  p.style.pointerEvents = anchor && !pin ? "none" : "";   // (a hover text over a control never gets in the way of the next click)
  p.textContent = text; p.hidden = false;
  if (btn.classList.contains("hlp")) btn.setAttribute("aria-expanded", "true");
  btn.setAttribute("aria-describedby", p.id);
  place();
}
function release(btn) { if (btn.classList.contains("hlp")) btn.setAttribute("aria-expanded", "false"); btn.removeAttribute("aria-describedby"); }
export function helpClose() { close(); }
function close() {
  clearTimeout(tOpen); clearTimeout(tClose);
  if (cur) release(cur.btn);
  cur = null; pinned = false;
  if (pop) pop.hidden = true;
}

function wire() {
  if (wired) return; wired = true;
  document.addEventListener("keydown", (e) => {
    if (e.key !== "Escape" || !cur) return;
    const b = cur.btn; close();
    if (document.activeElement === b) b.focus();
    e.stopPropagation();
  }, true);
  document.addEventListener("pointerdown", (e) => {
    // (QW-31-H11) the text of a cell's "?" lies over the cells below it: a touch on it that lands on another "?" opens that one's text
    if (cur && pinned && cur.anchor && e.target.closest && e.target.closest("#lnp-help")) {
      const under = document.elementsFromPoint(e.clientX, e.clientY).find((n) => n.classList && n.classList.contains("hlp") && !n.closest("#lnp-help"));
      if (under && under !== cur.btn) { e.preventDefault(); e.stopPropagation(); under.click(); passAt = Date.now(); return; }
    }
    lastDown = e.timeStamp; downBtn = e.target.closest ? e.target.closest(".hlp") : null;
    if (cur && !e.target.closest("#lnp-help") && !(e.target.closest && e.target.closest(".hlp") === cur.btn)) close();
  }, true);
  document.addEventListener("click", (e) => { if (passAt && Date.now() - passAt < 700) { e.preventDefault(); e.stopPropagation(); } passAt = 0; }, true);   // (the tap's own click, after the text moved)
  const again = () => { if (cur) place(); };
  window.addEventListener("resize", again);
  window.addEventListener("scroll", again, true);
}

export function helpIcon(id, { h, T, name, side } = {}) {
  const key = "help." + id, text = T(key);
  if (typeof text !== "string" || !text || text === key) return null;     // (no words for it yet)
  wire();
  const label = T("helpLabel") + (name ? ": " + name : "");
  const btn = h("button", { type: "button", class: "hlp", role: "button", "aria-label": label, "aria-expanded": "false", "aria-haspopup": "true" },
    h("span", { "aria-hidden": "true" }, "?"));
  const show = () => open(btn, T(key), side, false);
  btn.addEventListener("pointerenter", (e) => { if (e.pointerType === "touch") return; clearTimeout(tClose); clearTimeout(tOpen); tOpen = setTimeout(show, 120); });
  btn.addEventListener("pointerleave", (e) => { if (e.pointerType === "touch") return; clearTimeout(tOpen); if (cur && cur.btn === btn && !pinned) later(close, 220); });
  btn.addEventListener("focus", (e) => { if (downBtn !== btn || e.timeStamp - lastDown > 500) show(); });          // (the keyboard; a click opens it by itself)
  btn.addEventListener("blur", () => { if (cur && cur.btn === btn) close(); });
  btn.addEventListener("click", (e) => {
    e.preventDefault(); e.stopPropagation();
    if (cur && cur.btn === btn && pinned) close();
    else open(btn, T(key), side, true);
  });
  return btn;
}

// ---- the same text on any control ---------------------------------------------------------------------------------------------
// helpOn(el, "snd.edit", { T, corner, mode, side }) -> el. The text is STR "help.snd.edit". It sets data-help (the id), takes the native
// title away (one tooltip, not two) and gives the control aria-description. The mouse resting on it for 0.7 s (not with a button down),
// or the keyboard focus (Tab, not a click), shows the same popover as a "?". No text for the id: the control is left as it was.
//   corner: a small "?" in the corner of a value cell (shown on hover / focus with a mouse, always on a touch screen): a click or a tap
//           opens it and a second one closes it. A cell is dragged, so the corner stops the pointer before the cell sees it.
//   mode "focus": the keyboard only (a card in a list of 140: a hover text on each would be in the way; the list's "?" explains them).
let tr = null, hostEl = null, tHost = 0, viaKey = false, hostsWired = false;
const hostOf = (t) => (t && t.closest ? t.closest("[data-help]") : null);
// (data-hname: the control's name where it is not the one the text begins with)
const hostText = (h) => { const t = tr ? tr("help." + h.dataset.help) : ""; return h.dataset.hname ? t.replace(/^[^:.]{1,24}(?=: )/, h.dataset.hname) : t; };
function wireHosts() {
  if (hostsWired) return; hostsWired = true;
  document.addEventListener("pointermove", (e) => {
    if (e.pointerType === "touch" || e.buttons) return;
    let h = hostOf(e.target);
    if (!h && e.clientX != null) h = hostOf(document.elementFromPoint(e.clientX, e.clientY));   // (a disabled control gets no events of its own)
    if (h === hostEl) return;
    clearTimeout(tHost);
    if (hostEl && cur && !pinned && (cur.btn === hostEl || cur.anchor === hostEl)) close();
    hostEl = h;
    if (!h || pinned || h.dataset.hmode === "focus") return;
    tHost = setTimeout(() => { if (hostEl === h && h.isConnected && !pinned && !cur) open(h, hostText(h), h.dataset.hside, false, h); }, 700);
  }, true);
  document.documentElement.addEventListener("pointerleave", () => { clearTimeout(tHost); hostEl = null; if (cur && !pinned && cur.anchor) close(); });
  document.addEventListener("keydown", (e) => {
    viaKey = true;
    if (cur && !pinned && cur.anchor && !/^(Tab|Shift|Escape|Control|Alt|Meta)$/.test(e.key)) close();   // (a value changed or a letter typed: the text steps aside)
  }, true);
  // (QW-31-H01) a touch screen has no hover: holding a finger on a control (0.55 s) opens its text, and the tap that follows does nothing
  let tLong = 0, longX = 0, longY = 0, longDone = 0, longUp = 0;
  const longStop = () => clearTimeout(tLong);
  document.addEventListener("pointerdown", (e) => {
    viaKey = false; clearTimeout(tHost); longStop(); longDone = 0; longUp = 0;
    if (e.pointerType !== "touch") return;
    const h = hostOf(e.target); if (!h || (e.target.closest && e.target.closest(".hlp"))) return;
    longX = e.clientX; longY = e.clientY;
    tLong = setTimeout(() => { if (!h.isConnected) return; longDone = Date.now(); open(h, hostText(h), h.dataset.hside, true, h); }, 550);
  }, true);
  document.addEventListener("pointermove", (e) => { if (e.pointerType === "touch" && Math.hypot(e.clientX - longX, e.clientY - longY) > 10) longStop(); }, true);
  document.addEventListener("pointerup", () => { longStop(); if (longDone) longUp = Date.now(); }, true); document.addEventListener("pointercancel", longStop, true);
  document.addEventListener("contextmenu", (e) => { if (longDone) e.preventDefault(); }, true);
  document.addEventListener("click", (e) => { if (longDone && longUp && Date.now() - longUp < 500) { e.preventDefault(); e.stopPropagation(); } longDone = 0; longUp = 0; }, true);   // (QW-312-N1: the tap that ends the hold, however long it was)
  document.addEventListener("focusin", (e) => {
    const h = hostOf(e.target);
    if (!h || !viaKey || pinned) return;
    open(h, hostText(h), h.dataset.hside, false, h);
  }, true);
  document.addEventListener("focusout", (e) => { const h = hostOf(e.target); if (h && cur && cur.btn === h && !pinned) close(); }, true);
}
export function helpOn(el, id, { T, corner, mode, side } = {}) {
  const key = "help." + id, text = T(key);
  if (!el || typeof text !== "string" || !text || text === key) return el;
  tr = T; wire(); wireHosts();
  el.removeAttribute("title");
  el.dataset.help = id; el.setAttribute("aria-description", text);
  if (mode) el.dataset.hmode = mode;
  if (side) el.dataset.hside = side;
  if (corner && !el.querySelector(":scope > .hlpc")) {
    const c = document.createElement("span");
    c.className = "hlp hlpc"; c.setAttribute("aria-hidden", "true"); c.textContent = "?";
    c.addEventListener("pointerdown", (e) => e.stopPropagation());
    c.addEventListener("pointerenter", (e) => { if (e.pointerType === "touch" || pinned) return; clearTimeout(tClose); clearTimeout(tOpen); tOpen = setTimeout(() => open(c, hostText(el), side, false, el), 120); });
    c.addEventListener("pointerleave", (e) => { if (e.pointerType === "touch") return; clearTimeout(tOpen); if (cur && cur.btn === c && !pinned) later(close, 120); });
    c.addEventListener("click", (e) => {
      e.preventDefault(); e.stopPropagation();
      if (cur && cur.btn === c && pinned) close(); else open(c, hostText(el), side, true, el);
    });
    el.append(c);
  }
  return el;
}
