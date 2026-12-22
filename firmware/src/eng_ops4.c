/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* OPS4: four-operator FM (LIVEnPERF after 1.2.3, Jim 2026-12-13: SLOOP's DIGITAL back, its own name and sounds; a new
 * engine number, DIGITAL's (1) stays retired: what named it keeps going to its nearest sound, lnp_retired). */
/* Four sine operators, eight classic 4-operator algorithms (ALG = P_E0, EDIT 1 KNOB 1),
 * op 4 with feedback, one modulation INDEX shaped by a modulator envelope.
 * Phase modulation wraps naturally in the 32-bit phase. */
static const char *const N_OP4ALG[] = {"1", "2", "3", "4", "5", "6", "7", "8"};
static const char *const N_OP4RAT[] = {".5", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "14", "16"};
static const uint16_t OP4_RQ8[15] = {128, 256, 512, 768, 1024, 1280, 1536, 1792, 2048, 2304, 2560, 2816,
                                      3072, 3584, 4096};

static void ops4_note_on(track_t *t, voice_t *v)
{
    (void)t;
    v->s[4] = 1 << 24;           /* modulator envelope, Q24 */
    if (v->env || v->env_out) {  /* (2.4, Auditor: into a sounding voice op 4 and its feedback go on, as the phases */
        if (v->s[0] >= 0)        /* voice_start keeps; the INDEX rises over a block from the last one's: -2 - it) */
            v->s[0] = -2 - v->s[0];
        return;
    }
    v->ph[0] = v->ph[1] = v->ph[2] = 0;
    v->s[7] = 0;                 /* op 4 phase */
    v->s[5] = v->s[6] = 0;       /* feedback history */
    v->s[0] = -1;                /* (LIVEnPERF 2.2) the INDEX of the last block: none yet */
}

/* operator increment = carrier * ratio (Q8) without 32-bit overflow; kept below Nyquist */
static inline uint32_t op4_ratio_inc(uint32_t inc, uint32_t r)
{
    uint32_t lim = 0x73000000u / r;                      /* (inc >> 8) * r must stay < 0x73000000 */
    return (inc >> 8) > lim ? 0x73000000u : (inc >> 8) * r;
}

static inline uint32_t ops4_mod(int32_t x, int32_t idx) { return (uint32_t)(x * idx) * 2065u; }
static inline uint32_t ops4_modq(int32_t x, int32_t idx) { return ops4_mod(x * idx >> 8, 1); }   /* (LIVEnPERF 2.5: Q8) */

static void ops4_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t alg = (uint32_t)p[P_E0] & 7u, i;
    uint32_t i1 = m->inc;
    uint32_t i2 = op4_ratio_inc(m->inc, OP4_RQ8[p[P_E1] % 15]), i3 = op4_ratio_inc(m->inc, OP4_RQ8[p[P_E2] % 15]);
    uint32_t i4 = op4_ratio_inc(m->inc, OP4_RQ8[p[P_E3] % 15]);
    int32_t me, idx, fb = p[P_E6], fb1, fb2;                 /* fb1, fb2: op 4 feedback history */
    uint32_t ph0, ph1, ph2, ph4;
    pe_rmp_t ri, rf;
    /* modulator envelope: decays (MODDEC) towards 25 %, per block */
    v->s[4] += mulq16((1 << 22) - v->s[4], ENV_EXP[p[P_E5] & 127]);
    me = v->s[4] >> 9;                                         /* Q15 */
    /* 0..127, Q8 (LIVEnPERF 2.5, Auditor: whole, it fell in steps); less its fraction at the envelope's 25 %: held, the
     * same sound as ever */
    idx = ((p[P_E4] * me) >> 7) - ((p[P_E4] & 3) << 6);
    {   /* (LIVEnPERF after 1.2.3) the played velocity: UNISON's eight voices hold 36 % of it each (voice.c mono_play,
         * for their sum's level), and so the INDEX of a played 100 sounded as a 36's: darker, and louder than POLY
         * (FM EP +8 dB, tests/unison_level_test.c) */
        int32_t pv = v->vel;
        if (p[P_VOICE] == V_UNISON)
            pv = pv * 100 / 36 > 127 ? 127 : pv * 100 / 36;
        idx = clamp(idx + m->cutoff + m->shape - (64 << 8) + (pv - 96) / 4 * 256, 0, 127 << 8);
    }
    {   /* LIVEnPERF 2.2: the INDEX and FDBK from the last block's to this one's over the block (a step of the index was
         * up to 6 times the wave's slope, tests/lnp_ramp_test.c); at rest as they were. 2.5 (Auditor): the INDEX always,
         * not only with a knob moved: its envelope too (FM BASS: a buzz at the block's rate, tests/lnp_voz25_test.c) */
        if (v->s[0] < -1)                                        /* (2.4: a note into the sounding voice) */
            v->s[0] = -2 - v->s[0];
        pe_rmp(&ri, v->s[0] >= 0 ? v->s[0] : idx, idx);
        pe_rmp(&rf, pe_was(t, P_E6), fb);
        v->s[0] = idx;
    }
    ph0 = v->ph[0];                                             /* state in locals: out[] may alias v->s[] */
    ph1 = v->ph[1];
    ph2 = v->ph[2];
    ph4 = (uint32_t)v->s[7];
    fb1 = v->s[5];
    fb2 = v->s[6];
    for (i = 0; i < n; i++) {
        int32_t o1, o2, o3, o4, s;
        fb = pe_rmp_next(&rf), idx = pe_rmp_next(&ri);
        o4 = sine_i((ph4 + ops4_mod((fb1 + fb2) >> 1, fb)));
        fb2 = fb1;
        fb1 = o4;
        switch (alg) {
        case 0:
            o3 = sine_i((ph2 + ops4_modq(o4, idx)));
            o2 = sine_i((ph1 + ops4_modq(o3, idx)));
            s = sine_i((ph0 + ops4_modq(o2, idx)));
            break;
        case 1:
            o3 = sine_i(ph2);
            o2 = sine_i((ph1 + ops4_modq((o3 + o4) >> 1, idx)));
            s = sine_i((ph0 + ops4_modq(o2, idx)));
            break;
        case 2:
            o3 = sine_i(ph2);
            o2 = sine_i((ph1 + ops4_modq(o3, idx)));
            s = sine_i((ph0 + ops4_modq((o2 + o4) >> 1, idx)));
            break;
        case 3:
            o3 = sine_i((ph2 + ops4_modq(o4, idx)));
            o2 = sine_i(ph1);
            s = sine_i((ph0 + ops4_modq((o2 + o3) >> 1, idx)));
            break;
        case 4:
            o3 = sine_i((ph2 + ops4_modq(o4, idx)));
            o2 = sine_i(ph1);
            o1 = sine_i((ph0 + ops4_modq(o2, idx)));
            s = (o1 + o3) >> 1;
            break;
        case 5:
            o3 = sine_i((ph2 + ops4_modq(o4, idx)));
            o2 = sine_i((ph1 + ops4_modq(o4, idx)));
            o1 = sine_i((ph0 + ops4_modq(o4, idx)));
            s = mulq15(o1 + o2 + o3, 10923);           /* / 3 without a divide */
            break;
        case 6:
            o3 = sine_i((ph2 + ops4_modq(o4, idx)));
            o2 = sine_i(ph1);
            o1 = sine_i(ph0);
            s = mulq15(o1 + o2 + o3, 10923);           /* / 3 without a divide */
            break;
        default:
            o3 = sine_i(ph2);
            o2 = sine_i(ph1);
            o1 = sine_i(ph0);
            s = (o1 + o2 + o3 + o4) >> 2;
            break;
        }
        ph0 += i1;
        ph1 += i2;
        ph2 += i3;
        ph4 += i4;
        out[i] += mulq15(mulq15(s, amp_at(m, i)), VOICE_FS);   /* full-scale sines: 6 dB below the others */
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->ph[2] = ph2;
    v->s[7] = (int32_t)ph4;
    v->s[5] = fb1;
    v->s[6] = fb2;
}

static const preset_t OPS4_PRESETS[] = {
    /* ALG R2 R3 R4 INDEX MODDEC FDBK - ; ALG 1 = the stack 4 -> 3 -> 2 -> 1, ALG 5 = two stacks (2 -> 1, 4 -> 3) */
    {"HOUSE BASS", {0, 1, 0, 1, 70, 28, 30, 0}, {0, 55, 30, 18}, 0, 1, FX(0, 0, 0, 6), XP(P_TRANS + 1, -24)},
    {"FM BASS", {0, 1, 1, 1, 34, 40, 8, 0}, {0, 60, 70, 25}, 0, 1, FX(0, 0, 0, 6), XP(P_GLIDE + 1, 36, P_TRANS + 1, -24)},
    {"SLAP BASS", {3, 1, 3, 5, 85, 18, 24, 0}, {0, 50, 30, 16}, 0, 1, FX(0, 0, 0, 6), XP(P_TRANS + 1, -24)},
    {"FM EP", {4, 1, 1, 14, 85, 45, 0, 0}, {0, 82, 40, 55}, 0, 0, FX(0, 45, 20, 30)},
    {"HOUSE PNO", {4, 1, 2, 13, 74, 30, 12, 0}, {0, 86, 30, 48}, 0, 0, FX(0, 24, 14, 26)},
    {"AFRO KEYS", {4, 1, 1, 7, 40, 50, 0, 0}, {0, 82, 40, 60}, 0, 0, FX(0, 30, 26, 36)},
    {"FM BRASS", {1, 1, 1, 1, 60, 70, 20, 0}, {20, 70, 90, 30}, 0, 0, FX(0, 20, 10, 20)},
    {"TUBE BELL", {4, 6, 1, 13, 50, 90, 0, 0}, {0, 100, 0, 90}, 0, 0, FX(0, 10, 25, 50)},
    {"MUSIC BOX", {4, 4, 3, 9, 45, 75, 0, 0}, {0, 90, 0, 75}, 0, 0, FX(0, 10, 32, 45)},
    {"FM MARIMBA", {4, 4, 2, 1, 60, 30, 0, 0}, {0, 80, 0, 60}, 0, 0, FX(0, 0, 22, 30)},
    {"INIT", {0, 1, 1, 1, 40, 60, 0, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
};

/* (after Clipper 1.2) UNISON (voice.c unison_spread): the four operators moved together by r (Q32) of a turn of
 * the note, each by its ratio's share (phases 0 at each note: every voice in phase) */
static void ops4_spread(track_t *t, voice_t *v, uint32_t r)
{
    const int16_t *p = t->p;
    v->ph[0] += r;
    v->ph[1] += (uint32_t)(((uint64_t)r * OP4_RQ8[p[P_E1] % 15]) >> 8);
    v->ph[2] += (uint32_t)(((uint64_t)r * OP4_RQ8[p[P_E2] % 15]) >> 8);
    v->s[7] = (int32_t)((uint32_t)v->s[7] + (uint32_t)(((uint64_t)r * OP4_RQ8[p[P_E3] % 15]) >> 8));
}

static const engine_t ENG_OPS4 = {
    "OPS4", {"OPS", "MOD"},
    {
        {"ALG", F_ENUM, 0, 7, 0, N_OP4ALG, 0},
        {"R2", F_ENUM, 0, 14, 1, N_OP4RAT, 0},
        {"R3", F_ENUM, 0, 14, 1, N_OP4RAT, 0},
        {"R4", F_ENUM, 0, 14, 1, N_OP4RAT, 0},
        {"IDX", F_PCT, 0, 127, 60, 0, 0},
        {"MDEC", F_TIME, 0, 127, 60, 0, 0},
        {"FB", F_PCT, 0, 127, 0, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
    },
    OPS4_PRESETS, sizeof(OPS4_PRESETS) / sizeof(OPS4_PRESETS[0]), -1, ops4_note_on, ops4_render,
    0xFD20, {P_E4, P_E5, P_E6, P_REL},
};
