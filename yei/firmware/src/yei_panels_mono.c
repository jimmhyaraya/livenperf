/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-MINI's panel (the classic three-oscillator mono synth; LADDER, eng_ladder.c, engine 14), as the approved
 * design has it (edicion-especial/fuente/build.py SYN: J-MINI), on the panel framework (yei_panel.h).
 *   K1..K8   OSC:    OSC 1 WAVE, OSC 2 (wave + interval), PULSE WIDTH, DETUNE, OSC 2 LEVEL, OSC 3 LEVEL, GLIDE, DRIVE
 *            FILTER: CUTOFF, EMPHASIS, CONTOUR (the filter envelope, signed), LFO > FILTER, LFO RATE, LFO > PITCH, TUNE,
 *                    LEVEL
 *            FX:     J-106's
 *   Changed from the design, to what the engine has: K2 is OSC 2 as LADDER's WAV2 holds it (its wave and its interval
 *   in one value: SAW, SAW+7 .. PLS-12 ..), the interval also on pads 9..11; K3 (the design's INTERVAL) is PULSE WIDTH
 *   (P_ED_FX, eng_ladder.c ladder_shape: the PULSE wave's width, 5.0 = square).
 *   PADS     KNOBS RANGE GROUP | SAW TRI SQR PULSE (OSC 1's wave) | GLIDE (on / off, the time kept) |
 *            OSC 2 +7 +12 -12 (its interval; the lit one again: unison) | LEGATO (on: MONO legato, off: MONO, each
 *            note retriggered; J-MINI is never POLY: every preset of group M loads MONO or LEGATO, eng_ladder.c) |
 *            LFO TRIG HOLD (as J-106's) | pad 15 free (Yei 0.3: the ARP is its button's) | MANUAL
 *   SEQ      held: GLIDE the other way (a portamento pedal: on with the time GLIDE keeps, or off), back on the release
 *   SEQ PLAY held: vibrato (LFO > PITCH 3 at the LFO's rate), off on the release */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define YM_COL0 0x6DF1u   /* #6cbe8c */
#define YM_COL1 0x8E75u   /* #8fcea8 */
#define YM_COLFX 0x4D4Eu   /* #4cab71 */
#define YM_COLLFO 0xBF19u   /* #bae0c9 */
#define YM_PA 0x00FF64u
#define YM_PB 0x26FFBCu
#define YM_PC 0x26FF3Au
#define YM_PL 0x8CFFB9u
#define YM_GLIDE_DEF 53          /* GLIDE pad on with no time kept: LIVEnPERF's 30 (eng_ladder.c LADDER_GL) */

static ypn_keep_t ym_glide;                      /* the time GLIDE (pad 8) puts back (this load's, YEI-P-13) */

static void ymono_press(int p)
{
    track_t *t = TSEL;
    static const char *const W[4] = {"SAW", "TRI", "SQR", "PULSE"};
    static const int8_t IV[3] = {1, 2, 3};      /* pads 9..11: eng_ladder.c LADDER_IV's +7 +12 -12 */
    static const char *const IVN[3] = {"+7", "+12", "-12"};
    if (ypn_common_pad(t, p, 12, 13, 15))
        return;
    if (p >= 3 && p <= 6) {                     /* OSC 1's wave */
        yei_put(t, P_E0, p - 3);
        ui_say("OSC 1 ", W[p - 3]);
    } else if (p == 7) {                        /* GLIDE: off keeps its time for on */
        if (t->p[P_GLIDE]) {
            ypn_keep(&ym_glide, t->p[P_GLIDE]);
            yei_put(t, P_GLIDE, 0);
        } else {
            yei_put(t, P_GLIDE, ypn_kept(&ym_glide, YM_GLIDE_DEF));
        }
        ui_say("GLIDE ", t->p[P_GLIDE] ? "ON" : "OFF");
    } else if (p >= 8 && p <= 10) {             /* OSC 2's interval (WAV2's bits 2..4), the lit one: back to unison */
        int32_t w = t->p[P_E1], iv = (w >> 2) == IV[p - 8] ? 0 : IV[p - 8];
        yei_put(t, P_E1, (w & 3) + iv * 4);
        ui_say("OSC 2 ", iv ? IVN[p - 8] : "UNISON");
    } else if (p == 11) {                       /* LEGATO: the mono synth's legato, or plain MONO (each note again) */
        yei_put(t, P_VOICE, t->p[P_VOICE] == V_LEGATO ? V_MONO : V_LEGATO);
        ui_say("LEGATO ", t->p[P_VOICE] == V_LEGATO ? "ON" : "OFF");
    }
}

static int ymono_lit(int p)
{
    const track_t *t = TSEL;
    int c = ypn_common_lit(t, p, 12, 13, 15);
    if (c >= 0)
        return c;
    if (p >= 3 && p <= 6)
        return (t->p[P_E0] & 3) == p - 3;
    if (p == 7)
        return t->p[P_GLIDE] != 0;
    if (p >= 8 && p <= 10)
        return (t->p[P_E1] >> 2) == p - 7;      /* 1 +7, 2 +12, 3 -12 */
    if (p == 11)
        return t->p[P_VOICE] == V_LEGATO;
    return 0;
}

static ypn_hold_t ym_seq[2];
static void ymono_seq(int which, int held)
{
    track_t *t = TSEL;
    if (which == 0)
        ypn_momentary(&ym_seq[0], t, P_GLIDE, t->p[P_GLIDE] ? 0 : ypn_kept(&ym_glide, YM_GLIDE_DEF), held,
                      t->p[P_GLIDE] && held > 0 ? "GLIDE OFF: " : "GLIDE ");
    else
        ypn_momentary(&ym_seq[1], t, P_LD_PIT, 3, held, "VIBRATO ");
}

const yei_panel_t YEI_PMONO = {
    .engi = ENGI_LADDER,
    .logo = "J-MINI",
    .model = "MINI",
    .band = 0x3C6Cu,   /* #3e8f62 */
    .band2 = 0x08E2u,   /* #0e1f16: the band at 22 % */
    .seg = 0x6DF1u,   /* #6cbe8c: the preset number, the bars' colour */
    .pg = {
        {"OSC", YM_COL0, {{"W1", "OSC 1 WAVE", P_E0, 1, 0}, {"W2", "OSC 2 WAVE", P_E1, 1, 0},
                           {"PW", "PULSE WIDTH", P_ED_FX, 0, 0}, {"DTN", "DETUNE", P_E2, 0, 0},
                           {"O2", "OSC 2 LEVEL", P_E3, 0, 0}, {"O3", "OSC 3 LEVEL", P_E4, 0, 0},
                           {"GLI", "GLIDE", P_GLIDE, 0, 0}, {"DRV", "MIXER DRIVE", P_E7, 0, 0}}, YM_PA},
        {"FILTER", YM_COL1, {{"CUT", "CUTOFF", P_E5, 0, 0}, {"EMP", "EMPHASIS", P_E6, 0, 0},
                              {"ENV", "CONTOUR", P_ED_FLT, 2, 0}, {"MOD", "LFO > FILTER", P_LD_FLT, 0, 0},
                              {"RTE", "LFO RATE", P_LRATE, 0, YM_COLLFO}, {"VIB", "LFO > PITCH", P_LD_PIT, 0, YM_COLLFO},
                              {"TUN", "TUNE", YEI_K_TUNE, 2, 0}, {"VOL", "LEVEL", P_LEVEL, 0, 0}}, YM_PL},
        YEI_FX_PAGE_C(YM_COLFX, YM_PC),
    },
    .pad = {
        {"KNOBS", YM_PA, "PAGE"}, {"RANGE", YM_PB, "RNG"}, {"GROUP", YM_PA, "GRP"}, {"SAW", YM_PA},
        {"TRI", YM_PA}, {"SQR", YM_PA}, {"PULSE", YM_PA, "PULS"}, {"GLIDE", YM_PB, "GLID"},
        {"OSC 2 +7", YM_PC, "OSC 2+7"}, {"OSC 2 +12", YM_PC, "OSC 2+12"}, {"OSC 2 -12", YM_PC, "OSC 2-12"},
        {"LEGATO", YM_PB, "LEG"},
        {"LFO TRIG", YM_PL}, {"HOLD", YEI_PAD_PERF}, YEI_PAD_FREE, {"MANUAL", YEI_PAD_PERF, "MAN"},
    },
    .pad_press = ymono_press,
    .pad_lit = ymono_lit,
    .seq_btn = ymono_seq,
};
