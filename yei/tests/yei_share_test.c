/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* Yei Edition: the share of a part's voices the second core takes (voice.c c1b_share), by what the two cores took in the
 * blocks before: it is never worse than the fixed half, and none before anything is timed. (That the sound does not
 * depend on it: yei_c1v_test.c, yei_c1fx_test.c.) */
#ifndef FELUCCA_CPU2
#define FELUCCA_CPU2 1
#endif
#define JR_HOST 1
#include <stdio.h>
#define main hostsim_main
#include "hostsim.c"
#undef main
static int bad;
static int32_t block(int32_t v0, int32_t v1, int32_t fx, int32_t post, uint32_t q, uint32_t k)    /* its length, by hand */
{
    int32_t a = (int32_t)(q - k) * v0, b = (int32_t)k * v1, t = (a > b ? a : b) + post;
    return b + fx > t ? b + fx : t;
}
static void one(const char *what, int32_t v0, int32_t v1, int32_t fx, int32_t post, uint32_t q, uint32_t dflt)
{
    uint32_t k, r, lo = 0;
    c1b[0].v0 = v0, c1b[0].v1 = v1, c1b_fx = fx, c1b_post = post;
    r = c1b_share(0, q, fx != 0, dflt);
    for (k = 1; k < q; k++)
        lo = block(v0, v1, fx, post, q, k) < block(v0, v1, fx, post, q, lo) ? k : lo;
    k = r >= q || block(v0, v1, fx, post, q, r) != block(v0, v1, fx, post, q, lo);
    bad += (int)k;
    printf("yei share: %-44s %u of %u, a block %d (the fixed %u: %d)  %s\n", what, r, q, block(v0, v1, fx, post, q, r), dflt,
           block(v0, v1, fx, post, q, dflt), k ? "FAIL" : "ok");
}
int main(void)
{
    if (c1b_share(0, 8, 1, 4) != 4u || c1b_share(1, 8, 0, 5) != 5u)
        bad++, printf("yei share: nothing timed yet: the fixed one  FAIL\n");
    one("dear voices, the reverb and the echo on", 1100, 1200, 5600, 1200, 8, 4);
    one("the same, the effects at rest", 1100, 1200, 300, 1200, 8, 4);
    one("no effects, much after the voices", 900, 900, 0, 5000, 8, 5);
    one("the second core slower", 900, 1500, 1000, 1000, 8, 4);
    one("one voice", 900, 0, 5000, 1000, 1, 0);
    one("two voices, nothing timed there yet", 900, 0, 0, 1000, 2, 1);
    c1v_set = 3;
    if (c1b_share(0, 8, 1, 3) != 3u)
        bad++, printf("yei share: the console's own number  FAIL\n");
    printf("yei share: %s (%d FAIL)\n", bad ? "FAILED" : "all ok", bad);
    return bad != 0;
}
