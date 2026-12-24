/* SPDX-License-Identifier: GPL-3.0-only
 * The Yei Edition's emulator (yei/web/emu-yei/yei_web.c, branch of the Yei) with what the tests need: a preset's values read, and
 * one stored as YEI_PUT does (yei_store.c) and loaded. Not published. In the Yei's folder, once tests/yei_render.sh made build/gen:
 *   clang --target=wasm32-wasi -O2 -ffp-contract=off -std=gnu99 -w -mexec-model=reactor '-DFELUCCA_VERSION="v0.7.5"' \
 *     -Ibuild/gen -Ifirmware/src -Iweb/emu-yei ye-unit.c -Wl,-z,stack-size=1048576 -o yei.wasm      (wasi-libc) */
#include "yei_web.c"
static int16_t xv[P_COUNT];
EXPORT(x_buf) int16_t *x_buf(void) { return xv; }
EXPORT(x_np) uint32_t x_np(void) { return P_COUNT; }
EXPORT(x_load) int x_load(uint32_t i) { return jr_load_q(i, 1); }
EXPORT(x_dump) uint32_t x_dump(void) { uint32_t i; for (i = 0; i < P_COUNT; i++) xv[i] = TSEL->p[i]; return TSEL->engine; }
EXPORT(x_name) const char *x_name(uint32_t i) { static char b[40]; jr_name_of(i, b); return b; }
EXPORT(x_store) int x_store(uint32_t preset, uint32_t engine)
{
    up_rec_t r; uint32_t i; int rc;
    memset(&r, 0, sizeof r);
    if (!ys_fits(preset, engine)) return -99;
    r.used = UP_USED; r.ver = UP_VER; r.engine = (uint8_t)engine; r.np = P_COUNT;
    r.name[0] = 'T';
    for (i = 0; i < P_COUNT; i++)
        up_set_value(&r, i, xv[i]);
    rc = ys_put_rec(preset, &r);
    return rc;
}
EXPORT(x_zero) void x_zero(uint32_t id, int32_t v) { TSEL->p[id] = (int16_t)v; }

EXPORT(x_min) int32_t x_min(uint32_t e, uint32_t id) { return param_desc_of(e, id)->min; }
EXPORT(x_max) int32_t x_max(uint32_t e, uint32_t id) { return param_desc_of(e, id)->max; }
EXPORT(x_def) int32_t x_def(uint32_t e, uint32_t id) { return param_desc_of(e, id)->def; }
EXPORT(x_velo) void x_velo(uint32_t c) { uint32_t i; for (i = 0; i < VELO_NSYN; i++) velo_set(i, c); }
EXPORT(x_gp) uint32_t x_gp(uint32_t j) { return (j ? YEI_GJ : YEI_GP) * YEI_GSIZE; }
EXPORT(x_g) uint32_t x_g(uint32_t g) { return g < G_COUNT ? (uint32_t)song.g[g] : G_COUNT; }
EXPORT(x_n) uint32_t x_n(void) { return NELEM(POLYMOD_PRESETS); }
/* J-DX7: the selected track's voice, packed (128 bytes), out and in */
static uint8_t xpk[FM6_PACKED];
EXPORT(x_vb) uint8_t *x_vb(void) { return xpk; }
EXPORT(x_vget) void x_vget(void) { fm6_pack(fm6_patch[TSEL - trk], xpk); }
EXPORT(x_vset) void x_vset(void) { uint8_t v[FP_SIZE + 1u]; uint32_t tr = (uint32_t)(TSEL - trk); fm6_unpack(xpk, v); fm6_set_patch(tr, v); fm6_adopt(tr); }
