/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LA (LIVEnPERF after 1.3, Jim 2026-12-13, lot B): the late-80s linear-arithmetic idea, a short recorded attack
 * over a synthesised sustain (the ear takes the instrument from its first 50 ms). The attacks are our own
 * (la_attacks.h, tools/gen_la_attacks.py: partials, noise, a plucked string; no ROM, no recording): 8 of 2048
 * signed 8-bit samples at 22050 Hz, played once from the note's start, at the note's pitch (the noise ones and the
 * thump follow the key by half). The sustain: one or two oscillators through the 4-pole low-pass (eng_ladder.c
 * lad4); the attack goes round the filter, as there.
 *   ATK   the attack: BRTH (air), MLLT (a bar struck), BELL, PLCK (a string plucked), HAMR (a hammer on a string),
 *         SLAP (a thump), BOW (rosin), VOX (a sung 't')
 *   ALVL  its level; ALEN its length (127 all of it, less: cut sooner, with a fade)
 *   WAVE  the sustain's wave: SAW, SQR, SINE, TRI
 *   DTUN  a second oscillator detuned over it (0: one alone, lighter)
 *   SWEL  the sustain's swell from the note's start (0: at once, 127 ~3 s), under the attack
 *   CUT   the low-pass; RES its resonance
 * Voice: ph[0], ph[1] the oscillators, ph[2] the attack's position (Q12, 22050 Hz samples); s[0..4] the filter,
 * s[5] the swell (Q15). Cost: one or two oscillators, an 8-bit read, the filter. */
#include "la_attacks.h"

static const char *const N_LA_ATK[] = {LA_NAMES};
static const char *const N_LA_WAVE[] = {"SAW", "SQR", "SINE", "TRI"};
#define LA_ENDQ ((uint32_t)(LA_LEN - 1) << 12)

static uint32_t la_isqrt(uint32_t x)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > x)
        b >>= 2;
    while (b) {
        if (x >= r + b) {
            x -= r + b;
            r = (r >> 1) + b;
        } else {
            r >>= 1;
        }
        b >>= 2;
    }
    return r;
}

/* the attack's step per output sample, Q12 of its samples: 22050 / 44100 at C4, times the note's ratio to C4
 * (inc / 25480519, C4's increment); half that ratio's octaves for the ones that do not follow the key */
static uint32_t la_step(uint32_t inc, uint32_t k)
{
    uint32_t s = (uint32_t)(((uint64_t)inc * 345207u) >> 32);   /* 2048 x inc / 25480519 */
    if (!LA_TRACK[k % LA_N])
        s = la_isqrt(s * 2048u);
    return s < 64u ? 64u : s > 65535u ? 65535u : s;
}

static inline int32_t la_osc(uint32_t w, uint32_t ph, uint32_t inc)
{
    switch (w) {
    case 1:
        return osc_pulse(ph, inc, 0x80000000u);
    case 2:
        return sine_i(ph);
    case 3:
        return osc_tri(ph);
    default:
        return osc_saw(ph, inc);
    }
}

static void la_note_on(track_t *t, voice_t *v)
{
    if (v->env || v->env_out) {                                  /* (2.4, Auditor: cleared in a sounding voice, a click;
                                                                  * its attack goes on: voice_start keeps ph[2], and its end) */
        if (t->p[P_E5])
            v->s[5] = swell_again(v->s[5]);
        return;
    }
    v->ph[0] = 0, v->ph[1] = 0x55555555u;
    v->ph[2] = 0;
    v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = v->s[5] = 0;
    v->s[6] = t->p[P_E2] >= 127 ? (int32_t)LA_ENDQ : (int32_t)((uint32_t)(((LA_LEN - 1) * (24 + t->p[P_E2])) / 151) << 12);
}

static void la_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t i, k = (uint32_t)p[P_E0] % LA_N, w = (uint32_t)p[P_E3] & 3u, inc = m->inc, ph0 = v->ph[0], ph1 = v->ph[1];
    uint32_t pos = v->ph[2], step = la_step(inc, k), end, fz, inc1;
    const int8_t *a = LA_DATA[k];
    int32_t alvl = p[P_E1] * 258, dt = p[P_E4] * 5, sw = v->s[5], st[5], cut, gk, rk = p[P_E7] * 16300 / 127, swd;
    int32_t ms = 5 + ((p[P_E5] * p[P_E5]) * 19) / 100;          /* the swell's time, ms (5 .. ~3070) */
    pe_rmp_t ra, rs;
    end = (uint32_t)v->s[6];                                     /* LIVEnPERF 2.2: ALEN the note's, as it started (moved
                                                                  * under it, the attack's fade jumped: a click) */
    fz = end >> 2;                                               /* the last quarter fades */
    inc1 = inc + (uint32_t)(int32_t)(((int64_t)inc * dt) >> 15);
    swd = p[P_E5] ? 23774 / ms : 32767;                          /* per block: 32767 x CTL / (ms x 44.1) */
    pe_rmp(&ra, pe_was(t, P_E1) * 258, alvl);                    /* (LIVEnPERF 2.2) ALVL moved: a ramp */
    if (sw < 0) {                                                /* (2.4: played again, down first: swell_again) */
        int32_t f = swell_fall(sw);
        pe_rmp(&rs, -sw, f < 0 ? -f : f);
        sw = f, swd = 0;
    } else if (pe_moved(t, P_E5))                                       /* (LIVEnPERF 2.2) SWEL moved: to the next block's swell over this
                                                                  * one (SWEL 0 took it to full at once) */
        pe_rmp(&rs, sw, sw + swd > 32767 ? 32767 : sw + swd);
    else
        pe_rmp(&rs, sw, sw);
    cut = (p[P_E6] << 8) + m->cutoff + ((64 * (v->pitch16 - 60 * 16)) >> 4);
    gk = lad_gk(cut);
    rk = lad_k(rk, gk);
    for (i = 0; i < 5u; i++)
        st[i] = v->s[i];
    for (i = 0; i < n; i++) {
        int32_t s = la_osc(w, ph0, inc), y, x = 0;
        ph0 += inc;
        if (dt) {
            s = (s + la_osc(w, ph1, inc1)) >> 1;
            ph1 += inc1;
        }
        y = lad4(mulq15(s, pe_rmp_next(&rs)) >> 1, st, gk, rk);
        if (pos < end) {                                         /* the attack, round the filter */
            uint32_t j = pos >> 12;
            int32_t f = (int32_t)(pos & 4095u);
            x = (a[j] << 8) + (((a[j + 1u] - a[j]) * f) >> 4);
            if (end - pos < fz) {
                uint32_t g = (end - pos) / ((fz >> 15) + 1u);
                x = mulq15(x, g > 32767u ? 32767 : (int32_t)g);
            }
            x = mulq15(x, pe_rmp_next(&ra));
            pos += step;
        }
        out[i] += mulq15(mulq15(y * 2 + x, amp_at(m, i)), VOICE_FS) << 1;
    }
    sw += swd;
    v->s[5] = sw > 32767 ? 32767 : sw;
    v->ph[0] = ph0;
    v->ph[1] = dt ? ph1 : ph1 + inc1 * n;
    v->ph[2] = pos;
    for (i = 0; i < 5u; i++)
        v->s[i] = st[i];
}

static void la_spread(track_t *t, voice_t *v, uint32_t r)
{
    (void)t;
    v->ph[0] += r;
    v->ph[1] += r * 3u;
    v->ph[2] = LA_ENDQ;                              /* UNISON: the attack once (the first voice's); the same samples on
                                                      * every voice stacked +9 dB over POLY on the low notes */
}

static const preset_t LA_PRESETS[] = {
    /* name, {ATK, ALVL, ALEN, WAVE, DTUN, SWEL, CUT, RES}, {A D S R}, fenv, mono */
    {"DREAM BELL", {2, 110, 127, 0, 40, 60, 70, 10}, {0, 90, 110, 80}, 10, 0, FX(0, 30, 14, 20)},
    {"BELL PAD", {2, 127, 127, 2, 30, 80, 80, 0}, {0, 100, 120, 90}, 0, 0, FX(0, 20, 9, 20)},
    {"BREATH PAD", {0, 100, 127, 0, 50, 70, 60, 0}, {10, 90, 120, 80}, 10, 0, FX(0, 30, 0, 20)},
    {"MALLET KEY", {1, 127, 100, 2, 0, 0, 90, 0}, {0, 80, 40, 50}, 0, 0, FX(0, 0, 0, 6)},
    {"PICK STRNG", {3, 120, 127, 0, 20, 30, 64, 10}, {0, 85, 90, 60}, 20, 0, FX(0, 20, 0, 8)},
    {"DIGI PIANO", {4, 90, 110, 3, 5, 0, 80, 0}, {0, 90, 50, 50}, 10, 0, FX(0, 0, 0, 4)},   /* (2.4.1, Jim: clean) */
    {"THUMB BASS", {5, 110, 80, 0, 0, 0, 56, 30}, {0, 70, 80, 20}, 30, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -24)},
    {"BOW STRING", {6, 110, 127, 0, 40, 50, 58, 0}, {6, 90, 120, 70}, 0, 0, FX(0, 30, 0, 16)},
    {"VOX PAD", {7, 100, 127, 3, 30, 70, 54, 20}, {10, 90, 120, 80}, 0, 0, FX(0, 30, 0, 20)},
    {"GLASS KEYS", {2, 100, 90, 1, 20, 0, 96, 0}, {0, 80, 60, 50}, 0, 0, FX(0, 10, 9, 8)},
    {"INIT", {2, 100, 127, 0, 0, 0, 100, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
};

static const engine_t ENG_LA = {
    "LA", {"SOURCE", "SUSTAIN"},
    {
        {"ATK", F_ENUM, 0, LA_N - 1, 2, N_LA_ATK, 0},
        {"ALVL", F_PCT, 0, 127, 100, 0, 0},
        {"ALEN", F_PCT, 0, 127, 127, 0, 0},
        {"WAVE", F_ENUM, 0, 3, 0, N_LA_WAVE, 0},
        {"DTUN", F_PCT, 0, 127, 0, 0, 0},
        {"SWEL", F_PCT, 0, 127, 0, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 100, 0, 0},
        {"RES", F_PCT, 0, 127, 0, 0, 0},
    },
    LA_PRESETS, sizeof(LA_PRESETS) / sizeof(LA_PRESETS[0]), 1, la_note_on, la_render,
    0x5CFF, {P_E0, P_E1, P_E5, P_E6}, 0, 0, 0, 0, 0, 0, la_spread, 0,
};
