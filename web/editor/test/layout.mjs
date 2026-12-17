// SPDX-License-Identifier: GPL-3.0-only
// Checks js/format.js's offsets against firmware/src/lnp_song.c (2.0: v5 lnp_song5.h too; a 1.x tree: "skip: firmware 1.x", exit 0): its typedefs and #defines are cut out of the C source,
// compiled with gcc on this machine and their offsetof / sizeof printed. Run: node web/editor/test/layout.mjs
import { readFileSync, writeFileSync, mkdtempSync, existsSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { tmpdir } from "node:os";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { LNP, OFF, SONG_LAY, SONG3, SONG4, SONG5, songPack4, songUnpack4 } from "../js/format.js";

const root = join(dirname(fileURLToPath(import.meta.url)), "../../..");
const src = readFileSync(join(root, "firmware/src/lnp_song.c"), "utf8");
// (2.0: this test measures the 2.0 firmware's structures: v5 records, 16 places, LNP_PA 15. A 1.x tree: nothing to measure)
if (!/#define LNP_VER5 5u/.test(src) || !/#define LNP_PA 15u/.test(src) || !existsSync(join(root, "firmware/src/lnp_song5.h"))) { console.log("skip: firmware 1.x"); process.exit(0); }
const h5 = readFileSync(join(root, "firmware/src/lnp_song5.h"), "utf8");
const defs = src.split("\n").filter((l) => /^#define LNP_\w+ /.test(l)).map((l) => l.replace(/\/\*.*$/, "")).filter((l) => !/[{}]|__builtin|\bP_|lnp_|sizeof|TP\[/.test(l)).join("\n");   // (a comment cut there: one may go on to the next line)   // (a comment cut there: one may go on to the next line)
const types = [...src.matchAll(/typedef struct \{[\s\S]*?\} (\w+);/g)].map((m) => m[0]).join("\n");
// (1.4.1) lnp_song4.h, whole (it is pure): its typedefs, lnp_c_pack / lnp_c_unpack; what it needs from lnp_song.c / core.h
const h4 = readFileSync(join(root, "firmware/src/lnp_song4.h"), "utf8").replace(/_Static_assert\([\s\S]*?\);/g, "");
const core = readFileSync(join(root, "firmware/src/core.h"), "utf8");
const penum = core.match(/enum \{\s*\/\* per-track parameters \*\/[\s\S]*?P_COUNT\s*\};/)[0];
const h4types = h4.split("\n").filter((l) => /^#define LNP_\w+ /.test(l)).map((l) => l.replace(/\/\*.*$/, "")).join("\n") + "\n" + [...h4.matchAll(/typedef struct \{[\s\S]*?\} (\w+);/g)].map((m) => m[0]).join("\n");
const h5types = h5.split("\n").filter((l) => /^#define LNP_\w+ /.test(l)).map((l) => l.replace(/\/\*.*$/, "")).join("\n") + "\n" + [...h5.matchAll(/typedef struct \{[\s\S]*?\} (lnp_pl5_t|lnp_c5song_t);/g)].map((m) => m[0]).join("\n");
const cut = (re) => { const m = src.match(re); if (!m) throw new Error("lnp_song.c: not found " + re); return m[0]; };
const need = [cut(/enum \{ LNP_SND_EMPTY[^\n]*\n/), cut(/enum \{ LNP_REF_NONE[^\n]*\n/), cut(/#define LNP_SP\(d, i\)[^\n]*\\\n[^\n]*\n/), cut(/UI_SMALL static uint32_t lnp_su\(const lnp_snd_t \*d\)[^\n]*\n/),
  cut(/UI_SMALL static void lnp_su_set\(lnp_snd_t \*d, uint32_t u\)\n\{[\s\S]*?\n\}\n/), cut(/#define lnp_ru\(r\)[^\n]*\n/)].join("");
const hasRmt = /uint8_t rmt\[/.test(src);                       // (the MIDI remote's map, after ext)
const hasFad = /uint8_t fad\[/.test(src);                       // (V5: the SMK-37's faders, after rmt)
const fields = {
  // (1.4) lnp_song_t / lnp_snd_t the compact record (784 B); lnp_song2_t / lnp_snd2_t 1.0..1.3's (1,280 B), the editor's own
  lnp_snd2_t: OFF.snd, lnp_song2_t: OFF.song,
  lnp_snd_t: { kind: 0, engine: 1, preset: 2, user: 3, name: 4, p: SONG3.p, athi: SONG3.athi },
  lnp_song3_t: { used: 0, ver: 1, np: 2, root: 3, scale: 4, sig: 5, bpm: 8, swing: 10, name: 12, pref: 24, snd: 32, pat: SONG3.pat, plen: SONG3.plen, ref: SONG3.ref, rsv2: SONG3.rsv2 },   // (2.0: lnp_song_t is the 16-place working record, not stored; 1.4's is lnp_song3_t)
  lnp_song_t: { used: 0, ver: 1, np: 2, root: 3, scale: 4, sig: 5, bpm: 8, swing: 10, name: 12, pref: 24 },
  lnp_pl5_t: { f: 0, rlo: 1, rhi: 2, level: 3, pan: 4, pat: 5, layer: 6 },
  lnp_c5song_t: { used: 0, ver: 1, np: 2, root: 3, scale: 4, sig: 5, bpm: 8, swing: 10, name: 12, pl: SONG5.place, arp: SONG5.arp, dkit: SONG5.dkit, dathi: SONG5.dathi, dp: SONG5.dp },
  lnp_set_t: OFF.set, lnp_scn_t: OFF.scn, lnp_ugr_t: OFF.ugr,
  lnp_plc_t: { kind: 0, engine: 1, preset: 2, ulo: 3, uhi: 4, level: 5, pan: 6 },
  lnp_csong_t: { used: 0, ver: 1, np: 2, name: 12, pref: SONG4.pref, drum: SONG4.drum, plc: SONG4.plc, arp: SONG4.arp, dkit: SONG4.dkit, dathi: SONG4.dathi, dp: SONG4.dp },
  lnp_setobj_t: { set: LNP.SETOBJ.set, scn: LNP.SETOBJ.scn, ugr: LNP.SETOBJ.ugr, ped: LNP.SETOBJ.ped, ext: LNP.SETOBJ.ext, ...(hasRmt ? { rmt: LNP.SETOBJ.rmt } : {}), ...(hasFad ? { fad: LNP.SETOBJ.fad } : {}) },
};
const sizes = { lnp_plc_t: SONG4.PLC, lnp_csong_t: SONG_LAY[4].size, lnp_snd2_t: LNP.SND_SIZE, lnp_song2_t: LNP.SONG_SIZE, lnp_snd_t: SONG3.SND, lnp_song3_t: SONG_LAY[3].size, lnp_pl5_t: SONG5.PL, lnp_c5song_t: SONG_LAY[5].size, lnp_scn_t: LNP.SCN_SIZE, lnp_ugr_t: LNP.UGR_SIZE, lnp_setobj_t: hasFad ? LNP.SETOBJ.sizeFad : hasRmt ? LNP.SETOBJ.sizeRmt : LNP.SETOBJ.size, lnp_set_t: 40 };
const consts = { LNP_SND: LNP.SND, LNP_PER_BANK: SONG_LAY[4].perBank, LNP_BANKS: SONG_LAY[4].banks, LNP_VER5: SONG_LAY[5].v, LNP_NARP5: SONG5.NARP, LNP_NDR: SONG5.NDR, LNP_SNDS: SONG5.NPL, LNP_PER_BANK3: SONG_LAY[3].perBank, LNP_BANKS3: SONG_LAY[3].banks, LNP_VER3: SONG_LAY[3].v, LNP_SONGS: LNP.SONGS, LNP_SETMAX: LNP.SETMAX, LNP_USED: LNP.USED,
  LNP_VER: SONG_LAY[4].v, LNP_SET_MAGIC: LNP.SET_MAGIC, LNP_SCN: LNP.SCN, LNP_SCN_USED: LNP.SCN_USED, LNP_UGR: LNP.UGR, LNP_UGRL: LNP.UGRL,
  LNP_PA0: LNP.PA0, LNP_PA: LNP.PA, LNP_PED_OK: LNP.PED_OK, LNP_EXT_OK: LNP.EXT_OK, LNP_PED_OFF: LNP.PED_OFF };
let c = `#include <stdio.h>\n#include <stdint.h>\n#include <stddef.h>\n#define UP_PMAX ${LNP.UP_PMAX}u\n#define ARP_PATN ${LNP.ARP_PATN}u\n#define LNP_PAT16 ${LNP.ARP_PATN}u\n${defs}\n${types}\n${h4types}\n${h5types}\nint main(void){\n`;
for (const [t, f] of Object.entries(fields)) for (const k of Object.keys(f)) c += `printf("${t}.${k} %u\\n",(unsigned)offsetof(${t},${k}));\n`;
for (const t of Object.keys(sizes)) c += `printf("sizeof ${t} %u\\n",(unsigned)sizeof(${t}));\n`;
for (const k of Object.keys(consts)) c += `printf("${k} %lu\\n",(unsigned long)(${k}));\n`;
c += "return 0;}\n";
const d = mkdtempSync(join(tmpdir(), "lnplayout-"));
writeFileSync(join(d, "l.c"), c);
execFileSync("gcc", ["-std=gnu99", "-o", join(d, "l"), join(d, "l.c")]);
const got = Object.fromEntries(execFileSync(join(d, "l"), { encoding: "utf8" }).trim().split("\n").map((l) => { const i = l.lastIndexOf(" "); return [l.slice(0, i), +l.slice(i + 1)]; }));
const want = {};
for (const [t, f] of Object.entries(fields)) for (const [k, v] of Object.entries(f)) want[`${t}.${k}`] = v;
for (const [t, v] of Object.entries(sizes)) want[`sizeof ${t}`] = v;
Object.assign(want, consts);
let bad = 0;
// (the bank: LNP_BANK_LEN = sizeof(lnp_csong_t) * LNP_PER_BANK = 3,836 B; v5 records the same size, same banks)
for (const L of [SONG_LAY[4], SONG_LAY[5]]) if (L.bank !== got["sizeof lnp_csong_t"] * got.LNP_PER_BANK || L.perBank !== got.LNP_PER_BANK || L.banks !== got.LNP_BANKS || L.size !== got["sizeof lnp_c5song_t"]) { console.log(`MISMATCH bank v${L.v}: editor ${L.bank} B, C ${got["sizeof lnp_csong_t"] * got.LNP_PER_BANK}`); bad++; }
// (1.4.1) lnp_c_pack / lnp_c_unpack against songPack4 / songUnpack4: random v3 records and random v4 ones, byte for byte
{
  let seed = 7; const rnd = (n) => { seed = (seed * 1103515245 + 12345) & 0x7fffffff; return seed % n; };
  const N = 300, v3 = new Uint8Array(N * SONG_LAY[3].size), v4 = new Uint8Array(N * SONG_LAY[4].size), O = OFF.song, C = SONG3, F = SONG4;
  for (let k = 0; k < N; k++) {
    const s = v3.subarray(k * SONG_LAY[3].size, (k + 1) * SONG_LAY[3].size);
    for (let i = 0; i < s.length; i++) s[i] = rnd(256);
    s[O.used] = k % 37 ? LNP.USED : 0; s[O.ver] = k % 41 ? 3 : 2; s[O.np] = k % 43 ? LNP.UP_PMAX : 71; s[O.name] = k % 47 ? 65 : 0;
    for (let n = 0; n < LNP.SND; n++) { const w = O.snd + n * C.SND; s[w] = rnd(4); if (rnd(3) === 0) s[w + 3] = 0; if (rnd(4) === 0) s[w + C.p + 17] = 15; s[w + C.p + 40] = rnd(3) ? 0 : rnd(256); }
    for (let n = 0; n < LNP.NREF; n++) s[C.ref + 4 * n] = rnd(4);
    const c = v4.subarray(k * SONG_LAY[4].size, (k + 1) * SONG_LAY[4].size);
    for (let i = 0; i < c.length; i++) c[i] = rnd(256);
    c[O.used] = k % 37 ? LNP.USED : 0; c[O.ver] = k % 41 ? 4 : 3; c[O.np] = LNP.UP_PMAX; c[F.drum] = rnd(3) ? rnd(7) : 0xFF;
    for (let n = 0; n < LNP.SNDS; n++) { const q = F.plc + n * F.PLC; if (rnd(3) === 0) c[q + 3] = c[q + 4] = 0; if (rnd(3) === 0) c[q + 5] = 0xFF; if (rnd(3) === 0) c[q + 6] = 0x80; }
    for (let n = 0; n < LNP.SND; n++) if (rnd(3) === 0) c[F.arp + n * F.NARP] = 15;
  }
  writeFileSync(join(d, "v3.bin"), v3); writeFileSync(join(d, "v4.bin"), v4);
  let t = `#include <stdio.h>\n#include <stdint.h>\n#include <stddef.h>\n#include <string.h>\n#define UI_SMALL\n#define UP_PMAX ${LNP.UP_PMAX}u\n#define ARP_PATN ${LNP.ARP_PATN}u\n#define LNP_PAT16 ${LNP.ARP_PATN}u\n${penum}\n${defs}\n${types}\n${need}\n${h4}\n`;
  t += `int main(int c, char **v){ FILE *a = fopen(v[1], "rb"), *b = fopen(v[2], "rb"), *o = fopen(v[3], "wb"); lnp_song3_t s; lnp_csong_t x; int k;
    for (k = 0; k < ${N}; k++) { fread(&s, sizeof s, 1, a); lnp_c_pack(&x, &s, k % 9 < 7 ? (uint32_t)(k % 9) : 0xFFu); fwrite(&x, sizeof x, 1, o); }
    for (k = 0; k < ${N}; k++) { fread(&x, sizeof x, 1, b); lnp_c_unpack(&s, &x); fwrite(&s, sizeof s, 1, o); }
    printf("P_AMODE %d P_PAN %d P_MUTE %d P_AT %d P_E0 %d P_COUNT %d\\n", P_AMODE, P_PAN, P_MUTE, P_AT, P_E0, P_COUNT); return 0; }\n`;
  writeFileSync(join(d, "p.c"), t);
  execFileSync("gcc", ["-std=gnu99", "-w", "-o", join(d, "p"), join(d, "p.c")]);
  const ids = execFileSync(join(d, "p"), [join(d, "v3.bin"), join(d, "v4.bin"), join(d, "out.bin")], { encoding: "utf8" }).trim();
  if (ids !== "P_AMODE 17 P_PAN 39 P_MUTE 40 P_AT 63 P_E0 64 P_COUNT 72") { console.log("MISMATCH parameter ids: " + ids); bad++; }
  const out = readFileSync(join(d, "out.bin")), A = SONG_LAY[4].size, B = SONG_LAY[3].size;
  let pk = 0, up = 0;
  for (let k = 0; k < N; k++) {
    const want = Buffer.from(songPack4(v3.subarray(k * B, (k + 1) * B), k % 9 < 7 ? k % 9 : 0xFF)), got = out.subarray(k * A, (k + 1) * A);
    if (!want.equals(got)) { if (!pk++) console.log(`MISMATCH lnp_c_pack, record ${k}: byte ${want.findIndex((x, i) => x !== got[i])}`); }
    // (unpack: the editor writes ver 3 where the C keeps 4, so that songUnpack takes it; the rest byte for byte)
    const w2 = Buffer.from(songUnpack4(v4.subarray(k * A, (k + 1) * A))), g2 = Buffer.from(out.subarray(N * A + k * B, N * A + (k + 1) * B));
    if (g2[O.used] === LNP.USED && g2[O.ver] === 4) g2[O.ver] = 3;
    if (!w2.equals(g2)) { if (!up++) console.log(`MISMATCH lnp_c_unpack, record ${k}: byte ${w2.findIndex((x, i) => x !== g2[i])}`); }
  }
  bad += pk + up;
  if (!pk && !up) console.log(`layout: lnp_c_pack and lnp_c_unpack = the editor's on ${N} + ${N} records`);
}
for (const [k, v] of Object.entries(want)) if (got[k] !== v) { console.log(`MISMATCH ${k}: C ${got[k]}, editor ${v}`); bad++; }
console.log(bad ? `layout: ${bad} mismatches` : `layout: ${Object.keys(want).length} checks OK (lnp_song.c)`);
process.exit(bad ? 1 : 0);
