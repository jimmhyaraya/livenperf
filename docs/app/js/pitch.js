// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF Companion, package 3 REHEARSAL: the tuner's pitch detection (YIN: de Cheveigne & Kawahara, 2002), on a
// block of samples from the microphone. Pure: tested with synthetic tones in test/app.mjs.
export const NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];

// the fundamental of x (sample rate sr) between lo and hi Hz; null when it is not a clear pitch (noise, silence)
export function detect(x, sr, { lo = 60, hi = 1400, threshold = 0.12, minRms = 0.006 } = {}) {
  let rms = 0;
  for (let i = 0; i < x.length; i++) rms += x[i] * x[i];
  rms = Math.sqrt(rms / x.length);
  if (rms < minRms) return null;
  const tMin = Math.max(2, Math.floor(sr / hi)), tMax = Math.min(Math.floor(x.length / 2), Math.ceil(sr / lo));
  const W = x.length - tMax, d = new Float32Array(tMax + 1);
  for (let t = 1; t <= tMax; t++) {                       // difference function
    let s = 0;
    for (let i = 0; i < W; i++) { const v = x[i] - x[i + t]; s += v * v; }
    d[t] = s;
  }
  let run = 0, tau = -1;                                   // cumulative mean normalised difference
  d[0] = 1;
  for (let t = 1; t <= tMax; t++) { run += d[t]; d[t] = run ? (d[t] * t) / run : 1; }
  for (let t = tMin; t <= tMax; t++) {                     // the first dip under the threshold, to its bottom
    if (d[t] < threshold) {
      while (t + 1 <= tMax && d[t + 1] < d[t]) t++;
      tau = t;
      break;
    }
  }
  if (tau < 0) return null;
  // the dip's bottom between samples (parabola through the three around it): the difference values are needed
  // normalised the same way, so they are recomputed for tau-1, tau, tau+1
  const at = (t) => {
    let s = 0;
    for (let i = 0; i < W; i++) { const v = x[i] - x[i + t]; s += v * v; }
    return s;
  };
  let shift = 0;
  if (tau > 1 && tau < tMax) {
    const a = at(tau - 1), b = at(tau), c = at(tau + 1), den = a - 2 * b + c;
    if (den > 0) shift = Math.max(-1, Math.min(1, (a - c) / (2 * den)));
  }
  return { freq: sr / (tau + shift), clarity: 1 - d[tau], rms };
}

// a frequency -> the nearest note (A4 = a4 Hz) and how far, in cents
export function noteOf(freq, a4 = 440) {
  const m = 69 + 12 * Math.log2(freq / a4), n = Math.round(m);
  return { midi: n, name: NAMES[((n % 12) + 12) % 12], octave: Math.floor(n / 12) - 1, cents: Math.round((m - n) * 100) };
}
