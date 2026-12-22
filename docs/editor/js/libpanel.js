// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor 2.0: the library's right-hand panel, "the song": its places 1..16 and its drums, to drop sounds on.
// Receives a context from app.js; every drop goes through app.js's own paths (pickTake5, dropSound5).
let slot = null;                                       // the song shown (null: the selected one)

import { KCOL } from "./labels.js?v=0a4f8ad6";
const songs5 = (c) => c.st.songs.filter((s) => s && s.used && c.v5on(s));

export function libPanel(c) {
  const { h, T, st } = c;
  const hp = c.hp || ((e) => e), hq = c.hq || (() => null);          // (help, js/help.js: app.js passes them)
  const ss = songs5(c);
  if (!ss.length) return null;
  const s = ss.find((x) => x.slot === slot) || ss.find((x) => x.slot === c.cur()) || ss[0];
  const slotName = (x) => x.name || c.slotLabel(x.slot);
  const free = s.v5.pl.findIndex((x) => !x.on);
  const alt = (e) => e.altKey || e.ctrlKey || e.metaKey;
  const ok = (n) => (d) => !!d && (d.type === "pick" || (d.type === "snd" && !(d.slot === s.slot && d.k === n)));
  const act = (n) => (d, f, e) => { if (d.type === "pick") c.pickTake5(s, n, d.x, true); else c.dropSound5(c.st.songs[d.slot], d.k, s, n, false, alt(e)); };
  c.wantNames(s.v5.pl.filter((x) => x.on && !x.user).map((x) => x.e));
  const rows = s.v5.pl.map((x, n) => {
    const inf = x.on ? c.info5(x) : null;
    const drop = c.dropOn(ok(n), act(n));
    if (!x.on) return h("li", { class: "free" + (n === free ? " next" : ""), "data-place": n, style: "border-left:3px dashed #5a5a5a", ...drop }, h("span", { class: "n" }, n + 1), h("span", { class: "nm" }, T("lpFree")));
    const kc = KCOL[c.kindOfPlace ? c.kindOfPlace(x) : ""] || "#5a5a5a";   // (no category: grey)
    return h("li", { class: "on" + (x.mute ? " mute" : ""), "data-place": n, style: "border-left:4px solid " + kc, title: T("dndTipPlace"), ...c.dragSrc({ type: "snd", slot: s.slot, k: n }), ...drop },
      h("span", { class: "n" }, n + 1), h("i", { class: "kdot", style: "background:" + kc, title: c.kindOfPlace ? c.kindOfPlace(x) || "" : "" }), h("span", { class: "nm" }, inf.name),
      x.layer ? h("span", { class: "tag" }, "+") : null, x.mute ? h("span", { class: "tag" }, "M") : null);
  });
  const kn = c.kitNames && c.kitNames(), kit = (c.userKit && c.userKit(s.v5.dkit)) || (kn && kn[s.v5.dkit]) || `${T("v5Kit")} ${s.v5.dkit + 1}`;
  // the title IS the song selector: one control, in the big LNP letter (a name with accents falls back to the system font)
  const sel = hp(h("select", { class: "lpname" + (/[^\x20-\x7e]/.test(slotName(s)) ? " nolnp" : ""), title: T("lpSong"), "aria-label": T("lpSong") + ": " + T("lpTitle"), onchange: (e) => { slot = +e.target.value; c.render(); } },
    ss.map((x) => h("option", { value: x.slot, selected: x.slot === s.slot }, slotName(x)))), "snd.lp.song");
  return h("aside", { class: "libpanel", id: "libpanel", "aria-label": T("lpTitle") },
    sel, hq("snd.lp", T("lpTitle")),
    c.undoBar ? c.undoBar("drop") : null,
    h("p", { class: "note" }, T("lpHint", { n: c.list5(s).length })),
    h("ol", {}, rows),
    h("div", { class: "lpdrums", title: T("lpDrumsT") }, h("b", {}, T("drums")), h("span", {}, kit)));
}

// the nodes of the tab, with the panel beside them when the cards are on or the screen is wide
export function libWrap(c, nodes) {
  if (!(c.cards() || window.innerWidth >= 1100)) return nodes;
  const p = libPanel(c);
  return p ? [c.h("div", { class: "libwrap" }, c.h("div", { class: "libmain" }, ...nodes), p)] : nodes;
}
