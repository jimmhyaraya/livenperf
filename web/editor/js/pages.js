// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// On board, how a preset's panel fits the window, the SYNTH page's (js/synth.js) and the Yei Edition's (js/yepage.js):
//   a phone upright: a section a screen, in the instrument's order, from one to the next sideways or by the chips; up and down only turns the
//     control under the finger. What is taller than the room left by the keys goes on in one more screen;
//   a phone on its side: two rows of the panel at a time, whole, as large as fits;
//   anything larger: the panel as it is.
// And the one row over it: previous, name, next, Save; the rest in "···" where there is no room.
const mq = (q) => (globalThis.matchMedia ? matchMedia(q) : { matches: false, addEventListener() {} });
const up = mq("(max-width: 860px) and (min-height: 481px) and (orientation: portrait)"), side = mq("(max-height: 480px) and (orientation: landscape)");
export const shape = () => (side.matches ? "side" : up.matches ? "up" : "wide");
const GAP = 8, FOLD = "lnp-keys-fold";
const folded = () => { const v = localStorage.getItem(FOLD); return v ? v === "1" : innerHeight <= 620; };

// c: {h, T, render}
export function boardPages(c) {
  const { h, T, render } = c; let more = false, at = 0, key = "", now = null;
  for (const m of [up, side]) m.addEventListener("change", () => { at = 0; more = false; if (now && now.isConnected) render(); });
  let tick = 0; addEventListener("resize", () => { cancelAnimationFrame(tick); tick = requestAnimationFrame(() => { if (now && now.isConnected) fit(now); }); });
  document.addEventListener("pointerdown", (e) => { if (more && e.target.closest && !e.target.closest(".sytools, .sydots, .msheet")) shut(); });
  document.addEventListener("keydown", (e) => { if (e.key === "Escape" && more) shut(); });
  const show = () => { for (const e of document.querySelectorAll(".sytools")) e.classList.toggle("open", more); for (const e of document.querySelectorAll(".sydots")) e.setAttribute("aria-expanded", String(more)); };
  function shut() { more = false; show(); }
  const dots = () => h("button", { type: "button", class: "sydots", "aria-expanded": String(more), "aria-label": T("syMore"), title: T("syMore"), onclick: () => { more = !more; show(); } }, "···");

  // o: {prev, next: a function or null, prevT, nextT, d, clean, onname, where: what is under the name, list: it opens, open, tools, save: [word, do]}
  function head(o) {
    const b = (go, w, t) => h("button", { class: "stp", type: "button", "aria-label": t, title: t, disabled: !go, onclick: go }, w);
    return h("header", { class: "sedhead synhead" + (shape() === "wide" ? "" : " tight") },
      h("div", { class: "syname" }, b(o.prev, "<", o.prevT), h("div", { class: "synm" },
        h("input", { type: "text", class: "sedname", "aria-label": T("name"), maxLength: 12, value: o.d.name, oninput: (e) => { o.d.name = o.clean(e.target.value); if (o.onname) o.onname(); }, onchange: (e) => { e.target.value = o.d.name; } }),
        h("button", { class: "sywh", type: "button", "aria-expanded": String(o.open), onclick: o.list }, o.where, h("span", { class: "sych", "aria-hidden": "true" }))), b(o.next, ">", o.nextT)),
      h("div", { class: "sedact sytools" + (more ? " open" : ""), role: "group", "aria-label": T("syMore") }, o.tools),
      h("div", { class: "syrows", role: "group", "aria-label": T("sySections") }), dots(), h("button", { class: "small primary sysave", onclick: o.save[1] }, o.save[0]));
  }

  const inner = (sec) => sec.querySelector(":scope > .prows, :scope > .scells");
  // a section's controls in the lines they are drawn in: [{row, els, h}]
  function lines(sec) {
    const box = inner(sec), rows = box ? [...box.querySelectorAll(":scope > .prow")] : [], out = [];
    for (const row of rows.length ? rows : box ? [box] : []) for (const e of row.children) { if (e.classList.contains("prcap")) continue; const y = e.offsetTop, last = out.at(-1); if (last && last.row === row && Math.abs(last.y - y) < 12) { last.els.push(e); last.h = Math.max(last.h, e.offsetHeight); } else out.push({ row, y, els: [e], h: e.offsetHeight }); }
    return out;
  }
  // what does not fit goes on in a section after it
  function split(sec, room) {
    const l = lines(sec), box = inner(sec); if (l.length < 2) return; const top = sec.querySelector("h4, .slab"), H = room - (top ? top.offsetHeight : 0) - 24, groups = [[]]; let sum = 0;
    for (const x of l) { if (groups.at(-1).length && sum + x.h + 12 > H) { groups.push([]); sum = 0; } groups.at(-1).push(x); sum += x.h + 12; }
    if (groups.length < 2) return; const name = sec.getAttribute("aria-label") || (top && top.firstChild ? top.firstChild.textContent : ""), cap = (x) => { const e = x.row.querySelector(":scope > .prcap"); return e ? e.textContent.trim() : ""; }, caps = groups.map((g) => cap(g[0])), named = caps.every((t) => t) && new Set(caps).size === caps.length;
    let after = sec; groups.forEach((g, i) => {
      const t = named ? caps[i] : i ? `${name} ${i + 1}` : name; if (!i) { if (named && top) top.textContent = t; sec.setAttribute("aria-label", t); return; }
      const s = sec.cloneNode(false), hd = top.cloneNode(true), bx = box.cloneNode(false); s.setAttribute("aria-label", t); (hd.firstChild && hd.firstChild.nodeType === 3 ? hd.firstChild : hd).textContent = t;
      let was = null, to = null; for (const x of g) { if (x.row === box) to = bx; else if (x.row !== was) { to = x.row.cloneNode(false); bx.append(to); was = x.row; } to.append(...x.els); }
      s.append(hd, bx); after.after(s); after = s;
    });
    for (const r of box.querySelectorAll(":scope > .prow")) if (!r.querySelector(".pcell, .psw")) r.remove();
  }

  const LIST = ".psec, .sedgrid > fieldset, .sgrp", word = (e) => e.getAttribute("aria-label") || (() => { const t = e.querySelector(".grt, legend, .slab"); return t ? (t.firstChild.nodeType === 3 ? t.firstChild.textContent : t.textContent).trim() : ""; })();
  const bottom = () => { const l = [document.getElementById("tabs"), now && now.querySelector(".playbox")].filter((e) => e && getComputedStyle(e).position === "fixed"); return l.reduce((s, e) => s + e.offsetHeight, 0); };
  function rail(ed) {
    const nav = ed.querySelector(".syrail"), pg = ed.querySelector(".sypg"), secs = [...pg.querySelectorAll(LIST)].filter((e) => word(e)), slide = shape() === "up", still = matchMedia("(prefers-reduced-motion: reduce)").matches ? "auto" : "smooth";
    const lit = (i) => { const l = [...nav.querySelectorAll("[data-i]")]; l.forEach((b, k) => { b.classList.toggle("on", k === i); if (k === i) b.setAttribute("aria-current", "true"); else b.removeAttribute("aria-current"); }); const b = l[i]; if (b) nav.scrollLeft = b.offsetLeft - nav.clientWidth / 2 + b.offsetWidth / 2; };
    nav.replaceChildren(dots(), ...secs.map((e, i) => h("button", { type: "button", "data-i": String(i), onclick: () => { if (slide) pg.scrollTo({ left: i * (pg.clientWidth + GAP), behavior: still }); else e.scrollIntoView({ block: "start", behavior: still }); } }, word(e))));
    if (!slide) { pg.onscroll = null; return; }
    at = Math.min(at, secs.length - 1); pg.scrollLeft = at * (pg.clientWidth + GAP); lit(at);
    pg.onscroll = () => { const i = Math.round(pg.scrollLeft / (pg.clientWidth + GAP)); if (i !== at) { at = i; lit(i); } };
  }

  function fit(ed) {
    const hd = ed.querySelector(".synhead"); if (shape() === "wide") { hd.classList.remove("tight"); const t = hd.querySelector(".sytools"), n = hd.querySelector(".syname"); if (innerHeight <= 560 || t.offsetHeight > 60 || n.offsetWidth < 260) hd.classList.add("tight"); } else hd.classList.add("tight");
    const pg = ed.querySelector(".sypg"), s = shape(), root = document.documentElement.style; root.setProperty("--kb", bottom() + "px"); if (s !== "side") for (const e of pg.querySelectorAll(".offpg")) e.classList.remove("offpg");
    const room = () => Math.max(230, innerHeight - (pg.getBoundingClientRect().top + scrollY) - bottom() - 12);
    if (s === "up") {
      if (!pg.dataset.cut) { pg.dataset.cut = "1"; pg.style.setProperty("--sec", "0px"); const H = room(); for (const e of [...pg.querySelectorAll(LIST)]) if (e.offsetHeight > H) split(e, H); }
      pg.style.setProperty("--sec", room() + "px"); rail(ed);
    } else if (s === "side") {
      const P = pg.querySelector(".panel"), strip = pg.querySelector(".sedstrip"), nav = ed.querySelector(".syrows"), grid = pg.querySelector(".sedgrid"); for (const e of pg.querySelectorAll(".offpg")) e.classList.remove("offpg");
      let rows = [], pages = [], groups = [];
      if (P) { rows = [...P.querySelectorAll(".pline")]; for (let i = 0; i < rows.length; i += 2) pages.push(rows.slice(i, i + 2)); if (!rows.length) pages.push([P]); } else if (grid) pages.push([grid]);
      // what the panel does not have, by its lines, as many as fit
      if (strip) { groups = [...strip.querySelectorAll(".sgrp")]; let y0 = null, p = null; const H = room(); for (const e of groups) { if (!p || e.offsetTop + e.offsetHeight - y0 > H) { p = []; pages.push(p); y0 = e.offsetTop; } p.push(e); } } at = Math.min(at, pages.length - 1);
      const all = [...new Set([...rows, ...pages.flat()])].filter((e) => e !== P);
      const go = (i) => { at = i; for (const e of all) e.classList.toggle("offpg", !pages[i].includes(e)); if (P) { const on = pages[i].includes(P) || rows.includes(pages[i][0]); P.classList.toggle("offpg", !on); if (on) { P.style.zoom = ""; P.style.width = "max-content"; const w = P.offsetWidth, hh = P.offsetHeight, W = pg.clientWidth, z = Math.min(1.3, W / w, room() / hh); P.style.zoom = String(z); P.style.width = W / z + "px"; } } nav.querySelectorAll("button").forEach((b, k) => { b.classList.toggle("on", k === i); b.setAttribute("aria-pressed", String(k === i)); }); };
      nav.replaceChildren(...(pages.length > 1 ? pages.map((_, i) => h("button", { type: "button", class: "small", "aria-label": T("syPart", { n: i + 1, m: pages.length }), title: T("syPart", { n: i + 1, m: pages.length }), onclick: () => go(i) }, String(i + 1))) : [])); go(at);
    } else rail(ed);
  }

  // ed: what soundEditor made, before it is on the page; k: another panel begins at its first section
  function mount(ed, k) {
    if (k !== key) { key = k; at = 0; } now = ed; ed.classList.add("board");
    const hd = ed.querySelector(".sedhead"), pg = h("div", { class: "sypg" }), nav = h("nav", { class: "syrail", "aria-label": T("sySections") }), kb = ed.querySelector(".playbox");
    const mid = [...ed.querySelectorAll(":scope > .panel, :scope > .sedgrid, :scope > .sedstrip")]; if (!hd || !mid.length) return; mid[0].before(pg); pg.append(...mid); hd.after(nav);
    if (kb) { kb.setCollapsed(folded()); const f = kb.querySelector(".pkb"); f.onclick = () => { const on = kb.classList.contains("collapsed"); localStorage.setItem(FOLD, on ? "1" : "0"); render(); }; }
    requestAnimationFrame(() => { if (ed.isConnected && now === ed) fit(ed); });
  }
  return { head, mount };
}
