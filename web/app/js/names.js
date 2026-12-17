// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF Companion: the names of a 2.0 song's sounds. A v5 song keeps no names: each place is a reference, to a
// USER sound (named in the USER banks, which the automatic backup already holds) or to a factory preset (named by the
// unit: NAMES, one engine at a time, asked only while the FM-1 is quiet). A name the app can't know yet: "ENGINE #n".
import { userLayout, decodeUsers } from "#core/soundfile.js";
import { CMD, Reader } from "#core/proto.js";

export class Names {
  constructor() { this.fac = new Map(); this.users = []; this.info = null; }
  // a snapshot's objects (Map id -> bytes): its USER banks
  setUsers(objs) {
    if (!objs) return;
    const items = [...objs].map(([id, b]) => ({ id, len: b.length }));
    const lay = userLayout(items, true);
    try { this.users = decodeUsers(lay, lay.ids.map((id) => objs.get(id) || new Uint8Array(0))); } catch { this.users = []; }
  }
  // the presets' names of the engines these songs use (each engine once per connection); rq = the connection's
  async fetch(rq, info, songs, stillQuiet = async () => true) {
    this.info = info;
    if (!info || !info.engines) return false;
    const need = new Set();
    for (const s of songs) if (s && s.used && s.v5) for (const x of s.v5.pl) if (x && x.on && !x.user && info.engines[x.e] && info.engines[x.e] !== "-" && !this.fac.has(x.e)) need.add(x.e);
    let got = false;
    for (const e of need) {
      if (!(await stillQuiet())) break;
      try {
        const r = new Reader(await rq([CMD.NAMES, [e]], { timeout: 800, retries: 1 }));
        r.b(); const n = r.b(), list = [];
        for (let i = 0; i < n; i++) list.push(r.s());
        this.fac.set(e, list); got = true;
      } catch { this.fac.set(e, null); }                  // (a firmware without NAMES: the number stays)
    }
    return got;
  }
  forget() { this.fac.clear(); this.info = null; }        // (another unit, another firmware: asked again)
  // a place of a v5 song -> its name, "" when empty
  place(sg, p) {
    const x = sg && sg.v5 && sg.v5.pl && sg.v5.pl[p];
    if (!x || !x.on) return "";
    if (x.user) { const u = this.users[x.user - 1]; return (u && u.name && u.name.trim()) || "U" + String(x.user).padStart(2, "0"); }
    const l = this.fac.get(x.e), nm = l && l[x.p] && l[x.p].trim();
    if (nm) return nm;
    const eng = this.info && this.info.engines && this.info.engines[x.e];
    return eng && eng !== "-" ? `${eng.trim()} #${x.p + 1}` : "";
  }
}
