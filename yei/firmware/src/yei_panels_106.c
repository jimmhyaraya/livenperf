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
/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define J6_COL0 RGB(110, 155, 224)   /* #6e9be0 */
#define J6_COL1 RGB(152, 184, 233)   /* #98b8e9 */
#define J6_COLFX RGB(68, 126, 215)   /* #447ed7 */
#define J6_COLLFO RGB(202, 219, 244)   /* #cadbf4 */
#define J6_PA 0x0065FFu                 /* (0.6: every pad of a synth is its one colour) */

/* WAVE (E0: 0 SAW, 1 PLS, 2 S+P, 3 OFF) from the PULSE and SAW switches */
static void j6_wave(int saw, int pls) { yei_put(TSEL, P_E0, saw && pls ? 2 : saw ? 0 : pls ? 1 : 3); }
static int32_t j6_range(const track_t *t) { return t->p[P_TRANS] <= -12 ? 0 : t->p[P_TRANS] >= 12 ? 2 : 1; }

/* (0.6) pad 3, TOUCH: J-106's VELOCITY curve (MENU > VELO, yei_velo.h) from OFF, as the Juno-106, to the last one it had
 * since power-on (none: HARD, the other synths'), and back. The keyboard's setting, not the preset's: no asterisk, kept
 * with the settings (written in silence, project.c settings_poll) */
static void j6_touch(void)
{
    static uint8_t crv = VELO_HARD;
    uint32_t c = velo_get(0);
    if (c != VELO_OFF)
        crv = (uint8_t)c;
    velo_set(0, c == VELO_OFF ? crv : VELO_OFF);
    velo_export(favorites.factory);
    settings_later();
    ui_say("TOUCH ", c == VELO_OFF ? "ON" : "OFF");
}

static void j6_pad(int p)
{
    track_t *t = TSEL;
    int32_t w = t->p[P_E0];
    int saw = w == 0 || w == 2, pls = w == 1 || w == 2;
    switch (p) {
    case 0:                                             /* HPF: 0 (the bass boost) -> 1 (flat) -> 2 -> 3 */
        yei_put(t, P_E6, (t->p[P_E6] + 1) & 3);
        ui_say("HPF ", N_JUNO_HPF[t->p[P_E6] & 3]);
        break;
    case 1: {                                           /* RANGE: 16' -> 8' -> 4' -> 16' */
        int32_t r = (j6_range(t) + 1) % 3;
        yei_put(t, P_TRANS, r == 0 ? -12 : r == 1 ? 0 : 12);
        ui_say("RANGE ", r == 0 ? "16'" : r == 1 ? "8'" : "4'");
        break;
    }
    case 2:
        j6_touch();
        break;
    case 3:
        j6_wave(saw, !pls);
        ui_say("PULSE ", !pls ? "ON" : "OFF");
        break;
    case 4:
        j6_wave(!saw, pls);
        ui_say("SAW ", !saw ? "ON" : "OFF");
        break;
    case 5: {                                           /* PWM: LFO <-> MAN, the value carried over */
        int lfo = jr_pwm_lfo(t);
        int32_t v = lfo ? t->p[P_LD_SHP] : t->p[P_E1];
        if (v < 1)
            v = 1;                                      /* (a value: the mode is read from the state) */
        yei_put(t, P_LD_SHP, lfo ? 0 : clamp(v, 0, 63));
        yei_put(t, P_E1, lfo ? clamp(v, 0, 127) : 0);
        ui_say("PWM ", lfo ? "MAN" : "LFO");
        break;
    }
    case 6: {                                           /* (0.6) the amount at 0 (61 presets): + <-> the least -, so the */
        int32_t e = t->p[P_ED_FLT];                     /* pad does something: the light, the knob's way (it did nothing) */
        yei_put(t, P_ED_FLT, e == 0 ? -1 : e == -1 ? 0 : clamp(-e, -64, 63));
        ui_say("ENV ", t->p[P_ED_FLT] < 0 ? "-" : "+");
        break;
    }
    case 7:
        yei_put(t, P_FTYPE, !t->p[P_FTYPE]);
        ui_say("VCA ", t->p[P_FTYPE] ? "GATE" : "ENV");
        break;
    case 8: case 9: case 10: case 11:
        yei_put(t, P_CHOR, (int32_t)(p - 8));
        ui_say("CHORUS ", N_JUNO_CHO[p - 8]);
        break;
    case 12:
        ypn_common_pad(t, 12, 12);                      /* LFO TRIG */
        break;
    case 13:
        ypn_glide(t);
        break;
    case 14:
        ypn_unison(t);
        break;
    default:
        break;
    }
}

static int j6_lit(int p)
{
    const track_t *t = TSEL;
    int32_t w = t->p[P_E0];
    switch (p) {
    case 0: return ypn_step((uint32_t)t->p[P_E6] & 3u, 4);
    case 1: return ypn_step((uint32_t)j6_range(t), 3);  /* 16' 8' 4' */
    case 2: return velo_get(0) != VELO_OFF;
    case 3: return w == 1 || w == 2;
    case 4: return w == 0 || w == 2;
    case 5: return ypn_step(jr_pwm_lfo(t) != 0, 2);     /* MAN, LFO: two options, none an off: the least, full */
    case 6: return ypn_step(t->p[P_ED_FLT] >= 0, 2);    /* -, + */
    case 7: return ypn_step(!t->p[P_FTYPE], 2);         /* GATE, ENV */
    case 8: case 9: case 10: case 11: return t->p[P_CHOR] == (int32_t)(p - 8);
    case 12: return ypn_common_lit(t, 12, 12);
    case 13: return t->p[P_GLIDE] != 0;
    case 14: return t->p[P_VOICE] == V_UNISON;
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
static const yei_opt_t j6_opt[] = {{"HPF", {"HPF 0", "HPF 1", "HPF 2", "HPF 3"}}, {"RANGE", {"RNG 16'", "RNG 8'", "RNG 4'"}}, {"PWM", {"PWM MAN", "PWM LFO"}}, {"ENV +/-", {"ENV -", "ENV +"}}, {"VCA", {"VCA GATE", "VCA ENV"}}, {"LFO TRIG", {"TRIG NOTE", "TRIG FREE"}}, {0}};
/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t J6_KS_0[] = {{"LFO", 0, 1}, {"DCO", 2, 6}, {"PORTA", 7, 7}, {0}};
static const yei_psec_t J6_KS_1[] = {{"HPF", 0, 0}, {"VCF", 1, 5}, {0}};
static const yei_psec_t J6_KS_FX[] = {{"INSERT", 0, 0}, {"REVERB", 1, 2}, {"DELAY", 3, 5}, {"PRESET", 6, 7}, {0}};
static const char *const J6_DIAL[YEI_NPG][8] = {
    {"RATE", "DELAY", "LFO", "PWM", "SUB", "NOISE", "TUNE", "TIME"},
    {"HPF", "FREQ", "RESO", "ENV", "LFO", "KYBD", 0, 0},
    {"TYPE", "TYPE", "LEVEL", "TYPE", "TIME", "LEVEL", "DRIVE", "LEVEL"}};
const yei_panel_t YEI_P106 = {
    ENGI_JUNO, "J-106", "106", RGB(63, 109, 184), RGB(14, 24, 40), J6_COL0,   /* band #3f6db8, bottom #0e1828 */
    {
        {"DCO", J6_COL0, {{"RTE", "LFO RATE", P_LRATE, 0, J6_COLLFO}, {"DLY", "LFO DELAY", P_LFADE, 0, J6_COLLFO},
            {"LFO", "DCO LFO", P_LD_PIT, 0, 0}, {"PWM", "PWM", YEI_K_PWM, 0, 0},
            {"SUB", "SUB", P_E2, 0, 0}, {"NOI", "NOISE", P_E3, 0, 0},
            {"TUN", "TUNE", YEI_K_TUNE, 0, 0}, {"POR", "PORTA", P_GLIDE, 0, 0}}},
        {"VCF", J6_COL1, {{"HPF", "HPF", P_E6, 1, 0}, {"FRQ", "FREQ", P_E4, 0, 0},
            {"RES", "RES", P_E5, 0, 0}, {"ENV", "ENV", YEI_K_ENV, 0, 0},
            {"LFO", "VCF LFO", P_LD_FLT, 0, 0}, {"KYB", "KYBD", P_E7, 0, 0},
            {"", "", 0, 0, 0}, {"", "", 0, 0, 0}}},   /* (VCA LEVEL: the FX page's LEVEL, the one on every synth) */
        YEI_FX_PAGE_INS(J6_COLFX),
    },
    {{"HPF", J6_PA}, {"RANGE", J6_PA, "RNG"}, {"TOUCH", J6_PA, "TCH"}, {"PULSE", J6_PA, "PULS"}, {"SAW", J6_PA},
     {"PWM", J6_PA}, {"ENV +/-", J6_PA}, {"VCA", J6_PA}, {"CHORUS OFF", J6_PA, "CHO OFF"},
     {"CHORUS I", J6_PA, "CHO I"}, {"CHORUS II", J6_PA, "CHO II"}, {"CHORUS I+II", J6_PA, "CHO I+II"},
     {"LFO TRIG", J6_PA}, {"GLIDE", J6_PA, "GLID"}, {"UNISON", J6_PA, "UNI"}, YEI_PAD_FREE},
    j6_pad, j6_lit, j6_seq, j6_status, {"VIBRATO"},
    .tint = {{0x0095FF, 0x2756FF}, {0x0095FF, 0x0065FF, 0x2756FF}, {0x0095FF, 0x0074FF, 0x0D60FF, 0x2756FF}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .opt = j6_opt,
    .ksec = {J6_KS_0, J6_KS_1, J6_KS_FX},
    .kdial = J6_DIAL,
};
