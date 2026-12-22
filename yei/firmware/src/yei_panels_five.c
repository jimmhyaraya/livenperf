/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-PRO's panel (the five-voice polysynth with POLY MOD; POLYMOD, eng_polymod.c, engine 15), as the approved
 * design has it (edicion-especial/fuente/build.py SYN: J-PRO), on the panel framework (yei_panel.h).
 *   K1..K8   OSC:     OSC B TUNE (semitones above A; LO FREQ: its rate), OSC B LEVEL, PULSE WIDTH (P_ED_FX: the pulses'
 *                     width, 0 = square, 10 = 96 %), GLIDE, UNISON DETUNE, LFO RATE, LFO > PITCH, LFO > FILTER
 *            MOD+FLT: CUTOFF, RESONANCE, FILTER ENV (signed), POLY MOD (amount), and (0.6.4) the filter envelope, POLY
 *                     MOD's too: F-ATTACK, F-DECAY, F-SUSTAIN, F-RELEASE (the faders: the volume's ADSR). They took the
 *                     places of LFO DELAY, LFO > AMP (the original has neither), TUNE and INSERT (FX K1's now). A sound
 *                     saved before 0.6.4 has its filter on the faders until one of the four is turned (eng_polymod.c)
 *            FX:      J-106's, INSERT in K1 (VOLUME: the FX faders')
 *   PADS     POLY MOD (0.6.3: on / off, its amount, MOD+FLT K4, kept) RANGE VOICE (0.6.3: POLY, MONO, UNISON; MONO and
 *            UNISON were two pads; UNISON's spread is OSC K5's) | A WAVE (0.6.4: SAW, PULSE; two pads before), KEY
 *            TRACK (0.6.4: the filter follows the keyboard: OFF, a fifth, 1 : 1), SYNC (A synced to B) | B SAW, B TRI, B PULSE (B's wave),
 *            B LO FREQ (B as a slow triangle, an LFO for POLY MOD, not heard; again: B's wave before) |
 *            PM>FREQ PM>PW PM>FILT: POLY MOD's destination. Its source: FREQ and PW take the filter envelope or B, the lit
 *            one pressed again swaps them (E>A <-> B>A, E>PW <-> B>PW); FILT is B (B>FL), pressed again B to the filter
 *            and the envelope and B to A's pitch (ALL), and back; the pad chosen is lit, the least on its first source,
 *            full on the other, the two others dark. The amount is K4 of MOD+FLT (0 = no POLY MOD) |
 *            GLIDE (on / off, the time on OSC K4 kept) | LFO WAVE (SINE SAW SQUARE S&H) | (TAP: the framework's)
 *   SEQ      vibrato (LFO > PITCH at least 3), a switch */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define YF_COL0 0xE66Bu   /* #e3cf5c */
#define YF_COL1 0xEEF1u   /* #eadc88 */
#define YF_COLFX 0xDE06u   /* #dcc230 */
#define YF_COLLFO 0xF757u   /* #f3ebbc */
#define YF_PA 0xFFD900u          /* the synth's pads */

static ypn_keep_t yf_pm;                         /* POLY MOD's amount (pad 1) */
#define YF_PM_DEF 40                             /* .. with none kept */
static ypn_keep_t yf_wb;                         /* B's wave before LO FREQ + 1 (this load's, YEI-P-13; SAW) */

/* KEY TRACK's positions as PM_TRK keeps them (0: what every sound before 0.6.4 has) */
static const uint8_t YF_TRK[3] = {1, 0, 2};
static uint32_t yf_trk(const track_t *t) { return t->p[PM_TRK] == 1 ? 0u : t->p[PM_TRK] == 2 ? 2u : 1u; }

static void yfive_press(int p)
{
    track_t *t = TSEL;
    int32_t wa = t->p[P_E0] & 3, wb = t->p[P_E1] & 3, rt = t->p[P_E5];
    static const char *const WB[3] = {"SAW", "TRI", "PULSE"};
    static const char *const RT[6] = {"ENV > FREQ A", "B > FREQ A", "ENV > PW A", "B > PW A", "B > FILTER", "ALL"};
    if (ypn_common_pad(t, p, -1))
        return;
    switch (p) {
    case 0:                                     /* POLY MOD on / off, its amount kept */
        ypn_switch(t, P_E4, &yf_pm, YF_PM_DEF, "POLY MOD ");
        break;
    case 2:
        ypn_voice(t);
        break;
    case 3:                                     /* A's wave: SAW / PULSE, the sync kept (N_PM_WA: bit 0 PLS, bit 1 S) */
        yei_put(t, P_E0, wa ^ 1);
        ui_say("OSC A ", t->p[P_E0] & 1 ? "PULSE" : "SAW");
        break;
    case 4: {                                   /* KEY TRACK: OFF -> 20 % (what every sound before had) -> FULL */
        static const char *const KN[3] = {"OFF", "20 %", "FULL"};
        uint32_t k = (yf_trk(t) + 1u) % 3u;
        yei_put(t, PM_TRK, YF_TRK[k]);
        ui_say("KEY TRACK ", KN[k]);
        break;
    }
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
    case 0: return t->p[P_E4] != 0;
    case 2: return ypn_voice_lit(t);
    case 3: return ypn_step((uint32_t)wa & 1u, 2);
    case 4: return ypn_off_step(yf_trk(t), 3);
    case 5: return (wa & 2) != 0;
    case 6: case 7: case 8: case 9: return wb == p - 6;
    case 10: return rt == PMR_BA ? ypn_step(0, 2) : rt == PMR_EA;   /* (the first source the least, the other full) */
    case 11: return rt == PMR_BPW ? ypn_step(0, 2) : rt == PMR_EPW;
    case 12: return rt == PMR_BFL ? ypn_step(0, 2) : rt == PMR_ALL;
    case 13: return t->p[P_GLIDE] != 0;
    case 14: return ypn_lwave_lit(t);
    default: return 0;
    }
}

static ypn_hold_t yf_seq;
static void yfive_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    ypn_momentary(&yf_seq, t, P_LD_PIT, ypn_more(t->p[P_LD_PIT], 3), held, "VIBRATO ");
}

const yei_panel_t YEI_PFIVE = {
    .engi = ENGI_POLYMOD,
    .logo = "J-PRO",
    .model = "PRO",
    .band = 0xB4C5u,   /* #b79a28 */
    .band2 = 0x2901u,   /* #282209: the band at 22 % */
    .seg = 0xE66Bu,   /* #e3cf5c: the preset number, the bars' colour */
    .pg = {
        {"OSC", YF_COL0, {{"TNB", "OSC B TUNE", P_E2, 1, 0}, {"MXB", "OSC B LEVEL", P_E3, 0, 0},
                           {"PW", "PULSE WIDTH", P_ED_FX, 0, 0}, {"GLI", "GLIDE", P_GLIDE, 0, 0},
                           {"UNI", "UNI DETUNE", P_DETUNE, 0, 0}, {"RTE", "LFO RATE", P_LRATE, 0, YF_COLLFO},
                           {"VIB", "LFO > PITCH", P_LD_PIT, 0, YF_COLLFO},
                           {"MOD", "LFO > FILTER", P_LD_FLT, 0, YF_COLLFO}}},
        {"MOD+FLT", YF_COL1, {{"CUT", "CUTOFF", P_E6, 0, 0}, {"RES", "RESONANCE", P_E7, 0, 0},
                               {"ENV", "FILTER ENV", P_ED_FLT, 2, 0}, {"PM", "POLY MOD", P_E4, 0, 0},
                               {"F-A", "F-ATTACK", PM_FATK, 0, 0}, {"F-D", "F-DECAY", PM_FDEC, 0, 0},
                               {"F-S", "F-SUSTAIN", PM_FSUS, 0, 0}, {"F-R", "F-RELEASE", PM_FREL, 0, 0}}},
        YEI_FX_PAGE_INS(YF_COLFX),
    },
    .pad = {
        {"POLY MOD", YF_PA, "POLY MOD"}, {"RANGE", YF_PA, "RNG"}, {"VOICE", YF_PA, "VOIC"}, {"A WAVE", YF_PA},
        {"KEY TRACK", YF_PA, "KEY TRK"}, {"SYNC", YF_PA}, {"B SAW", YF_PA}, {"B TRI", YF_PA}, {"B PULSE", YF_PA, "B PLS"},
        {"B LO FREQ", YF_PA, "B LO FRQ"}, {"PM>FREQ", YF_PA, "PM> FRQ"}, {"PM>PW", YF_PA, "PM> PW"},
        {"PM>FILT", YF_PA, "PM> FILT"}, {"GLIDE", YF_PA, "GLID"}, {"LFO WAVE", YF_PA}, YEI_PAD_FREE,
    },
    .pad_press = yfive_press,
    .pad_lit = yfive_lit,
    .seq_btn = yfive_seq,
    .seq_name = {"VIBRATO"},
};
