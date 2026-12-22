/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* STRINGS (LIVEnPERF 1.1, Jim 2026-12-11: the classic engines): the 70s string machine. Saws at 16', 8' and 4' in
 * phase (as its divided-down top octave), four voicings mixed (VLN bright 8' + 4', VLA a mellow 8', CEL 16' with some
 * 8', BASS a dark 16'), a tone control, a slow swell (CRSC, over the track's attack) and, the heart of it, the ENSEMBLE:
 * three modulated delays on the part (eng_bbd.c, engine_t.post).
 *   VLN VLA CEL BASS  the voicings' levels
 *   TONE  the brightness; ENS the ensemble's depth; CRSC the swell (0 .. 4 s); SPD the ensemble's speed */

static void strings_note_on(track_t *t, voice_t *v)
{
    (void)t;
    if (!v->env && !v->env_out) {
        v->ph[0] = v->ph[1] = v->ph[2] = 0;
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = 0;
        v->s[6] = 0;                                          /* the swell */
    } else                                                    /* (2.4, Auditor: cleared in a sounding voice, a click) */
        v->s[6] = swell_again(v->s[6]);
}

static int32_t strings_amp(track_t *t, voice_t *v, int32_t adsr)
{
    int32_t c = t->p[P_E6], r = v->s[6];
    if (!c)
        return adsr;
    if (r < 0) {                                              /* (played again: down first, swell_again) */
        v->s[6] = r = swell_fall(r);
        return mulq15(adsr, r < 0 ? -r : r);
    }
    if (r < 32767) {                                          /* 0 .. 4 s to full, a step a block */
        r += (int32_t)(32767u * CTL * 127u / ((uint32_t)FS * 4u * (uint32_t)c)) + 1;   /* (32 bits: no __divdi3) */
        v->s[6] = r = r > 32767 ? 32767 : r;
    }
    return mulq15(adsr, r);
}

static void strings_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t i, inc = m->inc, p8 = v->ph[0], p4 = v->ph[1], p16 = v->ph[2];
    int32_t lv = p[P_E0] * 129, la = p[P_E1] * 129, lc = p[P_E2] * 129, lb = p[P_E3] * 129;
    int32_t tk = 1500 + p[P_E4] * 240 + (m->cutoff >> 3), a = v->s[0], b = v->s[1], c = v->s[2], d = v->s[3];
    tk = clamp(tk, 800, 32000);
    for (i = 0; i < n; i++) {
        int32_t o8 = osc_saw(p8, inc), o4 = osc_saw(p4, inc << 1), o16 = osc_saw(p16, inc >> 1), s;
        p8 += inc;
        p4 += inc << 1;
        p16 += inc >> 1;
        a += (o8 - a) >> 2;                                    /* the mellow 8' (~2.5 kHz) */
        b += (o16 - b) >> 3;                                   /* the dark 16' (~1 kHz) */
        s = mulq15(o8 + (o4 >> 1), lv) + mulq15(a, la) + mulq15(o16 + (a >> 1), lc) + mulq15(b, lb);
        c += mulq15((s >> 2) - c, tk);                         /* TONE: two one-poles */
        d += mulq15(c - d, tk);
        out[i] += mulq15(mulq15(d, amp_at(m, i)), VOICE_FS) << 1;
    }
    v->ph[0] = p8;
    v->ph[1] = p4;
    v->ph[2] = p16;
    v->s[0] = a;
    v->s[1] = b;
    v->s[2] = c;
    v->s[3] = d;
}

static void strings_post(track_t *t, int32_t *out, uint32_t n)
{
    bbd_t *b = (bbd_t *)eng_arena_of(t, ENGI_STRINGS);
    if (t->p[P_E5] | pe_was(t, P_E5))                   /* (LIVEnPERF 2.2: ENS moved, its wet ramped, eng_bbd.c) */
        bbd_ensemble(b, out, n, t->p[P_E5], t->p[P_E7], pe_was(t, P_E5));   /* (the arena's bbd) */
    else
        bbd_feed(b, out, n);                            /* (LIVEnPERF 2.2: off, the line kept, for when it comes on) */
}

static void strings_spread(track_t *t, voice_t *v, uint32_t r)
{
    (void)t;
    v->ph[0] += r;
    v->ph[1] += r << 1;
    v->ph[2] += r >> 1;
}

static const preset_t STRINGS_PRESETS[] = {
    /* name, {VLN, VLA, CEL, BASS, TONE, ENS, CRSC, SPD}, {A D S R}, fenv, mono */
    {"STR MACH", {110, 60, 50, 0, 80, 110, 0, 50}, {40, 90, 120, 70}, 0, 0, FX(0, 0, 14, 46)},
    {"BIG STRING", {70, 110, 90, 30, 64, 127, 30, 40}, {60, 90, 120, 80}, 0, 0, FX(0, 0, 10, 56)},
    {"VIOLINS 8", {127, 0, 0, 0, 100, 100, 0, 60}, {30, 90, 120, 60}, 0, 0, FX(0, 0, 16, 40)},
    {"CELLO BASS", {0, 40, 110, 100, 50, 80, 0, 40}, {30, 90, 120, 50}, 0, 0, FX(0, 0, 0, 30)},
    {"INIT", {110, 60, 40, 0, 80, 110, 0, 50}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    /* (LIVEnPERF after 1.2.3, Jim 2026-12-13: more factory sounds; after INIT, so the stored numbers stay) */
    {"SLOW STR", {100, 90, 60, 0, 60, 120, 0, 40}, {90, 90, 120, 100}, 0, 0, FX(0, 0, 10, 56)},
    {"DISCO STR", {127, 60, 30, 0, 110, 100, 0, 70}, {20, 90, 120, 40}, 0, 0, FX(0, 0, 16, 40)},
    {"SOFT STR", {80, 80, 60, 0, 40, 110, 0, 30}, {70, 90, 120, 80}, 0, 0, FX(0, 0, 10, 50)},
    {"70S STRING", {110, 80, 40, 0, 90, 127, 20, 50}, {40, 90, 120, 70}, 0, 0, FX(0, 0, 14, 46)},
    {"LOW STRING", {0, 60, 120, 60, 50, 90, 0, 40}, {40, 90, 120, 60}, 0, 0, FX(0, 0, 6, 36)},
    {"SWELL STR", {110, 80, 60, 0, 70, 110, 100, 50}, {60, 90, 120, 80}, 0, 0, FX(0, 0, 12, 50)},
    {"BRIGHT STR", {127, 90, 0, 0, 127, 90, 0, 60}, {30, 90, 120, 60}, 0, 0, FX(0, 0, 16, 44)},
};

static const engine_t ENG_STRINGS = {
    "STRINGS", {"MIX", "TONE"},
    {
        {"VLN", F_PCT, 0, 127, 110, 0, 0},
        {"VLA", F_PCT, 0, 127, 60, 0, 0},
        {"CEL", F_PCT, 0, 127, 40, 0, 0},
        {"BASS", F_PCT, 0, 127, 0, 0, 0},
        {"TONE", F_PCT, 0, 127, 80, 0, 0},
        {"ENS", F_PCT, 0, 127, 110, 0, 0},
        {"CRSC", F_PCT, 0, 127, 0, 0, 0},
        {"SPD", F_PCT, 0, 127, 50, 0, 0},
    },
    STRINGS_PRESETS, sizeof(STRINGS_PRESETS) / sizeof(STRINGS_PRESETS[0]), 1, strings_note_on, strings_render,
    0xFE8C, {P_E4, P_E5, P_ATK, P_REL}, 0, strings_amp, 0, 0, 0, 0, strings_spread, strings_post,
};
