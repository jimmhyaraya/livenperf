/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-MINI's panel (the classic three-oscillator mono synth; LADDER, eng_ladder.c, engine 14), as the approved
 * design has it (edicion-especial/fuente/build.py SYN: J-MINI), on the panel framework (yei_panel.h).
 *   K1..K8   OSC:    OSC 2 WAVE (its wave alone, the interval kept: YEI_K_W2; Yei 0.3: OSC 1's wave is pads 4..7's),
 *                    LFO RATE, PULSE WIDTH, DETUNE, OSC 2 LEVEL, OSC 3 LEVEL, GLIDE, DRIVE
 *            FILTER: CUTOFF, EMPHASIS, CONTOUR (the filter envelope, signed), LFO > FILTER, F-ATTACK, F-DECAY,
 *                    F-SUSTAIN (0.6.4: the filter's own contour, eng_ladder.c MINI_FATK ..; the faders are the volume's.
 *                    They took the places of LFO DELAY, TUNE, MENU's, and INSERT, now the FX page's K1), LFO > PITCH
 *            FX:     J-106's, INSERT in K1
 *   Changed from the design, to what the engine has: K3 (the design's INTERVAL) is PULSE WIDTH (P_ED_FX,
 *   eng_ladder.c ladder_shape: the PULSE wave's width: 0.0 the square; 0.6.4: 6.0 28.6 %, 10.0 14.3 %).
 *   PADS     DRIVE (0.6: the mixer's, OSC K8, on / off, the amount kept) RANGE VIBRATO (0.6: LFO > PITCH on / off, the depth kept) | SAW TRI SQR PULSE (OSC 1's wave) | GLIDE (on / off, the time kept) |
 *            OSC 2 INT (its interval: UNISON -> +7 -> +12 -> -12; three pads before 0.6.4) | OSC 3 INT (-12 -> UNISON -> +7
 *            -> +12) | OSC 3 WAVE (SAW TRI SQR PULSE; its level, K6, also turns it off) | VOICE (0.6.2, JJ; LEGATO before:
 *            POLY -> MONO, each note retriggered -> LEGATO) |
 *            LFO TRIG | TRACK (the filter follows the keyboard: none, 1/3, 2/3, full) | LFO WAVE (SINE SAW SQUARE S&H) |
 *            (TAP: the framework's)
 *   SEQ      GLIDE, a switch (on with the time GLIDE keeps, or the preset's when longer) */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define YM_COL0 0x6DF1u   /* #6cbe8c */
#define YM_COL1 0x8E75u   /* #8fcea8 */
#define YM_COLFX 0x4D4Eu   /* #4cab71 */
#define YM_COLLFO 0xBF19u   /* #bae0c9 */
#define YM_PA 0x00FF64u          /* the synth's pads */

/* (0.7, JJ) the original's panel (UX: ux/yei-controles/cruce-con-los-originales/): the knobs in its order, four pages
 * and FX; a pad a switch. A sound of before 0.7 goes to the engine's MINI_LAW 2 (eng_ladder.c mini_up, the same sound)
 * when one of the new controls is first moved; a sound of before 0.6.4 (MINI_LAW 0) has no such copy: they stay still */
#define YM_KR1 (YEI_K_OWN + 0u)    /* OSC-1 RANGE */
#define YM_KW1 (YEI_K_OWN + 1u)    /* OSC-1 WAVEFORM */
#define YM_KR2 (YEI_K_OWN + 2u)
#define YM_KF2 (YEI_K_OWN + 3u)    /* OSC-2 FREQUENCY */
#define YM_KW2 (YEI_K_OWN + 4u)
#define YM_KR3 (YEI_K_OWN + 5u)
#define YM_KF3 (YEI_K_OWN + 6u)
#define YM_KW3 (YEI_K_OWN + 7u)
#define YM_KL1 (YEI_K_OWN + 8u)    /* the mixer's OSC 1 VOLUME */
#define YM_KNL (YEI_K_OWN + 9u)    /* .. NOISE VOLUME */
#define YM_KMIX (YEI_K_OWN + 10u)  /* MODULATION MIX */
#define YM_KMOD (YEI_K_OWN + 11u)  /* the modulation's amount (the wheel adds to it) */
#define YM_KKB (YEI_K_OWN + 12u)   /* KEYBOARD CONTROL 1 and 2 as one knob: 0, 1/3, 2/3, FULL */
static uint32_t ym_trk(const track_t *t);
static const char *const YM_RN[6] = {"LO", "32'", "16'", "8'", "4'", "2'"};
static const char *const YM_WN[7] = {"TRI", "SHARK", "SAW", "SQR", "WIDE", "NARR", "PULSE"};
static const char *const YM_W3N[7] = {"TRI", "R.SAW", "SAW", "SQR", "WIDE", "NARR", "PULSE"};

/* the values of the original's panel as they are, or as mini_up would make them (a sound not yet there: a copy) */
static const int16_t *ym_v2(const track_t *t)
{
    static int16_t c[P_COUNT];
    uint32_t i;
    if (t->p[MINI_LAW] == 2)
        return t->p;
    for (i = 0; i < P_COUNT; i++)
        c[i] = t->p[i];
    mini_up(c);
    return c;
}
static uint32_t ym_place(uint32_t id)
{
    static const uint8_t PL[12] = {MINI_S1, MINI_S1, MINI_S2, MINI_F2, MINI_S2, MINI_S3, MINI_F3, MINI_S3,
                                   MINI_L1, MINI_NL, MINI_MMIX, MINI_MAMT};
    return id >= YM_KR1 && id <= YM_KMOD ? PL[id - YM_KR1] : P_COUNT;
}
static int ym_tenths(char *v, int32_t x)
{
    x = clamp(x, 0, 100);
    fmt_int(v, x / 10);
    v += str_len(v);
    *v++ = '.', *v++ = (char)('0' + x % 10), *v = 0;
    return (int)x;
}
static int ymono_kshow(const track_t *t, uint32_t id, char *v)
{
    const int16_t *q = ym_v2(t);
    int32_t x = id >= YM_KR1 && id <= YM_KMOD ? q[ym_place(id)] : 0;
    if (q[MINI_LAW] != 2 && id >= YM_KR1 && id <= YM_KMOD) {   /* (a sound of before 0.6.4) */
        str_cpy(v, "--", 24);
        return 0;
    }
    switch (id) {
    case YM_KKB: {
        static const char *const N[4] = {"OFF", "1/3", "2/3", "FULL"};
        str_cpy(v, N[ym_trk(t) & 3u], 24);
        return (int)(ym_trk(t) & 3u) * 100 / 3;
    }
    case YM_KR1: case YM_KR2: case YM_KR3:
        str_cpy(v, YM_RN[(x / 7) % 6], 24);
        return (x / 7) % 6 * 20;
    case YM_KW1: case YM_KW2: case YM_KW3:
        str_cpy(v, (id == YM_KW3 ? YM_W3N : YM_WN)[x % 7], 24);
        return x % 7 * 100 / 6;
    case YM_KF2: case YM_KF3: {                         /* semitones, signed, a decimal */
        int32_t d = (x - 64) * 10 / 8, n = d < 0 ? -d : d;
        char *w = v;
        *w++ = d < 0 ? '-' : '+';
        fmt_int(w, n / 10);
        w += str_len(w);
        *w++ = '.', *w++ = (char)('0' + n % 10), *w = 0;
        return clamp((x - 8) * 100 / 112, 0, 100);
    }
    case YM_KL1: case YM_KNL: case YM_KMIX: case YM_KMOD:
        return ym_tenths(v, (x * 100 + 63) / 127);
    }
    return -1;
}
static void ymono_kturn(track_t *t, uint32_t id, int32_t s)
{
    uint32_t pl = ym_place(id);
    int32_t x;
    if (id == YM_KKB) {
        yei_put(t, MINI_TRK, clamp((int32_t)ym_trk(t) + (s > 0 ? 1 : -1), 0, 3) + 1);
        return;
    }
    if (pl >= P_COUNT || !mini_up(t->p))
        return;
    x = t->p[pl];
    switch (id) {
    case YM_KR1: case YM_KR2: case YM_KR3:              /* (a selector: a position a click, however fast the turn: the */
        s = s > 0 ? 1 : -1;                             /* place's 0..127 makes jr106.c jr_turn accelerate it) */
        yei_put(t, pl, x % 7 + 7 * clamp(x / 7 + s, 0, 5));
        break;
    case YM_KW1: case YM_KW2: case YM_KW3:
        s = s > 0 ? 1 : -1;
        yei_put(t, pl, x / 7 * 7 + clamp(x % 7 + s, 0, x % 7 == 6 ? 6 : 5));   /* (PULSE, a sound of before's: left, not come back to) */
        break;
    case YM_KF2: case YM_KF3:
        yei_put(t, pl, clamp(x + s, 8, 120));
        break;
    default:
        yei_put(t, pl, clamp(x + s, 0, 127));
    }
}
static uint32_t ymono_kparam(uint32_t id) { return ym_place(id); }

/* the pads: 0 FLT EG, 1 LFO (the modulation's two sources: off, OSC 3 and NOISE), 2 GLIDE, 3 DECAY, 4 OSC MOD, 5 OSC 3
 * KEYB, 6 7 8 9 the mixer's OSC 1 2 3 NOISE, 10 PINK, 11 FILTER MOD, 12 13 KEYBOARD CONTROL 1 and 2 (1/3 and 2/3, summed),
 * 14 VOICE (ours: POLY MONO LEGATO) */
static const struct { uint8_t sw2, bit; const char *say; } YM_SW[15] = {
    {1, 2, "MOD SRC FLT EG "}, {1, 4, "MOD SRC LFO "}, {2, 0, 0}, {2, 0, 0}, {0, 32, "OSC MOD "}, {1, 1, "OSC 3 KEYB "},
    {0, 1, "OSC 1 "}, {0, 2, "OSC 2 "}, {0, 4, "OSC 3 "}, {0, 8, "NOISE "}, {0, 16, "PINK "}, {0, 64, "FILTER MOD "},
    {2, 0, 0}, {2, 0, 0}, {2, 0, 0}};
static uint32_t ym_trk(const track_t *t) { return t->p[MINI_TRK] > 0 ? (uint32_t)clamp(t->p[MINI_TRK] - 1, 0, 3) : 1u; }
static ypn_keep_t ym_rel;                        /* the release DECAY (pad 4) puts back */

static void ymono_press(int p)
{
    track_t *t = TSEL;
    if (p < 0 || p > 14)
        return;
    if (YM_SW[p].sw2 < 2u) {
        uint32_t pl = YM_SW[p].sw2 ? MINI_SW2 : MINI_SW;
        if (!mini_up(t->p))
            return;
        yei_put(t, pl, t->p[pl] ^ YM_SW[p].bit);
        ui_say(YM_SW[p].say, t->p[pl] & YM_SW[p].bit ? "ON" : "OFF");
    } else if (p == 2) {
        ypn_glide(t);
    } else if (p == 3) {                        /* DECAY: the note let go falls with the decay; off, at once */
        if (t->p[P_REL] > 8) {
            ypn_keep(&ym_rel, t->p[P_REL]);
            yei_put(t, P_REL, 4);
        } else {
            yei_put(t, P_REL, ypn_more(t->p[P_DEC], ypn_kept(&ym_rel, 9)));
        }
        ui_say("DECAY ", t->p[P_REL] > 8 ? "ON" : "OFF");
    } else if (p == 12 || p == 13) {            /* KEYBOARD CONTROL 1: a third; 2: two thirds; both: all of it */
        static const char *const N[4] = {"OFF", "1/3", "2/3", "FULL"};
        uint32_t k = ym_trk(t) ^ (p == 12 ? 1u : 2u);
        yei_put(t, MINI_TRK, (int32_t)k + 1);
        ui_say("KEYB CONTROL ", N[k]);
    } else {                                    /* VOICE: POLY, MONO (each note again), LEGATO */
        static const char *const VN[3] = {"POLY", "MONO", "LEGATO"};
        int32_t v = t->p[P_VOICE] >= V_LEGATO ? V_POLY : t->p[P_VOICE] + 1;
        yei_put(t, P_VOICE, v);
        ui_say("VOICE ", VN[v]);
    }
}

static int ymono_lit(int p)
{
    const track_t *t = TSEL;
    if (p < 0 || p > 14)
        return 0;
    if (YM_SW[p].sw2 < 2u)
        return (ym_v2(t)[YM_SW[p].sw2 ? MINI_SW2 : MINI_SW] & YM_SW[p].bit) != 0;
    if (p == 2)
        return t->p[P_GLIDE] != 0;
    if (p == 3)
        return t->p[P_REL] > 8;
    if (p == 12)
        return ym_trk(t) & 1u;
    if (p == 13)
        return (ym_trk(t) >> 1) & 1u;
    return ypn_step((uint32_t)clamp(t->p[P_VOICE], V_POLY, V_LEGATO), 3);
}

static ypn_hold_t ym_seq;
static void ymono_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    ypn_momentary(&ym_seq, t, P_GLIDE, ypn_more(t->p[P_GLIDE], ypn_kept(&ypn_glide_k, YPN_GLIDE_DEF)), held,
                  "GLIDE SWITCH ");         /* (QA: was "GLIDE OFF: OFF") */
}

static const yei_opt_t ym_opt[] = {{"VOICE", {"POLY", "MON", "LEG"}}, {0}};
static const yei_psec_t YM_PSEC[] = {{"MOD SRC", 0, 1}, {"PLAY", 2, 3}, {"OSC", 4, 5}, {"MIXER", 6, 7}, {"MIXER", 8, 10},
                                     {"MODIFIERS", 11, 13}, {0}};
/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t YM_KS_0[] = {{"CONTROLLERS", 0, 2}, {"LFO", 3, 3}, {"WHEEL", 4, 4}, {0}};
static const yei_psec_t YM_KS_1[] = {{"OSC-1", 0, 1}, {"OSC-2", 2, 3}, {"OSC-2", 4, 4}, {"OSC-3", 5, 7}, {0}};
static const yei_psec_t YM_KS_2[] = {{"MIXER", 0, 3}, {"EXTRA", 4, 5}, {0}};
static const yei_psec_t YM_KS_3[] = {{"FILTER", 0, 3}, {"FILTER CONTOUR", 4, 6}, {0}};
static const yei_psec_t YM_KS_FX[] = {{"TEMPO", 0, 0}, {"SOUND", 1, 1}, {"REVERB", 2, 3}, {"DELAY", 4, 6}, {"OUTPUT", 7, 7}, {0}};
static const char *const YM_DIAL[YEI_NPG][8] = {
    {"TUNE", "GLIDE", "MOD MIX", "RATE", "MOD"},
    {"RANGE", "WAVE", "RANGE", "FREQ", "WAVE", "RANGE", "FREQ", "WAVE"},
    {"OSC 1", "OSC 2", "OSC 3", "NOISE", "DRIVE", "WIDTH"},
    {"CUTOFF", "EMPH", "AMOUNT", "KEYB", "ATTACK", "DECAY", "SUST"},
    {"BPM", "VINTAGE", "TIME", "LEVEL", "TYPE", "TIME", "LEVEL", "LEVEL"}};
#define YM_NO {"", 0, YEI_K_NONE, 0, 0}
const yei_panel_t YEI_PMONO = {
    .tint = {{0x00FFA4, 0x5AFF35}, {0x00FFA4, 0x00FF64, 0x5AFF35}, {0x00FFA4, 0x00FF78, 0x1DFF55, 0x5AFF35}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .opt = ym_opt,
    .engi = ENGI_LADDER,
    .logo = "J-MINI",
    .model = "MINI",
    .band = 0x3C6Cu,   /* #3e8f62 */
    .band2 = 0x08E2u,   /* #0e1f16: the band at 22 % */
    .seg = 0x6DF1u,   /* #6cbe8c: the preset number, the bars' colour */
    .pg = {
        {"CTRL", YM_COL0, {{"TUN", "TUNE", YEI_K_TUNE, 0, 0}, {"GLI", "GLIDE", P_GLIDE, 0, 0},
            {"MIX", "MOD MIX", YM_KMIX, 0, 0}, {"RTE", "LFO RATE", P_LRATE, 0, YM_COLLFO},
            {"MOD", "MOD AMOUNT", YM_KMOD, 0, 0}, YM_NO, YM_NO, YM_NO}},
        {"OSC", YM_COL0, {{"RNG", "OSC-1 RANGE", YM_KR1, 0, 0}, {"WAV", "OSC-1 WAVE", YM_KW1, 0, 0},
            {"RNG", "OSC-2 RANGE", YM_KR2, 0, 0}, {"FRQ", "OSC-2 FREQ", YM_KF2, 0, 0},
            {"WAV", "OSC-2 WAVE", YM_KW2, 0, 0}, {"RNG", "OSC-3 RANGE", YM_KR3, 0, 0},
            {"FRQ", "OSC-3 FREQ", YM_KF3, 0, 0}, {"WAV", "OSC-3 WAVE", YM_KW3, 0, 0}}},
        {"MIXER", YM_COL1, {{"O1", "OSC 1 VOLUME", YM_KL1, 0, 0}, {"O2", "OSC 2 VOLUME", P_E3, 0, 0},
            {"O3", "OSC 3 VOLUME", P_E4, 0, 0}, {"NOI", "NOISE VOLUME", YM_KNL, 0, 0},
            {"DRV", "MIXER DRIVE", P_E7, 0, 0}, {"PW", "PULSE WIDTH", P_ED_FX, 0, 0}, YM_NO, YM_NO}},
        {"FILTER", YM_COL1, {{"CUT", "CUTOFF", P_E5, 0, 0}, {"EMP", "EMPHASIS", P_E6, 0, 0},
            {"ENV", "CONTOUR", P_ED_FLT, 2, 0}, {"KBD", "KEYB CONTROL", YM_KKB, 1, 0}, {"F-A", "F-ATTACK", MINI_FATK, 0, 0},
            {"F-D", "F-DECAY", MINI_FDEC, 0, 0}, {"F-S", "F-SUSTAIN", MINI_FSUS, 0, 0}, YM_NO}},
        YEI_FX_PAGE_INS(YM_COLFX),
    },
    .page0 = 1,
    .pad = {
        {"FLT EG", YM_PA}, {"LFO", YM_PA}, {"GLIDE", YM_PA, "GLID"}, {"DECAY", YM_PA, "DEC"}, {"OSC MOD", YM_PA},
        {"OSC3 KEYB", YM_PA, "3 KB"}, {"OSC 1", YM_PA}, {"OSC 2", YM_PA}, {"OSC 3", YM_PA}, {"NOISE", YM_PA, "NOIS"},
        {"PINK", YM_PA}, {"FLT MOD", YM_PA}, {"KB 1", YM_PA}, {"KB 2", YM_PA}, {"VOICE", YM_PA, "VOIC"}, YEI_PAD_FREE,
    },
    .psec = YM_PSEC,
    .kshow = ymono_kshow,
    .kturn = ymono_kturn,
    .kparam = ymono_kparam,
    .pad_press = ymono_press,
    .pad_lit = ymono_lit,
    .seq_btn = ymono_seq,
    .seq_name = {"GLIDE"},
    .ksec = {YM_KS_0, YM_KS_1, YM_KS_2, YM_KS_3, YM_KS_FX},
    .kdial = YM_DIAL,
};
