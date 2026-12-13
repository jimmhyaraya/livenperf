/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* DCO (LIVEnPERF 1.1, Jim 2026-12-11: the classic engines): the early-80s six-voice polysynth's sound. One stable
 * oscillator with its pulse (PWM from the track's LFO > SHP), saw, a square sub an octave down and noise, a fixed
 * high-pass of four steps, the 4-pole filter (eng_ladder.c lad4, cleaner than LADDER's: no mixer drive) and, the
 * heart of it, the bucket-brigade CHORUS I, II or I+II on the part (eng_bbd.c, engine_t.post).
 *   PLS   the pulse: 0 off, 1..127 on, its width from 50 % to ~6 % (plus SHP)
 *   SAW   the saw's level; SUB the sub's; NOIS the noise's
 *   HPF   0 .. 3: off, ~110 Hz, ~260 Hz, ~560 Hz
 *   CUT   the filter's cutoff; RES its resonance (self-oscillates at the top)
 *   CHOR  OFF, I, II, I+II */
static const char *const N_DCO_HPF[] = {"0", "1", "2", "3"};
static const char *const N_DCO_CH[] = {"OFF", "I", "II", "I+II"};
static const uint16_t DCO_HPK[4] = {0, 512, 1210, 2590};   /* the high-pass's one-pole, Q15 (2 pi f / FS) */

static void dco_note_on(track_t *t, voice_t *v)
{
    (void)t;
    if (!v->env && !v->env_out)
        v->ph[0] = v->ph[1] = 0;
    v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = v->s[5] = 0;
    if (!v->s[6])
        v->s[6] = 0x2545F491;                                /* the noise's seed */
}

static void dco_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t i, inc = m->inc, ph = v->ph[0], sub = v->ph[1];
    uint32_t pw = 0x80000000u - (uint32_t)(p[P_E0] > 0 ? p[P_E0] - 1 : 0) * 0x00E60000u +
                  (uint32_t)((m->shape - (64 << 8)) << 15);
    int32_t lp = p[P_E0] > 0 ? 9000 : 0, ls = p[P_E1] * 72, lb = p[P_E2] * 72, ln = p[P_E3] * 40;
    int32_t hk = DCO_HPK[(uint32_t)p[P_E4] & 3u], hs = v->s[5], st[5], seed = v->s[6];
    int32_t cut = (p[P_E5] << 8) + m->cutoff + ((64 * (v->pitch16 - 60 * 16)) >> 4), gk = lad_gk(cut);
    int32_t k = p[P_E6] * 16300 / 127;
    for (i = 0; i < 5u; i++)
        st[i] = v->s[i];
    for (i = 0; i < n; i++) {
        int32_t s = 0, y;
        if (lp)
            s += mulq15(osc_pulse(ph, inc, pw), lp);
        if (ls)
            s += mulq15(osc_saw(ph, inc), ls);
        if (lb)
            s += mulq15(osc_pulse(sub, inc >> 1, 0x80000000u), lb);
        if (ln)
            s += mulq15((int32_t)(noise32(&seed) >> 17) - 16384, ln << 1);
        ph += inc;
        sub += inc >> 1;
        if (hk) {                                                 /* the fixed high-pass */
            hs += mulq15(s - hs, hk);
            s -= hs;
        }
        y = lad4(s, st, gk, k);
        out[i] += mulq15(mulq15(y, amp_at(m, i)), VOICE_FS) << 2;   /* (+6 dB: the filter's loss) */
    }
    v->ph[0] = ph;
    v->ph[1] = sub;
    v->s[5] = hs;
    v->s[6] = seed;
    for (i = 0; i < 5u; i++)
        v->s[i] = st[i];
}

static void dco_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t mode = (uint32_t)t->p[P_E7] & 3u;
    if (mode)
        bbd_chorus((bbd_t *)eng_arena_of(t, ENGI_DCO), out, n, mode, 127);   /* (the arena's bbd) */
}

static void dco_spread(track_t *t, voice_t *v, uint32_t r)
{
    (void)t;
    v->ph[0] += r;
    v->ph[1] += r >> 1;
}

static const preset_t DCO_PRESETS[] = {
    /* name, {PLS, SAW, SUB, NOIS, HPF, CUT, RES, CHOR}, {A D S R}, fenv, mono */
    {"DCO PAD", {0, 110, 40, 0, 1, 58, 10, 2}, {70, 90, 115, 80}, 14, 0, FX(0, 0, 20, 50), XP(P_LRATE + 1, 30, P_LD_SHP + 1, 30)},
    {"DCO BASS", {40, 90, 100, 0, 0, 34, 30, 0}, {0, 60, 60, 18}, 50, 1, FX(0, 0, 0, 6)},
    {"DCO STRING", {0, 120, 0, 0, 2, 66, 0, 1}, {50, 90, 120, 70}, 8, 0, FX(0, 0, 20, 50)},
    {"DCO BRASS", {0, 120, 50, 0, 0, 44, 20, 1}, {14, 80, 100, 36}, 44, 0, FX(0, 0, 14, 30)},
    {"DCO KEYS", {64, 60, 30, 0, 1, 50, 16, 3}, {0, 70, 60, 40}, 36, 0, FX(0, 0, 20, 36)},
    {"INIT", {0, 110, 0, 0, 0, 70, 10, 1}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    /* (LIVEnPERF after 1.2.3, Jim 2026-12-13: more factory sounds; after INIT, so the stored numbers stay) */
    {"CHORUS PAD", {0, 110, 40, 0, 1, 60, 10, 3}, {80, 90, 115, 90}, 14, 0, FX(0, 0, 20, 56)},
    {"WARM STR", {0, 120, 0, 0, 2, 62, 0, 3}, {60, 90, 120, 70}, 8, 0, FX(0, 0, 16, 50)},
    {"HOUSE CHRD", {0, 110, 30, 0, 1, 80, 30, 2}, {0, 80, 50, 20}, 60, 0, FX(0, 0, 24, 26)},
    {"PULSE LEAD", {30, 0, 40, 0, 0, 66, 30, 1}, {2, 70, 110, 30}, 30, 1, FX(0, 0, 26, 24), XP(P_GLIDE + 1, 24)},
    {"PLUCK KEYS", {64, 40, 0, 0, 1, 56, 20, 1}, {0, 70, 30, 40}, 60, 0, FX(0, 0, 24, 30)},
    {"SQUARE BAS", {64, 0, 100, 0, 0, 30, 20, 0}, {0, 60, 90, 20}, 40, 1, FX(0, 0, 0, 6), XP(P_TRANS + 1, -24)},
};

static const engine_t ENG_DCO = {
    "DCO", {"OSC", "FLT"},
    {
        {"PLS", F_INT, 0, 127, 0, 0, 0},
        {"SAW", F_PCT, 0, 127, 110, 0, 0},
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
        {"NOIS", F_PCT, 0, 127, 0, 0, 0},
        {"HPF", F_ENUM, 0, 3, 0, N_DCO_HPF, 0},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 10, 0, 0},
        {"CHOR", F_ENUM, 0, 3, 1, N_DCO_CH, 0},
    },
    DCO_PRESETS, sizeof(DCO_PRESETS) / sizeof(DCO_PRESETS[0]), 1, dco_note_on, dco_render,
    0x4E1F, {P_E5, P_E6, P_E7, P_REL}, 0, 0, 0, 0, 0, 0, dco_spread, dco_post,
};
