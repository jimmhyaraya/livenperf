// SPDX-License-Identifier: GPL-3.0-only
// 2.4: rmt[54] has a new bit 5 (SAVE MANUAL; values up to 63 are accepted) and a USER groove carries its origin in setobj
// ugr[i] (len 0, lane[0] 0xA7, lane[1] = the factory groove): the editor keeps both through edit + Send, file and move.
import assert from "node:assert/strict";
import { LNP, decodeSetobj, encodeSetobj, keepUnitMaps } from "../js/format.js";
const S = LNP.SETOBJ, R = S.rmt;
const raw = new Uint8Array(3840);
new DataView(raw.buffer).setUint32(0, LNP.SET_MAGIC, true);
raw[4] = 0; raw[R] = 0x7E; raw[R + 1] = 1; raw[R + 53] = 2; raw[R + 55] = 2;
for (const v of [0b100000, 63, 0b101100]) {
  raw[R + 54] = v;
  const d = decodeSetobj(raw);
  assert.equal(encodeSetobj(d)[R + 54], v, "untouched: rmt[54] " + v + " as it came");
  d.midi.multi = 1; d.pcOn = 1;
  assert.equal(encodeSetobj(d)[R + 54], v | 3, "MULTI + PC ON set, bit 5 and the rest kept (" + v + ")");
}
// a USER groove with its origin: len 0, lane[0] = 0xA7, lane[1] = 5
raw[R + 54] = 0;
const g = S.ugr + 2 * LNP.UGR_SIZE;
raw[g] = 0; raw[g + 1] = 1; raw[g + 2] = 0xA7; raw[g + 3] = 5;
const d = decodeSetobj(raw);
assert.equal(d.ugr[2].len, 0); assert.equal(d.ugr[2].lane[0], 0xA7); assert.equal(d.ugr[2].lane[1], 5);
const o = encodeSetobj(d);
assert.equal(o[g + 2], 0xA7, "origin marker kept"); assert.equal(o[g + 3], 5, "factory groove kept");
assert.deepEqual([...o.subarray(S.ugr, S.ugr + LNP.UGR_SIZE * LNP.UGR)], [...raw.subarray(S.ugr, S.ugr + LNP.UGR_SIZE * LNP.UGR)], "the 8 grooves byte for byte");
// move to another unit: the destination's maps stay, the grooves come from the source
const dest = decodeSetobj(raw), src = decodeSetobj(raw); dest.raw[R + 54] = 0b100000; src.raw[R + 54] = 0;
keepUnitMaps(src, dest);
assert.equal(src.raw[R + 54], 0b100000, "keepUnitMaps keeps the destination's rmt[54] bit 5");
console.log("ugr24: OK");
// 2.4: a v5 song record's rsv[0] (offset 199) = the drums' tuning row + 1: kept through decode + encode5
import { SONG_LAY, decodeBank, encode5 } from "../js/format.js";
{
  const L = SONG_LAY[5], bank = new Uint8Array(L.bank), r = bank.subarray(0, L.size);
  r[0] = LNP.USED; r[1] = 5; r[2] = 7; r[8] = 120; for (let i = 0; i < 4; i++) r[12 + i] = "TEST".charCodeAt(i); r[16] = 32;
  r[24] = 1; r[25] = 0; r[26] = 0; r[27] = 104; r[199] = 3; r[200] = 0x5A;
  const sg = decodeBank(bank, 0, L)[0];
  assert.ok(sg.used && sg.rec5, "the v5 song is read");
  assert.equal(encode5(sg)[199], 3, "rsv[0] (the drums tuning row + 1) kept"); assert.equal(encode5(sg)[200], 0x5A, "rsv[1] (the row signature, 2.4) kept");
  sg.name = "RENAMED"; assert.equal(encode5(sg)[199], 3, "kept after an edit");
}
console.log("tune row: OK");
