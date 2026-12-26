// SPDX-License-Identifier: GPL-3.0-only
// 2.7 retires CHIP (3), its TRIO (6) and OPS4 (19): their places are "-". What the editor makes of them, on a 2.7 and on units of before.
//   node gone27.mjs                      the simulated unit
//   node gone27.mjs 2.7.wasm 2.6.wasm    and the real firmware: its list, a USER of each kept byte for byte, what it plays
import assert from "node:assert/strict";
import { Link, readInfo, bkList, bkRead, bkWrite } from "../js/proto.js";
import { makeMockDevice } from "../js/mock.js";
import { LNP, decodeBank, encodeBank, SONG_LAY } from "../js/format.js";
import * as d26 from "../js/mock26.js";
import * as S from "../js/soundfile.js";
import * as BK from "../js/backup.js";
let n = 0; const t = async (name, f) => { await f(); n++; console.log("ok -", name); };
const [W27, W26] = process.argv.slice(2);
const mock = async (o) => { const dev = makeMockDevice({ u2: true, s3: 5, d26, ...o }), link = new Link((d) => dev.send(d), { timeout: 300 }); dev.onmessage = (d) => link.receive(d); const rq = (r, x) => link.request(r, x); return { rq, info: await readInfo(rq) }; };
const real = async (w) => { const { makeUnits } = await import("./emu-unit.mjs"), u = await (await makeUnits(w))(); return { u, rq: u.rq, info: await readInfo(u.rq) }; };
const rec = (engine, name, x = 0) => ({ engine, np: 72, name, p: Array.from({ length: 72 }, (_, i) => (i === 0 ? 100 : i === 63 ? 4133 : i >= 64 ? i - 60 + x : 0)), seq: null, kind: 1 });
const bank = (l) => S.encodeUpBank3(Array.from({ length: 42 }, (_, i) => l[i] || null), null), ID = S.UP3.OBJ0;
const pairs = W27 ? [["real", await real(W27), await real(W26)]] : [["simulated", await mock({ d27: true }), await mock({})]];

const noWave = pairs[0][1].info.engines[21] === "-", GONE = [3, 6, 19, ...(noWave ? [21] : [])];   // (after 2.7, an FM-1: WAVE too)
for (const [w, a, b] of pairs) {
  await t(w + ": 2.7's places, by name; CHIP and OPS4 not offered on it, offered on 2.6", async () => {
    assert.deepEqual([3, 6, 19].map((i) => a.info.engines[i]), ["-", "-", "-"]); assert.equal(a.info.nengines, 30);
    assert.deepEqual([1, 3, 6, 8, 19].map((i) => S.engineLabel(a.info, i)), ["DIGITAL", "CHIP", "TRIO", "GRAIN", "OPS4"]);
    const l = (u) => S.engineChoices(u.info).map(([, x]) => x); assert.deepEqual(l(b).filter((x) => !l(a).includes(x)).sort(), ["CHIP", "OPS4", ...(noWave ? ["WAVE"] : [])]); assert.equal(l(a).length, noWave ? 23 : 24);
    assert.ok(S.engineChoices(a.info, 3).some(([i, x]) => i === 3 && x === "CHIP"), "the one a sound is on");
  });
  await t(w + ": what a USER of them plays as, only where they are retired", () => {
    assert.deepEqual([3, 6, 19].map((e) => S.userNow(a.info, e).name), ["INIT", "INIT", "TINE EP"]);
    for (let e = 0; e < 30; e++) { assert.equal(S.userNow(b.info, e), null, "2.6: " + e); if (!GONE.includes(e)) assert.equal(S.userNow(a.info, e), null, "2.7: " + e); }
    for (const x of Object.values(GONE.map((e) => S.userNow(a.info, e).eng))) assert.ok(S.engineAt(a.info, x) >= 0);
  });
  await t(w + ": a file's CHIP, LOFI, TRIO or OPS4 goes to its place, and back to a file by its name", () => {
    const f = (engine) => ({ format: S.SOUND_FORMAT, version: 1, sounds: [{ name: "X", kind: 1, engine, np: 72, p: rec(0, "X").p }] });
    for (const [name, e] of [["CHIP", 3], ["LOFI", 3], ["TRIO", 6], ["OPS4", 19]]) for (const u of [a, b]) assert.equal(S.readSoundFile(f(name), u.info).sounds[0].engine, e, name);
    assert.deepEqual([3, 19].map((e) => S.soundFile([{ kind: 1, engine: e, np: 72, name: "X", p: rec(e, "X").p }], a.info).sounds[0].engine), ["CHIP", "OPS4"]);
  });
  await t(w + ": a backup with such USER sounds: named before writing, but not the ones the unit already has; on 2.6 none", async () => {
    const l = [rec(0, "PLAIN"), rec(3, "MY CHIP"), rec(19, "MY OPS4"), rec(6, "MY TRIO")], m = new Map([[ID, bank(l)]]);
    const all = [{ slot: 1, name: "MY CHIP", engine: "CHIP" }, { slot: 2, name: "MY OPS4", engine: "OPS4" }, { slot: 3, name: "MY TRIO", engine: "TRIO" }];
    assert.deepEqual(await BK.usersGoneIn(a.rq, m, a.info), all); assert.deepEqual(await BK.usersGoneIn(b.rq, m, b.info), []);
    await bkWrite(a.rq, ID, m.get(ID)); assert.deepEqual(await BK.usersGoneIn(a.rq, m, a.info), []);
    const it = (await bkList(a.rq)).find((x) => x.id === ID); assert.deepEqual([...await bkRead(a.rq, it)], [...m.get(ID)], "kept byte for byte");
    l[1] = rec(3, "MY CHIP", 1); assert.deepEqual((await BK.usersGoneIn(a.rq, new Map([[ID, bank(l)]]), a.info)).map((x) => x.slot), [1], "another one with its name");
    assert.deepEqual(await BK.usersGoneIn(a.rq, new Map([[ID, bank([rec(0, "PLAIN")])]]), a.info), []);
  });
}
if (W27) await t("real: each factory preset of CHIP, TRIO and OPS4 is the one the unit plays, by engine and name", async () => {
  const { SoundEditor } = await import("../js/sound.js"), { u, rq, info } = pairs[0][1], se = new SoundEditor(rq, info); 
  const all = [...S.NEAR_CHIP.map((x, k) => [3, k, x]), ...S.NEAR_CHIP.slice(8, 22).map((x, k) => [6, k, x]), ...S.NEAR_OPS4.map((x, k) => [19, k, x]), ...(noWave ? S.NEAR_WAVE.map((x, k) => [21, k, x]) : [])]; assert.equal(all.length, noWave ? 58 : 48);
  const L = SONG_LAY[5], b0 = decodeBank(await u.get(LNP.OBJ_SONG0), 0, L);   // (bank 1's first place: the unit loads it again when it is written)
  for (const [e, k, [eng, name]] of all) {
    Object.assign(b0[0].v5.pl[0], { on: true, user: 0, e, p: k }); await bkWrite(rq, LNP.OBJ_SONG0, encodeBank(b0, L)); u.run(600);
    const d = await se.dump(0); assert.equal(d.engine, S.engineAt(info, eng), `${e} ${k}`); assert.equal((await se.presetNames(d.engine)).list[d.preset], name, `${e} ${k}`);
  }
  for (const [e, eng, name] of [[3, "ANALOG", "INIT"], [6, "ANALOG", "INIT"], [19, "J-DX7", "TINE EP"], ...(noWave ? [[21, "J-CZ1", "INIT"]] : [])]) {   // (and a USER of each: its place loaded)
    await bkWrite(rq, ID, bank([rec(e, "MINE", 3)])); Object.assign(b0[0].v5.pl[0], { on: true, user: 1, e: 0, p: 0 }); await bkWrite(rq, LNP.OBJ_SONG0, encodeBank(b0, L)); u.run(600);
    const d = await se.dump(0); assert.deepEqual([d.engine, (await se.presetNames(d.engine)).list[d.preset]], [S.engineAt(info, eng), name], "USER " + e);
    Object.assign(b0[0].v5.pl[0], { user: 0, e: 12, p: 0 }); await bkWrite(rq, LNP.OBJ_SONG0, encodeBank(b0, L)); u.run(300);
  }
});
await t("an older unit whose place 3 is LOFI: as before", () => {
  const info = { engines: ["ANALOG", "FM", "PHASE", "LOFI"] }; assert.equal(S.engineIndex(info, "CHIP"), 3); assert.equal(S.engineIndex(info, "LOFI"), 3); assert.equal(S.engineIndex(info, "OPS4"), -1); assert.equal(S.userNow(info, 3), null);
});
console.log(`gone27: ${n} tests OK`);
process.exit(0);
