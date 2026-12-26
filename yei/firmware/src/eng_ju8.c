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
#define J8_FKEY P_FM1_LEVEL       /* VCF KEY FOLLOW: to 120 % */
#define J8_VLFO P_FM2_ATK         /* VCO MOD, LFO: to an octave each way */
#define J8_VENV P_FM2_DEC         /* VCO MOD, ENV-1: to 3 octaves */
#define J8_PWMD P_FM2_SUS         /* PW MODE: 0 LFO, 1 MAN, 2 ENV-1 (modulo 3: the default 127 is MAN) */
#define J8_PW P_FM2_REL           /* PULSE WIDTH: 50 % .. 0.8 % */
#define J8_SLOPE P_FM2_LEVEL      /* VCF SLOPE: 0 12 dB, else 24 dB */
#define J8_FLFO P_FM3_ATK         /* VCF LFO MOD: to 0.8 octave each way */
#define J8_FENV P_FM3_DEC         /* VCF ENV MOD: to 6 octaves */
#define J8_HPF P_FM3_REL          /* HPF: 0 = off, to 3 kHz */
#define J8_DEST P_FM4_ATK         /* bits 0 1: VCO MOD's destination, 0 both, 1 VCO-1, 2 VCO-2; bits 2 3: VCO-1's RANGE, 16' 8' 4' 2' */
#define J8_R1(p) ((int32_t)((p)[J8_DEST] >> 2 & 3))
#define J8_V2MD P_FM4_DEC         /* VCO-2: bit 0 SYNC (to VCO-1), bit 1 LOW FREQ */
#define J8_FSEL P_FM4_REL         /* bit 0: the VCF follows ENV-1 (else ENV-2); bit 1: ENV-1 inverted; bits 2 3: the wheel's LFO
                                   * to the VCOs, to the VCF */
#define J8_BVCO P_FM3_SUS         /* the bender's: to the VCOs, an octave at 10; to the VCF, 3 octaves */
#define J8_BVCF P_FM4_SUS
#define J8_SW P_FM4_LEVEL         /* switches: 1 ENV-1 KEY FOLLOW, 2 ENV-2's, 4 POLY 2, 8 PORTAMENTO, 16 32 64 BEND VCO-1 VCO-2 VCF */
#define J8_SWS(p) ((p)[J8_SW])
#define J8_SW_DEF (8 | 16 | 32)
#define ju8_sw(p) ((p)[P_FM3_LEVEL] == 2 ? (p)[J8_SW] : J8_SW_DEF)   /* (a sound saved before, until ju8_up) */
#define J8_LAW P_FM3_LEVEL        /* the sound's mark, 2: the ranges above (0.9.6). Anything else was saved before: ju8_up brings it here */
#define JU8_SVC 1
#define JU8_MEM(t) ENG_MEM((uint32_t)((t) - trk) % NPART)
#define JU8_WHEEL 1               /* the mod wheel is its vibrato */
static int32_t ju8_bend[NPART];   /* the bender, +-3072 (voice.c, before the part's block) */
#define JU8_BEND(t) ju8_bend[(uint32_t)((t) - trk) % NPART]
#include JE_SRC(je_j8.c)
ENG_MEM_FITS("JU8", sizeof(ju8_part_t));

/* KEY MODE (0.9.8): the original's two layers of four voices. UPPER is track 1, the sound chosen, LOWER track 2: a whole
 * sound each (its knobs, pads, LFO, effects' sends). UPPER's sound keeps the pair, in the drum lanes' values, which no
 * other synth's J-8 sound uses: the mode, LOWER's preset number (that preset, not a copy), the split point, BALANCE.
 * Untouched (127, their default) they say WHOLE. The panel's side: yei_panels_j8pair.c */
#define J8_KEYM P_LN0             /* 0 WHOLE, 1 DUAL, 2 SPLIT; + 4: PORTAMENTO's UPPER (a SPLIT's UPPER alone glides) */
#define J8_LOWL P_LN1             /* LOWER's preset number, its low seven bits */
#define J8_LOWH P_LN2             /* .. and the others */
#define J8_SPLT P_LN3             /* UPPER's lowest note */
#define J8_BAL P_LN4              /* 0 LOWER alone .. 64 both whole .. 127 UPPER alone */
#define ju8_keym(p) ((p)[J8_KEYM] > 7 ? 0 : (p)[J8_KEYM])
static volatile uint8_t ju8_pair;       /* the mode as it plays: 1 DUAL, 2 SPLIT (audio ISR, events_block) */
static volatile uint8_t ju8_pair_rq;    /* the panel's: 8 | the mode to play from the next block on */
static volatile uint8_t ju8_learn;      /* pad Spl is held: the next note is the split point (its pad's say, not played) */
static volatile uint8_t ju8_learned;    /* .. 1 + that note, for the panel */
#define JU8_LAYER(t) (ju8_pair && (t) <= &trk[1])       /* the track is one of the pair's */
static int ju8_porta(const track_t *t)  /* the track glides. PORTAMENTO is the instrument's: UPPER's sound has it for both */
{
    const int16_t *p = JU8_LAYER(t) ? trk[0].p : t->p;
    int up = ju8_keym(p) & 4;
    return up ? ju8_pair == 2 && t == trk : ju8_sw(p) >> 3 & 1;
}
/* BALANCE on a level: the layer it leans away from comes down in a straight line, the other stays */
static int32_t ju8_bal(const track_t *t, int32_t lvl)
{
    int32_t b;
    if (!JU8_LAYER(t))
        return lvl;
    b = clamp(trk[0].p[J8_BAL], 0, 127) - 64;
    b = t == trk ? b + 64 : 63 - b;
    return b >= (t == trk ? 64 : 63) ? lvl : lvl * b / (t == trk ? 64 : 63);
}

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

/* a sound with the ranges of before (Mini-Ju08's; the presets' table has them still), to today's: the same depth in octaves
 * or Hz, a depth past the instrument's own at its 10; VCO-1's RANGE apart from the keys' transposition, VCO-2's by itself;
 * the CHORUS, which it never had, out */
static int32_t ju8_unshp(int32_t d)                     /* the slider for depth d (1.0: 65536) */
{
    int32_t i = 0;
    while (i < 127 && ju8_shp(i * 516) + ju8_shp((i + 1) * 516) < 2 * d)
        i++;
    return i;
}
static void ju8_up(int16_t *p)
{
#define Q2(id) (((int32_t)clamp(p[id], 0, 127) * clamp(p[id], 0, 127) * 260) >> 6)       /* x^2, 65536 */
    int32_t tr = p[P_TRANS], h = clamp(p[J8_HPF], 0, 127), lo = p[J8_V2MD] % 3 == 2;
    if (p[J8_LAW] == 2)
        return;
    p[J8_VLFO] = (int16_t)ju8_unshp(3 * Q2(J8_VLFO));
    p[J8_VENV] = (int16_t)ju8_unshp(5 * Q2(J8_VENV) / 3);
    p[J8_FLFO] = (int16_t)ju8_unshp(5 * Q2(J8_FLFO));
    p[P_E7] = (int16_t)ju8_unshp(Q2(P_E7));
    p[J8_FENV] = (int16_t)ju8_unshp(clamp(p[J8_FENV], 0, 127) * 774);
    p[J8_FKEY] = (int16_t)ju8_unshp(clamp(p[J8_FKEY], 0, 127) * 516);
    p[J8_PW] = (int16_t)ju8_unshp(clamp(p[J8_PW], 0, 127) * 472);
    p[J8_HPF] = (int16_t)(h ? ju8_unshp((int32_t)((JU8_2X((h * 7889) >> 7 & 1023) >> 20) * 350 >> 10) << ((h * 7889) >> 17)) : 0);   /* 16 Hz 2^(7.64 x) of 3 kHz */
    p[J8_DEST] = (int16_t)((uint32_t)p[J8_DEST] % 3u | (uint32_t)clamp((tr + 12) / 12, 0, 3) << 2);
    p[J8_TUN2] = (int16_t)clamp(lo ? 2 * p[J8_TUN2] - 12 : p[J8_TUN2] + tr, -12, 24);
    p[J8_V2MD] = (int16_t)((uint32_t)p[J8_V2MD] % 3u);  /* (NORMAL, SYNC, LOW FREQ: the bits) */
    p[J8_FSEL] = (int16_t)((p[J8_FSEL] & 3) | 4);
    p[J8_SW] = J8_SW_DEF, p[J8_BVCO] = 21, p[J8_BVCF] = 0;                              /* (a whole tone) */
    p[P_LD_AMP] = p[P_LD_AMP] < 19 ? 0 : p[P_LD_AMP] < 57 ? 30 : p[P_LD_AMP] < 100 ? 68 : 127;   /* VCA LFO 0 .. 3: 227 K, 517 K, 517 K */
    if (!(p[J8_VLFO] | p[J8_FLFO] | p[P_LD_AMP]) && p[J8_PWMD] % 3)
        p[P_LRATE] = 89, p[P_LWAVE] = 0;                /* (its LFO did nothing: 5.5 Hz for the wheel, the vibrato it had) */
    p[P_TRANS] = p[P_CHOR] = 0;
    p[J8_LAW] = 2;
#undef Q2
}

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
    ju8_up(p);
}

static void ju8_blk(track_t *t)
{
    ju8_up(t->p);                                       /* (a sound saved before) */
    ju8_block(t);
}

static const engine_t ENG_JU8 = {
    .name = "J-8",
    .page_title = {"VCO", "VCF+MIX"},
    .edit = {
        {"WAV1", F_ENUM, 0, 3, 1, N_JU8_W1, 0},
        {"WAV2", F_ENUM, 0, 3, 1, N_JU8_W2, 0},
        {"TUN2", F_INT, -12, 24, 0, 0, "st"},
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
    .block = ju8_blk,
    .mem = sizeof(ju8_part_t),
};
