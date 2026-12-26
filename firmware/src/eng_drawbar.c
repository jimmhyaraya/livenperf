/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Copyright (C) 2026 Jimmhy Araya */
/* (2.6) the organ (shared/engines/je_organ.c, the J Edition's) as two engines with one code: J-B3 (7, DRAWBAR's number:
 * REG 0..15, the tonewheel registrations) and J-FISA (29: REG's eight are the combo organ's, 16..23 in the engine).
 *
 * Before 2.6 engine 7 had the 24. What is stored keeps saying so, so 2.5 still plays it: a USER record of J-FISA is
 * engine 7 with REG 16..23 (upreset.c up_eng, up_pack), a bank's place on one of the seven combo presets of then is
 * engine 7, preset 9..15 (lnp_parts.c lnp_fac_live, lnp_fac_keep). They are read as J-FISA's; nothing is rewritten.
 * J-B3 plays the J Edition 0.6.5's one generator, 2.5's sounds too; J-FISA is 2.5's COMBO as it was.
 * J-B3's presets 9..15 are therefore J-FISA's first seven, never listed nor given to others: new ones from 16 on. */
#define ENGI_DRAWBAR 7u                 /* ENGINES[] (engines.c) */
#define ORG_FAC0 9u                     /* J-B3's presets ORG_FAC0 .. + ORG_NFAC - 1: J-FISA's 0 .. */
#define ORG_NFAC 7u
#if LNP_FISA
#define ORG_IS(e) ((e) == ENGI_DRAWBAR || (e) == ENGI_FISA)
#define ORG_ENG(t) ((t)->engine == ENGI_FISA ? ENGI_FISA : ENGI_DRAWBAR)
#define ORG_REG(t) ((t)->engine != ENGI_FISA ? (uint32_t)(t)->p[P_E0] : ORG_TABS(t) ? 16u : (uint32_t)(t)->p[P_E0] + 16u)
/* (2.7, the pads' ENGINE mode) J-FISA's REG past its eight registrations: 7 + the tabs that are on, 1..31 */
#define ORG_TABS(t) ((t)->engine == ENGI_FISA && (t)->p[P_E0] > 7 ? ((uint32_t)(t)->p[P_E0] - 7u) & 31u : 0u)
#define ORG_NREG_FISA 39u
#define ORG_NREG_B3 16u
#else
#define ORG_IS(e) ((e) == ENGI_DRAWBAR)
#define ORG_ENG(t) ENGI_DRAWBAR
#define ORG_REG(t) ((uint32_t)(t)->p[P_E0])
#define ORG_NREG_B3 24u
#endif
#define ORG_SUB P_E1
#define ORG_BODY P_E2
#define ORG_TOP P_E3
#define ORG_PERC P_E4
#define ORG_CLICK P_E5
#define ORG_DRIVE P_E6
#define ORG_ROT P_E7
#define ORG_UNISON(t) ((t)->p[P_VOICE] == V_UNISON)
#define ORGAN_STEREO 1                  /* (eng_bbd.c lnp_side_of) */
#define ORGAN_MEM(t) ((organ_part_t *)eng_arena_of(t, ORG_ENG(t)))   /* the part's own: the two cores render parts at once */
#include "../../shared/engines/je_organ.c"
/* (voice.c) t plays the tonewheels: LFO > PITCH is their vibrato scanner's, 8.8 cents a step (18.75 elsewhere) */
static inline int lnp_b3_law(const track_t *t) { return t->engine == ENGI_DRAWBAR && ORG_REG(t) < DRW_COMBO; }

/* a factory sound (e, p) as stored -> as it is now (1: it moved), and back */
static int org_fac_live(uint32_t *e, uint32_t *p)
{
    if (!LNP_FISA || *e != ENGI_DRAWBAR || *p - ORG_FAC0 >= ORG_NFAC)
        return 0;
    *e = ENGI_FISA, *p -= ORG_FAC0;
    return 1;
}
static void org_fac_keep(uint8_t *e, uint8_t *p)
{
    if (LNP_FISA && *e == ENGI_FISA && *p < ORG_NFAC)
        *e = ENGI_DRAWBAR, *p = (uint8_t)(*p + ORG_FAC0);
}
/* a sound's values with a combo registration on engine 7 -> J-FISA's (1), and back */
static int org_reg_live(uint32_t e, int32_t reg) { return LNP_FISA && e == ENGI_DRAWBAR && reg >= 16 && reg < 16 + 39; }

/* {REG, SUB, BODY, TOP, PERC, CLICK, DRIVE, ROTR}, {A D S R}, fenv, mono; REG of a combo: ORG_C(0..7) */
#define ORG_COMBO7 \
    {"COMBO ORG", {ORG_C(1), 0, 0, 0, 0, 20, 0, 0}, {0, 64, 127, 30}, 0, 0, FX(0, 0, 0, 5), XP(P_LD_PIT + 1, 2, P_LRATE + 1, 90)}, \
    {"GARAGE ORG", {ORG_C(4), 0, 0, 0, 0, 40, 60, 0}, {0, 64, 127, 30}, 0, 0, FX(20, 0, 0, 0), XP(P_LD_PIT + 1, 2, P_LRATE + 1, 90)}, \
    {"SKA ORGAN", {ORG_C(2), 0, 0, 0, 0, 30, 10, 0}, {0, 70, 40, 20}, 0, 0, FX(0, 0, 0, 0)}, \
    {"SURF ORGAN", {ORG_C(3), 0, 0, 0, 0, 20, 0, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 9, 14)}, \
    {"PSYCH ORG", {ORG_C(6), 0, 0, 0, 0, 30, 30, 2}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 5), XP(P_LD_PIT + 1, 3, P_LRATE + 1, 94)}, \
    {"60S COMBO", {ORG_C(0), 0, 0, 0, 0, 10, 0, 0}, {0, 64, 127, 30}, 0, 0, FX(0, 0, 0, 5), XP(P_LD_PIT + 1, 2, P_LRATE + 1, 90)}, \
    {"COMBO BASS", {ORG_C(5), 0, 0, 0, 0, 30, 20, 0}, {0, 64, 127, 16}, 0, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -12)},
/* (2.6) the LFO at the vibrato scanner's speed, 6.87 Hz: LFO > PITCH 3 is its V3 (voice.c) */
#define B3_VIB XP(P_LRATE + 1, 94)
static const preset_t DRAWBAR_PRESETS[] = {
    {"SOUL ORGAN", {3, 0, 0, 0, 0, 25, 10, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 5), B3_VIB},
    {"GOSPEL", {6, 0, 0, 0, 1, 60, 40, 2}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 5), B3_VIB},
    {"JAZZ ORGAN", {4, 0, 0, 0, 2, 50, 8, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 5), B3_VIB},
    {"DIRTY B3", {5, 0, 0, 0, 0, 60, 90, 2}, {0, 64, 127, 40}, 0, 0, FX(30, 0, 0, 5), B3_VIB},
    {"HOUSE ORGN", {13, 2, 0, 1, 1, 80, 22, 0}, {0, 60, 96, 22}, 0, 0, FX(0, 10, 0, 5), B3_VIB},
    {"ROCK ORGAN", {7, 0, 0, 0, 0, 50, 80, 2}, {0, 64, 127, 40}, 0, 0, FX(20, 0, 0, 5), B3_VIB},
    {"CHAPEL", {12, 0, 0, 0, 0, 10, 0, 1}, {20, 64, 127, 60}, 0, 0, FX(0, 0, 0, 12), B3_VIB},
    {"REGGAE ORG", {2, 0, 0, 0, 0, 60, 10, 0}, {0, 52, 0, 24}, 0, 0, FX(0, 0, 0, 0), B3_VIB},
    {"INIT", {4, 0, 0, 0, 0, 40, 0, 1}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0), B3_VIB},   /* (LIVEnPERF 1.1, Jim: INIT, the engine as it starts) */
#define ORG_C(r) (16 + (r))
    ORG_COMBO7   /* 9 .. 15: J-FISA's (above) */
#undef ORG_C
    /* (2.6) the J Edition's (eng_tone.c) */
    {"FULL ORGAN", {15, 0, 0, 0, 0, 30, 20, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 8), B3_VIB},
    {"SOFT FLUTE", {1, 0, -2, 0, 0, 10, 0, 1}, {0, 64, 127, 55}, 0, 0, FX(0, 10, 0, 12), B3_VIB},
    {"SLOW PERC", {3, 0, 0, 0, 6, 30, 0, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 5), B3_VIB},
    /* the pedals, an octave under the keys: 8' 4' there, its lowest octave the complex tones */
    {"ORGAN BASS", {1, 0, 4, 0, 0, 30, 0, 0}, {0, 64, 127, 16}, 0, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -12, P_LRATE + 1, 94)},
    {"GRIT ORGAN", {7, 1, 0, 1, 0, 70, 110, 2}, {0, 64, 127, 35}, 0, 0, FX(40, 0, 0, 5), B3_VIB},
};
#if LNP_FISA
static const preset_t FISA_PRESETS[] = {
#define ORG_C(r) (r)
    ORG_COMBO7
    /* (2.6) the J Edition's (eng_wheel.c, group O) */
    {"MELLOW TAB", {ORG_C(7), 0, 0, 0, 0, 10, 0, 0}, {4, 64, 127, 50}, 0, 0, FX(0, 10, 0, 10), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 88)},
    {"FULL COMBO", {ORG_C(4), 0, 1, 1, 0, 30, 20, 0}, {0, 64, 127, 35}, 0, 0, FX(0, 0, 0, 5), XP(P_LD_PIT + 1, 2, P_LRATE + 1, 90)},
    {"SOLO REED", {ORG_C(3), 0, 0, 2, 0, 20, 30, 0}, {0, 64, 127, 30}, 0, 1, FX(0, 0, 0, 5), XP(P_LD_PIT + 1, 3, P_LRATE + 1, 92)},
    {"TREM ORGAN", {ORG_C(0), 0, 1, 0, 0, 10, 0, 0}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 8), XP(P_LD_AMP + 1, 50, P_LRATE + 1, 88)},
    {"FUZZ ORGAN", {ORG_C(6), 0, 1, 0, 0, 40, 110, 0}, {0, 64, 127, 30}, 0, 0, FX(40, 0, 0, 5), XP(P_LD_PIT + 1, 2, P_LRATE + 1, 90)},
    {"SPY THEME", {ORG_C(3), 0, 0, 0, 0, 20, 10, 0}, {0, 64, 127, 60}, 0, 0, FX(0, 0, 0, 12), XP(P_LD_PIT + 1, 3, P_LRATE + 1, 86)},
    {"TEX MEX", {ORG_C(4), 0, 0, 1, 0, 40, 40, 0}, {0, 64, 127, 25}, 0, 0, FX(0, 0, 0, 5), XP(P_LD_PIT + 1, 2, P_LRATE + 1, 92)},
    {"CARNIVAL", {ORG_C(1), 0, 0, 1, 0, 20, 0, 0}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 8), XP(P_LD_PIT + 1, 5, P_LRATE + 1, 96)},
    {"INIT", {ORG_C(1), 0, 0, 0, 0, 20, 0, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},   /* (15: its number, as every one's, for good) */
#undef ORG_C
};
#endif

#define ORG_EDIT(names, n, def) { \
        {"REG", F_ENUM, 0, (n) - 1u, def, names, 0}, \
        {"SUB", F_INT, -8, 8, 0, 0, 0}, \
        {"BODY", F_INT, -8, 8, 0, 0, 0}, \
        {"TOP", F_INT, -8, 8, 0, 0, 0}, \
        {"PERC", F_ENUM, 0, 6, 0, N_DRW_PERC, 0}, \
        {"CLICK", F_PCT, 0, 127, 40, 0, 0}, \
        {"DRV", F_PCT, 0, 127, 0, 0, 0}, \
        {"ROTR", F_ENUM, 0, 2, 1, N_DRW_ROTR, 0}, \
    }
/* no filter and no SHAPE in an organ: ENV DEST's and LFO DEST's FLT, SHP have nothing to move (nor the pressure:
 * lnp_smk.c lnp_at_dst) */
static const param_desc_t *organ_cdesc(const track_t *t, uint32_t id)
{
    static const param_desc_t NO = {"--", F_INT, 0, 0, 0, 0, 0};
    (void)t;
    return id == P_ED_FLT || id == P_ED_SHP || id == P_LD_FLT || id == P_LD_SHP ? &NO : 0;
}
/* (2.7) the panel, from the shared list (lnp_panel.h) */
#define ORG_PRESET P_E0
static const synpanel_t DRAWBAR_PANEL = {
#define JE_PANEL_LIST "../../shared/engines/je_b3_panel.h"
#include "lnp_panel.h"
};
static const engine_t ENG_DRAWBAR = {
    "J-B3", {"BARS", "TONE"}, ORG_EDIT(N_DRW_REG, ORG_NREG_B3, 4),
    DRAWBAR_PRESETS, sizeof(DRAWBAR_PRESETS) / sizeof(DRAWBAR_PRESETS[0]), -1, organ_note_on, organ_render,
    0xBC1F, {P_E0, P_E4, P_E6, P_E7}, 0, 0, 0, organ_block, .cdesc = organ_cdesc,
    .panel = &DRAWBAR_PANEL,
};
#if LNP_FISA
/* (2.7) the panel, from the shared list (lnp_panel.h) */
static const synpanel_t FISA_PANEL = {
#define JE_PANEL_LIST "../../shared/engines/je_fisa_panel.h"
#include "lnp_panel.h"
};
#define TB4 "TABS", "TABS", "TABS", "TABS"
static const char *const N_FISA_REG[ORG_NREG_FISA] = {
    "FLUTE", "8 4 2", "STRING", "REED", "FULL", "BASS", "MIX", "SOFT",
    TB4, TB4, TB4, TB4, TB4, TB4, TB4, "TABS", "TABS", "TABS",
};
#undef TB4
/* REG's knob: the eight registrations, and the tabs only while they are what plays */
static const param_desc_t *fisa_desc(const track_t *t, uint32_t i)
{
    static const param_desc_t REG = {"REG", F_ENUM, 0, 7, 1, N_FISA_REG, 0};
    return i == 0u && t->p[P_E0] <= 7 ? &REG : 0;
}
static const engine_t ENG_FISA = {
    "J-FISA", {"TABS", "TONE"}, ORG_EDIT(N_FISA_REG, ORG_NREG_FISA, 1),
    FISA_PRESETS, sizeof(FISA_PRESETS) / sizeof(FISA_PRESETS[0]), -1, organ_note_on, organ_render,
    0xF980, {P_E0, P_E4, P_E6, P_E7}, 0, 0, 0, organ_block, .cdesc = organ_cdesc,
    .panel = &FISA_PANEL, .desc = fisa_desc,
};
#endif
_Static_assert(sizeof(DRAWBAR_PRESETS) / sizeof(DRAWBAR_PRESETS[0]) == ORG_FAC0 + ORG_NFAC + 5u, "J-B3's presets: 9..15 J-FISA's");
