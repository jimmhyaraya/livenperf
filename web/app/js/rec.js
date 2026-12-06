// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF Companion, package 3 REHEARSAL: recording the unit's USB audio (the FM-1: stereo; the SMK-37: mono) with
// markers (the song and part from the live state, and the person's own), kept on the phone, shared as a file.
// Nothing here talks to the unit: 0 bytes of firmware. The audio is written to storage every second, so a take
// survives the app being closed in the middle (it is then "recovered", without its length).
//   kv: "take/<id>" meta {id, at, title, mime, dur, marks: [{t, label, auto}], fav, done}; "takec/<id>/<n>" chunks

export const AUDIO_PORT = /fm-?1|felucca|sloop|livenperf|smk|m-vave|sinco/i;
export const MIMES = ["audio/webm;codecs=opus", "audio/mp4;codecs=mp4a.40.2", "audio/mp4", "audio/webm"];
export const pickMime = (MR) => MIMES.find((m) => MR && MR.isTypeSupported && MR.isTypeSupported(m)) || "";
const pad = (n, w = 6) => String(n).padStart(w, "0");

export class Takes {
  constructor(kv) { this.kv = kv; }
  async list() {
    const ks = (await this.kv.keys("take/")).filter((k) => k.split("/").length === 2);
    const all = (await Promise.all(ks.map((k) => this.kv.get(k)))).filter(Boolean);
    return all.sort((a, b) => b.at - a.at);
  }
  get(id) { return this.kv.get("take/" + id); }
  async put(t) { await this.kv.put("take/" + t.id, t); return t; }
  async chunk(id, n, blob) { await this.kv.put(`takec/${id}/${pad(n)}`, blob); }
  async blob(id) {
    const t = await this.get(id), ks = await this.kv.keys(`takec/${id}/`);
    const parts = (await Promise.all(ks.map((k) => this.kv.get(k)))).filter(Boolean);
    return new Blob(parts, { type: (t && t.mime || "audio/webm").split(";")[0] });
  }
  async del(id) {
    for (const k of await this.kv.keys(`takec/${id}/`)) await this.kv.del(k);
    await this.kv.del("take/" + id);
  }
  async fav(id, on) { const t = await this.get(id); if (t) { t.fav = !!on; await this.put(t); } return t; }
  async rename(id, title) { const t = await this.get(id); if (t) { t.title = String(title).slice(0, 60); await this.put(t); } return t; }
  // a file name for sharing: "LIVEnPERF 2026-12-06 19-55 TITLE.webm"
  static fileName(t) {
    const d = new Date(t.at), p2 = (n) => String(n).padStart(2, "0");
    const ext = /mp4/.test(t.mime || "") ? "m4a" : "webm";
    const title = (t.title || "").replace(/[\\/:*?"<>|]+/g, " ").trim();
    return `LIVEnPERF ${d.getFullYear()}-${p2(d.getMonth() + 1)}-${p2(d.getDate())} ${p2(d.getHours())}-${p2(d.getMinutes())}${title ? " " + title : ""}.${ext}`;
  }
}

// one take being recorded. deps: {takes, stream, MR (MediaRecorder), now () => ms, mime}
export class Recorder {
  constructor({ takes, stream, MR = globalThis.MediaRecorder, now = () => performance.now(), mime }) {
    this.takes = takes; this.stream = stream; this.MR = MR; this.now = now;
    this.mime = mime ?? pickMime(MR); this.take = null; this.mr = null; this.t0 = 0; this.n = 0;
    this.chain = Promise.resolve(); this.onerror = null;
  }
  get on() { return !!this.mr; }
  get elapsed() { return this.mr ? this.now() - this.t0 : 0; }
  async start(title, at = Date.now()) {
    if (this.mr) return this.take;
    const id = at.toString(36);
    this.take = await this.takes.put({ id, at, title: title || "", mime: this.mime, dur: 0, marks: [], fav: false, done: false });
    const mr = new this.MR(this.stream, { ...(this.mime ? { mimeType: this.mime } : {}), audioBitsPerSecond: 192000 });
    this.take.mime = mr.mimeType || this.mime;
    mr.ondataavailable = (e) => {
      if (!e.data || !e.data.size) return;
      const n = this.n++, id2 = id;
      this.chain = this.chain.then(() => this.takes.chunk(id2, n, e.data)).catch((err) => this.onerror && this.onerror(err));
    };
    mr.onerror = (e) => this.onerror && this.onerror(e.error || e);
    this.mr = mr; this.n = 0; this.t0 = this.now();
    mr.start(1000);
    await this.takes.put(this.take);
    return this.take;
  }
  // a marker at the current time (auto: from the unit's song / part)
  mark(label, auto = false) {
    if (!this.mr) return null;
    const m = { t: Math.max(0, Math.round(this.elapsed)), label: String(label || "").slice(0, 40), auto: !!auto };
    const last = this.take.marks[this.take.marks.length - 1];
    if (auto && last && last.auto && last.label === m.label) return null;      // (the same place again: once)
    this.take.marks.push(m);
    this.chain = this.chain.then(() => this.takes.put(this.take));
    return m;
  }
  async stop() {
    if (!this.mr) return this.take;
    const mr = this.mr, dur = Math.round(this.elapsed);
    await new Promise((res) => { mr.onstop = () => res(); try { mr.stop(); } catch { res(); } });
    this.mr = null;
    await this.chain;
    Object.assign(this.take, { dur, done: true });
    await this.takes.put(this.take);
    const t = this.take; this.take = null;
    return t;
  }
}

export const fmtTime = (ms) => {
  const s = Math.floor((ms || 0) / 1000), h = Math.floor(s / 3600), m = Math.floor((s % 3600) / 60), r = s % 60;
  return (h ? h + ":" + String(m).padStart(2, "0") : m) + ":" + String(r).padStart(2, "0");
};
