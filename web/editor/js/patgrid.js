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
