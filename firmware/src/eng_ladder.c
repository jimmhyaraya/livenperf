/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LADDER (LIVEnPERF 1.1, Jim 2026-12-11: the classic engines; the first one, a prototype to measure the CPU): the
 * classic American monophonic synthesizer's sound. Three band-limited oscillators (the third an octave below), a mixer
 * that saturates (DRV), and a 4-pole (24 dB) transistor ladder low-pass: four one-pole stages, the output fed back
 * (EMPH) through a saturating input stage, so a high EMPH loses some low end and sings (self-oscillates near the top)
 * instead of clipping. The filter's envelope is the track's ENV > FLT, its key tracking fixed (as ANALOG's KTR 64).
 *   WAVE  oscillator 1: SAW, TRI, SQR, PLS (PLS: the track's SHP moves its width)
 *   WAV2  oscillators 2 and 3: the wave (bits 0-1) and, in the bits above (1.4.1, Jim 2026-12-14), oscillator 2's
 *         interval: 0, +7, +12, -12, +19, +24 semitones ("SAW+7" .. "PLS+24"; 0..3 as before)
 *   DTN   oscillator 2 above 1, in cents (3 a little below its octave down, by half of it)
 *   OSC2  oscillator 2's level; OSC3 oscillator 3's (an octave down)
 *   CUT   the ladder's cutoff; EMPH its resonance (emphasis); DRV the mixer's drive
 * Fixed point as ANALOG: Q15 signals, the stages' coefficient Q16 (1 - its pole, from SVF_G's tan, once a block). */
static const char *const N_LADDER_WAVE[] = {"SAW", "TRI", "SQR", "PLS"};
static const char *const N_LADDER_WAV2[] = {"SAW", "TRI", "SQR", "PLS", "SAW+7", "TRI+7", "SQR+7", "PLS+7",
                                            "SAW+12", "TRI+12", "SQR+12", "PLS+12", "SAW-12", "TRI-12", "SQR-12", "PLS-12",
                                            "SAW+19", "TRI+19", "SQR+19", "PLS+19", "SAW+24", "TRI+24", "SQR+24", "PLS+24"};
#include "hq_ladder.c"         /* (HQ, targets with LNP_HQ) the same voice, oversampled */
static const int8_t LADDER_IV[6] = {0, 7, 12, -12, 19, 24};   /* oscillator 2's interval, semitones (WAV2 >> 2) */

static void ladder_note_on(track_t *t, voice_t *v)
{
    (void)t;
    if (!v->env && !v->env_out)
        v->ph[0] = 0;                                 /* a fresh note: from phase 0 */
    v->ph[1] = v->ph[0] + 0x15555555u;
    v->ph[2] = v->ph[0] + 0x2AAAAAAAu;
    if (!v->env && !v->env_out)                       /* (2.4, Auditor: cleared in a sounding voice they were a click) */
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = 0;   /* the four stages, the fed back output */
    HQ_LAD_FRESH(t, v);
}

static inline int32_t ladder_osc(uint32_t w, uint32_t ph, uint32_t inc, uint32_t pw)
{
    switch (w) {
    case 1:
        return osc_tri(ph);
    case 2:
        return osc_pulse(ph, inc, 0x80000000u);
    case 3:
        return osc_pulse(ph, inc, pw);
    default:
        return osc_saw(ph, inc);
    }
}

/* (1.1) the ladder for the other classic engines (POLYMOD, DCO, ACID), LADDER too: a stage's coefficient for a cutoff
 * (0..127 << 8: g / (1 + g), Q16, from SVF_G's tan) and one TPT one-pole stage of it */
static inline int32_t lad_gk(int32_t cut)
{
    int32_t ci, g;
    cut = clamp(cut, 0, 127 << 8);
    ci = cut >> 8;
    g = SVF_G[ci];
    if (ci < 127)
        g += ((SVF_G[ci + 1] - g) * (cut & 255)) >> 8;
    return (int32_t)(((uint32_t)g << 16) / (uint32_t)(4096 + g));
}
/* the feedback (Q12) the ladder bears before it sings: its loop is a sample late, so less and less as the cutoff opens (gk
 * in steps of 1/16; 4.0 closed, 1.0 open), 5 % under (2.4, ACID's; 2.5, QA: LADDER's and the other four's: MINI LEAD from
 * CUT 86, PROG LEAD 94, SWEEP PAD 102 whistled at 11 kHz at full level). k, held under it, once a block */
static const int16_t LAD_KM[17] = {
    15565, 13775, 12296, 11051, 9961, 9028, 8249, 7549, 6926,
    6382, 5876, 5448, 5097, 4747, 4436, 4164, 3891};
static inline int32_t lad_k(int32_t k, int32_t gk)
{
    int32_t a = gk >> 12, km = LAD_KM[a] + (((LAD_KM[a + 1] - LAD_KM[a]) * (gk & 4095)) >> 12);
    return k < km ? k : km;
}

static void ladder_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t w1 = (uint32_t)p[P_E0] & 3u, w2 = (uint32_t)p[P_E1] & 3u, i;
    int32_t det = p[P_E2], l2 = p[P_E3] * 258, l3 = p[P_E4] * 258;            /* levels Q15 */
    int32_t cut = (p[P_E5] << 8) + m->cutoff + ((64 * (v->pitch16 - 60 * 16)) >> 4);
    int32_t k = p[P_E6] * 15900 / 127;                                        /* EMPH: 0 .. 3.88, Q12 */
    int32_t drv = 4096 + p[P_E7] * 160;                                       /* DRV: 1x .. ~6x, Q12 */
    int32_t d16 = det * 16 / 100, rem = det * 16 - d16 * 100, gk, comp;
    uint32_t inc1 = m->inc, inc2, inc3;
    uint32_t pw = 0x80000000u + (uint32_t)((m->shape - (64 << 8)) << 15);
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];                 /* state in locals: out[] may alias v->s[] */
    int32_t s1 = v->s[0], s2 = v->s[1], s3 = v->s[2], s4 = v->s[3], y4 = v->s[4];
    inc2 = pitch_inc((uint32_t)clamp(m->pitch16 + d16 + LADDER_IV[((uint32_t)p[P_E1] >> 2) % 6u] * 16, 0, 2047));
    inc2 += (uint32_t)((int32_t)(inc2 >> 12) * (rem * 2367 / 16000));
    inc3 = pitch_inc((uint32_t)clamp(m->pitch16 - 192 - (d16 >> 1), 0, 2047));
    if (m->fine) {
        inc2 += (uint32_t)((int32_t)(inc2 >> 12) * m->fine);
        inc3 += (uint32_t)((int32_t)(inc3 >> 12) * m->fine);
    }
    if (!det && p[P_E1] < 4)
        inc2 = inc1;
    gk = lad_gk(cut);
    k = lad_k(k, gk);
    comp = 4096 + (k >> 2);                                                   /* a quarter of the low end back */
    HQ_LAD_RENDER(t, v, n, m, inc1, inc2, inc3, pw, cut, k, comp, drv);       /* (HQ: here instead, or beside it in a fade) */
    for (i = 0; i < n; i++) {
        int32_t s = ladder_osc(w1, ph0, inc1, pw) >> 1, x, vv;
        if (l2)
            s += mulq15(ladder_osc(w2, ph1, inc2, pw), l2) >> 1;
        if (l3)
            s += mulq15(ladder_osc(w2, ph2, inc3, pw), l3) >> 1;
        ph0 += inc1;
        ph1 += inc2;
        ph2 += inc3;
        s = softclip((s * drv) >> 12);                                       /* the mixer, driven */
        x = softclip(((s * comp) >> 12) - ((k * y4) >> 12));                 /* the input stage: EMPH fed back */
        vv = mulq16(x - s1, (uint32_t)gk);                                    /* four one-pole stages (TPT) */
        x = vv + s1;
        s1 = x + vv;
        vv = mulq16(x - s2, (uint32_t)gk);
        x = vv + s2;
        s2 = x + vv;
        vv = mulq16(x - s3, (uint32_t)gk);
        x = vv + s3;
        s3 = x + vv;
        vv = mulq16(x - s4, (uint32_t)gk);
        y4 = vv + s4;
        s4 = y4 + vv;
        out[i] += mulq15(mulq15(y4, amp_at(m, i)), VOICE_FS) << 1;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->ph[2] = ph2;
    v->s[0] = s1;
    v->s[1] = s2;
    v->s[2] = s3;
    v->s[3] = s4;
    v->s[4] = y4;
}

static const preset_t LADDER_PRESETS[] = {
    /* name, {WAVE, WAV2, DTN, OSC2, OSC3, CUT, EMPH, DRV}, {A D S R}, fenv, mono */
    {"MINI BASS", {0, 0, 6, 100, 90, 40, 50, 40}, {0, 64, 70, 20}, 50, 1, FX(0, 0, 0, 0), XP(P_GLIDE + 1, 20, P_TRANS + 1, -24)},
    {"MINI LEAD", {0, 2, 8, 110, 0, 62, 70, 50}, {2, 70, 110, 30}, 40, 1, FX(0, 0, 7, 5), XP(P_GLIDE + 1, 62)},
    {"FAT BRASS", {0, 0, 12, 127, 60, 46, 30, 30}, {14, 80, 100, 34}, 44, 0, FX(0, 20, 0, 5)},
    {"INIT", {0, 0, 8, 100, 0, 70, 30, 20}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    /* (LIVEnPERF after 1.2.3, Jim 2026-12-13: more factory sounds; after INIT, so the stored numbers stay) */
    {"PEDAL BASS", {0, 2, 0, 100, 80, 30, 20, 30}, {0, 90, 90, 30}, 30, 1, FX(0, 0, 0, 0), XP(P_GLIDE + 1, 10, P_TRANS + 1, -24)},
    {"RUBBER BAS", {2, 2, 4, 90, 0, 50, 40, 30}, {0, 50, 40, 16}, 60, 1, FX(0, 0, 0, 0), XP(P_GLIDE + 1, 24, P_TRANS + 1, -24)},
    {"BOUNCE BAS", {2, 0, 5, 100, 60, 44, 60, 40}, {0, 50, 50, 12}, 60, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -24)},
    {"PROG LEAD", {0, 0, 10, 120, 0, 70, 60, 60}, {4, 80, 110, 40}, 30, 1, FX(0, 0, 9, 5), XP(P_GLIDE + 1, 64)},
    {"TRI LEAD", {1, 1, 3, 100, 0, 80, 40, 10}, {6, 80, 110, 40}, 10, 1, FX(0, 0, 7, 5), XP(P_GLIDE + 1, 60)},
    {"SOFT LEAD", {1, 2, 6, 80, 0, 56, 20, 10}, {10, 80, 110, 50}, 20, 1, FX(0, 10, 9, 5), XP(P_GLIDE + 1, 62)},
    {"SWEEP PAD", {0, 0, 14, 127, 0, 30, 60, 20}, {80, 100, 110, 90}, 50, 0, FX(0, 20, 0, 14)},
    {"FAT STAB", {0, 0, 12, 127, 80, 56, 30, 40}, {0, 70, 30, 20}, 60, 0, FX(0, 10, 0, 5)},
};

static void ladder_spread(track_t *t, voice_t *v, uint32_t r)
{
    v->ph[0] += r;
    v->ph[1] += uni_turns(r, v->pitch16, t->p[P_E2] * 16 / 100);
    v->ph[2] += r >> 1;
}

static const engine_t ENG_LADDER = {
    "LADDER", {"OSC", "MIX+FLT"},
    {
        {"WAVE", F_ENUM, 0, 3, 0, N_LADDER_WAVE, 0},
        {"WAV2", F_ENUM, 0, 23, 0, N_LADDER_WAV2, 0},
        {"DTN", F_INT, 0, 127, 8, 0, "ct"},
        {"OSC2", F_PCT, 0, 127, 100, 0, 0},
        {"OSC3", F_PCT, 0, 127, 0, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"EMPH", F_PCT, 0, 127, 30, 0, 0},
        {"DRV", F_PCT, 0, 127, 20, 0, 0},
    },
    LADDER_PRESETS, sizeof(LADDER_PRESETS) / sizeof(LADDER_PRESETS[0]), 1, ladder_note_on, ladder_render,
    0xFC60, {P_E5, P_E6, P_ATK, P_REL}, 0, 0, 0,
};

static inline int32_t lad_tpt(int32_t x, int32_t *s, int32_t gk)
{
    int32_t v = mulq16(x - *s, (uint32_t)gk), y = v + *s;
    *s = y + v;
    return y;
}
/* the four stages with the output fed back by k (Q12) through a saturating input stage; st[0..3] the stages,
 * st[4] the last output */
static inline int32_t lad4(int32_t x, int32_t *st, int32_t gk, int32_t k)
{
    int32_t y = softclip(x - ((k * st[4]) >> 12));
    y = lad_tpt(y, &st[0], gk);
    y = lad_tpt(y, &st[1], gk);
    y = lad_tpt(y, &st[2], gk);
    y = lad_tpt(y, &st[3], gk);
    st[4] = y;
    return y;
}
