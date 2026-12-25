// SPDX-License-Identifier: GPL-3.0-only
// 2.0.1 (MAN-2/3): rmt[54] has a new bit 3 (and 2, 4-7 stay the unit's): the editor must keep it through
// edit + Send, file save/open and the "move to another unit" path; it writes only bit 0 (MULTI) and bit 1 (PC ON).
import assert from "node:assert/strict";
import { LNP, decodeSetobj, encodeSetobj, keepUnitMaps } from "../js/format.js";
const S = LNP.SETOBJ, R = S.rmt;
const raw = new Uint8Array(S.sizeRmt >= S.size ? S.sizeRmt : 3840);
new DataView(raw.buffer).setUint32(0, LNP.SET_MAGIC, true);
raw[4] = 0; raw[R] = 0x7E; raw[R + 1] = 1; raw[R + 2] = 0; raw[R + 53] = 2; raw[R + 54] = 0b11111000 | 0; raw[R + 55] = 2;
const d = decodeSetobj(raw);
assert.equal(d.midi.multi, 0); assert.equal(d.midi.pc, 0);
// changing MULTI and PC ON leaves bits 2-7 as they were
d.midi.multi = 1; d.pcOn = 1;
let o = encodeSetobj(d);
assert.equal(o[R + 54], 0b11111011, "bits 3-7 kept, bits 0-1 set");
d.midi.multi = 0; d.pcOn = 0; d.orig = { ...d.orig, midi: { ...d.midi, multi: 1 }, pcOn: 1 };
o = encodeSetobj(d);
assert.equal(o[R + 54], 0b11111000, "bits 3-7 kept, bits 0-1 cleared");
// nothing changed: byte for byte
const d2 = decodeSetobj(raw); assert.equal(encodeSetobj(d2)[R + 54], raw[R + 54], "untouched: as it came");
// move to another unit: the destination's rmt[] (with its bit 3) stays
const dest = decodeSetobj(raw), src = decodeSetobj(raw); src.raw[R + 54] = 0;
keepUnitMaps(src, dest);
assert.equal(src.raw[R + 54], raw[R + 54], "keepUnitMaps keeps the destination's rmt[54]");
console.log("rmt54: OK");
