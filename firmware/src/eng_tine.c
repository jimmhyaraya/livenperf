/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* TINE (LIVEnPERF 1.1, Jim 2026-12-11: the classic engines): the electric pianos. A struck tine (TINE) or reed (REED):
 * the fundamental, a short metallic partial over it (the strike's bell, its own decay), the pickup's nonlinearity
 * driven by how hard the note is played (BARK: the growl of a hard strike; the tine's pickup off-centre adds the even
 * harmonics, the reed is symmetric), a tone control and the amp's TREMOLO on the part (engine_t.post).
 *   MODE  TINE, REED (1.1 named them after the brands: renamed after 1.2.3, Jim's rule)
 *   BELL  the strike partial's level; DEC its decay (20 .. 600 ms)
 *   BARK  the pickup's drive at full velocity; PICK the pickup's offset (TINE: 0 centred, 127 far)
 *   TONE  brightness; TREM the tremolo's depth; RATE its speed (1 .. 10 Hz)
 * Voice: ph[0] the tine, ph[1] the partial; s[0] the partial's envelope (Q15), s[1] the DC blocker, s[2] the tone.
 * The part's tremolo phase: its engine arena. */
static const char *const N_TINE_M[] = {"TINE", "REED"};

static void tine_note_on(track_t *t, voice_t *v)
{
    (void)t;
    v->ph[0] = v->ph[1] = 0;                                  /* struck: from rest, in phase */
    v->s[4] = v->env || v->env_out;                           /* (2.4, Auditor: into a sounding voice, struck over a block:
                                                               * the partial and the drive jumped, a click) */
    if (!v->s[4])
        v->s[0] = 32767, v->s[1] = v->s[2] = 0;
}

static void tine_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t i, wurl = (uint32_t)p[P_E0] & 1u, inc = m->inc, ph = v->ph[0], pb = v->ph[1];
    uint32_t binc = wurl ? inc * 3u : inc * 7u + (inc >> 2);   /* the partial: 7.25 x (tine), 3 x (reed) */
    int32_t e0 = v->s[0], e1, de, bl = p[P_E1] * 200, hp = v->s[1], lp = v->s[2];
    int32_t g = 4096 + (p[P_E2] * (int32_t)v->vel * 3 >> 1);   /* the drive, Q12: 1 .. ~6 */
    int32_t off = wurl ? 0 : p[P_E7] * 90, o0 = softclip((off * g) >> 12);
    int32_t tk = 4000 + p[P_E6] * 225;                          /* TONE: a one-pole, ~1 .. 16 kHz */
    int32_t dk = 32767 - 23800 / (20 + p[P_E3] * 46 / 10);      /* a block's decay of the partial */
    pe_rmp_t rb, rg, ro, r0, rt;                                /* LIVEnPERF 2.2: BELL, BARK, PICK, TONE moved */
    int mv, bell;                                               /* LIVEnPERF (CPU): a ramp to run; the partial sounds */
    if (binc < inc)                                             /* (the partial past the top: off) */
        bl = 0;
    e1 = mulq15(e0, dk);
    if (v->s[4])                                                /* (2.4: struck again: up to full over this block) */
        e1 = 32767;
    de = e1 - e0;
    mv = pe_moved(t, P_E1) | pe_moved(t, P_E2) | pe_moved(t, P_E6) | pe_moved(t, P_E7) | (v->s[4] != 0);
    bell = (bl | pe_was(t, P_E1)) && (e0 | e1);                 /* (rung out, or BELL at 0 and so the last block: x + 0) */
    if (mv) {                                                   /* (a ramp from the last block's: each stepped, up to 5 times the wave's slope) */
        int32_t g0 = v->s[4] ? v->s[3] : 4096 + (pe_was(t, P_E2) * (int32_t)v->vel * 3 >> 1), of0 = wurl ? 0 : pe_was(t, P_E7) * 90;
        pe_rmp(&rb, binc < inc ? 0 : pe_was(t, P_E1) * 200, bl), pe_rmp(&rg, g0, g), pe_rmp(&ro, of0, off);
        pe_rmp(&r0, softclip((of0 * g0) >> 12), o0), pe_rmp(&rt, 4000 + pe_was(t, P_E6) * 225, tk);
    }
    v->s[3] = g, v->s[4] = 0;                                   /* (2.4: the drive as this block ends) */
    for (i = 0; i < n; i++) {
        int32_t x = osc_sine(ph) >> 1, y;
        if (mv)
            bl = pe_rmp_next(&rb), g = pe_rmp_next(&rg), off = pe_rmp_next(&ro), o0 = pe_rmp_next(&r0), tk = pe_rmp_next(&rt);
        if (bell)
            x += mulq15(mulq15(osc_sine(pb), bl), e0 + ((de * (int32_t)i) >> CTL_LOG2));
        ph += inc;
        pb += binc;
        y = softclip(((x + off) * g) >> 12) - o0;
        hp += (y - hp) >> 9;                                    /* the pickup's DC out (~14 Hz) */
        y -= hp;
        lp += mulq15(y - lp, tk);
        out[i] += mulq15(mulq15(lp, amp_at(m, i)), VOICE_FS) << 1;
    }
    v->ph[0] = ph;
    v->ph[1] = pb;
    v->s[0] = e1;
    v->s[1] = hp;
    v->s[2] = lp;
}

static void tine_post(track_t *t, int32_t *out, uint32_t n)   /* the tremolo (the amp's) */
{
    uint32_t *a, i, ph, inc;
    int32_t d = t->p[P_E4] * 129, d0 = pe_was(t, P_E4) * 129;   /* (LIVEnPERF 2.2: TREM moved, a ramp: was a step) */
    pe_rmp_t rd;
    if (!d && !d0)
        return;
    pe_rmp(&rd, d0, d);
    a = (uint32_t *)eng_arena_of(t, ENGI_TINE);
    ph = a[0];
    inc = (uint32_t)((4294967296.0 / FS) * 1.0) + (uint32_t)t->p[P_E5] * (uint32_t)((4294967296.0 / FS) * 9.0 / 127.0);
    for (i = 0; i < n; i++) {
        out[i] = mulq15l(out[i], 32767 - mulq15(pe_rmp_next(&rd), 16384 + (osc_sine(ph) >> 1)));
        ph += inc;
    }
    a[0] = ph;
}

static void tine_spread(track_t *t, voice_t *v, uint32_t r)
{
    (void)t;
    (void)v;
    (void)r;                                                   /* struck: every unison voice from rest */
}

static const preset_t TINE_PRESETS[] = {
    /* name, {MODE, BELL, BARK, DEC, TREM, RATE, TONE, PICK}, {A D S R}, fenv, mono */
    {"STAGE EP", {0, 60, 40, 40, 0, 60, 90, 60}, {0, 112, 0, 50}, 0, 0, FX(0, 0, 0, 5)},
    {"SUITCASE", {0, 50, 30, 50, 60, 64, 76, 50}, {0, 112, 0, 56}, 0, 0, FX(0, 0, 0, 5)},
    {"BARK EP", {0, 70, 110, 30, 0, 60, 110, 90}, {0, 108, 0, 44}, 0, 0, FX(10, 0, 0, 5)},
    {"BELL EP", {0, 120, 20, 90, 20, 50, 100, 30}, {0, 114, 0, 60}, 0, 0, FX(0, 30, 0, 8)},
    {"REED EP", {1, 40, 70, 25, 70, 70, 84, 0}, {0, 104, 0, 40}, 0, 0, FX(0, 0, 0, 5)},
    {"INIT", {0, 60, 40, 40, 0, 60, 90, 60}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    /* (LIVEnPERF after 1.2.3, Jim 2026-12-13: more factory sounds; after INIT, so the stored numbers stay) */
    {"DARK EP", {0, 30, 20, 60, 0, 60, 50, 40}, {0, 112, 0, 56}, 0, 0, FX(0, 0, 0, 5)},
    {"TREM EP", {0, 60, 40, 40, 90, 70, 90, 60}, {0, 112, 0, 50}, 0, 0, FX(0, 0, 0, 5)},
    {"BALLAD EP", {0, 80, 10, 80, 30, 40, 80, 40}, {0, 114, 0, 64}, 0, 0, FX(0, 30, 0, 6)},
    {"CHORUS EP", {0, 60, 40, 50, 0, 60, 80, 50}, {0, 112, 0, 56}, 0, 0, FX(0, 50, 0, 5)},
    {"FUNKY REED", {1, 40, 100, 25, 0, 60, 100, 30}, {0, 104, 0, 36}, 0, 0, FX(10, 0, 0, 5)},
    {"SOFT REED", {1, 30, 30, 40, 50, 60, 60, 0}, {0, 104, 0, 44}, 0, 0, FX(0, 10, 0, 5)},
};

static const engine_t ENG_TINE = {
    "TINE", {"TINE", "AMP"},
    {
        {"MODE", F_ENUM, 0, 1, 0, N_TINE_M, 0},
        {"BELL", F_PCT, 0, 127, 60, 0, 0},
        {"BARK", F_PCT, 0, 127, 40, 0, 0},
        {"DEC", F_PCT, 0, 127, 40, 0, 0},
        {"TREM", F_PCT, 0, 127, 0, 0, 0},
        {"RATE", F_PCT, 0, 127, 60, 0, 0},
        {"TONE", F_PCT, 0, 127, 90, 0, 0},
        {"PICK", F_PCT, 0, 127, 60, 0, 0},
    },
    TINE_PRESETS, sizeof(TINE_PRESETS) / sizeof(TINE_PRESETS[0]), 0, tine_note_on, tine_render,
    0xFD20, {P_E1, P_E2, P_E4, P_E6}, 0, 0, 0, 0, 0, 0, tine_spread, tine_post,
};
