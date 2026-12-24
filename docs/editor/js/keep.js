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
export const get = (ed, model) => tx("readonly", (s) => s.get(key(ed, model))).catch(() => null);
export const drop = (ed, model) => tx("readwrite", (s) => s.delete(key(ed, model)));
export const put = (ed, model, k) => tx("readwrite", (s) => s.put(k, key(ed, model)));

// c: {h, T, ed, model, busy(), capture() -> {file: the backup, what: "12 presets"}, download(text, name), back(file), sayErr, say, render}
export function keeper(c) {
  const { h, T, ed, model } = c, to = EDITIONS[other(ed)]; let k = null, later = false, ready = false;
  const me = {
    // on connecting: this edition's backup, if the keyboard was on the other one since; and the other's knows that it left
    async seen() {
      try { const o = await get(other(ed), model); if (o && !o.away) await put(other(ed), model, { ...o, away: true }); const x = await get(ed, model); k = x && x.away ? x : null; } catch (e) { console.warn("keep", e); }
    },
    async leave() {
      const { file, what } = await c.capture(), text = JSON.stringify(file), when = new Date().toISOString(); c.download(text, `livenperf${ed === "ye" ? "-yei" : ""}-backup-${when.slice(0, 10)}.json`);
      let kept = true; try { await put(ed, model, { when, what, text, away: false }); } catch (e) { console.warn("keep", e); kept = false; }
      ready = true; c.say(T(kept ? "kpKept" : "kpFile"), kept ? "ok" : "warn");
    },
    async forget() { await drop(ed, model); k = null; c.render(); },
    // the backup's page: what changing does, the backup, and then the way
    card: () => h("section", { class: "card", id: "keep" }, h("h2", {}, T("kpTitle", { to: to.name })), h("p", {}, T("kpText", { from: EDITIONS[ed].name, to: to.name })),
      h("div", { class: "row" }, h("button", { class: "primary", disabled: c.busy(), onclick: () => c.run(me.leave) }, T("kpDo")), ready ? h("a", { class: "btn", href: to.page, target: "_blank", rel: "noopener" }, T("kpGo", { to: to.name })) : null)),
    // on the first page: they are here
    bar: () => (!k || later ? null : h("section", { class: "card keepbar", id: "keepbar" }, h("h2", {}, T("kpBackT")), h("p", {}, T("kpBack", { when: new Date(k.when).toLocaleDateString(document.documentElement.lang || undefined, { day: "numeric", month: "long", year: "numeric" }), what: k.what })),
      h("div", { class: "row" }, h("button", { class: "primary", disabled: c.busy(), onclick: () => c.back(JSON.parse(k.text), me.forget) }, T("kpYes")), h("button", { onclick: () => { later = true; c.render(); } }, T("kpLater")), h("button", { class: "ghost", onclick: () => { if (confirm(T("kpForgetQ"))) me.forget(); } }, T("kpForget"))))),
  };
  return me;
}
