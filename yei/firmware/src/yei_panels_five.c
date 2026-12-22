/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-PRO's panel (the five-voice polysynth with POLY MOD; POLYMOD, eng_polymod.c, engine 15), as the approved
 * design has it (edicion-especial/fuente/build.py SYN: J-PRO), on the panel framework (yei_panel.h).
 *   K1..K8   OSC:     LFO DELAY, UNISON DETUNE (Yei 0.3: the waves are the pads'), OSC B TUNE (semitones above A; LO FREQ: its rate), OSC B LEVEL,
 *                     PULSE WIDTH (P_ED_FX: the pulses' width, 5.0 = square), GLIDE, TUNE, INSERT
 *            MOD+FLT: CUTOFF, RESONANCE, FILTER ENV (signed), POLY MOD (amount), LFO > AMP (0.3: the route is the PM
 *                     pads'), LFO RATE, LFO > PITCH, LFO > FILTER
 *            FX:      J-106's
 *   PADS     KNOBS RANGE (TAP: the framework's) | A SAW, A PULSE (A's wave), SYNC (A synced to B) | B SAW, B TRI, B PULSE (B's wave),
 *            B LO FREQ (B as a slow triangle, an LFO for POLY MOD, not heard; again: B's wave before) |
 *            PM>FREQ PM>PW PM>FILT: POLY MOD's destination. Its source: FREQ and PW take the filter envelope or B, the lit
 *            one pressed again swaps them (E>A <-> B>A, E>PW <-> B>PW); FILT is B (B>FL), pressed again B to the filter
 *            and the envelope and B to A's pitch (ALL), and back. The amount is K4 of MOD+FLT (0 = no POLY MOD) |
 *            GLIDE (on / off, the time on OSC K6 kept) | LFO WAVE (SINE SAW SQUARE S&H) | (SYNTH: the framework's)
 *   SEQ      held: vibrato (LFO > PITCH 3), off on the release
 *   SEQ PLAY UNISON on / off (every voice on one note, detuned: P_VOICE UNISON <-> POLY; mono presets: LEGATO) */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define YF_COL0 0xE66Bu   /* #e3cf5c */
#define YF_COL1 0xEEF1u   /* #eadc88 */
#define YF_COLFX 0xDE06u   /* #dcc230 */
#define YF_COLLFO 0xF757u   /* #f3ebbc */
#define YF_PA 0xFFD900u          /* Yei 0.3 (ux-pads-0.3 section 4): the synth's pads full, POLY MOD and the LFO light */
#define YF_PL 0xFFEE8Cu
#define YF_PC 0xFF9E26u          /* (the FX page's KNOBS colour, as before) */

static ypn_keep_t yf_wb;                         /* B's wave before LO FREQ + 1 (this load's, YEI-P-13; SAW) */

static void yfive_press(int p)
{
    track_t *t = TSEL;
    int32_t wa = t->p[P_E0] & 3, wb = t->p[P_E1] & 3, rt = t->p[P_E5];
    static const char *const WB[3] = {"SAW", "TRI", "PULSE"};
    static const char *const RT[6] = {"ENV > FREQ A", "B > FREQ A", "ENV > PW A", "B > PW A", "B > FILTER", "ALL"};
    if (ypn_common_pad(t, p, -1))
        return;
    switch (p) {
    case 3: case 4:                             /* A's wave: SAW / PULSE, the sync kept (N_PM_WA: bit 0 PLS, bit 1 S) */
        yei_put(t, P_E0, (wa & 2) | (p - 3));
        ui_say("OSC A ", p == 3 ? "SAW" : "PULSE");
        break;
    case 5:
        yei_put(t, P_E0, wa ^ 2);
        ui_say("SYNC ", t->p[P_E0] & 2 ? "ON" : "OFF");
        break;
    case 6: case 7: case 8:                     /* B's wave */
        yei_put(t, P_E1, p - 6);
        ui_say("OSC B ", WB[p - 6]);
        break;
    case 9:                                     /* LO FREQ on / off */
        if (wb == 3) {
            yei_put(t, P_E1, (ypn_kept(&yf_wb, 1) - 1) % 3);
        } else {
            ypn_keep(&yf_wb, (int16_t)(wb + 1));
            yei_put(t, P_E1, 3);
        }
        ui_say("B LO FREQ ", t->p[P_E1] == 3 ? "ON" : "OFF");
        break;
    case 10:                                    /* PM > FREQ A: B>A, or the lit one's other source */
        rt = rt == PMR_BA ? PMR_EA : rt == PMR_EA ? PMR_BA : PMR_BA;
        yei_put(t, P_E5, rt);
        ui_say("POLY MOD ", RT[rt]);
        break;
    case 11:                                    /* PM > PW A */
        rt = rt == PMR_BPW ? PMR_EPW : rt == PMR_EPW ? PMR_BPW : PMR_BPW;
        yei_put(t, P_E5, rt);
        ui_say("POLY MOD ", RT[rt]);
        break;
    case 12:                                    /* PM > FILTER: B>FL <-> ALL */
        rt = rt == PMR_BFL ? PMR_ALL : PMR_BFL;
        yei_put(t, P_E5, rt);
        ui_say("POLY MOD ", RT[rt]);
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

static int yfive_lit(int p)
{
    const track_t *t = TSEL;
    int32_t wa = t->p[P_E0] & 3, wb = t->p[P_E1] & 3, rt = t->p[P_E5];
    int c = ypn_common_lit(t, p, -1);
    if (c >= 0)
        return c;
    switch (p) {
    case 3: return !(wa & 1);
    case 4: return (wa & 1) != 0;
    case 5: return (wa & 2) != 0;
    case 6: case 7: case 8: case 9: return wb == p - 6;
    case 10: return rt == PMR_EA || rt == PMR_BA || rt == PMR_ALL;
    case 11: return rt == PMR_EPW || rt == PMR_BPW;
    case 12: return rt == PMR_BFL || rt == PMR_ALL;
    case 13: return t->p[P_GLIDE] != 0;
    case 14: return ypn_lwave_lit(t);
    default: return 0;
    }
}

static ypn_hold_t yf_seq;
static ypn_hold_t yf_seq2;
static void yfive_seq(int which, int held)
{
    track_t *t = TSEL;
    if (which == 0) {
        ypn_momentary(&yf_seq, t, P_LD_PIT, ypn_more(t->p[P_LD_PIT], 3), held, "VIBRATO ");
    } else {                                        /* (0.5, QA UI5-03) UNISON: a switch too */
        int32_t mono = t->p[P_VOICE] == V_LEGATO || t->p[P_VOICE] == V_MONO;
        ypn_momentary(&yf_seq2, t, P_VOICE, t->p[P_VOICE] == V_UNISON ? (mono ? V_LEGATO : V_POLY) : V_UNISON, held,
                      "UNISON ");
    }
}

const yei_panel_t YEI_PFIVE = {
    .engi = ENGI_POLYMOD,
    .logo = "J-PRO",
    .model = "PRO",
    .band = 0xB4C5u,   /* #b79a28 */
    .band2 = 0x2901u,   /* #282209: the band at 22 % */
    .seg = 0xE66Bu,   /* #e3cf5c: the preset number, the bars' colour */
    .pg = {
        {"OSC", YF_COL0, {{"DLY", "LFO DELAY", P_LFADE, 0, YF_COLLFO}, {"UNI", "UNI DETUNE", P_DETUNE, 0, 0},
                           {"TNB", "OSC B TUNE", P_E2, 1, 0}, {"MXB", "OSC B LEVEL", P_E3, 0, 0},
                           {"PW", "PULSE WIDTH", P_ED_FX, 0, 0}, {"GLI", "GLIDE", P_GLIDE, 0, 0},
                           {"TUN", "TUNE", YEI_K_TUNE, 2, 0}, {"INS", "INSERT", P_ITYPE, 1, YF_COLFX}}, YF_PA},
        {"MOD+FLT", YF_COL1, {{"CUT", "CUTOFF", P_E6, 0, 0}, {"RES", "RESONANCE", P_E7, 0, 0},
                               {"ENV", "FILTER ENV", P_ED_FLT, 2, 0}, {"PM", "POLY MOD", P_E4, 0, 0},
                               {"TRM", "LFO > AMP", P_LD_AMP, 0, YF_COLLFO}, {"RTE", "LFO RATE", P_LRATE, 0, YF_COLLFO},
                               {"VIB", "LFO > PITCH", P_LD_PIT, 0, YF_COLLFO},
                               {"MOD", "LFO > FILTER", P_LD_FLT, 0, YF_COLLFO}}, YF_PL},
        YEI_FX_PAGE_C(YF_COLFX, YF_PC),
    },
    .pad = {
        {"KNOBS", YEI_PAD_PERF, "KNOB"}, {"RANGE", YEI_PAD_PERF, "RNG"}, YEI_PAD_FREE, {"A SAW", YF_PA},
        {"A PULSE", YF_PA, "A PLS"}, {"SYNC", YF_PA}, {"B SAW", YF_PA}, {"B TRI", YF_PA}, {"B PULSE", YF_PA, "B PLS"},
        {"B LO FREQ", YF_PA, "B LO FRQ"}, {"PM>FREQ", YF_PL, "PM> FRQ"}, {"PM>PW", YF_PL, "PM> PW"},
        {"PM>FILT", YF_PL, "PM> FILT"}, {"GLIDE", YF_PA, "GLID"}, {"LFO WAVE", YF_PL}, YEI_PAD_FREE,
    },
    .pad_press = yfive_press,
    .pad_lit = yfive_lit,
    .seq_btn = yfive_seq,
    .seq_name = {"VIBRATO", "UNISON"},
};
