/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* SUPERSAW (LIVEnPERF after 1.2.3, Jim 2026-12-13, lot A): the late-90s virtual-analog's trance saw. Seven saws a
 * voice (polyBLEP, dsp.c osc_saw), detuned round the note by fixed ratios (the published analysis of that synth:
 * -11 % .. +10.7 % at the top), their phases free (a note starts where they are), a high-pass that follows the note
 * (it takes away the mud under the fundamental, as there), the 4-pole low-pass (eng_lad4.c lad4).
 *   DTUN  the detune (a curve: fine at the bottom, wide at the top)
 *   MIX   the six side saws against the centre one (the same analysis's two curves)
 *   SAWS  3, 5 or 7 (fewer: lighter, thinner)
 *   SUB   a sine an octave down
 *   HPF   the note-tracking high-pass: 0 off, 127 at the note
 *   CUT   the low-pass; RES its resonance; DRV the drive into it
 * State: the part's arena (engines.c eng_arena_of): each voice's seven phases, the sub's, the high-pass; voice_t s[0..4]
 * the filter. Cost: seven saws a sample: SUPERSAW_POLY voices (measured on the FM-1 before raising it). */
#define SSW_N 7
#ifndef SUPERSAW_POLY
#define SUPERSAW_POLY 6u                 /* voices at most (POLY / UNISON) */
#endif
static const int16_t SSW_OFF[SSW_N] = {-3605, -2061, -640, 0, 652, 2037, 3521};   /* the ratios - 1, Q15 */
static const uint8_t SSW_SET[3][2] = {{2, 5}, {1, 6}, {0, 7}};                      /* SAWS 3 / 5 / 7: [from, to) */
static const char *const N_SSW_N[] = {"3", "5", "7"};

typedef struct {
    uint32_t ph[SSW_N], sub;
    int32_t hp;
} ssw_vc_t;
typedef struct { ssw_vc_t v[NVOICE]; } ssw_part_t;
static ssw_vc_t *ssw_of(track_t *t, voice_t *v)
{
    return &((ssw_part_t *)eng_arena_of(t, ENGI_SUPERSAW))->v[(uint32_t)(v - t->v) % NVOICE];
}

static void supersaw_note_on(track_t *t, voice_t *v)
{
    ssw_vc_t *V = ssw_of(t, v);
    uint32_t k;
    if (!V->ph[3] && !V->ph[0])                  /* (a fresh arena: the saws spread, then free running) */
        for (k = 0; k < SSW_N; k++)
            V->ph[k] = (k + 1u) * 0x9E3779B9u ^ (uint32_t)(v - t->v) * 0x7F4A7C15u;
    if (!v->env && !v->env_out) {                /* (2.4, Auditor: cleared in a sounding voice they were a click) */
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = 0;
        V->hp = 0;
    }
}

static void supersaw_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    ssw_vc_t *V = ssw_of(t, v);
    uint32_t i, k, inc = m->inc, ph[SSW_N], sub = V->sub, k0 = SSW_SET[(uint32_t)p[P_E2] % 3u][0];
    uint32_t k1 = SSW_SET[(uint32_t)p[P_E2] % 3u][1], ik[SSW_N];
    int32_t x[CTL];                              /* the side saws' sum (not cleared: libc.c's memset goes byte by byte) */
    int32_t d = p[P_E0] * 258, xm = p[P_E1] * 258, c, sd, lsub = p[P_E3] * 200, hp = V->hp, st[5], hk;
    int32_t cut = (p[P_E5] << 8) + m->cutoff + ((64 * (v->pitch16 - 60 * 16)) >> 4), gk = lad_gk(cut);
    int32_t rk = lad_k(p[P_E6] * 16300 / 127, gk), drv = 256 + p[P_E7] * 6;
    d = mulq15(d, 8192 + mulq15(24576, mulq15(d, d)));                 /* the detune's curve, Q15 */
    c = 32698 - mulq15(18142, xm);                                      /* centre: 0.998 - 0.554 x */
    sd = 1467 + mulq15(42078, xm) - mulq15(24171, mulq15(xm, xm));       /* sides: 0.045 + 1.284 x - 0.738 x^2 */
    hk = (int32_t)(((uint64_t)inc * 205887u) >> 32);                  /* the note's one-pole coefficient, Q15 */
    hk = mulq15(hk > 16384 ? 16384 : hk, p[P_E4] * 258);
    for (k = k0; k < k1; k++) {
        ph[k] = V->ph[k];
        ik[k] = inc + (uint32_t)(int32_t)(((int64_t)inc * mulq15(SSW_OFF[k], d)) >> 15);
    }
    for (i = 0; i < 5u; i++)
        st[i] = v->s[i];
    for (k = k0; k < k1; k++) {
        uint32_t q = ph[k], iq = ik[k];
        if (k == k0)                                                    /* (never the centre one) */
            for (i = 0; i < n; i++, q += iq)
                x[i] = osc_saw(q, iq);
        else if (k != 3u)
            for (i = 0; i < n; i++, q += iq)
                x[i] += osc_saw(q, iq);
        ph[k] += iq * n;
    }
    for (i = 0; i < n; i++) {
        int32_t s, y;
        s = mulq15(osc_saw(V->ph[3] + ik[3] * i, ik[3]), c) + mulq15(x[i] >> 2, sd);
        if (lsub)
            s += mulq15(sine_i(sub), lsub);
        sub += inc >> 1;
        if (hk) {                                                       /* the note's high-pass */
            hp += mulq15(s - hp, hk);
            s -= hp;
        }
        y = lad4((s * drv) >> 9, st, gk, rk);
        out[i] += mulq15(mulq15(y, amp_at(m, i)), VOICE_FS) << 2;      /* (+6 dB: the filter's loss) */
    }
    for (k = k0; k < k1; k++)
        V->ph[k] = ph[k];
    for (k = 0; k < SSW_N; k++)                                         /* (the silent ones run on too) */
        if (k < k0 || k >= k1)
            V->ph[k] += inc * n;
    V->sub = sub;
    V->hp = hp;
    for (i = 0; i < 5u; i++)
        v->s[i] = st[i];
}

static void supersaw_spread(track_t *t, voice_t *v, uint32_t r)
{
    ssw_vc_t *V = ssw_of(t, v);
    uint32_t k;
    for (k = 0; k < SSW_N; k++)
        V->ph[k] += r * (k + 1u);
}

static const preset_t SUPERSAW_PRESETS[] = {
    /* name, {DTUN, MIX, SAWS, SUB, HPF, CUT, RES, DRV}, {A D S R}, fenv, mono */
    {"TRANCE LD", {64, 80, 2, 0, 80, 100, 10, 20}, {2, 80, 110, 40}, 10, 0, FX(0, 0, 14, 8)},
    {"EDM PLUCK", {50, 70, 2, 0, 60, 72, 20, 10}, {0, 70, 0, 30}, 50, 0, FX(0, 0, 14, 5)},
    {"HYPER PAD", {80, 90, 2, 0, 60, 70, 0, 0}, {70, 90, 120, 90}, 0, 0, FX(0, 20, 0, 16)},
    {"ANTHEM", {70, 90, 2, 40, 50, 110, 0, 30}, {4, 80, 120, 50}, 0, 0, FX(0, 0, 9, 10)},
    {"SAW STAB", {60, 80, 2, 0, 60, 96, 10, 20}, {0, 72, 0, 24}, 30, 0, FX(0, 0, 0, 5)},
    {"SUPER BASS", {30, 50, 1, 80, 0, 50, 20, 40}, {0, 60, 80, 20}, 40, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -24)},
    {"DETUNE LD", {100, 100, 2, 0, 60, 90, 20, 40}, {2, 80, 110, 40}, 10, 1, FX(0, 0, 12, 5), XP(P_GLIDE + 1, 60)},
    {"WARM SAWS", {30, 50, 1, 20, 40, 60, 0, 0}, {30, 90, 120, 70}, 10, 0, FX(0, 20, 0, 12)},
    {"INIT", {50, 60, 2, 0, 64, 100, 0, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
};

static const engine_t ENG_SUPERSAW = {
    "SUPERSAW", {"SAWS", "FLT"},
    {
        {"DTUN", F_PCT, 0, 127, 50, 0, 0},
        {"MIX", F_PCT, 0, 127, 60, 0, 0},
        {"SAWS", F_ENUM, 0, 2, 2, N_SSW_N, 0},
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
        {"HPF", F_PCT, 0, 127, 64, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 100, 0, 0},
        {"RES", F_PCT, 0, 127, 0, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
    },
    SUPERSAW_PRESETS, sizeof(SUPERSAW_PRESETS) / sizeof(SUPERSAW_PRESETS[0]), 1, supersaw_note_on, supersaw_render,
    0xF81F, {P_E0, P_E1, P_E5, P_E6}, SUPERSAW_POLY, 0, 0, 0, 0, 0, supersaw_spread, 0,
};
