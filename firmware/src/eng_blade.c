/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* BLADE's number (25), J-C80 on screen: since 2.6 the engine it shares with the J Edition (shared/engines/je_c80.c).
 * Here: where its values are, its pages, its sounds, and the USER sounds of the BLADE of before made its own.
 *   EDIT 1 LAYERS  BAL WAV1 WAV2 DTUN     EDIT 2 TOUCH  SLOW TCH CUT RES
 *   EDIT 3 COLOR   HPF PW SINE RING       EDIT 4 RING MOD  SPEED DEPTH HRES --
 *   ENV FLT        ATK DEC START REL      (ENV DEST's FLT: the level its attack reaches)
 * The pressure comes by the sound's AFTERTOUCH (voice.c, P_AT), not by the engine's own touch. */
#define C80_BAL P_E0
#define C80_W1 P_E1
#define C80_W2 P_E2
#define C80_DET P_E3
#define C80_SLOW P_E4
#define C80_VB P_E5
#define C80_BRI P_E6
#define C80_RES P_E7
#define C80_HPF P_X0
#define C80_PW P_X1
#define C80_SIN P_X2
#define C80_RM P_X3
#define C80_RS P_X4
#define C80_RD P_X5
#define C80_HR P_X6
#define C80_FA P_X8
#define C80_FD P_X9
#define C80_IL P_X10
#define C80_FR P_X11
#define C80_RA P_X12
#define C80_RE P_X13
#define C80_AL P_ED_FLT
#define C80_MEM(t) eng_arena_of(t, ENGI_BLADE)
#ifndef C80_TOUCH
#define C80_TOUCH(t) 0
#endif
#ifndef LNP_VEL_SMK                    /* (as voice.c) */
#define LNP_VEL_SMK BOARD_SMK37
#endif
/* the velocity played (UNISON's eight voices hold 36 % of it), and m->cutoff less what voice.c adds with the volume's
 * envelope: ENV > FLT and the accent (this filter has an envelope of its own) */
#if LNP_VEL_SMK
static uint32_t lnp_vel_played(const track_t *t, const voice_t *v);
#define C80_VEL(t, v) lnp_vel_played(t, v)
static inline int32_t blade_accent(const track_t *t, const voice_t *v, const vmod_t *m)
{
    int32_t pv = (int32_t)lnp_vel_played(t, v);
    return pv > 64 ? (m->envq15 * 24 * (pv - 64)) / (63 << 7) : 0;
}
#else
#define C80_VEL(t, v) ((t)->p[P_VOICE] == V_UNISON ? clamp((v)->vel * 100 / 36, 1, 127) : (int32_t)(v)->vel)
static inline int32_t blade_accent(const track_t *t, const voice_t *v, const vmod_t *m)
{
    (void)t;
    return v->vel > 110 ? (m->envq15 * 24) >> 7 : 0;
}
#endif
#define C80_MV(t, v, m) ((m)->cutoff - (((m)->envq15 * (t)->p[P_ED_FLT]) >> 7) - blade_accent(t, v, m))
#include "../../shared/engines/je_c80.c"

static void blade_post(track_t *t, int32_t *out, uint32_t n) { c80_ring(t, out, 0, n); }

/* a USER sound of before 2.6 (BAL WAV1 WAV2 DTUN SLOW TCH CUT RES as they were): the waves went from saw to square, DTUN
 * 0 .. 40 cents. The volume's envelope moved the filters: its times here, on this envelope's scale; this one has no SUS, so
 * CUT is where the sound was held (+ FLT x SUS), the attack level and START that much under it (UX) */
#define BLADE_LVL25 (-8)               /* the old engine was 4 dB (4.2, its nine sounds, LUFS) softer: the trim, 1/2 dB */
UI_SMALL static void blade_from25(int16_t *p)
{
    static const int8_t X[NPX] = {0, 0, 127, 0, 64, 0, 64};
    uint32_t i;
    int32_t d;
    for (i = 0; i < 2u; i++)
        p[P_E1 + i] = p[P_E1 + i] < 43 ? 0 : p[P_E1 + i] < 85 ? 2 : 1;      /* SAW, S+P, PLS */
    p[P_E3] = (int16_t)((p[P_E3] * 317 + 500) / 1000);
    for (i = 0; i < NPX; i++)
        p[P_X0 + i] = X[i];
    p[P_X8] = (int16_t)clamp((p[P_ATK] * 127 + 47) / 95, 0, 127);
    p[P_X9] = (int16_t)clamp(((p[P_DEC] - 32) * 127 + 47) / 95, 0, 127);
    p[P_X11] = (int16_t)clamp(((p[P_REL] - 32) * 127 + 47) / 95, 0, 127);
    d = p[P_ED_FLT] * p[P_SUS] / 127;
    d = clamp(p[P_E6] + d, 0, 127) - p[P_E6];
    p[P_E6] = (int16_t)(p[P_E6] + d);
    p[P_ED_FLT] = (int16_t)(p[P_ED_FLT] - d);
    p[P_X10] = (int16_t)clamp(-d, -64, 63);
    p[P_ED_FX] = (int16_t)clamp(p[P_ED_FX] + BLADE_LVL25, -64, 63);
}

static const preset_t BLADE_PRESETS[] = {
    /* name, {BAL, WAV1, WAV2, DTUN, SLOW, TCH, CUT, RES}, {A D S R}, the filter's attack level, mono
     * (WAV: 0 SAW, 1 PLS, 2 S+P, 3 SIN, 4 S+SI, 5 P+SI, 6 ALL). UX's list of the J Edition's (its eng_dual.c, 0.6.5; no
     * delay, no reverb), the nearest one at each of 2.5's numbers: FILM BRASS, BLADE PAD,
     * SWELL BRSS, DARK STRNG, SYNC HORNS, HOLLOW PAD, SOLO BRASS, EPIC CHORD, INIT; GLIDE: ours for its ms an octave */
    {"DUAL BRASS", {64, 0, 0, 7, 0, 50, 70, 26}, {30, 84, 112, 64}, 22, 0, FX(0, 20, 0, 0)},
    {"DARK SWEEP", {64, 0, 2, 16, 0, 30, 36, 80}, {40, 118, 110, 96}, 44, 0, FX(0, 30, 0, 0), XP(P_LD_FLT + 1, 10, P_LRATE + 1, 30)},
    {"BRASS RISE", {64, 0, 2, 9, 0, 40, 64, 30}, {50, 100, 116, 82}, 26, 0, FX(0, 24, 0, 0), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 80)},
    {"DUAL STRNG", {64, 0, 0, 14, 0, 25, 66, 10}, {56, 90, 120, 76}, 6, 0, FX(0, 40, 0, 0), XP(P_LD_SHP + 1, 20)},
    {"SYNC HORNS", {50, 0, 0, 6, 20, 80, 91, 40}, {4, 90, 100, 40}, 9, 0, FX(0, 10, 0, 0)},   /* (2.5's, not listed: ui.c) */
    {"GLASS PAD", {72, 3, 1, 9, 0, 30, 76, 40}, {60, 96, 112, 90}, 16, 0, FX(0, 30, 0, 0)},
    {"TOUCH LEAD", {64, 0, 1, 6, 0, 60, 66, 36}, {4, 80, 116, 44}, 18, 1, FX(0, 10, 0, 0), XP(P_GLIDE + 1, 57)},
    {"EPIC CHORD", {64, 0, 0, 16, 50, 50, 87, 10}, {10, 90, 110, 70}, 3, 0, FX(0, 30, 0, 0)},   /* (2.5's, not listed: ui.c) */
    {"INIT", {64, 0, 0, 7, 0, 0, 70, 10}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    {"CHIME KEYS", {56, 5, 3, 31, 0, 50, 70, 26}, {0, 88, 20, 70}, 32, 0, FX(0, 20, 0, 0)},
    {"SINE LEAD", {48, 3, 4, 4, 0, 40, 54, 14}, {6, 80, 120, 40}, 8, 1, FX(0, 20, 0, 0), XP(P_LD_PIT + 1, 2, P_LRATE + 1, 84, P_GLIDE + 1, 54)},
    {"PLUCK HARP", {60, 0, 3, 7, 0, 50, 52, 28}, {0, 84, 0, 80}, 48, 0, FX(0, 20, 0, 0)},
    {"SOFT BELLS", {64, 3, 4, 50, 0, 50, 84, 16}, {0, 96, 0, 92}, 20, 0, FX(0, 20, 0, 0)},
    {"RISE TIDE", {64, 2, 0, 10, 0, 30, 56, 76}, {90, 118, 124, 100}, 14, 0, FX(0, 30, 0, 0)},
    {"FILM BASS", {64, 0, 1, 8, 0, 50, 71, 36}, {0, 64, 90, 24}, 50, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -12)},
    {"AIR CHOIR", {64, 5, 3, 6, 0, 20, 50, 70}, {70, 100, 118, 84}, 6, 0, FX(0, 40, 0, 0), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 70)},
    {"DUAL PIANO", {50, 4, 3, 8, 0, 60, 58, 14}, {0, 90, 30, 60}, 38, 0, FX(0, 30, 0, 0)},
    {"PWM ENS", {64, 1, 1, 8, 0, 25, 64, 14}, {50, 90, 120, 80}, 5, 0, FX(0, 36, 0, 0), XP(P_LD_SHP + 1, 40, P_LRATE + 1, 60)},
};
enum { BLADE_NX = 14 };                 /* how many P_X it has */
static const int8_t BLADE_X[NELEM(BLADE_PRESETS)][BLADE_NX] = {
    /* HPF PW SINE RING  SPEED DEPTH HRES --  F-ATK F-DEC START F-REL  R-ATK R-DEC */
    {6, 0, 100, 0, 64, 0, 44, 0, 78, 88, -30, 72, 0, 90},          /* DUAL BRASS */
    {4, 0, 100, 0, 64, 0, 10, 0, 122, 118, -10, 104, 0, 90},       /* DARK SWEEP */
    {8, 0, 100, 0, 64, 0, 44, 0, 114, 100, -40, 84, 0, 90},        /* BRASS RISE */
    {30, 0, 100, 0, 64, 0, 64, 0, 96, 100, -14, 84, 0, 90},        /* DUAL STRNG */
    {0, 0, 127, 0, 64, 0, 64, 0, 5, 78, -31, 11, 0, 0},            /* SYNC HORNS */
    {40, 0, 90, 0, 64, 0, 84, 0, 90, 96, -10, 92, 0, 90},          /* GLASS PAD */
    {4, 0, 100, 0, 64, 0, 44, 0, 50, 84, -16, 60, 0, 90},          /* TOUCH LEAD */
    {0, 0, 127, 0, 64, 0, 64, 0, 13, 78, -17, 51, 0, 0},           /* EPIC CHORD */
    {0, 0, 127, 0, 64, 0, 64, 0, 0, 70, 0, 60, 0, 90},             /* INIT */
    {20, 0, 100, 0, 64, 0, 60, 0, 0, 80, 0, 74, 0, 90},            /* CHIME KEYS */
    {0, 0, 110, 0, 64, 0, 64, 0, 40, 80, 0, 60, 0, 90},            /* SINE LEAD */
    {12, 0, 90, 0, 64, 0, 60, 0, 0, 66, 0, 84, 0, 90},             /* PLUCK HARP */
    {30, 0, 100, 0, 64, 0, 64, 0, 0, 90, 0, 96, 0, 90},            /* SOFT BELLS */
    {8, 0, 100, 0, 64, 0, 10, 0, 127, 112, -50, 104, 0, 90},       /* RISE TIDE */
    {0, 0, 100, 0, 64, 0, 34, 0, 0, 66, 0, 40, 0, 90},             /* FILM BASS */
    {44, 0, 60, 0, 64, 0, 40, 0, 100, 100, -6, 90, 0, 90},         /* AIR CHOIR */
    {12, 0, 90, 0, 64, 0, 60, 0, 0, 78, 0, 66, 0, 90},             /* DUAL PIANO */
    {20, 0, 100, 0, 64, 0, 64, 0, 92, 96, -12, 84, 0, 90},         /* PWM ENS */
};
static const param_desc_t BLADE_XD[BLADE_NX] = {
    {"HPF", F_CUTOFF, 0, 127, 0, 0, 0},
    {"PW", F_PW, -64, 63, 0, 0, "\076"},
    {"SINE", F_PCT, 0, 127, 127, 0, 0},
    {"RING", F_PCT, 0, 127, 0, 0, 0},
    {"SPEED", F_PCT, 0, 127, 64, 0, 0},
    {"DEPTH", F_PCT, 0, 127, 0, 0, 0},
    {"HRES", F_PCT, 0, 127, 64, 0, 0},
    {0},
    {"ATK", F_PCT, 0, 127, 0, 0, 0},                               /* (1 ms .. 1 s; DEC, REL 10 ms .. 10 s: not ENV's times) */
    {"DEC", F_PCT, 0, 127, 70, 0, 0},
    {"START", F_BIPCT, -64, 63, 0, 0, 0},
    {"REL", F_PCT, 0, 127, 60, 0, 0},
    {"R ATK", F_PCT, 0, 127, 0, 0, 0},                             /* (the ring modulator's envelope: on no page) */
    {"R DEC", F_PCT, 0, 127, 90, 0, 0},
};
/* where a USER record keeps P_X12..: ANALOG's TYPE, and the mix's two, which a sound never brings (ui.c param_kept) */
static const uint8_t BLADE_XAT[12] = {P_FTYPE, P_PAN, P_LEVEL, P_LEVEL, P_LEVEL, P_LEVEL, P_LEVEL, P_LEVEL, P_LEVEL,
                                      P_LEVEL, P_LEVEL, P_LEVEL};   /* (X14..: none, 0) */

/* (2.7) the panel, from the shared list (lnp_panel.h) */
static const synpanel_t BLADE_PANEL = {
#define JE_PANEL_LIST "../../shared/engines/je_c80_panel.h"
#include "lnp_panel.h"
};
static const engine_t ENG_BLADE = {
    .name = "J-C80",
    .page_title = {"LAYERS", "TOUCH"},
    .edit = {
        {"BAL", F_PCT, 0, 127, 64, 0, 0},
        {"WAV1", F_ENUM, 0, 6, 0, N_C80_W, 0},
        {"WAV2", F_ENUM, 0, 6, 0, N_C80_W, 0},
        {"DTUN", F_INT, -50, 50, 7, 0, "ct"},
        {"SLOW", F_PCT, 0, 127, 0, 0, 0},
        {"TCH", F_PCT, 0, 127, 0, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 10, 0, 0},
    },
    .presets = BLADE_PRESETS,
    .npresets = NELEM(BLADE_PRESETS),
    .fil_page = 1,
    .note_on = c80_note_on,
    .render = c80_render,
    .color = 0xFB40,
    .macro = {P_E0, P_E4, P_E5, P_E6},
    .poly = 8,
    .block = c80_block,
    .spread = c80_spread,
    .post = blade_post,
    .xedit = BLADE_XD, .xn = BLADE_NX,
    .xpre = BLADE_X[0],
    .from25 = blade_from25,
    .xtitle = {"COLOR", "RING MOD", 0},
    .xat = BLADE_XAT,
    .panel = &BLADE_PANEL,
};
