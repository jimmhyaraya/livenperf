/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-OBX's panel, the original's (its service manual's lists of switches and pots; UX's drawing, JJ's yes of
 * 25-Dec): OBX, eng_obx.c, engine 19, on the panel framework (yei_panel.h). OBX_HW 3 (a sound of before is brought to it as
 * it loads: eng_obx.c obx_up).
 *   K1..K8   OSC:     CONTROL: DETUNE (cents) | MODULATION: RATE, DEPTH (one, to where PADS 2 sends the LFO), PWM |
 *                     OSCILLATORS: FREQ 1, WIDTH, FREQ 2 (semitones from the key, -24 .. +36: five octaves)
 *            FILTER:  FREQ, RESO, MOD (the filter envelope's amount) | CONTROL: PORTA | FILTER ENV: ATTACK DECAY SUST RELEASE
 *            FX:      as every synth's
 *   PADS 1   CONTROL: UNI, CHRD (chord.c chord_mem: the chord held as it is pressed, one key plays it) | OSCILLATORS: Saw1 or Pls1,
 *            SYNC, FEnv (the filter envelope sweeps oscillator 2, an octave), Saw2 or Pls2 | FILTER: what goes in, Osc1, Osc 2 HALF
 *            or FULL (neither: none), NOIS; 4Pol, TRK
 *   PADS 2   LFO WAVE: SIN, square, S/H | LFO TO: Osc1 Osc2 FILT | PWM TO: Osc1 Osc2
 * A stored sound of before 0.9.5 with both waves of an oscillator, or neither (a triangle), keeps them, both pads lit or none, until one is
 * pressed. This file compiles to nothing until core.h has ENGI_OBX (the integrator's shared edits). */
#ifdef ENGI_OBX
#include "yei_panels_common.h"

/* one hue per synth (Yei 0.1.1): J-OBX's a periwinkle blue (240 degrees), the same tone on every page */
#define YX_COL0 0x8C5Eu          /* #8888f2 */
#define YX_COL1 YX_COL0
#define YX_COLFX YX_COL0
#define YX_COLLFO 0xDEFFu        /* #dfdffb */
#define YX_PA 0x4646FFu          /* the synth's pads (0.6: 0x9696FF on the LEDs was nearly white) */
#define YX_NOISE_DEF 64          /* NOISE on with no level kept */
#define YX_KF1 (YEI_K_OWN + 0u)  /* FREQ 1 */
#define YX_KF2 (YEI_K_OWN + 1u)  /* FREQ 2 */
#define YX_FMIN (-24)
#define YX_FMAX 36

static ypn_keep_t yx_noise;      /* the level NOISE puts back (this load's) */

/* the pads: PADS 1's 15, PADS 2's (the framework's 16 .. 30) */
enum { YX_UNI, YX_CHRD, YX_SAW1, YX_PLS1, YX_SYNC, YX_FENV, YX_SAW2, YX_PLS2, YX_OSC1, YX_HALF, YX_FULL, YX_NOIS, YX_4POL, YX_TRK,
       YX_SIN = 16, YX_SQR, YX_SH, YX_L1, YX_L2, YX_LF, YX_P1, YX_P2 };

static int yx_lit(int p)
{
    const track_t *t = TSEL;
    int32_t sw = t->p[OBX_SW], d = t->p[OBX_LDST], w = t->p[P_LWAVE];
    switch (p) {
    case YX_UNI: return t->p[P_VOICE] == V_UNISON;
    case YX_CHRD: return chord_mem_on(t) && t->p[P_VOICE] == V_POLY;
    case YX_SAW1: case YX_PLS1: return t->p[OBX_WAV1] >> (p - YX_SAW1) & 1;   /* (N_OBX_W: bit 0 the saw, bit 1 the pulse) */
    case YX_SAW2: case YX_PLS2: return t->p[OBX_WAV2] >> (p - YX_SAW2) & 1;
    case YX_SYNC: return t->p[OBX_SYNC] != 0;
    case YX_FENV: return t->p[OBX_PENV] > 0;
    case YX_OSC1: return sw & 1;
    case YX_HALF: return (sw & 6) == 6;
    case YX_FULL: return (sw & 6) == 2;
    case YX_NOIS: return t->p[OBX_NOISE] != 0;
    case YX_4POL: return t->p[OBX_POLE] != 0;
    case YX_TRK: return t->p[OBX_TRK] != 0;
    case YX_SIN: return w != 3 && w != 4;               /* (a TRI or SAW from elsewhere counts as SINE) */
    case YX_SQR: return w == 3;
    case YX_SH: return w == 4;
    case YX_L1: case YX_L2: return d >> (p - YX_L1) & 1;
    case YX_LF: return sw >> 3 & 1;
    case YX_P1: case YX_P2: return d >> (p - YX_P1 + 2) & 1;
    default: return 0;
    }
}

static void yx_press(int p)
{
    track_t *t = TSEL;
    static const char *const SAY[24] = {0, 0, "OSC 1 SAW", "OSC 1 PULSE", "OSC 2 SYNC ", "OSC 2 F-ENV ", "OSC 2 SAW", "OSC 2 PULSE", "OSC 1 ", "OSC 2 HALF",
        "OSC 2 FULL", 0, "4 POLE ", "TRACK ", 0, 0, "LFO SINE", "LFO SQUARE", "LFO S/H", "LFO OSC 1 ", "LFO OSC 2 ", "LFO FILTER ", "PW OSC 1 ",
        "PW OSC 2 "};
    int32_t sw = t->p[OBX_SW];
    int k;
    switch (p) {
    case YX_UNI: ypn_unison(t); return;
    case YX_CHRD:
        if (chord_mem_on(t) && t->p[P_VOICE] != V_POLY) {   /* (on, and a mono sound came in: this one's too) */
            yei_put(t, P_VOICE, V_POLY);
            k = 1;
        } else if ((k = chord_mem_press(t)) > 0 && t->p[P_VOICE] != V_POLY) {
            yei_put(t, P_VOICE, V_POLY);
        }
        if (k < 0)
            ui_message("HOLD A CHORD");
        else
            ui_say("CHORD ", k ? "ON" : "OFF");
        ui.force = 1;
        return;
    case YX_SAW1: case YX_PLS1: case YX_SAW2: case YX_PLS2: {
        /* one of the two, always, as the original (its voice card: one line an oscillator chooses the wave, 4053): the one
         * lit pressed (JJ) says which pad silences the oscillator */
        uint32_t two = p >= YX_SAW2, id = two ? OBX_WAV2 : OBX_WAV1;
        int32_t w = p - (two ? YX_SAW2 : YX_SAW1) + 1;
        if (t->p[id] == w) {
            ui_message(two ? "OFF: HALF / FULL" : "OFF: PAD OSC 1");
            return;
        }
        yei_put(t, id, w);
        break;
    }
    case YX_SYNC: yei_put(t, OBX_SYNC, !t->p[OBX_SYNC]); break;
    case YX_FENV: yei_put(t, OBX_PENV, t->p[OBX_PENV] > 0 ? 0 : 42); break;
    case YX_OSC1: yei_put(t, OBX_SW, sw ^ 1); break;
    case YX_HALF: case YX_FULL:                 /* oscillator 2's level: the one lit pressed: none */
        k = yx_lit(p);
        yei_put(t, OBX_SW, (sw & ~6) | (k ? 0 : p == YX_HALF ? 6 : 2));
        if (k) {
            ui_message("OSC 2 OFF");
            return;
        }
        break;
    case YX_NOIS: ypn_switch(t, OBX_NOISE, &yx_noise, YX_NOISE_DEF, "NOISE "); return;
    case YX_4POL: yei_put(t, OBX_POLE, !t->p[OBX_POLE]); break;
    case YX_TRK: yei_put(t, OBX_TRK, t->p[OBX_TRK] ? 0 : 127); break;
    case YX_SIN: yei_put(t, P_LWAVE, 0); break;
    case YX_SQR: yei_put(t, P_LWAVE, 3); break;
    case YX_SH: yei_put(t, P_LWAVE, 4); break;
    case YX_L1: case YX_L2: yei_put(t, OBX_LDST, t->p[OBX_LDST] ^ 1 << (p - YX_L1)); break;
    case YX_LF: yei_put(t, OBX_SW, sw ^ 8); break;
    case YX_P1: case YX_P2: yei_put(t, OBX_LDST, t->p[OBX_LDST] ^ 4 << (p - YX_P1)); break;
    default: return;
    }
    k = str_len(SAY[p]);
    ui_say(SAY[p], SAY[p][k - 1] != ' ' ? "" : yx_lit(p) ? "ON" : "OFF");
}

/* FREQ 1 and 2: semitones from the key; no unit (JJ) */
static int32_t yx_freq(const track_t *t, uint32_t id) { return id == YX_KF1 ? t->p[OBX_FRQ1] - 60 : t->p[OBX_FRQ2]; }
static int yx_kshow(const track_t *t, uint32_t id, char *v)
{
    int32_t x;
    if (id != YX_KF1 && id != YX_KF2)
        return -1;
    x = yx_freq(t, id);
    if (x > 0)
        *v++ = '+';
    fmt_int(v, x);
    return (int)(clamp(x - YX_FMIN, 0, YX_FMAX - YX_FMIN) * 100 / (YX_FMAX - YX_FMIN));
}
static void yx_kturn(track_t *t, uint32_t id, int32_t s)
{
    /* (a sound saved with RANGE 32' may stand under the knob's travel: it comes back a step at a time, no jump: QA Y94-1) */
    int32_t v = yx_freq(t, id), x = clamp(v + s, v < YX_FMIN ? v : YX_FMIN, v > YX_FMAX ? v : YX_FMAX);
    if (id == YX_KF1)
        yei_put(t, OBX_FRQ1, x + 60);
    else if (id == YX_KF2)
        yei_put(t, OBX_FRQ2, x);
}
static uint32_t yx_kparam(uint32_t id) { return id == YX_KF1 ? OBX_FRQ1 : id == YX_KF2 ? OBX_FRQ2 : P_COUNT; }

static const yei_psec_t YX_KS_0[] = {{"CONTROL", 0, 0}, {"MODULATION", 1, 3}, {"OSCILLATORS", 4, 6}, {0}};
static const yei_psec_t YX_KS_1[] = {{"FILTER", 0, 2}, {"CONTROL", 3, 3}, {"FILTER ENV", 4, 7}, {0}};
static const yei_psec_t YX_KS_FX[] = {{"SOUND", 0, 0}, {"REVERB", 1, 2, 2}, {"ECHO", 3, 6, 1}, {"OUTPUT", 7, 7}, {0}};
static const yei_psec_t YX_PSEC[] = {{"CONTROL", 0, 1}, {"OSCILLATORS", 2, 7}, {"FILTER", 8, 13},
                                     {"LFO WAVE", 16, 18}, {"LFO TO", 19, 21}, {"PWM TO", 22, 23}, {0}};
static const char *const YX_DIAL[YEI_NPG][8] = {
    {"DETUNE", "RATE", "DEPTH", "PWM", "FREQ 1", "WIDTH", "FREQ 2", 0},
    {"FREQ", "RESO", "MOD", "PORTA", "ATTACK", "DECAY", "SUST", "RELEASE"},
    {"VINTAGE", "TIME", "LEVEL", "HEADS", "TIME", "REPEAT", "LEVEL", "LEVEL"}};
static const yei_pad_t YX_PAD2[15] = {
    {"LFO SINE", YX_PA, "Sin"}, {"LFO SQUARE", YX_PA, "SQR"}, {"LFO S/H", YX_PA, "S/H"}, {"LFO OSC 1", YX_PA, "Osc 1"},
    {"LFO OSC 2", YX_PA, "Osc 2"}, {"LFO FILTER", YX_PA, "Filt"}, {"PW OSC 1", YX_PA, "Osc 1"}, {"PW OSC 2", YX_PA, "Osc 2"},
    YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE};
const yei_panel_t YEI_POBX = {
    .engi = ENGI_OBX,
    .logo = "J-OBX",
    .ename = "LOUDNESS ENVELOPE",
    .model = "OBX",
    .band = 0x4A55u,   /* #4a48ac */
    .band2 = 0x1085u,   /* #101028: the band at 22 % */
    .seg = 0x8C5Eu,   /* #8888f2: the preset number, the bars' colour */
    .pg = {
        {"OSC", YX_COL0, {{"DET", "OSC 2 DETUNE", OBX_DET, 0, 0}, {"RTE", "LFO RATE", P_LRATE, 0, YX_COLLFO},
            {"DEP", "FREQUENCY DEPTH", P_LD_PIT, 0, YX_COLLFO}, {"PWM", "PULSE WIDTH DEPTH", P_LD_SHP, 0, YX_COLLFO},
            {"FR1", "OSC 1 FREQUENCY", YX_KF1, 0, 0}, {"PW", "PULSE WIDTH", OBX_PW, 0, 0},
            {"FR2", "OSC 2 FREQUENCY", YX_KF2, 0, 0}, {"", 0, YEI_K_NONE, 0, 0}}},
        {"FILTER", YX_COL1, {{"CUT", "FREQUENCY", OBX_CUT, 0, 0}, {"RES", "RESONANCE", OBX_RES, 0, 0},
            {"MOD", "MODULATION", OBX_FENV, 0, 0}, {"PRT", "PORTAMENTO", P_GLIDE, 0, 0},
            {"F-A", "FILTER ATTACK", OBX_FATK, 0, 0}, {"F-D", "FILTER DECAY", OBX_FDEC, 0, 0},
            {"F-S", "FILTER SUSTAIN", OBX_FSUS, 0, 0}, {"F-R", "FILTER RELEASE", OBX_FREL, 0, 0}}},
        YEI_FX_PAGE_INS(YX_COLFX),
    },
    .pad = {
        {"UNISON", YX_PA, "Uni"}, {"CHORD", YX_PA, "Crd"}, {"SAW 1", YX_PA, "Saw 1"}, {"PULSE 1", YX_PA, "Pls 1"},
        {"SYNC", YX_PA, "Syn"}, {"F-ENV", YX_PA, "F Env"}, {"SAW 2", YX_PA, "Saw 2"}, {"PULSE 2", YX_PA, "Pls 2"},
        {"OSC 1", YX_PA, "Osc 1"}, {"OSC 2 HALF", YX_PA, "Half"}, {"OSC 2 FULL", YX_PA, "Full"}, {"NOISE", YX_PA, "Noi"},
        {"4 POLE", YX_PA, "4 Pol"}, {"TRACK", YX_PA, "Trk"}, YEI_PAD_FREE, YEI_PAD_FREE,
    },
    .pad2 = YX_PAD2,
    .psec = YX_PSEC,
    .pad_press = yx_press,
    .pad_lit = yx_lit,
    .kshow = yx_kshow,
    .kturn = yx_kturn,
    .kparam = yx_kparam,
    .ksec = {YX_KS_0, YX_KS_1, YX_KS_FX},
    .kdial = YX_DIAL,
};
#endif
