// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// LIVEnPERF editor: a unit with the Yei Edition (YE), as the page needs it: its synths and their presets, one read, played while it is
// edited, saved as the player's version of it, its order, a backup and back. A sound is edited as LIVEnPERF's (js/ye.js: the same engine,
// the same panel); what goes to the unit is what that changes in the YE's own record, so what LIVEnPERF has no place for stays as it was.
// Commands (web/EDITOR_PROTOCOL.md, "Yei Edition"): INFO 1, PRESET 8, NAMES 10, TRACK 27, TRACK_DUMP 29, TRACK_PARAM 31, FM6_GET 68,
// FM6_PUT 69, YEI_INFO 82 .. YEI_RESET_ALL 89; from format 2 YEI_LOAD 90, YEI_STORE 91, YEI_NOW 92.
import { Reader, parse, v14enc, v14dec, DeviceError } from "./proto.js";
import { SoundEditor } from "./sound.js";
import * as Y from "./ye.js";
import { FM6 } from "./fm6.js";
import { J106 } from "./yenames.js";

export const isYei = (id) => !!id && ((id.version >= 568000 && id.version <= 568999) || /yei/i.test(id.text || ""));
export const yeiVersion = (n) => (n >= 568000 && n <= 568999 ? `${Math.floor(n / 100) % 10}.${Math.floor(n / 10) % 10}.${n % 10}` : "");
const C = { INFO: 1, PRESET: 8, NAMES: 10, TRACK: 27, DUMP: 29, PARAM: 31, FM6_GET: 68, FM6_PUT: 69, YINFO: 82, ORDER_GET: 83, ORDER_SET: 84, LIST: 85, GET: 86, PUT: 87, RESET: 88, RESET_ALL: 89, LOAD: 90, STORE: 91, NOW: 92 };
const GS = 64, NP = Y.YE_NAMES.length, OWN_VOICE = 64, at = (n) => Y.YE_NAMES.indexOf(n), DRY = ["P_REV", "P_DLY", "P_DIST"].map(at), E7 = at("P_E7");
// the groups of 64 preset numbers (yei_panel.h): the synth, its engine's name in INFO, its first preset there; dry: its originals had no
// effects, so their sends are 0 when it loads (jr106.c jr_apply)
const J1 = (first) => ({ synth: "J-106", engine: "J-106", first });
export const GROUPS = [J1(0), J1(64), J1(128), J1(192), { synth: "J-MINI", engine: "LADDER", first: 0, dry: 1, init: 3 }, { synth: "J-PRO", engine: "POLYMOD", first: 0, dry: 1, init: 4 }, { synth: "J-FISA", engine: "WHEEL", first: 5, dry: 1 },
  { synth: "J-C80", engine: "DUAL", first: 0, dry: 1 }, { synth: "J-FAV" }, { synth: "J-CZ1", engine: "PHASE", first: 0, dry: 1 }, { synth: "J-B3", engine: "TONE", first: 0, dry: 1 }, { synth: "J-BEAT", engine: "DRUM", first: 0 }, {},
  { synth: "J-8", engine: "J-8", first: 0 }, { synth: "J-OBX", engine: "OBX", first: 0, dry: 1 }, { synth: "J-DX7", engine: "FM6", first: 0 }];
export const SYNTHS = ["J-106", "J-MINI", "J-PRO", "J-FISA", "J-C80", "J-CZ1", "J-B3", "J-8", "J-OBX", "J-DX7", "J-BEAT"];
export const groupOf = (p) => GROUPS[p >> 6] || {};
const NAT_N = 24, natural = (k) => { const n = k % GS, i = groupOf(k).init; return i === undefined || n < i || n >= NAT_N ? k : k - n + (n === NAT_N - 1 ? i : n + 1); };   // (yei_store.h yei_nat_at: INIT goes to the 24th)
const b14 = (v) => [v & 127, (v >> 7) & 127], u14 = (r) => r.b() + r.b() * 128, bin = (t) => Uint8Array.from(atob(t), (c) => c.charCodeAt(0)), txt = (u) => btoa(String.fromCharCode(...u));
const slow = { timeout: 3000, retries: 1 };
const RC = ["ok", "arguments", "flash", "full", "stop"];
const fail = (rc) => new DeviceError(rc === 3 ? "yeFull" : rc === 4 ? "yeBusy" : "write", RC[rc] || "rc " + rc);

// a record as YEI_GET gives it (after preset and used): engine, name, values, 16 x (note, flags), kind [, 16 x hi], category
export function parseRec(a, np = NP) {
  const r = new Reader(a), o = { engine: r.b(), name: r.s(), p: Array.from({ length: np }, () => r.v()), note: [], flags: [] };
  for (let i = 0; i < 16; i++) { o.note.push(r.b()); o.flags.push(r.b()); }
  o.tail = a.slice(r.i); o.cat = o.tail.length ? o.tail[o.tail.length - 1] : 0; return o;
}
export const recBytes = (o) => [o.engine, ...Array.from(String(o.name).replace(/[^\x20-\x7e]/g, "").slice(0, 12), (c) => c.charCodeAt(0)), 0, ...o.p.flatMap(v14enc), ...Array.from({ length: 16 }, (_, i) => [o.note[i] | 0, o.flags[i] | 0]).flat(), ...(o.tail && o.tail.length ? o.tail : [0, o.cat | 0])];

export class YeUnit {
  constructor(dev) { this.dev = dev; this.rq = dev.rq; this.edited = new Map(); this.cur = null; }
  async ask(cmd, args = [], opt = { timeout: 1000, retries: 1 }) { return this.rq([cmd, args], opt); }
  async open() {
    this.fw = parse[C.INFO](await this.ask(C.INFO)); const r = new Reader(await this.ask(C.YINFO));
    this.info = { format: r.b(), presets: u14(r), space: u14(r), capacity: u14(r), edited: u14(r), custom: !!r.b() };
    this.t = (await this.ask(C.TRACK))[0]; this.can = this.fw.pcount === NP;   // (another number of values: another firmware's record; its list, order and backup only)
    this.names = GROUPS.map(() => []);
    for (const [g, G] of GROUPS.entries()) {
      if (!G.engine) continue; const e = this.engineOf(g); if (e < 0) continue;
      if (G.engine === "J-106") { this.names[g] = J106.slice(G.first, G.first + GS); continue; }
      const q = new Reader(await this.ask(C.NAMES, [e])); q.b(); const n = q.b(), l = []; while (l.length < n && q.more) l.push(q.s()); this.names[g] = l.slice(G.first, G.first + GS);
    }
    await this.readEdited(); await this.readOrder(); return this;
  }
  engineOf(g) { const e = this.fw.engines, G = GROUPS[g]; return Math.max(e.indexOf(G.engine), e.indexOf(G.synth)); }
  exists(p) { return p >= 0 && p % GS < (this.names[p >> 6] || []).length; }
  factory(p) { return (this.names[p >> 6] || [])[p % GS] || ""; }
  nameOf(p) { const e = this.edited.get(p); return e ? e.name || this.factory(p) : this.factory(p); }
  natural() { const l = []; for (let k = 0; k < GROUPS.length * GS; k++) { const p = natural(k); if (this.exists(p)) l.push(p); } return l; }
  numOf(p) { if (!this._num) { this._num = new Map(); const n = {}; for (const q of this.natural()) { const s = groupOf(q).synth; this._num.set(q, n[s] = (n[s] || 0) + 1); } } return this._num.get(p); }
  list(synth) { return this.order.filter((p) => groupOf(p).synth === synth); }
  // a preset can be opened: its values reach us (up to format 1 PRESET takes a number under 128: not J-106's last 128) and it is one of the ten
  opens(p) { const G = groupOf(p); return this.can && !!Y.SYNTHS[G.synth] && (this.info.format >= 2 || G.first + p % GS < 128); }

  async readEdited() {
    this.edited.clear(); let total = 1;
    for (let s = 0; s < total;) { const r = new Reader(await this.ask(C.LIST, [...b14(s), 32])); u14(r); const n = r.b(); total = u14(r); for (let i = 0; i < n; i++) { const p = u14(r); this.edited.set(p, { engine: r.b(), name: r.s() }); } if (!n) break; s += n; }
  }
  async readOrder() {
    const l = []; let total = 1, custom = false;
    for (let s = 0; s < total;) { const r = new Reader(await this.ask(C.ORDER_GET, [...b14(s), 64])); u14(r); const n = r.b(); total = u14(r); custom = !!r.b(); for (let i = 0; i < n; i++) l.push(u14(r)); if (!n) break; s += n; }
    this.custom = custom; this.rawOrder = l; const nat = this.natural(), seen = new Set(); this.order = custom ? l.filter((p) => this.exists(p) && !seen.has(p) && seen.add(p)) : []; for (const p of nat) if (!seen.has(p)) this.order.push(p);
    return this.order;
  }
  async writeOrder(list) {                                 // (chunks of 96, in use with the last; [] = the factory's)
    const n = Math.max(1, Math.ceil(list.length / 96));
    for (let c = 0; c < n; c++) { const q = list.slice(c * 96, c * 96 + 96), a = await this.ask(C.ORDER_SET, [...b14(list.length), c, q.length, ...q.flatMap(b14)], slow); if (a[0]) throw fail(a[0]); if (c === n - 1 && !a[2]) throw fail(2); }
    await this.readOrder();
  }

  // ---- one preset: on the unit's track, as < and > load it
  async dump() { const r = new Reader(await this.ask(C.DUMP, [this.t])); r.b(); const engine = r.b(); r.b(); const p = []; while (r.more) p.push(r.v()); return { engine, p }; }
  async put1(i, v) {                                       // (a value asked again within 250 ms may be taken for an echo: read back, and sent once more)
    for (let k = 0; ; k++) {
      let a; try { a = await this.ask(C.PARAM, [this.t, i, ...v14enc(v)], { timeout: 500, retries: 0 }); } catch (e) { if (k > 2 || !/no answer/.test(e.message || "")) throw e; a = await this.ask(C.PARAM, [this.t, i]); }
      const got = v14dec(a[2], a[3]); if (got === v || k > 2) return got; await new Promise((r) => setTimeout(r, 260));
    }
  }
  async raw(p) { const a = await this.ask(C.GET, b14(p)); return { used: !!a[2], ...(a[2] ? parseRec(a.slice(3), this.fw.pcount) : {}), bytes: a.slice(3) }; }
  // -> {at, engine, name, p: the YE's values, note, flags, tail, cat, voice}: it sounds on the unit from now on
  async read(p) {
    if (!this.opens(p)) throw new DeviceError("yeNoOpen", String(p));
    const G = groupOf(p), e = this.engineOf(p >> 6), r = this.edited.has(p) ? await this.raw(p) : null, mine = r && r.used ? r : null; this.t = (await this.ask(C.TRACK))[0]; this.cur = null;
    if (this.info.format >= 2) { const a = await this.ask(C.LOAD, b14(p), slow); if (a[2]) throw fail(a[2]); }
    else {
      await this.ask(C.PRESET, [e, G.first + p % GS], slow); if (G.dry) for (const i of DRY) await this.put1(i, 0);
      if (mine) { const now = await this.dump(); for (let i = 0; i < NP; i++) if (now.p[i] !== mine.p[i]) await this.put1(i, mine.p[i]); }
    }
    const now = await this.dump(), o = { at: p, engine: now.engine, name: this.nameOf(p), p: now.p, note: mine ? mine.note : [], flags: mine ? mine.flags : [], tail: mine ? mine.tail : null, cat: mine ? mine.cat : 0 };
    if (now.engine !== e) throw new DeviceError("yeNoOpen", String(p));
    if (G.synth === "J-DX7") { if (now.p[E7] >= OWN_VOICE && this.info.format < 2) throw new DeviceError("yeVoice", ""); const a = await this.ask(C.FM6_GET, now.p[E7] < OWN_VOICE ? [2, now.p[E7]] : [0, this.t]); if (a[2]) throw fail(2); o.voice = txt(Uint8Array.from(a.slice(3))); }
    this.sent = now.p.slice(); this.sentVoice = o.voice; return o;
  }
  // the player's version of preset p: o as read() gives it
  async write(p, o) {
    if (o.voice && o.p[E7] >= OWN_VOICE) {                 // (a voice that is none of the unit's: only what sounds can be saved with it)
      if (this.info.format < 2) throw new DeviceError("yeVoiceSave", ""); await this.play(o);
      const a = await this.ask(C.STORE, [...b14(p), ...Array.from(o.name.slice(0, 12), (c) => c.charCodeAt(0)), 0], slow); if (a[2]) throw fail(a[2]);
    } else { const a = await this.ask(C.PUT, [...b14(p), ...recBytes(o)], slow); if (a[2]) throw fail(a[2]); }
    const b = await this.raw(p); if (!b.used || b.engine !== o.engine || b.p.some((v, i) => v !== o.p[i])) throw new DeviceError("yeCheck", b.used ? b.p.map((v, i) => (v !== o.p[i] ? `${Y.YE_NAMES[i]} ${o.p[i]}>${b.p[i]}` : "")).filter(Boolean).join(" ") : "");
    await this.readEdited(); return b;
  }
  async reset(p) { const a = await this.ask(C.RESET, b14(p), slow); if (a[2]) throw fail(a[2]); await this.readEdited(); }
  async resetAll() { const a = await this.ask(C.RESET_ALL, [], { timeout: 6000, retries: 0 }); if (a[0]) throw fail(a[0]); await this.readEdited(); }
  // what differs from what the track has goes to it
  async play(o) {
    if (o.voice && o.voice !== this.sentVoice) { const k = o.p[E7]; if (k >= OWN_VOICE) { const a = await this.ask(C.FM6_PUT, [0, this.t, ...bin(o.voice)], slow); if (a[2]) throw fail(2); this.sent = (await this.dump()).p; } this.sentVoice = o.voice; }
    for (let i = 0; i < NP; i++) if (o.p[i] !== this.sent[i] && !(i === E7 && o.p[i] >= OWN_VOICE)) { this.sent[i] = await this.put1(i, o.p[i]); if (i === E7) this.sent = (await this.dump()).p; }
  }
  // the unit's 64 voices, to know one of them by its bytes
  async voiceNo(v) { if (!this.voices) { this.voices = []; for (let k = 0; k < 64; k++) { const a = await this.ask(C.FM6_GET, [2, k]); this.voices.push(a[2] ? "" : txt(Uint8Array.from(a.slice(3)))); } } const k = this.voices.indexOf(v); return k < 0 ? OWN_VOICE : k; }

  // ---- a backup: the player's versions and the order (the format of the YE's own editor, /yei/editor/)
  async backup(progress = () => {}) {
    await this.readEdited(); const edited = []; let i = 0;
    for (const [p, e] of this.edited) { const r = await this.raw(p); if (r.used) edited.push({ preset: p, label: `${groupOf(p).synth || "?"} ${this.numOf(p) ?? p}`, engine: r.engine, name: r.name, rec: r.bytes.map((v) => v.toString(16).padStart(2, "0")).join("") }); progress(++i / this.edited.size); }
    await this.readOrder();
    return { format: "livenperf-yei-backup", version: 1, created: new Date().toISOString(), firmware: this.fw.version, presets: this.info.presets, pcount: this.fw.pcount, customOrder: this.custom, order: this.custom ? this.rawOrder : [], edited };
  }
  parseBackup(d) {
    if (!d || d.format !== "livenperf-yei-backup" || !Array.isArray(d.edited) || !Array.isArray(d.order)) throw new DeviceError("badFile", "");
    if (d.pcount && d.pcount !== this.fw.pcount) throw new DeviceError("yeOther", `${d.pcount} / ${this.fw.pcount}`);
    const recs = d.edited.map((e) => { const b = typeof e.rec === "string" && /^([0-9a-f]{2})+$/i.test(e.rec) ? e.rec.match(/../g).map((x) => parseInt(x, 16)) : null; if (!b || b.some((v) => v > 127) || !Number.isInteger(e.preset) || e.preset < 0 || e.preset >= this.info.space) throw new DeviceError("badFile", String(e.preset)); return { preset: e.preset, name: e.name, bytes: b }; });
    if (d.order.some((p) => !Number.isInteger(p) || p < 0 || p >= this.info.space) || new Set(d.order).size !== d.order.length) throw new DeviceError("badFile", "order");
    return { recs, order: d.customOrder ? d.order : [] };
  }
  // -> {ok, failed: [names]}. all: what the unit has and the file has not goes back to the factory's
  async restore(d, all = false, progress = () => {}) {
    const { recs, order } = this.parseBackup(d), keep = new Set(recs.map((r) => r.preset)), drop = all ? [...this.edited.keys()].filter((p) => !keep.has(p)) : [], failed = []; let ok = 0, n = 0;
    for (const p of drop) { const a = await this.ask(C.RESET, b14(p), slow); if (a[2]) failed.push(this.factory(p)); progress(++n / (drop.length + recs.length + 1)); }
    for (const r of recs) { const a = await this.ask(C.PUT, [...b14(r.preset), ...r.bytes], slow); a[2] ? failed.push(r.name) : ok++; progress(++n / (drop.length + recs.length + 1)); }
    if (all || order.length) await this.writeOrder(order);
    await this.readEdited(); return { ok, failed };
  }
}

// ---- one open sound, with the methods the sound editor (app.js) uses of a SoundEditor: its values are LIVEnPERF's 96, each change goes to
// the YE as what it changes in the record
export class YeSound {
  constructor(unit, look, info) { this.u = unit; this.look = look; this.info = info; this.t = unit.t; this.names = new Map(); }
  static async make(unit, demo) {                          // demo: a simulated 2.7 (js/mock.js): it says what each value is called and its range
    const info = parse[C.INFO](await demo.rq([C.INFO, []])), look = new SoundEditor(demo.rq, info); look.t = 0; look.kind = 1; const ten = info.engines.map((n) => (Y.SYNTHS[n] ? n : "-"));
    return new YeSound(unit, look, { ...info, engines: ten, board: 0 });   // (board 0: the pads' pressure is not in the YE's record)
  }
  // preset p -> d, the sound as the page has it
  async openPreset(p) { this.r = await this.u.read(p); return this.shown(this.r); }
  shown(r) { this.r = r; const f = Y.fileFromYe(r); this.f = f; this.s = Y.SYNTHS[f.engine]; const d = { kind: 1, engine: this.info.engines.indexOf(f.engine), preset: 0, user: 0, name: r.name, p: [...f.p, ...f.x], np: 72, anyPre: true }; if (f.attach) d.attach = f.attach; this.notes = f.notes; return d; }
  // d as the YE's record: what was not touched is as it was read
  async record(d) {
    const g = { ...this.f, name: d.name, p: d.p.slice(0, 72), x: d.p.slice(72), attach: d.attach }, q = Y.yeOfFile(g), o = { ...this.r, name: d.name, p: q.p };
    if (this.s.voice) { o.voice = q.voice || this.r.voice; o.p[E7] = o.voice === this.r.voice ? this.r.p[E7] : await this.u.voiceNo(o.voice); }
    return o;
  }
  ids() { return Y.idsOf(this.s); }
  async presetNames(e) { const g = GROUPS.findIndex((G) => G.synth === this.info.engines[e]); return { list: this.u.names[g] || [], titles: ["", ""] }; }
  async describe(e, ids, fresh) { await this.look.put({ engine: e, preset: 0, p: this.d ? this.d.p : new Array(96).fill(0) }); const all = await this.look.describe(e, ids, fresh), ok = new Set(this.ids()); for (const id of ids) if (!ok.has(id)) all[id] = null; return all; }
  async set(d, id, v) {
    d.p[id] = v; this.d = d;
    if (this.s.voice && id === 71) { const b = v < 8 || (v >= 35 && v < 43) ? FM6.pack(FM6.factory(v)) : null; if (b) { delete d.attach; d.p[85] = d.p[86] = 0; d.p[64] = (b[110] & 31) + 1; d.p[65] = b[111] & 7; } }   // (another voice brings its ALGORITHM and FEEDBACK, as on a unit)
    await this.u.play(await this.record(d)); return d.p[id];
  }
  async load(d) { this.d = d; await this.u.play(await this.record(d)); return { engine: d.engine, preset: 0, p: d.p.slice() }; }
  async dump() { return { engine: this.d ? this.d.engine : -1, preset: 0, p: this.d ? this.d.p.slice() : [] }; }
  async preset() { throw new DeviceError("yeNoOpen", ""); }
  async close() {}
}
