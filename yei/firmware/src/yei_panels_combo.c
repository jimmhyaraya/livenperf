/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition (JJ, 25-Dec): J-FISA's panel, the 60s transistor combo organ's own tabs in their order (UX:
 * ux/yei-controles/j-fisa/), on the panel framework (yei_panel.h); WHEEL, eng_wheel.c on je_fisa.c, engine 7.
 *   K1..K8   ORGAN:   BASS VOLUME (the grey keys'), VIBRATO SPEED and PERC LEVEL (trimmers inside the original)
 *            FX:      J-106's
 *   PADS 1   VOICES: BASS 16, STRINGS 16, FLUTE 8, OBOE 8, TRUMPET 8, STRINGS 8, FLUTE 4, STRINGS 4, 2 2/3, BRILLIANT: any of
 *            them, they add up | VIBRATO: FAST, HEAVY, ON | PERCUSSION: SHORT, ON
 *   PADS 2   BOOSTER: 16' 8' 4' 2 2/3' ALL, MULTI-TONE (they open with the pedal) | BASS: ON (the grey keys play the
 *            bass), SHARP, PERCUSSION
 *   WHEEL    nothing: the original has none, and no rotary (JJ, 26-Dec; it was the rotary's lever)
 *   Not here yet: BRUSH CYMBAL and DRUM (last, JJ). Gone, and brought to the tabs in the sounds that had them (eng_wheel.c
 *   fisa_up): the registrations, SUB BODY TOP, CLICK, DRIVE, the LFO's WAVE and DELAY. GLIDE, TREMOLO, SPREAD, RANGE
 *   and CHORUS stay in those sounds; TUNE is MENU's */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, the same tone on every page (JJ, 25-Dec); the pads the same hue at
 * full saturation */
#define YC_COL0 0xE329u   /* #e0664a */
#define YC_COLFX YC_COL0
#define YC_PA 0xFF3C18u          /* the synth's pads: a coral (0.6: 0xFF3000 on the LEDs was TAP's red, or nearly) */

/* a pad: the value it is a bit of (eng_wheel.c FS_*), the bit, and what it says; [1]: the page's own 0 .. 14 */
static const struct { uint8_t id, bit; const char *say, *on, *off; } YC_SW[2][15] = {
    {{FS_TAB, 1, "BASS 16 "}, {FS_TAB, 2, "STRINGS 16 "}, {FS_TAB, 4, "FLUTE 8 "}, {FS_TAB, 8, "OBOE 8 "}, {FS_TAB, 16, "TRUMPET 8 "},
     {FS_TAB, 32, "STRINGS 8 "}, {FS_TAB, 64, "FLUTE 4 "}, {FS_TAB2, 1, "STRINGS 4 "}, {FS_TAB2, 2, "2 2/3 "}, {FS_TAB2, 4, "BRILLIANT "},
     {FS_VIB, 1, "VIB ", "FAST", "SLOW"}, {FS_VIB, 2, "VIB ", "HEAVY", "LIGHT"}, {FS_VIB, 4, "VIBRATO "},
     {FS_PER, 1, "", "SHORT", "LONG"}, {FS_PER, 2, "PERC "}},
    {{FS_BOO, 1, "BOOST 16 "}, {FS_BOO, 2, "BOOST 8 "}, {FS_BOO, 4, "BOOST 4 "}, {FS_BOO, 8, "BOOST 2 2/3 "}, {FS_BOO, 16, "BOOST ALL "},
     {FS_BOO, 32, "MULTI-TONE "}, {FS_BAS, 1, "BASS KEYS "}, {FS_BAS, 2, "BAS ", "SHARP", "SOFT"}, {FS_BAS, 4, "BASS PERC "},
     {0}, {0}, {0}, {0}, {0}, {0}}};

static int ycombo_on(int p)
{
    uint32_t g = p >= 16, i = (uint32_t)p & 15u;
    return p >= 0 && p < 31 && i < 15u && YC_SW[g][i].bit && (TSEL->p[YC_SW[g][i].id] & YC_SW[g][i].bit) != 0;
}
/* the switches between two that have a name each (JJ): always lit, the pad says the one chosen */
static const yei_opt_t YCB_OPT[] = {{"VIB FAST", {"SLOW", "FAST"}}, {"VIB HEAVY", {"LIGHT", "HEAVY"}}, {"PERC SHRT", {"LONG", "SHORT"}},
                                   {"BASS SHRP", {"SOFT", "SHARP"}}, {0}};
static int ycombo_lit(int p)
{
    return p >= 0 && p < 31 && (p & 15) < 15 && YC_SW[p >= 16][p & 15].on ? ypn_step(ycombo_on(p) != 0, 2) : ycombo_on(p);
}
static void ycombo_press(int p)
{
    uint32_t g = p >= 16, i = (uint32_t)p & 15u;
    track_t *t = TSEL;
    if (p < 0 || p > 30 || i > 14u || !YC_SW[g][i].bit)
        return;
    yei_put(t, YC_SW[g][i].id, t->p[YC_SW[g][i].id] ^ YC_SW[g][i].bit);
    if (YC_SW[g][i].on)
        ui_two(YC_SW[g][i].say, YC_SW[g][i].off, YC_SW[g][i].on, ycombo_on(p));
    else
        ui_say(YC_SW[g][i].say, ycombo_on(p) ? "ON" : "OFF");
}

static const yei_psec_t YCB_PSEC[] = {{"VOICES", 0, 7}, {"VOICES", 8, 9}, {"VIBRATO", 10, 12}, {"PERCUSSION", 13, 14}, {"BOOSTER", 16, 21}, {"BASS", 22, 23}, {"BASS", 24, 24}, {0}};
static const yei_psec_t YCB_KS_0[] = {{"BASS", 0, 0}, {"VIBRATO", 1, 1, 1}, {"PERCUSSION", 2, 2, 2}, {0}};
static const yei_psec_t YCB_KS_FX[] = {{"SOUND", 0, 0}, {"REVERB", 1, 2, 2}, {"ECHO", 3, 6, 1}, {"OUTPUT", 7, 7}, {0}};
static const char *const YCB_DIAL[YEI_NPG][8] = {
    {"VOLUME", "SPEED", "LEVEL"},
    {"VINTAGE", "TIME", "LEVEL", "HEADS", "TIME", "REPEAT", "LEVEL", "LEVEL"}};
static const yei_pad_t YCB_PAD2[15] = {
    {"BOOST 16'", YC_PA, "16'"}, {"BOOST 8'", YC_PA, "8'"}, {"BOOST 4'", YC_PA, "4'"}, {"BOOST 2 2", YC_PA, "2 2/3'"},
    {"BOOST ALL", YC_PA, "ALL"}, {"MULTITONE", YC_PA, "MULTI- TONE"}, {"BASS ON", YC_PA, "ON"}, {"BASS SHRP", YC_PA, "SHARP"},
    {"BASS PERC", YC_PA, "PERC"}, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE};
#define YC_NO {"", 0, YEI_K_NONE, 0, 0}
const yei_panel_t YEI_PCOMBO = {
    .engi = ENGI_WHEEL,
    .logo = "J-FISA",
    .model = "FISA",
    .fxonly = 1,
    .band = 0x91A4u,   /* #943420 */
    .band2 = 0x2881u,   /* #2a100b: the band at 22 % */
    .seg = 0xE329u,   /* #e0664a: the preset number, the bars' colour */
    .pg = {
        {"ORGAN", YC_COL0, {{"BAS", "BASS VOLUME", FS_BVOL, 0, 0}, {"SPD", "VIBRATO SPEED", FS_VSPD, 0, 0},
            {"PRC", "PERCUSSION LEVEL", FS_PLEV, 0, 0}, YC_NO, YC_NO, YC_NO, YC_NO, YC_NO}},
        YEI_FX_PAGE_C(YC_COLFX),
    },
    .pad = {
        {"BASS 16'", YC_PA, "BASS 16'"}, {"STRING 16", YC_PA, "STRING 16'"}, {"FLUTE 8'", YC_PA, "FLUTE 8'"}, {"OBOE 8'", YC_PA, "OBOE 8'"},
        {"TRUMPET 8", YC_PA, "TRUMPET 8'"}, {"STRINGS 8", YC_PA, "STRINGS 8'"}, {"FLUTE 4'", YC_PA, "FLUTE 4'"}, {"STRINGS 4", YC_PA, "STRINGS 4'"},
        {"2 2/3'", YC_PA, "2 2/3'"}, {"BRILLIANT", YC_PA, "BRIL- LIANT"}, {"VIB FAST", YC_PA, "FAST"}, {"VIB HEAVY", YC_PA, "HEAVY"},
        {"VIB ON", YC_PA, "ON"}, {"PERC SHRT", YC_PA, "SHORT"}, {"PERC ON", YC_PA, "ON"}, YEI_PAD_FREE,
    },
    .pad2 = YCB_PAD2,
    .psec = YCB_PSEC,
    .opt = YCB_OPT,
    .pad_press = ycombo_press,
    .pad_lit = ycombo_lit,
    .ksec = {YCB_KS_0, YCB_KS_FX},
    .kdial = YCB_DIAL,
};
