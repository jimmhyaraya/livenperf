// SPDX-License-Identifier: GPL-3.0-only
// 2.5: the user drum kits (object 100) and the drum tunings (object 99) in backup, restore, move and a set file, against the simulated
// unit (js/mock.js, kits: true: it frees the tuning rows no bank names at every write of its settings, as the firmware does).
import assert from "node:assert/strict";
import { Link, readInfo, bkWrite } from "../js/proto.js";
import { makeMockDevice } from "../js/mock.js";
import { Store } from "../js/store.js";
import { SONG_LAY, SONG5, LNP } from "../js/format.js";
import { capture, objectsOf, restore, moveObjects, kitsReplaced, summary } from "../js/backup.js";
import { KITS, TUNES, kitSlots, kitBytes, kitName, tuneRows, tuneBytes, tuneSig, tuningAt, tuningOf, carryDrums, newKit, kitDrum, kitWithDrum, kitWithName, KIT_NAMES, kitShown } from "../js/kits.js";
let n = 0;
const t = async (name, f) => { await f(); n++; console.log("ok -", name); };
const unit = (o = {}) => { const dev = makeMockDevice({ s3: 5, u2: true, kits: true, ...o }), link = new Link((d) => dev.send(d), { timeout: 200 }); dev.onmessage = (d) => link.receive(d); return { dev, rq: (r, x) => link.request(r, x) }; };
const old24 = () => unit({ kits: false, set54: 63 });
const SZ = SONG_LAY[5].size, val = (f) => Array.from({ length: 16 }, (_, i) => f(i) & 127);
const kit = (name, origin, f = 0) => { const r = new Uint8Array(60); r[0] = 0xA5; r[1] = origin; r[2] = 1; [...name].forEach((c, i) => { r[4 + i] = c.charCodeAt(0); }); for (let i = 0; i < 16; i++) { r[12 + i * 3] = origin; r[13 + i * 3] = (i + f) & 127; r[14 + i * 3] = 256 - i; } return r; };
const slots = (o) => Array.from({ length: 16 }, (_, i) => o[i] || null);
const V1 = val((i) => i * 5 + 1), V2 = val((i) => i * 11 + 3);
// song k of the unit: its kit and (v) its tuning at row r
function drums(dev, k, kitNo, r = 0, v = null) {
  const d = dev.objs.get(41), o = k * SZ;
  d[o + SONG5.dkit] = kitNo;
  if (!v) return;
  const rows = tuneRows(dev.objs.get(99)); rows[r] = { kit: kitNo, v }; dev.objs.set(99, tuneBytes(rows));
  d[o + 199] = r + 1; d[o + 200] = tuneSig(kitNo, v);
}
const ref = (dev, k) => { const d = dev.objs.get(41), o = k * SZ; return { kit: d[o + SONG5.dkit], row: d[o + 199], sig: d[o + 200] }; };
const plays = (dev, k) => { const f = ref(dev, k); return { kit: f.kit >= 46 ? kitName(kitSlots(dev.objs.get(100))[f.kit - 46] || new Uint8Array(60)) : f.kit, v: tuningOf(f, tuneRows(dev.objs.get(99))) }; };
const full = () => { const a = unit(); a.dev.objs.set(100, kitBytes(slots({ 2: kit("909MIX", 1), 4: kit("TRAPPY", 5) }))); drums(a.dev, 0, 48, 7, V1); drums(a.dev, 1, 5, 9, V2); drums(a.dev, 2, 50); return a; };
const take = async (u) => objectsOf(JSON.parse(JSON.stringify(await capture(u.rq, await readInfo(u.rq)))));
const opt54 = (m, v) => { const d = new Uint8Array(LNP.SETOBJ.sizeFad); d.set(m.get(40)); d[3826] = v; m.set(40, d); };   // (the setlist with rmt[54] = v)
const O = { songVer: 5, slots: 3 }, G = ["gSounds", "gSongs", "gGlobal"];

await t("the signature's two examples; the 14 B rows and the 60 B kits both ways", () => {
  const v = new Array(16).fill(0); v[3] = 0x72;                     // (drum 3 counted from 0)
  assert.equal(tuneSig(5, v), 240); assert.equal(tuneSig(46, v), 178);
  const rows = new Array(32).fill(null); rows[0] = { kit: 5, v: V1 }; rows[31] = { kit: 61, v: V2 };
  assert.deepEqual(tuneRows(tuneBytes(rows)), rows); assert.equal(tuneBytes(rows).length, 484);
  const k = slots({ 0: kit("A", 0), 15: kit("ABCDEFGH", 31) }); assert.deepEqual(kitSlots(kitBytes(k)), k); assert.equal(kitBytes(k).length, 968);
  assert.equal(kitName(k[15]), "ABCDEFGH"); assert.equal(kitBytes(slots({})).length, 0);
  const bad = kitBytes(k); bad[8] = 1; assert.equal(kitSlots(bad)[0], null); bad[4] = 15; assert.deepEqual(kitSlots(bad), slots({}));
});
await t("a full backup onto an empty 2.5: kits, banks and tunings the same; 100 before the banks, 99 after them", async () => {
  const a = full(), b = unit(), m = await take(a);
  assert.ok(m.has(99) && m.has(100)); assert.ok(summary(m).find((g) => g.key === "gSongs").ids.includes(100));
  const r = await restore(b.rq, m, G, () => {}, O);
  assert.deepEqual([r.failed, r.skipped, r.kitsDown, r.kitsEmpty, r.untuned], [[], [], [], [], false]);
  for (const id of [40, 41, 42, 99, 100]) assert.deepEqual(b.dev.objs.get(id), m.get(id), "object " + id);
  const w = b.dev.order; assert.ok(w.indexOf(100) < w.indexOf(41) && w.indexOf(42) < w.indexOf(99) && w.indexOf(99) < w.indexOf(40));
  assert.ok(![1, 9, 10].some((id) => w.indexOf(id) > w.indexOf(41) && w.indexOf(id) < w.indexOf(99)), "no settings write between: " + w);
});
await t("the same with 99 before the banks loses the tunings (the order is needed)", async () => {
  const a = full(), b = unit(), m = await take(a);
  for (const id of [100, 99, 41, 42]) await bkWrite(b.rq, id, m.get(id));
  assert.equal(plays(b.dev, 0).v, null);
});
await t("onto a 2.4: the user kits go to the kit they came from, the language bit off, said", async () => {
  const a = full(), b = old24(), m = await take(a), was = Uint8Array.from(m.get(41));
  opt54(m, 0b1100100);
  const r = await restore(b.rq, m, G, () => {}, O);
  assert.deepEqual(r.failed, []); assert.deepEqual(r.kitsDown, ["CONVERSION", "PARABIEN"]); assert.equal(r.kitsGone, 2); assert.equal(r.untuned, true);
  assert.equal(ref(b.dev, 0).kit, 6); assert.equal(ref(b.dev, 2).kit, 10); assert.equal(ref(b.dev, 0).row, 0);
  assert.deepEqual(ref(b.dev, 1), ref(a.dev, 1)); assert.ok(!r.written.includes(99) && !r.written.includes(100));
  assert.equal(b.dev.objs.get(40)[3826], 0b100100); assert.equal(r.setTrimmed, "lang"); assert.deepEqual(m.get(41), was, "the file's own bytes as they were");
});
await t("onto a 2.3 with the language and SAVE MANUAL: both out", async () => {
  const b = unit({ kits: false, set54: 7 }), m = await take(full()); opt54(m, 0b1100100);
  const r = await restore(b.rq, m, ["gSongs"], () => {}, O); assert.deepEqual(r.failed, []); assert.equal(b.dev.objs.get(40)[3826], 4); assert.equal(r.setTrimmed, true);
});
await t("a 2.4 backup onto a 2.5: the unit's kits stay; tuned songs without their table said", async () => {
  const a = old24(), b = full(); a.dev.objs.get(41)[199] = 3; a.dev.objs.get(41)[200] = 9;
  const m = await take(a), r = await restore(b.rq, m, G, () => {}, O);
  assert.deepEqual(r.failed, []); assert.equal(r.untuned, true); assert.equal(kitSlots(b.dev.objs.get(100)).filter(Boolean).length, 2); assert.deepEqual(r.kitsEmpty, []);
});
await t("a file without 100, its songs on user kits: which play an empty place", async () => {
  const b = unit(), m = await take(full()); m.delete(100);
  b.dev.objs.set(100, kitBytes(slots({ 2: kit("MINE", 3) })));
  const r = await restore(b.rq, m, ["gSongs"], () => {}, O); assert.deepEqual(r.kitsEmpty, ["PARABIEN"]);
});
await t("songs a 1.4.1 unit does not take: 99 and 100 stay out too", async () => {
  const b = unit({ s3: 4, kits: false }), r = await restore(b.rq, await take(full()), ["gSongs"], () => {}, { slots: 3 });
  assert.deepEqual([r.written, r.failed, r.untuned], [[], [], false]);
});
await t("move: 99 and 100 go too; with no user kits there, this unit's stay; what is replaced is known before", async () => {
  const a = full(), b = unit(); b.dev.objs.set(100, kitBytes(slots({ 0: kit("OWN", 3), 2: kit("909MIX", 1) })));
  let p = moveObjects(await take(a), b.dev.objs.get(40), {}); assert.deepEqual(await kitsReplaced(b.rq, p.m), ["K1 OWN"]);
  const r = await restore(b.rq, p.m, p.keys, () => {}, O); assert.deepEqual(r.failed, []); assert.deepEqual([plays(b.dev, 0), plays(b.dev, 1)], [plays(a.dev, 0), plays(a.dev, 1)]);
  const c = full(); p = moveObjects(await take(unit()), c.dev.objs.get(40), {}); assert.ok(!p.m.has(100)); assert.deepEqual(await kitsReplaced(c.rq, p.m), []);
});
await t("Store: read and nothing to send; an edit on the unit's kits and tunings leaves them alone", async () => {
  const a = full(), st = new Store(); await st.read(a.rq); assert.deepEqual(st.changed(), []);
  st.songs[1].bpm = 99; assert.deepEqual(await st.send(a.rq), [41]); assert.deepEqual(plays(a.dev, 1), { kit: 5, v: V2 }); assert.deepEqual(plays(a.dev, 0), { kit: "909MIX", v: V1 });
});
const setFile = async () => { const st = new Store(); await st.read(full().rq); return JSON.parse(JSON.stringify(st.toFile())); };
await t("a set file on a unit with kits of its own: they stay, the file's find a place, the tunings follow", async () => {
  const b = unit(), f = await setFile(), st = new Store();
  b.dev.objs.set(100, kitBytes(slots({ 2: kit("OWN", 3), 7: kit("TRAPPY", 5) })));
  drums(b.dev, 5, 9, 7, V2);
  await st.read(b.rq); st.fromFile(f); assert.equal(st.carried, null); assert.ok(st.changeCount() > 0);
  const ids = await st.send(b.rq); assert.ok(ids.indexOf(100) < ids.indexOf(41) && ids.indexOf(41) < ids.indexOf(99));
  assert.deepEqual([0, 1, 2].map((k) => plays(b.dev, k)), [{ kit: "909MIX", v: V1 }, { kit: 5, v: V2 }, { kit: "TRAPPY", v: null }]);
  assert.deepEqual([0, 2].map((k) => ref(b.dev, k).kit), [46, 53]); assert.equal(kitName(kitSlots(b.dev.objs.get(100))[2]), "OWN");
  assert.deepEqual(st.changed(), []); const again = new Store(); await again.read(b.rq); assert.deepEqual(again.changed(), []);
});
await t("a set file opened with no unit, then a unit connected (changes kept): the same", async () => {
  const st = new Store(), b = unit(); st.fromFile(await setFile()); assert.ok(st.kits.length);
  b.dev.objs.set(100, kitBytes(slots({ 2: kit("OWN", 3) })));
  await st.read(b.rq, () => {}, true); await st.send(b.rq);
  assert.deepEqual(plays(b.dev, 0), { kit: "909MIX", v: V1 }); assert.equal(kitName(kitSlots(b.dev.objs.get(100))[2]), "OWN");
});
await t("no free place: said, and nothing changes (opened on the unit, or the unit connected after)", async () => {
  const b = unit(), f = await setFile(); b.dev.objs.set(100, kitBytes(Array.from({ length: 16 }, (_, i) => kit("X" + i, i))));
  const st = new Store(); await st.read(b.rq); const was = st.objectBytes(41);
  assert.throws(() => st.fromFile(f), (e) => e.key === "kitsFull"); assert.deepEqual(st.objectBytes(41), was); assert.deepEqual(st.changed(), []);
  const lone = new Store(); lone.fromFile(f); await assert.rejects(lone.read(b.rq, () => {}, true), (e) => e.key === "kitsFull"); assert.equal(lone.source, "file");
});
await t("a set file on a 2.4: the kits they came from, said", async () => {
  const b = old24(), st = new Store(); await st.read(b.rq); st.fromFile(await setFile());
  assert.deepEqual(st.carried.down, ["CONVERSION", "PARABIEN"]); assert.deepEqual(st.carried.untuned, []);
  await st.send(b.rq); assert.equal(st.untuned, true); assert.equal(ref(b.dev, 0).kit, 6);
});
await t("a kit made on the unit while the file waited: kept, both there; the same place changed on both: asked", async () => {
  const b = unit(), st = new Store(); await st.read(b.rq); st.fromFile(await setFile());
  b.dev.objs.set(100, kitBytes(slots({ 9: kit("LATE", 2) }))); await st.send(b.rq);
  assert.deepEqual(kitSlots(b.dev.objs.get(100)).map((k) => k && kitName(k)).filter(Boolean), ["909MIX", "TRAPPY", "LATE"]);
  const c = unit(), s2 = new Store(); await s2.read(c.rq); s2.fromFile(await setFile());
  c.dev.objs.set(100, kitBytes(slots({ 2: kit("LATE", 2) }))); await assert.rejects(s2.send(c.rq), (e) => e.key === "changedOnDevice"); assert.equal(c.dev.writes, 0);
});
await t("27 songs, each its own tuning and rows in any order: every one keeps it", () => {
  const rows = new Array(32).fill(null), refs = Array.from({ length: 27 }, (_, k) => { const v = val((i) => i * k + k), r = (k * 7 + 3) % 32; rows[r] = { kit: k, v }; return { name: "" + k, kit: k, row: r + 1, sig: tuneSig(k, v), v }; });
  const c = carryDrums(refs, { kits: null, rows }, { kits: slots({}), rows: new Array(32).fill(null) });
  assert.ok(refs.every((f) => tuningOf(f, c.rows).join() === f.v.join())); assert.deepEqual(c.untuned, []);
});
// a tuning at rest (Product Owner, points 4 and 8): the bank tuned on one kit, stored later on another
const rest = (dev, k, bankKit, rowKit, r, v) => { drums(dev, k, rowKit, r, v); dev.objs.get(41)[k * SZ + SONG5.dkit] = bankKit; };
const back = (dev, k) => tuningAt(ref(dev, k), tuneRows(dev.objs.get(99)));
await t("at rest: the row's kit first, then the bank's; not played; a write of the settings keeps it", async () => {
  const rows = new Array(32).fill(null); rows[0] = { kit: 5, v: V1 };
  assert.deepEqual(tuningAt({ kit: 6, row: 1, sig: tuneSig(5, V1) }, rows), { kit: 5, v: V1, rest: true }); assert.equal(tuningOf({ kit: 6, row: 1, sig: tuneSig(5, V1) }, rows), null);
  assert.deepEqual(tuningAt({ kit: 6, row: 1, sig: tuneSig(6, V1) }, rows), { kit: 6, v: V1, rest: false }); assert.equal(tuningAt({ kit: 5, row: 1, sig: tuneSig(5, V2) }, rows), null);
  const b = unit(); rest(b.dev, 0, 6, 5, 0, V1); await bkWrite(b.rq, 10, new Uint8Array(40)); assert.deepEqual(back(b.dev, 0), { kit: 5, v: V1, rest: true });
});
await t("at rest, full backup: the same on a 2.5; onto a 2.4 no word of a tuning missing", async () => {
  const a = unit(), b = unit(), c = old24(); rest(a.dev, 0, 6, 5, 0, V1); const m = await take(a);
  let r = await restore(b.rq, m, G, () => {}, O); assert.deepEqual([r.failed, r.untuned], [[], false]); assert.deepEqual(back(b.dev, 0), { kit: 5, v: V1, rest: true });
  r = await restore(c.rq, m, G, () => {}, O); assert.deepEqual([r.failed, r.untuned], [[], false]); assert.deepEqual(ref(c.dev, 0), ref(a.dev, 0));
});
const restFile = async (...x) => { const a = unit(), st = new Store(); a.dev.objs.set(100, kitBytes(slots({ 2: kit("909MIX", 1) }))); rest(a.dev, 0, ...x); await st.read(a.rq); return JSON.parse(JSON.stringify(st.toFile())); };
await t("at rest, a set file: the row goes with its own kit and signature, unsaid; onto a 2.4 too", async () => {
  const f = await restFile(6, 5, 0, V1), b = unit(), st = new Store(); drums(b.dev, 5, 9, 0, V2);
  await st.read(b.rq); st.fromFile(f); assert.equal(st.carried, null); await st.send(b.rq);
  assert.equal(ref(b.dev, 0).kit, 6); assert.deepEqual(back(b.dev, 0), { kit: 5, v: V1, rest: true });
  assert.deepEqual(st.changed(), []); const again = new Store(); await again.read(b.rq); assert.deepEqual(again.changed(), []);
  const c = old24(), s2 = new Store(); await s2.read(c.rq); s2.fromFile(f); assert.deepEqual(s2.carried, { down: [], empty: [], untuned: [], left: ["909MIX"] }); await s2.send(c.rq); assert.equal(s2.untuned, false);
});
await t("at rest on a user kit: it changes place with the kit; with no such kit in the file, or no place for it, dropped unsaid", async () => {
  const f = await restFile(6, 48, 0, V1), b = unit(), st = new Store(); b.dev.objs.set(100, kitBytes(slots({ 2: kit("OWN", 3) })));
  await st.read(b.rq); st.fromFile(f); assert.equal(st.carried, null); await st.send(b.rq);
  assert.deepEqual(back(b.dev, 0), { kit: 46, v: V1, rest: true }); assert.equal(ref(b.dev, 0).sig, tuneSig(46, V1)); assert.equal(kitName(kitSlots(b.dev.objs.get(100))[0]), "909MIX");
  const rows = new Array(32).fill(null), one = () => [{ name: "A", kit: 6, row: 1, sig: tuneSig(48, V1) }], none = new Array(32).fill(null); rows[0] = { kit: 48, v: V1 };
  for (const [src, dst] of [[slots({}), slots({})], [slots({ 2: kit("909MIX", 1) }), Array.from({ length: 16 }, (_, i) => kit("X" + i, i))]]) {
    const refs = one(), c = carryDrums(refs, { kits: src, rows }, { kits: dst, rows: none }); assert.deepEqual(refs[0], { name: "A", kit: 6, row: 0, sig: 0 }); assert.deepEqual([c.untuned, c.empty, c.kits], [[], [], dst]);
  }
  // the banks' own kits first: the one free place is for song B's
  const refs = [...one(), { name: "B", kit: 49, row: 0, sig: 0 }], full = Array.from({ length: 16 }, (_, i) => (i === 9 ? null : kit("X" + i, i)));
  carryDrums(refs, { kits: slots({ 2: kit("909MIX", 1), 3: kit("B", 2) }), rows }, { kits: full, rows: none }); assert.deepEqual([refs[0].row, refs[1].kit], [0, 55]);
});
// the page's side (kitspage.js, through store.js)
await t("a kit's drums both ways: signs, limits, what the unit reads for a value out of range; the 16 kits listed", () => {
  let k = newKit(1); assert.equal(kitName(k), "909"); assert.deepEqual([...k.slice(0, 4), k.length], [0xA5, 1, 1, 0, 60]); assert.deepEqual(kitDrum(k, 15), { from: 1, tune: 0, decay: 0, level: 0 });
  k = kitWithDrum(k, 3, { from: 27, tune: -8, decay: -4, level: -12 }); assert.deepEqual([...k.slice(21, 24)], [27, 0x48, 244]); assert.deepEqual(kitDrum(k, 3), { from: 27, tune: -8, decay: -4, level: -12 });
  assert.deepEqual(kitDrum(kitWithDrum(k, 3, { tune: 9, decay: 7, level: 99 }), 3), { from: 27, tune: 7, decay: 3, level: 6 }); assert.equal(kitDrum(kitWithDrum(k, 3, { tune: 2, decay: -1 }), 3).tune, 2); assert.equal(kitWithDrum(k, 3, { tune: 2, decay: -1 })[22], 0x72);
  const b = Uint8Array.from(k); b[12] = 40; b[14] = 7; assert.deepEqual(kitDrum(b, 0), { from: 1, tune: 0, decay: 0, level: 0 }); assert.equal(kitName(kitWithName(k, "MY KIT 12")), "MY KIT 1");
  assert.equal(KIT_NAMES.length, 32); assert.deepEqual(KIT_NAMES.filter((_, i) => kitShown(i)), "808 909 606 80S VINTAGE TRAP BOOMBAP LO-FI HOUSE TECHNO DISCO JUNGLE LATIN CHIP ARCADE GLITCH INDUSTR JAZZ".split(" "));
});
const eq2 = (a, b) => a.length === b.length && a.every((x, i) => x === b[i]);
// a unit with two kits; song 1 on K3 (tuned), 2 on a factory kit, 3 on K5, 4 at rest on K3
const four = () => { const a = full(); drums(a.dev, 4, 48, 11, V2); a.dev.objs.get(41)[4 * SZ + SONG5.dkit] = 6; return a; };
const on = (dev) => { const k = kitSlots(dev.objs.get(100)); for (let i = 0; i < 14; i++) { const f = ref(dev, i), d = dev.objs.get(41); if (d[i * SZ] === LNP.USED && f.kit >= 46) assert.ok(k[f.kit - 46], `song ${i} on an empty K${f.kit - 45}`); } };
await t("a kit emptied: its songs go to the kit it came from with their tuning, one at rest too; the kit leaves the unit last", async () => {
  const a = four(), st = new Store(); await st.read(a.rq); assert.deepEqual(st.kitUsers(2).map((x) => [x.song.slot, x.tuned]), [[0, true]]);
  st.emptyKit(2); st.setKit(st.kitFree(), newKit(3)); assert.deepEqual(st.kitsChanged(), [0, 2]);
  a.dev.order.length = 0; assert.ok((await st.send(a.rq)).includes(100));
  const w = a.dev.order.filter((id) => id !== 40); assert.deepEqual(w, [100, 41, 99, 100]);
  assert.deepEqual(plays(a.dev, 0), { kit: 6, v: V1 }); assert.deepEqual(back(a.dev, 4), { kit: 6, v: V2, rest: false }); assert.equal(plays(a.dev, 2).kit, "TRAPPY");
  assert.deepEqual(kitSlots(a.dev.objs.get(100)).map((k) => k && kitName(k)).slice(0, 5), ["80S", null, null, null, "TRAPPY"]); assert.deepEqual(st.changed(), []);
  const again = new Store(); await again.read(a.rq); assert.deepEqual(again.changed(), []);
});
await t("the same cut after every object: no song on an empty place, and sent again it ends right (criterion 29)", async () => {
  for (let n = 1; n <= 4; n++) {
    const a = four(), st = new Store(); await st.read(a.rq); st.emptyKit(2); st.emptyKit(4); st.setKit(st.kitFree(), newKit(3)); const from = a.dev.writes;
    const cut = async (r, o) => { if (a.dev.writes - from >= n) throw new Error("cut"); return a.rq(r, o); };
    let e = null; try { await st.send(cut); } catch (x) { e = x; } on(a.dev);
    if (n < 4) { assert.ok(e && e.left.includes(100), "cut " + n); await st.send(a.rq); }
    on(a.dev); assert.deepEqual([plays(a.dev, 0), plays(a.dev, 2).kit], [{ kit: 6, v: V1 }, 10], "cut " + n); assert.deepEqual(kitSlots(a.dev.objs.get(100)).flatMap((k, i) => (k ? [i] : [])), [0]); assert.deepEqual(st.changed(), []);
  }
});
await t("a place emptied and not sent is not offered; one a song points to is offered last; 16 full: none", async () => {
  const a = full(), st = new Store(); a.dev.objs.get(41)[5 * SZ + SONG5.dkit] = 46; await st.read(a.rq);
  assert.equal(st.kitFree(), 1); st.emptyKit(2); assert.equal(st.kitFree(), 1);
  for (let i = 0; i < 13; i++) st.setKit(st.kitFree(), newKit(i)); assert.equal(st.kitFree(), 0); st.setKit(0, newKit(0)); assert.equal(st.kitFree(), -1);
});
await t("undo: a kit back as the unit has it, with its songs; a step back leaves a song changed since on another page", async () => {
  const a = four(), st = new Store(); await st.read(a.rq);
  st.emptyKit(2); st.kitAsBase(2); assert.deepEqual(st.changed(), []);
  st.setKit(2, kitWithName(kitSlots(st.kits)[2], "X")); st.kitAsBase(2); assert.deepEqual(st.changed(), []);
  const b = st.drumState(); st.emptyKit(2); const c = st.drumState(); st.drumRestore(b, c); assert.deepEqual(st.changed(), []);
  st.emptyKit(4); const d = st.drumState(); st.songs[2].v5.dkit = 9; st.drumRestore(b, d); assert.equal(st.songs[2].v5.dkit, 9); assert.deepEqual(st.kitsChanged(), []);
});
await t("the same unit connected again with changes kept: the kits edited and emptied stay so", async () => {
  const a = four(), st = new Store(); await st.read(a.rq); st.setKit(4, kitWithName(kitSlots(st.kits)[4], "LOUD")); st.emptyKit(2);
  await st.read(a.rq, () => {}, true); assert.deepEqual(st.kitsChanged(), [2, 4]); await st.send(a.rq); assert.deepEqual(plays(a.dev, 0), { kit: 6, v: V1 }); assert.equal(plays(a.dev, 2).kit, "LOUD");
});
await t("what Send would write, without writing; changed on the unit: the same question", async () => {
  const a = full(), st = new Store(); await st.read(a.rq); st.emptyKit(4); const w = a.dev.writes;
  assert.deepEqual((await st.send(a.rq, () => {}, false, true)).filter((id) => id !== 99), [100, 41]); assert.equal(a.dev.writes, w); assert.deepEqual(st.songsChanged().map((s) => s.slot), [2]);
  a.dev.objs.get(41)[8] ^= 1; await assert.rejects(st.send(a.rq, () => {}, false, true), (e) => e.key === "changedOnDevice"); assert.equal(a.dev.writes, w);
});
await t("99 and 100 short, long or with other letters: refused, nothing changes", async () => {
  const a = full(), w = a.dev.writes;
  for (const [id, d] of [[99, new Uint8Array(484)], [99, a.dev.objs.get(99).slice(1)], [100, new Uint8Array(967)], [100, new Uint8Array(968)]]) await assert.rejects(bkWrite(a.rq, id, d));
  assert.equal(a.dev.writes, w);
});
// what the unit saved since the read (QA Web QW-25-1..5)
const names = (d) => kitSlots(d).flatMap((k, i) => (k ? [`K${i + 1} ${kitName(k)}`] : [])).join(" ");
const asked = async (st, r) => { let e = null; try { await st.send(r, () => {}, false, true); } catch (x) { e = x; } assert.ok(e && e.key === "changedOnDevice", "asked"); return e; };
await t("QW-25-1: a bank saved on the unit on a kit emptied here: asked, by name; sent, it is back on the factory kit with its tuning", async () => {
  for (const tuned of [null, V2]) {
    const a = full(), st = new Store(); a.dev.objs.get(41)[2 * SZ + SONG5.dkit] = 5; await st.read(a.rq); st.emptyKit(4); assert.deepEqual(st.changed(), [100]);
    drums(a.dev, 2, 50, 20, tuned); const w = a.dev.writes, kits = st.kits, songs = st.songs;
    const e = await asked(st, a.rq); assert.deepEqual(e.fell.map((f) => [f.slot, f.place, f.origin]), [[2, 4, 5]]); assert.equal(a.dev.writes, w); assert.ok(st.kits === kits && st.songs === songs); assert.deepEqual(st.changed(), [100]);
    await st.send(a.rq, () => {}, true); on(a.dev); assert.deepEqual(plays(a.dev, 2), { kit: 10, v: tuned }); assert.deepEqual(plays(a.dev, 0), { kit: "909MIX", v: V1 }); assert.deepEqual(plays(a.dev, 1), { kit: 5, v: V2 }); assert.equal(names(a.dev.objs.get(100)), "K3 909MIX"); assert.deepEqual(st.changed(), []);
    const again = new Store(); await again.read(a.rq); assert.equal(again.songs[2].v5.dkit, 10);
  }
});
await t("the same with the bank's tuning on a row that a song here names now: both keep theirs", async () => {
  const a = full(), st = new Store(); drums(a.dev, 2, 5); drums(a.dev, 14, 5); await st.read(a.rq); st.emptyKit(4);
  const d = a.dev.objs.get(42); assert.equal(d[0], LNP.USED);
  st.songs[0].name = "HERE"; d[SONG5.dkit] = 50; d[199] = 8; const rows = tuneRows(a.dev.objs.get(99)); rows[7] = { kit: 50, v: V2 }; d[200] = tuneSig(50, V2); a.dev.objs.set(99, tuneBytes(rows));   // (the unit's row 8, the one of song 1 as read)
  await asked(st, a.rq); await st.send(a.rq, () => {}, true); on(a.dev);
  const f = { kit: d[SONG5.dkit], row: a.dev.objs.get(42)[199], sig: a.dev.objs.get(42)[200] }; assert.equal(a.dev.objs.get(42)[SONG5.dkit], 10); assert.deepEqual(tuningOf({ ...f, kit: 10 }, tuneRows(a.dev.objs.get(99))), V2); assert.deepEqual(plays(a.dev, 0), { kit: "909MIX", v: V1 });
});
await t("QW-25-2: a kit emptied on the unit: its songs here follow; a bank renamed here is asked about, and never written on the empty place", async () => {
  for (const alsoKit of [false, true]) {
    const a = full(), st = new Store(); await st.read(a.rq);
    const k = kitSlots(a.dev.objs.get(100)); k[2] = null; a.dev.objs.set(100, kitBytes(k)); drums(a.dev, 0, 6, 7, V1);
    if (alsoKit) st.setKit(4, kitWithName(kitSlots(st.kits)[4], "HERE"));
    st.songs[0].name = "ZZZ"; const e = await asked(st, a.rq); assert.deepEqual(e.fell.map((f) => [f.slot, f.place, f.origin]), [[0, 2, 1]]);
    await st.send(a.rq, () => {}, true); on(a.dev); assert.deepEqual(plays(a.dev, 0), { kit: 6, v: V1 }); assert.equal(names(a.dev.objs.get(100)), alsoKit ? "K5 HERE" : "K5 TRAPPY"); assert.deepEqual(st.changed(), []);
  }
  // nothing of it changed here: not asked, its songs follow
  const a = full(), st = new Store(); await st.read(a.rq); const k = kitSlots(a.dev.objs.get(100)); k[2] = null; a.dev.objs.set(100, kitBytes(k)); drums(a.dev, 0, 6, 7, V1);
  st.setKit(4, kitWithName(kitSlots(st.kits)[4], "HERE")); await st.send(a.rq); on(a.dev); assert.equal(st.songs[0].v5.dkit, 6); assert.deepEqual(plays(a.dev, 0), { kit: 6, v: V1 }); assert.deepEqual(st.changed(), []);
  // a bank put here on the kit the unit emptied: asked
  const b = full(), s2 = new Store(); await s2.read(b.rq); b.dev.objs.set(100, kitBytes(slots({ 2: kit("909MIX", 1) }))); drums(b.dev, 2, 10); s2.songs[1].v5.dkit = 50; await asked(s2, b.rq); await s2.send(b.rq, () => {}, true); on(b.dev); assert.equal(plays(b.dev, 1).kit, 10);
});
await t("the same kit changed on both, sent anyway: the unit's other kits stay", async () => {
  const a = full(), st = new Store(); await st.read(a.rq); st.setKit(2, kitWithName(kitSlots(st.kits)[2], "HERE"));
  a.dev.objs.set(100, kitBytes(slots({ 2: kit("THERE", 1), 4: kit("TRAPPY", 5), 9: kit("NEW", 3) }))); await asked(st, a.rq); await st.send(a.rq, () => {}, true); assert.equal(names(a.dev.objs.get(100)), "K3 HERE K5 TRAPPY K10 NEW");
});
await t("QW-25-3: a set file's kits that no bank uses come too; with no place, or on a 2.4, named", async () => {
  const a = full(), sa = new Store(); await sa.read(a.rq); sa.setKit(9, kit("LONELY", 3)); const f = JSON.parse(JSON.stringify(sa.toFile()));
  const b = unit(), st = new Store(); await st.read(b.rq); st.fromFile(f); assert.equal(names(st.kits), "K3 909MIX K5 TRAPPY K10 LONELY"); assert.equal(st.carried, null);
  const c = old24(), s3 = new Store(); await s3.read(c.rq); s3.fromFile(f); assert.deepEqual(s3.carried.left, ["LONELY"]);
  const d = unit(); d.dev.objs.set(100, kitBytes(slots(Object.fromEntries(Array.from({ length: 14 }, (_, i) => [i, kit("U" + i, i)]))))); const s4 = new Store(); await s4.read(d.rq); s4.fromFile(f); assert.deepEqual(s4.carried.left, ["LONELY"]); assert.equal(kitSlots(s4.kits).filter(Boolean).length, 16);
  const s5 = new Store(); s5.fromFile(f); await s5.read(unit().rq, () => {}, true); assert.equal(names(s5.kits), "K3 909MIX K5 TRAPPY K10 LONELY");
});
await t("QW-25-4: cut with the kits written and not answered, connected again with the changes kept: what was emptied stays so", async () => {
  const a = four(), st = new Store(); await st.read(a.rq); st.setKit(st.kitFree(), newKit(3)); st.emptyKit(2);
  const lost = async (r, o) => { const x = await a.rq(r, o); if (r[0] === 36 && r[1][0] === 2) throw new Error("cut"); return x; };
  await assert.rejects(st.send(lost)); assert.ok(!eq2(a.dev.objs.get(100), st.base.get(100)));
  await st.read(a.rq, () => {}, true); assert.deepEqual(st.kitsChanged(), [2]); assert.equal(st.carried, null); await st.send(a.rq); on(a.dev); assert.equal(names(a.dev.objs.get(100)), "K1 80S K5 TRAPPY"); assert.deepEqual(plays(a.dev, 0), { kit: 6, v: V1 });
});
await t("the same with another kit saved on the unit meanwhile: every change stays in its place", async () => {
  const a = four(), st = new Store(); await st.read(a.rq); st.setKit(0, kit("NEW", 3)); st.setKit(4, kitWithName(kitSlots(st.kits)[4], "EDIT")); st.emptyKit(2);
  const k = kitSlots(a.dev.objs.get(100)); k[7] = kit("UNIT", 2); a.dev.objs.set(100, kitBytes(k)); await st.read(a.rq, () => {}, true);
  assert.equal(names(st.kits), "K1 NEW K5 EDIT K8 UNIT"); assert.equal(st.carried, null); await st.send(a.rq); on(a.dev); assert.equal(names(a.dev.objs.get(100)), "K1 NEW K5 EDIT K8 UNIT"); assert.equal(plays(a.dev, 2).kit, "EDIT"); assert.deepEqual(plays(a.dev, 0), { kit: 6, v: V1 });
  // the same place taken on both: both kept, the bank here follows its own
  const b = four(), s2 = new Store(); await s2.read(b.rq); s2.setKit(4, kitWithName(kitSlots(s2.kits)[4], "EDIT")); const q = kitSlots(b.dev.objs.get(100)); q[4] = kit("THERE", 9); b.dev.objs.set(100, kitBytes(q)); await s2.read(b.rq, () => {}, true);
  assert.equal(names(s2.kits), "K1 EDIT K3 909MIX K5 THERE"); assert.equal(s2.songs[2].v5.dkit, 46);
  // emptied here, changed there: the unit's stays, said (QW-25-8)
  const e = four(), s4 = new Store(); await s4.read(e.rq); s4.emptyKit(4); const z = kitSlots(e.dev.objs.get(100)); z[4] = kit("THERE", 9); e.dev.objs.set(100, kitBytes(z)); await s4.read(e.rq, () => {}, true);
  assert.deepEqual(s4.carried.stays, ["K5 THERE"]); assert.equal(names(s4.kits), "K3 909MIX K5 THERE");
  // another unit: a new kit nobody uses goes too
  const c = unit(), s3 = new Store(); await s3.read(four().rq); s3.setKit(0, kit("NEW", 3)); await s3.read(c.rq, () => {}, true); assert.match(names(s3.kits), /K1 NEW/);
});
console.log(`kits25: ${n} tests OK`);
