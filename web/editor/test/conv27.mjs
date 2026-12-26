// SPDX-License-Identifier: GPL-3.0-only
// The Community's OPS4 sounds as J-DX7's, and its CHIP ones as ANALOG's (js/conv27.js).
//   node conv27.mjs                      the shape of each one, the marks, the file's sounds on a 2.7 and on a 2.6
//   node conv27.mjs 2.6.wasm k/n 2.7.wasm   some on the unit they are for, as Hear puts them and stored, against 2.6's
//   node conv27.mjs 2.6.wasm [k/n]       and each one heard on the real firmware, both ways: how far they are (dB), against the marks
import assert from "node:assert/strict"; import fs from "node:fs";
import { conv27, chipan, idOf } from "../js/conv27.js"; import { FM6 } from "../js/fm6.js";
const [W, part = "0/1"] = process.argv.slice(2), [k0, kn] = part.split("/").map(Number), dir = new URL("../packs/", import.meta.url);
const S = fs.readdirSync(dir).filter((f) => f.endsWith(".json")).sort().flatMap((f) => (JSON.parse(fs.readFileSync(new URL(f, dir))).sounds || []).filter((s) => s.engine === "OPS4" || s.engine === "CHIP").map((s) => ({ engine: s.engine, name: s.name, p: s.data.sounds[0].p })));
assert.equal(S.length, 384 + 84);
if (!W) {
  const far = { OPS4: 0, CHIP: 0 };
  for (const s of S) {
    const was = s.p.join(), d = conv27(s.engine, s.p, s.name); assert.equal(s.p.join(), was, "the original untouched"); far[s.engine] += d.far; assert.ok(d.p.every(Number.isInteger));
    for (const i of [0, 6, 9, 16, 28, 33, 34, 35, 36, 37, 38, 63]) assert.equal(d.p[i], s.p[i], "its " + i);
    if (s.engine === "CHIP") { assert.deepEqual([d.engine, d.voice, d.p.length], ["ANALOG", null, 72]); continue; }
    const v = FM6.unpack(d.voice); assert.deepEqual([d.engine, d.p.length, d.voice.length], ["J-DX7", 96, 128]); assert.ok(d.voice.every((x) => x < 128));
    assert.deepEqual([...FM6.pack(v)], [...d.voice], s.name + ": a voice whole"); assert.equal(d.p[64], v[134] + 1); assert.equal(d.p[65], v[135]); assert.equal(FM6.name(v), s.name.toUpperCase().slice(0, 10).trimEnd());
  }
  // a TRIO sound is CHIP's with its values in another order
  const c = Array(72).fill(0), t = c.slice(); c.splice(64, 8, 5, 0, 0, -12, 9, 72, 45, 64); t.splice(64, 8, 0, 0, -12, 9, 0, 72, 45, 64); assert.deepEqual(chipan(t, true).p, chipan(c).p); assert.equal(conv27("WAVE", c), null);
  console.log(`conv27: of the Community, ${far.OPS4} of 384 OPS4 and ${far.CHIP} of 84 CHIP marked: OK`); process.exit(0);
}
// ---- how far: the difference of their spectra in time (64 mel bands, 60 dB), one gain for the two
const SR = 44100, L = 2048, HOP = 512, win = Float64Array.from({ length: L }, (_, i) => .5 - .5 * Math.cos(2 * Math.PI * i / (L - 1)));
const mel = (x) => 2595 * Math.log10(1 + x / 700), hz = (m) => 700 * (10 ** (m / 2595) - 1), E = Array.from({ length: 66 }, (_, i) => hz(mel(40) + (mel(16000) - mel(40)) * i / 65));
const BANDS = Array.from({ length: 64 }, (_, i) => { const b = []; for (let j = 0; j <= L / 2; j++) { const f = j * SR / L, w = Math.min((f - E[i]) / (E[i + 1] - E[i]), (E[i + 2] - f) / (E[i + 2] - E[i + 1])); if (w > 0) b.push([j, w]); }
  return b.reduce((s, x) => s + x[1], 0) > .5 ? b : [[Math.round(E[i + 1] * L / SR), 1]]; });
const rev = Uint16Array.from({ length: L }, (_, i) => { let r = 0; for (let b = 0; b < 11; b++) r |= (i >> b & 1) << (10 - b); return r; });
function power(x, at) {
  const re = new Float64Array(L), im = new Float64Array(L); for (let i = 0; i < L; i++) re[rev[i]] = (x[at + i] || 0) * win[i];
  for (let n = 2; n <= L; n <<= 1) for (let k = 0; k < n / 2; k++) { const c = Math.cos(2 * Math.PI * k / n), s = -Math.sin(2 * Math.PI * k / n);
    for (let a = k; a < L; a += n) { const b = a + n / 2, r = re[b] * c - im[b] * s, i = re[b] * s + im[b] * c; re[b] = re[a] - r; im[b] = im[a] - i; re[a] += r; im[a] += i; } }
  return BANDS.map((b) => b.reduce((s, [j, w]) => s + w * (re[j] ** 2 + im[j] ** 2), 0));
}
const spec = (x) => { const o = []; for (let at = -L / 2; at + L <= x.length + L; at += HOP) o.push(...power(x, at)); return o; };
export function apart(A, B) {
  const sum = (x) => x.reduce((s, y) => s + y, 0), g = sum(A) / Math.max(sum(B), 1e-20), top = Math.max(...A, ...B.map((x) => x * g)), fl = top * 1e-6, ref = 10 * Math.log10(top); let s = 0, w = 0;
  A.forEach((a, i) => { const x = 10 * Math.log10(a + fl), y = 10 * Math.log10(B[i] * g + fl), k = Math.max(Math.max(x, y) - ref + 60, 0) / 60; s += Math.abs(x - y) * k; w += k; }); return s / w;
}
const { makeUnits } = await import("./emu-unit.mjs"), { SoundEditor } = await import("../js/sound.js"), { readInfo } = await import("../js/proto.js"), { mapByCount } = await import("../js/soundfile.js");
const u = await (await makeUnits(W))(), info = await readInfo(u.rq), se = new SoundEditor(u.rq, info), at = (n) => info.engines.indexOf(n); await se.borrow(0);
const play = (u) => { const n = 173, up = 103, o = new Float32Array(n * 512); u.ex.web_midi(0x90, 60, 100);
  for (let k = 0; k < n; k++) { if (k === up) u.ex.web_midi(0x80, 60, 0); u.ex.web_render(512); const m = u.ex.memory.buffer, l = new Float32Array(m, u.ex.web_out_l(), 512), r = new Float32Array(m, u.ex.web_out_r(), 512); for (let i = 0; i < 512; i++) o[k * 512 + i] = (l[i] + r[i]) / 2; } u.run(1500); return o; };
const put = async (engine, p) => { assert.ok(await se.put({ kind: 1, preset: 0, engine, p })); await se.param(40, 0); assert.equal((await se.dump(0)).engine, engine); };
// (2.7.wasm) the converted ones on the unit they are for: a dozen, as Hear puts them (with a note sounding) and stored, a USER with its voice in the bank
if (process.argv[4]) {
  const { bkWrite } = await import("../js/proto.js"), { FM6 } = await import("../js/fm6.js"), { UP3, encodeUpBank3 } = await import("../js/soundfile.js"), { LNP, decodeBank, encodeBank, SONG_LAY } = await import("../js/format.js");
  const n = await (await makeUnits(process.argv[4]))(), ni = await readInfo(n.rq), ns = new SoundEditor(n.rq, ni), b0 = decodeBank(await n.get(LNP.OBJ_SONG0), 0, SONG_LAY[5]), out = []; await ns.borrow(0);
  for (let i = 5; i < S.length; i += 39) {
    const s = S[i], d = conv27(s.engine, s.p, s.name), e = ni.engines.indexOf(d.engine); if (d.far) continue; await put(at(s.engine), s.p.slice()); const a = spec(play(u));
    n.ex.web_midi(0x90, 60, 100); n.run(200); assert.equal(await ns.hear({ kind: 1, engine: e, preset: 0, np: ni.pcount, p: d.p }, null, true), 0);
    if (d.voice) { n.run(120); await ns.audition(d.voice, e, false); } await ns.param(40, 0); n.ex.web_midi(0x80, 60, 0); n.run(1500); const h = spec(play(n));
    const p = d.p.slice(); if (d.voice) { p[ni.pcount - 1] = 8 + 26; const sl = Array(27).fill(null); sl[26] = d.voice; await bkWrite(n.rq, 8, FM6.bankObj(sl)); }
    await bkWrite(n.rq, UP3.OBJ0, encodeUpBank3([{ engine: e, np: ni.pcount, name: "X", kind: 0, p }], null)); await ns.close();
    for (const user of [0, 1]) { Object.assign(b0[0].v5.pl[0], { on: true, user, e: 0, p: 0 }); await bkWrite(n.rq, LNP.OBJ_SONG0, encodeBank(b0, SONG_LAY[5])); n.run(600); }
    await ns.borrow(0); const now = await ns.dump(0); assert.equal(now.engine, e, s.name); assert.deepEqual(now.p.slice(64, 72), p.slice(64, 72), s.name); const w = spec(play(n));
    out.push([s.name, d.engine, +apart(a, h).toFixed(1), +apart(a, w).toFixed(1)]);
  }
  console.log(out.map((x) => x.join(" ")).join("\n")); assert.ok(out.length >= 8); assert.ok(out.every((x) => x[2] <= 8.5 && x[3] <= 8.5)); console.log("conv27 on 2.7: OK"); process.exit(0);
}
const R = [];
for (let i = k0; i < S.length; i += kn) {
  const s = S[i], d = conv27(s.engine, s.p, s.name); await put(at(s.engine), s.p.slice()); const a = play(u);
  if (d.voice) assert.equal((await u.rq([69, [1, 0, ...d.voice]]))[2], 0); await put(at(d.engine), d.p); const b = play(u), en = (x) => x.reduce((y, z) => y + z * z, 0);
  R.push([+apart(spec(a), spec(b)).toFixed(1), d.far, idOf(s.p), s.name, s.engine, +(10 * Math.log10(en(b) / en(a))).toFixed(1)]);
}
if (process.env.OUT) fs.writeFileSync(process.env.OUT, JSON.stringify(R));
for (const e of ["OPS4", "CHIP"]) {
  const l = R.filter((x) => x[4] === e), n = (f) => l.filter(f).length, g = l.map((x) => x[5]).sort((x, y) => x - y);
  console.log(`${e}: ${l.length} heard: ${n((x) => x[0] <= 3)} within 3 dB, ${n((x) => x[0] <= 5)} within 5, ${n((x) => x[0] > 8)} over 8; marked ${n((x) => x[1])}; level ${g[g.length >> 2]} ${g[g.length >> 1]} ${g[g.length * 3 >> 2]} dB`);
}
const bad = R.filter((x) => x[1] !== x[0] > 8); if (!process.env.OUT) assert.deepEqual(bad.filter((x) => Math.abs(x[0] - 8) > .5), [], "the marks are what was heard");
process.exit(0);
