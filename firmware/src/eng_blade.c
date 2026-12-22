/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* BLADE (LIVEnPERF after 1.3, Jim 2026-12-13, lot B): an approach to the late-70s two-tier polysynths of film brass
 * and pads (not a copy). Each voice two layers, I and II, each an oscillator from saw to square and its own 2-pole
 * low-pass (dsp.c tsvf); the touch opens them (velocity, and the pressure through the track's AT routing); layer II
 * detuned and slower: it swells in, its filter opening as it comes (the brass's "bwaah", the pads' movement).
 *   BAL   layer I against layer II
 *   WAV1  layer I's wave, saw (0) to square (127); WAV2 layer II's
 *   DTUN  layer II's detune (0 .. ~40 cents)
 *   SLOW  layer II's swell (0 with I .. 127 ~3 s)
 *   TCH   the touch: how much the velocity opens the filters
 *   CUT   the low-pass of both; RES their resonance
 * Voice: ph[0], ph[1] the layers' phases; s[0..1] layer I's filter, s[2..3] layer II's, s[4] II's swell (Q15).
 * Cost: four saws a sample (two a layer) and two filters: BLADE_POLY voices. */
#ifndef BLADE_POLY
#define BLADE_POLY 8u
#endif

static void blade_note_on(track_t *t, voice_t *v)
{
    (void)t;
    if (!v->env && !v->env_out) {
        v->ph[0] = 0, v->ph[1] = 0x6A09E667u;
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = 0;
    } else if (t->p[P_E4])                          /* (2.4, Auditor: cleared in a sounding voice, a click) */
        v->s[4] = swell_again(v->s[4]);
}

static inline int32_t blade_osc(uint32_t ph, uint32_t inc, int32_t k)
{
    int32_t s = osc_saw(ph, inc);
    if (k)                                          /* saw to square: the saw less a saw half a turn on */
        s -= mulq15(osc_saw(ph + 0x80000000u, inc), k);
    return s >> 1;
}

static void blade_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t i, inc = m->inc, inc2, ph0 = v->ph[0], ph1 = v->ph[1];
    int32_t g2 = p[P_E0] * 258, g1 = 32767 - g2, k1 = p[P_E1] * 258, k2 = p[P_E2] * 258, sw = v->s[4];
    int32_t ms = 5 + ((p[P_E4] * p[P_E4]) * 19) / 100, cut, a = v->s[0], b = v->s[1], c = v->s[2], d = v->s[3];
    int32_t swn = sw + (p[P_E4] ? 23774 / ms : 32767), fall = sw < 0;
    pe_rmp_t r1, r2;                                /* LIVEnPERF 2.2: BAL, WAV1, WAV2 and SLOW moved: a ramp */
    tsvf_t f1, f2;
    if (fall)                                       /* (2.4: played again, II goes down first: swell_again) */
        swn = swell_fall(sw), sw = -sw;
    inc2 = inc + (uint32_t)(int32_t)(((int64_t)inc * (p[P_E3] * 6)) >> 15);
    cut = (p[P_E6] << 8) + m->cutoff + ((64 * (v->pitch16 - 60 * 16)) >> 4) + ((int32_t)v->vel - 64) * p[P_E5];
    tsvf_coef(&f1, cut, p[P_E7]);
    tsvf_coef(&f2, cut - mulq15(32 << 8, 32767 - sw), p[P_E7]);   /* II opens as it swells */
    swn = swn > 32767 ? 32767 : swn;
    g2 = mulq15(g2, sw);
    if (pe_moved(t, P_E0) | pe_moved(t, P_E4) | fall) {    /* (from the last block's gains to the next one's: SLOW 0 took
                                                     * layer II to full at once, tests/lnp_ramp_test.c) */
        int32_t o2 = mulq15(pe_was(t, P_E0) * 258, sw);
        pe_rmp(&r1, 32767 - pe_was(t, P_E0) * 258, g1), pe_rmp(&r2, o2, mulq15(p[P_E0] * 258, swn < 0 ? -swn : swn));
    } else
        pe_rmp(&r1, g1, g1), pe_rmp(&r2, g2, g2);
    for (i = 0; i < n; i++) {
        int32_t y = mulq15(tsvf_lp(&f1, blade_osc(ph0, inc, k1), &a, &b), pe_rmp_next(&r1));
        y += mulq15(tsvf_lp(&f2, blade_osc(ph1, inc2, k2), &c, &d), pe_rmp_next(&r2));
        ph0 += inc;
        ph1 += inc2;
        out[i] += mulq15(mulq15(y, amp_at(m, i)), VOICE_FS) << 1;
    }
    v->s[4] = swn;
    v->ph[0] = ph0, v->ph[1] = ph1;
    v->s[0] = a, v->s[1] = b, v->s[2] = c, v->s[3] = d;
}

static void blade_spread(track_t *t, voice_t *v, uint32_t r)
{
    (void)t;
    v->ph[0] += r;
    v->ph[1] += r * 3u;
}

static const preset_t BLADE_PRESETS[] = {
    /* name, {BAL, WAV1, WAV2, DTUN, SLOW, TCH, CUT, RES}, {A D S R}, fenv, mono */
    {"FILM BRASS", {64, 0, 20, 40, 40, 60, 56, 20}, {8, 90, 110, 50}, 40, 0, FX(0, 20, 20, 70)},
    {"BLADE PAD", {70, 10, 60, 50, 90, 30, 60, 10}, {50, 100, 120, 100}, 10, 0, FX(0, 30, 30, 80)},
    {"SWELL BRSS", {80, 0, 0, 30, 70, 70, 50, 30}, {20, 100, 120, 60}, 30, 0, FX(0, 20, 20, 70)},
    {"DARK STRNG", {60, 0, 0, 60, 60, 20, 48, 0}, {40, 100, 120, 90}, 0, 0, FX(0, 30, 20, 80)},
    {"SYNC HORNS", {50, 20, 40, 20, 20, 80, 60, 40}, {4, 90, 100, 40}, 40, 0, FX(0, 10, 20, 50)},
    {"HOLLOW PAD", {64, 127, 100, 40, 80, 20, 64, 10}, {40, 100, 120, 90}, 0, 0, FX(0, 30, 30, 80)},
    {"SOLO BRASS", {50, 0, 30, 20, 30, 90, 54, 30}, {6, 90, 110, 40}, 50, 1, FX(0, 0, 30, 50), XP(P_GLIDE + 1, 20)},
    {"EPIC CHORD", {64, 0, 0, 50, 50, 50, 70, 10}, {10, 90, 110, 70}, 20, 0, FX(0, 30, 30, 70)},
    {"INIT", {64, 0, 0, 30, 0, 40, 90, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
};

static const engine_t ENG_BLADE = {
    "BLADE", {"LAYERS", "TOUCH"},
    {
        {"BAL", F_PCT, 0, 127, 64, 0, 0},
        {"WAV1", F_PCT, 0, 127, 0, 0, 0},
        {"WAV2", F_PCT, 0, 127, 0, 0, 0},
        {"DTUN", F_PCT, 0, 127, 30, 0, 0},
        {"SLOW", F_PCT, 0, 127, 0, 0, 0},
        {"TCH", F_PCT, 0, 127, 40, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 90, 0, 0},
        {"RES", F_PCT, 0, 127, 0, 0, 0},
    },
    BLADE_PRESETS, sizeof(BLADE_PRESETS) / sizeof(BLADE_PRESETS[0]), 1, blade_note_on, blade_render,
    0xFB40, {P_E0, P_E4, P_E5, P_E6}, BLADE_POLY, 0, 0, 0, 0, 0, blade_spread, 0,
};
