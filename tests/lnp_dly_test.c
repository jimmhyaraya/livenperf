/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0 (Jim on the FM-1 and the Pro, 2026-12-16; DevOps measured it on the delay's LEVEL alone): the BPM
 * moved 131 -> 141 a step every 40 ms while a sound went through the delay, and every step jumped its read point from
 * one sample to the next (fx.c fx_buses). The delay bus alone, a 220 Hz sine into it (no feedback, LEVEL 127):
 *   1. the BPM still: the output's largest sample-to-sample step is the sine's own (its slope)
 *   2. the BPM 131 -> 141, a step every 40 ms: no step more than twice that (before: up to the whole swing)
 *   3. TIME changed (1/8 -> 1/4) with the BPM still: the same
 *   4. the time settles: the echo is the input that long ago, sample for sample (the read point where it should be)
 * Exit status: the number of failed checks. */
#include <stdint.h>
#define main hostsim_main
#include "hostsim.c"
#undef main
static int fails;
static void check(int ok, const char *what)
{
    printf("lnp_dly: %-80s %s\n", what, ok ? "ok" : "FAIL");
    fails += !ok;
}
static int32_t z[CTL], in[CTL], wl[CTL], wr[CTL];
static uint32_t ph;
static int32_t hist[1u << 17];                         /* every input sample, by its index */
static uint32_t nin;
static int32_t block(void)                             /* one block; the largest step in the output */
{
    static int32_t last;
    int32_t mx = 0;
    uint32_t i;
    for (i = 0; i < CTL; i++) {
        in[i] = (int32_t)(16000.0 * sin(6.283185307 * 220.0 * ph++ / FS));
        hist[nin++ & ((1u << 17) - 1u)] = in[i];
    }
    fx_buses(z, in, z, wl, wr, CTL);
    for (i = 0; i < CTL; i++) {
        int32_t d = wl[i] - last;
        d = d < 0 ? -d : d;
        mx = d > mx ? d : mx;
        last = wl[i];
    }
    return mx;
}
int main(void)
{
    uint32_t b, i, bpm;
    int32_t still = 0, sweep = 0, tchg = 0;
    song.g[G_DMIX] = 127, song.g[G_DFDBK] = 0, song.g[G_DCOLOR] = 127, song.g[G_DTIME] = 1, song.g[G_BPM] = 131;
    for (b = 0; b < 3000u; b++) {                      /* (the echo through, then measured) */
        int32_t m = block();
        if (b > 2000u)
            still = m > still ? m : still;
    }
    printf("  the sine's own step %d\n", still);
    check(still > 100 && still < 1200, "1. the BPM still: the output's step is the sine's");
    for (bpm = 132; bpm <= 141; bpm++) {               /* 40 ms a step: 55 blocks of 32 */
        song.g[G_BPM] = (int16_t)bpm;
        for (b = 0; b < 55u; b++) {
            int32_t m = block();
            sweep = m > sweep ? m : sweep;
        }
    }
    printf("  BPM 131 -> 141: the largest step %d\n", sweep);
    check(sweep <= 2 * still, "2. the BPM moved 131 -> 141, a step every 40 ms: no jump");
    song.g[G_DTIME] = 3;
    for (b = 0; b < 200u; b++) {
        int32_t m = block();
        tchg = m > tchg ? m : tchg;
    }
    printf("  TIME %u -> 3: the largest step %d\n", 1u, tchg);
    check(tchg <= 2 * still, "3. TIME changed: no jump");
    {
        uint32_t dl = delay_samples(), ok = 1, k;
        for (b = 0; b < 100u; b++)
            block();
        k = nin - CTL;                                  /* the last block's first input sample */
        for (i = 0; i < CTL; i++) {                     /* out = in(n - dl) * LEVEL (x << 1, mulq15 by 127 * 258) */
            int32_t want = mulq15((int32_t)(int16_t)clamp(hist[(k + i - dl) & ((1u << 17) - 1u)] >> 1, -32768,
                                                          32767) << 1, 127 * 258);
            ok &= wl[i] == want;
        }
#ifndef DLY_XF_LOG2                                     /* (fx.c before the fix: this test's other checks fail) */
#define dly_xf 0
#define dly_cur dl
#endif
        check(ok && !dly_xf && dly_cur == dl, "4. the time settled: the echo is the input that long ago, bit for bit");
    }
    if (fails)
        return 1;
    printf("lnp_dly: ok\n");
    return 0;
}
