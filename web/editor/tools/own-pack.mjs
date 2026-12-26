// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF original sounds for the engines that have no outside source (Product Owner's spec,
// community/spec-sonidos-propios-es.txt): seeds = each engine's factory presets; variations of the engine's 8 values,
// the envelope, LFO and sends within the ranges the unit itself describes (DESC); played on the emulator
// (docs/emu/livenperf.wasm), dropped when silent or clipping, levelled, then the most distinct kept (farthest-point on
// a spectrum + envelope fingerprint, the factory presets counted as already taken). Names: descriptive, no brands.
//   node web/editor/tools/own-pack.mjs <out dir> [ENGINE=count ...]     (PROBE=1: list each engine's presets and ids)
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { Link, splitFrames } from "../js/proto.js";
import { Store } from "../js/store.js";
import { SoundEditor } from "../js/sound.js";
import { soundFile } from "../js/soundfile.js";
globalThis.btoa ??= (s) => Buffer.from(s, "binary").toString("base64");
globalThis.atob ??= (s) => Buffer.from(s, "base64").toString("binary");
const root = join(dirname(fileURLToPath(import.meta.url)), "../../..");
const mod = await WebAssembly.compile(readFileSync(join(root, "docs/emu/livenperf.wasm")));
const imports = {};
for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (imports[i.module] ??= {})[i.name] = () => 0;
const ex = (await WebAssembly.instantiate(mod, imports)).exports;
ex._initialize(); ex.web_nor_erase(); ex.web_master(700); ex.web_boot();
const SR = 44100;
let cap = null, wav = null;                                               // when set: the samples rendered go here
const render = (n) => {
  for (let k = 0; k < n; k += 512) {
    const m = Math.min(512, n - k);
    ex.web_render(m);
    if (cap || wav) { const l = new Float32Array(ex.memory.buffer, ex.web_out_l(), m), r = new Float32Array(ex.memory.buffer, ex.web_out_r(), m);
      for (let i = 0; i < m; i++) { if (cap) cap.push(Math.max(Math.abs(l[i]), Math.abs(r[i])), (l[i] + r[i]) / 2); if (wav) wav.push(l[i], r[i]); } }
  }
};
const run = (ms) => render(Math.round((ms * SR) / 1000));
run(3000);
const link = new Link((d) => {
  new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), d.length).set(d);
  const len = ex.web_sysex(d.length);
  const out = len ? Uint8Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_out(), len)) : [];
  setTimeout(() => { for (const f of splitFrames(out)) link.receive(f); run(20); }, 0);
}, { timeout: 2000 });
const rq = (r, o) => link.request(r, { ...o, timeout: 3000 });

const st = new Store(); const info = await st.read(rq);
const np = info.pcount, se = new SoundEditor(rq, info);
await se.borrow(0);

// one note (bass an octave down) held 1.2 s and let go 0.8 s: peak, and RMS while held (dBFS)
const CH = +(process.env.CH || 0);
function measure(note) {
  run(300);
  cap = [];
  ex.web_midi(0x90 | CH, note, 100); run(1200);
  ex.web_midi(0x80 | CH, note, 0); run(800);
  const a = cap; cap = null;
  // the loudness: RMS of the loudest 0.3 s while held (a pluck is as loud as its attack, not as its 1.2 s average)
  let pk = 0;
  const W = Math.round(0.3 * SR), held = Math.min(a.length / 2, Math.round(1.2 * SR)), sq = new Float64Array(held + 1);
  for (let i = 0; i < a.length; i += 2) pk = Math.max(pk, a[i]);
  for (let k = 0; k < held; k++) sq[k + 1] = sq[k] + a[2 * k + 1] ** 2;
  let best = 0; for (let k = W; k <= held; k += 256) best = Math.max(best, sq[k] - sq[k - W]);
  const s = best, n = W;
  const db = (x) => (x > 0 ? 20 * Math.log10(x) : -120);
  return { peak: db(pk), rms: db(Math.sqrt(s / Math.max(1, n))) };
}
// what goes in the WAV (Jim): two notes, the second a fifth up and tied (it starts before the first is let go), so the
// glide and the legato sound where the sound has them: 0.9 s + 1 s held, 0.8 s to let go
function demo(note) {
  run(300);
  wav = [];
  ex.web_midi(0x90 | CH, note, 100); run(800);
  ex.web_midi(0x90 | CH, note + 7, 100); run(100);
  ex.web_midi(0x80 | CH, note, 0); run(900);
  ex.web_midi(0x80 | CH, note + 7, 0); run(800);
  const a = wav; wav = null; return a;
}
async function load(engine, preset, p) {
  if (!(await se.put({ engine, preset, np, p }))) { await rq([12, [engine, preset]]).catch(() => {}); throw new Error("TRACK_PUT refused"); }
  run(50);
}

const ENG = (n) => info.engines.indexOf(n);
const PE0 = info.pe0;
// an engine's factory presets (their values) and the description of its ids
async function seeds(name) {
  const eng = ENG(name), list = (await se.presetNames(eng)).list || [], out = [];
  for (let k = 0; k < list.length; k++) {
    const d = { kind: 1, engine: eng, preset: k, np, p: new Array(np).fill(0) };
    await se.preset(d, eng, k);
    d.p[0] = 100; d.p[39] = 0; d.p[40] = 0;
    out.push({ name: list[k], preset: k, p: d.p.slice() });
  }
  await se.preset({ kind: 1, engine: eng, preset: 0, np, p: new Array(np).fill(0) }, eng, 0);
  const ids = [...Array(8).keys()].map((i) => PE0 + i).concat([1, 2, 3, 4, 9, 10, 13, 14, 16, 33, 34, 35, 36, 37, 38]);
  const desc = await se.describe(eng, ids, true);
  return { eng, list: out, desc };
}
if (process.env.PROBE) {
  for (const n of process.argv.slice(3)) {
    const s = await seeds(n);
    console.log(`== ${n} (${s.eng}): ${s.list.map((x) => x.name).join(", ")}`);
    for (const [id, d] of Object.entries(s.desc)) if (d && +id >= PE0) console.log(`  ${id} ${d.label} ${d.min}..${d.max} def ${d.def}${d.names.length ? " [" + d.names.join(" ") + "]" : ""}`);
  }
  process.exit(0);
}

// ---- the plan: engine -> how many, the kinds it makes and its nouns (no brands, no models)
const PLAN = {
  TINE: { n: 25, cats: ["KEYS", "KEYS", "KEYS", "PLCK", "PAD"], noun: { KEYS: ["TINE", "EP", "KEYS", "TINES", "STAGE EP", "EP KEYS"], PLCK: ["TINE BELL", "BELL EP", "CHIME"], PAD: ["TINE PAD", "EP PAD", "HAZE"] } },
  CLAV: { n: 20, cats: ["KEYS", "PLCK", "BASS", "STAB"], noun: { KEYS: ["CLAV", "FUNK KEY", "KEYS"], PLCK: ["CLAV PICK", "PLUCK", "PICK"], BASS: ["CLAV BASS", "LOW CLAV"], STAB: ["CLAV STAB", "STAB", "HIT"] } },
  STRINGS: { n: 25, cats: ["PAD", "PAD", "PAD", "STAB", "BASS"], noun: { PAD: ["STRINGS", "ENSEMBLE", "SECTION", "STR PAD"], STAB: ["STR STAB", "STACCATO", "SPICCATO", "STRING HIT"], BASS: ["LOW STRING", "CELLOS", "BASSES"] } },
  PHASE: { n: 20, cats: ["BASS", "LEAD", "PAD", "KEYS", "PLCK", "STAB"], noun: { BASS: ["PD BASS", "PHASE BASS", "BASS"], LEAD: ["PD LEAD", "PHASE LEAD", "LEAD"], PAD: ["PD PAD", "PHASE PAD", "PAD"], KEYS: ["PD KEYS", "PD PIANO", "KEYS"], PLCK: ["PD PLUCK", "PLUCK", "PING"], STAB: ["PD BRASS", "PD STAB", "STAB", "BRASS"] } },
  PHYS: { n: 20, cats: ["PLCK", "PLCK", "KEYS", "PAD", "FX"], noun: { PLCK: ["PLUCK", "STRING", "MALLET", "DRUM"], KEYS: ["BARS", "BELLS"], PAD: ["BOWED", "DRONE"], FX: ["METAL", "RESONANCE"] } },
  REED: { n: 20, cats: ["KEYS", "LEAD", "PAD"], noun: { KEYS: ["ACCORDION", "BOX", "HARMONIUM"], LEAD: ["HARP", "REED LEAD", "BANDO", "MELODICA"], PAD: ["REED PAD", "BELLOWS"] } },
  LA: { n: 20, cats: ["PAD", "KEYS", "PLCK", "BASS"], noun: { PAD: ["LA PAD", "AIR PAD", "VOX PAD"], KEYS: ["LA KEYS", "DIGI KEYS", "BELL"], PLCK: ["LA PLUCK", "MALLET", "PLUCK"], BASS: ["LA BASS", "BASS", "SUB"] } },
  BLADE: { n: 20, cats: ["STAB", "PAD", "LEAD"], noun: { STAB: ["BRASS", "HORNS", "BLADE"], PAD: ["BLADE PAD", "STRINGS"], LEAD: ["BLADE LEAD", "SOLO"] } },
  VOICE: { n: 15, cats: ["PAD", "LEAD", "BASS"], noun: { PAD: ["CHOIR", "AAH", "OOH", "VOX"], LEAD: ["TALKER", "VOX LEAD", "VOWEL"], BASS: ["VOX BASS", "LOW VOX", "GROWL"] } },
  WHEEL: { n: 25, cats: ["KEYS"], noun: { KEYS: ["ORGAN", "DRAWBARS", "COMBO", "TONEWHEEL", "GOSPEL", "JAZZ ORGAN", "ROCK ORGAN", "CHAPEL"] } },
  FM6: { n: 20, cats: ["KEYS", "PLCK", "BASS", "PAD"], noun: { KEYS: ["FM KEYS", "FM PIANO", "FM BELL", "EP", "BELL", "PIANO"], PLCK: ["MARIMBA", "FM PLUCK", "KALIMBA", "PLUCK"], BASS: ["FM BASS", "BASS", "SUB"], PAD: ["FM PAD", "PAD", "GLASS"] } },
  OPS4: { n: 20, cats: ["KEYS", "PLCK", "BASS", "PAD", "LEAD"], noun: { KEYS: ["FM KEYS", "FM BELL", "FM PIANO", "EP", "BELLS"], PLCK: ["FM MALLET", "FM PLUCK", "MALLET", "VIBES"], BASS: ["FM BASS", "BASS", "SUB"], PAD: ["FM PAD", "PAD"], LEAD: ["FM LEAD", "LEAD", "WHISTLE"] } },
  CHIP: { n: 15, cats: ["LEAD", "BASS", "PLCK", "STAB"], noun: { LEAD: ["CHIP LEAD", "8BIT LEAD", "SQUARE", "PULSE"], BASS: ["CHIP BASS", "8BIT BASS", "TRI BASS"], PLCK: ["CHIP PLUCK", "BLIP", "BLEEP"], STAB: ["CHIP STAB", "CHORD", "ZAP"] } },
  NOISE: { n: 15, cats: ["FX", "FX", "PLCK"], noun: { FX: ["WIND", "SURF", "STORM", "HISS", "RISER", "AIR"], PLCK: ["NOISE HIT", "SHAKER", "SNARE"] } },
  ACID: { n: 20, cats: ["BASS", "BASS", "LEAD"], noun: { BASS: ["ACID", "ACID BASS", "SQUELCH", "RUBBER"], LEAD: ["ACID LEAD", "ACID LINE", "SCREAM"] } },
};
// the envelope and the rest of a kind: [lo, hi] of each id (ATK 1, DEC 2, SUS 3, REL 4, VOICE 37 (1 mono), GLIDE 38, TRANS 28)
const KIND = {
  KEYS: { 1: [0, 12], 2: [55, 95], 3: [30, 100], 4: [35, 65] },
  PLCK: { 1: [0, 6], 2: [35, 75], 3: [0, 25], 4: [30, 60] },
  PAD: { 1: [55, 95], 2: [70, 110], 3: [90, 127], 4: [70, 105] },
  LEAD: { 1: [0, 25], 2: [60, 100], 3: [95, 127], 4: [20, 55], 37: [1, 1], 38: [0, 45] },
  BASS: { 1: [0, 5], 2: [40, 85], 3: [40, 115], 4: [10, 40], 28: [-12, -12] },
  STAB: { 1: [0, 12], 2: [40, 75], 3: [20, 80], 4: [30, 60] },
  FX: { 1: [0, 100], 2: [40, 120], 3: [0, 127], 4: [40, 110] },
};
const ARGS = Object.fromEntries(process.argv.slice(3).map((a) => a.split("=")).map(([k, v]) => [k, +v]));
const OUT = process.argv[2];
let seed = 12345;
const rnd = () => ((seed = (seed * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff);
const pick = (a) => a[Math.floor(rnd() * a.length)];
const gauss = () => { let s = 0; for (let i = 0; i < 6; i++) s += rnd(); return s - 3; };
const clamp = (v, d) => Math.max(d.min, Math.min(d.max, Math.round(v)));

// a fingerprint: 24 log bands of the held note's spectrum (dB about their mean) + 12 points of the envelope (dB)
function fft(re, im) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) { let b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; } }
  for (let len = 2; len <= n; len <<= 1) { const a = (-2 * Math.PI) / len, wr = Math.cos(a), wi = Math.sin(a);
    for (let i = 0; i < n; i += len) { let cr = 1, ci = 0; for (let k = 0; k < len / 2; k++) { const ur = re[i + k], ui = im[i + k], vr = re[i + k + len / 2] * cr - im[i + k + len / 2] * ci, vi = re[i + k + len / 2] * ci + im[i + k + len / 2] * cr;
      re[i + k] = ur + vr; im[i + k] = ui + vi; re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi; const t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } } }
}
function fingerprint(audio) {           // audio: interleaved stereo of demo()
  const mono = new Float64Array(audio.length / 2); for (let i = 0; i < mono.length; i++) mono[i] = (audio[2 * i] + audio[2 * i + 1]) / 2;
  const N = 2048, bands = new Float64Array(24); let frames = 0;
  for (let s = Math.round(0.35 * SR); s + N < Math.round(0.95 * SR); s += N) {
    const re = new Float64Array(N), im = new Float64Array(N);
    for (let i = 0; i < N; i++) re[i] = mono[s + i] * (0.5 - 0.5 * Math.cos((2 * Math.PI * i) / N));
    fft(re, im); frames++;
    for (let k = 1; k < N / 2; k++) { const hz = (k * SR) / N; if (hz < 40) continue; const b = Math.min(23, Math.floor((24 * Math.log(hz / 40)) / Math.log(16000 / 40))); bands[b] += re[k] * re[k] + im[k] * im[k]; }
  }
  const db = [...bands].map((x) => 10 * Math.log10(x / Math.max(1, frames) + 1e-12));
  const m = db.reduce((a, b) => a + b, 0) / db.length;
  const env = []; const W = Math.floor(mono.length / 12);
  for (let k = 0; k < 12; k++) { let s = 0; for (let i = k * W; i < (k + 1) * W; i++) s += mono[i] * mono[i]; env.push(10 * Math.log10(s / W + 1e-12)); }
  const em = Math.max(...env);
  let cen = 0, tot = 0; for (let b = 0; b < 24; b++) { const w = 10 ** (db[b] / 10); cen += b * w; tot += w; }
  return { spec: db.map((x) => Math.max(-40, x - m)), env: env.map((x) => Math.max(-50, x - em)), centroid: cen / (tot || 1) };
}
const dist = (a, b) => { let s = 0; for (let i = 0; i < 24; i++) s += Math.abs(a.spec[i] - b.spec[i]); let e = 0; for (let i = 0; i < 12; i++) e += Math.abs(a.env[i] - b.env[i]); return s / 24 + (0.5 * e) / 12; };

// the level target, as the other packs: the loudest of LADDER / DCO / SUPERSAW INIT, 2 dB down
const ref = [];
for (const n of ["LADDER", "DCO", "SUPERSAW"]) { const e = ENG(n), names = (await se.presetNames(e)).list, k = Math.max(0, names.findIndex((x) => /^\s*INIT/i.test(x)));
  const d = { kind: 1, engine: e, preset: k, np, p: new Array(np).fill(0) }; await se.preset(d, e, k); d.p[0] = 100; d.p[39] = 0; d.p[40] = 0; await load(e, k, d.p); ref.push(measure(60).rms); }
const TARGET = Math.max(...ref) - 2;
console.log("target", TARGET.toFixed(1));

async function play(eng, preset, p, note) {
  await load(eng, preset, p);
  let m = measure(note);
  if (m.rms < -60) return { why: "silent" };
  for (let i = 0; i < 2 && Math.abs(m.rms - TARGET) > 1; i++) {
    const lv = Math.max(0, Math.min(127, Math.round(p[0] + 2 * (TARGET - m.rms))));
    if (lv === p[0]) break; p[0] = lv; await load(eng, preset, p); m = measure(note);
  }
  if (m.peak > -0.3) return { why: "clips" };
  if (Math.abs(m.rms - TARGET) > 6) return { why: "level" };
  const audio = demo(note);
  return { m, audio, fp: fingerprint(audio) };
}

const ADJ = { bright: ["BRIGHT", "GLASS", "CRISP", "SHINY"], dark: ["DARK", "DEEP", "MELLOW", "VELVET"], warm: ["WARM", "ROUND", "SOFT", "SMOOTH"],
  slow: ["SLOW", "SWELL", "DREAM", "FLOAT"], short: ["SHORT", "TIGHT", "SNAP"], trem: ["TREM", "WAVY", "PULSE"], wide: ["WIDE", "LUSH", "CHORUS"],
  dirty: ["DIRTY", "GRIT", "RASP", "BITE"], hall: ["HALL", "SPACE", "ROOM"], glide: ["GLIDE", "SLIDE"] };
function nameFor(engName, cat, c, used) {
  const nouns = PLAN[engName].noun[cat] || Object.values(PLAN[engName].noun)[0];
  const p = c.p, fp = c.fp;
  const tags = [];
  if (p[33] > 30) tags.push("dirty"); if (p[16] > 30) tags.push("trem"); if (p[34] > 50) tags.push("wide"); if (p[38] > 15) tags.push("glide");
  if (p[1] > 60) tags.push("slow"); if (p[3] < 20 && p[2] < 60) tags.push("short"); if (p[36] > 70) tags.push("hall");
  tags.push(fp.centroid > 9 ? "bright" : fp.centroid < 6 ? "dark" : "warm");
  for (let t = 0; t < 40; t++) {
    const adj = pick(ADJ[tags[Math.min(tags.length - 1, Math.floor(rnd() * tags.length))]]), noun = pick(nouns);
    const nm = adj + " " + noun;
    if (nm.length <= 12 && !used.has(nm)) { used.add(nm); return nm; }
  }
  const EXTRA = ["AIRY", "HAZY", "COLD", "GOLD", "DUSTY", "SILK", "RAW", "FAT", "THIN", "LOFI", "NEO", "RETRO", "SUNNY", "NIGHT", "CLEAN", "FUZZ", "SOUL", "LAZY", "STEEL", "CLOUD", "ICE", "OLD", "BLUE", "RED", "NOIR", "PURE", "TAPE", "VINYL", "MOON", "SUN", "STAR", "DUSK", "DAWN", "FOG", "RAIN", "SALT", "MILK", "HONEY", "IRON", "WOOD", "STONE", "AMBER", "JADE"];
  for (let t = 0; t < 200; t++) { const nm = pick(EXTRA) + " " + pick(nouns); if (nm.length <= 12 && !used.has(nm)) { used.add(nm); return nm; } }
  for (let k = 2; ; k++) { const nn = pick(nouns.filter((x) => x.length <= 9).concat(nouns[0].split(" ")[0].slice(0, 9))), nm = nn + " " + k; if (!used.has(nm)) { used.add(nm); return nm; } }
}

const ORGAN_ENV = { 1: [0, 3], 2: [70, 110], 3: [127, 127], 4: [10, 40] };
const FIX = { FM6: new Set([PE0 + 7]), OPS4: new Set([PE0 + 7]) };          // (FM6 PTCH: the voice stays the seed's, a user bank B voice may differ)
const out = [], used = new Set(), allDropped = {};
mkdirSync(OUT, { recursive: true });
for (const [engName, plan] of Object.entries(PLAN)) {
  const n = ARGS[engName] ?? (Object.keys(ARGS).length ? 0 : plan.n);
  if (!n) continue;
  const S = await seeds(engName), eng = S.eng, D = S.desc;
  for (const x of S.list) used.add(x.name);
  const base = [];
  for (const x of S.list) { const r = await play(eng, x.preset, x.p.slice(), /BASS/.test(x.name) ? 48 : 60); if (r.fp) base.push(r.fp); }
  const seedsOk = S.list.filter((x) => !/^\s*INIT/i.test(x.name));
  const cands = [], dropped = {};
  for (let t = 0; t < n * 4; t++) {
    const s = pick(seedsOk), p = s.p.slice();
    let cat = /BASS/.test(s.name) && rnd() < 0.7 ? "BASS" : pick(plan.cats);
    if (!plan.cats.includes(cat)) cat = plan.cats[0];
    const K = engName === "WHEEL" ? ORGAN_ENV : KIND[cat];
    for (const [id, [lo, hi]] of Object.entries(K)) p[id] = clamp(lo + rnd() * (hi - lo), D[id] || { min: -127, max: 127 });
    if (cat !== "BASS" && p[28] === -12) p[28] = 0;
    if (cat !== "LEAD" && engName !== "ACID") { p[37] = 0; p[38] = 0; }
    for (let i = 0; i < 8; i++) {
      const id = PE0 + i, d = D[id];
      if (!d || d.max <= d.min || (FIX[engName] && FIX[engName].has(id)) || d.label === "-") continue;
      if (d.names.length) { if (rnd() < 0.3) p[id] = d.min + Math.floor(rnd() * (d.max - d.min + 1)); }
      else if (rnd() < 0.6) p[id] = clamp(p[id] + gauss() * 0.22 * (d.max - d.min), d);
    }
    // the sends and a tremolo now and then (each within the unit's own range)
    const R = (id, lo, hi) => { if (D[id]) p[id] = clamp(lo + rnd() * (hi - lo), D[id]); };
    if (rnd() < 0.35) R(34, 40, 90); else if (rnd() < 0.5) p[34] = 0;
    if (rnd() < 0.3) R(35, 20, 50); else p[35] = 0;
    if (rnd() < 0.5) R(36, 25, 70);
    if (rnd() < 0.15 && !/PAD/.test(cat)) R(33, 20, 50); else if (rnd() < 0.5) p[33] = 0;
    if ((engName === "TINE" || engName === "WHEEL" || cat === "PAD") && rnd() < 0.2) { R(16, 20, 50); R(9, 50, 80); p[10] = 0; }
    const note = cat === "BASS" ? 48 : 60;
    const r = await play(eng, s.preset, p, note);
    if (!r.fp) { dropped[r.why] = (dropped[r.why] || 0) + 1; continue; }
    cands.push({ seed: s.name, preset: s.preset, cat, p, ...r });
  }
  // the most distinct: farthest from the factory presets and from those already kept
  const keep = [], FLOOR = 1.5;
  const minD = cands.map((c) => Math.min(Infinity, ...base.map((b) => dist(c.fp, b))));
  // each kind its share (as often as the plan names it), the most distinct within it
  const quota = {}; for (const c of plan.cats) quota[c] = (quota[c] || 0) + n / plan.cats.length;
  const got = {};
  while (keep.length < n) {
    const open = (c) => (got[c.cat] || 0) < Math.round(quota[c.cat] || 0) || plan.cats.every((k) => (got[k] || 0) >= Math.round(quota[k] || 0) || !cands.some((x) => !x.taken && x.cat === k));
    let bi = -1; for (let i = 0; i < cands.length; i++) if (!cands[i].taken && open(cands[i]) && (bi < 0 || minD[i] > minD[bi])) bi = i;
    if (bi < 0 || minD[bi] < FLOOR) break;
    const c = cands[bi]; c.taken = true; keep.push(c); got[c.cat] = (got[c.cat] || 0) + 1;
    for (let i = 0; i < cands.length; i++) minD[i] = Math.min(minD[i], dist(cands[i].fp, c.fp));
  }
  for (const c of keep) {
    const name = nameFor(engName, c.cat, c, used);
    out.push({ name, kind: 1, cat: c.cat, engine: eng, np, p: c.p, credit: "LIVEnPERF original", license: "CC-BY-4.0", author: "LIVEnPERF",
      from: `${engName} from ${c.seed}`, audio: c.audio, rms: +c.m.rms.toFixed(1), peak: +c.m.peak.toFixed(1) });
  }
  allDropped[engName] = { tried: n * 4, ok: cands.length, kept: keep.length, ...dropped };
  console.log(engName, JSON.stringify(allDropped[engName]));
}
await se.close().catch(() => {});
const id = process.env.PACK_ID || "own-1";
const rows = out.map((d) => ({ name: d.name, engine: info.engines[d.engine], board: 0, firmware: "", notes: "LIVEnPERF original. This sound is licensed CC BY 4.0 (author: LIVEnPERF).",
  data: (() => { const f = soundFile([d], info); f.sounds[0].credit = d.credit; f.sounds[0].license = d.license; f.sounds[0].pack = id; return f; })() }));
writeFileSync(join(OUT, `${id}.json`), JSON.stringify({ format: "livenperf-pack", name: "LIVEnPERF original sounds", license: "CC-BY-4.0", source: "LIVEnPERF", id, sounds: rows }));
const idx = [];
for (const cat of [...new Set(out.map((d) => d.cat))]) {
  const list = out.filter((d) => d.cat === cat), gap = new Array(Math.round(0.3 * SR) * 2).fill(0), all = [];
  for (const d of list) { idx.push(`${cat.padEnd(5)} ${(all.length / 2 / SR).toFixed(1).padStart(6)} s  ${d.name.padEnd(12)}  ${info.engines[d.engine].padEnd(8)}  ${d.from}`); for (const x of d.audio) all.push(x); for (const x of gap) all.push(x); }
  const N = all.length, b = Buffer.alloc(44 + N * 2);
  b.write("RIFF", 0); b.writeUInt32LE(36 + N * 2, 4); b.write("WAVEfmt ", 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(2, 22);
  b.writeUInt32LE(SR, 24); b.writeUInt32LE(SR * 4, 28); b.writeUInt16LE(4, 32); b.writeUInt16LE(16, 34); b.write("data", 36); b.writeUInt32LE(N * 2, 40);
  for (let i = 0; i < N; i++) b.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(all[i] * 32767))), 44 + i * 2);
  writeFileSync(join(OUT, `own-${cat.toLowerCase()}.wav`), b);
  writeFileSync(join(OUT, `own-${cat.toLowerCase()}.lnpsound`), JSON.stringify(soundFile(list, info)));
}
writeFileSync(join(OUT, "own-index.txt"), idx.join("\n") + "\n");
writeFileSync(join(OUT, "own-summary.json"), JSON.stringify(allDropped, null, 1));
console.log(`\n${out.length} sounds -> ${OUT}`);
process.exit(0);
