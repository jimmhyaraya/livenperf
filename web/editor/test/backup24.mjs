// SPDX-License-Identifier: GPL-3.0-only
// The full backup against the 2.4 firmware (the emulators' wasm): 2.4 -> a fresh 2.4, 2.3.2 / 2.3 / 2.2 -> 2.4, 2.4 -> 2.3.2 / 2.3 / 2.2,
// and the normal path (read, edit, send). What was written is read back, and again after a reboot (the NOR image kept).
//   node backup24.mjs [--js DIR] --w24 A.wasm [--w232 B.wasm] [--w23 C.wasm] [--w22 D.wasm]     (or env JS_DIR, W24, W232, W23, W22)
// --w24 also takes a 2.5: it always lists 99 (tunings) and 100 (user kits), which the older ones do not have, and keeps a user kit.
// A line per check: "ok" / "FAIL"; "info" is behaviour noted, not judged. Exit 1 with any FAIL.
import { readFileSync } from "node:fs";
import { resolve, join, dirname } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const arg = (k, e) => { const i = process.argv.indexOf("--" + k); return i > 0 ? process.argv[i + 1] : process.env[e]; };
const JS = resolve(arg("js", "JS_DIR") || join(dirname(fileURLToPath(import.meta.url)), "../js"));
const W = { "2.4": arg("w24", "W24"), "2.3.2": arg("w232", "W232"), "2.3": arg("w23", "W23"), "2.2": arg("w22", "W22") };
if (!W["2.4"]) { console.error("backup24: --w24 livenperf.wasm (or W24) is needed"); process.exit(2); }
globalThis.btoa ??= (s) => Buffer.from(s, "binary").toString("base64");
globalThis.atob ??= (s) => Buffer.from(s, "base64").toString("binary");
const imp = (f) => import(pathToFileURL(join(JS, f)).href);
const { Link, splitFrames, bkList, bkRead, bkWrite, smpWrite, readInfo, crc32 } = await imp("proto.js");
const { capture, objectsOf, restore, GROUPS } = await imp("backup.js");
const { Store } = await imp("store.js");
const { LNP, SONG_LAY, defaultDrums, pack5into, encodeSetobj, decodeSetobj } = await imp("format.js");
const { encodeUpBank3, UP3 } = await imp("soundfile.js");
const { encodeVel, decodeVel } = await imp("glo.js");
const S = LNP.SETOBJ, R54 = S.rmt + 54, SZ = SONG_LAY[5].size, ALL = GROUPS.map((g) => g.key);

// ------------------------------------------------------------- a unit ---
const mods = {};
const load = async (v) => (mods[v] ??= await WebAssembly.compile(readFileSync(W[v])));
async function unit(v, nor = null) {
  const mod = await load(v), imports = {};
  for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (imports[i.module] ??= {})[i.name] = () => 0;
  const ex = (await WebAssembly.instantiate(mod, imports)).exports;
  ex._initialize();
  const flash = () => new Uint8Array(ex.memory.buffer, ex.web_nor(), ex.web_nor_size());
  if (nor) flash().set(nor); else ex.web_nor_erase();
  ex.web_master(700); ex.web_boot();
  const run = (ms) => { const n = Math.round(ms * 44.1); for (let k = 0; k < n; k += 512) ex.web_render(512); };
  run(3000);
  const link = new Link((d) => {
    new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), d.length).set(d);
    const len = ex.web_sysex(d.length);
    const out = len ? Uint8Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_out(), len)) : [];
    setTimeout(() => { for (const f of splitFrames(out)) link.receive(f); run(20); }, 0);
  }, { timeout: 2000 });
  const rq = (r, o) => link.request(r, { ...o, timeout: 3000 });
  // a drum hit (fill()'s drums channel, 11; note): its sound, 300 ms, to tell two tunings apart
  const hit = (note) => {
    run(1500); ex.web_midi(0x9A, note, 120);
    const out = [];
    for (let k = 0; k < 26; k++) { ex.web_render(512); out.push(...new Float32Array(ex.memory.buffer, ex.web_out_l(), 512)); }
    ex.web_midi(0x8A, note, 0); return out;
  };
  return { v, ex, rq, run, hit, nor: () => Uint8Array.from(flash()), reboot: () => { run(4000); return unit(v, Uint8Array.from(flash())); } };
}
const objs = async (u) => objectsOf(JSON.parse(JSON.stringify(await capture(u.rq, await readInfo(u.rq)))));

// ---------------------------------------------------------- the report ---
let bad = 0;
const say = (ok, what, more = "") => { if (!ok) bad++; console.log(`${ok ? "ok  " : "FAIL"} ${what}${more ? "  " + more : ""}`); };
const info = (what) => console.log("info " + what);
const where = (a, b) => {
  if (!a || !b) return a ? "missing now" : "not in the source";
  if (a.length !== b.length) return `length ${a.length} -> ${b.length}`;
  const d = []; a.forEach((x, i) => { if (x !== b[i]) d.push(`${i}:${x}->${b[i]}`); });
  return d.length ? `${d.length} bytes ${d.slice(0, 12).join(" ")}${d.length > 12 ? " ..." : ""}` : "";
};
// every object of `want` against `got`; skip: ids not compared
function same(title, want, got, skip = []) {
  const diff = [], filled = [];
  if (want.has(99) !== got.has(99)) skip = [...skip, 99, 100];             // (a 2.5 against an older one: only the 2.5 has them)
  for (const [id, d] of want) {
    if (skip.includes(id)) continue;
    const g = got.get(id), blank = (x) => x && (!x.length || x.length === UP3.BANK && Array.from({ length: UP3.NSLOT }, (_, k) => x[4 + k * UP3.RSIZE]).every((c) => !c));
    if (id >= 52 && id < 69 && blank(d) && blank(g)) { if (d.length !== g.length) filled.push(id); continue; }   // (an empty USER bank: 0 B or written with no sound)
    const w = where(d, g); if (w) diff.push(`#${id} ${w}`); }
  for (const id of got.keys()) if (!want.has(id) && !skip.includes(id)) diff.push(`#${id} new (${got.get(id).length} B)`);
  say(!diff.length, title, diff.join(" | ") || `${[...want.keys()].filter((i) => !skip.includes(i)).length} objects${filled.length ? "; empty USER banks now written with no sound: " + filled.join(",") : ""}`);
  return diff;
}
const res = (r) => `written ${r.written.join(",")}; skipped ${r.skipped.map((s) => s.id + ":" + s.why).join(",") || "-"}; failed ${r.failed.map((s) => s.id + ":" + s.why).join(",") || "-"}`;

// ------------------------------------------------------------ content ---
const u16 = (b, o, v) => { b[o] = v & 255; b[o + 1] = (v >> 8) & 255; };
const u32 = (b, o, v) => { u16(b, o, v & 0xFFFF); u16(b, o + 2, v >>> 16); };
const txt = (b, o, n, s) => { for (let i = 0; i < n; i++) b[o + i] = i < s.length ? s.charCodeAt(i) : 0; };
export function songRec(name, o = {}) {
  const r = new Uint8Array(SZ), v = new DataView(r.buffer), dr = defaultDrums();
  r[0] = LNP.USED; r[1] = 5; r[2] = LNP.UP_PMAX; r[3] = 4; r[4] = 2; r[6] = 0x34; r[7] = 0x12;       // (6, 7: ENTRY)
  v.setInt16(8, o.bpm || 118, true); v.setInt16(10, 12, true); txt(r, 12, 12, name);
  const pl = Array.from({ length: 16 }, () => ({ on: false, user: 0, e: 0, p: 0, mpat: false, mute: false, level: null, pan: null, pat: 0, layer: 0 }));
  Object.assign(pl[0], { on: true, user: 1, level: 90, pan: -10, layer: 2 }); Object.assign(pl[1], { on: true, e: 1, p: 2, layer: 1 });
  Object.assign(pl[2], { on: true, e: 2, p: 1, mpat: true, pat: 1, mute: true }); Object.assign(pl[15], { on: true, user: 43 });
  const arp = Array.from({ length: 7 }, () => new Array(9).fill(0)); arp[0] = [3, 15, 2, 1, 60, 0, 0, 0, 0];
  const c = pack5into(r, { pl, arp, ...dr, dkit: o.kit ?? 0 });
  c[199] = o.row || 0; c[200] = o.sig || 0;
  return c;
}
const bank = (recs) => { const b = new Uint8Array(SONG_LAY[5].bank); recs.forEach((r, i) => r && b.set(r, i * SZ)); return b; };
// the pattern bank: patterns 0, 23 and the USER grooves in `gr`
export function patBank(gr) {
  const b = new Uint8Array(3839); let row = 0;
  for (const i of [0, 23]) { const o = i * 80; b[o] = 0x50; b[o + 1] = 8; txt(b, o + 2, 8, "PAT" + i); for (let k = 0; k < 8; k++) b[o + 16 + k] = k * 3; }
  for (const i of gr) {
    b.set([0x6B, 16, 2, 2], 1920 + i * 4);
    for (const l of [0, 2]) { const o = 1952 + row++ * 17; b[o] = l; b.set([1 + i, 0x10, 0x01, 0x10], o + 1); }
  }
  return b;
}
const user = (name, eng, kind) => ({ engine: eng, np: UP3.NP, name, kind, p: Array.from({ length: UP3.NP }, (_, i) => (i === 63 ? 4133 : (i * 7) % 60)), seq: null });
function testSample(len, seed) {
  const data = Uint8Array.from({ length: len }, (_, i) => (i * 13 + seed) & 255), o = new Uint8Array(512 + len).fill(0xFF), v = new DataView(o.buffer);
  o.fill(0, 0, 480); v.setUint32(0, 0x504D5346, true); v.setUint16(4, 1, true); o[6] = 1; o.set([84, 69, 83, 84], 8);
  v.setUint32(16, len, true); v.setUint32(20, crc32(data), true);
  v.setUint32(36, 2 * len, true); v.setUint32(44, 2 * len - 1, true); v.setUint32(48, 1 << 16, true); v.setInt16(52, 960, true); o[58] = 127;
  o.set(data, 512); return o;
}
const theme = () => { const t = new Uint8Array(40); u32(t, 0, 0x324D4854); txt(t, 4, 8, "PRUEBA"); [0x2104, 0x4208, 0x8410, 0xC618, 0xFFFF].forEach((c, i) => u16(t, 12 + 2 * i, c)); [0xF800, 0x07E0, 0x001F, 0xFFE0].forEach((c, i) => u16(t, 22 + 2 * i, c)); u16(t, 30, 0); u16(t, 32, 0xFD20); u32(t, 36, crc32(t.subarray(0, 36))); return t; };
const fm6 = () => { const n = 16 + 27 * 128, b = new Uint8Array(n); u32(b, 0, 0x42364D46); u16(b, 4, 1); u16(b, 6, 27); u32(b, 8, 5); for (let i = 16; i < n; i++) b[i] = (i * 5) % 100; return b; };

// DTW2: {row: {kit, v: [16]}} -> the table and the signatures (project.c lnp_dtw_sig)
export const dtwSig = (kit1, v) => { let h = 0x5A + kit1 * 31; for (const x of v) h = (Math.imul(h, 33) + x) >>> 0; h = (h ^ (h >>> 16)) >>> 0; h = (h ^ (h >>> 8)) >>> 0; return (h & 255) || 1; };
function dtwTable(rows) {
  const t = new Uint8Array(484); u32(t, 0, 0x32575444);
  for (const [r, { kit, v }] of Object.entries(rows)) { t[4 + +r] = kit + 1; v.forEach((x, l) => { for (let b = 0; b < 7; b++) if ((x >> b) & 1) { const at = l * 7 + b; t[36 + r * 14 + (at >> 3)] |= 1 << (at & 7); } }); }
  return t;
}
const SETT = [0xFC000, 0xFD000];
function settings(nor) {                                          // the newest copy of the settings object in the NOR
  let best = null;
  for (const o of SETT) { const v = new DataView(nor.buffer, nor.byteOffset + o); if (v.getUint32(0, true) !== 0x554C4546 || crc32(nor.subarray(o, o + 28)) !== v.getUint32(28, true)) continue; const s = v.getUint32(8, true); if (!best || s > best.seq) best = { o, seq: s, len: v.getUint32(12, true) }; }
  return best;
}
function dtwOf(nor) {                                             // the stored table's kits (null: the object has none)
  const s = settings(nor); if (!s || s.len < 484) return null;
  const t = nor.subarray(s.o + 256 + s.len - 484, s.o + 256 + s.len);
  return t[0] === 0x44 && t[1] === 0x54 && t[2] === 0x57 && t[3] === 0x32 ? Array.from(t.subarray(4, 36)) : null;
}
function plant(nor, rows) {                             // the table into a NOR image (both CRCs again)
  const s = settings(nor), has = dtwOf(nor), t = dtwTable(rows);
  let len = s.len;
  if (has) len -= 484;                                            // (fill() has a MIDI part that is not the default: the table goes after it)
  nor.set(t, s.o + 256 + len); len += 484;
  const v = new DataView(nor.buffer, nor.byteOffset + s.o);
  v.setUint32(12, len, true); v.setUint32(16, crc32(nor.subarray(s.o + 256, s.o + 256 + len)), true); v.setUint32(28, crc32(nor.subarray(s.o, s.o + 28)), true);
  return nor;
}
const KIT = 36,                                                     // (drums.c drum_kit: the factory 808's own number; 0..4 are other names of such)
   TUNE = Array.from({ length: 16 }, (_, l) => (l * 5 + 6) & 7 | ((l % 4) << 4)), OTHER = TUNE.map((x) => (x ^ 0x13) & 127);
const SIG = dtwSig(KIT + 1, TUNE);

// everything a person may have on a unit of version v. -> the ids refused (none expected)
async function fill(u, o = {}) {
  const w = async (id, d) => { try { await bkWrite(u.rq, id, d); u.run(150); } catch (e) { say(false, `${u.v}: the test's own #${id} was refused`, e.key || e.message); } };
  const lens = new Map((await bkList(u.rq)).map((i) => [i.id, i.len])), get = async (id) => { const it = (await bkList(u.rq)).find((x) => x.id === id); return it && it.len ? Uint8Array.from(await bkRead(u.rq, it)) : null; };
  await w(52, encodeUpBank3([user("USER ONE", 0, 1), user("USER TWO", 2, 3)])); await w(53, encodeUpBank3([user("CUARENTAYTRES", 1, 5)])); await w(64, encodeUpBank3([null, null, user("LAST BANK", 0, 8)]));
  await w(8, fm6());
  const k = await get(9); if (k) { txt(k, k.length > 20 ? 8 : 0, 4, "KITX"); await w(9, k); }
  const f = new Uint8Array(32).fill(255); u16(f, 0, 3); u16(f, 2, 0x8000); u16(f, 4, 0x8000 | 42); await w(50, f);
  await w(51, patBank([0, 2, 5]));
  const row = o.row ?? 0, sig = o.sig ?? 0;
  await w(41, bank([songRec("ALFA", { row, sig, kit: KIT }), songRec("BRAVO", { bpm: 99, kit: 3 }), null, songRec("DELTA", { row: row ? 9 : 0, sig: row ? 0x77 : 0, kit: 1 })]));
  await w(42, bank([null, songRec("OSCAR", { bpm: 140 })]));
  const s = await get(40);
  s[4] = 4; s.set([0, 15, 1, 3], 8);
  const sc = S.scn + 8 * 16 * 0 + 16; s.set([0x5C, 0, 255, 2, 1 | (3 << 1), 2, 0, 0, 1], sc); txt(s, sc + 9, 6, "CORO"); s[sc + 15] = 4 | 128;
  s[S.ped] = 0x80 + 60; s[S.ext + 1] = 2; s[S.ext + 2] = 1; s[S.rmt + 1] = 5; s[S.rmt + 53] = 6; s[S.rmt + 3] = 77;
  s[R54] = o.r54 ?? 7;
  if (o.ugr) for (const i of [0, 2, 5]) { const g = S.ugr + i * 32; s.fill(0, g, g + 32); s.set([0, 0, 0xA7, 3 + i, 1 + (i % 3)], g); }
  await w(40, s);
  await w(11, theme());
  const m = new Uint8Array(40); m.set([0x15, 74, 0x16, 71]); m.set([4, 5, 6, 11, 7], 32); await w(10, m);
  const st = await get(1); if (st) { st[84] = (st[84] & 0xF0) | 2; await w(1, st); }
  const vel = await get(97); if (vel) { const r = decodeVel(vel); r[1] = { ...r[1], curve: 2, min: 20, max: 110 }; const n = encodeVel(r); if (n && n.length === vel.length) await w(97, n); else say(false, "the test's own #97", "encodeVel"); }
  if (lens.has(98)) await w(98, Uint8Array.from([71, 1, 3, 0, 2, 0, 0xF4, 0xFF, 40, 0]));             // CLICK ON, TUNE -12, DUCK 40
  await smpWrite(u.rq, 0, testSample(1300, 7)); await smpWrite(u.rq, 2, testSample(900, 3));
  u.run(4000);
}
const ugrOf = (s, i) => Array.from(s.subarray(S.ugr + i * 32, S.ugr + i * 32 + 6));

// ------------------------------------------------------------------ a ---
console.log("\n== a) 2.4 -> a fresh 2.4");
let src = await unit("2.4");
{ const f = await objs(src); info(`a fresh 2.4 lists ${[...f].map(([i, d]) => i + ":" + d.length).join(" ")}; its rmt[54] = ${f.get(40)[R54]}`); }
await fill(src, { r54: 63, ugr: true, row: 5, sig: SIG });
const midi = (await objs(src)).get(10);
{ const n = src.nor(); plant(n, { 4: { kit: KIT, v: TUNE } }); src = await unit("2.4", n); }
const A = await objs(src);
say(A.get(40)[R54] === 63, "the source keeps rmt[54] = 63", String(A.get(40)[R54]));
say([0, 2, 5].every((i) => ugrOf(A.get(40), i).join() === [0, 0, 0xA7, 3 + i, 1 + (i % 3), 0].join()), "the source keeps the USER grooves' origin and owner", [0, 2, 5].map((i) => ugrOf(A.get(40), i).join(" ")).join(" / "));
say(A.get(41)[199] === 5 && A.get(41)[200] === SIG, "the source's bank names row 5 with its signature");
say((dtwOf(src.nor()) || [])[4] === KIT + 1, "the source's flash holds the tuning (DTW2)");
{ const r = await src.reboot(); same("the source itself, rebooted", A, await objs(r)); src = r; }
let dst = await unit("2.4");
{
  const r = await restore(dst.rq, A, ALL); console.log("     " + res(r));
  say(!r.failed.length && r.skipped.every((s) => s.id === 6 || s.id === 7), "2.4 -> 2.4: nothing refused");
  same("2.4 -> 2.4, read back", A, await objs(dst)); dst.run(6000);
  same("2.4 -> 2.4, 6 s later", A, await objs(dst));
  dst = await dst.reboot(); same("2.4 -> 2.4, rebooted", A, await objs(dst));
}
for (const v of [0, 8, 16, 32, 40, 47]) {                        // rmt[54] alone, through the backup and a reboot
  const m = new Map([[40, Uint8Array.from(A.get(40))], [41, A.get(41)], [42, A.get(42)], [51, A.get(51)]]); m.get(40)[R54] = v;
  let u = await unit("2.4"); const r = await restore(u.rq, m, ["gSongs"]); const x = (await objs(u)).get(40)[R54]; u = await u.reboot(); const y = (await objs(u)).get(40)[R54];
  say(!r.failed.length && x === v && y === v, `rmt[54] = ${v}`, `${x}, rebooted ${y}`);
}
{ const m = new Map([[40, Uint8Array.from(A.get(40))]]); m.get(40)[R54] = 64; const u = await unit("2.4"); let e = null; try { await bkWrite(u.rq, 40, m.get(40)); } catch (er) { e = er; }
  const takes = !e, r = await restore(u.rq, m, ["gSongs"]), x = (await objs(u)).get(40)[R54];      // (a 2.5 with languages takes the bit)
  if (takes) say((await objs(u)).has(99) && !r.failed.length && x === 64 && !r.setTrimmed, "rmt[54] = 64 (the language) is taken by a 2.5, and restored", `${x}; ${res(r)}`);
  else { say(e.key === "invalid", "rmt[54] = 64 (2.5's language) is refused by the unit", e.key); say(!r.failed.length && x === 0 && r.setTrimmed === "lang", "and restored without it, said", res(r)); } }

console.log("\n== a2) the tuning bytes (song record 199, 200) on a unit without that row");
{
  const cmp = (a, b) => { let m = 0; a.forEach((x, i) => { m = Math.max(m, Math.abs(x - b[i])); }); return m; };
  const at = async (rows, sig = SIG) => {                        // the restored unit, its table replaced, the same boot: BRAVO's hits
    const u = await unit("2.4", plant(dst.nor(), rows)); return [36, 38, 42].map((k) => u.hit(k)).flat();
  };
  const none = await at({}), again = await at({}), own = await at({ 4: { kit: KIT, v: TUNE } }), other = await at({ 4: { kit: KIT, v: OTHER } });
  // a different tuning whose 8-bit signature is the same (1 in 255)
  let coll = null; for (let a = 0; a < 128 && !coll; a++) for (let b = 0; b < 128 && !coll; b++) { const v = OTHER.slice(); v[0] = a; v[1] = b; if (dtwSig(KIT + 1, v) === SIG) coll = v; }
  let otherK = [0, 0]; for (let a = 0, ok = 0; a < 128 && !ok; a++) for (let b = 0; b < 128 && !ok; b++) if (dtwSig(KIT, [a, b, ...OTHER.slice(2)]) === SIG) { otherK = [a, b]; ok = 1; }   // (and one of another kit with it)
  const clash = await at({ 4: { kit: KIT, v: coll } }), otherKit = await at({ 4: { kit: KIT - 1, v: OTHER.map((x, i) => (i < 2 ? otherK[i] : x)) } });
  say(cmp(none, none.map(() => 0)) > 0.01, "the drums are heard", "peak " + cmp(none, none.map(() => 0)).toFixed(4));
  say(cmp(none, again) === 0, "the measure repeats itself (same flash, same hits)");
  say(cmp(own, none) > 0.001, "its own row: the drums sound tuned", "peak difference " + cmp(own, none).toFixed(4));
  say(cmp(other, none) === 0, "row 5 is another tuning (signature differs): untuned, not the other's", "peak difference " + cmp(other, none).toFixed(4));
  info(`row 5 another tuning with the SAME 8-bit signature: plays ${cmp(clash, none) === 0 ? "untuned" : "that tuning (peak difference " + cmp(clash, none).toFixed(4) + ")"}`);
  say(cmp(otherKit, none) === 0, "row 5 of another kit, the same signature: untuned");
  const u = await unit("2.4", dst.nor()), kits = dtwOf(u.nor()); info(`the restored unit's flash: ${kits ? "DTW2 with rows " + (kits.map((x, i) => x && i + 1).filter(Boolean).join(",") || "none") : "no DTW2 table"}; the bytes 199/200 read back ${(await objs(u)).get(41).slice(199, 201).join(" ")}`);
  // the same unit: its own backup put back over itself, then over changed songs
  let me = await unit("2.4", src.nor()); await restore(me.rq, A, ALL); me = await me.reboot();
  say((dtwOf(me.nor()) || [])[4] === KIT + 1, "its own backup put back on the same unit: the row stays, tuned"); same("  ...and every object", A, await objs(me));
  me = await unit("2.4", src.nor()); await restore(me.rq, new Map([[41, bank([songRec("OTHER")])], [42, bank([])]]), ["gSongs"]);
  await restore(me.rq, new Map([[10, midi], [11, theme()]]), ["gGlobal"]); me.run(3000);     // (a settings write: lnp_dtw_tidy)
  await restore(me.rq, A, ALL); me = await me.reboot();
  info(`the same unit after its songs were replaced by others and its settings written, then its backup put back: ${(dtwOf(me.nor()) || [])[4] ? "row 5 still there" : "row 5 freed (lnp_dtw_tidy): the tuning is gone, untuned"}; bytes ${(await objs(me)).get(41).slice(199, 201).join(" ")}`);
}

// ------------------------------------------------------------------ b ---
const older = {};
for (const v of ["2.3.2", "2.3", "2.2"]) {
  if (!W[v]) { info(`b) ${v}: no wasm given, not covered`); continue; }
  console.log(`\n== b) ${v} -> 2.4`);
  let o = await unit(v); await fill(o, { r54: 7 }); const B = older[v] = await objs(o);
  { const r = await o.reboot(); same(`${v} itself, rebooted`, B, await objs(r)); }
  let u = await unit("2.4"); const r = await restore(u.rq, B, ALL); console.log("     " + res(r));
  say(!r.failed.length, `${v} -> 2.4: nothing refused`);
  same(`${v} -> 2.4, read back`, B, await objs(u), B.has(98) ? [] : [98]);
  u = await u.reboot(); same(`${v} -> 2.4, rebooted`, B, await objs(u), B.has(98) ? [] : [98]);
}

// ------------------------------------------------------------------ c ---
for (const v of ["2.3.2", "2.3", "2.2"]) {
  if (!W[v]) continue;
  for (const r54 of [63, 7]) {
    console.log(`\n== c) 2.4 -> ${v}, rmt[54] = ${r54}`);
    const m = new Map(A); if (r54 !== 63) { const s = Uint8Array.from(A.get(40)); s[R54] = r54; m.set(40, s); }
    let u = await unit(v); const before = await objs(u); let r;
    try { r = await restore(u.rq, m, ALL); } catch (e) { say(false, `2.4 -> ${v}: the restore stopped`, `${e.key || ""} ${e.message} at ${e.at}`); continue; }
    console.log("     " + res(r));
    let got = await objs(u);
    { const e = Uint8Array.from(m.get(40)); e[R54] &= 7; m.set(40, e); }   // (what a unit before 2.4 can hold of it: bits 0..2)
    const skip = [...r.skipped, ...r.failed].map((x) => x.id); if (!before.has(98)) skip.push(98);
    same(`2.4 -> ${v}: what was written, read back`, m, got, skip);
    if (r.failed.some((f) => f.id === 40)) say(false, `2.4 -> ${v}: the setlist (40)`, `refused; the unit's set is ${where(before.get(40), got.get(40)) ? "changed: " + Array.from(got.get(40).subarray(4, 13)).join(" ") : "as it was"}: before n=${before.get(40)[4]} [${Array.from(before.get(40).subarray(8, 8 + before.get(40)[4])).join(",")}], now n=${got.get(40)[4]} [${Array.from(got.get(40).subarray(8, 8 + got.get(40)[4])).join(",")}], the file's n=4 [0,15,1,3]`);
    u = await u.reboot(); same(`2.4 -> ${v}: rebooted`, m, await objs(u), skip);
  }
}

// ------------------------------------------------------------------ d ---
console.log("\n== d) read, edit, send on 2.4");
{
  let u = await unit("2.4", src.nor()); const st = new Store(); await st.read(u.rq);
  say(st.changed().length === 0, "read: nothing to send", String(st.changed()));
  st.songs[0].name = "RENOMBRADA"; st.setobj.ped[1] = 33;
  const sent = await st.send(u.rq); say(sent.join() === "41,40", "sent", sent.join());
  const check = async (t) => {
    const g = await objs(u), a = Uint8Array.from(A.get(41)), s = Uint8Array.from(A.get(40)); txt(a, 12, 12, "RENOMBRADA"); s[S.ped + 1] = 33;
    for (let k = 0; k < LNP.SONGS; k++) { const p = S.scn + k * 128; if (s[p] !== 0x5C) s.set([0x5C, 0, 1, 2, 1], p); }   // (the editor writes a song's part 1, never stored, as the unit's default: lnp_scn_default)
    say(!where(a, g.get(41)), `${t}: bank 41 differs only in the name`, where(a, g.get(41))); say(!where(s, g.get(40)), `${t}: the setlist only in the pedal`, where(s, g.get(40)));
    same(`${t}: the rest`, new Map([...A].filter(([i]) => i !== 40 && i !== 41)), new Map([...g].filter(([i]) => i !== 40 && i !== 41)));
  };
  await check("read back"); u = await u.reboot(); await check("rebooted"); say((dtwOf(u.nor()) || [])[4] === KIT + 1, "the tuning row is still in the flash");
  // the unit changes between the read and the send
  const during = async (title, id, change, edit, look) => {
    const x = await unit("2.4", src.nor()), t = new Store(); await t.read(x.rq); edit(t);
    const d = Uint8Array.from((await objs(x)).get(id)); change(d); await bkWrite(x.rq, id, d); x.run(200);
    let e = null; try { await t.send(x.rq); } catch (er) { e = er; }
    const g = (await objs(x)).get(id);
    if (e) say(e.key === "changedOnDevice" && !where(d, g), title, `asked (${e.key} ${e.ids || ""}); the unit as it was`); else { const [ok, m] = look(g); say(ok, title, "sent without asking: " + m); }
  };
  await during("the unit retuned the bank meanwhile (199/200), a song renamed", 41, (d) => { d[199] = 6; d[200] = 0x42; }, (t) => { t.songs[0].name = "X"; }, (g) => [g[199] === 6 && g[200] === 0x42, `199/200 = ${g[199]} ${g[200]} (the unit's 6 66)`]);
  await during("the same, another song of the bank renamed", 41, (d) => { d[199] = 6; d[200] = 0x42; }, (t) => { t.songs[1].name = "X"; }, (g) => [g[199] === 6 && g[200] === 0x42, `199/200 = ${g[199]} ${g[200]} (the unit's 6 66)`]);
  await during("the unit changed rmt[54] bits 4, 5 meanwhile, a pedal edited", 40, (d) => { d[R54] = 15; }, (t) => { t.setobj.ped[1] = 44; }, (g) => [g[R54] === 15 && g[S.ped + 1] === 44, `rmt[54] = ${g[R54]} (the unit's 15)`]);
  await during("the unit changed a groove's origin meanwhile, a pedal edited", 40, (d) => { d[S.ugr + 3] = 9; }, (t) => { t.setobj.ped[1] = 44; }, (g) => [g[S.ugr + 3] === 9, `origin ${g[S.ugr + 3]} (the unit's 9)`]);
}
console.log("\n== e) the editor's own Send of a set with rmt[54] = 63");
for (const v of ["2.4", "2.3.2", "2.2"]) {
  const x = await unit(v), t = new Store(); await t.read(x.rq);
  t.setobj.raw[R54] = 63; t.setobj.ped[1] = 44;
  await t.send(x.rq); x.run(200);
  const g = (await objs(x)).get(40);
  say(g[R54] === (v === "2.4" ? 63 : 7) && g[S.ped + 1] === 44 && t.setTrimmed === (v !== "2.4") && !t.changed().length, `${v}: sent, ${v === "2.4" ? "whole" : "without the bits it refuses, said"}, nothing left to send`, `rmt[54] = ${g[R54]}, trimmed ${t.setTrimmed}, left ${t.changed()}`);
}
{ const x = await unit("2.2"); let e = null; try { await bkWrite(x.rq, 98, Uint8Array.from([0x47, 1, 3, 0, 0, 0, 0, 0, 0, 0])); } catch (er) { e = er; } say(e && e.key === "objectUnknown", "2.2: object 98 refused at its begin (rc 1) is said as unknown to that firmware", e && e.key); }
// ------------------------------------------------------------------ f ---
console.log("\n== f) what a 2.5 would save (user kits 100, tunings 99, the language bit) onto the units of today");
for (const v of ["2.4", "2.3.2"]) {
  const K = await imp("kits.js"), m = new Map([...A].map(([id, d]) => [id, Uint8Array.from(d)])), kit = new Uint8Array(60);
  kit.set([0xA5, 9, 1]); txt(kit, 4, 8, "MIO"); const tune = TUNE, b = m.get(41);
  b[208] = 48; b[199] = 1; b[200] = K.tuneSig(48, tune); m.get(40)[R54] = 64 + 36;
  m.set(100, K.kitBytes(Array.from({ length: 16 }, (_, i) => (i === 2 ? kit : null)))); m.set(99, K.tuneBytes([{ kit: 48, v: tune }]));
  let u = await unit(v); const r = await restore(u.rq, m, ALL, () => {}, { slots: 3, songVer: 5 });
  const own = (await objs(u)).has(99), lang = r.setTrimmed !== "lang";      // (own: a 2.5; one with no languages yet refuses the bit)
  say(!r.failed.length && (own ? !r.kitsDown.length && !r.kitsGone && !r.untuned && (!lang || !r.setTrimmed) : r.kitsDown.length === 1 && r.kitsGone === 1 && r.untuned && r.setTrimmed === (v === "2.4" ? "lang" : true)), `${v}${own ? " (a 2.5)" : ""}: all taken, ${own ? "nothing lost" : "said"}`, `${res(r)}; down ${r.kitsDown}; trimmed ${r.setTrimmed}`);
  for (const w of ["read back", "rebooted"]) {
    const g = await objs(u), b41 = g.get(41), bit = g.get(40)[R54];
    if (own) say(b41[208] === 48 && b41[199] === 1 && b41[200] === m.get(41)[200] && !where(m.get(99), g.get(99)) && !where(m.get(100), g.get(100)) && bit === (lang ? 100 : 36), `${v} (a 2.5): ${w}: the bank on its user kit with its tuning, the language ${lang ? "kept" : "off"}`, `kit ${b41[208]}, row ${b41[199]}, rmt[54] ${bit}`);
    else say(b41[208] === 14 && !b41[199] && bit === (v === "2.4" ? 36 : 4), `${v}: ${w}: the bank on the kit its own came from, the language off`, `kit ${b41[208]}, rmt[54] ${bit}`);
    if (w === "read back") u = await u.reboot();
  }
}
console.log(bad ? `\nbackup24: ${bad} FAIL` : "\nbackup24: OK");
process.exit(bad ? 1 : 0);
