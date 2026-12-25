/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-8's panel (the eight-voice polysynth with two VCOs, cross modulation and sync, a high-pass and a
 * 12 / 24 dB low-pass filter, two envelopes; JU8, eng_ju8.c, engine 20: the voice of Mini-Ju08 by Stephane Schmitz), on
 * the panel framework (yei_panel.h).
 *   K1..K8   VCO:  VCO MOD LFO, VCO MOD ENV-1 (the pitch: the LFO's and ENV-1's depth, to the VCOs MOD DEST picks),
 *                  CROSS MOD (VCO-2 bends VCO-1's pitch), VCO-2 TUNE (semitones against VCO-1; LOW FREQ: its rate),
 *                  VCO-2 FINE (cents), SOURCE MIX (VCO-1 .. VCO-2), PULSE WIDTH (the amount PW MODE's source moves it:
 *                  MAN the width itself, 50 % .. 5 %), LFO RATE
 *            VCF:  CUTOFF, RESONANCE, VCF ENV (how far the envelope VCF ENV picks opens it), HPF (the high-pass's
 *                  cutoff), ENV-1 ATTACK DECAY SUSTAIN RELEASE
 *            FX:   INSERT, the Yei's effects and LEVEL (the preset's), as the other synths'
 *            the four faders: ENV-2 (the VCA's; the VCF's too with VCF ENV on ENV-2)
 *   PADS     CHORUS (0.6: the send on / off, its amount, the FX faders' fourth, kept) RANGE (VCO-1's: 16' 8' 4' 2') KEY FOLLOW (0.6: the VCF's, OFF 33 67 100 120 %) | V1 WAVE (TRI SAW PULSE SQUARE), V2 WAVE (SINE SAW
 *            PULSE NOISE), V2 MODE (NORMAL, SYNC: VCO-2 restarts with VCO-1, LOW FREQ: VCO-2 slow, apart from the keys,
 *            a second LFO for CROSS MOD) | MOD DEST (VCO MOD to both VCOs, VCO-1, VCO-2), PW MODE (the pulse width by
 *            hand, by the LFO, by ENV-1), 24 DB (the VCF's slope: 24 dB full, 12 dB the least), VCF ENV (the VCF's envelope:
 *            ENV-2, ENV-1, ENV-1 inverted, ENV-2 with ENV-1 inverted for VCO MOD) | VCF LFO (the LFO to the cutoff:
 *            OFF and four depths), LFO WAVE (SINE SAW SQUARE S&H), LFO DLY (OFF 0.25 s 1 s 2.5 s) | ASSIGN (the
 *            keys' mode: POLY, UNISON: the eight voices on one note, detuned, SOLO: one voice), GLIDE (OFF FAST MID
 *            SLOW) | (TAP: the framework's)
 *   SEQ      VIBRATO on / off (VCO MOD LFO at least 12: about a third of a semitone) */
#include "yei_panels_common.h"
#ifdef ENGI_JU8

/* one hue per synth (yei_panels_five.c): J-8 a light red */
#define YJ8_COL0 0xDB0Cu   /* #df6262 */
#define YJ8_COL1 0xEC71u   /* #e88d8d */
#define YJ8_COLFX 0xD1C7u   /* #d63838 */
#define YJ8_COLLFO 0xF618u   /* #f2c0c0 */
#define YJ8_PA 0xFF5050u         /* the synth's pads (on the LEDs a salmon, away from TAP's red) */

/* a pad that steps parameter id through st[0..n-1] (st[0] its OFF): from the step it is at, or nearest to, to the next,
 * round to OFF (so its light always moves on); says the step's name */
static void yj8_step(track_t *t, uint32_t id, const uint8_t *st, uint32_t n, const char *say, const char *const *nm)
{
    uint32_t i = (ypn_near(t->p[id], st, n) + 1u) % n;
    yei_put(t, id, st[i]);
    ui_say(say, nm[i]);
}
/* RANGE: 16' 8' 4' 2' (P_TRANS -12 0 +12 +24): the position 0..3 */
static uint32_t yj8_range(const track_t *t)
{
    int32_t r = t->p[P_TRANS];
    return r < -6 ? 0u : r < 6 ? 1u : r < 18 ? 2u : 3u;
}
static const uint8_t YJ8_FLFO[5] = {0, 24, 48, 80, 127}, YJ8_DLY[4] = {0, 76, 95, 108}, YJ8_GLI[4] = {0, 46, 64, 88},
                     YJ8_FSEL[4] = {0, 1, 3, 2}, YJ8_KEY[5] = {0, 35, 71, 106, 127};   /* (J8_FKEY: 106 an octave an octave) */

static void yj8_press(int p)
{
    track_t *t = TSEL;
    static const char *const W1[4] = {"TRIANGLE", "SAW", "PULSE", "SQUARE"}, *const W2[4] = {"SINE", "SAW", "PULSE", "NOISE"};
    static const char *const MD[3] = {"NORMAL", "SYNC", "LOW FREQ"}, *const DS[3] = {"VCO 1+2", "VCO-1", "VCO-2"};
    static const char *const PM[3] = {"LFO", "MANUAL", "ENV-1"};
    static const char *const VE[4] = {"ENV-2", "ENV-1", "ENV-2, E1 INV", "ENV-1 INV"};
    static const char *const FL[5] = {"OFF", "1", "2", "3", "4"}, *const KF[5] = {"OFF", "33 %", "67 %", "100 %", "120 %"};
    static const char *const DL[4] = {"OFF", "0.25 S", "1 S", "2.5 S"}, *const GL[4] = {"OFF", "FAST", "MID", "SLOW"};
    static const char *const RG[4] = {"16'", "8'", "4'", "2'"};
    int32_t v;
    uint32_t i;
    switch (p) {
    case 0:
        ypn_chorus(t);
        break;
    case 1:                                         /* RANGE: VCO-1's, 16' 8' 4' 2' (the other synths': 32' .. 4') */
        i = (yj8_range(t) + 1u) & 3u;
        yei_put(t, P_TRANS, (int32_t)i * 12 - 12);
        ui_say("RANGE ", RG[i]);
        break;
    case 2:                                         /* KEY FOLLOW: how far the VCF's cutoff goes up with the keys */
        yj8_step(t, J8_FKEY, YJ8_KEY, 5, "KEY FOLLOW ", KF);
        break;
    case 3:
        v = ((t->p[J8_WAV1] & 3) + 1) & 3;
        yei_put(t, J8_WAV1, v);
        ui_say("VCO-1 ", W1[v]);
        break;
    case 4:
        v = ((t->p[J8_WAV2] & 3) + 1) & 3;
        yei_put(t, J8_WAV2, v);
        ui_say("VCO-2 ", W2[v]);
        break;
    case 5:
        v = ((uint32_t)t->p[J8_V2MD] % 3u + 1u) % 3u;
        yei_put(t, J8_V2MD, v);
        ui_say("VCO-2 ", MD[v]);
        break;
    case 6:
        v = ((uint32_t)t->p[J8_DEST] % 3u + 1u) % 3u;
        yei_put(t, J8_DEST, v);
        ui_say("VCO MOD ", DS[v]);
        break;
    case 7:                                         /* MAN -> LFO -> ENV-1 (the engine's 1 0 2) */
        v = (uint32_t)t->p[J8_PWMD] % 3u;
        v = v == 1 ? 0 : v == 0 ? 2 : 1;
        yei_put(t, J8_PWMD, v);
        ui_say("PW ", PM[v]);
        break;
    case 8:
        yei_put(t, J8_SLOPE, t->p[J8_SLOPE] ? 0 : 127);
        ui_say("VCF ", t->p[J8_SLOPE] ? "24 DB" : "12 DB");
        break;
    case 9:                                         /* ENV-2 -> ENV-1 -> ENV-1 inverted -> ENV-2 (ENV-1 inverted) */
        for (i = 0; i < 3u && YJ8_FSEL[i] != (t->p[J8_FSEL] & 3); i++)
            ;
        v = YJ8_FSEL[(i + 1u) & 3u];
        yei_put(t, J8_FSEL, v);
        ui_say("VCF ", VE[v]);
        break;
    case 10:
        yj8_step(t, J8_FLFO, YJ8_FLFO, 5, "VCF LFO ", FL);
        break;
    case 11:
        ypn_lwave(t);
        break;
    case 12:
        yj8_step(t, P_LFADE, YJ8_DLY, 4, "LFO DELAY ", DL);
        break;
    case 13:                                        /* ASSIGN: POLY -> UNISON -> SOLO (LEGATO, from elsewhere: a SOLO) */
        v = t->p[P_VOICE] == V_POLY ? V_UNISON : t->p[P_VOICE] == V_UNISON ? V_MONO : V_POLY;
        yei_put(t, P_VOICE, v);
        ui_say("ASSIGN ", v == V_POLY ? "POLY" : v == V_UNISON ? "UNISON" : "SOLO");
        break;
    case 14:
        yj8_step(t, P_GLIDE, YJ8_GLI, 4, "GLIDE ", GL);
        break;
    default:
        break;
    }
}

/* the lights: each pad's options in the order it steps them, an OFF among them dark */
static int yj8_lit(int p)
{
    static const uint8_t PW[3] = {1, 0, 2}, VE[4] = {0, 1, 3, 2};   /* (the engine's codes -> the pad's order) */
    const track_t *t = TSEL;
    switch (p) {
    case 0: return t->p[P_CHOR] != 0;
    case 1: return ypn_step(yj8_range(t), 4);
    case 2: return ypn_off_step(ypn_near(t->p[J8_FKEY], YJ8_KEY, 5), 5);
    case 3: return ypn_step((uint32_t)t->p[J8_WAV1] & 3u, 4);
    case 4: return ypn_step((uint32_t)t->p[J8_WAV2] & 3u, 4);
    case 5: return ypn_step((uint32_t)t->p[J8_V2MD] % 3u, 3);
    case 6: return ypn_step((uint32_t)t->p[J8_DEST] % 3u, 3);
    case 7: return ypn_step(PW[(uint32_t)t->p[J8_PWMD] % 3u], 3);
    case 8: return ypn_step(t->p[J8_SLOPE] != 0, 2);
    case 9: return ypn_step(VE[t->p[J8_FSEL] & 3], 4);
    case 10: return ypn_off_step(ypn_near(t->p[J8_FLFO], YJ8_FLFO, 5), 5);
    case 11: return ypn_lwave_lit(t);
    case 12: return ypn_off_step(ypn_near(t->p[P_LFADE], YJ8_DLY, 4), 4);
    case 13: return ypn_step(t->p[P_VOICE] == V_POLY ? 0u : t->p[P_VOICE] == V_UNISON ? 1u : 2u, 3);
    case 14: return ypn_off_step(ypn_near(t->p[P_GLIDE], YJ8_GLI, 4), 4);
    default: return 0;
    }
}

static ypn_hold_t yj8_seq1;
static void yj8_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    ypn_momentary(&yj8_seq1, t, J8_VLFO, ypn_more(t->p[J8_VLFO], 12), held, "VIBRATO ");
}

/* (0.7, JJ) the pads of several options: the one chosen as the label (yei_panel.h opt) */
static const yei_opt_t yj8_opt[] = {{"RANGE", {"RNG 16'", "RNG 8'", "RNG 4'", "RNG 2'"}}, {"KEY FOLLOW", {"KEY 33", "KEY 67", "KEY 100", "KEY 120"}}, {"V1 WAVE", {"V1 TRI", "V1 SAW", "V1 PLS", "V1 SQR"}}, {"V2 WAVE", {"V2 SIN", "V2 SAW", "V2 PLS", "V2 NOI"}}, {"V2 MODE", {"V2 NRM", "V2 SYN", "V2 LOW"}}, {"MOD DEST", {"MOD 1+2", "MOD V1", "MOD V2"}}, {"PW MODE", {"PW MAN", "PW LFO", "PW E1"}}, {"24 DB", {"12 DB", "24 DB"}}, {"VCF ENV", {"VCF E2", "VCF E1", "VCF E1-", "VCF E2-"}}, {"VCF LFO", {"VLFO 1", "VLFO 2", "VLFO 3", "VLFO 4"}}, {"LFO WAVE", {"LFO SIN", "LFO SAW", "LFO SQR", "LFO S&H"}}, {"LFO DLY", {"DLY .25", "DLY 1S", "DLY 2.5"}}, {"ASSIGN", {"POLY", "UNI", "SOLO"}}, {"GLIDE", {"GLID FAST", "GLID MID", "GLID SLO"}}, {0}};
/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t YJ8_KS_0[] = {{"LFO", 0, 0}, {"VCO MODULATOR", 1, 3}, {"VCO-1", 4, 4}, {"VCO-2", 5, 6}, {"MIX", 7, 7}, {0}};
static const yei_psec_t YJ8_KS_1[] = {{"HPF", 0, 0}, {"VCF", 1, 3}, {"ENV-1", 4, 7}, {0}};
static const yei_psec_t YJ8_KS_FX[] = {{"TEMPO", 0, 0}, {"SOUND", 1, 1}, {"REVERB", 2, 3}, {"DELAY", 4, 6}, {"OUTPUT", 7, 7}, {0}};
static const char *const YJ8_DIAL[YEI_NPG][8] = {
    {"RATE", "LFO", "ENV", "WIDTH", "X-MOD", "TUNE", "FINE", "1 - 2"},
    {"HPF", "CUTOFF", "RESO", "ENV", "ATTACK", "DECAY", "SUST", "RELEASE"},
    {"BPM", "VINTAGE", "TIME", "LEVEL", "TYPE", "TIME", "LEVEL", "LEVEL"}};
const yei_panel_t YEI_PJ8 = {
    .tint = {{0xFF5080, 0xFF8150}, {0xFF5080, 0xFF5050, 0xFF8150}, {0xFF5080, 0xFF505F, 0xFF5F50, 0xFF8150}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .opt = yj8_opt,
    .engi = ENGI_JU8,
    .logo = "J-8",
    .model = "8",
    .band = 0xA1A6u,   /* #a43737 */
    .band2 = 0x2061u,   /* #240c0c: the band at 22 % */
    .seg = 0xDB0Cu,   /* #df6262: the preset number, the bars' colour */
    .pg = {
        {"VCO", YJ8_COL0, {{"RTE", "LFO RATE", P_LRATE, 0, YJ8_COLLFO}, {"LFO", "VCO MOD LFO", J8_VLFO, 0, YJ8_COLLFO},
            {"ENV", "VCO MOD ENV-1", J8_VENV, 0, 0}, {"PW", "PULSE WIDTH", J8_PW, 0, 0},
            {"XMD", "CROSS MOD", J8_XMOD, 0, 0}, {"TN2", "VCO-2 TUNE", J8_TUN2, 3, 0},
            {"FIN", "VCO-2 FINE", J8_FINE, 3, 0}, {"MIX", "SOURCE MIX", J8_MIX, 0, 0}}},
        {"VCF", YJ8_COL1, {{"HPF", "HPF", J8_HPF, 0, 0}, {"CUT", "CUTOFF", J8_CUT, 0, 0},
            {"RES", "RESONANCE", J8_RES, 0, 0}, {"ENV", "VCF ENV", J8_FENV, 0, 0},
            {"A1", "ENV-1 ATTACK", J8_E1A, 0, 0}, {"D1", "ENV-1 DECAY", J8_E1D, 0, 0},
            {"S1", "ENV-1 SUSTAIN", J8_E1S, 0, 0}, {"R1", "ENV-1 RELEASE", J8_E1R, 0, 0}}},
        YEI_FX_PAGE_INS(YJ8_COLFX),
    },
    .pad = {
        {"CHORUS", YJ8_PA, "CHO"}, {"RANGE", YJ8_PA, "RNG"}, {"KEY FOLLOW", YJ8_PA, "KEY FLW"}, {"V1 WAVE", YJ8_PA, "V1 WAV"},
        {"V2 WAVE", YJ8_PA, "V2 WAV"}, {"V2 MODE", YJ8_PA, "V2 MD"}, {"MOD DEST", YJ8_PA, "MOD DST"}, {"PW MODE", YJ8_PA, "PW MD"},
        {"24 DB", YJ8_PA},
        {"VCF ENV", YJ8_PA}, {"VCF LFO", YJ8_PA}, {"LFO WAVE", YJ8_PA}, {"LFO DLY", YJ8_PA}, {"ASSIGN", YJ8_PA, "ASG"},
        {"GLIDE", YJ8_PA, "GLID"}, YEI_PAD_FREE,
    },
    .pad_press = yj8_press,
    .pad_lit = yj8_lit,
    .seq_btn = yj8_seq,
    .seq_name = {"VIBRATO"},
    .ksec = {YJ8_KS_0, YJ8_KS_1, YJ8_KS_FX},
    .kdial = YJ8_DIAL,
};
#endif /* ENGI_JU8 */
