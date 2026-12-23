/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.4 (JJ, Jim 2026-12-19): J-B3's panel (the tonewheel organ with its rotary speaker; TONE, eng_tone.c,
 * engine 17: Felucca-Engines' WHEEL with the 16 drawbar registrations), on the panel framework (yei_panel.h).
 *   K1..K8   BARS:    REGISTRATION (the 16 drawbar settings, eng_wheel.c DRW_REG 0..15), SUB 16' 5 1/3', BODY 8' 4',
 *                     TOP (2 2/3' .. 1'; -8..+8 on the registration's bars), PERCUSSION, KEY CLICK, DRIVE, INSERT
 *            VIBRATO: LFO WAVE, VIB DEPTH (LFO > PITCH), VIB RATE, VIB DELAY, GLIDE, TREMOLO (LFO > AMP), SPREAD, TUNE.
 *                     (0.6.3, JJ: ROTARY, pad 5's, CHORUS and REVERB, the FX faders', were here)
 *            FX:      J-106's
 *   PADS     TREMOLO (0.6: LFO > AMP on / off, its depth, VIBRATO K6, kept) RANGE DRIVE (0.6: the amplifier's, BARS K7, on / off, the amount kept) | PERC (on / off, the kind kept: 2ND first) | ROTARY (OFF -> SLOW ->
 *            FAST) | BASS (an octave down, MONO legato; again: back, POLY) | VIB ON | 7 registrations: FULL GOSPEL BLUES
 *            JAZZ (3BAR) ROCK SMOOTH FLUTE (each puts SUB / BODY / TOP back to 0) | CHORUS ON | (TAP: the framework's)
 *   SEQ      ROTARY SPEED, a switch: SLOW <-> FAST (from OFF: FAST) */
#include "yei_panels_common.h"

/* one hue per synth (P2 LIVEnPERF, as the others): amber, each page a shade of it */
#define YB_COL0 0xBC8Du   /* #be926c */
#define YB_COL1 0xCD71u   /* #ceac8f */
#define YB_COLFX 0xABC9u   /* #ab784c */
#define YB_COLLFO 0xE677u   /* #e0ccba */
#define YB_PA 0xFF8C1Eu          /* the synth's pads */
#define YB_VIB_DEF 2             /* VIB ON with no depth kept */
#define YB_VIB_V3 3              /* .. a sound marked TONE_LAW (0.6.5): the scanner's V3, +-26 cents */
#define YB_DRV_DEF 80            /* DRIVE on with no amount kept */

/* pads 8..14 (7..13): the registrations (DRW_REG): FULL GOSPEL BLUES JAZZ ROCK SMOOTH FLUTE */
static const uint8_t YB_REG[7] = {15, 6, 5, 4, 7, 3, 0};
static const char *const YB_REGN[7] = {"FULL", "GOSPEL", "BLUES", "JAZZ", "ROCK", "SMOOTH", "FLUTE"};
static ypn_keep_t yb_vib, yb_perc, yb_drv;

static void yb3_press(int p)
{
    track_t *t = TSEL;
    static const char *const ROT[3] = {"OFF", "SLOW", "FAST"};
    if (ypn_common_pad(t, p, -1))
        return;
    switch (p) {
    case 0:
        ypn_tremolo(t);
        break;
    case 2:
        ypn_switch(t, P_E6, &yb_drv, YB_DRV_DEF, "DRIVE ");
        break;
    case 3:                                     /* PERC */
        ypn_switch(t, P_E4, &yb_perc, 1, "PERC ");
        break;
    case 4:                                     /* ROTARY */
        yei_put(t, P_E7, (t->p[P_E7] + 1) % 3);
        ui_say("ROTARY ", ROT[t->p[P_E7] % 3]);
        break;
    case 5: {                                   /* BASS */
        int on = t->p[P_TRANS] < 0 && t->p[P_VOICE] == V_LEGATO;
        yei_put(t, P_TRANS, on ? 0 : -12);
        yei_put(t, P_VOICE, on ? V_POLY : V_LEGATO);
        ui_say("BASS ", on ? "OFF" : "ON");
        break;
    }
    case 6:                                     /* VIB ON */
        ypn_switch(t, P_LD_PIT, &yb_vib, t->p[TONE_LAW] ? YB_VIB_V3 : YB_VIB_DEF, "VIBRATO ");
        break;
    case 14:                                    /* CHORUS ON */
        ypn_chorus(t);
        break;
    default:
        if (p >= 7 && p <= 13) {
            yei_put(t, P_E0, YB_REG[p - 7]);
            yei_put(t, P_E1, 0);
            yei_put(t, P_E2, 0);
            yei_put(t, P_E3, 0);
            ui_say("REGISTRATION ", YB_REGN[p - 7]);
        }
        break;
    }
}

static int yb3_lit(int p)
{
    const track_t *t = TSEL;
    int c = ypn_common_lit(t, p, -1);
    if (c >= 0)
        return c;
    switch (p) {
    case 0: return t->p[P_LD_AMP] != 0;
    case 2: return t->p[P_E6] != 0;
    case 3: return t->p[P_E4] != 0;
    case 4: return ypn_off_step((uint32_t)clamp(t->p[P_E7], 0, 2), 3);   /* OFF, SLOW, FAST */
    case 5: return t->p[P_TRANS] < 0 && t->p[P_VOICE] == V_LEGATO;
    case 6: return t->p[P_LD_PIT] != 0;
    case 14: return t->p[P_CHOR] != 0;
    default: return p >= 7 && p <= 13 && t->p[P_E0] == YB_REG[p - 7];
    }
}

static ypn_hold_t yb_seq;
static void yb3_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    ypn_momentary(&yb_seq, t, P_E7, t->p[P_E7] == 2 ? 1 : 2, held, "ROTARY SPEED ");   /* (0.5: the speed flipped) */
}

/* (0.7, JJ) the pads of several options: the one chosen as the label (yei_panel.h opt) */
static const yei_opt_t yb3_opt[] = {{"RANGE", {"RNG 32'", "RNG 16'", "RNG 8'", "RNG 4'"}}, {"ROTARY", {"ROT SLO", "ROT FAST"}}, {0}};
/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t YB3_KS_0[] = {{"VIBRATO", 0, 3}, {"EXTRA", 4, 7}, {0}};
static const yei_psec_t YB3_KS_1[] = {{"DRAWBARS", 0, 3}, {"PERCUSS", 4, 5}, {"AMP", 6, 6}, {"INSERT", 7, 7}, {0}};
static const yei_psec_t YB3_KS_FX[] = {{"OVERALL", 0, 0}, {"REVERB", 1, 2}, {"DELAY", 3, 5}, {"PRESET", 6, 7}, {0}};
static const char *const YB3_DIAL[YEI_NPG][8] = {
    {"WAVE", "DEPTH", "RATE", "DELAY", "GLIDE", "TREM", "SPREAD", "TUNE"},
    {"PRESET", "SUB", "BODY", "TOP", "TYPE", "CLICK", "DRIVE", "TYPE"},
    {"VOL", "TYPE", "LEVEL", "TYPE", "TIME", "LEVEL", "DRIVE", "LEVEL"}};
const yei_panel_t YEI_PB3 = {
    .tint = {{0xFFB51E, 0xFF5D1E}, {0xFFB51E, 0xFF8C1E, 0xFF5D1E}, {0xFFB51E, 0xFF991E, 0xFF7B1E, 0xFF5D1E}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .opt = yb3_opt,
    .engi = ENGI_TONE,
    .logo = "J-B3",
    .model = "B3",
    .band = 0x8B27u,   /* #8f643e */
    .band2 = 0x18A1u,   /* #1f160e: the band at 22 % */
    .seg = 0xBC8Du,   /* #be926c: the preset number, the bars' colour */
    .pg = {
        {"VIB", YB_COL1, {{"WAV", "LFO WAVE", P_LWAVE, 1, YB_COLLFO}, {"VIB", "VIB DEPTH", P_LD_PIT, 0, 0},
            {"RTE", "VIB RATE", P_LRATE, 0, YB_COLLFO}, {"DLY", "VIB DELAY", P_LFADE, 0, 0},
            {"GLI", "GLIDE", P_GLIDE, 0, 0}, {"TRM", "TREMOLO", P_LD_AMP, 0, 0},
            {"SPR", "SPREAD", P_SPRD, 0, 0}, {"TUN", "TUNE", YEI_K_TUNE, 2, 0}}},
        {"BARS", YB_COL0, {{"REG", "REGISTRATION", P_E0, 1, 0}, {"SUB", "SUB 16' 5'", P_E1, 2, 0},
            {"BDY", "BODY 8' 4'", P_E2, 2, 0}, {"TOP", "TOP", P_E3, 2, 0},
            {"PRC", "PERCUSSION", P_E4, 1, 0}, {"CLK", "KEY CLICK", P_E5, 0, 0},
            {"DRV", "DRIVE", P_E6, 0, 0}, {"INS", "INSERT", P_ITYPE, 1, YB_COLFX}}},
        YEI_FX_PAGE_C(YB_COLFX),
    },
    .pad = {
        {"TREMOLO", YB_PA, "TRM"}, {"RANGE", YB_PA, "RNG"}, {"DRIVE", YB_PA, "DRV"}, {"PERC", YB_PA},
        {"ROTARY", YB_PA, "ROT"}, {"BASS", YB_PA, "BAS"}, {"VIB ON", YB_PA, "VIB"}, {"FULL", YB_PA}, {"GOSPEL", YB_PA, "GOS"},
        {"BLUES", YB_PA, "BLU"}, {"JAZZ", YB_PA, "JAZ"}, {"ROCK", YB_PA, "RCK"}, {"SMOOTH", YB_PA, "SMO"}, {"FLUTE", YB_PA, "FLU"},
        {"CHORUS", YB_PA, "CHO"}, YEI_PAD_FREE,
    },
    .pad_press = yb3_press,
    .pad_lit = yb3_lit,
    .seq_btn = yb3_seq,
    .seq_name = {"ROTARY SPEED"},
    .ksec = {YB3_KS_0, YB3_KS_1, YB3_KS_FX},
    .kdial = YB3_DIAL,
    .page0 = 1,
};
