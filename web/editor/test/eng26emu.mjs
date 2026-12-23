// SPDX-License-Identifier: GPL-3.0-only
// The engines of 2.6 and their own values (ids 72..95) against the firmware itself (the emulator's wasm): what the editor opens, changes,
// saves in USER, puts in a file and in a backup, read back.   node eng26emu.mjs 2.6.wasm 2.5.wasm
import assert from "node:assert/strict";
import { readInfo, bkWrite, bkList, bkRead } from "../js/proto.js";
import { makeUnits } from "./emu-unit.mjs";
import { SoundEditor } from "../js/sound.js";
import { capture, objectsOf, restore } from "../js/backup.js";
import * as S from "../js/soundfile.js";
import { kindOfPreset } from "../js/kinds.js";
if (!process.argv[3]) { console.error("eng26emu: livenperf.wasm of 2.6 and of 2.5 are needed"); process.exit(2); }
const u26 = await makeUnits(process.argv[2]), u25 = await makeUnits(process.argv[3]);
let n = 0; const t = async (name, f) => { await f(); n++; console.log("ok -", name); };
// (wait: a request the unit takes for its own echo gets no answer; here the answers come at once)
const start = async (mk) => { const u = await mk(), info = await readInfo(u.rq); u.wait = 60; return { u, info, se: new SoundEditor(u.rq, info) }; };
const users = async (u, info) => { const items = await bkList(u.rq), lay = S.userLayout(items, true), it = items.find((x) => x.id === 52), raw = it && it.len ? await bkRead(u.rq, it) : new Uint8Array(0);
  return { lay, raw, recs: S.recsFor(info, S.decodeUpBank3(raw)) }; };
// the values a USER brings: not the track's (key, pattern, MUTE...) nor its LEVEL and PAN
const own = (p) => S.cutP(p, 72).filter((_, i) => ![0, 25, 26, 27, 29, 30, 31, 32, 39, 40, 49, 50, 51, 52].includes(i));
const presetOf = async (x, e, k) => { const d = { kind: 1, engine: e, preset: k, np: 72, name: `E${e} P${k}`, p: new Array(72).fill(0) }; await x.se.preset(d, e, k); return d; };
const at = (info, name) => S.engineAt(info, name);
const NEW = ["J-MINI", "J-PRO", "J-106", "J-CZ1", "J-C80", "J-DX7", "J-8", "J-OBX", "J-B3", "J-FISA"];

await t("the engines by their names, in the order offered, INIT at the end of each list, J-B3 without the combos", async () => {
  const { info, se } = await start(u26), l = S.engineChoices(info).map((x) => x[1]);
  assert.ok(S.is26u(info)); assert.deepEqual(l.slice(0, 10), ["J-MINI", "J-PRO", "J-OBX", "J-8", "J-106", "J-C80", "J-B3", "J-FISA", "J-DX7", "J-CZ1"]); assert.ok(!l.includes("-")); assert.equal(new Set(l).size, l.length);
  for (const [e, nm] of S.engineChoices(info)) { const c = S.presetChoices(info, e, (await se.presetNames(e)).list), k = c.findIndex((x) => /^INIT\b/.test(x[1])); assert.ok(c.length > 1, nm); assert.ok(k < 0 || k === c.length - 1, nm + " INIT"); }
});
await t("2.5's sounds the unit keeps and does not list: not offered, but there and shown by name on a sound that is on one", async () => {
  const { info, se } = await start(u26); let all = 0;
  for (const [e, nm] of S.engineChoices(info)) {
    const l = (await se.presetNames(e)).list, c = S.presetChoices(info, e, l), out = l.map((_, i) => i).filter((i) => !c.some((x) => x[0] === i)), want = { "J-MINI": [2, 6], "J-106": [2, 6, 8, 11], "J-C80": [4, 7], "J-B3": [9, 10, 11, 12, 13, 14, 15] }[nm] || [];
    assert.deepEqual(out, want, nm); all += c.length; for (const [, n] of c) assert.ok(kindOfPreset(e, n), nm + " " + n);
    for (const i of want) { const k = S.presetChoices(info, e, l, i); assert.equal(k.length, c.length + 1); assert.ok(l[i] && k.some((x) => x[0] === i && x[1] === l[i])); assert.ok(kindOfPreset(e, l[i]), l[i]); }
  }
  console.log("     offered:", all);
});
await t("what each engine makes of the common values, as the unit says it: none, DCW, VCO, the voice's own in the middle", async () => {
  const x = await start(u26); await x.se.borrow(0);
  const say = async (nm, ids) => { const e = at(x.info, nm); await presetOf(x, e, 0); const d = await x.se.describe(e, ids, true); return ids.map((i) => (d[i].none ? "-" : d[i].label + (d[i].mid || ""))); };
  assert.deepEqual(await say("J-DX7", [1, 2, 3, 4, 5, 7, 15, 59]), ["ATK", "DEC64", "SUS64", "REL64", "-", "-", "VIB", "-"]);
  assert.deepEqual(await say("J-8", [5, 6, 7, 15]), ["-", "PIT", "-", "VCO"]); assert.deepEqual(await say("J-OBX", [5, 7, 15]), ["-", "-", "SHP"]);
  assert.deepEqual(await say("J-CZ1", [5, 7, 14, 15]), ["DCW", "-", "DCW", "-"]); assert.deepEqual(await say("J-B3", [5, 7, 14, 15]), ["-", "-", "-", "-"]); assert.deepEqual(await say("J-MINI", [5, 7, 14, 15]), ["FLT", "SHP", "FLT", "SHP"]);
  await x.se.close();
});
await t("J-DX7: each operator off and on, one by one and fast (QW-26-11)", async () => {
  const x = await start(u26); await x.se.borrow(0); const d = await presetOf(x, at(x.info, "J-DX7"), 1);
  for (let k = 0; k < 6; k++) for (const v of [1 << k, 0]) { x.u.run(300); await x.se.set(d, 84, v); x.u.run(300); assert.equal((await x.se.dump(0)).p[84], v, `OP${k + 1} ${v}`); }
  let v = 0; for (let k = 0; k < 6; k++) { v |= 1 << k; await x.se.set(d, 84, v); } x.u.run(500); assert.equal((await x.se.dump(0)).p[84], 63);
  await x.se.close();
});
await t("a track's 96 values as a sound's 72 and its own (QW-26-13); 2.5's combos asked for as J-B3's are J-FISA's (QW-26-14)", async () => {
  const x = await start(u26); await x.se.borrow(0);
  for (const [e, k, e2, k2] of [[12, 0, 12, 0], [0, 13, 0, 13], ...Array.from({ length: 7 }, (_, i) => [7, 9 + i, 29, i])]) {
    x.u.run(300); await x.se.ask(8, [e, k, x.se.seq()]); const d = await x.se.dump(0); assert.deepEqual([d.engine, d.preset], [e2, k2]);
    assert.deepEqual(S.mapByCount(d.p, 96, 72), d.p); assert.deepEqual(S.mapByCount(d.p, 72, 72), d.p);
  }
  await x.se.close();
});
await t("each new engine: every preset opened, saved in USER, read back the same, and after a reboot", async () => {
  const x = await start(u26); await x.se.borrow(0);
  const src = [];
  for (const nm of NEW) { const e = at(x.info, nm), c = S.presetChoices(x.info, e, (await x.se.presetNames(e)).list); for (const [k] of [c[0], c[1], c[c.length - 1]]) src.push(await presetOf(x, e, k)); }
  await x.se.close();
  await bkWrite(x.u.rq, 52, S.encodeUpBank3(src.map((d) => ({ ...d, kind: 3 }))));
  for (const v of [x.u, await x.u.reboot()]) {
    const { recs } = await users(v, x.info), se = new SoundEditor(v.rq, x.info);
    for (const [k, d] of src.entries()) { const w = `${x.info.engines[d.engine]} ${d.preset}`; assert.ok(recs[k] && !recs[k].newer, w); assert.equal(recs[k].engine, d.engine, w); assert.deepEqual(own(recs[k].p), own(d.p).slice(0, own(recs[k].p).length), w); }
    await se.borrow(0);                                              // (heard: the track has those values)
    for (const [k, d] of src.entries()) { const r = { ...structuredClone(recs[k]), kind: 1, preset: 0 }; await se.load(r); assert.equal(r.engine, d.engine); assert.deepEqual(own(r.p), own(d.p), `${x.info.engines[d.engine]} ${d.preset} on the track`); }
    await se.close();
  }
});
await t("an own value changed: that one only", async () => {
  const x = await start(u26); await x.se.borrow(0);
  for (const nm of ["J-MINI", "J-PRO", "J-106", "J-C80", "J-8", "J-OBX"]) {
    const e = at(x.info, nm), d = await presetOf(x, e, 0), ds = await x.se.describe(e, Array.from({ length: 24 }, (_, i) => 72 + i), true), ids = Object.keys(ds).map(Number).filter((i) => ds[i] && ds[i].max > ds[i].min);
    for (const id of ids) { const b = (await x.se.dump(0)).p, v = b[id] === ds[id].max ? ds[id].min : ds[id].max; await x.se.set(d, id, v); const p = (await x.se.dump(0)).p; assert.equal(p[id], v, `${nm} ${id}`); assert.deepEqual(p.map((y, i) => (y !== b[i] ? i : -1)).filter((i) => i >= 0), [id], `${nm} ${id}`); }
  }
  await x.se.close();
});
await t("closing a sound gives the track back as it was, own values too", async () => {
  const x = await start(u26); await x.se.select(0); await x.se.ask(8, [at(x.info, "J-8"), 3, x.se.seq()]); await x.se.select(1);
  const a = await x.se.dump(0); await x.se.borrow(0); const d = await presetOf(x, at(x.info, "J-DX7"), 2); await x.se.set(d, 84, 5); await x.se.close();
  const b = await x.se.dump(0); assert.deepEqual([b.engine, b.p], [a.engine, a.p]); assert.equal((await x.se.ask(27, []))[0], 1);
});
await t("USER of 2.5 on a 2.6: read, opened as the unit converts it, untouched ones byte for byte", async () => {
  const o = await start(u25), x = await start(u26); await o.se.borrow(0);
  const src = []; for (const nm of ["LADDER", "POLYMOD", "DCO", "PHASE", "BLADE", "FM6", "WHEEL", "ANALOG"]) for (const k of [0, 3]) src.push(await presetOf(o, at(o.info, nm), k));
  for (const d of [...src]) if (o.info.engines[d.engine] === "WHEEL") src.push({ ...d, p: d.p.map((v, i) => (i === 64 ? 18 : v)) });
  await o.se.close(); const bank = S.encodeUpBank3(src.map((d) => ({ ...d, kind: 2 })));
  await bkWrite(x.u.rq, 52, bank);
  const { raw, recs, lay } = await users(x.u, x.info); assert.deepEqual([...raw], [...bank]); assert.equal(x.info.engines[recs[src.length - 1].engine], "J-FISA");
  await x.se.borrow(0);
  for (const [k, r0] of recs.entries()) if (r0) {
    const r = { ...structuredClone(r0), kind: 1, preset: 0 }; await x.se.load(r); assert.equal(r.engine, r0.engine);
    if (["J-MINI", "J-CZ1", "J-C80", "J-DX7"].includes(x.info.engines[r.engine])) assert.ok(S.hasOwn(r.p));
    const out = S.encodeUserBank(lay, recs.map((q, i) => (i === k ? { ...r, kind: 2, name: "SAVED" } : undefined)), raw); await bkWrite(x.u.rq, 52, out);
    const re = await users(x.u, x.info); assert.deepEqual([...re.raw], [...out]); assert.deepEqual(own(re.recs[k].p), own(r.p).slice(0, own(re.recs[k].p).length), src[k].name);
  }
  await x.se.close();
});
await t(".lnpsound: 2.6 to 2.6 the same; to 2.5 a sound it plays, said; and from 2.5 to 2.6 its engine's", async () => {
  const x = await start(u26), o = await start(u25); await x.se.borrow(0); await o.se.borrow(0);
  for (const nm of [...NEW, "ANALOG"]) {
    const d = await presetOf(x, at(x.info, nm), 1), f = JSON.parse(JSON.stringify(S.soundFile([d], x.info)));
    const a = S.readSoundFile(f, x.info).sounds[0]; assert.equal(a.engine, d.engine); assert.deepEqual(own(a.p), own(d.p), nm);
    const b = S.readSoundFile(f, o.info), r = b.sounds[0];
    if (nm === "J-8" || nm === "J-OBX") { assert.equal(r, undefined); assert.equal(b.warnings[0][0], "soundNoEngine"); continue; }
    assert.ok(r, nm); assert.equal(S.oldName(nm), o.info.engines[r.engine]); assert.equal(r.p.length, 72); assert.equal(b.warnings.some((w) => w[0] === "soundNewerEngine"), S.hasOwn(d.p) && Array.isArray(f.sounds[0].x), nm);
    const h = { ...r, kind: 1, preset: 0 }, want = r.p.slice(); await o.se.load(h);
    const ds = await o.se.describe(h.engine, [64, 65, 66, 67, 68, 69, 70, 71], true); for (const i in ds) if (ds[i] && ds[i].max > ds[i].min) assert.ok(want[i] >= ds[i].min && want[i] <= ds[i].max, `${nm} ${ds[i].label} ${want[i]} on 2.5`);
  }
  for (const nm of ["LADDER", "POLYMOD", "DCO", "PHASE", "BLADE", "FM6", "WHEEL"]) {
    const d = await presetOf(o, at(o.info, nm), 1), r = S.readSoundFile(JSON.parse(JSON.stringify(S.soundFile([d], o.info))), x.info); assert.deepEqual(r.warnings, []);
    const h = { ...r.sounds[0], kind: 1, preset: 0 }; await x.se.load(h); assert.equal(S.oldName(x.info.engines[h.engine]), nm);
  }
  await x.se.close(); await o.se.close();
});
await t("a full backup of 2.6: back on 2.6 the same bank; on 2.5 the ones it has, the others named", async () => {
  const x = await start(u26); await x.se.borrow(0); const src = [];
  for (const nm of ["ANALOG", "J-MINI", "J-8", "J-FISA", "J-DX7"]) src.push(await presetOf(x, at(x.info, nm), 1)); await x.se.close();
  await bkWrite(x.u.rq, 52, S.encodeUpBank3(src.map((d) => ({ ...d, kind: 1 })))); const m = objectsOf(await capture(x.u.rq, x.info));
  const y = await start(u26); const r = await restore(y.u.rq, m, ["gSounds"]); assert.deepEqual([...await y.u.get(52)], [...m.get(52)]); assert.deepEqual(r.failed || [], []);
  const o = await start(u25), q = await restore(o.u.rq, m, ["gSounds"]), b = S.decodeUpBank3(await (await o.u.reboot()).get(52)); console.log("     left out:", JSON.stringify(q.usersNewer));
  assert.deepEqual(b.slice(0, 5).map((z) => z && z.name), ["E0 P1", null, null, "E29 P1", null]); assert.equal(q.usersNewer.length, 3);
});
await t("a SAMPLE whose set is not installed: the unit's stand-in never gets into it, and its values keep their names (QW-26-1)", async () => {
  const x = await start(u26), e = at(x.info, "SAMPLE"); x.u.wait = 0;
  const p = new Array(72).fill(0); [p[2], p[3], p[4], p[37], p[64], p[65]] = [70, 90, 40, 1, 1, 64];
  const d = { kind: 1, engine: e, preset: 0, np: 72, name: "S", p }, was = p.slice();
  await x.se.open(d, 0); x.u.run(400);
  assert.notEqual((await x.se.dump(0)).engine, e, "the unit plays another here");
  const q = await x.se.describe(e, [64, 65, 66, 67, 68, 69, 70, 71]); assert.equal(q[64].label, "SET"); assert.ok(q[64].names.length > 4); { const c = await x.se.describe(e, [2, 5, 15, 59]); assert.deepEqual([2, 5, 15, 59].map((i) => [c[i].label, !!c[i].mid, !!c[i].none]), [["DEC", false, false], ["FLT", false, false], ["SHP", false, false], ["ESYNC", false, false]]); }
  await x.se.set(d, 1, 6); x.u.run(400); assert.equal(d.engine, e);
  assert.deepEqual(d.p.slice(0, 72).map((v, i) => (v === was[i] ? null : i)).filter((v) => v != null), [1]);
  await x.se.set(d, 64, 2); assert.equal(d.p[64], 2); await x.se.set(d, 64, q[64].max); x.u.run(400);
  assert.equal((await x.se.dump(0)).engine, e, "a set the unit has: SAMPLE again"); await x.se.close();
});
await t("the same value again after Undo, or after the engine moved it, is written (QW-26-2); a lost answer is asked again (QW-26-3)", async () => {
  const x = await start(u26); await x.se.borrow(0);   // (run 300: what comes twice within 250 ms is an echo to the unit)
  const d = await presetOf(x, at(x.info, "J-MINI"), 0), snap = structuredClone(d), w = (d.p[65] + 5) % 20;
  await x.se.set(d, 65, w); await x.se.load(Object.assign(d, structuredClone(snap))); x.u.run(300); await x.se.set(d, 65, w);
  assert.equal(d.p[65], w); assert.equal((await x.se.dump(0)).p[65], w);
  const f = await presetOf(x, at(x.info, "J-DX7"), 0); await x.se.set(f, 64, 9); await x.se.set(f, 71, 3); x.u.run(300); await x.se.set(f, 64, 9); assert.equal((await x.se.dump(0)).p[64], 9);
  const rq = x.se.rq; let lost = 1; x.se.rq = (r, o) => (r[0] === 101 && lost-- > 0 ? Promise.reject(new Error("no answer")) : rq(r, o));
  await assert.rejects(x.se.load(d)); await x.se.load(d); assert.deepEqual((await x.se.dump(0)).p.slice(64, 72), d.p.slice(64, 72)); await x.se.close();
});
console.log(`eng26emu: OK (${n})`);
