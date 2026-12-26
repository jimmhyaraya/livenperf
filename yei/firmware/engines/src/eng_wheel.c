/* SPDX-License-Identifier: GPL-3.0-only AND MIT
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments (the WHEEL engine: MIT, notice below kept)
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF Yei Edition's additions: GPL-3.0-only)
 *
 * The file as Felucca-Engines published it is under the MIT licence (firmware/engines/LICENSE,
 * LICENSES/MIT-Felucca-Engines.txt): "Permission is hereby granted, free of charge, ..." That notice still covers
 * the original WHEEL code here (its engine_t, its five presets) and in shared/engines/je_organ.c. The rest is GPL-3.0-only,
 * so this file as a whole is distributed under GPL-3.0-only. Provenance: yei/UPSTREAM-YEI.txt. */
/* WHEEL: J-FISA (the COMBO registrations, REG 16..23) and, under a number of its own, J-B3 (src/eng_tone.c: the tonewheel
 * ones, 0..15). The organ is shared/engines/je_organ.c, one copy for LIVEnPERF and the Yei Edition; here, where its values
 * live, its names and J-FISA's sounds. */
#include "../../src/je.h"
#define ORG_REG(t) ((uint32_t)(t)->p[P_E0])
#define ORG_SUB P_E1
#define ORG_BODY P_E2
#define ORG_TOP P_E3
#define ORG_PERC P_E4
#define ORG_CLICK P_E5
#define ORG_DRIVE P_E6
#define ORG_ROT P_E7
#define ORG_EXPR(t) (127 - (t)->ex_off)   /* the expression pedal: J-B3's wheel, CC 11 (seq.c b3_pedal) */
#if FELUCCA_JUNO
static uint32_t trk_vmode(const track_t *t);            /* voice.c */
#define ORG_UNISON(t) (trk_vmode(t) == V_UNISON)
#define TONE_LAW P_FM2_ATK       /* J-B3's mark. 0: a sound saved before 0.6.5, as it was; 1: the original's one generator */
#define ORG_LAW(t) 0              /* (J-B3 plays by je_b3.c alone, 0.9.4) */
#else
#define ORG_UNISON(t) 0
#define ORG_LAW(t) 0
#endif
/* the parts' organs, not in their engine memory: the wheels run on across notes and engines, and J-FISA and J-B3 share a
 * part's */
static void *organ_mem_of(const track_t *t);
#define ORGAN_MEM(t) ((organ_part_t *)organ_mem_of(t))
#include JE_SRC(je_organ.c)
static organ_part_t organ_mem[NPART];
static void *organ_mem_of(const track_t *t) { return &organ_mem[(uint32_t)(t - trk) % NPART]; }
#if FELUCCA_JUNO
/* J-B3 wired as the original (TONE_LAW 2, je_b3.c): its nine bars and its tablets in values the organ has no other use for */
#define ORG_B3(t) ((t)->engine == ENGI_TONE)
#define B3_BAR(k) ((k) < 5u ? P_FM1_ATK + (k) : P_FM2_DEC + (k) - 5u)
#define B3_VSEL P_FM3_ATK
#define B3_VON P_FM3_DEC
#define B3_PERC P_FM3_SUS
#define B3_WID P_SLDEPTH         /* the cabinet's width: 127, all of it, in every sound of before (no SLICER here) */
#define B3_WIDTH(t) ((t)->p[B3_WID])
#define B3_MEM(t) ((b3_part_t *)ENG_MEM((uint32_t)((t) - trk) % NPART))
#include JE_SRC(je_b3.c)
ENG_MEM_FITS("J-B3", sizeof(b3_part_t));
/* J-FISA wired as the original (TONE_LAW 3, je_fisa.c; 2: still with what the original has not, fisa_only), its tabs in the
 * same values */
#define FS_TAB P_FM1_ATK
#define FS_TAB2 P_FM1_DEC
#define FS_BOO P_FM1_SUS
#define FS_VIB P_FM1_REL
#define FS_PER P_FM1_LEVEL
#define FS_BAS P_FM2_DEC
#define FS_BVOL P_FM2_SUS
#define FS_VSPD P_FM2_REL
#define FS_PLEV P_FM2_LEVEL
#define FS_MEM(t) ((fisa_part_t *)ENG_MEM((uint32_t)((t) - trk) % NPART))
#if YEI && FELUCCA_CPU2
static uint32_t c1v_core(const int32_t *out);           /* voice.c: which core renders into out */
#define FS_CORE(out) c1v_core(out)
#endif
#include JE_SRC(je_fisa.c)
ENG_MEM_FITS("J-FISA", sizeof(fisa_part_t));
#endif

/* bar k's level 0..8 as REG, SUB, BODY and TOP set it (ui_graph.c; J-B3's panel, a sound of before TONE_LAW 2) */
static int32_t drw_level(const int16_t *p, uint32_t k)
{
    uint32_t d = DRW_REG[(uint32_t)p[P_E0] % DRW_NREG][k >> 1];
    return clamp((int32_t)(k & 1u ? d & 15u : d >> 4) + p[k < 2u ? P_E1 : k < 4u ? P_E2 : P_E3], 0, 8);
}

static const char *const N_YEI_REG[] = {"FLUTE", "MELLO", "HOLLW", "SMOOT", "3BAR", "BLUES", "GOSPL", "ROCK",
                                        "TOPS", "CLARI", "REED", "STRNG", "CHAPL", "BRITE", "BASS", "FULL",
                                        "C-FLT", "C-248", "C-STR", "C-RED", "C-FUL", "C-BAS", "C-MIX", "C-SFT"};
static const char *const N_YEI_PERC[] = {"OFF", "2ND", "3RD", "2SOFT", "3SOFT", "2SLOW", "3SLOW"};

static const preset_t WHEEL_PRESETS[] = {
    /* name, {REG, SUB, BODY, TOP, PERC, CLICK, DRIVE, ROTR}, {A D S R}, fenv, mono */
    {"Full Organ", {15, 0, 0, 0, 0, 30, 20, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 10, 35), PAT(5)},
    {"Jazz Perc", {4, 0, 0, 0, 2, 50, 8, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 25), PAT(3)},
    {"Gospel", {6, 0, 0, 0, 1, 60, 40, 2}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 40), PAT(6)},
    {"Soft Flute", {1, 0, -2, 0, 0, 10, 0, 1}, {0, 64, 127, 55}, 0, 0, FX(0, 20, 15, 55), PAT(5)},
    {"Rock Drive", {7, 0, 0, 0, 0, 70, 100, 2}, {0, 64, 127, 40}, 0, 0, FX(35, 0, 10, 25), PAT(4)},
    /* Yei Edition: J-FISA's sounds, group O (WHEEL_COMBO_P0 on, three banks of 8). The first seven are LIVEnPERF's
     * COMBO presets (eng_drawbar.c, after 1.2.3), on the organ's own tabs (fisa_up) and with its keys: on and off at once; their vibrato, transpose and level trim: WHEEL_X */
    {"Garage Org", {20, 0, 0, 0, 0, 40, 60, 0}, {0, 64, 127, 8}, 0, 0, FX(20, 0, 6, 16)},           /* O11 */
    {"Ska Organ", {18, 0, 0, 0, 0, 30, 10, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 14, 16)},
    {"Surf Organ", {19, 0, 0, 0, 0, 20, 0, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 30, 40)},
    {"Psych Org", {22, 0, 0, 0, 0, 30, 30, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 20, 30)},
    {"60s Combo", {16, 0, 0, 0, 0, 10, 0, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 12, 24)},
    {"Combo Org", {17, 0, 0, 0, 0, 20, 0, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 10, 20)},
    {"Combo Bass", {21, 0, 0, 0, 0, 30, 20, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 0, 8)},
    {"Mellow Tab", {23, 0, 0, 0, 0, 10, 0, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 10, 10, 40)},
    {"Full Combo", {20, 0, 1, 1, 0, 30, 20, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 10, 24)},           /* O21 */
    {"Solo Reed", {19, 0, 0, 2, 0, 20, 30, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 24, 22)},
    {"Bright Tab", {17, 0, 0, 2, 0, 40, 0, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 12, 20)},
    {"Perc Combo", {18, 0, 0, 0, 1, 30, 0, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 10, 20)},
    {"Oboe Flute", {16, 0, 1, 0, 0, 10, 0, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 16, 30)},
    {"Big Combo", {20, 0, 0, 0, 0, 30, 30, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 8, 22)},
    {"Fuzz Organ", {22, 0, 1, 0, 0, 40, 110, 0}, {0, 64, 127, 8}, 0, 0, FX(40, 0, 8, 16)},
    {"Spy Theme", {19, 0, 0, 0, 0, 20, 10, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 40, 50)},
    {"Tex Mex", {20, 0, 0, 1, 0, 40, 40, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 6, 14)},               /* O31 */
    {"Ballad Org", {23, 0, 1, 0, 0, 5, 0, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 30, 10, 50)},
    {"Dub Skank", {18, 0, 0, 0, 0, 40, 20, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 30, 20)},
    {"Mod Organ", {16, 0, 0, 3, 0, 30, 20, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 14, 26)},
    {"Carnival", {17, 0, 0, 1, 0, 20, 0, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 10, 30)},
    {"Drive Solo", {22, 0, 0, 0, 0, 50, 90, 0}, {0, 64, 127, 8}, 0, 0, FX(20, 0, 20, 20)},
    {"Psych Lead", {19, 0, 0, 2, 0, 30, 60, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 30, 40)},
    {"Lo Bass", {21, 2, 0, 0, 0, 40, 0, 0}, {0, 64, 127, 8}, 0, 0, FX(0, 0, 0, 6)},
};
#define WHEEL_COMBO_P0 5u        /* (Yei Edition) the first COMBO preset: J-FISA's group O is WHEEL_PRESETS[5..28] */
#ifdef YEI_PX
/* (Yei Edition) the rest of each COMBO preset (as LIVEnPERF's preset_t.x): up to four (track parameter id + 1,
 * value) pairs, set after the load (engines.c yei_preset_x). The vibrato is LFO > PITCH (P_LD_PIT) at P_LRATE; the
 * level (P_LEVEL, 1/2 dB a step: YLVL) is written by tools/yei_levels.py, every sound about as loud as the others;
 * the tonewheel presets 0..4: none */
#define YVIB(d, r) P_LD_PIT + 1, d, P_LRATE + 1, r
#define YLVL(l) P_LEVEL + 1, l
static const yei_px_t WHEEL_X[] = {
    [WHEEL_COMBO_P0 + 0] = {{YVIB(2, 90), YLVL(100)}},                       /* GARAGE ORG */
    [WHEEL_COMBO_P0 + 1] = {{YLVL(105)}},                                   /* SKA ORGAN */
    [WHEEL_COMBO_P0 + 2] = {{YLVL(106)}},                                    /* SURF ORGAN */
    [WHEEL_COMBO_P0 + 3] = {{YVIB(3, 94), YLVL(98)}},                       /* PSYCH ORG */
    [WHEEL_COMBO_P0 + 4] = {{YVIB(2, 90), YLVL(102)}},                      /* 60S COMBO */
    [WHEEL_COMBO_P0 + 5] = {{YVIB(2, 90), YLVL(103)}},                       /* COMBO ORG */
    [WHEEL_COMBO_P0 + 6] = {{P_TRANS + 1, -12, YLVL(97)}},                 /* COMBO BASS */
    [WHEEL_COMBO_P0 + 7] = {{YVIB(1, 88), YLVL(108)}},                      /* MELLOW TAB */
    [WHEEL_COMBO_P0 + 8] = {{YVIB(2, 90), YLVL(95)}},                      /* FULL COMBO */
    [WHEEL_COMBO_P0 + 9] = {{YVIB(3, 92), YLVL(117)}},                      /* SOLO REED */
    [WHEEL_COMBO_P0 + 10] = {{YLVL(99)}},                                  /* BRIGHT TAB */
    [WHEEL_COMBO_P0 + 11] = {{YLVL(95)}},                                  /* PERC COMBO */
    [WHEEL_COMBO_P0 + 12] = {{YLVL(109)}},                                 /* OBOE FLUTE */
    [WHEEL_COMBO_P0 + 13] = {{YLVL(96)}},                                  /* BIG COMBO */
    [WHEEL_COMBO_P0 + 14] = {{YVIB(2, 90), YLVL(84)}},                      /* FUZZ ORGAN */
    [WHEEL_COMBO_P0 + 15] = {{YVIB(3, 86), YLVL(109)}},                      /* SPY THEME */
    [WHEEL_COMBO_P0 + 16] = {{YVIB(2, 92), YLVL(99)}},                     /* TEX MEX */
    [WHEEL_COMBO_P0 + 17] = {{YVIB(1, 86), YLVL(103)}},                     /* BALLAD ORG */
    [WHEEL_COMBO_P0 + 18] = {{YLVL(88)}},                                  /* DUB SKANK */
    [WHEEL_COMBO_P0 + 19] = {{YLVL(94)}},                                  /* MOD ORGAN */
    [WHEEL_COMBO_P0 + 20] = {{YVIB(5, 96), YLVL(96)}},                     /* CARNIVAL */
    [WHEEL_COMBO_P0 + 21] = {{YVIB(2, 92), YLVL(85)}},                      /* DRIVE SOLO */
    [WHEEL_COMBO_P0 + 22] = {{YVIB(3, 94), YLVL(100)}},                      /* PSYCH LEAD */
    [WHEEL_COMBO_P0 + 23] = {{P_TRANS + 1, -12, YLVL(86)}},                /* LO BASS */
};
#undef YVIB
#undef YLVL
#endif

#if FELUCCA_JUNO
/* a sound of before to the organ's own tabs: the registration as the voices nearest to it, its bars added as they say, its
 * vibrato and its percussion as the switches; its level and its effects stay; no rotary (JJ, 26-Dec) */
/* only what the original has (JJ, 26-Dec): a key is a contact, on and off at once (no envelope; the 8 of RELEASE is a cut
 * with no click), every key sounds, nothing moves the volume or glides, no chorus (QA Y992-1: a sound of before had it, with no knob) */
static void fisa_only(int16_t *p)
{
    p[P_ATK] = 0, p[P_DEC] = 64, p[P_SUS] = 127, p[P_REL] = 8;
    p[P_VOICE] = V_POLY;
    p[P_LD_AMP] = p[P_LD_PIT] = p[P_GLIDE] = p[P_SPRD] = p[P_CHOR] = p[P_E7] = 0;
    p[TONE_LAW] = 3;
}
static void fisa_up(int16_t *p)
{
    enum { B16 = 1, S16 = 2, F8 = 4, O8 = 8, T8 = 16, S8 = 32, F4 = 64, S4 = 128, Q = 256, BR = 512 };
    static const uint16_t REG[8] = {F8, F8 | F4 | Q, S8 | F4, O8 | T8, B16 | F8 | T8 | S8 | F4 | Q, B16 | F8, F8 | O8 | S8 | Q, B16 | F8 | F4};
    uint32_t r = (uint32_t)p[P_E0], x;
    if (p[TONE_LAW] == 3)
        return;
    if (p[TONE_LAW] == 2) {
        fisa_only(p);
        return;
    }
    x = REG[r >= DRW_COMBO && r < DRW_NREG ? r - DRW_COMBO : r % 8u];
    x |= (p[P_E1] > 0 ? B16 : 0) | (p[P_E2] > 0 ? F4 : 0) | (p[P_E3] > 0 ? Q | BR : 0);
    p[FS_TAB] = (int16_t)(x & 127u), p[FS_TAB2] = (int16_t)(x >> 7);
    p[FS_BOO] = p[P_E6] > 80 ? 2 : 0;
    p[FS_VIB] = (int16_t)(p[P_LD_PIT] ? 4 | (p[P_LRATE] >= 92) | (p[P_LD_PIT] > 2) << 1 : 1);
    p[FS_PER] = (int16_t)(p[P_E4] ? 3 : 0);
    p[FS_BAS] = 2, p[FS_BVOL] = 90, p[FS_VSPD] = 64, p[FS_PLEV] = 80;
    p[P_E4] = p[P_E5] = p[P_E6] = 0;
    fisa_only(p);
}
/* the factory sounds' own tabs, each unlike the others (fisa_up's eight registrations left 18 pairs of them alike, JJ):
 * the VOICES (B16 S16 F8 O8 T8 S8 F4 S4 Q BR, bit 0 on), the BOOSTERS, VIBRATO, PERCUSSION, BASS (FS_*) */
static const struct { uint16_t tab; uint8_t boo, vib, per, bas; } FISA_F[24] = {
    {116, 0, 5, 0, 0},            /* GARAGE ORG */
    {160, 0, 0, 0, 0},            /* SKA ORGAN */
    {12, 0, 4, 0, 0},             /* SURF ORGAN */
    {292, 32, 7, 0, 0},           /* PSYCH ORG */
    {36, 0, 4, 0, 0},             /* 60S COMBO */
    {324, 0, 5, 0, 0},            /* COMBO ORG */
    {1, 0, 0, 0, 3},              /* COMBO BASS */
    {5, 0, 4, 0, 0},              /* MELLOW TAB */
    {511, 0, 5, 0, 0},            /* FULL COMBO */
    {8, 0, 6, 0, 0},              /* SOLO REED */
    {896, 0, 0, 0, 0},            /* BRIGHT TAB */
    {68, 0, 0, 3, 0},             /* PERC COMBO */
    {6, 0, 0, 0, 0},              /* OBOE FLUTE */
    {85, 0, 0, 0, 0},             /* BIG COMBO */
    {48, 16, 5, 0, 0},            /* FUZZ ORGAN */
    {10, 0, 6, 0, 0},             /* SPY THEME */
    {404, 0, 5, 0, 0},            /* TEX MEX */
    {70, 0, 4, 0, 0},             /* BALLAD ORG */
    {132, 0, 0, 2, 0},            /* DUB SKANK */
    {352, 0, 0, 3, 0},            /* MOD ORGAN */
    {964, 0, 7, 0, 0},            /* CARNIVAL */
    {16, 6, 5, 0, 0},             /* DRIVE SOLO */
    {280, 32, 7, 0, 0},           /* PSYCH LEAD */
    {3, 1, 0, 0, 5},              /* LO BASS */
};
static void fisa_factory(int16_t *p, uint32_t pi)
{
    if (pi - WHEEL_COMBO_P0 >= 24u)
        return;
    pi -= WHEEL_COMBO_P0;
    p[FS_TAB] = (int16_t)(FISA_F[pi].tab & 127u), p[FS_TAB2] = (int16_t)(FISA_F[pi].tab >> 7);
    p[FS_BOO] = FISA_F[pi].boo, p[FS_VIB] = FISA_F[pi].vib, p[FS_PER] = FISA_F[pi].per;
    p[FS_BAS] = (int16_t)(FISA_F[pi].bas ? FISA_F[pi].bas : 2);
    p[P_CHOR] = 0;                      /* (JJ: nothing that moves from side to side, as the original) */
}
#endif

static const engine_t ENG_WHEEL = {
    .name = "WHEEL",
    .page_title = {"BARS", "TONE"},
    .edit = {
        {"REG", F_ENUM, 0, DRW_NREG - 1u, 4, N_YEI_REG, 0},   /* (LIVEnPERF after 1.2.3: + COMBO) */
        {"SUB", F_INT, -8, 8, 0, 0, 0},
        {"BODY", F_INT, -8, 8, 0, 0, 0},
        {"TOP", F_INT, -8, 8, 0, 0, 0},
        {"PERC", F_ENUM, 0, 6, 0, N_YEI_PERC, 0},
        {"CLICK", F_PCT, 0, 127, 40, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"ROTR", F_ENUM, 0, 2, 1, N_DRW_ROTR, 0},
    },
    .presets = WHEEL_PRESETS,
    .npresets = NELEM(WHEEL_PRESETS),
    .knob = {P_E0, P_E4, P_E6, P_E7},
#if FELUCCA_JUNO
    .note_on = fisa_note_on,
    .render = fisa_render,
    .mem = sizeof(fisa_part_t),
#else
    .note_on = organ_note_on,
    .render = organ_render,
    .block = organ_block,
#endif
};
