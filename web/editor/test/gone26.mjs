// SPDX-License-Identifier: GPL-3.0-only
// (QW-26-22) A unit gone back from 2.6 to 2.5.1 keeps the factory presets of J-8, J-OBX and J-FISA in its banks until any bank of the
// same object is written; then its firmware makes them PHYS INIT. Send says so before it writes, and can be cancelled.
//   node gone26.mjs                        the simulated unit
//   node gone26.mjs 2.5.1.wasm 2.6.wasm    the real firmware: the memory a 2.6 left, opened by a 2.5.1 and by a 2.6 again
import assert from "node:assert/strict";
import { Link, readInfo, bkWrite } from "../js/proto.js";
import { makeMockDevice } from "../js/mock.js";
import { Store } from "../js/store.js";
import { LNP, decodeBank, encodeBank, SONG_LAY } from "../js/format.js";
let n = 0; const t = async (name, f) => { await f(); n++; console.log("ok -", name); };
const L = SONG_LAY[5], ID = LNP.OBJ_SONG0, [W25, W26] = process.argv.slice(2);
// places 1.. of banks 1 and 2: J-8, J-FISA; J-OBX (with its own level); bank 0 has none
const put = (d) => {
  const l = decodeBank(d, 0, L), at = (s, k, e, p, level = null) => { Object.assign(s.v5.pl[k], { on: true, user: 0, e, p, level }); };
  for (const s of l) if (s.v5) for (const x of s.v5.pl) if (x.on && !x.user && x.e > 26) Object.assign(x, { e: 0, p: 0 });   // (2.6's own example banks have some)
  at(l[1], 0, 27, 3); at(l[1], 1, 29, 10); at(l[2], 0, 28, 2, 77); return encodeBank(l, L);
};
let unit;                                                       // -> {rq, get(id), again(firmware) -> the same memory in another firmware}
if (W25) {
  const { makeUnits } = await import("./emu-unit.mjs"), A = await makeUnits(W25), B = await makeUnits(W26);
  const nor = (u) => { u.run(4000); return Uint8Array.from(new Uint8Array(u.ex.memory.buffer, u.ex.web_nor(), u.ex.web_nor_size())); };
  unit = async () => { const b = await B(); await bkWrite(b.rq, ID, put(await b.get(ID))); const u = await A(nor(b)); u.later = async () => B(nor(u)); return u; };
} else unit = async () => {
  const dev = makeMockDevice({ s3: 5, u2: true, kits: true, engines: "all" }), link = new Link((d) => dev.send(d), { timeout: 200 }); dev.onmessage = (d) => link.receive(d);
  dev.objs.set(ID, put(Uint8Array.from(dev.objs.get(ID)))); return { rq: (r, x) => link.request(r, x), get: async (id) => Uint8Array.from(dev.objs.get(id)), later: null };
};
const open = async () => { const u = await unit(), st = new Store(); await st.read(u.rq); return { u, st }; };
const eng = (s) => s.v5.pl.filter((x) => x.on && !x.user).map((x) => x.e), named = (st, k) => ({ id: ID, slot: k, name: st.songs[k].name });

await t("another bank changed: said before anything is written, with the banks and engines; the copy and the unit stay as they were", async () => {
  const { u, st } = await open(), was = await u.get(ID); st.songs[0].bpm = 121;
  const e = await st.send(u.rq).then(() => null, (x) => x);
  assert.equal(e && e.key, "enginesGone"); assert.deepEqual(e.gone, [{ ...named(st, 1), engines: [27, 29] }, { ...named(st, 2), engines: [28] }]);
  assert.deepEqual(await u.get(ID), was); assert.equal(st.songs[0].bpm, 121); assert.deepEqual(st.changed(), [ID]); assert.deepEqual(eng(st.songs[2]).filter((x) => x > 26), [28]);
  if (u.later) { const v = await u.later(); assert.deepEqual(decodeBank(await v.get(ID), 0, L).slice(1, 3).map((s) => eng(s).filter((x) => x > 26)), [[27, 29], [28]], "back on 2.6 they are there"); }
});
await t("sent all the same: written, and the editor shows what the unit made of them, nothing left to send", async () => {
  const { u, st } = await open(); st.songs[0].bpm = 121; await st.send(u.rq, () => {}, false, false, true);
  const now = decodeBank(await u.get(ID), 0, L); assert.equal(now[0].bpm, 121);
  for (const [k, p] of [[1, 0], [1, 1], [2, 0]]) { assert.equal(now[k].v5.pl[p].e, 10, "PHYS"); assert.deepEqual(st.songs[k].v5.pl[p], now[k].v5.pl[p]); }
  assert.equal(now[2].v5.pl[0].level, 77, "its level stays"); assert.deepEqual(st.changed(), []);
  st.songs[0].bpm = 122; await st.send(u.rq); assert.equal(decodeBank(await u.get(ID), 0, L)[0].bpm, 122, "the next Send does not ask");
});
await t("not asked: a change elsewhere, those places given another preset, and a unit that has the engines", async () => {
  let { u, st } = await open(); st.setobj.set.slot = st.setobj.set.slot.slice().reverse(); const was = await u.get(ID); await st.send(u.rq); assert.deepEqual(await u.get(ID), was, "the order of the banks only");
  ({ u, st } = await open()); for (const [k, p] of [[1, 0], [1, 1], [2, 0]]) Object.assign(st.songs[k].v5.pl[p], { e: 0, p: 1 }); await st.send(u.rq); assert.equal(decodeBank(await u.get(ID), 0, L)[1].v5.pl[0].e, 0);
  if (W26) { const b = await unit(), v = await b.later(), s2 = new Store(); await s2.read(v.rq); s2.songs[0].bpm = 121; await s2.send(v.rq); assert.deepEqual(decodeBank(await v.get(ID), 0, L).slice(1, 3).map((s) => eng(s).filter((x) => x > 26)), [[27, 29], [28]]); }
});
await t("with force (the unit changed since the read) it is still asked", async () => {
  const { u, st } = await open(); st.songs[0].bpm = 121; await assert.rejects(st.send(u.rq, () => {}, true), (e) => e.key === "enginesGone");
});
await t("the link lost when what the unit made is read back (QW-26-26): written, not sent twice; the next Send finds the unit changed", async () => {
  const { u, st } = await open(); st.songs[0].bpm = 121; let wrote = false;
  const rq = async (r, x) => { if (wrote && r[0] !== 36) throw new Error("no answer to command " + r[0]); const a = await u.rq(r, x); if (r[0] === 36 && r[1][0] === 2) wrote = true; return a; };
  const e = await st.send(rq, () => {}, false, false, true).then(() => null, (x) => x); assert.deepEqual(e && e.done, [ID]); assert.deepEqual(st.changed(), []);
  st.songs[0].bpm = 122; await assert.rejects(st.send(u.rq), (x) => x.key === "changedOnDevice");
});
console.log(`gone26: ${n} tests OK`);
if (W25) process.exit(0);
