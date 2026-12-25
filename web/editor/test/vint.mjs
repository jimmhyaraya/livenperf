// SPDX-License-Identifier: GPL-3.0-only
// VINTAGE (0..10, id 96): kept in PRIO's byte of a USER record (PRIO - 4 x VINTAGE), in a file, in a backup, and between the two editions.
//   node vint.mjs                                      the bytes and the files
//   node vint.mjs --lnp new.wasm --old 2.6.wasm        and with the real firmware that has it, and with one that has not
//   node vint.mjs --ye new.wasm --ye0 0.7.5.wasm       and with the Yei Edition's (ye-sysex.c), of 112 and of 111 values
import assert from "node:assert/strict";
import * as F from "../js/soundfile.js"; import * as Y from "../js/ye.js"; import * as U from "../js/yeunit.js";
import { makeUnits } from "./emu-unit.mjs"; import { readInfo, bkWrite } from "../js/proto.js"; import { SoundEditor, groupsFor } from "../js/sound.js";
import { capture, objectsOf, restore } from "../js/backup.js"; import { openDemo } from "../js/transport.js"; import * as d26 from "../js/mock26.js";
const opt = (k) => { const i = process.argv.indexOf("--" + k); return i > 0 ? process.argv[i + 1] : null; };
let n = 0; const t = async (w, f) => { await f(); n++; console.log("ok -", w); };
const V = F.OWN.VINT, B0 = F.UP3.OBJ0, byte = (b, k) => (b[4 + k * 90 + 18 + 42] << 24) >> 24;
const rec = (engine, prio, v, own = true) => { const p = new Array(72).fill(0); p[0] = 104; p[63] = 2085; p[42] = prio; return { engine, np: 72, name: `E${engine} ${prio}-${v}`, kind: 1, p: own ? [...p, ...new Array(24).fill(0), v] : p }; };

await t("the byte: PRIO 0..2 by VINTAGE 0..10, as upreset.c reads it, on an engine with own values, one without, and J-FISA", () => {
  for (const e of [0, 2, 12, 13, 27, 29]) for (let prio = 0; prio < 3; prio++) for (let v = 0; v <= 10; v++) {
    const b = F.encodeUpBank3([rec(e, prio, v)]), q = byte(b, 0); assert.equal(q, prio - 4 * v);
    const fv = q < 0 ? Math.trunc((3 - q) / 4) : 0; assert.deepEqual([fv, q + 4 * fv], [v, prio], "the firmware's own reading");
    const r = F.decodeUpBank3(b)[0]; assert.deepEqual([r.p[42], r.p[V] | 0, !!r.newer], [prio, v, false]); assert.deepEqual(F.encodeUpBank3([r]), b, "byte for byte");
  }
});
const info = (vint) => ({ nengines: 30, pcount: 72, pe0: 64, vint, engines: Array.from({ length: 30 }, (_, i) => (i === 13 ? "J-PRO" : i === 3 ? "-" : "E" + i)) });
await t("a sound file: there and back; a firmware without it is told; a file of before is 0; one that is out of range is not taken whole", () => {
  const f = JSON.parse(JSON.stringify(F.soundFile([rec(13, 2, 7), rec(13, 1, 0)], info(true)))); f.sounds.forEach((x) => { x.kind = 1; });
  const g = JSON.parse(JSON.stringify(F.soundFile([{ ...rec(13, 2, 7), kind: 1 }, { ...rec(13, 1, 0), kind: 1 }], info(true)))); assert.equal(g.sounds[0].vint, 7); assert.equal(g.sounds[0].p[42], 2); assert.ok(!("vint" in g.sounds[1]));
  const a = F.readSoundFile(g, info(true)); assert.deepEqual(a.sounds.map((x) => [x.p.length, x.p[V], x.p[42]]), [[97, 7, 2], [97, 0, 1]]); assert.deepEqual(a.warnings, []);
  const b = F.readSoundFile(g, info(false)); assert.deepEqual(b.sounds.map((x) => [x.p.length, x.p[42]]), [[96, 2], [96, 1]]); assert.deepEqual(b.warnings.map((w) => w[0]), ["soundNoVint"]);
  const old = structuredClone(g); delete old.sounds[0].vint; old.sounds[0].p[42] = 2 - 4 * 7; assert.deepEqual([F.readSoundFile(old, info(true)).sounds[0].p[V], F.readSoundFile(old, info(true)).sounds[0].p[42]], [7, 2], "a file by an editor of before");
  g.sounds[0].vint = 99; assert.equal(F.readSoundFile(g, info(true)).sounds[0].p[V], 10); g.sounds[0].vint = "x"; assert.equal(F.readSoundFile(g, info(true)).sounds[0].p[V], 0);
});
await t("a bank for a unit without it: PRIO as it was, and which ones", () => {
  const b = F.encodeUpBank3([rec(0, 1, 3), rec(13, 2, 0), rec(12, 0, 10)]), r = F.withoutVint(b, 1); assert.deepEqual(r.left, ["U43 E0 1-3", "U45 E12 0-10"]);
  assert.deepEqual([0, 1, 2].map((k) => byte(r.b, k)), [1, 2, 0]); assert.equal(b.filter((x, i) => x !== r.b[i]).length, 2);
});

if (opt("lnp")) {
  const make = await makeUnits(opt("lnp")), u = await make(), inf = await readInfo(u.rq), se = new SoundEditor(u.rq, inf);
  await t("the firmware that has it: said by its values; a control on every engine with a voice", async () => {
    assert.equal(inf.vint, true); assert.ok(groupsFor(1, 64, false, true, true).flatMap((g) => g[1]).includes(V)); assert.ok(!groupsFor(1, 64, false, true, false).flatMap((g) => g[1]).includes(V));
    for (let e = 0; e < inf.nengines; e++) { if (inf.engines[e] === "-") continue; const d = { kind: 1, engine: e, preset: 0, np: 72, p: rec(e, 0, 0).p }; await se.open(d, 0, true); const q = (await se.describe(d.engine, [V]))[V]; assert.deepEqual([q.label, q.min, q.max, d.p.length, d.p[V]], ["VINTAGE", 0, 10, 97, 0], inf.engines[e]); await se.close(); }
  });
  await t("turned, heard again whole, another preset picked, closed: the unit follows, and gives the track back as it was", async () => {
    const was = await se.dump(0), d = { kind: 1, engine: 13, preset: 0, np: 72, p: rec(13, 0, 0).p }; await se.open(d, 0, true); await se.set(d, 42, 2); assert.equal(await se.set(d, V, 99), 10); assert.equal(await se.set(d, V, 7), 7);
    assert.deepEqual([(await se.dump(0)).p[V], (await se.dump(0)).p[42]], [7, 2]); const c = structuredClone(d); await se.preset(d, 12, 0); assert.equal(d.p[V], 0); await se.load(c); assert.deepEqual((await se.dump(0)).p, c.p); await se.close(); assert.deepEqual((await se.dump(0)).p, was.p);
  });
  await t("saved as USER by the editor: the unit plays it with its PRIO and its VINTAGE", async () => {
    const { LNP, decodeBank, encodeBank, SONG_LAY } = await import("../js/format.js"), lay = SONG_LAY[5], b0 = decodeBank(await u.get(LNP.OBJ_SONG0), 0, lay);
    const d = { kind: 1, engine: 13, preset: 0, np: 72, p: rec(13, 0, 0).p }; await se.open(d, 0, true); await se.set(d, 42, 2); await se.set(d, V, 5); const p = d.p.slice(); await se.close();
    await bkWrite(u.rq, B0, F.encodeUpBank3([{ engine: 13, np: 72, name: "MINE", kind: 1, p }, rec(0, 1, 9), rec(29, 0, 10), rec(12, 1, 0)]));
    const heard = []; for (const k of [0, 1, 2, 3]) { Object.assign(b0[0].v5.pl[0], { on: true, user: k + 1, e: 12, p: 0 }); await bkWrite(u.rq, LNP.OBJ_SONG0, encodeBank(b0, lay)); u.run(600); const x = await se.dump(0); heard.push([x.engine, x.p[42], x.p[V]]); }
    assert.deepEqual(heard, [[13, 2, 5], [0, 1, 9], [29, 0, 10], [12, 1, 0]]);
  });
  if (opt("old")) await t("a backup of it, back on it: the same bytes; on a firmware without it: PRIO as it was, said", async () => {
    const m = objectsOf(await capture(u.rq, inf)), b = await u.get(B0), v = await make(), a = await restore(v.rq, m, ["gSounds"]); assert.deepEqual([a.failed, a.vintLeft], [[], []]); assert.deepEqual(await v.get(B0), b);
    const o = await (await makeUnits(opt("old")))(), oi = await readInfo(o.rq); assert.equal(oi.vint, false); const z = await restore(o.rq, m, ["gSounds"]); assert.deepEqual(z.failed, []); assert.equal(z.vintLeft.length, 3);
    assert.deepEqual([0, 1, 2].map((k) => byte(b, k)), [2 - 20, 1 - 36, -40]); const ob = await o.get(B0); assert.deepEqual([0, 1, 2].map((k) => byte(ob, k)), [2, 1, 0]);
    const s = new SoundEditor(o.rq, oi), d = { kind: 1, engine: 13, preset: 0, np: 72, p: rec(13, 1, 4).p }; await s.open(d, 0); assert.deepEqual([d.p.length, d.p[42]], [96, 1]); await s.close();
  });
}
if (opt("ye")) {
  const mk = async (w) => { const x = await (await makeUnits(w))(), y = await new U.YeUnit({ rq: x.rq }).open(); return { y, S: await U.YeSound.make(y, await openDemo({ d26, d27: true, u2: true, s3: 5, vint: true })) }; }, key = (s, k) => U.GROUPS.findIndex((G) => G.synth === s) * 64 + k;
  const a = await mk(opt("ye")), TEN = U.SYNTHS.filter((s) => s !== "J-BEAT"); let bk;
  await t("the Yei Edition with it: 112 values; turned and saved on each of the ten: only it changes", async () => {
    assert.equal(a.y.fw.pcount, 112); assert.ok(a.y.can && a.y.vint);
    for (const s of TEN) { const p = key(s, s === "J-FISA" ? 2 : 3), d = await a.S.openPreset(p), q = (await a.S.describe(d.engine, [V]))[V]; assert.deepEqual([d.p[V], q && q.label, q && q.max], [0, "VINTAGE", 10], s); const was = (await a.y.dump()).p;
      await a.S.set(d, V, 6); const now = (await a.y.dump()).p; assert.deepEqual(now.map((v, i) => (v !== was[i] ? i : -1)).filter((i) => i >= 0), [Y.VINT], s); await a.y.write(p, await a.S.record(d)); await a.S.openPreset(key(s, s === "J-FISA" ? 3 : 4)); const e = await a.S.openPreset(p); assert.equal(e.p[V], 6, s); }
    const d = await a.S.openPreset(key("J-PRO", 3)); await a.y.write(U.FAV, { ...await a.S.record(d), name: "FAV" }); assert.equal((await a.S.openPreset(U.FAV)).p[V], 6); bk = await a.y.backup(); assert.equal(bk.pcount, 112);
  });
  await t("to LIVEnPERF and back, by the file: VINTAGE and all the rest", async () => {
    for (const s of TEN) { const d = await a.S.openPreset(key(s, s === "J-FISA" ? 2 : 3)), r = await a.S.record(d), f = JSON.parse(JSON.stringify(Y.fileFromYe(r))); assert.equal(f.vint, 6); assert.equal(Y.soundOf(f).vint, 6); assert.deepEqual(Y.yeOfFile(f).p, r.p, s); f.vint = 2; const w = Y.yeNamed(Y.yeOfFile(f).p); assert.equal(w.P_VINT, 2); }
  });
  await t("its backup, back on it", async () => { await a.y.resetAll(); await a.y.ask(21, [0]); const r = await a.y.restore(bk); assert.deepEqual([r.failed, r.vint, r.ok], [[], undefined, bk.edited.length + bk.fav.length]); assert.equal((await a.S.openPreset(key("J-8", 3))).p[V], 6); });
  if (opt("ye0")) {
    const b = await mk(opt("ye0"));
    await t("the Yei Edition of before, 111 values: its presets as always, no control; a backup of the newer one goes in without VINTAGE, said", async () => {
      assert.equal(b.y.fw.pcount, 111); assert.ok(b.y.can && !b.y.vint); const d = await b.S.openPreset(key("J-PRO", 3)); assert.ok(!b.S.ids().includes(V)); await b.y.write(key("J-PRO", 5), { ...await b.S.record(d), name: "OLD" });
      const r = await b.y.restore(bk); assert.deepEqual(r.failed, []); assert.equal(r.vint.length, bk.edited.length + bk.fav.length); assert.equal((await b.S.openPreset(key("J-OBX", 3))).p[V], 0);
    });
    await t("a backup of the 111 on the 112: the same sounds, VINTAGE 0", async () => {
      await b.y.resetAll(); const d = await b.S.openPreset(key("J-DX7", 3)); await b.S.set(d, 1, d.p[1] > 60 ? 3 : 90); await b.y.write(key("J-DX7", 3), await b.S.record(d)); const f = await b.y.backup(); assert.equal(f.pcount, 111); const want = (await b.y.raw(key("J-DX7", 3))).p;
      await a.y.resetAll(); const r = await a.y.restore(f); assert.deepEqual(r.failed, []); assert.deepEqual((await a.y.raw(key("J-DX7", 3))).p, want); assert.equal(want.length, 112); assert.equal(want[Y.VINT], 0);
    });
  }
}
console.log(`vint: ${n} tests OK`);
