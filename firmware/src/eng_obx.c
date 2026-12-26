/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-OBX (LIVEnPERF 2.6; 2.7: the original's own controls, the J Edition's 0.9.7), ENGI_OBX: the J Edition's engine
 * (shared/engines/je_obx.c, OBX_MAN always). OSC 1 and OSC 2 each on or off, OSC 2 also HALF (no MIX); FREQ 1 and FREQ 2
 * from the key; one LFO DEPTH and where it goes (oscillator 1, 2, the filter); the PWM's two switches; F-ENV on, the
 * filter's envelope an octave on oscillator 2; TRACK on or off. The sound's TRANS stays apart. ENV DEST's FLT is EDIT 1's
 * ENV (params.c page_desc). The voices' places in the stereo (the J Edition's SPREAD, which LIVEnPERF has no value for): in
 * the part's side channel (eng_bbd.c), narrow, always; POLY and UNISON only, a mono line stays in the middle.
 * OBX_SW has OBX_SW_27 always: without it the values are a sound's of 2.6 (obx_older makes them these) */
#define OBX_CUT P_E0
#define OBX_RES P_E1
#define OBX_FENV P_E2
#define OBX_FRQ1 P_E3
#define OBX_F1(p) clamp((p)[OBX_FRQ1], -24, 36)
#define OBX_MIX P_X6                                 /* (not looked at: OBX_MAN) */
#define OBX_WAV1 P_E4
#define OBX_WAV2 P_E5
#define OBX_FRQ2 P_E6
#define OBX_DET P_E7
#define OBX_SWP P_X0
#define OBX_SWEEP(p) ((p)[OBX_SWP] ? 84 : 0)          /* (an octave) */
#define OBX_SYNC P_X1
#define OBX_PW P_X2
#define OBX_NOISE P_X3
#define OBX_LDST P_X4
#define OBX_POLE P_X5
#define OBX_TRK P_X6
#define OBX_KEYB(p) ((p)[OBX_TRK] ? 127 : 0)
#define OBX_DRIFT P_X7
#define OBX_FATK P_X8
#define OBX_FDEC P_X9
#define OBX_FSUS P_X10
#define OBX_FREL P_X11
#define OBX_SW P_X12
#define OBX_SW_27 16
#define OBX_MAN(p) 1
#define OBX_MEM(t) eng_arena_of(t, ENGI_OBX)
#define OBX_LFO_PIT(l, d) (((l) * (d) * 3) >> 7)     /* (voice.c track_render) */
#define OBX_MW(t) 0                                  /* (the wheels: voice.c's, every engine) */
#define OBX_SOFT 1
#define OBX_POLE_FADE 0                             /* (voice.c PE_DIP: SLOPE switches under silence) */
#if LNP_OBX_SIDE
#define OBX_WIDTH 40                                 /* (the J Edition's SPREAD: its factory sounds' 24 .. 59; the side 16 dB under the
                                                      * middle, as recorded) */
#define OBX_PLACE(q) (((q) - 16384) * OBX_WIDTH / 128)
#define OBX_SIDE(t) ((t)->p[P_VOICE] == V_POLY || (t)->p[P_VOICE] == V_UNISON ? bbd_side[(uint32_t)((t) - trk) % BBD_NSIDE] : 0)
#define OBX_LEFT(t) (OBX_SIDE(t) && out == cv_buf ? cv_aux[0] : OBX_SIDE(t))   /* (obx_voice's out: core 1's voices, voice.c) */
#endif
#define OBX_SPLIT(t) CV_ON(t)
#include "../../shared/engines/je_pro_laws.h"        /* (je_pro_atk: the volume's attack, voice.c env_tick) */
#include "../../shared/engines/je_obx.c"
#if LNP_OBX_SIDE
static void obx_blk(track_t *t)
{
    int32_t *s = OBX_SIDE(t);
    obx_block(t);
    if (s)
        memset(s, 0, sizeof bbd_side[0]);
}
static void obx_post(track_t *t, int32_t *out, uint32_t n)   /* the output's two poles, then the side is there */
{
    obx_part_t *ps = obx_part(t);
    int32_t *s = OBX_SIDE(t);
    obx_out(ps->oz[0], out, n);
    if (s) {
        obx_out(ps->oz[1], s, n);
        bbd_side_on[(uint32_t)(t - trk) % BBD_NSIDE] = 1;
    }
}
#else
static void obx_post(track_t *t, int32_t *out, uint32_t n) { obx_out(obx_part(t)->oz[0], out, n); }
#endif

static void obx_spread(track_t *t, voice_t *v, uint32_t r) { (void)t, (void)v, (void)r; }   /* (UNISON: its own phases) */
static int32_t obx_nofenv(track_t *t, voice_t *v, int32_t env) { (void)t, (void)v, (void)env; return 0; }   /* (the filter's
                                                     * own envelope is made in the render; no accent) */

static const char *const N_OBX_W[] = {"TRI", "SAW", "PLS", "S+P"};
static const char *const N_OBX_ON[] = {"OFF", "ON"};
static const char *const N_OBX_POLE[] = {"12DB", "24DB"};

/* a sound of 2.6 (its MIX, SWEEP, VCO, LFO > PIT and > FLT) as near as the original's controls go: the J Edition's obx_up */
UI_SMALL static void obx_older(int16_t *p)
{
    int32_t m = clamp(p[P_E3], 0, 127), a = 127 - m, d = clamp(p[OBX_LDST], 0, 2), k;
    int32_t v = p[P_LD_PIT] < 0 ? -p[P_LD_PIT] : p[P_LD_PIT], f = p[P_LD_FLT] < 0 ? -p[P_LD_FLT] : p[P_LD_FLT];
    if (p[OBX_SW] & OBX_SW_27)
        return;
    a = a > 63 ? 63 : a, m = m > 63 ? 63 : m;           /* (each full from the middle on) */
    p[OBX_SW] = (int16_t)(OBX_SW_27 | (a * 3 >= m * 2 && m * 3 >= a * 2 ? 3 : m > a ? 2 : m * 5 >= a ? 1 | 2 | 4 : 1));
    v = (v * 89 + 32) >> 6;                             /* (12 semitones at 63 before, 6.2 now) */
    for (k = 0; k < 63 && k * k * 59 < f * 63 * 63; k++)
        ;
    d = d ? d : 3;
    if (k && v <= k + 8)
        p[OBX_SW] |= 8;
    p[OBX_LDST] = (int16_t)(d << 2 | (k > v + 8 ? 0 : d));
    p[P_LD_PIT] = (int16_t)clamp(v > k ? v : k, 0, 63);
    p[P_LD_FLT] = 0;
    p[P_E3] = 0;
    p[OBX_SWP] = p[OBX_SWP] > 0;
    p[OBX_TRK] = p[OBX_TRK] >= 32;
}

/* From the J Edition's 48, dry (Jim's and UX's list, 2026-12-23; CUT 14 lower in the basses: here they play an octave lower for the
 * key) */
static const preset_t OBX_PRESETS[] = {
    /* name, {CUT, RES, ENV, FRQ1, WAV1, WAV2, FRQ2, DET}, {A D S R}, 0 (its own ENV), mono. (2.7: through obx_older; the
     * five with a triangle or two waves at once as the J Edition remade them in its 0.9.5) */
    {"ARENA BRS", {70, 30, 43, 0, 1, 1, 0, 20}, {0, 80, 107, 65}, 0, 0, FX(0, 0, 0, 0)},  /* Arena Brass */
    {"POLY STRGS", {92, 5, 8, 0, 1, 1, 0, 24}, {67, 80, 119, 89}, 0, 0, FX(0, 0, 0, 0), XP(P_LRATE + 1, 90, P_LFADE + 1, 90, P_LTRIG + 1, 1, P_LD_PIT + 1, 7)},  /* Poly Strings */
    {"PICK BASS", {52, 68, 62, 0, 1, 1, 0, 9}, {0, 85, 0, 55}, 0, 1, FX(0, 0, 0, 0), XP(P_VOICE + 1, V_MONO, P_TRANS + 1, -24)},  /* Pluck Bass */
    {"OPEN SWEEP", {26, 76, 52, 0, 2, 1, 0, 18}, {67, 100, 121, 105}, 0, 0, FX(0, 0, 0, 0)},  /* Slow Sweep */
    {"SPLIT BASS", {40, 16, 55, 0, 2, 1, -12, 6}, {0, 70, 89, 43}, 0, 1, FX(0, 0, 0, 0), XP(P_VOICE + 1, V_MONO, P_TRANS + 1, -24)},  /* Pulse Bass */
    {"BELL TONES", {72, 4, 4, 0, 2, 2, 19, 0}, {0, 109, 0, 103}, 0, 0, FX(0, 0, 0, 0)},  /* Bell Tones */
    {"LOW SQUARE", {88, 53, 16, 0, 2, 2, -12, 6}, {2, 80, 119, 51}, 0, 1, FX(0, 0, 0, 0), XP(P_LRATE + 1, 90, P_LFADE + 1, 84, P_GLIDE + 1, 54, P_LD_PIT + 1, 10)},  /* Square Lead */
    {"MELLOW KEY", {56, 0, 22, 0, 2, 2, 12, 6}, {0, 101, 51, 69}, 0, 0, FX(0, 0, 0, 0)},  /* Soft Keys */
    {"SHINE PAD", {72, 94, 8, 0, 2, 1, 12, 9}, {57, 96, 110, 105}, 0, 0, FX(0, 0, 0, 0), XP(P_LRATE + 1, 46, P_LTRIG + 1, 1, P_LD_PIT + 1, 17)},  /* Glass Pad */
    {"WIND PAD", {54, 64, 12, 0, 2, 1, 0, 11}, {75, 96, 114, 101}, 0, 0, FX(0, 0, 0, 0), XP(P_LRATE + 1, 40, P_LTRIG + 1, 1, P_LD_PIT + 1, 24)},  /* Breath Pad */
    {"SYNC CUT", {104, 18, 0, 0, 1, 1, 19, 0}, {0, 80, 121, 51}, 0, 1, FX(0, 0, 0, 0), XP(P_LRATE + 1, 90, P_LFADE + 1, 80, P_GLIDE + 1, 54, P_LD_PIT + 1, 10)},  /* Sync Lead */
    {"RANDOM", {54, 96, 10, 0, 1, 2, 0, 9}, {0, 80, 117, 61}, 0, 0, FX(0, 0, 0, 0), XP(P_LRATE + 1, 98, P_LWAVE + 1, 4, P_LTRIG + 1, 1, P_LD_PIT + 1, 45)},  /* Sample Hold */
    {"ORGAN TONE", {76, 11, 0, 0, 2, 2, 12, 0}, {0, 64, 127, 35}, 0, 0, FX(0, 0, 0, 0)},  /* Organ Tone */
    {"BIG BASS", {46, 12, 58, 0, 1, 1, 0, 13}, {0, 72, 93, 45}, 0, 1, FX(0, 0, 0, 0), XP(P_VOICE + 1, V_MONO, P_TRANS + 1, -24)},  /* Fat Bass */
    {"ARENA STAB", {62, 26, 62, 0, 1, 1, 0, 19}, {0, 80, 78, 59}, 0, 0, FX(0, 0, 0, 0)},  /* Power Stab */
    {"UNI LEAD", {82, 48, 26, 0, 1, 1, 0, 16}, {0, 80, 117, 51}, 0, 2, FX(0, 0, 0, 0), XP(P_LRATE + 1, 90, P_LFADE + 1, 80, P_GLIDE + 1, 61, P_LD_PIT + 1, 8)},  /* Uni Lead */
    {"INIT", {70, 48, 30, 0, 1, 1, 0, 9}, {0, 64, 127, 35}, 0, 0, FX(0, 0, 0, 0)},
};
enum { OBX_NX = 13 };                 /* how many P_X it has */
static const int8_t OBX_XPRE[NELEM(OBX_PRESETS)][OBX_NX] = {
    /* F-ENV SYNC PW NOIS, LFO/PWM to SLOPE TRK DRIFT, the filter's ATK DEC SUS REL, the switches */
    {0, 0, 0, 0, 15, 0, 1, 60, 0, 76, 36, 56, 19},   /* ARENA BRS */
    {0, 0, 0, 0, 15, 0, 1, 90, 70, 90, 76, 84, 19},   /* POLY STRGS */
    {0, 0, 0, 0, 15, 0, 1, 45, 0, 63, 0, 46, 19},   /* PICK BASS */
    {0, 0, 20, 0, 15, 1, 0, 36, 113, 112, 20, 100, 19},   /* OPEN SWEEP */
    {0, 0, 30, 0, 15, 1, 1, 45, 0, 65, 17, 38, 19},   /* SPLIT BASS */
    {0, 0, 0, 0, 15, 0, 1, 30, 0, 84, 0, 90, 19},   /* BELL TONES */
    {0, 0, 0, 0, 15, 0, 1, 45, 0, 76, 38, 46, 19},   /* LOW SQUARE */
    {0, 0, 0, 0, 15, 0, 1, 45, 0, 76, 15, 60, 19},   /* MELLOW KEY */
    {0, 0, 40, 0, 12, 0, 1, 75, 70, 100, 45, 100, 27},   /* SHINE PAD */
    {0, 0, 0, 46, 12, 0, 1, 75, 84, 100, 53, 96, 27},   /* WIND PAD */
    {1, 1, 0, 0, 15, 0, 1, 30, 0, 84, 18, 50, 18},   /* SYNC CUT */
    {0, 0, 20, 0, 12, 0, 0, 45, 0, 70, 31, 50, 27},   /* RANDOM */
    {0, 0, 0, 0, 15, 0, 1, 30, 0, 0, 127, 0, 19},   /* ORGAN TONE */
    {0, 0, 0, 0, 15, 1, 1, 45, 0, 67, 14, 40, 19},   /* BIG BASS */
    {0, 0, 0, 0, 15, 1, 1, 60, 0, 80, 18, 54, 19},   /* ARENA STAB */
    {0, 0, 0, 0, 15, 0, 1, 90, 0, 76, 38, 46, 19},   /* UNI LEAD */
    {0, 0, 0, 0, 15, 0, 1, 45, 0, 64, 34, 30, 19},   /* INIT */
};
static const param_desc_t OBX_XEDIT[OBX_NX] = {
    {"F-ENV", F_ENUM, 0, 1, 0, N_OBX_ON, 0},
    {"SYNC", F_ENUM, 0, 1, 0, N_OBX_ON, 0},
    {"PW", F_PW, -64, 63, 0, 0, "\143"},                /* (50 + 0.78 a step, 4 .. 96 %: obx_pw) */
    {"NOIS", F_PCT, 0, 127, 0, 0, 0},
    {"TO", F_INT, 0, 15, 15, 0, 0},                     /* bits: 1 2 the LFO to oscillator 1, 2; 4 8 the PWM */
    {"SLOPE", F_ENUM, 0, 1, 0, N_OBX_POLE, 0},
    {"TRACK", F_ENUM, 0, 1, 1, N_OBX_ON, 0},
    {"DRIFT", F_PCT, 0, 127, 45, 0, 0},
    {"ATK", F_TIME, 0, 127, 0, 0, 0},
    {"DEC", F_TIME, 0, 127, 64, 0, 0},
    {"SUS", F_PCT, 0, 127, 34, 0, 0},
    {"REL", F_TIME, 0, 127, 30, 0, 0},
    {"SW", F_INT, OBX_SW_27, OBX_SW_27 + 15, OBX_SW_27 + 3, 0, 0},   /* bits: 1 OSC 1, 2 OSC 2, 4 HALF, 8 the LFO to the filter */
};
/* where a USER record keeps P_X12: ANALOG's filter's TYPE, 0 .. 6 in one of 2.6 (so without OBX_SW_27) */
static const uint8_t OBX_XAT[12] = {P_FTYPE, P_PAN, P_PAN, P_PAN, P_PAN, P_PAN, P_PAN, P_PAN, P_PAN, P_PAN, P_PAN, P_PAN};
static const param_desc_t *obx_cdesc(const track_t *t, uint32_t id)
{
    static const param_desc_t NONE = {"--", F_INT, 0, 0, 0, 0, 0}, DEP = {"DEPTH", F_PCT, 0, 63, 0, 0, 0},
                              PWM = {"PWM", F_BIPCT, -64, 63, 0, 0, 0};
    (void)t;
    return id == P_ED_SHP || id == P_LD_FLT ? &NONE : id == P_LD_PIT ? &DEP : id == P_LD_SHP ? &PWM : 0;
}
/* WAV1, WAV2: SAW or PLS, as the original; a USER sound of 2.6 that has TRI or both keeps it until it is turned */
static const param_desc_t *obx_desc(const track_t *t, uint32_t k)
{
    static const param_desc_t W[2] = {{"WAV1", F_ENUM, 1, 2, 1, N_OBX_W, 0}, {"WAV2", F_ENUM, 1, 2, 1, N_OBX_W, 0}};
    return (k == 4u || k == 5u) && ((uint32_t)t->p[P_E0 + k] - 1u) < 2u ? &W[k - 4u] : 0;
}

/* (2.7) the panel, from the shared list (lnp_panel.h) */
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
        {"FRQ1", F_INT, -24, 36, 0, 0, "st"},
        {"WAV1", F_ENUM, 0, 3, 1, N_OBX_W, 0},
        {"WAV2", F_ENUM, 0, 3, 1, N_OBX_W, 0},
        {"FRQ2", F_INT, -24, 36, 0, 0, "st"},
        {"DET", F_INT, 0, 60, 9, 0, "ct"},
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
#else
    .block = obx_block,
#endif
    .post = obx_post,
    .older = obx_older,
    .desc = obx_desc,
    .xat = OBX_XAT,
    .spread = obx_spread,
    .xedit = OBX_XEDIT, .xn = OBX_NX,
    .xpre = OBX_XPRE[0],
    .fenv = obx_nofenv,
    .xtitle = {"MOD", "MORE", 0},
    .cdesc = obx_cdesc,
    .fltv = P_E2,
    .panel = &OBX_PANEL,
};
