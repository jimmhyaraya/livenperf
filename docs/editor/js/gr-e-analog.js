// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// ANALOG's own pictures (firmware/src/eng_analog.c): two band-limited oscillators (SAW SQR TRI SIN PWM, SYNC, SUB),
// noise, a drive that leans towards a soft clip, Simper's trapezoidal SVF (LP / BP / HP by the sound's TYPE) whose
// cutoff is CUT << 8 + the ENV / LFO's m.cutoff + KTR's key tracking. What a musician of this engine needs to see:
//   OSC    the two oscillators mixed (DTN MIX NOIS, and DRV: what goes into the filter), a ghost half a beat later
//   BEAT   the slow pulse two detuned oscillators make (its speed and depth: the "fat" of DTN and MIX)
//   FILTER the SVF's response with the note's partials under it: what of the oscillators the filter lets by
//   KEYS   the cutoff across the keyboard against the notes themselves (KTR, at most ~0.42 octave an octave)
//   DRIVE  the drive's curve, where the mix's peaks fall on it
// A faithful picture of what plays, not a simulation of it. The ENV and LFO pictures are the common ones (graphs.js).
import { P, clamp, lerp, frac, saw, sine, tri, pulse, sampleWave, svf, cutoffHz, responsePicture, fmtHz, tanh2,
  noise, NOTE16_C4, noteHz, RESP_N, F_HI, freqX, dbY, waveLines } from "./gr-core.js?v=3eece782";

const WAVES = ["SAW", "SQR", "TRI", "SIN", "PWM", "SYNC", "SUB"];
const W_SYNC = 5, W_SUB = 6;
const q15 = (v) => (clamp(v, 0, 127) * 258) / 32768;                         // a value as the engine's Q15 level (v * 258)
const pct = (v) => Math.round((clamp(v, 0, 127) * 100) / 127);
const pwOf = (m) => clamp(0.5 + ((m.shape - (64 << 8)) * 32768) / 4294967296, 0, 1);   // 0x80000000 + (shape - 64 << 8) << 15
const pitchOf = (m) => m.pitch16 || NOTE16_C4;

// OSC 2 against OSC 1, as a ratio of frequencies: DTN cents (SUB an octave below; SYNC 3/16 semitone a step, SHP sweeping)
function ratio2(e, m) {
  const wave = clamp(e[0], 0, 6), det = clamp(e[1], 0, 127);
  if (wave === W_SYNC) return Math.pow(2, (det * 3 + ((m.shape - (64 << 8)) * 3) / 256) / 192);
  const r = det ? Math.pow(2, det / 1200) : 1;
  return wave === W_SUB ? r / 2 : r;
}
// the oscillators' sum before the filter (analog_body): f(ph, off) with ph OSC 1's phase in cycles, off OSC 2's offset
// (the note starts it a quarter turn on: ph[1] = ph[0] + 0x40000000); exact: OSC 2 at its whole ratio (for partials)
function oscMix(e, m, { exact = false, drive = true, nz = true, part = 0 } = {}) {
  const wave = clamp(e[0], 0, 6), m2 = q15(e[2]), m1 = 1 - m2, pw = pwOf(m);
  const r2 = exact ? (wave === W_SUB ? 0.5 : wave === W_SYNC ? ratio2(e, m) : 1) : ratio2(e, m);
  const one = [saw, (x) => pulse(x, 0.5), tri, sine, (x) => pulse(x, pw), saw, saw][wave];
  const two = wave === W_SUB ? (x) => pulse(x, 0.5) : one;
  const rn = noise(3), na = nz ? (clamp(e[3], 0, 127) * 200) / 32768 : 0, drv = drive ? clamp(e[6], 0, 127) : 0;
  return (ph, off = 0.25) => {
    const a = one(ph);
    const b = wave === W_SYNC ? saw(frac(ph) * r2) : two(ph * r2 + off);     // SYNC: OSC 2 restarts with OSC 1
    if (part === 1) return a;
    if (part === 2) return b;
    let s = m2 ? a * m1 + b * m2 : a;
    if (na) s += rn() * 0.5 * na;
    return drive ? driveOf(drv)(s) : s;
  };
}
// DRV (analog_body): s + (softclip(s x 1..4) - s) x DRV, the soft clip tanh up to 2 and held there (dsp.c softclip)
const driveOf = (drv) => {
  const gain = 1 + (drv * 768) / 32768, dw = (drv * 258) / 32768;
  return (s) => (drv ? s + (tanh2((s * gain) / 2) - s) * dw : s);
};
// the beat: OSC 2 slides past OSC 1 at f0 x (r - 1) cycles a second (SUB: of its own, half, pitch)
const beatHz = (e, m) => {
  const wave = clamp(e[0], 0, 6);
  if (wave === W_SYNC || !e[1] || !e[2]) return 0;
  return noteHz(pitchOf(m)) * (wave === W_SUB ? 0.5 : 1) * (Math.pow(2, clamp(e[1], 0, 127) / 1200) - 1);
};

// ---- the partials under the response (a DFT of the mix over 4 cycles of the note) -----------------------------------
const DFT_N = 512, COS = Float64Array.from({ length: DFT_N }, (_, i) => Math.cos((2 * Math.PI * i) / DFT_N));
function partials(f, f0, cycles = 4) {
  const y = Float64Array.from({ length: DFT_N }, (_, i) => f((i / DFT_N) * cycles)), out = [];
  for (let k = 1; k < DFT_N / 2; k++) {
    const hz = (k * f0) / cycles;
    if (hz > F_HI) break;
    let re = 0, im = 0;
    for (let i = 0, j = 0; i < DFT_N; i++, j = (j + k) & (DFT_N - 1)) { re += y[i] * COS[j]; im += y[i] * COS[(j + (DFT_N * 3) / 4) & (DFT_N - 1)]; }
    const a = (2 * Math.hypot(re, im)) / DFT_N;
    if (a > 2e-3) out.push([hz, a]);
  }
  return out;
}
const dbAt = (dbs, hz) => { const u = freqX(hz) * RESP_N, i = Math.min(RESP_N - 1, Math.floor(u)); return lerp(dbs[i], dbs[i + 1], u - i); };
function stemLine(parts, dbs) {                                    // thin stems: each partial as the filter leaves it
  const pts = [[0, 0]];
  for (const [hz, a] of parts) {
    const y = dbY(20 * Math.log10(a) + dbAt(dbs, hz)), x = freqX(hz);
    if (y > 0.01) pts.push([x, 0], [x, y], [x, 0]);
  }
  pts.push([1, 0]);
  return { pts, ghost: true };
}
// the cutoff as analog_body sums it (0..127 << 8): CUT, the ENV / LFO, KTR x (pitch16 - C4) >> 4
const cutOf = (e, m, p16 = pitchOf(m)) => (clamp(e[4], 0, 127) << 8) + m.cutoff + ((clamp(e[7], 0, 127) * (p16 - 60 * 16)) >> 4);

// ---- the pictures -----------------------------------------------------------------------------------------------------
function oscPic(e, m) {
  const wave = clamp(e[0], 0, 6), f = oscMix(e, m), y = sampleWave((ph) => f(ph, 0.25), 2);
  let ghost = null;
  if (wave === W_SYNC) ghost = sampleWave(oscMix(e, m, { part: 1 }), 2);              // OSC 1, the one that restarts it
  else if (wave === W_SUB && e[2]) ghost = sampleWave(oscMix(e, m, { part: 2 }), 2);  // the sub alone
  else if (beatHz(e, m)) ghost = sampleWave((ph) => f(ph, 0.75), 2);                  // half a beat on: OSC 2 against
  const name = wave === W_SYNC ? `SYNC +${(Math.log2(ratio2(e, m)) * 12).toFixed(1)} ST` : wave === W_SUB ? `SAW · SUB ${pct(e[2])}%`
    : WAVES[wave] + (wave === 4 ? ` ${Math.round(pwOf(m) * 100)}%` : "") + (e[2] ? ` ×2 · ${e[1]} CT` : "");
  return { lines: waveLines(y, { ghosts: ghost ? [ghost] : [] }), label: name + (e[3] ? " · NZ" : ""), grid: { cols: 8, rows: 4 } };
}

// BEAT: the level of the note's fundamental (what the ear hears swell and fade: the low partials beat slowest and
// deepest) as OSC 2 slides past OSC 1, over 2 s from the note's start (OSC 2 a quarter turn on); NOIS fuzzes it
const SPAN_S = 2;
function beatPic(e, m) {
  const wave = clamp(e[0], 0, 6), f = oscMix(e, m, { drive: false, nz: false, exact: true }), hz = beatHz(e, m);
  const cyc = wave === W_SUB ? 2 : 1, M = 64, lv = new Float64Array(65);
  for (let j = 0; j <= 64; j++) {                                                   // the fundamental at each offset of OSC 2
    let re = 0, im = 0;
    for (let i = 0; i < M; i++) { const v = f((i / M) * cyc, 0.25 + j / 64), w = (2 * Math.PI * i * cyc) / M; re += v * Math.cos(w); im += v * Math.sin(w); }
    lv[j] = (2 * Math.hypot(re, im)) / M;
  }
  const top = Math.max(0.05, ...lv), na = ((clamp(e[3], 0, 127) * 200) / 32768) * 0.5, rn = noise(5), N = 240, pts = [], ref = [];
  for (let i = 0; i <= N; i++) {
    const t = (i / N) * SPAN_S, u = frac(t * hz) * 64, j = Math.floor(u), r = lerp(lv[j], lv[Math.min(64, j + 1)], u - j);
    pts.push([i / N, clamp(0.04 + (r / top) * 0.84 + (na ? rn() * na * 0.3 : 0), 0, 1)]);
    ref.push([i / N, 0.88]);
  }
  const marks = [];
  if (hz && hz < 4) for (let k = 1; k / hz < SPAN_S; k++) marks.push(k / hz / SPAN_S);
  const label = wave === W_SYNC ? "LOCKED · NO BEAT" : !hz ? (e[2] ? "IN TUNE · NO BEAT" : "ONE OSC") :
    hz < 10 ? `BEAT ${hz.toFixed(hz < 1 ? 2 : 1)} HZ · C4` : `ROUGH ${Math.round(hz)} HZ · C4`;
  return { lines: [{ pts: ref, ghost: true }, { pts, fill: "bottom" }], marks, label, grid: { cols: 4, rows: 2 },
    labels: [{ text: "2 S", x: 0.99, y: 0.02, align: "right" }] };
}

function filterPic(e, m, ctx) {
  const ft = clamp((ctx.p && ctx.p[P.FTYPE]) | 0, 0, 2), type = ["LP", "BP", "HP"][ft];
  const cut = clamp(cutOf(e, m), 0, 127 << 8), fc = cutoffHz(cut), dbs = svf(type, cut, e[5]);
  const pic = responsePicture(dbs, { fc, label: `${type} · ${fmtHz(fc)} · RES ${pct(e[5])}%` });
  pic.lines.unshift(stemLine(partials(oscMix(e, m, { exact: true, nz: false }), noteHz(pitchOf(m))), dbs));
  return pic;
}

// KEYS: the cutoff from C1 to C8 (log Hz, 30 Hz .. 16 kHz up the picture), against the note's own pitch (a ghost)
const K_LO = 24, K_HI = 108, hzY = (hz) => clamp(Math.log(hz / 30) / Math.log(16000 / 30), 0, 1);
function keysPic(e, m) {
  const pts = [], note = [], X = (n) => (n - K_LO) / (K_HI - K_LO);
  for (let n = K_LO; n <= K_HI; n += 2) {
    pts.push([X(n), hzY(cutoffHz(clamp(cutOf(e, m, n * 16), 0, 127 << 8)))]);
    note.push([X(n), hzY(noteHz(n * 16))]);
  }
  const at = (n) => cutoffHz(clamp(cutOf(e, m, n * 16), 0, 127 << 8)), c4 = at(60);
  // tracking in octaves of cutoff an octave of notes: KTR x 12 / 256 CUT steps, a step log2(16000 / 30) / 127 octave
  const oct = (clamp(e[7], 0, 127) * 12 / 256) * (Math.log2(16000 / 30) / 127);
  return {
    lines: [{ pts: note, ghost: true }, { pts, fill: "bottom" }],
    dots: [[X(60), hzY(c4)]], marks: [X(60)],
    labels: [{ text: "C1", x: 0.01, y: 0.02, align: "left" }, { text: "C8", x: 0.99, y: 0.02, align: "right" },
      { text: "NOTE", x: 0.3, y: hzY(noteHz(48 * 16)) + 0.05, align: "center", valign: "bottom" }],
    label: `TRACK ${Math.round(oct * 100)}% · ${fmtHz(at(K_LO))}–${fmtHz(at(K_HI))}`, grid: { cols: 7, rows: 3 },
  };
}

// DRIVE: out against in over the mix's range, the clean line a ghost, the mix's own peaks marked
function drivePic(e, m) {
  const drv = clamp(e[6], 0, 127), d = driveOf(drv), pts = [], id = [], R = 1.2;
  for (let i = 0; i <= 96; i++) { const x = -R + (2 * R * i) / 96; pts.push([i / 96, clamp(0.5 + d(x) / R * 0.46, 0, 1)]); id.push([i / 96, clamp(0.5 + x / R * 0.46, 0, 1)]); }
  const y = sampleWave(oscMix(e, m, { drive: false }), 2, 200);
  let hi = 0, lo = 0;
  for (const v of y) { hi = Math.max(hi, v); lo = Math.min(lo, v); }
  const X = (x) => clamp((x + R) / (2 * R), 0, 1);
  const gain = 1 + (drv * 768) / 32768;
  return { lines: [{ pts: id, ghost: true }, { pts }], marks: [X(lo), X(hi)], dots: [[X(hi), clamp(0.5 + d(hi) / R * 0.46, 0, 1)]],
    label: drv ? `DRV ${pct(drv)}% · ${gain.toFixed(1)}X` : "CLEAN", grid: { cols: 4, rows: 4 } };
}

export default {
  pages: ["OSC", "FLT"],
  defaults: [0, 10, 64, 0, 90, 30, 0, 64],
  examples: [                                                            // eng_analog.c ANALOG_PRESETS (fenv: ENV > FLT)
    { name: "808 BOOM", e: [3, 0, 0, 0, 127, 0, 48, 0], p: { [P.ED_PIT]: 18 } },
    { name: "ACID SAW", e: [0, 0, 0, 0, 36, 112, 44, 64], p: { [P.ED_FLT]: 52 } },
    { name: "REESE", e: [0, 22, 64, 0, 56, 22, 36, 40], p: { [P.LRATE]: 22, [P.LD_FLT]: 10 } },
    { name: "WARM PAD", e: [4, 12, 64, 6, 52, 8, 0, 32], p: { [P.LRATE]: 30, [P.LD_SHP]: 20 } },
    { name: "HARD SYNC", e: [5, 40, 64, 0, 100, 20, 20, 64], p: { [P.ED_FLT]: 20, [P.LD_SHP]: 24, [P.LRATE]: 40 } },
    { name: "SUB SAW", e: [6, 0, 80, 0, 70, 20, 20, 64], p: { [P.ED_FLT]: 20 } },
  ],
  graphs: [
    { id: "osc", title: "OSC 1+2", page: 1, why: "the two oscillators as mixed (WAVE DTN MIX NOIS, the drive): one cycle as it goes into the filter, half a beat later as a ghost" },
    { id: "beat", title: "BEAT", page: 1, h: 88, why: "how fast and how deep two detuned oscillators pulse against each other: the thickness DTN and MIX give" },
    { id: "filter", title: "FILTER", page: 2, why: "the SVF's LP / BP / HP response at CUT and RES, the note's partials under it: what of the oscillators gets through" },
    { id: "keys", title: "KEY TRACK", page: 2, h: 100, why: "where the cutoff sits on each key against the notes themselves: KTR keeps high notes as bright as low ones" },
    { id: "drive", title: "DRIVE", page: 2, h: 88, why: "the drive's soft clip and where the mix's peaks land on it: how much DRV rounds the wave" },
  ],
  draw: { osc: oscPic, beat: beatPic, filter: filterPic, keys: keysPic, drive: drivePic },
};
