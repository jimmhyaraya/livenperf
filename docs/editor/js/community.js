// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor: the community library of sounds (Jim 2026-12-11). A Supabase project reached straight from the page
// (REST: PostgREST at /rest/v1, GoTrue at /auth/v1); the rules are in community/schema.sql. Sign in with Google (the
// implicit flow: the tokens come back in the URL's #), kept in localStorage and refreshed. No library: fetch only.
export const NOTES_MAX = 300, PAGE = 40;
const STORE = "lnp-community-session";

export class Community {
  constructor({ url, key }, { fetch: f = globalThis.fetch.bind(globalThis), storage = globalThis.localStorage } = {}) {
    this.url = (url || "").replace(/\/$/, ""); this.key = key || ""; this.fetch = f; this.storage = storage;
    this.session = null; this.user = null; this.profile = null; this.admin = false;
    try { this.session = JSON.parse(storage && storage.getItem(STORE)) || null; } catch { this.session = null; }
  }
  get ready() { return !!(this.url && this.key); }
  get signedIn() { return !!(this.session && this.session.access_token); }
  save() { if (this.storage) { if (this.session) this.storage.setItem(STORE, JSON.stringify(this.session)); else this.storage.removeItem(STORE); } }
  // the address to send the person to; they come back to back (this page) with #access_token=...
  signInUrl(back) { return `${this.url}/auth/v1/authorize?provider=google&redirect_to=${encodeURIComponent(back)}`; }
  // after the redirect: takes the tokens from a location.hash; true when there were some (the caller clears the hash)
  takeHash(hash) {
    const q = new URLSearchParams((hash || "").replace(/^#/, ""));
    if (!q.get("access_token")) return false;
    this.session = { access_token: q.get("access_token"), refresh_token: q.get("refresh_token"),
      expires_at: Math.floor(Date.now() / 1000) + (+q.get("expires_in") || 3600) };
    this.save(); return true;
  }
  async signOut() {
    if (this.signedIn) { try { await this.call("/auth/v1/logout", { method: "POST" }); } catch {} }
    this.session = null; this.user = null; this.profile = null; this.admin = false; this.save();
  }
  async token() {
    if (!this.signedIn) return null;
    if (this.session.expires_at - 60 > Date.now() / 1000) return this.session.access_token;
    const r = await this.fetch(`${this.url}/auth/v1/token?grant_type=refresh_token`, { method: "POST",
      headers: { apikey: this.key, "Content-Type": "application/json" }, body: JSON.stringify({ refresh_token: this.session.refresh_token }) });
    if (!r.ok) { this.session = null; this.save(); return null; }
    const j = await r.json();
    this.session = { access_token: j.access_token, refresh_token: j.refresh_token, expires_at: Math.floor(Date.now() / 1000) + (j.expires_in || 3600) };
    this.save(); return this.session.access_token;
  }
  async call(path, { method = "GET", body, prefer, anon = false } = {}) {
    const tok = anon ? null : await this.token();
    const headers = { apikey: this.key };                     // (signed out: the key alone, as both the legacy anon key and
    if (tok) headers.Authorization = `Bearer ${tok}`;          // the newer publishable key want it)
    if (body !== undefined) headers["Content-Type"] = "application/json";
    if (prefer) headers.Prefer = prefer;
    const r = await this.fetch(this.url + path, { method, headers, body: body === undefined ? undefined : JSON.stringify(body) });
    const text = await r.text();
    let j = null; try { j = text ? JSON.parse(text) : null; } catch { j = text; }
    if (!r.ok) throw Object.assign(new Error((j && (j.message || j.msg || j.error_description)) || `HTTP ${r.status}`), { status: r.status, code: j && j.code });
    return j;
  }
  // who is signed in: {user, profile (null: no name yet), admin}
  async me() {
    if (!this.signedIn) return null;
    try { this.user = await this.call("/auth/v1/user"); } catch (e) { if (e.status === 401 || e.status === 403) { await this.signOut(); return null; } throw e; }
    const p = await this.call(`/rest/v1/profiles?id=eq.${this.user.id}&select=id,name`);
    this.profile = p[0] || null;
    this.admin = !!(await this.call("/rest/v1/rpc/is_admin", { method: "POST", body: {} }));
    return { user: this.user, profile: this.profile, admin: this.admin };
  }
  async setName(name) {
    const body = { id: this.user.id, name };
    const r = this.profile
      ? await this.call(`/rest/v1/profiles?id=eq.${this.user.id}`, { method: "PATCH", body: { name }, prefer: "return=representation" })
      : await this.call("/rest/v1/profiles", { method: "POST", body, prefer: "return=representation" });
    this.profile = r[0]; return this.profile;
  }
  // the list (no file data): newest first; q searches the sound's name, engine and notes
  // cat (0.21): the sound's kind (its file's sounds[0].cat: BASS..FX; "----": a sound shared without one)
  // not: an engine left out of it. count(o, engine): how many of that engine the same list would have
  count(o, engine) { return this.list({ ...o, engine, not: "", offset: 0, ids: true }).then((l) => l.length); }
  async list({ q = "", engine = "", not = "", cat = "", offset = 0, mine = false, hidden = false, ids = false } = {}) {
    const f = ids ? ["select=id", "limit=1000"] : ["select=id,name,engine,notes,board,firmware,created_at,owner,hidden,reports,profiles(name),cat:data->sounds->0->>cat,credit:data->sounds->0->>credit,license:data->sounds->0->>license", "order=created_at.desc", `offset=${offset}`, `limit=${PAGE}`];
    if (engine) f.push(Array.isArray(engine) ? `engine=in.(${engine.map((x) => encodeURIComponent(`"${x}"`)).join(",")})` : `engine=eq.${encodeURIComponent(engine)}`);   // (one, or any of a list)
    if (not && !engine) f.push(`engine=neq.${encodeURIComponent(not)}`);
    if (cat) f.push(cat === "----" ? "data->sounds->0->>cat=is.null" : `data->sounds->0->>cat=eq.${encodeURIComponent(cat)}`);
    if (mine && this.user) f.push(`owner=eq.${this.user.id}`);
    if (hidden) f.push("hidden=is.true");
    const w = q.trim().replace(/[,()*%"\\]/g, " ").trim();
    if (w) { const s = encodeURIComponent(`*${w}*`); f.push(`or=(name.ilike.${s},engine.ilike.${s},notes.ilike.${s})`); }
    return this.call(`/rest/v1/sounds?${f.join("&")}`);
  }
  async file(id) { const r = await this.call(`/rest/v1/sounds?id=eq.${id}&select=data`); return r[0] ? r[0].data : null; }
  async share({ name, engine, notes, board, firmware, data }) {
    const r = await this.call("/rest/v1/sounds", { method: "POST", prefer: "return=representation",
      body: { name, engine, notes: String(notes || "").slice(0, NOTES_MAX), board: board ? 1 : 0, firmware: firmware || "", data } });
    return r[0];
  }
  // (admin) a pack: many sounds in one request (rows as share takes them); the names this account has shared already, to
  // load a pack again without doubles
  shareMany(rows) {
    return this.call("/rest/v1/sounds", { method: "POST", prefer: "return=minimal",
      body: rows.map(({ name, engine, notes, board, firmware, data }) => ({ name, engine, notes: String(notes || "").slice(0, NOTES_MAX), board: board ? 1 : 0, firmware: firmware || "", data })) });
  }
  async mineKeys() {
    const out = new Set();
    for (let off = 0; ; off += 1000) {
      const l = await this.call(`/rest/v1/sounds?select=name,engine&owner=eq.${this.user.id}&offset=${off}&limit=1000`);
      for (const x of l) out.add(x.name + "|" + x.engine);
      if (l.length < 1000) return out;
    }
  }
  // (admin) this account's sounds whose credit contains `like` (a pack that replaces an older one): count, then delete
  // (sounds of the pack itself carry data.sounds[0].pack = its id and are kept, so loading it again deletes nothing)
  likeQ(like, pack) { return `owner=eq.${this.user.id}&data->sounds->0->>credit=like.*${encodeURIComponent(like)}*` +
    `&or=(data->sounds->0->>pack.is.null,data->sounds->0->>pack.neq.${encodeURIComponent(pack || "")})`; }
  mineLike(like, pack) { return this.call(`/rest/v1/sounds?select=id&${this.likeQ(like, pack)}&limit=5000`); }
  removeMineLike(like, pack) { return this.call(`/rest/v1/sounds?${this.likeQ(like, pack)}`, { method: "DELETE" }); }
  remove(id) { return this.call(`/rest/v1/sounds?id=eq.${id}`, { method: "DELETE" }); }
  report(id) { return this.call("/rest/v1/reports", { method: "POST", body: { sound: id, reporter: this.user.id } }); }
  setHidden(id, hidden) { return this.call(`/rest/v1/sounds?id=eq.${id}`, { method: "PATCH", body: hidden ? { hidden } : { hidden, reports: 0 } }); }
  ban(uid) { return this.call("/rest/v1/bans", { method: "POST", body: { id: uid } }); }
}
