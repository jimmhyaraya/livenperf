/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF 2.7: the SMK-37's mod wheel (smk_wheel.h smk_mw_val): at rest it is 0 whatever one false reading or a push
 * against its stop said before; its ends still learn a wheel that goes further. Taught (HARDWARE CALIBRATION) and not */
#include <stdio.h>
#include <string.h>
#include "../firmware/src/smk_wheel.h"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("lnp_mwheel: FAIL " __VA_ARGS__); printf("\n"); } } while (0)
static smk_mw_t w;
static smk_mw_at_t wa;
static uint32_t ms;
static int32_t at(const smk_wcal_t *c, int32_t m, uint32_t n)      /* m for n ms, ten readings each: the last value */
{
    int32_t v = 0;
    uint32_t i;
    for (i = 0; i < n * 10u; i++)
        v = smk_mw_val(&w, &wa, c, m + (int32_t)(i % 3u) - 1, ms + i / 10u);
    ms += n;
    return v;
}
int main(void)
{
    uint32_t k;
    for (k = 0; k < 2u; k++) {
        smk_wcal_t c = {0};
        const char *n = k ? "taught" : "not taught";
        int32_t v;
        if (k)
            c.magic = SMK_WCAL_MAGIC, c.mrest = 605, c.mtop = 480, c.mdead = 10;
        memset(&w, 0, sizeof w), memset(&wa, 0, sizeof wa), ms = 5000;
        CHECK(at(&c, 605, 2000) == 0, "%s: at rest", n);
        smk_mw_val(&w, &wa, &c, 1023, ms), smk_mw_val(&w, &wa, &c, 0, ms);
        v = at(&c, 605, 500);
        CHECK(v == 0, "%s: at rest after a false reading: %d", n, v);
        v = at(&c, 480, 500);
        CHECK(v >= 120, "%s: full up after it: %d", n, v);
        at(&c, 640, 400);                                /* (pushed on against its stop, 0.4 s) */
        v = at(&c, 605, 500);
        CHECK(v == 0, "%s: at rest after a push: %d", n, v);
        v = at(&c, 440, 300);                            /* (a wheel that goes further: learnt) */
        CHECK(v >= 124 && w.lo <= 441 && at(&c, 480, 300) < 127, "%s: the top learnt: %d, %d", n, v, (int)w.lo);
        at(&c, 640, 2000);                               /* (.. and its rest) */
        v = at(&c, 610, 100);
        CHECK(w.hi >= 639 && v > 0, "%s: the rest learnt: %d, %d", n, (int)w.hi, v);
    }
    printf(fails ? "lnp_mwheel: FAILED\n" : "lnp_mwheel: ok\n");
    return fails != 0;
}
