/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-OBX (LIVEnPERF Yei Edition), engine 19 (core.h ENGI_OBX). Its sound is shared/engines/je_obx.c, one copy for both
 * firmwares; here, where its values live and its sounds. The panel: yei_panels_obx.c.
 * The engine's eight: the waves, oscillator 2's interval and detune, the cutoff, the resonance, the mixer, the filter
 * envelope's amount. The rest in track parameters the Yei's other synths leave alone (the retired DIGITAL's operator
 * values, 0..127 each, kept by every store: core.h P_FM1_ATK ..; and ANALOG's filter TYPE). PW is P_ED_FX, as J-MINI's,
 * J-PRO's and J-C80's.
 *   OBX_PENV  F-ENV: the filter envelope to oscillator 2's pitch, 2/7 semitone a step (42 an octave, 126 three)
 *   OBX_HW    3, 4 (with its modulation panel: BEND, MOD, the levers): the original's own controls and circuit (je_obx.c OBX_MAN; every factory preset, and what was saved before as it
 *             loads: obx_up); 2: the original's laws, each voice at its own place; 1: those laws, SPREAD's places;
 *             0: 0.6.3's, for what was saved before (no store and no knob of 0.6.3 reaches this value)
 * The amplitude envelope, the LFO, glide, UNISON with its detune, SPREAD are the track's. The MOD wheel's vibrato is made
 * in the engine (voice.c's list of engines for it must not name OBX: twice the depth). */
#define OBX_WAV1 P_E0
#define OBX_WAV2 P_E1
#define OBX_FRQ2 P_E2
#define OBX_DET P_E3
#define OBX_CUT P_E4
#define OBX_RES P_E5
#define OBX_MIX P_E6
#define OBX_FENV P_E7
#define OBX_PW P_ED_FX
#define OBX_FATK P_FM1_ATK
#define OBX_FDEC P_FM1_DEC
#define OBX_FSUS P_FM1_SUS
#define OBX_FREL P_FM1_REL
#define OBX_TRK P_FM1_LEVEL
#define OBX_SYNC P_FM2_ATK
#define OBX_NOISE P_FM2_DEC
#define OBX_PENV P_FM2_REL
#define OBX_LDST P_FM3_ATK
#define OBX_DRIFT P_FM3_DEC
#define OBX_POLE P_FTYPE
#define OBX_HW P_FM4_DEC
#define OBX_SW P_FM3_SUS
#define OBX_FRQ1 P_FM2_SUS
#define OBX_MAN(p) ((p)[OBX_HW] >= 3)
#define OBX_MRATE P_FM3_REL        /* the modulation panel's (OBX_HW 4): MOD's RATE and DEPTH */
#define OBX_MDEP P_FM4_SUS
#define OBX_MSW P_FM4_REL          /* .. and its switches: je_obx.c */
#define OBX_MSW_DEF (4 | 8)
#define OBX_LEVS P_LN5             /* LEVERS: 1 LOWER, 2 UPPER have them (a SPLIT's; else both, as the original's circuit) */
#define OBX_LP(t) (JU8_LAYER(t) ? trk[0].p : (t)->p)    /* (one modulation panel: UPPER's sound's) */
#define OBX_LEVER(t) (OBX_LP(t)[OBX_HW] >= 4)
static int obx_lev(const track_t *t)                    /* the levers reach this layer */
{
    return ju8_pair != 2u || !JU8_LAYER(t) || (trk[0].p[OBX_LEVS] >> (t == trk) & 1);
}
static int32_t obx_bend[NPART];    /* the bender, +-3072 (voice.c, before the part's block) */
static uint32_t obx_mph[NPART];
#define OBX_BEND(t) (obx_lev(t) ? obx_bend[(uint32_t)((t) - trk) % NPART] : 0)
#define OBX_MWL(t) (obx_lev(t) ? (int32_t)(t)->mw : 0)
#define OBX_MPH(t) (&obx_mph[JU8_LAYER(t) ? 0u : (uint32_t)((t) - trk) % NPART])
static int obx_mown(const track_t *t)                   /* (LOWER's part moves the pair's while UPPER sounds nothing) */
{
    uint32_t i;
    for (i = 0; t == &trk[1] && ju8_pair && i < NVOICE; i++)
        if (trk[0].v[i].active)
            return 0;
    return 1;
}
#define OBX_MOWN(t) obx_mown(t)
#define OBX_MEM(t) ENG_MEM((t) >= &trk[0] && (t) < &trk[NPART] ? (t) - trk : 0)
static int32_t *obx_side(const track_t *t);          /* voice.c: SPREAD's left buffer for the places, 0: not this sound */
#if YEI && FELUCCA_CPU2                                 /* (two cores: the left buffer of the core that renders the voice) */
static int32_t *obx_side_o(const track_t *t, const int32_t *out);
#define OBX_LEFT(t) obx_side_o(t, out)
#define OBX_SPLIT(t) c1v_on                             /* (eng_polymod.c) */
#else
#define OBX_LEFT(t) obx_side(t)
#endif
#include JE_SRC(je_obx.c)
ENG_MEM_FITS("OBX", sizeof(obx_part_t));

static const char *const N_OBX_W[] = {"TRI", "SAW", "PLS", "S+P"};

/* the rest of a factory preset (engines.c yei_preset_x -> obx_preset_x, after ui.c apply_preset_to set the preset and
 * every other sound value to its default) */
typedef struct {
    uint8_t fa, fd, fs, fr;            /* the filter envelope */
    uint8_t sw;                        /* OBX_X_* */
    uint8_t noise, penv, drift;
    int8_t pw;                         /* P_ED_FX */
    uint8_t lrate, lwave, lfade;       /* the LFO: RATE, WAVE (0 sine, 3 square, 4 S&H), its DELAY */
    int8_t ldpit, ldflt, ldshp;        /* .. to the pitch, the filter, the pulse width */
    uint8_t level;                     /* P_LEVEL (tools/yei_levels.py writes it) */
    int8_t trans;                      /* RANGE: -24 32', -12 16', 0 8', 12 4' */
    uint8_t glide, detune, spread;     /* GLIDE (voice.c gl_rate: 20 25 ms an octave, 36 51, 47 84, 74 286), UNISON's
                                        * detune, SPREAD */
} obx_x_t;
#define OBX_X_P4 1u                    /* the 4-pole filter */
#define OBX_X_SYNC 2u
#define OBX_X_TRK 4u                   /* the filter follows the keyboard */
#define OBX_X_UNI 8u                   /* UNISON */
#define OBX_X_LO1 16u                  /* the LFO to oscillator 1 alone */
#define OBX_X_LO2 32u                  /* .. to oscillator 2 alone */
#define OBX_X_FREE 64u                 /* the LFO runs on (LFO TRIG FREE), as the original's */
#define OBX_X_RTG 128u                 /* a mono preset: every key again (MONO; else LEGATO) */

#define P4 OBX_X_P4
#define SY OBX_X_SYNC
#define TK OBX_X_TRK
#define UN OBX_X_UNI
#define L1 OBX_X_LO1
#define L2 OBX_X_LO2
#define FR OBX_X_FREE
#define RT OBX_X_RTG
/* (0.6.3, JJ: "it does not sound that much like it".) CUT, and the basses' filter sustain, are higher than 0.6's: its
 * basses had 20 .. 30 dB less between 250 and 1000 Hz than J-PRO's and J-MINI's (the cutoff follows the key, down there
 * by two octaves), and the brass, strings and pads too little above 1 kHz for a 12 dB filter's synth.
 * (0.6.4, for OBX_HW's laws.) F-SUSTAIN, SUS and RES say what 0.6.3's said, on the new curves (the filter as open, the
 * note as loud, the same damping while the key is held); DEC and REL 5 longer, for the volume's shorter tail; the slow
 * attacks 3 shorter. The brass, basses and stabs open wider at the start (FENV x 1.2 .. 1.5) down to the same sustain,
 * their volume's sustain 1 .. 1.5 dB under 0.6.3's.
 * DET, DRIFT and SPREAD (0.6.4) by a recording of the instrument the same riff was played on (JJ): its oscillators stand
 * about 20 cents apart where Arena Brass had 8, and its side signal is 16 dB under the middle (0.6.3: 22) */
static const preset_t OBX_PRESETS[] = {      /* (0.9.5, JJ: every oscillator a saw or a pulse, as the original's two buttons; 14 had
                                              * a triangle or both, remade as near as that goes) */
    /* name, {WAV1, WAV2, FRQ2, DET, CUT, RES, MIX, FENV}, the amplitude's {A D S R}, 0 (ENV > FLT: unused), mono, the
     * sends FX(drive, chorus, delay, reverb) (the panel plays them dry: jr106.c jr_apply) */
    /* bank 1: brass */
    {"Arena Brass", {1, 1, 0, 20, 70, 30, 64, 43}, {0, 80, 107, 65}, 0, 0, FX(0, 0, 0, 20)},
    {"Poly Brass", {1, 1, 0, 17, 58, 39, 64, 54}, {8, 80, 104, 61}, 0, 0, FX(0, 0, 0, 24)},
    {"Fat Brass", {1, 1, 0, 26, 60, 39, 64, 57}, {6, 84, 102, 63}, 0, 0, FX(0, 0, 0, 24)},
    {"Soft Horns", {1, 2, 0, 12, 60, 2, 28, 36}, {41, 84, 108, 67}, 0, 0, FX(0, 0, 0, 30)},
    {"Brass Swell", {1, 1, 0, 24, 40, 48, 64, 55}, {67, 90, 117, 77}, 0, 0, FX(0, 0, 0, 36)},
    {"Power Stab", {1, 1, 0, 19, 62, 26, 64, 62}, {0, 80, 78, 59}, 0, 0, FX(0, 0, 10, 20)},
    {"Oct Brass", {1, 1, 12, 8, 66, 35, 54, 51}, {4, 80, 104, 61}, 0, 0, FX(0, 0, 0, 24)},
    {"Fifth Brass", {1, 1, 7, 6, 66, 35, 58, 51}, {4, 80, 104, 61}, 0, 0, FX(0, 0, 0, 24)},
    /* bank 2: pads */
    {"Warm Pad", {1, 1, 0, 22, 60, 24, 64, 16}, {81, 90, 117, 101}, 0, 0, FX(0, 0, 14, 50)},
    {"Slow Sweep", {2, 1, 0, 18, 26, 76, 64, 52}, {67, 100, 121, 105}, 0, 0, FX(0, 0, 20, 50)},
    {"PWM Pad", {2, 2, 0, 14, 76, 11, 64, 10}, {73, 90, 119, 97}, 0, 0, FX(0, 0, 12, 48)},
    {"Glass Pad", {2, 1, 12, 9, 72, 94, 60, 8}, {57, 96, 110, 105}, 0, 0, FX(0, 0, 24, 56)},
    {"Dark Pad", {1, 1, 0, 26, 58, 6, 64, 14}, {87, 100, 121, 105}, 0, 0, FX(0, 0, 10, 50)},
    {"Wide Pad", {2, 2, 0, 26, 66, 30, 64, 16}, {77, 96, 119, 103}, 0, 0, FX(0, 0, 14, 52)},
    {"Fifth Pad", {1, 1, 7, 12, 64, 35, 60, 16}, {79, 96, 117, 101}, 0, 0, FX(0, 0, 16, 52)},
    {"Breath Pad", {2, 1, 0, 11, 54, 64, 64, 12}, {75, 96, 114, 101}, 0, 0, FX(0, 0, 16, 56)},
    /* bank 3: strings */
    {"Poly Strings", {1, 1, 0, 24, 92, 5, 64, 8}, {67, 80, 119, 89}, 0, 0, FX(0, 0, 8, 44)},
    {"PWM Strings", {2, 2, 0, 17, 92, 5, 64, 6}, {65, 80, 119, 87}, 0, 0, FX(0, 0, 8, 44)},
    {"Solo Strings", {1, 1, 0, 10, 80, 18, 40, 10}, {53, 80, 117, 79}, 0, 0, FX(0, 0, 10, 40)},
    {"Oct Strings", {1, 1, 12, 14, 90, 5, 54, 8}, {67, 80, 119, 89}, 0, 0, FX(0, 0, 8, 46)},
    {"Soft Strings", {1, 2, 0, 14, 84, 0, 28, 8}, {77, 86, 119, 95}, 0, 0, FX(0, 0, 8, 48)},
    {"Phase Strngs", {1, 1, 0, 7, 88, 11, 64, 6}, {69, 80, 119, 91}, 0, 0, FX(0, 0, 8, 46)},
    {"Ensemble", {2, 1, 0, 26, 84, 5, 64, 8}, {69, 80, 119, 91}, 0, 0, FX(0, 0, 8, 46)},
    {"Low Strings", {1, 1, 0, 17, 76, 11, 64, 10}, {71, 84, 119, 93}, 0, 0, FX(0, 0, 8, 46)},
    /* bank 4: leads, sync */
    {"Sync Lead", {1, 1, 19, 0, 104, 18, 112, 0}, {0, 80, 121, 51}, 0, 1, FX(0, 0, 26, 24)},
    {"Sync Sweep", {1, 1, 12, 0, 100, 24, 116, 0}, {4, 90, 121, 65}, 0, 1, FX(0, 0, 28, 30)},
    {"Uni Lead", {1, 1, 0, 16, 82, 48, 64, 26}, {0, 80, 117, 51}, 0, 1, FX(0, 0, 24, 24)},
    {"Square Lead", {2, 2, -12, 6, 88, 53, 44, 16}, {2, 80, 119, 51}, 0, 1, FX(0, 0, 26, 24)},
    {"Soft Lead", {2, 2, 0, 8, 74, 35, 28, 14}, {8, 80, 119, 55}, 0, 1, FX(0, 0, 28, 30)},
    {"Sync Brass", {1, 1, 7, 0, 80, 30, 100, 36}, {4, 80, 104, 59}, 0, 0, FX(0, 0, 0, 24)},
    {"Screamer", {1, 2, 24, 0, 84, 60, 118, 14}, {0, 80, 119, 49}, 0, 1, FX(0, 0, 30, 24)},
    {"Glide Lead", {1, 1, 12, 9, 72, 57, 50, 28}, {2, 80, 117, 53}, 0, 1, FX(0, 0, 26, 26)},
    /* bank 5: bass */
    {"Fat Bass", {1, 1, 0, 13, 60, 12, 64, 58}, {0, 72, 93, 45}, 0, 1, FX(0, 0, 0, 0)},
    {"Uni Bass", {1, 1, 0, 8, 64, 4, 64, 52}, {0, 72, 95, 45}, 0, 1, FX(0, 0, 0, 0)},
    {"Pulse Bass", {2, 1, -12, 6, 54, 16, 50, 55}, {0, 70, 89, 43}, 0, 1, FX(0, 0, 0, 0)},
    {"Rubber Bass", {1, 2, 0, 6, 56, 84, 60, 63}, {0, 70, 80, 45}, 0, 1, FX(0, 0, 0, 0)},
    {"Sub Bass", {2, 1, -12, 0, 62, 0, 64, 18}, {0, 80, 102, 45}, 0, 1, FX(0, 0, 0, 0)},
    {"Sync Bass", {1, 1, 12, 0, 62, 6, 104, 44}, {0, 72, 91, 45}, 0, 1, FX(0, 0, 0, 0)},
    {"Pluck Bass", {1, 1, 0, 9, 66, 68, 64, 62}, {0, 85, 0, 55}, 0, 1, FX(0, 0, 0, 4)},
    {"Oct Bass", {1, 2, 12, 8, 62, 8, 46, 58}, {0, 72, 89, 45}, 0, 1, FX(0, 0, 0, 0)},
    /* bank 6: keys, bells, the rest */
    {"Clav Keys", {2, 1, 0, 6, 76, 81, 34, 54}, {0, 97, 0, 55}, 0, 0, FX(0, 0, 8, 16)},
    {"Soft Keys", {2, 2, 12, 6, 56, 0, 64, 22}, {0, 101, 51, 69}, 0, 0, FX(0, 0, 12, 34)},
    {"Bell Tones", {2, 2, 19, 0, 72, 4, 64, 4}, {0, 109, 0, 103}, 0, 0, FX(0, 0, 26, 50)},
    {"Glass Bells", {2, 1, 31, 0, 92, 82, 28, 10}, {0, 107, 0, 101}, 0, 0, FX(0, 0, 28, 54)},
    {"Pluck Harp", {1, 2, 12, 6, 66, 39, 28, 44}, {0, 101, 0, 91}, 0, 0, FX(0, 0, 20, 46)},
    {"Organ Tone", {2, 2, 12, 0, 76, 11, 64, 0}, {0, 64, 127, 35}, 0, 0, FX(0, 0, 0, 28)},
    {"Sample Hold", {1, 2, 0, 9, 54, 96, 64, 10}, {0, 80, 117, 61}, 0, 0, FX(0, 0, 30, 30)},
    {"Init", {1, 1, 0, 9, 70, 48, 64, 30}, {0, 64, 127, 35}, 0, 0, FX(0, 0, 0, 0)},
};
/* {filter A D S R, switches, NOISE, F-ENV, DRIFT, PW, LFO RATE, WAVE, DELAY, > PITCH, > FILTER, > PW, LEVEL, RANGE,
 *  GLIDE, UNISON's detune, SPREAD (0.6.4, JJ: 0.6's was too wide, 0.6.3's quarter of it too narrow: 0.6 of it, as recorded)} */
static const obx_x_t OBX_X[NELEM(OBX_PRESETS)] = {
    {0, 76, 36, 56, TK, 0, 0, 60, 0, 80, 0, 0, 0, 0, 0, 70, 0, 0, 40, 35},                         /* Arena Brass */
    {50, 82, 28, 58, TK, 0, 0, 66, 0, 80, 0, 0, 0, 0, 0, 72, 0, 0, 40, 38},                        /* Poly Brass */
    {40, 80, 26, 58, TK, 0, 0, 90, 30, 80, 0, 0, 0, 0, 0, 71, 0, 0, 40, 42},                       /* Fat Brass */
    {62, 84, 26, 62, TK, 0, 0, 60, 0, 89, 0, 80, 5, 0, 0, 74, 0, 0, 40, 35},                      /* Soft Horns */
    {93, 96, 51, 76, TK, 0, 0, 75, 0, 88, 0, 90, 5, 0, 0, 70, 0, 0, 40, 42},                       /* Brass Swell */
    {0, 80, 18, 54, P4 | TK, 0, 0, 60, 0, 80, 0, 0, 0, 0, 0, 74, 0, 0, 40, 31},                   /* Power Stab */
    {30, 78, 28, 56, TK, 0, 0, 60, 0, 80, 0, 0, 0, 0, 0, 74, 0, 0, 40, 35},                       /* Oct Brass */
    {30, 78, 28, 56, TK, 0, 0, 60, 0, 80, 0, 0, 0, 0, 0, 74, 0, 0, 40, 35},                       /* Fifth Brass */
    {90, 100, 53, 96, TK | FR, 0, 0, 75, 0, 50, 0, 0, 0, 0, 0, 76, 0, 0, 40, 54},                 /* Warm Pad */
    {113, 112, 20, 100, P4 | FR, 0, 0, 36, 20, 50, 0, 0, 0, 0, 0, 71, 0, 0, 40, 54},              /* Slow Sweep */
    {80, 100, 63, 92, TK | FR, 0, 0, 60, 0, 54, 0, 0, 0, 0, 44, 70, 0, 0, 40, 59},                /* PWM Pad */
    {70, 100, 45, 100, TK | FR, 0, 0, 75, 40, 46, 0, 0, 0, 4, 0, 69, 0, 0, 40, 59},               /* Glass Pad */
    {96, 104, 53, 100, P4 | TK | FR, 0, 0, 90, 0, 50, 0, 0, 0, 0, 0, 71, 0, 0, 40, 54},           /* Dark Pad */
    {88, 100, 59, 98, TK | FR, 0, 0, 100, 24, 44, 0, 0, 0, 6, 20, 70, 0, 0, 40, 76},               /* Wide Pad */
    {88, 100, 53, 96, TK | FR, 0, 0, 75, 0, 50, 0, 0, 0, 0, 0, 77, 0, 0, 40, 54},                 /* Fifth Pad */
    {84, 100, 53, 96, TK | FR, 46, 0, 75, 0, 40, 0, 0, 0, 8, 0, 75, 0, 0, 40, 59},               /* Breath Pad */
    {70, 90, 76, 84, TK | FR, 0, 0, 90, 0, 90, 0, 90, 5, 0, 0, 70, 0, 0, 40, 59},                 /* Poly Strings */
    {70, 90, 76, 84, TK | FR | L1, 0, 0, 75, 0, 62, 0, 0, 0, 0, 50, 66, 0, 0, 40, 59},            /* PWM Strings */
    {60, 90, 76, 76, TK | FR, 0, 0, 60, 0, 91, 0, 84, 6, 0, 0, 73, 0, 0, 40, 31},                 /* Solo Strings */
    {70, 90, 76, 84, TK | FR, 0, 0, 90, 0, 90, 0, 90, 5, 0, 0, 71, 0, 0, 40, 59},                 /* Oct Strings */
    {80, 90, 76, 90, P4 | TK | FR, 0, 0, 75, 0, 88, 0, 90, 5, 0, 0, 69, 0, 0, 40, 54},            /* Soft Strings */
    {72, 90, 76, 86, TK | FR | L2, 0, 0, 60, 0, 40, 0, 0, 5, 0, 0, 69, 0, 0, 40, 66},             /* Phase Strngs */
    {72, 90, 76, 86, TK | FR, 0, 0, 100, 10, 58, 0, 0, 0, 0, 30, 69, 0, 0, 40, 76},                /* Ensemble */
    {74, 90, 76, 88, TK | FR, 0, 0, 90, 0, 88, 0, 90, 5, 0, 0, 69, -12, 0, 40, 54},                /* Low Strings */
    {0, 84, 18, 50, SY | TK, 0, 70, 30, 0, 90, 0, 80, 7, 0, 0, 77, 0, 36, 40, 0},                 /* Sync Lead */
    {99, 104, 31, 70, SY | TK, 0, 96, 30, 0, 90, 0, 80, 7, 0, 0, 77, 0, 0, 40, 0},                /* Sync Sweep */
    {0, 76, 38, 46, TK | UN, 0, 0, 90, 0, 90, 0, 80, 6, 0, 0, 70, 0, 47, 50, 47},                  /* Uni Lead */
    {0, 76, 38, 46, TK, 0, 0, 45, 0, 90, 0, 84, 7, 0, 0, 68, 0, 36, 40, 0},                        /* Square Lead */
    {20, 80, 45, 50, TK, 0, 0, 45, 10, 89, 0, 86, 7, 0, 0, 68, 0, 41, 40, 0},                      /* Soft Lead */
    {30, 80, 23, 54, SY | TK, 0, 40, 60, 0, 80, 0, 0, 0, 0, 0, 77, 0, 0, 40, 35},                 /* Sync Brass */
    {0, 90, 25, 44, P4 | SY | TK, 0, 104, 30, 30, 90, 0, 76, 8, 0, 0, 72, 0, 32, 40, 0},          /* Screamer */
    {0, 78, 38, 48, TK, 0, 0, 60, 0, 90, 0, 84, 7, 0, 0, 75, 0, 74, 40, 0},                       /* Glide Lead */
    {0, 67, 14, 40, P4 | TK | RT, 0, 0, 45, 0, 80, 0, 0, 0, 0, 0, 76, -12, 0, 40, 0},             /* Fat Bass */
    {0, 69, 9, 40, P4 | TK | UN, 0, 0, 60, 0, 80, 0, 0, 0, 0, 0, 73, -12, 0, 36, 35},              /* Uni Bass */
    {0, 65, 17, 38, P4 | TK | RT, 0, 0, 45, 30, 80, 0, 0, 0, 0, 0, 79, -12, 0, 40, 0},            /* Pulse Bass */
    {0, 65, 10, 40, P4 | TK | RT, 0, 0, 45, 0, 80, 0, 0, 0, 0, 0, 79, -12, 0, 40, 0},             /* Rubber Bass */
    {0, 72, 24, 40, P4 | TK, 0, 0, 30, 0, 80, 0, 0, 0, 0, 0, 71, -12, 20, 40, 0},                 /* Sub Bass */
    {0, 63, 11, 40, P4 | SY | TK | RT, 0, 50, 30, 0, 80, 0, 0, 0, 0, 0, 80, -12, 0, 40, 0},        /* Sync Bass */
    {0, 63, 0, 46, TK | RT, 0, 0, 45, 0, 80, 0, 0, 0, 0, 0, 90, -12, 0, 40, 0},                   /* Pluck Bass */
    {0, 67, 18, 40, P4 | TK | RT, 0, 0, 45, 20, 80, 0, 0, 0, 0, 0, 76, -12, 0, 40, 0},            /* Oct Bass */
    {0, 64, 4, 44, TK, 0, 0, 45, 44, 80, 0, 0, 0, 0, 0, 75, 0, 0, 40, 19},                        /* Clav Keys */
    {0, 76, 15, 60, TK, 0, 0, 45, 0, 86, 0, 0, 0, 0, 0, 77, 0, 0, 40, 31},                        /* Soft Keys */
    {0, 84, 0, 90, TK, 0, 0, 30, 0, 80, 0, 0, 0, 0, 0, 77, 0, 0, 40, 42},                         /* Bell Tones */
    {0, 88, 0, 90, TK, 0, 0, 30, 50, 80, 0, 0, 0, 0, 0, 76, 0, 0, 40, 47},                        /* Glass Bells */
    {0, 72, 0, 80, TK, 0, 0, 45, 0, 80, 0, 0, 0, 0, 0, 80, 0, 0, 40, 35},                         /* Pluck Harp */
    {0, 0, 127, 0, TK, 0, 0, 30, 0, 92, 0, 0, 0, 0, 0, 69, 0, 0, 40, 24},                          /* Organ Tone */
    {0, 70, 31, 50, FR, 0, 0, 45, 20, 98, 4, 0, 0, 30, 0, 62, 0, 0, 40, 35},                       /* Sample Hold */
    {0, 64, 34, 30, TK, 0, 0, 45, 0, 80, 0, 0, 0, 0, 0, 63, 0, 0, 40, 0},                          /* Init */
};
#undef P4
#undef SY
#undef TK
#undef UN
#undef L1
#undef L2
#undef FR
#undef RT

/* a sound of before to the original's controls (OBX_HW 3), as near as they go:
 *   the MIXER's two switches for MIX 1-2 (both FULL within 3.5 dB, HALF to -14, past that one alone); RANGE and the interval
 *   as the two FREQUENCY knobs (MIDI IN, that has no RANGE, now in the same octave); one DEPTH for the vibrato and the filter,
 *   the larger one's where they differ; F-ENV on: its octave; TRACK on or off */
static void obx_up(int16_t *p)
{
    if (p[OBX_HW] == 3) {                               /* (0.9.9: before the modulation panel, whose rate was 5.5 Hz) */
        p[OBX_MRATE] = 42, p[OBX_MDEP] = 32, p[OBX_MSW] = OBX_MSW_DEF;
        p[P_ITYPE] = 0;
        p[OBX_HW] = 4;
        return;
    }
    int32_t m = clamp(p[OBX_MIX], 0, 127), a = 127 - m, tr = p[P_TRANS], d = clamp(p[OBX_LDST], 0, 2), k;
    int32_t v = p[P_LD_PIT] < 0 ? -p[P_LD_PIT] : p[P_LD_PIT], f = p[P_LD_FLT] < 0 ? -p[P_LD_FLT] : p[P_LD_FLT];
    a = a > 63 ? 63 : a, m = m > 63 ? 63 : m;           /* (each full from the middle on) */
    p[OBX_SW] = (int16_t)(a * 3 >= m * 2 && m * 3 >= a * 2 ? 3 : m > a ? 2 : m * 5 >= a ? 1 | 2 | 4 : 1);
    v = (v * 89 + 32) >> 6;                             /* +-12 semitones at 63 before, 6.2 now */
    for (k = 0; k < 63 && k * k * 59 < f * 63 * 63; k++)
        ;                                               /* 63 steps before, 59 with the square now */
    d = d ? d : 3;
    if (k)
        p[OBX_SW] |= 8;
    p[OBX_LDST] = (int16_t)(d << 2 | (k > v + 8 ? 0 : d));
    if (v > k + 8)
        p[OBX_SW] &= ~8;
    p[P_LD_PIT] = (int16_t)clamp(v > k ? v : k, 0, 63);
    p[P_LD_FLT] = 0;
    p[OBX_FRQ1] = (int16_t)clamp(60 + tr, 0, 127);
    p[OBX_FRQ2] = (int16_t)clamp(p[OBX_FRQ2] + tr, -60, 60);
    p[P_TRANS] = 0;
    p[OBX_PENV] = p[OBX_PENV] > 0 ? 42 : 0;
    p[OBX_TRK] = p[OBX_TRK] >= 32 ? 127 : 0;
    p[OBX_HW] = 3;
    obx_up(p);
}
static void obx_preset_was(int16_t *p, uint32_t pi)     /* the table's, OBX_HW 2 */
{
    const obx_x_t *x;
    if (pi >= NELEM(OBX_X))
        return;
    x = &OBX_X[pi];
    p[OBX_FATK] = x->fa;
    p[OBX_FDEC] = x->fd;
    p[OBX_FSUS] = x->fs;
    p[OBX_FREL] = x->fr;
    p[OBX_POLE] = (x->sw & OBX_X_P4) != 0;
    p[OBX_SYNC] = (x->sw & OBX_X_SYNC) != 0;
    p[OBX_TRK] = x->sw & OBX_X_TRK ? 127 : 0;
    p[OBX_LDST] = x->sw & OBX_X_LO1 ? 1 : x->sw & OBX_X_LO2 ? 2 : 0;
    p[OBX_NOISE] = x->noise;
    p[OBX_PENV] = x->penv;
    p[OBX_DRIFT] = x->drift;
    p[P_ED_FX] = x->pw;
    p[P_LRATE] = x->lrate;
    p[P_LWAVE] = x->lwave;
    p[P_LFADE] = x->lfade;
    p[P_LTRIG] = (x->sw & OBX_X_FREE) != 0;
    p[P_LD_PIT] = x->ldpit;
    p[P_LD_FLT] = x->ldflt;
    p[P_LD_SHP] = x->ldshp;
    p[P_LEVEL] = x->level;
    p[P_TRANS] = x->trans;
    p[P_GLIDE] = x->glide;
    p[P_DETUNE] = x->detune;
    p[P_SPRD] = x->spread;
    p[OBX_HW] = 2;
    if (x->sw & OBX_X_UNI)
        p[P_VOICE] = V_UNISON;
    else if (x->sw & OBX_X_RTG)
        p[P_VOICE] = V_MONO;
}
static void obx_preset_x(int16_t *p, uint32_t pi)
{
    obx_preset_was(p, pi);
    obx_up(p);
}

static const engine_t ENG_OBX = {
    .name = "OBX",
    .page_title = {"OSC", "FILTER"},
    .edit = {
        {"WAV1", F_ENUM, 0, 3, 1, N_OBX_W, 0},
        {"WAV2", F_ENUM, 0, 3, 1, N_OBX_W, 0},
        {"FRQ2", F_INT, -60, 60, 0, 0, "st"},
        {"DET", F_INT, 0, 60, 6, 0, "ct"},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 20, 0, 0},
        {"MIX", F_PCT, 0, 127, 64, 0, 0},
        {"FENV", F_BIPCT, -64, 63, 30, 0, 0},
    },
    .presets = OBX_PRESETS,
    .npresets = NELEM(OBX_PRESETS),
    .knob = {P_E4, P_E5, P_E7, P_E3},
    .poly = 8,                     /* eight voices, as the largest of the original */
    .keep = 0x63u,                 /* the 12 dB filter's two states, the last cutoff, the mix's last sample (s[2] s[3]:
                                    * obx_note_on leaves them; s[4]: it restarts the envelope from where it is) */
    .amp = obx_amp,
    .note_on = obx_note_on,
    .render = obx_render,
    .block = obx_block,
    .mem = sizeof(obx_part_t),
};
