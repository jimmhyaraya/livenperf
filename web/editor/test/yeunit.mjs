// SPDX-License-Identifier: GPL-3.0-only
// The editor with a Yei Edition (js/yeunit.js), against its real firmware (ye-sysex.c's wasm).   node yeunit.mjs yei-sysex.wasm
import assert from "node:assert/strict"; import * as U from "../js/yeunit.js"; import * as Y from "../js/ye.js"; import { makeUnits } from "./emu-unit.mjs"; import { openDemo } from "../js/transport.js"; import * as d26 from "../js/mock26.js"; import { groupsFor } from "../js/sound.js";
const W = process.argv[2]; if (!W) { console.log("yeunit: skipped (no wasm)"); process.exit(0); } const parseO = (x) => { const o = U.parseRec(x.rec.match(/../g).map((h) => parseInt(h, 16)), y.fw.pcount); return o; }; let n = 0; const t = async (w, f) => { await f(); n++; console.log("ok -", w); };
const x = await (await makeUnits(W))(), y = await new U.YeUnit({ rq: x.rq }).open(), S = await U.YeSound.make(y, await openDemo({ d26, d27: true, u2: true, s3: 5 })), key = (s, k) => U.GROUPS.findIndex((G) => G.synth === s) * 64 + k;
await t("its synths and presets by name, in the unit's order", () => { assert.deepEqual(U.SYNTHS.map((s) => y.list(s).length), [256, 24, 59, 24, 24, 24, 24, 64, 48, 64, 24]); assert.equal(y.nameOf(y.list("J-MINI").at(-1)), "Init"); assert.equal(y.numOf(y.list("J-MINI")[3]), 4); assert.ok(y.can); });
const T1 = { "J-MINI": 70, "J-8": 64, "J-OBX": 71, "J-C80": 70, "J-CZ1": 66, "J-DX7": 66, "J-B3": 69, "J-FISA": 69, "J-PRO": 71, "J-106": 68 };
await t("a preset of each of the ten: opened, not a value touched on the unit; one turned: it sounds, only it changes; saved, read again, back to the factory's", async () => {
  for (const s of Object.keys(T1)) {
    const p = key(s, 5), d = await S.openPreset(p), was = (await y.dump()).p, r0 = await S.record(d); assert.equal(S.info.engines[d.engine], s); assert.deepEqual(r0.p, was, s);
    const desc = await S.describe(d.engine, groupsFor(1, 64, false, true).flatMap((g) => g[1])); assert.ok(desc[T1[s]] && desc[T1[s]].max > 0, s); assert.ok(!desc[63]);
    const q = desc[T1[s]], v = d.p[T1[s]] - 9 >= q.min ? d.p[T1[s]] - 9 : d.p[T1[s]] < q.max ? d.p[T1[s]] + 1 : q.min; await S.set(d, T1[s], v); const now = (await y.dump()).p, r = await S.record(d), ch = Y.YE_NAMES.filter((_, i) => now[i] !== was[i]); assert.deepEqual(now.map((v, i) => v === r.p[i] ? 0 : `${Y.YE_NAMES[i]} unit ${v} record ${r.p[i]}`).filter(Boolean), [], s); assert.ok(ch.length >= 1 && ch.length <= 3, s + " " + ch);
    d.name = "MINE " + s; const o = await S.record(d); await y.write(p, o); assert.equal(y.nameOf(p), "MINE " + s);
    await S.openPreset(key(s, 6)); const e = await S.openPreset(p); assert.deepEqual([(await y.dump()).p, e.p, e.name], [r.p, d.p, "MINE " + s], s); if (S.r.voice) assert.equal(S.r.voice, r.voice);
    await y.reset(p); assert.ok(!y.edited.has(p)); await S.openPreset(p); assert.deepEqual((await y.dump()).p, was, s);
  }
});
await t("J-DX7: another voice of the unit's own sounds and is saved; one that is none of its own is saved from format 2 on; in format 1 it is not, and it says why", async () => {
  const p = key("J-DX7", 5), d = await S.openPreset(p), v = await (async () => { const q = await S.openPreset(key("J-DX7", 9)); const a = S.r.voice; await S.openPreset(p); return a; })(); const o = await S.record(d); o.voice = v; o.p[Y.YE_NAMES.indexOf("P_E7")] = await y.voiceNo(v); await y.play(o); assert.equal(o.p.at(-1), 9); await y.write(p, { ...o, p: (await y.dump()).p }); await y.reset(p);
  await S.openPreset(p); const e = S.shown(S.r); await S.set(e, 71, 3); const r = await S.record(e); assert.equal(r.p.at(-1), 64); if (y.info.format < 2) await assert.rejects(y.write(p, r), (q) => q.key === "yeVoiceSave");
  else { await y.write(p, r); await S.openPreset(key("J-DX7", 6)); await S.openPreset(p); const q = await S.record(S.shown(S.r)); assert.deepEqual([q.p, q.voice], [r.p, r.voice]); await y.reset(p); }
});
await t("QW-28-08: a saved preset opens with its record's values, the ones a load leaves as the keyboard has them too (SCALE)", async () => {
  const k = Y.YE_NAMES.indexOf("P_SCALE"); for (const p of [U.FAV, key("J-PRO", 4)]) { const d = await S.openPreset(key("J-PRO", 4)), o = await S.record(d); o.p[k] = 1; await y.write(p, o); await S.openPreset(key("J-PRO", 6)); await y.put1(k, 0); const r = await y.read(p); assert.deepEqual(r.p, o.p); assert.equal((await y.dump()).p[k], 1); }
  await y.reset(key("J-PRO", 4)); await y.ask(21, [0]).catch(() => 0); await y.readFav();
});
await t("the order; a backup, everything back to the factory's, and the backup back: as it was", async () => {
  const l = y.order.slice(); l.unshift(l.splice(300, 1)[0]); await y.writeOrder(l); assert.deepEqual(y.order, l); assert.ok(y.custom);
  for (const s of ["J-PRO", "J-8"]) { const d = await S.openPreset(key(s, 2)); await S.set(d, 1, 33); d.name = "KEEP"; await y.write(key(s, 2), await S.record(d)); }
  const b = JSON.parse(JSON.stringify(await y.backup())); assert.equal(b.edited.length, 2); await y.resetAll(); await y.writeOrder([]); assert.equal(y.edited.size, 0); assert.ok(!y.custom);
  assert.deepEqual(await y.restore(b, { all: true }), { ok: 2, same: 0, moved: [], left: [], failed: [] }); assert.deepEqual(y.order, l); assert.deepEqual((await y.backup()).edited, b.edited); assert.throws(() => y.parseBackup({ ...b, pcount: 99 }), (q) => q.key === "yeOther"); assert.throws(() => y.parseBackup({ format: "x" }));
});
await t("a backup back never takes the place of another without a yes: J-FAV's go to a free place, a version and the order are asked", async () => {
  await y.resetAll(); await y.writeOrder([]); const make = async (p, from, name, v) => { const d = await S.openPreset(from); await S.set(d, 1, v); d.name = name; await y.write(p, await S.record(d)); }, F = U.FAV, PRO = key("J-PRO", 2), names = () => [...y.fav].map(([p, f]) => `${p - F} ${f.name}`);
  await make(F, PRO, "OLD ONE", 20); await make(F + 1, PRO, "OLD TWO", 21); await make(PRO, PRO, "OLD PRO", 22); const l = y.order.slice(); l.unshift(l.splice(300, 1)[0]); await y.writeOrder(l); const b = JSON.parse(JSON.stringify(await y.backup()));
  await y.resetAll(); await y.writeOrder([]); for (const p of [F, F + 1]) await y.ask(21, [p - F]); await make(F, PRO, "NEW ONE", 40); await make(PRO, PRO, "NEW PRO", 41); const m = y.order.slice(); m.unshift(m.splice(200, 1)[0]); await y.writeOrder(m);
  const pl = await y.plan(b); assert.deepEqual(pl.recs.map((r) => [r.name, r.state, r.to]), [["OLD PRO", "clash", PRO], ["OLD ONE", "new", F + 2], ["OLD TWO", "new", F + 1]]); assert.ok(pl.orderClash);
  assert.deepEqual(await y.restore(b), { ok: 2, same: 0, moved: ["OLD ONE"], left: ["OLD PRO"], failed: [] }); assert.deepEqual(names(), ["0 NEW ONE", "1 OLD TWO", "2 OLD ONE"]); assert.equal(y.nameOf(PRO), "NEW PRO"); assert.deepEqual(y.order, m);
  assert.deepEqual(await y.restore(b), { ok: 0, same: 2, moved: [], left: ["OLD PRO"], failed: [] }); assert.equal(y.fav.size, 3);
  assert.deepEqual(await y.restore(b, { replace: new Set([PRO]), order: true }), { ok: 1, same: 2, moved: [], left: [], failed: [] }); assert.equal(y.nameOf(PRO), "OLD PRO"); assert.deepEqual(y.order, l);
  assert.deepEqual((await y.restore(b, { all: true })).failed, []); assert.deepEqual(names(), ["0 OLD ONE", "1 OLD TWO"]);
  for (let k = 0; k < 32; k++) if (!y.fav.has(F + k)) await y.write(F + k, { ...parseO(b.fav[0]), name: "FULL " + k }); await y.write(F, { ...parseO(b.fav[0]), name: "NOT THAT" }); assert.equal((await y.plan(b)).recs.find((r) => r.name === "OLD ONE").state, "clash"); assert.deepEqual((await y.restore(b)).left, ["OLD ONE"]); assert.equal(y.nameOf(F), "NOT THAT");
});
await t("J-DX7: a voice that is none of the unit's 64 is saved in J-FAV, opened again, backed up and brought back with it", async () => {
  for (const p of [...y.fav.keys()]) await y.ask(21, [p - U.FAV]); await y.resetAll(); const E7 = Y.YE_NAMES.indexOf("P_E7"), src = await S.openPreset(key("J-DX7", 5)), want = [];
  for (let k = 0; k < 8; k++) { const { ye, attach, notes, ...f } = src.base.f, g = { ...f, name: "F" + (k + 1), p: f.p.slice(), x: f.x.slice() }; g.p[71] = k; g.x[21] = g.x[22] = 0; await y.read(key("J-DX7", 9)); const { notes: _, ...o } = Y.yeOfFile(g); assert.equal(await y.voiceNo(o.voice), 64); await y.play(o); await y.write(U.FAV + k, o); want.push(o); }
  const same = async () => { for (const [k, o] of want.entries()) { await y.read(key("J-DX7", 20)); const r = await y.read(U.FAV + k); assert.deepEqual([r.name, r.voice, r.p], [o.name, o.voice, o.p]); assert.equal(r.p[E7], 64); } }; await same();
  const b = JSON.parse(JSON.stringify(await y.backup())); assert.equal(b.fav.filter((q) => q.voice && !q.noVoice).length, 8); for (let k = 0; k < 8; k++) await y.ask(21, [k]); assert.equal((await y.restore(b)).ok, 8); await same(); assert.equal((await y.restore(b)).same, 8);
  await y.write(U.FAV, { ...want[0], voice: want[1].voice }); assert.deepEqual((await y.restore(b)).moved, ["F1"]);   // (only the voice differs: another sound)
});
await t("a damaged sound of a file is not taken; one whose ye is not whole goes by its 96 values", () => {
  const p = new Array(72).fill(0), g = { name: "A", kind: 1, engine: "J-PRO", np: 72, p }; assert.ok(Y.soundOf(g)); for (const q of [{ ...g, p: [1] }, { ...g, p: p.map(() => "x") }, { ...g, x: new Array(10).fill(0) }, { ...g, p: p.map(() => 9999) }, null, {}]) assert.equal(Y.soundOf(q), null);
  assert.equal(Y.soundOf({ ...g, name: null }).name, "J-PRO"); assert.equal(Y.soundOf({ ...g, name: "\u{1F600}" }).name, "J-PRO"); assert.ok(!("ye" in Y.soundOf({ ...g, ye: { home: "ye", values: { NOPE: 1 } } }))); assert.ok(!("attach" in Y.soundOf({ ...g, engine: "J-DX7", attach: [{ type: "fm6", data: "%%%" }] })));
  const f = Y.fileFromYe(S.r), { notes, ...h } = f; assert.deepEqual(Y.soundOf(JSON.parse(JSON.stringify(h))).ye, JSON.parse(JSON.stringify(h.ye)));
});
console.log(`yeunit: ${n} tests OK`); process.exit(0);
