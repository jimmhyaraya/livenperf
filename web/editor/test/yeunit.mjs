// SPDX-License-Identifier: GPL-3.0-only
// The editor with a Yei Edition (js/yeunit.js), against its real firmware (ye-sysex.c's wasm).   node yeunit.mjs yei-sysex.wasm
import assert from "node:assert/strict"; import * as U from "../js/yeunit.js"; import * as Y from "../js/ye.js"; import { makeUnits } from "./emu-unit.mjs"; import { openDemo } from "../js/transport.js"; import * as d26 from "../js/mock26.js"; import { groupsFor } from "../js/sound.js";
const W = process.argv[2]; if (!W) { console.log("yeunit: skipped (no wasm)"); process.exit(0); } let n = 0; const t = async (w, f) => { await f(); n++; console.log("ok -", w); };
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
await t("J-DX7: another voice of the unit's own sounds and is saved; one that is none of its own is not, and it says why (its format 1)", async () => {
  const p = key("J-DX7", 5), d = await S.openPreset(p), v = await (async () => { const q = await S.openPreset(key("J-DX7", 9)); const a = S.r.voice; await S.openPreset(p); return a; })(); const o = await S.record(d); o.voice = v; o.p[Y.YE_NAMES.indexOf("P_E7")] = await y.voiceNo(v); await y.play(o); assert.equal(o.p.at(-1), 9); await y.write(p, { ...o, p: (await y.dump()).p }); await y.reset(p);
  await S.openPreset(p); const e = S.shown(S.r); await S.set(e, 71, 3); const r = await S.record(e); assert.equal(r.p.at(-1), 64); await assert.rejects(y.write(p, r), (q) => q.key === "yeVoiceSave");
});
await t("the order; a backup, everything back to the factory's, and the backup back: as it was", async () => {
  const l = y.order.slice(); l.unshift(l.splice(300, 1)[0]); await y.writeOrder(l); assert.deepEqual(y.order, l); assert.ok(y.custom);
  for (const s of ["J-PRO", "J-8"]) { const d = await S.openPreset(key(s, 2)); await S.set(d, 1, 33); d.name = "KEEP"; await y.write(key(s, 2), await S.record(d)); }
  const b = JSON.parse(JSON.stringify(await y.backup())); assert.equal(b.edited.length, 2); await y.resetAll(); await y.writeOrder([]); assert.equal(y.edited.size, 0); assert.ok(!y.custom);
  assert.deepEqual(await y.restore(b, true), { ok: 2, failed: [] }); assert.deepEqual(y.order, l); assert.deepEqual((await y.backup()).edited, b.edited); assert.throws(() => y.parseBackup({ ...b, pcount: 99 }), (q) => q.key === "yeOther"); assert.throws(() => y.parseBackup({ format: "x" }));
});
console.log(`yeunit: ${n} tests OK`); process.exit(0);
