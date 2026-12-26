/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-MINI's panel (the classic three-oscillator mono synth; LADDER, eng_ladder.c, engine 14), as the approved
 * design has it (edicion-especial/fuente/build.py SYN: J-MINI), on the panel framework (yei_panel.h).
 *   KNOBS    CTRL:   TUNE (its own, 2.5 semitones either way, saved with the sound; MENU's is the instrument's), GLIDE,
 *                    MODULATION MIX, LFO RATE, LFO WAVE (triangle or square: the reissue's, its RATE pulled out)
 *            OSC:    each oscillator's RANGE, FREQUENCY, WAVEFORM
 *            MIXER:  OSC 1 2 3, NOISE (no EXTERNAL INPUT, MAIN OUTPUT, A-440, PHONES: JJ)
 *            FILTER: CUTOFF, EMPHASIS, AMOUNT OF CONTOUR, the filter's ATTACK DECAY SUSTAIN
 *   PADS     the original's switches (ymono_press); one that chooses between two says the one chosen, always lit
 *   FADERS   the volume's ATTACK DECAY SUSTAIN; the fourth has nothing to do: DECAY, the switch, is the release
 *   SEQ      GLIDE, a switch (on with the time GLIDE keeps, or the preset's when longer) */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, the same tone on every page (JJ, 25-Dec;
 * the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define YM_COL0 0x6DF1u   /* #6cbe8c */
#define YM_COL1 YM_COL0
#define YM_COLFX YM_COL0
#define YM_COLLFO 0xBF19u   /* #bae0c9 */
#define YM_PA 0x00FF64u          /* the synth's pads */

/* (0.7, JJ) the original's panel (UX: ux/yei-controles/cruce-con-los-originales/): the knobs in its order, four pages
 * and FX; a pad a switch. (A sound of before is brought to it as it is loaded:
 * engines.c yei_today) */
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
#define YM_KTUN (YEI_K_OWN + 11u)  /* TUNE */
#define YM_KLW (YEI_K_OWN + 12u)   /* the LFO's wave */
#define YM_KAMT (YEI_K_OWN + 13u)  /* AMOUNT OF CONTOUR */
static const char *const YM_RN[6] = {"LO", "32'", "16'", "8'", "4'", "2'"};
static const char *const YM_WN[7] = {"TRI", "SHARK", "SAW", "SQR", "WIDE", "NARR", "PULSE"};
static const char *const YM_W3N[7] = {"TRI", "R.SAW", "SAW", "SQR", "WIDE", "NARR", "PULSE"};

static uint32_t ym_place(uint32_t id)
{
    static const uint8_t PL[14] = {MINI_S1, MINI_S1, MINI_S2, MINI_F2, MINI_S2, MINI_S3, MINI_F3, MINI_S3,
                                   MINI_L1, MINI_NL, MINI_MMIX, MINI_TUNE, P_LWAVE, P_ED_FLT};
    return id >= YM_KR1 && id <= YM_KAMT ? PL[id - YM_KR1] : P_COUNT;
}
static int ym_tenths(char *v, int32_t x)
{
    x = clamp(x, 0, 100);
    fmt_int(v, x / 10);
    v += str_len(v);
    *v++ = '.', *v++ = (char)('0' + x % 10), *v = 0;
    return (int)x;
}
/* a contour's time as the original's panel prints it: milliseconds, from a second on seconds */
static int ym_time(char *v, int32_t x)
{
    uint32_t ms = (uint32_t)((((uint64_t)(1u << 24) * CTL * 1000u) / FS) / ENV_LIN[x & 127]);
    if (ms < 995u) {
        ms = ms < 100u ? ms : (ms + 5u) / 10u * 10u;
        fmt_int(v, (int32_t)ms), str_cpy(v + str_len(v), "ms", 8);
    } else {
        ms = (ms + 50u) / 100u;
        fmt_int(v, (int32_t)(ms / 10u)), v += str_len(v);
        if (ms < 100u)
            *v++ = '.', *v++ = (char)('0' + ms % 10u);
        str_cpy(v, "s", 8);
    }
    return (int)(x * 100 / 127);
}
static int ymono_kshow(const track_t *t, uint32_t id, char *v)
{
    int32_t x = id >= YM_KR1 && id <= YM_KAMT ? t->p[ym_place(id)] : 0;
    switch (id) {
    case P_E5:                                          /* CUTOFF: -5 .. +5, 0 in the middle, as printed there */
        x = jr_target(t, P_E5) * 100 / 127 - 50;
        str_cpy(v, !x ? "" : x < 0 ? "-" : "+", 24);
        ym_tenths(v + str_len(v), x < 0 ? -x : x);
        return x + 50;
    case YM_KAMT:                                       /* 0 .. 10; a sound saved with it upside down says so until it is turned */
        str_cpy(v, x < 0 ? "-" : "", 24);
        x = x < 0 ? -x : x;
        ym_tenths(v + str_len(v), (x > 63 ? 63 : x) * 100 / 63);
        return (x > 63 ? 63 : x) * 100 / 63;
    case MINI_FATK: case MINI_FDEC:
        return ym_time(v, jr_target(t, id));
    case P_ATK: case P_DEC:
        return ym_time(v, t->p[id]);
    case P_REL:                                         /* (the fourth fader) */
        str_cpy(v, MINI_DECAY(t->p) ? "DECAY" : "CUT", 24);
        return 0;
    case YM_KLW:
        str_cpy(v, x == 3 ? "SQR" : "TRI", 24);
        return x == 3 ? 100 : 0;
    case YM_KTUN: {                                     /* semitones, signed, a decimal */
        int32_t c = (x - 64) * 4, n = ((c < 0 ? -c : c) + 5) / 10;
        str_cpy(v, !n ? "" : c < 0 ? "-" : "+", 24);
        ym_tenths(v + str_len(v), n);
        return clamp((x - 2) * 100 / 124, 0, 100);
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
    case YM_KL1: case YM_KNL: case YM_KMIX:
        return ym_tenths(v, (x * 100 + 63) / 127);
    }
    return -1;
}
static void ymono_kturn(track_t *t, uint32_t id, int32_t s)
{
    uint32_t pl = ym_place(id);
    int32_t x;
    if (pl >= P_COUNT)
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
    case YM_KTUN:
        yei_put(t, pl, clamp(x + s, 2, 126));
        break;
    case YM_KAMT:
        yei_put(t, pl, clamp(x + s, 0, 63));
        break;
    case YM_KLW:
        yei_put(t, pl, s > 0 ? 3 : 1);
        break;
    default:
        yei_put(t, pl, clamp(x + s, 0, 127));
    }
    if ((id == YM_KMIX || id == YM_KLW) && !(t->p[MINI_SW] & 96))
        ui_message("OSC/FLT MOD OFF");             /* (nothing to hear) */
}
/* the faders: the volume's three; the fourth shows what DECAY, the switch, makes of the release */
static int32_t ymono_adsr(track_t *t, uint32_t i, int32_t v)
{
    (void)v;
    return i == 3u ? MINI_DECAY(t->p) ? t->p[P_DEC] : 4 : -1;
}
static uint32_t ymono_kparam(uint32_t id) { return ym_place(id); }

/* the pads: 0 the modulation's first source (OSC 3 or the filter's contour), 1 its second (NOISE or the LFO), 2 GLIDE,
 * 3 DECAY, 4 OSC MOD, 5 OSC 3 KEYB, 6 7 8 9 the mixer's OSC 1 2 3 NOISE, 10 the noise WHITE or PINK, 11 FILTER MOD,
 * 12 13 KEYBOARD CONTROL 1 and 2 (1/3 and 2/3, summed), 14 POLY (ours: off, one note as the original; 0.9.1, JJ) */
static const struct { uint8_t sw2, bit; const char *say; const char *of[2]; } YM_SW[15] = {
    {1, 2, 0, {"OSC 3", "FILTER EG"}}, {1, 4, 0, {"NOISE", "LFO"}}, {2}, {1, 8, "DECAY "}, {0, 32, "OSC MOD "}, {1, 1, "OSC 3 KEYB "},
    {0, 1, "OSC 1 "}, {0, 2, "OSC 2 "}, {0, 4, "OSC 3 "}, {0, 8, "NOISE "}, {0, 16, 0, {"WHITE", "PINK"}},
    {0, 64, "FILTER MOD "}, {2}, {2}, {2}};
static uint32_t ym_trk(const track_t *t) { return t->p[MINI_TRK] > 0 ? (uint32_t)clamp(t->p[MINI_TRK] - 1, 0, 3) : 1u; }
static uint32_t ym_on(const track_t *t, int p) { return (t->p[YM_SW[p].sw2 ? MINI_SW2 : MINI_SW] & YM_SW[p].bit) != 0; }

static void ymono_press(int p)
{
    static const char *const SRC[3][2] = {{"OSC 3", "FILTER EG"}, {"NOISE", "LFO"}, {"WHITE", "PINK"}};
    track_t *t = TSEL;
    if (p < 0 || p > 14)
        return;
    if (YM_SW[p].sw2 < 2u) {
        uint32_t pl = YM_SW[p].sw2 ? MINI_SW2 : MINI_SW;
        yei_put(t, pl, t->p[pl] ^ YM_SW[p].bit);
        if (YM_SW[p].say)
            ui_say(YM_SW[p].say, ym_on(t, p) ? "ON" : "OFF");
        else
            ui_two("", SRC[p == 10 ? 2 : p][0], SRC[p == 10 ? 2 : p][1], (int)ym_on(t, p));
    } else if (p == 2) {
        ypn_glide(t);
    } else if (p < 14) {                        /* KEYBOARD CONTROL 1: a third; 2: two thirds; both: all of it */
        static const char *const N[4] = {"OFF", "1/3", "2/3", "FULL"};
        uint32_t k = ym_trk(t) ^ (p == 12 ? 1u : 2u);
        yei_put(t, MINI_TRK, (int32_t)k + 1);
        ui_say("KBD CONTROL ", N[k]);
    } else {                                    /* POLY: ours; off, the original: one note, the lowest key, no new attack */
        int on = t->p[P_VOICE] != V_POLY;       /* while a key is held (a sound saved MONO stays so until it is pressed) */
        yei_put(t, P_VOICE, on ? V_POLY : V_LEGATO);
        yei_put(t, P_PRIO, on ? 0 : 1);
        ui_say("POLY ", on ? "ON" : "OFF");
    }
}

static int ymono_lit(int p)
{
    const track_t *t = TSEL;
    if (p < 0 || p > 14)
        return 0;
    if (YM_SW[p].sw2 < 2u)
        return YM_SW[p].say ? (int)ym_on(t, p) : ypn_step(ym_on(t, p), 2);
    if (p == 2)
        return t->p[P_GLIDE] != 0;
    if (p < 14)
        return (ym_trk(t) >> (p - 12)) & 1u;
    return t->p[P_VOICE] == V_POLY;
}
static const char *ymono_label(int p) { return p >= 0 && p < 15 ? YM_SW[p].of[ym_on(TSEL, p)] : 0; }

static ypn_hold_t ym_seq;
static void ymono_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    ypn_momentary(&ym_seq, t, P_GLIDE, ypn_more(t->p[P_GLIDE], ypn_kept(&ypn_glide_k, YPN_GLIDE_DEF)), held,
                  "GLIDE SWITCH ");         /* (QA: was "GLIDE OFF: OFF") */
}

static const yei_psec_t YM_PSEC[] = {{"MOD SRC", 0, 1}, {"PLAY", 2, 3}, {"OSC", 4, 5}, {"MIXER", 6, 7}, {"MIXER", 8, 10},
                                     {"MODIFIERS", 11, 13}, {0}};
/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t YM_KS_0[] = {{"CONTROLLERS", 0, 2}, {"LFO", 3, 3, 1}, {"LFO", 4, 4, 1}, {0}};
static const yei_psec_t YM_KS_1[] = {{"OSCILLATOR-1", 0, 1}, {"OSCILLATOR-2", 2, 3, 1}, {"OSCILLATOR-2", 4, 4, 1}, {"OSCILLATOR-3", 5, 7, 2}, {0}};
static const yei_psec_t YM_KS_2[] = {{"MIXER", 0, 3}, {0}};
static const yei_psec_t YM_KS_3[] = {{"FILTER", 0, 3}, {"FILTER", 4, 5}, {0}};
static const yei_psec_t YM_KS_FX[] = {{"SOUND", 0, 0}, {"REVERB", 1, 2, 2}, {"ECHO", 3, 6, 1}, {"OUTPUT", 7, 7}, {0}};
static const char *const YM_DIAL[YEI_NPG][8] = {
    {"TUNE", "GLIDE", "MODULATION MIX", "RATE", "WAVE"},
    {"RANGE", "WAVEFORM", "RANGE", "FREQUENCY", "WAVEFORM", "RANGE", "FREQUENCY", "WAVEFORM"},
    {"OSC 1", "OSC 2", "OSC 3", "NOISE"},
    {"CUTOFF FREQ", "EMPHASIS", "AMOUNT", "ATTACK TIME", "DECAY TIME", "SUSTAIN LEVEL"},
    {"VINTAGE", "TIME", "LEVEL", "HEADS", "TIME", "REPEAT", "LEVEL", "LEVEL"}};
#define YM_NO {"", 0, YEI_K_NONE, 0, 0}
const yei_panel_t YEI_PMONO = {
    .tint = {{0x00FFA4, 0x5AFF35}, {0x00FFA4, 0x00FF64, 0x5AFF35}, {0x00FFA4, 0x00FF78, 0x1DFF55, 0x5AFF35}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .engi = ENGI_LADDER,
    .logo = "J-MINI",
    .ename = "LOUDNESS CONTOUR",
    .norel = 1,
    .model = "MINI",
    .band = 0x2AE8u,   /* #295d41 */
    .band2 = 0x08E2u,   /* #0e1f16: the band at 22 % */
    .seg = 0x6DF1u,   /* #6cbe8c: the preset number, the bars' colour */
    .pg = {
        {"CTRL", YM_COL0, {{"TUN", "TUNE", YM_KTUN, 0, 0}, {"GLI", "GLIDE", P_GLIDE, 0, 0},
            {"MIX", "MODULATION MIX", YM_KMIX, 0, 0}, {"RTE", "LFO RATE", P_LRATE, 0, YM_COLLFO},
            {"WAV", "LFO WAVE", YM_KLW, 1, YM_COLLFO}, YM_NO, YM_NO, YM_NO}},
        {"OSC", YM_COL0, {{"RNG", "OSC-1 RANGE", YM_KR1, 0, 0}, {"WAV", "OSC-1 WAVEFORM", YM_KW1, 0, 0},
            {"RNG", "OSC-2 RANGE", YM_KR2, 0, 0}, {"FRQ", "OSC-2 FREQUENCY", YM_KF2, 0, 0},
            {"WAV", "OSC-2 WAVEFORM", YM_KW2, 0, 0}, {"RNG", "OSC-3 RANGE", YM_KR3, 0, 0},
            {"FRQ", "OSC-3 FREQUENCY", YM_KF3, 0, 0}, {"WAV", "OSC-3 WAVEFORM", YM_KW3, 0, 0}}},
        {"MIXER", YM_COL1, {{"O1", "OSC 1 VOLUME", YM_KL1, 0, 0}, {"O2", "OSC 2 VOLUME", P_E3, 0, 0},
            {"O3", "OSC 3 VOLUME", P_E4, 0, 0}, {"NOI", "NOISE VOLUME", YM_KNL, 0, 0},
            YM_NO, YM_NO, YM_NO, YM_NO}},   /* (0.9.1, JJ: the original's only; DRIVE and PULSE WIDTH stay in the sounds) */
        {"FILTER", YM_COL1, {{"CUT", "CUTOFF FREQUENCY", P_E5, 0, 0}, {"EMP", "EMPHASIS", P_E6, 0, 0},
            {"AMT", "AMOUNT OF CONTOUR", YM_KAMT, 0, 0}, {"F-A", "FILTER ATTACK TIME", MINI_FATK, 0, 0},
            {"F-D", "FILTER DECAY TIME", MINI_FDEC, 0, 0}, {"F-S", "FILTER SUST LEVEL", MINI_FSUS, 0, 0}, YM_NO, YM_NO}},
        YEI_FX_PAGE_INS(YM_COLFX),
    },
    .page0 = 1,
    .pad = {
        {"MOD SRC 1", YM_PA, "OSC 3"}, {"MOD SRC 2", YM_PA, "LFO"}, {"GLIDE", YM_PA, "GLIDE"}, {"DECAY", YM_PA, "DECAY"}, {"OSC MOD", YM_PA, "OSC MOD"},
        {"OSC3 KEYB", YM_PA, "3 KEYB"}, {"OSC 1", YM_PA, "OSC 1"}, {"OSC 2", YM_PA, "OSC 2"}, {"OSC 3", YM_PA, "OSC 3"}, {"NOISE", YM_PA, "NOISE"}, {"NOISE COL", YM_PA, "WHITE"}, {"FLT MOD", YM_PA, "FILTER MOD"}, {"KB 1", YM_PA}, {"KB 2", YM_PA}, {"POLY", YM_PA, "POLY"}, YEI_PAD_FREE,
    },
    .psec = YM_PSEC,
    .kshow = ymono_kshow,
    .kturn = ymono_kturn,
    .kparam = ymono_kparam,
    .pad_press = ymono_press,
    .pad_lit = ymono_lit,
    .pad_label = ymono_label,
    .adsr = ymono_adsr,
    .seq_btn = ymono_seq,
    .seq_name = {"GLIDE"},
    .ksec = {YM_KS_0, YM_KS_1, YM_KS_2, YM_KS_3, YM_KS_FX},
    .kdial = YM_DIAL,
};
