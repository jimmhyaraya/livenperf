// SPDX-License-Identifier: GPL-3.0-only
// The firmware's function that says a value, taken from a git ref and built with gcc: unitSays(ref, [[how, desc, value], ..]) -> the words.
// how: "u" the unit's pages (param_format)
import { execFileSync } from "node:child_process"; import fs from "node:fs"; import os from "node:os"; import path from "node:path";
const cwd = new URL("..", import.meta.url).pathname, git = (ref, f) => execFileSync("git", ["show", `${ref}:${f}`], { encoding: "utf8", maxBuffer: 1 << 26, cwd });
const fn = (s, head) => { const a = s.indexOf(head); if (a < 0) throw new Error(head); return s.slice(a, s.indexOf("\n}\n", a) + 3); };
export function unitSays(ref, list) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "unitsay-")), put = (n, s) => fs.writeFileSync(path.join(dir, n), s); fs.mkdirSync(path.join(dir, "t/tools"), { recursive: true });
  try {
    const libc = git(ref, "firmware/src/libc.c"), core = git(ref, "firmware/src/core.h"), prm = git(ref, "firmware/src/params.c"); put("t/tools/gen_tables.py", git(ref, "tools/gen_tables.py")); execFileSync("python3", [path.join(dir, "t/tools/gen_tables.py"), path.join(dir, "tables.h")]);
    put("h.c", `#include <stdint.h>
#include <stdio.h>
#define UI_SMALL
#define clamp(v,a,b) ((v)<(a)?(a):(v)>(b)?(b):(v))
#define RATIO(d,v) 0
#define NENGINES 1
#define G_COUNT 1
#define ENGI_POLYMOD 99
#define LNP_PRO_PM_OLD(p, id) 0
#define lnp_pro_pm_old(p, id) 0
enum { P_TRANS = 28 };
${core.match(/enum \{\s*F_INT,[\s\S]*?\};/)[0]}
typedef struct { const char *label; uint8_t fmt; int16_t min, max, def; const char *const *names; const char *unit; } param_desc_t;
typedef struct { uint32_t n, top; const char *w[3]; } synsw_t; typedef struct { int x; } page_t;
typedef struct { int32_t (*v)(int16_t *, uint32_t, int32_t, const char **); } sws_t; typedef struct { const sws_t *sw; const void *panel; } engine_t;
static struct { uint32_t eng_req; int16_t p[96]; } T;
#define TSEL (&T)
${prm.match(/static const char \*const N_NOTE\[[^;]*;/)[0]}
static const char *const N_ONOFF[2] = {"OFF", "ON"};
#include "tables.h"
${["static unsigned str_len(", "static void str_cpy(", "static void fmt_fix("].map((x) => fn(libc, x)).join("")}
static void fmt_int(char *b, int32_t v) { fmt_fix(b, v, 0); }
static engine_t E0; static engine_t *const ENGINES[1] = {&E0}; static param_desc_t D; static int16_t V;
static const param_desc_t *page_desc(const page_t *p, uint32_t s, int16_t **v) { *v = &V; return &D; }
static uint32_t page_id(const page_t *p, uint32_t s) { return 1; }
static param_desc_t GP[G_COUNT];
static const synsw_t *lnp_panel_sw(const page_t *p, uint32_t s, uint32_t *g) { return 0; }
${/fmt_ten\(char/.test(prm) ? fn(prm, "UI_SMALL static void fmt_ten(") : ""}${fn(prm, "UI_SMALL static void param_format(")}
int main(void)
{
    static char m[8], b[64], ub[64], nb[8192]; static const char *nl[400]; int f, a, z, v; const char *u;
    while (scanf("%7s %d %d %d %d\\t%60[^\\t\\n]\\t%8000[^\\n]", m, &f, &a, &z, &v, ub, nb) == 7) {
        int k = 0; char *q = nb;
        if (*q != '~') for (;;) { char *e = q; while (*e && *e != '|') e++; nl[k++] = q; if (!*e) break; *e = 0; q = e + 1; }
        nl[k] = 0; D = (param_desc_t){"X", f, a, z, 0, k ? nl : 0, *ub == '~' ? 0 : ub}; V = v; E0.panel = *m == 'o' ? 0 : "x"; b[0] = 0;
        param_format(&D, v, b, &u); printf("%s%s%s\\n", b, *u ? " " : "", u);
    }
}
`);
    execFileSync("gcc", ["-w", "-O1", "-o", path.join(dir, "h"), path.join(dir, "h.c")]);
    return execFileSync(path.join(dir, "h"), { input: list.map(([m, d, v]) => `${m} ${d.fmt} ${d.min} ${d.max} ${v}\t${d.unit || "~"}\t${d.names.length ? d.names.join("|") : "~"}`).join("\n"), encoding: "utf8", maxBuffer: 1 << 28 }).trimEnd().split("\n");
  } finally { fs.rmSync(dir, { recursive: true }); }
}
