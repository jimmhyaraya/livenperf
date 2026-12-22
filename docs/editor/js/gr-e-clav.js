// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// CLAV's own pictures (eng_clav.c): a struck string read by two pickups, a resonant low-pass that closes after the strike,
// the four tone switches, the hammer's snap and a drive. What a clavinet player edits: WHICH PICKUPS (and in or out of
// phase: the harmonics each choice keeps), the TONE (switch and low-pass as a response, and where it is after the strike),
// the STRIKE (the first milliseconds: snap and drive) and the BRIGHTNESS over time (how fast it fades, by how hard you
// play, the damper, an ENV or LFO wah). The common ENV (the pluck's shape) and LFO (the wah's rate) stay.
import { P, FS, clamp, frac, timeMs, lfoHz, lfoAt, cutoffHz, fmtHz, freqX, noise, noteHz, svf, FREQS, RESP_N, dbY, NOTE16_C4 } from "./gr-core.js?v=6712db22";

const F0 = noteHz(NOTE16_C4), PER = FS / F0;                              // C4, the pictures' note: 168.6 samples
const sc = (x) => Math.tanh(clamp(x, -2, 2));                              // dsp.c softclip
const PK = ["NECK", "BRDG", "BOTH", "B-N"], FT = ["BRIL", "TREB", "MED", "SOFT"];
const PK_SAY = ["ROUND", "THIN", "FULL", "HOLLOW"];
const PW_N = 1 / 3, PW_B = 0x14000000 / 4294967296;                       // osc_pulse widths: the neck's, the bridge's
const RES = 40, K = (8192 - Math.trunc((RES * 7600) / 127)) / 4096;        // tsvf_coef(&c, cut, 40): its damping
const msTxt = (x) => (x < 1000 ? Math.round(x) + " MS" : Math.round(x / 100) / 10 + " S");

// ---- the firmware's numbers -------------------------------------------------------------------------------------------
// the cutoff (0..127 << 8): 32 + (TONE + VELS by velocity - MUTE / 3) x the brightness br (1 at the strike, fading), the
// modulation (ENV, LFO), the key (C4: 0)
function cutQ8(e, vel, br, mcut = 0, pitch16 = NOTE16_C4) {
  const tone = e[2] + Math.trunc((e[6] * vel) / 127) - Math.trunc(e[7] / 3);
  return clamp((32 << 8) + ((tone * Math.round(br * 32767)) >> 7) + mcut + ((pitch16 - 960) << 3), 0, 127 << 8);
}
// the brightness's factor each 32-sample block (DEC, MUTE): ~25 .. 420 ms
const dkOf = (e) => (32767 - Math.trunc(((60 + e[7] * 4) * 128) / (8 + e[3]))) / 32768;
const brAt = (e, s) => Math.pow(dkOf(e), (s * FS) / 32);
const tauMs = (e) => (-32 / FS / Math.log(dkOf(e))) * 1000;
const pulseAt = (ph, pw) => (2 * frac(ph) - 1 - (2 * frac(ph + pw) - 1)) / 2;
const pickAt = (pk, ph) => { const n = pulseAt(ph, PW_N), b = pulseAt(ph, PW_B); return pk === 0 ? n : pk === 1 ? 2 * b : pk === 2 ? (n + 2 * b) / 2 : n - 2 * b; };

// the ENV and the LFO as they move the cutoff (voice.c: m.cutoff = lfo x LD_FLT >> 7 + env x ED_FLT >> 7, the accent
// over 110 adding env x 24 >> 7): t in s, the key held
function envAt(p, t) {
  const ta = timeMs(p[P.ATK] | 0) / 1000, td = timeMs(p[P.DEC] | 0) / 1000, sus = clamp((p[P.SUS] | 0) / 127, 0, 1);
  if (t < ta) return t / ta;
  return sus + (1 - sus) * Math.exp((-4.6 * (t - ta)) / td);
}
const LSYNC_PULSES = [0, 384, 192, 96, 48, 24, 12, 8, 6, 4, 3];
function lfoAtT(p, t, bpm, rnd) {
  const sk = p[P.LSYNC] | 0, hz = sk ? (24 / LSYNC_PULSES[clamp(sk, 1, 10)]) * (bpm / 60) : lfoHz(p[P.LRATE] | 0);
  const ph = ((p[P.LPHASE] | 0) & 127) / 128 + t * hz, fade = p[P.LFADE] ? clamp((t * 1000) / timeMs(p[P.LFADE]), 0, 1) : 1;
  let v = lfoAt(clamp(p[P.LWAVE] | 0, 0, 4), ph, rnd(Math.floor(ph)));
  if (p[P.LPOL]) v = (v + 1) / 2;
  return v * fade;
}
function mcutAt(p, t, vel, bpm, rnd) {
  const env = envAt(p, t), lfo = p[P.LD_FLT] ? lfoAtT(p, t, bpm, rnd) : 0;
  return Math.trunc((lfo * 32767 * (p[P.LD_FLT] | 0)) / 128) + Math.trunc((env * 32767 * (p[P.ED_FLT] | 0)) / 128) + (vel > 110 ? Math.trunc((env * 32767 * 24) / 128) : 0);
}
const randOf = () => { const rn = noise(11), memo = new Map(); return (c) => { if (!memo.has(c)) memo.set(c, rn()); return memo.get(c); }; };

// clav_render from the strike, sample by sample (velocity vel): the pickups, the snap, the TSVF (its g each 32 samples),
// the switch, the DC out, the drive. Returns the output and the sample where the snap ends
function run(e, m, len, vel = 100) {
  const pk = e[0] & 3, fs = e[1] & 3, drv = (4096 + e[5] * 80) / 4096, dk = dkOf(e), out = new Float32Array(len), rn = noise(5);
  let ic1 = 0, ic2 = 0, tl = 0, hp = 0, br = 1, sn = (e[4] * vel * 2) / 32768, a1 = 0, a2 = 0, a3 = 0, snapEnd = sn > 0 ? -1 : 0;
  const sn0 = sn;
  const coef = () => { const g = Math.tan((Math.PI * Math.min(cutoffHz(cutQ8(e, vel, br, m.cutoff, m.pitch16)), 0.45 * FS)) / FS); a1 = 1 / (1 + g * (g + K)); a2 = g * a1; a3 = g * a2; };
  coef();
  for (let i = 0; i < len; i++) {
    if (i && !(i & 31)) { br *= dk; coef(); }
    let s = pickAt(pk, i / PER);
    if (sn > 0) { s += rn() * 0.5 * sn; sn -= sn / 64 + 1 / 32768; if (sn < sn0 / 30 && snapEnd < 0) snapEnd = i; }   // (the mark: 30 dB down)
    const v3 = s / 2 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
    let y = v2;
    tl += (y - tl) / (fs === 3 ? 4 : 16);
    y = fs === 0 ? y - tl + tl / 4 : fs === 1 ? y - tl / 2 : fs === 2 ? y : tl;
    hp += (y - hp) / 512; y -= hp;
    out[i] = sc(y * drv);
  }
  return { out, snapEnd: snapEnd < 0 ? len : snapEnd };
}

// ---- the tone switches and the DC block as responses (one-poles, exact in z): BRIL y - 3/4 lp, TREB y - lp / 2, MED
// y, SOFT the lp (a 1/4: ~2 kHz); the lp's a 1/16 (~450 Hz); the DC out a 1/512 (~14 Hz) -------------------------------
function onePoleZ(a, f) {                                                    // a / (1 - (1 - a) z^-1) at f: [re, im]
  const w = (2 * Math.PI * f) / FS, b = 1 - a, dr = 1 - b * Math.cos(w), di = b * Math.sin(w), d = dr * dr + di * di;
  return [(a * dr) / d, (-a * di) / d];
}
function switchDb(fs) {
  return FREQS.map((f) => {
    const [lr, li] = onePoleZ(fs === 3 ? 1 / 4 : 1 / 16, f), [dr, di] = onePoleZ(1 / 512, f);
    let re, im;
    if (fs === 0) { re = 1 - 0.75 * lr; im = -0.75 * li; } else if (fs === 1) { re = 1 - 0.5 * lr; im = -0.5 * li; } else if (fs === 2) { re = 1; im = 0; } else { re = lr; im = li; }
    const hr = 1 - dr, hi = -di;                                             // the DC blocker: 1 - lp
    return 20 * Math.log10(Math.max(1e-6, Math.hypot(re * hr - im * hi, re * hi + im * hr)));
  });
}
const toneDb = (e, q8) => { const a = svf("LP", q8, RES), b = switchDb(e[1] & 3); return a.map((v, i) => v + b[i]); };
const respLine = (d, o = {}) => ({ pts: d.map((v, i) => [i / RESP_N, dbY(v)]), ...o });

// ---- the pickups' harmonics: osc_pulse is (saw(ph) - saw(ph + w)) / 2, its n-th harmonic ~ (1 - e^(i 2 pi n w)) / n --
function harm(pk, n) {
  const c = (w, g) => [g * (1 - Math.cos(2 * Math.PI * n * w)) / n, (-g * Math.sin(2 * Math.PI * n * w)) / n];
  const [nr, ni] = c(PW_N, 1), [br, bi] = c(PW_B, 2);
  const [r, i] = pk === 0 ? [nr, ni] : pk === 1 ? [br, bi] : pk === 2 ? [(nr + br) / 2, (ni + bi) / 2] : [nr - br, ni - bi];
  return Math.hypot(r, i);
}
const H_REF = harm(0, 1), NH = 12;

const pct = (v) => Math.round((v * 100) / 127) + "%";

const CLAV = {
  pages: ["TONE", "STRIKE"],
  defaults: [0, 1, 90, 50, 60, 20, 40, 0],
  examples: [
    { name: "FUNK CLAV", e: [0, 1, 90, 50, 60, 20, 40, 0], p: { [P.ATK]: 0, [P.DEC]: 86, [P.SUS]: 40, [P.REL]: 14 } },
    { name: "BRDG CLAV", e: [1, 0, 100, 40, 70, 30, 30, 0], p: { [P.ATK]: 0, [P.DEC]: 80, [P.SUS]: 30, [P.REL]: 12 } },
    { name: "QUACK CLAV", e: [3, 2, 96, 60, 50, 40, 50, 0], p: { [P.ATK]: 0, [P.DEC]: 84, [P.SUS]: 40, [P.REL]: 14 } },
    { name: "MUTED CLAV", e: [2, 3, 70, 30, 40, 10, 40, 90], p: { [P.ATK]: 0, [P.DEC]: 60, [P.SUS]: 0, [P.REL]: 8 } },
    { name: "WAH CLAV", e: [0, 0, 100, 50, 60, 30, 60, 0], p: { [P.ATK]: 0, [P.DEC]: 86, [P.SUS]: 40, [P.REL]: 14, [P.LD_FLT]: 40, [P.LRATE]: 70 } },
    { name: "DIRTY CLAV", e: [1, 0, 110, 40, 80, 100, 40, 0], p: { [P.ATK]: 0, [P.DEC]: 80, [P.SUS]: 30, [P.REL]: 12 } },
  ],
  graphs: [
    { id: "pickups", title: "PICKUPS", page: 1, why: "which pickups read the string, in or out of phase, and the harmonics each choice keeps or cancels" },
    { id: "tone", title: "TONE", page: 1, why: "the tone switch and the string's low-pass as a response at the strike, faint where DEC has taken it 300 ms later" },
    { id: "strike", title: "STRIKE", page: 2, why: "the first milliseconds of a note: the hammer's snap, the drive flattening the wave, a soft hit faint" },
    { id: "bright", title: "BRIGHTNESS", page: 2, why: "the cutoff over the first second, hard and soft hits: how VELS, MUTE and DEC shape it, and an ENV or LFO wah" },
  ],
  ghost: false,                                                             // (the ENV's reach drawn by each picture itself)
  draw: {
    // a string between its ends, the two pickups under it (filled: on; "-": against the other), the harmonics 1..12
    pickups(e) {
      const pk = e[0] & 3, onN = pk !== 1, onB = pk !== 0, sy = 0.66, xa = 0.03, xb = 0.4, nx = 0.15, bx = 0.33;
      const str = { pts: [[xa, sy], [xb, sy]] }, arc = [], arc2 = [];
      for (let i = 0; i <= 40; i++) { const u = i / 40, x = xa + (xb - xa) * u, d = 0.14 * Math.sin(Math.PI * u); arc.push([x, sy + d]); arc2.push([x, sy - d]); }
      const ends = [{ pts: [[xa, sy - 0.12], [xa, sy + 0.12]] }, { pts: [[xb, sy - 0.12], [xb, sy + 0.12]] }];
      const boxes = [{ x0: nx - 0.035, x1: nx + 0.035, y0: 0.3, y1: 0.5, fill: onN, ghost: !onN, text: "N" },
        { x0: bx - 0.035, x1: bx + 0.035, y0: 0.3, y1: 0.5, fill: onB, ghost: !onB, text: pk === 3 ? "-" : "B" }];
      const labels = [{ text: "NECK", x: nx, y: 0.26, align: "center", valign: "top", color: onN ? "text" : undefined },
        { text: "BRDG", x: bx, y: 0.26, align: "center", valign: "top", color: onB ? "text" : undefined }];
      const bars = [], x0 = 0.5, w = (1 - x0) / NH;
      for (let n = 1; n <= NH; n++) {
        const v = clamp(1 + (20 * Math.log10(Math.max(1e-6, harm(pk, n) / H_REF))) / 36, 0, 1), a = x0 + (n - 1) * w + w * 0.2, b = x0 + n * w - w * 0.2;
        bars.push({ x0: a, x1: b, y0: 0.2, y1: 0.95, ghost: true }, { x0: a, x1: b, y0: 0.2, y1: 0.2 + v * 0.75 });
        if (n === 1 || n % 3 === 0) labels.push({ text: String(n), x: (a + b) / 2, y: 0.02, align: "center" });
      }
      return { lines: [{ pts: arc, ghost: true }, { pts: arc2, ghost: true }, ...ends, str], boxes, bars, labels,
        label: `${PK[pk]} · ${PK_SAY[pk]}`, grid: { cols: 0, rows: 0 } };
    },
    // the switch x the low-pass at the strike (velocity 100); faint: 300 ms on, and where the ENV takes it at its peak
    tone(e, m, ctx) {
      const p = ctx.p || [], q0 = cutQ8(e, 100, 1, m.cutoff, m.pitch16), q3 = cutQ8(e, 100, brAt(e, 0.3), m.cutoff, m.pitch16);
      const lines = [respLine(toneDb(e, q3), { ghost: true })];
      if (p[P.ED_FLT]) lines.push(respLine(toneDb(e, cutQ8(e, 100, 1, m.cutoff + Math.trunc((32767 * p[P.ED_FLT]) / 128), m.pitch16)), { ghost: true }));
      lines.push(respLine(toneDb(e, q0), { fill: "bottom" }));
      const fc = cutoffHz(q0);
      return { lines, marks: [freqX(fc)], label: `${FT[e[1] & 3]} · ${fmtHz(fc)}`, grid: { cols: 3, rows: 3, logX: true } };
    },
    // the first ~24 ms (4 cycles of C4) at velocity 100, faint at 40; the dashed mark where the snap has died
    strike(e, m) {
      const len = Math.round(PER * 4), hard = run(e, m, len, 100), soft = run(e, m, len, 40), N = 320;
      const pts = (y) => Array.from({ length: N + 1 }, (_, i) => { const j = Math.min(len - 1, Math.round((i / N) * (len - 1))); return [i / N, clamp(0.5 + y[j] * 0.42, 0, 1)]; });
      const ceil = [{ pts: [[0, 0.92], [1, 0.92]], ghost: true }, { pts: [[0, 0.08], [1, 0.08]], ghost: true }];
      const marks = e[4] ? [clamp(hard.snapEnd / len, 0, 1)] : [];
      return { lines: [...ceil, { pts: pts(soft.out), ghost: true }, { pts: pts(hard.out), fill: "mid" }], marks,
        labels: e[4] ? [{ text: "SNAP", x: clamp(hard.snapEnd / len, 0, 1) + 0.01, y: 0.02 }] : [],
        label: `DRV ${pct(e[5])} · VEL 100 / 40`, grid: { cols: 8, rows: 4 } };
    },
    // the cutoff (log, 20 Hz .. 20 kHz up) over the first second: velocity 100, faint 127 and 40; the ENV and LFO on it
    bright(e, m, ctx) {
      const p = ctx.p || [], bpm = ctx.bpm || 120, N = 160, T = 1, rnd = randOf();
      const curve = (vel) => Array.from({ length: N + 1 }, (_, i) => {
        const t = (i / N) * T, q = cutQ8(e, vel, brAt(e, t), m.cutoff + mcutAt(p, t, vel, bpm, rnd), m.pitch16);
        return [i / N, 0.06 + freqX(cutoffHz(q)) * 0.86];
      });
      const yOf = (hz) => 0.06 + freqX(hz) * 0.86;
      return { lines: [{ pts: curve(127), ghost: true }, { pts: curve(40), ghost: true }, { pts: curve(100), fill: "bottom" }],
        labels: [{ text: "1K", x: 0.995, y: yOf(1000), align: "right", valign: "middle" }, { text: "10K", x: 0.995, y: yOf(10000), align: "right", valign: "middle" },
          { text: "1 S", x: 0.995, y: 0.02, align: "right" }],
        label: `${fmtHz(cutoffHz(cutQ8(e, 100, 1, m.cutoff)))} · ${msTxt(tauMs(e))}`, grid: { cols: 4, rows: 3 } };
    },
  },
};

export default CLAV;
