/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-OBX's panel, the original's (its service manual's lists of switches and pots; UX's drawing, JJ's yes of
 * 25-Dec): OBX, eng_obx.c, engine 19, on the panel framework (yei_panel.h). OBX_HW 4 (a sound of before is brought to it as
 * it loads: eng_obx.c obx_up).
 *   (0.9.9.2, JJ, 26-Dec: every name as the original's panel has it, and its modulation panel; UX's drawing "pagina CTRL")
 *   K1..K8   CTRL:    MANUAL: BALANCE (of a SPLIT or DOUBLE) | CONTROL: PORTAMENTO, OSC 2 DETUNE (cents) | MOD, the lever's own
 *                     oscillator: RATE, DEPTH (what PULL ON adds with the lever down), PULL FOR SAW, PULL ON
 *            OSC:     LFO RATE | FREQUENCY DEPTH (where PADS 2 sends it) | PULSE WIDTH DEPTH | OSCILLATORS: 1 FREQUENCY, PULSE
 *                     WIDTH, 2 FREQUENCY (semitones from the key, -24 .. +36: five octaves)
 *            FILTER:  FREQUENCY RESONANCE MODULATION | FILTER ENVELOPE: ATTACK DECAY SUSTAIN RELEASE
 *            FX:      as every synth's
 *   PADS 1   MANUAL: CHORD (chord.c chord_mem: the chord held as it is pressed, one key plays it) | CONTROL: UNISON | 1 WAVEFORM:
 *            SAW or PULSE | OSC 2: SYNC, F-ENV (the filter envelope sweeps it, an octave) | 2 WAVEFORM | what goes into the
 *            FILTER: OSC 1, OSC 2 HALF or FULL (neither: none), NOISE; 4 POLE, TRACK | BEND: OSC 2 ONLY, NARROW
 *   PADS 2   LFO: SINE SQUARE S/H | FREQUENCY: OSC 1 OSC 2 FILTER | PULSE WIDTH: OSC 1 OSC 2 | KEYBOARD: SPLIT DOUBLE, four
 *            voices a sound, LOWER UPPER, the one shown (yei_panels_j8pair.c) | LEVERS: LOWER UPPER | MOD: OSC 1 OSC 2
 * A stored sound of before 0.9.5 with both waves of an oscillator, or neither (a triangle), keeps them, both pads lit or none, until one is
 * pressed. This file compiles to nothing until core.h has ENGI_OBX (the integrator's shared edits). */
#ifdef ENGI_OBX
#include "yei_panels_common.h"

/* one hue per synth (Yei 0.1.1): J-OBX's a periwinkle blue (240 degrees), the same tone on every page */
#define YX_COL0 0x8C5Eu          /* #8888f2 */
#define YX_COL1 YX_COL0
#define YX_COLFX YX_COL0
#define YX_NOISE_DEF 64          /* NOISE on with no level kept */
#define YX_KF1 (YEI_K_OWN + 0u)  /* FREQ 1 */
#define YX_KF2 (YEI_K_OWN + 1u)  /* FREQ 2 */
enum { YX_KBAL = YEI_K_OWN + 2, YX_KMR, YX_KMD, YX_KSAW, YX_KON };
/* the instrument's own, not a sound's: with a SPLIT or DOUBLE, UPPER's */
#define YX_TU (pair_mode() ? &trk[0] : TSEL)
static uint32_t pair_mode(void);                        /* yei_panels_j8pair.c */
static void pair_press(uint32_t m);
static void pair_show(uint32_t k);
static void pair_put(uint32_t id, int32_t v);
static void yx_put(uint32_t id, int32_t v)
{
    if (pair_mode())
        pair_put(id, v);
    else
        yei_put(TSEL, id, v);
}
#define YX_FMIN (-24)
#define YX_FMAX 36

static ypn_keep_t yx_noise;      /* the level NOISE puts back (this load's) */

/* the pads: PADS 1's 16, PADS 2's (the framework's 16 .. 31) */
enum { YX_CHRD, YX_UNI, YX_SAW1, YX_PLS1, YX_SYNC, YX_FENV, YX_SAW2, YX_PLS2, YX_OSC1, YX_HALF, YX_FULL, YX_NOIS, YX_4POL, YX_TRK, YX_ONLY, YX_NRW,
       YX_SIN, YX_SQR, YX_SH, YX_L1, YX_L2, YX_LF, YX_P1, YX_P2, YX_SPL, YX_DBL, YX_LOW, YX_UPP, YX_LVL, YX_LVU, YX_M1, YX_M2 };

static int yx_lit(int p)
{
    const track_t *t = TSEL;
    int32_t sw = t->p[OBX_SW], d = t->p[OBX_LDST], w = t->p[P_LWAVE];
    if (!(YEI_PAIR & 2) && p >= 24 && p <= 29)     /* (SPLIT .. LEVERS UPPER, left out: free pads) */
        return 0;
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
    case YX_ONLY: case YX_NRW: return YX_TU->p[OBX_MSW] >> (p - YX_ONLY + 4) & 1;
    case YX_SPL: return pair_mode() == 2u;
    case YX_DBL: return pair_mode() == 1u;
    case YX_LOW: case YX_UPP: return pair_mode() && (TSEL == &trk[0]) == (p == YX_UPP);
    case YX_LVL: case YX_LVU: return pair_mode() != 2u || (trk[0].p[OBX_LEVS] >> (p - YX_LVL) & 1);
    case YX_M1: case YX_M2: return YX_TU->p[OBX_MSW] >> (p - YX_M1 + 2) & 1;
    default: return 0;
    }
}

static void yx_press(int p)
{
    track_t *t = TSEL;
    static const char *const SAY[32] = {0, 0, "OSC 1 SAW", "OSC 1 PULSE", "OSC 2 SYNC ", "OSC 2 F-ENV ", "OSC 2 SAW", "OSC 2 PULSE", "OSC 1 ", "OSC 2 HALF",
        "OSC 2 FULL", 0, "4 POLE ", "TRACK ", "OSC 2 ONLY ", "BEND NARROW ", "LFO SINE", "LFO SQUARE", "LFO S/H", "FREQ OSC 1 ", "FREQ OSC 2 ",
        "FREQ FILTER ", "PW OSC 1 ", "PW OSC 2 ", 0, 0, 0, 0, "LEVERS LOWER ", "LEVERS UPPER ", "MOD OSC 1 ", "MOD OSC 2 "};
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
    case YX_ONLY: case YX_NRW: yx_put(OBX_MSW, YX_TU->p[OBX_MSW] ^ 16 << (p - YX_ONLY)); break;
    case YX_SPL: case YX_DBL:                   /* (the one lit: one sound again) */
        k = yx_lit(p);
        pair_press(k ? 0u : p == YX_SPL ? 2u : 1u);
        ui_say(p == YX_SPL ? "SPLIT " : "DOUBLE ", pair_mode() ? "ON" : "OFF");
        return;
    case YX_LOW: case YX_UPP:
        if (pair_mode())
            pair_show(p == YX_LOW);
        else                                    /* (one sound: nothing to choose) */
            ui_message("SPLIT/DOUBLE OFF");
        return;
    case YX_LVL: case YX_LVU:
        if (pair_mode() != 2u) {                /* (the original's circuit: both, but in a SPLIT) */
            ui_message("SPLIT OFF");
            return;
        }
        pair_put(OBX_LEVS, (trk[0].p[OBX_LEVS] & 3) ^ 1 << (p - YX_LVL));
        break;
    case YX_M1: case YX_M2: yx_put(OBX_MSW, YX_TU->p[OBX_MSW] ^ 4 << (p - YX_M1)); break;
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
    switch (id) {
    case YX_KBAL:                                       /* 0 in the middle, 10 a sound alone: which (one sound: nothing to balance) */
        if (!pair_mode()) {
            str_cpy(v, "-", 24);
            return 0;
        }
        return ypn_ends(v, clamp(trk[0].p[J8_BAL], 0, 127), "L ", "U ", "0.0");
    case YX_KMR: case YX_KMD:
        x = clamp(YX_TU->p[id == YX_KMR ? OBX_MRATE : OBX_MDEP], 0, 127);
        jr_fmt10(v, x, 0, 127);
        return x * 100 / 127;
    case YX_KSAW: case YX_KON:
        x = YX_TU->p[OBX_MSW] >> (id - YX_KSAW) & 1;
        str_cpy(v, x ? "ON" : "OFF", 24);
        return x * 100;
    case YX_KF1: case YX_KF2: break;
    default: return -1;
    }
    x = yx_freq(t, id);
    if (x > 0)
        *v++ = '+';
    fmt_int(v, x);
    return (int)(clamp(x - YX_FMIN, 0, YX_FMAX - YX_FMIN) * 100 / (YX_FMAX - YX_FMIN));
}
static void yx_kturn(track_t *t, uint32_t id, int32_t s)
{
    /* (FREQUENCY: a sound saved with RANGE 32' may stand under the knob's travel: it comes back a step at a time, no jump: QA Y94-1) */
    int32_t v, x;
    switch (id) {
    case YX_KBAL:
        if (pair_mode())
            pair_put(J8_BAL, clamp(trk[0].p[J8_BAL] + s, 0, 127));
        else
            ui_message("SPLIT/DOUBLE OFF");
        return;
    case YX_KMR: case YX_KMD:
        id = id == YX_KMR ? OBX_MRATE : OBX_MDEP;
        yx_put(id, clamp(YX_TU->p[id] + s, 0, 127));
        return;
    case YX_KSAW: case YX_KON:
        x = 1 << (id - YX_KSAW);
        yx_put(OBX_MSW, s > 0 ? YX_TU->p[OBX_MSW] | x : YX_TU->p[OBX_MSW] & ~x);
        return;
    default: break;
    }
    v = yx_freq(t, id), x = clamp(v + s, v < YX_FMIN ? v : YX_FMIN, v > YX_FMAX ? v : YX_FMAX);
    if (id == YX_KF1)
        yei_put(t, OBX_FRQ1, x + 60);
    else if (id == YX_KF2)
        yei_put(t, OBX_FRQ2, x);
}
static uint32_t yx_kparam(uint32_t id) { return id == YX_KF1 ? OBX_FRQ1 : id == YX_KF2 ? OBX_FRQ2 : id == YX_KMR ? OBX_MRATE : id == YX_KMD ? OBX_MDEP : P_COUNT; }

/* the pads' line and the pages' names with two sounds: as J-8's (yei_panels_j8.c), the one the knobs edit white */
static int yx_phead(char *a, char *b)
{
    char n[17];
    if (!pair_mode())
        return -1;
    jr_name_of(jr_cur(&trk[1]), n);
    str_cpy(a, "L ", 24), str_cpy(a + 2, n, 14);
    jr_name_of(jr_cur(&trk[0]), n);
    str_cpy(b, "U ", 24), str_cpy(b + 2, n, 14);
    return TSEL == &trk[0];
}
static const char *yx_pgname(uint32_t pg)
{
    static const char *const N[2][YEI_NPG] = {{"CTRL U", "OSC U", "FILTER U", 0}, {"CTRL L", "OSC L", "FILTER L", 0}};
    return pair_mode() ? N[TSEL != &trk[0]][pg % YEI_NPG] : 0;
}

/* the sections: a name over its knobs or pads, and which of the synth's colours they are (jr106.c JR_GC); one of no name only that */
static const yei_psec_t YX_KS_0[] = {
#if YEI_PAIR & 2
    {"MANUAL", 0, 0, 1},
#endif
    {"CONTROL", 1, 2}, {"MOD", 4, 7, 2}, {0}};
static const yei_psec_t YX_KS_1[] = {{"LFO", 0, 0}, {"FREQUENCY", 1, 1, 2}, {"PULSE WIDTH", 2, 2}, {"1", 4, 4, 1},
    {"OSCILLATORS", 4, 6, 1}, {"2", 6, 6, 1}, {0}};
static const yei_psec_t YX_KS_2[] = {{"FILTER", 0, 2, 2}, {"FILTER ENVELOPE", 4, 7, 1}, {0}};
static const yei_psec_t YX_KS_FX[] = {{"SOUND", 0, 0}, {"REVERB", 1, 2, 2}, {"ECHO", 3, 6, 1}, {"OUTPUT", 7, 7}, {0}};
static const yei_psec_t YX_PSEC[] = {{"MANUAL", 0, 0, 1}, {"CONTROL", 1, 1}, {"OSCILLATORS", 2, 7, 1},
    {"FILTER", 8, 13, 2}, {"BEND", 14, 15}, {"LFO", 16, 18}, {"FREQUENCY", 19, 21, 2}, {"PULSE WIDTH", 22, 23},
    {"MOD", 30, 31, 2},
#if YEI_PAIR & 2
    {"KEYBOARD", 24, 27, 1}, {"LEVERS", 28, 29},
#endif
    {0}};
static const char *const YX_DIAL[YEI_NPG][8] = {
    {YEI_PAIR & 2 ? "BALANCE" : 0, "PORTAMENTO", "OSC 2 DETUNE", 0, "RATE", "DEPTH", "PULL FOR SAW", "PULL ON"},
    {"RATE", "DEPTH", "DEPTH", 0, "FREQUENCY", "PULSE WIDTH", "FREQUENCY", 0},
    {"FREQUENCY", "RESONANCE", "MODULATION", 0, "ATTACK", "DECAY", "SUSTAIN", "RELEASE"},
    {"VINTAGE", "TIME", "LEVEL", "HEADS", "TIME", "REPEAT", "LEVEL", "LEVEL"}};
static const yei_pad_t YX_PAD2[16] = {
    {"LFO SINE", "SINE"}, {"LFO SQUARE", "SQUARE"}, {"LFO S/H", "S/H"}, {"LFO OSC 1", "OSC 1"},
    {"LFO OSC 2", "OSC 2"}, {"LFO FILTER", "FILTER"}, {"PW OSC 1", "OSC 1"}, {"PW OSC 2", "OSC 2"},
#if YEI_PAIR & 2
    {"SPLIT", "SPLIT"}, {"DOUBLE", "DOUBLE"}, {"LOWER", "LOWER"}, {"UPPER", "UPPER"}, {"LEVERS LOWER", "LOWER"}, {"LEVERS UPPER", "UPPER"},
#else
    YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE,
#endif
    {"MOD OSC 1", "OSC 1"}, {"MOD OSC 2", "OSC 2"}};
#define YX_NONE {"", 0, YEI_K_NONE, 0, 0}
const yei_panel_t YEI_POBX = {
    .engi = ENGI_OBX,
    .logo = "J-OBX",
    .ename = "LOUDNESS ENVELOPE",
    .model = "OBX",
    .band = 0x4A55u,   /* #4a48ac */
    .band2 = 0x1085u,   /* #101028: the band at 22 % */
    .seg = 0x8C5Eu,   /* #8888f2: the preset number, the bars' colour */
    .pg = {
        {"CTRL", YX_COL0, {
#if YEI_PAIR & 2
            {"BAL", "BALANCE", YX_KBAL, 0, 0},
#else
            YX_NONE,
#endif
            {"PRT", "PORTAMENTO", P_GLIDE, 0, 0}, {"DET", "OSC 2 DETUNE", OBX_DET, 0, 0}, YX_NONE,
            {"MRT", "MOD RATE", YX_KMR, 0, 0}, {"MDP", "MOD DEPTH", YX_KMD, 0, 0}, {"SAW", "MOD PULL FOR SAW", YX_KSAW, 0, 0},
            {"ON", "MOD PULL ON", YX_KON, 0, 0}}},
        {"OSC", YX_COL0, {{"RTE", "LFO RATE", P_LRATE, 0, 0}, {"DEP", "FREQUENCY DEPTH", P_LD_PIT, 0, 0},
            {"PWM", "PULSE WIDTH DEPTH", P_LD_SHP, 0, 0}, YX_NONE, {"FR1", "OSC 1 FREQUENCY", YX_KF1, 0, 0}, {"PW", "PULSE WIDTH", OBX_PW, 0, 0},
            {"FR2", "OSC 2 FREQUENCY", YX_KF2, 0, 0}, YX_NONE}},
        {"FILTER", YX_COL1, {{"CUT", "FREQUENCY", OBX_CUT, 0, 0}, {"RES", "RESONANCE", OBX_RES, 0, 0},
            {"MOD", "MODULATION", OBX_FENV, 0, 0}, YX_NONE,
            {"F-A", "FILTER ATTACK", OBX_FATK, 0, 0}, {"F-D", "FILTER DECAY", OBX_FDEC, 0, 0},
            {"F-S", "FILTER SUSTAIN", OBX_FSUS, 0, 0}, {"F-R", "FILTER RELEASE", OBX_FREL, 0, 0}}},
        YEI_FX_PAGE_INS(YX_COLFX),
    },
    .pad = {
        {"CHORD", "CHORD"}, {"UNISON", "UNISON"}, {"SAW 1", "OSC 1|SAW"}, {"PULSE 1", "OSC 1|PULSE"},
        {"SYNC", "OSC 2|SYNC"}, {"F-ENV", "OSC 2|F-ENV"}, {"SAW 2", "OSC 2|SAW"}, {"PULSE 2", "OSC 2|PULSE"},
        {"OSC 1", "OSC 1"}, {"OSC 2 HALF", "OSC 2|HALF"}, {"OSC 2 FULL", "OSC 2|FULL"}, {"NOISE", "NOISE"},
        {"4 POLE", "4|POLE"}, {"TRACK", "TRACK"}, {"BEND 2 ONLY", "OSC 2|ONLY"}, {"BEND NARROW", "NARROW"},
    },
    .pad2 = YX_PAD2,
    .npad2 = 16,
    .psec = YX_PSEC,
    .pad_press = yx_press,
    .pad_lit = yx_lit,
    .kshow = yx_kshow,
    .kturn = yx_kturn,
    .kparam = yx_kparam,
    .ksec = {YX_KS_0, YX_KS_1, YX_KS_2, YX_KS_FX},
    .kdial = YX_DIAL,
    .page0 = 1,
    .phead = yx_phead,
    .pgname = yx_pgname,
};
#endif
