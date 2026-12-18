// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// CHIP's own pictures (eng_chip.c): its first value picks the chip. 4BIT 4B/2 8BIT 1BIT STEP are LOFI's one channel
// (eng_lofi.c: a pulse / triangle / saw / noise / 32-step wave RAM, quantised, held, a one-pole TONE; SWP VIB ARP move
// the pitch; STEP a 4-bit stepped volume envelope); SIDLP .. SIDNT are TRIO's three oscillators with RING / SYNC into
// a 12 dB SVF (eng_trio.c). Each picture asks the chip in use and draws what it plays, at C4:
//   WAVE    the chip's output, its steps (bits, rate) visible / the three oscillators' mix before the filter
//   CHIP    what is inside the chip now: source, depth, rate or volume / the three oscillators, RING and SYNC
//   FILTER  TONE's one-pole / the SVF (LP BP HP NOT) with CUT and RES
//   MOTION  the pitch over the first 400 ms (SWP, VIB, ARP's 50 Hz steps) / CUT and PW over 1 s with ENV and LFO
//   ENV     STEP: the 4-bit staircase that replaces the ADSR; the other chips the usual ADSR
import { P, FS, clamp, frac, saw, tri, noise, noteHz, NOTE16_C4, svfG, cutoffHz, FREQS, freqX, fmtHz, responseLines,
  timeMs, esyncMs, lfoHz, lfoAt, envPicture } from "./gr-core.js?v=d024f518";

const F0 = noteHz(NOTE16_C4), U32 = 4294967296, Q4 = 2184, CTL = 32;
const pct = (v) => Math.round((v * 100) / 127) + "%";
const sid = (e) => clamp(e[0] | 0, 0, 8) >= 5;
const CHIPK = ["4BIT", "4B/2", "8BIT", "1BIT", "STEP", "SIDLP", "SIDBP", "SIDHP", "SIDNT"];
const MODE = ["LP", "BP", "HP", "NOT"];
const RWAVE = ["PLS", "TRI", "SAW", "NOIS", "WRAM"];
const RARP = ["OFF", "OCT", "MAJ", "MIN"];
const WRAM_N = ["SQ50", "SQ25", "SQ12", "SINE", "TRI", "SAW", "SAW2", "BAS1", "BAS2", "ORGN", "HOLW", "VOXA", "VOXO", "VOXE", "BUZZ", "STAIR"];
const WRAM = ["FFFFFFFFFFFFFFFF0000000000000000", "FFFFFFFF000000000000000000000000", "FFFF0000000000000000000000000000",
  "89ACDEEFFFEEDCA98653211000112356", "0123456789ABCDEFFEDCBA9876543210", "00112233445566778899AABBCCDDEEFF",
  "011233455677899A5667889AABCCDEEF", "EEEFFFFFFFEEEDDC1110000000111223", "CEFFEDBA9ABDEFFEC964210000012469",
  "8BEFEDBA9AAA98778887655565421014", "8DFEDDDDCDDDDEFD8201222232222102", "8FFCA767898888878877777678985300",
  "8FEEFDDB986666778889999764220110", "7F96CFBBCCBBAA987765544334403960", "F3001222112222222222222222222222",
  "FFFFFFFFAAAAAAAA5555555500000000"];   // eng_lofi.c WRAM: 32 nibbles each, high first
const TRIO_WAVE = ["SAW3", "PLS3", "PPT", "SST", "TRI3", "S&T", "P&S", "P+N", "NOIS", "SYNC", "SYNCP", "SYNC3", "RING", "RING3", "R+S", "R+SP"];
const TW = ["OFF", "TRI", "SAW", "PLS", "NOIS", "S&T", "P&S"];
const [TOFF, TTRI, TSAW, TPLS, TNOI, TST, TPS] = [0, 1, 2, 3, 4, 5, 6], G3 = 11000, G2 = 15000, G1 = 24000;
const TRIO_SETS = [   // [w1, w2, w3], ring, sync, [g1, g2, g3] (eng_trio.c TRIO_SETS)
  [[TSAW, TSAW, TSAW], 0, 0, [G3, G3, G3]], [[TPLS, TPLS, TPLS], 0, 0, [G3, G3, G3]], [[TPLS, TPLS, TTRI], 0, 0, [G3, G3, G3 + 3000]],
  [[TSAW, TSAW, TTRI], 0, 0, [G3, G3, G3 + 3000]], [[TTRI, TTRI, TTRI], 0, 0, [G3 + 2000, G3 + 2000, G3 + 2000]],
  [[TST, TST, TTRI], 0, 0, [G3 + 3000, G3 + 3000, G3]], [[TPS, TPS, TTRI], 0, 0, [G3 + 3000, G3 + 3000, G3]],
  [[TPLS, TOFF, TNOI], 0, 0, [G2, 0, G2 - 4000]], [[TNOI, TOFF, TOFF], 0, 0, [G1, 0, 0]],
  [[TSAW, TSAW, TOFF], 0, 1, [G2 - 5000, G2 + 5000, 0]], [[TPLS, TPLS, TOFF], 0, 1, [G2 - 5000, G2 + 5000, 0]],
  [[TSAW, TSAW, TTRI], 0, 1, [G3 - 3000, G3 + 4000, G3]], [[TTRI, TOFF, TOFF], 1, 0, [G1, 0, 0]],
  [[TTRI, TOFF, TTRI], 1, 0, [G2 + 2000, 0, G2 - 3000]], [[TTRI, TSAW, TOFF], 1, 1, [G2 + 2000, G2, 0]], [[TTRI, TPLS, TOFF], 1, 1, [G2 + 2000, G2, 0]],
];
const ivs = (v) => (v > 0 ? "+" + v : String(v));
const ms = (s) => (s < 1 ? Math.round(s * 1000) + " MS" : Math.round(s * 10) / 10 + " S");

// =====================================================================================================================
// LOFI (lofi_render): its values as the firmware reads them (raw: a value left from SID mode plays as LOFI reads it)
// =====================================================================================================================
function lofi(e) {
  const chip = clamp(e[0] | 0, 0, 4), wave = e[1] | 0, stepc = chip === 4, e2 = e[2] | 0;
  const duty = stepc ? 0x20000000 * [1, 2, 4, 6][Math.trunc(e2 / 32) & 3] : Math.imul(0x20000000, 1 + Math.floor((e2 >>> 0) / 32)) >>> 0;
  const crush = stepc ? 0 : e[3] | 0, bits = chip === 2 ? 8 : chip === 3 ? 1 : 4;
  const hold = Math.max(1, 1 + Math.trunc(crush / 8) + (chip === 1 ? 1 : 0));
  const w = wave >= 0 && wave <= 4 ? wave : 0;                               // (anything else: the pulse, its default)
  const dac = w === 4 || (w === 1 && stepc) ? (bits === 1 ? 1 : 4) : crush > 64 ? Math.min(bits, 4) : bits;   // the depth
  const eff = w === 0 || w === 3 ? 1 : dac;                                  // the levels it reaches (a pulse: 2)
  const b = clamp(e[3] >> 2, 0, 31);                                         // STEP: DCY
  return { chip, w, stepc, e2, duty, crush, bits, hold, eff, dac, b, wr: WRAM[(e2 >>> 3) & 15] };
}
const dutyPct = (L) => (L.duty / U32) * 100;
const dcyName = (b) => (b ? (b <= 16 ? "D" + (b - 1) : "L" + (b - 16)) : "FIX");

// the held, quantised samples (before TONE), -1..1-ish, over `cycles` cycles of C4 after `warm` cycles
function lofiHeld(L, cycles, warm) {
  const { w, stepc, duty, crush, bits, hold, wr } = L, nib = (k) => parseInt(wr[k], 16);
  let wdc = 0;
  if (w === 4) {
    let sum = 0;
    for (let i = 0; i < 16; i++) { const hi = nib(2 * i), lo = nib(2 * i + 1); sum += bits === 1 ? ((hi >> 3) + (lo >> 3)) * 2 - 2 : hi + lo - 15; }
    wdc = bits === 1 ? Math.trunc((sum * 32767) / 32) : Math.trunc((sum * 2 * Q4) / 32);
  }
  const inc = Math.round((F0 / FS) * U32), per = FS / F0, w0 = Math.round(per * warm), tot = w0 + Math.round(per * cycles);
  let ph = 0, cnt = 0, held = 0, lfsr = 0x7fff;
  const out = [];
  for (let i = 0; i < tot; i++) {
    if (--cnt <= 0) {
      let s, q = true;
      cnt = hold;
      if (w === 1) {
        if (stepc) { const k = Math.floor(ph / 0x8000000); s = (k < 16 ? 15 - k : k - 16) * 2 * Q4 - 15 * Q4; q = false; }
        else { const t = Math.floor(ph / 32768); s = t < 65536 ? t - 32768 : 98303 - t; }
      } else if (w === 2) s = Math.floor(ph / 65536) - 32768;
      else if (w === 3) {                                                    // the LFSR steps once a cycle (1BIT: each sample)
        if (ph + inc * hold >= U32 || L.chip === 3) lfsr = (lfsr >> 1) | (((lfsr ^ (lfsr >> 1)) & 1) << 14);
        s = lfsr & 1 ? 32767 : -32768;
      } else if (w === 4) {
        const v = nib(Math.floor(ph / 0x8000000));
        s = (bits === 1 ? (v >= 8 ? 32767 : -32767) : (v * 2 - 15) * Q4) - wdc; q = false;
      } else s = (ph < duty ? 32767 : -32768) - (Math.floor(duty / 65536) - 32768);
      if (q) s = ((s + (1 << (15 - bits))) >> (16 - bits)) << (16 - bits);
      if (crush > 64) s = (s >> 12) << 12;
      held = s;
    }
    ph = (ph + inc) % U32;
    if (i >= w0) out.push(held / 32768);
  }
  return out;
}
// a held signal as a staircase: points only where it changes
function stairs(ys, x0 = 0, x1 = 1, y = (v) => v) {
  const n = ys.length, X = (i) => x0 + ((x1 - x0) * i) / n, pts = [[X(0), y(ys[0])]];
  for (let i = 1; i < n; i++) if (ys[i] !== ys[i - 1]) pts.push([X(i), y(ys[i - 1])], [X(i), y(ys[i])]);
  pts.push([x1, y(ys[n - 1])]);
  return pts;
}
// the source as an ideal wave (no bits, no hold), one cycle at phase ph
const lofiIdeal = (L, ph) => {
  const d = L.duty / U32, f = frac(ph);
  if (L.w === 1) return tri(ph);
  if (L.w === 2) return saw(ph);
  if (L.w === 4) { const v = parseInt(L.wr[Math.floor(f * 32)], 16); return (v * 2 - 15) / 15; }
  if (L.w === 3) return 0;
  return (f < d ? 1 : -1) - (2 * d - 1);
};

// the pitch over the first 400 ms (lofi_render, a control block of 32 samples): SWP's fall, VIB, the ARP's steps
function lofiPitch(e) {
  const blk = CTL / FS, nb = Math.ceil(0.4 / blk), st = [];
  const ARPS = [[0, 0, 0], [0, 12, 0], [0, 4, 7], [0, 3, 7]];
  let s3 = 0, s5 = 0, ph1 = 0;
  for (let b = 0; b <= nb; b++) {
    if (s3 < 4096) s3 += Math.trunc((e[4] | 0) / 8);
    s5++;
    const pitch = clamp(NOTE16_C4 - s3 + ARPS[e[6] & 3][Math.floor(s5 / 28) % 3] * 16, 0, 2047);
    const vib = e[5] ? ((((Math.trunc(Math.sin((2 * Math.PI * ph1) / U32) * 32767) >> 8) * e[5]) >> 4) >> 4) / 4096 : 0;
    ph1 = (ph1 + 0x01000000) % U32;
    st.push((pitch - NOTE16_C4) / 16 + 12 * Math.log2(Math.max(0.01, 1 + vib)));
  }
  return st;
}
const stY = (s) => clamp(0.62 + Math.sign(s) * Math.sqrt(Math.abs(s)) * 0.0866, 0.03, 0.97);   // +12 st near the top

// the STEP envelope (lofi_amp): 240 Hz frames; every (period + 1) frames one step down; a loop starts again at 15
const stepPeriod = (b) => (b <= 16 ? b - 1 : b - 16);
function stepVols(b, frames) {
  let vol = 15, div = stepPeriod(b) & 15;
  const out = [];
  for (let f = 0; f < frames; f++) {
    out.push(b ? vol : 15);
    if (!b) continue;
    if (div) div--;
    else { div = stepPeriod(b); if (vol) vol--; else if (b > 16) vol = 15; }
  }
  return out;
}

// =====================================================================================================================
// TRIO (trio_render): the three oscillators of the set at C4 (INT2 / INT3, DTN 250 ms in, PW), each and their mix
// =====================================================================================================================
function trio(e, m) {
  const set = TRIO_SETS[e[1] & 15], [w1, w2, w3] = set[0], ring = set[1], sync = set[2], g = set[3].map((x) => x / 32768);
  const duty = clamp(((e[7] | 0) << 8) + m.shape - (64 << 8), 768, 32000), pw = duty * 131072, pdc = 2 * duty - 32768, psm = 32768 - ((duty * duty) >> 15);
  const st = (semi, ct) => (clamp(NOTE16_C4 + semi * 16, 0, 2047) - NOTE16_C4) / 16 + ct / 100;   // (trio_inc clamps)
  const dt = e[4] | 0, i2 = st(e[2] | 0, 0), i3 = st(e[3] | 0, 0);
  const r2 = Math.pow(2, (i2 + dt / 100) / 12), r3 = Math.pow(2, (i3 - dt / 100) / 12);
  const o2 = 0x1c000000 / U32 + 0.25 * F0 * (r2 - Math.pow(2, i2 / 12)), o3 = 0x38000000 / U32 + 0.25 * F0 * (r3 - Math.pow(2, i3 / 12));
  const rn = noise(5), nz = Array.from({ length: 256 }, rn);
  const osc = (w, ph, k) => {
    const u = Math.floor(frac(ph) * U32) >>> 0;
    switch (w) {
      case TTRI: return tri(ph);
      case TSAW: return saw(ph);
      case TPLS: return ((u < pw ? 32767 : -32768) - pdc) / 32768;
      case TNOI: return nz[(Math.floor(ph * 16) + k * 97) & 255];          // a new value 16 times a cycle
      case TST: { const t16 = ((u & 0x80000000 ? ~u >>> 0 : u) >>> 15) & 0xffff; return (((u >>> 16) & t16) - 16384) / 32768; }
      case TPS: return ((u >= pw ? u >>> 16 : 0) - psm) / 32768;
      default: return 0;
    }
  };
  const f1 = (ph) => (ring ? tri(ph) * (frac(ph * r3 + o3) >= 0.5 ? -1 : 1) : osc(w1, ph, 1));
  const f2 = (ph) => osc(w2, sync ? frac(ph) * r2 : ph * r2 + o2, 2);
  const f3 = (ph) => osc(w3, ph * r3 + o3, 3);
  const mix = (ph) => {
    const s = f1(ph) * g[0] + f2(ph) * g[1] + f3(ph) * g[2], a = Math.abs(s * 32768);   // the input's soft knee
    return a > 16000 ? (Math.sign(s) * (16000 + Math.tanh((a - 16000) * 2 / 32768) * 32767 / 2)) / 32768 : s;
  };
  const sq3 = (ph) => (frac(ph * r3 + o3) >= 0.5 ? -1 : 1);   // RING reads osc 3's top phase bit
  return { set, w: [w1, w2, w3], ring, sync, g, f: [f1, f2, f3], sq3, mix, iv: [0, i2, i3], duty: duty / 32768, pls: [w1, w2, w3].some((w) => w === TPLS || w === TPS) };
}
const sidCycles = (T) => (T.g[1] && T.iv[1] < -12) || ((T.g[2] || T.ring) && T.iv[2] < -12) ? 4 : 2;
// TRIO's SVF: damping 2 .. 0.25 by RES, out LP / BP (x 1400 / 1024) / HP / notch
function trioResp(mode, cut, res) {
  const g = svfG(cut), k = (8192 - Math.trunc((clamp(res, 0, 127) * 7168) / 127)) / 4096;
  return FREQS.map((f) => {
    const w = Math.tan((Math.PI * Math.min(f, FS * 0.4999)) / FS) / g, den = Math.hypot(1 - w * w, k * w);
    return 20 * Math.log10(Math.max([1, (1400 / 1024) * w, w * w, Math.abs(1 - w * w)][mode] / den, 1e-6));
  });
}

// the sound's ENV and LFO over time (voice.c: env_tick, track_lfo_tick), for MOTION in SID mode
const LSYNC_PULSES = [0, 384, 192, 96, 48, 24, 12, 8, 6, 4, 3];
function modOverTime(p, bpm, span, n) {
  const tm = (v) => (p[P.ESYNC] ? esyncMs(v, bpm) : timeMs(v)) / 1000;
  const ta = tm(p[P.ATK] | 0), td = tm(p[P.DEC] | 0), sus = clamp((p[P.SUS] | 0) / 127, 0, 1);
  const sk = p[P.LSYNC] | 0, hz = sk ? (24 / LSYNC_PULSES[clamp(sk, 1, 10)]) * (bpm / 60) : lfoHz(p[P.LRATE] | 0);
  const fade = p[P.LFADE] ? timeMs(p[P.LFADE]) / 1000 : 0, ph0 = ((p[P.LPHASE] | 0) & 127) / 128, rn = noise(3);
  const out = [];
  let cyc = -1, r = 0;
  for (let i = 0; i <= n; i++) {
    const t = (i / n) * span, ph = ph0 + t * hz, c = Math.floor(ph);
    if (c !== cyc) { cyc = c; r = rn(); }
    let l = lfoAt(clamp(p[P.LWAVE] | 0, 0, 4), ph, r);
    if (p[P.LPOL]) l = (l + 1) / 2;
    if (fade) l *= clamp(t / fade, 0, 1);
    const env = t < ta ? t / ta : sus + (1 - sus) * Math.exp((-4.6 * (t - ta)) / td);
    out.push({ t, env, lfo: l });
  }
  return out;
}

// =====================================================================================================================
// the pictures
// =====================================================================================================================
function waveSid(e, m) {
  const T = trio(e, m), cyc = sidCycles(T), N = 400, y = Array.from({ length: N + 1 }, (_, i) => T.mix((i / N) * cyc));
  const k = 0.44 / Math.max(0.75, ...y.map(Math.abs));
  const ints = [1, 2].filter((i) => T.g[i] || (i === 2 && T.ring)).map((i) => ivs(T.iv[i]));
  return { lines: [{ pts: y.map((v, i) => [i / N, 0.5 + v * k]), fill: "mid" }], grid: { cols: 4 * cyc, rows: 4 },
    label: `${TRIO_WAVE[e[1] & 15]}${ints.length ? " · " + ints.join(" ") + " ST" : ""}${T.pls ? " · PW " + Math.round(T.duty * 100) + "%" : ""}` };
}
function waveLofi(e) {
  const L = lofi(e), nz = L.w === 3, cyc = nz ? 16 : 2, ys = lofiHeld(L, cyc, nz ? 300 : 3);
  const pk = Math.max(1.05, ...ys.map(Math.abs)), k = 0.44 / pk, Y = (v) => 0.5 + v * k, lines = [];
  if (!nz && (L.hold > 1 || L.eff > 1) && L.w !== 4 && !(L.w === 1 && L.stepc))   // the source without bits and hold
    lines.push({ pts: Array.from({ length: 201 }, (_, i) => [i / 200, Y(lofiIdeal(L, (i / 200) * cyc))]), ghost: true });
  lines.push({ pts: stairs(ys, 0, 1, Y), fill: "mid" });
  const what = L.w === 4 ? WRAM_N[(L.e2 >>> 3) & 15] : L.w === 0 ? Math.round(dutyPct(L) * 10) / 10 + "%" : "";
  const lv = L.w === 0 || L.w === 3 ? "" : ` · ${2 ** L.eff} LV`;
  return { lines, grid: { cols: 4 * cyc > 16 ? 16 : 4 * cyc, rows: 4 },
    label: `${CHIPK[L.chip]} · ${RWAVE[L.w]}${what ? " " + what : ""}${lv}${L.hold > 1 ? ` · 1/${L.hold} RATE` : ""}` };
}

// CHIP: three rows and the way out. Rows at y 0.83 / 0.5 / 0.17: a box, a small picture, a word; the output box right
const ROWS = [0.83, 0.5, 0.17], BH = 0.12, BX0 = 0.06, BX1 = 0.3, MX0 = 0.33, MX1 = 0.56, TX = 0.59, BUS = 0.77;
const mini = (f, c, amp = 1, n = 64, cyc = 2) => Array.from({ length: n + 1 }, (_, i) => [MX0 + ((MX1 - MX0) * i) / n, clamp(c + f((i / n) * cyc) * 0.1 * amp, c - 0.12, c + 0.12)]);
function chipSid(e, m) {
  const T = trio(e, m), cyc = sidCycles(T), boxes = [], lines = [], labels = [];
  ROWS.forEach((c, i) => {
    const on = T.g[i] > 0, mod = i === 2 && T.ring;
    boxes.push({ x0: BX0, x1: BX1, y0: c - BH, y1: c + BH, text: on ? TW[T.w[i]] : mod ? "MOD" : "OFF", ghost: !on && !mod });
    labels.push({ text: String(i + 1), x: 0.025, y: c, align: "center", valign: "middle" });
    if (on || mod) lines.push({ pts: mini(on ? T.f[i] : T.sq3, c, on ? T.g[i] / 0.55 : 0.8, 96, cyc), ghost: !on });
    const tag = i === 0 ? (T.ring && T.sync ? "R+S" : T.ring ? "RING" : T.sync ? "SYNC" : "") : on || mod ? ivs(T.iv[i]) : "";
    if (tag) labels.push({ text: tag, x: TX, y: c, align: "left", valign: "middle", color: i === 0 ? "line" : "text" });
    if (on) lines.push({ pts: [[0.72, c], [BUS, c]], ghost: true });
  });
  lines.push({ pts: [[BUS, ROWS[0]], [BUS, ROWS[2]]], ghost: true }, { pts: [[BUS, 0.5], [0.8, 0.5]], ghost: true });
  boxes.push({ x0: 0.8, x1: 0.99, y0: 0.2, y1: 0.8, fill: true, text: MODE[clamp(e[0] | 0, 5, 8) - 5] });
  return { lines, boxes, labels, grid: { cols: 0, rows: 0 } };
}
function chipLofi(e) {
  const L = lofi(e), [c1, c2, c3] = ROWS, lines = [], labels = [];
  const src = L.w === 4 ? "WRAM" : RWAVE[L.w];
  const rn = noise(9), nzv = Array.from({ length: 40 }, rn);
  const f1 = L.w === 3 ? (ph) => nzv[Math.floor(ph * 8) % 40] : (ph) => lofiIdeal(L, ph) / (L.w === 0 ? 1.8 : 1);
  lines.push({ pts: mini(f1, c1, 1, L.w === 4 ? 128 : 64) });
  const lv = 2 ** L.dac, q = (v) => (lv >= 64 ? v : Math.round(((v + 1) / 2) * (lv - 1)) / (lv - 1) * 2 - 1);
  lines.push({ pts: mini((ph) => q(2 * frac(ph / 2) - 1), c2, 1, 128, 2) });
  let t3, txt3;
  if (L.stepc) {
    const vs = stepVols(L.b, 64 * (stepPeriod(L.b) + 1) || 64);
    lines.push({ pts: stairs(vs.map((v) => v / 15 * 2 - 1), MX0, MX1, (v) => c3 + v * 0.1) });
    t3 = "VOL"; txt3 = dcyName(L.b);
  } else {
    const st = Math.max(2, Math.round(32 / L.hold));
    lines.push({ pts: mini((ph) => Math.sin(2 * Math.PI * Math.floor(frac(ph) * st) / st), c3, 1, 160, 1) });
    t3 = "RATE"; txt3 = L.hold > 1 ? "1/" + L.hold : "FULL";
  }
  const boxes = [{ x0: BX0, x1: BX1, y0: c1 - BH, y1: c1 + BH, text: src }, { x0: BX0, x1: BX1, y0: c2 - BH, y1: c2 + BH, text: L.dac + " BIT" },
    { x0: BX0, x1: BX1, y0: c3 - BH, y1: c3 + BH, text: t3 }, { x0: 0.8, x1: 0.99, y0: 0.2, y1: 0.8, fill: true, text: "TONE" }];
  const w1 = L.w === 4 ? WRAM_N[(L.e2 >>> 3) & 15] : L.w === 0 ? Math.round(dutyPct(L)) + "%" : "";
  if (w1) labels.push({ text: w1, x: TX, y: c1, align: "left", valign: "middle", color: "text" });
  labels.push({ text: txt3, x: TX, y: c3, align: "left", valign: "middle", color: "text" });
  const cx = (BX0 + BX1) / 2;                                                // in series: down, then out
  lines.push({ pts: [[cx, c1 - BH], [cx, c2 + BH]], ghost: true }, { pts: [[cx, c2 - BH], [cx, c3 + BH]], ghost: true },
    { pts: [[0.72, c3], [BUS, c3], [BUS, 0.5], [0.8, 0.5]], ghost: true });
  return { lines, boxes, labels, grid: { cols: 0, rows: 0 } };
}

function filterSid(e, m) {
  const mode = clamp(e[0] | 0, 5, 8) - 5, cut = clamp(((e[5] | 0) << 8) + m.cutoff, 0, 127 << 8), fc = cutoffHz(cut);
  return { lines: responseLines(trioResp(mode, cut, e[6] | 0)), marks: [freqX(fc)], grid: { cols: 3, rows: 3, logX: true },
    label: `${MODE[mode]} ${fmtHz(fc)} · RES ${pct(clamp(e[6] | 0, 0, 127))}` };
}
// TONE: lp += (held - lp) k, k = lpk / 32768: H = k / (1 - (1 - k) z^-1)
function filterLofi(e, m) {
  const lpk = Math.min(32767, 3000 + ((e[7] | 0) << 8) + Math.max(0, m.cutoff)), k = lpk / 32768;
  const dbs = FREQS.map((f) => { const w = (2 * Math.PI * Math.min(f, FS / 2)) / FS, a = 1 - k; return 20 * Math.log10(k / Math.hypot(1 - a * Math.cos(w), a * Math.sin(w))); });
  const fc = (-Math.log(1 - Math.min(k, 0.9999)) * FS) / (2 * Math.PI), open = fc > 16000;
  return { lines: responseLines(dbs), marks: open ? [] : [freqX(fc)], grid: { cols: 3, rows: 3, logX: true }, label: "TONE " + (open ? "OPEN" : fmtHz(fc)) };
}

function motionLofi(e) {
  const st = lofiPitch(e), n = st.length - 1, pts = st.map((s, i) => [i / n, stY(s)]);
  const sw = Math.trunc((e[4] | 0) / 8), ar = e[6] & 3;
  const lines = [{ pts: [[0, stY(0)], [1, stY(0)]], ghost: true }];
  if (ar) for (const s of ar === 1 ? [12] : ar === 2 ? [4, 7] : [3, 7]) lines.push({ pts: [[0, stY(s)], [1, stY(s)]], ghost: true });
  lines.push({ pts, fill: "bottom" });
  const parts = [sw ? `SWP -${Math.round(sw / 16 / (CTL / FS))} ST/S` : "", e[5] ? "VIB " + pct(e[5]) : "", ar ? "ARP " + RARP[ar] : "", "400 MS"];
  return { lines, grid: { cols: 8, rows: 4 }, marks: [], label: parts.filter(Boolean).join(" · ") };
}
function motionSid(e, m, ctx) {
  const p = ctx.p || [], N = 160, mod = modOverTime(p, ctx.bpm || 120, 1, N), T = trio(e, m);
  const q = (v) => Math.trunc(32767 * v);
  const cut = mod.map((s) => clamp(((e[5] | 0) << 8) + ((q(s.lfo) * (p[P.LD_FLT] | 0)) >> 7) + ((q(s.env) * (p[P.ED_FLT] | 0)) >> 7), 0, 127 << 8) / (127 << 8));
  const pw = mod.map((s) => clamp(((e[7] | 0) << 8) + ((q(s.lfo) * (p[P.LD_SHP] | 0)) >> 7) + ((q(s.env) * (p[P.ED_SHP] | 0)) >> 7), 768, 32000) / 32768);
  const Y = (v) => 0.04 + v * 0.9, X = (i) => i / N;
  const lc = { pts: cut.map((v, i) => [X(i), Y(v)]), fill: "bottom" }, lp = { pts: pw.map((v, i) => [X(i), Y(v)]), ghost: !T.pls };
  const lab = (t, v, up) => ({ text: t, x: 0.985, y: clamp(Y(v) + (up ? 0.1 : -0.1), 0.1, 0.9), align: "right", valign: "middle", color: t === "CUT" ? "line" : "text" });
  const a = cut[N], b = pw[N], near = T.pls && Math.abs(a - b) < 0.2;          // (words above the line, or apart)
  return { lines: [lp, lc], grid: { cols: 4, rows: 4 }, marks: [],
    labels: [lab("CUT", a, near ? a >= b : a < 0.8), ...(T.pls ? [lab("PW", b, near ? b > a : b < 0.8)] : [])],
    label: `${T.pls ? "PW " + pct(clamp(e[7] | 0, 0, 127)) + " · " : ""}DTN ${e[4] | 0} CT · 1 S` };
}

// ENV: STEP's staircase (the ADSR only gates it: after the note-off it runs on until REL has fallen), else the ADSR
function envChip(e, m, ctx) {
  const p = ctx.p || [];
  if (sid(e) || (e[0] | 0) !== 4) return envPicture(p, { bpm: ctx.bpm || 120 });
  const b = clamp(e[3] >> 2, 0, 31), per = (stepPeriod(b) + 1) / 240, rel = (p[P.ESYNC] ? esyncMs(p[P.REL] | 0, ctx.bpm || 120) : timeMs(p[P.REL] | 0)) / 1000;
  const one = b >= 1 && b <= 16, tOff = !b ? 0.4 : one ? Math.max(0.12, per * 16 * 1.08) : Math.min(1.5, per * 16 * 2.5);
  const tot = tOff + (one ? 0.05 : Math.min(rel, 1) + 0.04), nf = Math.ceil(tot * 240), vs = stepVols(b, nf);
  const ys = vs.map((v, f) => (!one && f / 240 >= tOff + rel ? 0 : v));   // (a one-shot stays at 0 by itself)
  const pts = stairs(ys.concat([0]), 0.02, 0.98, (v) => (v / 15) * 0.9), xo = 0.02 + 0.96 * (tOff / (nf / 240));
  return { lines: [{ pts, fill: "bottom" }], marks: one ? [] : [xo], grid: { cols: 8, rows: 4 },
    labels: one ? [] : [{ text: "OFF", x: xo - 0.01, y: 0.04, align: "right", valign: "bottom" }],
    label: `STEP · ${dcyName(b)} · ${!b ? "HELD" : one ? ms(per * 15) : "LOOP " + ms(per * 16)}` };
}

const CHIP = {
  pages: ["CHIP", "MOTN"],
  defaults: [0, 0, 64, 0, 0, 0, 0, 127],
  examples: [   // eng_chip.c CHIP_PRESETS: {A D S R}, fenv = ENV > FLT, XP
    { name: "GAME LEAD", e: [0, 0, 32, 0, 0, 20, 0, 127], p: { [P.ATK]: 0, [P.DEC]: 60, [P.SUS]: 90, [P.REL]: 30 } },
    { name: "8BIT ARP", e: [2, 0, 96, 0, 0, 0, 2, 110], p: { [P.ATK]: 0, [P.DEC]: 60, [P.SUS]: 80, [P.REL]: 40 } },
    { name: "WAVE LEAD", e: [0, 4, 40, 0, 0, 40, 0, 120], p: { [P.ATK]: 2, [P.DEC]: 60, [P.SUS]: 100, [P.REL]: 30, [P.GLIDE]: 30 } },
    { name: "CHIP NOISE", e: [2, 3, 64, 0, 90, 0, 0, 127], p: { [P.ATK]: 0, [P.DEC]: 55, [P.SUS]: 0, [P.REL]: 24 } },
    { name: "FAT BASS", e: [5, 0, 0, -12, 9, 72, 45, 64], p: { [P.ATK]: 0, [P.DEC]: 64, [P.SUS]: 80, [P.REL]: 25, [P.ED_FLT]: 40 } },
    { name: "PULSE PAD", e: [5, 1, 0, 12, 20, 70, 10, 30], p: { [P.ATK]: 60, [P.DEC]: 90, [P.SUS]: 115, [P.REL]: 85, [P.LD_SHP]: 25, [P.LRATE]: 30 } },
  ],
  graphs: [
    { id: "wave", title: "WAVE", page: 1, wide: true, why: "the chip's output at C4: its steps (bit depth, held rate) on LOFI chips, the three oscillators' mix before the filter on SID" },
    { id: "chip", title: "CHIP", page: 1, why: "what the chosen chip is made of now: source, depth and rate (or STEP volume), or SID's three oscillators with their intervals, RING and SYNC" },
    { id: "filter", title: "FILTER", page: 2, why: "TONE's one-pole low pass on LOFI chips, the SID filter (LP BP HP NOT) with CUT and RES" },
    { id: "motion", title: "MOTION", page: 2, why: "how the sound moves after the note: the pitch's sweep, vibrato and 50 Hz arpeggio, or on SID the cutoff and pulse width under ENV and LFO" },
    { id: "env", title: "ENV", page: 0, h: 132, color: "#E3CF5C", why: "the volume: STEP's 4-bit staircase that replaces the ADSR, the ADSR on the other chips" },
  ],
  draw: {
    wave: (e, m) => (sid(e) ? waveSid(e, m) : waveLofi(e)),
    chip: (e, m) => (sid(e) ? chipSid(e, m) : chipLofi(e)),
    filter: (e, m) => (sid(e) ? filterSid(e, m) : filterLofi(e, m)),
    motion: (e, m, ctx) => (sid(e) ? motionSid(e, m, ctx) : motionLofi(e)),
    env: envChip,
  },
};
export default CHIP;
