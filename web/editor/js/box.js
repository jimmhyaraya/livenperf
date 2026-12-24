// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// The editor on board: its two ways to the instrument and what a phone needs around the same pages (a door, a bottom bar, a drawer, the
// value big over the finger). The box serves this page itself and answers at ws://<it>/ws: one whole SysEx a binary message, channel
// messages of 3 bytes, and JSON for the rest: {t: hello} -> {t: auth, pin, take} -> {t: ok} | {t: no, why: pin | wait | busy, s}, ping / pong, and
// {t: bye, why: taken | off | idle} when it ends. The VIBE's window has no network: window.vibe.send(frame), vibe.onData(cb).
import { Link, splitFrames } from "./proto.js";

export const BOX_PROTO = 1;
const BEAT = 5000, DEAD = 15000;
let out = null, note = null;                             // (the open way's raw send; how a note goes, where it is not by that: its loudness 0 to 1)
const err = (key, more) => Object.assign(new Error(key), { key }, more);
// identity from what the box says: its firmware "2.7" (or "2.7.1") as the USB's 567270
export const boxId = (m) => { const v = /^(\d+)\.(\d+)(?:\.(\d+))?/.exec(m.fw || ""), ye = /yei/i.test(m.model || ""), n = v ? (ye ? 568000 : 567000) + v[1] * 100 + v[2] * 10 + +(v[3] || 0) : 0; return { text: `${m.model}_${n}`, model: String(m.model || ""), version: n }; };
const slow = (link) => Object.assign((r, o = {}) => link.request(r, { ...o, timeout: Math.max(1500, o.timeout || 0) }), { wide: link.wide });   // (TCP loses nothing: asked again only when it really did not answer)

// onLost(why): "cut" (the network, the phone asleep) or the box's bye
export function openBox({ pin = "", take = false, url, onPush, onLost, WS = globalThis.WebSocket } = {}) {
  return new Promise((ok, no) => {
    let up = false, over = false, last = Date.now(), beat = null, link = null, hello = null; const ws = new WS(url || `ws://${location.host}/ws`); ws.binaryType = "arraybuffer";
    const end = (e, why) => { if (over) return; over = true; clearInterval(beat); clearTimeout(first); if (link) link.close(); if (out === send) out = null; try { ws.close(); } catch { /* closed */ } if (up) { if (onLost && why) onLost(why); } else no(e || err("bxNo")); };
    const send = (b) => { if (ws.readyState !== 1) throw new Error("closed"); ws.send(Uint8Array.from(b)); }, tell = (o) => ws.readyState === 1 && ws.send(JSON.stringify(o));
    const first = setTimeout(() => end(err("bxNo")), 8000);
    ws.onclose = () => end(null, "cut"); ws.onerror = () => end(null, "cut");
    ws.onmessage = (e) => {
      last = Date.now();
      if (typeof e.data !== "string") { if (link) link.receive(new Uint8Array(e.data)); return; }
      let m; try { m = JSON.parse(e.data); } catch { return; }
      if (m.t === "hello") { hello = m; if (m.proto !== BOX_PROTO) { end(err("bxProto")); return; } tell({ t: "auth", pin: String(pin), take: take ? 1 : 0 }); }
      else if (m.t === "no") end(err({ pin: "bxPin", wait: "bxWait", busy: "bxBusy" }[m.why] || "bxNo", { s: m.s | 0 }));
      else if (m.t === "bye") end(err("bxOff"), m.why || "off");
      else if (m.t === "ok" && hello && !up) {
        up = true; clearTimeout(first); link = new Link(send, { timeout: 1500, onPush }); out = send;
        beat = setInterval(() => { if (Date.now() - last > DEAD) end(null, "cut"); else tell({ t: "ping" }); }, BEAT);
        ok({ name: hello.model || "LIVEnPERF", id: boxId(hello), rq: slow(link), close: () => end(), alive: () => Date.now() - last });
      }
    };
  });
}

export async function openVibe({ onPush, vibe = globalThis.vibe } = {}) {
  if (!vibe || !vibe.send || !vibe.onData) throw err("bxNoVibe");
  const send = (b) => vibe.send(Uint8Array.from(b)), link = new Link(send, { timeout: 1500, onPush, wide: 8 }); vibe.onData((d) => { for (const f of splitFrames(d instanceof ArrayBuffer ? new Uint8Array(d) : d)) link.receive(f); });   // (several replies may come in one)
  await link.request([1, []], { retries: 3 }).catch((e) => { link.close(); throw Object.assign(e, { key: "bxNoVibe" }); }); out = send; note = vibe.note ? (n, v) => vibe.note(n, v) : null;
  return { name: "VIBE", id: null, rq: slow(link), close: () => { link.close(); if (out === send) out = note = null; } };
}
// one channel message to the instrument, while there is a way open
export function boxMidi(b) { if (!out || b.length !== 3 || (b[0] & 15) === 15) return false; const k = b[0] & 0xF0; try { if (!note) out(b); else if (k === 0x90 || k === 0x80) note(b[1], k === 0x90 ? b[2] / 127 : 0); else return false; return true; } catch { return false; } }

// ---------------------------------------------------------------- the shell ---
// c: {h, T, connect(o), tab(), go(tab), host, sed()}
export function shell(c) {
  const { h, T } = c, $ = (id) => document.getElementById(id), q = new URLSearchParams(location.hash.slice(1));
  let pin = (q.get("pin") || "").replace(/\D/g, "").slice(0, 6) || sessionStorage.getItem("lnp-pin") || "", state = "", wait = 0, tries = 0, timer = null, open = false; if (location.hash) history.replaceState(null, "", location.pathname + location.search);
  document.body.classList.add("box", "on-" + c.host);
  // the lesser pages and the files' buttons live in a drawer; the bar keeps the four a player goes to
  const tabs = $("tabs"), MAIN = ["ye", "synth", "sounds", "set", "kits"], more = h("button", { type: "button", class: "mbtn", "aria-haspopup": "true", onclick: (e) => { e.stopPropagation(); drawer(!open); } }), pages = h("div", { class: "mpages" }), files = h("div", { class: "mfiles" }), sheet = h("div", { class: "msheet", hidden: true, role: "dialog", onclick: (e) => { if (e.target.closest("[data-tab], button:not(.hlp)") || e.target === sheet) drawer(false); } }, h("div", { class: "mbox" }, pages, files));
  for (const b of [...tabs.children]) if (!MAIN.includes(b.dataset.tab)) pages.append(b); tabs.append(more); document.body.append(sheet); pages.onclick = (e) => tabs.onclick(e);
  for (const id of ["bRead", "bSave", "fOpen", "bLang", "bOff"]) { const e = $(id); files.append(id === "fOpen" ? e.closest("label") : e); }
  function drawer(on) { open = on; sheet.hidden = !on; more.setAttribute("aria-expanded", String(on)); more.classList.toggle("on", on); }
  document.addEventListener("keydown", (e) => { if (e.key === "Escape" && open) drawer(false); });

  // a knob under the finger: its name and value over it
  const bub = h("div", { class: "bub", hidden: true }, h("b"), h("span")); document.body.append(bub); let at = null;
  const tell = () => { if (!at || !at.isConnected) { bub.hidden = true; at = null; return; } if (bub.hidden) { if (!at.classList.contains("on")) return; bub.hidden = false; } const r = at.getBoundingClientRect(), w = bub.offsetWidth; bub.firstChild.textContent = at.getAttribute("aria-label") || ""; bub.lastChild.textContent = at.getAttribute("aria-valuetext") || ""; bub.style.left = Math.max(6, Math.min(innerWidth - w - 6, r.left + r.width / 2 - w / 2)) + "px"; bub.style.top = Math.max(6, r.top - bub.offsetHeight - 14) + "px"; };
  document.addEventListener("pointerdown", (e) => { const k = e.pointerType !== "mouse" && e.target.closest && !e.target.closest(".hlp, .hlpc") && e.target.closest(".vc[role=slider]"); if (k) at = k; });
  document.addEventListener("pointermove", () => { if (at) requestAnimationFrame(tell); }); for (const n of ["pointerup", "pointercancel"]) document.addEventListener(n, () => { at = null; bub.hidden = true; });

  // a question in the page itself: the browser's own box stops everything, and a window inside another program may not have it
  const qs = h("div", { class: "msheet askq", hidden: true }); document.body.append(qs); let done = null; const answer = (v) => { const d = done; done = null; qs.hidden = true; qs.replaceChildren(); if (d) d(v); };
  qs.onclick = (e) => { if (e.target === qs) answer(false); }; document.addEventListener("keydown", (e) => { if (e.key === "Escape" && done) answer(false); });
  const askq = (text, yes, inp) => new Promise((ok) => { answer(false); done = ok; const from = document.activeElement, y = h("button", { type: "button", class: "primary", onclick: () => answer(inp ? inp.value : true) }, yes); qs.append(h("div", { class: "mbox", role: "alertdialog", "aria-modal": "true", "aria-label": text }, text.split("\n\n").map((t) => h("p", {}, t)), inp || null, h("div", { class: "askb" }, h("button", { type: "button", onclick: () => { answer(false); if (from && from.isConnected) from.focus(); } }, T("bxNoBtn")), y))); qs.hidden = false; if (inp) { inp.onkeydown = (e) => { if (e.key === "Enter") y.click(); }; inp.focus(); inp.select(); } else y.focus(); });

  // the door: the code of the box's screen
  const ask = (take) => { clearTimeout(timer); state = "going"; c.connect({ pin, take }); };
  const me = {
    ask: askq, askText: (text, was, yes) => askq(text, yes, h("input", { type: "text", class: "askt", value: was ?? "", "aria-label": text })).then((v) => (v === false ? null : v)),
    failed(e) { state = e.key || "bxNo"; wait = e.s || 0; if (state === "bxPin") { pin = ""; sessionStorage.removeItem("lnp-pin"); } if (state === "bxWait") { clearTimeout(timer); timer = setTimeout(() => { state = "bxPin"; pin = ""; c.render(); }, wait * 1000); } if (state === "bxNo" && tries) again(); c.render(); },
    up() { state = "up"; sessionStorage.setItem("lnp-pin", pin);   // (a phone drops a page left aside: opened again, it connects by itself)
      tries = 0; clearTimeout(timer); },
    // cut: the network's or the phone asleep: again by itself; taken by another editor or switched off: the person says
    lost(why) { state = { taken: "bxTaken", off: "bxOff", idle: "bxIdle" }[why] || "bxCut"; if (why === "off") pin = ""; tries = 0; if (state === "bxCut") again(); },
    first() { if (c.host === "vibe" || pin) ask(false); else state = ""; },
    bar() { more.textContent = T("bxMore"); sheet.setAttribute("aria-label", T("bxMore")); more.classList.toggle("in", !!pages.querySelector(".on")); },
    view() {
      const word = T({ "": "bxHello", going: "bxGoing" }[state] ?? state, { s: wait }), inp = h("input", { type: "text", inputmode: "numeric", autocomplete: "one-time-code", maxLength: 6, pattern: "[0-9]*", class: "pin", "aria-label": T("bxPinL"), value: pin, disabled: state === "going", oninput: (e) => { e.target.value = pin = e.target.value.replace(/\D/g, "").slice(0, 6); go.disabled = pin.length < 6; if (pin.length === 6 && state !== "bxBusy") ask(false); } });
      const hand = state === "bxBusy" || state === "bxTaken", go = h("button", { class: "primary", disabled: state === "going" || state === "bxWait" || pin.length < 6, onclick: () => ask(hand) }, T(hand ? "bxTake" : "bxGo"));
      return h("section", { class: "card door" }, h("img", { src: "pick.svg", alt: "", width: 56, height: 56 }), h("h2", {}, "LIVEnPERF"), h("p", { role: "status" }, word), c.host === "vibe" ? h("button", { class: "primary", onclick: () => ask(false) }, T("bxGo")) : h("form", { onsubmit: (e) => { e.preventDefault(); if (pin.length === 6) ask(hand); } }, inp, go));
    },
  };
  function again() { clearTimeout(timer); if (tries++ > 40) return; timer = setTimeout(() => ask(false), Math.min(500 * tries, 5000)); }
  document.addEventListener("visibilitychange", () => { if (!document.hidden && state === "bxCut" || !document.hidden && state === "bxNo" && tries) { tries = 1; ask(false); } });
  return me;
}
