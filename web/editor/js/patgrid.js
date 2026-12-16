// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF editor: the ARP PAT pattern as a grid of steps, and a preview of it in the browser.
// On the unit a pattern is up to 16 events over up to 64 steps of RATE (lnp_seq.c arp_pat_step):
//   0..127      a note, starting on its step (one step)
//   0x80 | k    a tie: the note before it goes on k more steps
//   0xC0 | k    a rest of k steps
// The grid: { len, lead, notes: [{ s, n, l }] } (s its first step, n the note, l its steps; one note at a time).
// lead: a tie at the very start (the last note held over the loop), kept as it came until a step there is edited.
export const MAX_EVENTS = 16, MAX_STEPS = 128;   // (the song keeps 16 events of a sound's own pattern, LNP_PAT16; ARP_PSTEPS 128)
const dur = (b) => (b < 0x80 ? 1 : b & 63 || 1);

export function decode(pat) {
  const g = { len: 0, lead: 0, notes: [] };
  let last = null;
  for (const b of pat || []) {
    if (b < 0x80) { last = { s: g.len, n: b, l: 1 }; g.notes.push(last); g.len += 1; }
    else if ((b & 0xC0) === 0x80) {
      if (last && last.s + last.l === g.len) last.l += dur(b);
      else if (!g.notes.length && g.len === g.lead) g.lead += dur(b);
      g.len += dur(b);
    } else { last = null; g.len += dur(b); }
  }
  return g;
}

// the events of a grid (more than 16 is possible: the caller refuses the edit)
export function encode(g) {
  const ev = [], runs = (base, k) => { while (k > 0) { const x = Math.min(k, 63); ev.push(base | x); k -= x; } };
  let t = 0;
  if (g.lead) { runs(0x80, g.lead); t = g.lead; }
  for (const x of [...g.notes].sort((a, b) => a.s - b.s)) {
    if (x.s < t) continue;
    runs(0xC0, x.s - t);
    ev.push(x.n & 127);
    runs(0x80, Math.min(x.l, g.len - x.s) - 1);
    t = x.s + Math.min(x.l, g.len - x.s);
  }
  runs(0xC0, g.len - t);
  return ev;
}

export const noteAt = (g, s) => g.notes.find((x) => s >= x.s && s < x.s + x.l) || null;

// put a note on step s for l steps: what was under it goes (a note it covers, or the end of one that runs into it)
export function place(g, s, n, l = 1) {
  l = Math.max(1, Math.min(l, g.len - s));
  if (s < g.lead) g.lead = 0;
  g.notes = g.notes.flatMap((x) => {
    if (x.s + x.l <= s || x.s >= s + l) return [x];       // apart
    if (x.s < s) return [{ ...x, l: s - x.s }];             // it ran into the new one: cut there
    return [];                                              // covered
  });
  g.notes.push({ s, n, l });
  g.notes.sort((a, b) => a.s - b.s);
  return g;
}
export function remove(g, s) { g.notes = g.notes.filter((x) => !(s >= x.s && s < x.s + x.l)); if (s < g.lead) g.lead = 0; return g; }
export function setLen(g, len) {
  g.len = Math.max(1, Math.min(MAX_STEPS, len));
  g.notes = g.notes.filter((x) => x.s < g.len).map((x) => ({ ...x, l: Math.min(x.l, g.len - x.s) }));
  g.lead = Math.min(g.lead, g.len);
  return g;
}
// the steps after the last note go (a recording's length: as long as what was played)
export function trim(g) { const e = g.notes.reduce((m, x) => Math.max(m, x.s + x.l), g.lead); return e ? setLen(g, e) : g; }
export const clone = (g) => ({ len: g.len, lead: g.lead, notes: g.notes.map((x) => ({ ...x })) });

// RATE's name (the unit's own, from DESC) → steps per beat
export function stepsPerBeat(name) {
  const m = { "1/4": 1, "1/8": 2, "1/16": 4, "1/32": 8, "8T": 3, "16T": 6, "4T": 1.5, "32T": 12 }[String(name || "").trim()];
  return m || 4;
}

// the pattern played in the browser (a plain synth: the notes and timing, not the sound): as the unit plays it,
// a note held over its ties, GATE of its last step, each pass OCT octaves up in turn
export class Preview {
  constructor() { this.ac = null; this.timer = null; this.onStep = null; }
  get playing() { return !!this.timer; }
  start(getPat, getOpts) {
    this.stop();
    const AC = globalThis.AudioContext || globalThis.webkitAudioContext;
    if (!AC) return false;
    this.ac = this.ac || new AC();
    this.ac.resume && this.ac.resume();
    let idx = 0, next = this.ac.currentTime + 0.06;
    const tick = () => {
      const o = getOpts(), g = decode(getPat()), tot = g.len, slen = 60 / Math.max(20, o.bpm || 120) / stepsPerBeat(o.rate);
      if (!tot) return;
      while (next < this.ac.currentTime + 0.12) {
        const s = idx % tot, pass = Math.floor(idx / tot), x = g.notes.find((y) => y.s === s);
        if (x) {
          const oct = 12 * (pass % Math.max(1, o.oct || 1)), len = slen * (x.l - 1) + slen * Math.max(4, o.gate == null ? 96 : o.gate) / 128;
          this.voice(Math.min(127, x.n + oct), next, len);
        }
        const at = next, step = s;
        setTimeout(() => { if (this.timer && this.onStep) this.onStep(step); }, Math.max(0, (at - this.ac.currentTime) * 1000));
        idx++; next += slen;
      }
    };
    tick();
    this.timer = setInterval(tick, 25);
    return true;
  }
  voice(n, t, len) {
    const ac = this.ac, f = 440 * Math.pow(2, (n - 69) / 12), o = ac.createOscillator(), lp = ac.createBiquadFilter(), v = ac.createGain();
    o.type = "sawtooth"; o.frequency.value = f;
    lp.type = "lowpass"; lp.frequency.value = Math.min(8000, f * 6); lp.Q.value = 1;
    v.gain.setValueAtTime(0, t); v.gain.linearRampToValueAtTime(0.18, t + 0.005);
    v.gain.setValueAtTime(0.18, t + Math.max(0.01, len - 0.01)); v.gain.linearRampToValueAtTime(0, t + len + 0.03);
    o.connect(lp); lp.connect(v); v.connect(ac.destination);
    o.start(t); o.stop(t + len + 0.05);
  }
  // one note now (the on-screen piano, a key played while recording)
  hit(n) {
    const AC = globalThis.AudioContext || globalThis.webkitAudioContext;
    if (!AC) return;
    this.ac = this.ac || new AC();
    this.ac.resume && this.ac.resume();
    this.voice(n, this.ac.currentTime + 0.01, 0.25);
  }
  stop() { if (this.timer) clearInterval(this.timer); this.timer = null; if (this.onStep) this.onStep(-1); }
}

// ------------------------------------------------------------- a MIDI file into a pattern (Jim 2026-12-13) ---
// parseMidi: a Standard MIDI File (format 0 or 1) → { ppq, tracks: [{ name, notes: [{ t, d, n }] }] } (only the tracks
// with notes; ticks). null: not a MIDI file or a timing this does not read (SMPTE)
export function parseMidi(buf) {
  const b = buf instanceof Uint8Array ? buf : new Uint8Array(buf);
  const u32 = (i) => ((b[i] << 24) | (b[i + 1] << 16) | (b[i + 2] << 8) | b[i + 3]) >>> 0, u16 = (i) => (b[i] << 8) | b[i + 1];
  const tag = (i) => String.fromCharCode(b[i], b[i + 1], b[i + 2], b[i + 3]);
  if (b.length < 14 || tag(0) !== "MThd") return null;
  const ntr = u16(10), div = u16(12);
  if (div & 0x8000 || !div) return null;
  let i = 8 + u32(4);
  const tracks = [];
  for (let k = 0; k < ntr && i + 8 <= b.length; k++) {
    if (tag(i) !== "MTrk") { i += 8 + u32(i + 4); k--; if (i >= b.length) break; continue; }
    const end = Math.min(b.length, i + 8 + u32(i + 4));
    let p = i + 8, t = 0, run = 0, name = "";
    const on = new Map(), notes = [];
    const vlq = () => { let v = 0, c; do { c = b[p++]; v = (v << 7) | (c & 127); } while (c & 128 && p < end); return v; };
    while (p < end) {
      t += vlq();
      let st = b[p];
      if (st & 0x80) p++; else st = run;
      if (st === 0xFF) { const ty = b[p++], l = vlq(); if (ty === 3 && !name) name = String.fromCharCode(...b.subarray(p, p + l)).trim(); p += l; continue; }
      if (st === 0xF0 || st === 0xF7) { p += vlq(); continue; }
      run = st;
      const hi = st & 0xF0, d1 = b[p++], d2 = hi === 0xC0 || hi === 0xD0 ? 0 : b[p++];
      if (hi === 0x90 && d2 > 0) { const key = (st & 15) * 128 + d1; if (on.has(key)) { const x = on.get(key); x.d = t - x.t; } const x = { t, d: 0, n: d1 }; on.set(key, x); notes.push(x); }
      else if (hi === 0x80 || hi === 0x90) { const key = (st & 15) * 128 + d1, x = on.get(key); if (x) { x.d = t - x.t; on.delete(key); } }
    }
    for (const x of on.values()) x.d = Math.max(1, t - x.t);
    if (notes.length) tracks.push({ name: name || "Track " + (k + 1), notes: notes.sort((a, z) => a.t - z.t) });
    i = end;
  }
  return { ppq: div, tracks };
}
// a track's notes on a grid of spb steps a beat (RATE): one note a step (the highest of a chord), from the bar of its
// first note (4/4), each as long as it is (at least a step, up to the next one); at most maxSteps and maxEv events:
// cut there. → { g, cut (steps dropped), steps }
// opt (2026-12-16, Jim: "a MIDI file has a lot of silence: take the part where the sound is"): from / to (ticks: only
// the notes that start in [from, to)), low (no note below it), maxLen (ticks: no note longer, a held drone), start
// "note" (the pattern starts on the first note kept, snapped to the grid: no lead-in), "bar" (its bar, as before) or a
// tick (the pattern starts there: the rest of a cut part, right after the pattern before it)
export function fromMidi(track, ppq, spb, maxSteps = MAX_STEPS, maxEv = 64, opt = {}) {
  const tick = ppq / spb, bar = ppq * 4;
  const keep = track.notes.filter((x) => (opt.from == null || x.t >= opt.from) && (opt.to == null || x.t < opt.to) &&
    (opt.low == null || x.n >= opt.low) && (!opt.maxLen || x.d <= opt.maxLen));
  if (!keep.length) return { g: { len: 1, lead: 0, notes: [] }, cut: false, steps: 0 };
  const t0 = typeof opt.start === "number" ? opt.start : opt.start === "note" ? keep[0].t : Math.floor(keep[0].t / bar) * bar;
  const by = new Map();
  for (const x of keep) {
    const s = Math.round((x.t - t0) / tick), l = Math.max(1, Math.round(x.d / tick));
    const o = by.get(s);
    if (!o || x.n > o.n) by.set(s, { s, n: x.n, l });
  }
  const notes = [...by.values()].sort((a, z) => a.s - z.s);
  notes.forEach((x, i) => { const nx = notes[i + 1]; if (nx && x.s + x.l > nx.s) x.l = nx.s - x.s; });
  const last = notes.reduce((m, x) => Math.max(m, x.s + x.l), 0);
  let g = { len: Math.min(maxSteps, Math.max(1, Math.ceil(last / spb) * spb)), lead: 0, notes: notes.filter((x) => x.s < maxSteps) };
  g = setLen(g, g.len);
  const full = Math.ceil(last / spb) * spb;
  while (g.notes.length && encode(g).length > maxEv) { const x = g.notes.pop(); setLen(g, Math.max(1, Math.ceil(x.s / spb) * spb)); }
  return { g, cut: full > g.len, steps: full, t0, end: t0 + g.len * tick };   // (end: the tick the pattern stops at)
}

// where the sound is (Jim 2026-12-16): the longest run of bars (4/4) with at least `dense` notes starting in each, a bar
// with fewer between two of them allowed. -> { from, to (ticks), fromBar, toBar (1-based, inclusive), notes, quiet (bars
// before it with any note) } or null
export function findSound(track, ppq, dense = 2) {
  const bar = ppq * 4, cnt = new Map();
  for (const x of track.notes) { const k = Math.floor(x.t / bar); cnt.set(k, (cnt.get(k) || 0) + 1); }
  let last = 0; for (const k of cnt.keys()) if (k > last) last = k;   // (QW-D4: no spread, a track of 150 000 notes)
  let best = null, run = null;
  for (let k = 0; k <= last + 1; k++) {
    const ok = (cnt.get(k) || 0) >= dense, gap = !ok && run && (cnt.get(k + 1) || 0) >= dense && k - run.b === 1;
    if (ok || gap) { if (!run) run = { a: k, b: k }; else run.b = k; continue; }
    if (run && (!best || run.b - run.a > best.b - best.a)) best = run;
    run = null;
  }
  if (!best) return null;
  const from = best.a * bar, to = (best.b + 1) * bar, notes = track.notes.filter((x) => x.t >= from && x.t < to).length;
  return { from, to, fromBar: best.a + 1, toBar: best.b + 1, notes, quiet: best.a };
}

// (2026-12-16, Jim: "two 4-bar phrases that repeat") how many notes of b are not a's (same step, same note) or are
// missing from it, over b's length: 0 = b repeats a; a few = a variation of it
export function differs(a, b) {
  const at = new Map(a.notes.map((x) => [x.s, x.n]));
  let d = 0;
  for (const x of b.notes) if (at.get(x.s) !== x.n) d++;
  const bs = new Set(b.notes.map((x) => x.s));
  for (const x of a.notes) if (x.s < b.len && !bs.has(x.s)) d++;
  return d;
}
