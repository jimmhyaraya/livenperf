// SPDX-License-Identifier: GPL-3.0-only
// The user drum kits' page (2.5; UX Expert, ux/2.5/kits-web-es.txt; the model is store.js / kits.js). Everything is changed in the
// working copy and goes to the unit with Send; what is not sent shows on the drum, the kit, the list and the bar below.
import { KITS, KIT_NAMES, DRUM_LIM, kitSlots, kitName, kitDrum, kitWithDrum, kitWithName, kitShown, newKit } from "./kits.js?v=0cbdd430";
import { DRUM_LANE, LNP, SONG5, cleanName, decodeBank } from "./format.js?v=0cbdd430";
import { hearDrum } from "./kithear.js?v=0cbdd430";

// c: {h, T, st, render, header, say, pHelp, slotLabel, send, busy, dev, version}
export function kitsPage(c) {
  const { h, T, st, render, say, pHelp } = c;
  let cur = 0, one = false, open = -1, hist = [], mark = null, list = null, bar = null, title = null, hearing = -1, deaf = false;
  const replaced = new Set();                               // (places whose kit was changed for another: said in Send's list)
  const eq = (a, b) => (a && b ? a.every((x, i) => x === b[i]) : !a && !b);
  const now = () => kitSlots(st.kits), base = (i) => st.kitBase(i), dirty = (i, k = now()[i]) => !eq(k, base(i));
  const named = (i, r) => `K${i + 1} ${r ? kitName(r) : T("ktEmpty")}`, songNm = (s) => s.name || c.slotLabel(s.slot);
  const users = (i) => st.kitUsers(i), nBanks = (n) => (n === 1 ? T("ktBank1") : T("ktBanks", { n }));
  const sg = (v) => (v > 0 ? "+" + v : "" + v), show = (f, v) => (f === "level" ? sg(v) + " dB" : sg(v));
  const missing = () => [...st.bad].some((id) => st.songIds.includes(id));   // (banks not read: nobody can say who uses a kit)
  const dot = (t) => h("span", { class: "ktdot", role: "img", "aria-label": t, title: t });
  const ul = (a) => (a.length ? h("ul", {}, a.map((x) => h("li", {}, x))) : null);
  const past = () => { if (mark !== st.kits) hist = []; return hist; };   // (another file or unit since: no step of it to undo)

  // draws again and puts the focus back on the control used (its data-kk)
  function draw(key) {
    render();
    const e = key && document.querySelector(`[data-kk="${key}"]`);
    if (e) e.focus({ preventScroll: true });
  }
  // one step for the undo; the same key again (a value stepped, a name typed) is the same step
  function change(fn, key = null) {
    const p = past(), before = st.drumState(), at = cur; fn();
    const last = p.at(-1), after = st.drumState();
    if (key && last && last.key === key) last.after = after; else p.push({ key, before, after, cur: at });
    mark = st.kits;
  }
  function undo() {
    const s = past().pop(); if (!s) return;
    st.drumRestore(s.before, s.after); mark = st.kits; cur = s.cur; say(T("ktUndone"), "ok"); draw("undo");
  }
  // -> the chosen button's value; closed any other way: null. The focus starts on Cancel
  function ask(head, body, btns, bad = false) {
    return new Promise((done) => {
      const d = h("dialog", { class: "ktdlg" + (bad ? " bad" : ""), "aria-label": head }, h("h2", {}, head), ...body,
        h("div", { class: "b" }, h("button", { autofocus: true, value: "", onclick: () => d.close() }, T("ktCancel")), btns.map(([v, t, cl]) => h("button", { class: cl || "", onclick: () => { d.returnValue = v; d.close(v); } }, t))));
      d.pick = (v) => d.close(v);
      d.addEventListener("close", () => { d.remove(); done(d.returnValue || null); });
      document.body.append(d); d.returnValue = ""; d.showModal();
    });
  }
  async function pick(i, rep) {
    const mine = now().map((k, j) => [k, j]).filter(([k, j]) => k && j !== i);
    const btn = (v, t, cl) => h("button", { class: cl, onclick: (e) => e.target.closest("dialog").pick(v) }, t);
    const v = await ask(T(rep ? "ktPickR" : "ktPickT", { n: i + 1 }), [h("h3", {}, T("ktPickF")), h("div", { class: "pick" }, KIT_NAMES.flatMap((n, f) => (kitShown(f) ? [btn("f" + f, n, "")] : []))),
      mine.length ? h("h3", {}, T("ktPickU")) : "", mine.length ? h("div", { class: "pick" }, mine.map(([k, j]) => btn("u" + j, named(j, k), "u"))) : ""], []);
    if (!v) return;
    const src = v[0] === "f" ? newKit(+v.slice(1)) : Uint8Array.from(now()[+v.slice(1)]), was = now()[i];
    if (rep) {
      const u = users(i);
      if (!await ask(T("ktRepT", { k: named(i, was) }), [h("p", {}, T("ktRepP", { w: kitName(src) })), h("p", {}, T(u.length ? "ktRepB" : "ktKillNone")), ul(u.map((x) => songNm(x.song))) || "", h("p", { class: "note" }, T("ktStill"))], [["ok", T("ktRepOk"), "kill"]], true)) return;
      replaced.add(i);
    }
    put(i, src);
  }
  function put(i, rec) { change(() => st.setKit(i, rec)); cur = i; open = -1; one = true; say(T("ktMade", { k: named(i, rec) }), "ok"); draw("name"); }
  async function kill(i) {
    const k = now()[i], u = users(i), o = KIT_NAMES[k[1]];
    if (await ask(T("ktKillT", { k: named(i, k) }), [h("p", {}, u.length ? T("ktKillP", { o }) : T("ktKillNone")), ul(u.map((x) => songNm(x.song))) || "", h("p", { class: "note" }, T("ktStill"))], [["ok", T("ktKillOk"), "kill"]], true)) { change(() => st.emptyKit(i)); replaced.delete(i); draw("undo"); }
  }
  async function undoKit(i) {
    const k = now()[i];
    // (which banks come back with it: tried, looked at, and put back)
    const a = st.drumState(), had = new Set(users(i).map((x) => x.song)); st.kitAsBase(i); const back = users(i).map((x) => x.song).filter((s) => !had.has(s)); st.drumRestore(a, st.drumState());
    if (await ask(T("ktUndoT", { k: named(i, k || base(i)) }), [h("p", {}, T("ktUndoP")), back.length ? h("p", {}, T("ktUndoB")) : "", ul(back.map(songNm)) || ""], [["ok", T("ktUndoOk"), "kill"]], true)) { change(() => st.kitAsBase(i)); replaced.delete(i); draw("undo"); }
  }
  function step(d, f, by) {
    const i = cur, v = kitDrum(now()[i], d)[f], [lo, hi] = DRUM_LIM[f], w = Math.max(lo, Math.min(hi, v + by));
    if (w === v) return;
    change(() => st.setKit(i, kitWithDrum(now()[i], d, { [f]: w })), `${i}.${d}.${f}`);
    const at = `${d}.${f}.${by < 0 ? "dn" : "up"}`; draw(at);
    const e = document.querySelector(`[data-kk="${at}"]`); if (e && e.disabled) document.querySelector(`[data-kk="${d}.${f}.${by < 0 ? "up" : "dn"}"]`).focus({ preventScroll: true });   // (at its end: the other button keeps the keyboard)
  }
  async function hear(d) {
    if (hearing >= 0) return;
    const job = hearDrum(now()[cur], d); hearing = d; const b = document.querySelector(`[data-kk="hear.${d}"]`); if (b) { b.classList.add("wait"); b.setAttribute("aria-busy", "true"); }
    try { await job; } catch (e) { console.warn("HEAR", e); deaf = true; say(T("ktNoHear"), "warn"); }
    hearing = -1; const b2 = document.querySelector(`[data-kk="hear.${d}"]`); if (b2) { b2.classList.remove("wait"); b2.removeAttribute("aria-busy"); }
    if (deaf) draw();
  }
  function stepper(k, d, f) {
    const v = kitDrum(k, d)[f], [lo, hi] = DRUM_LIM[f], L = f.toUpperCase(), nm = `${DRUM_LANE[d]} ${L}`;
    const b = (by, t, off, w) => h("button", { "data-kk": `${d}.${f}.${w}`, disabled: off, "aria-label": `${nm} ${T(by < 0 ? "ktLess" : "ktMore")}`, onclick: () => step(d, f, by),
      onkeydown: (e) => { const s = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[e.key]; if (s) { e.preventDefault(); step(d, f, s); } } }, t);
    return h("td", { "data-l": L }, h("span", { class: "stp", role: "group", "aria-label": nm }, b(-1, "-", v <= lo, "dn"), h("output", { class: v ? "set" : "" }, show(f, v)), b(1, "+", v >= hi, "up")));
  }
  function row(k, d) {
    const x = kitDrum(k, d), b = base(cur), y = b && kitDrum(b, d), chg = !y || Object.keys(x).some((f) => x[f] !== y[f]), L = DRUM_LANE[d];
    const sum = [KIT_NAMES[x.from], x.tune ? "T" + sg(x.tune) : "", x.decay ? "D" + sg(x.decay) : "", x.level ? sg(x.level) + " dB" : ""].filter(Boolean).join(" ");
    return h("tr", { class: open === d ? "op" : "" },
      h("td", { class: "d" }, chg ? dot(T("ktChgd")) : h("span", { class: "nod" }),
        deaf ? null : h("button", { class: "hear" + (hearing === d ? " wait" : ""), "data-kk": "hear." + d, "aria-label": T("ktHear", { d: L }), title: T("ktHear", { d: L }), onclick: () => hear(d) }, h("span", { class: "ic ic-rt", "aria-hidden": "true" })),
        h("button", { class: "open", "data-kk": "open." + d, "aria-expanded": open === d ? "true" : "false", onclick: () => { open = open === d ? -1 : d; draw("open." + d); } }, h("span", {}, L), h("span", { class: "sum" }, sum)), h("span", { class: "dn" }, L)),
      h("td", { class: "fr", "data-l": "FROM" }, h("select", { "data-kk": "from." + d, "aria-label": L + " FROM", onchange: (e) => { const from = +e.target.value; change(() => st.setKit(cur, kitWithDrum(now()[cur], d, { from }))); draw("from." + d); } },
        KIT_NAMES.flatMap((n, f) => (kitShown(f) ? [h("option", { value: f, selected: f === x.from }, n)] : [])),
        kitShown(x.from) ? null : h("optgroup", { label: T("ktHidden") }, h("option", { value: x.from, selected: true }, KIT_NAMES[x.from])))),
      stepper(k, d, "tune"), stepper(k, d, "decay"), stepper(k, d, "level"));
  }
  function usedBox(i, k) {
    const u = users(i), nm = u.map((x) => songNm(x.song)).join(", ");
    if (missing()) return h("div", { class: "used none" }, h("b", {}, T("ktUsedNoRead")), h("p", {}, T("ktUsedNoReadP")));
    if (!k) return u.length ? h("div", { class: "used" }, h("b", {}, T("ktGhost", { b: nm }))) : null;
    const tun = u.filter((x) => x.tuned).map((x) => songNm(x.song)).join(", ");
    return h("div", { class: "used" + (u.length ? "" : " none") }, h("b", {}, !u.length ? T("ktUsedNone") : u.length === 1 ? T("ktUsed1", { list: nm }) : T("ktUsedN", { n: u.length, list: nm })),
      h("p", {}, u.length > 1 ? T("ktUsedP") : u.length ? T("ktUsedP1") : T("ktUsedNoneP", { t: T("tabSet") })), tun ? h("p", {}, T("ktTuned", { b: tun })) : null);
  }
  const btn = (key, label, fn, o = {}) => h("button", { "data-kk": key, onclick: fn, ...o }, label);
  function card() {
    const k = now()[cur], dty = dirty(cur, k), i = cur;
    title = h("span", {}, named(i, k));
    const pill = dty ? h("span", { class: "pill unsent" }, T("ktUnsent")) : k && st.source === "device" ? h("span", { class: "pill unit" }, T("ktOnUnit")) : null;
    const head = [btn("back", T("ktBack"), () => { one = false; draw("k" + i); }, { class: "back small" }), h("h2", {}, title, pill)];
    const undoB = dty && base(i) ? btn("undoK", T("ktUndoK"), () => undoKit(i)) : null;
    if (!k) return h("section", { class: "card edit" }, head, h("p", {}, T("ktFree")), usedBox(i, null), h("div", { class: "acts2" }, base(i) ? null : btn("here", T("ktHere"), () => pick(i), { class: "primary" }), undoB), base(i) ? h("p", { class: "note" }, T("ktFullS")) : null);
    const input = h("input", { type: "text", "data-kk": "name", "data-k": i, value: kitName(k), autocomplete: "off", spellcheck: false,
      // (drawn around while typing: the field itself stays, for a phone's keyboard)
      oninput: (e) => { const v = cleanName(e.target.value, 8); if (v !== e.target.value && !e.isComposing) e.target.value = v; change(() => st.setKit(i, kitWithName(now()[i], v)), i + ".name"); title.textContent = named(i, now()[i]); const l = list, b = bar; l.replaceWith(listCard()); b.replaceWith(sendBar()); c.header(); },
      onchange: (e) => { const v = cleanName(e.target.value, 8).trim(); if (v !== e.target.value || v !== kitRaw(now()[i])) { change(() => st.setKit(i, kitWithName(now()[i], v)), i + ".name"); } setTimeout(() => { const a = document.activeElement, key = a && a.dataset ? a.dataset.kk : null; if (input.isConnected) draw(key); }, 0); } });
    const free = st.kitFree();
    return h("section", { class: "card edit" }, head, usedBox(i, k),
      h("div", { class: "nmline" }, h("label", {}, h("span", {}, T("ktName")), input), h("span", { class: "kfrom" }, T("ktFrom", { k: KIT_NAMES[k[1]] }))),
      h("div", { class: "acts2" }, btn("dup", T("ktDup"), () => put(st.kitFree(), Uint8Array.from(now()[i])), { disabled: free < 0 }), btn("repl", T("ktRepl"), () => pick(i, true)), btn("kill", T("ktKill"), () => kill(i), { class: "danger" }), undoB),
      h("p", { class: "note hearp" }, T(deaf ? "ktNoHear" : "ktHearP")),
      h("table", { class: "dr" }, h("thead", {}, h("tr", {}, h("th", { class: "d" }, T("ktDrum")), ["from", "tune", "decay", "level"].map((f) => h("th", {}, f.toUpperCase(), pHelp("kit." + f, f.toUpperCase()))))), h("tbody", {}, DRUM_LANE.map((_, d) => row(k, d)))));
  }
  const kitRaw = (r) => String.fromCharCode(...r.subarray(4, 12)).replace(/\0.*$/s, "");
  function listCard() {
    const ks = now(), n = ks.filter(Boolean).length, free = st.kitFree(), full = free < 0;
    list = h("section", { class: "card kitlist" }, h("h2", {}, `${T("ktTitle")} ${n}/16`, pHelp("kit.title", T("ktTitle"))), h("p", { class: "note" }, T("ktIntro")),
      h("div", { class: "acts2" }, btn("new", T(full && n > 15 ? "ktFull" : "ktNew"), () => pick(st.kitFree()), { class: "primary", disabled: full })), full ? h("p", { class: "note" }, T(n < 16 ? "ktFullS" : "ktFullN")) : null,
      h("div", { id: "kits" }, ks.map((k, i) => { const u = users(i).length;
        return h("button", { class: "k" + (k ? "" : " free"), "data-kk": "k" + i, "aria-current": i === cur ? "true" : "false", onclick: () => { cur = i; open = -1; one = true; draw("k" + i); if (innerWidth <= 820) { window.scrollTo(0, 0); const b = document.querySelector('[data-kk="back"]'); if (b) b.focus({ preventScroll: true }); } } },
          h("span", { class: "n" }, "K" + (i + 1)), h("span", { class: "nm" }, k ? kitName(k) : T("ktEmpty")), (k || u) && !missing() ? h("span", { class: "meta" }, u ? nBanks(u) : T("ktNoUse")) : null, dirty(i, k) ? dot(T("ktUnsent")) : null); })));
    return list;
  }
  function sendBar() {
    const D = st.kitsChanged(), ks = now();
    bar = h("div", { class: "ktbar", hidden: !D.length }, h("div", { class: "what" }, h("b", {}, (D.length === 1 ? T("ktBar1") : T("ktBarN", { n: D.length })) + ": " + D.map((i) => named(i, ks[i] || base(i))).join(", "))),
      btn("undo", T("ktUndo"), undo, { disabled: !past().length }), btn("send", T("send"), () => c.send(), { class: "primary", disabled: !c.dev() || c.busy() }));
    return bar;
  }
  return {
    view() {
      const say1 = (t) => [h("section", { class: "card" }, h("h2", {}, T("ktTitle"), pHelp("kit.title", T("ktTitle"))), h("p", {}, t))];
      if (!st.source) return say1(T("ktNoRead"));
      if (!st.kits) { const v = c.version(); return say1(v && st.source === "device" ? T("ktOld", { v }) : T("ktOldX")); }
      return [h("div", { class: "ktpage" + (one ? " one" : "") }, h("div", { class: "kitcols" }, listCard(), card()), sendBar())];
    },
    // a changed kit with no name: its place, else -1
    nameless() { const ks = now(), i = st.kitsChanged().find((x) => ks[x] && !kitName(ks[x])); if (i != null) { cur = i; one = true; } return i ?? -1; },
    label: (i) => named(i, now()[i]),
    // what Send asks before it writes, once: moved (the unit changed since it was read) first, then each kit and each bank
    askSend(moved, fell = []) {
      const ks = now(), D = st.kitsChanged(), kits = D.map((i) => { const n = users(i).length; return `${named(i, ks[i] || base(i))}: ${T(!ks[i] ? "ktDel" : !base(i) ? "ktAdd" : replaced.has(i) ? "ktRep" : "ktChg")}` + (n ? ", " + nBanks(n) : ""); });
      const banks = D.length ? st.songsChanged().filter((s) => !fell.some((f) => f.slot === s.slot)).map((s) => {
        const at = st.songAt(s.slot), d = st.base.get(at.id), rec = d && d.subarray(at.i * at.size, (at.i + 1) * at.size), to = s.v5 ? s.v5.dkit - KITS.FAC0 : -1;
        if (!s.used) return T("ktGone", { b: (rec && decodeBank(d, at.id - LNP.OBJ_SONG0, st.lay)[at.i].name) || c.slotLabel(s.slot) });   // (erased here: it has no drums, and its name is the unit's)
        return rec && rec[SONG5.dkit] >= KITS.K0 && to >= 0 && to < KITS.NFAC ? T("ktGoes", { b: songNm(s), o: KIT_NAMES[to] }) : songNm(s);
      }) : [];
      return ask(T("ktSendT"), [moved ? h("p", { class: "moved" }, T("ktMoved")) : "", ul(kits.concat(banks, fell.map((f) => T("ktFell", { b: f.name || c.slotLabel(f.slot), o: KIT_NAMES[f.origin], k: "K" + (f.place + 1) })))) || "", D.length ? h("p", { class: "note" }, T("ktSendP")) : ""],
        [...(moved ? [["read", T("ktReadAgain")]] : []), ["send", T("ktSendOk"), moved ? "kill" : "primary"]], moved);
    },
    sent() { hist = []; replaced.clear(); },
  };
}
