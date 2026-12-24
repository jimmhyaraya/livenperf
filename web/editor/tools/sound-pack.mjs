// SPDX-License-Identifier: GPL-3.0-only
// Another synth's presets -> a Community pack of LIVEnPERF sounds: Helm (.helm, CC BY 4.0, js/helm.js) or Surge XT
// (.fxp, GPL-3.0, js/surge.js). Each patch is translated on top of its engine's INIT, played on the emulator
// (docs/emu/livenperf.wasm), dropped when silent or clipping, and its LEVEL set so all sound about as loud.
// node web/editor/tools/sound-pack.mjs <helm|surge|odin> <presets folder (one folder per kind)> <out.json>   (PACK=<file>: the editor's pack)
import { readFileSync, readdirSync, statSync, writeFileSync } from "node:fs";
import { join, dirname, basename } from "node:path";
import { fileURLToPath } from "node:url";
import { Link, splitFrames } from "../js/proto.js";
import { Store } from "../js/store.js";
import { SoundEditor } from "../js/sound.js";
import { soundFile } from "../js/soundfile.js";
import { helmToSound, helmParams } from "../js/helm.js";
import { parseSurge, surgeToSound } from "../js/surge.js";
import { parseOdin, odinToSound } from "../js/odin.js";
import { setLadderIv } from "../js/synthmap.js";
import { parseVital, vitalToSound } from "../js/vital.js";

globalThis.btoa ??= (s) => Buffer.from(s, "binary").toString("base64");
globalThis.atob ??= (s) => Buffer.from(s, "base64").toString("binary");
const [kind, src, outFile] = process.argv.slice(2);
const SRC = {
  helm: { ext: ".helm", read: (b, hint) => helmToSound(JSON.parse(b.toString("utf8")), hint), license: "CC-BY-4.0", title: "Helm factory presets",
    source: "https://github.com/mtytel/helm", note: "Helm by Matt Tytel and its preset authors; this sound is licensed CC BY 4.0." },
  surge: { ext: ".fxp", read: (b, hint) => surgeToSound(parseSurge(b), hint), license: "GPL-3.0-only", title: "Surge XT factory patches",
    source: "https://github.com/surge-synthesizer/surge", note: "Surge XT by the Surge Synth Team; this sound is licensed GPL-3.0." },
  surge3p: { ext: ".fxp", read: (b, hint) => surgeToSound(parseSurge(b), hint), license: "GPL-3.0-only", title: "Surge XT third-party patches",
    source: "https://github.com/surge-synthesizer/surge", note: "Surge XT third-party patches by their authors, shipped with Surge XT under GPL-3.0." },
  // instatetragrammaton/Patches (CC BY 4.0, one author): the credit names him and the synth
  itgsurge: { ext: ".fxp", read: (b, hint) => surgeToSound(parseSurge(b), hint), license: "CC-BY-4.0", title: "instatetragrammaton: Surge patches",
    source: "https://github.com/instatetragrammaton/Patches", note: "Patches by instatetragrammaton (github.com/instatetragrammaton/Patches); this sound is licensed CC BY 4.0.",
    credit: (t) => `instatetragrammaton - Surge patch '${t.src || t.name}' - adapted` },
  itgvital: { ext: ".vital", read: (b, hint) => vitalToSound(parseVital(b.toString("utf8")), hint), license: "CC-BY-4.0", title: "instatetragrammaton: Vital patches",
    source: "https://github.com/instatetragrammaton/Patches", note: "Patches by instatetragrammaton (github.com/instatetragrammaton/Patches); this sound is licensed CC BY 4.0.",
    credit: (t) => `instatetragrammaton - Vital patch '${t.src || t.name}' - adapted` },
  odin: { ext: ".odin", read: (b, hint) => odinToSound(parseOdin(b), hint), license: "GPL-3.0-only", title: "Odin 2 factory presets",
    source: "https://github.com/TheWaveWarden/odin2", note: "Odin 2 by TheWaveWarden; this sound is licensed GPL-3.0." },
}[kind];
if (!SRC || !src || !outFile) { console.error("usage: sound-pack.mjs <helm|surge|surge3p|itgsurge|itgvital|odin> <presets dir> <out.json>"); process.exit(2); }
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
const defs = {}, ref = {};
async function engDef(name) {
  if (defs[name]) return defs[name];
  const eng = info.engines.indexOf(name);
  if (eng < 0) throw new Error(name + " not on this unit");
  const names = (await se.presetNames(eng)).list || [];
  const k = names.findIndex((x) => /^\s*INIT\b/i.test(x || ""));
  const d = { kind: 1, engine: eng, preset: k >= 0 ? k : 0, np, p: new Array(np).fill(0) };
  const now = await se.preset(d, eng, d.preset);
  const p0 = now.p.slice(0, np);
  await load(eng, d.preset, p0);
  defs[name] = { eng, pr: d.preset, p: p0 };
  run(50);
  ref[name] = measure(60);
  console.log(name, "INIT", names[d.preset], ref[name]);
  return defs[name];
}
for (const name of ["LADDER", "DCO", "SUPERSAW"]) await engDef(name);
const TARGET = Math.max(...Object.values(ref).map((r) => r.rms)) - 2;   // (one loudness for all: the loudest INIT, 2 dB down)
const out = [], dropped = [], seen = new Map(), names = new Set();
// ONLY=<file>: only the patches it lists, one "folder/file" a line (a pack of what a new rule brings)
const ONLY = process.env.ONLY ? new Set(readFileSync(process.env.ONLY, "utf8").split("\n").map((l) => l.trim()).filter(Boolean)) : null;
for (const dir of readdirSync(src).sort()) {
  const dp = join(src, dir);
  if (!statSync(dp).isDirectory()) continue;
  for (const f of readdirSync(dp).sort()) {
    if (!f.endsWith(SRC.ext)) continue;
    if (ONLY && !ONLY.has(`${dir}/${f}`)) continue;
    let t; try { t = SRC.read(readFileSync(join(dp, f)), { file: f, folder: dir, author: basename(src) }); } catch (e) { t = { ok: false, why: "unreadable: " + e.message }; }
    if (t.ok && !info.engines.includes(t.engine)) t = { ok: false, why: t.engine + " is not on this unit" };   // (after 2.7: a wavetable patch, for WAVE)
    if (!t.ok) { dropped.push([f, t.why]); continue; }
    if (SRC.credit) { t.src = f.replace(/\.[a-z0-9]+$/i, "").replace(/-v[\d.]+$/, "").replace(/I4GON$/, ""); t.credit = SRC.credit(t).slice(0, 200); t.author = "instatetragrammaton"; t.license = SRC.license; }
    // a sound that only translates with LADDER's intervals (WAV2 > 3) needs firmware 1.4.1: marked in the index
    { setLadderIv(false); let a; try { a = SRC.read(readFileSync(join(dp, f)), { file: f, folder: dir, author: basename(src) }); } catch { a = { ok: false }; } setLadderIv(true);
      if (!a.ok || a.engine !== t.engine || JSON.stringify(a.p) !== JSON.stringify(t.p)) t.needs = "1.4.1"; }
    const D = await engDef(t.engine), p = helmParams(t, D.p, np), note = t.cat === "BASS" ? 48 : 60;
    await load(D.eng, D.pr, p);
    let m = measure(note);
    if (m.rms < -60) { dropped.push([f, "silent"]); continue; }
    const lv = Math.max(0, Math.min(127, Math.round(p[0] + 2 * (TARGET - m.rms))));
    p[0] = lv; await load(D.eng, D.pr, p); m = measure(note);
    if (Math.abs(m.rms - TARGET) > 1.5 && lv > 0 && lv < 127) { p[0] = Math.max(0, Math.min(127, Math.round(lv + 2 * (TARGET - m.rms)))); await load(D.eng, D.pr, p); m = measure(note); }   // (a second step: not quite linear near the top)
    const audio = demo(note); let dpk = 0; for (const x of audio) dpk = Math.max(dpk, Math.abs(x));
    if (dpk > 0.97) console.log("two notes clip:", t.name, dpk.toFixed(2));
    if (m.peak > -0.3) { dropped.push([f, `clips (${m.peak.toFixed(1)} dB)`]); continue; }
    if (Math.abs(m.rms - TARGET) > 6) { dropped.push([f, `level ${m.rms.toFixed(1)} dB, LEVEL ${p[0]}`]); continue; }
    const key = p.join(",");
    if (seen.has(key)) { dropped.push([f, "same as " + seen.get(key)]); continue; }
    seen.set(key, f);
    let nm = t.name; for (let k = 2; names.has(nm); k++) nm = (t.name.slice(0, 12 - String(k).length - 1).trim() + " " + k);
    names.add(nm); t.name = nm;
    out.push({ name: t.name, kind: 1, cat: t.cat, engine: D.eng, np, p, credit: t.credit, license: t.license || SRC.license, author: t.author, file: `${dir}/${f}`, needs: t.needs, audio, rms: +m.rms.toFixed(1), peak: +m.peak.toFixed(1) });
    console.log("ok", t.engine.padEnd(8), t.name.padEnd(12), `rms ${m.rms.toFixed(1)} peak ${m.peak.toFixed(1)} LEVEL ${p[0]}`);
  }
}
await se.close().catch(() => {});
const pack = { license: SRC.license, source: SRC.source, target_rms: +TARGET.toFixed(1),
  firmware: info.version, sounds: out.map((d) => ({ sound: soundFile([d], info), name: d.name, cat: d.cat, engine: info.engines[d.engine], credit: d.credit, author: d.author, from: d.file, needs: d.needs, rms: d.rms, peak: d.peak })),
  dropped };
writeFileSync(outFile, JSON.stringify(pack, null, 1));
// to listen without a unit: one WAV per kind (each sound: two tied notes, a fifth apart, let go, 0.3 s of silence), and its index
const dirOut = dirname(outFile), idx = [];
for (const cat of [...new Set(out.map((d) => d.cat))]) {
  const list = out.filter((d) => d.cat === cat), gap = new Array(Math.round(0.3 * SR) * 2).fill(0), all = [];
  for (const d of list) { idx.push(`${cat.padEnd(5)} ${(all.length / 2 / SR).toFixed(1).padStart(6)} s  ${d.name.padEnd(12)}  ${info.engines[d.engine].padEnd(8)}  ${d.author || ""}  ${d.file}${d.needs ? "  [needs " + d.needs + "]" : ""}`); for (const x of d.audio) all.push(x); for (const x of gap) all.push(x); }
  const n = all.length, b = Buffer.alloc(44 + n * 2);
  b.write("RIFF", 0); b.writeUInt32LE(36 + n * 2, 4); b.write("WAVEfmt ", 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(2, 22);
  b.writeUInt32LE(SR, 24); b.writeUInt32LE(SR * 4, 28); b.writeUInt16LE(4, 32); b.writeUInt16LE(16, 34); b.write("data", 36); b.writeUInt32LE(n * 2, 40);
  for (let i = 0; i < n; i++) b.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(all[i] * 32767))), 44 + i * 2);
  writeFileSync(join(dirOut, `${kind}-${(cat || "other").toLowerCase()}.wav`), b);
  // the same sounds as a .lnpsound file: Library > Import puts them in USER
  writeFileSync(join(dirOut, `${kind}-${(cat || "other").toLowerCase()}.lnpsound`), JSON.stringify(soundFile(list, info)));
}
// the pack the editor's admin card loads into the community (web/editor/packs; PACK=<file> to write it there)
if (process.env.PACK) {
  const rows = out.map((d) => ({ name: d.name, engine: info.engines[d.engine], board: 0, firmware: "",
    notes: `${d.credit}. ${SRC.note}`.slice(0, 300), needs: d.needs, data: soundFile([d], info) }));
  writeFileSync(process.env.PACK, JSON.stringify({ format: "livenperf-pack", name: SRC.title, license: SRC.license, source: SRC.source, sounds: rows }));
}
writeFileSync(join(dirOut, `${kind}-index.txt`), idx.join("\n") + "\n");
console.log(`\n${out.length} sounds, ${dropped.length} dropped -> ${outFile}`);
const why = {}; for (const [, w] of dropped) { const k = w.replace(/[-\d.]+/g, "N"); why[k] = (why[k] || 0) + 1; } console.log(why);
process.exit(0);
