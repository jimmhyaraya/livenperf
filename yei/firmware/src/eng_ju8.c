/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Stephane Schmitz (Mini-Ju08 / jupiter8_esp32: the voice engine this is a port of)
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF Yei Edition: the port to Felucca's engine_t) */
/* J-8 (LIVEnPERF Yei Edition), engine 20 (core.h ENGI_JU8): the eight-voice polysynth of 1981. Its sound is
 * shared/engines/je_j8.c, one copy for both firmwares (a port of Mini-Ju08's voice, GPL-3.0-only, by Stephane Schmitz);
 * here, where its values live and its sounds. The panel: yei_panels_j8.c.
 * The engine's eight: the VCOs, the cutoff, the resonance, the mixer, the cross modulation. The rest in the track's
 * parameters no Yei synth uses (DIGITAL's operator values, P_FM*: 0..127 each, kept by the user slots, the store and the
 * projects). ENV-1 is P_FM1's ATK DEC SUS REL. */
#define J8_WAV1 P_E0
#define J8_WAV2 P_E1
#define J8_TUN2 P_E2
#define J8_FINE P_E3
#define J8_CUT P_E4
#define J8_RES P_E5
#define J8_MIX P_E6
#define J8_XMOD P_E7
#define J8_E1A P_FM1_ATK          /* ENV-1 (Felucca's times, as the track's ADSR) */
#define J8_E1D P_FM1_DEC
#define J8_E1S P_FM1_SUS
#define J8_E1R P_FM1_REL
#define J8_FKEY P_FM1_LEVEL       /* VCF KEY FOLLOW: 127 = 1.2 octaves an octave */
#define J8_VLFO P_FM2_ATK         /* VCO MOD, LFO: up to 3 octaves (squared) */
#define J8_VENV P_FM2_DEC         /* VCO MOD, ENV-1: up to 5 octaves (squared) */
#define J8_PWMD P_FM2_SUS         /* PW MODE: 0 LFO, 1 MAN, 2 ENV-1 (modulo 3: the default 127 is MAN) */
#define J8_PW P_FM2_REL           /* PULSE WIDTH: 50 % .. 5 % */
#define J8_SLOPE P_FM2_LEVEL      /* VCF SLOPE: 0 12 dB, else 24 dB */
#define J8_FLFO P_FM3_ATK         /* VCF LFO MOD: up to 4 octaves (squared) */
#define J8_FENV P_FM3_DEC         /* VCF ENV MOD: up to 9 octaves */
#define J8_HPF P_FM3_REL          /* HPF: 0 = 6 Hz, then 16 Hz .. 3.2 kHz */
#define J8_DEST P_FM4_ATK         /* VCO MOD's destination: 0 both, 1 VCO-1, 2 VCO-2 (modulo 3) */
#define J8_V2MD P_FM4_DEC         /* VCO-2: 0 normal, 1 SYNC (to VCO-1), 2 LOW FREQ (TUN2 its rate, 0.25 .. 64 Hz) */
#define J8_FSEL P_FM4_REL         /* bit 0: the VCF follows ENV-1 (else ENV-2); bit 1: ENV-1 inverted */
#define J8_LAW P_FM3_LEVEL        /* the sound's mark, 1: the clean SYNC (every factory preset after 0.6.5); else SYNC as
                                   * it was up to 0.6.5, whose sounds all hold the default, 127 (nothing showed or set it) */
#define JU8_LAW(p) ((p)[J8_LAW] == 1)
/* (P_FM3_SUS, P_FM4_SUS, P_FM4_LEVEL: free) */
#define JU8_MEM(t) ENG_MEM((uint32_t)((t) - trk) % NPART)
#define JU8_WHEEL 1               /* the mod wheel is its vibrato */
#include JE_SRC(je_j8.c)
ENG_MEM_FITS("JU8", sizeof(ju8_part_t));

/* the patches: Mini-Ju08's 64 (ju_presets.h, by Stephane Schmitz), converted to the Yei's parameters by
 * tools/gen_j8_presets.py. preset_t holds what Felucca loads (ui.c apply_preset_to: the engine's eight, ENV-2, the
 * sends); ju8_x_t the rest, set by ju8_preset_x at the end of the load (engines.c yei_preset_x) */
typedef struct {
    uint8_t e1[4];                                  /* ENV-1: A D S R */
    uint8_t fkey, vlfo, venv, pwmd, pw, slope, flfo, fenv, hpf, dest, v2md, fsel;
    uint8_t lrate, lfade, lwave, ldamp, level, voice, detune;
    int8_t trans;
} ju8_x_t;
#include "ju8_presets.h"

static void ju8_preset_x(int16_t *p, uint32_t pi)
{
    const ju8_x_t *x = &JU8_X[pi % NELEM(JU8_X)];
    p[J8_E1A] = x->e1[0], p[J8_E1D] = x->e1[1], p[J8_E1S] = x->e1[2], p[J8_E1R] = x->e1[3];
    p[J8_FKEY] = x->fkey, p[J8_VLFO] = x->vlfo, p[J8_VENV] = x->venv, p[J8_PWMD] = x->pwmd, p[J8_PW] = x->pw;
    p[J8_SLOPE] = x->slope, p[J8_FLFO] = x->flfo, p[J8_FENV] = x->fenv, p[J8_HPF] = x->hpf, p[J8_DEST] = x->dest;
    p[J8_V2MD] = x->v2md, p[J8_FSEL] = x->fsel;
    p[P_LRATE] = x->lrate, p[P_LFADE] = x->lfade, p[P_LWAVE] = x->lwave, p[P_LD_AMP] = x->ldamp;
    p[P_LEVEL] = x->level, p[P_VOICE] = x->voice, p[P_DETUNE] = x->detune, p[P_TRANS] = x->trans;
    p[J8_LAW] = 1;
}

static const engine_t ENG_JU8 = {
    .name = "J-8",
    .page_title = {"VCO", "VCF+MIX"},
    .edit = {
        {"WAV1", F_ENUM, 0, 3, 1, N_JU8_W1, 0},
        {"WAV2", F_ENUM, 0, 3, 1, N_JU8_W2, 0},
        {"TUN2", F_INT, -24, 24, 0, 0, "st"},
        {"FINE", F_INT, -50, 50, 5, 0, "ct"},
        {"CUT", F_CUTOFF, 0, 127, 100, 0, 0},
        {"RES", F_PCT, 0, 127, 0, 0, 0},
        {"MIX", F_PCT, 0, 127, 64, 0, 0},
        {"XMOD", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = JU8_PRESETS,
    .npresets = NELEM(JU8_PRESETS),
    .knob = {P_E4, P_E5, P_ATK, P_REL},
    .poly = 8,                     /* eight voices (tests/yei_j8_test.c: a voice is about JUNO's heaviest) */
    .note_on = ju8_note_on,
    .render = ju8_render,
    .amp = ju8_amp,
    .block = ju8_block,
    .mem = sizeof(ju8_part_t),
};
