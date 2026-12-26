/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LADDER (J-MINI, engine 14: core.h ENGI_LADDER): the classic American monophonic synthesizer's sound. The engine is
 * shared with LIVEnPERF: shared/engines/je_mini.c (its description there). Here: where its values are, the pages, the
 * knobs, the factory sounds.
 *   WAVE  oscillator 1: SAW TRI SQR PLS       WAV2  oscillator 2's wave + 4 x its interval (LADDER_IV)
 *   DTN   oscillator 2 above 1, cents         OSC2 OSC3  their levels
 *   CUT EMPH DRV  the ladder's cutoff, its resonance, the mixer's drive
 *   P_ED_FX  PW, the pulse's width: 0 the square, 38 28.6 %, 63 14.3 %
 *   MINI_LAW which panel and laws the sound was saved with: 0 before 0.6.4, 1 before 0.7, 2 before 0.9.1, 3 before its
 *            TUNE and its DECAY switch; 4 today's. One
 *            engine plays them all (0.9.4): mini_up() brings a sound of before to 4 as it is loaded (engines.c yei_today)
 *   MINI_FATK FDEC FSUS  the filter's own contour (0 0 127: the volume's ADSR, on a sound without the mark)
 *   MINI_TRK the filter's keyboard tracking: 0 as before 0.6.4 (21 %), 1 none, 2 1/3, 3 2/3, 4 full
 *   MINI_O3  oscillator 3: 0 as before 0.6.4 (2's wave, an octave down), else 1 + its wave + 4 x its interval (MINI_IV3) */
#define MINI_WAV1 P_E0
#define MINI_WAV2 P_E1
#define MINI_DTN P_E2
#define MINI_OSC2 P_E3
#define MINI_OSC3 P_E4
#define MINI_CUT P_E5
#define MINI_EMPH P_E6
#define MINI_DRV P_E7
#define MINI_PW P_ED_FX
#define MINI_FATK P_FM1_ATK      /* (the retired DIGITAL's operator values: every store keeps them) */
#define MINI_FDEC P_FM1_DEC
#define MINI_FSUS P_FM1_SUS
#define MINI_LAW P_FM2_ATK
#define MINI_TRK P_FM2_DEC
#define MINI_O3 P_FM2_REL
/* (0.7, JJ) the original's panel, value by value (je_mini.c MINI_V2) */
#define MINI_V2(p) 1
#define MINI_CAL(p) 1                    /* (0.9.1) the original's own calibration */
#define MINI_S1 P_FM1_REL
#define MINI_S2 P_FM2_SUS
#define MINI_S3 P_FM3_ATK
#define MINI_F2 P_FM3_DEC
#define MINI_F3 P_FM3_SUS
#define MINI_L1 P_FM3_REL
#define MINI_NL P_FM4_ATK
#define MINI_SW P_FM4_DEC
#define MINI_SW2 P_FM4_SUS             /* bit 0 OSC. 3 CONTROL; voice.c: bit 1 the modulation's first source the filter's
                                        * contour (off: oscillator 3), bit 2 its second the LFO (off: the noise); bit 3 the
                                        * DECAY switch (0.9.10) */
#define MINI_DECAY(p) ((p)[MINI_SW2] & 8)
#define MINI_TUNE P_FM1_LEVEL          /* TUNE: 4 cents a step from 64, 2.5 semitones either way (voice.c) */
#define MINI_MMIX P_FM4_REL            /* MODULATION MIX: 0 the first source .. 127 the second (voice.c) */
#define MINI_MAMT P_FM4_LEVEL          /* the modulation's amount, added to the wheel's (voice.c) */
#undef JE_OLD_LAW                       /* (one engine, 0.9.4: no sound of before's) */
#define JE_OLD_LAW 0
#define JE_WANT_LADDER                  /* (J-PRO's and J-C80's sounds of before use its parts) */
#include JE_SRC(je_mini.c)
#undef JE_OLD_LAW
#define JE_OLD_LAW 1

static const preset_t LADDER_PRESETS[] = {
    /* name, {WAVE, WAV2, DTN, OSC2, OSC3, CUT, EMPH, DRV}, {A D S R}, CONTOUR, mono; the rest: LADDER_X. The basses and
     * leads are mono (LEGATO), the brass, pads, stabs and the bell POLY, as in LIVEnPERF (Yei 0.1 to 0.6.1 had all
     * of them mono; JJ, 0.6.2: back; INIT mono again, 0.9.1). 0.6.4: tuned again for the filter's own contour and the original's levels: the
     * basses close while the note holds, the brass opens after the volume */
    {"Mini Bass", {0, 0, 6, 100, 100, 61, 32, 28}, {0, 80, 104, 24}, 22, 1, FX(0, 0, 0, 4)},                /* M11 */
    {"Mini Lead", {0, 2, 8, 110, 0, 84, 54, 34}, {2, 70, 110, 30}, 11, 1, FX(0, 0, 26, 20)},
    {"Fat Brass", {0, 0, 12, 127, 60, 59, 24, 14}, {14, 80, 100, 34}, 18, 0, FX(0, 20, 14, 26)},
    {"Init", {0, 0, 8, 100, 0, 70, 30, 8}, {0, 64, 127, 16}, 0, 1, FX(0, 0, 0, 0)},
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
    {0, 90, 30, 2, O3(0, 0), 38, LADDER_LV(-24), -24, 16, 0, 0, 60, 0},    /* Pedal Bass */
    {0, 74, 20, 2, O3(2, 0), 38, LADDER_LV(-21), -24, 32, 0, 0, 60, 0},    /* Rubber Bass */
    {0, 68, 20, 2, O3(0, 0), 38, LADDER_LV(-21), -24, 0, 0, 0, 60, 0},    /* Bounce Bass */
    {0, 88, 60, 3, O3(0, 1), 38, LADDER_LV(-21), 0, 52, 0, 0, 60, 0},    /* Prog Lead */
    {0, 84, 60, 3, O3(1, 0), 38, LADDER_LV(-20), 0, 42, 0, 0, 60, 0},    /* Tri Lead */
    {30, 90, 60, 3, O3(1, 0), 38, LADDER_LV(-21), 0, 36, 0, 0, 60, 0},    /* Soft Lead */
    {108, 114, 30, 2, O3(0, 0), 38, LADDER_LV(-21), 0, 0, 0, 0, 60, 0},    /* Sweep Pad */
    {0, 80, 20, 2, O3(0, 0), 38, LADDER_LV(-20), 0, 0, 0, 0, 60, 0},    /* Fat Stab */
    {0, 72, 15, 2, O3(2, 0), 38, LADDER_LV(-19), -24, 0, 0, 0, 60, 0},    /* Funk Bass */
    {0, 70, 20, 2, O3(1, 0), 38, LADDER_LV(-21), -12, 0, 0, 0, 60, 0},    /* Sub Bass */
    {0, 68, 10, 2, O3(0, 0), 38, LADDER_LV(-15), -12, 40, 0, 0, 60, 0},    /* Acid Ladder */
    {0, 84, 60, 3, O3(2, 0), 38, LADDER_LV(-24), 0, 60, 1, 0, 88, 0},    /* Lucky Lead */
    {0, 84, 50, 3, O3(0, 0), 38, LADDER_LV(-21), 0, 42, 0, 0, 60, 0},    /* Fifth Lead */
    {0, 84, 50, 3, O3(0, 0), 38, LADDER_LV(-21), 0, 42, 0, 0, 60, 0},    /* Octave Lead */
    {0, 66, 0, 4, O3(1, 0), 38, LADDER_LV(-20), 0, 49, 1, 0, 90, 0},    /* Whistle Ld */
    {72, 96, 70, 2, O3(0, 0), 38, LADDER_LV(-21), 0, 0, 0, 0, 60, 0},    /* Soft Brass */
    {38, 82, 20, 2, O3(0, 0), 38, LADDER_LV(-21), 0, 0, 0, 0, 60, 0},    /* Brass Stab */
    {98, 110, 40, 2, O3(1, 0), 38, LADDER_LV(-21), 0, 0, 0, 6, 50, 0},    /* Hollow Pad */
    {0, 84, 0, 3, O3(2, 0), 38, LADDER_LV(-13), 0, 0, 0, 0, 60, 0},    /* Tine Bell */
    {0, 62, 0, 2, O3(2, 0), 38, LADDER_LV(2), -12, 0, 0, 0, 60, 40},    /* Zap Bass */
};
#undef LADDER_LV
#undef O3
/* (0.9.4, JJ: one engine, saved sounds too) a sound of before (MINI_LAW 0, 1, 2) to the original's panel and calibration,
 * MINI_LAW 4: its waves, its intervals as RANGE and FREQUENCY, everything in the mixer on at its level, no noise, no
 * modulation (the wheel stays a vibrato while both of its switches are off). One of before 0.6.4 (0) had no contour of its
 * own, the volume's, and a CONTOUR of 4.5 octaves, not 8.3; its other values are as they were */
static void mini_up(int16_t *p)
{
    static const uint8_t W[4] = {2, 0, 3, 6};                                 /* SAW TRI SQR PLS */
    static const uint8_t R2[6] = {3, 3, 4, 2, 4, 5}, F2[6] = {64, 120, 64, 64, 120, 64};   /* LADDER_IV: 0 +7 +12 -12 +19 +24 */
    static const uint8_t R3[4] = {2, 3, 3, 4}, F3[4] = {64, 64, 120, 64};                   /* MINI_IV3: -12 0 +7 +12 */
    uint32_t i2 = ((uint32_t)p[MINI_WAV2] >> 2) % 6u, o3 = p[MINI_O3] > 0 ? (uint32_t)(p[MINI_O3] - 1) & 15u : (uint32_t)p[MINI_WAV2] & 3u;
    int32_t was = p[MINI_LAW];
    p[MINI_LAW] = 4;
    p[MINI_MAMT] = 0;                   /* (the original's modulation is the wheel's alone; its knob is gone: QA Y910-1) */
    if (was >= 2)
        goto sw;
    if (!was) {
        if (!p[MINI_FATK] && !p[MINI_FDEC] && p[MINI_FSUS] == 127)
            p[MINI_FATK] = p[P_ATK], p[MINI_FDEC] = p[P_DEC], p[MINI_FSUS] = p[P_SUS];
        p[P_ED_FLT] = (int16_t)(p[P_ED_FLT] * 35 / 64);
        if (!p[MINI_TRK])
            p[MINI_TRK] = 2;
    }
    p[MINI_S1] = W[p[MINI_WAV1] & 3] + 7 * 3;
    p[MINI_S2] = W[p[MINI_WAV2] & 3] + 7 * R2[i2];
    p[MINI_F2] = F2[i2];
    p[MINI_S3] = W[o3 & 3u] + 7 * R3[o3 >> 2];
    p[MINI_F3] = F3[o3 >> 2];
    p[MINI_L1] = 127;
    p[MINI_NL] = 0;
    p[MINI_SW] = 7;
    p[MINI_SW2] = 1 | 4;
    p[MINI_MMIX] = 127;
sw:
    /* the original's DECAY switch in RELEASE's place: on when the release was nearer to the decay than to a cut. Its LFO is a
     * triangle, or a square */
    p[MINI_SW2] = (int16_t)((p[MINI_SW2] & 7) | (p[P_REL] - 4 > p[P_DEC] - p[P_REL] ? 8 : 0));
    p[P_LWAVE] = p[P_LWAVE] == 3 ? 3 : 1;
    p[MINI_TUNE] = 64;
}
/* (JJ, by ear) what the wheel moves in a factory sound, as the original's two switches: OSC MOD in the leads, FLT MOD in the
 * sounds the filter makes; the rest have both off. A bit a preset, LADDER_PRESETS' order */
#define LADDER_OMOD (1u << 1 | 1u << 7 | 1u << 8 | 1u << 9 | 1u << 15 | 1u << 16 | 1u << 17 | 1u << 18)   /* Mini Prog Tri Soft Lucky Fifth Octave Lead, Whistle Ld */
#define LADDER_FMOD (1u << 5 | 1u << 10 | 1u << 14 | 1u << 19 | 1u << 21 | 1u << 23)   /* Rubber Bass, Sweep Pad, Acid Ladder, Soft Brass, Hollow Pad, Zap Bass */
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
    p[P_PRIO] = p[P_VOICE] != V_POLY;   /* one note: the original's, the lowest key (POLY's pad off) */
    mini_up(p);                     /* (0.9.1, JJ) every factory sound on the original's panel and calibration */
    p[MINI_SW] |= (LADDER_OMOD >> pi & 1u) << 5 | (LADDER_FMOD >> pi & 1u) << 6;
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
    .note_on = mini_note_on,
    .render = mini_render,       /* (keep 0: mini_note_on keeps the states of a sounding voice itself) */
};
