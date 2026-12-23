/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Stephane Schmitz (Mini-Ju08, firmware/src/ju_presets.h: the patches this engine's sounds come from)
 * Copyright (C) 2026 Jimmhy Araya */
/* J-8 (LIVEnPERF 2.6, Jim 2026-12-23: the J Edition's engines): the eight-voice polysynth of 1981. Its sound is
 * shared/engines/je_j8.c, one copy for both firmwares (a port of Mini-Ju08's voice, GPL-3.0-only, by Stephane Schmitz);
 * here, where its values live, what the host's common ones mean in it, and its sounds.
 *   EDIT 1 CUT RES ENV MIX      EDIT 2 WAV1 WAV2 TUN2 FINE      EDIT 3 XMOD SYNC PW HPF      EDIT 4 PWM SLOPE TRK ESRC
 *   ENV FLT: ENV-1. ENV DEST: FLT is EDIT 1's ENV (engine_t.fltv), PIT bends the VCOs by ENV-1. LFO DEST: PIT the VCOs,
 *   VCO which of them (PIT of ENV DEST too), FLT the host's, AMP the VCA.
 *   ESRC what ENV moves the filter with: ENV2 (the volume's), ENV1, INV1 (ENV-1 upside down), 2+INV (ENV2; ENV-1 upside
 *   down, for PIT and PWM's ENV)
 * The LFO's and ENV-1's depth on the VCOs: the engine's laws, twice the common value (+-64): a small vibrato has steps */
#define J8_CUT P_E0
#define J8_RES P_E1
#define J8_FENV P_E2
#define J8_MIX P_E3
#define J8_WAV1 P_E4
#define J8_WAV2 P_E5
#define J8_TUN2 P_E6
#define J8_FINE P_E7
#define J8_XMOD P_X0
#define J8_V2MD P_X1
#define J8_PW P_X2
#define J8_HPF P_X3
#define J8_PWMD P_X4
#define J8_SLOPE P_X5
#define J8_FKEY P_X6
#define J8_ESRC P_X7
#define J8_E1A P_X8
#define J8_E1D P_X9
#define J8_E1S P_X10
#define J8_E1R P_X11
#define J8_DEST P_LD_SHP                            /* LFO DEST's third knob: VCO */
#ifndef JU8_POLY
#define JU8_POLY 8                                  /* its voices, as the original (a board that cannot: fewer) */
#endif
#define JU8_MEM(t) eng_arena_of(t, ENGI_JU8)
#define JU8_LFO_PIT(p) clamp((p)[P_LD_PIT] * 2, -127, 127)
#define JU8_ENV_PIT(p) clamp((p)[P_ED_PIT] * 2, -127, 127)
#define JU8_FLFO_ON 0
#define JU8_FSEL(p) (((uint32_t)(p)[J8_ESRC] & 3u) ^ (((uint32_t)(p)[J8_ESRC] & 3u) >> 1))   /* (its order -> the bits) */
/* what voice.c did with P_LD_PIT and P_ED_PIT (1/4096 semitone), in octaves Q16; and with P_LD_SHP */
#define JU8_PIT_OFF(t, v, lfo) (((((lfo) * (t)->p[P_LD_PIT] * 3) >> 7) + (((v)->penv * (t)->p[P_ED_PIT] * 3) >> 7)) * 4 / 3)
#define JU8_SHAPE(t, m, lfo) ((m)->shape - (((lfo) * (t)->p[P_LD_SHP]) >> 7))
#include "../../shared/engines/je_j8.c"

static const char *const N_JU8_SY[] = {"OFF", "SYNC", "LOW"}, *const N_JU8_PM[] = {"LFO", "MAN", "ENV"};
static const char *const N_JU8_SL[] = {"12DB", "24DB"}, *const N_JU8_ES[] = {"ENV2", "ENV1", "INV1", "2+INV"};
static const char *const N_JU8_DE[] = {"BOTH", "1", "2"};
/* SYNC's LOW: TUN2 is VCO-2's rate, 0.25 .. 64 Hz (a third of an octave a name, two steps) */
static const char *const N_JU8_HZ[] = {"0.25", "0.31", "0.40", "0.50", "0.63", "0.79", "1.0", "1.3", "1.6", "2.0", "2.5", "3.2", "4.0",
                                       "5.0", "6.3", "8.0", "10", "13", "16", "20", "25", "32", "40", "51", "64", 0};
static const param_desc_t JU8_HZ = {"TUN2", F_INT, -24, 24, 0, N_JU8_HZ, "Hz"};
static const param_desc_t *ju8_desc(const track_t *t, uint32_t k) { return k == 6u && t->p[J8_V2MD] == 2 ? &JU8_HZ : 0; }
static const param_desc_t *ju8_cdesc(const track_t *t, uint32_t id)
{
    static const param_desc_t D[3] = {{"FLT", F_PCT, 0, 127, 0, 0, 0}, {"--", F_INT, 0, 0, 0, 0, 0}, {"VCO", F_ENUM, 0, 2, 0, N_JU8_DE, 0}};
    (void)t;
    return id == P_ED_FLT ? &D[0] : id == P_ED_SHP ? &D[1] : id == P_LD_SHP ? &D[2] : 0;
}
enum { JU8_NX = 12 };                 /* how many P_X it has */
static const param_desc_t JU8_X[JU8_NX] = {
    {"XMOD", F_PCT, 0, 127, 0, 0, 0},  {"SYNC", F_ENUM, 0, 2, 0, N_JU8_SY, 0},
    {"PW", F_PCT, 0, 127, 0, 0, 0},    {"HPF", F_PCT, 0, 127, 0, 0, 0},
    {"PWM", F_ENUM, 0, 2, 1, N_JU8_PM, 0}, {"SLOPE", F_ENUM, 0, 1, 1, N_JU8_SL, 0},
    {"TRK", F_PCT, 0, 127, 64, 0, 0},  {"ESRC", F_ENUM, 0, 3, 1, N_JU8_ES, 0},
    {"ATK", F_TIME, 0, 127, 0, 0, 0},  {"DEC", F_TIME, 0, 127, 64, 0, 0},
    {"SUS", F_PCT, 0, 127, 64, 0, 0},  {"REL", F_TIME, 0, 127, 60, 0, 0},
};

/* sixteen sounds, after Mini-Ju08's patches (the J Edition has its 64) */
static const preset_t JU8_PRESETS[] = {
    /* name, {CUT, RES, ENV, MIX, WAV1, WAV2, TUN2, FINE}, {A D S R}, 0, mono */
    {"BIG BRASS", {55, 15, 70, 64, 1, 1, 0, 3}, {35, 65, 100, 62}, 0, 0, FX(0, 0, 0, 6)},
    {"GRAND PAD", {67, 10, 15, 64, 1, 1, 0, 4}, {60, 60, 127, 87}, 0, 0, FX(0, 40, 0, 10), XP(P_LD_PIT + 1, 3, P_LRATE + 1, 80)},
    {"PWM STRNG", {85, 0, 0, 64, 2, 1, 0, 3}, {64, 60, 127, 85}, 0, 0, FX(0, 40, 0, 10), XP(P_LRATE + 1, 65)},
    {"VELVET PAD", {52, 0, 0, 50, 0, 1, 0, 3}, {74, 60, 127, 90}, 0, 0, FX(0, 40, 0, 10), XP(P_LD_PIT + 1, 3, P_LRATE + 1, 75)},
    {"TIDE PAD", {30, 55, 60, 64, 1, 1, 0, 5}, {76, 60, 127, 97}, 0, 0, FX(0, 40, 0, 10)},
    {"SWELL HORN", {50, 0, 75, 64, 1, 1, 0, 3}, {71, 85, 115, 72}, 0, 0, FX(0, 0, 0, 10)},
    {"SYNC SOLO", {107, 0, 0, 127, 1, 1, 12, 0}, {0, 60, 127, 55}, 0, 1, FX(0, 0, 0, 6), XP(P_ED_PIT + 1, 27, P_LD_SHP + 1, 2)},
    {"SAW SOLO", {85, 20, 25, 64, 1, 1, 0, 2}, {0, 60, 127, 55}, 0, 1, FX(0, 0, 0, 6),
     XP(P_LD_PIT + 1, 4, P_LRATE + 1, 87, P_LFADE + 1, 94)},
    {"SQUARE DUO", {80, 0, 0, 64, 3, 2, 0, 3}, {0, 60, 127, 55}, 0, 1, FX(0, 0, 0, 6),
     XP(P_LD_PIT + 1, 4, P_LRATE + 1, 87, P_LFADE + 1, 94)},
    {"TWIN BASS", {75, 25, 55, 64, 1, 1, -12, 5}, {0, 80, 100, 42}, 0, 1, FX(0, 0, 0, 0)},
    {"SNAP BASS", {77, 0, 75, 64, 2, 1, -12, 0}, {0, 90, 70, 45}, 0, 1, FX(0, 0, 0, 0)},
    {"XMOD BASS", {77, 0, 40, 35, 1, 0, 12, 0}, {0, 80, 90, 42}, 0, 1, FX(0, 0, 0, 0)},
    {"SOFT POLY", {45, 0, 50, 50, 3, 1, 0, 2}, {0, 82, 30, 65}, 0, 0, FX(0, 0, 0, 6)},
    {"SAW PLUCK", {62, 0, 75, 64, 1, 1, 0, 3}, {0, 75, 0, 65}, 0, 0, FX(0, 0, 0, 6)},
    {"XMOD BELL", {115, 0, 0, 0, 0, 0, 24, 0}, {0, 95, 0, 90}, 0, 0, FX(0, 0, 0, 10)},
    {"INIT", {100, 0, 0, 0, 1, 1, 0, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},   /* (the last: ui.c eng_init_pi) */
};
static const int8_t JU8_XPRE[][JU8_NX] = {
    /* XMOD SYNC PW HPF, PWM SLOPE TRK ESRC, ENV-1's ATK DEC SUS REL */
    {0, 0, 0, 0, 1, 1, 64, 1, 39, 72, 55, 65},      {0, 0, 0, 0, 1, 1, 64, 1, 69, 95, 45, 90},
    {0, 0, 50, 25, 0, 1, 64, 0, 0, 60, 64, 60},     {0, 0, 0, 0, 1, 1, 64, 0, 0, 60, 64, 60},
    {0, 0, 0, 0, 1, 1, 64, 1, 94, 107, 35, 102},    {0, 0, 0, 0, 1, 1, 64, 1, 76, 90, 60, 75},
    {0, 1, 0, 0, 1, 1, 64, 0, 0, 67, 0, 60},        {0, 0, 0, 0, 1, 1, 64, 1, 0, 70, 30, 60},
    {0, 0, 0, 0, 1, 1, 64, 0, 0, 60, 64, 60},       {0, 0, 0, 0, 1, 1, 64, 1, 0, 65, 35, 50},
    {0, 0, 45, 0, 1, 1, 64, 1, 0, 62, 25, 60},      {30, 0, 0, 0, 1, 1, 64, 1, 0, 65, 0, 60},
    {0, 0, 0, 0, 1, 1, 64, 1, 0, 70, 15, 60},       {0, 0, 0, 0, 1, 1, 64, 1, 0, 62, 0, 60},
    {60, 0, 0, 25, 1, 1, 64, 0, 0, 60, 64, 60},     {0, 0, 0, 0, 1, 1, 64, 1, 0, 64, 64, 60},
};
_Static_assert(NELEM(JU8_XPRE) == NELEM(JU8_PRESETS), "JU8_XPRE: a row a preset");

static const engine_t ENG_JU8 = {
    .name = "J-8",
    .page_title = {"FILTER", "OSC"},
    .edit = {
        {"CUT", F_CUTOFF, 0, 127, 100, 0, 0},
        {"RES", F_PCT, 0, 127, 0, 0, 0},
        {"ENV", F_PCT, 0, 127, 0, 0, 0},
        {"MIX", F_PCT, 0, 127, 64, 0, 0},
        {"WAV1", F_ENUM, 0, 3, 1, N_JU8_W1, 0},
        {"WAV2", F_ENUM, 0, 3, 1, N_JU8_W2, 0},
        {"TUN2", F_INT, -24, 24, 0, 0, "st"},
        {"FINE", F_INT, -50, 50, 5, 0, "ct"},
    },
    .presets = JU8_PRESETS,
    .npresets = NELEM(JU8_PRESETS),
    .fil_page = 0,
    .note_on = ju8_note_on,
    .render = ju8_render,
    .color = 0xFA8A,
    .macro = {P_E0, P_E1, P_E2, P_REL},
    .poly = JU8_POLY,
    .amp = ju8_amp,
    .desc = ju8_desc,
    .block = ju8_block,
    .xedit = JU8_X, .xn = JU8_NX,
    .xpre = JU8_XPRE[0],
    .xtitle = {"MOD", "MORE", 0},
    .cdesc = ju8_cdesc,
    .fltv = P_E2,
};
