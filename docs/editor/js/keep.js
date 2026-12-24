// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// An SMK-37 changes between LIVEnPERF and the Yei Edition: the first start of each one erases what the other saved. Before leaving, the
// editor makes the backup, gives it as a file and keeps it in this browser too; when the keyboard is back on that edition, it offers it.
const DB = "lnp-editor", ST = "keep";
const open = () => new Promise((ok, no) => { const q = indexedDB.open(DB, 1); q.onupgradeneeded = () => q.result.createObjectStore(ST); q.onsuccess = () => ok(q.result); q.onerror = () => no(q.error); });
async function tx(mode, f) { const db = await open(); try { return await new Promise((ok, no) => { const t = db.transaction(ST, mode), q = f(t.objectStore(ST)); t.oncomplete = () => ok(q && q.result); t.onerror = t.onabort = () => no(t.error); }); } finally { db.close(); } }
const key = (ed, model) => `${ed}:${model}`;
export const EDITIONS = { lnp: { name: "LIVEnPERF", page: "../install/" }, ye: { name: "LIVEnPERF Yei Edition", page: "../yei/install/" } };
const other = (ed) => (ed === "ye" ? "lnp" : "ye");
// -> the backups kept of this model on that edition, the newest first: [{when, what, text, away: it went to the other edition since}]
export const get = async (ed, model) => { try { const l = await tx("readonly", (s) => s.get(key(ed, model))); return Array.isArray(l) ? l : []; } catch { return []; } };
export const put = (ed, model, l) => tx("readwrite", (s) => (l.length ? s.put(l, key(ed, model)) : s.delete(key(ed, model))));
const MOST = 10, bare = (t) => t.replace(/"created":"[^"]*",?/, "");

// c: {h, T, ed, model, busy(), run(f), capture() -> {file: the backup, what: "12 presets", empty: nothing of the player's in it}, gone(file) -> the
// keyboard has none of it, back(file, done): brings it, done() when all of it is there, download(text, name), say, render}
export function keeper(c) {
  const { h, T, ed, model } = c, to = EDITIONS[other(ed)]; let l = [], offer = null, ready = false;
  const day = (k) => new Date(k.when).toLocaleString(document.documentElement.lang || undefined, { day: "numeric", month: "long", year: "numeric", hour: "2-digit", minute: "2-digit" }), name = (k) => `livenperf${ed === "ye" ? "-yei" : ""}-backup-${k.when.slice(0, 10)}.json`;
  const back = (k) => c.back(JSON.parse(k.text), () => me.forget(k, true));
  const me = {
    // on connecting: this edition's newest backup, if the keyboard was on the other one since; and the other's know that it left
    async seen() {
      try {
        const o = await get(other(ed), model); if (o.some((k) => !k.away)) await put(other(ed), model, o.map((k) => ({ ...k, away: true })));
        l = await get(ed, model); offer = l.length && (l[0].away || (c.gone && (await c.gone(JSON.parse(l[0].text))))) ? l[0] : null;
      } catch (e) { console.warn("keep", e); }
    },
    // (a backup never takes the place of another that is not the same)
    async leave() {
      const { file, what, empty } = await c.capture(); ready = true; if (empty) { c.say(T("kpEmpty"), "ok"); return; }
      const k = { when: new Date().toISOString(), what, text: JSON.stringify(file), away: false }; c.download(k.text, name(k));
      let kept = true; try { l = [k, ...(await get(ed, model)).filter((x) => bare(x.text) !== bare(k.text))].slice(0, MOST); await put(ed, model, l); } catch (e) { console.warn("keep", e); kept = false; }
      c.say(T(kept ? "kpKept" : "kpFile"), kept ? "ok" : "warn");
    },
    // done: it is back on the keyboard, and the older ones are not offered any more (they stay in the list)
    async forget(k, done) { l = (await get(ed, model)).filter((x) => x.when !== k.when).map((x) => (done ? { ...x, away: false } : x)); await put(ed, model, l); if (done || (offer && offer.when === k.when)) offer = null; c.render(); },
    // the backup's page: what changing does, the backup, and then the way; the ones kept
    card: () => h("section", { class: "card", id: "keep" }, h("h2", {}, T("kpTitle", { to: to.name })), h("p", {}, T("kpText", { from: EDITIONS[ed].name, to: to.name })),
      h("div", { class: "row" }, h("button", { class: "primary", disabled: c.busy(), onclick: () => c.run(me.leave) }, T("kpDo")), ready ? h("a", { class: "btn", href: to.page, target: "_blank", rel: "noopener" }, T("kpGo", { to: to.name })) : null),
      l.length ? h("div", { class: "keeplist" }, h("h3", {}, T("kpList")), h("ul", {}, l.map((k) => h("li", {}, h("span", {}, `${day(k)} · ${k.what}`), h("button", { class: "small", disabled: c.busy(), onclick: () => back(k) }, T("kpYes")), h("button", { class: "small", onclick: () => c.download(k.text, name(k)) }, T("kpDown")), h("button", { class: "small ghost", onclick: () => { if (confirm(T("kpForgetQ"))) me.forget(k); } }, T("kpForget")))))) : null),
    // on the first page: they are here
    bar: () => (!offer ? null : h("section", { class: "card keepbar", id: "keepbar" }, h("h2", {}, T("kpBackT")), h("p", {}, T("kpBack", { when: day(offer), what: offer.what })), l.length > 1 ? h("p", { class: "note" }, T("kpMore", { n: l.length - 1 })) : null,
      h("div", { class: "row" }, h("button", { class: "primary", disabled: c.busy(), onclick: () => back(offer) }, T("kpYes")), h("button", { onclick: () => { offer = null; c.render(); } }, T("kpLater")), h("button", { class: "ghost", onclick: () => { if (confirm(T("kpForgetQ"))) me.forget(offer); } }, T("kpForget"))))),
  };
  return me;
}
