// SPDX-License-Identifier: GPL-3.0-only
// a test sample for the backup tests
import { crc32 } from "../js/proto.js";
// a valid user sample (editor.c ed_smp_end): header 480 B ("FSMP", v1, 1 zone), 32 B 0xFF, the data
export function testSample(len = 1300, seed = 7) {
  const data = Uint8Array.from({ length: len }, (_, i) => (i * 13 + seed) & 255), o = new Uint8Array(512 + len).fill(0xFF), v = new DataView(o.buffer);
  o.fill(0, 0, 480);
  v.setUint32(0, 0x504D5346, true); v.setUint16(4, 1, true); o[6] = 1; o.set([84, 69, 83, 84], 8);
  v.setUint32(16, len, true); v.setUint32(20, crc32(data), true);
  const z = 32; v.setUint32(z, 0, true); v.setUint32(z + 4, 2 * len, true); v.setUint32(z + 8, 0, true); v.setUint32(z + 12, 2 * len - 1, true);
  v.setUint32(z + 16, 1 << 16, true); v.setInt16(z + 20, 60 * 16, true); o[z + 24] = 0; o[z + 25] = 0; o[z + 26] = 127; o[z + 27] = 0;
  o.set(data, 512);
  return o;
}
