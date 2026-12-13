/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya
 * bbd_juno: Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab), from Jr-106's juno_chorus.c; derived from
 * Ultramaster KR-106 (GPL-3.0), Copyright (C) Karl LaRocca, David Mansfield */
/* The bucket-brigade effects of the classic engines (LIVEnPERF 1.1), on a part's mono block after its voices
 * (engine_t.post), its line in the part's engine arena (eng_arena_t.bbd):
 *   CHORUS (DCO): the Juno-106's, I, II, I+II (bbd_juno, after 1.2.3: Jr-106's; 1.1's own one-line chorus is gone).
 *   ENSEMBLE (STRINGS): the string machine's: three reads of the line, their LFOs a third of a turn apart, each the
 *     sum of a slow sweep (0.63 Hz) and a fast one (5.9 Hz), averaged: the chorus of many bows.
 * Linear interpolation between the line's samples; the LFOs are integer phases (Q32 a turn), stepped once a block
 * and interpolated across it. Stored >> 3 (int16): the part's block holds up to 8 voices of VOICE_FS. */
#define BBD_LEN 1024u                    /* ~23 ms */
#define BBD_HZ(f) ((uint32_t)((f) * 4294967296.0 / FS))
typedef struct {
    int16_t line[BBD_LEN];
    uint32_t w, ph[2];
    int32_t lp, lp2;                     /* the BBD's top roll-off (lp2: the Juno chorus's second pole) */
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
/* (after 1.2.3, Jim 2026-12-13) the DCO's chorus: the Juno-106's two MN3009 lines, from Jr-106's juno_chorus.c
 * (Copyright (C) 2026 Fabio Lopes Music, GPL-3.0-only; the KR-106's constants measured on hardware, Ultramaster
 * KR-106, GPL-3.0, Karl LaRocca and David Mansfield): a centre delay of 3.30 ms; I a triangle at 0.514 Hz, +-2.13 ms;
 * II a triangle at 0.842 Hz, +-1.71 ms; I+II a sine at 7.85 Hz, +-0.236 ms; the two lines' LFOs in opposition, the wet
 * through a 2-pole low-pass at ~9.6 kHz, each side 0.43 dry + 0.63 wet. The 106 puts one line left and one right; a
 * part here is mono until its PAN, so it gets the two lines averaged (the stereo width is not there), +4.7 dB: their
 * opposite sweeps cancel some of the top, and so a sound's level barely moves with CHOR on or off (the two sides
 * summed, +6 dB, made a bass 3 dB louder with it on). */
static void bbd_juno(bbd_t *b, int32_t *out, uint32_t n, uint32_t mode)
{
    static const uint32_t INC[4] = {0, 50059u, 82002u, 764528u};   /* 2^32 / FS x Hz */
    static const int32_t DEPTH[4] = {0, 24037, 19297, 2663};       /* samples, Q8 */
    const int32_t center = 37255;                                  /* 3.30 ms, Q8 */
    uint32_t i, w = b->w, ph = b->ph[0], inc = INC[mode & 3u];
    int32_t dep = DEPTH[mode & 3u], lp = b->lp, lp2 = b->lp2;
    for (i = 0; i < n; i++) {
        int32_t x = out[i], lfo, m, wet;
        b->line[w & (BBD_LEN - 1u)] = (int16_t)clamp(x >> 3, -32768, 32767);
        ph += inc;
        lfo = (mode & 3u) == 3u ? osc_sine(ph) : osc_tri(ph);
        m = (lfo * dep) >> 15;
        wet = (bbd_read(b, w, center + m) + bbd_read(b, w, center - m)) >> 1;
        lp += ((wet - lp) >> 5) * 24445 >> 10;                     /* ~9.6 kHz, two poles */
        lp2 += ((lp - lp2) >> 5) * 24445 >> 10;
        out[i] = ((x >> 6) * 24323 + (lp2 >> 6) * 35426) >> 9;    /* 0.74 dry + 1.08 wet: CHOR on about as loud as off */
        w++;
    }
    b->w = w;
    b->ph[0] = ph;
    b->lp = lp;
    b->lp2 = lp2;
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
