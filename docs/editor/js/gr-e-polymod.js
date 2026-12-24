// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// POLYMOD's own pictures (eng_polymod.c): the 1978-style five-voice polysynth. Oscillator A (hard-synced to B on SAWS,
// PLSS) and B, the POLY MOD (the track's ENV and oscillator B bend A's pitch, A's pulse width or the filter, at audio
// rate) and the 4-pole ladder. What a musician needs to see here: what A and B make together (the sync's restarts),
// where the POLY MOD goes, how far and when it moves its target over the note, and what the ladder lets through.
// The common ENV (amplitude and the POLY MOD's source) and LFO (PWM by SHP, the filter) stay: both matter here.
import { P, FS, clamp, lerp, frac, saw, tri, pulse, cutoffHz, responsePicture, fmtHz, NOTE16_C4, noteHz, ladder,
  F_HI, RESP_N, freqX, dbY, waveLines, timeMs, esyncMs } from "./gr-core.js?v=eedba4f5";

// ---- the firmware's units ----------------------------------------------------------------------------------------------
const q15 = (v) => (clamp(v, 0, 127) * 258) / 32768;                 // a value as Q15 (v * 258)
const pct = (v) => Math.round((clamp(v, 0, 127) * 100) / 127);
const pwOf = (m) => frac(0.5 + ((m.shape - (64 << 8)) * 32768) / 4294967296);   // 0x80000000 + (shape - 64 << 8) << 15
const f0Of = (m, st = 0) => noteHz(clamp((m.pitch16 || NOTE16_C4) + st * 16, 0, 2047));
const ktr = (m) => (64 * ((m.pitch16 || NOTE16_C4) - 60 * 16)) >> 4;  // the fixed key tracking: nothing at C4
const WA = ["SAW", "PLS", "SAW SYNC", "PLS SYNC"], WB = ["SAW", "TRI", "PLS", "LOFRQ"], RT = ["E>A", "B>A", "E>PW", "B>PW", "B>FL", "ALL"];
const lowHz = (v) => ((Math.trunc((v * v) / 4) + 1) * 24348 * FS) / 4294967296;   // WAVB LOW: B's rate 0.25 .. 80 Hz
const rtOf = (e) => Math.max(0, e[5] | 0) % 6;
// the render's switches for a ROUT: A's pitch from the ENV / from B, A's width from the ENV / from B, B in the filter
const routes = (rt) => ({ ea: rt === 0 || rt === 5, ba: rt === 1 || rt === 5, epw: rt === 2, bpw: rt === 3, bfl: rt === 4 || rt === 5 });
// (2.7, J-PRO) its waves summed, a bit each, A and B at their own levels and POLY MOD with an amount for each source and any of the three
// destinations: x = ctx.vals.pro {env: {hz, pw, fl} or null (ROUT's route), amtE, amtB, a: SAW 1 PULSE 2, b: SAW 1 TRI 2 PULSE 4, ...}
const extra = (ctx) => (ctx && ctx.vals && ctx.vals.pro) || null;
const routesOf = (e, x) => (x && x.env ? { ea: x.env.hz, ba: x.env.hz, epw: x.env.pw, bpw: x.env.pw, bfl: x.env.fl, efl: x.env.fl } : { ...routes(rtOf(e)), efl: false });
const amtsOf = (e, x) => (x && x.env ? [q15(x.amtE), q15(x.amtB)] : [q15(e[4]), q15(e[4])]);
const swing = (x) => (x && x.env ? 49 : 16);                          // steps of the cutoff at full: 3.5 octaves
const names = (w, l) => l.filter((_, i) => w >> i & 1).join("+") || "OFF";
const bOsc = (wb) => (wb === 1 || wb === 3 ? tri : wb === 2 ? (x) => pulse(x, 0.5) : saw);

// ---- A and B as the render runs them (8 steps a point): n points over `cycles` cycles of A's note; the B wraps --------
function pmWave(e, m, cycles = 2, n = 400, x = null) {
  const wa = e[0] & 3, wb = e[1] & 3, tb = clamp(e[2], 0, 127) + (x && wb !== 3 ? x.fine : 0), r = routesOf(e, x), [amtE, amt] = amtsOf(e, x), low = wb === 3, sync = wa >= 2, pls = wa & 1;
  const mixb = low && !(x && x.lowB) ? 0 : q15(e[3]), env = (m.env || 0) * amtE, bw = x ? 0.5 + x.pwb : 0.5;
  const bw3 = [saw, tri, (t) => pulse(t, bw)], wbs = x ? x.b || (low ? 2 : 0) : 0, bf = !x ? bOsc(wb) : (t) => bw3.reduce((s, f, i) => s + (wbs >> i & 1 ? f(t) : 0), 0);
  const mute = x && !low && !x.b, lvA = x ? x.levelA : 1, was = x ? x.a : pls ? 2 : 1;   // (no wave of B lit: not heard)
  const sub = 8, steps = n * sub, f0 = f0Of(m), ia = (cycles / steps) * (x ? 2 ** (x.semi / 12) : 1);
  const ib = low ? (lowHz(tb) / f0) * (cycles / steps) : (f0Of(m, tb) / f0) * (cycles / steps);
  const pw0 = pwOf(m) + (r.epw ? env / 4 : 0), y = new Float64Array(n + 1), wraps = [];
  let pa = 0, pb = 0;
  for (let i = 0; i <= steps; i++) {
    const b = bf(pb), mq = b * amt;
    let inc = ia;
    if (r.ea || r.ba) inc = ia * (1 + clamp((r.ea ? env : 0) + (r.ba ? mq : 0), -0.5, 1));   // up to an octave either way
    const a = (was & 1 ? saw(pa) : 0) + (was & 2 ? pulse(pa, frac(pw0 + (r.bpw ? mq / 4 : 0))) : 0);
    if (i % sub === 0) y[i / sub] = (a * lvA) / 2 + (mute ? 0 : (b * mixb) / 2);
    pa = frac(pa + inc);
    pb += ib;
    if (pb >= 1) { pb -= Math.floor(pb); wraps.push(i / steps); if (sync) pa = 0; }   // B wrapped: A starts over
  }
  return { y, wraps };
}
const usesEnv = (e, x) => { const r = routesOf(e, x); return amtsOf(e, x)[0] > 0 && (r.ea || r.epw); };

// ---- the note's partials and the stems under a response --------------------------------------------------------------
const DFT_N = 1024, COS = Float64Array.from({ length: DFT_N }, (_, i) => Math.cos((2 * Math.PI * i) / DFT_N));
function partials(y, f0, cycles) {
  const out = [];
  for (let k = 1; k < DFT_N / 2; k++) {
    const hz = (k * f0) / cycles;
    if (hz > F_HI) break;
    let re = 0, im = 0;
    for (let i = 0, j = 0; i < DFT_N; i++, j = (j + k) & (DFT_N - 1)) { re += y[i] * COS[j]; im += y[i] * COS[(j + DFT_N * 3 / 4) & (DFT_N - 1)]; }
    const a = (2 * Math.hypot(re, im)) / DFT_N;
    if (a > 1e-3) out.push([hz, a]);
  }
  return out;
}
const dbAt = (dbs, hz) => { const u = freqX(hz) * RESP_N, i = Math.min(RESP_N - 1, Math.floor(u)); return lerp(dbs[i], dbs[i + 1], u - i); };
function stemLine(parts, dbs) {
  const pts = [[0, 0]];
  for (const [hz, a] of parts) {
    const y = dbY(20 * Math.log10(a) + dbAt(dbs, hz)), x = freqX(hz);
    if (y > 0.01) pts.push([x, 0], [x, y], [x, 0]);
  }
  pts.push([1, 0]);
  return { pts, ghost: true };
}

// ---- EDIT 1: A + B, two cycles of A's note as heard (B's POLY MOD at audio rate in it); the sync's restarts marked; the
// ghost: at the ENV's peak (E>A: the sync sweep; E>PW) -----------------------------------------------------------------
function osc(e, m, ctx) {
  const x = extra(ctx), { y, wraps } = pmWave(e, m, 2, 400, x), wb = e[1] & 3, tb = clamp(e[2], 0, 127), sync = (e[0] & 3) >= 2;
  const ghost = usesEnv(e, x) && !m.env ? pmWave(e, { ...m, env: 1 }, 2, 400, x).y : null;
  const b = wb === 3 ? `B LFO ${Math.round(lowHz(tb) * 10) / 10} HZ` : `B ${x ? names(x.b, WB) : WB[wb]} +${tb}${e[3] > 0 ? " " + pct(e[3]) + "%" : ""}`;
  return { lines: waveLines(y, { ghosts: ghost ? [ghost] : [] }), marks: sync && wraps.length <= 10 ? wraps : [],
    label: `${x ? names(x.a, WA) + (x.semi ? " +" + x.semi : "") + (sync ? " SYNC" : "") : WA[e[0] & 3]} · ${b}${x && x.noise ? ` · NOISE ${Math.round(x.noise * 100)}%` : ""}`, grid: { cols: 8, rows: 4 } };
}

// ---- EDIT 2: the POLY MOD as a patch: its two sources (the ENV, B) and three targets (A's pitch, A's width, the filter);
// the ROUT's wires drawn, the other wires the engine has faint; lit what moves -----------------------------------------
const SRC = { E: 0.72, B: 0.2 }, DST = { HZ: 0.82, PW: 0.48, FL: 0.14 };
const WIRES = [["E", "HZ", "ea"], ["B", "HZ", "ba"], ["E", "PW", "epw"], ["B", "PW", "bpw"], ["B", "FL", "bfl"]];
function route(e, m, ctx) {
  const x = extra(ctx), nk = !!(x && x.env), rt = rtOf(e), r = routesOf(e, x), [amtE, amtB] = amtsOf(e, x), on = amtE > 0 || amtB > 0, low = (e[1] & 3) === 3, x0 = 0.27, x1 = 0.69, lines = [];
  const used = { E: false, B: false, HZ: false, PW: false, FL: false };
  for (const [s, d, k] of nk ? [...WIRES, ["E", "FL", "efl"]] : WIRES) {
    const a = SRC[s], b = DST[d], live = r[k] && (!nk || (s === "E" ? amtE : amtB) > 0);
    if (live) used[s] = used[d] = true;
    const pts = [[x0, a], [x0 + 0.06, a], [x1 - 0.06, b], [x1, b]];
    if (live) pts.push([x1 - 0.025, b + 0.07], [x1, b], [x1 - 0.025, b - 0.07]);          // the arrow head
    lines.push({ pts, ghost: !(live && on) });
  }
  lines.sort((p, q) => (q.ghost ? 1 : 0) - (p.ghost ? 1 : 0));
  const box = (x0b, x1b, yc, text, lit) => ({ x0: x0b, x1: x1b, y0: yc - 0.15, y1: yc + 0.15, text, fill: lit && on, ghost: !lit });
  const boxes = [box(0.01, x0, SRC.E, "ENV", used.E), box(0.01, x0, SRC.B, low ? "B LFO" : "B", used.B),
    box(x1, 0.99, DST.HZ, "A FREQ", used.HZ), box(x1, 0.99, DST.PW, "A PW", used.PW), box(x1, 0.99, DST.FL, "FILTER", used.FL)];
  if (nk) return { lines, boxes, label: `ENV ${pct(x.amtE)}% · B ${pct(x.amtB)}% · ${[["hz", "A FREQ"], ["pw", "A PW"], ["fl", "FILTER"]].filter(([k]) => x.env[k]).map(([, t]) => t).join("+") || "OFF"}`, grid: { cols: 0, rows: 0 } };
  return { lines, boxes, label: on ? `${RT[rt]} · ${pct(e[4])}%` : "PMOD 0 · OFF", grid: { cols: 0, rows: 0 } };
}

// ---- EDIT 2: the POLY MOD over the note: the target as it moves while the note is held (the ENV's attack and decay as
// the sound's ATK DEC SUS; B a slow wave when LOW, a band when at audio rate) ------------------------------------------
function sweep(e, m, ctx) {
  const p = ctx.p, x = extra(ctx), rt = rtOf(e), r = routesOf(e, x), [amtE, amt] = amtsOf(e, x), wb = e[1] & 3, tb = clamp(e[2], 0, 127), low = wb === 3, bf = bOsc(wb);
  const t = (v) => (p[P.ESYNC] ? esyncMs(v | 0, ctx.bpm) : timeMs(v | 0)) / 1000;
  const ta = t(p[P.ATK]), td = t(p[P.DEC]), sus = clamp((p[P.SUS] | 0) / 127, 0, 1);
  const N = 400, uB = amt > 0 && (r.ba || r.bpw || r.bfl);
  const span = clamp(Math.max((ta + td) * 1.3 + 0.15, low && uB ? 1.5 / lowHz(tb) : 0), 0.3, 6);   // (LOW: 1.5 turns of B)
  const envAt = (s) => (s < ta ? s / Math.max(ta, 1e-4) : sus + (1 - sus) * Math.exp((-4.6 * (s - ta)) / Math.max(td, 1e-4)));
  let bmin = 1, bmax = -1;
  for (let i = 0; i < 64; i++) { const v = bf(i / 64); bmin = Math.min(bmin, v); bmax = Math.max(bmax, v); }
  const bHz = low ? lowHz(tb) : f0Of(m, tb), fast = bHz * (span / N) > 0.25;           // (more than a quarter turn a point)
  const bAt = (i, s) => (fast ? (i & 1 ? bmax : bmin) : bf(frac(s * bHz)));
  const pitchY = (d) => 0.5 + ((12 * Math.log2(1 + clamp(d, -0.5, 1))) / 12) * 0.44;  // ±12 st over the height
  const yOf = (ev, b) => {
    const mq = b * amt;
    if (r.ea || r.ba) return pitchY((r.ea ? ev : 0) + (r.ba ? mq : 0));
    if (r.epw || r.bpw) return clamp(pwOf(m) + (r.epw ? ev / 4 : 0) + (r.bpw ? mq / 4 : 0), 0, 1) * 0.88 + 0.06;
    return 0.5 + ((mq + (r.efl ? ev : 0)) * swing(x)) / (2 * swing(x));                                                // B>FL: up to 16 steps either way
  };
  const usesB = r.ba || r.bpw || r.bfl, band = fast && usesB && amt > 0, pts = [], lo = [], hi = [];
  for (let i = 0; i <= N; i++) {
    const s = (i / N) * span, ev = envAt(s) * amtE, u = i / N;
    pts.push([u, clamp(yOf(ev, bAt(i, s)), 0, 1)]);
    if (band) { lo.push([u, clamp(yOf(ev, bmin), 0, 1)]); hi.push([u, clamp(yOf(ev, bmax), 0, 1)]); }
  }
  // the rest line (no POLY MOD) faint; B at audio rate: a faint band between its two edges
  const rest = r.ea || r.ba ? 0.5 : r.epw || r.bpw ? pwOf(m) * 0.88 + 0.06 : 0.5;
  const lines = [{ pts: [[0, rest], [1, rest]], ghost: true }];
  if (band) lines.push({ pts, ghost: true }, { pts: lo }, { pts: hi });
  else lines.push({ pts });
  const st = (d) => Math.round(12 * Math.log2(1 + clamp(d, -0.5, 1)));
  const sec = span < 1 ? Math.round(span * 1000) + " MS" : Math.round(span * 10) / 10 + " S";
  let label;
  if (!(amt || amtE) || !(r.ea || r.ba || r.epw || r.bpw || r.bfl || r.efl)) label = "NO POLY MOD";
  else if (r.ea || r.ba) label = `A ${r.ba ? st(bmin * amt) + ".." : ""}+${st((r.ea ? amtE : 0) + (r.ba ? bmax * amt : 0))} ST`;
  else if (r.epw || r.bpw) label = `A PW ${pct((pwOf(m) + (r.bpw ? (bmin * amt) / 4 : 0)) * 127)}..${pct(Math.min(1, pwOf(m) + ((r.bpw ? bmax * amt : 0) + (r.epw ? amtE : 0)) / 4) * 127)}%`;
  else label = r.efl ? `CUT ${Math.round(bmin * amt * swing(x))}..+${Math.round((amtE + bmax * amt) * swing(x))}` : `CUT ±${Math.round(amt * 16 * Math.max(-bmin, bmax))}`;
  return { lines, label: amt || amtE ? `${label} · ${sec}` : label, grid: { cols: 8, rows: 4 } };
}

// ---- EDIT 2: the ladder (lad4: k = RES * 15600 / 127 in Q12) at CUT + the ENV + the key tracking; B>FL, ALL: B swings
// the cutoff up to ~16 steps either way (the ghosts); the note's partials through it -----------------------------------
function filter(e, m, ctx) {
  const x = extra(ctx), r = routesOf(e, x), [amtE, amt] = amtsOf(e, x), res = clamp(e[7], 0, 127), k = Math.trunc((res * 15600) / 127) / 4096;
  const cut = (e[6] << 8) + (x ? x.cutx << 8 : 0) + m.cutoff + ktr(m), fc = cutoffHz(clamp(cut, 0, 127 << 8)), dbs = ladder(fc, k);
  const pic = responsePicture(dbs, { fc, label: `LP 24 DB · ${fmtHz(fc)} · RES ${pct(res)}%` });
  const to = [...(amt && r.bfl ? [-amt, amt] : []), ...(amtE && r.efl && !m.env ? [amtE] : [])];   // (B either way; the envelope's peak)
  for (const s of to) {
    const g = ladder(cutoffHz(clamp(cut + s * 256 * swing(x), 0, 127 << 8)), k);
    pic.lines.unshift({ pts: g.map((v, i) => [i / RESP_N, dbY(v)]), ghost: true });
  }
  pic.lines.unshift(stemLine(partials(pmWave(e, m, 4, DFT_N - 1, x).y.subarray(0, DFT_N), f0Of(m), 4), dbs));
  return pic;
}

// the factory sounds (POLYMOD_PRESETS): their 8 values, ADSR and ENV > FILTER
const ex = (name, e, [a, d, s, r], fenv) => ({ name, e, p: { [P.ATK]: a, [P.DEC]: d, [P.SUS]: s, [P.REL]: r, [P.ED_FLT]: fenv } });
export default {
  pages: ["OSC", "MOD+FLT"],
  defaults: [0, 0, 7, 60, 0, 0, 70, 20],
  examples: [
    ex("SYNC SWEEP", [2, 0, 7, 0, 90, 0, 84, 30], [0, 90, 90, 30], 20), ex("BELL MOD", [1, 1, 19, 60, 70, 3, 80, 20], [0, 70, 56, 60], 10),
    ex("PWM STRING", [1, 3, 0, 0, 40, 3, 64, 10], [50, 90, 120, 70], 10), ex("BELL PAD", [0, 1, 19, 40, 50, 4, 66, 20], [40, 90, 100, 90], 10),
    ex("GROWL BASS", [2, 0, 7, 40, 60, 1, 76, 40], [0, 70, 90, 20], 50), ex("POLY BRASS", [0, 0, 7, 70, 0, 0, 52, 26], [18, 80, 100, 40], 44),
  ],
  graphs: [
    { id: "osc", title: "A + B", page: 1, why: "the wave A and B make together, B's poly mod in it and the sync's restarts marked" },
    { id: "route", title: "POLY MOD", page: 2, why: "where ROUT sends the envelope and oscillator B: A's pitch, A's width or the filter" },
    { id: "sweep", title: "MOD SWEEP", page: 2, why: "how far and when PMOD moves its target while the note is held" },
    { id: "filter", title: "LADDER", page: 2, why: "the 24 dB ladder at CUT and RES, the note's partials through it, B's swing" },
  ],
  draw: { osc, route, sweep, filter },
};
