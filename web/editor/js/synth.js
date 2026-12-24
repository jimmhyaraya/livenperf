// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// The SYNTH page of the editor on board: a row of synths, the presets of the one chosen, and the preset on its instrument's panel. It opens on
// what the instrument is playing. Any preset can be turned, a factory one too: nothing is written but by Save, which puts it in a free USER place
// (a factory preset, or Save as new) or, asked, over the USER preset it came from.
import * as PASS from "./passport.js";

export const COLORS = { "J-106": "#ff6e14", "J-MINI": "#c98a4b", "J-PRO": "#f2c94c", "J-FISA": "#e05252", "J-C80": "#d0627f", "J-CZ1": "#00d2d2", "J-B3": "#ff8c1e", "J-8": "#ff5050", "J-OBX": "#9696ff", "J-DX7": "#50ffb4",
  ANALOG: "#ffb54a", SUPERSAW: "#b9c7de", ACID: "#d5d8da", STRINGS: "#e6d2a8", TINE: "#c9ccd0", CLAV: "#d9822b", REED: "#e0565f", WAVE: "#5b95e6", LA: "#38b6a8", PHYS: "#a9bf6a", VOICE: "#e08bc0", SAMPLE: "#8fa6c0", SLICE: "#e0b23a", NOISE: "#98a1ab" };
const TWO = (n) => String(n + 1).padStart(2, "0");

// c: {h, T, sq, say, sayK, render, info(), users(), ready(), sed(), ask(text, yes) -> a promise of the answer, names(e) -> the names or null (asked), choices(), presets(e, names), nameOf(e, p), kind(e, name),
// kinds, colors, uLabel, uses(i), usable(r) -> it can be opened, open(d, o), close(), editor(), write(recs, i), free(), record(r) -> the 96 values, playing() -> what the track has}
export function synthPage(c) {
  const { h, T, sq, sayK, render } = c; let tl = null;
  let cur = null, eng = null, find = "", list = false, kept = null, why = "";      // cur: {e, p} a factory preset or {u} a USER one, {now} what was playing
  const same = (a, b) => !!a && !!b && a.u === b.u && a.e === b.e && a.p === b.p;
  const dirty = () => { const x = c.sed(); return !!x && !!x.snap && !!cur && (x.d.name !== x.snap.name || x.d.engine !== x.snap.engine || x.d.p.some((v, i) => i !== 40 && v !== x.snap.p[i])); };
  const lost = () => c.abLost(c.sed()), leave = async () => { const v = lost(), name = c.sed() && c.sed().d.name; return dirty() ? c.ask(T("syLeave", { name }) + (v ? "\n\n" + T("abNotKept", { v }) : ""), T("syLeaveY")) : !v || c.ask(T("abLeave", { v, name }), T("syLeaveY")); };
  const label = (x) => (!x ? "" : x.u != null ? "USER " + c.uLabel(x.u) : x.now ? T("syNow") : "F" + TWO(x.p));
  // the presets of a synth: the factory's in the unit's order, then the player's
  function items(e) {
    const q = find.trim().toUpperCase(), hit = (n) => !q || n.toUpperCase().includes(q), nm = c.names(e) || [];
    return { fac: c.presets(e, nm).filter(([, n]) => n && hit(n)).map(([p, n]) => ({ e, p, name: n, kind: c.kind(e, n) })), user: (c.users() || []).map((r, u) => [r, u]).filter(([r]) => r && r.engine === e && hit(r.name)).map(([r, u]) => ({ u, name: r.name, kind: r.kind ? c.kinds[r.kind - 1] : "" })) };
  }
  async function open(x) {
    let d;
    if (x.u != null) { const r = c.users()[x.u]; if (!r || !c.usable(r)) return; d = { kind: 1, engine: r.engine, preset: 0, user: 0, name: r.name, p: c.record(r), anyPre: true }; d.p[40] = 0; }
    else d = { kind: 1, engine: x.e, preset: x.p, user: 0, name: (await c.nameOf(x.e, x.p)) || "", p: null };
    cur = x; eng = d.engine; kept = null; why = ""; try { await c.open(d, { ui: x.u ?? null, fresh: !d.p }); } catch (e) { if (e.key !== "facNoSet") throw e; cur = null; why = T("facNoSet", { d: e.message }); render(); }   // (a sample set that is not on the unit: its synth's list stays, with the reason)
  }
  const pick = async (x) => { if (!(await leave())) return; list = false; sq(() => open(x)); };
  const all = () => { const l = items(eng); return [...l.fac, ...l.user]; };
  const step = (k) => { const l = all(), i = l.findIndex((x) => same(x, cur)), to = l[i < 0 ? (k > 0 ? 0 : l.length - 1) : i + k]; if (to) pick(to); };
  const goSynth = async (e) => { if (e === eng && c.sed()) return; if (!(await leave())) return; find = ""; sq(() => open({ e, p: 0 })); };

  async function save(asNew) {
    const x = c.sed(), d = x.d, over = !asNew && cur.u != null ? cur.u : null, recs = c.users().slice(), was = over != null ? recs[over] : null;
    if (over != null && !(await c.ask(T("uEdSaveQ", { u: c.uLabel(over), name: d.name || was.name }) + "\n\n" + c.uses(over), T("sySave")))) return;
    const i = over ?? c.free(); if (i == null) { sayK("userFull", null, "warn"); return; }
    const p = c.record({ ...d, np: d.p.length }), from = cur.p != null ? c.kinds.indexOf(await c.kindOf(cur.e, cur.p)) + 1 : cur.u != null && c.users()[cur.u] ? c.users()[cur.u].kind : 0; p[40] = was ? was.p[40] | 0 : 0;
    const pass = was ? PASS.get(PASS.lnpKey(c.info().engines[was.engine], was.p)) : null, name = c.upName(d.name || (was && was.name) || c.info().engines[d.engine]);
    recs[i] = { ...(was || { seq: null, kind: from || 0 }), engine: d.engine, np: p.length, name, p };
    if (!(await c.write(recs, "sySaved", { name, u: c.uLabel(i) }))) return;
    if (pass && was.engine === d.engine) PASS.put(PASS.lnpKey(c.info().engines[d.engine], p), pass);
    d.name = name; d.anyPre = true; cur = { u: i }; x.snap = structuredClone(d); if (x.edited) x.edited.clear(); render();
  }

  const help = () => h("button", { type: "button", class: "small syq" + (qs ? " on" : ""), "aria-pressed": String(qs), "aria-label": T("syHelp"), title: T("syHelp"), onclick: () => { qs = !qs; render(); } }, "?");
  function head(d, revert, tools) {
    tl = tools;
    const l = all(), i = l.findIndex((x) => same(x, cur)), b = (k) => h("button", { class: "stp", type: "button", "aria-label": T(k < 0 ? "syPrev" : "syNext"), title: T(k < 0 ? "syPrev" : "syNext"), disabled: i >= 0 && !l[i + k], onclick: () => step(k) }, k < 0 ? "<" : ">"), on = dirty();
    const st = h("span", { class: "syst" }, on ? T("syEdited") : ""); const x = c.sed(); x.dirtyEl = () => { st.textContent = dirty() ? T("syEdited") : ""; };
    return h("header", { class: "sedhead synhead" },
      h("div", { class: "syname" }, b(-1), h("div", { class: "synm" }, h("input", { type: "text", class: "sedname", "aria-label": T("name"), maxLength: 12, value: d.name, oninput: (e) => { d.name = c.upName(e.target.value); x.dirtyEl(); }, onchange: (e) => { e.target.value = d.name; } }),
        h("button", { class: "sywh", type: "button", "aria-expanded": String(list), onclick: () => { list = !list; render(); } }, h("i", { class: "sydot", style: `--s:${COLORS[c.info().engines[d.engine]] || "#ffb54a"}` }), `${c.info().engines[d.engine]} · ${label(cur)}`, " ", st, h("span", { class: "sych", "aria-hidden": "true" }))), b(1)),
      h("div", { class: "sedact" }, tools.view, tools.ab, tools.tr, h("button", { class: "small", title: T("tipRevert"), onclick: revert }, T("syUndo")), cur.u != null ? h("button", { class: "small", title: T("sySaveNew"), onclick: () => sq(() => save(true)) }, T("sySaveNewS")) : null, h("button", { class: "small primary", onclick: () => sq(() => save(false)) }, T("sySave")), help()));
  }
  function aside() {
    const { fac, user } = items(eng), row = (x) => h("li", { class: same(x, cur) ? "on" : "" }, h("button", { type: "button", "aria-current": same(x, cur) ? "true" : null, onclick: () => pick(x) }, h("span", { class: "n" }, x.u != null ? c.uLabel(x.u) : TWO(x.p)), " ", h("span", { class: "nm" }, x.name), x.kind && x.kind !== "INIT" ? h("i", { class: "kd", style: `color:${c.colors[x.kind] || "inherit"}` }, x.kind) : null));
    const me = h("aside", { class: "yelist sylist" + (list ? " open" : ""), "aria-label": T("syList") }, h("div", { class: "sylh" }, h("b", {}, c.info().engines[eng]), h("input", { type: "search", placeholder: T("syFind"), "aria-label": T("syFind"), value: find, oninput: (e) => { find = e.target.value; me.querySelector("ol").replaceWith(aside().querySelector("ol")); } }), h("button", { class: "small sycl", type: "button", onclick: () => { list = false; render(); } }, T("syClose"))),
      h("ol", { class: "tablewrap" }, h("li", { class: "gr" }, T("syUser")), user.length ? user.map(row) : h("li", { class: "no" }, T("syNoUser")), h("li", { class: "gr" }, T("syFac")), fac.length ? fac.map(row) : h("li", { class: "no" }, c.names(eng) ? T("noMatch") : T("loadingNames"))));
    return me;
  }
  // the panel's sections by name: a tap goes to it (on a phone they are one under another)
  function rail(ed) {
    const l = [...ed.querySelectorAll(".psec")].map((e) => [e.getAttribute("aria-label"), e]).concat([...ed.querySelectorAll(".sedgrid > fieldset, .sedstrip > .sgrp")].map((e) => { const t = e.querySelector(".grt, legend, .slab"); return [t ? (t.firstChild.nodeType === 3 ? t.firstChild.textContent : t.textContent).trim() : "", e]; })).filter(([t]) => t);
    return h("nav", { class: "syrail", "aria-label": T("sySections") }, help(), tl && tl.turn ? h("button", { type: "button", class: "syg", onclick: tl.turn }, T(tl.on ? "pnGraphs" : "pnPanel")) : null, l.map(([t, e]) => h("button", { type: "button", onclick: () => e.scrollIntoView({ block: "start", behavior: matchMedia("(prefers-reduced-motion: reduce)").matches ? "auto" : "smooth" }) }, t)));
  }
  let scroll = 0, last = null, qs = false;
  return {
    head, dirty: () => dirty() || !!lost(),
    // what the instrument plays: the preset it came from when its values say which
    start: () => sq(async () => { const t = await c.playing(); if (!t) { await open({ e: c.choices()[0][0], p: 0 }); return; } const n = await c.nameOf(t.engine, t.preset), u = (c.users() || []).findIndex((r) => r && r.engine === t.engine && c.record(r).every((v, i) => v === t.p[i] || c.mix.has(i))); eng = t.engine; if (u >= 0) { await open({ u }); return; } cur = { now: true, e: t.engine, p: t.preset }; await c.open({ kind: 1, engine: t.engine, preset: t.preset, user: 0, name: n || "", p: t.p.slice() }, { ui: null }); cur = { e: t.engine, p: t.preset }; }),
    // another page: the sound at hand waits here, changes and all; the instrument has its own back
    keep() { const x = c.sed(); if (x && x.slot === "U" && cur) kept = { d: x.d, snap: x.snap, ab: x.ab, gshow: x.gshow }; },
    back() { if (kept && !c.sed()) { const k = kept; kept = null; sq(() => c.open(k.d, { ui: cur.u ?? null, ...k })); } else if (!cur && !why && c.ready()) this.start(); },
    get waiting() { return !!kept && (kept.ab && c.abLost(kept) !== "") || !!kept && JSON.stringify([kept.d.name, kept.d.p]) !== JSON.stringify([kept.snap.name, kept.snap.p]); },
    gone() { why = ""; cur = eng = null; kept = null; find = ""; list = false; },
    lost() { this.keep(); },
    view() {
      const x = c.sed(), going = x && x.syn && x.busy && last, ed = going ? last : x && x.syn ? c.editor() : null, row = h("div", { class: "yesyn", role: "group", "aria-label": T("sySynths"), onscroll: (e) => { scroll = e.target.scrollLeft; } }, c.choices().map(([e, n]) => h("button", { type: "button", class: e === eng ? "on" : "", style: `--s:${COLORS[n] || "#ffb54a"}`, "aria-pressed": e === eng ? "true" : "false", onclick: () => goSynth(e) }, n)));
      requestAnimationFrame(() => { row.scrollLeft = scroll; const o = row.querySelector(".on"); if (o && (o.offsetLeft < row.scrollLeft || o.offsetLeft + o.offsetWidth > row.scrollLeft + row.clientWidth)) row.scrollLeft = o.offsetLeft - row.clientWidth / 2 + o.offsetWidth / 2; });
      const hd = ed && ed.querySelector(".sedhead"); if (hd && !going) hd.after(rail(ed)); last = ed && !(x.busy && !going) ? ed : null; if (ed) { ed.classList.toggle("going", !!going); ed.inert = !!going; }   // (the next preset on its way: the panel at hand stays, dim)
      return [h("section", { class: "card yecard syn" + (qs ? " qs" : "") }, row, h("div", { class: "yebody" }, eng == null ? null : aside(), h("div", { class: "yesed" }, ed || h("p", { class: "note yehint" }, why || T(eng == null ? "loadingNames" : "soundLoading")))))];
    },
  };
}
