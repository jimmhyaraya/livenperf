// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF Companion: the FM-1's live state (web/app/STATE.txt v1): cmd 99 STATE (GET / WATCH / UNWATCH) and the
// pushes, cmd 100. Read only. A firmware without it does not answer: the app says so and shows the set as prepared.
export const STATE = 99, STATE_PUSH = 100, NONE = 127;

// the 21-byte layout -> an object (null if it is not one this app knows)
export function parseState(a) {
  if (!a || a.length < 21 || a[0] !== 1) return null;
  const f = a[1], opt = (v) => (v === NONE ? null : v);
  return {
    playing: !!(f & 1), show: !!(f & 2), countIn: !!(f & 4), latch: !!(f & 8), punch: !!(f & 16), drop: !!(f & 32), mute: !!(f & 64),
    setPos: opt(a[2]), setN: a[3], song: opt(a[4]), part: a[5] & 7, next: opt(a[6]), barsLeft: opt(a[7]),
    bar: a[8] | (a[9] << 7), six: a[10] & 15, bpm: a[11] | (a[12] << 7), track: a[13] & 3,
    filter: a[14], space: a[15], dust: a[16], punchFx: a[17], level: a[18], page: opt(a[19]), cue: opt(a[20]),
    ...(a.length >= 28 ? sounds2(a) : {}),
  };
}
// 2.0 (contrato-2.0-sonidos.txt, 5): bytes 21..27, the song's sounds. Absent (a 1.x firmware): no .sound at all
function sounds2(a) {
  const ring = [];
  for (let p = 0; p < 16; p++) if ((a[24 + Math.floor(p / 7)] >> (p % 7)) & 1) ring.push(p);
  return { sound: a[21] === NONE ? null : a[21] & 15, nSounds: a[22], drumsMuted: !!a[23], ringing: ring, layer: a[27] ? (a[27] - 1) & 15 : null };
}
export function encodeState(s) {          // (the demo and the tests)
  const n = (v) => (v == null ? NONE : v);
  return [1, (s.playing ? 1 : 0) | (s.show ? 2 : 0) | (s.countIn ? 4 : 0) | (s.latch ? 8 : 0) | (s.punch ? 16 : 0) | (s.drop ? 32 : 0) | (s.mute ? 64 : 0),
    n(s.setPos), s.setN || 0, n(s.song), s.part || 0, n(s.next), n(s.barsLeft), (s.bar || 0) & 127, ((s.bar || 0) >> 7) & 127, s.six || 0,
    (s.bpm || 120) & 127, ((s.bpm || 120) >> 7) & 127, s.track || 0, s.filter ?? 64, s.space ?? 0, s.dust ?? 0, s.punchFx ?? 0, s.level ?? 0, n(s.page), n(s.cue),
    ...(s.sound !== undefined ? [n(s.sound), s.nSounds || 0, s.drumsMuted ? 1 : 0, ...[0, 7, 14].map((b) => (s.ringing || []).reduce((m, p) => (p >= b && p < b + 7 ? m | (1 << (p - b)) : m), 0)), s.layer == null ? 0 : s.layer + 1] : [])];
}

// follows the FM-1 while connected: WATCH at the start (the heartbeat's STATS keep it alive), pushes as they come
export class LiveState {
  constructor(conn) {
    this.conn = conn; this.s = null; this.supported = null; this.h = new Set();
    conn.on("push", (f) => { if (f.cmd === STATE_PUSH) this.set(parseState(f.a)); });
    conn.on("ready", () => this.watch());
    conn.on("state", (st) => { if (st !== "ready") { this.s = null; this.emit(); } });
  }
  on(cb) { this.h.add(cb); return () => this.h.delete(cb); }
  emit() { for (const cb of this.h) try { cb(this.s); } catch (e) { console.error(e); } }
  set(s) { if (s) { this.s = s; this.supported = true; this.emit(); } }
  async watch() {
    try {
      const a = await this.conn.rq([STATE, [1]], { timeout: 800, retries: 1 });
      if (a[0] !== 1 || a[1] !== 0) throw new Error("rc");
      this.set(parseState(a.slice(2)));
    } catch { this.supported = false; this.emit(); }
  }
}

// STATE sub 3 SCREEN: the title of the screen the unit shows, as the manual's annex names it (package 5).
// null when the firmware does not have it (rc != 0, or an empty or no answer).
export async function readScreen(conn) {
  try {
    const a = await conn.rq([STATE, [3]], { timeout: 600, retries: 0 });
    if (!a || a[0] !== 3 || a[1] !== 0) return null;
    let s = "";
    for (let i = 2; i < a.length && a[i]; i++) s += String.fromCharCode(a[i]);
    return s.trim() || null;
  } catch { return null; }
}

