/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-MINI's panel (the classic three-oscillator mono synth; LADDER, eng_ladder.c, engine 14), as the approved
 * design has it (edicion-especial/fuente/build.py SYN: J-MINI), on the panel framework (yei_panel.h).
 *   K1..K8   OSC:    OSC 2 WAVE (its wave alone, the interval kept: YEI_K_W2; Yei 0.3: OSC 1's wave is pads 4..7's),
 *                    LFO DELAY (0.3: OSC 2's interval is pads 9..11's), PULSE WIDTH, DETUNE, OSC 2 LEVEL, OSC 3 LEVEL,
 *                    GLIDE, DRIVE
 *            FILTER: CUTOFF, EMPHASIS, CONTOUR (the filter envelope, signed), LFO > FILTER, LFO RATE, LFO > PITCH, TUNE,
 *                    INSERT (0.6: LEVEL is the FX page's last knob)
 *            FX:     J-106's
 *   Changed from the design, to what the engine has: K3 (the design's INTERVAL) is PULSE WIDTH (P_ED_FX,
 *   eng_ladder.c ladder_shape: the PULSE wave's width, 5.0 = square).
 *   PADS     DRIVE (0.6: the mixer's, OSC K8, on / off, the amount kept) RANGE VIBRATO (0.6: LFO > PITCH on / off, the depth kept) | SAW TRI SQR PULSE (OSC 1's wave) | GLIDE (on / off, the time kept) |
 *            OSC 2 +7 +12 -12 (its interval; the lit one again: unison) | VOICE (0.6.2, Jaime; LEGATO before: POLY -> MONO,
 *            each note retriggered -> LEGATO) |
 *            LFO TRIG | OSC 3 (on / off, its level on K6 kept) | LFO WAVE (SINE SAW SQUARE S&H) | (TAP: the framework's)
 *   SEQ      GLIDE, a switch (on with the time GLIDE keeps, or the preset's when longer) */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define YM_COL0 0x6DF1u   /* #6cbe8c */
#define YM_COL1 0x8E75u   /* #8fcea8 */
#define YM_COLFX 0x4D4Eu   /* #4cab71 */
#define YM_COLLFO 0xBF19u   /* #bae0c9 */
#define YM_PA 0x00FF64u          /* the synth's pads */

static ypn_keep_t ym_o3;                         /* the level OSC 3 (pad 14) puts back (this load's, YEI-P-13) */
static ypn_keep_t ym_vib;                        /* .. the depth VIBRATO (pad 3) does */
#define YM_VIB_DEF 3                             /* .. with none kept */
static ypn_keep_t ym_drv;                        /* .. the amount DRIVE (pad 1) does */
#define YM_DRV_DEF 64

static void ymono_press(int p)
{
    track_t *t = TSEL;
    static const char *const W[4] = {"SAW", "TRI", "SQR", "PULSE"};
    static const int8_t IV[3] = {1, 2, 3};      /* pads 9..11: eng_ladder.c LADDER_IV's +7 +12 -12 */
    static const char *const IVN[3] = {"+7", "+12", "-12"};
    if (ypn_common_pad(t, p, 12))
        return;
    if (p == 0) {
        ypn_switch(t, P_E7, &ym_drv, YM_DRV_DEF, "DRIVE ");
    } else if (p == 2) {
        ypn_switch(t, P_LD_PIT, &ym_vib, YM_VIB_DEF, "VIBRATO ");
    } else if (p >= 3 && p <= 6) {              /* OSC 1's wave */
        yei_put(t, P_E0, p - 3);
        ui_say("OSC 1 ", W[p - 3]);
    } else if (p == 7) {                        /* GLIDE: off keeps its time for on */
        ypn_glide(t);
    } else if (p >= 8 && p <= 10) {             /* OSC 2's interval (WAV2's bits 2..4), the lit one: back to unison */
        int32_t w = t->p[P_E1], iv = (w >> 2) == IV[p - 8] ? 0 : IV[p - 8];
        yei_put(t, P_E1, (w & 3) + iv * 4);
        ui_say("OSC 2 ", iv ? IVN[p - 8] : "UNISON");
    } else if (p == 11) {                       /* VOICE: POLY, MONO (each note again), LEGATO */
        static const char *const VN[3] = {"POLY", "MONO", "LEGATO"};
        int32_t v = t->p[P_VOICE] >= V_LEGATO ? V_POLY : t->p[P_VOICE] + 1;
        yei_put(t, P_VOICE, v);
        ui_say("VOICE ", VN[v]);
    } else if (p == 13) {
        ypn_switch(t, P_E4, &ym_o3, 100, "OSC 3 ");
    } else if (p == 14) {
        ypn_lwave(t);
    }
}

static int ymono_lit(int p)
{
    const track_t *t = TSEL;
    int c = ypn_common_lit(t, p, 12);
    if (c >= 0)
        return c;
    if (p == 0)
        return t->p[P_E7] != 0;
    if (p == 2)
        return t->p[P_LD_PIT] != 0;
    if (p >= 3 && p <= 6)
        return (t->p[P_E0] & 3) == p - 3;
    if (p == 7)
        return t->p[P_GLIDE] != 0;
    if (p >= 8 && p <= 10)
        return (t->p[P_E1] >> 2) == p - 7;      /* 1 +7, 2 +12, 3 -12 */
    if (p == 11)
        return ypn_step((uint32_t)clamp(t->p[P_VOICE], V_POLY, V_LEGATO), 3);
    if (p == 13)
        return t->p[P_E4] != 0;
    if (p == 14)
        return ypn_lwave_lit(t);
    return 0;
}

static ypn_hold_t ym_seq;
static void ymono_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    ypn_momentary(&ym_seq, t, P_GLIDE, ypn_more(t->p[P_GLIDE], ypn_kept(&ypn_glide_k, YPN_GLIDE_DEF)), held,
                  "GLIDE SWITCH ");         /* (QA: was "GLIDE OFF: OFF") */
}

const yei_panel_t YEI_PMONO = {
    .engi = ENGI_LADDER,
    .logo = "J-MINI",
    .model = "MINI",
    .band = 0x3C6Cu,   /* #3e8f62 */
    .band2 = 0x08E2u,   /* #0e1f16: the band at 22 % */
    .seg = 0x6DF1u,   /* #6cbe8c: the preset number, the bars' colour */
    .pg = {
        {"OSC", YM_COL0, {{"W2", "OSC 2 WAVE", YEI_K_W2, 1, 0}, {"DLY", "LFO DELAY", P_LFADE, 0, YM_COLLFO},
                           {"PW", "PULSE WIDTH", P_ED_FX, 0, 0}, {"DTN", "DETUNE", P_E2, 0, 0},
                           {"O2", "OSC 2 LEVEL", P_E3, 0, 0}, {"O3", "OSC 3 LEVEL", P_E4, 0, 0},
                           {"GLI", "GLIDE", P_GLIDE, 0, 0}, {"DRV", "MIXER DRIVE", P_E7, 0, 0}}},
        {"FILTER", YM_COL1, {{"CUT", "CUTOFF", P_E5, 0, 0}, {"EMP", "EMPHASIS", P_E6, 0, 0},
                              {"ENV", "CONTOUR", P_ED_FLT, 2, 0}, {"MOD", "LFO > FILTER", P_LD_FLT, 0, 0},
                              {"RTE", "LFO RATE", P_LRATE, 0, YM_COLLFO}, {"VIB", "LFO > PITCH", P_LD_PIT, 0, YM_COLLFO},
                              {"TUN", "TUNE", YEI_K_TUNE, 2, 0}, {"INS", "INSERT", P_ITYPE, 1, YM_COLFX}}},
        YEI_FX_PAGE_C(YM_COLFX),
    },
    .pad = {
        {"DRIVE", YM_PA, "DRV"}, {"RANGE", YM_PA, "RNG"}, {"VIBRATO", YM_PA, "VIB"}, {"SAW", YM_PA}, {"TRI", YM_PA},
        {"SQR", YM_PA}, {"PULSE", YM_PA, "PULS"}, {"GLIDE", YM_PA, "GLID"}, {"OSC 2 +7", YM_PA, "OSC 2+7"},
        {"OSC 2 +12", YM_PA, "OSC 2+12"}, {"OSC 2 -12", YM_PA, "OSC 2-12"}, {"VOICE", YM_PA, "VOIC"},
        {"LFO TRIG", YM_PA}, {"OSC 3", YM_PA}, {"LFO WAVE", YM_PA}, YEI_PAD_FREE,
    },
    .pad_press = ymono_press,
    .pad_lit = ymono_lit,
    .seq_btn = ymono_seq,
    .seq_name = {"GLIDE"},
};
