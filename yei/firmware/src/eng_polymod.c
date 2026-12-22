/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* POLYMOD (LIVEnPERF 1.1, Jim 2026-12-11: the classic engines): the 1978 five-voice polysynth's sound. Two oscillators,
 * A synced to B when its wave says so, and its POLY MOD: the filter envelope (the track's ENV) and oscillator B bend
 * A's pitch, A's pulse width or the filter, at audio rate (the sync sweeps, the bells, the growls), then the 4-pole
 * ladder (eng_ladder.c lad4).
 *   WAVA  oscillator A: SAW, PLS, SAWS, PLSS (S: hard-synced to B)
 *   WAVB  oscillator B: SAW, TRI, PLS, LOW (a low-frequency B: an LFO for POLY MOD, not heard)
 *   TUNB  B above A, in semitones (LOW: its rate, 0.25 .. 80 Hz)
 *   MIXB  B's level in the mix
 *   PMOD  the POLY MOD amount; ROUT where it goes: E>A (envelope to A's pitch), B>A, E>PW, B>PW, B>FL, ALL
 *   CUT   the ladder's cutoff; RES its resonance
 * PLS's width: the track's SHP (LFO > SHP for PWM). B into the filter: the coefficient every 8 samples.
 *
 * Yei Edition (LIVEnPERF Yei Edition, 2026-12-18): ported from LIVEnPERF (branch v20-sounds, firmware/src/eng_polymod.c)
 * to Felucca's engine_t: J-PRO's voice, engine 15 (core.h ENGI_POLYMOD), five voices (.poly 5, as the panel says).
 * The DSP is LIVEnPERF's, unchanged. As eng_ladder.c (its header): no fil_page / color / macro; UNISON's spread of
 * both oscillators by engines.c yei_uni_spread; the presets' extra parameters, trims and glide times in POLYMOD_X;
 * PW (P_ED_FX) moves the pulse's width (0 = as before: the square). Presets 12..23 are Yei Edition's. */
static const char *const N_PM_WA[] = {"SAW", "PLS", "SAWS", "PLSS"};
static const char *const N_PM_WB[] = {"SAW", "TRI", "PLS", "LOW"};
static const char *const N_PM_RT[] = {"E>A", "B>A", "E>PW", "B>PW", "B>FL", "ALL"};
enum { PMR_EA, PMR_BA, PMR_EPW, PMR_BPW, PMR_BFL, PMR_ALL };

static void polymod_note_on(track_t *t, voice_t *v)
{
    if (!v->env && !v->env_out) {                     /* (Yei 0.2: the ladder's states too, as eng_ladder.c) */
        v->ph[0] = v->ph[1] = 0;
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = v->s[6] = 0;
        v->s[5] = t->p[P_E6] << 8;                    /* (eng_ladder.c yei_cut_glide: from the knob) */
    }
}

static void polymod_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t wa = (uint32_t)p[P_E0] & 3u, wb = (uint32_t)p[P_E1] & 3u, rt = (uint32_t)p[P_E5] % 6u, i;
    uint32_t sync = wa >= 2u, pls = wa & 1u, low = wb == 3u, ia = m->inc, ib, pa = v->ph[0], pb = v->ph[1];
    uint32_t pw = 0x80000000u + (uint32_t)((ladder_shape(t, m) - (64 << 8)) << 15);   /* (Yei: + PW) */
    int32_t mixb = low ? 0 : p[P_E3] * 258, amt = p[P_E4] * 258, k = p[P_E7] * 15600 / 127, st[5], gk;
    int32_t env = mulq15(m->envq15, amt), cut = yei_cut_glide(&v->s[5], p[P_E6]) + m->cutoff + ((64 * (v->pitch16 - 60 * 16)) >> 4);
    int sa = rt == PMR_EA || rt == PMR_ALL, sb = rt == PMR_BA || rt == PMR_ALL;   /* A's pitch from the env / B */
    int wpe = rt == PMR_EPW, wpb = rt == PMR_BPW, fb = rt == PMR_BFL || rt == PMR_ALL;
    int32_t dc = v->s[6], bl = sync || dc;            /* the synced A's DC (its cycles cut short: up to half the level, */
    for (i = 0; i < 5u; i++)                          /* a thump at each note's end) out, ~14 Hz, Q9; no sync: as it was */
        st[i] = v->s[i];
    if (low)
        ib = (uint32_t)(p[P_E2] * p[P_E2] / 4 + 1) * 24348u;                        /* 0.25 .. 80 Hz */
    else {
        ib = pitch_inc((uint32_t)clamp(m->pitch16 + p[P_E2] * 16, 0, 2047));
        if (m->fine)
            ib += (uint32_t)((int32_t)(ib >> 12) * m->fine);
    }
    if (wpe)
        pw += (uint32_t)env << 15;                                                 /* (the env narrows the pulse) */
    gk = lad_gk(cut);
    for (i = 0; i < n; i++) {
        int32_t b = wb == 1u ? osc_tri(pb) : wb == 2u ? osc_pulse(pb, ib, 0x80000000u) : osc_saw(pb, ib), a, s, mq;
        uint32_t pb0 = pb, inc = ia, w = pw;
        if (low)
            b = osc_tri(pb);
        mq = mulq15(b, amt);
        if (sa || sb) {                                                             /* A's pitch: up to an octave either way */
            int32_t d = (sa ? env : 0) + (sb ? mq : 0);
            inc = (uint32_t)clamp((int32_t)(((int64_t)ia * (32768 + clamp(d, -16384, 32767))) >> 15), 0, 0x7FFFFFFF);
        }
        if (wpb)
            w += (uint32_t)(mq >> 1) << 16;
        if (fb && !(i & 7u))
            gk = lad_gk(cut + (mq >> 3));                                           /* (B in the filter: up to ~16 steps) */
        a = pls ? osc_pulse(pa, inc, w) : osc_saw(pa, inc);
        pa += inc;
        pb += ib;
        if (sync && pb < pb0)                                                       /* B wrapped: A starts over */
            pa = 0;
        s = (a >> 1) + (mulq15(b, mixb) >> 1);
        s = lad4(s, st, gk, k);
        if (bl) {
            int32_t d = dc >> 9;
            dc += sync ? s - d : -d;                    /* (sync just off: it lets go) */
            s = clamp(s - d, -65000, 65000);
        }
        out[i] += mulq15(mulq15(s, amp_at(m, i)), VOICE_FS) << 1;
    }
    v->ph[0] = pa;
    v->ph[1] = pb;
    for (i = 0; i < 5u; i++)
        v->s[i] = st[i];
    v->s[6] = !sync && dc > -512 && dc < 512 ? 0 : dc;
}

static const preset_t POLYMOD_PRESETS[] = {
    /* name, {WAVA, WAVB, TUNB, MIXB, PMOD, ROUT, CUT, RES}, {A D S R}, fenv, mono (LIVEnPERF's 0..11, as they were;
     * their glide and transpose: POLYMOD_X) */
    {"Sync Sweep", {2, 0, 7, 0, 90, 0, 84, 30}, {0, 90, 90, 30}, 20, 1, FX(0, 10, 24, 24)},                  /* P11 */
    {"Poly Brass", {0, 0, 7, 70, 0, 0, 52, 26}, {18, 80, 100, 40}, 44, 0, FX(0, 20, 12, 30)},
    {"Bell Mod", {1, 1, 19, 60, 70, 3, 80, 20}, {0, 70, 56, 60}, 10, 0, FX(0, 20, 30, 50)},
    {"Warm Poly", {0, 3, 12, 0, 18, 3, 60, 18}, {60, 90, 110, 80}, 16, 0, FX(0, 40, 20, 60)},
    {"Init", {0, 0, 7, 60, 0, 0, 70, 20}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    /* (LIVEnPERF after 1.2.3, Jim 2026-12-13: more factory sounds; after INIT, so the stored numbers stay) */
    {"Poly Pad", {0, 0, 12, 50, 0, 0, 56, 10}, {70, 90, 115, 80}, 20, 0, FX(0, 40, 20, 60)},
    {"PWM String", {1, 3, 0, 0, 40, 3, 64, 10}, {50, 90, 120, 70}, 10, 0, FX(0, 30, 16, 50)},
    {"Bell Pad", {0, 1, 19, 40, 50, 4, 66, 20}, {40, 90, 100, 90}, 10, 0, FX(0, 30, 30, 60)},
    {"Sync Brass", {2, 0, 5, 0, 40, 0, 60, 20}, {10, 80, 100, 40}, 40, 0, FX(0, 20, 12, 30)},                /* P21 */
    {"Growl Bass", {2, 0, 7, 40, 60, 1, 76, 40}, {0, 70, 90, 20}, 50, 1, FX(0, 0, 0, 6)},
    {"Metal Keys", {1, 1, 24, 40, 80, 3, 70, 20}, {0, 70, 40, 50}, 20, 0, FX(0, 20, 24, 40)},
    {"Sweep Lead", {2, 2, 12, 0, 100, 0, 70, 30}, {2, 80, 110, 36}, 30, 1, FX(0, 0, 30, 26)},
    /* (Yei Edition: J-PRO's group P, banks 2 and 3) */
    {"Oct Brass", {0, 0, 12, 60, 0, 0, 50, 20}, {20, 80, 100, 40}, 45, 0, FX(0, 20, 12, 30)},
    {"Scream Syn", {2, 0, 0, 0, 127, 0, 84, 40}, {0, 80, 100, 30}, 30, 1, FX(0, 0, 26, 24)},
    {"80s Sync", {2, 2, 0, 40, 100, 0, 80, 20}, {2, 70, 90, 30}, 20, 1, FX(0, 10, 24, 24)},
    {"Strings 5", {1, 3, 0, 0, 30, 3, 70, 10}, {60, 90, 120, 80}, 8, 0, FX(0, 40, 16, 56)},
    {"Glass Bell", {1, 1, 24, 30, 100, 1, 95, 10}, {0, 60, 0, 80}, 0, 0, FX(0, 20, 30, 56)},                 /* P31 */
    {"Clav 5", {1, 0, 12, 40, 0, 0, 80, 30}, {0, 70, 0, 20}, 50, 0, FX(0, 0, 10, 16)},
    {"Choir Pad", {0, 3, 20, 0, 40, 4, 58, 40}, {60, 90, 110, 80}, 20, 0, FX(0, 40, 20, 60)},
    {"Fifth Stab", {0, 0, 7, 60, 0, 0, 56, 30}, {0, 60, 40, 20}, 55, 0, FX(0, 10, 16, 24)},
    {"Pluck 5", {1, 1, 12, 40, 0, 0, 82, 10}, {0, 72, 0, 60}, 30, 0, FX(0, 20, 24, 40)},
    {"Wow Bass", {0, 0, 12, 60, 0, 0, 30, 60}, {0, 60, 70, 20}, 60, 1, FX(0, 0, 0, 6)},
    {"Pulse Bass", {1, 2, 12, 50, 0, 0, 40, 30}, {0, 60, 80, 16}, 40, 1, FX(0, 0, 0, 6)},
    {"Wah Chord", {0, 3, 30, 0, 90, 4, 60, 50}, {0, 64, 127, 30}, 0, 0, FX(0, 20, 16, 30)},
};
#define POLYMOD_GL(g) P_GLIDE + 1, (g) + 23   /* LIVEnPERF's GLIDE g, the same time here (eng_ladder.c's header) */
#define POLYMOD_LV(trim) P_LEVEL + 1, 104 + (trim)
/* (Yei Edition) the rest of each preset, as LADDER_X (eng_ladder.c) */
static const yei_px_t POLYMOD_X[NELEM(POLYMOD_PRESETS)] = {
    {{POLYMOD_GL(12), POLYMOD_LV(-9)}},                         /* SYNC SWEEP */
    {{POLYMOD_LV(-22)}},                                         /* POLY BRASS */
    {{POLYMOD_LV(-9)}},                                         /* BELL MOD */
    {{POLYMOD_LV(-17)}},                                          /* WARM POLY */
    {{POLYMOD_LV(-24)}},                                         /* INIT */
    {{POLYMOD_LV(-25)}},                                         /* POLY PAD */
    {{POLYMOD_LV(-23)}},                                         /* PWM STRING */
    {{POLYMOD_LV(-20)}},                                         /* BELL PAD */
    {{POLYMOD_LV(-18)}},                                          /* SYNC BRASS */
    {{P_TRANS + 1, -24, POLYMOD_LV(-6)}},                       /* GROWL BASS */
    {{POLYMOD_LV(-6)}},                                         /* METAL KEYS */
    {{POLYMOD_GL(24), POLYMOD_LV(-8)}},                         /* SWEEP LEAD */
    {{POLYMOD_LV(-22)}},                                         /* OCT BRASS */
    {{POLYMOD_GL(20), POLYMOD_LV(-8)}},                          /* SCREAM SYN */
    {{POLYMOD_GL(10), POLYMOD_LV(-9)}},                          /* 80S SYNC */
    {{P_LD_PIT + 1, 1, P_LRATE + 1, 84, POLYMOD_LV(-23)}},       /* STRINGS 5 */
    {{POLYMOD_LV(-6)}},                                         /* GLASS BELL */
    {{POLYMOD_LV(-11)}},                                          /* CLAV 5 */
    {{POLYMOD_LV(-16)}},                                         /* CHOIR PAD */
    {{POLYMOD_LV(-17)}},                                          /* FIFTH STAB */
    {{POLYMOD_LV(-12)}},                                          /* PLUCK 5 */
    {{P_TRANS + 1, -24, POLYMOD_LV(-1)}},                       /* WOW BASS */
    {{P_TRANS + 1, -24, POLYMOD_LV(-2)}},                       /* PULSE BASS */
    {{POLYMOD_LV(-17)}},                                          /* WAH CHORD */
};
#undef POLYMOD_GL
#undef POLYMOD_LV

/* (polymod_spread: engines.c yei_uni_spread, Yei Edition: voice.c has moved ph[0] already) */

static const engine_t ENG_POLYMOD = {
    .name = "POLYMOD",
    .page_title = {"OSC", "MOD+FLT"},
    .edit = {
        {"WAVA", F_ENUM, 0, 3, 0, N_PM_WA, 0},
        {"WAVB", F_ENUM, 0, 3, 0, N_PM_WB, 0},
        {"TUNB", F_INT, 0, 36, 7, 0, "st"},
        {"MIXB", F_PCT, 0, 127, 60, 0, 0},
        {"PMOD", F_PCT, 0, 127, 0, 0, 0},
        {"ROUT", F_ENUM, 0, 5, 0, N_PM_RT, 0},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 20, 0, 0},
    },
    .presets = POLYMOD_PRESETS,
    .npresets = NELEM(POLYMOD_PRESETS),
    .knob = {P_E4, P_E6, P_E7, P_REL},
    .poly = 5,                     /* (Yei Edition: J-PRO, five voices; LIVEnPERF: 0, all) */
    .note_on = polymod_note_on,
    .render = polymod_render,
};
