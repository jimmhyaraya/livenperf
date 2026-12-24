/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Stephane Schmitz (Mini-Ju08, firmware/src/ju_presets.h: the patches this engine's sounds come from)
 * Copyright (C) 2026 Jimmhy Araya */
/* J-8 (LIVEnPERF 2.6, Jim 2026-12-23: the J Edition's engines): the eight-voice polysynth of 1981. Its sound is
 * shared/engines/je_j8.c, one copy for both firmwares (a port of Mini-Ju08's voice, GPL-3.0-only, by Stephane Schmitz);
 * here, where its values live, what the host's common ones mean in it, and its sounds.
 *   EDIT 1 CUT RES ENV MIX      EDIT 2 WAV1 WAV2 TUN2 FINE      EDIT 3 XMOD SYNC PW HPF      EDIT 4 PWM SLOPE TRK ESRC
 *   ENV FLT: ENV-1. ENV DEST: FLT is EDIT 1's ENV (engine_t.fltv), PIT bends the VCOs by ENV-1. LFO DEST: PIT the VCOs,
 *   VCO which of them (PIT of ENV DEST too), FLT the host's, AMP the VCA.
 *   ESRC what ENV moves the filter with: ADSR (the volume's), FLT (ENV-1), -FLT (it upside down), A-FLT (ADSR; ENV-1 upside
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

static const char *const N_JU8_SY[] = {"OFF", "ON", "LOFRQ"}, *const N_JU8_PM[] = {"LFO", "MAN", "ENV"};
static const char *const N_JU8_SL[] = {"12DB", "24DB"}, *const N_JU8_ES[] = {"ADSR", "FLT", "-FLT", "A-FLT"};
static const char *const N_JU8_DE[] = {"1+2", "1", "2"};
/* SYNC's LOW: TUN2 is VCO-2's rate, 0.25 .. 64 Hz (a sixth of an octave a step), written here as param_format shows it */
static char ju8_hz[8];
static const char *const N_JU8_HZ[] = {ju8_hz, 0};
static const param_desc_t JU8_HZ = {"TUN2", F_INT, -24, 24, 0, N_JU8_HZ, "Hz"};
static const param_desc_t *ju8_desc(const track_t *t, uint32_t k)
{
    uint32_t o, c;
    if (k != 6u || t->p[J8_V2MD] != 2)
        return 0;
    o = (uint32_t)(clamp(t->p[J8_TUN2], -24, 24) + 24);
    c = (25u * (JU8_2X(o % 6u * 1024u / 6u) >> 16) << (o / 6u)) >> 14;                       /* 1/100 Hz */
    if (c < 1000u)
        fmt_fix(ju8_hz, (int32_t)c, 2);
    else
        fmt_fix(ju8_hz, (int32_t)(c / 10u), 1);
    return &JU8_HZ;
}
static const param_desc_t *ju8_cdesc(const track_t *t, uint32_t id)
{
    static const param_desc_t D[3] = {{"FLT", F_PCT, 0, 127, 0, 0, 0}, {"--", F_INT, 0, 0, 0, 0, 0}, {"VCO", F_ENUM, 0, 2, 0, N_JU8_DE, 0}};
    (void)t;
    return id == P_ED_FLT ? &D[0] : id == P_ED_SHP ? &D[1] : id == P_LD_SHP ? &D[2] : 0;
}
enum { JU8_NX = 12 };                 /* how many P_X it has */
static const param_desc_t JU8_X[JU8_NX] = {
    {"XMOD", F_PCT, 0, 127, 0, 0, 0},  {"SYNC", F_ENUM, 0, 2, 0, N_JU8_SY, 0},
    {"PW", F_PW, 0, 127, 0, 0, "\005"},    {"HPF", F_PCT, 0, 127, 0, 0, 0},
    {"PWM", F_ENUM, 0, 2, 1, N_JU8_PM, 0}, {"SLOPE", F_ENUM, 0, 1, 1, N_JU8_SL, 0},
    {"TRK", F_PCT, 0, 127, 64, 0, 0},  {"ESRC", F_ENUM, 0, 3, 1, N_JU8_ES, 0},
    {"ATK", F_TIME, 0, 127, 0, 0, 0},  {"DEC", F_TIME, 0, 127, 64, 0, 0},
    {"SUS", F_PCT, 0, 127, 64, 0, 0},  {"REL", F_TIME, 0, 127, 60, 0, 0},
};

/* the J Edition's sounds (Mini-Ju08's patches), UX's list for 2.6, in its order */
static const preset_t JU8_PRESETS[] = {
    /* name, {CUT, RES, ENV, MIX, WAV1, WAV2, TUN2, FINE}, {A D S R}, 0, mono; the J Edition's name where it is another */
    {"STRINGS", {87, 5, 0, 64, 1, 1, 0, 4}, {69, 60, 127, 85}, 0, 0, FX(0, 48, 0, 0),
     XP(P_LD_PIT + 1, 6, P_LRATE + 1, 85, P_LFADE + 1, 86)},
    {"SAW LEAD", {85, 20, 25, 64, 1, 1, 0, 2}, {0, 60, 127, 55}, 0, 1, FX(0, 0, 0, 0),
     XP(P_LD_PIT + 1, 4, P_LRATE + 1, 87, P_LFADE + 1, 94)},
    {"E-PIANO", {90, 0, 0, 25, 0, 0, 24, 0}, {0, 95, 0, 65}, 0, 0, FX(0, 48, 0, 0)},
    {"STAB BRASS", {60, 0, 75, 64, 1, 1, 0, 3}, {14, 65, 75, 47}, 0, 0, FX(0, 0, 0, 0)},
    {"SYNC BASS", {75, 0, 20, 100, 1, 1, 24, 0}, {0, 75, 85, 40}, 0, 1, FX(0, 0, 0, 0), XP(P_ED_PIT + 1, 22, P_LD_SHP + 1, 2)},
    {"ORGAN", {110, 0, 0, 55, 3, 0, 12, 0}, {0, 50, 127, 25}, 0, 0, FX(0, 0, 0, 0), XP(P_LD_PIT + 1, 2, P_LRATE + 1, 87)},
    {"XMOD BASS", {77, 0, 40, 35, 1, 0, 12, 0}, {0, 80, 90, 42}, 0, 1, FX(0, 0, 0, 0)},
    /* (opened a little and longer than the J Edition's, 57 60 64 and DEC 70, HPF 20: 4 dB under the rest with its trim at the top) */
    {"PIZZICATO", {57, 0, 60, 64, 1, 1, 0, 3}, {0, 70, 0, 50}, 0, 0, FX(0, 0, 0, 0)},
    {"SLOW SWEEP", {30, 55, 60, 64, 1, 1, 0, 5}, {76, 60, 127, 97}, 0, 0, FX(0, 48, 0, 0)},
    {"MALLETS", {95, 0, 0, 40, 0, 0, 12, 0}, {0, 95, 0, 92}, 0, 0, FX(0, 0, 0, 0),                    /* Vibes */
     XP(P_LD_AMP + 1, 38, P_LRATE + 1, 82)},
    {"RESO TOP", {65, 85, 35, 30, 1, 1, 0, 0}, {0, 60, 127, 55}, 0, 1, FX(0, 0, 0, 0)},               /* Reso Lead */
    {"SQUARE LD", {80, 0, 0, 64, 3, 2, 0, 3}, {0, 60, 127, 55}, 0, 1, FX(0, 0, 0, 0),
     XP(P_LD_PIT + 1, 4, P_LRATE + 1, 87, P_LFADE + 1, 94)},
    {"TUBULAR", {110, 0, 0, 0, 0, 0, 24, 19}, {0, 107, 0, 102}, 0, 0, FX(0, 0, 0, 0)},             /* Tube Bell */
    {"HARPSI", {95, 0, 0, 64, 1, 2, 12, 0}, {0, 82, 0, 45}, 0, 0, FX(0, 0, 0, 0)},
    {"SOFT KEYS", {45, 0, 50, 50, 3, 1, 0, 2}, {0, 82, 30, 65}, 0, 0, FX(0, 0, 0, 0)},
    {"VELVET PAD", {52, 0, 0, 50, 0, 1, 0, 3}, {74, 60, 127, 90}, 0, 0, FX(0, 48, 0, 0),              /* Warm Pad */
     XP(P_LD_PIT + 1, 3, P_LRATE + 1, 75)},
    {"INIT", {100, 0, 0, 0, 1, 1, 0, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},   /* (the last: ui.c eng_init_pi) */
};
static const int8_t JU8_XPRE[][JU8_NX] = {
    /* XMOD SYNC PW HPF, PWM SLOPE TRK ESRC, ENV-1's ATK DEC SUS REL */
    {0, 0, 0, 35, 1, 1, 64, 0, 0, 60, 64, 60},      {0, 0, 0, 0, 1, 1, 64, 1, 0, 70, 30, 60},
    {14, 0, 0, 0, 1, 1, 64, 0, 0, 60, 64, 60},      {0, 0, 0, 0, 1, 1, 64, 1, 18, 62, 30, 55},
    {0, 1, 0, 0, 1, 1, 64, 1, 0, 62, 0, 60},        {0, 0, 0, 15, 1, 1, 64, 0, 0, 60, 64, 60},
    {30, 0, 0, 0, 1, 1, 64, 1, 0, 65, 0, 60},       {0, 0, 0, 20, 1, 1, 64, 1, 0, 62, 0, 60},
    {0, 0, 0, 0, 1, 1, 64, 1, 94, 107, 35, 102},    {0, 0, 0, 0, 1, 1, 64, 0, 0, 60, 64, 60},
    {0, 0, 0, 0, 1, 0, 64, 1, 0, 65, 20, 60},     {0, 0, 0, 0, 1, 1, 64, 0, 0, 60, 64, 60},
    {45, 0, 0, 0, 1, 1, 64, 0, 0, 60, 64, 60},      {0, 0, 85, 45, 1, 1, 64, 0, 0, 60, 64, 60},
    {0, 0, 0, 0, 1, 1, 64, 1, 0, 70, 15, 60},       {0, 0, 0, 0, 1, 1, 64, 0, 0, 60, 64, 60},
    {0, 0, 0, 0, 1, 1, 64, 1, 0, 64, 64, 60},
};
_Static_assert(NELEM(JU8_XPRE) == NELEM(JU8_PRESETS), "JU8_XPRE: a row a preset");

/* (2.7) the panel, from the shared list (lnp_panel.h) */
static const synpanel_t JU8_PANEL = {
#define JE_PANEL_LIST "../../shared/engines/je_j8_panel.h"
#include "lnp_panel.h"
};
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
    .vs_render = ju8_render,                            /* (LIVEnPERF: fx.c vsp; a voice writes its own ju8_voice_t alone) */
    .xedit = JU8_X, .xn = JU8_NX,
    .xpre = JU8_XPRE[0],
    .xtitle = {"MOD", "MORE", 0},
    .cdesc = ju8_cdesc,
    .fltv = P_E2,
    .panel = &JU8_PANEL,
};
