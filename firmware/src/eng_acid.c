/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* ACID (LIVEnPERF 1.1, Jim 2026-12-11: the classic engines): the 1981 bass line box's sound. One oscillator (saw or
 * square), a resonant 4-pole filter whose feedback is high-passed (the low end stays when it squeals), its own decaying
 * filter envelope restarted by every note that does not slide (a legato note glides: the presets set LEG and GLIDE),
 * and ACCENT: a note played hard (velocity 100 and up; a pattern's accented step) opens the filter more, plays louder,
 * and accented notes in a row pile up (the accent's capacitor) for the classic "wow".
 *   WAVE  SAW, SQR
 *   CUT   cutoff; RES resonance; ENVM the envelope's depth; DEC its decay (0.1 .. 2.5 s)
 *   ACC   the accent's amount; DRV a drive after the filter; TUNE -12 .. +12 semitones
 * Its envelope, the accent and the pile live in the voice (s[5], s[6], s[7]); the cutoff once a block. */
static const char *const N_ACID_W[] = {"SAW", "SQR"};

/* the feedback (Q12) lad4 bears before it sings: its loop is a sample late, so less and less as the cutoff opens (gk in
 * steps of 1/16; 4.0 closed, 1.0 open), 5 % under */
static const int16_t ACID_KM[17] = {
    15565, 13775, 12296, 11051, 9961, 9028, 8249, 7549, 6926,
    6382, 5876, 5448, 5097, 4747, 4436, 4164, 3891};

static void acid_note_on(track_t *t, voice_t *v)
{
    (void)t;
    if (!v->env && !v->env_out) {
        v->ph[0] = 0;
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = 0;
        v->s[7] = 0;
    }
    v->s[5] = 1 << 30;                                          /* the filter envelope, Q30 */
    v->s[6] = v->vel >= 100u;                                   /* accented */
    if (v->s[6])
        v->s[7] += ((1 << 30) - v->s[7]) >> 2;                  /* the pile: a quarter of the way up */
}

static void acid_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t i, sq = (uint32_t)p[P_E0] & 1u, ph = v->ph[0];
    uint32_t inc = pitch_inc((uint32_t)clamp(m->pitch16 + p[P_E7] * 16, 0, 2047));
    int32_t acc = v->s[6] ? p[P_E5] : 0, fe = v->s[5], pile = v->s[7], st[5], gk, k, cut, g;
    int32_t kd = 120000 / (2 + p[P_E4]);                        /* Q30 a sample: tau 0.1 .. 2.5 s */
    int32_t drv = 4096 + p[P_E6] * 96;
    pe_rmp_t rd;                                                /* LIVEnPERF 2.2: DRV moved, a ramp (was a step) */
    if (m->fine)
        inc += (uint32_t)((int32_t)(inc >> 12) * m->fine);
    for (i = 0; i < 5u; i++)
        st[i] = v->s[i];
    fe -= (int32_t)(((int64_t)fe * kd * (int32_t)n) >> 30);
    pile -= (int32_t)(((int64_t)pile * 600 * (int32_t)n) >> 30);   /* (the pile drains in ~0.5 s) */
    cut = (p[P_E1] << 8) + m->cutoff + (int32_t)(((int64_t)(fe >> 15) * p[P_E3]) >> 8) +
          (int32_t)(((int64_t)(fe >> 15) * acc) >> 9) + (int32_t)(((int64_t)(pile >> 15) * acc) >> 9);
    gk = lad_gk(cut);
    k = p[P_E2] * 15800 / 127 + acc * 8;
    {   /* (2.4, Auditor) an accent opens the cutoff and adds feedback: past ACID_KM the filter sang by itself, 2..11 kHz,
         * the same on every key and louder than the note */
        int32_t a = gk >> 12, km = ACID_KM[a] + (((ACID_KM[a + 1] - ACID_KM[a]) * (gk & 4095)) >> 12);
        k = k < km ? k : km;
    }
    g = 32767 + acc * 120;                                      /* the accent: up to ~+3 dB */
    pe_rmp(&rd, 4096 + pe_was(t, P_E6) * 96, drv);
    for (i = 0; i < n; i++) {
        int32_t s = sq ? osc_pulse(ph, inc, 0x80000000u) : osc_saw(ph, inc), y;
        ph += inc;
        y = lad4(s >> 1, st, gk, k);
        y = softclip((y * pe_rmp_next(&rd)) >> 12);
        out[i] += mulq15(mulq15(mulq15(y, g), amp_at(m, i)), VOICE_FS) << 1;
    }
    v->ph[0] = ph;
    v->s[5] = fe;
    v->s[7] = pile;
    for (i = 0; i < 5u; i++)
        v->s[i] = st[i];
}

static const preset_t ACID_PRESETS[] = {
    /* name, {WAVE, CUT, RES, ENVM, DEC, ACC, DRV, TUNE}, {A D S R}, fenv, mono */
    {"ACID LINE", {0, 30, 100, 80, 30, 90, 30, 0}, {0, 127, 127, 10}, 0, 1, FX(0, 0, 20, 10), XP(P_GLIDE + 1, 16, P_TRANS + 1, -12)},
    {"ACID SQR", {1, 36, 90, 70, 40, 80, 50, 0}, {0, 127, 127, 10}, 0, 1, FX(0, 0, 24, 12), XP(P_GLIDE + 1, 16, P_TRANS + 1, -12)},
    {"SQUELCH", {0, 20, 118, 110, 22, 110, 70, 0}, {0, 127, 127, 8}, 0, 1, FX(0, 0, 30, 14), XP(P_GLIDE + 1, 20, P_TRANS + 1, -12)},
    {"INIT", {0, 40, 90, 70, 40, 80, 30, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    /* (LIVEnPERF after 1.2.3, Jim 2026-12-13: more factory sounds; after INIT, so the stored numbers stay) */
    {"ACID DEEP", {0, 18, 80, 60, 60, 70, 20, 0}, {0, 127, 127, 10}, 0, 1, FX(0, 0, 16, 10), XP(P_GLIDE + 1, 16, P_TRANS + 1, -12)},
    {"ACID HARD", {0, 30, 110, 100, 25, 120, 110, 0}, {0, 127, 127, 8}, 0, 1, FX(0, 0, 24, 10), XP(P_GLIDE + 1, 16, P_TRANS + 1, -12)},
    {"ACID SOFT", {1, 40, 60, 40, 60, 50, 10, 0}, {0, 127, 127, 10}, 0, 1, FX(0, 0, 20, 14), XP(P_GLIDE + 1, 16, P_TRANS + 1, -12)},
    {"ACID LEAD", {0, 50, 100, 90, 30, 90, 60, 0}, {0, 127, 127, 12}, 0, 1, FX(0, 0, 30, 16), XP(P_GLIDE + 1, 20)},
    {"RUBBER SQR", {1, 24, 96, 90, 20, 90, 40, 0}, {0, 127, 127, 8}, 0, 1, FX(0, 0, 20, 10), XP(P_GLIDE + 1, 16, P_TRANS + 1, -12)},
    {"DUB ACID", {0, 26, 110, 80, 50, 80, 30, 0}, {0, 127, 127, 10}, 0, 1, FX(0, 0, 50, 20), XP(P_GLIDE + 1, 16, P_TRANS + 1, -12)},
    {"ACID PLUCK", {0, 40, 90, 100, 10, 80, 30, 0}, {0, 127, 127, 6}, 0, 0, FX(0, 0, 30, 20)},
    {"TECHNO BAS", {1, 20, 60, 50, 30, 60, 60, 0}, {0, 127, 127, 8}, 0, 1, FX(0, 0, 10, 8), XP(P_TRANS + 1, -24)},
};

static const engine_t ENG_ACID = {
    "ACID", {"FILTER", "ACCENT"},
    {
        {"WAVE", F_ENUM, 0, 1, 0, N_ACID_W, 0},
        {"CUT", F_CUTOFF, 0, 127, 40, 0, 0},
        {"RES", F_PCT, 0, 127, 90, 0, 0},
        {"ENVM", F_PCT, 0, 127, 70, 0, 0},
        {"DEC", F_PCT, 0, 127, 40, 0, 0},
        {"ACC", F_PCT, 0, 127, 80, 0, 0},
        {"DRV", F_PCT, 0, 127, 30, 0, 0},
        {"TUNE", F_INT, -12, 12, 0, 0, "st"},
    },
    ACID_PRESETS, sizeof(ACID_PRESETS) / sizeof(ACID_PRESETS[0]), 0, acid_note_on, acid_render,
    0x87E0, {P_E1, P_E2, P_E3, P_E4}, 1, 0, 0, 0, 0, 0, 0, 0,
};
