// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// ACID's own pictures (eng_acid.c): the bass line box's sound is a cutoff that moves, so the pictures are about the
// cutoff: where the filter sits and where a note throws it (FILTER), what one cycle sounds like at the note's start,
// plain and accented, through the resonance and the drive (SQUELCH), and the cutoff over a bar of 16ths with accents
// piling up and a slide (ACCENT RUN). No LFO picture: the box had none and no factory sound uses it.
//   EDIT 1: WAVE CUT RES ENVM   EDIT 2: DEC ACC DRV TUNE
// What the C does, followed here: cut = CUT << 8 + m.cutoff + fe * ENVM / 2 + (fe + pile) * ACC / 4 (fe the note's
// envelope, Q30 → 1, its rate kd = 120000 / (2 + DEC) a sample in Q30; pile += (1 - pile) / 4 on each accented note,
// draining at 600 a sample in Q30); k = RES * 15800 / 127 + ACC * 8 (Q12); the ladder of eng_ladder.c lad4 (four TPT
// one-poles, the feedback through a softclip); out = softclip(y * (1 + DRV * 96 / 4096)) * (1 + ACC * 120 / 32767).
import { P, FS, clamp, lerp, saw, pulse, svfG, cutoffHz, noteHz, ladder, RESP_N, F_HI, freqX, dbY, fmtHz,
  responsePicture, waveLines, NOTE16_C4 } from "./gr-core.js?v=0b64a07a";

const soft = (u) => Math.tanh(clamp(u, -2, 2));                       // dsp.c softclip: tanh(x / 32768), held past 2
const NOTES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
const noteName = (n) => NOTES[((n % 12) + 12) % 12] + (Math.floor(n / 12) - 1);
const fmtS = (s) => (s < 1 ? Math.round(s * 1000) + " MS" : s < 10 ? Math.round(s * 10) / 10 + " S" : Math.round(s) + " S");
const MAXC = 127 << 8;

// the engine's numbers, as eng_acid.c reads them
function acidOf(e, m, ctx = {}) {
  const p = ctx.p || [];
  const dec = clamp(e[4] | 0, 0, 127), acc = clamp(e[5] | 0, 0, 127), tune = clamp(e[7] | 0, -12, 12);
  const trans = clamp(p[P.TRANS] | 0, -24, 24);
  const note = Math.round((m.pitch16 || NOTE16_C4) / 16) + tune + trans;
  return {
    sq: (e[0] | 0) & 1, res: clamp(e[2] | 0, 0, 127), dec, acc, drvV: clamp(e[6] | 0, 0, 127), tune, note,
    base: (clamp(e[1] | 0, 0, 127) << 8) + (m.cutoff | 0),                  // CUT << 8 + m.cutoff
    envm: 128 * clamp(e[3] | 0, 0, 127),                                   // fe (Q15) * ENVM >> 8: up to ~63 steps
    accK: 64 * acc,                                                         // (fe or pile, Q15) * ACC >> 9: up to ~32 steps
    tau: Math.pow(2, 30) / Math.trunc(120000 / (2 + dec)) / FS,            // the filter envelope's time constant, s
    ptau: Math.pow(2, 30) / 600 / FS,                                       // the pile's
    k: (k0) => (Math.trunc((clamp(e[2] | 0, 0, 127) * 15800) / 127) + k0 * 8) / 4096,   // the feedback, accented or not
    drv: 1 + (clamp(e[6] | 0, 0, 127) * 96) / 4096,
    f0: noteHz(clamp(note * 16, 0, 2047)),
  };
}
const osc = (sq) => (sq ? (ph) => pulse(ph, 0.5) : (ph) => saw(ph));

// the note's partials through a response: thin stems under the curve (a saw all of them, a square the odd ones)
function stems(a, dbs) {
  const pts = [[0, 0]];
  for (let h = 1; h < 200; h++) {
    if (a.sq && !(h & 1)) continue;
    const hz = a.f0 * h;
    if (hz > F_HI) break;
    const amp = (a.sq ? 2 / (Math.PI * h) : 1 / (Math.PI * h)) / 2;      // (the engine feeds the ladder s >> 1)
    const u = freqX(hz) * RESP_N, i = Math.min(RESP_N - 1, Math.floor(u)), d = lerp(dbs[i], dbs[i + 1], u - i);
    const y = dbY(20 * Math.log10(amp) + d + 6), x = freqX(hz);
    if (y > 0.01) pts.push([x, 0], [x, y], [x, 0]);
  }
  pts.push([1, 0]);
  return { pts, ghost: true };
}
// the ladder's response (analog prototype, as gr-core.js ladder: its bass sinks by 1 / (1 + k) as RES rises, as lad4's)
const respOf = (cut, k) => ladder(cutoffHz(clamp(cut, 0, MAXC)), k);

// ---- EDIT 1: FILTER. The response where the note's envelope ends (CUT, the line) and where a note starts it (CUT +
// ENVM, the ghost), the note's partials under it: how much of the saw / square gets through, the squelch's peak ----
function filterPic(e, m, ctx) {
  const a = acidOf(e, m, ctx), k = a.k(0);
  const lo = clamp(a.base, 0, MAXC), hi = clamp(a.base + a.envm + ((ctx.p || [])[P.ED_FLT] | 0) * 256, 0, MAXC);
  const dbs = respOf(lo, k), top = hi > lo + 8 ? respOf(hi, k) : null;
  const fl = cutoffHz(lo), fh = cutoffHz(hi);
  const pic = responsePicture(dbs, { fc: fl, ghost: top, label: `${a.sq ? "SQR" : "SAW"} ${fmtHz(fl)}${top ? " > " + fmtHz(fh) : ""}` });
  if (top) pic.marks.push(freqX(fh));
  pic.lines.unshift(stems(a, dbs));
  return pic;
}

// ---- EDIT 2: SQUELCH. Two cycles of what plays as a note starts (the envelope at its top): the ladder run sample by
// sample as lad4 does, then the drive. The line a plain note, the ghost an accented one (more cutoff, more feedback,
// louder). RES rings at each edge, DRV squares it off, TUNE changes how long a cycle is -----------------------------
function runLadder(a, accented, cycles = 2, skip = 2) {
  const acc = accented ? a.acc : 0, k = a.k(acc), g0 = 1 + (acc * 120) / 32767, w = osc(a.sq);
  const per = FS / a.f0, n0 = Math.round(per * skip), n1 = Math.round(per * (skip + cycles)), st = [0, 0, 0, 0, 0];
  const pile = accented ? 0.25 : 0, kd = Math.trunc(120000 / (2 + a.dec)) / Math.pow(2, 30);
  const out = [];
  let ph = 0, fe = 1, gk = 0;
  for (let i = 0; i < n1; i++) {
    if (i % 32 === 0) {                                                   // once a block, as the C
      const cut = a.base + a.envm * fe + (a.accK * (fe + pile) * (accented ? 1 : 0));
      const g = svfG(clamp(cut, 0, MAXC)); gk = g / (1 + g);
      fe -= fe * kd * 32;
    }
    let y = soft(w(ph) / 2 - k * st[4]);
    for (let j = 0; j < 4; j++) { const v = (y - st[j]) * gk; y = v + st[j]; st[j] = y + v; }
    st[4] = y;
    ph += a.f0 / FS;
    if (i >= n0) out.push(soft(y * a.drv) * g0);
  }
  const N = 400, ys = new Float32Array(N + 1);                         // resampled to the picture's width
  for (let i = 0; i <= N; i++) { const u = (i / N) * (out.length - 1), j = Math.min(out.length - 2, Math.floor(u)); ys[i] = lerp(out[j], out[j + 1], u - j); }
  return ys;
}
function squelchPic(e, m, ctx) {
  const a = acidOf(e, m, ctx), plain = runLadder(a, false), accd = a.acc ? runLadder(a, true) : null;
  return {
    lines: waveLines(plain, { ghosts: accd ? [accd] : [], scale: 1.05 }),
    label: `${noteName(a.note)} · DRV ${Math.round((a.drvV * 100) / 127)}%`,
    labels: accd ? [{ text: "ACC", x: 0.015, y: 1, align: "left", valign: "top" }] : [],
    grid: { cols: 6, rows: 4 },
  };
}

// ---- EDIT 2: ACCENT RUN. The cutoff (up: brighter, on CUT's own scale) over one bar of 16ths: each note starts the
// envelope over and it falls by DEC; accented notes (A) jump by ACC, and accents in a row climb (the pile: a quarter of
// the way up each). The ghost: the same bar unaccented. A slide (SL) restarts nothing in LEGATO, as on the box; in MONO
// (the factory sounds) the note starts the envelope again (voice.c mono_play) ----------------------------------------
const RUN_ACC = [1, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 1, 0, 0, 1], RUN_SLIDE = 10;
function runPic(e, m, ctx) {
  const a = acidOf(e, m, ctx), p = ctx.p || [], bpm = clamp(ctx.bpm || 120, 20, 300), stepS = 60 / bpm / 4;
  const legato = (p[P.VOICE] | 0) === 2, S = 16, PER = 12, span = S * stepS;
  // (the height: from CUT to the most a pile of accents can reach, so the movement reads; its top in Hz, left)
  const lo = clamp(a.base, 0, MAXC - 2048), hi = clamp(Math.max(a.base + a.envm + 2 * a.accK, lo + 2048), 0, MAXC);
  const Y = (c) => 0.06 + ((clamp(c, lo, hi) - lo) / (hi - lo)) * 0.86;
  const line = (useAcc) => {
    const pts = [];
    let fe = 0, pile = 0, on = 0;
    for (let s = 0; s < S; s++) {
      if (!(legato && s === RUN_SLIDE)) {                                // note on: the envelope from the top
        fe = 1; on = useAcc && RUN_ACC[s] && a.acc ? 1 : 0;
        if (on) pile += (1 - pile) / 4;
      }
      for (let i = s ? 1 : 0; i <= PER; i++) {
        const dt = (i / PER) * stepS, f = fe * Math.exp(-dt / a.tau), pl = pile * Math.exp(-dt / a.ptau);
        pts.push([(s + i / PER) / S, Y(a.base + a.envm * f + on * a.accK * (f + pl))]);
      }
      fe *= Math.exp(-stepS / a.tau); pile *= Math.exp(-stepS / a.ptau);
    }
    return pts;
  };
  const main = line(true), lines = [];
  if (a.acc) lines.push({ pts: line(false), ghost: true });
  lines.push({ pts: main, fill: "bottom" });
  const labels = RUN_ACC.map((x, s) => (x && a.acc ? { text: "A", x: (s + 0.5) / S, y: 0.02, align: "center", color: "text" } : null)).filter(Boolean);
  labels.push({ text: fmtHz(cutoffHz(hi)), x: 0.01, y: 0.92, align: "left", valign: "bottom" });
  labels.push({ text: "SL", x: (RUN_SLIDE + 0.5) / S, y: 0.02, align: "center" });
  return {
    lines, labels, marks: [RUN_SLIDE / S],
    label: `DEC ${fmtS(a.tau)} · ACC ${Math.round((a.acc * 100) / 127)}% · ${legato ? "LEG" : "MONO"}`,
    grid: { cols: 4, rows: 4 },
  };
}

export default {
  pages: ["FILTER", "ACCENT"],
  defaults: [0, 40, 90, 70, 40, 80, 30, 0],
  examples: [
    { name: "ACID LINE", e: [0, 30, 100, 80, 30, 90, 30, 0], p: { [P.TRANS]: -12, [P.GLIDE]: 16, [P.VOICE]: 1 } },
    { name: "ACID SQR", e: [1, 36, 90, 70, 40, 80, 50, 0], p: { [P.TRANS]: -12, [P.GLIDE]: 16, [P.VOICE]: 1 } },
    { name: "SQUELCH", e: [0, 20, 118, 110, 22, 110, 70, 0], p: { [P.TRANS]: -12, [P.GLIDE]: 20, [P.VOICE]: 1 } },
    { name: "ACID DEEP", e: [0, 18, 80, 60, 60, 70, 20, 0], p: { [P.TRANS]: -12, [P.GLIDE]: 16, [P.VOICE]: 1 } },
    { name: "ACID PLUCK", e: [0, 40, 90, 100, 10, 80, 30, 0] },
    { name: "TECHNO BAS", e: [1, 20, 60, 50, 30, 60, 60, 0], p: { [P.TRANS]: -24, [P.VOICE]: 1 } },
  ],
  graphs: [
    { id: "filter", title: "FILTER", page: 1, h: 132, why: "where the 24 dB filter rests (CUT) and where each note throws it (ENVM), with the note's harmonics and the resonance peak" },
    { id: "squelch", title: "SQUELCH", page: 2, h: 132, why: "two cycles as a note starts, plain and accented: the resonance ringing, the drive squaring it off" },
    { id: "run", title: "ACCENT RUN", page: 2, h: 132, wide: true, why: "the cutoff over a bar of 16ths: the decay of each note, accents jumping and piling up, a slide" },
  ],
  draw: { filter: filterPic, squelch: squelchPic, run: runPic },
  hide: ["lfo"],
  ghost: false,
};
