// SPDX-License-Identifier: GPL-3.0-only
// Checks js/format.js's offsets against firmware/src/lnp_song.c: its typedefs and #defines are cut out of the C source,
// compiled with gcc on this machine and their offsetof / sizeof printed. Run: node web/editor/test/layout.mjs
import { readFileSync, writeFileSync, mkdtempSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { tmpdir } from "node:os";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { LNP, OFF } from "../js/format.js";

const root = join(dirname(fileURLToPath(import.meta.url)), "../../..");
const src = readFileSync(join(root, "firmware/src/lnp_song.c"), "utf8");
const defs = src.split("\n").filter((l) => /^#define LNP_\w+ /.test(l) && !/[{}]|__builtin|\bP_|lnp_/.test(l)).map((l) => l.replace(/\/\*.*$/, "")).join("\n");   // (a comment cut there: one may go on to the next line)
const types = [...src.matchAll(/typedef struct \{[\s\S]*?\} (\w+);/g)].map((m) => m[0]).join("\n");
const hasRmt = /uint8_t rmt\[/.test(src);                       // (the MIDI remote's map, after ext)
const hasFad = /uint8_t fad\[/.test(src);                       // (V5: the SMK-37's faders, after rmt)
const fields = {
  lnp_snd_t: OFF.snd, lnp_song_t: OFF.song, lnp_set_t: OFF.set, lnp_scn_t: OFF.scn, lnp_ugr_t: OFF.ugr,
  lnp_setobj_t: { set: LNP.SETOBJ.set, scn: LNP.SETOBJ.scn, ugr: LNP.SETOBJ.ugr, ped: LNP.SETOBJ.ped, ext: LNP.SETOBJ.ext, ...(hasRmt ? { rmt: LNP.SETOBJ.rmt } : {}), ...(hasFad ? { fad: LNP.SETOBJ.fad } : {}) },
};
const sizes = { lnp_snd_t: LNP.SND_SIZE, lnp_song_t: LNP.SONG_SIZE, lnp_scn_t: LNP.SCN_SIZE, lnp_ugr_t: LNP.UGR_SIZE, lnp_setobj_t: hasFad ? LNP.SETOBJ.sizeFad : hasRmt ? LNP.SETOBJ.sizeRmt : LNP.SETOBJ.size, lnp_set_t: 40 };
const consts = { LNP_SND: LNP.SND, LNP_PER_BANK: LNP.PER_BANK, LNP_BANKS: LNP.BANKS, LNP_SETMAX: LNP.SETMAX, LNP_USED: LNP.USED,
  LNP_VER: LNP.VER, LNP_SET_MAGIC: LNP.SET_MAGIC, LNP_SCN: LNP.SCN, LNP_SCN_USED: LNP.SCN_USED, LNP_UGR: LNP.UGR, LNP_UGRL: LNP.UGRL,
  LNP_PA0: LNP.PA0, LNP_PA: LNP.PA, LNP_PED_OK: LNP.PED_OK, LNP_EXT_OK: LNP.EXT_OK, LNP_PED_OFF: LNP.PED_OFF };
let c = `#include <stdio.h>\n#include <stdint.h>\n#include <stddef.h>\n#define UP_PMAX ${LNP.UP_PMAX}u\n#define ARP_PATN ${LNP.ARP_PATN}u\n#define LNP_PAT16 ${LNP.ARP_PATN}u\n${defs}\n${types}\nint main(void){\n`;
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
for (const [k, v] of Object.entries(want)) if (got[k] !== v) { console.log(`MISMATCH ${k}: C ${got[k]}, editor ${v}`); bad++; }
console.log(bad ? `layout: ${bad} mismatches` : `layout: ${Object.keys(want).length} checks OK (lnp_song.c)`);
process.exit(bad ? 1 : 0);
