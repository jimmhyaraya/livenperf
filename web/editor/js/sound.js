// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor: making and editing a song's sounds with the FM-1 (or the emulator) as the instrument. A song keeps
// each sound as the FM-1 stores it (format.js snd: kind, engine, preset, name, p[] = a track's P_COUNT values). While a
// sound is open, it plays on one of the FM-1's tracks: every change is sent there (TRACK_PARAM) and read back as the
// FM-1 took it, so the song gets exactly what the FM-1 would have stored. Closing puts back what that track had.
// Commands (web/EDITOR_PROTOCOL.md): INFO, TRACK 27, TRACK_DUMP 29, TRACK_PARAM 31, PRESET 8, DESC 5, NAMES 10,
// STATS 96 (LIVEnPERF, read only: index 31 SHOW, 34 playing).
import { OWN, hasOwn, is26u } from "./soundfile.js";
import { Reader, v14enc, v14dec, u35dec, DeviceError } from "./proto.js";

const C = { PRESET: 8, DESC: 5, NAMES: 10, TRACK: 27, TRACK_DUMP: 29, TRACK_PARAM: 31, FM6_PUT: 69, STATS: 96, TRACK_PUT: 101 };
export const DRUM_TRACK = 3;
const NO_PUT = new WeakSet();                              // (the units that did not answer TRACK_PUT: before 1.4)
// what a track keeps when a sound loads (ui.c param_kept): the key, the pattern, the chord, the track filter, STRUM,
// VLEAD, MUTE (not TRANS, 28: the sound's, a preset sets it; Jim 2026-12-13: a lead an octave off once saved). LEVEL and PAN are kept by a preset but a song's sound brings its own (lnp_parts.c lnp_sound_to)
const KEPT = new Set([25, 26, 27, 29, 30, 31, 32, 40, 49, 50, 51, 52]);
const MIX = [0, 39];
const range = (a, b) => Array.from({ length: b - a + 1 }, (_, i) => a + i);
// the panel's pages, by parameter id (P_* of core.h; 0.6: P_AT 63, P_E0 64, P_COUNT 72; before: P_E0 63, P_COUNT 71)
// at: the sound's AFTERTOUCH (P_AT, packed: the editor shows it as three fields), on the SMK-37 (its pads' pressure)
// own (2.6): the engine's own values (ids 72..95): EDIT 3 and 4, ENV 2 (its filter's), and the ones only the editor shows
export function groupsFor(kind, pe0 = 64, at = false, own = false) {
  const fx = [...range(33, 36), ...range(53, 57)];
  if (kind === 2) return [["gKit", [pe0]], ["gMix", MIX], ["gFx", fx]];
  return [["gEngine", range(pe0, pe0 + 7)], ...(own ? [["gMore", range(72, 79)], ["gFenv", range(80, 83)], ["gOwn", range(84, 95)]] : []), ["gEnv", range(1, 8)], ["gLfo", [...range(9, 16), ...range(59, 62)]],
    ["gArp", range(17, 24)], ["gVoice", [28, 37, 38, 41, 42, 43, 44, 58]], ["gSlicer", range(45, 48)], ["gFx", fx], ["gMix", MIX],
    ...(at && pe0 > 63 ? [["gAt", [63]]] : [])];
}
// the ids a sound carries to the FM-1 (and back)
export function soundIds(kind, np, pe0 = 64) {
  if (kind === 2) return [pe0, ...MIX, ...range(33, 36), ...range(53, 57)].filter((i) => i < np);
  return range(0, np - 1).filter((i) => !KEPT.has(i));
}
// the engine's own ids that are not values to set: J-DX7's OP and ON/OFF (a window on OFF, 84) and what it notes of its voice
export const ownHidden = (engine) => (engine === "J-DX7" ? [72, 73, 85, 86] : []);
// (2.6) a value as the unit describes it: "--", or none to choose from, is one its engine has no use for (not shown, its place on the page kept);
// one counted in % from the middle but stored from 0 (J-DX7's DEC SUS REL) reads 0 at 64 (params.c F_BIPCT)
export const asUnit = (q) => !q ? q : q.label.trim() === "--" ? { ...q, min: 0, max: 0, none: true } : q.fmt === 2 && !q.min && q.max === 127 ? { ...q, mid: 64 } : q;
export function parseDesc(a) {
  if (!a || a.length < 3) return null;
  const r = new Reader(a);
  const d = { scope: r.b(), id: r.b(), fmt: r.b(), min: r.v(), max: r.v(), def: r.v(), label: r.s(), unit: r.s(), names: [] };
  while (r.more) d.names.push(r.s());
  return d;
}
const parseDump = (a) => { const r = new Reader(a); const t = r.b(), engine = r.b(), preset = r.b(), p = []; while (r.more) p.push(r.v()); return { t, engine, preset, p }; };

export class SoundEditor {
  constructor(rq, info) { this.rq = rq; this.info = info; this.descs = new Map(); this.names = new Map(); this.t = null; }
  seq() { this._seq = ((this._seq | 0) + 1) & 127; return this._seq; }   // 3rd PRESET byte: a rotating sequence so the reply never equals the request (fw takes it for an echo otherwise)
  ask(cmd, args = [], timeout = 800) {
    if (cmd === C.PRESET || cmd === C.TRACK || cmd === C.TRACK_PUT || cmd === C.FM6_PUT) this._last = null;   // the track's values change under us: forget what was confirmed
    return this.rq([cmd, args], { timeout, retries: 1 }); }
  // {show, playing} or null (a firmware without STATS)
  async state() {
    try {
      const a = await this.ask(C.STATS, [], 1200), r = new Reader(a);
      if (r.b() !== 1) return null;
      const n = r.b(), v = [];
      for (let i = 0; i < n; i++) v.push(u35dec(r));
      return { show: !!v[31], playing: !!v[34] };
    } catch { return null; }
  }
  async presetNames(engine) {
    if (!this.names.has(engine)) {
      const r = new Reader(await this.ask(C.NAMES, [engine]));
      r.b(); const n = r.b(), list = [];
      for (let i = 0; i < n; i++) list.push(r.s());
      this.names.set(engine, { list, titles: r.more ? [r.s(), r.more ? r.s() : ""] : ["", ""] });
    }
    return this.names.get(engine);
  }
  // the description of each id of a sound, as the track (selected) shows it with its engine now
  // fresh: ask again for the engine's ids: an engine can rename or hide them by the value of another (ANALOG: WAVE SYNC
  // shows E1 as SYNC, SUB shows E2 as SUB), so after a change of an engine id the cache of its 8 is stale
  async describe(engineByte, ids, fresh = false) {
    const out = {};
    // (QW-26-1: the values of a SAMPLE the unit plays as another: asked with a set of the user's on the track, which it always leaves)
    const c = this.cur, lent = this.t != null && this.kind === 1 && is26u(this.info) && c && c.engine === engineByte && this.info.engines[engineByte] === "SAMPLE" && this.stoodIn(c, await this.dump(this.t));
    if (lent) { const p = c.p.slice(); p[this.info.pe0] = 127; await this.put({ ...c, p }); for (const id of ids) this.descs.delete(`${engineByte}:${id}`); }
    const keyOf = (id) => id >= this.info.pe0 || (is26u(this.info) && engineByte !== this.info.nengines) ? `${engineByte}:${id}` : engineByte === this.info.nengines ? `d:${id}` : `c:${id}`;
    if (fresh) for (const id of ids) if (id >= this.info.pe0) this.descs.delete(keyOf(id));
    const miss = [...new Set(ids)].filter((id) => !this.descs.has(keyOf(id))), n = this.rq.wide || 1;
    for (let i = 0; i < miss.length; i += n) await Promise.all(miss.slice(i, i + n).map(async (id) => { this.descs.set(keyOf(id), parseDesc(await this.ask(C.DESC, [0, id]))); }));
    for (const id of ids) {
      const key = keyOf(id);
      out[id] = is26u(this.info) ? asUnit(this.descs.get(key)) : this.descs.get(key);
    }
    if (lent) await this.put(c);
    return out;
  }
  async dump(t) { return parseDump(await this.ask(C.TRACK_DUMP, [t])); }
  async select(t) { const a = await this.ask(C.TRACK, [t]); return a[0]; }
  async param(id, v) {
    const k = this.t + ":" + id, last = this._last || (this._last = new Map());
    if (last.get(k) === v) return v;                  // the same value as the last confirmed one: the fw takes a repeat for an echo and stays silent
    let a;
    try { a = await this.ask(C.TRACK_PARAM, [this.t, id, ...v14enc(v)]); }
    catch (e) {
      if (!/no answer/.test(e && e.message || "")) throw e;
      a = await this.ask(C.TRACK_PARAM, [this.t, id]);     // no answer: read the value back with a GET (its reply never looks like an echo)
      // a value it had moments ago (a switch on and off, a knob back): taken for an echo and not set: sent again once that time (250 ms) is over
      if (a.length >= 4 && v14dec(a[2], a[3]) !== v) { await new Promise((r) => setTimeout(r, 260)); try { a = await this.ask(C.TRACK_PARAM, [this.t, id, ...v14enc(v)]); } catch (e2) { if (!/no answer/.test(e2 && e2.message || "")) throw e2; } }
    }
    const r = a.length >= 4 ? v14dec(a[2], a[3]) : v;
    if (id >= this.info.pe0 && is26u(this.info)) last.clear();   // (2.6: a value of the engine can move others: J-DX7's PATCH brings ALG and FB)
    last.set(k, r);
    return r;
  }
  // put sound d on track t (d's kind: 1 a synth sound on tracks 0..2, 2 drums on the drum track): remember the track
  // to put it back on close. -> the sound as the FM-1 took it ({engine, preset, p})
  // fresh: a new sound: it becomes d.engine's preset d.preset (a drum sound: d's kit, level and pan)
  async open(d, t, fresh = false) {
    await this.borrow(t, d.kind);
    return fresh && this.kind === 1 ? this.preset(d, d.engine, d.preset) : this.load(d);
  }
  // take track t (remember it as it is, select it): close() gives it back. Used by open and to audition a DX7 voice
  async borrow(t, kind = 1) {
    this._last = null; this.before = null;
    const st = await this.state();
    if (st && st.show) throw new DeviceError("soundShow", "SHOW");
    const q = await this.ask(C.TRACK, []);
    this.sel0 = q[0];
    this.t = t;
    this.kind = kind;
    this.before = await this.dump(t);
    await this.select(t);
    // (Jim 2026-12-13) a track the song's part leaves silent is MUTE (lnp_parts.c): heard here, it plays; close() puts it back
    if (kind === 1 && this.before.p[40]) await this.param(40, 0);
  }
  // a DX7 / FM6 voice (128-byte packed record) on the borrowed track: FM6 (factory F1) first, then the voice (FM6_PUT
  // to the track: it plays at once, until the track loads another sound)
  async audition(packed, fm6Engine, first) {
    if (first) await this.ask(C.PRESET, [fm6Engine, 0, this.seq()], 1500);
    const a = await this.ask(C.FM6_PUT, [0, this.t, ...packed], 1500);
    if (a[2]) throw new DeviceError("write", `FM6_PUT rc ${a[2]}`);
  }
  // (0.18) a catalog sound heard quickly: only the values that differ from what the track has now (base: its values
  // after the preset, or the last sound heard), not one request per parameter
  async hear(d, base, fresh) {
    if (await this.put(d)) return 0;                           // (1.4: the whole sound in one message)
    if (is26u(this.info)) throw new DeviceError("write", "TRACK_PUT");
    if (fresh || !base) { await this.ask(C.PRESET, [d.engine, d.preset, this.seq()], 1500); base = (await this.dump(this.t)).p; }
    let n = 0;
    for (const id of soundIds(1, d.np || this.info.pcount, this.info.pe0)) if (d.p[id] !== base[id]) { await this.param(id, d.p[id]); n++; }
    return n;
  }
  // (1.4, Core: TRACK_PUT, cmd 101) the borrowed track takes engine, preset and all P_COUNT values at once, in RAM; rc 1: a
  // drum track, an engine there is not, a short frame. A unit before 1.4 does not answer: then never asked again
  async put(d) {
    if (NO_PUT.has(this.rq) || this.t == null || this.kind !== 1) return false;
    const np = this.info.pcount, p = d.p.length >= np ? d.p : [...d.p, ...new Array(np - d.p.length).fill(0)];
    // (2.6) a sound with its engine's own values: all of them; one of before: a byte 1, the unit makes it its engine's as it is now
    const n = is26u(this.info) && hasOwn(p) ? OWN.ID0 + OWN.N : np, old = is26u(this.info) && n === np ? [1] : [];
    this._last = null;                                      // (QW-26-2: Undo puts all the values: none is what was confirmed before)
    const p26 = is26u(this.info);
    try {
      const a = await this.rq([C.TRACK_PUT, [this.t, d.engine, d.preset, ...p.slice(0, n).flatMap((v) => v14enc(v)), ...old]], p26 ? { timeout: 1000, retries: 2 } : { timeout: 600, retries: 0 });
      const rc = a.length >= 2 ? a[1] : a[0];
      if (rc) return false;
      return true;
    } catch { if (!p26) NO_PUT.add(this.rq); return false; }   // (QW-26-3: 2.6 always has it: a lost answer is only that)
  }
  // (QW-26-1) a SAMPLE whose set is not installed: the unit plays J-DX7's TINE EP in its place (lnp_parts.c lnp_smp_fb), and the track
  // answers as that. The sound stays what it is: nothing of the stand-in's is taken
  stoodIn(d, now) { this.subbed = this.kind === 1 && is26u(this.info) && this.info.engines[d.engine] === "SAMPLE" && now.engine !== d.engine; return this.subbed; }
  // another set of such a sound: the whole sound again, so the unit looks for it
  async setSample(d, id, v) { d.p[id] = v; if (!(await this.put(d))) throw new DeviceError("write", "TRACK_PUT"); return v; }
  async load(d) {
    const np = d.np || this.info.pcount;
    this.cur = d; this.subbed = false;
    // (2.6: in one message, all its values or a sound of before to be made the engine's; what the unit then has is the sound)
    if (this.kind === 1 && is26u(this.info)) {
      if (!(await this.put(d))) throw new DeviceError("write", "TRACK_PUT");
      const now = await this.dump(this.t);
      if (now.p[40]) now.p[40] = await this.param(40, 0);
      if (this.stoodIn(d, now)) return now;
      d.engine = now.engine; d.preset = now.preset; d.p = now.p.slice();
      return now;
    }
    if (this.kind === 1) await this.ask(C.PRESET, [d.engine, d.preset, this.seq()], 1500);
    for (const id of soundIds(this.kind, np, this.info.pe0)) d.p[id] = await this.param(id, d.p[id]);
    const now = await this.dump(this.t);
    if (this.kind === 1) { d.engine = now.engine; d.preset = now.preset; }
    return now;
  }
  // a factory preset (and its engine): the sound becomes it; its level and pan stay the song's
  async preset(d, engine, preset) {
    const keep = MIX.map((id) => d.p[id]);
    await this.ask(C.PRESET, [engine, preset, this.seq()], 1500);
    const now = await this.dump(this.t);
    this.cur = d; this.subbed = false;
    d.engine = now.engine; d.preset = now.preset;
    for (const id of soundIds(1, d.np || this.info.pcount, this.info.pe0)) d.p[id] = now.p[id];
    if (hasOwn(now.p)) d.p = [...d.p.slice(0, OWN.ID0), ...now.p.slice(OWN.ID0)];
    for (let k = 0; k < MIX.length; k++) d.p[MIX[k]] = await this.param(MIX[k], keep[k]);
    return now;
  }
  // a factory preset as it is, its own level and pan too -> what the track has
  async presetNow(engine, preset) {
    for (let i = 0, now; ; i++) { await this.ask(C.PRESET, [engine, preset, this.seq()], 1500); now = await this.dump(this.t); if (now.engine === engine || i >= 3) return now; }   // (a SAMPLE whose set is not there: the unit's own, QW-26-1)
  }
  async set(d, id, v) {
    if (this.kind === 1 && id >= this.info.pe0 && is26u(this.info) && this.info.engines[d.engine] === "SAMPLE" && (this.subbed || this.stoodIn(d, await this.dump(this.t)))) return this.setSample(d, id, v);
    d.p[id] = await this.param(id, v);
    return d.p[id];
  }
  // the track as it was before open, and the selection
  async close() {
    if (this.t == null) return;
    if (!this.before) { this.t = null; return; }       // (QW-31-S4: the dump that opens a sound failed: nothing was borrowed to give back)
    const t = this.t, b = this.before;
    this.t = null;
    try {
      await this.select(t);
      if (b.engine < this.info.nengines) await this.ask(C.PRESET, [b.engine, b.preset, this.seq()], 1500);
      this.t = t;
      if (hasOwn(b.p) && b.engine < this.info.nengines) { this.kind = 1; await this.put({ ...b, kind: 1 }); }
      else for (const id of soundIds(b.engine < this.info.nengines ? 1 : 2, b.p.length, this.info.pe0)) await this.param(id, b.p[id]);
      if (b.p[40] != null) await this.param(40, b.p[40]);    // (MUTE: a silent part's track stays silent; a TRACK_PUT may have set it)
      this.t = null;
      if (this.sel0 !== t) await this.select(this.sel0);
    } finally { this.t = null; }
  }
}
