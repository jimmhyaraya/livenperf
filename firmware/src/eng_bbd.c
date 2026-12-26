/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The bucket-brigade effects of the classic engines (LIVEnPERF 1.1), on a part's mono block after its voices
 * (engine_t.post), its line in the part's engine arena (eng_arena_t.bbd):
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
/* (Jim 2026-12-13: the chorus in stereo) a part's block is mono until its PAN: what an engine makes in stereo (the J-106's chorus,
 * eng_dco.c dco_post; WHEEL's rotary, below) goes there averaged, the sides' half difference into the part's side channel
 * (bbd_side), which fx.c adds to the left and takes from the right after the part's LEVEL, MUTE and PAN (lnp_side_of,
 * lnp_side_mix). A mono sum (the SMK's speaker, a mono cable) cancels the side */
#define BBD_NSIDE 4u                                  /* NTRK */
static int32_t bbd_side[BBD_NSIDE][CTL];
static uint8_t bbd_side_on[BBD_NSIDE];               /* this block's side written (dco_post), read once (lnp_side_of) */
/* LIVEnPERF 2.2 (Jim: no click from a value turned live). Off, the line goes on taking the part's sound (bbd_feed):
 * an ensemble turned on reads what was played, not what was left in the line when it went off (a burst of an old sound,
 * a step) */
static void bbd_feed(bbd_t *b, const int32_t *out, uint32_t n)
{
    uint32_t i, w = b->w;
    for (i = 0; i < n; i++, w++)
        b->line[w & (BBD_LEN - 1u)] = (int16_t)clamp(out[i] >> 3, -32768, 32767);
    b->w = w;
}
/* (2.5, Jim 2026-12-22) the organ's rotary in stereo: the part's sound after its DIST, INSERT, SLICER and FILTER, each
 * rotor's half swung left and right (shared/engines/je_organ.c organ_side) */
static int32_t drw_last[BBD_NSIDE];                  /* its last sample: another engine takes it to 0 over a block (lnp_side_of) */
static const int32_t *drw_side(const track_t *t, const int32_t *b)
{
    uint32_t ti = (uint32_t)(t - trk) % BBD_NSIDE;
    int on = organ_side(t, b, bbd_side[ti]);
    drw_last[ti] = on ? bbd_side[ti][CTL - 1u] : 0;
    return on ? bbd_side[ti] : 0;
}
/* fx.c mix_part_run: the part's side channel for this block, or 0 (none written, or the part runs it through what is
 * mono: DIST, the INSERT, the SLICER, its FILTER, which would leave the side unprocessed: then the mono chorus) */
static uint8_t bbd_side_mono[BBD_NSIDE];              /* LIVEnPERF 2.2: the last side written went mono (2), not (1) */
static const int32_t *bbd_side_of(const track_t *t)
{
    uint32_t ti = (uint32_t)(t - trk) % BBD_NSIDE, i, mono;
    const int16_t *p = t->p;
    int32_t *sd = bbd_side[ti];
    if (!bbd_side_on[ti])
        return 0;
    bbd_side_on[ti] = 0;
    mono = (t->engine != ENGI_DCO && !(LNP_OBX_SIDE && t->engine == ENGI_OBX)) || p[P_DIST] || p[P_ITYPE] || t->ins_run || p[P_SLCR] || p[P_TFLT];
    if (bbd_side_mono[ti] && mono + 1u != bbd_side_mono[ti]) {   /* (LIVEnPERF 2.2) DIST, the INSERT, the SLICER or the FILTER
                                                         * turned on or off: the side out or in over the block (it was
                                                         * a step) */
        bbd_side_mono[ti] = (uint8_t)(mono + 1u);
        for (i = 0; i < CTL; i++)
            sd[i] = (sd[i] * (int32_t)(mono ? CTL - 1u - i : i + 1u)) >> CTL_LOG2;
        return sd;
    }
    bbd_side_mono[ti] = (uint8_t)(mono + 1u);
    return mono ? 0 : sd;
}
static const int32_t *lnp_side_of(const track_t *t, const int32_t *b)   /* b: the part's block, to its LEVEL */
{
    uint32_t ti = (uint32_t)(t - trk) % BBD_NSIDE, i;
    int32_t *sd = bbd_side[ti], w = drw_last[ti];
    const int32_t *s;
    if (!t->mix_on)
        drw_last[ti] = w = 0;                            /* (the part was silent) */
    if (ORG_IS(t->engine))
        return drw_side(t, b);
    s = bbd_side_of(t);
    if (!w)
        return s;
    drw_last[ti] = 0;                                    /* (2.5, Auditor L1: from WHEEL to another engine as it sounds) */
    for (i = 0; i < CTL; i++)
        sd[i] = (s ? sd[i] : 0) + ((w * (int32_t)(CTL - 1u - i)) >> CTL_LOG2);
    return sd;
}
/* (2.7, SV26-08) fx.c mix_part_run, the part MUTEd: the rotary's split is not run, from rest after it */
static inline __attribute__((always_inline)) void lnp_side_rest(const track_t *t)
{
    if (ORG_IS(t->engine))
        ORGAN_MEM(t)->t.xlp = 0;
}
/* one sample of it, as the part's: the LEVEL lv (Q12), the MUTE / duck g (Q12 once under 32767), the PAN's gl / gr */
static inline void lnp_side_mix(int32_t *l, int32_t *r, int32_t s, int32_t lv, int32_t g, int32_t gl, int32_t gr)
{
    s = MULQ12R(s, lv, 2);
    if (g < 32767)
        s = MULQ12R(s, g, 4);
    *l += (s * (gl >> 4) + 128) >> 8;
    *r -= (s * (gr >> 4) + 128) >> 8;
}
/* depth 0..127, speed 0..127 (the slow sweep 0.3 .. 1.2 Hz; the fast one 10 x it) */
static void bbd_ensemble(bbd_t *b, int32_t *out, uint32_t n, int32_t depth, int32_t speed, int32_t depth0)
{
    uint32_t i, k, w = b->w, slow = BBD_HZ(0.3) + (uint32_t)speed * (BBD_HZ(0.9) / 127u), fast = slow * 9u + slow / 3u;
    uint32_t s0 = b->ph[0], f0 = b->ph[1];
    int32_t wet = depth * 86, lp = b->lp;               /* (the three taps' sum: a third each) */
    pe_rmp_t rw;                                        /* (LIVEnPERF 2.2: ENS moved, from depth0's wet: a ramp) */
    pe_rmp(&rw, depth0 * 86, wet);
    for (i = 0; i < n; i++) {
        int32_t x = out[i], acc = 0;
        b->line[w & (BBD_LEN - 1u)] = (int16_t)clamp(x >> 3, -32768, 32767);
        for (k = 0; k < 3u; k++) {
            uint32_t o = k * 0x55555555u;
            int32_t d = (220 << 8) + ((bbd_tri(s0 + o) * 3) >> 2) + (bbd_tri(f0 + o) >> 4);   /* 5 .. 9.4 ms, + 0.4 ms fast */
            acc += bbd_read(b, w, d);
        }
        lp += (acc - lp) >> 1;
        wet = pe_rmp_next(&rw);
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
