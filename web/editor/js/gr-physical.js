// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// The pictures of the physical and sampled engines: PHYS (eng_phys.c, phys_dsp.c, phys_symp.c), NOISE (eng_noise.c),
// SAMPLE (eng_sample.c), SLICE (eng_slice.c) and REZO (eng_cuerpo.c). Each engine: { pages, defaults, examples,
// osc(e, m, ctx), filter(e, m, ctx) } (graphs.js): "osc" draws EDIT page 1, "filter" EDIT page 2.
//   PHYS, REZO   page 1 the body: its modes (frequency, how long each rings: the peak's height and width);
//                page 2 the exciter: what the strike / pluck / bow gives each mode (bars), the exciter itself heard
//   NOISE        page 1 the source's spectrum through the LP -> BP filter; page 2 the sound in time, and FREQ over the keys
//   SAMPLE       page 1 the set's zone at C4 in time (its real envelope, TUNE, BITS, LOOP); page 2 CUT's low-pass, DRV
//   SLICE        page 1 BREAK and its slices (the one C4 plays); page 2 that slice played (PTCH, MODE, REV, DCAY, TONE)
// The sampled engines have no audio in the editor: the envelopes below were measured from the factory material
// (docs/samples/examples/*.bin, the zone C4 plays; SLICE's BREAK from tools/gen_samples.py), square-root scaled.
import { P, FS, clamp, lerp, FREQS, RESP_N, freqX, cutoffHz, noteHz, NOTE16_C4, fmtHz, dbY, noise, timeMs } from "./gr-core.js";

const dB = (m) => 20 * Math.log10(Math.max(m, 1e-6));
const VEL = 100;                                                     // the velocity the pictures play
const hzOf = (m) => noteHz(m && m.pitch16 ? m.pitch16 : NOTE16_C4);
const ms = (x) => (x < 1000 ? Math.round(x) + " MS" : Math.round(x / 100) / 10 + " S");
const sclip = (x) => Math.tanh(clamp(x, -2, 2));                     // dsp.c softclip (TANH_Q15: tanh, |x| to 2)
const st = (v) => (v > 0 ? "+" : "") + v;

// ---- shared: a body's modes as a response, an exciter's gift to them as bars ----------------------------------------
// modes: [{ f (Hz), lvl (linear, the mode's own gain), q }] -> dB over FREQS. A struck mode's energy is its gain^2 times
// its ring time (T60 = 6.91 q / (pi f)): the peak stands at 20 log gain + 10 log T60 (1 s = 0 dB); its width follows q,
// eased so that a needle of q 1000 still shows (the real ones are far narrower)
const t60 = (f, q) => (6.91 * q) / (Math.PI * f);
function ringCurve(modes, floorDb = -40) {
  const pk = modes.map((md) => ({ f: md.f, g: Math.pow(10, (dB(Math.abs(md.lvl)) + 10 * Math.log10(Math.max(t60(md.f, md.q), 1e-4))) / 20), qv: 3 + (45 * md.q) / (md.q + 120) }));
  const out = FREQS.map((f) => {
    let s = Math.pow(10, floorDb / 20);
    for (const m of pk) { const x = f / m.f, d = Math.hypot(1 - x * x, x / m.qv); s += (m.g * (x / m.qv)) / d; }
    return dB(s);
  });
  const top = Math.max(...out);                                        // (a bell of minutes stays in the picture)
  return top > 14 ? out.map((v) => v - top + 14) : out;
}
const curveLine = (dbs, fill = "bottom") => ({ pts: dbs.map((v, i) => [i / RESP_N, dbY(v)]), fill });
// bars at frequencies (dB heights, -36 .. +18 as a response)
function freqBars(list, { ghost = false, w = 0.007 } = {}) {
  return list.filter((b) => b.f >= 20 && b.f <= 20000).map((b) => ({ x0: freqX(b.f) - w, x1: freqX(b.f) + w, y0: 0, y1: Math.max(0.012, dbY(b.db)), ghost }));
}
// a 2-pole low-pass (the exciters' SVF), analog prototype: |H| at f
const lp2 = (f, fc, q) => { const x = f / fc; return 1 / Math.hypot(1 - x * x, x / q); };
const respPic = (lines, { bars = [], marks = [], label = "" } = {}) => ({ lines, bars, marks: marks.map(freqX), label, grid: { cols: 3, rows: 3, logX: true } });

// ---- PHYS ----------------------------------------------------------------------------------------------------------
// phys_dsp.c: Resonator::CalcStiff (structure 0..1)
function stiffOf(s) {
  if (s < 0.25) return -(0.25 - s) / 4;
  if (s < 0.3) return 0;
  if (s < 0.9) return (s - 0.3) / 0.6;
  const t = (s - 0.9) * 10;
  return 1.5 - Math.cos(Math.PI * t * t) / 2;
}
// px_modal_q: the lowest mode's q factor per cycle (q = 1 + f q0) and the factor from one mode to the next
function modalQ(structure, b, d) {
  const bb = b * (1 - structure * 0.3) * (1 - d * 0.3);
  return { q0: 500 * Math.pow(2, d * 13.283), ql: bb * (2 - bb) * 0.85 + 0.15 };
}
const accOf = (e5) => clamp((e5 * VEL * 4) / 65536, 0, 1);            // ACC at the velocity, 0..1
const withAcc = (x, acc) => x + (acc / 4) * (1 - x);                  // b, d with the accent (px_*_block)
// the 12 modes of MODAL (px_modal_block): f, their own gain (1 - 2 f), q; amp: cos(2 pi pos i) / 4 (POS: 0 .. 1/4)
function modalModes(f0, strc, b, d, posQ) {
  const stiff = stiffOf(strc), comp = 1 + stiff + stiff * (stiff < 0 ? 0.93 : 0.98);
  const f0c = f0 / FS / comp, { q0, ql } = modalQ(strc, b, d), out = [];
  let stretch = 1, st2 = stiff, harm = f0c, q = q0;
  for (let i = 0; i < 12; i++) {
    const mf = harm * stretch;
    if (mf >= 0.499) break;
    out.push({ f: mf * FS, lvl: 1 - 2 * mf, q: 1 + mf * q, amp: Math.cos(2 * Math.PI * posQ * i) / 4 });
    stretch += st2; st2 *= st2 < 0 ? 0.93 : 0.98; harm += f0c; q *= ql;
  }
  return out;
}
// MEMB (px_memb_block): the Bessel zeros of an ideal head blended by HARM into a loaded one's; POS weights m > 0
const MEMB_IDEAL = [1, 1.5933, 2.1355, 2.2954, 2.6531, 2.9173, 3.1555, 3.5001, 3.5984, 3.6475];
const MEMB_LOADED = [1, 2, 3, 3.01, 4, 3.99, 5, 5.02, 4.98, 6];
const MEMB_M = [0, 1, 2, 0, 3, 1, 4, 2, 0, 5];
function membModes(f0, harm, b, d, pos) {
  const { q0, ql } = modalQ(0, b, d), out = [], w = [1 - pos * 0.6, Math.min(1, pos * 1.5)];
  for (let i = 2; i < 6; i++) w[i] = w[i - 1] * w[1];
  let q = q0;
  for (let i = 0; i < 10; i++) {
    const r = lerp(MEMB_IDEAL[i], MEMB_LOADED[i], harm), mf = (f0 * r) / FS;
    if (mf >= 0.499) break;
    out.push({ f: mf * FS, lvl: 1 - 2 * mf, q: 1 + mf * q, amp: w[MEMB_M[i]] / (r * r), r });
    q *= ql;
  }
  return out;
}
// the string (px_string_block): STRC's non-linearity (< 0 curved bridge, > 0 dispersion), the loop's one-pole at
// f 2^((12 + 60 d^2 + 24 b) / 12), DAMP from 0.95 on crossfading to no loss. Harmonic n rings while the loop's gain
// at it, per period, holds: T60 = 6.91 / (f0 (-ln |H(n f0)|)). The dispersion stretches the partials as a stiff
// string's, f n sqrt(1 + B n^2) (B to ~0.002 at STRC 127: the all-pass's effect, approximated)
function stringOf(strc) {
  const nl = strc < 0.24 ? (strc - 0.24) * 4.166 : strc > 0.26 ? (strc - 0.26) * 1.3514 : 0;
  return clamp(nl, -1, 1);
}
function stringModes(f0, strc, b, d, nmax = 40) {
  const nl = stringOf(strc), B = nl > 0 ? 0.0022 * nl * nl : 0;
  let dcut = Math.min(84, 12 + 60 * d * d + 24 * b), fc = f0 * Math.pow(2, dcut / 12), ti = 0;
  if (d >= 0.95) { ti = clamp((d - 0.95) * 20, 0, 1); fc += (0.4999 * FS - fc) * ti; dcut += ti * (128 - dcut); }
  fc = Math.min(fc, 0.497 * FS);
  const out = [];
  for (let n = 1; n <= nmax; n++) {
    const f = f0 * n * Math.sqrt(1 + B * n * n);
    if (f >= 0.49 * FS) break;
    const w = Math.tan((Math.PI * f) / FS) / Math.tan((Math.PI * fc) / FS), loss = -Math.log(1 / Math.hypot(1, w)) * (1 - ti * 0.97);
    const T = Math.min(30, 6.91 / (f0 * Math.max(loss, 1e-5)));
    out.push({ f, lvl: 1 / n, q: (Math.PI * f * T) / 6.91, n });
  }
  return { modes: out, nl };
}
const PHYS_MODELS = ["MODAL", "STRNG", "MEMB", "SYMP"];
const PHYS_CHORDS = [[-1200, 1200, 2400], [700, 1200, 1900], [500, 1200, 1700], [400, 700, 1200], [300, 700, 1200], [200, 700, 1400], [400, 700, 1000]];
const PHYS_CHRD = ["OCT", "5TH", "4TH", "MAJ", "MIN", "SUS", "7TH", "ROOT"];
// the sound's common values, as phys_render takes them
function physVals(e, m) {
  const model = ((e[0] % 4) + 4) % 4, acc = accOf(e[5]);
  const brightness = clamp((e[2] * 516 + (m.cutoff || 0) * 2) / 65536, 0, 1), damping = (e[3] * 516) / 65536;
  return { model, acc, brightness, damping, b: withAcc(brightness, acc), d: withAcc(damping, acc), f0: hzOf(m) };
}
// SYMP's three strings (phys_symp_pitches) in Hz; ROOT: the scale root's C3, G3, C4 (the track's root taken as C)
function sympHz(e, m) {
  const c = (e[1] >> 4) & 7, p16 = m.pitch16 || NOTE16_C4;
  return [0, 1, 2].map((k) => {
    const d = [1, -1, 0][k];
    return noteHz(c < 7 ? p16 + d + ((PHYS_CHORDS[c][k] * 41) >> 8) : (48 + [0, 7, 12][k]) * 16 + d);
  });
}
function physBody(e, m) {
  const V = physVals(e, m), strc = (e[1] * 516) / 65536;
  if (V.model === 0) return { V, modes: modalModes(V.f0, strc, V.b, V.d, (e[4] * 129) / 65536) };
  if (V.model === 2) return { V, modes: membModes(V.f0, (e[1] * 516) / 65536, V.b, V.d, (e[4] * 516) / 65536) };
  const s = stringModes(V.f0, V.model === 3 ? (16384 - e[6] * 129) / 65536 : strc, V.b, V.d);
  return { V, modes: s.modes, nl: s.nl };
}
const PHYS = {
  pages: ["BODY", "EXCT"],
  defaults: [0, 64, 80, 80, 20, 90, 0, 0],
  examples: [
    { name: "BELL TREE", e: [0, 70, 100, 106, 12, 100, 0, 6] }, { name: "BOWED MTL", e: [0, 98, 70, 112, 10, 80, 90, 0] },
    { name: "STR PLUCK", e: [1, 56, 72, 84, 40, 96, 0, 0] }, { name: "HAND DRUM", e: [2, 112, 76, 56, 44, 100, 14, 24] },
    { name: "SITAR", e: [3, 127, 80, 88, 64, 100, 92, 0] }, { name: "WOOD BLOCK", e: [0, 116, 30, 35, 40, 110, 0, 60] },
  ],
  // BODY: the modes as they ring (STRC / HARM / CHRD places them, BRIT keeps the high ones, DAMP the time)
  osc(e, m) {
    const { V, modes, nl } = physBody(e, m), lines = [];
    const floor = nl < 0 ? -40 + 22 * -nl : -40;                     // a curved bridge buzzes: a floor of noise
    lines.push(curveLine(ringCurve(modes, floor)));
    let label = `${PHYS_MODELS[V.model]}${modes.length ? ` · RING ${ms(1000 * t60(modes[0].f, modes[0].q))}` : ""}`;
    if (V.model === 3) {                                               // the sympathetic strings, ringing along
      const dd = 0.25 + 0.72 * V.damping, T = 0.07 * Math.pow(2, 8 * dd * (2 - dd)), bs = V.brightness * (2 - V.brightness);
      const sm = [];
      for (const f of sympHz(e, m)) for (let n = 1; n <= 12 && f * n < 0.45 * FS; n++) sm.push({ f: f * n, lvl: (0.5 * Math.pow(0.35 + 0.6 * bs, n - 1)) / n, q: (Math.PI * f * n * T) / 6.91 });
      lines.push({ pts: ringCurve(sm, -60).map((v, i) => [i / RESP_N, dbY(v - 6)]) });
      label = `SYMP · ${PHYS_CHRD[(e[1] >> 4) & 7]} · RING ${ms(1000 * T)}`;
    }
    return respPic(lines, { marks: [modes[0].f], label });
  },
  // EXCT: what the strike / pluck / bow gives each mode (POS, ACC, BOW), the exciter heard (EXC), MEMB's BEND
  filter(e, m) {
    const { V, modes, nl } = physBody(e, m), bowed = V.model < 2 && e[6] > 0, bow = (e[6] * 206) / 65536;
    const exc = (e[7] * 258) / 32768, f0 = V.f0;
    let lvl, cut, q, label;
    const bb = V.b * (2 - V.b);
    if (V.model === 0 || V.model === 2) {                              // px_modal_exciter: the low-pass, the strike or Dust
      cut = f0 * (bowed ? 4 : 2) * Math.pow(2, ((bb - 0.5) * (bowed ? 36 : 60)) / 12); q = bowed ? 0.7 : 1.5;
      const df = Math.pow(V.brightness, 4);
      lvl = bowed ? ((4 - 3 * df) * V.acc * bow * Math.pow(2, -3.32 * V.d)) / 0.5 : ((0.12 + 0.08 * V.acc) * (1 - V.d / 2)) / 0.2;
    } else {                                                           // the string's burst, one period of noise
      cut = f0 * 4 * Math.pow(2, (bb - 0.5) * 6); q = bowed ? 1 : 0.5;
      lvl = bowed ? ((8 - 6 * Math.pow(V.brightness, 4)) * V.acc * bow * Math.pow(2, -3.32 * V.d)) / 1 : 0.5 + 0.5 * V.acc;
    }
    cut = Math.min(cut, 0.49 * FS);
    const pos = (e[4] * 516) / 65536;
    const gift = modes.slice(0, 24).map((md, i) => {
      let a;
      if (V.model === 0) a = md.amp * 4 * md.lvl;
      else if (V.model === 2) a = md.amp * md.lvl * 2;
      else a = (pos > 0 && V.model === 1 ? 2 * Math.abs(Math.sin((Math.PI * md.n * pos) / 2)) : 1) * (V.model === 3 ? Math.min(2, 1 + (-Math.min(nl, 0) * (md.n - 1)) / 12) : 1) / Math.sqrt(md.n);
      return { f: md.f, db: dB(Math.abs(a) * lp2(md.f, cut, q) * lvl) + 6, i };
    });
    const bars = freqBars(gift);
    const marks = [f0];
    label = `${bowed ? "BOW " + e[6] : V.model === 2 ? "STRIKE" : V.model === 0 ? "STRIKE" : "PLUCK"} · ACC ${e[5]}`;
    if (V.model === 2) {                                               // BEND: the strike starts high and falls (~60 ms)
      const bend = (e[6] * 6192) / 65536;
      if (bend > 0.05) { bars.unshift(...freqBars(gift.map((g) => ({ f: g.f * Math.pow(2, bend / 12), db: g.db })), { ghost: true })); marks.push(f0 * Math.pow(2, bend / 12)); }
      label = `STRIKE · BEND ${Math.round(bend * 10) / 10} ST`;
    }
    if (V.model === 3) {                                               // SYMP: how much the sympathetic strings take
      const amt = e[4] / 127;
      if (amt > 0) bars.push(...freqBars(sympHz(e, m).map((f) => ({ f, db: dB(amt * lp2(f, cut, q) * lvl) + 2 })), { w: 0.004 }));
      label = `SYMP ${e[4]} · BUZZ ${e[6]}`;
    }
    const lines = [];
    if (exc > 0) {                                                     // EXC: the mallet / pick itself, mixed out
      const k = exc * Math.max(lvl, 0.05);
      lines.push(curveLine(FREQS.map((f) => dB(k * lp2(f, cut, q) * (bowed ? 0.5 : 1)) - 4)));
      label += ` · EXC ${e[7]}`;
    }
    return respPic(lines, { bars, marks, label });
  },
};

// ---- NOISE ---------------------------------------------------------------------------------------------------------
const NZ_MODES = ["ANLG", "DUST", "LFSR", "META"];
const NZ_LONG = ["L23", "L20", "L17", "L15", "L13", "L11", "L9", "L7"], NZ_BITS = [23, 20, 17, 15, 13, 11, 9, 7];
const NZ_TAPS = [0x420000, 0x90000, (1 << 16) | (1 << 13), 0x6000, 0x100d, 0x500, 0x110, 0x60];
const NZ_SEQ = [
  [[0xd13c50c1, 0x91c2f95c, 0xa58ded6c, 0x01fd533b], 127, 16128, -16384], [[0xdbd165f1, 0x9e46a1fd, 0x84c15692, 0x019b1ceb], 127, 16128, -16384],
  [[0x41008001, 0x00492402, 0x00824824, 0], 93, 16384, -3404], [[0x27179461, 0x03f566ed, 0, 0], 63, 15872, -16384],
  [[0x75a6c487, 0x02fca8cf, 0, 0], 63, 15872, -16384], [[0x05763e69, 0, 0, 0], 31, 15360, -16384],
  [[0x00000f59, 0, 0, 0], 15, 14336, -16384], [[0x0000001d, 0, 0, 0], 7, 12288, -16384],
];
const NZ_META = ["127", "127B", "93", "63", "63B", "31", "15", "7"];
const seqBit = (sel, j) => ((NZ_SEQ[sel][0][j >> 5] >>> (j & 31)) & 1 ? NZ_SEQ[sel][2] : NZ_SEQ[sel][3]);
// the values as noise_render reads them (at the key the picture plays, C4: TRK and the drift add nothing there)
function nzVals(e, m) {
  const mode = e[0] & 3, sel = (e[5] >> 4) & 7, res = clamp(e[3], 0, 127);
  const colr = clamp((e[1] << 8) + (m.shape - (64 << 8)), 0, 127 << 8) / 256;   // 0..127 (SHP moves it)
  const cut = clamp((e[2] << 8) + (m.cutoff || 0), 0, 127 << 8);
  const k = (8192 - Math.trunc((res * 7800) / 127)) / 4096, mix = (res * 258) / 32768;
  const wf = 1 - (colr * 256 * 230) / 256 / 32768;
  const mk = Math.min(1279, Math.trunc((((127 << 8) - cut) >> 8) * 7 * wf) + 214 + (mode === 1 ? 512 : 0));
  const rate = e[5] ? Math.pow(2, (e[5] * 22) / 256) : 0;          // impulses a second (ANLG, DUST)
  return { mode, sel, res, colr, cut, k, mix, gain: Math.pow(2, mk / 256), rate, crsh: mode < 2 ? e[7] : 0, clk: mode >= 2 ? e[7] : 0, drft: e[6] };
}
// |H| of the colour (Kellet's three pink poles, the brown leaky integrator, COLR's crossfade) at f
function colourH(f, colr) {
  if (!colr) return 1;
  const w = (2 * Math.PI * f) / FS, c = Math.cos(w), s = -Math.sin(w);
  const pole = (a, g) => { const re = 1 - a * c, im = -a * s, d = re * re + im * im; return [(g * re) / d, (-g * im) / d]; };
  const p = [pole(32690 / 32768, 3245 / 32768), pole(31555 / 32768, 9716 / 32768), pole(18678 / 32768, 17247 / 16384)];
  const pk = [(p[0][0] + p[1][0] + p[2][0] + 6055 / 32768) / 4, (p[0][1] + p[1][1] + p[2][1]) / 4];
  if (colr <= 64) { const cf = colr / 64; return Math.hypot(1 + (pk[0] - 1) * cf, pk[1] * cf); }
  const br = pole(32580 / 32768, 3480 / 32768), cf = (colr - 64) / 63;
  return Math.hypot(pk[0] + (br[0] - pk[0]) * cf, pk[1] + (br[1] - pk[1]) * cf);
}
// the SVF's low-pass morphing into a band-pass of 1.5 sqrt(k) (noise_render's y), |H| at f
function nzFilterH(f, V) {
  const g = Math.tan((Math.PI * Math.min(cutoffHz(V.cut), 0.45 * FS)) / FS), w = Math.tan((Math.PI * Math.min(f, FS * 0.4999)) / FS) / g;
  const dr = 1 - w * w, di = V.k * w, d2 = dr * dr + di * di;
  const lp = [dr / d2, -di / d2], bp = [(1.5 * Math.sqrt(V.k) * w * di) / d2, (1.5 * Math.sqrt(V.k) * w * dr) / d2];
  return Math.hypot(lp[0] + (bp[0] - lp[0]) * V.mix, lp[1] + (bp[1] - lp[1]) * V.mix);
}
// a line spectrum: harmonics of fund with magnitudes mag(k), drawn as an analyser holding its peaks: lines where the
// picture can tell them apart, their envelope where it cannot
function lineSpec(fund, mag) {
  return FREQS.map((f) => {
    const k0 = Math.max(1, Math.ceil(f / 1.018 / fund)), k1 = Math.floor((f * 1.018) / fund);
    if (k1 >= k0 && k1 >= 1) { let a = 0; for (let k = k0; k <= k1 && k - k0 < 64; k++) a = Math.max(a, mag(k)); return a; }
    const k = Math.max(1, Math.round(f / fund)), x = f / (k * fund), qv = 30;
    return (mag(k) * (x / qv)) / Math.hypot(1 - x * x, x / qv);
  });
}
const sinc = (x) => (Math.abs(x) < 1e-9 ? 1 : Math.sin(Math.PI * x) / (Math.PI * x));
function nzSource(V, m) {
  const f0 = hzOf(m);
  if (V.mode <= 1) {                                                   // white noise, and the impulses (power a sample)
    const imp = V.rate ? (V.rate / FS) * 8.7 : 0, pw = (V.mode === 0 ? 1 : 0) + imp;
    return FREQS.map(() => Math.sqrt(pw));
  }
  if (V.mode === 2) {                                                  // the register clocked CLK semitones over the key
    const fclk = f0 * Math.pow(2, V.clk / 12), len = Math.pow(2, NZ_BITS[V.sel]) - 1, lvl = 1.27 * Math.sqrt(Math.max(1, FS / fclk) / 2);
    const env = (f) => (fclk >= FS ? 1.27 : lvl * Math.abs(sinc(f / fclk)));
    const sp = fclk / len;
    if (sp < 15) return FREQS.map(env);
    return lineSpec(sp, (k) => env(k * sp) * Math.sqrt(2 / len) * 1.27);
  }
  // META: one period of the sequence per period of the key (CLK above it): its harmonics, exactly
  const fp = f0 * Math.pow(2, V.clk / 12), L = NZ_SEQ[V.sel][1], H = [];
  return lineSpec(fp, (k) => {
    if (H[k] === undefined) {
      let re = 0, im = 0;
      for (let j = 0; j < L; j++) { const v = seqBit(V.sel, j) / 16384, a = (-2 * Math.PI * k * j) / L; re += v * Math.cos(a); im += v * Math.sin(a); }
      H[k] = ((2 * Math.hypot(re, im)) / L) * Math.abs(sinc(k / L)) * 1.4;
    }
    return H[k];
  });
}
// noise_render in floating point: n samples at C4 (after a settling pre-roll), the real register / sequence
function nzRender(V, m, n, pre = 600) {
  const rn = noise(61), f0 = hzOf(m), out = new Float32Array(n);
  const g = Math.tan((Math.PI * Math.min(cutoffHz(V.cut), 0.45 * FS)) / FS), a1 = 1 / (1 + g * (g + V.k)), a2 = g * a1, a3 = g * a2;
  const cf = V.colr <= 64 ? V.colr / 64 : (V.colr - 64) / 63, thr = V.rate / FS, bk = 1.5 * Math.sqrt(V.k);
  const taps = NZ_TAPS[V.sel], inc = (f0 * Math.pow(2, V.clk / 12)) / FS, L = NZ_SEQ[V.sel][1];
  let ic1 = 0, ic2 = 0, b0 = 0, b1 = 0, b2 = 0, br = 0, ph = 0, reg = 0x2b5f1 & (taps * 2 - 1) || 1, dc = 0, hold = 0, held = 0;
  for (let i = -pre; i < n; i++) {
    let w;
    if (V.mode <= 1) {
      w = V.mode === 0 ? rn() * 16384 : 0;
      if ((rn() + 1) / 2 < thr) { const a = 8192 + ((rn() + 1) / 2) * 32767; w += rn() > 0 ? a : -a; }
    } else if (V.mode === 2) {
      ph += inc;
      let ns = Math.min(64, Math.floor(ph)); ph -= Math.floor(ph);
      while (ns-- > 0) reg = (reg >>> 1) ^ (reg & 1 ? taps : 0);
      w = reg & 1 ? 12000 : -12000;
    } else {
      w = seqBit(V.sel, Math.floor(ph * L) % L); ph = (ph + inc) % 1;
    }
    let x = w;
    if (V.colr) {
      b0 = clamp(b0 * (32690 / 32768) + w * (3245 / 32768), -65535, 65535);
      b1 = clamp(b1 * (31555 / 32768) + w * (9716 / 32768), -65535, 65535);
      b2 = b2 * (18678 / 32768) + w * (17247 / 16384);
      const pk = (b0 + b1 + b2 + w * (6055 / 32768)) / 4;
      if (V.colr <= 64) x = w + (pk - w) * cf;
      else { br = clamp(br * (32580 / 32768) + w * (3480 / 32768), -65535, 65535); x = pk + (br - pk) * cf; }
    }
    const v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = clamp(2 * v1 - ic1, -150000, 150000); ic2 = clamp(2 * v2 - ic2, -150000, 150000);
    let y = (v2 + (v1 * bk - v2) * V.mix) * V.gain;
    const a = Math.abs(y);
    if (a > 24000) y = Math.sign(y) * (24000 + 8192 * sclip((a - 24000) / 16384));
    if (V.mode === 3) { dc += (y - dc) / 512; y -= dc; }
    if (V.crsh) {                                                      // CRSH: hold 1..16 samples, fewer bits
      if (--hold <= 0) { hold = 1 + Math.trunc(V.crsh / 8); const s = Math.pow(2, Math.trunc(V.crsh / 11)); held = Math.floor(y / s) * s; }
      y = held;
    }
    if (i >= 0) out[i] = y;
  }
  return out;
}
const NOISE = {
  pages: ["SRC", "MOVE"],
  defaults: [0, 64, 80, 30, 64, 0, 0, 0],
  examples: [
    { name: "WIND", e: [0, 64, 70, 100, 127, 0, 70, 0] }, { name: "RAIN", e: [1, 30, 88, 80, 64, 105, 40, 0] },
    { name: "NZ ARCADE", e: [2, 0, 127, 0, 127, 112, 0, 84] }, { name: "NZ METAL", e: [3, 0, 100, 40, 100, 32, 0, 0] },
    { name: "OCEAN", e: [0, 100, 50, 20, 0, 0, 110, 0] }, { name: "BITCRUSH", e: [0, 40, 90, 40, 64, 0, 0, 100] },
  ],
  // SRC: the source's spectrum (MODE, COLR; the register / sequence with LEN and CLK) through FREQ / RES
  osc(e, m) {
    const V = nzVals(e, m), src = nzSource(V, m);
    let dbs = FREQS.map((f, i) => dB(src[i] * colourH(f, V.colr) * nzFilterH(f, V) * V.gain));
    const top = Math.max(...dbs);                                      // drawn with its loudest at +9 dB (silent: none)
    if (top > -60) dbs = dbs.map((v) => v - top + 9);
    const fc = cutoffHz(V.cut), col = V.colr < 32 ? "WHITE" : V.colr < 96 ? "PINK" : "BROWN";
    const what = V.mode === 2 ? NZ_LONG[V.sel] : V.mode === 3 ? "SEQ " + NZ_META[V.sel] : col;
    return respPic([curveLine(dbs)], { marks: [fc], label: `${NZ_MODES[V.mode]} ${what} · ${fmtHz(fc)}` });
  },
  // MOVE: the sound in time (DENS's impulses, CRSH's steps, the register at its clock) and, at the right, FREQ over
  // the keys (TRK's slope) with DRFT's wander around it
  filter(e, m) {
    const V = nzVals(e, m), W = 0.72, lines = [];
    let pts;
    if (V.mode <= 1 && !V.crsh) {                                      // a long stretch (93 ms), as an overview
      const n = 4096, y = nzRender(V, m, n), cols = 200;
      pts = [];
      for (let c = 0; c < cols; c++) {
        let lo = 0, hi = 0;
        for (let i = Math.floor((c * n) / cols); i < Math.floor(((c + 1) * n) / cols); i++) { lo = Math.min(lo, y[i]); hi = Math.max(hi, y[i]); }
        pts.push([(c / cols) * W, 0.5 + (hi / 32768) * 0.44], [((c + 0.5) / cols) * W, 0.5 + (lo / 32768) * 0.44]);
      }
    } else {                                                           // a close look: three periods of C4, 1 : 1
      const n = V.mode >= 2 ? 504 : 400, y = nzRender(V, m, n);
      pts = Array.from(y, (v, i) => [(i / (n - 1)) * W, 0.5 + clamp(v / 32768, -1, 1) * 0.44]);
    }
    lines.push({ pts, fill: "mid" });
    // the inset: x keys C1 .. C8, y FREQ's cutoff (its log), the drift's reach as ghosts
    const X0 = 0.77, X1 = 0.99, Y0 = 0.1, Y1 = 0.9;
    const cutAt = (note, d16) => clamp((e[2] << 8) + (m.cutoff || 0) + Math.trunc(((note - 60) * 16 * e[4] * 151) / 1024) + Math.trunc((d16 * 4785) / 256), 0, 127 << 8);
    const inset = (d16) => Array.from({ length: 29 }, (_, i) => { const note = 24 + i * 3; return [lerp(X0, X1, i / 28), lerp(Y0, Y1, cutAt(note, d16) / (127 << 8))]; });
    const reach = Math.round(((16 * V.drft * V.drft) / 16129) * 16);   // up to +-16 semitones, in 1/16
    if (reach) lines.unshift({ pts: inset(reach), ghost: true }, { pts: inset(-reach), ghost: true });
    lines.unshift({ pts: [[X0, Y0], [X1, Y0], [X1, Y1], [X0, Y1], [X0, Y0]], ghost: true });
    lines.push({ pts: inset(0) });
    const what = V.mode >= 2 ? `CLK ${st(V.clk)}` : V.crsh ? `CRSH ${V.crsh}` : `DENS ${e[5]}`;
    return {
      lines, marks: [], dots: [[lerp(X0, X1, 36 / 84), lerp(Y0, Y1, cutAt(60, 0) / (127 << 8))]],
      labels: [{ text: "KEYS", x: (X0 + X1) / 2, y: 0.02, align: "center" }],
      label: `${what} · TRK ${e[4]}${V.drft ? " · DRFT " + V.drft : ""}`, grid: { cols: 8, rows: 4 },
    };
  },
};

// ---- SAMPLE --------------------------------------------------------------------------------------------------------
// the zone C4 plays in each factory set: its length (s, at its own rate), root key, loop (fractions of the zone, null:
// one-shot) and its peak envelope, 96 points, sqrt-scaled (0..63 as "0-9A-Za-z_-"). PERC: no zone at C4 (a GM kit;
// drawn: its kick, as a shape). USR1..3: what the editor uploaded
const B64 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_-";
const unpack = (s) => Array.from(s, (c) => Math.pow(B64.indexOf(c) / 63, 2));
const SMP_SETS = {
  PIANO: { sec: 1, root: 56, loop: [0.638, 1], env: "xt_-yuuxwvutuwusrppuuvvvvvvwvurrppppqrqqqqqponpppopqqopnonooppoonnlmllmmnononponnppqsrrsqqpnoppp" },
  BASS: { sec: 0.9, root: 59, loop: null, env: "fmtw__--_vzyz___xywuytywtunsuutjrlqpmpjnimjfkgifffeffdeYdcZdYcYaZTZTZYYXPXQWWVUMRKONHIFHBC854220" },
  VIBES: { sec: 1, root: 62, loop: null, env: "-wxyxtqnlfdbaYVVUSRQRQRQQPPPPPPPOPOOOOOOOOOOONNNNNNNNNNNNNNNNNNMMMMMMMMMMMMLLLKJJIHGFEDCB9754310" },
  HORNS: { sec: 0.6, root: 62, loop: null, env: "Ngdnvyyyyy_z-z-__--___zzxxxywvxvvwxwtuuokihhfdYVTQPOPNONMKIKKMLKJKKJIIHIFFEEEEEBBBA9866543221100" },
  STRGS: { sec: 0.6, root: 64, loop: null, env: "RSRXWaWhlpmnsoqsnqtwuxy_----__yvtnnmonnkgebaZYVRPONNNNONMKJJJJIIIIIIIHHHGGFEDDCCBBAA987654322110" },
  FLUTE: { sec: 0.95, root: 72, loop: [0.421, 1], env: "FIUfmoomppqssojjhfeehjjillkknpqstqllllllifjnswyywrrsrqqqpqnljkpsuxxywxxz_---_zzvtrrtwxywvtsokijh" },
  SCRCH: { sec: 0.274, root: 57, loop: null, env: "gmimpplvoinqyuxysxottjputmcysowppelbhjYYUUOSXjkflknilonrsjrvnnoylry-rqsoldJD678FBB66655411211000" },
};
const SMP_NAMES = ["PIANO", "BASS", "VIBES", "HORNS", "STRGS", "FLUTE", "SCRCH", "PERC", "USR1", "USR2", "USR3"];
const smpEnv = {};
const envOfSet = (name) => {
  if (smpEnv[name]) return smpEnv[name];
  const z = SMP_SETS[name];
  if (z) return (smpEnv[name] = { ...z, a: unpack(z.env) });
  const kick = Array.from({ length: 96 }, (_, i) => (i < 2 ? 0.6 + i * 0.4 : Math.exp(-i / 9) * 0.9 + 0.02));   // a kit's hit (a shape)
  return (smpEnv[name] = { sec: 0.35, root: 60, loop: null, a: kick, shape: true });
};
const SAMPLE = {
  pages: ["SET", "TONE"],
  defaults: [0, 0, 0, 1, 127, 0, 0, 0],
  examples: [
    { name: "GRAND PNO", e: [0, 0, 0, 1, 127, 0, 0, 0] }, { name: "UP BASS", e: [1, 0, 0, 1, 118, 0, 12, 0] },
    { name: "LOFI FLUTE", e: [5, 0, 12, 1, 100, 0, 0, 0] }, { name: "DUSTY PNO", e: [0, 0, 34, 0, 96, 0, 24, 0] },
    { name: "DEEP BASS", e: [1, -12, 0, 1, 90, 0, 40, 0] }, { name: "SCRATCH", e: [6, 0, 0, 1, 127, 0, 8, 0] },
  ],
  // SET: the zone C4 plays, in time (2 s): TUNE plays it faster / slower (shorter / longer), LOOP holds its loop
  // while the note does, BITS steps its level (12 bits off at 127)
  osc(e, m) {
    const set = SMP_NAMES[clamp(e[0], 0, SMP_NAMES.length - 1)], usr = set.startsWith("USR"), z = envOfSet(set);
    const d16 = clamp((m.pitch16 || NOTE16_C4) + clamp(e[1], -24, 24) * 16 - z.root * 16, -1536, 1536), rate = Math.pow(2, d16 / 192);
    const span = 2, dur = z.sec / rate, loop = !!e[3] && z.loop, sh = Math.trunc(clamp(e[2], 0, 127) / 10), qs = Math.pow(2, sh) / 32768;
    const N = 240, top = [], bot = [], A = z.a, n = A.length;
    const at = (u) => { const x = u * (n - 1), i = Math.floor(x); return lerp(A[i], A[Math.min(i + 1, n - 1)], x - i); };
    for (let i = 0; i <= N; i++) {
      const t = (i / N) * span;
      let u = t / dur;                                                   // the position in the zone, 0..1
      if (u > 1 && loop) u = loop[0] + ((u - loop[0]) % (loop[1] - loop[0]));
      let a = u <= 1 ? at(u) : 0;
      if (sh) a = Math.floor(a / qs) * qs + (a > 0 ? qs * 0.5 : 0);      // BITS: the level in steps (and their noise)
      const y = Math.sqrt(clamp(a, 0, 1)) * 0.44;
      top.push([i / N, 0.5 + y]); bot.push([i / N, 0.5 - y]);
    }
    const marks = [];
    if (loop) for (let k = 0; k < 6; k++) { const x = (dur * (loop[0] + k * (loop[1] - loop[0]))) / span; if (x <= 1) marks.push(x); }
    else if (dur < span) marks.push(dur / span);
    const g = z.shape || usr;
    return {
      lines: [{ pts: top, fill: "mid", ghost: g || undefined }, { pts: bot, fill: "mid", ghost: g || undefined }], marks,
      label: `${set}${usr ? " · YOURS" : ""} · ${st(clamp(e[1], -24, 24))} ST${sh ? ` · ${16 - sh} BIT` : ""}${loop ? " · LOOP" : ""}`,
      grid: { cols: 8, rows: 4 },
    };
  },
  // TONE: CUT's one-pole low-pass (y += a (x - y), a from 4000 + CUT 28767 / 127, Q15) and, at the right, DRV's curve
  filter(e, m) {
    const a = (4000 + ((clamp((e[4] << 8) + (m.cutoff || 0), 0, 127 << 8) * 28767) >> 15)) / 32768;
    const dbs = FREQS.map((f) => { const w = (2 * Math.PI * Math.min(f, FS / 2)) / FS; return dB(a / Math.hypot(1 - (1 - a) * Math.cos(w), (1 - a) * Math.sin(w))); });
    const fc = (-Math.log(1 - a) * FS) / (2 * Math.PI), drv = clamp(e[6], 0, 127), gk = 1 + (drv * 150) / 8192;
    const X0 = 0.02, X1 = 0.2, Y0 = 0.72, Y1 = 1;
    const curve = Array.from({ length: 41 }, (_, i) => { const x = -1 + i / 20, y = drv ? sclip(x * gk) : x; return [lerp(X0, X1, i / 40), lerp(Y0, Y1, (y + 1) / 2)]; });
    return {
      lines: [{ pts: [[X0, Y0], [X1, Y0], [X1, Y1], [X0, Y1], [X0, Y0]], ghost: true }, curveLine(dbs), { pts: curve }],
      labels: [{ text: "DRV", x: X1 + 0.02, y: 0.9 }], marks: [freqX(Math.min(fc, 20000))], label: `TONE ${fmtHz(Math.min(fc, 20000))}${drv ? " · DRV " + drv : ""}`, grid: { cols: 3, rows: 3, logX: true },
    };
  },
};

// ---- SLICE ---------------------------------------------------------------------------------------------------------
// BREAK (one bar of 16ths at 120 BPM, 2 s, 22.05 kHz) as the output hears it through TONE 0 / 32 / 64 / 96 / 127:
// 512-point peak envelopes, sqrt-scaled. Its AUTO slices: the hits (samples of 44100)
const BRK = [
  "XqhiamtotndhWRUXWUQILLHDBJKIFHKGGCC99ACEEFB888975768899867445674RiaaUflhkgXaQNPSQPLFIIECAGGGDFGEDAA788ACCD9777764657777756435564dkpmgefWbWPROVOWOQMLLGGIFFGBFEFEHECCBCCCBA9BCCA87886776578886657KLDDFIGEEGHECACCCBCAB9AA98888777SibdTdmjliZbPMPQSRLFHJDA9GHHBEHENOHFHKJHIIKGGDEEEECCCCCC99A99989NQXPMONHKIFGDIEIDEBBC98998969878VkehXhrmqmddUQTUWUPILMJGFIMMIKKLMGHGGHGGIIEEEGGCDEDEBDEEFFECCCCBdkpmgfgWbVQQOVPWOQMLLGGIFFGBFDFEHECCBCCCBA9BCCA87886776578886657SRVVRNOIOLHIFJEIDGGDEADC9AB99898A9787787776787654545554455554344",
  "asikdnvqvqfiZTWZYVSLNMJFELLJGJLHHEDBABDFFFC9A9986869999978556785UjcdWgmkliZbSORUTRNHJJGECIIGEGIFECB999BCDDA887865758788757455674fnrphilZfbTVSZRZQSQONIJLIHIEIGGFIFDDDEEDCBBCECA97997987689997767OPHJKLMJHLMKHEGGFFEDECEECBBBA99ATjcdUenkmiabQNPQSQLFHJEA9GHHBEHESSLMLOQMNOPMKJJJIIHGFDFEDCDCBBBCTUcTOPPIMJHIGKGJDGCCDA9BB9A6B999WmgkZjrosoefVTVWXVSLOPLLILOPMNNMPMMJKMJMMKJLJNLIIJJKHHIIJJJIFGHFenrpiilZfZTVSZRYQSQONJJLIIIEIFGFIFDDDEEDCBBCECA97997987689997767UUXYTSRMQQMNJNJLFJJFGCGFDCDBABBADA9989A8887898765656655556665544",
  "ctjndoxtwrhkbUYabXTNONMGGMMKHKMIHEECBCEFGGC9B9A86979999978556785WldgXhommkacUQSVVTPJLKIEEIJHFHJFFCCAAABCDDA898875768788767455674hosrikmZgdVXVbTZPUSQOJLNLJJFIHHGIFEEDFEEDBBCFDBA7998987789997777RRLONNPMLNNNLHIJHHGGGEGGEDDCBAABUjceUenkmiabQNPQSQLFHJEAAGHHBEHEVUPRQSTRQRRROMKNLKJHHGIHFEFEDDDEWVdVPQQKNKHJIKHKDGCDEBACC9A7B999XnhlbltqtqffXUWXYWTNPRMOLMPROPPQQOONNPLPONLOLPOKKLMNKKLKKMMMIIJHgosrjkmagcUXVaTZPUSQOKLNLJJFJHHGIFEEDFEEDBBCFDBA7998987789997777WWYaVSSOTSOPMOLMHKLIHEIGGDECBDCBDBA99AA89989A8775766665556665554",
  "eukpfqzuxtjmdXYcdZUPQONIIMNLILNJIFFDCDEFGGCABAA8797A9A9979566885XleiZiqnmlceWTTWWUPLMLKFGJJJFHJGFDCBAACDDEA9A8876768888867565674jpsrkknaheWZXbUaQVTSQJNOMKJGJIIGJFEEDGFEDCCDFDBA7A98997789997777VRNSRPSPNPOQOJKMJJHIHFHIFEEECCBCUjceVenkmiabQNPQSQLFHJEAAGIHBEHEZXSVUVXTTUTURNMQNLKJIIKJIGGGFFEFYWdWQRRLNKIKJKHKEHDDEBACCAB7B999XnimcnurtrggXWXYYXVPQSORMOPSQRRSSOOPPQNQPOMPMQPNLNPPMLMNMPOOKJLIipsrlkmahdWZXbUZQVTSQKNOMKKGJIIGJFEEDGFEDCBDFDBA7A98997789997777ZXYaYTURVUSPOPNNJMMKHFJIHFFDDEDCDCAA9BB99989B8776767765556665554",
  "fvlrir-vyvlofZZefaVPQPOJKNOMIMNKIGFDCDEFGGCBCAA9797A9AA989667885YmejbjsonndfYVTYYUQMMLLGIJKJFIKHGDDBBACDEEB9A8986869888867566774kqsrmknbigYaZbVaSWTTRKOPNLKHJJIGKFFEEGFEDCCDFDBA8AA999788A998777XTOUTSVSPSRSQLMNLLIIIHIJGFEFDDCDUjceVenkmiabQNPRSQLFHKEAAGIHBEHEcZUXXWaWWYUXTQNSQNLKKJLKKIGHGGFFYWeWQRSLNLIKJKHKEHDDEBBDDAB8B999XnjmdousushgYWYYYYWQRUQSNPPTQSTTUPPQQRPQQQPQMRPQMORPNMMONQQPLKNIkqtrnknbifYaZbVZSWTTRKOPNKKHJIIGKGEFEGFEDCBDFDBA7AA999788A998777bXZaaTVTXWVQPQOOLMNLIGKJIGFEEFDCEDBBABB9AA89B8776767765567675554",
];
const BRK_T = [0, 32, 64, 96, 127], BRK_AUTO = [0, 5512, 11025, 16537, 19293, 22050, 24806, 27562, 33075, 38587], BRK_LEN = 44100;
let brkEnv = null;
// the envelope (linear 0..1) at TONE t, 512 points
function brkAt(t) {
  if (!brkEnv) brkEnv = BRK.map(unpack);
  t = clamp(t, 0, 127);
  let j = 0;
  while (j < 3 && t > BRK_T[j + 1]) j++;
  const k = (t - BRK_T[j]) / (BRK_T[j + 1] - BRK_T[j]);
  return brkEnv[j].map((v, i) => lerp(v, brkEnv[j + 1][i], k));
}
const SLC_SRC = ["BREAK", "USR1", "USR2", "USR3"], SLC_DIV = ["4", "8", "16", "32", "AUTO"], SLC_MODE = ["ONE", "GATE", "LOOP"];
// slice j of DIV (slc_bounds): [a, b) as fractions of the bar
function slcBounds(div, j) {
  if (div < 4) { const n = 4 << div; return [j / n, (j + 1) / n]; }
  j = Math.min(j, BRK_AUTO.length - 1);
  return [BRK_AUTO[j] / BRK_LEN, (j + 1 < BRK_AUTO.length ? BRK_AUTO[j + 1] : BRK_LEN) / BRK_LEN];
}
const slcCount = (div) => (div < 4 ? 4 << div : BRK_AUTO.length);
function slcVals(e) {
  const src = e[0] & 3, div = clamp(e[1], 0, 4), n = slcCount(div), j = ((clamp(e[2], 0, 31) % n) + n) % n;   // C4: slice START
  return { src, div, n, j, ab: slcBounds(div, j), ptch: clamp(e[3], -24, 24) };
}
const SLICE = {
  pages: ["SLCE", "PLAY"],
  defaults: [0, 2, 0, 0, 0, 0, 127, 127],
  examples: [
    { name: "BREAK 16", e: [0, 2, 0, 0, 0, 0, 127, 127] }, { name: "CHOP 8", e: [0, 1, 0, 0, 1, 0, 90, 110] },
    { name: "REVERSE", e: [0, 2, 0, -2, 0, 1, 127, 100] }, { name: "BREAK KIT", e: [0, 4, 0, 0, 0, 0, 70, 127] },
    { name: "HALF TIME", e: [0, 2, 0, -12, 0, 0, 127, 110] }, { name: "STUTTER", e: [0, 3, 0, 0, 2, 0, 127, 127] },
  ],
  // SLCE: the material (BREAK; a user slot's own audio is not in the editor) cut into DIV slices, the one C4 plays
  // (START) lit; PTCH as the tempo it plays at
  osc(e) {
    const V = slcVals(e), A = brkAt(127), N = A.length, top = [], bot = [], usr = V.src > 0;
    const sT = [], sB = [];                                             // the whole bar faint, the slice C4 plays lit
    for (let i = 0; i < N; i += 2) {
      const x = i / (N - 2), y = Math.sqrt(Math.max(A[i], A[i + 1])) * 0.44;
      top.push([x, 0.5 + y]); bot.push([x, 0.5 - y]);
      if (x >= V.ab[0] - 1e-9 && x <= V.ab[1] + 1 / N) { sT.push([x, 0.5 + y]); sB.push([x, 0.5 - y]); }
    }
    const marks = [];
    for (let k = 1; k < V.n; k++) marks.push(slcBounds(V.div, k)[0]);
    const bpm = Math.round(120 * Math.pow(2, V.ptch / 12));
    return {
      lines: [{ pts: top, ghost: true }, { pts: bot, ghost: true }, ...(usr ? [] : [{ pts: sT, fill: "mid" }, { pts: sB, fill: "mid" }])],
      bars: [{ x0: V.ab[0], x1: V.ab[1], y0: 0, y1: 1, ghost: true }], marks: V.n <= 16 ? marks : marks.filter((_, k) => k % 2 === 1),
      label: `${SLC_SRC[V.src]} · ${V.j + 1}/${V.n} · ${bpm} BPM`, grid: { cols: 0, rows: 4 },
    };
  },
  // PLAY: that slice as a note of C4 plays it, in time: PTCH's speed, MODE (ONE to its end, GATE to the note-off,
  // LOOP again while held), REV, DCAY's fade (99 % in its time), TONE's low-pass (the hats lose most)
  filter(e, m, ctx) {
    const V = slcVals(e), A = brkAt(clamp((e[7] << 8) + (m.cutoff || 0), 0, 127 << 8) / 256), N = A.length;
    const mode = clamp(e[4], 0, 2), rev = !!e[5], rate = Math.pow(2, V.ptch / 12), len = (V.ab[1] - V.ab[0]) * 2;   // s at its speed 1
    const span = 2.5 * len, off = 0.6 * span, dur = len / rate, dc = clamp(e[6], 0, 127), tau = dc < 127 ? timeMs(dc) / 1000 / 4.6 : 0;
    const rel = timeMs((ctx && ctx.p && ctx.p[P.REL]) | 0) / 1000 / 4.6;
    const at = (u) => { const x = lerp(V.ab[0], V.ab[1], rev ? 1 - u : u) * (N - 1), i = Math.floor(x); return lerp(A[i], A[Math.min(i + 1, N - 1)], x - i); };
    const K = 240, top = [], bot = [];
    for (let i = 0; i <= K; i++) {
      const t = (i / K) * span;
      let u = t / dur, a;
      if (mode === 2 && t < off) u %= 1;                                 // LOOP: again while the key is held
      else if (mode === 2) u = (off / dur) % 1 + (t - off) / dur;        // let go: on to the end of the pass
      a = u < 1 ? at(u) : 0;
      if (tau) a *= Math.exp(-t / tau);                                  // DCAY
      if (mode !== 0 && t > off) a *= Math.exp(-(t - off) / Math.max(rel, 1e-3));   // GATE, LOOP: the release
      const y = Math.sqrt(clamp(a, 0, 1)) * 0.44;
      top.push([i / K, 0.5 + y]); bot.push([i / K, 0.5 - y]);
    }
    const marks = mode === 0 ? [Math.min(1, dur / span)] : [off / span];
    return {
      lines: [{ pts: top, fill: "mid" }, { pts: bot, fill: "mid" }], marks,
      label: `${SLC_MODE[mode]}${rev ? " · REV" : ""} · ${st(V.ptch)} ST${dc < 127 ? " · DCAY " + ms(timeMs(dc)) : ""}`, grid: { cols: 8, rows: 4 },
    };
  },
};

// ---- REZO (CUERPO, 2.1) --------------------------------------------------------------------------------------------
// cuerpo_modes: PLATE's three materials, BOX's six modes, TUBE's odd / even partials, STRNG's stiffness; the Q law of
// PHYS, held down under a bow / breath / reed (CB_QHELD); a plucked or struck STRNG is PHYS's string
const CB_RATIO = [[1, 2.7559, 5.4041, 8.9331, 13.34, 18.628, 24.795, 31.836, 39.763, 48.56, 58.252, 68.799],
  [1, 1.73, 2.3301, 3.9099, 4.1101, 5.3, 6.3, 6.71, 7.34, 8.89, 10, 11.3], [1, 1.19, 1.5, 2, 2.51, 2.66, 3.01, 4, 4.25, 5.36, 6, 6.6]];
const CB_LEVEL = [[32767, 21000, 13000, 8500, 5600, 3800, 2600, 1800, 1200, 900, 600, 400], [32767, 29000, 26000, 22000, 20000, 17000, 15000, 13000, 11000, 9500, 8000, 7000],
  [32767, 26000, 15000, 29000, 15000, 15000, 12000, 9000, 9000, 6000, 6000, 4000]];
const CB_BOXR = [[1, 1.9, 2.7, 3.9, 5.2, 6.8], [1, 1.3, 1.6, 2.1, 2.5, 3]], CB_BOXL = [32767, 24000, 20000, 14000, 10000, 7000];
const CB_QHELD = [120, 44, 160, 60];
const CB_SRC = ["PLUCK", "STRKE", "BOW", "BLOW", "BUZZ"], CB_BODY = ["STRNG", "PLATE", "TUBE", "BOX"];
function rezoBody(e, m) {
  const src = ((e[0] % 5) + 5) % 5, body = ((e[1] % 4) + 4) % 4, held = src >= 2, size = clamp(e[2], 0, 127), f0 = hzOf(m);
  const touch = clamp(e[6], 0, 127);
  let brit = clamp((e[4] * 516 + (m.cutoff || 0) * 2) / 65536, 0, 1), damp = (e[3] * 516) / 65536;
  if (!held) brit = clamp(brit + (touch * (VEL - 80) * 8) / 65536, 0, 1);
  if (body === 0 && !held) {                                          // PHYS's string: STRC 0.25 .. 1 by SIZE
    const acc = clamp((touch * VEL * 4) / 65536, 0, 1), s = stringModes(f0, 0.25 + (size * 387) / 65536, withAcc(brit, acc), withAcc(damp, acc));
    return { src, body, held, brit, f0, kar: true, modes: s.modes.map((md) => ({ ...md, amp: e[5] > 0 ? 2 * Math.abs(Math.sin((Math.PI * md.n * e[5] * 516) / 65536 / 2)) / md.n : 1 / md.n })) };
  }
  let mi = 0, a = 0, mat = 0, bq = brit, str = 0.25, qcap = held ? CB_QHELD[body] : 0;
  if (body === 1) { mi = size < 64 ? 0 : 1; a = ((size < 64 ? size : size - 64) * 1040) / 65536; mat = size < 64 ? (size * 1040) / 65536 : 1; damp *= 0.55 + 0.45 * mat; bq = brit * (0.5 + mat / 2); str = 1 - mat; }
  else if (body === 2) damp *= 0.85;
  else if (body === 3) { a = (size * 516) / 65536; damp *= 0.45; str = 1; const c = 20 + damp * 128; qcap = qcap ? Math.min(qcap, c) : c; }
  const x = body === 0 ? 0.0025 + (clamp(e[5], 0, 127) * 16573645) / 4294967296 : (clamp(e[5], 0, 127) * 8454144) / 4294967296;
  const { q0, ql } = modalQ(str, bq, damp), out = [], nmax = body === 3 ? 6 : 12;
  let q = q0;
  for (let i = 0; i < nmax; i++) {
    const n = i + 1;
    let r, amp;
    if (body === 1) { r = lerp(CB_RATIO[mi][i], CB_RATIO[mi + 1][i], a); amp = (Math.cos(2 * Math.PI * x * i) * lerp(CB_LEVEL[mi][i], CB_LEVEL[mi + 1][i], a)) / 32768; }
    else if (body === 2) { r = n; amp = Math.cos(2 * Math.PI * x * i) / (n < 3 ? n : (n + 3) >> 1); if (!(n & 1)) amp *= (size * 516) / 65536; }
    else if (body === 3) { r = lerp(CB_BOXR[0][i], CB_BOXR[1][i], a); amp = (Math.cos(2 * Math.PI * x * i) * CB_BOXL[i]) / 32768; }
    else { r = n + (size * size * n * n * n) / 512 / 65536; amp = Math.sin(Math.PI * n * x) / n; }
    const mf = (f0 * r) / FS;
    if (mf >= 0.499) break;
    let qq = 1 + mf * q;
    if (qcap) qq = Math.min(qq, qcap);
    out.push({ f: mf * FS, lvl: 1 - 2 * mf, q: qq, amp, n });
    q *= ql;
  }
  const top = Math.max(...out.map((md) => Math.abs(md.amp * md.lvl)), 1e-9);
  return { src, body, held, brit, f0, modes: out.filter((md) => Math.abs(md.amp * md.lvl) >= top / 256) };
}
const REZO = {
  pages: ["BODY", "TOUCH"],
  defaults: [0, 0, 0, 80, 70, 30, 40, 0],
  examples: [
    { name: "PSALTERY", e: [1, 0, 30, 100, 80, 20, 60, 20] }, { name: "BOWED STR", e: [2, 0, 4, 110, 60, 18, 0, 30] },
    { name: "QUENA", e: [3, 2, 120, 100, 50, 10, 0, 40] }, { name: "BELL", e: [1, 1, 127, 118, 90, 10, 70, 10] },
    { name: "SLIT DRUM", e: [1, 3, 50, 100, 50, 20, 70, 20] }, { name: "REED PIPE", e: [4, 2, 0, 100, 50, 8, 0, 10] },
  ],
  // BODY: the body's modes as they ring (held sources hold their Q down while they play)
  osc(e, m) {
    const B = rezoBody(e, m), md0 = B.modes[0] || { f: B.f0, q: 1 };
    return respPic([curveLine(ringCurve(B.modes.map((md) => ({ ...md, lvl: md.lvl * (B.kar ? 1 : Math.max(Math.abs(md.amp) * 2, 0.02)) }))))], {
      marks: [B.f0], label: `${CB_SRC[B.src]} ${CB_BODY[B.body]} · RING ${ms(1000 * t60(md0.f, md0.q))}` });
  },
  // TOUCH: what the source gives each mode: POS's pattern through the exciter's low-pass (BRIT, TOUCH), AIR's noise
  filter(e, m) {
    const B = rezoBody(e, m), touch = clamp(e[6], 0, 127), air = clamp(e[7], 0, 127) / 127;
    const cut = Math.min(0.45 * FS, B.f0 * Math.pow(2, B.held ? 1 + 5 * B.brit : -1 + 7 * B.brit));
    const lvl = B.held ? ((8000 + VEL * 194) * (127 - touch)) / 127 / 32768 + 0.05 : 1;   // held: the velocity's share
    const bars = freqBars(B.modes.map((md) => ({ f: md.f, db: dB(Math.abs(md.amp) * 2 * lp2(md.f, cut, 0.7) * lvl) + 4 })));
    const lines = air > 0 ? [curveLine(FREQS.map((f) => dB(air * lvl * 0.25 * (B.held ? lp2(f, cut, 0.7) : 1))))] : [];
    return respPic(lines, { bars, marks: [B.f0], label: `BRIT ${e[4]} · TOUCH ${touch}${air ? " · AIR " + e[7] : ""}` });
  },
};

export const PHYSICAL = { PHYS, NOISE, SAMPLE, SLICE, REZO };
