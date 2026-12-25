// SPDX-License-Identifier: GPL-3.0-only
// The Device tab's Language card (2.5, Jim: the user loads a language here and chooses it on the unit). The files are in lang/,
// index.json says which; one of the person's own can be opened too. Written at once, not with Send.
import { langInfo, langSend, langErase, langHeader } from "./lang.js?v=18257e4a";
import { helpIcon } from "./help.js?v=18257e4a";

// c: {h, T, render, say, sayK, dev, run(f): f with the editor busy, progress}
export function langCard(c) {
  const { h, T, render, sayK } = c;
  let of = null, info, list = null, pick = "", own = null, asking = false, listing = false, listBad = false, going = false;
  const nameOf = (code) => (list && list.find((x) => x.code === code) || { name: code }).name;
  const hex = (v) => v.toString(16).toUpperCase().padStart(8, "0");
  // one entry a language: the file made for this unit's texts when there is one
  const offered = () => [...new Set((list || []).map((x) => x.code))].map((k) => { const a = list.filter((x) => x.code === k); return a.find((x) => info && x.texts === hex(info.texts)) || a[0]; });

  async function load() {
    const d = c.dev(); of = d; info = undefined; asking = true;
    try { const i = await langInfo(d.rq); if (of === d) info = i; } catch { if (of === d) info = null; }
    if (of === d) { asking = false; render(); }
    if (info && !list) loadList();
  }
  // the tab opened again: another language, or English, may have been chosen on the unit meanwhile (QW-25-11). The card stays as it is till then
  async function again() {
    const d = c.dev(); if (!d || of !== d || !info || asking || going) return;
    try { const i = await langInfo(d.rq); if (i && of === d && !going && JSON.stringify(i) !== JSON.stringify(info)) { info = i; render(); } } catch (e) { console.warn("LANG", e); }
  }
  async function loadList() {
    if (listing) return;
    listing = true; listBad = false;
    try { const r = await fetch("lang/index.json", { cache: "no-cache" }); if (!r.ok) throw new Error("HTTP " + r.status); list = await r.json(); if (!pick && !own) pick = (offered().find((x) => x.code !== info?.code) || offered()[0]).code; }
    catch (e) { console.error(e); listBad = true; }
    listing = false; render();
  }
  function ask(head, text, ok) {
    return new Promise((done) => {
      const d = h("dialog", { class: "ktdlg bad", "aria-label": head }, h("h2", {}, head), h("p", {}, text),
        h("div", { class: "b" }, h("button", { autofocus: true, onclick: () => d.close("") }, T("lgCancel")), h("button", { class: "kill", onclick: () => d.close("ok") }, ok)));
      d.addEventListener("close", () => { d.remove(); done(d.returnValue === "ok"); });
      document.body.append(d); d.showModal();
    });
  }
  function why(e) {
    const k = e.key === "playing" ? "lgPlaying" : e.key === "showMode" ? "lgShow" : /^no answer|closed/.test(e.message || "") ? "lgLost" : /^lg/.test(e.key || "") ? e.key : "lgFlash";
    console.error(e);
    if (!e.gone) return sayK(k, null, k === "lgPlaying" || k === "lgShow" ? "warn" : "err");
    const again = () => c.say(T("lgGone", { why: T(k) }), "err", again); again();
  }
  // (said and the buttons off at once: the tab's own reads may still be on the way, QW-25-7)
  const doing = async (key, f) => { going = true; sayK(key, null, "warn wait"); render(); try { await c.run(f); } finally { going = false; render(); } };
  const send = async () => {
    const x = own || offered().find((y) => y.code === pick), name = own ? nameOf(own.head.code) : x && x.name, d = c.dev();
    if (!x || !d) return;
    try {
      const b = own ? own.bytes : new Uint8Array(await (async () => { const r = await fetch(`lang/${x.file}`, { cache: "no-cache" }); if (!r.ok) throw Object.assign(new Error("HTTP " + r.status), { key: "lgNoList" }); return r.arrayBuffer(); })());
      const f = langHeader(b);
      if (f.len > info.room) return sayK("lgBig", null, "err");
      if (info.state === 1 && info.code !== f.code && !await ask(T("lgRepT", { l: nameOf(info.code) }), T("lgRepP", { l: nameOf(info.code), n: name }), T("lgRepOk"))) return;
      if (c.dev() !== d) return;
      await doing("lgSending", async () => {
        c.progress(0);
        try { info = await langSend(d.rq, b, c.progress); sayK("lgDone", { l: name }, "ok"); }
        catch (e) { why(e); if (c.dev() === d) info = await langInfo(d.rq).catch(() => info) || info; }
      });
    } catch (e) { why(e); }
  };
  const remove = async () => {
    const d = c.dev(), l = info.state === 1 ? nameOf(info.code) : T("lgTitle").toLowerCase();
    if (!await ask(T("lgDelT", { l }), T("lgDelP"), T("lgDelOk")) || c.dev() !== d) return;
    await c.run(async () => {
      try { await langErase(d.rq); sayK("lgDoneNone", null, "ok"); } catch (e) { why(e); }
      if (c.dev() === d) info = await langInfo(d.rq).catch(() => info) || info;
    });
  };
  async function open(file) {
    if (!file) return;
    try { const bytes = new Uint8Array(await file.arrayBuffer()); own = { bytes, head: langHeader(bytes), file: file.name }; } catch (e) { why(e); }
    render();
  }

  // -> the card, or null: a unit without it, or not asked yet
  function view() {
    if (of !== c.dev() && !asking) load();
    if (of !== c.dev() || !info) return null;
    const all = offered(), x = own ? null : all.find((y) => y.code === pick), l = info.state === 1 ? nameOf(info.code) : "", old = info.state === 1 && info.madeFor !== info.texts;
    const newer = old && all.some((y) => y.code === info.code && y.texts === hex(info.texts));
    const inp = h("input", { type: "file", accept: ".lnplang", hidden: true, onchange: (e) => open(e.target.files[0]) });
    return h("section", { class: "card", id: "langcard" }, h("h2", {}, T("lgTitle"), helpIcon("glo.lang", { h, T, name: T("lgTitle") })), h("p", { class: "note" }, T("lgIntro", c.smk() ? { g: "GLOBE", s: "K2" } : { g: "GLO", s: "SELECT" })),
      h("p", { class: info.state === 2 ? "banner warn" : "" }, h("b", {}, info.state === 2 ? T("lgBad") : info.state ? T(info.chosen ? "lgOn" : "lgOff", { l }) : T("lgNone"))),
      old ? h("p", { class: "banner warn" }, T(newer ? "lgOther" : "lgOtherNone")) : null,
      listBad ? h("p", { class: "banner err" }, T("lgNoList"), " ", h("button", { class: "small", onclick: loadList }, T("lgReload"))) : null,
      all.length || own ? h("label", { class: "f" }, h("span", {}, T("lgPick")), h("select", { onchange: (e) => { if (e.target.value !== "own") { pick = e.target.value; own = null; } render(); } },
        own ? h("option", { value: "own", selected: true }, T("lgOwn", { f: own.file })) : null,
        all.map((y) => h("option", { value: y.code, selected: !own && y.code === pick }, y.name + (y.checked ? "" : ` (${T("lgDraft")})`))))) : null,
      x && !x.checked ? h("p", { class: "note" }, T("lgDraftNote")) : null,
      (own ? own.head.texts !== info.texts : x && x.texts !== hex(info.texts)) ? h("p", { class: "note" }, T("lgOtherNone")) : null,
      h("p", { class: "acts2" }, h("button", { class: "primary", disabled: going || !x && !own, onclick: send }, T("lgSend")), h("button", { onclick: () => inp.click() }, T("lgOpen")), inp,
        info.state ? h("button", { class: "danger", onclick: remove }, info.state === 1 ? T("lgRemove", { l }) : T("lgRemoveBad")) : null));
  }
  return { view, again, busy: () => going, forget: () => { of = null; } };
}
