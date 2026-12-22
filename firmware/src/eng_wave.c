/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* WAVE (LIVEnPERF after 1.2.3, Jim 2026-12-13, lot A): wavetables in the manner of the early-80s 8-bit wavetable
 * synths, and a vector mode in the manner of the late-80s vector synths. The tables are our own (wave_tables.h,
 * tools/gen_wavetables.py: harmonic recipes, no instrument's ROM): 8 tables of 8 frames, a frame one cycle of 128
 * signed 8-bit samples. A voice reads its table at POS, the two frames around it crossfaded, each read linearly
 * interpolated; the 8 bits are kept (their grain is part of the sound).
 *   TABL  the table: BASIC (sine to pulse), RESO (a resonant peak climbing), PWM, SYNC, VOCAL, ORGAN, BELL, DIGI
 *   POS   where in it; the track's LFO > SHP and ENV > SHP move it too
 *   ENV   the ADSR's depth on the position (-64..63)
 *   TAB2  the vector's second table, read at the same position
 *   VECT  how much of it: 0 the first table alone, 127 the second alone
 *   MOVE  the vector's motion: 0 still; else the position and the mix go round a circle (POS +-40, VECT +-40), from
 *         ~0.05 Hz to ~2 Hz, each voice from its own place
 *   CUT   the 4-pole low-pass (eng_ladder.c lad4); RES its resonance
 * Voice: ph[0] the phase, ph[1] the motion's phase; s[0..4] the filter. Cost: 4 table reads a sample (8 with the
 * vector), the filter. */
#include "wave_tables.h"

static const char *const N_WT[] = {WT_NAMES};
#define WT_POSQ (127 << 8)                      /* a position, Q8 of 0..127 */

typedef struct {
    const int8_t *f0, *f1;                      /* the two frames around the position */
    int32_t w0, w1;                             /* their weights, Q15 (with the table's share of the vector) */
} wt_rd_t;

/* table k at position pos (Q8, 0..127 << 8), weighted by g (Q15) */
static void wt_at(wt_rd_t *r, uint32_t k, int32_t pos, int32_t g)
{
    int32_t q = clamp(pos, 0, WT_POSQ) * (WT_FR - 1) / 127, f = q >> 8, x = (q & 255) << 7;
    if (f >= WT_FR - 1)
        f = WT_FR - 2, x = 32767;
    r->f0 = WT_DATA[k % WT_N][f];
    r->f1 = WT_DATA[k % WT_N][f + 1];
    r->w1 = mulq15(x, g);
    r->w0 = g - r->w1;
}

static inline int32_t wt_read(const wt_rd_t *r, uint32_t i0, uint32_t i1, int32_t fr)
{
    int32_t a = (r->f0[i0] << 8) + (r->f0[i1] - r->f0[i0]) * fr;   /* +-32512 */
    int32_t b = (r->f1[i0] << 8) + (r->f1[i1] - r->f1[i0]) * fr;
    return (a * r->w0 + b * r->w1) >> 15;
}

static void wave_note_on(track_t *t, voice_t *v)
{
    (void)t;
    if (!v->env && !v->env_out) {                    /* (2.4, Auditor: the filter too; in a sounding voice, a click) */
        v->ph[0] = 0;
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = 0;
    }
    v->ph[1] = (uint32_t)(v - t->v) * 0x2AAAAAAAu + v->note * 0x9E3779B9u;   /* the motion: each voice its place */
}

static void wave_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t i, inc = m->inc, ph = v->ph[0];
    int32_t pos = (p[P_E1] << 8) + (m->shape - (64 << 8)) + ((m->envq15 * p[P_E2]) >> 6);
    int32_t vx = p[P_E4] << 8, st[5], y;
    int32_t cut = (p[P_E6] << 8) + m->cutoff + ((64 * (v->pitch16 - 60 * 16)) >> 4), gk = lad_gk(cut);
    int32_t k = lad_k(p[P_E7] * 16300 / 127, gk);
    wt_rd_t a, b;
    if (p[P_E5]) {                              /* the vector's motion: a circle round (POS, VECT) */
        uint32_t r = (uint32_t)p[P_E5];
        v->ph[1] += (r * r + 400u) * 12u * n;   /* ~0.05 .. ~2 Hz */
        pos += sine_i(v->ph[1]) * 40 >> 15 << 8;
        vx += sine_i(v->ph[1] + 0x40000000u) * 40 >> 15 << 8;
    }
    vx = clamp(vx, 0, WT_POSQ) * 258 >> 8;      /* Q15 */
    vx = vx > 32767 ? 32767 : vx;
    wt_at(&a, (uint32_t)p[P_E0], pos, 32767 - vx);
    wt_at(&b, (uint32_t)p[P_E3], pos, vx);
    for (i = 0; i < 5u; i++)
        st[i] = v->s[i];
    for (i = 0; i < n; i++) {
        uint32_t i0 = ph >> 25, i1 = (i0 + 1u) & (WT_LEN - 1u);
        int32_t fr = (int32_t)((ph >> 17) & 255u), s = 0;
        if (a.w0 | a.w1)
            s += wt_read(&a, i0, i1, fr);
        if (b.w0 | b.w1)
            s += wt_read(&b, i0, i1, fr);
        ph += inc;
        y = lad4(s >> 1, st, gk, k);
        out[i] += mulq15(mulq15(y, amp_at(m, i)), VOICE_FS) << 2;   /* (+6 dB: the filter's loss) */
    }
    v->ph[0] = ph;
    for (i = 0; i < 5u; i++)
        v->s[i] = st[i];
}

static void wave_spread(track_t *t, voice_t *v, uint32_t r)
{
    (void)t;
    v->ph[0] += r;
}

static const preset_t WAVE_PRESETS[] = {
    /* name, {TABL, POS, ENV, TAB2, VECT, MOVE, CUT, RES}, {A D S R}, fenv, mono */
    {"WAVE PAD", {1, 20, 30, 6, 40, 30, 90, 10}, {60, 90, 110, 80}, 0, 0, FX(0, 30, 20, 60)},
    {"DIGI BELL", {6, 30, 40, 7, 30, 0, 110, 0}, {0, 90, 0, 70}, 0, 0, FX(0, 10, 26, 50)},
    {"SYNC WAVE", {3, 10, 50, 0, 0, 0, 100, 20}, {2, 80, 100, 30}, 0, 1, FX(0, 0, 30, 24), XP(P_GLIDE + 1, 24)},
    {"CHOIR WAVE", {4, 50, 0, 4, 0, 50, 100, 10}, {40, 90, 120, 70}, 0, 0, FX(0, 20, 20, 56)},
    {"VECTOR PAD", {0, 64, 0, 5, 64, 60, 100, 10}, {80, 90, 120, 90}, 0, 0, FX(0, 20, 20, 60)},
    {"RESO BASS", {1, 20, 20, 0, 0, 0, 104, 24}, {0, 60, 60, 20}, 30, 1, FX(0, 0, 0, 6), XP(P_TRANS + 1, -24)},
    {"DIGI KEYS", {7, 40, 20, 6, 30, 0, 100, 0}, {0, 80, 40, 50}, 0, 0, FX(0, 20, 20, 36)},
    {"SLOW PWM", {2, 20, 0, 2, 0, 0, 90, 10}, {20, 90, 120, 60}, 0, 0, FX(0, 30, 16, 50), XP(P_LD_SHP + 1, 40, P_LRATE + 1, 30)},
    {"GLASS WAVE", {6, 80, -30, 1, 40, 20, 110, 20}, {0, 100, 60, 80}, 0, 0, FX(0, 20, 30, 56)},
    {"INIT", {0, 64, 0, 1, 0, 0, 100, 10}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
};

static const engine_t ENG_WAVE = {
    "WAVE", {"WAVE", "VECT"},
    {
        {"TABL", F_ENUM, 0, WT_N - 1, 0, N_WT, 0},
        {"POS", F_INT, 0, 127, 0, 0, 0},
        {"ENV", F_INT, -64, 63, 0, 0, 0},
        {"TAB2", F_ENUM, 0, WT_N - 1, 1, N_WT, 0},
        {"VECT", F_PCT, 0, 127, 0, 0, 0},
        {"MOVE", F_INT, 0, 127, 0, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 100, 0, 0},
        {"RES", F_PCT, 0, 127, 10, 0, 0},
    },
    WAVE_PRESETS, sizeof(WAVE_PRESETS) / sizeof(WAVE_PRESETS[0]), 1, wave_note_on, wave_render,
    0x07FF, {P_E1, P_E2, P_E4, P_E6}, 0, 0, 0, 0, 0, 0, wave_spread, 0,
};
