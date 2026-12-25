/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-C80's panel (inspired by a classic 1977 eight-voice polysynth; DUAL, eng_dual.c, engine 16) on the
 * panel framework (yei_panel.h).
 *   K1..K8   LAYERS:  SINE LEVEL (the sines', past the filters), LFO RATE, DETUNE II (cents, signed), BALANCE (I .. I+II .. II),
 *                     PULSE WIDTH (P_ED_FX), PWM (LFO > SHP), LFO > PITCH, GLIDE
 *            FILTER:  BRILLIANCE (the low-pass cutoff), RESONANCE (both filters'), HPF (the high-pass cutoff), INITIAL LEVEL
 *                     (signed), ATTACK LEVEL (ENV > FLT, signed), F-ATTACK, F-DECAY (the filters' envelope), LFO > FILTER
 *                     (0.6.4: UNI DETUNE, LFO DELAY and TREMOLO, which the original has not or as another thing, gave
 *                     their knobs to SINE LEVEL, F-ATTACK and F-DECAY; a sound keeps the values it had)
 *            FX:      J-106's
 *   PADS     RING MOD (0.6.4, TREMOLO before: OFF -> SLOW, 5 Hz, a tremolo -> FAST, 80 Hz and up, metallic) RANGE LAYER (0.6: I+II, the preset's BALANCE -> I alone -> II alone) | I SAW, I PULSE, I SINE: layer I's
 *            waves, each on / off (one always stays on) | II SAW, II PULSE, II SINE: layer II's | VIBRATO (0.6.3: LFO > PITCH
 *            on / off, its depth kept) | CHORUS (on / off, the amount, FX fader 4, kept) | VOICE (0.6.3: POLY, MONO, UNISON) | LFO TRIG | GLIDE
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
#define Y80_PA 0xCF00FFu         /* the synth's pads */

/* the balance's three positions (BALANCE, P_E3): LAYER's */
static uint32_t y80_bal(const track_t *t)
{
    int32_t b = t->p[P_E3];
    return b <= 8 ? 0u : b >= 119 ? 1u : 2u;     /* 0 I, 1 II, 2 I+II */
}
static ypn_keep_t y80_vbk;                       /* the depth VIBRATO (pad 10) puts back */
#define Y80_VIB_DEF 3                            /* .. with none kept */
static ypn_keep_t y80_mix;                       /* the balance LAYER (pad 3) comes back to (this load's, YEI-P-13) */

/* the ring modulator's three positions: 0 off, 1 slow, 2 fast (eng_dual.c C80_RS: 64 is 10 Hz) */
static uint32_t y80_ring(const track_t *t) { return !t->p[C80_RM] ? 0u : t->p[C80_RS] < 64 ? 1u : 2u; }
static void y80_ring_next(track_t *t)
{
    static const char *const N[3] = {"OFF", "SLOW", "FAST"};
    static const struct { uint8_t id, v[2]; } R[5] = {   /* share, speed, its envelope's depth, attack, decay */
        {C80_RM, {64, 100}}, {C80_RS, {49, 107}}, {C80_RD, {0, 16}}, {C80_RA, {0, 40}}, {C80_RE, {0, 90}}};
    uint32_t k = (y80_ring(t) + 1u) % 3u, i;
    if (!k)
        yei_put(t, C80_RM, 0);
    for (i = 0; k && i < NELEM(R); i++)
        yei_put(t, R[i].id, R[i].v[k - 1u]);
    ui_say("RING MOD ", N[k]);
}

static void y80_press(int p)
{
    track_t *t = TSEL;
    static const char *const WN[3] = {"SAW", "PULSE", "SINE"};
    if (ypn_common_pad(t, p, 12))
        return;
    switch (p) {
    case 0:
        y80_ring_next(t);
        break;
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
        ypn_switch(t, P_LD_PIT, &y80_vbk, Y80_VIB_DEF, "VIBRATO ");
        break;
    case 10:
        ypn_chorus(t);
        break;
    case 11:
        ypn_voice(t);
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
    case 0: return ypn_off_step(y80_ring(t), 3);
    case 2: return ypn_step((y80_bal(t) + 1u) % 3u, 3);   /* I+II, I, II */
    case 3: case 4: case 5:
        return (DUAL_WB(t->p[P_E0]) >> (p - 3)) & 1u;
    case 6: case 7: case 8:
        return (DUAL_WB(t->p[P_E1]) >> (p - 6)) & 1u;
    case 9: return t->p[P_LD_PIT] != 0;
    case 10: return t->p[P_CHOR] != 0;
    case 11: return ypn_voice_lit(t);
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

/* (0.7, JJ) the pads of several options: the one chosen as the label (yei_panel.h opt) */
static const yei_opt_t y80_opt[] = {{"RANGE", {"RNG 32'", "RNG 16'", "RNG 8'", "RNG 4'"}}, {"VOICE", {"POLY", "MON", "UNI"}}, {"LFO WAVE", {"LFO SIN", "LFO SAW", "LFO SQR", "LFO S&H"}}, {"LFO TRIG", {"TRIG NOTE", "TRIG FREE"}}, {"RING MOD", {"RING SLO", "RING FAST"}}, {"LAYER", {"LAY I+II", "LAY I", "LAY II"}}, {0}};
/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t Y80_KS_0[] = {{"PORTA", 0, 0}, {"PITCH II", 1, 1}, {"SUB OSC", 2, 4}, {"VCO", 5, 6}, {"VCF", 7, 7}, {0}};
static const yei_psec_t Y80_KS_1[] = {{"VCF", 0, 0}, {"VCF ENV", 1, 4}, {"VCA", 5, 5}, {"MIX", 6, 6}, {"OVERALL", 7, 7}, {0}};
static const yei_psec_t Y80_KS_FX[] = {{"TEMPO", 0, 0}, {"SOUND", 1, 1}, {"REVERB", 2, 3}, {"DELAY", 4, 6}, {"OUTPUT", 7, 7}, {0}};
static const char *const Y80_DIAL[YEI_NPG][8] = {
    {"TIME", "DETUNE", "SPEED", "VCO", "VCF", "PWM", "WIDTH", "HPF"},
    {"RESO", "INITIAL", "ATT LVL", "ATTACK", "DECAY", "SINE", "I - II", "BRILL"},
    {"BPM", "VINTAGE", "TIME", "LEVEL", "TYPE", "TIME", "LEVEL", "LEVEL"}};
const yei_panel_t YEI_P80 = {
    .tint = {{0x8F00FF, 0xEC00B2}, {0x8F00FF, 0xCF00FF, 0xEC00B2}, {0x8F00FF, 0xB800FF, 0xD900E4, 0xEC00B2}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .opt = y80_opt,
    .engi = ENGI_DUAL,
    .logo = "J-C80",
    .model = "C80",
    .band = 0x8A73u,   /* #8a4e9a */
    .band2 = 0x1884u,   /* #1e1122: the band at 22 % */
    .seg = 0xB3F8u,   /* #b77fc4: the preset number, the bars' colour */
    .pg = {
        {"VCO", Y80_COL0, {{"GLI", "GLIDE", P_GLIDE, 0, 0}, {"DET", "DETUNE II", P_E2, 2, 0},
            {"RTE", "LFO RATE", P_LRATE, 0, Y80_COLLFO}, {"VIB", "LFO > PITCH", P_LD_PIT, 0, Y80_COLLFO},
            {"MOD", "LFO > FILTER", P_LD_FLT, 0, Y80_COLLFO}, {"PWM", "PWM", P_LD_SHP, 0, Y80_COLLFO},
            {"PW", "PULSE WIDTH", P_ED_FX, 0, 0}, {"HPF", "HPF", P_E6, 0, 0}}},
        {"VCF", Y80_COL1, {{"RES", "RESONANCE", P_E5, 0, 0}, {"IL", "INITIAL LVL", P_E7, 2, 0},
            {"AL", "ATTACK LVL", P_ED_FLT, 2, 0}, {"F-A", "F-ATTACK", C80_FA, 0, 0},
            {"F-D", "F-DECAY", C80_FD, 0, 0}, {"SIN", "SINE LEVEL", C80_SIN, 0, 0},
            {"BAL", "BALANCE", P_E3, 0, 0}, {"BRI", "BRILLIANCE", P_E4, 0, 0}}},
        YEI_FX_PAGE_INS(Y80_COLFX),                    /* (0.6: LEVEL last, INSERT first) */
    },
    .pad = {
        {"RING MOD", Y80_PA, "RING"}, {"RANGE", Y80_PA, "RNG"}, {"LAYER", Y80_PA, "LAY"}, {"I SAW", Y80_PA, "1 SAW"},
        {"I PULSE", Y80_PA, "1 PLS"}, {"I SINE", Y80_PA, "1 SIN"}, {"II SAW", Y80_PA, "2 SAW"},
        {"II PULSE", Y80_PA, "2 PLS"}, {"II SINE", Y80_PA, "2 SIN"}, {"VIBRATO", Y80_PA, "VIB"},
        {"CHORUS", Y80_PA, "CHO"}, {"VOICE", Y80_PA, "VOIC"}, {"LFO TRIG", Y80_PA}, {"GLIDE", Y80_PA, "GLID"}, {"LFO WAVE", Y80_PA},
        YEI_PAD_FREE,
    },
    .pad_press = y80_press,
    .pad_lit = y80_lit,
    .seq_btn = y80_seq,
    .seq_name = {"TOUCH"},
    .ksec = {Y80_KS_0, Y80_KS_1, Y80_KS_FX},
    .kdial = Y80_DIAL,
};
