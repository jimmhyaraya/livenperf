/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* DUAL (J-C80, engine 16: core.h ENGI_DUAL): inspired by a classic 1977 eight-voice polysynth. The engine is shared with
 * LIVEnPERF: shared/engines/je_c80.c (its description there). Here: where its values are, the pages, the knobs, the
 * factory sounds.
 *   WAV1 WAV2  layer I's and II's oscillator: SAW, PLS, SIN or a mix (bit 0 saw, 1 pulse, 2 sine of the value + 1)
 *   DET   layer II against layer I, cents     BAL   0 layer I alone, 64 both at full level, 127 layer II alone
 *   BRI RES  the low-pass: cutoff, resonance  HPF   the high-pass's cutoff
 *   IL    the filter envelope's INITIAL LEVEL, signed; its ATTACK LEVEL is the track's ENV > FLT
 *   P_ED_FX  PW, the pulse's width, added to the track's SHP
 *   C80_LAW 0: a sound saved before 0.6.4, which plays as it did (c80_render0); 1: by the service manual; 2: .. and the
 *           filters follow the key an octave an octave (the factory sounds and what is saved from them)
 * The touch is channel pressure (t->at: MIDI 0xD0; J-C80's SEQ held sets it full). */
#define C80_W1 P_E0
#define C80_W2 P_E1
#define C80_DET P_E2
#define C80_BAL P_E3
#define C80_BRI P_E4
#define C80_RES P_E5
#define C80_HPF P_E6
#define C80_IL P_E7
#define C80_AL P_ED_FLT
#define C80_PW P_ED_FX
#define C80_LAW P_FM2_ATK              /* (the retired DIGITAL's operator values: every store keeps them) */
#define C80_FA P_FM1_ATK
#define C80_FD P_FM1_DEC
#define C80_FR P_FM1_REL
#define C80_HR P_FM1_SUS
#define C80_SIN P_FM1_LEVEL
#define C80_VB P_FM2_DEC
#define C80_RM P_FM2_REL
#define C80_RS P_FM3_ATK
#define C80_RD P_FM3_DEC
#define C80_RA P_FM3_REL
#define C80_RE P_FM4_ATK
#define C80_MEM(t) ENG_MEM((t) >= &trk[0] && (t) < &trk[NPART] ? (t) - trk : 0)
#define C80_TOUCH(t) ((t)->at)
/* the velocity played (UNISON's voices hold 36 % of it), and m->cutoff less voice.c's envelope and accent */
#define C80_VEL(t, v) ((t)->p[P_VOICE] == V_UNISON ? clamp((v)->vel * 100 / 36, 1, 127) : (int32_t)(v)->vel)
#define C80_MV(t, v, m) ((m)->cutoff - (((m)->envq15 * (t)->p[P_ED_FLT]) >> 7) - \
                         ((v)->vel > 100 ? ((m)->envq15 * (((v)->vel - 100) * 8) / 9) >> 7 : 0))
static uint32_t uni_turns(uint32_t r, int32_t p16, int32_t d16);   /* (engines.c) */
#include JE_SRC(je_c80.c)
ENG_MEM_FITS("DUAL", sizeof(c80_part_t));
#define dual_ring c80_ring             /* (voice.c track_render) */
#define DUAL_WB C80_WB                 /* (yei_panels_80.c) */

static const preset_t DUAL_PRESETS[] = {
    /* name, {WAV1, WAV2, DET, BAL, BRI, RES, HPF, INITIAL LEVEL}, {A D S R} of the volume, ATTACK LEVEL, mono, FX
     * (0.6.4: set again for the original's filters and envelope, the rest of each in DUAL_Y; the filters are given for the
     * key C4, the basses' for A0 .. A1: C80_LAW 2)
     * bank 1: brass, leads, bass */
    {"Dual Brass", {0, 0, 7, 64, 70, 26, 6, -30}, {30, 84, 112, 64}, 22, 0, FX(0, 20, 16, 48)},
    {"Brass Swell", {0, 2, 9, 64, 64, 30, 8, -40}, {50, 100, 116, 82}, 26, 0, FX(0, 24, 20, 60)},
    {"Soft Horns", {0, 4, 5, 60, 58, 14, 10, -26}, {34, 90, 110, 66}, 16, 0, FX(0, 20, 16, 56)},
    {"Bright Stab", {0, 2, 11, 64, 62, 34, 14, -10}, {0, 66, 60, 40}, 40, 0, FX(0, 10, 20, 40)},
    {"Touch Lead", {0, 1, 6, 64, 66, 36, 4, -16}, {4, 80, 116, 44}, 18, 1, FX(0, 10, 30, 40)},
    {"Sine Lead", {3, 4, 4, 48, 54, 14, 0, 0}, {6, 80, 120, 40}, 8, 1, FX(0, 20, 34, 44)},
    {"Glide Lead", {2, 0, 12, 64, 70, 42, 8, -12}, {2, 76, 110, 40}, 34, 1, FX(0, 10, 30, 36)},
    {"Fat Bass", {0, 1, 8, 64, 71, 36, 0, 0}, {0, 64, 90, 24}, 50, 1, FX(0, 0, 0, 8)},
    /* bank 2: strings, pads, choirs, sweeps */
    {"Dual String", {0, 0, 14, 64, 66, 10, 30, -14}, {56, 90, 120, 76}, 6, 0, FX(0, 40, 16, 64)},
    {"Slow String", {1, 0, 12, 64, 62, 12, 26, -24}, {84, 100, 122, 90}, 8, 0, FX(0, 40, 20, 70)},
    {"Warm Pad", {2, 4, 10, 64, 54, 16, 4, -20}, {68, 100, 118, 88}, 8, 0, FX(0, 36, 20, 68)},
    {"Glass Pad", {3, 1, 9, 72, 76, 40, 40, -10}, {60, 96, 112, 90}, 16, 0, FX(0, 30, 30, 70)},
    {"Air Choir", {5, 3, 6, 64, 50, 70, 44, -6}, {70, 100, 118, 84}, 6, 0, FX(0, 40, 16, 72)},
    {"Dark Sweep", {0, 2, 16, 64, 36, 80, 4, -10}, {40, 118, 110, 96}, 44, 0, FX(0, 30, 30, 70)},
    {"Rising Tide", {2, 0, 10, 64, 56, 76, 8, -50}, {90, 118, 124, 100}, 14, 0, FX(0, 30, 30, 72)},
    {"PWM Ens.", {1, 1, 8, 64, 64, 14, 20, -12}, {50, 90, 120, 80}, 5, 0, FX(0, 36, 16, 62)},
    /* bank 3: bells, keys, plucks, bass, init */
    {"Tine Bells", {3, 4, 50, 64, 84, 16, 30, 0}, {0, 96, 0, 92}, 20, 0, FX(0, 20, 30, 64)},
    {"Chime Keys", {5, 3, 31, 56, 70, 26, 20, 0}, {0, 88, 20, 70}, 32, 0, FX(0, 20, 24, 56)},
    {"Dual Piano", {4, 3, 8, 50, 58, 14, 12, 0}, {0, 90, 30, 60}, 38, 0, FX(0, 30, 16, 44)},
    {"Touch Clav", {1, 0, 4, 64, 68, 40, 40, 0}, {0, 70, 30, 24}, 50, 0, FX(0, 10, 10, 30)},
    {"Pluck Harp", {0, 3, 7, 60, 52, 28, 12, 0}, {0, 84, 0, 80}, 48, 0, FX(0, 20, 24, 60)},
    {"Deep Bass", {0, 3, 6, 56, 63, 26, 0, 0}, {0, 70, 100, 28}, 42, 1, FX(0, 0, 0, 6)},
    {"Wah Bass", {1, 0, 10, 64, 63, 86, 0, -20}, {0, 72, 90, 28}, 56, 1, FX(0, 0, 0, 6)},
    {"Init", {0, 0, 7, 64, 70, 10, 0, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
};
/* (0.6.4) by the service manual: the filter envelope's ATTACK (1 ms x 1000^(v/127)), DECAY and RELEASE (10 ms x ..), the
 * high-pass's resonance against RES (64: as much), the sines' level, velocity > brilliance; no ring modulator (pad 1's) */
typedef struct { uint8_t fa, fd, fr, hr, sin, vb; } dual_y_t;
static const dual_y_t DUAL_Y[NELEM(DUAL_PRESETS)] = {
    {78, 88, 72, 44, 100, 50},                                    /* DUAL BRASS: 70 ms, 1.2 s */
    {114, 100, 84, 44, 100, 40},                                  /* BRASS SWELL: 0.5 s, 2.3 s */
    {82, 84, 72, 50, 80, 45},                                     /* SOFT HORNS */
    {20, 62, 50, 50, 100, 60},                                    /* BRIGHT STAB */
    {50, 84, 60, 44, 100, 60},                                    /* TOUCH LEAD */
    {40, 80, 60, 64, 110, 40},                                    /* SINE LEAD */
    {30, 80, 60, 44, 100, 50},                                    /* GLIDE LEAD */
    {0, 66, 40, 34, 100, 50},                                     /* FAT BASS */
    {96, 100, 84, 64, 100, 25},                                   /* DUAL STRING: 0.19 s */
    {114, 104, 94, 64, 100, 25},                                  /* SLOW STRING */
    {112, 106, 92, 60, 80, 30},                                   /* WARM PAD */
    {90, 96, 92, 84, 90, 30},                                     /* GLASS PAD */
    {100, 100, 90, 40, 60, 20},                                   /* AIR CHOIR */
    {122, 118, 104, 10, 100, 30},                                 /* DARK SWEEP: 0.8 s, 6 s */
    {127, 112, 104, 10, 100, 30},                                 /* RISING TIDE: 1 s */
    {92, 96, 84, 64, 100, 25},                                    /* PWM ENSEMBLE */
    {0, 90, 96, 64, 100, 50},                                     /* TINE BELLS */
    {0, 80, 74, 60, 100, 50},                                     /* CHIME KEYS */
    {0, 78, 66, 60, 90, 60},                                      /* DUAL PIANO */
    {0, 58, 40, 70, 100, 60},                                     /* TOUCH CLAV */
    {0, 66, 84, 60, 90, 50},                                      /* PLUCK HARP */
    {0, 68, 44, 50, 110, 50},                                     /* DEEP BASS */
    {56, 68, 44, 10, 100, 50},                                    /* WAH BASS */
    {0, 70, 60, 64, 127, 0},                                      /* INIT */
};
static void dual_preset_y(int16_t *p, uint32_t pi)     /* engines.c yei_preset_x, after DUAL_X */
{
    const dual_y_t *y = &DUAL_Y[pi % NELEM(DUAL_Y)];
    p[C80_LAW] = 2;
    p[C80_FA] = y->fa;
    p[C80_FD] = y->fd;
    p[C80_FR] = y->fr;
    p[C80_HR] = y->hr;
    p[C80_SIN] = y->sin;
    p[C80_VB] = y->vb;
}
#define DUAL_LV(trim) P_LEVEL + 1, 104 + (trim)
#define DUAL_GL(g) P_GLIDE + 1, (g)      /* ms an octave (voice.c gl_rate): 36 51, 40 62, 72 261 */
#define DUAL_VIB(d, r) P_LD_PIT + 1, (d), P_LRATE + 1, (r)
/* the rest of each preset (engines.c yei_preset_x): up to four (track parameter id + 1, value) pairs */
static const yei_px_t DUAL_X[NELEM(DUAL_PRESETS)] = {
    {{DUAL_LV(-34)}},                                             /* DUAL BRASS */
    {{DUAL_VIB(1, 80), DUAL_LV(-37)}},                            /* BRASS SWELL */
    {{DUAL_LV(-27)}},                                             /* SOFT HORNS */
    {{DUAL_LV(-28)}},                                             /* BRIGHT STAB */
    {{DUAL_GL(40), DUAL_LV(-30)}},                                /* TOUCH LEAD */
    {{DUAL_VIB(2, 84), DUAL_GL(36), DUAL_LV(-30)}},               /* SINE LEAD */
    {{DUAL_GL(72), DUAL_LV(-30)}},                                /* GLIDE LEAD */
    {{P_TRANS + 1, -12, DUAL_LV(-22)}},                           /* FAT BASS */
    {{P_LD_SHP + 1, 20, DUAL_LV(-34)}},                           /* DUAL STRING */
    {{P_LD_SHP + 1, 24, DUAL_VIB(1, 76), DUAL_LV(-34)}},          /* SLOW STRING */
    {{DUAL_LV(-29)}},                                             /* WARM PAD */
    {{DUAL_LV(-37)}},                                             /* GLASS PAD */
    {{DUAL_VIB(1, 70), DUAL_LV(-33)}},                            /* AIR CHOIR */
    {{P_LD_FLT + 1, 10, P_LRATE + 1, 30, DUAL_LV(-42)}},          /* DARK SWEEP */
    {{DUAL_LV(-42)}},                                             /* RISING TIDE */
    {{P_LD_SHP + 1, 40, P_LRATE + 1, 60, DUAL_LV(-32)}},          /* PWM ENSEMBLE */
    {{DUAL_LV(-26)}},                                             /* TINE BELLS */
    {{DUAL_LV(-20)}},                                             /* CHIME KEYS */
    {{DUAL_LV(-23)}},                                             /* DUAL PIANO */
    {{DUAL_LV(-19)}},                                             /* TOUCH CLAV */
    {{DUAL_LV(-24)}},                                             /* PLUCK HARP */
    {{P_TRANS + 1, -24, DUAL_LV(-24)}},                           /* DEEP BASS */
    {{P_TRANS + 1, -24, P_LWAVE + 1, 4, DUAL_LV(-26)}},           /* WAH BASS */
    {{DUAL_LV(-35)}},                                             /* INIT */
};
#undef DUAL_LV
#undef DUAL_GL
#undef DUAL_VIB

static const engine_t ENG_DUAL = {
    .name = "DUAL",
    .page_title = {"LAYERS", "FILTER"},
    .edit = {
        {"WAV1", F_ENUM, 0, 6, 0, N_C80_W, 0},
        {"WAV2", F_ENUM, 0, 6, 0, N_C80_W, 0},
        {"DET", F_INT, -50, 50, 7, 0, "ct"},
        {"BAL", F_PCT, 0, 127, 64, 0, 0},
        {"BRI", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 20, 0, 0},
        {"HPF", F_CUTOFF, 0, 127, 0, 0, 0},
        {"IL", F_BIPCT, -64, 63, 0, 0, 0},
    },
    .presets = DUAL_PRESETS,
    .npresets = NELEM(DUAL_PRESETS),
    .knob = {P_E4, P_E5, P_E3, P_E2},
    .poly = 8,                     /* eight voices (tests/yei_engines_test.c: a voice <= JUNO's heaviest) */
    .keep = 0x33u,                 /* the filters' integrators over a retrigger */
    .mem = sizeof(c80_part_t),
    .block = c80_block,
    .note_on = c80_note_on,
    .render = c80_render,
};
