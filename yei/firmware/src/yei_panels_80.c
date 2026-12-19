/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-C80's panel (inspired by a classic 1977 eight-voice polysynth; DUAL, eng_dual.c, engine 16) on the
 * panel framework (yei_panel.h).
 *   K1..K8   LAYERS:  LAYER I WAVE, LAYER II WAVE, DETUNE II (cents, signed), BALANCE (I .. I+II .. II), PULSE WIDTH
 *                     (P_ED_FX), PWM (LFO > SHP), TREMOLO (LFO > AMP), GLIDE
 *            FILTER:  BRILLIANCE (the low-pass cutoff), RESONANCE, HPF (the high-pass cutoff), INITIAL LEVEL (signed),
 *                     ATTACK LEVEL (ENV > FLT, signed), LFO RATE, LFO > PITCH, LFO > FILTER
 *            FX:      J-106's
 *   PADS     KNOBS RANGE GROUP | I SAW, I PULSE, I SINE: layer I's waves, each on / off (one always stays on) | II SAW,
 *            II PULSE, II SINE: layer II's | LAYER I, LAYER II, I+II: the balance (radio) | LFO WAVE: SINE -> SAW ->
 *            SQUARE -> S&H (the sub-oscillator's waves) | HOLD (as J-106's) | pad 15 free (Yei 0.3) | MANUAL
 *   SEQ      held: TOUCH, full pressure (as channel pressure: the filter opens, the LFO's vibrato) and LFO > PITCH 2,
 *            off on the release
 *   SEQ PLAY the balance mirrored (I <-> II: BALANCE v -> 127 - v; I+II stays) */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define Y80_COL0 0xB3F8u   /* #b77fc4 */
#define Y80_COL1 0xCD1Au   /* #cba2d4 */
#define Y80_COLFX 0xA2F6u   /* #a35cb4 */
#define Y80_COLLFO 0xE67Cu   /* #e2cce7 */
#define Y80_PA 0xCF00FFu
#define Y80_PB 0xFF26E7u
#define Y80_PC 0x9526FFu
#define Y80_PL 0xE98CFFu
#define Y80_LYR Y80_PA           /* pads: the layers' waves */
#define Y80_BAL Y80_PB           /* .. the balance */
#define Y80_LFO Y80_PL           /* .. the LFO */
#define Y80_PRF YEI_PAD_PERF     /* .. HOLD MANUAL (as every synth's) */

/* the balance's three positions (BALANCE, P_E3) */
static uint32_t y80_bal(const track_t *t)
{
    int32_t b = t->p[P_E3];
    return b <= 8 ? 0u : b >= 119 ? 1u : 2u;     /* 0 I, 1 II, 2 I+II */
}
/* the LFO's waves on the pad: SIN SAW SQR S&H (N_LWAVE 0 2 3 4); its place 0..3 (TRI, 1, from elsewhere: SAW's) */
static const uint8_t Y80_LW[4] = {0, 2, 3, 4};
static uint32_t y80_lw(const track_t *t)
{
    static const uint8_t K[5] = {0, 1, 1, 2, 3};
    return K[(uint32_t)t->p[P_LWAVE] % 5u];
}

static void y80_press(int p)
{
    track_t *t = TSEL;
    static const char *const WN[3] = {"SAW", "PULSE", "SINE"};
    static const char *const LN[4] = {"SINE", "SAW", "SQUARE", "S&H"};
    if (ypn_common_pad(t, p, -1, 13, 15))
        return;
    switch (p) {
    case 3: case 4: case 5: case 6: case 7: case 8: {   /* a layer's wave on / off (N_DUAL_W: the bits of v + 1) */
        uint32_t id = p < 6 ? P_E0 : P_E1, bit = 1u << ((p - 3) % 3), b = DUAL_WB(t->p[id]);
        if ((b ^ bit) == 0u) {
            ui_say(p < 6 ? "LAYER I " : "LAYER II ", "ONE WAVE STAYS");
            break;
        }
        b ^= bit;
        yei_put(t, id, (int32_t)b - 1);
        ui_say(b & bit ? (p < 6 ? "I ON " : "II ON ") : (p < 6 ? "I OFF " : "II OFF "), WN[(p - 3) % 3]);
        break;
    }
    case 9: case 10: case 11: {                 /* the balance */
        static const int16_t B[3] = {0, 127, 64};
        static const char *const BN[3] = {"I", "II", "I+II"};
        if (y80_bal(t) != (uint32_t)(p - 9))
            yei_put(t, P_E3, B[p - 9]);
        ui_say("LAYER ", BN[p - 9]);
        break;
    }
    case 12: {                                  /* the LFO's wave */
        uint32_t k = t->p[P_LWAVE] == 1 ? 1u : (y80_lw(t) + 1u) % 4u;   /* (TRI: SAW next) */
        yei_put(t, P_LWAVE, Y80_LW[k]);
        ui_say("LFO ", LN[k]);
        break;
    }
    default:
        break;
    }
}

static int y80_lit(int p)
{
    const track_t *t = TSEL;
    int c = ypn_common_lit(t, p, -1, 13, 15);
    if (c >= 0)
        return c;
    switch (p) {
    case 3: case 4: case 5:
        return (DUAL_WB(t->p[P_E0]) >> (p - 3)) & 1u;
    case 6: case 7: case 8:
        return (DUAL_WB(t->p[P_E1]) >> (p - 6)) & 1u;
    case 9: case 10: case 11:
        return y80_bal(t) == (uint32_t)(p - 9);
    case 12:                                    /* the wave: 25 50 75 100 % */
        return t->p[P_LWAVE] == 1 ? 10 : 25 * (int)(y80_lw(t) + 1u);
    default:
        return 0;
    }
}

static ypn_hold_t y80_vib;
static void y80_seq(int which, int held)
{
    track_t *t = TSEL;
    if (which == 0) {                           /* TOUCH: pressure full while held (let go, cancelled: none, on the */
        if (held > 0)                           /* track it was pressed on) */
            t->at = 127;
        else if (y80_vib.on)
            (y80_vib.t ? y80_vib.t : t)->at = 0;
        ypn_momentary(&y80_vib, t, P_LD_PIT, 2, held, "TOUCH ");
    } else if (held > 0) {                          /* the balance mirrored */
        yei_put(t, P_E3, 127 - t->p[P_E3]);
        ui_say("LAYER ", y80_bal(t) == 0u ? "I" : y80_bal(t) == 1u ? "II" : "I+II");
    }
}

const yei_panel_t YEI_P80 = {
    .engi = ENGI_DUAL,
    .logo = "J-C80",
    .model = "C80",
    .band = 0x8A73u,   /* #8a4e9a */
    .band2 = 0x1884u,   /* #1e1122: the band at 22 % */
    .seg = 0xB3F8u,   /* #b77fc4: the preset number, the bars' colour */
    .pg = {
        {"LAYERS", Y80_COL0, {{"WV1", "LAYER I WAVE", P_E0, 1, 0}, {"WV2", "LAYER II WAV", P_E1, 1, 0},
                               {"DET", "DETUNE II", P_E2, 2, 0}, {"BAL", "BALANCE", P_E3, 0, 0},
                               {"PW", "PULSE WIDTH", P_ED_FX, 0, 0}, {"PWM", "PWM", P_LD_SHP, 0, Y80_COLLFO},
                               {"TRM", "TREMOLO", P_LD_AMP, 0, Y80_COLLFO}, {"GLI", "GLIDE", P_GLIDE, 0, 0}}, Y80_PA},
        {"FILTER", Y80_COL1, {{"BRI", "BRILLIANCE", P_E4, 0, 0}, {"RES", "RESONANCE", P_E5, 0, 0},
                               {"HPF", "HPF", P_E6, 0, 0}, {"IL", "INITIAL LVL", P_E7, 2, 0},
                               {"AL", "ATTACK LVL", P_ED_FLT, 2, 0}, {"RTE", "LFO RATE", P_LRATE, 0, Y80_COLLFO},
                               {"VIB", "LFO > PITCH", P_LD_PIT, 0, Y80_COLLFO},
                               {"MOD", "LFO > FILTER", P_LD_FLT, 0, Y80_COLLFO}}, Y80_PL},
        YEI_FX_PAGE_C(Y80_COLFX, Y80_PC),
    },
    .pad = {
        {"KNOBS", Y80_PA, "PAGE"}, {"RANGE", Y80_PC, "RNG"}, {"GROUP", Y80_PA, "GRP"}, {"I SAW", Y80_LYR},
        {"I PULSE", Y80_LYR, "I PLS"}, {"I SINE", Y80_LYR}, {"II SAW", Y80_LYR}, {"II PULSE", Y80_LYR, "II PLS"},
        {"II SINE", Y80_LYR}, {"LAYER I", Y80_BAL, "LYR I"}, {"LAYER II", Y80_BAL, "LYR II"}, {"I+II", Y80_BAL},
        {"LFO WAVE", Y80_LFO}, {"HOLD", Y80_PRF}, YEI_PAD_FREE, {"MANUAL", Y80_PRF, "MAN"},
    },
    .pad_press = y80_press,
    .pad_lit = y80_lit,
    .seq_btn = y80_seq,
};
