/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LADDER (LIVEnPERF 1.1, Jim 2026-12-11: the classic engines; the first one, a prototype to measure the CPU): the
 * classic American monophonic synthesizer's sound. Three band-limited oscillators (the third an octave below), a mixer
 * that saturates (DRV), and a 4-pole (24 dB) transistor ladder low-pass: four one-pole stages, the output fed back
 * (EMPH) through a saturating input stage, so a high EMPH loses some low end and sings (self-oscillates near the top)
 * instead of clipping. The filter's envelope is the track's ENV > FLT, its key tracking fixed (as ANALOG's KTR 64).
 *   WAVE  oscillator 1: SAW, TRI, SQR, PLS (PLS: the track's SHP moves its width)
 *   WAV2  oscillators 2 and 3: the wave (bits 0-1) and, in the bits above (1.4.1, Jim 2026-12-14), oscillator 2's
 *         interval: 0, +7, +12, -12, +19, +24 semitones ("SAW+7" .. "PLS+24"; 0..3 as before)
 *   DTN   oscillator 2 above 1, in cents (3 a little below its octave down, by half of it)
 *   OSC2  oscillator 2's level; OSC3 oscillator 3's (an octave down)
 *   CUT   the ladder's cutoff; EMPH its resonance (emphasis); DRV the mixer's drive
 * Fixed point as ANALOG: Q15 signals, the stages' coefficient Q16 (1 - its pole, from SVF_G's tan, once a block).
 *
 * Yei Edition (LIVEnPERF Yei Edition, 2026-12-18): ported from LIVEnPERF (branch v20-sounds, firmware/src/eng_ladder.c)
 * to Felucca's engine_t: J-MINI's voice, engine 14 (core.h ENGI_LADDER). The DSP is LIVEnPERF's, unchanged. What
 * LIVEnPERF's host gave it and this one does not: its engine_t's fil_page / color / macro (none here; macro is .knob),
 * UNISON's spread of all three oscillators (voice.c: engines.c yei_uni_spread), the presets' extra parameters
 * (preset_t.x: LADDER_X, set by engines.c yei_preset_x) with their level trims (LIVEnPERF's preset_trim.h folded into
 * P_LEVEL) and its glide times (0.6: by voice.c's law, the ms of an octave: LIVEnPERF's 1 to 20 ms were never heard).
 * Added for the J-MINI panel: P_ED_FX (unused by Felucca's other
 * engines) is the pulse width, PW (0 = the square, as before; +-63 narrower either way), on PLS. Presets 12..23 are
 * Yei Edition's.
 *
 * Yei 0.6.4: closer to the original, by its service manual, for the sounds marked MINI_LAW (the factory presets and what
 * is saved from them: mini_render). What was saved before has no mark and plays as it did, sample by sample
 * (ladder_render; tests/yei_keep_test.c). The parameters are ones J-MINI's sounds always had at their defaults:
 *   MINI_LAW   0 as before 0.6.4, 1 by the manual: the four stages solved with no delay in the feedback, so the
 *              resonance is on CUT at every CUT and EMPH and sings from the same EMPH (121) everywhere; the low end
 *              EMPH takes is not given back; the square and the pulse as high as the saw (3.5 V each in the original);
 *              PW from 50 % to 14.3 % (28.6 % at +-38; the knob: 0 .. 63); CONTOUR up to 8.3 octaves; the oscillators run free
 *   MINI_FATK FDEC FSUS   the filter's own contour (0 0 127: the volume's ADSR, on a sound without the mark). Let go,
 *              it falls with F-DECAY: the original's DECAY switch on
 *   MINI_TRK   the filter's keyboard tracking: 0 as before (21 %), 1 none, 2 1/3, 3 2/3, 4 full (the whistle plays in tune)
 *   MINI_O3    oscillator 3: 0 as before (2's wave, an octave down), else 1 + its wave + 4 x its interval (MINI_IV3) */
#define MINI_FATK P_FM1_ATK
#define MINI_FDEC P_FM1_DEC
#define MINI_FSUS P_FM1_SUS
#define MINI_LAW P_FM2_ATK
#define MINI_TRK P_FM2_DEC
#define MINI_O3 P_FM2_REL
static const int8_t MINI_IV3[4] = {-12, 0, 7, 12};
static const char *const N_LADDER_WAVE[] = {"SAW", "TRI", "SQR", "PLS"};
static const char *const N_LADDER_WAV2[] = {"SAW", "TRI", "SQR", "PLS", "SAW+7", "TRI+7", "SQR+7", "PLS+7",
                                            "SAW+12", "TRI+12", "SQR+12", "PLS+12", "SAW-12", "TRI-12", "SQR-12", "PLS-12",
                                            "SAW+19", "TRI+19", "SQR+19", "PLS+19", "SAW+24", "TRI+24", "SQR+24", "PLS+24"};
static const int8_t LADDER_IV[6] = {0, 7, 12, -12, 19, 24};   /* oscillator 2's interval, semitones (WAV2 >> 2) */

/* Yei 0.2: the CUT knob glides, per voice (q8 in an engine state slot, YEI_CGL a block: a CC jumping the whole range
 * takes ~90 ms). Stepped, a CC's jump of the cutoff at a high resonance rang the filter, a click (J-C80 BRI 20 -> 110
 * at RES 120: 3.4x the sound's own steepest step; tests/yei_click_test.c); a knob (jr106.c jr_glide: 0.22 step a block)
 * never reaches the limit. A fresh note starts at the knob. J-106 has its own (eng_juno.c JUNO_CGL, the 106's) */
#define YEI_CGL 256
static inline int32_t yei_cut_glide(int32_t *st, int32_t knob)
{
    int32_t c = *st + clamp((knob << 8) - *st, -YEI_CGL, YEI_CGL);
    *st = c;
    return c;
}

/* v->s[6]: the filter's contour, Q24 (up to 1 << 24), in its attack, and the filter's states are mini_render's */
#define MINI_FE_VAL ((1 << 25) - 1)
#define MINI_FE_ATK (1 << 25)
#define MINI_FE_NEW (1 << 26)

static void ladder_note_on(track_t *t, voice_t *v)
{
    if (!v->env && !v->env_out)
        v->ph[0] = 0;                                 /* a fresh note: from phase 0 */
    v->ph[1] = v->ph[0] + 0x15555555u;
    v->ph[2] = v->ph[0] + 0x2AAAAAAAu;
    /* the four stages, the fed back output: from 0 on a fresh note only (Yei 0.2: zeroed under a sounding voice, a
     * MONO retrigger or a steal in place, they clicked, tests/yei_click_test.c; voice.c keeps the phases there) */
    if (!v->env && !v->env_out) {
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = 0;
        v->s[5] = t->p[P_E5] << 8;                    /* (yei_cut_glide: from the knob) */
        v->s[6] = t->p[MINI_LAW] ? MINI_FE_NEW : 0;
        v->s[7] = 0;
        if (t->p[MINI_LAW]) {
            /* the oscillators run free: each note finds them elsewhere (from the note's number), 2 and 3 up to a fifth of
             * a turn from 1, never opposite (the same key would be 6 dB softer now and then) */
            uint32_t r = v->age * 2654435769u;
            v->ph[0] = r;
            v->ph[1] = r + ((r << 9) >> 2) - (3u << 28);
            v->ph[2] = r + ((r << 17) >> 2) - (3u << 28);
            /* (QA Y64-02) from the same point of their fundamentals: a triangle's is a quarter turn ahead of the saw's
             * and the square's, a pulse's by half of what PW moves its width: a triangle under a square came out near opposite */
            {
                const uint32_t W0[4] = {0, 0xC0000000u, 0, 0u - (uint32_t)((t->p[P_ED_FX] << 8) * 47544)};
                uint32_t w2 = (uint32_t)t->p[P_E1] & 3u;
                v->ph[0] += W0[(uint32_t)t->p[P_E0] & 3u];
                v->ph[1] += W0[w2];
                v->ph[2] += W0[t->p[MINI_O3] > 0 ? (uint32_t)(t->p[MINI_O3] - 1) & 3u : w2];
            }
        }
    }
    v->s[6] |= MINI_FE_ATK;                           /* the filter's contour: its attack, from where it is */
}

/* the filter's contour, a block on: what it adds to the cutoff (q8). A sound without the mark whose contour nobody
 * touched: the volume's, as voice.c has added it already */
static int32_t mini_contour(const track_t *t, voice_t *v, const vmod_t *m)
{
    const int16_t *p = t->p;
    int32_t fe = v->s[6], fv = fe & MINI_FE_VAL, fq, was;
    if (!p[MINI_LAW] && !p[MINI_FATK] && !p[MINI_FDEC] && p[MINI_FSUS] == 127) {
        v->s[6] = (m->envq15 << 9) | (fe & MINI_FE_NEW);   /* (a knob on it later goes on from here) */
        return 0;
    }
    if (!v->gate) {
        fe &= ~MINI_FE_ATK;
        fv -= mulq16(fv, ENV_EXP[p[MINI_FDEC] & 127]);
    } else if (fe & MINI_FE_ATK) {
        fv += (int32_t)ENV_LIN[p[MINI_FATK] & 127];
        if (fv >= 1 << 24) {
            fv = 1 << 24;
            fe &= ~MINI_FE_ATK;
        }
    } else {
        fv += mulq16(clamp(p[MINI_FSUS], 0, 127) * 132104 - fv, ENV_EXP[p[MINI_FDEC] & 127]);   /* (127: 1.0) */
    }
    fv = clamp(fv, 0, 1 << 24);
    v->s[6] = fv | (fe & ~MINI_FE_VAL);
    fq = fv >> 9;                                     /* Q15 */
    fq = fq > 32767 ? 32767 : fq;
    was = (m->envq15 * p[P_ED_FLT]) >> 7;             /* voice.c's: the volume's contour, and the accent by it */
    fv = p[MINI_LAW] ? (fq * p[P_ED_FLT] * 59) >> 12 : (fq * p[P_ED_FLT]) >> 7;   /* 63: 116 steps, 8.3 octaves */
    if (v->vel > 100u) {
        int32_t a = ((int32_t)v->vel - 100) * 8;
        was += (m->envq15 * a / 9) >> 7;
        fv += (fq * a / 9) >> 7;
    }
    return fv - was;
}
/* the keyboard's part of the cutoff (q8): MINI_TRK's thirds of an octave an octave (18.69 a 1/16 semitone). It follows
 * the pitch heard, RANGE's octaves too: a whistle goes with the oscillators */
static inline int32_t mini_track(const track_t *t, const voice_t *v)
{
    int32_t k = t->p[MINI_TRK], d = yei_key16(t, v) - 60 * 16;
    return k ? (d * (clamp(k - 1, 0, 3) * 6381)) >> 10 : (64 * d) >> 4;
}

/* (Yei Edition) the pulse's shape: the track's SHP, moved by PW (P_ED_FX) when it is set (then kept inside the range) */
static inline int32_t ladder_shape(const track_t *t, const vmod_t *m)
{
    return t->p[P_ED_FX] ? clamp(m->shape + (t->p[P_ED_FX] << 8), 1 << 8, 127 << 8) : m->shape;
}

static inline int32_t ladder_osc(uint32_t w, uint32_t ph, uint32_t inc, uint32_t pw)
{
    switch (w) {
    case 1:
        return osc_tri(ph);
    case 2:
        return osc_pulse(ph, inc, 0x80000000u);
    case 3:
        return osc_pulse(ph, inc, pw);
    default:
        return osc_saw(ph, inc);
    }
}

/* a stage's coefficient G = g / (1 + g), g = tan(pi fc / FS), Q16, at CUT 0..127 (30 Hz .. 16 kHz, 14.02 steps an octave) */
static const uint16_t MINI_G[128] = {
    140, 147, 154, 162, 170, 179, 188, 197, 207, 218, 229, 240, 253, 265, 279, 293,
    307, 323, 339, 356, 374, 393, 413, 434, 456, 479, 503, 528, 554, 582, 612, 642,
    674, 708, 744, 781, 820, 861, 904, 949, 997, 1046, 1099, 1153, 1211, 1271, 1334, 1400,
    1470, 1542, 1619, 1699, 1782, 1870, 1962, 2059, 2160, 2265, 2376, 2492, 2614, 2741, 2874, 3013,
    3158, 3311, 3470, 3636, 3810, 3992, 4182, 4381, 4588, 4804, 5030, 5266, 5512, 5768, 6035, 6314,
    6604, 6906, 7220, 7548, 7888, 8243, 8611, 8994, 9391, 9804, 10233, 10677, 11139, 11617, 12113, 12627,
    13159, 13710, 14281, 14871, 15482, 16114, 16767, 17443, 18141, 18864, 19610, 20382, 21181, 22007, 22862, 23747,
    24663, 25614, 26601, 27626, 28693, 29804, 30965, 32180, 33455, 34796, 36214, 37716, 39318, 41034, 42884, 44893,
};
/* osc_saw for inc < half a turn: one test a sample instead of two away from the wrap (the same to the last bit) */
static inline int32_t yei_saw(uint32_t ph, uint32_t inc)
{
    int32_t s = (int32_t)(ph >> 16) - 32768;
    return ph + inc < inc + inc ? s - blep(ph, inc) : s;
}
/* one of the original's waves at half scale, all as high: n samples of it times lv (Q15, up to 32768) onto b. A loop a
 * wave (the choice once a block, not once a sample) and few values alive in each */
static void mini_wave(int32_t *b, uint32_t n, uint32_t w, uint32_t ph, uint32_t inc, uint32_t pw, int32_t lv)
{
    const int32_t *e = b + n;
    if (w >= 2u) {
        for (pw = w == 2u ? 0x80000000u : pw; b < e; ph += inc)
            *b++ += mulq15((yei_saw(ph, inc) - yei_saw(ph + pw, inc)) >> 1, lv);
    } else if (w) {
        for (; b < e; ph += inc)
            *b++ += mulq15(osc_tri(ph) >> 1, lv);
    } else {
        for (; b < e; ph += inc)
            *b++ += mulq15(yei_saw(ph, inc) >> 1, lv);
    }
}
/* the sounds marked MINI_LAW (0.6.4). The filter: four one-pole stages (TPT), signals Q22, EMPH's feedback solved with no
 * delay (u = (x - k S) / (1 + k G^4), S the output the states alone give), then the input pair's saturation, tanh, as in
 * ladder_render. The cutoff moves in steps of 8 samples while it moves (a contour of 8 octaves in 10 ms) */
static void mini_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t w1 = (uint32_t)p[P_E0] & 3u, w2 = (uint32_t)p[P_E1] & 3u, w3 = w2, i = 0, sb, nsb;
    int32_t det = p[P_E2], l2 = p[P_E3] * 258, l3 = p[P_E4] * 258, iv3 = -12;
    int32_t drv = 4096 + p[P_E7] * 160;
    int32_t k = p[P_E6] * 34406 / 127, k0;                                    /* EMPH: 0 .. 4.2, Q13 (it sings from 4) */
    int32_t c1 = yei_cut_glide(&v->s[5], p[P_E5]) + m->cutoff + mini_track(t, v), c0;
    int32_t d16 = det * 16 / 100, rem = det * 16 - d16 * 100, pwv;
    int32_t s1, s2, s3, s4, mix[CTL], amp0 = m->amp0, da = m->amp1 - amp0, ax = 0;   /* (ax: dsp.c amp_at's ramp) */
    uint32_t inc1 = m->inc, inc2, inc3, pw, ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
    if (!(v->s[6] & MINI_FE_NEW)) {                                          /* (a voice of a sound without the mark) */
        for (i = 0; i < 4u; i++)
            v->s[i] = clamp(v->s[i], -131072, 131071) * 128;
        v->s[6] = (m->envq15 << 9) | MINI_FE_NEW;
        v->s[7] = 0;
        i = 0;
    }
    c1 = clamp(c1 + mini_contour(t, v, m), 0, 127 << 8);
    s1 = v->s[0], s2 = v->s[1], s3 = v->s[2], s4 = v->s[3];
    c0 = v->s[7] ? v->s[7] - 1 : c1;
    k0 = v->s[7] ? v->s[4] : k;
    nsb = (c1 - c0 > 48 || c0 - c1 > 48 || k != k0) && !(n & 3u) ? 4u : 1u;
    /* PW: the pulse's width moved from the half, 35.7 % of a turn at 63 */
    pwv = clamp(m->shape - (64 << 8) + (p[P_ED_FX] << 8), -(63 << 8), 63 << 8);
    pw = 0x80000000u + (uint32_t)(pwv * 95088);
    if (p[MINI_O3] > 0) {
        w3 = (uint32_t)(p[MINI_O3] - 1) & 3u;
        iv3 = MINI_IV3[((uint32_t)(p[MINI_O3] - 1) >> 2) & 3u];
    }
    inc2 = pitch_inc((uint32_t)clamp(m->pitch16 + d16 + LADDER_IV[((uint32_t)p[P_E1] >> 2) % 6u] * 16, 0, 2047));
    inc2 += (uint32_t)((int32_t)(inc2 >> 12) * (rem * 2367 / 16000));
    inc3 = cents_inc(m->pitch16 + iv3 * 16, -(det >> 1), 0);
    if (m->fine) {
        inc2 += (uint32_t)((int32_t)(inc2 >> 12) * m->fine);
        inc3 += (uint32_t)((int32_t)(inc3 >> 12) * m->fine);
    }
    if (!det && p[P_E1] < 4)
        inc2 = inc1;
    for (i = 0; i < n; i++)
        mix[i] = 0;
    mini_wave(mix, n, w1, ph0, inc1, pw, 32768);
    if (l2)
        mini_wave(mix, n, w2, ph1, inc2, pw, l2);
    if (l3)
        mini_wave(mix, n, w3, ph2, inc3, pw, l3);
    i = 0;
    for (sb = 0; sb < nsb; sb++) {
        int32_t c = c0 + (c1 - c0) * (int32_t)(sb + 1u) / (int32_t)nsb, ci = c >> 8;
        uint32_t end = n * (sb + 1u) / nsb, g = MINI_G[ci], g2, a1;
        int32_t kq = k0 + (k - k0) * (int32_t)(sb + 1u) / (int32_t)nsb;
        if (ci < 127)
            g += ((MINI_G[ci + 1] - g) * (uint32_t)(c & 255)) >> 8;
        g2 = (g * g) >> 16;
        a1 = 0xFFFFFFFFu / (65536u + (((uint32_t)kq * ((g2 * g2) >> 16)) >> 13));
        if (a1 > 65535u)
            a1 = 65535u;
        for (; i < end; i++) {
            int32_t s = softclip((mix[i] * drv) >> 12), x, vv;               /* the mixer, driven */
            x = s4 + mulq16(s3 + mulq16(s2 + mulq16(s1, g), g), g);
            x -= mulq16(x, g);                                               /* S */
            x = softclip(mulq16(s * 8 - (mulq16(x, (uint32_t)kq) >> 1), a1) >> 3) * 128;
            vv = mulq16(x - s1, g);
            x = vv + s1;
            s1 = x + vv;
            vv = mulq16(x - s2, g);
            x = vv + s2;
            s2 = x + vv;
            vv = mulq16(x - s3, g);
            x = vv + s3;
            s3 = x + vv;
            vv = mulq16(x - s4, g);
            x = vv + s4;
            s4 = x + vv;
            out[i] += mulq15(mulq15(x >> 7, amp0 + ((ax + ((ax >> 31) & (CTL - 1))) >> CTL_LOG2)), VOICE_FS) << 1;
            ax += da;
        }
    }
    v->ph[0] = ph0 + inc1 * n;
    v->ph[1] = ph1 + inc2 * n;
    v->ph[2] = ph2 + inc3 * n;
    v->s[0] = s1;
    v->s[1] = s2;
    v->s[2] = s3;
    v->s[3] = s4;
    v->s[4] = k;
    v->s[7] = c1 + 1;
}

static void ladder_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    if (p[MINI_LAW]) {
        mini_render(t, v, out, n, m);
        return;
    }
    if (v->s[6] & MINI_FE_NEW) {                                             /* (a voice of a marked sound: its states) */
        v->s[0] >>= 7, v->s[1] >>= 7, v->s[2] >>= 7, v->s[3] >>= 7;
        v->s[4] = v->s[3];
        v->s[6] &= ~MINI_FE_NEW;
    }
    uint32_t w1 = (uint32_t)p[P_E0] & 3u, w2 = (uint32_t)p[P_E1] & 3u, w3 = w2, i;
    int32_t det = p[P_E2], l2 = p[P_E3] * 258, l3 = p[P_E4] * 258;            /* levels Q15 */
    int32_t cut = yei_cut_glide(&v->s[5], p[P_E5]) + m->cutoff + mini_track(t, v) + mini_contour(t, v, m);
    int32_t k = p[P_E6] * 15900 / 127;                                        /* EMPH: 0 .. 3.88, Q12 */
    int32_t drv = 4096 + p[P_E7] * 160;                                       /* DRV: 1x .. ~6x, Q12 */
    int32_t comp = 4096 + (k >> 2);                                           /* a quarter of the low end back */
    int32_t d16 = det * 16 / 100, rem = det * 16 - d16 * 100, g, gk, ci;
    uint32_t inc1 = m->inc, inc2, inc3;
    uint32_t pw = 0x80000000u + (uint32_t)((ladder_shape(t, m) - (64 << 8)) << 15);
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];                 /* state in locals: out[] may alias v->s[] */
    int32_t s1 = v->s[0], s2 = v->s[1], s3 = v->s[2], s4 = v->s[3], y4 = v->s[4], iv3 = -12;
    if (p[MINI_O3] > 0) {                                                     /* (oscillator 3's own wave, interval: 0.6.4) */
        w3 = (uint32_t)(p[MINI_O3] - 1) & 3u;
        iv3 = MINI_IV3[((uint32_t)(p[MINI_O3] - 1) >> 2) & 3u];
    }
    inc2 = pitch_inc((uint32_t)clamp(m->pitch16 + d16 + LADDER_IV[((uint32_t)p[P_E1] >> 2) % 6u] * 16, 0, 2047));
    inc2 += (uint32_t)((int32_t)(inc2 >> 12) * (rem * 2367 / 16000));
    inc3 = pitch_inc((uint32_t)clamp(m->pitch16 + iv3 * 16 - (d16 >> 1), 0, 2047));
    if (m->fine) {
        inc2 += (uint32_t)((int32_t)(inc2 >> 12) * m->fine);
        inc3 += (uint32_t)((int32_t)(inc3 >> 12) * m->fine);
    }
    if (!det && p[P_E1] < 4)
        inc2 = inc1;
    cut = clamp(cut, 0, 127 << 8);
    ci = cut >> 8;
    g = SVF_G[ci];
    if (ci < 127)
        g += ((SVF_G[ci + 1] - g) * (cut & 255)) >> 8;
    gk = (int32_t)(((uint32_t)g << 16) / (uint32_t)(4096 + g));               /* g / (1 + g), Q16 */
    for (i = 0; i < n; i++) {
        int32_t s = ladder_osc(w1, ph0, inc1, pw) >> 1, x, vv;
        if (l2)
            s += mulq15(ladder_osc(w2, ph1, inc2, pw), l2) >> 1;
        if (l3)
            s += mulq15(ladder_osc(w3, ph2, inc3, pw), l3) >> 1;
        ph0 += inc1;
        ph1 += inc2;
        ph2 += inc3;
        s = softclip((s * drv) >> 12);                                       /* the mixer, driven */
        x = softclip(((s * comp) >> 12) - ((k * y4) >> 12));                 /* the input stage: EMPH fed back */
        vv = mulq16(x - s1, (uint32_t)gk);                                    /* four one-pole stages (TPT) */
        x = vv + s1;
        s1 = x + vv;
        vv = mulq16(x - s2, (uint32_t)gk);
        x = vv + s2;
        s2 = x + vv;
        vv = mulq16(x - s3, (uint32_t)gk);
        x = vv + s3;
        s3 = x + vv;
        vv = mulq16(x - s4, (uint32_t)gk);
        y4 = vv + s4;
        s4 = y4 + vv;
        out[i] += mulq15(mulq15(y4, amp_at(m, i)), VOICE_FS) << 1;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->ph[2] = ph2;
    v->s[0] = s1;
    v->s[1] = s2;
    v->s[2] = s3;
    v->s[3] = s4;
    v->s[4] = y4;
}

static const preset_t LADDER_PRESETS[] = {
    /* name, {WAVE, WAV2, DTN, OSC2, OSC3, CUT, EMPH, DRV}, {A D S R}, CONTOUR, mono; the rest: LADDER_X. The basses and
     * leads are mono (LEGATO), the brass, pads, stabs, the bell and INIT POLY, as in LIVEnPERF (Yei 0.1 to 0.6.1 had all
     * of them mono; Jaime, 0.6.2: back). 0.6.4: tuned again for the filter's own contour and the original's levels: the
     * basses close while the note holds, the brass opens after the volume */
    {"Mini Bass", {0, 0, 6, 100, 100, 61, 32, 28}, {0, 80, 104, 24}, 22, 1, FX(0, 0, 0, 4)},                /* M11 */
    {"Mini Lead", {0, 2, 8, 110, 0, 84, 54, 34}, {2, 70, 110, 30}, 11, 1, FX(0, 0, 26, 20)},
    {"Fat Brass", {0, 0, 12, 127, 60, 59, 24, 14}, {14, 80, 100, 34}, 18, 0, FX(0, 20, 14, 26)},
    {"Init", {0, 0, 8, 100, 0, 70, 30, 8}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    {"Pedal Bass", {0, 2, 0, 100, 80, 53, 16, 16}, {0, 90, 100, 30}, 11, 1, FX(0, 0, 0, 4)},
    {"Rubber Bass", {2, 2, 4, 90, 0, 54, 40, 16}, {0, 72, 90, 20}, 27, 1, FX(0, 0, 0, 4)},
    {"Bounce Bass", {2, 0, 5, 100, 70, 57, 42, 26}, {0, 70, 84, 16}, 28, 1, FX(0, 0, 0, 4)},
    {"Prog Lead", {0, 0, 10, 120, 90, 85, 48, 30}, {4, 80, 110, 40}, 10, 1, FX(0, 0, 30, 24)},
    {"Tri Lead", {1, 1, 3, 100, 0, 75, 34, 4}, {6, 80, 110, 40}, 4, 1, FX(0, 0, 26, 24)},                 /* M21 */
    {"Soft Lead", {1, 2, 6, 80, 0, 60, 18, 4}, {10, 80, 110, 50}, 8, 1, FX(0, 10, 30, 30)},
    {"Sweep Pad", {0, 0, 14, 127, 0, 56, 56, 10}, {80, 100, 110, 90}, 18, 0, FX(0, 20, 20, 56)},
    {"Fat Stab", {0, 0, 12, 127, 80, 55, 28, 18}, {0, 84, 40, 24}, 31, 0, FX(0, 10, 14, 24)},
    /* (Yei Edition: J-MINI's group M, banks 2 and 3; WAV2 = osc 2's wave + 4 x its interval, LADDER_IV) */
    {"Funk Bass", {3, 2, 4, 100, 0, 55, 52, 24}, {0, 66, 74, 16}, 34, 1, FX(0, 0, 0, 4)},
    {"Sub Bass", {1, 13, 0, 90, 100, 51, 6, 6}, {0, 80, 110, 20}, 6, 1, FX(0, 0, 0, 2)},
    {"Acid Ladder", {0, 0, 0, 100, 0, 51, 100, 30}, {0, 70, 80, 14}, 32, 1, FX(0, 0, 20, 6)},
    {"Lucky Lead", {2, 0, 10, 110, 0, 86, 36, 24}, {2, 80, 120, 40}, 6, 1, FX(0, 0, 30, 30)},
    {"Fifth Lead", {0, 4, 0, 100, 0, 91, 44, 24}, {2, 80, 110, 30}, 7, 1, FX(0, 0, 26, 22)},                /* M31 */
    {"Octave Lead", {0, 8, 6, 90, 0, 95, 34, 20}, {2, 80, 110, 34}, 6, 1, FX(0, 0, 26, 22)},
    {"Whistle Ld", {1, 1, 0, 0, 0, 44, 118, 0}, {6, 80, 120, 40}, 5, 1, FX(0, 0, 30, 34)},
    {"Soft Brass", {0, 0, 8, 110, 0, 56, 18, 8}, {36, 90, 90, 40}, 14, 0, FX(0, 20, 12, 30)},
    {"Brass Stab", {0, 0, 10, 127, 60, 62, 26, 16}, {2, 84, 70, 26}, 21, 0, FX(0, 10, 12, 22)},
    {"Hollow Pad", {1, 9, 8, 100, 0, 61, 28, 4}, {70, 100, 110, 90}, 6, 0, FX(0, 40, 20, 60)},
    {"Tine Bell", {2, 18, 0, 90, 0, 83, 18, 0}, {0, 80, 0, 72}, 14, 0, FX(0, 20, 24, 44)},
    {"Zap Bass", {2, 2, 0, 100, 0, 47, 72, 24}, {0, 50, 20, 10}, 38, 1, FX(0, 0, 0, 4)},
};
#define LADDER_LV(trim) (104 + (trim))   /* LEVEL's default + the trim, 1/2 dB (written by tools/yei_levels.py) */
#define O3(wave, iv) (1 + (wave) + 4 * (iv))   /* oscillator 3: SAW TRI SQR PLS; its interval, MINI_IV3 */
/* (Yei Edition) the rest of each preset, set after the load by engines.c yei_preset_x -> ladder_preset_x (every other
 * sound value is at its default). GLIDE: voice.c gl_rate, 24 30 ms an octave, 42 67, 47 84, 52 105, 60 152 */
typedef struct {
    uint8_t fa, fd, fs;                /* the filter's contour */
    uint8_t trk, o3;                   /* MINI_TRK, MINI_O3 */
    int8_t pw;                         /* PW: 38 28.6 %, 63 14.3 % */
    uint8_t level;
    int8_t trans;                      /* RANGE: -24 32', -12 16', 0 8' */
    uint8_t glide;
    int8_t ldpit, ldflt;               /* the LFO to the pitch, the filter */
    uint8_t lrate;
    int8_t edpit;                      /* the volume's envelope to the pitch */
} ladder_x_t;
static const ladder_x_t LADDER_X[NELEM(LADDER_PRESETS)] = {
    {0, 78, 30, 2, O3(0, 0), 38, LADDER_LV(-21), -24, 24, 0, 0, 60, 0},    /* Mini Bass */
    {0, 84, 60, 3, O3(0, 0), 38, LADDER_LV(-21), 0, 47, 0, 0, 60, 0},    /* Mini Lead */
    {56, 90, 80, 2, O3(0, 0), 38, LADDER_LV(-21), 0, 0, 0, 0, 60, 0},    /* Fat Brass */
    {0, 84, 40, 2, O3(0, 0), 38, LADDER_LV(-21), 0, 0, 0, 0, 60, 0},    /* Init */
    {0, 90, 30, 2, O3(0, 0), 38, LADDER_LV(-23), -24, 16, 0, 0, 60, 0},    /* Pedal Bass */
    {0, 74, 20, 2, O3(2, 0), 38, LADDER_LV(-21), -24, 32, 0, 0, 60, 0},    /* Rubber Bass */
    {0, 68, 20, 2, O3(0, 0), 38, LADDER_LV(-21), -24, 0, 0, 0, 60, 0},    /* Bounce Bass */
    {0, 88, 60, 3, O3(0, 1), 38, LADDER_LV(-21), 0, 52, 0, 0, 60, 0},    /* Prog Lead */
    {0, 84, 60, 3, O3(1, 0), 38, LADDER_LV(-21), 0, 42, 0, 0, 60, 0},    /* Tri Lead */
    {30, 90, 60, 3, O3(1, 0), 38, LADDER_LV(-21), 0, 36, 0, 0, 60, 0},    /* Soft Lead */
    {108, 114, 30, 2, O3(0, 0), 38, LADDER_LV(-21), 0, 0, 0, 0, 60, 0},    /* Sweep Pad */
    {0, 80, 20, 2, O3(0, 0), 38, LADDER_LV(-20), 0, 0, 0, 0, 60, 0},    /* Fat Stab */
    {0, 72, 15, 2, O3(2, 0), 38, LADDER_LV(-20), -24, 0, 0, 0, 60, 0},    /* Funk Bass */
    {0, 70, 20, 2, O3(1, 0), 38, LADDER_LV(-21), -12, 0, 0, 0, 60, 0},    /* Sub Bass */
    {0, 68, 10, 2, O3(0, 0), 38, LADDER_LV(-17), -12, 40, 0, 0, 60, 0},    /* Acid Ladder */
    {0, 84, 60, 3, O3(2, 0), 38, LADDER_LV(-24), 0, 60, 1, 0, 88, 0},    /* Lucky Lead */
    {0, 84, 50, 3, O3(0, 0), 38, LADDER_LV(-21), 0, 42, 0, 0, 60, 0},    /* Fifth Lead */
    {0, 84, 50, 3, O3(0, 0), 38, LADDER_LV(-21), 0, 42, 0, 0, 60, 0},    /* Octave Lead */
    {0, 66, 0, 4, O3(1, 0), 38, LADDER_LV(-20), 0, 49, 1, 0, 90, 0},    /* Whistle Ld */
    {72, 96, 70, 2, O3(0, 0), 38, LADDER_LV(-21), 0, 0, 0, 0, 60, 0},    /* Soft Brass */
    {38, 82, 20, 2, O3(0, 0), 38, LADDER_LV(-21), 0, 0, 0, 0, 60, 0},    /* Brass Stab */
    {98, 110, 40, 2, O3(1, 0), 38, LADDER_LV(-21), 0, 0, 0, 6, 50, 0},    /* Hollow Pad */
    {0, 84, 0, 3, O3(2, 0), 38, LADDER_LV(-19), 0, 0, 0, 0, 60, 0},    /* Tine Bell */
    {0, 62, 0, 2, O3(2, 0), 38, LADDER_LV(2), -12, 0, 0, 0, 60, 40},    /* Zap Bass */
};
#undef LADDER_LV
#undef O3
static void ladder_preset_x(int16_t *p, uint32_t pi)
{
    const ladder_x_t *x = &LADDER_X[pi];
    p[MINI_LAW] = 1;
    p[MINI_FATK] = x->fa;
    p[MINI_FDEC] = x->fd;
    p[MINI_FSUS] = x->fs;
    p[MINI_TRK] = x->trk;
    p[MINI_O3] = x->o3;
    p[P_ED_FX] = x->pw;
    p[P_LEVEL] = x->level;
    p[P_TRANS] = x->trans;
    p[P_GLIDE] = x->glide;
    p[P_LD_PIT] = x->ldpit;
    p[P_LD_FLT] = x->ldflt;
    p[P_LRATE] = x->lrate;
    p[P_ED_PIT] = x->edpit;
}

/* (ladder_spread: engines.c yei_uni_spread, Yei Edition: voice.c has moved ph[0] already) */

static const engine_t ENG_LADDER = {
    .name = "LADDER",
    .page_title = {"OSC", "MIX+FLT"},
    .edit = {
        {"WAVE", F_ENUM, 0, 3, 0, N_LADDER_WAVE, 0},
        {"WAV2", F_ENUM, 0, 23, 0, N_LADDER_WAV2, 0},
        {"DTN", F_INT, 0, 127, 8, 0, "ct"},
        {"OSC2", F_PCT, 0, 127, 100, 0, 0},
        {"OSC3", F_PCT, 0, 127, 0, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"EMPH", F_PCT, 0, 127, 30, 0, 0},
        {"DRV", F_PCT, 0, 127, 20, 0, 0},
    },
    .presets = LADDER_PRESETS,
    .npresets = NELEM(LADDER_PRESETS),
    .knob = {P_E5, P_E6, P_ATK, P_REL},
    .note_on = ladder_note_on,
    .render = ladder_render,       /* (keep 0: ladder_note_on keeps the states of a sounding voice itself) */
};

/* (1.1) the ladder for the other classic engines (POLYMOD, DCO, ACID): a stage's coefficient for a cutoff
 * (0..127 << 8: g / (1 + g), Q16, from SVF_G's tan) and one TPT one-pole stage of it */
static inline int32_t lad_gk(int32_t cut)
{
    int32_t ci, g;
    cut = clamp(cut, 0, 127 << 8);
    ci = cut >> 8;
    g = SVF_G[ci];
    if (ci < 127)
        g += ((SVF_G[ci + 1] - g) * (cut & 255)) >> 8;
    return (int32_t)(((uint32_t)g << 16) / (uint32_t)(4096 + g));
}
static inline int32_t lad_tpt(int32_t x, int32_t *s, int32_t gk)
{
    int32_t v = mulq16(x - *s, (uint32_t)gk), y = v + *s;
    *s = y + v;
    return y;
}
/* the four stages with the output fed back by k (Q12) through a saturating input stage; st[0..3] the stages,
 * st[4] the last output */
static inline int32_t lad4(int32_t x, int32_t *st, int32_t gk, int32_t k)
{
    int32_t y = softclip(x - ((k * st[4]) >> 12));
    y = lad_tpt(y, &st[0], gk);
    y = lad_tpt(y, &st[1], gk);
    y = lad_tpt(y, &st[2], gk);
    y = lad_tpt(y, &st[3], gk);
    st[4] = y;
    return y;
}
