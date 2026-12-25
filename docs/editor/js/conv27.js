// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Jimmhy Araya
// LIVEnPERF editor: the sounds of the engines 2.7 retired, as sounds of the ones it has. OPS4 (four-operator FM) as one of J-DX7: a
// six-operator voice and the sound's values. CHIP, and the TRIO in it, as one of ANALOG (at the end).
// GPL only: it follows eng_ops4.c, engines.c's envelope times and msfa's envelope (eng_fm6.c, fm6_core.c), GPL-3.0.
// The operators, their ratios and the tuning are the same in both. What is fitted is the envelopes: OPS4 has one INDEX for all its
// modulators, moved by MDEC and by the envelope (ENV > FLT, SHP); J-DX7 has an envelope of four rates and levels an operator.
// Its limits: FDBK with a low INDEX (a DX7 operator feeds back what it puts out, and no more), and an LFO moving a closed INDEX.
// Measured on the firmware (test/conv27.mjs), the Community's sounds one by one: the ones more than 8 dB away are marked (FAR).
import { FM6 } from "./fm6.js?v=6a4733f8";

const FS = 44100, BLK = 32, N = 4200;                              // (a block: 32 samples; 3 s of a held note)
const RATIO = [.5, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16];
const time = Array.from({ length: 128 }, (_, v) => 10000 ** (v / 127));
const EXP = time.map((m) => Math.max(1, Math.min(65535, Math.floor(65536 * (1 - Math.exp(-BLK / (m / 1000 / 4.6 * FS)))))) / 65536);
const LIN = time.map((m) => Math.max(1, Math.floor(BLK / (m * FS / 1000) * (1 << 24))) / (1 << 24));
// ---- msfa: levels in microsteps (256: 6 dB; 3840: an operator at its loudest, two turns)
const LOW = [0, 5, 9, 13, 17, 20, 23, 25, 27, 29, 31, 33, 35, 37, 39, 41, 42, 43, 45, 46];
const out = (l) => (l >= 20 ? 28 + l : LOW[Math.max(0, l)]);
const HOLD = [1764000, 1764000, 1411200, 1411200, 1190700, 1014300, 992250, 882000, 705600, 705600, 584325, 507150, 502740, 441000, 418950, 352800, 308700, 286650, 253575, 220500, 220500, 176400,
  145530, 145530, 125685, 110250, 110250, 88200, 88200, 74970, 61740, 61740, 55125, 48510, 44100, 37485, 31311, 30870, 27562, 27562, 22050, 18522, 17640, 15435, 14112, 13230, 11025, 9261, 9261, 7717,
  6615, 6615, 5512, 5512, 4410, 3969, 3969, 3439, 2866, 2690, 2249, 1984, 1896, 1808, 1411, 1367, 1234, 1146, 926, 837, 837, 705, 573, 573, 529, 441, 441];
const VEL = [0, 70, 86, 97, 106, 114, 121, 126, 132, 138, 142, 148, 152, 156, 160, 163, 166, 170, 173, 174, 178, 181, 184, 186, 189, 190, 194, 196, 198, 200, 202, 205, 206, 209, 211, 214, 216, 218, 220,
  222, 224, 225, 227, 229, 230, 232, 233, 235, 237, 238, 240, 241, 242, 243, 244, 246, 246, 248, 249, 250, 251, 252, 253, 254];
const velStep = (v, kvs) => ((kvs * (VEL[v >> 1] - 239) + 7) >> 3) * 16;
const rate = (r) => { const q = Math.min(63, (r * 41) >> 6); return (4 + (q & 3)) * 2 ** (7 + (q >> 2)) / 65536; };   // (microsteps a block)
const level = (l, ol) => Math.max(16, ((out(l) >> 1) << 6) + ol - 4256);
const near = (n, f) => { let b = 0, be = Infinity; for (let i = 0; i < n; i++) { const d = f(i); if (d < be) { be = d; b = i; } } return b; };
const rateFor = (perBlock) => near(100, (r) => Math.abs(Math.log2(rate(r) / Math.max(perBlock, 1e-6))));
const levelFor = (ms, ol) => { let b = 0, be = Infinity; for (let l = 0; l < 100; l++) { const d = Math.abs(level(l, out(ol) * 32) - Math.max(16, ms)); if (d <= be) { be = d; b = l; } } return b; };
const riseTime = (r, to) => { let l = 1716, n = 0; while (l < to && n < 9999) { l += Math.floor((4352 - l) / 256) * rate(r); n++; } return n; };
const steps = (turns) => (turns <= 0 ? 0 : Math.max(0, (Math.log2(turns) + 14) * 256));
const IDX = 63.5;                                                  // (INDEX 63.5: one turn)
// the blocks compared: close together at the start of the note, then every 60
const PTS = [...new Set([...Array.from({ length: 150 }, (_, i) => Math.round(N ** (i / 149)) - 1), ...Array.from({ length: N / 60 }, (_, i) => i * 60)])].filter((x) => x < N).sort((a, b) => a - b);
// a held key's envelope: rates R[0..2], levels L[0..2], output level ol (as out() * 32) -> o, at PTS
function envelope(R, L, ol, o) {
  let lv = 0, st = 0, inc = 0, to = 0, up = false, wait = 0, j = 0;
  const go = (i) => {
    st = i; if (i >= 3) return;
    to = level(L[i], ol); up = to > lv; wait = 0; inc = rate(R[i]);
    if (to === lv || (i === 0 && L[0] === 0)) { const r = Math.min(99, R[i]); wait = r < 77 ? HOLD[r] : 20 * (99 - r); if (r < 77 && i === 0 && L[0] === 0) wait = Math.floor(wait / 20); }
  };
  go(0);
  for (let n = 0; n < N; n++) {
    if (wait) { wait -= BLK; if (wait <= 0) { wait = 0; go(st + 1); } }
    if (st < 3 && !wait) {
      if (up) { if (lv < 1716) lv = 1716; lv += Math.floor((4352 - lv) / 256) * inc; if (lv >= to) { lv = to; go(st + 1); } }
      else { lv -= inc; if (lv <= to) { lv = to; go(st + 1); } }
    }
    if (n === PTS[j]) o[j++] = lv;
  }
  return o;
}
// ---- OPS4, a held note: its envelope 0..1, its INDEX 0..127
function envOf(p) {
  let e = 0, on = true; const a = LIN[p[1]], d = EXP[p[2]], s = p[3] * 256 / 32767, o = new Float64Array(N);
  for (let n = 0; n < N; n++) { if (on) { e += a; if (e >= 1) { e = 1; on = false; } } else e += (s - e) * d; o[n] = e; }
  return o;
}
function indexOf(p, vel, env, lift) {
  const k = EXP[p[69]], o = new Float64Array(N); let me = 1;
  for (let n = 0; n < N; n++) {
    me += (.25 - me) * k;
    o[n] = Math.max(0, Math.min(127, lift + p[68] * me - (p[68] & 3) / 4 + env[n] * (p[5] + p[7] + (vel > 110 ? 24 : 0)) + Math.trunc((vel - 96) / 4)));
  }
  return o;
}
// the rates and levels nearest to a curve t (microsteps by block): first by its peak, a point on its way and its end; then by steps from there
function direct(t, ol) {
  let tp = 0; for (let i = 0; i < N; i++) if (t[i] > t[tp] + .5) tp = i;
  const P = t[tp], F = t[N - 1], g = (x) => 2 ** (x / 256), a = g(F) + (g(P) - g(F)) * .3, b = g(F) + (g(P) - g(F)) * .04;
  let tm = tp; while (tm < N - 1 && g(t[tm]) > a) tm++;
  let te = tm; while (te < N - 1 && g(t[te]) > b) te++;
  const at = t.findIndex((x) => x >= P - 256), R1 = tp > 3 ? 10 + near(90, (r) => Math.abs(Math.log2(riseTime(r + 10, P - 256) / Math.max(1, at)))) : 99;
  const L3 = F < 300 ? 0 : levelFor(F, ol), R2 = tm > tp ? rateFor((P - t[tm]) / (tm - tp)) : 99;
  return [R1, R2, L3 === 0 ? R2 : te > tm ? rateFor((t[tm] - F) / (te - tm)) : 99, levelFor(P, ol), levelFor(t[tm], ol), L3, ol];
}
const FROM_C = [[99, 50, 40, 99, 85, 70], [99, 40, 30, 99, 50, 0], [70, 50, 40, 99, 95, 90], [45, 50, 40, 99, 99, 99], [99, 70, 50, 99, 60, 0], [99, 30, 30, 99, 99, 99]];
const FROM_M = [[99, 60, 40, 99, 90, 83], [99, 75, 50, 99, 85, 83], [99, 40, 30, 99, 88, 83], [60, 60, 40, 99, 90, 83], [99, 50, 50, 60, 80, 99], [30, 50, 50, 99, 99, 99]];
function fit(t, err, ol, mod) {
  const T = PTS.map((i) => t[i]), buf = new Float64Array(PTS.length);
  const cost = (x) => { envelope(x, x.slice(3, 6), out(x[6]) * 32, buf); let s = 0; for (let i = 0; i < T.length; i++) s += err(buf[i], T[i]); return s; };
  let best = null, be = Infinity;
  for (const s of [direct(t, ol), ...(mod ? FROM_M : FROM_C).map((x) => [...x, ol])]) {
    let x = s, e = cost(x);
    for (const step of [16, 8, 4, 2, 1]) for (let g = 0, better = true; better && g < 12; g++) {
      better = false;
      for (let k = 0; k < (mod ? 7 : 6); k++) for (const d of [step, -step]) {
        const y = x.slice(); y[k] = Math.max(0, Math.min(99, y[k] + d)); if (y[k] === x[k]) continue;
        const f = cost(y); if (f < e - 1e-7) { x = y; e = f; better = true; }
      }
    }
    if (e < be) { be = e; best = x; }
  }
  return { R: best.slice(0, 3), L: best.slice(3, 6), ol: best[6] };
}
// ---- OPS4's eight algorithms: J-DX7's with the same routes; op: where its operators 1..4 go; half: the ones that OPS4 mixes at half
// into a modulator's or the carrier's input; car: the carriers (at 1 / their number)
const ROUTE = [
  { alg: 1, op: [3, 4, 5, 6], half: [], car: [1] }, { alg: 14, op: [3, 4, 5, 6], half: [3, 4], car: [1] },
  { alg: 8, op: [3, 5, 6, 4], half: [2, 4], car: [1] }, { alg: 7, op: [3, 4, 5, 6], half: [2, 3], car: [1] },
  { alg: 5, op: [1, 2, 5, 6], half: [], car: [1, 3] }, { alg: 22, op: [3, 4, 5, 6], half: [], car: [1, 2, 3] },
  { alg: 31, op: [1, 2, 5, 6], half: [], car: [1, 2, 3] }, { alg: 32, op: [1, 2, 3, 6], half: [], car: [1, 2, 3, 4] }];

// p: an OPS4 sound's 72 values -> {engine, p: J-DX7's 96 (PTCH: B1's, for whoever places the voice), voice: its 128 packed bytes,
// far: true when it does not sound like the original}
export function ops4dx(p0, name) {
  const p = Array.from({ length: 72 }, (_, i) => p0[i] | 0), T = ROUTE[p[64] & 7], env = envOf(p), REF = 100;   // (REF: the velocity it is fitted at)
  const shut = p[68] + Math.max(0, p[5]) <= 8, lift = shut ? Math.max(0, Math.abs(p[14]) / 2 - Math.max(0, p[68] * .25 + p[5] * p[3] / 127)) : 0;   // (a closed INDEX that the LFO opens: open half its way)
  const ix = indexOf(p, REF, env, lift), top = Math.max(...ix), rel = rateFor(-Math.log2(1 - Math.min(EXP[p[4]], .9999)) * 256);
  const car = fit(Array.from(env, (x) => steps(2 * x)), (m, t) => { const u = Math.max(m, 2300), v = Math.max(t, 2300); return ((u - v) / 42.5) ** 2 * (v > 2300 ? 1 : .3); }, 99, false);
  // the modulators' key velocity: the one nearest to the INDEX's own law
  const mean = (v) => { const c = indexOf(p, v, env, lift); let s = 0; for (let i = 0; i < 700; i++) s += c[i]; return Math.max(.8, s / 700); }, r0 = mean(REF);
  const law = [[45, 1], [64, 1], [80, 1], [110, 1], [120, .3]].map(([v, w]) => [v, w, Math.log2(mean(v) / r0) * 256]);
  const kvs = near(8, (k) => law.reduce((s, [v, w, x]) => s + w * (x - (velStep(v, k) - velStep(REF, k))) ** 2, 0)), vs = velStep(REF, kvs);
  const mod = (g) => (top < .75 ? null : fit(Array.from(ix, (x) => steps(g * x / IDX) - vs), (m, t) => { const at = (x) => 2 ** ((x + vs) / 256 - 14) * IDX / g; return (20 * Math.log10((at(m) + 3) / (at(t) + 3))) ** 2; },
    Math.max(0, Math.min(99, Math.round(99 + 20 * Math.log10(top * g / 127) / .7526))), true));
  const M = mod(1), H = T.half.length ? mod(.5) : null, v = new Uint8Array(155);
  const op = (n, R, L, k, ol, fc) => { const b = (6 - n) * 21; v.set([...R, ...L], b); v[b + 8] = 39; v[b + 15] = k; v[b + 16] = ol; v[b + 18] = fc; v[b + 20] = 7; };
  for (let n = 1; n <= 6; n++) op(n, [99, 99, 99, 99], [99, 99, 99, 0], 0, 0, 1);
  let g4 = 0;                                                      // (what operator 4 puts out, turns: what feeds back)
  [1, ...[65, 66, 67].map((i) => RATIO[p[i] % 15])].forEach((r, i) => {
    const k = i + 1, fc = r === .5 ? 0 : r, half = T.half.includes(k), f = half ? H : M;
    if (T.car.includes(k)) { op(T.op[i], [...car.R, rel], [...car.L, 0], 3, 99 - Math.round(20 * Math.log10(T.car.length) / .7526), fc); if (k === 4) g4 = 2; return; }
    if (!f) return;
    // the key up: what the envelope had opened closes with it
    const own = p[68] * .25, opened = p[5] + p[7] > 0;
    const l4 = !opened ? f.L[2] : own > 0 ? Math.max(0, Math.round(f.L[2] + 20 * Math.log10(Math.max(.02, own / Math.max(own, ix[N - 1]))) / .75)) : 0;
    op(T.op[i], [...f.R, opened ? rel : 50], [...f.L, l4], kvs, f.ol, fc);
    if (k === 4) g4 = (half ? .5 : 1) * Math.max(...ix.subarray(0, 400)) / IDX;
  });
  const want = p[70] && g4 > .01 ? 7 + Math.log2(p[70] / IDX / (g4 / 2)) : 0, fb = Math.max(0, Math.min(7, Math.round(want)));
  v.set([99, 99, 99, 99, 50, 50, 50, 50, T.alg - 1, fb, 1, 35, 0, 0, 0, 1, 0, 0, 24], 126);
  FM6.setName(v, name || "OPS4");
  const q = [...p.slice(0, 64), ...new Array(32).fill(0)];
  q[1] = 0; q[2] = q[3] = q[4] = 64; q[5] = q[7] = q[15] = 0;      // (J-DX7's own: the voice's envelopes as they are, no vibrato)
  q[8] = Math.min(63, p[8] + 7);                                   // (half dB: as loud as it was)
  q[14] = Math.max(-64, Math.min(63, Math.round(p[14] * 23 / Math.max(6, ix[300]))));
  q[64] = T.alg; q[65] = fb; q[71] = 8; q[72] = q[73] = 1;
  return { engine: "J-DX7", p: q, voice: Uint8Array.from(FM6.pack(FM6.sanitize(v))), far: marked(p, want > 7.5 || (shut && Math.abs(p[14]) > 30)) };
}
// ---- CHIP: 78 of the Community's 84 are its 4-bit saw or pulse, which one oscillator of ANALOG follows within 5 dB. No voice to keep.
// What ANALOG has not (the sweep, the arpeggio, the noise and the tables of the console's chip; the SID's intervals) goes, and is marked
const TONE = [[0, 69], [24, 94], [30, 100], [40, 106], [44, 117], [58, 122], [65, 127], [127, 127]];   // (the one-pole TONE: ANALOG's CUT nearest to it)
const TABLE = [1, 0, 0, 3, 2, 0, 0, 1, 3, 3, 1, 0, 0, 0, 0, 0];               // (its 4-bit tables SQ50 .. STAIR: ANALOG's nearest wave)
export function chipan(p0, trio = false) {
  const p = Array.from({ length: 72 }, (_, i) => p0[i] | 0), q = p.slice(), e = p.slice(64);
  const s = trio ? [e[4] + 5, e[0], e[1], e[2], e[3], e[5], e[6], e[7]] : e, sid = s[0] >= 5;
  const set = (wave, dtn, mix, noise, cut, res, db) => { q.splice(64, 8, wave, dtn, mix, noise, cut, res, 0, 0); q[8] = Math.max(-64, Math.min(63, p[8] + db)); };   // (db: half dB, as loud as it was)
  if (sid) set([0, 1, 1, 0, 2, 0, 1, 1, 0, 5, 5, 5, 2, 2, 0, 0][s[1] & 15], s[4], s[2] === 0 ? 64 : 0, s[1] === 8 ? 127 : 0, s[0] >= 7 ? 127 : s[5], s[0] >= 7 ? 0 : s[6], -6);   // (HP, NOTCH: open)
  else {
    const i = TONE.findIndex(([t]) => t >= s[7]), [t1, c1] = TONE[i], [t0, c0] = TONE[Math.max(0, i - 1)], cut = t1 === t0 ? c1 : Math.round(c0 + (c1 - c0) * (s[7] - t0) / (t1 - t0));
    set([s[2] >= 96 ? 1 : 0, 2, 0, 0, TABLE[(s[2] >> 3) & 15]][s[1]] || 0, 0, 0, s[1] === 3 ? 127 : 0, cut, 0, s[1] === 0 ? -3 : -12);
  }
  const plain = !sid && s[0] <= 2 && (s[1] === 0 || s[1] === 2) && s[3] < 8 && s[4] < 8 && !s[6];
  return { engine: "ANALOG", p: q, voice: null, far: marked(p, !plain) };
}
// d: a sound of an engine by its name in 2.6 -> {engine: its new one's, p, voice: null | 128 bytes, far}; null: not one of these
export const conv27 = (engine, p, name) => (engine === "OPS4" ? ops4dx(p, name) : engine === "CHIP" || engine === "TRIO" ? chipan(p, engine === "TRIO") : null);
// a sound by its values (the ones it is made of): the Community's, measured: FAR, and NEAR, the ones the rule would mark and are not
const marked = (p, rule) => { const id = idOf(p); return FAR.has(id) || (rule && !NEAR.has(id)); };
export const idOf = (p) => { let x = 0x811C9DC5; for (const i of [1, 2, 3, 4, 5, 7, 8, 13, 14, 15, 28, 64, 65, 66, 67, 68, 69, 70, 71]) x = Math.imul(x ^ (p[i] & 255), 0x01000193) >>> 0; return x.toString(36); };
const FAR = new Set(("10bbo6v 137knu6 14cyma1 14d33s1 16j81t6 19tgpqg 1a6e3si 1dowwwd 1e7sj3v 1fxqdoj 1i06q3b 1iu3hb5 1izffzp 1jevhx2 1kh1ccj 1q2y169 1s08mz6 1x9b1g 1y7yi5h 81a49z 8npjxz 8x1mdd bbr3w8 cfai7v " +
  "djy3x1 dqvade g5ltog h5xz7w hdm7ow igvkti j3zs5y jm8uig jyn5vb ncvqrj t9bhc5 tfuc34 tswfsi xpnaf0 zxmwki").split(" "));
const NEAR = new Set(("106stnx 10jimix 11c0smr 15hv5ul 19d1l9n 19j6l51 1aqb82 1bbslc7 1djwxpy 1gjukbx 1mh74it 1mi6irx 1muuslk 1qnnssz 1qtyc5n 1r3vb3h 1rdpofg 1rjhke5 1wj6dy2 1wl65wa 1wo98hm 1xg8ajj 5cg9y6 5g3uye " +
  "64isq0 7mgfw8 a6ezd7 b4n2zl hr1guc is18ya jdhdnl jp88wd kbplxk kllb8c lcwn79 ldg8iy ljwi0s q9zmhx r9y3t0 s8mn8j uwonww v01quh").split(" "));
// ... and by their names, for the Community's list, which does not bring their values
const FAR_NAMES = {
  OPS4: "808 BUILDER|AFTERGLOW|ALONE|CHIFF 3|DUB WUB|FLUTTER KEYS|FM BASS 4|FM DONK|FM MOTION SW|FRENCH HORN|GLIDE LEAD|KEYS - CHINA|KY COWBELLBA|LD DRONEY FM|LITTLE FINGE|NICE ARE WE|PHONK BASS|ROCK LEAD|SAXOMOPHONE|SLO APOSUN 1|SY GARBELY J|TIGHT VIBES|TROMBONE|V. K. 5|WONK 2|WURLI|ZZSURGE BRAQ|ZZSURGE CONF|ZZSURGE ELEP".split("|"),
  CHIP: "DEEP CHORD|LUSH PULSE|LUSH SQUARE|RASP CHORD|RAW TRI BASS|SLIDE SQUARE|SNAP BLIP|SOFT PULSE|SUN TRI BASS|WARM BLEEP".split("|") };
export const farName = (engine, name) => (FAR_NAMES[engine] || []).includes(name);
// voices (128 bytes, or null: none to keep) -> {to: the place of each in J-DX7's bank, -1: no room, slots: the bank with them, added}: the place that
// has the same voice already, whatever its name, else a free one
export const sameVoice = (a, b) => { for (let i = 0; i < 118; i++) if ((a[i] & 127) !== b[i]) return false; return true; };
export function placeVoices(slots, voices) {
  const s = slots.slice(), added = [];
  const to = voices.map((v) => { if (!v) return null; let k = s.findIndex((x) => x && sameVoice(x, v)); if (k < 0) { k = s.findIndex((x) => !x); if (k >= 0) { s[k] = v; added.push(k); } } return k; });
  return { to, slots: s, added };
}
