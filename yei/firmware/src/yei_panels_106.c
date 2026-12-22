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
 * 9..12's (and the FX faders'). Pad 14 GLIDE (on / off, the time on DCO K6 PORTA), 15 UNISON (POLY <-> UNISON), (0.6) 3
 * TOUCH (the keys' velocity on / off); pad 16 is the framework's (TAP), HOLD the NOTE REPEAT button's. */
#include "yei_panels_common.h"
/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define J6_COL0 RGB(110, 155, 224)   /* #6e9be0 */
#define J6_COL1 RGB(152, 184, 233)   /* #98b8e9 */
#define J6_COLFX RGB(68, 126, 215)   /* #447ed7 */
#define J6_COLLFO RGB(202, 219, 244)   /* #cadbf4 */
#define J6_PA 0x0065FFu                 /* Yei 0.3 (ux-pads-0.3 section 4): the synth's pads full, the chorus and the */
#define J6_PL 0x8CBAFFu                 /* LFO light; KNOBS RANGE (and the framework's) white, YEI_PAD_PERF */
#define J6_PC 0x263BFFu                 /* (the FX page's KNOBS colour, as before) */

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
    case 6:
        yei_put(t, P_ED_FLT, clamp(-t->p[P_ED_FLT], -64, 63));
        ui_say("ENV ", t->p[P_ED_FLT] < 0 ? "-" : "+");
        break;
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
    case 1: {                                           /* RANGE: 16' dim, 8' half, 4' full */
        int32_t r = j6_range(t);
        return r == 0 ? 33 : r == 1 ? 67 : 1;
    }
    case 2: return velo_get(0) != VELO_OFF;
    case 3: return w == 1 || w == 2;
    case 4: return w == 0 || w == 2;
    case 5: return jr_pwm_lfo(t);
    case 6: return t->p[P_ED_FLT] >= 0;
    case 7: return !t->p[P_FTYPE];
    case 8: case 9: case 10: case 11: return t->p[P_CHOR] == (int32_t)(p - 8);
    case 12: return t->p[P_LTRIG] != 0;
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

const yei_panel_t YEI_P106 = {
    ENGI_JUNO, "J-106", "106", RGB(63, 109, 184), RGB(14, 24, 40), J6_COL0,   /* band #3f6db8, bottom #0e1828 */
    {
        {"VCF", J6_COL0,
         {{"FRQ", "FREQ", P_E4, 0, 0}, {"RES", "RES", P_E5, 0, 0}, {"ENV", "ENV", YEI_K_ENV, 0, 0},
          {"KYB", "KYBD", P_E7, 0, 0}, {"LFO", "VCF LFO", P_LD_FLT, 0, 0}, {"HPF", "HPF", P_E6, 1, 0},
          {"RTE", "LFO RATE", P_LRATE, 0, J6_COLLFO}, {"DLY", "LFO DELAY", P_LFADE, 0, J6_COLLFO}},
         J6_PA},
        {"DCO", J6_COL1,
         {{"LFO", "DCO LFO", P_LD_PIT, 0, 0}, {"PWM", "PWM", YEI_K_PWM, 0, 0}, {"SUB", "SUB", P_E2, 0, 0},
          {"NOI", "NOISE", P_E3, 0, 0}, {"INS", "INSERT", P_ITYPE, 1, J6_COLFX}, {"POR", "PORTA", P_GLIDE, 0, 0},
          {"TUN", "TUNE", YEI_K_TUNE, 0, 0}, {"", "", 0, 0, 0}},
         J6_PL},
        {"FX", J6_COLFX, YEI_FX_KNOBS, J6_PC},
    },
    {{"KNOBS", YEI_PAD_PERF, "KNOB"}, {"RANGE", YEI_PAD_PERF, "RNG"}, {"TOUCH", YEI_PAD_PERF, "TCH"}, {"PULSE", J6_PA, "PULS"}, {"SAW", J6_PA},
     {"PWM", J6_PA}, {"ENV +/-", J6_PA}, {"VCA", J6_PA}, {"CHORUS OFF", J6_PL, "CHO OFF"},
     {"CHORUS I", J6_PL, "CHO I"}, {"CHORUS II", J6_PL, "CHO II"}, {"CHORUS I+II", J6_PL, "CHO I+II"},
     {"LFO TRIG", J6_PL}, {"GLIDE", J6_PA, "GLID"}, {"UNISON", J6_PA, "UNI"}, YEI_PAD_FREE},
    j6_pad, j6_lit, j6_seq, j6_status, {"VIBRATO"},
};
