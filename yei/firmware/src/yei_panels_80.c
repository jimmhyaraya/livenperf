/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-C80's panel (inspired by a classic 1977 eight-voice polysynth; DUAL, eng_dual.c, engine 16) on the
 * panel framework (yei_panel.h).
 *   K1..K8   LAYERS:  CHORUS (the send; Yei 0.3: the waves are the pads'), LFO DELAY, DETUNE II (cents, signed), BALANCE (I .. I+II .. II), PULSE WIDTH
 *                     (P_ED_FX), PWM (LFO > SHP), TREMOLO (LFO > AMP), GLIDE
 *            FILTER:  BRILLIANCE (the low-pass cutoff), RESONANCE, HPF (the high-pass cutoff), INITIAL LEVEL (signed),
 *                     ATTACK LEVEL (ENV > FLT, signed), LFO RATE, LFO > PITCH, LFO > FILTER
 *            FX:      J-106's
 *   PADS     (Yei 0.3, ux-pads-0.3 D3) KNOBS RANGE LAYER (0.6: I+II, the preset's BALANCE -> I alone -> II alone) | I SAW, I PULSE, I SINE: layer I's
 *            waves, each on / off (one always stays on) | II SAW, II PULSE, II SINE: layer II's | UNISON (POLY <->
 *            UNISON) | CHORUS (on / off, the amount on LAYERS K1 kept) | MONO (POLY <-> LEGATO) | LFO TRIG | GLIDE
 *            (on / off, the time on LAYERS K8 kept) | LFO WAVE: SINE -> SAW -> SQUARE -> S&H | (TAP: the
 *            framework's). The balance itself is K4's. (LAYER SWAP, SEQ PLAY's up to 0.5, mirrored it: nothing on the
 *            presets with the layers even, 17 of the 24)
 *   SEQ      TOUCH, a switch: full pressure (as channel pressure: the filter opens, the LFO's vibrato) and LFO > PITCH
 *            at least 2 */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define Y80_COL0 0xB3F8u   /* #b77fc4 */
#define Y80_COL1 0xCD1Au   /* #cba2d4 */
#define Y80_COLFX 0xA2F6u   /* #a35cb4 */
#define Y80_COLLFO 0xE67Cu   /* #e2cce7 */
#define Y80_PA 0xCF00FFu         /* Yei 0.3 (ux-pads-0.3 section 4): the synth's pads full, the LFO light */
#define Y80_PL 0xE98CFFu
#define Y80_PC 0x9526FFu         /* (the FX page's KNOBS colour, as before) */
#define Y80_CHO_DEF 64           /* CHORUS on with no amount kept */

/* the balance's three positions (BALANCE, P_E3): LAYER's */
static uint32_t y80_bal(const track_t *t)
{
    int32_t b = t->p[P_E3];
    return b <= 8 ? 0u : b >= 119 ? 1u : 2u;     /* 0 I, 1 II, 2 I+II */
}
static ypn_keep_t y80_cho;                       /* the amount CHORUS (pad 11) puts back (this load's, YEI-P-13) */
static ypn_keep_t y80_mix;                       /* .. the balance LAYER (pad 3) comes back to */

static void y80_press(int p)
{
    track_t *t = TSEL;
    static const char *const WN[3] = {"SAW", "PULSE", "SINE"};
    if (ypn_common_pad(t, p, 12))
        return;
    switch (p) {
    case 2: {                                   /* LAYER: I+II -> I alone -> II alone (eng_dual.c glides there) */
        static const char *const LN[3] = {"I", "II", "I+II"};
        uint32_t b = y80_bal(t);
        if (b == 2u)
            ypn_keep(&y80_mix, t->p[P_E3]);
        b = b == 2u ? 0u : b + 1u;
        yei_put(t, P_E3, b == 0u ? 0 : b == 1u ? 127 : ypn_kept(&y80_mix, 64));
        ui_say("LAYER ", LN[b]);
        break;
    }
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
    case 9:
        ypn_unison(t);
        break;
    case 10:
        ypn_switch(t, P_CHOR, &y80_cho, Y80_CHO_DEF, "CHORUS ");
        break;
    case 11:                                    /* MONO: POLY (or UNISON) <-> LEGATO */
        yei_put(t, P_VOICE, t->p[P_VOICE] == V_LEGATO ? V_POLY : V_LEGATO);
        ui_say("MONO ", t->p[P_VOICE] == V_LEGATO ? "ON" : "OFF");
        break;
    case 13:
        ypn_glide(t);
        break;
    case 14:
        ypn_lwave(t);
        break;
    default:
        break;
    }
}

static int y80_lit(int p)
{
    const track_t *t = TSEL;
    int c = ypn_common_lit(t, p, 12);
    if (c >= 0)
        return c;
    switch (p) {
    case 2: {                                   /* both: dark, I half, II full */
        static const uint8_t PCT[3] = {50, 1, 0};
        return PCT[y80_bal(t)];
    }
    case 3: case 4: case 5:
        return (DUAL_WB(t->p[P_E0]) >> (p - 3)) & 1u;
    case 6: case 7: case 8:
        return (DUAL_WB(t->p[P_E1]) >> (p - 6)) & 1u;
    case 9: return t->p[P_VOICE] == V_UNISON;
    case 10: return t->p[P_CHOR] != 0;
    case 11: return t->p[P_VOICE] == V_LEGATO;
    case 13: return t->p[P_GLIDE] != 0;
    case 14: return ypn_lwave_lit(t);
    default:
        return 0;
    }
}

static ypn_hold_t y80_vib;
static void y80_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    if (held > 0) {                             /* TOUCH: pressure full while on (0.5, a switch: a tap on, a tap */
        if (ypn_live(&y80_vib))                 /* off, on the track it was set on) */
            y80_vib.t->at = 0;
        else
            t->at = 127;
    }
    ypn_momentary(&y80_vib, t, P_LD_PIT, ypn_more(t->p[P_LD_PIT], 2), held, "TOUCH ");
}

const yei_panel_t YEI_P80 = {
    .engi = ENGI_DUAL,
    .logo = "J-C80",
    .model = "C80",
    .band = 0x8A73u,   /* #8a4e9a */
    .band2 = 0x1884u,   /* #1e1122: the band at 22 % */
    .seg = 0xB3F8u,   /* #b77fc4: the preset number, the bars' colour */
    .pg = {
        {"LAYERS", Y80_COL0, {{"CHO", "CHORUS", P_CHOR, 0, 0}, {"DLY", "LFO DELAY", P_LFADE, 0, Y80_COLLFO},
                               {"DET", "DETUNE II", P_E2, 2, 0}, {"BAL", "BALANCE", P_E3, 0, 0},
                               {"PW", "PULSE WIDTH", P_ED_FX, 0, 0}, {"PWM", "PWM", P_LD_SHP, 0, Y80_COLLFO},
                               {"TRM", "TREMOLO", P_LD_AMP, 0, Y80_COLLFO}, {"GLI", "GLIDE", P_GLIDE, 0, 0}}, Y80_PA},
        {"FILTER", Y80_COL1, {{"BRI", "BRILLIANCE", P_E4, 0, 0}, {"RES", "RESONANCE", P_E5, 0, 0},
                               {"HPF", "HPF", P_E6, 0, 0}, {"IL", "INITIAL LVL", P_E7, 2, 0},
                               {"AL", "ATTACK LVL", P_ED_FLT, 2, 0}, {"RTE", "LFO RATE", P_LRATE, 0, Y80_COLLFO},
                               {"VIB", "LFO > PITCH", P_LD_PIT, 0, Y80_COLLFO},
                               {"MOD", "LFO > FILTER", P_LD_FLT, 0, Y80_COLLFO}}, Y80_PL},
        YEI_FX_PAGE_INS(Y80_COLFX, Y80_PC),            /* (0.6: LEVEL last, INSERT first) */
    },
    .pad = {
        {"KNOBS", YEI_PAD_PERF, "KNOB"}, {"RANGE", YEI_PAD_PERF, "RNG"}, {"LAYER", Y80_PA, "LAY"}, {"I SAW", Y80_PA, "1 SAW"},
        {"I PULSE", Y80_PA, "1 PLS"}, {"I SINE", Y80_PA, "1 SIN"}, {"II SAW", Y80_PA, "2 SAW"},
        {"II PULSE", Y80_PA, "2 PLS"}, {"II SINE", Y80_PA, "2 SIN"}, {"UNISON", Y80_PA, "UNI"},
        {"CHORUS", Y80_PA, "CHO"}, {"MONO", Y80_PA, "MON"}, {"LFO TRIG", Y80_PL}, {"GLIDE", Y80_PA, "GLID"}, {"LFO WAVE", Y80_PL},
        YEI_PAD_FREE,
    },
    .pad_press = y80_press,
    .pad_lit = y80_lit,
    .seq_btn = y80_seq,
    .seq_name = {"TOUCH"},
};
