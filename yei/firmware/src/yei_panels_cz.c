/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.4 (JJ, Jim 2026-12-19): J-CZ1's panel (a phase-distortion synth in the spirit of the mid-80s digital
 * ones; PHASE, engine 2), on the panel framework (yei_panel.h). 0.6: the engine is je_cz1.c (the instrument's own
 * arithmetic) and the panel follows it: line 2 and the DCW envelope have their knobs; SUB, FOLD (not the instrument's;
 * a stored sound keeps them), LFO > DCW, TREMOLO, TUNE and SPREAD gave
 * theirs up, INSERT is FX's first (as J-C80's).
 *   K1..K8   DCO:  WAVE 2 (alternates with WAVE 1 every other cycle; "-": none), DCW (the bend: dull .. bright), DCW ENV
 *                  (how far the DCW envelope opens DCW), DETUNE (line 2, in cents), LINE 2 WAVE (SAME: line 1's),
 *                  LINE 2 PITCH (semitones above line 1), LINE 2 LEVEL, GLIDE (0.6.3; CHORUS before: FX fader 4's)
 *            ENV:  DCW ATTACK, DECAY, SUSTAIN, RELEASE (the DCW envelope's own; the four faders are the amp's), DCW KEY
 *                  FOLLOW (0..9: duller up the keyboard), VIB DEPTH (LFO > PITCH), LFO RATE, LFO DELAY
 *            FX:   INSERT, then J-106's (0.6: LEVEL, the preset's, last)
 *   PADS     CHORUS (0.6: the send, FX fader 4, on / off, its amount kept) RANGE VIBRATO (0.6: ENV K6's VIB DEPTH on / off, the depth kept) | WAVE 1: SAW SQR PULSE DSINE SAW-PULSE RES-SAW RES-TRI RES-TRAP |
 *            RING/NOISE (line 2 mixed -> ring-modulated by line 1 -> its pitch noise-modulated) | UNISON | GLIDE |
 *            DCW ENV (full: the DCW envelope is its own, the ENV page's knobs; the least: it is the amp's, the faders'; the
 *            first time on, its knobs start from the faders' values) | (TAP: the framework's)
 *   SEQ      DCW OPEN, a switch: the bend to its brightest */
#include "yei_panels_common.h"

/* one hue per synth (P2 LIVEnPERF, as the others): cyan, each page a shade of it */
#define YZ_COL0 0x6DF7u   /* #6cbebe */
#define YZ_COL1 0x8E79u   /* #8fcece */
#define YZ_COLFX 0x4D55u   /* #4cabab */
#define YZ_COLLFO 0xBF1Cu   /* #bae0e0 */
#define YZ_PA 0x00D2D2u          /* the synth's pads */

static ypn_keep_t ycz_vib;               /* the depth VIBRATO (pad 3) puts back (this load's, YEI-P-13) */
#define YZ_VIB_DEF 3                     /* .. with none kept */

static void ycz_press(int p)
{
    track_t *t = TSEL;
    static const char *const W[8] = {"SAW", "SQUARE", "PULSE", "DOUBLE SINE", "SAW-PULSE", "RES SAW", "RES TRI",
                                      "RES TRAP"};
    if (ypn_common_pad(t, p, -1))
        return;
    if (p == 0) {
        ypn_chorus(t);
    } else if (p == 2) {
        ypn_switch(t, P_LD_PIT, &ycz_vib, YZ_VIB_DEF, "VIBRATO ");
    } else if (p >= 3 && p <= 10) {             /* WAVE 1 */
        yei_put(t, P_E0, p - 3);
        ui_say("WAVE 1 ", W[p - 3]);
    } else if (p == 11) {                       /* line 2: mixed -> RING (x line 1) -> NOISE (its pitch) -> mixed */
        int32_t m = (clamp(t->p[P_E5], 0, 2) + 1) % 3;
        yei_put(t, P_E5, m);
        ui_say("LINE 2 ", m == 1 ? "RING" : m == 2 ? "NOISE" : "MIX");
    } else if (p == 12) {
        ypn_unison(t);
    } else if (p == 13) {
        ypn_glide(t);
    } else if (p == 14) {                       /* the DCW envelope: its own A D S R, or the amp's (the faders) */
        int own = t->p[CZ_DLINK] >= 64;         /* (what it turns to) */
        if (own && !t->p[CZ_DA] && !t->p[CZ_DD] && t->p[CZ_DS] == 127 && !t->p[CZ_DR]) {
            yei_put(t, CZ_DA, t->p[P_ATK]);     /* never set: from where the faders have it, the sound as it is */
            yei_put(t, CZ_DD, t->p[P_DEC]);
            yei_put(t, CZ_DS, t->p[P_SUS]);
            yei_put(t, CZ_DR, t->p[P_REL]);
        }
        yei_put(t, CZ_DLINK, own ? 0 : 127);
        ui_say("DCW ENV ", own ? "OWN" : "AMP");
    }
}

static int ycz_lit(int p)
{
    const track_t *t = TSEL;
    int c = ypn_common_lit(t, p, -1);
    if (c >= 0)
        return c;
    if (p == 0)
        return t->p[P_CHOR] != 0;
    if (p == 2)
        return t->p[P_LD_PIT] != 0;
    if (p >= 3 && p <= 10)
        return (t->p[P_E0] & 7) == p - 3;
    if (p == 11)
        return ypn_off_step((uint32_t)clamp(t->p[P_E5], 0, 2), 3);   /* neither, RING, NOISE */
    if (p == 12)
        return t->p[P_VOICE] == V_UNISON;
    if (p == 13)
        return t->p[P_GLIDE] != 0;
    if (p == 14)
        return ypn_step(t->p[CZ_DLINK] < 64, 2);                 /* AMP, OWN: two options, none an off */
    return 0;
}

static ypn_hold_t ycz_seq_h;
static void ycz_seq(int which, int held)
{
    (void)which;
    ypn_momentary(&ycz_seq_h, TSEL, P_E2, 127, held, "DCW OPEN ");
}

/* (0.7, JJ) the pads of several options: the one chosen as the label (yei_panel.h opt) */
static const yei_opt_t ycz_opt[] = {{"RANGE", {"RNG 32'", "RNG 16'", "RNG 8'", "RNG 4'"}}, {"RING/NOISE", {"L2 RING", "L2 NOIS"}}, {"DCW ENV", {"DCW AMP", "DCW OWN"}}, {0}};
/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t YCZ_KS_0[] = {{"PORTA", 0, 0}, {"VIBRATO", 1, 3}, {"LINE 1", 4, 4}, {"DCW", 5, 7}, {0}};
static const yei_psec_t YCZ_KS_1[] = {{"DCW ENVELOPE", 0, 3}, {"LINE 2", 4, 7}, {0}};
static const yei_psec_t YCZ_KS_FX[] = {{"TEMPO", 0, 0}, {"SOUND", 1, 1}, {"REVERB", 2, 3}, {"DELAY", 4, 6}, {"OUTPUT", 7, 7}, {0}};
static const char *const YCZ_DIAL[YEI_NPG][8] = {
    {"TIME", "RATE", "DELAY", "DEPTH", "WAVE 2", "DEPTH", "ENV", "KEY"},
    {"ATTACK", "DECAY", "SUST", "RELEASE", "DETUNE", "WAVE", "PITCH", "LEVEL"},
    {"BPM", "VINTAGE", "TIME", "LEVEL", "TYPE", "TIME", "LEVEL", "LEVEL"}};
const yei_panel_t YEI_PCZ = {
    .tint = {{0x009FE2, 0x00DC92}, {0x009FE2, 0x00D2D2, 0x00DC92}, {0x009FE2, 0x00C0D7, 0x00D5BC, 0x00DC92}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .opt = ycz_opt,
    .engi = ENGI_PHASE,
    .logo = "J-CZ1",
    .model = "CZ1",
    .band = 0x3C71u,   /* #3e8f8f */
    .band2 = 0x08E3u,   /* #0e1f1f: the band at 22 % */
    .seg = 0x6DF7u,   /* #6cbebe: the preset number, the bars' colour */
    .pg = {
        {"DCO", YZ_COL0, {{"GLI", "GLIDE", P_GLIDE, 0, 0}, {"RTE", "LFO RATE", P_LRATE, 0, YZ_COLLFO},
            {"DLY", "LFO DELAY", P_LFADE, 0, YZ_COLLFO}, {"VIB", "VIB DEPTH", P_LD_PIT, 0, 0},
            {"W2", "WAVE 2", P_E1, 1, 0}, {"DCW", "DCW", P_E2, 0, 0},
            {"ENV", "DCW ENV", P_E3, 0, 0}, {"KF", "DCW KEY FLW", CZ_KFW, 1, 0}}},
        {"DCW", YZ_COL1, {{"DA", "DCW ATTACK", CZ_DA, 0, 0}, {"DD", "DCW DECAY", CZ_DD, 0, 0},
            {"DS", "DCW SUSTAIN", CZ_DS, 0, 0}, {"DR", "DCW RELEASE", CZ_DR, 0, 0},
            {"DTN", "DETUNE", P_E4, 1, 0}, {"L2W", "LINE 2 WAVE", CZ_L2W, 1, 0},
            {"L2P", "LINE 2 PITCH", CZ_L2P, 1, 0}, {"L2L", "LINE 2 LEVEL", CZ_L2L, 0, 0}}},
        YEI_FX_PAGE_INS(YZ_COLFX),
    },
    .pad = {
        {"CHORUS", YZ_PA, "CHO"}, {"RANGE", YZ_PA, "RNG"}, {"VIBRATO", YZ_PA, "VIB"}, {"SAW", YZ_PA},
        {"SQUARE", YZ_PA, "SQR"}, {"PULSE", YZ_PA, "PLS"}, {"DSINE", YZ_PA, "DSIN"}, {"SAW-PULSE", YZ_PA, "SPLS"},
        {"RES SAW", YZ_PA, "RES SAW"}, {"RES TRI", YZ_PA, "RES TRI"}, {"RES TRAP", YZ_PA, "RES TRP"},
        {"RING/NOISE", YZ_PA, "RING NOIS"}, {"UNISON", YZ_PA, "UNI"}, {"GLIDE", YZ_PA, "GLID"}, {"DCW ENV", YZ_PA},
        YEI_PAD_FREE,
    },
    .pad_press = ycz_press,
    .pad_lit = ycz_lit,
    .seq_btn = ycz_seq,
    .seq_name = {"DCW OPEN"},
    .ksec = {YCZ_KS_0, YCZ_KS_1, YCZ_KS_FX},
    .kdial = YCZ_DIAL,
};
