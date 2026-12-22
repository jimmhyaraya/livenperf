/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.4 (JJ, Jim 2026-12-19): J-B3's panel (the tonewheel organ with its rotary speaker; TONE, eng_tone.c,
 * engine 17: Felucca-Engines' WHEEL with the 16 drawbar registrations), on the panel framework (yei_panel.h).
 *   K1..K8   BARS:    REGISTRATION (the 16 drawbar settings, eng_wheel.c DRW_REG 0..15), SUB 16' 5 1/3', BODY 8' 4',
 *                     TOP (2 2/3' .. 1'; -8..+8 on the registration's bars), PERCUSSION, KEY CLICK, DRIVE, INSERT
 *            ROTARY:  ROTARY (OFF SLOW FAST), VIB DEPTH (LFO > PITCH), VIB RATE, CHORUS (the send), REVERB (the send),
 *                     TREMOLO (LFO > AMP), SPREAD, TUNE
 *            FX:      J-106's
 *   PADS     KNOBS RANGE (TAP: the framework's) | PERC (on / off, the kind kept: 2ND first) | ROTARY (OFF -> SLOW ->
 *            FAST) | BASS (an octave down, MONO legato; again: back, POLY) | VIB ON | 7 registrations: FULL GOSPEL BLUES
 *            JAZZ (3BAR) ROCK SMOOTH FLUTE (each puts SUB / BODY / TOP back to 0) | CHORUS ON | (SYNTH: the framework's)
 *   SEQ      held: ROTARY FAST (the speed switch held), as before on the release
 *   SEQ PLAY ROTARY SLOW <-> FAST (from OFF: FAST) */
#include "yei_panels_common.h"

/* one hue per synth (P2 LIVEnPERF, as the others): amber, each page a shade of it */
#define YB_COL0 0xBC8Du   /* #be926c */
#define YB_COL1 0xCD71u   /* #ceac8f */
#define YB_COLFX 0xABC9u   /* #ab784c */
#define YB_COLLFO 0xE677u   /* #e0ccba */
#define YB_PA 0xFF8C1Eu          /* the synth's pads full, the registrations light */
#define YB_PL 0xFFC88Cu
#define YB_PC 0xFF7A26u
#define YB_VIB_DEF 2             /* VIB ON with no depth kept */
#define YB_CHO_DEF 64            /* CHORUS ON with no amount kept */

/* pads 8..14 (7..13): the registrations (DRW_REG): FULL GOSPEL BLUES JAZZ ROCK SMOOTH FLUTE */
static const uint8_t YB_REG[7] = {15, 6, 5, 4, 7, 3, 0};
static const char *const YB_REGN[7] = {"FULL", "GOSPEL", "BLUES", "JAZZ", "ROCK", "SMOOTH", "FLUTE"};
static ypn_keep_t yb_vib, yb_perc, yb_cho;

static void yb3_press(int p)
{
    track_t *t = TSEL;
    static const char *const ROT[3] = {"OFF", "SLOW", "FAST"};
    if (ypn_common_pad(t, p, -1))
        return;
    switch (p) {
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
        ypn_switch(t, P_LD_PIT, &yb_vib, YB_VIB_DEF, "VIBRATO ");
        break;
    case 14:                                    /* CHORUS ON */
        ypn_switch(t, P_CHOR, &yb_cho, YB_CHO_DEF, "CHORUS ");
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
    case 3: return t->p[P_E4] != 0;
    case 4: return t->p[P_E7] == 2 ? 1 : t->p[P_E7] ? 50 : 0;
    case 5: return t->p[P_TRANS] < 0 && t->p[P_VOICE] == V_LEGATO;
    case 6: return t->p[P_LD_PIT] != 0;
    case 14: return t->p[P_CHOR] != 0;
    default: return p >= 7 && p <= 13 && t->p[P_E0] == YB_REG[p - 7];
    }
}

static ypn_hold_t yb_seq;
static ypn_hold_t yb_seq2;
static void yb3_seq(int which, int held)
{
    track_t *t = TSEL;
    if (which == 0) {
        ypn_momentary(&yb_seq, t, P_E7, t->p[P_E7] == 2 ? 1 : 2, held, "ROTARY SPEED ");   /* (0.5: the speed flipped) */
    } else {                                        /* (0.5, QA UI5-02/03) VIBRATO, a switch (not the rotary: SEQ's) */
        ypn_momentary(&yb_seq2, t, P_LD_PIT, ypn_more(t->p[P_LD_PIT], YB_VIB_DEF), held, "VIBRATO ");
    }
}

const yei_panel_t YEI_PB3 = {
    .engi = ENGI_TONE,
    .logo = "J-B3",
    .model = "B3",
    .band = 0x8B27u,   /* #8f643e */
    .band2 = 0x18A1u,   /* #1f160e: the band at 22 % */
    .seg = 0xBC8Du,   /* #be926c: the preset number, the bars' colour */
    .pg = {
        {"BARS", YB_COL0, {{"REG", "REGISTRATION", P_E0, 1, 0}, {"SUB", "SUB 16' 5'", P_E1, 2, 0},
                            {"BDY", "BODY 8' 4'", P_E2, 2, 0}, {"TOP", "TOP", P_E3, 2, 0},
                            {"PRC", "PERCUSSION", P_E4, 1, 0}, {"CLK", "KEY CLICK", P_E5, 0, 0},
                            {"DRV", "DRIVE", P_E6, 0, 0}, {"INS", "INSERT", P_ITYPE, 1, YB_COLFX}}, YB_PA},
        {"ROTARY", YB_COL1, {{"ROT", "ROTARY", P_E7, 1, 0}, {"VIB", "VIB DEPTH", P_LD_PIT, 0, 0},
                              {"RTE", "VIB RATE", P_LRATE, 0, YB_COLLFO}, {"CHO", "CHORUS", P_CHOR, 0, 0},
                              {"REV", "REVERB", P_REV, 0, YB_COLFX}, {"TRM", "TREMOLO", P_LD_AMP, 0, 0},
                              {"SPR", "SPREAD", P_SPRD, 0, 0}, {"TUN", "TUNE", YEI_K_TUNE, 2, 0}}, YB_PL},
        YEI_FX_PAGE_C(YB_COLFX, YB_PC),
    },
    .pad = {
        {"KNOBS", YEI_PAD_PERF, "KNOB"}, {"RANGE", YEI_PAD_PERF, "RNG"}, YEI_PAD_FREE, {"PERC", YB_PA},
        {"ROTARY", YB_PA, "ROT"}, {"BASS", YB_PA, "BAS"}, {"VIB ON", YB_PA, "VIB"}, {"FULL", YB_PL}, {"GOSPEL", YB_PL, "GOS"},
        {"BLUES", YB_PL, "BLU"}, {"JAZZ", YB_PL, "JAZ"}, {"ROCK", YB_PL, "RCK"}, {"SMOOTH", YB_PL, "SMO"}, {"FLUTE", YB_PL, "FLU"},
        {"CHORUS", YB_PA, "CHO"}, YEI_PAD_FREE,
    },
    .pad_press = yb3_press,
    .pad_lit = yb3_lit,
    .seq_btn = yb3_seq,
    .seq_name = {"ROTARY SPEED", "VIBRATO"},
};
