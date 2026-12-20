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
 * Fixed point as ANALOG: Q15 signals, the stages' coefficient Q16 (1 - its pole, from SVF_G's tan, once a block).
 *
 * Yei Edition (LIVEnPERF Yei Edition, 2026-12-18): ported from LIVEnPERF (branch v20-sounds, firmware/src/eng_ladder.c)
 * to Felucca's engine_t: J-MINI's voice, engine 14 (core.h ENGI_LADDER). The DSP is LIVEnPERF's, unchanged. What
 * LIVEnPERF's host gave it and this one does not: its engine_t's fil_page / color / macro (none here; macro is .knob),
 * UNISON's spread of all three oscillators (voice.c: engines.c yei_uni_spread), the presets' extra parameters
 * (preset_t.x: LADDER_X, set by engines.c yei_preset_x) with their level trims (LIVEnPERF's preset_trim.h folded into
 * P_LEVEL) and its glide times (LIVEnPERF's RATE glide takes GLIDE's time for an octave, Felucca's 0.19 of it: the
 * values here are LIVEnPERF's + 23, the same time). Added for the J-MINI panel: P_ED_FX (unused by Felucca's other
 * engines) is the pulse width, PW (0 = the square, as before; +-63 narrower either way), on PLS. Presets 12..23 are
 * Yei Edition's. */
static const char *const N_LADDER_WAVE[] = {"SAW", "TRI", "SQR", "PLS"};
static const char *const N_LADDER_WAV2[] = {"SAW", "TRI", "SQR", "PLS", "SAW+7", "TRI+7", "SQR+7", "PLS+7",
                                            "SAW+12", "TRI+12", "SQR+12", "PLS+12", "SAW-12", "TRI-12", "SQR-12", "PLS-12",
                                            "SAW+19", "TRI+19", "SQR+19", "PLS+19", "SAW+24", "TRI+24", "SQR+24", "PLS+24"};
static const int8_t LADDER_IV[6] = {0, 7, 12, -12, 19, 24};   /* oscillator 2's interval, semitones (WAV2 >> 2) */

/* Yei 0.2: the CUT knob glides, per voice (q8 in an engine state slot, YEI_CGL a block: a CC jumping the whole range
 * takes ~90 ms). Stepped, a CC's jump of the cutoff at a high resonance rang the filter, a click (J-C80 BRI 20 -> 110
 * at RES 120: 3.4x the sound's own steepest step; tests/yei_click_test.c); a knob (jr106.c jr_glide: 0.22 step a block)
 * never reaches the limit. A fresh note starts at the knob. J-106 has its own (eng_juno.c JUNO_CGL, the 106's) */
#define YEI_CGL 256
static inline int32_t yei_cut_glide(int32_t *st, int32_t knob)
{
    int32_t c = *st + clamp((knob << 8) - *st, -YEI_CGL, YEI_CGL);
    *st = c;
    return c;
}

static void ladder_note_on(track_t *t, voice_t *v)
{
    if (!v->env && !v->env_out)
        v->ph[0] = 0;                                 /* a fresh note: from phase 0 */
    v->ph[1] = v->ph[0] + 0x15555555u;
    v->ph[2] = v->ph[0] + 0x2AAAAAAAu;
    /* the four stages, the fed back output: from 0 on a fresh note only (Yei 0.2: zeroed under a sounding voice, a
     * MONO retrigger or a steal in place, they clicked, tests/yei_click_test.c; voice.c keeps the phases there) */
    if (!v->env && !v->env_out) {
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = 0;
        v->s[5] = t->p[P_E5] << 8;                    /* (yei_cut_glide: from the knob) */
    }
}

/* (Yei Edition) the pulse's shape: the track's SHP, moved by PW (P_ED_FX) when it is set (then kept inside the range) */
static inline int32_t ladder_shape(const track_t *t, const vmod_t *m)
{
    return t->p[P_ED_FX] ? clamp(m->shape + (t->p[P_ED_FX] << 8), 1 << 8, 127 << 8) : m->shape;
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

static void ladder_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t w1 = (uint32_t)p[P_E0] & 3u, w2 = (uint32_t)p[P_E1] & 3u, i;
    int32_t det = p[P_E2], l2 = p[P_E3] * 258, l3 = p[P_E4] * 258;            /* levels Q15 */
    int32_t cut = yei_cut_glide(&v->s[5], p[P_E5]) + m->cutoff + ((64 * (v->pitch16 - 60 * 16)) >> 4);
    int32_t k = p[P_E6] * 15900 / 127;                                        /* EMPH: 0 .. 3.88, Q12 */
    int32_t drv = 4096 + p[P_E7] * 160;                                       /* DRV: 1x .. ~6x, Q12 */
    int32_t comp = 4096 + (k >> 2);                                           /* a quarter of the low end back */
    int32_t d16 = det * 16 / 100, rem = det * 16 - d16 * 100, g, gk, ci;
    uint32_t inc1 = m->inc, inc2, inc3;
    uint32_t pw = 0x80000000u + (uint32_t)((ladder_shape(t, m) - (64 << 8)) << 15);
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
    cut = clamp(cut, 0, 127 << 8);
    ci = cut >> 8;
    g = SVF_G[ci];
    if (ci < 127)
        g += ((SVF_G[ci + 1] - g) * (cut & 255)) >> 8;
    gk = (int32_t)(((uint32_t)g << 16) / (uint32_t)(4096 + g));               /* g / (1 + g), Q16 */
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
    /* name, {WAVE, WAV2, DTN, OSC2, OSC3, CUT, EMPH, DRV}, {A D S R}, fenv, mono (LIVEnPERF's 0..11, as they were;
     * their glide and transpose: LADDER_X). Yei Edition: J-MINI is a mono synth, every preset mono (LEGATO; the stabs
     * and the bell plain MONO, LADDER_X; the eight that were POLY have their LEVEL trims measured again, mono, as
     * tests/yei_engines_test.c LEVELS=1 gives them); LIVEnPERF had FAT BRASS, INIT, SWEEP PAD, FAT STAB in POLY */
    {"Mini Bass", {0, 0, 6, 100, 90, 40, 50, 40}, {0, 64, 70, 20}, 50, 1, FX(0, 0, 0, 4)},                 /* M11 */
    {"Mini Lead", {0, 2, 8, 110, 0, 62, 70, 50}, {2, 70, 110, 30}, 40, 1, FX(0, 0, 26, 20)},
    {"Fat Brass", {0, 0, 12, 127, 60, 46, 30, 30}, {14, 80, 100, 34}, 44, 1, FX(0, 20, 14, 26)},
    {"Init", {0, 0, 8, 100, 0, 70, 30, 20}, {0, 64, 127, 16}, 0, 1, FX(0, 0, 0, 0)},
    /* (LIVEnPERF after 1.2.3, Jim 2026-12-13: more factory sounds; after INIT, so the stored numbers stay) */
    {"Pedal Bass", {0, 2, 0, 100, 80, 30, 20, 30}, {0, 90, 90, 30}, 30, 1, FX(0, 0, 0, 4)},
    {"Rubber Bass", {2, 2, 4, 90, 0, 50, 40, 30}, {0, 50, 40, 16}, 60, 1, FX(0, 0, 0, 4)},
    {"Bounce Bass", {2, 0, 5, 100, 60, 44, 60, 40}, {0, 50, 50, 12}, 60, 1, FX(0, 0, 0, 4)},
    {"Prog Lead", {0, 0, 10, 120, 0, 70, 60, 60}, {4, 80, 110, 40}, 30, 1, FX(0, 0, 30, 24)},
    {"Tri Lead", {1, 1, 3, 100, 0, 80, 40, 10}, {6, 80, 110, 40}, 10, 1, FX(0, 0, 26, 24)},                 /* M21 */
    {"Soft Lead", {1, 2, 6, 80, 0, 56, 20, 10}, {10, 80, 110, 50}, 20, 1, FX(0, 10, 30, 30)},
    {"Sweep Pad", {0, 0, 14, 127, 0, 30, 60, 20}, {80, 100, 110, 90}, 50, 1, FX(0, 20, 20, 56)},
    {"Fat Stab", {0, 0, 12, 127, 80, 56, 30, 40}, {0, 70, 30, 20}, 60, 1, FX(0, 10, 14, 24)},
    /* (Yei Edition: J-MINI's group M, banks 2 and 3; WAV2 = osc 2's wave + 4 x its interval, LADDER_IV) */
    {"Funk Bass", {2, 2, 4, 100, 0, 50, 60, 40}, {0, 50, 30, 14}, 60, 1, FX(0, 0, 0, 4)},
    {"Sub Bass", {1, 13, 0, 90, 100, 40, 10, 10}, {0, 80, 110, 20}, 10, 1, FX(0, 0, 0, 2)},
    {"Acid Ladder", {0, 0, 0, 100, 0, 42, 100, 60}, {0, 50, 20, 12}, 63, 1, FX(0, 0, 20, 6)},
    {"Lucky Lead", {2, 0, 10, 110, 0, 72, 40, 40}, {2, 80, 120, 40}, 20, 1, FX(0, 0, 30, 30)},
    {"Fifth Lead", {0, 4, 0, 100, 0, 70, 50, 40}, {2, 80, 110, 30}, 30, 1, FX(0, 0, 26, 22)},                /* M31 */
    {"Octave Lead", {0, 8, 6, 90, 0, 75, 40, 30}, {2, 80, 110, 34}, 30, 1, FX(0, 0, 26, 22)},
    {"Whistle Ld", {1, 1, 0, 0, 0, 60, 110, 0}, {6, 80, 120, 40}, 10, 1, FX(0, 0, 30, 34)},
    {"Soft Brass", {0, 0, 8, 110, 0, 40, 20, 20}, {30, 90, 90, 40}, 40, 1, FX(0, 20, 12, 30)},
    {"Brass Stab", {0, 0, 10, 127, 60, 44, 30, 40}, {4, 60, 60, 24}, 50, 1, FX(0, 10, 12, 22)},
    {"Hollow Pad", {1, 9, 8, 100, 0, 50, 30, 10}, {70, 100, 110, 90}, 20, 1, FX(0, 40, 20, 60)},
    {"Tine Bell", {2, 18, 0, 90, 0, 100, 20, 0}, {0, 70, 0, 70}, 20, 1, FX(0, 20, 24, 44)},
    {"Zap Bass", {2, 2, 0, 100, 0, 36, 80, 50}, {0, 50, 20, 10}, 63, 1, FX(0, 0, 0, 4)},
};
#define LADDER_GL(g) P_GLIDE + 1, (g) + 23   /* LIVEnPERF's GLIDE g, the same time here (the header above) */
#define LADDER_LV(trim) P_LEVEL + 1, 104 + (trim)   /* LEVEL's default + the trim, 1/2 dB */
/* (Yei Edition) the rest of each preset (LIVEnPERF's preset_t.x): (track parameter id + 1, value) pairs, set after the
 * load by engines.c yei_preset_x. The trims of 0..11 are LIVEnPERF's (preset_trim.h); 12..23 measured the same way
 * (tests/yei_engines_test.c LEVELS=1) */
static const yei_px_t LADDER_X[NELEM(LADDER_PRESETS)] = {
    {{LADDER_GL(20), P_TRANS + 1, -24, LADDER_LV(10)}},          /* MINI BASS */
    {{LADDER_GL(36), LADDER_LV(-3)}},                            /* MINI LEAD */
    {{LADDER_LV(-5)}},                                           /* FAT BRASS (mono: trim measured again) */
    {{LADDER_LV(-4)}},                                           /* INIT */
    {{LADDER_GL(10), P_TRANS + 1, -24, LADDER_LV(1)}},           /* PEDAL BASS */
    {{LADDER_GL(24), P_TRANS + 1, -24, LADDER_LV(18)}},          /* RUBBER BAS */
    {{P_TRANS + 1, -24, LADDER_LV(14)}},                         /* BOUNCE BAS */
    {{LADDER_GL(40), LADDER_LV(-5)}},                            /* PROG LEAD */
    {{LADDER_GL(30), LADDER_LV(2)}},                             /* TRI LEAD */
    {{LADDER_GL(20), LADDER_LV(2)}},                             /* SOFT LEAD */
    {{LADDER_LV(-3)}},                                           /* SWEEP PAD */
    {{P_VOICE + 1, V_MONO, LADDER_LV(5)}},                       /* FAT STAB (MONO: each note again) */
    {{P_TRANS + 1, -24, LADDER_LV(13)}},                         /* FUNK BASS */
    {{P_TRANS + 1, -12, LADDER_LV(1)}},                          /* SUB BASS */
    {{LADDER_GL(30), P_TRANS + 1, -12, LADDER_LV(19)}},           /* ACID LADR */
    {{LADDER_GL(46), P_LD_PIT + 1, 1, P_LRATE + 1, 88, LADDER_LV(-7)}},   /* LUCKY LEAD */
    {{LADDER_GL(30), LADDER_LV(-3)}},                            /* FIFTH LEAD */
    {{LADDER_GL(30), LADDER_LV(-2)}},                            /* OCTAVE LD */
    {{LADDER_GL(36), P_LD_PIT + 1, 1, P_LRATE + 1, 90, LADDER_LV(7)}},   /* WHISTLE LD */
    {{LADDER_LV(-4)}},                                           /* SOFT BRASS */
    {{P_VOICE + 1, V_MONO, LADDER_LV(4)}},                       /* BRASS STAB */
    {{P_LD_FLT + 1, 6, P_LRATE + 1, 50, LADDER_LV(-6)}},         /* HOLLOW PAD */
    {{P_VOICE + 1, V_MONO, LADDER_LV(19)}},                      /* TINE BELL */
    {{P_TRANS + 1, -12, P_ED_PIT + 1, 40, LADDER_LV(14)}},       /* ZAP BASS */
};
#undef LADDER_GL
#undef LADDER_LV

/* (ladder_spread: engines.c yei_uni_spread, Yei Edition: voice.c has moved ph[0] already) */

static const engine_t ENG_LADDER = {
    .name = "LADDER",
    .page_title = {"OSC", "MIX+FLT"},
    .edit = {
        {"WAVE", F_ENUM, 0, 3, 0, N_LADDER_WAVE, 0},
        {"WAV2", F_ENUM, 0, 23, 0, N_LADDER_WAV2, 0},
        {"DTN", F_INT, 0, 127, 8, 0, "ct"},
        {"OSC2", F_PCT, 0, 127, 100, 0, 0},
        {"OSC3", F_PCT, 0, 127, 0, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"EMPH", F_PCT, 0, 127, 30, 0, 0},
        {"DRV", F_PCT, 0, 127, 20, 0, 0},
    },
    .presets = LADDER_PRESETS,
    .npresets = NELEM(LADDER_PRESETS),
    .knob = {P_E5, P_E6, P_ATK, P_REL},
    .note_on = ladder_note_on,
    .render = ladder_render,       /* (keep 0: ladder_note_on keeps the states of a sounding voice itself) */
};

/* (1.1) the ladder for the other classic engines (POLYMOD, DCO, ACID): a stage's coefficient for a cutoff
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
