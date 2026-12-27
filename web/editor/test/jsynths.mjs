// SPDX-License-Identifier: GPL-3.0-only
// A sound of each J synth imported from a file and saved to USER, then read back: every value in the place the 2.7 firmware reads it from
// (upreset.c UP_XAT and each engine's XAT).   node test/jsynths.mjs
import assert from "node:assert/strict";
import * as F from "../js/soundfile.js";
import { XPK } from "../js/xpack.js";
const NAMES = { 2: "J-CZ1", 7: "J-B3", 9: "J-DX7", 12: "J-MINI", 13: "J-PRO", 14: "J-106", 25: "J-C80", 27: "J-8", 28: "J-OBX", 29: "J-FISA" };
const info = { nengines: 32, pcount: 72, engines: Array.from({ length: 32 }, (_, i) => (i === 3 ? "-" : NAMES[i] || "E" + i)) };
const UP_XAT = [25, 26, 27, 29, 30, 31, 32, 49, 50, 51, 52, 40], to = (a, z) => [...UP_XAT, ...a, ...new Array(12 - a.length).fill(z)];
const FW = { 9: to([30, 31, 32, 49, 50, 51, 52, 40], 58), 12: UP_XAT, 14: UP_XAT, 25: to([58, 39], 0), 27: UP_XAT, 28: to([58], 39) };
for (const [id, name] of Object.entries(NAMES)) {
  const e = +id, p = new Array(F.OWN.ID0 + F.OWN.N).fill(0), x = (k) => p[F.OWN.ID0 + k];
  for (let i = 0; i < 8; i++) p[F.OWN.ID0 - 8 + i] = i + 1;
  if (XPK[name] && (e === 2 || e === 13)) XPK[name].forEach(([k, , min, max], i) => { p[F.OWN.ID0 + k] = min + ((i * 7 + 3) % (max - min + 1)); });
  else if (FW[e]) FW[e].forEach((_, i) => { p[F.OWN.ID0 + i] = e === 28 && i === 12 ? 16 + 5 : e === 28 && i > 12 ? 0 : i + 1; });
  const file = F.soundFile([{ name, kind: 1, engine: e, np: 72, p }], info), { sounds, warnings } = F.readSoundFile(file, info);
  assert.deepEqual(warnings, [], name);
  const bank = F.encodeUpBank3([sounds[0]]), [r] = F.recsFor(info, F.decodeUpBank3(bank).slice(0, 1));
  assert.equal(r.engine, e, name);
  assert.deepEqual(r.p.slice(F.OWN.ID0 - 8, F.OWN.ID0), p.slice(F.OWN.ID0 - 8, F.OWN.ID0), name + " its 8");
  if (e === 2 || e === 13) for (const [k] of XPK[name]) assert.equal(r.p[F.OWN.ID0 + k], x(k), name + " X" + k);
  else if (FW[e]) FW[e].forEach((place, i) => { if (FW[e].lastIndexOf(place) !== i) return; assert.equal(bank[4 + 18 + place], x(i) & 255, name + " X" + i + " in the record"); assert.equal(r.p[F.OWN.ID0 + i], x(i), name + " X" + i + " read back"); });
  assert.deepEqual(F.encodeUpBank3([r]), bank, name + " saved again");
}
// J-CZ1 as a 2.7 writes it (its factory INIT, the firmware's own record): untouched it keeps its bytes, and rewritten it stays
// packed, its mode (CZ_HW) as it was. In the places of before the unit read it as another mode
{ const raw = F.encodeUpBank3([]); raw.set(Buffer.from("a5030248543200000000000000000000c0080000407f10001200e25c0000620100000000020140007f000000fc01f40000e00f00000000003b003f010000280001017ff8ffffff004060607f00000000002500003c4000000000", "hex"), 4);
  F.setUnitFw(567271); const [r] = F.recsFor(info, F.decodeUpBank3(raw).slice(0, 1));
  assert.ok(r.pk && !r.newer); assert.deepEqual(F.encodeUpBank3([r], raw), raw);
  for (const x of [{ ...r, name: "RENAMED" }, { name: "NEW", kind: 1, engine: 2, np: 72, p: r.p.slice() }]) {
    const b = F.encodeUpBank3([x], raw), [z] = F.decodeUpBank3(b); assert.ok(z.pk); assert.deepEqual(z.p, r.p); }
  // one left in the places of before (as 0.43.5 wrote it) is packed again by the next save of its bank, its values as they were
  F.setUnitFw(0); const old = F.encodeUpBank3([{ ...r, pk: false, name: "LEFT" }]), [o] = F.recsFor(info, F.decodeUpBank3(old).slice(0, 1)); assert.ok(o.own && !o.pk);
  F.setUnitFw(567271); const [f] = F.decodeUpBank3(F.encodeUpBank3([o], old)); assert.ok(f.pk); assert.deepEqual(f.p, r.p);
  F.setUnitFw(0); }
// J-OBX of 2.6 (no switches): FTYPE stays the sound's
{ const p = new Array(F.OWN.ID0 + F.OWN.N).fill(0); p[58] = 3; const b = F.encodeUpBank3([{ name: "OLD", kind: 1, engine: 28, np: 72, p }]); assert.equal(b[4 + 18 + 58], 3); }
console.log("jsynths: " + Object.keys(NAMES).length + " J synths OK");
