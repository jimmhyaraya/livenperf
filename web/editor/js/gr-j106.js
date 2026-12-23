// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab), ARAMAR SpA. GPL only (not the dual licence of its neighbours): its tables are
// shared/engines/je_106_tables.h's, derived from Ultramaster KR-106 (GPL-3.0), Copyright (C) Karl LaRocca, David Mansfield.
// LIVEnPERF editor: the J-106's own times, for its ENV and LFO pictures (gr-core.js envPicture / lfoPicture, "law").
const clamp = (x, a, b) => (x < a ? a : x > b ? b : x), lerp = (a, b, k) => a + (b - a) * k;

// ---- the J-106's own envelope and LFO (2.6, shared/engines/je_106.c and je_106_tables.h): its voice CPU's loop of 4.2335 ms, whole steps of 14 bits
const JLOOP = 4.2335, JATK1 = [128, 125, 122, 119, 116, 114, 111, 108, 105, 103, 100, 97, 94, 91, 89, 86, 83, 80, 78, 75, 72, 69, 66, 64, 63, 61, 60, 58, 57, 55, 54, 52,
  51, 49, 48, 46, 45, 43, 42, 40, 39, 37, 36, 34, 33, 33, 32, 32, 31, 31, 30, 30, 29, 29, 28, 28, 27, 27, 26, 25, 24, 23, 22, 21],
  JPASS3 = [205, 149, 118, 103, 92, 82, 75, 69, 64, 59, 55, 52, 49, 46, 44, 41, 40, 38, 36, 35, 33, 32, 31, 30, 29, 28, 27, 26, 25, 25, 24, 23,
  23, 22, 22, 21, 20, 20, 20, 19, 19, 18, 18, 18, 17, 17, 17, 16, 16, 16, 15, 15, 15, 15, 14, 14, 14, 14, 14, 13, 13, 13, 13, 12,
  12, 12, 11, 11, 11, 11, 11, 10, 10, 10, 10, 10, 10, 9, 9, 9, 9, 9, 9, 9, 8, 8, 8, 8, 8, 8, 8, 8, 8, 7, 7, 7,
  6, 6, 6, 6, 6, 5, 5, 5, 5, 5, 5, 4, 4, 4, 4, 4, 4, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2],
  JDR3 = [[0, 4096, 8192], [4, 36864, 4096], [5, 40960, 2048], [15, 61440, 128], [43, 65024, 12], [65, 65288, 4], [123, 65520, 1]], JRAMP = [65535, 1049, 524, 350, 256, 256, 256, 256];
const jAtk = (i) => (i > 63 ? JATK1[i - 64] : i ? Math.floor((8192 + (i >> 1)) / i) : 16383);
const jDr = (i) => { const s = JDR3.filter((x) => i >= x[0]).pop(); return s[1] + (i - s[0]) * s[2]; };
const jPass = (i) => (i > 2 ? JPASS3[i - 3] : i === 2 ? 328 : i ? 547 : 1639);
const byte7 = (v) => clamp(v | 0, 0, 127);
const j106Hz = (v) => 1000 / (4 * jPass(byte7(v)) * JLOOP);
const j106AtkMs = (v) => Math.ceil(16383 / jAtk(byte7(v))) * JLOOP;
// a decay's or a release's fall from 1 towards 0, a loop a step, until 1 % is left: { ms, at(u) (0..1 of that time) }
function j106Fall(v) {
  const c = jDr(byte7(v)), y = [16383];
  while (y[y.length - 1] > 163) y.push(Math.floor((y[y.length - 1] * c) / 65536));
  const n = y.length - 1;
  return { ms: n * JLOOP, at: (u) => { const k = clamp(u, 0, 1) * n, i = Math.min(n - 1, Math.floor(k)); return lerp(y[i], y[i + 1], k - i) / 16383; } };
}
// DELAY: nothing at first, then the LFO comes in: [ms of silence, ms of the way up]
const j106Delay = (v) => { const d = byte7(v), a = jAtk(d); return [a < 16383 ? Math.ceil(16384 / a) * JLOOP : 0, Math.ceil(65280 / JRAMP[d >> 4]) * JLOOP]; };
export const J106_LAW = { hz: j106Hz, atkMs: j106AtkMs, fall: j106Fall, delay: j106Delay };
