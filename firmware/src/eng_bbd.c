/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The bucket-brigade effects of the classic engines (LIVEnPERF 1.1), on a part's mono block after its voices
 * (engine_t.post), its line in the part's engine arena (eng_arena_t.bbd):
 *   CHORUS (DCO): the 80s polysynth's chorus. One short line read at a point a triangle LFO moves: I slow and wide
 *     (0.5 Hz), II a little faster (0.83 Hz), I+II fast and narrow (a shimmer, 8 Hz); the wet half as loud as the dry
 *     and summed with it (mono: the part is panned after it), the BBD's top rolled off (a one-pole at ~9 kHz).
 *   ENSEMBLE (STRINGS): the string machine's: three reads of the line, their LFOs a third of a turn apart, each the
 *     sum of a slow sweep (0.63 Hz) and a fast one (5.9 Hz), averaged: the chorus of many bows.
 * Linear interpolation between the line's samples; the LFOs are integer phases (Q32 a turn), stepped once a block
 * and interpolated across it. Stored >> 3 (int16): the part's block holds up to 8 voices of VOICE_FS. */
#define BBD_LEN 1024u                    /* ~23 ms */
#define BBD_HZ(f) ((uint32_t)((f) * 4294967296.0 / FS))
typedef struct {
    int16_t line[BBD_LEN];
    uint32_t w, ph[2];
    int32_t lp;                          /* the BBD's top roll-off */
} bbd_t;

static inline int32_t mulq15l(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 15); }   /* (a part's sum) */
static inline int32_t bbd_tri(uint32_t ph)       /* 0 .. 65535 */
{
    return (int32_t)((ph & 0x80000000u) ? ~ph : ph) >> 15;
}
static inline int32_t bbd_read(const bbd_t *b, uint32_t w, int32_t d8)   /* d8: samples back, Q8 */
{
    uint32_t i = (uint32_t)(d8 >> 8), f = (uint32_t)d8 & 255u;
    int32_t a = b->line[(w - i) & (BBD_LEN - 1u)], c = b->line[(w - i - 1u) & (BBD_LEN - 1u)];
    return (a * 256 + (c - a) * (int32_t)f) >> 5;  /* back to the block's scale (<< 3) */
}
/* mode 0 OFF, 1 I, 2 II, 3 I+II; depth 0..127 (wet level) */
static void bbd_chorus(bbd_t *b, int32_t *out, uint32_t n, uint32_t mode, int32_t depth)
{
    static const uint32_t RATE[4] = {0, BBD_HZ(0.513), BBD_HZ(0.863), BBD_HZ(8.0)};
    static const int32_t D0[4] = {0, 74 << 8, 74 << 8, 80 << 8}, DW[4] = {0, 160 << 8, 160 << 8, 22 << 8};  /* 1.7 .. 5.3 ms */
    uint32_t i, w = b->w, inc = RATE[mode & 3u], ph = b->ph[0];
    int32_t wet = depth * 129, lp = b->lp;
    for (i = 0; i < n; i++) {
        int32_t x = out[i], y, d;
        b->line[w & (BBD_LEN - 1u)] = (int16_t)clamp(x >> 3, -32768, 32767);
        d = D0[mode & 3u] + (int32_t)(((int64_t)DW[mode & 3u] * bbd_tri(ph)) >> 16);
        y = bbd_read(b, w, d);
        lp += (y - lp) >> 1;                         /* (~9 kHz) */
        out[i] = x - (x >> 2) + mulq15l(lp, wet);
        ph += inc;
        w++;
    }
    b->w = w;
    b->ph[0] = ph;
    b->lp = lp;
}
/* depth 0..127, speed 0..127 (the slow sweep 0.3 .. 1.2 Hz; the fast one 10 x it) */
static void bbd_ensemble(bbd_t *b, int32_t *out, uint32_t n, int32_t depth, int32_t speed)
{
    uint32_t i, k, w = b->w, slow = BBD_HZ(0.3) + (uint32_t)speed * (BBD_HZ(0.9) / 127u), fast = slow * 9u + slow / 3u;
    uint32_t s0 = b->ph[0], f0 = b->ph[1];
    int32_t wet = depth * 86, lp = b->lp;               /* (the three taps' sum: a third each) */
    for (i = 0; i < n; i++) {
        int32_t x = out[i], acc = 0;
        b->line[w & (BBD_LEN - 1u)] = (int16_t)clamp(x >> 3, -32768, 32767);
        for (k = 0; k < 3u; k++) {
            uint32_t o = k * 0x55555555u;
            int32_t d = (220 << 8) + ((bbd_tri(s0 + o) * 3) >> 2) + (bbd_tri(f0 + o) >> 4);   /* 5 .. 9.4 ms, + 0.4 ms fast */
            acc += bbd_read(b, w, d);
        }
        lp += (acc - lp) >> 1;
        out[i] = x - (mulq15l(x, wet) >> 1) + mulq15l(lp, wet);
        s0 += slow;
        f0 += fast;
        w++;
    }
    b->w = w;
    b->ph[0] = s0;
    b->ph[1] = f0;
    b->lp = lp;
}
