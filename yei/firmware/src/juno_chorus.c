/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF Yei Edition: the mix's gains, the switching)
 * Derived from Ultramaster KR-106 (GPL-3.0), Copyright (C) Karl LaRocca, David Mansfield
 * Jr-106: the Juno-106 chorus (two MN3009 BBDs), fixed point. The KR-106's constants (measured on hardware):
 *   centre delay 3.30 ms; I: triangle 0.514 Hz, +-2.13 ms; II: triangle 0.842 Hz, +-1.71 ms;
 *   I+II: sine 7.85 Hz, +-0.236 ms. Two lines with their LFOs in opposition: left = dry + line 0,
 *   right = dry + line 1. The wet goes through a 2-pole low-pass at ~9.6 kHz (the BBD's filter). Mono in (the sum of
 *   the voices), stereo out.
 * The mix (Yei 0.6.1, JJ: the chorus made a preset quieter, on the original it is louder): the original's output stage
 * adds the wet to a dry signal that stays: OFF 1, ON 0.863 dry + 1.257 wet (measured on hardware, the KR-106's). Until
 * 0.6 it was that over 2: the presets 3 dB quieter with the chorus on, on average; now 3 dB louder (tests/yei_chorus_test.c). */
#define JCH_LEN 512u                                  /* > 5.43 ms at 44.1 kHz (240 samples) */
#define JCH_DRY 14139                                 /* Q14 */
#define JCH_WET 20595
#define JCH_ON 16384                                  /* the wet's share w, whole */
#define JCH_FADE 24                                   /* .. a sample: 683 samples, 15 ms from OFF to ON and back */
#define JCH_GLIDE 9                                   /* another mode's depth: a 512th of the way a sample (~12 ms) */
typedef struct {
    int32_t buf[JCH_LEN];                             /* (32 bits: six loud voices summed never clip the line) */
    uint32_t w, ph;
    int32_t lp[2][2];
    int32_t l[CTL], r[CTL];                           /* the block's output (fx.c mix_part) */
    uint32_t pm;                                      /* the mode that sounds: after OFF the last one until it is faded
                                                       * out, then 0 (fx.c part_jch: the chorus runs) */
    int32_t on, tri, sin;                             /* the wet's share; the LFOs' depths now, Q8 samples << 8 */
} juno_chorus_t;

/* chorus OFF (fx.c mix_part's plain paths): only the line written, so switching it on reads the sound's last ms */
static __attribute__((noinline)) void jch_feed(juno_chorus_t *c, const int32_t *in, uint32_t n)
{
    uint32_t i, w = c->w;
    for (i = 0; i < n; i++)
        c->buf[w++ & (JCH_LEN - 1u)] = in[i] >> 1;
    c->w = w;
}

/* mode: 0 off, 1 I, 2 II, 3 I+II. Nothing steps when it changes with notes sounding (the pads): OFF <-> ON the wet comes
 * in over the dry and goes out in 15 ms; I <-> II <-> I+II the LFOs' depths glide */
static void juno_chorus(juno_chorus_t *c, uint32_t mode, const int32_t *in, int32_t *l, int32_t *r, uint32_t n)
{
    /* the LFO's increment (2^32 / FS x Hz) and the depth in samples, Q8 */
    static const uint32_t INC[4] = {0, 50059u, 82002u, 764528u};
    static const int32_t DEPTH[4] = {0, 24037, 19297, 2663};   /* ms x 44.1 x 256 */
    const int32_t center = 37255;                     /* 3.30 ms, Q8 */
    uint32_t i, m = mode ? mode : c->pm;
    int32_t tri = m == 3u ? 0 : DEPTH[m] << 8, sin = m == 3u ? DEPTH[3] << 8 : 0, end = mode ? JCH_ON : 0;
    if (!m) {
        for (i = 0; i < n; i++)
            l[i] = r[i] = in[i];
        jch_feed(c, in, n);
        return;
    }
    if (!c->pm) {                                     /* from OFF: this mode's own depth, the filters at the line's value */
        c->on = 0;
        c->tri = tri;
        c->sin = sin;
        c->lp[0][0] = c->lp[0][1] = c->lp[1][0] = c->lp[1][1] = c->buf[(c->w - 146u) & (JCH_LEN - 1u)] << 1;
    }
    for (i = 0; i < n; i++) {
        int32_t x = in[i], tap, lfo, kd, kw;
        c->buf[c->w & (JCH_LEN - 1u)] = x >> 1;
        c->ph += INC[m];
        c->tri += (tri - c->tri) >> JCH_GLIDE;
        c->sin += (sin - c->sin) >> JCH_GLIDE;
        c->on = c->on < end ? (c->on + JCH_FADE < end ? c->on + JCH_FADE : end)
                            : (c->on - JCH_FADE > end ? c->on - JCH_FADE : end);
        lfo = (osc_tri(c->ph) * (c->tri >> 8) + osc_sine(c->ph) * (c->sin >> 8)) >> 15;   /* Q8 samples */
        kd = 16384 - ((16384 - JCH_DRY) * c->on >> 14);
        kw = JCH_WET * c->on >> 14;
        for (tap = 0; tap < 2; tap++) {
            int32_t d = center + (tap ? -lfo : lfo);
            uint32_t di = (uint32_t)d >> 8;
            int32_t f = d & 255;
            int32_t a = c->buf[(c->w - di) & (JCH_LEN - 1u)];
            int32_t b = c->buf[(c->w - di - 1u) & (JCH_LEN - 1u)];
            int32_t wet = (a + (((b - a) * f) >> 8)) << 1;
            c->lp[tap][0] += ((wet - c->lp[tap][0]) >> 5) * 24445 >> 10;   /* ~9.6 kHz (>> 5 first: six loud voices fit) */
            c->lp[tap][1] += ((c->lp[tap][0] - c->lp[tap][1]) >> 5) * 24445 >> 10;
            wet = ((x >> 6) * kd + (c->lp[tap][1] >> 6) * kw) >> 8;   /* (>> 6 first: fits) */
            if (tap)
                r[i] = wet;
            else
                l[i] = wet;
        }
        c->w++;
    }
    c->pm = c->on || mode ? m : 0u;
}
