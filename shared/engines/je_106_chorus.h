/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF Yei Edition: the mix's gains, the switching)
 * Derived from Ultramaster KR-106 (GPL-3.0), Copyright (C) Karl LaRocca, David Mansfield
 * J-106 (shared/engines, README.md): the Juno-106 chorus (two MN3009 BBDs), fixed point. The KR-106's constants (measured on hardware):
 *   centre delay 3.30 ms; I: triangle 0.514 Hz, +-2.13 ms; II: triangle 0.842 Hz, +-1.71 ms;
 *   I+II: sine 7.85 Hz, +-0.236 ms. Two lines with their LFOs in opposition: left = dry + line 0,
 *   right = dry + line 1. The wet goes through a 2-pole low-pass at ~9.6 kHz (the BBD's filter). Mono in (the sum of
 *   the voices), stereo out.
 * The mix (Yei 0.6.1, JJ: the chorus made a preset quieter, on the original it is louder): the original's output stage
 * adds the wet to a dry signal that stays: OFF 1, ON 0.863 dry + 1.257 wet (measured on hardware, the KR-106's). Until
 * 0.6 it was that over 2: the presets 3 dB quieter with the chorus on, on average; now 3 dB louder (the J Edition's yei_chorus_test.c).
 * By the service manual (Yei 0.6.4, `hw`; sounds saved before keep the one above): II sweeps as far as I (the switch
 * changes the speed alone), nothing touches the dry (1, + 1.205 wet: 47K / 39K), and the four 2-pole filters around
 * each BBD, here two in front of the line, once for both sides: 7328 Hz Q 0.49 and 9166 Hz Q 1.16 (within 0.1 dB of the
 * circuit's to 13 kHz, the line's interpolation counted). */
#ifndef JE_106_CHORUS_H
#define JE_106_CHORUS_H
#define JCH_LEN 512u                                  /* > 5.43 ms at 44.1 kHz (240 samples) */
#define JCH_DRY 14139                                 /* Q14 */
#define JCH_WET 20595
#define JCH_WET_HW 19743
#define JCH_ON 16384                                  /* the wet's share w, whole */
#define JCH_FADE 24                                   /* .. a sample: 683 samples, 15 ms from OFF to ON and back */
#define JCH_GLIDE 9                                   /* another mode's depth: a 512th of the way a sample (~12 ms) */
typedef struct {
    int32_t buf[JCH_LEN];                             /* (32 bits: six loud voices summed never clip the line) */
    uint32_t w, ph;
    int32_t lp[6];                                    /* the wet's filters: per side two poles, or by the manual the
                                                       * line's input and its two sections' last two values */
    uint32_t pm;                                      /* the mode that sounds: after OFF the last one until it is faded
                                                       * out, then 0 (the host runs the chorus while it is not 0) */
    int32_t on, tri, sin;                             /* the wet's share; the LFOs' depths now, Q8 samples << 8 */
} juno_chorus_t;

/* chorus OFF: only the line written, so switching it on reads the sound's last ms */
static __attribute__((noinline)) void jch_feed(juno_chorus_t *c, const int32_t *in, uint32_t n)
{
    uint32_t i, w = c->w;
    for (i = 0; i < n; i++)
        c->buf[w++ & (JCH_LEN - 1u)] = in[i] >> 1;
    c->w = w;
}

/* the block into the line, through the filters in front of it (Q14; both poles pairs at 44.1 kHz) */
static void jch_line(juno_chorus_t *c, const int32_t *in, uint32_t n)
{
    int32_t z0 = c->lp[0], z1 = c->lp[1], z2 = c->lp[2], z3 = c->lp[3], z4 = c->lp[4], z5 = c->lp[5];
    uint32_t i, w = c->w;
    for (i = 0; i < n; i++) {
        int32_t x = in[i];
        int32_t a = (int32_t)(((int64_t)2164 * (x + 2 * z0 + z1) + (int64_t)8752 * z2 - (int64_t)1025 * z3 + 8192) >> 14);
        int32_t y = (int32_t)(((int64_t)4271 * (a + 2 * z2 + z3) + (int64_t)6058 * z4 - (int64_t)6757 * z5 + 8192) >> 14);
        z1 = z0, z0 = x;
        z3 = z2, z2 = a;
        z5 = z4, z4 = y;
        c->buf[w++ & (JCH_LEN - 1u)] = y >> 1;
    }
    c->lp[0] = z0, c->lp[1] = z1, c->lp[2] = z2, c->lp[3] = z3, c->lp[4] = z4, c->lp[5] = z5;
}

/* mode: 0 off, 1 I, 2 II, 3 I+II. Nothing steps when it changes with notes sounding (the pads): OFF <-> ON the wet comes
 * in over the dry and goes out in 15 ms; I <-> II <-> I+II the LFOs' depths glide. l (or r) may be in itself */
static void juno_chorus(juno_chorus_t *c, uint32_t mode, uint32_t hw, const int32_t *in, int32_t *l, int32_t *r, uint32_t n)
{
    /* the LFO's increment (2^32 / FS x Hz) and the depth in samples, Q8 */
    static const uint32_t INC[4] = {0, 50059u, 82002u, 764528u};
    static const int32_t DEPTH[4] = {0, 24037, 19297, 2663};   /* ms x 44.1 x 256 */
    const int32_t center = 37255;                     /* 3.30 ms, Q8 */
    uint32_t i, m = mode ? mode : c->pm;
    int32_t tri = m == 3u ? 0 : DEPTH[hw && m ? 1u : m] << 8, sin = m == 3u ? DEPTH[3] << 8 : 0, end = mode ? JCH_ON : 0;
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
        for (i = 0; i < 6u; i++)
            c->lp[i] = hw ? in[0] : c->buf[(c->w - 146u) & (JCH_LEN - 1u)] << 1;
    }
    /* the whole block into the line first: the taps read from 51 to 242 samples back, so none reads what a later sample wrote */
    if (hw)
        jch_line(c, in, n);
    else {
        jch_feed(c, in, n);
        c->w -= n;
    }
    {
        int32_t on = c->on, ct = c->tri, cs = c->sin;
        uint32_t w = c->w, ph = c->ph;
        /* the depths and the wet's share, moving or at rest (it stays so for the block) */
        int32_t mv = (on ^ end) | ((tri - ct) >> JCH_GLIDE) | ((sin - cs) >> JCH_GLIDE);
        int32_t kd = 0, kw = 0;
        for (i = 0; i < n; i++, w++) {
            int32_t x = in[i], lfo, tap;
            ph += INC[m];
            if (mv || !i) {
                ct += (tri - ct) >> JCH_GLIDE;
                cs += (sin - cs) >> JCH_GLIDE;
                on = on < end ? (on + JCH_FADE < end ? on + JCH_FADE : end) : (on - JCH_FADE > end ? on - JCH_FADE : end);
                kd = 16384 - ((16384 - JCH_DRY) * on >> 14);
                kw = (hw ? JCH_WET_HW : JCH_WET) * on >> 14;
            }
            lfo = (osc_tri(ph) * (ct >> 8) + (cs >> 8 ? osc_sine(ph) * (cs >> 8) : 0)) >> 15;   /* Q8 samples */
            for (tap = 0; tap < 2; tap++) {
                int32_t d = center + (tap ? -lfo : lfo);
                uint32_t di = w - ((uint32_t)d >> 8);
                int32_t f = d & 255;
                int32_t a = c->buf[di & (JCH_LEN - 1u)];
                int32_t b = c->buf[(di - 1u) & (JCH_LEN - 1u)];
                int32_t wet = (a + (((b - a) * f) >> 8)) << 1;
                /* (LIVEnPERF 2.6, Jim on the FM-1: in 64 bits, rounded. >> 6 first left both in steps of 64: a hiss, -53 dB under
                 * full scale at any level, bare as a note died) */
                if (hw)                                /* (the dry whole: the wet alone in 64 bits) */
                    wet = x + (int32_t)(((int64_t)wet * kw + 8192) >> 14);
                else {
                    int32_t *z = c->lp + 2 * tap;
                    z[0] += ((wet - z[0]) >> 5) * 24445 >> 10;   /* ~9.6 kHz (>> 5 first: six loud voices fit) */
                    z[1] += ((z[0] - z[1]) >> 5) * 24445 >> 10;
                    wet = (int32_t)(((int64_t)x * kd + (int64_t)z[1] * kw + 8192) >> 14);
                }
                if (tap)
                    r[i] = wet;
                else
                    l[i] = wet;
            }
        }
        c->on = on, c->tri = ct, c->sin = cs, c->w = w, c->ph = ph;
    }
    c->pm = c->on || mode ? m : 0u;
}
#endif
