/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-MINI: the classic American monophonic synthesizer's sound, by its service manual. Shared by LIVEnPERF and the J Edition
 * (README.md). Origin: LIVEnPERF 1.1's LADDER, then the J Edition's eng_ladder.c 0.6.5 (mini_render), this file's.
 * Three band-limited oscillators, a mixer that saturates (DRV) and a 4-pole (24 dB) transistor ladder low-pass: four
 * one-pole stages solved with no delay in the feedback, so the resonance is on CUT at every CUT and EMPH and sings from
 * the same EMPH (121) everywhere; the low end EMPH takes is not given back. The square and the pulse as high as the saw.
 * The values, which the host names (each an index of t->p) before the include:
 *   MINI_WAV1  oscillator 1: 0 saw, 1 triangle, 2 square, 3 pulse
 *   MINI_WAV2  oscillator 2: its wave + 4 x its interval (LADDER_IV: 0 +7 +12 -12 +19 +24), 0..23
 *   MINI_DTN   oscillator 2 above 1, cents, 0..127 (3 below its own pitch by half of it)
 *   MINI_OSC2 MINI_OSC3   their levels, 0..127
 *   MINI_CUT   the cutoff, 0..127 (30 Hz .. 16 kHz); MINI_EMPH the resonance; MINI_DRV the mixer's drive, 0..127
 *   MINI_O3    oscillator 3: 1 + its wave + 4 x its interval (MINI_IV3: -12 0 +7 +12), 1..16
 *   MINI_PW    the pulse's width, 0 the square .. 63 14.3 % (38: 28.6 %); -63..-1 the same the other way
 *   MINI_TRK   the filter's keyboard tracking: 1 none, 2 1/3, 3 2/3, 4 full (the whistle plays in tune)
 *   MINI_FATK MINI_FDEC MINI_FSUS   the filter's own contour; let go, it falls with FDEC (the original's DECAY switch on)
 * (a host that keeps O3 or TRK from 0 defines MINI_O3_V(p), MINI_TRK_V(p): their value as above)
 * P_ED_FLT, the host's own, is the CONTOUR's amount: +-63 is 8.3 octaves.
 *   MINI_ACCENT(t, v, e)   (optional) what the host's voice.c adds to the cutoff (q8) for a hard key, for an envelope e (Q15)
 *   MINI_WAS(t, id)   (optional) the value's in the last block: OSC2 and OSC3 go from it to this block's in 4 steps
 *   MINI_LAW   (JE_OLD_LAW only) 0: the law of before 0.6.4, ladder_render; its O3, TRK 0 are "as before", FATK FDEC FSUS
 *              0 0 127 the volume's ADSR
 *   MINI_V2(p)  (optional) true for a sound with the panel of the original, value by value (0.7, JJ). Then, and only then:
 *     MINI_S1 MINI_S2 MINI_S3  an oscillator's WAVEFORM + 7 x its RANGE. WAVEFORM: 0 triangle, 1 the triangle and the saw
 *              together (oscillator 3: the saw downwards), 2 saw, 3 square, 4 the wide pulse (28.6 %), 5 the narrow one
 *              (14.3 %), 6 the pulse PW and the track's SHP move (what a sound of before had). RANGE: 0 LO, 1 32', 2 16',
 *              3 8', 4 4', 5 2' (MINI_ROFF). They take the place of WAV1, WAV2 and O3, which are not read
 *     MINI_F2 MINI_F3  oscillator 2's and 3's FREQUENCY, 1/8 semitone from 64 (+-7 semitones at 8 and 120)
 *     MINI_L1  oscillator 1's VOLUME, 0..127 (127: as high as it ever was)
 *     MINI_NL  the NOISE's VOLUME, 0..127
 *     MINI_SW  the mixer's switches and the modulation's: bit 0 OSC 1, 1 OSC 2, 2 OSC 3, 3 NOISE on; 4 the noise PINK (off:
 *              WHITE); 5 OSCILLATOR MODULATION, 6 FILTER MODULATION (the host's: it adds them to the pitch and to m->cutoff)
 *     MINI_SW2 bit 0 OSC. 3 CONTROL: it follows the keyboard (off: it stays at middle C's pitch, a modulator)
 *   MINI_CAL(p)  (optional; one of the MINI_V2 sounds) true for a sound with the values the service manual's adjustment
 *     section and parts give (the ones of before keep theirs):
 *     - EMPH sings from 7.75 of 10 (5-12: between 7.5 and 8.0), not from 9.5; the rest of the turn goes on up (E: a line)
 *     - the triangle and the saw together: 82.5 % and 17.5 % (10K and 47K), not halves
 *     - the noise 6 dB under a triangle (5-8: 1 dB; 5-27: -5 dB)
 *     - a mixer's volume: a 25K line loaded by 33K, 0.42 at 5
 *     - the filter's contour falls with up to 10 s of time constant (10 uF, 1 M; 2.3 s before)
 *     - the keyboard adds to the cutoff from its lowest key, an F (MIDI 29: 0 V), not around the middle C
 *     - no more cutoff for a hard key
 *   MINI_DECAY(p)  (optional) the DECAY switch by the wheels; off, the filter's contour empties as the key goes up
 * State: v->s[0..3] the stages, Q22 (Q15 in the old law); s[4] the last EMPH; s[5] CUT's glide; s[6] the contour, Q24, and
 * its flags; s[7] the last cutoff + 1, 0: none yet. */
#ifndef MINI_ACCENT              /* the J Edition's: a line from velocity 100 to 127, up to 24 steps */
#define MINI_ACCENT(t, v, e) ((v)->vel > 100u ? ((e) * (((int32_t)(v)->vel - 100) * 8) / 9) >> 7 : 0)
#endif
#ifndef MINI_WAS
#define MINI_WAS(t, id) ((t)->p[id])
#endif
#ifndef MINI_O3_V
#define MINI_O3_V(p) ((p)[MINI_O3])
#endif
#ifndef MINI_TRK_V
#define MINI_TRK_V(p) ((p)[MINI_TRK])
#endif
#if JE_OLD_LAW
#define MINI_NEW(p) ((p)[MINI_LAW])
#else
#define MINI_NEW(p) 1
#endif
#ifndef MINI_DECAY               /* the DECAY switch by the wheels: off, what a key let go leaves is gone in 2 ms */
#define MINI_DECAY(p) 1
#endif
static const int8_t MINI_IV3[4] = {-12, 0, 7, 12};
#ifdef MINI_V2
static const int16_t MINI_ROFF[6] = {-960, -384, -192, 0, 192, 384};   /* RANGE, 1/16 semitone from 8' (LO: 5 octaves under) */
#define MINI_WV(s) ((uint32_t)(s) % 7u)
#define MINI_RG(s) (MINI_ROFF[((uint32_t)(s) / 7u) % 6u])
#define MINI_PW_WIDE (38 << 8)
#define MINI_PW_NARROW (63 << 8)
#ifndef MINI_CAL
#define MINI_CAL(p) 0
#endif
/* a volume's 0..127 to Q15: the mixer's line, its slider loaded: a / (1 + 0.747 a (1 - a)) */
static inline int32_t mini_vol(const int16_t *p, int32_t x)
{
    if (!MINI_CAL(p))
        return x * 258;
    return (x * 258 * 512) / (512 + (x * (127 - x) * 97 >> 12));
}
#define MINI_PINK_G 284           /* the pink noise's three filters back to the white's level, / 256 */
#endif
static const char *const N_LADDER_WAVE[] = {"SAW", "TRI", "SQR", "PLS"};
static const char *const N_LADDER_WAV2[] = {"SAW", "TRI", "SQR", "PLS", "SAW+7", "TRI+7", "SQR+7", "PLS+7",
                                            "SAW+12", "TRI+12", "SQR+12", "PLS+12", "SAW-12", "TRI-12", "SQR-12", "PLS-12",
                                            "SAW+19", "TRI+19", "SQR+19", "PLS+19", "SAW+24", "TRI+24", "SQR+24", "PLS+24"};
static const int8_t LADDER_IV[6] = {0, 7, 12, -12, 19, 24};   /* oscillator 2's interval, semitones (WAV2 >> 2) */

/* For the other shared engines too (J-PRO's and J-C80's laws of before, J-MINI's own): the first file that needs them brings
 * them; a host with another ladder of these names (LIVEnPERF's eng_lad4.c) does not ask for these */
#if (JE_OLD_LAW || defined(JE_WANT_LADDER)) && !defined(JE_LADDER)
#define JE_LADDER
/* the pulse's shape: the track's SHP, moved by PW when it is set (then kept inside the range) */
static inline int32_t ladder_shape(const track_t *t, const vmod_t *m)
{
    return t->p[MINI_PW] ? clamp(m->shape + (t->p[MINI_PW] << 8), 1 << 8, 127 << 8) : m->shape;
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
#endif

#ifndef JE_MINI_G                 /* (J-PRO's filter reads it too) */
#define JE_MINI_G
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
#endif
/* v->s[6]: the filter's contour, Q24 (up to 1 << 24), in its attack, and the filter's states are mini_render's */
#define MINI_FE_VAL ((1 << 25) - 1)
#define MINI_FE_ATK (1 << 25)
#define MINI_FE_NEW (1 << 26)

static void mini_note_on(track_t *t, voice_t *v)
{
    if (!v->env && !v->env_out)
        v->ph[0] = 0;                                 /* a fresh note: from phase 0 */
    v->ph[1] = v->ph[0] + 0x15555555u;
    v->ph[2] = v->ph[0] + 0x2AAAAAAAu;
    /* the four stages, the fed back output: from 0 on a fresh note only (zeroed under a sounding voice, a MONO
     * retrigger or a steal in place, they clicked; voice.c keeps the phases there) */
    if (!v->env && !v->env_out) {
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = 0;
        v->s[5] = t->p[MINI_CUT] << 8;                /* (je_cut_glide: from the knob) */
        v->s[6] = MINI_NEW(t->p) ? MINI_FE_NEW : 0;
        v->s[7] = 0;
        if (MINI_NEW(t->p)) {
            /* the oscillators run free: each note finds them elsewhere (from the note's number), 2 and 3 up to a fifth of
             * a turn from 1, never opposite (the same key would be 6 dB softer now and then) */
            uint32_t r = v->age * 2654435769u;
            v->ph[0] = r;
            v->ph[1] = r + ((r << 9) >> 2) - (3u << 28);
            v->ph[2] = r + ((r << 17) >> 2) - (3u << 28);
            /* (QA Y64-02) from the same point of their fundamentals: a triangle's is a quarter turn ahead of the saw's
             * and the square's, a pulse's by half of what PW moves its width: a triangle under a square came out near opposite */
            {
                const uint32_t W0[4] = {0, 0xC0000000u, 0, 0u - (uint32_t)((t->p[MINI_PW] << 8) * 47544)};
                uint32_t w2 = (uint32_t)t->p[MINI_WAV2] & 3u;
                v->ph[0] += W0[(uint32_t)t->p[MINI_WAV1] & 3u];
                v->ph[1] += W0[w2];
                v->ph[2] += W0[MINI_O3_V(t->p) > 0 ? (uint32_t)(MINI_O3_V(t->p) - 1) & 3u : w2];
#ifdef MINI_V2
                if (MINI_V2(t->p)) {                  /* (the same, by the original's waves: the three back, then theirs) */
                    const uint32_t V0[7] = {0xC0000000u, 0, 0, 0, 0u - (uint32_t)(MINI_PW_WIDE * 47544),
                                            0u - (uint32_t)(MINI_PW_NARROW * 47544), W0[3]};
                    v->ph[0] += V0[MINI_WV(t->p[MINI_S1])] - W0[(uint32_t)t->p[MINI_WAV1] & 3u];
                    v->ph[1] += V0[MINI_WV(t->p[MINI_S2])] - W0[w2];
                    v->ph[2] += V0[MINI_WV(t->p[MINI_S3])] - W0[MINI_O3_V(t->p) > 0 ? (uint32_t)(MINI_O3_V(t->p) - 1) & 3u : w2];
                }
#endif
            }
        }
    }
    v->s[6] |= MINI_FE_ATK;                           /* the filter's contour: its attack, from where it is */
}

/* a step of its fall: MINI_CAL's is 4.42 times as slow, 10 s at the end of the turn */
static inline int32_t mini_fall(const int16_t *p, int32_t d)
{
#ifdef MINI_V2
    if (MINI_CAL(p))
        return d / 128 * 29 + d % 128 * 29 / 128;
#endif
    (void)p;
    return d;
}

/* the filter's contour, a block on: what it adds to the cutoff (q8). The old law's while nobody touched it:
 * the volume's, as voice.c has added it already */
static int32_t mini_contour(track_t *t, voice_t *v, const vmod_t *m)
{
    const int16_t *p = t->p;
    int32_t fe = v->s[6], fv = fe & MINI_FE_VAL, fq, was;
#if JE_OLD_LAW
    if (!p[MINI_LAW] && !p[MINI_FATK] && !p[MINI_FDEC] && p[MINI_FSUS] == 127) {
        v->s[6] = (m->envq15 << 9) | (fe & MINI_FE_NEW);   /* (a knob on it later goes on from here) */
        return 0;
    }
#endif
    if (!v->gate) {
        fe &= ~MINI_FE_ATK;
        fv -= MINI_DECAY(p) ? mini_fall(p, mulq16(fv, ENV_EXP[p[MINI_FDEC] & 127])) : fv - (fv >> 2);
    } else if (fe & MINI_FE_ATK) {
        fv += (int32_t)ENV_LIN[p[MINI_FATK] & 127];
        if (fv >= 1 << 24) {
            fv = 1 << 24;
            fe &= ~MINI_FE_ATK;
        }
    } else {
        fv += mini_fall(p, mulq16(clamp(p[MINI_FSUS], 0, 127) * 132104 - fv, ENV_EXP[p[MINI_FDEC] & 127]));   /* (127: 1.0) */
    }
    fv = clamp(fv, 0, 1 << 24);
    v->s[6] = fv | (fe & ~MINI_FE_VAL);
    fq = fv >> 9;                                     /* Q15 */
    fq = fq > 32767 ? 32767 : fq;
    was = ((m->envq15 * p[P_ED_FLT]) >> 7) + MINI_ACCENT(t, v, m->envq15);   /* voice.c's: the volume's, the accent by it */
    fv = MINI_NEW(p) ? (fq * p[P_ED_FLT] * 59) >> 12 : (fq * p[P_ED_FLT]) >> 7;   /* 63: 116 steps, 8.3 octaves */
#ifdef MINI_V2
    if (MINI_CAL(p))
        return fv - was;                              /* (how hard the key is played: not on the original) */
#endif
    return fv + MINI_ACCENT(t, v, fq) - was;
}
/* the keyboard's part of the cutoff (q8): MINI_TRK's thirds of an octave an octave (18.69 a 1/16 semitone). It follows
 * the pitch heard, RANGE's octaves too: a whistle goes with the oscillators */
static inline int32_t mini_track(const track_t *t, const voice_t *v)
{
    int32_t k = MINI_TRK_V(t->p), d = je_key16(t, v) - 60 * 16;
#ifdef MINI_V2
    if (MINI_CAL(t->p))
        d += 31 * 16;
#endif
    return k || !JE_OLD_LAW ? (d * (clamp(k - 1, 0, 3) * 6381)) >> 10 : (64 * d) >> 4;
}

/* osc_saw for inc < half a turn: one test a sample instead of two away from the wrap (the same to the last bit) */
static inline int32_t mini_saw(uint32_t ph, uint32_t inc)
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
            *b++ += mulq15((mini_saw(ph, inc) - mini_saw(ph + pw, inc)) >> 1, lv);
    } else if (w) {
        for (; b < e; ph += inc)
            *b++ += mulq15(osc_tri(ph) >> 1, lv);
    } else {
        for (; b < e; ph += inc)
            *b++ += mulq15(mini_saw(ph, inc) >> 1, lv);
    }
}
/* oscillator 2 or 3 at its level: from l0 (the last block's) to l1 in 4 steps when it moved */
static void mini_part(int32_t *b, uint32_t n, uint32_t w, uint32_t ph, uint32_t inc, uint32_t pw, int32_t l0, int32_t l1)
{
    uint32_t q = l0 != l1 && !(n & 3u) ? 4u : 1u, k;
    for (k = 1u, n /= q; k <= q; k++, b += n, ph += inc * n) {
        int32_t lv = l0 + (l1 - l0) * (int32_t)k / (int32_t)q;
        if (lv)
            mini_wave(b, n, w, ph, inc, pw, lv);
    }
}
#ifdef MINI_V2
/* one of the original's six waves (MINI_S1 ..) at its level, l0 -> l1; three: oscillator 3, whose second wave is the saw
 * downwards; pw: the pulse PW moves, wave 6's */
static void mini_part2(int32_t *b, uint32_t n, uint32_t w, uint32_t ph, uint32_t inc, uint32_t pw, int32_t l0, int32_t l1, int three, int cal)
{
    switch (w) {
    case 0: mini_part(b, n, 1u, ph, inc, pw, l0, l1); break;
    case 1:
        if (three) {
            mini_part(b, n, 0u, ph, inc, pw, -l0, -l1);
        } else if (cal) {
            mini_part(b, n, 1u, ph + 0xC0000000u, inc, pw, l0 * 211 >> 8, l1 * 211 >> 8);
            mini_part(b, n, 0u, ph, inc, pw, l0 * 45 >> 8, l1 * 45 >> 8);
        } else {
            mini_part(b, n, 1u, ph + 0xC0000000u, inc, pw, l0 >> 1, l1 >> 1);   /* (the two fundamentals together) */
            mini_part(b, n, 0u, ph, inc, pw, l0 >> 1, l1 >> 1);
        }
        break;
    case 2: mini_part(b, n, 0u, ph, inc, pw, l0, l1); break;
    case 3: mini_part(b, n, 2u, ph, inc, pw, l0, l1); break;
    case 4: mini_part(b, n, 3u, ph, inc, 0x80000000u + (uint32_t)(MINI_PW_WIDE * 95088), l0, l1); break;
    case 5: mini_part(b, n, 3u, ph, inc, 0x80000000u + (uint32_t)(MINI_PW_NARROW * 95088), l0, l1); break;
    default: mini_part(b, n, 3u, ph, inc, pw, l0, l1); break;
    }
}
/* the mixer's noise onto b, as high as an oscillator at lv 32768: white, or pink (three one-pole filters summed, near -3 dB an
 * octave, 2 to 3.5, from 40 Hz up; as loud as the white). One generator for all the voices */
static void mini_noise(int32_t *b, uint32_t n, int32_t lv, int pink)
{
    static uint32_t r = 22222u;
    static int32_t k0, k1, k2;
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t w;
        r = r * 1664525u + 1013904223u;
        w = ((int32_t)(r >> 16) - 32768) >> 1;
        if (pink) {
            k0 += mulq16(w * 6 - k0, 154u);
            k1 += mulq16(w * 3 - k1, 2425u);
            k2 += mulq16(w - k2, 28180u);
            w = (k0 + k1 + k2) * MINI_PINK_G >> 8;
        }
        b[i] += mulq15(w, lv);
    }
}
#endif
/* a voice's block. The filter: four one-pole stages (TPT), signals Q22, EMPH's feedback solved with no delay
 * (u = (x - k S) / (1 + k G^4), S the output the states alone give), then the input pair's saturation, tanh. The cutoff
 * moves in steps of 8 samples while it moves (a contour of 8 octaves in 10 ms). The block's values, worked out together
 * before the loop: c0 -> c1 the cutoff (q8), k0 -> k EMPH (Q13), drv; mix: the three oscillators (inc1..3, pw,
 * l20 l30 -> l2 l3 the levels, Q15), each in a loop of its own: a target with more CPU can put a finer one in its place */
static void mini_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t w1 = (uint32_t)p[MINI_WAV1] & 3u, w2 = (uint32_t)p[MINI_WAV2] & 3u, w3 = w2, i = 0, sb, nsb;
    int32_t det = p[MINI_DTN], l2 = p[MINI_OSC2] * 258, l3 = p[MINI_OSC3] * 258, iv3 = -12;
    int32_t l20 = MINI_WAS(t, MINI_OSC2) * 258, l30 = MINI_WAS(t, MINI_OSC3) * 258;
    int32_t drv = 4096 + p[MINI_DRV] * 160;
    int32_t k = p[MINI_EMPH] * 34406 / 127, k0;                               /* EMPH: 0 .. 4.2, Q13 (it sings from 4) */
    int32_t c1 = je_cut_glide(&v->s[5], p[MINI_CUT]) + m->cutoff + mini_track(t, v), c0;
    int32_t d16 = det * 16 / 100, rem = det * 16 - d16 * 100, pwv;
    int32_t s1, s2, s3, s4, mix[CTL], amp0 = m->amp0, da = m->amp1 - amp0, ax = 0;   /* (ax: dsp.c amp_at's ramp) */
    uint32_t inc1 = m->inc, inc2, inc3, pw, ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
#if JE_OLD_LAW
    if (!(v->s[6] & MINI_FE_NEW)) {                                          /* (a voice of a sound without the mark) */
        for (i = 0; i < 4u; i++)
            v->s[i] = clamp(v->s[i], -131072, 131071) * 128;
        v->s[6] = (m->envq15 << 9) | MINI_FE_NEW;
        v->s[7] = 0;
        i = 0;
    }
#endif
#ifdef MINI_V2
    if (MINI_CAL(p))
        k = p[MINI_EMPH] * 42281 / 127;                                      /* 0 .. 5.16: from 7.75 of 10 */
#endif
    c1 = clamp(c1 + mini_contour(t, v, m), 0, 127 << 8);
    c0 = v->s[7] ? v->s[7] - 1 : c1;
    k0 = v->s[7] ? v->s[4] : k;
    nsb = (c1 - c0 > 48 || c0 - c1 > 48 || k != k0) && !(n & 3u) ? 4u : 1u;
    /* PW: the pulse's width moved from the half, 35.7 % of a turn at 63 */
    pwv = clamp(m->shape - (64 << 8) + (p[MINI_PW] << 8), -(63 << 8), 63 << 8);
    pw = 0x80000000u + (uint32_t)(pwv * 95088);
    if (MINI_O3_V(p) > 0) {
        w3 = (uint32_t)(MINI_O3_V(p) - 1) & 3u;
        iv3 = MINI_IV3[((uint32_t)(MINI_O3_V(p) - 1) >> 2) & 3u];
    }
    inc2 = pitch_inc((uint32_t)clamp(m->pitch16 + d16 + LADDER_IV[((uint32_t)p[MINI_WAV2] >> 2) % 6u] * 16, 0, 2047));
    inc2 += (uint32_t)((int32_t)(inc2 >> 12) * (rem * 2367 / 16000));
    inc3 = cents_inc(m->pitch16 + iv3 * 16, -(det >> 1), 0);
    if (m->fine) {
        inc2 += (uint32_t)((int32_t)(inc2 >> 12) * m->fine);
        inc3 += (uint32_t)((int32_t)(inc3 >> 12) * m->fine);
    }
    if (!det && p[MINI_WAV2] < 4)
        inc2 = inc1;
    for (i = 0; i < n; i++)
        mix[i] = 0;
#ifdef MINI_V2
    if (MINI_V2(p)) {                                 /* the original's panel: each oscillator its wave, its range, its switch */
        int32_t sw = p[MINI_SW], o1 = MINI_RG(p[MINI_S1]), o2 = MINI_RG(p[MINI_S2]) + (p[MINI_F2] - 64) * 2;
        int32_t o3 = MINI_RG(p[MINI_S3]) + (p[MINI_F3] - 64) * 2, l1 = p[MINI_L1] >= 127 ? 32768 : mini_vol(p, p[MINI_L1]), cal = MINI_CAL(p);
        if (cal)
            l2 = mini_vol(p, p[MINI_OSC2]), l3 = mini_vol(p, p[MINI_OSC3]), l20 = mini_vol(p, MINI_WAS(t, MINI_OSC2)), l30 = mini_vol(p, MINI_WAS(t, MINI_OSC3));
        if (o1) {
            inc1 = pitch_inc((uint32_t)clamp(m->pitch16 + o1, 0, 2047));
            inc1 += (uint32_t)((int32_t)(inc1 >> 12) * m->fine);
        }
        inc2 = pitch_inc((uint32_t)clamp(m->pitch16 + d16 + o2, 0, 2047));
        inc2 += (uint32_t)((int32_t)(inc2 >> 12) * (rem * 2367 / 16000));
        inc3 = cents_inc((p[MINI_SW2] & 1 ? m->pitch16 : 60 * 16) + o3, -(det >> 1), 0);
        if (m->fine) {
            inc2 += (uint32_t)((int32_t)(inc2 >> 12) * m->fine);
            if (p[MINI_SW2] & 1)
                inc3 += (uint32_t)((int32_t)(inc3 >> 12) * m->fine);
        }
        if (!det && o2 == o1)
            inc2 = inc1;
        if (sw & 1)
            mini_part2(mix, n, MINI_WV(p[MINI_S1]), ph0, inc1, pw, l1, l1, 0, cal);
        if (sw & 2)
            mini_part2(mix, n, MINI_WV(p[MINI_S2]), ph1, inc2, pw, l20, l2, 0, cal);
        if (sw & 4)
            mini_part2(mix, n, MINI_WV(p[MINI_S3]), ph2, inc3, pw, l30, l3, 1, cal);
        if ((sw & 8) && p[MINI_NL])
            mini_noise(mix, n, mini_vol(p, p[MINI_NL]) >> cal, sw & 16);
    } else
#endif
    {
        mini_wave(mix, n, w1, ph0, inc1, pw, 32768);
        mini_part(mix, n, w2, ph1, inc2, pw, l20, l2);
        mini_part(mix, n, w3, ph2, inc3, pw, l30, l3);
    }
    s1 = v->s[0], s2 = v->s[1], s3 = v->s[2], s4 = v->s[3];
    i = 0;
    for (sb = 0; sb < nsb; sb++) {
        int32_t c = c0 + (c1 - c0) * (int32_t)(sb + 1u) / (int32_t)nsb, ci = c >> 8;
        uint32_t end = n * (sb + 1u) / nsb, g = MINI_G[ci = clamp(ci, 0, 127)], g2, a1;   /* (the Auditor, 2.7 A4: a voice that began in another engine read 42 bytes before the table for a block) */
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

#if JE_OLD_LAW
/* the law of before 0.6.4, for the sounds saved then: sample by sample as it was */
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
    uint32_t w1 = (uint32_t)p[MINI_WAV1] & 3u, w2 = (uint32_t)p[MINI_WAV2] & 3u, w3 = w2, i;
    int32_t det = p[MINI_DTN], l2 = p[MINI_OSC2] * 258, l3 = p[MINI_OSC3] * 258;   /* levels Q15 */
    int32_t cut = je_cut_glide(&v->s[5], p[MINI_CUT]) + m->cutoff + mini_track(t, v) + mini_contour(t, v, m);
    int32_t k = p[MINI_EMPH] * 15900 / 127;                                   /* EMPH: 0 .. 3.88, Q12 */
    int32_t drv = 4096 + p[MINI_DRV] * 160;                                    /* DRV: 1x .. ~6x, Q12 */
    int32_t comp = 4096 + (k >> 2);                                           /* a quarter of the low end back */
    int32_t d16 = det * 16 / 100, rem = det * 16 - d16 * 100, g, gk, ci;
    uint32_t inc1 = m->inc, inc2, inc3;
    uint32_t pw = 0x80000000u + (uint32_t)((ladder_shape(t, m) - (64 << 8)) << 15);
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];                 /* state in locals: out[] may alias v->s[] */
    int32_t s1 = v->s[0], s2 = v->s[1], s3 = v->s[2], s4 = v->s[3], y4 = v->s[4], iv3 = -12;
    if (MINI_O3_V(p) > 0) {                                                     /* (oscillator 3's own wave, interval: 0.6.4) */
        w3 = (uint32_t)(MINI_O3_V(p) - 1) & 3u;
        iv3 = MINI_IV3[((uint32_t)(MINI_O3_V(p) - 1) >> 2) & 3u];
    }
    inc2 = pitch_inc((uint32_t)clamp(m->pitch16 + d16 + LADDER_IV[((uint32_t)p[MINI_WAV2] >> 2) % 6u] * 16, 0, 2047));
    inc2 += (uint32_t)((int32_t)(inc2 >> 12) * (rem * 2367 / 16000));
    inc3 = pitch_inc((uint32_t)clamp(m->pitch16 + iv3 * 16 - (d16 >> 1), 0, 2047));
    if (m->fine) {
        inc2 += (uint32_t)((int32_t)(inc2 >> 12) * m->fine);
        inc3 += (uint32_t)((int32_t)(inc3 >> 12) * m->fine);
    }
    if (!det && p[MINI_WAV2] < 4)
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
#endif
