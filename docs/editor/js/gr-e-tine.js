// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// TINE's own pictures (eng_tine.c): an electric piano is a struck tine (or reed) read by a pickup, through a tone control
// and the amp's tremolo. So four pictures, as a player tunes one: the STRIKE (the wave at the hammer and after the bell
// has gone: MODE, BELL, BARK), the BELL against the body over time (BELL's level, DEC's decay), the PICKUP (the tine's
// swing on the pickup's curve, off-centre by PICK, driven by BARK and the velocity, and the harmonics TONE lets out) and
// the TREMOLO on the note (TREM, RATE). No filter: tine_render reads neither m.cutoff nor m.shape, so no ENV ghost.
// The common ENV (the body's decay) and LFO (vibrato, amp) stay: they sound.
import { P, FS, clamp, timeMs, noteHz, NOTE16_C4, fmtHz } from "./gr-core.js?v=b84b3aa6";

const TAU = 2 * Math.PI, F0 = noteHz(NOTE16_C4), PER = FS / F0;            // C4, the pictures' note
const sc = (x) => Math.tanh(clamp(x, -2, 2));                              // dsp.c softclip (TANH_Q15, 2 at most)
const msTxt = (x) => (x < 1000 ? Math.round(x) + " MS" : Math.round(x / 100) / 10 + " S");
const pct = (v) => Math.round((v * 100) / 127) + "%";

// ---- the engine's numbers, as tine_render reads them ---------------------------------------------------------------
const reed = (e) => e[0] & 1;
const ratio = (e) => (reed(e) ? 3 : 7.25);                                 // the partial: 7.25 x (tine), 3 x (reed)
const bellLv = (e) => (e[1] * 200) / 32768;                                // against the tine's 0.5
const drive = (e, vel) => (4096 + ((e[2] * vel * 3) >> 1)) / 4096;         // Q12: 1 .. ~6 at full velocity
const offset = (e) => (reed(e) ? 0 : (e[7] * 90) / 32768);                 // the reed's pickup is symmetric
const toneK = (e) => (4000 + e[6] * 225) / 32768;                          // the one-pole's coefficient
const toneHz = (e) => (-Math.log(1 - toneK(e)) * FS) / TAU;
const decK = (e) => (32767 - Math.trunc(23800 / (20 + Math.trunc((e[3] * 46) / 10)))) / 32768;   // a block (32 samples)
const tauMs = (e) => (-32 / Math.log(decK(e)) / FS) * 1000;               // the partial's time constant
const tremD = (e) => (e[4] * 129) / 32768;                                 // 0 .. 0.5: the dip at the trough
const tremHz = (e) => 1 + (e[5] * 9) / 127;                                // RATE: 1 .. 10 Hz

// tine_render from the strike at a velocity: the tine, the partial's decay a block, the pickup, the DC out, TONE
function tineRun(e, vel, fromS, cycles = 2, n = 240) {
  const br = ratio(e), bl = bellLv(e), g = drive(e, vel), off = offset(e), o0 = sc(off * g), tk = toneK(e), dk = decK(e);
  const start = Math.round(fromS * FS), len = Math.round(PER * cycles), out = new Float32Array(len + 1);
  let hp = 0, lp = 0, ep = 1;
  for (let i = 0; i <= start + len; i++) {
    if (i && !(i & 31)) ep *= dk;
    const x = 0.5 * Math.sin((TAU * i) / PER) + bl * ep * Math.sin((TAU * br * i) / PER);
    let y = sc((x + off) * g) - o0;
    hp += (y - hp) / 512; y -= hp;
    lp += (y - lp) * tk;
    if (i >= start) out[i - start] = lp;
  }
  const r = new Float32Array(n + 1);                                       // (to n + 1 points)
  for (let i = 0; i <= n; i++) { const u = (i / n) * len, j = Math.min(len - 1, Math.floor(u)), k = u - j; r[i] = out[j] * (1 - k) + out[j + 1] * k; }
  return r;
}
// the tone held (the partial gone): its harmonics through the pickup and TONE, in dB to the fundamental
function harmonics(e, vel, n = 8) {
  const g = drive(e, vel), off = offset(e), tk = toneK(e), N = 256;
  const y = Array.from({ length: N }, (_, i) => sc((0.5 * Math.sin((TAU * i) / N) + off) * g));
  const mag = [];
  for (let h = 1; h <= n; h++) {
    let re = 0, im = 0;
    for (let i = 0; i < N; i++) { re += y[i] * Math.cos((TAU * h * i) / N); im += y[i] * Math.sin((TAU * h * i) / N); }
    const w = (TAU * h * F0) / FS, H = tk / Math.hypot(1 - (1 - tk) * Math.cos(w), (1 - tk) * Math.sin(w));
    mag.push(Math.hypot(re, im) * H);
  }
  return mag.map((x) => 20 * Math.log10(Math.max(x, 1e-9) / mag[0]));
}
// the body: the sound's ENV (voice.c env_tick: the attack linear, the decay exponential to SUS), held, at t seconds
function bodyAt(p, t) {
  const ta = timeMs(p[P.ATK] | 0) / 1000, td = timeMs(p[P.DEC] | 0) / 1000, sus = clamp((p[P.SUS] | 0) / 127, 0, 1);
  if (t < ta) return t / ta;
  return sus + (1 - sus) * Math.exp((-4.6 * (t - ta)) / td);
}
const pAt = (ctx) => (ctx && ctx.p && ctx.p.length > P.REL ? ctx.p : { [P.ATK]: 0, [P.DEC]: 112, [P.SUS]: 0, [P.REL]: 50 });
const line = (n, f, o = {}) => ({ pts: Array.from({ length: n + 1 }, (_, i) => [i / n, f(i / n)]), ...o });

const TINE = {
  pages: ["TINE", "AMP"],
  defaults: [0, 60, 40, 40, 0, 60, 90, 60],
  examples: [
    { name: "STAGE EP", e: [0, 60, 40, 40, 0, 60, 90, 60], p: { [P.ATK]: 0, [P.DEC]: 112, [P.SUS]: 0, [P.REL]: 50 } },
    { name: "SUITCASE", e: [0, 50, 30, 50, 60, 64, 76, 50], p: { [P.ATK]: 0, [P.DEC]: 112, [P.SUS]: 0, [P.REL]: 56 } },
    { name: "BARK EP", e: [0, 70, 110, 30, 0, 60, 110, 90], p: { [P.ATK]: 0, [P.DEC]: 108, [P.SUS]: 0, [P.REL]: 44 } },
    { name: "BELL EP", e: [0, 120, 20, 90, 20, 50, 100, 30], p: { [P.ATK]: 0, [P.DEC]: 114, [P.SUS]: 0, [P.REL]: 60 } },
    { name: "REED EP", e: [1, 40, 70, 25, 70, 70, 84, 0], p: { [P.ATK]: 0, [P.DEC]: 104, [P.SUS]: 0, [P.REL]: 40 } },
    { name: "DARK EP", e: [0, 30, 20, 60, 0, 60, 50, 40], p: { [P.ATK]: 0, [P.DEC]: 112, [P.SUS]: 0, [P.REL]: 56 } },
  ],
  graphs: [
    { id: "strike", title: "STRIKE", page: 1, h: 132, why: "the wave as the hammer hits (the bell's ripple, the bark's flattened tops) and, faint, 150 ms later once the bell has gone" },
    { id: "bell", title: "BELL", page: 1, h: 120, why: "how loud the metallic strike partial starts against the tine's body and how fast DEC lets it die" },
    { id: "pickup", title: "PICKUP", page: 2, h: 132, wide: true, why: "where the tine swings on the pickup's curve (PICK off-centre adds even harmonics, BARK and velocity push it into the bend) and the harmonics TONE lets through" },
    { id: "trem", title: "TREMOLO", page: 2, h: 120, why: "the amp's tremolo on a held note over one second: TREM its depth, RATE its speed" },
  ],
  ghost: false,
  draw: {
    // the wave at the strike, the partial in it; faint: 150 ms on (the partial decayed by DEC)
    strike(e, m) {
      const vel = (m && m.vel) || 100, a = tineRun(e, vel, 0.002), b = tineRun(e, vel, 0.15);
      let pk = 0.05; for (const y of [a, b]) for (const v of y) pk = Math.max(pk, Math.abs(v));
      const k = 0.44 / pk, pts = (y) => Array.from(y, (v, i) => [i / (y.length - 1), clamp(0.5 + v * k, 0, 1)]);
      return { lines: [{ pts: pts(b), ghost: true }, { pts: pts(a), fill: "mid" }],
        label: `${reed(e) ? "REED" : "TINE"}${e[2] ? " · BARK " + pct(e[2]) : ""}`, grid: { cols: 8, rows: 4 } };
    },
    // one second: the partial's level (BELL, its decay DEC) filled, the tine's body (the sound's ENV) faint; DEC marked
    bell(e, m, ctx) {
      const p = pAt(ctx), bl = bellLv(e), tau = tauMs(e) / 1000, S = 1, top = 0.8, n = 160;   // (BELL 127: 0.78, the tine 0.5)
      const lines = [line(n, (u) => (0.5 / top) * 0.86 * bodyAt(p, u * S), { ghost: true }),
        line(n, (u) => (bl / top) * 0.86 * Math.exp(-(u * S) / tau), { fill: "bottom" })];
      return { lines, marks: [Math.min(1, tau / S)], labels: [{ text: "BODY", x: 0.99, y: (0.5 / top) * 0.86 * bodyAt(p, S) + 0.04, align: "right", valign: "bottom" }],
        label: e[1] ? `×${ratio(e)} · ${msTxt(tau * 1000)}` : "NO BELL", grid: { cols: 10, rows: 2 } };
    },
    // left: the pickup's curve (out against the tine's place), the swing's ends and its rest as dots, faint a soft touch;
    // right: the held tone's harmonics 1..8 in dB to the first (0 .. -60), after TONE
    pickup(e, m) {
      const vel = (m && m.vel) || 100, off = offset(e), x1 = 0.38, n = 80;
      const curve = (v) => { const g = drive(e, v), o0 = sc(off * g); return (x) => sc((x + off) * g) - o0; };
      const c = curve(vel), cs = curve(40), sw = 0.5 + bellLv(e) * 0.5;     // the swing: the tine, part of the bell
      const X = (x) => ((x + 1) / 2) * x1, Y = (y) => clamp(0.5 + y * 0.44, 0, 1);
      const pl = (f, o) => ({ pts: Array.from({ length: n + 1 }, (_, i) => { const x = -1 + (2 * i) / n; return [X(x), Y(f(x))]; }), ...o });
      const lines = [pl(cs, { ghost: true }), pl((x) => x, { ghost: true }), pl(c, {})];
      const dots = [[X(-sw), Y(c(-sw))], [X(0), Y(0)], [X(sw), Y(c(sw))]];
      const hs = harmonics(e, vel), w = (1 - 0.46) / hs.length, bars = [], labels = [];
      hs.forEach((d, i) => {
        const b0 = 0.46 + i * w + w * 0.18, b1 = 0.46 + (i + 1) * w - w * 0.18, v = clamp(1 + d / 60, 0, 1);
        bars.push({ x0: b0, x1: b1, y0: 0.14, y1: 0.86, ghost: true }, { x0: b0, x1: b1, y0: 0.14, y1: 0.14 + v * 0.72 });
        labels.push({ text: String(i + 1), x: (b0 + b1) / 2, y: 0.02, align: "center", color: i & 1 ? "line" : undefined });
      });
      labels.push({ text: off ? "OFF" : "SYM", x: X(0) + 0.01, y: 0.06, valign: "bottom" });
      return { lines, dots, bars, labels, marks: [X(0)],
        label: `${reed(e) ? "REED" : "PICK " + pct(e[7])} · TONE ${fmtHz(toneHz(e))}`, grid: { cols: 0, rows: 4 } };
    },
    // one second of a held note: the body (the sound's ENV) times the tremolo, filled; faint without it
    trem(e, m, ctx) {
      const p = pAt(ctx), d = tremD(e), hz = tremHz(e), n = 200;
      const body = (u) => 0.08 + 0.84 * bodyAt(p, u);
      return { lines: [line(n, body, { ghost: true }), line(n, (u) => 0.08 + 0.84 * bodyAt(p, u) * (1 - d * (0.5 + 0.5 * Math.sin(TAU * hz * u))), { fill: "bottom" })],
        label: e[4] ? `${pct(e[4])} · ${Math.round(hz * 10) / 10} HZ` : `OFF · ${Math.round(hz * 10) / 10} HZ`, grid: { cols: 10, rows: 2 } };
    },
  },
};
export default TINE;
