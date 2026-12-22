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
 * PLS's width: the track's SHP (LFO > SHP for PWM). B into the filter: the coefficient every 8 samples. */
static const char *const N_PM_WA[] = {"SAW", "PLS", "SAWS", "PLSS"};
static const char *const N_PM_WB[] = {"SAW", "TRI", "PLS", "LOW"};
static const char *const N_PM_RT[] = {"E>A", "B>A", "E>PW", "B>PW", "B>FL", "ALL"};
enum { PMR_EA, PMR_BA, PMR_EPW, PMR_BPW, PMR_BFL, PMR_ALL };

static void polymod_note_on(track_t *t, voice_t *v)
{
    (void)t;
    if (!v->env && !v->env_out) {                     /* (2.4, Auditor: the filter too; cleared in a sounding voice, a click) */
        v->ph[0] = v->ph[1] = 0;
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = v->s[5] = 0;
    }
}

static void polymod_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t wa = (uint32_t)p[P_E0] & 3u, wb = (uint32_t)p[P_E1] & 3u, rt = (uint32_t)p[P_E5] % 6u, i;
    uint32_t sync = wa >= 2u, pls = wa & 1u, low = wb == 3u, ia = m->inc, ib, pa = v->ph[0], pb = v->ph[1];
    uint32_t pw = 0x80000000u + (uint32_t)((m->shape - (64 << 8)) << 15);
    int32_t mixb = low ? 0 : p[P_E3] * 258, amt = p[P_E4] * 258, k = p[P_E7] * 15600 / 127, st[5], gk, kk, dc = v->s[5];
    int32_t env = mulq15(m->envq15, amt), cut = (p[P_E6] << 8) + m->cutoff + ((64 * (v->pitch16 - 60 * 16)) >> 4);
    int sa = rt == PMR_EA || rt == PMR_ALL, sb = rt == PMR_BA || rt == PMR_ALL;   /* A's pitch from the env / B */
    int wpe = rt == PMR_EPW, wpb = rt == PMR_BPW, fb = rt == PMR_BFL || rt == PMR_ALL;
    for (i = 0; i < 5u; i++)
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
    gk = lad_gk(cut), kk = lad_k(k, gk);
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
            gk = lad_gk(cut + (mq >> 3)), kk = lad_k(k, gk);           /* (B in the filter: up to ~16 steps) */
        a = pls ? osc_pulse(pa, inc, w) : osc_saw(pa, inc);
        pa += inc;
        pb += ib;
        if (sync && pb < pb0)                                                       /* B wrapped: A starts over */
            pa = 0;
        s = (a >> 1) + (mulq15(b, mixb) >> 1);
        s = lad4(s, st, gk, kk);
        if (wa) {                                                                   /* (LIVEnPERF 2.5, Auditor: the DC of a */
            dc += s - (dc >> 9);                                                    /* synced wave or a pulse's width out, */
            s -= dc >> 9;                                                           /* ~14 Hz, as TINE's; Q9: no dead band) */
        }
        out[i] += mulq15(mulq15(s, amp_at(m, i)), VOICE_FS) << 1;
    }
    v->ph[0] = pa;
    v->ph[1] = pb;
    for (i = 0; i < 5u; i++)
        v->s[i] = st[i];
    v->s[5] = wa ? dc : 0;
}

static const preset_t POLYMOD_PRESETS[] = {
    /* name, {WAVA, WAVB, TUNB, MIXB, PMOD, ROUT, CUT, RES}, {A D S R}, fenv, mono */
    {"SYNC SWEEP", {2, 0, 7, 0, 90, 0, 84, 30}, {0, 90, 90, 30}, 20, 1, FX(0, 10, 24, 24), XP(P_GLIDE + 1, 12)},
    {"POLY BRASS", {0, 0, 7, 70, 0, 0, 52, 26}, {18, 80, 100, 40}, 44, 0, FX(0, 20, 12, 30)},
    {"BELL MOD", {1, 1, 19, 60, 70, 3, 80, 20}, {0, 70, 56, 60}, 10, 0, FX(0, 20, 30, 50)},
    {"WARM POLY", {0, 3, 12, 0, 18, 3, 60, 18}, {60, 90, 110, 80}, 16, 0, FX(0, 40, 20, 60)},
    {"INIT", {0, 0, 7, 60, 0, 0, 70, 20}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    /* (LIVEnPERF after 1.2.3, Jim 2026-12-13: more factory sounds; after INIT, so the stored numbers stay) */
    {"POLY PAD", {0, 0, 12, 50, 0, 0, 56, 10}, {70, 90, 115, 80}, 20, 0, FX(0, 40, 20, 60)},
    {"PWM STRING", {1, 3, 0, 0, 40, 3, 64, 10}, {50, 90, 120, 70}, 10, 0, FX(0, 30, 16, 50)},
    {"BELL PAD", {0, 1, 19, 40, 50, 4, 66, 20}, {40, 90, 100, 90}, 10, 0, FX(0, 30, 30, 60)},
    {"SYNC BRASS", {2, 0, 5, 0, 40, 0, 60, 20}, {10, 80, 100, 40}, 40, 0, FX(0, 20, 12, 30)},
    {"GROWL BASS", {2, 0, 7, 40, 60, 1, 76, 40}, {0, 70, 90, 20}, 50, 1, FX(0, 0, 0, 6), XP(P_TRANS + 1, -24)},
    {"METAL KEYS", {1, 1, 24, 40, 80, 3, 70, 20}, {0, 70, 40, 50}, 20, 0, FX(0, 20, 24, 40)},
    {"SWEEP LEAD", {2, 2, 12, 0, 100, 0, 70, 30}, {2, 80, 110, 36}, 30, 1, FX(0, 0, 30, 26), XP(P_GLIDE + 1, 24)},
};

static void polymod_spread(track_t *t, voice_t *v, uint32_t r)
{
    v->ph[0] += r;
    v->ph[1] += uni_turns(r, v->pitch16, t->p[P_E2] * 16);
}

static const engine_t ENG_POLYMOD = {
    "POLYMOD", {"OSC", "MOD+FLT"},
    {
        {"WAVA", F_ENUM, 0, 3, 0, N_PM_WA, 0},
        {"WAVB", F_ENUM, 0, 3, 0, N_PM_WB, 0},
        {"TUNB", F_INT, 0, 36, 7, 0, "st"},
        {"MIXB", F_PCT, 0, 127, 60, 0, 0},
        {"PMOD", F_PCT, 0, 127, 0, 0, 0},
        {"ROUT", F_ENUM, 0, 5, 0, N_PM_RT, 0},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 20, 0, 0},
    },
    POLYMOD_PRESETS, sizeof(POLYMOD_PRESETS) / sizeof(POLYMOD_PRESETS[0]), 1, polymod_note_on, polymod_render,
    0xE8A4, {P_E4, P_E6, P_E7, P_REL}, 0, 0, 0, 0, 0, 0, polymod_spread, 0,
};
