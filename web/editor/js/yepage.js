// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// The page of a unit with the Yei Edition (YE): it opens on a synth's panel. A row of synths, the presets of the one chosen in the unit's
// order, and the same sound editor as LIVEnPERF's (app.js soundEditor) over js/yeunit.js. Nothing is saved on the unit but by Save.
import { boardPages } from "./pages.js";
import { YeUnit, YeSound, SYNTHS, FAV, NFAV, isYei, yeiVersion } from "./yeunit.js";
import * as Y from "./ye.js";
import * as PASS from "./passport.js";
import { keeper, EDITIONS } from "./keep.js";
import { newer } from "./soundver.js";
export { isYei, yeiVersion };

const COLORS = { "J-106": "#ff6e14", "J-MINI": "#c98a4b", "J-PRO": "#f2c94c", "J-FISA": "#e05252", "J-C80": "#d0627f", "J-CZ1": "#00d2d2", "J-B3": "#ff8c1e", "J-8": "#ff5050", "J-OBX": "#9696ff", "J-DX7": "#50ffb4", "J-BEAT": "#ff2d8c", "J-FAV": "#e8e8ea" };
// the notes of a sound that goes to the other edition (js/ye.js) that change how it sounds there; "waits" and "chord" move with it
const QUIET = new Set(["near", "waits"]);

const FREE = "free";                                    // (save's place: J-FAV's first free one)
const bare = (f) => { const { notes, ...x } = f; return x; };
// what changes on the other side, in words
export function yeWords(T) {
  const why = (n) => { const k = "yeN_" + n.why; return `${n.what}: ${T(k) === k ? T("yeN_most") : T(k)}`; };
  const heard = (notes) => { const seen = new Set(); return notes.filter((n) => !QUIET.has(n.why) && n.why !== "law0" && !seen.has(n.what) && seen.add(n.what)); };
  const differ = (notes) => { const l = heard(notes); return l.length ? T("yeDiffer", { list: l.slice(0, 4).map(why).join("; ") + (l.length > 4 ? "…" : "") }) : ""; };
  return { why, heard, differ };
}
// a file's sound opened on a LIVEnPERF: what it does not carry over, "" when it did not come from the Yei Edition
export const cameFromYe = (T, d, at28) => { if (!d.ye || d.ye.home !== "ye") return ""; const s = Y.synthOf(d.ye.engine); return s && d.ye.values ? yeWords(T).differ(Y.toLnp(s, d.ye.values, at28).notes) : ""; };
export const travels = (engine) => !!Y.SYNTHS[engine];

// c: {h, T, sq, say, sayK, sayErr, render, download, fileSafe, editor(s), open(s), sed(), openDemo, busy(b)}
export async function yePage(c, dev) {
  const { h, T, sq, say, sayK, render } = c, W = yeWords(T);
  const unit = await new YeUnit(dev).open(), se = await YeSound.make(unit, await c.openDemo());
  let synth = "J-PRO", find = "", inbox = [], moved = null;
  const song = { slot: "YE", used: true, np: 72, ref: null, pat: [[]] };
  const dirty = () => { const x = c.sed(); return !!x && !!x.snap && (x.d.name !== x.snap.name || x.d.at == null || x.d.base !== x.snap.base && JSON.stringify(x.d.base.r) !== JSON.stringify(x.snap.base.r) || x.d.p.some((v, i) => v !== x.snap.p[i])); };
  const leave = async () => { const x = c.sed(), v = c.abLost(x), name = x && x.d.name; return dirty() ? (await c.ask(T("yeLeave", { name }) + (v ? "\n\n" + T("abNotKept", { v }) : ""))) : !v || (await c.ask(T("abLeave", { v, name }))); };
  const label = (p) => (p == null ? "" : `${p >= FAV && p < FAV + NFAV ? "J-FAV" : unit.synthAt(p)} ${unit.numOf(p) ?? ""}`);
  const freeFav = () => { for (let k = 0; k < NFAV; k++) if (!unit.fav.has(FAV + k)) return FAV + k; return -1; };

  const show = (d, at, stay) => { d.at = at; synth = at != null && at >= FAV && at < FAV + NFAV ? "J-FAV" : se.info.engines[d.engine]; song.snd = [d]; return c.open(song, se, stay); };
  // the preset on the unit and here. keep: it is what the unit plays now, maybe edited there
  const open = (p, keep) => sq(async () => { if (!unit.opens(p)) { sayK(unit.synthAt(p) === "J-BEAT" ? "yeBeat" : "yeNoOpen", null, "warn"); return; } const d = await se.openPreset(p, keep); d.base.file = PASS.get(PASS.yeKey(d.base.r)); await show(d, p); if (keep && c.sed()) c.sed().snap.name = c.sed().d.name; });
  const pick = async (p) => { if (!(await leave())) return; shown = false; open(p); };
  async function goSynth(s) {
    if (s === synth && c.sed()) return; find = ""; const l = unit.list(s).filter((p) => unit.opens(p));
    if (!l.length) { if (s !== "J-BEAT" && !(await leave())) return; synth = s; if (s === "J-FAV" || s === "J-BEAT") { sq(async () => { await c.close(); render(); }); } return; }
    if (await leave()) open(l[0]);
  }
  // a sound of a file: it plays on the unit, and Save puts it in J-FAV's first free place (nothing of the unit's is replaced)
  const bring = async (f) => {
    if (!(await leave())) return; const l = newer({ sounds: [f] }, unit.vers || {}); if (l.length && !(await c.ask(T("svOlder", { list: l.join(", ") })))) { sayK("svUpdate", { to: EDITIONS.ye.name }, "warn"); return; }
    sq(async () => {
      const s = Y.SYNTHS[f.engine], base = unit.list(f.engine).find((p) => unit.opens(p)); await unit.read(base);
      const { notes, ...o } = Y.yeOfFile(f); if (s.voice) o.p[110] = o.voice ? await unit.voiceNo(o.voice) : 0;
      let d = se.shown({ at: null, tail: null, ...o }); const file = f.ye && f.ye.home ? f : bare(Y.fileFromLnp({ ...f, p: [...f.p, ...f.x] })); let near = false; const r = await se.record(d); await unit.play(r);
      if (unit.sent.some((v, i) => v !== r.p[i] && !(s.voice && i === 110))) near = true, d = se.shown({ ...r, p: unit.sent.map((v, i) => (s.voice && i === 110 ? r.p[i] : v)) });   // (a value out of the unit's range: what it took)
      d.base.file = file; await show(d, null); said("yeBrought", f.name, notes, [near ? T("yeNear") : ""]);
    });
  };

  // ---- what changes on the other side, in words
  const { why, heard } = W, said = (k, name, notes, more = []) => { const t = [W.differ(notes), ...more].filter(Boolean).join(" "); say(T(k, { name }) + " " + (t || T("yeSameVal")), t ? "warn" : "ok"); };
  // the sound open, as LIVEnPERF's editor takes it
  async function lnpFile(d) { const r = await se.record(d), f = Y.fileFromYe(r), back = d.base.file && d.base.file.ye && d.base.file.ye.home === "lnp" ? Y.lnpOfYe(r, d.base.file) : null; if (back) { f.ye.made = back.p.slice(); f.p = back.p.slice(0, 72); f.x = back.p.slice(72); f.notes = back.notes; if (back.attach) f.attach = back.attach; } if (unit.vers && unit.vers[f.engine]) f.sv = unit.vers[f.engine]; return f; }
  const give = (d) => sq(async () => { const { notes, ...f } = await lnpFile(d); c.download(JSON.stringify(Y.FILE([f]), null, 1), `${c.fileSafe(d.name)}.lnpsound`, "application/json"); said("yeGave", d.name, notes); });

  async function openFile(file) { let f; try { f = JSON.parse(await file.text()); } catch { f = null; } take(f); }
  // a sound file, from the disk or from the Community
  function take(f) {
    if (!f || f.format !== "livenperf-sound" || !Array.isArray(f.sounds) || !f.sounds.length) { sayK("badSound", null, "err"); return; }
    const good = f.sounds.map(Y.soundOf).filter(Boolean), no = f.sounds.filter((x) => x && x.engine && !Y.SYNTHS[x.engine]), bad = f.sounds.length - good.length - no.length;
    if (bad) say(T("yeBad", { n: bad }), "err"); else if (no.length) say(T("yeOnlyLnp", { list: [...new Set(no.map((x) => (x && x.kind === 2 ? "DRUM" : (x && x.engine) || "?")))].join(", ") }), "warn");
    inbox = good; if (good.length === 1) { inbox = []; bring(good[0]); } else render();
  }

  // ---- saving
  const save = (to) => sq(async () => {
    const x = c.sed(); if (!x) return; if (to === FREE || (to ?? x.d.at) == null) { await unit.readFav(); to = freeFav(); }   // (the keyboard may have saved one since)
    const d = x.d, name = (d.name || "").trim() || unit.factory(d.at) || "SOUND"; const p = to ?? d.at;
    if (p < 0) { sayK("yeFavFull", null, "err"); return; }
    d.name = name; const o = await se.record(d);
    try { await unit.write(p, o); } catch (e) { c.sayErr(e); return; }
    if (d.base.file) PASS.put(PASS.yeKey(o), d.base.file);
    d.at = p; if (p >= FAV && p < FAV + NFAV) synth = "J-FAV"; x.snap = structuredClone(d); x.edited && x.edited.clear(); say(T("yeSaved", { name, at: label(p) }), "ok"); render();
  });
  const factory = async (p) => { if (!(await c.ask(T("yeFactoryQ", { name: unit.nameOf(p), f: unit.factory(p) })))) return; sq(async () => { await unit.reset(p); await show(await se.openPreset(p), p); sayK("yeFactoryOk", null, "ok"); }); };

  // ---- the header over the panel
  const PG = c.onboard ? boardPages({ h, T, render }) : null; let shown = false;                                       // (on board, a phone: the presets are a sheet over the panel)
  function head(d, revert, ab) {
    const p = d.at, l = p == null ? [] : unit.list(synth).filter((q) => unit.opens(q)), i = l.indexOf(p), fav = p != null && p >= FAV && p < FAV + NFAV;
    const step = (k) => h("button", { class: "small", disabled: i < 0 || !l[i + k], "aria-label": T(k < 0 ? "yePrev" : "yeNext"), title: T(k < 0 ? "yePrev" : "yeNext"), onclick: () => pick(l[i + k]) }, k < 0 ? "<" : ">");
    const notes = heard(d.base.f.notes), eng = se.info.engines[d.engine], v = eng === "J-DX7" ? se.voice(d) : 0;
    const voice = eng === "J-DX7" ? h("select", { class: "chipsel pre", "aria-label": T("yeVoice_"), onchange: (e) => { const k = +e.target.value; sq(async () => { const n = d.name; await se.setVoice(d, k); d.name = n; render(); }); } }, v >= 64 ? h("option", { value: 64, selected: true }, T("yeOwnVoice")) : null, unit.names[15].map((n, k) => h("option", { value: k, selected: k === v }, `${k + 1} ${n}`))) : null;
    const lnp = h("span", { class: "chip" + (notes.length ? " yediff" : ""), title: notes.length ? notes.map(why).join("\n") : T("yeSameVal") }, T(notes.length > 1 ? "yeLnpN" : notes.length ? "yeLnp1" : "yeLnp0", { n: notes.length }));
    const acts = [h("button", { class: "small", onclick: revert }, T("revert")),
      !fav && unit.edited.has(p) ? h("button", { class: "small", onclick: () => factory(p) }, T("yeFactory")) : null,
      h("button", { class: "small", title: T("yeGiveT"), onclick: () => give(d) }, T("yeGive")),
      p != null && !fav ? h("button", { class: "small", title: T("yeToFavT"), onclick: () => save(FREE) }, T("yeToFav")) : null], sv = [p == null ? T("yeSaveFav") : T("yeSave"), () => save()];
    if (PG) { const go = (k) => (i < 0 || !l[i + k] ? null : () => pick(l[i + k])); return PG.head({ prev: go(-1), next: go(1), prevT: T("yePrev"), nextT: T("yeNext"), d, clean: (t) => t.replace(/[^\x20-\x7e]/g, ""), open: shown, list: () => { shown = !shown; render(); }, where: [h("i", { class: "sydot", style: `--s:${COLORS[eng] || "#ffb54a"}` }), ((w) => (w.startsWith(eng) ? w : `${eng} · ${w}`))(p == null ? T("yeFromFile") : label(p)), " ", unit.edited.has(p) ? h("span", { class: "syst" }, T("yeEdited")) : null], tools: [...[].concat(ab), voice, lnp, ...acts], save: sv }); }
    return h("header", { class: "sedhead yehead" }, h("div", { class: "sedid" }, h("h3", { class: "crumb" }, step(-1), step(1), " ", p == null ? T("yeFromFile") : label(p), unit.edited.has(p) ? h("span", { class: "chip" }, T("yeEdited")) : null),
      h("input", { type: "text", class: "sedname", "aria-label": T("name"), maxLength: 12, value: d.name, oninput: (e) => { d.name = e.target.value.replace(/[^\x20-\x7e]/g, ""); }, onchange: (e) => { e.target.value = d.name; } }),
      h("div", { class: "chips" }, h("span", { class: "chip eng" }, eng),
        voice, lnp)),
      h("div", { class: "sedact" }, ab, acts, h("button", { class: "small primary", onclick: sv[1] }, sv[0])));
  }

  // ---- the presets of the synth, in the unit's order
  function shift(p, before) { const l = moved || (moved = unit.order.slice()), a = l.indexOf(p); l.splice(a, 1); l.splice(l.indexOf(before), 0, p); unit.order = l; render(); }
  function list() {
    const at = c.sed() ? c.sed().d.at : null, q = find.trim().toUpperCase(), l = unit.list(synth), rows = l.filter((p) => !q || unit.nameOf(p).toUpperCase().includes(q) || String(unit.numOf(p)) === q); let drag = null;
    return h("aside", { class: "yelist sheet" + (shown ? " open" : "") }, c.onboard ? h("div", { class: "sylh yelh" }, h("b", {}, synth), h("button", { class: "small sycl", type: "button", onclick: () => { shown = false; render(); } }, T("syClose"))) : null, h("input", { type: "search", placeholder: T("yeFind"), "aria-label": T("yeFind"), value: find, oninput: (e) => { find = e.target.value; const n = list(); e.target.closest(".yelist").querySelector("ol").replaceWith(n.querySelector("ol")); } }),
      h("ol", { class: "tablewrap" }, rows.map((p) => h("li", { class: (p === at ? "on" : "") + (unit.opens(p) ? "" : " off"), draggable: synth !== "J-FAV" && !q, ondragstart: () => { drag = p; }, ondragover: (e) => { if (drag != null) e.preventDefault(); }, ondrop: (e) => { e.preventDefault(); if (drag != null && drag !== p) shift(drag, p); } },
        h("button", { type: "button", "aria-current": p === at ? "true" : null, onclick: () => pick(p) }, h("span", { class: "n" }, String(unit.numOf(p))), " ", unit.nameOf(p), unit.edited.has(p) ? h("i", { title: T("yeEdited") }, "*") : null)))),
      l.length ? null : h("p", { class: "note" }, T(synth === "J-FAV" ? "yeFavNone" : "yeNoOpen")),
      at != null && synth !== "J-FAV" && !q ? h("div", { class: "row" }, h("button", { class: "small", disabled: l[0] === at, onclick: () => shift(at, l[l.indexOf(at) - 1]) }, T("yeUp")), h("button", { class: "small", disabled: l.at(-1) === at, onclick: () => shift(l[l.indexOf(at) + 1], at) }, T("yeDown"))) : null,
      moved ? h("div", { class: "row" }, h("button", { class: "small primary", onclick: () => sq(async () => { await unit.writeOrder(moved); moved = null; sayK("yeOrderOk", null, "ok"); render(); }) }, T("yeOrderSave")), h("button", { class: "small ghost", onclick: () => sq(async () => { moved = null; await unit.readOrder(); render(); }) }, T("yeOrderNo"))) : null,
      !moved && unit.custom ? h("button", { class: "small ghost", onclick: async () => { if ((await c.ask(T("yeOrderFacQ")))) sq(async () => { await unit.writeOrder([]); render(); }); } }, T("yeOrderFac")) : null,
      h("label", { class: "btn small", title: T("yeOpenT") }, h("span", {}, T("yeOpen")), h("input", { type: "file", accept: ".lnpsound,.json,application/json", hidden: true, onchange: (e) => { if (e.target.files[0]) openFile(e.target.files[0]); e.target.value = ""; } })),
      inbox.length ? h("div", { class: "yein" }, h("b", {}, T("yeInbox", { n: inbox.length })), inbox.map((f) => h("button", { class: "small", onclick: () => bring(f) }, `${f.engine} · ${f.name}`))) : null);
  }
  const paged = (ed, x) => { if (PG && !x.busy) PG.mount(ed, `${x.d.engine} ${!!ed.querySelector(".panel")}`); return ed; };
  function view() {
    const x = c.sed();
    return [ask ? asking() : keep.bar(), h("section", { class: "card yecard" }, h("div", { class: "yesyn", role: "group", "aria-label": T("yeSynths") }, [...SYNTHS, "J-FAV"].map((s) => h("button", { type: "button", class: s === synth ? "on" : "", style: `--s:${COLORS[s]}`, "aria-pressed": s === synth ? "true" : "false", onclick: () => goSynth(s) }, s))),
      h("div", { class: "yebody" }, list(), h("div", { class: "yesed" }, x ? paged(c.editor(song), x) : h("p", { class: "note yehint" }, T(synth === "J-BEAT" ? "yeBeat" : unit.can ? "yePickOne" : "yeOldFw")))))];
  }

  // ---- backup
  const working = async (f) => { if (!(await leave())) return; sq(async () => { c.busy(true); try { await c.close(); await f(); } catch (e) { if (e.result) say(T("yeRsStop", { n: e.result.ok + e.result.same }) + " " + T(e.key || "write", { d: e.message }), "err"); else c.sayErr(e); } finally { c.busy(false); render(); } }); };
  const count = (d) => d.edited.length + (d.fav || []).length;
  // a backup back: what would take the place of another of the player's is asked, one by one; what is not ticked stays as it is
  let ask = null;                                          // {d, done, pl, put: the presets ticked, order}
  const said1 = (r) => { const l = [T("yeRsOk", { n: r.ok }), r.same ? T("yeRsSame", { n: r.same }) : "", r.moved.length ? T("yeRsMoved", { list: r.moved.join(", ") }) : "", r.left.length ? T("yeRsLeft", { list: r.left.join(", ") }) : "", r.failed.length ? T("yeRsFail", { list: r.failed.join(", ") }) : ""]; say(l.filter(Boolean).join(" "), r.failed.length ? "err" : "ok"); };
  const write = async (d, done, o) => { const r = await unit.restore(d, o); said1(r); ask = rest = null; if (done && !r.failed.length && !r.left.length) await done(); };
  const back = (d, done) => working(async () => { const pl = await unit.plan(d); if (pl.orderClash || pl.recs.some((r) => r.state === "clash")) { ask = { d, done, pl, put: new Set(), order: false }; say(T("yeRsAskSay"), "warn"); } else await write(d, done); });
  const asking = () => {
    const a = ask, tick = (on, set, t) => h("li", {}, h("label", {}, h("input", { type: "checkbox", checked: on, onchange: (e) => set(e.target.checked) }), " ", t));
    return h("section", { class: "card yeask", id: "yeask" }, h("h2", {}, T("yeRsAskT")), h("p", {}, T("yeRsAsk")),
      h("ul", {}, a.pl.recs.filter((r) => r.state === "clash").map((r) => tick(a.put.has(r.preset), (v) => { v ? a.put.add(r.preset) : a.put.delete(r.preset); }, T("yeRsOver", { at: label(r.preset), name: r.name, has: r.has }))), a.pl.orderClash ? tick(a.order, (v) => { a.order = v; }, T("yeRsOrder")) : null),
      h("div", { class: "row" }, h("button", { class: "primary", onclick: () => working(() => write(a.d, a.done, { replace: a.put, order: a.order })) }, T("kpYes")), h("button", { onclick: () => { ask = null; say(""); render(); } }, T("yeRsNo"))));
  };
  const keep = keeper({ h, T, ed: "ye", model: c.model, busy: () => false, run: working, say, render, download: (t, n) => c.download(t, n, "application/json"), back,
    capture: async () => { const file = await unit.backup(), n = count(file); return { file, what: T("kpPresets", { n }), empty: !n && !file.customOrder }; },
    // (the keyboard was on the other edition and nobody saw it there: none of the backup's is on it)
    gone: async (d) => { const { recs } = await unit.plan(d); return recs.length > 0 && !recs.some((r) => r.state === "same"); } });
  await keep.seen();
  let rest = null;
  const stamp = () => new Date().toISOString().slice(0, 10);
  const backup = () => working(async () => { const b = await unit.backup(); c.download(JSON.stringify(b, null, 1), `livenperf-yei-backup-${stamp()}.json`, "application/json"); say(T("yeBkOk", { n: count(b) }) + (b.fav.concat(b.edited).some((q) => q.noVoice) ? " " + T("yeBkVoice") : ""), "ok"); });
  async function pickRestore(file) { let d; try { d = JSON.parse(await file.text()); unit.parseBackup(d); } catch (e) { console.error(e); rest = null; c.sayErr(e.key ? e : Object.assign(e, { key: "badFile" })); render(); return; } rest = { d, name: file.name, n: count(d) }; render(); }
  const whole = (d) => working(async () => { const pl = await unit.plan(d), n = pl.gone.length + pl.recs.filter((r) => r.has && !(r.state === "same" && r.to === r.preset)).length; if (n && !(await c.ask(T("yeRsAllQ", { n })))) return; await write(d, null, { all: true }); });
  function backupTab() {
    return [ask && asking(), keep.card(), h("section", { class: "card" }, h("h2", {}, T("bkTitle")), h("p", {}, T("yeBkText", { n: unit.edited.size, f: unit.fav.size })), h("button", { class: "primary", onclick: backup }, T("bkBtn"))),
      h("section", { class: "card" }, h("h2", {}, T("rsTitle")), h("p", {}, T("yeRsText")), h("label", { class: "btn ghost" }, h("span", {}, T("rsChoose")), h("input", { type: "file", accept: ".json,application/json", hidden: true, onchange: (e) => { if (e.target.files[0]) pickRestore(e.target.files[0]); e.target.value = ""; } })),
        rest ? h("div", { class: "restore" }, h("p", { class: "note" }, [rest.name, String(rest.d.created || "?").slice(0, 10), T("kpPresets", { n: rest.n })].join(" · ")), h("div", { class: "row" }, h("button", { class: "primary", onclick: () => back(rest.d) }, T("yeRsAdd")), h("button", { class: "ghost", onclick: () => whole(rest.d) }, T("yeRsAll")))) : null)];
  }

  // the first view: what the unit plays, when it can say so (its format 2); before, nothing is loaded over what is on it until a preset is chosen
  function start() {
    return sq(async () => { const n = await unit.now(); if (n && n.p != null && unit.opens(n.p)) { await show(await se.openPreset(n.p, true), n.p, true); if (n.changed) c.sed().d.touched = true; } else { const t = await unit.dump(), s = unit.synthName(t.engine); if (s) synth = s; render(); } });
  }
  // the preset open, for the Community: LIVEnPERF's file, which both editions take
  const sharing = () => { const x = c.sed(); return x && { name: x.d.name, get: async () => { const { notes, ...f } = await lnpFile(x.d); return { f: Y.FILE([f]), name: x.d.name, engine: f.engine, needs: [] }; } }; };
  return { synths: SYNTHS.filter((s) => s !== "J-BEAT"), take, sharing, info: se.info, unit, se, view, head, backupTab, start, dirty: () => dirty() || !!c.abLost(c.sed()), list };
}
