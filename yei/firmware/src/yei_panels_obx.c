/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-OBX's panel (inspired by a classic 1980 eight-voice American polysynth; OBX, eng_obx.c, engine 19)
 * on the panel framework (yei_panel.h).
 *   K1..K8   OSC:     OSC 2 FREQ (semitones over oscillator 1, -24 .. +36), DETUNE (cents), PULSE WIDTH (P_ED_FX),
 *                     PWM (LFO > SHP), MIX (1 .. 1+2 .. 2), LFO RATE, LFO > PITCH (squared: fine at the low end),
 *                     GLIDE
 *            FILTER:  CUTOFF, RESONANCE, FILTER ENV (the filter envelope's amount, signed), LFO > FILTER, and the
 *                     filter envelope: F-ATTACK, F-DECAY, F-SUSTAIN, F-RELEASE (the faders stay the amplitude's ADSR)
 *            FX:      J-106's, INSERT in K1
 *   PADS     GLIDE (0.6: on / off, its time, OSC K8, kept) RANGE CHORUS (0.6: the send on / off; its amount is the FX faders' fourth) | 1 SAW, 1 PULSE: oscillator 1's two waves, each on / off (neither: a
 *            triangle, both: the two mixed, as the original's switches) | 2 SAW, 2 PULSE: oscillator 2's | SYNC
 *            (oscillator 2 restarts with oscillator 1) | F-ENV: the filter envelope to oscillator 2's pitch, OFF ->
 *            +12 -> +24 -> +36 semitones (with SYNC: the sweep) | NOISE (on / off, the preset's level kept) | 4 POLE
 *            (the 24 dB filter; off: the 12 dB one) | TRACK (the filter follows the keyboard) | UNISON | LFO OSC: the
 *            oscillators the LFO's vibrato and PWM reach, 1+2 -> 1 -> 2 | LFO WAVE: SINE -> SQUARE -> S&H (the
 *            original's three) | (TAP: the framework's)
 *   SEQ      VIBRATO, a switch: LFO > PITCH up to 10 (a third of a semitone) while on
 * This file compiles to nothing until core.h has ENGI_OBX (the integrator's shared edits). */
#ifdef ENGI_OBX
#include "yei_panels_common.h"

/* one hue per synth (Yei 0.1.1): J-OBX's a periwinkle blue (240 degrees); the pages shades of it */
#define YX_COL0 0x8C5Eu          /* #8888f2 */
#define YX_COL1 0xB5BEu          /* #b6b6f7 */
#define YX_COLFX 0x5ADDu         /* #5a5aed */
#define YX_COLLFO 0xDEFFu        /* #dfdffb */
#define YX_PA 0x4646FFu          /* the synth's pads (0.6: 0x9696FF on the LEDs was nearly white) */
#define YX_NOISE_DEF 64          /* NOISE on with no level kept */
#define YX_VIB 10                /* SEQ's vibrato: LFO > PITCH at least this (eng_obx.c: squared, +-30 cents) */

static ypn_keep_t yx_noise, yx_trk;              /* the level NOISE puts back, TRACK's amount (this load's) */

/* F-ENV's four positions (OBX_PENV: 42 an octave) */
static const uint8_t YX_FE[4] = {0, 42, 84, 126};
static uint32_t yx_fenv(const track_t *t)
{
    int32_t v = t->p[OBX_PENV];
    return v <= 0 ? 0u : v <= 63 ? 1u : v <= 105 ? 2u : 3u;
}
/* LFO WAVE's three (P_LWAVE: 0 SINE, 3 SQUARE, 4 S&H; a TRI or SAW from elsewhere counts as SINE) */
static uint32_t yx_lw(const track_t *t) { return t->p[P_LWAVE] == 3 ? 1u : t->p[P_LWAVE] == 4 ? 2u : 0u; }

static void yx_press(int p)
{
    track_t *t = TSEL;
    static const char *const WN[4] = {"TRIANGLE", "SAW", "PULSE", "SAW+PULSE"};
    if (ypn_common_pad(t, p, -1))
        return;
    switch (p) {
    case 0:
        ypn_glide(t);
        break;
    case 2:
        ypn_chorus(t);
        break;
    case 3: case 4: case 5: case 6: {            /* an oscillator's SAW / PULSE switch (N_OBX_W: bit 0, bit 1) */
        uint32_t id = p < 5 ? P_E0 : P_E1, w = ((uint32_t)t->p[id] & 3u) ^ (1u << ((p - 3) & 1));
        yei_put(t, id, (int32_t)w);
        ui_say(p < 5 ? "OSC 1 " : "OSC 2 ", WN[w]);
        break;
    }
    case 7:
        yei_put(t, OBX_SYNC, !t->p[OBX_SYNC]);
        ui_say("SYNC ", t->p[OBX_SYNC] ? "ON" : "OFF");
        break;
    case 8: {
        static const char *const FN[4] = {"OFF", "+12", "+24", "+36"};
        uint32_t k = (yx_fenv(t) + 1u) % 4u;
        yei_put(t, OBX_PENV, YX_FE[k]);
        ui_say("F-ENV > OSC 2 ", FN[k]);
        break;
    }
    case 9:
        ypn_switch(t, OBX_NOISE, &yx_noise, YX_NOISE_DEF, "NOISE ");
        break;
    case 10:
        yei_put(t, OBX_POLE, !t->p[OBX_POLE]);
        ui_say("FILTER ", t->p[OBX_POLE] ? "4 POLE 24 DB" : "2 POLE 12 DB");
        break;
    case 11:
        ypn_switch(t, OBX_TRK, &yx_trk, 127, "TRACK ");
        break;
    case 12:
        ypn_unison(t);
        break;
    case 13: {
        static const char *const DN[3] = {"OSC 1+2", "OSC 1", "OSC 2"};
        uint32_t k = ((uint32_t)clamp(t->p[OBX_LDST], 0, 2) + 1u) % 3u;
        yei_put(t, OBX_LDST, (int32_t)k);
        ui_say("LFO > ", DN[k]);
        break;
    }
    case 14: {
        static const char *const LN[3] = {"SINE", "SQUARE", "S&H"};
        static const uint8_t LW[3] = {0, 3, 4};
        uint32_t k = (yx_lw(t) + 1u) % 3u;
        yei_put(t, P_LWAVE, LW[k]);
        ui_say("LFO ", LN[k]);
        break;
    }
    default:
        break;
    }
}

static int yx_lit(int p)
{
    const track_t *t = TSEL;
    int c = ypn_common_lit(t, p, -1);
    if (c >= 0)
        return c;
    switch (p) {
    case 0: return t->p[P_GLIDE] != 0;
    case 2: return t->p[P_CHOR] != 0;
    case 3: case 4: return ((uint32_t)t->p[P_E0] >> (p - 3)) & 1u;
    case 5: case 6: return ((uint32_t)t->p[P_E1] >> (p - 5)) & 1u;
    case 7: return t->p[OBX_SYNC] != 0;
    case 8: return ypn_off_step(yx_fenv(t), 4);
    case 9: return t->p[OBX_NOISE] != 0;
    case 10: return ypn_step(t->p[OBX_POLE] != 0, 2);   /* 2 POLE, 4 POLE: two options, none an off */
    case 11: return t->p[OBX_TRK] != 0;
    case 12: return t->p[P_VOICE] == V_UNISON;
    case 13: return ypn_step((uint32_t)clamp(t->p[OBX_LDST], 0, 2), 3);   /* 1+2, 1, 2 */
    case 14: return ypn_step(yx_lw(t), 3);
    default:
        return 0;
    }
}

static ypn_hold_t yx_vib;
static void yx_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    ypn_momentary(&yx_vib, t, P_LD_PIT, ypn_more(t->p[P_LD_PIT], YX_VIB), held, "VIBRATO ");
}

/* (0.7, JJ) the pads of several options: the one chosen as the label (yei_panel.h opt) */
static const yei_opt_t yx_opt[] = {{"RANGE", {"RNG 32'", "RNG 16'", "RNG 8'", "RNG 4'"}}, {"F-ENV", {"FENV +12", "FENV +24", "FENV +36"}}, {"4 POLE", {"2 POLE", "4 POLE"}}, {"LFO OSC", {"LFO 1+2", "LFO 1", "LFO 2"}}, {"LFO WAVE", {"LFO SIN", "LFO SQR", "LFO S&H"}}, {0}};
/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t YX_KS_0[] = {{"CONTROL", 0, 1}, {"MOD", 2, 4}, {"OSCILLATORS", 5, 6}, {"EXTRA", 7, 7}, {0}};
static const yei_psec_t YX_KS_1[] = {{"FILTER", 0, 3}, {"FILTER ENV", 4, 7}, {0}};
static const yei_psec_t YX_KS_FX[] = {{"TEMPO", 0, 0}, {"SOUND", 1, 1}, {"REVERB", 2, 3}, {"DELAY", 4, 6}, {"OUTPUT", 7, 7}, {0}};
static const char *const YX_DIAL[YEI_NPG][8] = {
    {"PORTA", "DETUNE", "RATE", "OSC", "PWM", "WIDTH", "FREQ 2", "MIX 1-2"},
    {"FREQ", "RESO", "ENV", "LFO", "ATTACK", "DECAY", "SUST", "RELEASE"},
    {"BPM", "VINTAGE", "TIME", "LEVEL", "TYPE", "TIME", "LEVEL", "LEVEL"}};
const yei_panel_t YEI_POBX = {
    .tint = {{0x2E60FF, 0x8346FF}, {0x2E60FF, 0x4646FF, 0x8346FF}, {0x2E60FF, 0x3E4EFF, 0x5946FF, 0x8346FF}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .opt = yx_opt,
    .engi = ENGI_OBX,
    .logo = "J-OBX",
    .model = "OBX",
    .band = 0x4A56u,   /* #4a4ab5 */
    .band2 = 0x1085u,   /* #101028: the band at 22 % */
    .seg = 0x8C5Eu,   /* #8888f2: the preset number, the bars' colour */
    .pg = {
        {"OSC", YX_COL0, {{"GLI", "GLIDE", P_GLIDE, 0, 0}, {"DET", "DETUNE", P_E3, 0, 0},
            {"RTE", "LFO RATE", P_LRATE, 0, YX_COLLFO}, {"VIB", "LFO > PITCH", P_LD_PIT, 0, YX_COLLFO},
            {"PWM", "PWM", P_LD_SHP, 0, YX_COLLFO}, {"PW", "PULSE WIDTH", P_ED_FX, 0, 0},
            {"FRQ", "OSC 2 FREQ", P_E2, 3, 0}, {"MIX", "MIX 1-2", P_E6, 0, 0}}},
        {"FILTER", YX_COL1, {{"CUT", "CUTOFF", P_E4, 0, 0}, {"RES", "RESONANCE", P_E5, 0, 0},
            {"ENV", "FILTER ENV", P_E7, 2, 0}, {"MOD", "LFO > FILTER", P_LD_FLT, 0, YX_COLLFO},
            {"F-A", "F-ATTACK", OBX_FATK, 0, 0}, {"F-D", "F-DECAY", OBX_FDEC, 0, 0},
            {"F-S", "F-SUSTAIN", OBX_FSUS, 0, 0}, {"F-R", "F-RELEASE", OBX_FREL, 0, 0}}},
        YEI_FX_PAGE_INS(YX_COLFX),
    },
    .pad = {
        {"GLIDE", YX_PA, "GLID"}, {"RANGE", YX_PA, "RNG"}, {"CHORUS", YX_PA, "CHO"}, {"1 SAW", YX_PA, "1 SAW"},
        {"1 PULSE", YX_PA, "1 PLS"}, {"2 SAW", YX_PA, "2 SAW"}, {"2 PULSE", YX_PA, "2 PLS"}, {"SYNC", YX_PA, "SYNC"},
        {"F-ENV", YX_PA, "F ENV"}, {"NOISE", YX_PA, "NOIS"}, {"4 POLE", YX_PA, "4 POLE"}, {"TRACK", YX_PA, "TRK"},
        {"UNISON", YX_PA, "UNI"}, {"LFO OSC", YX_PA}, {"LFO WAVE", YX_PA},
        YEI_PAD_FREE,
    },
    .pad_press = yx_press,
    .pad_lit = yx_lit,
    .seq_btn = yx_seq,
    .seq_name = {"VIBRATO"},
    .ksec = {YX_KS_0, YX_KS_1, YX_KS_FX},
    .kdial = YX_DIAL,
};
#endif
