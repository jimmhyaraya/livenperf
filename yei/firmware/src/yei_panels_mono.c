/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-MINI's panel (the classic three-oscillator mono synth; LADDER, eng_ladder.c, engine 14), as the approved
 * design has it (edicion-especial/fuente/build.py SYN: J-MINI), on the panel framework (yei_panel.h).
 *   K1..K8   OSC:    OSC 2 WAVE (its wave alone, the interval kept: YEI_K_W2; Yei 0.3: OSC 1's wave is pads 4..7's),
 *                    LFO RATE, PULSE WIDTH, DETUNE, OSC 2 LEVEL, OSC 3 LEVEL, GLIDE, DRIVE
 *            FILTER: CUTOFF, EMPHASIS, CONTOUR (the filter envelope, signed), LFO > FILTER, F-ATTACK, F-DECAY,
 *                    F-SUSTAIN (0.6.4: the filter's own contour, eng_ladder.c MINI_FATK ..; the faders are the volume's.
 *                    They took the places of LFO DELAY, TUNE, MENU's, and INSERT, now the FX page's K1), LFO > PITCH
 *            FX:     J-106's, INSERT in K1
 *   Changed from the design, to what the engine has: K3 (the design's INTERVAL) is PULSE WIDTH (P_ED_FX,
 *   eng_ladder.c ladder_shape: the PULSE wave's width: 0.0 the square; 0.6.4: 6.0 28.6 %, 10.0 14.3 %).
 *   PADS     DRIVE (0.6: the mixer's, OSC K8, on / off, the amount kept) RANGE VIBRATO (0.6: LFO > PITCH on / off, the depth kept) | SAW TRI SQR PULSE (OSC 1's wave) | GLIDE (on / off, the time kept) |
 *            OSC 2 INT (its interval: UNISON -> +7 -> +12 -> -12; three pads before 0.6.4) | OSC 3 INT (-12 -> UNISON -> +7
 *            -> +12) | OSC 3 WAVE (SAW TRI SQR PULSE; its level, K6, also turns it off) | VOICE (0.6.2, JJ; LEGATO before:
 *            POLY -> MONO, each note retriggered -> LEGATO) |
 *            LFO TRIG | TRACK (the filter follows the keyboard: none, 1/3, 2/3, full) | LFO WAVE (SINE SAW SQUARE S&H) |
 *            (TAP: the framework's)
 *   SEQ      GLIDE, a switch (on with the time GLIDE keeps, or the preset's when longer) */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define YM_COL0 0x6DF1u   /* #6cbe8c */
#define YM_COL1 0x8E75u   /* #8fcea8 */
#define YM_COLFX 0x4D4Eu   /* #4cab71 */
#define YM_COLLFO 0xBF19u   /* #bae0c9 */
#define YM_PA 0x00FF64u          /* the synth's pads */

static ypn_keep_t ym_vib;                        /* the depth VIBRATO (pad 3) puts back (this load's, YEI-P-13) */
#define YM_VIB_DEF 3                             /* .. with none kept */
static ypn_keep_t ym_drv;                        /* .. the amount DRIVE (pad 1) does */
#define YM_DRV_DEF 64

/* OSC 2's interval on its pad (eng_ladder.c LADDER_IV: unison +7 +12 -12; a preset's +19 +24 count as +12) */
static uint32_t ym_iv2(const track_t *t)
{
    uint32_t iv = (uint32_t)t->p[P_E1] >> 2;
    return iv > 3u ? 2u : iv;
}
/* OSC 3 (MINI_O3 - 1: its wave + 4 x its interval, MINI_IV3); as before 0.6.4 (0): OSC 2's wave, -12 */
static uint32_t ym_o3(const track_t *t)
{
    return t->p[MINI_O3] > 0 ? (uint32_t)(t->p[MINI_O3] - 1) & 15u : (uint32_t)t->p[P_E1] & 3u;
}
/* TRACK's position: none 1/3 2/3 full (as before 0.6.4, 21 %: next to 1/3) */
static uint32_t ym_trk(const track_t *t) { return t->p[MINI_TRK] > 0 ? (uint32_t)clamp(t->p[MINI_TRK] - 1, 0, 3) : 1u; }

static void ymono_press(int p)
{
    track_t *t = TSEL;
    static const char *const W[4] = {"SAW", "TRI", "SQR", "PULSE"};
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
    } else if (p == 8) {
        static const char *const N[4] = {"UNISON", "+7", "+12", "-12"};
        uint32_t k = (ym_iv2(t) + 1u) % 4u;
        yei_put(t, P_E1, (int32_t)(((uint32_t)t->p[P_E1] & 3u) + k * 4u));
        ui_say("OSC 2 ", N[k]);
    } else if (p == 9) {
        static const char *const N[4] = {"-12", "UNISON", "+7", "+12"};
        uint32_t o = ym_o3(t), k = ((o >> 2) + 1u) % 4u;
        yei_put(t, MINI_O3, (int32_t)(1u + (o & 3u) + k * 4u));
        ui_say("OSC 3 ", N[k]);
    } else if (p == 10) {
        uint32_t o = ym_o3(t), w = (o + 1u) % 4u;
        yei_put(t, MINI_O3, (int32_t)(1u + (o & 12u) + w));
        ui_say("OSC 3 ", W[w]);
    } else if (p == 11) {                       /* VOICE: POLY, MONO (each note again), LEGATO */
        static const char *const VN[3] = {"POLY", "MONO", "LEGATO"};
        int32_t v = t->p[P_VOICE] >= V_LEGATO ? V_POLY : t->p[P_VOICE] + 1;
        yei_put(t, P_VOICE, v);
        ui_say("VOICE ", VN[v]);
    } else if (p == 13) {
        static const char *const N[4] = {"OFF", "1/3", "2/3", "FULL"};
        uint32_t k = (ym_trk(t) + 1u) % 4u;
        yei_put(t, MINI_TRK, (int32_t)k + 1);
        ui_say("TRACK ", N[k]);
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
    if (p == 8)
        return ypn_step(ym_iv2(t), 4);
    if (p == 9)
        return ypn_step(ym_o3(t) >> 2, 4);
    if (p == 10)
        return ypn_step(ym_o3(t) & 3u, 4);
    if (p == 11)
        return ypn_step((uint32_t)clamp(t->p[P_VOICE], V_POLY, V_LEGATO), 3);
    if (p == 13)
        return ypn_off_step(ym_trk(t), 4);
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

/* (0.7, JJ) the pads of several options: the one chosen as the label (yei_panel.h opt) */
static const yei_opt_t ym_opt[] = {{"RANGE", {"RNG 32'", "RNG 16'", "RNG 8'", "RNG 4'"}}, {"VOICE", {"POLY", "MON", "LEG"}}, {"LFO WAVE", {"LFO SIN", "LFO SAW", "LFO SQR", "LFO S&H"}}, {"LFO TRIG", {"TRIG NOTE", "TRIG FREE"}}, {"OSC 2 INT", {"2 UNI", "2 +7", "2 +12", "2 -12"}}, {"OSC 3 INT", {"3 -12", "3 UNI", "3 +7", "3 +12"}}, {"OSC3 WAVE", {"3 SAW", "3 TRI", "3 SQR", "3 PLS"}}, {"TRACK", {"TRK 1/3", "TRK 2/3", "TRK FULL"}}, {0}};
/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t YM_KS_0[] = {{"CONTROL", 0, 0}, {"MODULATION", 1, 3}, {"OSCILLATORS", 4, 5}, {"MIXER", 6, 7}, {0}};
static const yei_psec_t YM_KS_1[] = {{"MIXER", 0, 0}, {"FILTER", 1, 3}, {"FILTER CONTOUR", 4, 6}, {"EXTRA", 7, 7}, {0}};
static const yei_psec_t YM_KS_FX[] = {{"INSERT", 0, 0}, {"REVERB", 1, 2}, {"DELAY", 3, 5}, {"PRESET", 6, 7}, {0}};
static const char *const YM_DIAL[YEI_NPG][8] = {
    {"GLIDE", "RATE", "PITCH", "FILTER", "WAVE 2", "DETUNE", "OSC 2", "OSC 3"},
    {"DRIVE", "CUTOFF", "EMPH", "AMT", "ATTACK", "DECAY", "SUST", "WIDTH"},
    {"TYPE", "TYPE", "LEVEL", "TYPE", "TIME", "LEVEL", "DRIVE", "LEVEL"}};
const yei_panel_t YEI_PMONO = {
    .tint = {{0x00FFA4, 0x5AFF35}, {0x00FFA4, 0x00FF64, 0x5AFF35}, {0x00FFA4, 0x00FF78, 0x1DFF55, 0x5AFF35}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .opt = ym_opt,
    .engi = ENGI_LADDER,
    .logo = "J-MINI",
    .model = "MINI",
    .band = 0x3C6Cu,   /* #3e8f62 */
    .band2 = 0x08E2u,   /* #0e1f16: the band at 22 % */
    .seg = 0x6DF1u,   /* #6cbe8c: the preset number, the bars' colour */
    .pg = {
        {"OSC", YM_COL0, {{"GLI", "GLIDE", P_GLIDE, 0, 0}, {"RTE", "LFO RATE", P_LRATE, 0, YM_COLLFO},
            {"VIB", "LFO > PITCH", P_LD_PIT, 0, YM_COLLFO}, {"MOD", "LFO > FILTER", P_LD_FLT, 0, 0},
            {"W2", "OSC 2 WAVE", YEI_K_W2, 1, 0}, {"DTN", "DETUNE", P_E2, 0, 0},
            {"O2", "OSC 2 LEVEL", P_E3, 0, 0}, {"O3", "OSC 3 LEVEL", P_E4, 0, 0}}},
        {"FILTER", YM_COL1, {{"DRV", "MIXER DRIVE", P_E7, 0, 0}, {"CUT", "CUTOFF", P_E5, 0, 0},
            {"EMP", "EMPHASIS", P_E6, 0, 0}, {"ENV", "CONTOUR", P_ED_FLT, 2, 0},
            {"F-A", "F-ATTACK", MINI_FATK, 0, 0}, {"F-D", "F-DECAY", MINI_FDEC, 0, 0},
            {"F-S", "F-SUSTAIN", MINI_FSUS, 0, 0}, {"PW", "PULSE WIDTH", P_ED_FX, 0, 0}}},
        YEI_FX_PAGE_INS(YM_COLFX),
    },
    .pad = {
        {"DRIVE", YM_PA, "DRV"}, {"RANGE", YM_PA, "RNG"}, {"VIBRATO", YM_PA, "VIB"}, {"SAW", YM_PA}, {"TRI", YM_PA},
        {"SQR", YM_PA}, {"PULSE", YM_PA, "PULS"}, {"GLIDE", YM_PA, "GLID"}, {"OSC 2 INT", YM_PA, "2 INT"},
        {"OSC 3 INT", YM_PA, "3 INT"}, {"OSC3 WAVE", YM_PA, "3 WAV"}, {"VOICE", YM_PA, "VOIC"},
        {"LFO TRIG", YM_PA}, {"TRACK", YM_PA, "TRK"}, {"LFO WAVE", YM_PA}, YEI_PAD_FREE,
    },
    .pad_press = ymono_press,
    .pad_lit = ymono_lit,
    .seq_btn = ymono_seq,
    .seq_name = {"GLIDE"},
    .ksec = {YM_KS_0, YM_KS_1, YM_KS_FX},
    .kdial = YM_DIAL,
};
