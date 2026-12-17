// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0: a 1.4.x (song v4) backup made to test the v4 -> v5 conversion hard: 27 songs, the drums on every place
// 1..7 and none, patterns on places 1..7, MODE PAT arps, mutes, levels, pans, the 16 places full or with holes.
// Built from a real 1.4.2 emulator backup (its MY ATUN as the template).  node make-v4-fixture.cjs IN.json OUT.json
const fs = require("node:fs");
const C = require("./songcodec.cjs");
const [IN, OUT] = process.argv.slice(2);
const bk = JSON.parse(fs.readFileSync(IN, "utf8"));
const crcT = Array.from({ length: 256 }, (_, i) => { let c = i; for (let k = 8; k--;) c = (c >>> 1) ^ (c & 1 ? 0xEDB88320 : 0); return c >>> 0; });
const crc32 = (b) => { let c = -1; for (const x of b) c = crcT[(c ^ x) & 255] ^ (c >>> 8); return ~c >>> 0; };
const obj = (id) => bk.objects.find((o) => o.id === id);
const b41 = Buffer.from(obj(41).data, "base64");
const tpl = C.songsOf(b41).find((s) => C.isSong(s) && C.v4(s).pl.every((p) => p.kind));   // MY ATUN: 16 places, drums on 7
if (!tpl) throw new Error("no full template song");
const T = C.v4(tpl), parts = [...Array(16).keys()].filter((n) => T.pl[n].kind === 1), dplace = T.drum;
const P = (n) => 32 + n * 7;
function song(i) {
  const s = Buffer.from(tpl);
  const d0 = i % 8 === 7 ? 0xFF : i % 7, nm = `V4 ${String(i + 1).padStart(2, "0")} D${d0 === 0xFF ? "-" : d0 + 1}`;
  s.fill(0, 12, 24); s.write(nm.slice(0, 12), 12, "ascii");
  s.writeInt16LE(60 + i * 5, 8); s.writeInt16LE((i * 7) % 50, 10); s[3] = i % 12; s[4] = i % 5; s[5] = i % 4;
  // the places: the template's 15 sounds rotated, the drum record moved to place d (none every 8th song)
  const src = parts.map((n) => Buffer.from(tpl.slice(P(n), P(n) + 7)));
  const drec = Buffer.from(tpl.slice(P(dplace), P(dplace) + 7));
  const d = i % 8 === 7 ? 0xFF : i % 7;
  let k = i;
  for (let n = 0; n < 16; n++) {
    if (n === d) { drec.copy(s, P(n)); continue; }
    const r = Buffer.from(src[k++ % src.length]);
    if (i % 3 === 1 && n >= 10) r.fill(0);                     // holes at the end
    if (i % 5 === 2 && n === 3) r.fill(0);                     // a hole in the middle
    if (r[0] & 3) {
      if (n < 7) { r[5] = (20 + i * 7 + n * 13) % 128; r[6] = ((i + n) % 9) * 7 - 28; }   // the song's own level / pan (1..7)
      r[0] = (r[0] & 3) | ((i + n) % 6 === 0 ? 0x80 : 0);       // muted now and then
    }
    r.copy(s, P(n));
  }
  s[31] = d;
  for (let n = 0; n < 7; n++) {
    s[24 + n] = n !== d && (s[P(n)] & 3) === 1 && (i + n) % 3 === 0 ? 1 + ((i + n) % 24) : 0;   // the bank pattern
    const a = 144 + n * 8;
    s.fill(0, a, a + 8);
    if (s[24 + n] && (i + n) % 2 === 0) { const v = [15, 2, 1, 70, 10, 100, 0, 1]; v[1] = i % 9; v[3] = 20 + i * 3; for (let j = 0; j < 8; j++) s[a + j] = v[j] & 255; }
  }
  if (d === 0xFF) { s[200] = 0; s[201] = 0; s.fill(0, 202, 266); }
  return s;
}
const banks = [Buffer.alloc(14 * 274), Buffer.alloc(14 * 274)];
for (let i = 0; i < 27; i++) song(i).copy(banks[i < 14 ? 0 : 1], (i % 14) * 274);
for (const [j, id] of [[0, 41], [1, 42]]) { const o = obj(id); o.data = banks[j].toString("base64"); o.len = banks[j].length; o.crc = crc32(banks[j]); }
// the set: every song, in order (the setlist object keeps its own layout; left as it is: its songs are by slot)
bk.date = new Date().toISOString();
fs.writeFileSync(OUT, JSON.stringify(bk));
console.log(`fixture: 27 v4 songs -> ${OUT}`);
for (const b of banks) for (const s of C.songsOf(b)) if (C.isSong(s)) { const a = C.v4(s); console.log(a.name.padEnd(12), "drum@", a.drum === 255 ? "-" : a.drum + 1, "kinds", a.pl.map((p) => p.kind).join(""), "pat", a.pl.slice(0, 7).map((p) => p.pattern).join(","), "arp", a.pl.slice(0, 7).map((p) => p.arp[0]).join(",")); }
