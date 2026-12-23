// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// SAMPLE's own pictures (eng_sample.c: IMA ADPCM zones, TUNE by 2^(d/192), BITS (s >> sh) << sh with sh = BITS / 10,
// DRV softclip(s + s drv 600 / 32768), CUT a one-pole y += a (x - y), a = 4000 + CUT 28767 / 127 in Q15).
//   SAMPLE   page 1  the zone C4 plays, in time: its real level, where it loops (LOOP), where it ends, how TUNE
//                    stretches it and BITS eats its quiet tail
//   KEYS     page 1  the set's key zones over the keyboard, their roots, and how far each key is pitched off its root
//                    (TUNE included): how hard the sample is being stretched there
//   GRIT     page 2  two real cycles of that zone through BITS -> DRV -> CUT (the clean ones faint)
//   TONE     page 2  CUT's gentle low-pass as a response
// ENV and LFO stay common: SAMPLE's amp ENV shapes every set (PIANO's sustain loop is faded by it), the LFO's
// presets take its pitch (LOFI FLUTE) and level (VIBES).
// The factory sets' data: from docs/samples/examples/*.bin (the zones as the firmware reads them, the C4 zone decoded
// from its ADPCM: 96-point peak envelope and two cycles at 30 %, both sqrt / linear as "0-9A-Za-z_-"); PERC (the GM
// kit, tools/gen_samples.py GM_KIT, assets/samples-cc0/KIT as gm_kit_entry trims it). USR1..3: ctx.data.samples.
import { P, FS, FREQS, RESP_N, NOTE16_C4, clamp, lerp, dbY, freqX, fmtHz } from "./gr-core.js?v=bcff4bda";

const B64 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_-";
const un = (s) => Array.from(s, (c) => B64.indexOf(c) / 63);                  // 0..1
const dB = (m) => 20 * Math.log10(Math.max(m, 1e-6));
const st = (v) => (v > 0 ? "+" : "") + v;
const NN = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
const noteName = (k) => NN[((k % 12) + 12) % 12] + (Math.floor(k / 12) - 1);
const secs = (s) => (s < 1 ? Math.round(s * 1000) + " MS" : Math.round(s * 10) / 10 + " S");

// zones: [lo, hi, root16, seconds, loop start (fraction of the zone; -1 one-shot)]; c4: the zone key 60 plays (the last
// that holds it, as sample_note_on); env: its peak level (sqrt); cyc: two cycles of it, 65 points
const SETS = {
  PIANO: { z: [[0, 52, 768, 1, 0.466], [53, 60, 896, 1, 0.638], [61, 68, 1024, 1, 0.516], [69, 127, 1152, 1, 0.63]], c4: 1,
    env: "uqxyvsrutsrrrtrqpnnrrsssssstssponmmmoooonnonlkmmnmmnnmmlmlmmmmlllkjkjikkkllmlmmllnmnppoponnllmnm", cyc: "jlnqsmfYZYVVdihbYVSRQSRG107BGMUdikmrrmbYYWTVdgeaXTSRPSSE226BHLUeh" },
  BASS: { z: [[0, 55, 832, 0.9, -1], [56, 62, 944, 0.9, -1], [63, 69, 1056, 0.9, -1], [70, 127, 1168, 0.85, -1]], c4: 1,
    env: "dkrtxxyyxswvwxxxvvtrvqvurrlqrsqhpjonknhlgkhdifgeddcddbdXbbYbXaXYYSXSXWXVOVPUVUTLQKNMGIFGBB854210", cyc: "PNKIGEC976432110000112234578ABDFIKMPSVYacfijlnoppqqqqqqqqqqqqppon" },
  VIBES: { z: [[0, 57, 848, 1, -1], [58, 66, 992, 1, -1], [67, 127, 1136, 1, -1]], c4: 1,
    env: "-wxxxtqnlfdbaXVVTSRQRQQQQPPPPPPPOOOOOOOOONNNONNNNNNNNNNNNMNNNMMMMMMMMMMMMMMLLLKJJIHGFEDCB9754310", cyc: "CJQUahimstw-yxxpkkbWWNFF83641776GJLXcclpov_xz-uqqiccQMMA7921644BD" },
  HORNS: { z: [[0, 58, 880, 0.6, -1], [59, 65, 992, 0.6, -1], [66, 72, 1104, 0.6, -1], [73, 127, 1216, 0.6, -1]], c4: 1,
    env: "MeblsvwvwwxxyxyyyzyxyyxxvuuvutvttuvtrssmjhffdcWUSPONOMNMLJIJKLKJJKJJIHGHFEDEDDDBBA98865543221100", cyc: "UIILXZUVYXSZhlvUQQTeiNUZYUA8TUl-RFILVUPQTQMRYesVPPVjaOVecZ88SRn-M" },
  STRGS: { z: [[0, 59, 880, 0.6, -1], [60, 68, 1024, 0.6, -1], [69, 127, 1168, 0.6, -1]], c4: 1,
    env: "QRQVVZVfjnklqmoqlorusvwyyzyzyxwtrllkmllifcaYYXTQONMNMMNMLJJIIIIIHHHHHHGGGFEDDCCBBBA9887654322100", cyc: "dgcPC7869DAHVTamsw_-_ynMCADDDGTbZbYLC7ADKMJTZYfnquyzxwoSB9ACFKYde" },
  FLUTE: { z: [[0, 78, 1152, 0.95, 0.421], [79, 90, 1344, 0.95, 0.421], [91, 127, 1536, 0.95, 0.421]], c4: 0,
    env: "FIUekmmknnorqmhigdddghihkkjjlnpqrpkkkkkkgehmrvxwuqpqpopoooljhjnrsvwwvvvxyzzzyxxurpqsvwxvurqmjhif", cyc: "JNQUinmgecVQPZjqqhYNOYismaB2069DJLRbknkfdcWRPZiqogXLOYospN94048CJ" },
  SCRCH: { z: [[0, 127, 912, 0.274, -1]], c4: 0,
    env: "fkgknnktmglowsvwqvmrrinsrlbwqntnodjafhXXTTNRWijekilgjmlpqiptllmwkpwzpoqmkcID678FBA66655411210000", cyc: "8BHNQLGPcYVZfjaSdmmidUPlxkUbt-qcltuspiWfmjiiiifZgougTdqrniecbWWcj" },
};
// PERC: the GM kit: [name on the picture, seconds, 48-point envelope, its zones [lo, hi, root]] (no zone holds C4)
const KIT = [
  ["KICK", 0.359, "unnyxsaVZUMNCJLLLE8AFHB8A78997767589845456433332", [[35, 36, 36]]],
  ["RIM", 0.224, "yqicWTNNMOLNJGIFFDDDDBAA9AAAA8888787666665544322", [[37, 37, 37]]],
  ["SNARE", 0.433, "tyumdbdWSMMJLJMFFFCECA98AA8887787666676666445532", [[38, 38, 38], [40, 40, 40]]],
  ["CLAP", 0.299, "tNytyVtvqTQSOLNLJJFFGEBDDBBA79A78777766655544332", [[39, 39, 39]]],
  ["HAT", 0.412, "aUZTWTSPLKJHIFCCBA888666555655544544334333333221", [[42, 42, 42], [44, 44, 44]]],
  ["OPEN", 0.6, "XYaTYWTTSUUTUUXSRTRQRPMNMOMLLLMOONKKKKKJIIKHJGEA", [[46, 46, 46]]],
  ["TOM", 0.448, "yjZSRUZSXSOOKIJJKHDFDDDEBBA998998789888855545422", [[41, 41, 43], [43, 43, 43], [45, 45, 43]]],
  ["TOM", 0.447, "yupeYWVNNMHKKJJIFGEEBA988BC998899886445566543322", [[47, 48, 48], [50, 50, 48]]],
  ["CRASH", 0.6, "WVVYWaTVVYUWWRXZcaYVUaZZXZXZYYaVVVTSUSSPPNLJIEC7", [[49, 49, 49], [52, 52, 52], [55, 55, 55], [57, 57, 57]]],
  ["RIDE", 0.6, "aURRURRRURROSQOQNMNPMOMOMMKNLMKLMLKJNKKGFGDBB876", [[51, 51, 51], [53, 53, 53], [59, 59, 59]]],
  ["TAMB", 0.45, "hgdaZdabSUWUTPNTMOKLLHGFEEECCAB99A98776656454332", [[54, 54, 54]]],
  ["BELL", 0.439, "mhfdQOHEEHIHHFCBEDDB97A9AA9777665555555545444432", [[56, 56, 56]]],
  ["CONGA", 0.45, "gjmhZSROPLJKKIHFFGEBCBACBBBB9AABB876567777777654", [[62, 64, 63]]],
  ["SHAKE", 0.262, "IFGJQXYZcVNPLMQQFGGFHKEDGMMFNKGFGHKKEGFIHIH9B664", [[69, 70, 70], [82, 82, 82]]],
  ["CLAVE", 0.443, "mdcMKLKKFJFEGCBAABBA8A88788866686555445545443332", [[75, 75, 75]]],
  ["WOOD", 0.347, "PydUNUTTKIMJIJJHJIFEGCCCDC89BA877666545554554321", [[76, 77, 76]]],
];
const KICK_CYC = "RNHDA7676544456899989AACDEFJLOTVYaehjnpqrtvxxyz___-zyxwwyxvrmibXT";
const KIT_STRIP = [0, 2, 4, 5, 8];                                            // KICK SNARE HAT OPEN CRASH, one after another
const NAMES = ["PIANO", "BASS", "VIBES", "HORNS", "STRGS", "FLUTE", "SCRCH", "PERC", "USR1", "USR2", "USR3"];

const cache = {};
// the set as the pictures need it: { name, usr, kit, zones: [{ lo, hi, root16, sec, loop }], c4 (zone or null), env, cyc }
function setOf(e0, ctx) {
  const si = clamp(e0 | 0, 0, NAMES.length - 1), name = NAMES[si];
  if (name === "PERC") return cache.PERC || (cache.PERC = { name, kit: true, c4: null, cyc: un(KICK_CYC).map((v) => v * 2 - 1),
    zones: KIT.flatMap(([, sec, , zs], k) => zs.map(([lo, hi, r]) => ({ lo, hi, root16: r * 16, sec, loop: -1, hit: k }))) });
  if (SETS[name]) {
    if (cache[name]) return cache[name];
    const s = SETS[name], zones = s.z.map(([lo, hi, root16, sec, loop]) => ({ lo, hi, root16, sec, loop }));
    return (cache[name] = { name, zones, c4: zones[s.c4], env: un(s.env), cyc: un(s.cyc).map((v) => v * 2 - 1) });
  }
  // USR: what the editor knows of the slot (its audio's envelope and loop), else nothing but its name
  const d = ctx && ctx.data && ctx.data.samples && (ctx.data.samples[si] || ctx.data.samples[name]);
  if (!d || !d.env || !d.env.length) return { name, usr: true, none: true, zones: [], c4: null };
  const env = Array.from(d.env, (v) => Math.sqrt(clamp(+v || 0, 0, 1))), n = env.length;
  let loop = -1;
  if (d.loop && d.loop.length === 2 && d.loop[1] > d.loop[0]) loop = clamp(d.loop[0] > 1 ? d.loop[0] / n : d.loop[0], 0, 0.98);
  const root = clamp(d.root ?? 60, 0, 127), sec = d.sec || n / 100;
  const c4 = { lo: 0, hi: 127, root16: root * 16, sec, loop };
  const zones = Array.isArray(d.zones) && d.zones.length ? d.zones.map((z) => ({ lo: z.lo | 0, hi: z.hi | 0, root16: (z.root ?? root) * 16, sec, loop })) : [c4];
  return { name, usr: true, zones, c4, env, cyc: d.cyc || null };
}
const rateOf = (z, e, m) => Math.pow(2, clamp((m.pitch16 || NOTE16_C4) + clamp(e[1], -24, 24) * 16 - z.root16, -1536, 1536) / 192);
const levelAt = (A, u) => { const x = clamp(u, 0, 1) * (A.length - 1), i = Math.floor(x); return lerp(A[i], A[Math.min(i + 1, A.length - 1)], x - i); };

// ---- SAMPLE: the zone C4 plays, in time ----------------------------------------------------------------------------
function zonePic(e, m, ctx) {
  const S = setOf(e[0], ctx), tune = clamp(e[1], -24, 24), sh = Math.trunc(clamp(e[2], 0, 127) / 10), q = Math.pow(2, sh) / 32768;
  const bitsLvl = (a) => (sh ? Math.floor(a / q) * q : a);                     // BITS: below a step, nothing left
  const N = 300, top = [], bot = [];
  const put = (arr, i, a) => { const y = Math.sqrt(clamp(a, 0, 1)) * 0.44; arr.top.push([i / N, 0.5 + y]); arr.bot.push([i / N, 0.5 - y]); };
  const bitsTxt = sh ? ` · ${16 - sh} BIT` : "";
  if (S.none) return { lines: [{ pts: [[0, 0.5], [1, 0.5]], ghost: true }], labels: [{ text: "NO AUDIO HERE", x: 0.5, y: 0.5, align: "center", valign: "middle" }],
    label: `${S.name} · ${st(tune)} ST`, grid: { cols: 8, rows: 4 } };
  if (S.kit) {                                                                    // PERC: five of its hits side by side
    const w = 1 / KIT_STRIP.length, labels = [], marks = [], lines = [];
    KIT_STRIP.forEach((k, j) => {
      const [nm, sec, env] = KIT[k], A = un(env), r = Math.pow(2, clamp(tune * 16, -1536, 1536) / 192), dur = sec / r;
      const t = [], b = [], M = 60;
      for (let i = 0; i <= M; i++) { const u = (i / M) * (0.6 / dur); const a = u <= 1 ? bitsLvl(Math.pow(levelAt(A, u), 2)) : 0; const y = Math.sqrt(a) * 0.4; t.push([j * w + (i / M) * w * 0.92, 0.55 + y]); b.push([j * w + (i / M) * w * 0.92, 0.55 - y]); }
      lines.push({ pts: t, fill: "mid" }, { pts: b, fill: "mid" });
      labels.push({ text: nm, x: j * w + w * 0.46, y: 0.02, align: "center" });
      if (j) marks.push(j * w - w * 0.04);
    });
    return { lines, labels, marks, label: `GM KIT · ${noteName(36)}..${noteName(82)} · C4 SILENT${tune ? " · " + st(tune) + " ST" : ""}${bitsTxt}`, grid: { cols: 0, rows: 4 } };
  }
  const z = S.c4, r = rateOf(z, e, m), dur = z.sec / r, span = clamp(z.sec * 2.2, 0.6, 2.4);
  const hasLoop = z.loop >= 0, loopOn = hasLoop && !!e[3];
  const xOf = (t) => t / span, A = S.env, gt = { top: [], bot: [] }, mt = { top, bot };
  for (let i = 0; i <= N; i++) {
    const t = (i / N) * span;
    let u = t / dur, a = 0, ghostA = 0;
    if (u <= 1) a = Math.pow(levelAt(A, u), 2);
    else if (hasLoop) { const uu = z.loop + ((u - z.loop) % (1 - z.loop)); ghostA = Math.pow(levelAt(A, uu), 2); if (loopOn) a = ghostA; }
    put(mt, i, bitsLvl(a));
    put(gt, i, hasLoop && !loopOn && u > 1 ? ghostA : 0);
  }
  const lines = [{ pts: top, fill: "mid" }, { pts: bot, fill: "mid" }];
  if (hasLoop && !loopOn) lines.unshift({ pts: gt.top, ghost: true }, { pts: gt.bot, ghost: true });
  const bars = [], marks = [], labels = [];
  if (hasLoop) {
    for (let k = 0; k < 40; k++) {                                                // the loop's band, and each pass of it
      const a = xOf(dur * (z.loop + k * (1 - z.loop))), b = xOf(dur * (z.loop + (k + 1) * (1 - z.loop)));
      if (a >= 1 || (!loopOn && k)) break;
      if (!k) bars.push({ x0: a, x1: Math.min(b, 1), y0: 0.02, y1: 0.98, ghost: true });
      if (loopOn) marks.push(a);
    }
    if (!loopOn) marks.push(xOf(dur * z.loop));
    labels.push({ text: loopOn ? "LOOP" : "LOOP OFF", x: Math.min(xOf(dur * z.loop) + 0.01, 0.8), y: 0.98, valign: "top", color: "text" });
  }
  if (!loopOn && dur < span) { marks.push(xOf(dur)); labels.push({ text: "END", x: Math.min(xOf(dur) + 0.01, 0.9), y: 0.98, valign: "top" }); }
  labels.push({ text: secs(span), x: 0.995, y: 0.02, align: "right" });
  const zi = S.zones.indexOf(z) + 1;
  return { lines, bars, marks, labels, grid: { cols: 8, rows: 4 },
    label: `${S.name}${S.usr ? "" : ` · ZONE ${zi}/${S.zones.length}`} · ${st(tune)} ST · ${secs(dur)}${!hasLoop && e[3] ? " · ONE SHOT" : ""}${bitsTxt}` };
}

// ---- KEYS: the zones over the keyboard and the pitch each key plays its zone at -------------------------------------
function keysPic(e, m, ctx) {
  const S = setOf(e[0], ctx), tune = clamp(e[1], -24, 24);
  const K0 = S.kit ? 33 : 36, K1 = S.kit ? 85 : 97, X = (k) => (k - K0) / (K1 - K0);
  const R = 12, y0 = 0.32, y1 = 0.96, Y = (s) => (y0 + y1) / 2 + (clamp(s, -R, R) / R) * ((y1 - y0) / 2);
  const lines = [{ pts: [[0, Y(0)], [1, Y(0)]], ghost: true }], bars = [], dots = [], labels = [];
  const kitTop = S.kit ? 0.8 : 0.24;                                              // (a kit: a sound a key, its zones tall)
  if (S.none) return { lines, labels: [{ text: "NO AUDIO HERE", x: 0.5, y: 0.6, align: "center", valign: "middle" }], label: `${S.name} · ${st(tune)} ST`, grid: { cols: 0, rows: 0 } };
  const own = (k) => { let z = null; for (const x of S.zones) if (k >= x.lo && k <= x.hi) z = x; return z; };   // (the last zone that holds it)
  let run = null;
  for (let k = K0; k <= K1 && !S.kit; k++) {                                                // one line per run of keys on one zone
    const z = k < K1 ? own(k) : null, off = (k2) => k2 + tune - z.root16 / 16;
    if (!z || !run || run.z !== z) { if (run) lines.push({ pts: run.pts }); run = z ? { z, pts: [] } : null; }
    if (z) run.pts.push([X(k), Y(off(k))], [X(k + 1), Y(off(k + 1))]);
  }
  if (run) lines.push({ pts: run.pts });
  if (S.kit) lines.length = 0;
  const c4 = own(60);
  for (const z of S.zones) {
    const a = X(Math.max(z.lo, K0)), b = X(Math.min(z.hi + 1, K1));
    if (b <= a) continue;
    bars.push({ x0: a + 0.002, x1: b - 0.002, y0: 0.13, y1: kitTop, ghost: S.kit ? !KIT_STRIP.includes(z.hit) : z !== c4 });
    const rk = z.root16 / 16;
    if (!S.kit && rk >= K0 && rk < K1) dots.push([X(rk + 0.5), Y(tune)]);
  }
  for (let k = Math.ceil(K0 / 12) * 12; k < K1; k += 12) labels.push({ text: noteName(k), x: X(k), y: 0.02, align: k === Math.ceil(K0 / 12) * 12 && X(k) < 0.04 ? "left" : "center" });
  if (S.kit) for (const [k, nm] of [[35.5, "KICK"], [49, "CRASH"], [63, "CONGA"]]) labels.push({ text: nm, x: X(k), y: 0.98, align: "center", valign: "top", color: "text" });
  const c4off = c4 ? 60 + tune - c4.root16 / 16 : null;
  return { lines, bars, dots, labels, marks: [X(60.5)], grid: { cols: 0, rows: 0 },
    label: `${S.kit ? "GM KIT" : S.name} · ${S.zones.length} ZONES · C4 ${c4 ? st(Math.round(c4off)) + " ST" : "SILENT"}${S.kit && tune ? ` · ${st(tune)} ST` : ""}` };
}

// ---- the tone path (sample_render): BITS, DRV, CUT --------------------------------------------------------------------
const poleA = (e, m) => (4000 + ((clamp((e[4] << 8) + (m.cutoff || 0), 0, 127 << 8) * 28767) >> 15)) / 32768;
const poleHz = (a) => Math.min((-Math.log(1 - Math.min(a, 0.9999)) * FS) / (2 * Math.PI), 20000);
const toneTxt = (fc) => (fc >= 19999 ? "OPEN" : fmtHz(fc));
const USR_CYC = Array.from({ length: 65 }, (_, i) => { const ph = (i / 64) * 2; return 0.7 * Math.sin(2 * Math.PI * ph) + 0.25 * Math.sin(4 * Math.PI * ph) + 0.12 * Math.sin(6 * Math.PI * ph); });

function gritPic(e, m, ctx) {
  const S = setOf(e[0], ctx), cyc = S.cyc || USR_CYC, shape = !S.cyc;
  const lvl = S.kit ? 0.8 : S.env ? Math.min(0.9, Math.pow(levelAt(S.env, 0.3), 2)) : 0.6;
  const sh = Math.trunc(clamp(e[2], 0, 127) / 10), drv = clamp(e[6], 0, 127), a = poleA(e, m);
  const hz = 440 * Math.pow(2, ((m.pitch16 || NOTE16_C4) / 16 + clamp(e[1], -24, 24) - 69) / 12);
  const N = clamp(Math.round((2 * FS) / hz), 60, 1400), src = [], out = [];       // two cycles, one point an output sample
  for (let i = 0; i <= N; i++) src.push(levelAt(cyc.map((v) => (v + 1) / 2), i / N) * 2 - 1);
  const proc = (x) => {
    let s = x * lvl * 32768;
    if (sh) s = Math.floor(s / Math.pow(2, sh)) * Math.pow(2, sh);
    if (drv) s = 32768 * Math.tanh(clamp((s + (s * drv * 600) / 32768) / 32768, -2, 2));
    return s / 32768;
  };
  let y = 0;
  for (let pass = 0; pass < 3; pass++) for (let i = 0; i <= N; i++) { y += (proc(src[i]) - y) * a; if (pass === 2) out.push(y); }   // (settled: a periodic wave)
  const P2 = 200, pick = (arr, j) => arr[Math.round((j / P2) * N)];
  const ln = (arr) => Array.from({ length: P2 + 1 }, (_, j) => [j / P2, 0.5 + clamp(pick(arr, j), -1.1, 1.1) * 0.42]);
  const lines = [{ pts: ln(src.map((v) => v * lvl)), ghost: true }, { pts: ln(out), fill: "mid" }];
  const parts = [sh ? `${16 - sh} BIT` : "16 BIT", drv ? `DRV ${Math.round((drv * 100) / 127)}%` : "", `TONE ${toneTxt(poleHz(a))}`].filter(Boolean);
  return { lines, label: parts.join(" · "), labels: shape ? [{ text: "TYPICAL WAVE", x: 0.01, y: 0.98, valign: "top" }] : [], grid: { cols: 4, rows: 4 } };
}

function tonePic(e, m) {
  const a = poleA(e, m), fc = poleHz(a);
  const dbs = FREQS.map((f) => { const w = (2 * Math.PI * Math.min(f, FS / 2)) / FS; return dB(a / Math.hypot(1 - (1 - a) * Math.cos(w), (1 - a) * Math.sin(w))); });
  const drv = clamp(e[6], 0, 127), lift = drv ? dB(Math.tanh(0.3 * (1 + (drv * 600) / 32768)) / Math.tanh(0.3)) : 0;   // DRV's gain on a mid level
  return { lines: [{ pts: dbs.map((v, i) => [i / RESP_N, dbY(v + lift)]), fill: "bottom" }], marks: [freqX(fc)],
    label: `${toneTxt(fc)}${drv ? ` · +${Math.round(lift * 10) / 10} DB` : ""}`, grid: { cols: 3, rows: 3, logX: true } };
}

// the presets (tools/gen_samples.py SET_PRESETS / EXTRA_PRESETS as SMP_PRESET_TABLE has them: SET filled in, LOOP 1)
const ex = (name, e, env, more = {}) => ({ name, e, p: { [P.ATK]: env[0], [P.DEC]: env[1], [P.SUS]: env[2], [P.REL]: env[3], ...more } });
export default {
  pages: ["SET", "TONE"],
  defaults: [0, 0, 0, 1, 127, 0, 0, 0],
  examples: [
    ex("GRAND PNO", [0, 0, 0, 1, 127, 0, 0, 0], [0, 110, 0, 58]),
    ex("UP BASS", [1, 0, 0, 1, 118, 0, 12, 0], [0, 127, 127, 26]),
    ex("LOFI FLUTE", [5, 0, 12, 1, 100, 0, 0, 0], [12, 80, 120, 60], { [P.LD_PIT]: 1, [P.LRATE]: 89, [P.LFADE]: 40 }),
    ex("DUSTY PNO", [0, 0, 34, 1, 96, 0, 24, 0], [0, 98, 0, 52]),
    ex("DEEP BASS", [1, -12, 0, 1, 90, 0, 40, 0], [0, 127, 127, 30]),
    ex("GM KIT", [7, 0, 0, 0, 127, 0, 0, 0], [0, 127, 127, 60]),
  ],
  graphs: [
    { id: "zone", title: "SAMPLE", page: 1, wide: true, h: 150, why: "the zone C4 plays in time: where it loops or ends, how TUNE stretches it, what BITS leaves of its tail" },
    { id: "keys", title: "KEYS", page: 1, h: 132, why: "which zone each key plays and how far it is pitched off its root, so you see where a set sounds natural" },
    { id: "grit", title: "GRIT", page: 2, h: 132, why: "two real cycles of the sample through BITS, DRV and CUT, the clean wave faint behind" },
    { id: "tone", title: "TONE", page: 2, h: 88, why: "how much top CUT's gentle low-pass leaves" },
  ],
  draw: { zone: zonePic, keys: keysPic, grit: gritPic, tone: tonePic },
};
