/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * LIVEnPERF Yei Edition: J-106, the JUNO engine's panel (eng_juno.c), Jr-106's as it was (jr106.c before the
 * framework): the same pages, knobs, pads and colours.
 * Where each control lives: E0 WAVE, E1 PWM (manual), E2 SUB, E3 NOIS, E4 CUT, E5 RES, E6 HPF, E7 KYBD; P_ED_FLT the
 * ENV amount (signed), P_LD_PIT / P_LD_FLT / P_LD_SHP the LFO depths (DCO, VCF, PWM in LFO mode), P_LRATE, P_LFADE
 * (the DELAY), P_GLIDE, P_TRANS (RANGE), P_CHOR (the chorus, eng_juno.c JUNO_CHO), P_FTYPE (VCA: 0 ENV,
 * 1 GATE, eng_juno.c juno_amp), P_LTRIG, P_AHOLD, P_AMODE; the FX page: P_REV, P_DLY, P_DIST, P_LEVEL (the 106's VCA
 * LEVEL, DCO K5 up to 0.5; 0.6: the last FX knob as on every synth, P_ITYPE, INSERT, in its old place) and the
 * globals G_RTYPE (with its size and damping fixed per type), G_JDTYPE, G_JDTIME (fx.c jr_delay).
 * No sequencer (Yei): SEQ is VIBRATO, a switch (0.5); the arpeggio is the ARP and SCALE buttons', the chorus pads
 * 9..12's (and the FX faders'). Pad 14 GLIDE (on / off, the time on DCO K6 PORTA), 15 UNISON (POLY <-> UNISON), (0.6) 1
 * HPF (the 106's four positions, VCF K6's), 3 TOUCH (the keys' velocity on / off); pad 16 is the framework's (TAP), HOLD
 * the NOTE REPEAT button's. */
#include "yei_panels_common.h"
/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, the same tone on every page (JJ, 25-Dec;
 * the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define J6_COL0 RGB(110, 155, 224)   /* #6e9be0 */
#define J6_COL1 J6_COL0
#define J6_COLFX J6_COL0
#define J6_COLLFO RGB(202, 219, 244)   /* #cadbf4 */
#define J6_PA 0x0065FFu                 /* (0.6: every pad of a synth is its one colour) */

/* WAVE (E0: 0 SAW, 1 PLS, 2 S+P, 3 OFF) from the PULSE and SAW switches */
static void j6_wave(int saw, int pls) { yei_put(TSEL, P_E0, saw && pls ? 2 : saw ? 0 : pls ? 1 : 3); }
static int32_t j6_range(const track_t *t) { return t->p[P_TRANS] <= -12 ? 0 : t->p[P_TRANS] >= 12 ? 2 : 1; }

/* (0.7, JJ) the pads: a button of the original's panel each, on or off (UX's drawing): 0 1 POLY 1 and 2 (the assign mode:
 * 1 alone POLY, 2 alone MONO, the nearest we have to its second mode, both UNISON), 2 3 4 RANGE 16' 8' 4', 5 PWM's LFO
 * (off: MAN), 6 PULSE, 7 SAW, 8 the VCF's ENV inverted, 9 the VCA by its ENV (off: GATE), 10 11 12 CHORUS OFF I II (both:
 * I+II), 14 PORTAMENTO. HPF is a knob (VCF page); TOUCH is MENU > VELO's */
static void j6_pad(int p)
{
    track_t *t = TSEL;
    int32_t w = t->p[P_E0];
    int saw = w == 0 || w == 2, pls = w == 1 || w == 2;
    switch (p) {
    case 0: case 1: {
        static const char *const N[4] = {"", "POLY 1", "POLY 2", "1+2 UNISON"};
        uint32_t m = t->p[P_VOICE] == V_UNISON ? 3u : t->p[P_VOICE] == V_POLY ? 1u : 2u, k = m ^ (p ? 2u : 1u);
        if (!k)                                         /* (one of the two stays on) */
            k = p ? 2u : 1u;
        yei_put(t, P_VOICE, k == 3u ? V_UNISON : k == 1u ? V_POLY : V_MONO);
        ui_message(N[k]);
        break;
    }
    case 2: case 3: case 4:
        yei_put(t, P_TRANS, (p - 3) * 12);
        ui_say("RANGE ", p == 2 ? "16'" : p == 3 ? "8'" : "4'");
        break;
    case 5: {                                           /* PWM: LFO <-> MAN, the value carried over */
        int lfo = jr_pwm_lfo(t);
        static uint32_t gen;                            /* (0.9.6: a sound's own two values, back at the second press) */
        static int16_t own[2], put[2];
        int32_t v = lfo ? t->p[P_LD_SHP] : t->p[P_E1];
        if (gen == jr_load_gen + 1u && t->p[P_LD_SHP] == put[0] && t->p[P_E1] == put[1]) {
            put[0] = t->p[P_LD_SHP], put[1] = t->p[P_E1];
            yei_put(t, P_LD_SHP, own[0]), yei_put(t, P_E1, own[1]);
            own[0] = put[0], own[1] = put[1];
            put[0] = t->p[P_LD_SHP], put[1] = t->p[P_E1];
            ui_two("PWM ", "LFO", "MAN", lfo);
            break;
        }
        gen = jr_load_gen + 1u, own[0] = t->p[P_LD_SHP], own[1] = t->p[P_E1];
        if (v < 1)
            v = 1;                                      /* (a value: the mode is read from the state) */
        yei_put(t, P_LD_SHP, lfo ? 0 : clamp(v, 0, 63));
        yei_put(t, P_E1, lfo ? clamp(v, 0, 127) : 0);
        put[0] = t->p[P_LD_SHP], put[1] = t->p[P_E1];
        ui_two("PWM ", "LFO", "MAN", lfo);
        break;
    }
    case 6:
        j6_wave(saw, !pls);
        ui_say("PULSE ", !pls ? "ON" : "OFF");
        break;
    case 7:
        j6_wave(!saw, pls);
        ui_say("SAW ", !saw ? "ON" : "OFF");
        break;
    case 8: {                                           /* (the amount at 0: + <-> the least -, so the pad does something) */
        int32_t e = t->p[P_ED_FLT];
        static uint32_t gen;                            /* (0.9.6: the sound's own amount, back at the second press) */
        static int16_t own, put;
        if (gen == jr_load_gen + 1u && e == put) {
            yei_put(t, P_ED_FLT, own), own = (int16_t)e;
        } else {
            gen = jr_load_gen + 1u, own = (int16_t)e;
            yei_put(t, P_ED_FLT, e == 0 ? -1 : e == -1 ? 0 : clamp(-e, -64, 63));
        }
        put = t->p[P_ED_FLT];
        ui_two("VCF ", "NORMAL", "INV", t->p[P_ED_FLT] < 0);
        break;
    }
    case 9:
        yei_put(t, P_FTYPE, !t->p[P_FTYPE]);
        ui_two("VCA ", "ENV", "GATE", t->p[P_FTYPE] != 0);
        break;
    case 10:
        yei_put(t, P_CHOR, 0);
        ui_say("CHORUS ", N_JUNO_CHO[0]);
        break;
    case 11: case 12:
        yei_put(t, P_CHOR, (t->p[P_CHOR] & 3) ^ (p - 10));
        ui_say("CHORUS ", N_JUNO_CHO[t->p[P_CHOR] & 3]);
        break;
    case 14:
        ypn_glide(t);
        break;
    default:
        break;
    }
}

/* the switches between two that have a name each (JJ): always lit, a shade each, the pad says the one chosen */
static const yei_opt_t J6_OPT[] = {{"PWM LFO", {"MAN", "LFO"}}, {"VCF INV", {"NORM", "INV"}}, {"VCA ENV", {"GATE", "ENV"}}, {0}};
static int j6_lit(int p)
{
    const track_t *t = TSEL;
    int32_t w = t->p[P_E0];
    switch (p) {
    case 0: return t->p[P_VOICE] == V_POLY || t->p[P_VOICE] == V_UNISON;
    case 1: return t->p[P_VOICE] != V_POLY;
    case 2: case 3: case 4: return j6_range(t) == p - 2;
    case 5: return ypn_step(jr_pwm_lfo(t) != 0, 2);
    case 6: return w == 1 || w == 2;
    case 7: return w == 0 || w == 2;
    case 8: return ypn_step(t->p[P_ED_FLT] < 0, 2);
    case 9: return ypn_step(!t->p[P_FTYPE], 2);
    case 10: return !(t->p[P_CHOR] & 3);
    case 11: case 12: return ((t->p[P_CHOR] & 3) & (p - 10)) != 0;
    case 14: return t->p[P_GLIDE] != 0;
    default: return 0;
    }
}

/* (0.5, QA UI5-03: a switch with its LED, played, not saved) SEQ: VIBRATO (DCO LFO, on: a vibrato's depth; the
 * preset's back off) */
#define J6_VIB_ON 24
static ypn_hold_t j6_sw;
static void j6_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    ypn_momentary(&j6_sw, t, P_LD_PIT, ypn_more(t->p[P_LD_PIT], J6_VIB_ON), held, "VIBRATO ");
}

static const char *j6_status(void)
{
    static const char *const CH[4] = {"", "CH I", "CH II", "CH I+II"};
    return CH[clamp(TSEL->p[P_CHOR], 0, 3)];
}

/* (0.7, JJ) the pads of several options: the one chosen as the label (yei_panel.h opt) */
static const yei_psec_t J6_PSEC[] = {{"POLY", 0, 1}, {"DCO", 2, 7}, {"VCF", 8, 8}, {"VCA", 9, 9}, {"CHORUS", 10, 12}, {0}};   /* (JJ, 25-Dec: PORTA is wider than its one pad: the pad says PORT) */
/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t J6_KS_0[] = {{"LFO", 0, 1}, {"DCO", 2, 6, 1}, {"PORTAMENTO", 7, 7, 2}, {0}};
static const yei_psec_t J6_KS_1[] = {{"HPF", 0, 0}, {"VCF", 1, 5, 1}, {0}};
static const yei_psec_t J6_KS_FX[] = {{"SOUND", 0, 0}, {"REVERB", 1, 2, 2}, {"ECHO", 3, 6, 1}, {"OUTPUT", 7, 7}, {0}};
static const char *const J6_DIAL[YEI_NPG][8] = {
    {"RATE", "DELAY TIME", "LFO", "PWM", "SUB", "NOISE", "TUNE", "TIME"},
    {"FREQ", "FREQ", "RES", "ENV", "LFO", "KYBD", 0, 0},
    {"VINTAGE", "TIME", "LEVEL", "HEADS", "TIME", "REPEAT", "LEVEL", "LEVEL"}};
const yei_panel_t YEI_P106 = {
    ENGI_JUNO, "J-106", "106", 0x32B1u, RGB(14, 24, 40), J6_COL0,   /* band #31558c, bottom #0e1828 */
    {
        {"DCO", J6_COL0, {{"RTE", "LFO RATE", P_LRATE, 0, J6_COLLFO}, {"DLY", "LFO DELAY TIME", P_LFADE, 0, J6_COLLFO},
            {"LFO", "DCO LFO", P_LD_PIT, 0, 0}, {"PWM", "PWM", YEI_K_PWM, 0, 0},
            {"SUB", "SUB", P_E2, 0, 0}, {"NOI", "NOISE", P_E3, 0, 0},
            {"TUN", "TUNE", YEI_K_TUNE, 0, 0}, {"POR", "PORTAMENTO", P_GLIDE, 0, 0}}},
        {"VCF", J6_COL1, {{"HPF", "HPF", P_E6, 1, 0}, {"FRQ", "VCF FREQ", P_E4, 0, 0},
            {"RES", "VCF RES", P_E5, 0, 0}, {"ENV", "VCF ENV", YEI_K_ENV, 0, 0},
            {"LFO", "VCF LFO", P_LD_FLT, 0, 0}, {"KYB", "VCF KYBD", P_E7, 0, 0},
            {"", "", 0, 0, 0}, {"", "", 0, 0, 0}}},   /* (VCA LEVEL: the FX page's LEVEL, the one on every synth) */
        YEI_FX_PAGE_INS(J6_COLFX),
    },
    {{"POLY 1", J6_PA, "1"}, {"POLY 2", J6_PA, "2"}, {"16'", J6_PA}, {"8'", J6_PA}, {"4'", J6_PA}, {"PWM LFO", J6_PA, "LFO"},
     {"PULSE", J6_PA, "~PLS"}, {"SAW", J6_PA, "~SAW"}, {"VCF INV", J6_PA, "INV"}, {"VCA ENV", J6_PA, "ENV"},
     {"CHORUS OFF", J6_PA, "OFF"}, {"CHORUS I", J6_PA, "I"}, {"CHORUS II", J6_PA, "II"}, YEI_PAD_FREE,
     {"PORTA", J6_PA, "PORTA- MENTO"}, YEI_PAD_FREE},
    j6_pad, j6_lit, j6_seq, j6_status, {"VIBRATO"},
    .opt = J6_OPT,
    .tint = {{0x0095FF, 0x2756FF}, {0x0095FF, 0x0065FF, 0x2756FF}, {0x0095FF, 0x0074FF, 0x0D60FF, 0x2756FF}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .psec = J6_PSEC,
    .ksec = {J6_KS_0, J6_KS_1, J6_KS_FX},
    .kdial = J6_DIAL,
};
