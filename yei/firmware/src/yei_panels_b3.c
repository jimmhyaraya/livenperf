/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition (JJ, 25-Dec): J-B3's panel as the console has it (UX: ux/yei-controles/j-b3/), on the panel framework
 * (yei_panel.h); TONE, eng_tone.c, engine 17.
 *   K1..K8   BARS:    the drawbars 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3', 0 .. 8
 *            VIB:     the ninth, 1' (silent while the percussion is on, as there), VIBRATO AND CHORUS (V1 C1 V2 C2 V3 C3),
 *                     DRIVE (the cabinet's amplifier)
 *            FX:      J-106's
 *   PADS     VOLUME SOFT, VIBRATO on | PERCUSSION: on, soft, fast, third
 *   FADERS   ENV's bank is BARS: the first four drawbars, up is louder (an organ has no envelope)
 *   WHEEL    the rotary's lever (jr106.c jr_rot_wheel)
 *   Gone, and still in the sounds that have them: the registrations as pads, SUB BODY TOP, CLICK, TREMOLO, RANGE, BASS,
 *   CHORUS, GLIDE, SPREAD, the LFO. A sound of before (TONE_LAW 0 and 1) shows what it has in these controls and plays as it
 *   did; the first of them moved takes it to the console's (eng_tone.c b3_up) */
#include "yei_panels_common.h"

/* one hue per synth (P2 LIVEnPERF, as the others): amber, the same tone on every page */
#define YB_COL0 0xBC8Du   /* #be926c */
#define YB_COLFX YB_COL0
#define YB_PA 0xFF8C1Eu          /* the synth's pads */

#define YB_KBAR (YEI_K_OWN + 0u)   /* .. + 8: the drawbars */
#define YB_KVC (YEI_K_OWN + 9u)    /* VIBRATO AND CHORUS */

/* the values of the console's controls as they are, or as b3_up would make them (a sound of before: a copy) */
static const int16_t *yb3_p(const track_t *t)
{
    static int16_t c[P_COUNT];
    uint32_t i;
    if (t->p[TONE_LAW] == 2)
        return t->p;
    for (i = 0; i < P_COUNT; i++)
        c[i] = t->p[i];
    b3_up(c);
    return c;
}
static uint32_t yb3_kparam(uint32_t id)
{
    return id >= YB_KBAR && id < YB_KBAR + 9u ? B3_BAR(id - YB_KBAR) : id == YB_KVC ? B3_VSEL : P_COUNT;
}
static int yb3_kshow(const track_t *t, uint32_t id, char *v)
{
    static const char *const VN[6] = {"V1", "C1", "V2", "C2", "V3", "C3"};
    int32_t x;
    if (id >= P_ATK && id < P_ATK + 4u)                 /* (the faders) */
        id = YB_KBAR + (id - P_ATK);
    if (yb3_kparam(id) >= P_COUNT)
        return -1;
    x = yb3_p(t)[yb3_kparam(id)];
    if (id == YB_KVC) {
        x = clamp(x, 0, 5);
        str_cpy(v, VN[x], 24);
        return (int)x * 20;
    }
    x = clamp(x, 0, 8);
    fmt_int(v, x);
    return (int)x * 100 / 8;
}
static void yb3_kturn(track_t *t, uint32_t id, int32_t s)
{
    uint32_t pl = yb3_kparam(id);
    int32_t x;
    if (pl >= P_COUNT)
        return;
    x = yb3_p(t)[pl];
    s = clamp(x + (s > 0 ? 1 : -1), 0, id == YB_KVC ? 5 : 8);   /* (a position a click) */
    if (s == x)                                         /* (at its end: a sound of before stays as it is) */
        return;
    b3_up(t->p);
    yei_put(t, pl, s);
}
/* the faders (yei_panel.h adsr): 0 .. 127 over the bar's nine positions */
static int32_t yb3_bar(track_t *t, uint32_t i, int32_t v)
{
    uint32_t pl = B3_BAR(i & 3u);
    int32_t x = yb3_p(t)[pl];
    if (v >= 0) {
        v = (v * 8 + 63) / 127;
        if (v != x) {
            b3_up(t->p);
            yei_put(t, pl, v);
        }
        x = v;
    }
    return (clamp(x, 0, 8) * 127 + 4) / 8;
}

/* the pads: B3_PERC's bit, 0: VIBRATO's */
static const struct { uint8_t bit; const char *say, *on, *off; } YB_SW[7] = {
    {16, "VOLUME ", "SOFT", "NORMAL"}, {0, "VIBRATO ", "ON", "OFF"}, {0, 0, 0, 0}, {1, "PERCUSSION ", "ON", "OFF"},
    {2, "PERC VOLUME ", "SOFT", "NORMAL"}, {4, "PERC DECAY ", "FAST", "SLOW"}, {8, "PERC HARMONIC ", "THIRD", "SECOND"}};
static int yb3_lit(int p)
{
    const int16_t *q = yb3_p(TSEL);
    if (p < 0 || p > 6 || p == 2)
        return 0;
    return p == 1 ? q[B3_VON] > 0 : (q[B3_PERC] & YB_SW[p].bit) != 0;
}
static void yb3_press(int p)
{
    track_t *t = TSEL;
    if (p < 0 || p > 6 || p == 2)
        return;
    b3_up(t->p);
    if (p == 1)
        yei_put(t, B3_VON, t->p[B3_VON] <= 0);
    else
        yei_put(t, B3_PERC, t->p[B3_PERC] ^ YB_SW[p].bit);
    ui_say(YB_SW[p].say, yb3_lit(p) ? YB_SW[p].on : YB_SW[p].off);
}

static const yei_psec_t YB3_PSEC[] = {{"PERCUSSION", 3, 6}, {0}};
static const yei_psec_t YB3_KS_0[] = {{"DRAWBARS", 0, 3}, {"DRAWBARS", 4, 7}, {0}};
static const yei_psec_t YB3_KS_1[] = {{"BARS", 0, 0}, {"VIBRATO", 1, 1}, {"LESLIE", 2, 2}, {0}};
static const yei_psec_t YB3_KS_FX[] = {{"TEMPO", 0, 0}, {"SOUND", 1, 1}, {"REVERB", 2, 3}, {"DELAY", 4, 6}, {"OUTPUT", 7, 7}, {0}};
static const char *const YB3_DIAL[YEI_NPG][8] = {
    {"16'", "5 1/3'", "8'", "4'", "2 2/3'", "2'", "1 3/5'", "1 1/3'"},
    {"1'", "CHORUS", "DRIVE"},
    {"BPM", "VINTAGE", "TIME", "LEVEL", "TYPE", "TIME", "LEVEL", "LEVEL"}};
#define YB_NO {"", 0, YEI_K_NONE, 0, 0}
const yei_panel_t YEI_PB3 = {
    .tint = {{0xFFB51E, 0xFF5D1E}, {0xFFB51E, 0xFF8C1E, 0xFF5D1E}, {0xFFB51E, 0xFF991E, 0xFF7B1E, 0xFF5D1E}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .engi = ENGI_TONE,
    .logo = "J-B3",
    .model = "B3",
    .band = 0x8B27u,   /* #8f643e */
    .band2 = 0x18A1u,   /* #1f160e: the band at 22 % */
    .seg = 0xBC8Du,   /* #be926c: the preset number, the bars' colour */
    .pg = {
        {"BARS", YB_COL0, {{"16", "DRAWBAR 16'", YB_KBAR + 0u, 0, 0}, {"5", "DRAWBAR 5 1/3'", YB_KBAR + 1u, 0, 0},
            {"8", "DRAWBAR 8'", YB_KBAR + 2u, 0, 0}, {"4", "DRAWBAR 4'", YB_KBAR + 3u, 0, 0},
            {"2 2", "DRAWBAR 2 2/3'", YB_KBAR + 4u, 0, 0}, {"2", "DRAWBAR 2'", YB_KBAR + 5u, 0, 0},
            {"1 3", "DRAWBAR 1 3/5'", YB_KBAR + 6u, 0, 0}, {"1 1", "DRAWBAR 1 1/3'", YB_KBAR + 7u, 0, 0}}},
        {"VIB", YB_COL0, {{"1", "DRAWBAR 1'", YB_KBAR + 8u, 0, 0}, {"VCH", "VIB & CHORUS", YB_KVC, 1, 0},
            {"DRV", "DRIVE", P_E6, 0, 0}, YB_NO, YB_NO, YB_NO, YB_NO, YB_NO}},
        YEI_FX_PAGE_C(YB_COLFX),
    },
    .pad = {
        {"VOL SOFT", YB_PA, "VolS"}, {"VIB ON", YB_PA, "VibOn"}, YEI_PAD_FREE, {"PERC ON", YB_PA, "ON"},
        {"PERC SOFT", YB_PA, "SOFT"}, {"PERC FAST", YB_PA, "FAST"}, {"PERC 3RD", YB_PA, "3RD"}, YEI_PAD_FREE,
        YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE,
    },
    .psec = YB3_PSEC,
    .kshow = yb3_kshow,
    .kturn = yb3_kturn,
    .kparam = yb3_kparam,
    .adsr = yb3_bar,
    .fbank = "BARS",
    .fname = {"16'", "5 1/3'", "8'", "4'"},
    .pad_press = yb3_press,
    .pad_lit = yb3_lit,
    .ksec = {YB3_KS_0, YB3_KS_1, YB3_KS_FX},
    .kdial = YB3_DIAL,
};
