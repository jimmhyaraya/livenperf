/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-FISA's panel (the 60s transistor combo organ; WHEEL with its COMBO registrations, eng_wheel.c, engine 7),
 * as the approved design has it (edicion-especial/fuente/build.py SYN: J-FISA), on the panel framework (yei_panel.h).
 *   K1..K8   VOICES:  REGISTRATION (the 8 COMBO ones only, by the pads' names, YEI_K_CREG: GARAGE SKA SURF PSYCH
 *                     BRIGHT MELLOW DEEP SOLO; YEI-P-12), SUB 16', BODY 8' 4', TOP
 *                     (-8..+8 on the registration's bars), PERCUSSION, KEY CLICK, DRIVE, LEVEL
 *            VIBRATO: VIB DEPTH (LFO > PITCH), VIB RATE (the LFO's), ROTARY (OFF SLOW FAST), VIB DELAY (the LFO's fade-in),
 *                     CHORUS (the send), REVERB (the send), TREMOLO (LFO > AMP), GLIDE
 *            FX:      J-106's
 *   Changed from the design, to what the engine has: ROT SPEED is ROTARY's SLOW / FAST (K3, SEQ PLAY); BRIGHT is TOP
 *   (K4 of VOICES); K4 / K5 / K8 of VIBRATO are VIB DELAY, CHORUS and GLIDE.
 *   PADS     KNOBS RANGE GROUP | VIB ON (LFO > PITCH on / off, the depth kept) | VIB FAST (the vibrato's rate: 4.6 /
 *            7.8 Hz) | PERC (on / off, the kind kept: 2ND first) | ROTARY (OFF -> SLOW -> FAST) | BASS (the bass
 *            manual: an octave down, MONO legato; again: back, POLY) |
 *            pads 9..13: GARAGE (C-FUL), SKA (C-STR), SURF (C-RED), PSYCH (C-MIX), BRIGHT (C-248) | 14 HOLD |
 *            15 free (Yei 0.3) | 16 DEEP (C-BAS: 16' and 8'); a registration puts SUB / BODY / TOP back to 0 (all
 *            eight, MELLOW and SOLO too, on K1)
 *   SEQ      held: ROTARY FAST (the speed switch held), as before on the release
 *   SEQ PLAY ROTARY SLOW <-> FAST (from OFF: FAST) */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define YC_COL0 0xE329u   /* #e0664a */
#define YC_COL1 0xE44Eu   /* #e78b76 */
#define YC_COLFX 0xD224u   /* #d34524 */
#define YC_COLLFO 0xF5B5u   /* #f0b7aa */
#define YC_PA 0xFF3000u
#define YC_PB 0xFF9026u
#define YC_PC 0xFF263Fu
#define YC_PL 0xFFA28Cu
#define YC_VIB_DEF 2             /* VIB ON with no depth kept: LIVEnPERF's COMBO presets' */
#define YC_SLOW 86               /* VIB FAST off / on: P_LRATE (4.6 Hz, 7.8 Hz) */
#define YC_FAST 96

/* pads 8..12 and 15: six of the COMBO registrations (eng_wheel.c DRW_REG 16..23); 13 HOLD (pad 14, as the other
 * synths); 14 free (pad 15, the ARP's before Yei 0.3: the ARP button's now) */
static int yc_reg_of(int p) { return p >= 8 && p <= 12 ? p - 8 : p == 15 ? 6 : -1; }   /* -> yei_panel.h JR_CRG / JR_CRN
                                                * (MELLOW 5 and SOLO 7: on K1 REG, YEI_K_CREG, by those names) */
static ypn_keep_t yc_vib;                        /* the depth VIB ON puts back (this load's, YEI-P-13) */
static ypn_keep_t yc_perc;                       /* the PERC kind PERC puts back (default 2ND) */

static void ycombo_press(int p)
{
    track_t *t = TSEL;
    static const char *const ROT[3] = {"OFF", "SLOW", "FAST"};
    if (ypn_common_pad(t, p, -1, 13, -1))      /* (RANGE, HOLD: no LFO TRIG or MANUAL pads) */
        return;
    switch (p) {
    case 3:                                     /* VIB ON */
        if (t->p[P_LD_PIT]) {
            ypn_keep(&yc_vib, t->p[P_LD_PIT]);
            yei_put(t, P_LD_PIT, 0);
        } else {
            yei_put(t, P_LD_PIT, ypn_kept(&yc_vib, YC_VIB_DEF));
        }
        ui_say("VIBRATO ", t->p[P_LD_PIT] ? "ON" : "OFF");
        break;
    case 4:                                     /* VIB FAST */
        yei_put(t, P_LRATE, t->p[P_LRATE] >= (YC_SLOW + YC_FAST) / 2 ? YC_SLOW : YC_FAST);
        ui_say("VIBRATO ", t->p[P_LRATE] >= (YC_SLOW + YC_FAST) / 2 ? "FAST" : "SLOW");
        break;
    case 5:                                     /* PERC */
        if (t->p[P_E4]) {
            ypn_keep(&yc_perc, t->p[P_E4]);
            yei_put(t, P_E4, 0);
        } else {
            yei_put(t, P_E4, ypn_kept(&yc_perc, 1));
        }
        ui_say("PERC ", t->p[P_E4] ? "ON" : "OFF");
        break;
    case 6:                                     /* ROTARY */
        yei_put(t, P_E7, (t->p[P_E7] + 1) % 3);
        ui_say("ROTARY ", ROT[t->p[P_E7] % 3]);
        break;
    case 7: {                                   /* BASS */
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
    int c = ypn_common_lit(t, p, -1, 13, -1);
    if (c >= 0)
        return c;
    switch (p) {
    case 3: return t->p[P_LD_PIT] != 0;
    case 4: return t->p[P_LRATE] >= (YC_SLOW + YC_FAST) / 2;
    case 5: return t->p[P_E4] != 0;
    case 6: return t->p[P_E7] != 0;
    case 7: return t->p[P_TRANS] < 0 && t->p[P_VOICE] == V_LEGATO;
    default: return yc_reg_of(p) >= 0 && t->p[P_E0] == JR_CRG[yc_reg_of(p)];
    }
}

static ypn_hold_t yc_seq;
static void ycombo_seq(int which, int held)
{
    track_t *t = TSEL;
    if (which == 0) {
        ypn_momentary(&yc_seq, t, P_E7, 2, held, "ROTARY FAST ");
    } else if (held > 0) {
        yei_put(t, P_E7, t->p[P_E7] == 2 ? 1 : 2);
        ui_say("ROTARY ", t->p[P_E7] == 2 ? "FAST" : "SLOW");
    }
}

const yei_panel_t YEI_PCOMBO = {
    .engi = ENGI_WHEEL,
    .logo = "J-FISA",
    .model = "FISA",
    .band = 0xC246u,   /* #c04a30 */
    .band2 = 0x2881u,   /* #2a100b: the band at 22 % */
    .seg = 0xE329u,   /* #e0664a: the preset number, the bars' colour */
    .pg = {
        {"VOICES", YC_COL0, {{"REG", "REGISTRATION", YEI_K_CREG, 1, 0}, {"SUB", "SUB 16'", P_E1, 2, 0},
                              {"BDY", "BODY 8' 4'", P_E2, 2, 0}, {"TOP", "TOP", P_E3, 2, 0},
                              {"PRC", "PERCUSSION", P_E4, 1, 0}, {"CLK", "KEY CLICK", P_E5, 0, 0},
                              {"DRV", "DRIVE", P_E6, 0, 0}, {"VOL", "LEVEL", P_LEVEL, 0, 0}}, YC_PA},
        {"VIBRATO", YC_COL1, {{"VIB", "VIB DEPTH", P_LD_PIT, 0, 0}, {"RTE", "VIB RATE", P_LRATE, 0, 0},
                               {"ROT", "ROTARY", P_E7, 1, 0}, {"DLY", "VIB DELAY", P_LFADE, 0, 0},
                               {"CHO", "CHORUS", P_CHOR, 0, 0}, {"REV", "REVERB", P_REV, 0, YC_COLFX},
                               {"TRM", "TREMOLO", P_LD_AMP, 0, 0}, {"GLI", "GLIDE", P_GLIDE, 0, 0}}, YC_PB},
        YEI_FX_PAGE_C(YC_COLFX, YC_PC),
    },
    .pad = {
        {"KNOBS", YC_PA, "PAGE"}, {"RANGE", YC_PC, "RNG"}, {"GROUP", YC_PA, "GRP"}, {"VIB ON", YC_PB},
        {"VIB FAST", YC_PB}, {"PERC", YC_PA}, {"ROTARY", YC_PA, "ROT"}, {"BASS", YC_PA},
        {"GARAGE", YC_PL, "GAR"}, {"SKA", YC_PL}, {"SURF", YC_PL}, {"PSYCH", YC_PL, "PSY"},
        {"BRIGHT", YC_PL, "BRT"}, {"HOLD", YEI_PAD_PERF}, YEI_PAD_FREE, {"DEEP", YC_PL},
    },
    .pad_press = ycombo_press,
    .pad_lit = ycombo_lit,
    .seq_btn = ycombo_seq,
};
