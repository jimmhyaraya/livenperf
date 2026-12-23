/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-FISA's panel (the 60s transistor combo organ; WHEEL with its COMBO registrations, eng_wheel.c, engine 7),
 * as the approved design has it (edicion-especial/fuente/build.py SYN: J-FISA), on the panel framework (yei_panel.h).
 *   K1..K8   VOICES:  SPREAD (the voices across the stereo; Yei 0.3: the registrations are the pads'), SUB 16',
 *                     BODY 8' 4', TOP
 *                     (-8..+8 on the registration's bars), PERCUSSION, KEY CLICK, DRIVE, INSERT
 *            VIBRATO: VIB DEPTH (LFO > PITCH), VIB RATE (the LFO's), LFO WAVE, VIB DELAY (the
 *                     LFO's fade-in),
 *                     TUNE, INSERT MIX, TREMOLO (LFO > AMP), GLIDE. (0.6.3, JJ: ROTARY, pad 6's, CHORUS and REVERB, the
 *                     FX faders', were here)
 *            FX:      J-106's
 *   Changed from the design, to what the engine has: ROT SPEED is ROTARY's SLOW / FAST (SEQ); BRIGHT is TOP
 *   (K4 of VOICES); K4 / K8 of VIBRATO are VIB DELAY and GLIDE.
 *   PADS     (Yei 0.3, ux-pads-0.3 D2) TREMOLO (0.6: LFO > AMP on / off, its depth, VIBRATO K7, kept) RANGE CHORUS (0.6: the send on / off, its amount, FX fader 4, kept) | VIB ON (LFO > PITCH on / off, the
 *            depth kept) | PERC (on / off, the kind on K5 kept: 2ND first) | ROTARY (OFF -> SLOW -> FAST) | BASS (the
 *            bass manual: an octave down, MONO legato; again: back, POLY) | the 8 COMBO registrations (eng_wheel.c
 *            DRW_REG 16..23): SOLO (C-FLT), GARAGE (C-FUL), SKA (C-STR), SURF (C-RED), PSYCH (C-MIX), BRIGHT (C-248),
 *            DEEP (C-BAS: 16' and 8'), MELLOW (C-SFT); each puts SUB / BODY / TOP back to 0 | (TAP: the framework's).
 *            The vibrato's rate (VIB FAST before 0.3) is VIBRATO K2's
 *   SEQ      ROTARY SPEED, a switch: SLOW <-> FAST (from OFF: FAST) */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define YC_COL0 0xE329u   /* #e0664a */
#define YC_COL1 0xE44Eu   /* #e78b76 */
#define YC_COLFX 0xD224u   /* #d34524 */
#define YC_COLLFO 0xF5B5u   /* #f0b7aa */
#define YC_PA 0xFF3C18u          /* the synth's pads: a coral (0.6: 0xFF3000 on the LEDs was TAP's red, or nearly) */
#define YC_VIB_DEF 2             /* VIB ON with no depth kept: LIVEnPERF's COMBO presets' */

/* pads 8..15 (7..14): the registrations, yei_panel.h JR_CRG / JR_CRN's SOLO GARAGE SKA SURF PSYCH BRIGHT DEEP MELLOW */
static int yc_reg_of(int p)
{
    static const int8_t R[8] = {7, 0, 1, 2, 3, 4, 6, 5};
    return p >= 7 && p <= 14 ? R[p - 7] : -1;
}
static ypn_keep_t yc_vib;                        /* the depth VIB ON puts back (this load's, YEI-P-13) */
static ypn_keep_t yc_perc;                       /* the PERC kind PERC puts back (default 2ND) */

static void ycombo_press(int p)
{
    track_t *t = TSEL;
    static const char *const ROT[3] = {"OFF", "SLOW", "FAST"};
    if (ypn_common_pad(t, p, -1))              /* (RANGE: no LFO TRIG pad) */
        return;
    switch (p) {
    case 0:
        ypn_tremolo(t);
        break;
    case 2:
        ypn_chorus(t);
        break;
    case 3:                                     /* VIB ON */
        ypn_switch(t, P_LD_PIT, &yc_vib, YC_VIB_DEF, "VIBRATO ");
        break;
    case 4:                                     /* PERC */
        ypn_switch(t, P_E4, &yc_perc, 1, "PERC ");
        break;
    case 5:                                     /* ROTARY */
        yei_put(t, P_E7, (t->p[P_E7] + 1) % 3);
        ui_say("ROTARY ", ROT[t->p[P_E7] % 3]);
        break;
    case 6: {                                   /* BASS */
        int on = t->p[P_TRANS] < 0 && t->p[P_VOICE] == V_LEGATO;
        yei_put(t, P_TRANS, on ? 0 : -12);
        yei_put(t, P_VOICE, on ? V_POLY : V_LEGATO);
        ui_say("BASS ", on ? "OFF" : "ON");
        break;
    }
    default:
        if (yc_reg_of(p) >= 0) {                /* a registration */
            yei_put(t, P_E0, JR_CRG[yc_reg_of(p)]);
            yei_put(t, P_E1, 0);
            yei_put(t, P_E2, 0);
            yei_put(t, P_E3, 0);
            ui_say("REGISTRATION ", JR_CRN[yc_reg_of(p)]);
        }
        break;
    }
}

static int ycombo_lit(int p)
{
    const track_t *t = TSEL;
    int c = ypn_common_lit(t, p, -1);
    if (c >= 0)
        return c;
    switch (p) {
    case 0: return t->p[P_LD_AMP] != 0;
    case 2: return t->p[P_CHOR] != 0;
    case 3: return t->p[P_LD_PIT] != 0;
    case 4: return t->p[P_E4] != 0;
    case 5: return ypn_off_step((uint32_t)clamp(t->p[P_E7], 0, 2), 3);   /* OFF, SLOW, FAST */
    case 6: return t->p[P_TRANS] < 0 && t->p[P_VOICE] == V_LEGATO;
    default: return yc_reg_of(p) >= 0 && t->p[P_E0] == JR_CRG[yc_reg_of(p)];
    }
}

static ypn_hold_t yc_seq;
static void ycombo_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    ypn_momentary(&yc_seq, t, P_E7, t->p[P_E7] == 2 ? 1 : 2, held, "ROTARY SPEED ");   /* (0.5: the speed flipped) */
}

/* (0.7, JJ) the pads of several options: the one chosen as the label (yei_panel.h opt) */
static const yei_opt_t ycb_opt[] = {{"RANGE", {"RNG 32'", "RNG 16'", "RNG 8'", "RNG 4'"}}, {"ROTARY", {"ROT SLO", "ROT FAST"}}, {0}};
/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t YCB_KS_0[] = {{"VIBRATO", 0, 3}, {"EXTRA", 4, 7}, {0}};
static const yei_psec_t YCB_KS_1[] = {{"VOICES", 0, 3}, {"PERCUSSION", 4, 5}, {"INSERT", 6, 7}, {0}};
static const yei_psec_t YCB_KS_FX[] = {{"OVERALL", 0, 0}, {"REVERB", 1, 2}, {"DELAY", 3, 5}, {"PRESET", 6, 7}, {0}};
static const char *const YCB_DIAL[YEI_NPG][8] = {
    {"DEPTH", "RATE", "WAVE", "DELAY", "TUNE", "GLIDE", "TREM", "SPREAD"},
    {"SUB", "BODY", "TOP", "DRIVE", "TYPE", "CLICK", "TYPE", "MIX"},
    {"VOL", "TYPE", "LEVEL", "TYPE", "TIME", "LEVEL", "DRIVE", "LEVEL"}};
const yei_panel_t YEI_PCOMBO = {
    .tint = {{0xFF3C40, 0xFF6618}, {0xFF3C40, 0xFF3C18, 0xFF6618}, {0xFF3C40, 0xFF3C24, 0xFF4918, 0xFF6618}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .opt = ycb_opt,
    .engi = ENGI_WHEEL,
    .logo = "J-FISA",
    .model = "FISA",
    .band = 0xC246u,   /* #c04a30 */
    .band2 = 0x2881u,   /* #2a100b: the band at 22 % */
    .seg = 0xE329u,   /* #e0664a: the preset number, the bars' colour */
    .pg = {
        {"VIB", YC_COL1, {{"VIB", "VIB DEPTH", P_LD_PIT, 0, 0}, {"RTE", "VIB RATE", P_LRATE, 0, 0},
            {"WAV", "LFO WAVE", P_LWAVE, 1, 0}, {"DLY", "VIB DELAY", P_LFADE, 0, 0},
            {"TUN", "TUNE", YEI_K_TUNE, 2, 0}, {"GLI", "GLIDE", P_GLIDE, 0, 0},
            {"TRM", "TREMOLO", P_LD_AMP, 0, 0}, {"SPR", "SPREAD", P_SPRD, 0, 0}}},
        {"VOICES", YC_COL0, {{"SUB", "SUB 16'", P_E1, 2, 0}, {"BDY", "BODY 8' 4'", P_E2, 2, 0},
            {"TOP", "TOP", P_E3, 2, 0}, {"DRV", "DRIVE", P_E6, 0, 0},
            {"PRC", "PERCUSSION", P_E4, 1, 0}, {"CLK", "KEY CLICK", P_E5, 0, 0},
            {"INS", "INSERT", P_ITYPE, 1, YC_COLFX}, {"IMX", "INSERT MIX", P_IMIX, 0, YC_COLFX}}},
        YEI_FX_PAGE_C(YC_COLFX),
    },
    .pad = {
        {"TREMOLO", YC_PA, "TRM"}, {"RANGE", YC_PA, "RNG"}, {"CHORUS", YC_PA, "CHO"}, {"VIB ON", YC_PA, "VIB"},
        {"PERC", YC_PA}, {"ROTARY", YC_PA, "ROT"}, {"BASS", YC_PA, "BAS"}, {"SOLO", YC_PA}, {"GARAGE", YC_PA, "GAR"},
        {"SKA", YC_PA}, {"SURF", YC_PA}, {"PSYCH", YC_PA, "PSY"}, {"BRIGHT", YC_PA, "BRT"}, {"DEEP", YC_PA},
        {"MELLOW", YC_PA, "MEL"}, YEI_PAD_FREE,
    },
    .pad_press = ycombo_press,
    .pad_lit = ycombo_lit,
    .seq_btn = ycombo_seq,
    .seq_name = {"ROTARY SPEED"},
    .ksec = {YCB_KS_0, YCB_KS_1, YCB_KS_FX},
    .kdial = YCB_DIAL,
    .page0 = 1,
};
