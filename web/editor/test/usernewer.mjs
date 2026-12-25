// SPDX-License-Identifier: GPL-3.0-only
// USER presets saved by a firmware newer than this editor (2.6 sets bit 7 of kind; Auditor, 2026-12-23): their places are taken and their
// bytes go through a write, a full backup, a restore and a move as they were.   node usernewer.mjs
import assert from "node:assert/strict";
import { Link, readInfo, bkWrite } from "../js/proto.js";
import { makeMockDevice } from "../js/mock.js";
import { capture, objectsOf, restore, moveObjects } from "../js/backup.js";
import { UP3, anyUserBank, encodeUpBank3, encodeUserBank, userBanksFor, decodeUsers, userLayout, newerLost, recsFor } from "../js/soundfile.js";
let n = 0; const t = async (name, f) => { await f(); n++; console.log("ok -", name); };
const rec = (name, engine, kind) => ({ engine, np: UP3.NP, name, kind, p: Array.from({ length: UP3.NP }, (_, i) => (i === 42 ? 1 : (i * 7 % 200) - 100)) });
const at = (b, k) => b.slice(4 + k * UP3.RSIZE, 4 + (k + 1) * UP3.RSIZE);
// places 0..5: known, bit 7, an engine and a bit of later, another version, another count, no name; the rest empty
const bank = () => { const b = encodeUpBank3([rec("OLD ONE", 0, 4), rec("MINI", 12, 3), rec("J8", 27, 5), rec("VER 4", 2, 1), rec("LONG", 2, 1), rec("X", 2, 1)]), o = (k) => 4 + k * UP3.RSIZE;
  b[o(1) + 16] |= 0x80; b[o(2) + 16] |= 0xC0; b[o(3) + 1] = 4; b[o(4) + 3] = 90; b[o(5) + 4] = 0; return b; };
const bank26 = () => encodeUpBank3([rec("OLD ONE", 0, 4), rec("MINI", 12, 3), rec("CZ", 2, 5)]).map((x, i) => (i === 4 + 90 + 16 || i === 4 + 180 + 16 ? x | 0x80 : x));   // (as 2.6 writes them)
const unit = (o = {}) => { const dev = makeMockDevice({ s3: 5, u2: true, kits: true, engines: "all", ...o }), link = new Link((d) => dev.send(d), { timeout: 200 }); dev.onmessage = (d) => link.receive(d); return { dev, rq: (r, x) => link.request(r, x) }; };

await t("read: all six places taken, five of them newer, with a name and a kind to show", () => {
  const recs = recsFor({ nengines: 26 }, anyUserBank(bank()).recs); assert.equal(recs.filter(Boolean).length, 6); assert.deepEqual(recs.slice(0, 6).map((r) => !!r.newer), [false, true, true, true, true, true]);
  assert.deepEqual(recs.slice(0, 6).map((r) => r.name), ["OLD ONE", "MINI", "J8", "VER 4", "LONG", "?"]); assert.deepEqual([recs[1].kind, recs[2].kind], [3, 5]);
});
await t("another preset renamed, one copied, one deleted: the rest byte for byte", () => {
  const b = bank(), { recs } = anyUserBank(b), lay = { v: 3, ids: [52], per: UP3.NSLOT, slots: UP3.NSLOT }, r2 = recs.slice(); r2[0] = { ...r2[0], name: "NEW NAME" }; r2[6] = structuredClone(r2[1]); r2[3] = null;
  const out = encodeUserBank(lay, r2.map((r, i) => (r === recs[i] ? undefined : r)), b);
  for (const k of [1, 2, 4, 5]) assert.deepEqual(at(out, k), at(b, k)); assert.deepEqual(at(out, 6), at(b, 1)); assert.ok(at(out, 3).every((x) => !x)); assert.equal(anyUserBank(out).recs[0].name, "NEW NAME");
  assert.deepEqual(userBanksFor(lay, recs).m.get(52), b);
});
await t("backup and restore, and a move to another unit that knows them: the same bank", async () => {
  const a = unit({ kindX: true }); a.dev.objs.set(52, bank26()); const m = objectsOf(await capture(a.rq, await readInfo(a.rq)));
  const c = unit({ kindX: true }); c.dev.objs.set(52, new Uint8Array(0)); const r = await restore(c.rq, m, ["gSounds"]); assert.deepEqual([r.failed, r.usersNewer], [[], []]); assert.deepEqual(Uint8Array.from(c.dev.objs.get(52)), bank26());
  const d = unit({ kindX: true }), mv = moveObjects(m, Uint8Array.from(d.dev.objs.get(40)), {}); await restore(d.rq, mv.m, mv.keys); assert.deepEqual(Uint8Array.from(d.dev.objs.get(52)), bank26());
});
await t("to a 2.5, which refuses the bank: the presets it knows go, the others are named", async () => {
  const a = unit({ kindX: true }); a.dev.objs.set(52, bank26()); const m = objectsOf(await capture(a.rq, await readInfo(a.rq))), c = unit(), r = await restore(c.rq, m, ["gSounds"]);
  assert.deepEqual([r.failed, r.usersNewer], [[], ["U02 MINI", "U03 CZ"]]); assert.deepEqual(anyUserBank(Uint8Array.from(c.dev.objs.get(52))).recs.map((x) => x && x.name).filter(Boolean), ["OLD ONE"]);
});
// (QA Web QW-251-1) 2.5.1 does not refuse a bank with an engine it has not (27..29): it makes the record PHYS, with no word
await t("to a 2.5, only an engine it does not have: left out and named, never made another sound; a bank without one goes as it is", async () => {
  const b = encodeUpBank3([rec("OLD ONE", 0, 4), rec("JOTA8", 27, 5)]); assert.equal(anyUserBank(b).recs[1].newer, true, "with no bit too"); b[4 + 90 + 16] |= 0x80;
  const direct = unit(); await bkWrite(direct.rq, 52, b); assert.equal(anyUserBank(Uint8Array.from(direct.dev.objs.get(52))).recs[1].engine, 10, "the simulated unit does as the real one");
  const c = unit(), r = await restore(c.rq, new Map([[52, b]]), ["gSounds"]); assert.deepEqual([r.failed, r.usersNewer], [[], ["U02 JOTA8"]]);
  assert.deepEqual(anyUserBank(Uint8Array.from(c.dev.objs.get(52))).recs.map((x) => x && x.name).filter(Boolean), ["OLD ONE"]);
  assert.equal(newerLost(b, 26), true); assert.equal(newerLost(b, 30), false); assert.equal(newerLost(bank26(), 26), false);
});
await t("to a unit of before 1.4, whose record cannot hold them: left out and said, never written wrong", async () => {
  const lay = { v: 2, ids: [52, 53], per: 24, slots: 48 }, { recs } = anyUserBank(bank()), { m, over } = userBanksFor(lay, recs); assert.deepEqual(over, [1, 2, 3, 4, 5]);
  assert.deepEqual(decodeUsers(lay, [m.get(52), m.get(53)]).map((r) => r && r.name).filter(Boolean), ["OLD ONE"]);
});
console.log(`usernewer: ${n} tests OK`);
