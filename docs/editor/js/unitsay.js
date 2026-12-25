// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// (UX 2026-12-25, Jaime: the same on the unit and here) what a value says, as the unit's pages do (firmware/src/params.c param_format, the same
// from 1.4 to 2.6): ms and s, Hz, %, dB, st. Only the text: the value kept, sent and saved is the number of always
const fix = (n, d) => (n / 10 ** d).toFixed(d).replace(/^(-?)0\./, "$1."), expo = (a, b, v) => a * b ** (v / 127);
const plus = (a) => (a > 0 ? "+" : "") + a, clamp = (x, a, b) => Math.max(a, Math.min(b, x));
export function unitText(q, v) {
  const N = q.names && q.names.length ? q.names : null;
  switch (q.fmt) {
    case 1: return (q.max > 0 ? Math.trunc((v * 100 + (q.max >> 1)) / q.max) : v) + " %";
    case 2: return plus(Math.trunc((q.min ? v : v - 64) * 100 / 64)) + " %";                       // (0..127: the middle is 0 %)
    case 3: { const t = Math.round(expo(1, 10000, v) * 10); return t < 100 ? fix(t, 1) + " ms" : t < 10000 ? Math.trunc((t + 5) / 10) + " ms" : t < 100000 ? fix(Math.trunc(t / 100), 2) + " s" : fix(Math.trunc(t / 1000), 1) + " s"; }
    case 4: { const h = Math.round(expo(0.05, 800, v) * 1000); return (h < 1000 ? fix(h, 3) : h < 9995 ? fix(Math.trunc((h + 5) / 10), 2) : fix(Math.trunc((h + 50) / 100), 1)) + " Hz"; }
    case 5: { const h = Math.round(expo(30, 16000 / 30, v)); return h < 1000 ? h + " Hz" : h < 10000 ? fix(Math.trunc(h / 100), 1) + " kHz" : Math.trunc((h + 500) / 1000) + " kHz"; }
    case 6: { const x = (v - 112) * 5; return v <= 0 ? "OFF" : (x > -100 ? fix(x, 1) : String(Math.trunc((x - 5) / 10))) + " dB"; }
    case 7: return plus(v) + " st";
    case 9: return v + " BPM";
    case 10: return "C C# D D# E F F# G G# A A# B".split(" ")[((v % 12) + 12) % 12];
    case 11: return v ? "ON" : "OFF";
    case 13: return v + " STEP";
    case 14: return String(clamp(v, 0, 100));
    case 15: return !v ? "OPEN" : v < 0 ? "LP" + Math.trunc((-v * 100 + 32) / 64) + " %" : "HP" + Math.trunc((v * 100 + 31) / 63) + " %";
    case 16: { const d = v * ((q.unit || "\x05").charCodeAt(0) - 50); return clamp(50 + Math.trunc((d * 2 + (d < 0 ? -q.max : q.max)) / (q.max * 2)), 4, 96) + " %"; }
    default: return (N ? (q.fmt === 0 ? N[Math.trunc((clamp(v, q.min, q.max) - q.min) * N.length / (q.max - q.min + 1))] : N[v - q.min] ?? String(v)) : String(v)) + (q.unit ? " " + q.unit : "");
  }
}
// INSERT's three values and the envelope's times on the unit's pages mean what TYPE and ENV SYNC say (params.c ins_desc, ESYNC_DESC); asked, the unit
// describes them as with both OFF (editor.c ed_tdesc). p: the sound's values
const TYPE = 53, ESYNC = 59, INS = 54, R = { min: 0, max: 127, names: [], unit: "" };
const NOTES = "0 1/64T 1/64 1/32T 1/64D 1/32 1/16T 1/32D 1/16 1/8T 1/16D 1/8 1/4T 1/8D 1/4 1/2T 1/4D 1/2 1/1T 1/2D 1/1 1/1D 2BAR 3BAR 4BAR".split(" ");
const BITS = Array.from({ length: 16 }, (_, i) => String(i + 1)), RATES = "689 919 1.1k 1.4k 1.8k 2.2k 2.8k 3.7k 4.4k 5.5k 7.4k 8.8k 11k 15k 22k 44k".split(" ");
const DRIVE = [["DRIVE", 1, 64], ["TONE", 5, 96], ["LEVEL", 6, 96]], CRUSH = [["BITS", 0, 64, BITS], ["RATE", 0, 96, RATES, "Hz"], ["TONE", 5, 96]], SWEPT = [["SPEED", 4, 64], ["DEPTH", 1, 96], ["FEEDBK", 1, 96]];
export const FOLLOW = [TYPE, ESYNC];
export function descNow(q, id, p) {
  if (!q || !q.label) return q;
  if (id >= INS && id < INS + 3) {
    const t = p[TYPE] | 0; if (t <= 0 || t > 8) return q;
    const [label, fmt, def, names = [], unit = ""] = (t < 5 ? DRIVE : t === 5 ? CRUSH : SWEPT)[id - INS]; return { ...q, ...R, label, fmt, def, names, unit };
  }
  if ([1, 2, 4].includes(id) && p[ESYNC]) return { ...q, fmt: 0, names: NOTES, unit: "" };
  return q;
}
