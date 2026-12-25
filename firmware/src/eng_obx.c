/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-OBX (LIVEnPERF 2.6), ENGI_OBX: the J Edition's engine (shared/engines/je_obx.c), as LIVEnPERF's pages have it (UX,
 * 2026-12-23): EDIT 1 FILTER, EDIT 2 OSC, EDIT 3 MOD, EDIT 4 MORE, ENV FLT; ENV DEST's FLT is EDIT 1's ENV (params.c
 * page_desc). SWEEP in semitones. The voices' places in the stereo (the J Edition's SPREAD, which LIVEnPERF has no value for): in the
 * part's side channel (eng_bbd.c), narrow, always; POLY and UNISON only, a mono line stays in the middle */
#define OBX_CUT P_E0
#define OBX_RES P_E1
#define OBX_FENV P_E2
#define OBX_MIX P_E3
#define OBX_WAV1 P_E4
#define OBX_WAV2 P_E5
#define OBX_FRQ2 P_E6
#define OBX_DET P_E7
#define OBX_SWEEP(p) (7 * clamp((p)[P_X0], 0, 36))
#define OBX_SYNC P_X1
#define OBX_PW P_X2
#define OBX_NOISE P_X3
#define OBX_LDST P_X4
#define OBX_POLE P_X5
#define OBX_TRK P_X6
#define OBX_DRIFT P_X7
#define OBX_FATK P_X8
#define OBX_FDEC P_X9
#define OBX_FSUS P_X10
#define OBX_FREL P_X11
#define OBX_MEM(t) eng_arena_of(t, ENGI_OBX)
#define OBX_LFO_PIT(l, d) (((l) * (d) * 3) >> 7)     /* (voice.c track_render) */
#define OBX_MW(t) 0                                  /* (the wheels: voice.c's, every engine) */
#define OBX_SOFT 1
#define OBX_POLE_FADE 0                             /* (voice.c PE_DIP: SLOPE switches under silence) */
#if LNP_OBX_SIDE
#define OBX_WIDTH 40                                 /* (the J Edition's SPREAD: its factory sounds' 24 .. 59; the side 16 dB under the
                                                      * middle, as recorded) */
#define OBX_PLACE(q) (((q) - 16384) * OBX_WIDTH / 128)
#define OBX_LEFT(t) ((t)->p[P_VOICE] == V_POLY || (t)->p[P_VOICE] == V_UNISON ? bbd_side[(uint32_t)((t) - trk) % BBD_NSIDE] : 0)
#endif
#include "../../shared/engines/je_obx.c"
#if LNP_OBX_SIDE
static void obx_blk(track_t *t)
{
    int32_t *s = OBX_LEFT(t);
    obx_block(t);
    if (s)
        memset(s, 0, sizeof bbd_side[0]);
}
static void obx_post(track_t *t, int32_t *out, uint32_t n)
{
    (void)out, (void)n;
    if (OBX_LEFT(t))
        bbd_side_on[(uint32_t)(t - trk) % BBD_NSIDE] = 1;
}
#endif

static void obx_spread(track_t *t, voice_t *v, uint32_t r) { (void)t, (void)v, (void)r; }   /* (UNISON: its own phases) */
static int32_t obx_nofenv(track_t *t, voice_t *v, int32_t env) { (void)t, (void)v, (void)env; return 0; }   /* (the filter's
                                                     * own envelope is made in the render; no accent) */

static const char *const N_OBX_W[] = {"TRI", "SAW", "PLS", "S+P"};
static const char *const N_OBX_ON[] = {"OFF", "ON"};
static const char *const N_OBX_LD[] = {"1+2", "1", "2"};
static const char *const N_OBX_POLE[] = {"12DB", "24DB"};

/* From the J Edition's 48, dry (Jim's and UX's list, 2026-12-23; CUT 14 lower in the basses: here they play an octave lower for the
 * key) */
static const preset_t OBX_PRESETS[] = {
    /* name, {CUT, RES, ENV, MIX, WAV1, WAV2, TUN2, FINE}, {A D S R}, 0 (its own ENV), mono */
    {"ARENA BRS", {70, 30, 43, 64, 1, 1, 0, 20}, {0, 80, 107, 65}, 0, 0, FX(0, 0, 0, 0)},  /* Arena Brass */
    {"POLY STRGS", {92, 5, 8, 64, 1, 1, 0, 24}, {67, 80, 119, 89}, 0, 0, FX(0, 0, 0, 0), XP(P_LRATE + 1, 90, P_LFADE + 1, 90, P_LTRIG + 1, 1, P_LD_PIT + 1, 5)},  /* Poly Strings */
    {"PICK BASS", {52, 68, 62, 64, 1, 1, 0, 9}, {0, 85, 0, 55}, 0, 1, FX(0, 0, 0, 0), XP(P_VOICE + 1, V_MONO, P_TRANS + 1, -24)},  /* Pluck Bass */
    {"OPEN SWEEP", {26, 76, 52, 64, 3, 1, 0, 18}, {67, 100, 121, 105}, 0, 0, FX(0, 0, 0, 0)},  /* Slow Sweep */
    {"SPLIT BASS", {40, 16, 55, 50, 2, 1, -12, 6}, {0, 70, 89, 43}, 0, 1, FX(0, 0, 0, 0), XP(P_VOICE + 1, V_MONO, P_TRANS + 1, -24)},  /* Pulse Bass */
    {"BELL TONES", {88, 68, 20, 56, 0, 0, 19, 0}, {0, 109, 0, 103}, 0, 0, FX(0, 0, 0, 0)},  /* Bell Tones */
    {"LOW SQUARE", {88, 53, 16, 44, 2, 2, -12, 6}, {2, 80, 119, 51}, 0, 1, FX(0, 0, 0, 0), XP(P_LRATE + 1, 90, P_LFADE + 1, 84, P_LD_PIT + 1, 7, P_GLIDE + 1, 54)},  /* Square Lead */
    {"MELLOW KEY", {68, 24, 26, 40, 0, 2, 12, 6}, {0, 101, 51, 69}, 0, 0, FX(0, 0, 0, 0)},  /* Soft Keys */
    {"SHINE PAD", {72, 94, 8, 60, 2, 1, 12, 9}, {57, 96, 110, 105}, 0, 0, FX(0, 0, 0, 0), XP(P_LRATE + 1, 46, P_LTRIG + 1, 1, P_LD_FLT + 1, 4)},  /* Glass Pad */
    {"WIND PAD", {54, 80, 12, 50, 0, 1, 0, 11}, {75, 96, 114, 101}, 0, 0, FX(0, 0, 0, 0), XP(P_LRATE + 1, 40, P_LTRIG + 1, 1, P_LD_FLT + 1, 8)},  /* Breath Pad */
    {"SYNC CUT", {104, 18, 0, 112, 1, 1, 19, 0}, {0, 80, 121, 51}, 0, 1, FX(0, 0, 0, 0), XP(P_LRATE + 1, 90, P_LFADE + 1, 80, P_LD_PIT + 1, 7, P_GLIDE + 1, 54)},  /* Sync Lead */
    {"RANDOM", {54, 96, 10, 64, 1, 2, 0, 9}, {0, 80, 117, 61}, 0, 0, FX(0, 0, 0, 0), XP(P_LRATE + 1, 98, P_LWAVE + 1, 4, P_LTRIG + 1, 1, P_LD_FLT + 1, 30)},  /* Sample Hold */
    {"ORGAN TONE", {80, 11, 0, 52, 2, 0, 12, 0}, {0, 64, 127, 35}, 0, 0, FX(0, 0, 0, 0)},  /* Organ Tone */
    {"BIG BASS", {46, 12, 58, 64, 1, 1, 0, 13}, {0, 72, 93, 45}, 0, 1, FX(0, 0, 0, 0), XP(P_VOICE + 1, V_MONO, P_TRANS + 1, -24)},  /* Fat Bass */
    {"ARENA STAB", {62, 26, 62, 64, 1, 1, 0, 19}, {0, 80, 78, 59}, 0, 0, FX(0, 0, 0, 0)},  /* Power Stab */
    {"UNI LEAD", {82, 48, 26, 64, 1, 1, 0, 16}, {0, 80, 117, 51}, 0, 2, FX(0, 0, 0, 0), XP(P_LRATE + 1, 90, P_LFADE + 1, 80, P_LD_PIT + 1, 6, P_GLIDE + 1, 61)},  /* Uni Lead */
    {"INIT", {70, 48, 30, 64, 1, 1, 0, 9}, {0, 64, 127, 35}, 0, 0, FX(0, 0, 0, 0)},
};
enum { OBX_NX = 12 };                 /* how many P_X it has */
static const int8_t OBX_XPRE[NELEM(OBX_PRESETS)][OBX_NX] = {
    /* SWEEP SYNC PW NOIS, VCO SLOPE TRK DRIFT, the filter's ATK DEC SUS REL */
    {0, 0, 0, 0, 0, 0, 127, 60, 0, 76, 36, 56},   /* ARENA BRS */
    {0, 0, 0, 0, 0, 0, 127, 90, 70, 90, 76, 84},   /* POLY STRGS */
    {0, 0, 0, 0, 0, 0, 127, 45, 0, 63, 0, 46},   /* PICK BASS */
    {0, 0, 20, 0, 0, 1, 0, 36, 113, 112, 20, 100},   /* OPEN SWEEP */
    {0, 0, 30, 0, 0, 1, 127, 45, 0, 65, 17, 38},   /* SPLIT BASS */
    {0, 0, 0, 0, 0, 0, 127, 30, 0, 84, 0, 90},   /* BELL TONES */
    {0, 0, 0, 0, 0, 0, 127, 45, 0, 76, 38, 46},   /* LOW SQUARE */
    {0, 0, 0, 0, 0, 0, 127, 45, 0, 76, 15, 60},   /* MELLOW KEY */
    {0, 0, 40, 0, 0, 0, 127, 75, 70, 100, 45, 100},   /* SHINE PAD */
    {0, 0, 0, 46, 0, 0, 127, 75, 84, 100, 53, 96},   /* WIND PAD */
    {20, 1, 0, 0, 0, 0, 127, 30, 0, 84, 18, 50},   /* SYNC CUT */
    {0, 0, 20, 0, 0, 0, 0, 45, 0, 70, 31, 50},   /* RANDOM */
    {0, 0, 0, 0, 0, 0, 127, 30, 0, 0, 127, 0},   /* ORGAN TONE */
    {0, 0, 0, 0, 0, 1, 127, 45, 0, 67, 14, 40},   /* BIG BASS */
    {0, 0, 0, 0, 0, 1, 127, 60, 0, 80, 18, 54},   /* ARENA STAB */
    {0, 0, 0, 0, 0, 0, 127, 90, 0, 76, 38, 46},   /* UNI LEAD */
    {0, 0, 0, 0, 0, 0, 127, 45, 0, 64, 34, 30},   /* INIT */
};
static const param_desc_t OBX_XEDIT[OBX_NX] = {
    {"SWEEP", F_INT, 0, 36, 0, 0, "st"},
    {"SYNC", F_ENUM, 0, 1, 0, N_OBX_ON, 0},
    {"PW", F_PW, -64, 63, 0, 0, "\143"},                /* (50 + 0.78 a step, 4 .. 96 %: obx_pw) */
    {"NOIS", F_PCT, 0, 127, 0, 0, 0},
    {"VCO", F_ENUM, 0, 2, 0, N_OBX_LD, 0},
    {"SLOPE", F_ENUM, 0, 1, 0, N_OBX_POLE, 0},
    {"TRK", F_PCT, 0, 127, 127, 0, 0},
    {"DRIFT", F_PCT, 0, 127, 45, 0, 0},
    {"ATK", F_TIME, 0, 127, 0, 0, 0},
    {"DEC", F_TIME, 0, 127, 64, 0, 0},
    {"SUS", F_PCT, 0, 127, 34, 0, 0},
    {"REL", F_TIME, 0, 127, 30, 0, 0},
};
static const param_desc_t *obx_cdesc(const track_t *t, uint32_t id)
{
    static const param_desc_t NONE = {"--", F_INT, 0, 0, 0, 0, 0};
    (void)t;
    return id == P_ED_SHP ? &NONE : 0;
}

/* (2.7) the panel, from the shared list (lnp_panel.h) */
#define OBX_SWP P_X0
static const synpanel_t OBX_PANEL = {
#define JE_PANEL_LIST "../../shared/engines/je_obx_panel.h"
#include "lnp_panel.h"
};
static const engine_t ENG_OBX = {
    .name = "J-OBX",
    .page_title = {"FILTER", "OSC"},
    .edit = {
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 48, 0, 0},
        {"ENV", F_BIPCT, -64, 63, 30, 0, 0},
        {"MIX", F_PCT, 0, 127, 64, 0, 0},
        {"WAV1", F_ENUM, 0, 3, 1, N_OBX_W, 0},
        {"WAV2", F_ENUM, 0, 3, 1, N_OBX_W, 0},
        {"TUN2", F_INT, -24, 36, 0, 0, "st"},
        {"FINE", F_INT, 0, 60, 9, 0, "ct"},
    },
    .presets = OBX_PRESETS,
    .npresets = NELEM(OBX_PRESETS),
    .fil_page = 0,
    .note_on = obx_note_on,
    .render = obx_render,
    .color = 0xCA9F,
    .macro = {P_E0, P_E1, P_E2, P_E7},
    .poly = 8,
    .amp = obx_soft,
#if LNP_OBX_SIDE
    .block = obx_blk,
    .post = obx_post,
#else
    .block = obx_block,
#endif
    .spread = obx_spread,
    .xedit = OBX_XEDIT, .xn = OBX_NX,
    .xpre = OBX_XPRE[0],
    .fenv = obx_nofenv,
    .xtitle = {"MOD", "MORE", 0},
    .cdesc = obx_cdesc,
    .fltv = P_E2,
    .panel = &OBX_PANEL,
};
