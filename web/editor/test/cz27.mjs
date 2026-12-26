// (2.7) J-CZ1: packed records, the envelopes' places and the USER layout of the unit
import assert from "node:assert";
import { OWN, UP3, CZT, czPlace, czRef, czRecords, putCzRecords, encodeUpBank3, decodeUpBank3, userLayout, userBanksFor, recsFor } from "../js/soundfile.js";
const sound = (engine, x, name = "S") => { const p = new Array(OWN.ID0 + OWN.N).fill(0); for (const [k, v] of Object.entries(x)) p[OWN.ID0 + +k] = v; return { engine, np: UP3.NP, name, kind: 1, p }; };
const trip = (r) => decodeUpBank3(encodeUpBank3([r]))[0];
const env = (n) => { const b = new Uint8Array(CZT.RSIZE).fill(n); b[0] = CZT.USED; return b; };
// a complete tone is packed and comes back; a plain one stays 2.6's
const cz = sound(2, { 0: 3, 2: 90, 4: 2, 6: 50, 10: 100, 19: 40 }), back = trip(cz);
assert.ok(back.pk); assert.deepEqual(back.p.slice(OWN.ID0, OWN.ID0 + 20), cz.p.slice(OWN.ID0, OWN.ID0 + 20)); assert.equal(czRef(back), 9);
assert.ok(!trip(sound(2, { 0: 3, 2: 90, 10: 100 })).pk, "a plain J-CZ1 keeps 2.6's form");
assert.equal(czRef(sound(2, { 4: 2, 6: 7 })), -1, "a factory envelope"); assert.equal(czRef(sound(2, { 4: 2, 6: 127 })), -1);
// J-OBX (engine 28): its own values only with 2.7's switches; a record of before keeps FTYPE and PAN
const obx = sound(28, { 0: 1, 3: 40, 12: 19 }), o = trip(obx);
assert.ok(o.own); assert.deepEqual(o.p.slice(OWN.ID0, OWN.ID0 + 13), obx.p.slice(OWN.ID0, OWN.ID0 + 13));
const old = sound(28, {}); old.p[58] = 3; old.p[39] = 20; const ob = trip(old); assert.equal(ob.p[OWN.ID0 + 12], 0); assert.equal(ob.p[58], 3); assert.equal(ob.p[39], 20);
// envelopes stay in the bank when a sound is written beside them
let bank = putCzRecords(null, new Map([[0, env(1)], [5, env(2)]]));
assert.equal(decodeUpBank3(bank).filter(Boolean).length, 0, "an envelope is never a sound");
assert.equal(czRecords([encodeUpBank3([undefined, cz], bank)]).size, 2);
// places: same envelope shared, a busy place never changed, the TREF follows; full: said
const a = sound(2, { 4: 2, 6: 41 }), unit = new Map([[0, env(1)]]);
let r = czPlace([a], new Map([[0, env(9)]]), unit, new Set([0]));
assert.equal(czRef(r.recs[0]), 1); assert.deepEqual(r.store.get(0), env(1)); assert.deepEqual(r.store.get(1), env(9));
r = czPlace([a], new Map([[0, env(1)]]), unit, new Set([0])); assert.equal(czRef(r.recs[0]), 0); assert.equal(r.store.size, 1);
r = czPlace([a], new Map([[0, env(9)]]), new Map(), new Set(Array.from({ length: 42 }, (_, i) => i))); assert.deepEqual(r.full, [0]);
// 2.7's layout: one bank of sounds less (504, 672); a sound of before there is written where it was, and said
const items = (n) => Array.from({ length: n }, (_, i) => ({ id: 52 + i, len: UP3.BANK }));
assert.equal(userLayout(items(13)).slots, 546); assert.equal(userLayout(items(13), null, true).slots, 504); assert.equal(userLayout(items(17), null, true).slots, 672);
const recs = new Array(546).fill(null); recs[510] = sound(2, {}, "OLD");
const u = userBanksFor(userLayout(items(13), null, true), recs);
assert.deepEqual(u.old, [510]); assert.deepEqual(u.over, []); assert.equal(decodeUpBank3(u.m.get(64))[6].name, "OLD");
// J-FISA's tabs (REG 8..38) are stored and read as they are
{ const p = new Array(OWN.ID0 + OWN.N).fill(0); p[64] = 38; const [r] = decodeUpBank3(encodeUpBank3([{ engine: 29, np: UP3.NP, name: "TABS", kind: 1, p }]));
  assert.equal(recsFor({ nengines: 30 }, [r])[0].engine, 29); assert.equal(recsFor({ nengines: 30 }, [r])[0].p[64], 38); }
// a whole restore on a (simulated) 2.7 unit: a 2.6 backup (546 places, no envelopes) and a 2.7 one (envelopes)
globalThis.btoa ??= (x) => Buffer.from(x, "binary").toString("base64"); globalThis.atob ??= (x) => Buffer.from(x, "base64").toString("binary");
const { makeMockDevice } = await import("../js/mock.js"), { Link } = await import("../js/proto.js"), { restore } = await import("../js/backup.js");
const dev = makeMockDevice({ d26: await import("../js/mock26.js"), d27: true, s3: 5, u2: true, vint: true }), link = new Link((d) => dev.send(d), { timeout: 300 }); dev.onmessage = (d) => link.receive(d);
const rq = (r, x) => link.request(r, x), lay = userLayout(items(13), null, true);
const file = (list, cz = new Map()) => { const r = new Array(546).fill(null); for (const [k, v] of list) r[k] = v;
  const m = new Map(items(13).map(({ id }, b) => [id, encodeUpBank3(r.slice(b * 42, b * 42 + 42))])); m.set(64, putCzRecords(m.get(64), cz)); return m; };
const at = (id) => dev.objs.get(id);
let out = await restore(rq, file([[0, sound(2, { 0: 1, 10: 100 }, "PLAIN")], [510, sound(2, {}, "OLD")]]), ["gSounds"], undefined, { cz: true });
assert.equal(decodeUpBank3(at(52))[0].name, "PLAIN"); assert.equal(decodeUpBank3(at(64))[6].name, "OLD"); assert.deepEqual(out.usersOld.length, 1, "said: kept, not listed");
out = await restore(rq, file([[3, sound(2, { 4: 2, 6: 44, 10: 100 }, "TONE")]], new Map([[3, env(7)]])), ["gSounds"], undefined, { cz: true });
assert.equal(czRef(decodeUpBank3(at(52))[3]), 3); assert.deepEqual(czRecords([at(64)]).get(3), env(7), "its envelopes, byte for byte");
assert.equal(decodeUpBank3(at(64)).filter(Boolean).length, 0);
assert.equal(out.written[0], 64, "the envelopes first");
console.log("cz27: OK"); process.exit(0);
