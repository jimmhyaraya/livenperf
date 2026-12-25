// SPDX-License-Identifier: GPL-3.0-only
// "Find the closest sound", the 1-day test (Product Owner, funciones-nuevas/buscar-sonido-parecido-evaluacion-es.txt §6):
// does a hand-made fingerprint find a sound back from a recording of it? No UI: a measurement.
//   node web/editor/tools/similar-test.mjs <out dir> [N queries, def 300]
// Index: every Community sound (web/editor/packs/*.json) played on the emulator (docs/emu/livenperf.wasm) at C2, C3, C4,
// velocity 100, 1.5 s held + 0.5 s let go. Its fingerprint per note: 13 MFCC (c1..c13) mean and spread, centroid,
// rolloff, flatness, zero crossings, attack (to 90 %), decay (peak to -20 dB), brightness change; and the pitch YIN hears.
// Query: a sample of the sounds played again at E3, velocity 80, its pitch found by YIN (never the note we know), the
// index's fingerprints taken at that pitch (between its notes), z-scored, the nearest 5 by a weighted Euclidean
// distance. Counted: the same sound in the top 1 / top 5, the same family (cat) and the same engine in the top 5. Again
// with pink noise 20 dB under the sound (a recording). Weights: flat, the envelope x3, the MFCC x2.
import { readFileSync, writeFileSync, mkdirSync, readdirSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { gzipSync } from "node:zlib";
import { Link, splitFrames } from "../js/proto.js";
import { Store } from "../js/store.js";
import { SoundEditor } from "../js/sound.js";
globalThis.btoa ??= (s) => Buffer.from(s, "binary").toString("base64");
globalThis.atob ??= (s) => Buffer.from(s, "base64").toString("binary");
const here = dirname(fileURLToPath(import.meta.url)), root = join(here, "../../..");
const OUT = process.argv[2], NQ = +(process.argv[3] || 300);
mkdirSync(OUT, { recursive: true });
const mod = await WebAssembly.compile(readFileSync(join(root, "docs/emu/livenperf.wasm")));
const imports = {};
for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (imports[i.module] ??= {})[i.name] = () => 0;
const ex = (await WebAssembly.instantiate(mod, imports)).exports;
ex._initialize(); ex.web_nor_erase(); ex.web_master(700); ex.web_boot();
const SR = 44100;
let cap = null;
const render = (n) => {
  for (let k = 0; k < n; k += 512) {
    const m = Math.min(512, n - k);
    ex.web_render(m);
    if (cap) { const l = new Float32Array(ex.memory.buffer, ex.web_out_l(), m), r = new Float32Array(ex.memory.buffer, ex.web_out_r(), m); for (let i = 0; i < m; i++) cap.push((l[i] + r[i]) / 2); }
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

async function play(s, note, vel) {
  const eng = info.engines.indexOf(s.engine);
  if (eng < 0 || !(await se.put({ engine: eng, preset: 0, np, p: s.p }))) return null;
  run(300);
  cap = [];
  ex.web_midi(0x90, note, vel); run(1500);
  ex.web_midi(0x80, note, 0); run(500);
  const a = Float64Array.from(cap); cap = null;
  ex.web_midi(0xB0, 123, 0); run(30);
  return a;
}

// ---- the fingerprint (all of it would run in the browser as it is)
function fft(re, im) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) { let b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; } }
  for (let len = 2; len <= n; len <<= 1) { const a = (-2 * Math.PI) / len, wr = Math.cos(a), wi = Math.sin(a);
    for (let i = 0; i < n; i += len) { let cr = 1, ci = 0; for (let k = 0; k < len / 2; k++) { const ur = re[i + k], ui = im[i + k], vr = re[i + k + len / 2] * cr - im[i + k + len / 2] * ci, vi = re[i + k + len / 2] * ci + im[i + k + len / 2] * cr;
      re[i + k] = ur + vr; im[i + k] = ui + vi; re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi; const t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } } }
}
const N = 2048, HOP = 1024, NMEL = 26, NMF = 13;
const HANN = Float64Array.from({ length: N }, (_, i) => 0.5 - 0.5 * Math.cos((2 * Math.PI * i) / N));
const mel = (f) => 2595 * Math.log10(1 + f / 700), imel = (m) => 700 * (10 ** (m / 2595) - 1);
const FB = (() => { const lo = mel(40), hi = mel(16000), pts = Array.from({ length: NMEL + 2 }, (_, i) => imel(lo + ((hi - lo) * i) / (NMEL + 1)));
  return Array.from({ length: NMEL }, (_, m) => { const w = new Float64Array(N / 2); for (let k = 1; k < N / 2; k++) { const f = (k * SR) / N; if (f > pts[m] && f < pts[m + 2]) w[k] = f <= pts[m + 1] ? (f - pts[m]) / (pts[m + 1] - pts[m]) : (pts[m + 2] - f) / (pts[m + 2] - pts[m + 1]); } return w; }); })();
const DCT = Array.from({ length: NMF }, (_, c) => Float64Array.from({ length: NMEL }, (_, m) => Math.cos((Math.PI * (c + 1) * (m + 0.5)) / NMEL)));   // (c1..c13: c0 = loudness, left out)
function yin(x, s0, len) {                          // the pitch in Hz, or 0
  const W = 1024, tauMax = Math.floor(SR / 30), tauMin = Math.floor(SR / 1500), d = new Float64Array(tauMax + 1);
  const hz = [];
  for (let s = s0; s + W + tauMax < s0 + len; s += 4096) {
    for (let t = 1; t <= tauMax; t++) { let a = 0; for (let i = 0; i < W; i++) { const v = x[s + i] - x[s + i + t]; a += v * v; } d[t] = a; }
    let run = 0, got = 0;
    for (let t = 1; t <= tauMax; t++) { run += d[t]; const c = (d[t] * t) / (run || 1); if (t >= tauMin && c < 0.15) { let tt = t; while (tt + 1 <= tauMax && d[tt + 1] < d[tt]) tt++; const a = d[tt - 1], b = d[tt], e = d[tt + 1] ?? b, den = a - 2 * b + e; got = SR / (tt + (den ? (a - e) / (2 * den) : 0)); break; } }
    if (got) hz.push(got);
  }
  if (hz.length < 2) return 0;
  hz.sort((a, b) => a - b); return hz[hz.length >> 1];
}
const NF = 2 * NMF + 7;   // per note: 26 MFCC + centroid, rolloff, flatness, zcr, attack, decay, brightness change
const ENVF = [2 * NMF + 4, 2 * NMF + 5, 2 * NMF + 6], MFF = [...Array(2 * NMF).keys()];
function features(x) {
  const held = Math.round(1.5 * SR);
  const fr = [];
  let peak = 0, pk = 0;
  const envW = 441, env = [];
  for (let s = 0; s + envW <= x.length; s += envW) { let e = 0; for (let i = 0; i < envW; i++) e += x[s + i] ** 2; env.push(Math.sqrt(e / envW)); }
  env.forEach((v, i) => { if (v > peak) { peak = v; pk = i; } });
  const on = Math.max(0, env.findIndex((v) => v > peak * 0.05));
  const att = Math.max(1, env.findIndex((v) => v >= peak * 0.9) - on) * 0.01;
  let dec = env.length - pk; for (let i = pk; i < env.length; i++) if (env[i] < peak * 0.1) { dec = i - pk; break; }
  const t0 = on * envW;
  for (let s = t0; s + N <= Math.min(x.length, t0 + held); s += HOP) {
    const re = new Float64Array(N), im = new Float64Array(N);
    let z = 0, e = 0; for (let i = 0; i < N; i++) { re[i] = x[s + i] * HANN[i]; e += x[s + i] ** 2; if (i && (x[s + i] >= 0) !== (x[s + i - 1] >= 0)) z++; }
    if (e / N < (peak * 0.01) ** 2) continue;
    fft(re, im);
    const p = new Float64Array(N / 2); let tot = 0, cen = 0, lg = 0;
    for (let k = 1; k < N / 2; k++) { p[k] = re[k] * re[k] + im[k] * im[k] + 1e-12; tot += p[k]; cen += p[k] * k; lg += Math.log(p[k]); }
    let acc = 0, roll = N / 2 - 1; for (let k = 1; k < N / 2; k++) { acc += p[k]; if (acc >= 0.85 * tot) { roll = k; break; } }
    const lm = FB.map((w) => { let a = 0; for (let k = 1; k < N / 2; k++) a += w[k] * p[k]; return Math.log(a + 1e-10); });
    fr.push({ mf: DCT.map((c) => c.reduce((a, v, m) => a + v * lm[m], 0)), cen: Math.log2(((cen / tot) * SR) / N), roll: Math.log2((roll * SR) / N), flat: Math.exp(lg / (N / 2 - 1)) / (tot / (N / 2 - 1)), zcr: z / N });
  }
  if (fr.length < 2) return null;
  const v = new Float64Array(NF), M = fr.length;
  for (let c = 0; c < NMF; c++) { const a = fr.map((f) => f.mf[c]), m = a.reduce((s, y) => s + y, 0) / M; v[c] = m; v[NMF + c] = Math.sqrt(a.reduce((s, y) => s + (y - m) ** 2, 0) / M); }
  const mean = (k) => fr.reduce((s, f) => s + f[k], 0) / M;
  v[2 * NMF] = mean("cen"); v[2 * NMF + 1] = mean("roll"); v[2 * NMF + 2] = Math.log10(mean("flat") + 1e-6); v[2 * NMF + 3] = mean("zcr");
  v[2 * NMF + 4] = Math.log10(att); v[2 * NMF + 5] = Math.log10(Math.max(1, dec) * 0.01);
  const q = Math.max(1, Math.floor(M / 4)), early = fr.slice(0, q).reduce((s, f) => s + f.cen, 0) / q, late = fr.slice(M - q).reduce((s, f) => s + f.cen, 0) / q;
  v[2 * NMF + 6] = late - early;
  const hz = yin(x, t0 + Math.round(0.1 * SR), Math.round(1.2 * SR));
  return { v, hz };
}
function pink(n, seed) {                          // Paul Kellet's filter on white noise
  let s = seed, b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0; const o = new Float64Array(n);
  for (let i = 0; i < n; i++) { s = (s * 1103515245 + 12345) & 0x7fffffff; const w = s / 0x3fffffff - 1;
    b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.969 * b2 + w * 0.153852; b3 = 0.8665 * b3 + w * 0.3104856; b4 = 0.55 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.016898;
    o[i] = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362; b6 = w * 0.115926; }
  return o;
}
function withNoise(x, db) {
  const held = x.subarray(Math.round(0.3 * SR), Math.round(1.5 * SR)); let e = 0; for (const v of held) e += v * v;
  const rs = Math.sqrt(e / held.length), n = pink(x.length, 4242); let en = 0; for (const v of n) en += v * v;
  const g = (rs * 10 ** (db / 20)) / Math.sqrt(en / n.length); return x.map((v, i) => v + g * n[i]);
}

// ---- the index
const packs = JSON.parse(readFileSync(join(here, "../packs/index.json"), "utf8")).packs;
const all = [];
for (const pk of packs) for (const r of JSON.parse(readFileSync(join(here, "../packs", pk.file), "utf8")).sounds) { const s = r.data.sounds[0]; all.push({ pack: pk.id, name: s.name, cat: s.cat === "ORGN" ? "KEYS" : s.cat, engine: s.engine, p: s.p }); }
const NOTES = [36, 48, 60];
const idx = [];
const t0 = Date.now();
for (let i = 0; i < all.length; i++) {
  const s = all[i], per = [];
  for (const n of NOTES) { const a = await play(s, n, 100); const f = a && features(a); if (!f) break; per.push({ note: n, ...f }); }
  if (per.length === 3) idx.push({ ...s, per });
  if (i % 250 === 0) console.log(`index ${i}/${all.length} (${((Date.now() - t0) / 1000).toFixed(0)} s)`);
}
console.log(`index: ${idx.length} of ${all.length} sounds (${((Date.now() - t0) / 1000).toFixed(0)} s)`);
// z-score over every note vector of the index
const mu = new Float64Array(NF), sd = new Float64Array(NF); let cnt = 0;
for (const s of idx) for (const p of s.per) { cnt++; for (let k = 0; k < NF; k++) mu[k] += p.v[k]; }
for (let k = 0; k < NF; k++) mu[k] /= cnt;
for (const s of idx) for (const p of s.per) for (let k = 0; k < NF; k++) sd[k] += (p.v[k] - mu[k]) ** 2;
for (let k = 0; k < NF; k++) sd[k] = Math.sqrt(sd[k] / cnt) || 1;
for (const s of idx) for (const p of s.per) { p.z = p.v.map((y, k) => (y - mu[k]) / sd[k]); p.lp = p.hz ? Math.log2(p.hz) : 0; }
// the index as it would be served: per sound 3 x (33 z-scores as int8 x16 + the pitch as a MIDI note byte)
const packed = new Int8Array(idx.length * 3 * (NF + 1));
idx.forEach((s, i) => s.per.forEach((p, j) => { const o = (i * 3 + j) * (NF + 1); p.z.forEach((z, k) => (packed[o + k] = Math.max(-127, Math.min(127, Math.round(z * 16))))); packed[o + NF] = p.hz ? Math.round(12 * Math.log2(p.hz / 440) + 69) - 64 : -128; }));
const sizeRaw = packed.length, sizeGz = gzipSync(Buffer.from(packed.buffer), { level: 9 }).length;

// the index's fingerprint of a sound at a pitch: between the two notes around it (by the pitch YIN heard there)
function at(s, lp) {
  const P = s.per;
  if (!lp) return P[1].z;
  const ok = P.filter((p) => p.lp);
  if (ok.length === 0) return P[1].z;
  if (ok.length === 1 || lp <= ok[0].lp) return ok[0].z;
  if (lp >= ok[ok.length - 1].lp) return ok[ok.length - 1].z;
  for (let j = 0; j + 1 < ok.length; j++) if (lp <= ok[j + 1].lp) { const t = (lp - ok[j].lp) / (ok[j + 1].lp - ok[j].lp || 1); return ok[j].z.map((z, k) => z + t * (ok[j + 1].z[k] - z)); }
  return P[1].z;
}
const W = { flat: new Float64Array(NF).fill(1), env3: Float64Array.from({ length: NF }, (_, k) => (ENVF.includes(k) ? 3 : 1)), mfcc2: Float64Array.from({ length: NF }, (_, k) => (MFF.includes(k) ? 2 : 1)),
  robust: Float64Array.from({ length: NF }, (_, k) => (k < NMF ? 2 : k < 2 * NMF ? 0.5 : k === 2 * NMF + 2 || k === 2 * NMF + 3 ? 0 : k === 2 * NMF + 5 ? 0.5 : 1)) };   // (noise: the MFCC means, no flatness nor zero crossings)
function search(q, w) {
  const qz = q.v.map((y, k) => (y - mu[k]) / sd[k]), lp = q.hz ? Math.log2(q.hz) : 0;
  const d = idx.map((s, i) => { const z = at(s, lp); let a = 0; for (let k = 0; k < NF; k++) a += w[k] * (qz[k] - z[k]) ** 2; return [a, i]; });
  d.sort((a, b) => a[0] - b[0]); return d.slice(0, 5).map((x) => x[1]);
}

// ---- the queries
let seed = 777; const rnd = () => ((seed = (seed * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff);
const order = idx.map((_, i) => i); for (let i = order.length - 1; i > 0; i--) { const j = Math.floor(rnd() * (i + 1)); [order[i], order[j]] = [order[j], order[i]]; }
const Q = order.slice(0, NQ);
const res = {}, cats = {}, yinOk = { clean: 0, noise: 0 }, times = [];
const rows = [];
for (const qi of Q) {
  const s = idx[qi], a = await play(s, 52, 80);
  if (!a) continue;
  for (const [cond, x] of [["clean", a], ["noise", withNoise(a, -20)]]) {
    const tq = performance.now(); const f = features(x); const tf = performance.now() - tq;
    if (!f) continue;
    const exp = 440 * 2 ** ((52 - 69) / 12) * 2 ** (Math.round(Math.log2(s.per[1].hz / (440 * 2 ** ((48 - 69) / 12)) || 1) * 12) / 12);
    if (f.hz && Math.abs(12 * Math.log2(f.hz / exp)) < 0.5) yinOk[cond]++;
    for (const [wn, w] of Object.entries(W)) {
      const ts = performance.now(); const top = search(f, w); const tsr = performance.now() - ts;
      if (cond === "clean" && wn === "flat") times.push(tf + tsr);
      const k = `${cond}/${wn}`, r = (res[k] ??= { n: 0, same1: 0, same5: 0, cat5: 0, cat1: 0, eng5: 0 });
      r.n++; if (top[0] === qi) r.same1++; if (top.includes(qi)) r.same5++;
      if (top.some((i) => idx[i].cat === s.cat)) r.cat5++; if (idx[top[0]].cat === s.cat) r.cat1++;
      if (top.some((i) => idx[i].engine === s.engine)) r.eng5++;
      if (cond === "clean" && wn === "flat") { const c = (cats[s.cat] ??= { n: 0, cat5: 0 }); c.n++; if (top.some((i) => idx[i].cat === s.cat)) c.cat5++; }
      if (cond === "noise" && wn === "flat") rows.push(`${s.name.padEnd(12)} ${s.cat.padEnd(5)} ${s.engine.padEnd(8)} ${s.pack.padEnd(16)} -> ${top.map((i) => `${idx[i].name} (${idx[i].cat} ${idx[i].engine})`).join(", ")}`);
    }
  }
}
const pc = (a, n) => ((100 * a) / n).toFixed(0).padStart(3) + " %";
const lines = [];
lines.push(`index: ${idx.length} Community sounds (of ${all.length}), 3 notes each; built in ${((Date.now() - t0) / 60000).toFixed(1)} min`);
lines.push(`index size: ${sizeRaw} B raw (int8), ${sizeGz} B gzip`);
times.sort((a, b) => a - b);
lines.push(`time per query in JS (fingerprint + search, node): median ${times[times.length >> 1].toFixed(1)} ms, max ${times[times.length - 1].toFixed(1)} ms`);
lines.push(`YIN found the note (±50 cents, any octave of the sound's own transpose): clean ${pc(yinOk.clean, res["clean/flat"].n)}, noise ${pc(yinOk.noise, res["noise/flat"].n)}`);
lines.push("");
lines.push("condition/weights        n  same top1  same top5  family top1  family top5  engine top5");
for (const [k, r] of Object.entries(res)) lines.push(`${k.padEnd(20)} ${String(r.n).padStart(5)}  ${pc(r.same1, r.n)}     ${pc(r.same5, r.n)}     ${pc(r.cat1, r.n)}        ${pc(r.cat5, r.n)}        ${pc(r.eng5, r.n)}`);
lines.push("");
lines.push("family in the top 5 by family (clean, flat weights):");
for (const [c, v] of Object.entries(cats).sort()) lines.push(`  ${c.padEnd(5)} ${String(v.n).padStart(4)}  ${pc(v.cat5, v.n)}`);
// chance: the family of 5 random index sounds
const fr = {}; for (const s of idx) fr[s.cat] = (fr[s.cat] || 0) + 1;
let ch = 0; for (const s of Q.map((i) => idx[i])) ch += 1 - (1 - fr[s.cat] / idx.length) ** 5;
lines.push(`(chance of the family in 5 random sounds: ${pc(ch, Q.length)}; in 1: ${pc(Q.reduce((a, i) => a + fr[idx[i].cat] / idx.length, 0), Q.length)})`);
writeFileSync(join(OUT, "resultados.txt"), lines.join("\n") + "\n");
writeFileSync(join(OUT, "consultas-ruido.txt"), rows.join("\n") + "\n");
console.log(lines.join("\n"));
