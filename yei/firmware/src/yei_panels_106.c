/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * LIVEnPERF Yei Edition: J-106, the JUNO engine's panel (eng_juno.c), Jr-106's as it was (jr106.c before the
 * framework): the same pages, knobs, pads and colours.
 * Where each control lives: E0 WAVE, E1 PWM (manual), E2 SUB, E3 NOIS, E4 CUT, E5 RES, E6 HPF, E7 KYBD; P_ED_FLT the
 * ENV amount (signed), P_LD_PIT / P_LD_FLT / P_LD_SHP the LFO depths (DCO, VCF, PWM in LFO mode), P_LRATE, P_LFADE
 * (the DELAY), P_LEVEL, P_GLIDE, P_TRANS (RANGE), P_CHOR (the chorus, eng_juno.c JUNO_CHO), P_FTYPE (VCA: 0 ENV,
 * 1 GATE, eng_juno.c juno_amp), P_LTRIG, P_AHOLD, P_AMODE; the FX page: P_REV, P_DLY, P_DIST, P_ITYPE and the
 * globals G_RTYPE (with its size and damping fixed per type), G_JDTYPE, G_JDTIME (fx.c jr_delay).
 * No sequencer (Yei): SEQ steps the chorus (OFF -> I -> II -> I+II -> OFF; held: OFF), SEQ PLAY the arpeggio's mode
 * (OFF -> UP -> DN -> .. -> CHORD -> UP; held: OFF), pads 9..12 and 15 still set them directly. */
/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define J6_COL0 RGB(110, 155, 224)   /* #6e9be0 */
#define J6_COL1 RGB(152, 184, 233)   /* #98b8e9 */
#define J6_COLFX RGB(68, 126, 215)   /* #447ed7 */
#define J6_COLLFO RGB(202, 219, 244)   /* #cadbf4 */
#define J6_PA 0x0065FFu
#define J6_PB 0x263BFFu
#define J6_PC 0x26BDFFu
#define J6_PL 0x8CBAFFu
#define J6_DCO J6_PA                    /* the pads' sections: DCO VCF VCA CHORUS LFO SYSTEM, shades of the blue */
#define J6_VCF J6_PB
#define J6_VCA J6_PC
#define J6_CHO 0x26FEFFu
#define J6_LFO J6_PL
#define J6_SYS YEI_PAD_PERF

/* WAVE (E0: 0 SAW, 1 PLS, 2 S+P, 3 OFF) from the PULSE and SAW switches */
static void j6_wave(int saw, int pls) { yei_put(TSEL, P_E0, saw && pls ? 2 : saw ? 0 : pls ? 1 : 3); }
static int32_t j6_range(const track_t *t) { return t->p[P_TRANS] <= -12 ? 0 : t->p[P_TRANS] >= 12 ? 2 : 1; }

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
        yei_put(t, P_LTRIG, !t->p[P_LTRIG]);
        ui_say("LFO TRIG ", N_LTRIG[t->p[P_LTRIG] ? 1 : 0]);
        break;
    case 13:
        yei_put_moment(t, P_AHOLD, !t->p[P_AHOLD]);   /* (a performance switch: not the preset's) */
        ui_say("HOLD ", t->p[P_AHOLD] ? "ON" : "OFF");
        break;
    case 14:
        yei_put_moment(t, P_AMODE, t->p[P_AMODE] ? 0 : 1);   /* (performance: kept across presets) */
        ui_say("ARP ", t->p[P_AMODE] ? "ON" : "OFF");
        break;
    case 15:                                            /* MANUAL: the ADSR where the faders stand */
        yei_manual();
        ui_message("MANUAL: FADER ADSR");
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
    case 3: return w == 1 || w == 2;
    case 4: return w == 0 || w == 2;
    case 5: return jr_pwm_lfo(t);
    case 6: return t->p[P_ED_FLT] >= 0;
    case 7: return !t->p[P_FTYPE];
    case 8: case 9: case 10: case 11: return t->p[P_CHOR] == (int32_t)(p - 8);
    case 12: return t->p[P_LTRIG] != 0;
    case 13: return t->p[P_AHOLD] != 0;
    case 14: return t->p[P_AMODE] != 0;
    default: return 0;
    }
}

/* SEQ: the chorus, OFF -> I -> II -> I+II -> OFF (held 700 ms: OFF); SEQ PLAY: the arpeggio's mode, OFF -> UP -> ..
 * -> the last -> UP (held 700 ms: OFF). The framework calls on the press (1) and the release (0): it acts on the release */
static uint32_t j6_t0[2];
static void j6_seq(int which, int down)
{
    track_t *t = TSEL;
    int held;
    if (down) {                                         /* (-1, cancelled: nothing done) */
        j6_t0[which & 1] = down > 0 ? fm1_ms | 1u : 0u;
        return;
    }
    if (!j6_t0[which & 1])
        return;
    held = fm1_ms - (j6_t0[which & 1] & ~1u) >= 700u;
    j6_t0[which & 1] = 0;
    if (which == 0) {
        int32_t c = held ? 0 : (clamp(t->p[P_CHOR], 0, 3) + 1) % 4;
        yei_put(t, P_CHOR, c);
        ui_say("CHORUS ", N_JUNO_CHO[c]);
    } else {
        int32_t m = held ? 0 : t->p[P_AMODE] + 1, mx = track_desc(t, P_AMODE)->max;
        if (!held && m > mx)
            m = 1;
        yei_put_moment(t, P_AMODE, m);
        ui_say("ARP ", N_AMODE[m]);
    }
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
          {"NOI", "NOISE", P_E3, 0, 0}, {"LVL", "VCA LEVEL", P_LEVEL, 0, 0}, {"POR", "PORTA", P_GLIDE, 0, 0},
          {"TUN", "TUNE", YEI_K_TUNE, 0, 0}, {"", "", 0, 0, 0}},
         J6_PL},
        {"FX", J6_COLFX, YEI_FX_KNOBS, J6_PC},
    },
    {{"KNOBS", J6_DCO}, {"RANGE", J6_DCO}, {"GROUP", J6_SYS}, {"PULSE", J6_DCO}, {"SAW", J6_DCO}, {"PWM", J6_DCO},
     {"ENV +/-", J6_VCF}, {"VCA", J6_VCA}, {"CHORUS OFF", J6_CHO}, {"CHORUS I", J6_CHO}, {"CHORUS II", J6_CHO},
     {"CHORUS I+II", J6_CHO}, {"LFO TRIG", J6_LFO}, {"HOLD", J6_SYS}, {"ARP", J6_SYS}, {"MANUAL", J6_SYS}},
    j6_pad, j6_lit, j6_seq, j6_status,
};
