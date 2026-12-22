// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// SLICE's pictures (eng_slice.c): a sample slicer. What a musician needs from it is where the cuts fall in the loop,
// which key plays which slice, and how one slice sounds once played. So three pictures, not OSC / FILTER:
//   LOOP   (EDIT 1) the material cut into DIV slices (4..32 equal, or AUTO: one per hit), the slice the lowest key
//          plays (START) lit, its length and the tempo PTCH plays the loop at
//   KEYS   (EDIT 1) 16 keys from the lowest, numbered by the slice each plays (black keys dim), and the stretch of the
//          loop it is (note - 60 - ROOT + START, mod the slice count, seq.c kb_map): START's rotation, the wrap round
//   PLAY   (EDIT 2) that slice played as a note, in time: PTCH's varispeed (shorter / longer), MODE (ONE to its end,
//          GATE to the note-off, LOOP again while held), REV, DCAY's fade, TONE's low-pass, the ADSR (ONE: no release)
// ENV stays (slice_amp multiplies by it; GATE and LOOP release with it), LFO stays (FLT moves TONE, PIT the speed).
// The editor has no audio of the material: BREAK (tools/gen_samples.py: one bar of 16ths at 120 BPM, 2 s) is kept
// below as peak envelopes measured through TONE 0 / 32 / 64 / 96 / 127, and its AUTO slices (its hits). A user slot
// (USR1..3) is drawn from ctx.data.samples[set] (SAMPLE's set numbers: USR1 = 8) when the editor has it; its AUTO
// cuts then come from a rough onset search on that envelope (the unit's own, slc_scan, is finer).
import { P, clamp, lerp, timeMs } from "./gr-core.js?v=c40b72c2";

// BREAK: 512-point peak envelopes (0..63 as B64, squared) through TONE 0 / 32 / 64 / 96 / 127; its AUTO slices (samples of 44100)
const BRK = [
  "XqhiamtotndhWRUXWUQILLHDBJKIFHKGGCC99ACEEFB888975768899867445674RiaaUflhkgXaQNPSQPLFIIECAGGGDFGEDAA788ACCD9777764657777756435564dkpmgefWbWPROVOWOQMLLGGIFFGBFEFEHECCBCCCBA9BCCA87886776578886657KLDDFIGEEGHECACCCBCAB9AA98888777SibdTdmjliZbPMPQSRLFHJDA9GHHBEHENOHFHKJHIIKGGDEEEECCCCCC99A99989NQXPMONHKIFGDIEIDEBBC98998969878VkehXhrmqmddUQTUWUPILMJGFIMMIKKLMGHGGHGGIIEEEGGCDEDEBDEEFFECCCCBdkpmgfgWbVQQOVPWOQMLLGGIFFGBFDFEHECCBCCCBA9BCCA87886776578886657SRVVRNOIOLHIFJEIDGGDEADC9AB99898A9787787776787654545554455554344",
  "asikdnvqvqfiZTWZYVSLNMJFELLJGJLHHEDBABDFFFC9A9986869999978556785UjcdWgmkliZbSORUTRNHJJGECIIGEGIFECB999BCDDA887865758788757455674fnrphilZfbTVSZRZQSQONIJLIHIEIGGFIFDDDEEDCBBCECA97997987689997767OPHJKLMJHLMKHEGGFFEDECEECBBBA99ATjcdUenkmiabQNPQSQLFHJEA9GHHBEHESSLMLOQMNOPMKJJJIIHGFDFEDCDCBBBCTUcTOPPIMJHIGKGJDGCCDA9BB9A6B999WmgkZjrosoefVTVWXVSLOPLLILOPMNNMPMMJKMJMMKJLJNLIIJJKHHIIJJJIFGHFenrpiilZfZTVSZRYQSQONJJLIIIEIFGFIFDDDEEDCBBCECA97997987689997767UUXYTSRMQQMNJNJLFJJFGCGFDCDBABBADA9989A8887898765656655556665544",
  "ctjndoxtwrhkbUYabXTNONMGGMMKHKMIHEECBCEFGGC9B9A86979999978556785WldgXhommkacUQSVVTPJLKIEEIJHFHJFFCCAAABCDDA898875768788767455674hosrikmZgdVXVbTZPUSQOJLNLJJFIHHGIFEEDFEEDBBCFDBA7998987789997777RRLONNPMLNNNLHIJHHGGGEGGEDDCBAABUjceUenkmiabQNPQSQLFHJEAAGHHBEHEVUPRQSTRQRRROMKNLKJHHGIHFEFEDDDEWVdVPQQKNKHJIKHKDGCDEBACC9A7B999XnhlbltqtqffXUWXYWTNPRMOLMPROPPQQOONNPLPONLOLPOKKLMNKKLKKMMMIIJHgosrjkmagcUXVaTZPUSQOKLNLJJFJHHGIFEEDFEEDBBCFDBA7998987789997777WWYaVSSOTSOPMOLMHKLIHEIGGDECBDCBDBA99AA89989A8775766665556665554",
  "eukpfqzuxtjmdXYcdZUPQONIIMNLILNJIFFDCDEFGGCABAA8797A9A9979566885XleiZiqnmlceWTTWWUPLMLKFGJJJFHJGFDCBAACDDEA9A8876768888867565674jpsrkknaheWZXbUaQVTSQJNOMKJGJIIGJFEEDGFEDCCDFDBA7A98997789997777VRNSRPSPNPOQOJKMJJHIHFHIFEEECCBCUjceVenkmiabQNPQSQLFHJEAAGIHBEHEZXSVUVXTTUTURNMQNLKJIIKJIGGGFFEFYWdWQRRLNKIKJKHKEHDDEBACCAB7B999XnimcnurtrggXWXYYXVPQSORMOPSQRRSSOOPPQNQPOMPMQPNLNPPMLMNMPOOKJLIipsrlkmahdWZXbUZQVTSQKNOMKKGJIIGJFEEDGFEDCBDFDBA7A98997789997777ZXYaYTURVUSPOPNNJMMKHFJIHFFDDEDCDCAA9BB99989B8776767765556665554",
  "fvlrir-vyvlofZZefaVPQPOJKNOMIMNKIGFDCDEFGGCBCAA9797A9AA989667885YmejbjsonndfYVTYYUQMMLLGIJKJFIKHGDDBBACDEEB9A8986869888867566774kqsrmknbigYaZbVaSWTTRKOPNLKHJJIGKFFEEGFEDCCDFDBA8AA999788A998777XTOUTSVSPSRSQLMNLLIIIHIJGFEFDDCDUjceVenkmiabQNPRSQLFHKEAAGIHBEHEcZUXXWaWWYUXTQNSQNLKKJLKKIGHGGFFYWeWQRSLNLIKJKHKEHDDEBBDDAB8B999XnjmdousushgYWYYYYWQRUQSNPPTQSTTUPPQQRPQQQPQMRPQMORPNMMONQQPLKNIkqtrnknbifYaZbVZSWTTRKOPNKKHJIIGKGEFEGFEDCBDFDBA7AA999788A998777bXZaaTVTXWVQPQOOLMNLIGKJIGFEEFDCEDBBABB9AA89B8776767765567675554",
];
const BRK_T = [0, 32, 64, 96, 127], BRK_AUTO = [0, 5512, 11025, 16537, 19293, 22050, 24806, 27562, 33075, 38587], BRK_LEN = 44100;
const B64 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_-";
const unpack = (s) => Array.from(s, (c) => Math.pow(B64.indexOf(c) / 63, 2));
let brkEnv = null;
// BREAK's envelope (linear 0..1, 512 points over the bar) through TONE t (0..127, fractional)
function brkAt(t) {
  if (!brkEnv) brkEnv = BRK.map(unpack);
  t = clamp(t, 0, 127);
  let j = 0;
  while (j < 3 && t > BRK_T[j + 1]) j++;
  const k = (t - BRK_T[j]) / (BRK_T[j + 1] - BRK_T[j]);
  return brkEnv[j].map((v, i) => lerp(v, brkEnv[j + 1][i], k));
}
const SRC = ["BREAK", "USR1", "USR2", "USR3"], DIVN = ["4", "8", "16", "32", "AUTO"], MODE = ["ONE", "GATE", "LOOP"];
const KEYS = 16, BLACK = [0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0];
const ms = (x) => (x < 1000 ? Math.round(x) + " MS" : Math.round(x / 100) / 10 + " S");
const st = (v) => (v > 0 ? "+" : "") + v;

// a user slot's envelope as the editor knows it, or null; its AUTO starts: a rise of 1.75x over a falling follower,
// above 1/8 of the peak, 50 ms apart (slc_scan's rule, on a coarse envelope), at most 32
function usrOf(ctx, src) {
  const d = ctx && ctx.data && ctx.data.samples && ctx.data.samples[7 + src];
  if (!d || !d.env || d.env.length < 8) return null;
  const a = Array.from(d.env, (v) => clamp(+v || 0, 0, 1)), n = a.length, sec = d.sec || null;
  const pk = Math.max(...a, 1e-6), gap = sec ? Math.max(1, Math.ceil((0.05 / sec) * n)) : Math.ceil(n / 40), auto = [0];
  let env = a[0], last = 0;
  for (let i = 1; i < n && auto.length < 32; i++) {
    if (a[i] > pk / 8 && a[i] > env * 1.75 && i >= last + gap) { auto.push(i / n); last = i; }
    env = a[i] > env ? a[i] : env * 0.85;
  }
  return { a, sec, auto };
}
// the material: { a (linear envelope), sec (s, or null), auto (starts, fractions), known (audio in the editor) }
function matOf(e, ctx, tone) {
  const src = e[0] & 3;
  if (!src) return { a: brkAt(tone), sec: 2, auto: BRK_AUTO.map((x) => x / BRK_LEN), known: true, brk: true };
  const u = usrOf(ctx, src);
  if (!u) return { a: null, sec: null, auto: null, known: false };
  const k = 0.55 + (0.45 * clamp(tone, 0, 127)) / 127;               // (TONE on unknown material: a gentle loss)
  return { ...u, a: u.a.map((v) => v * k), known: true };
}
// slice j of DIV (slc_bounds): [a, b) as fractions of the material; count (AUTO unknown: 0)
const count = (div, M) => (div < 4 ? 4 << div : M.auto ? M.auto.length : 0);
function bounds(div, j, M) {
  if (div < 4) { const n = 4 << div; return [j / n, (j + 1) / n]; }
  const A = M.auto; j = Math.min(j, A.length - 1);
  return [A[j], j + 1 < A.length ? A[j + 1] : 1];
}
function vals(e, M) {
  const div = clamp(e[1], 0, 4), n = count(div, M), start = clamp(e[2], 0, 31), j = n ? ((start % n) + n) % n : 0;
  return { src: e[0] & 3, div, n, j, start, ab: n ? bounds(div, j, M) : [0, 0], ptch: clamp(e[3], -24, 24) };
}
const envAt = (a, x) => { const t = clamp(x, 0, 1) * (a.length - 1), i = Math.floor(t); return lerp(a[i], a[Math.min(i + 1, a.length - 1)], t - i); };

// ---- LOOP: the whole material, its cuts, the slice the lowest key plays ---------------------------------------------
function loopPic(e, m, ctx) {
  const M = matOf(e, ctx, 127), V = vals(e, M), rate = Math.pow(2, V.ptch / 12);
  const lines = [], bars = [], boxes = [], labels = [];
  if (M.known) {
    const N = 256, top = [], bot = [], sT = [], sB = [], pk = Math.max(...M.a, 1e-6);
    for (let i = 0; i <= N; i++) {
      const x = i / N, y = Math.pow(envAt(M.a, x) / pk, 0.75) * 0.42;   // (linear-ish: the hits stand out)
      top.push([x, 0.48 + y]); bot.push([x, 0.48 - y]);
      if (V.n && x >= V.ab[0] - 1e-9 && x <= V.ab[1] + 1e-9) { sT.push([x, 0.48 + y]); sB.push([x, 0.48 - y]); }
    }
    lines.push({ pts: top, ghost: true }, { pts: bot, ghost: true });
    if (sT.length > 1) lines.push({ pts: sT, fill: "mid" }, { pts: sB, fill: "mid" });
  } else {                                                           // no audio here: the cuts alone
    labels.push({ text: "AUDIO ON THE UNIT", x: 0.5, y: 0.48, align: "center", valign: "middle" });
  }
  const cuts = [];
  for (let k = 1; k < V.n; k++) cuts.push(bounds(V.div, k, M)[0]);
  // the cuts as ticks top and bottom (a full mark each would bury the wave at 32), the lit slice as a band
  for (const x of cuts) bars.push({ x0: x - 0.002, x1: x + 0.002, y0: 0.9, y1: 1, ghost: false }, { x0: x - 0.002, x1: x + 0.002, y0: -0.02, y1: 0.06 });
  if (V.n) bars.push({ x0: V.ab[0], x1: V.ab[1], y0: 0, y1: 1, ghost: true });
  const w = V.ab[1] - V.ab[0];
  if (V.n && w > 0.05) labels.push({ text: String(V.j + 1), x: (V.ab[0] + V.ab[1]) / 2, y: 0.97, align: "center", valign: "top", color: "text" });
  const len = M.sec && V.n ? ms((w * M.sec * 1000) / rate) : null;
  const bpm = M.brk ? Math.round(120 * rate) + " BPM" : null;
  const head = V.n ? `${V.j + 1}/${V.n}` : "AUTO";
  return { lines, bars, boxes, labels, marks: [], label: [SRC[V.src], head, len, bpm].filter(Boolean).join(" · "), grid: { cols: M.brk ? 4 : 0, rows: 0 } };
}

// ---- KEYS: what each of 16 keys plays, as a stretch of the loop (up = later in the loop) ----------------------------
function keysPic(e, m, ctx) {
  const M = matOf(e, ctx, 127), V = vals(e, M), w = 1 / KEYS, bars = [], labels = [];
  const lo = 0.2, hi = 0.94, Y = (f) => lerp(lo, hi, f);
  for (let k = 0; k < KEYS; k++) {
    const x0 = k * w + w * 0.16, x1 = (k + 1) * w - w * 0.16;
    bars.push({ x0, x1, y0: lo, y1: hi, ghost: true });
    if (!V.n) continue;
    const j = (V.j + k) % V.n, [a, b] = bounds(V.div, j, M);
    labels.push({ text: String(j + 1), x: (x0 + x1) / 2, y: 0.02, align: "center", color: BLACK[k % 12] ? undefined : "text" });
    bars.push({ x0: x0 + (BLACK[k % 12] ? w * 0.12 : 0), x1: x1 - (BLACK[k % 12] ? w * 0.12 : 0), y0: Y(a), y1: Math.max(Y(b), Y(a) + 0.03) });
  }
  // the wrap: where the keys run past the last slice and start again from the first
  const marks = [];
  if (V.n) for (let k = 1; k < KEYS; k++) if ((V.j + k) % V.n === 0) marks.push(k * w);
  if (!V.n) labels.push({ text: "AUTO: CUT ON THE UNIT", x: 0.5, y: 0.5, align: "center", valign: "middle" });
  return { lines: [], bars, labels, marks, label: V.n ? `${V.n} SLICES${marks.length ? " · WRAP AT KEY " + (Math.round(marks[0] * KEYS) + 1) : ""}` : SRC[V.src] + " AUTO", grid: { cols: 0, rows: 4 } };
}

// ---- PLAY: the lit slice as a note plays it, in time ----------------------------------------------------------------
// time spans 2.5 x the slice at speed 1; the key is let go at 60 % (GATE, LOOP); ONE ignores the note-off (slice_amp
// keeps the ADSR out of its release). DCAY: an exponential fade, 99 % in its time (ENV_EXP); TONE (+ the ENV / LFO's
// FLT) through BREAK's measured envelopes; the 1.5 ms fade at the cut and the 0.7 ms fade-in are too short to show
function playPic(e, m, ctx) {
  const tone = clamp((e[7] << 8) + ((m && m.cutoff) || 0), 0, 127 << 8) / 256;
  const M = matOf(e, ctx, tone), V = vals(e, M), p = (ctx && ctx.p) || [];
  const mode = clamp(e[4], 0, 2), rev = !!e[5], dc = clamp(e[6], 0, 127), rate = Math.pow(2, V.ptch / 12);
  const len = Math.max(V.ab[1] - V.ab[0], 1e-3), span = 2.5 * len, off = 0.6 * span, dur = len / rate;
  const tau = dc < 127 ? timeMs(dc) / 4600 : 0, sec = M.sec || 2;     // (s; a material of unknown length: as BREAK)
  const ta = timeMs(p[P.ATK] | 0) / 1000, td = timeMs(p[P.DEC] | 0) / 4600, sus = clamp((p[P.SUS] ?? 127) / 127, 0, 1), tr = timeMs(p[P.REL] | 0) / 4600;
  const a0 = M.known ? M.a : null;
  const at = (u) => (a0 ? envAt(a0, lerp(V.ab[0], V.ab[1], rev ? 1 - u : u)) : Math.exp(-4 * (rev ? 1 - u : u)) * 0.7);
  const K = 240, top = [], bot = [], gT = [], gB = [];
  for (let i = 0; i <= K; i++) {
    const t = (i / K) * span, ts = t * sec;                         // t in material fractions, ts in seconds
    let u = t / dur;
    if (mode === 2 && t < off) u %= 1;                               // LOOP: again while held
    else if (mode === 2) u = ((off / dur) % 1) + (t - off) / dur;    // let go: on to the end of that pass
    let a = u < 1 ? at(u) : 0;
    let env = ts < ta ? ts / ta : sus + (1 - sus) * Math.exp(-(ts - ta) / Math.max(td, 1e-4));
    if (mode !== 0 && t > off) env *= Math.exp(-((t - off) * sec) / Math.max(tr, 1e-4));
    a *= env;
    if (tau) a *= Math.exp(-ts / tau);
    const y = Math.sqrt(clamp(a, 0, 1)) * 0.42, x = i / K;
    top.push([x, 0.5 + y]); bot.push([x, 0.5 - y]);
    const g = t / len < 1 ? Math.sqrt(at(t / len)) * 0.42 : 0;       // the slice as cut: forward, speed 1, dry
    gT.push([x, 0.5 + g]); gB.push([x, 0.5 - g]);
  }
  const labels = [], marks = [];
  if (mode !== 0) { marks.push(off / span); labels.push({ text: "OFF", x: off / span + 0.01, y: 0.98, valign: "top" }); }
  else { const end = Math.min(1, dur / span); if (end < 0.97) marks.push(end); }
  return {
    lines: [{ pts: gT, ghost: true }, { pts: gB, ghost: true }, { pts: top, fill: "mid" }, { pts: bot, fill: "mid" }], marks, labels,
    label: [MODE[mode], rev ? "REV" : null, V.ptch ? st(V.ptch) + " ST" : null, dc < 127 ? "DCAY " + ms(timeMs(dc)) : null].filter(Boolean).join(" · "),
    grid: { cols: 8, rows: 4 },
  };
}

// presets (eng_slice.c SLICE_PRESETS): e, and their ENV (ATK DEC SUS REL)
const envP = (a, d, s, r) => ({ [P.ATK]: a, [P.DEC]: d, [P.SUS]: s, [P.REL]: r });
export default {
  pages: ["SLCE", "PLAY"],
  defaults: [0, 2, 0, 0, 0, 0, 127, 127],
  examples: [
    { name: "BREAK 16", e: [0, 2, 0, 0, 0, 0, 127, 127], p: envP(0, 127, 127, 30) },
    { name: "CHOP 8", e: [0, 1, 0, 0, 1, 0, 90, 110], p: envP(0, 127, 127, 12) },
    { name: "REVERSE", e: [0, 2, 0, -2, 0, 1, 127, 100], p: envP(0, 127, 127, 30) },
    { name: "BREAK KIT", e: [0, 4, 0, 0, 0, 0, 70, 127], p: envP(0, 127, 127, 20) },
    { name: "HALF TIME", e: [0, 2, 0, -12, 0, 0, 127, 110], p: envP(0, 127, 127, 30) },
    { name: "STUTTER", e: [0, 3, 0, 0, 2, 0, 127, 127], p: envP(0, 127, 127, 8) },
  ],
  graphs: [
    { id: "loop", title: "LOOP", page: 1, wide: true, why: "where DIV cuts the loop and which slice the lowest key plays (START), at the tempo PTCH gives it" },
    { id: "keys", title: "KEYS", page: 1, wide: true, why: "which part of the loop each of 16 keys plays, START's rotation and the wrap round" },
    { id: "play", title: "PLAY", page: 2, wide: true, why: "one slice as a note plays it: MODE against the note-off, REV, DCAY's fade, TONE, PTCH's speed" },
  ],
  draw: { loop: loopPic, keys: keysPic, play: playPic },
};
