/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-OBX (LIVEnPERF 2.6), ENGI_OBX: the J Edition's engine (shared/engines/je_obx.c), as LIVEnPERF's pages have it (UX,
 * 2026-12-23): EDIT 1 FILTER, EDIT 2 OSC, EDIT 3 MOD, EDIT 4 MORE, ENV FLT; ENV DEST's FLT is EDIT 1's ENV (params.c
 * page_desc). SWEEP in semitones. The voices' SPREAD of the J Edition: LIVEnPERF has none (its sounds are mono there) */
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
#include "../../shared/engines/je_obx.c"

static void obx_spread(track_t *t, voice_t *v, uint32_t r) { (void)t, (void)v, (void)r; }   /* (UNISON: its own phases) */
static int32_t obx_nofenv(track_t *t, voice_t *v, int32_t env) { (void)t, (void)v, (void)env; return 0; }   /* (the filter's
                                                     * own envelope is made in the render; no accent) */

static const char *const N_OBX_W[] = {"TRI", "SAW", "PLS", "S+P"};
static const char *const N_OBX_ON[] = {"OFF", "ON"};
static const char *const N_OBX_LD[] = {"1+2", "1", "2"};
static const char *const N_OBX_POLE[] = {"12DB", "24DB"};

/* From the J Edition's 48 (CUT 14 lower in the basses: here they play an octave lower for the key) */
static const preset_t OBX_PRESETS[] = {
    /* name, {CUT, RES, ENV, MIX, WAV1, WAV2, TUN2, FINE}, {A D S R}, 0 (its own ENV), mono */
    {"OPEN BRASS", {70, 30, 43, 64, 1, 1, 0, 20}, {0, 80, 107, 65}, 0, 0, FX(0, 0, 0, 6)},
    {"SLOW BRASS", {40, 48, 55, 64, 1, 1, 0, 24}, {67, 90, 117, 77}, 0, 0, FX(0, 0, 0, 10), XP(P_LRATE + 1, 88, P_LFADE + 1, 90, P_LD_PIT + 1, 5)},
    {"HARD STAB", {62, 26, 62, 64, 1, 1, 0, 19}, {0, 80, 78, 59}, 0, 0, FX(0, 0, 0, 6)},
    {"SATIN PAD", {60, 24, 16, 64, 1, 1, 0, 22}, {81, 90, 117, 101}, 0, 0, FX(0, 0, 0, 12)},
    {"SLOW PAD", {38, 76, 52, 64, 3, 1, 0, 18}, {67, 100, 121, 105}, 0, 0, FX(0, 0, 0, 12)},
    {"PWM PAD", {76, 11, 10, 64, 2, 2, 0, 14}, {73, 90, 119, 97}, 0, 0, FX(0, 0, 0, 12), XP(P_LRATE + 1, 54, P_LTRIG + 1, 1, P_LD_SHP + 1, 44)},
    {"POLY STRNG", {92, 5, 8, 64, 1, 1, 0, 24}, {67, 80, 119, 89}, 0, 0, FX(0, 0, 0, 12), XP(P_LRATE + 1, 90, P_LFADE + 1, 90, P_LTRIG + 1, 1, P_LD_PIT + 1, 5)},
    {"SYNC CRY", {104, 18, 0, 112, 1, 1, 19, 0}, {0, 80, 121, 51}, 0, 1, FX(0, 0, 0, 8), XP(P_LRATE + 1, 90, P_LFADE + 1, 80, P_LD_PIT + 1, 7, P_GLIDE + 1, 54)},
    {"UNI LEAD", {82, 48, 26, 64, 1, 1, 0, 16}, {0, 80, 117, 51}, 0, 1, FX(0, 0, 0, 8), XP(P_VOICE + 1, V_UNISON, P_LRATE + 1, 90, P_LFADE + 1, 80, P_LD_PIT + 1, 6)},
    {"GLIDE LEAD", {72, 57, 28, 50, 1, 1, 12, 9}, {2, 80, 117, 53}, 0, 1, FX(0, 0, 0, 8), XP(P_LRATE + 1, 90, P_LFADE + 1, 84, P_LD_PIT + 1, 7, P_GLIDE + 1, 78)},
    {"THICK BASS", {46, 12, 58, 64, 1, 1, 0, 13}, {0, 72, 93, 45}, 0, 1, FX(0, 0, 0, 0), XP(P_VOICE + 1, V_MONO, P_TRANS + 1, -24)},
    {"UNI BASS", {50, 4, 52, 64, 1, 1, 0, 8}, {0, 72, 95, 45}, 0, 1, FX(0, 0, 0, 0), XP(P_VOICE + 1, V_UNISON, P_DETUNE + 1, 36, P_TRANS + 1, -24)},
    {"SILK KEYS", {68, 24, 26, 40, 0, 2, 12, 6}, {0, 101, 51, 69}, 0, 0, FX(0, 0, 0, 10)},
    {"SYN HARP", {66, 39, 44, 48, 1, 0, 12, 6}, {0, 101, 0, 91}, 0, 0, FX(0, 0, 0, 12)},
    {"RANDOM S+H", {54, 96, 10, 64, 1, 2, 0, 9}, {0, 80, 117, 61}, 0, 0, FX(0, 0, 0, 10), XP(P_LRATE + 1, 98, P_LWAVE + 1, 4, P_LTRIG + 1, 1, P_LD_FLT + 1, 30)},
    {"INIT", {70, 48, 30, 64, 1, 1, 0, 9}, {0, 64, 127, 35}, 0, 0, FX(0, 0, 0, 0)},
};
enum { OBX_NX = 12 };                 /* how many P_X it has */
static const int8_t OBX_XPRE[NELEM(OBX_PRESETS)][OBX_NX] = {
    /* SWEEP SYNC PW NOIS, LFO> SLOPE TRK DRIFT, the filter's ATK DEC SUS REL */
    {0, 0, 0, 0, 0, 0, 127, 60, 0, 76, 36, 56},   /* BIG BRASS */
    {0, 0, 0, 0, 0, 0, 127, 75, 93, 96, 51, 76},   /* SLOW BRASS */
    {0, 0, 0, 0, 0, 1, 127, 60, 0, 80, 18, 54},   /* HARD STAB */
    {0, 0, 0, 0, 0, 0, 127, 75, 90, 100, 53, 96},   /* VELVET PAD */
    {0, 0, 20, 0, 0, 1, 0, 36, 97, 112, 20, 100},   /* SLOW PAD */
    {0, 0, 0, 0, 0, 0, 127, 60, 80, 100, 63, 92},   /* PWM PAD */
    {0, 0, 0, 0, 0, 0, 127, 90, 70, 90, 76, 84},   /* POLY STRNG */
    {20, 1, 0, 0, 0, 0, 127, 30, 0, 84, 18, 50},   /* SYNC SOLO */
    {0, 0, 0, 0, 0, 0, 127, 90, 0, 76, 38, 46},   /* UNI LEAD */
    {0, 0, 0, 0, 0, 0, 127, 60, 0, 78, 38, 48},   /* GLIDE LEAD */
    {0, 0, 0, 0, 0, 1, 127, 45, 0, 67, 14, 40},   /* THICK BASS */
    {0, 0, 0, 0, 0, 1, 127, 60, 0, 69, 9, 40},   /* UNI BASS */
    {0, 0, 0, 0, 0, 0, 127, 45, 0, 76, 15, 60},   /* SILK KEYS */
    {0, 0, 0, 0, 0, 0, 127, 45, 0, 72, 0, 80},   /* SYN HARP */
    {0, 0, 20, 0, 0, 0, 0, 45, 0, 70, 31, 50},   /* RANDOM S+H */
    {0, 0, 0, 0, 0, 0, 127, 45, 0, 64, 34, 30},   /* INIT */
};
static const param_desc_t OBX_XEDIT[OBX_NX] = {
    {"SWEEP", F_INT, 0, 36, 0, 0, "st"},
    {"SYNC", F_ENUM, 0, 1, 0, N_OBX_ON, 0},
    {"PW", F_BIPCT, -64, 63, 0, 0, 0},
    {"NOIS", F_PCT, 0, 127, 0, 0, 0},
    {"LFO>", F_ENUM, 0, 2, 0, N_OBX_LD, 0},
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
    .block = obx_block,
    .spread = obx_spread,
    .xedit = OBX_XEDIT, .xn = OBX_NX,
    .xpre = OBX_XPRE[0],
    .fenv = obx_nofenv,
    .xtitle = {"MOD", "MORE", 0},
    .cdesc = obx_cdesc,
    .fltv = P_E2,
};
