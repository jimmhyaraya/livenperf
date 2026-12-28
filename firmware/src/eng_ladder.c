/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-MINI (LADDER, number 12; LIVEnPERF 1.1's own until 2.5): since 2.6 the J Edition's, shared/engines/je_mini.c: its
 * values here, the pages, the factory sounds, a USER sound of before made this engine's. */
#define MINI_WAV1 P_E0
#define MINI_WAV2 P_E1
#define MINI_DTN P_E2
#define MINI_OSC2 P_E3
#define MINI_OSC3 P_E4
#define MINI_CUT P_E5
#define MINI_EMPH P_E6
#define MINI_DRV P_E7
#define MINI_O3 P_X0             /* 0..15 (WAV3) */
#define MINI_PW P_X1
#define MINI_TRK P_X2            /* 0..3 */
#define MINI_FATK P_X8           /* ENV FLT */
#define MINI_FDEC P_X9
#define MINI_FSUS P_X10
#define MINI_O3_V(p) ((p)[MINI_O3] + 1)
#define MINI_TRK_V(p) ((p)[MINI_TRK] + 1)
#define MINI_WAS(t, id) pe_was(t, id)
#ifndef LNP_VEL_SMK                    /* (as voice.c, included after this file: tests/undef.sh) */
#define LNP_VEL_SMK BOARD_SMK37
#endif
#if LNP_VEL_SMK                  /* voice.c's accent (its m.cutoff) */
static uint32_t lnp_vel_played(const track_t *t, const voice_t *v);
static int32_t mini_accent(const track_t *t, const voice_t *v, int32_t e)
{
    int32_t pv = (int32_t)lnp_vel_played(t, v);
    return pv > 64 ? (e * 24 * (pv - 64)) / (63 << 7) : 0;
}
#define MINI_ACCENT(t, v, e) mini_accent(t, v, e)
#else
#define MINI_ACCENT(t, v, e) ((v)->vel > 110 ? ((e) * 24) >> 7 : 0)
#endif
#include "../../shared/engines/je_mini.c"

static const char *const N_MINI_O3[] = {"SAW-12", "TRI-12", "SQR-12", "PLS-12", "SAW", "TRI", "SQR", "PLS",
                                        "SAW+7", "TRI+7", "SQR+7", "PLS+7", "SAW+12", "TRI+12", "SQR+12", "PLS+12"};
static const char *const N_MINI_TRK[] = {"OFF", "1/3", "2/3", "1/1"};
enum { LADDER_NX = 11 };                 /* how many P_X it has */
static const param_desc_t MINI_X[LADDER_NX] = {
    {"WAV3", F_ENUM, 0, 15, 0, N_MINI_O3, 0},
    {"PW", F_PW, 0, 63, 0, 0, "\016"},
    {"TRK", F_ENUM, 0, 3, 1, N_MINI_TRK, 0},
    [8] = {"ATK", F_TIME, 0, 127, 0, 0, 0},
    [9] = {"DEC", F_TIME, 0, 127, 80, 0, 0},
    [10] = {"SUS", F_PCT, 0, 127, 40, 0, 0},
};

/* The J Edition's sounds (its eng_ladder.c 0.6.4: the basses close while the note holds, the brass opens after the volume),
 * dry (UX's list: no delay, no reverb); 0..11 are 2.5's numbers, the banks'
 * (what was there: in brackets where it is another sound). GLIDE by this host's law (voice.c): the same ms */
static const preset_t LADDER_PRESETS[] = {
    /* name, {WAVE, WAV2, DTN, OSC2, OSC3, CUT, EMPH, DRV}, {A D S R}, CONTOUR, mono */
    {"THICK BASS", {0, 0, 6, 100, 100, 61, 32, 28}, {0, 80, 104, 24}, 22, 1, FX(0, 0, 0, 0), XP(P_GLIDE + 1, 46, P_TRANS + 1, -24)},
    {"FIFTH LEAD", {0, 4, 0, 100, 0, 91, 44, 24}, {2, 80, 110, 30}, 7, 1, FX(0, 0, 0, 0), XP(P_GLIDE + 1, 58)},   /* (MINI LEAD) */
    {"FAT BRASS", {0, 0, 12, 127, 60, 46, 31, 30}, {14, 80, 100, 34}, 24, 0, FX(0, 20, 0, 0)},   /* (2.5's, not listed: ui.c) */
    {"INIT", {0, 0, 8, 100, 0, 70, 30, 8}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    {"ACID BASS", {0, 0, 0, 100, 0, 51, 100, 30}, {0, 70, 80, 14}, 32, 1, FX(0, 0, 0, 0), XP(P_GLIDE + 1, 57, P_TRANS + 1, -12)},   /* (PEDAL BASS) */
    {"SNAP FUNK", {3, 2, 4, 100, 0, 55, 52, 24}, {0, 66, 74, 16}, 34, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -24)},   /* (RUBBER BAS) */
    {"BOUNCE BAS", {2, 0, 5, 100, 70, 57, 42, 26}, {0, 70, 84, 16}, 28, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -24)},   /* (not listed: ui.c) */
    {"PROG LEAD", {0, 0, 10, 120, 90, 85, 48, 30}, {4, 80, 110, 40}, 10, 1, FX(0, 0, 0, 0), XP(P_GLIDE + 1, 64)},
    {"TRI LEAD", {1, 1, 3, 100, 0, 75, 34, 4}, {6, 80, 110, 40}, 4, 1, FX(0, 0, 0, 0), XP(P_GLIDE + 1, 58)},
    {"WHISTLE", {1, 1, 0, 0, 0, 44, 118, 0}, {6, 80, 120, 40}, 5, 1, FX(0, 0, 0, 0),   /* (SOFT LEAD) */
     XP(P_GLIDE + 1, 62, P_LD_PIT + 1, 1, P_LRATE + 1, 90)},
    {"SWEEP PAD", {0, 0, 14, 127, 0, 56, 56, 10}, {80, 100, 110, 90}, 18, 0, FX(0, 20, 0, 0)},
    {"FAT STAB", {0, 0, 12, 127, 80, 55, 28, 18}, {0, 84, 40, 24}, 31, 0, FX(0, 10, 0, 0)},
    {"TINE BELL", {2, 18, 0, 90, 0, 83, 18, 0}, {0, 80, 0, 72}, 14, 0, FX(0, 20, 0, 0)},
    {"HOLLOW PAD", {1, 9, 8, 100, 0, 61, 28, 4}, {70, 100, 110, 90}, 6, 0, FX(0, 40, 0, 0), XP(P_LD_FLT + 1, 6, P_LRATE + 1, 50)},
};
#define O3(w, iv) ((w) + 4 * (iv))   /* SAW TRI SQR PLS; -12 0 +7 +12 */
#define MX(fa, fd, fs, trk, o3) {o3, 38, trk, [8] = fa, fd, fs}   /* (PW 38: 28.6 %) */
static const int8_t LADDER_X[][LADDER_NX] = {
    MX(0, 78, 30, 1, O3(0, 0)), MX(0, 84, 50, 2, O3(0, 0)), MX(14, 80, 100, 1, O3(0, 0)), MX(0, 84, 40, 1, O3(0, 0)),
    MX(0, 68, 10, 1, O3(0, 0)), MX(0, 72, 15, 1, O3(2, 0)), MX(0, 68, 20, 1, O3(0, 0)), MX(0, 88, 60, 2, O3(0, 1)),
    MX(0, 84, 60, 2, O3(1, 0)), MX(0, 66, 0, 3, O3(1, 0)), MX(108, 114, 30, 1, O3(0, 0)), MX(0, 80, 20, 1, O3(0, 0)),
    MX(0, 84, 0, 2, O3(2, 0)), MX(98, 110, 40, 1, O3(1, 0)),
};
#undef MX
#undef O3
_Static_assert(NELEM(LADDER_X) == NELEM(LADDER_PRESETS), "J-MINI: a row of its own values a preset");

/* a USER sound of LIVEnPERF 1.1 .. 2.5's ladder. CUT and the steps are the same; the rest as near as it gets:
 *   the feedback: held 5 % under where it sang, a sample late (eng_lad4.c lad_k), so by its share of it (here 4.0 sings)
 *   the square and the pulse were half as high: the other oscillators and DRV by it, oscillator 1's waves told apart
 *   the filter's envelope was the volume's, 63 steps at the most; tracking 21 %; oscillator 3 an octave down, 2's wave
 *   what EMPH gave back of the low end, and what DRV cannot go under: in the level (TRIM) */
UI_SMALL static void ladder_from25(int16_t *p)
{
    uint32_t w1 = (uint32_t)p[P_E0] & 3u, w2 = (uint32_t)p[P_E1] & 3u;
    int32_t c = clamp(p[P_E5] + ((p[P_ED_FLT] * p[P_SUS]) >> 7), 0, 127), k = p[P_E6] * 15900 / 127, trim = p[P_ED_FX];
    int32_t gk = lad_gk(c << 8), ks = LAD_KM[gk >> 12], g1 = w1 >= 2u ? 2 : 1, h2 = w2 >= 2u ? 1 : 2;
    k = lad_k(k, gk);
    trim += ((k * 4) >> 12) - ((k >> 6) * (k >> 6) >> 14);            /* 40 log10(1 + k / 4), 1/2 dB */
    p[P_E6] = (int16_t)(k * 115 / ks);
    p[P_E3] = (int16_t)clamp(p[P_E3] * g1 * h2 / 2, 0, 127);
    p[P_E4] = (int16_t)clamp(p[P_E4] * g1 * h2 / 2, 0, 127);
    if (g1 == 2) {
        if (p[P_E7] < 26)
            trim -= (26 - p[P_E7]) * 8 / 26;
        p[P_E7] = (int16_t)clamp((p[P_E7] - 26) / 2, 0, 127);
    }
    p[P_ED_FX] = (int16_t)clamp(trim, -64, 63);
    p[P_ED_FLT] = (int16_t)(p[P_ED_FLT] * 35 / 64);                   /* (116 steps at 63, not 63) */
    p[P_ED_SHP] = (int16_t)(p[P_ED_SHP] * 11 / 32);                   /* (the width's scale: 95088 a step, not 32768) */
    p[P_LD_SHP] = (int16_t)(p[P_LD_SHP] * 11 / 32);
    p[MINI_O3] = (int16_t)w2;
    p[MINI_PW] = 0;
    p[MINI_TRK] = 1;
    p[MINI_FATK] = p[P_ATK], p[MINI_FDEC] = p[P_DEC], p[MINI_FSUS] = p[P_SUS];
}

static void ladder_spread(track_t *t, voice_t *v, uint32_t r)
{
    v->ph[0] += r;
    v->ph[1] += uni_turns(r, v->pitch16, t->p[MINI_DTN] * 16 / 100);
    v->ph[2] += r >> 1;
}

/* (2.7) the panel, from the shared list (lnp_panel.h) */
static const synpanel_t LADDER_PANEL = {
#define JE_PANEL_LIST "../../shared/engines/je_mini_panel.h"
#include "lnp_panel.h"
};
static const engine_t ENG_LADDER = {
    "J-MINI", {"OSC", "MIX+FLT"},
    {
        {"WAVE", F_ENUM, 0, 3, 0, N_LADDER_WAVE, 0},
        {"WAV2", F_ENUM, 0, 23, 0, N_LADDER_WAV2, 0},
        {"DTN", F_INT, 0, 127, 8, 0, "ct"},
        {"OSC2", F_PCT, 0, 127, 100, 0, 0},
        {"OSC3", F_PCT, 0, 127, 0, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"EMPH", F_PCT, 0, 127, 30, 0, 0},
        {"DRV", F_PCT, 0, 127, 20, 0, 0},
    },
    LADDER_PRESETS, NELEM(LADDER_PRESETS), 1, mini_note_on, mini_render,
    0xFC60, {P_E5, P_E6, P_ATK, P_REL}, 0, 0, 0,
    .spread = ladder_spread,
    .xedit = MINI_X, .xn = LADDER_NX, .xpre = LADDER_X[0], .from25 = ladder_from25, .xtitle = {"OSC 3"},
    .panel = &LADDER_PANEL,
};
