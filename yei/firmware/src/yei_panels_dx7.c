/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* LIVEnPERF Yei Edition: J-DX7's panel (a six-operator FM synth in the spirit of the mid-80s digital ones; FM6,
 * eng_fm6.c, engine 12: Felucca's FM6 around fm6_core.c, the msfa core of Dexed, Apache-2.0; the Yei's own patches and
 * presets, yei_dx7_patches.h), on the panel framework (yei_panel.h). A preset is a whole six-operator patch; the panel
 * plays it through macros (eng_fm6.c fm6_sync), as an FM synth with eight knobs is played, not programmed:
 *   K1..K8   FM:   ALGORITHM (1..32: how the six operators are wired), FEEDBACK (0..7), TIMBRE (the level of every
 *                  modulator: darker .. brighter, 0 = the patch's), MOD RATIO (the modulators' ratio: + / - whole
 *                  steps, another family of partials), MOD TIME (the modulators' envelopes: - shorter, + longer: how
 *                  fast the brightness dies), VEL SENS (added to every operator's velocity sensitivity), DETUNE (the
 *                  carriers apart), GLIDE
 *            ENV:  ATTACK, DECAY, RELEASE (the carriers' envelopes from the patch's own: ATTACK 0 = the patch's, up:
 *                  slower; DECAY and RELEASE 5.0 = the patch's, below shorter, above longer; the four faders are the
 *                  same ATTACK DECAY SUSTAIN RELEASE), VIBRATO (the LFO to the pitch, in cents: LFO > SHP, eng_fm6.c),
 *                  LFO RATE, LFO DELAY, LFO > TIMBRE (a wah of the brightness), CHORUS (the send)
 *            FX:   J-106's, the preset's LEVEL first
 *   PADS     KNOBS RANGE (MANUAL: the framework's) | OP 1 .. OP 6: each operator on / off (bright: a carrier of the
 *            algorithm, half: a modulator, dark: off; P_ED_FX's bits) | MONO (POLY <-> LEGATO) | UNISON | GLIDE (on /
 *            off, the time on FM K8 kept) | CHORUS (on / off, the amount on ENV K8 kept) | LFO WAVE | TREMOLO (LFO >
 *            AMP on / off) | (SYNTH: the framework's)
 *   SEQ      BRIGHT: TIMBRE up (the modulators about 8 dB louder), a switch
 *   SEQ PLAY VIBRATO: the LFO to the pitch (24 cents, or the preset's if it has more), a switch (0.6: SEQ PLAY changes
 *            the synth and no longer calls a panel's switch; kept as the other panels keep theirs)
 *   the mod wheel: vibrato (eng_fm6.c); velocity: the synth's VELOCITY curve (yei_velo.h) into the patch's own
 *   sensitivities (level and brightness) */
#include "yei_panels_common.h"

/* one hue per synth: mint green (#50FFB4), each page a shade of it (as the others: the bars, lighter, FX darker, the
 * LFO knobs paler) */
#define YDX_COL0 0x5EB4u    /* #5ed4a1 */
#define YDX_COL1 0x86F7u    /* #86dfb9 */
#define YDX_COLFX 0x3651u   /* #36c98a */
#define YDX_COLLFO 0xB77Au  /* #b6ecd5 */
#define YDX_PA 0x50FFB4u          /* the synth's pads full, the modulation light */
#define YDX_PL 0xB4FFDCu
#define YDX_PC 0x26FFA0u          /* (the FX page's KNOBS colour) */
#define YDX_CHO_DEF 40
#define YDX_TRM_DEF 40
#define YDX_BRIGHT 14             /* SEQ: TIMBRE + 14 (about 8 dB of modulator level) */
#define YDX_VIB 8                 /* SEQ PLAY: LFO > SHP 8 = 24 cents */

static ypn_keep_t ydx_cho, ydx_trm;

/* operator n (1..6) of the selected track: 0 off, 1 a carrier of its algorithm, 2 a modulator */
static int ydx_op(const track_t *t, int n)
{
    uint32_t car = fm6_carriers((uint32_t)clamp(t->p[P_E0], 1, 32) - 1u);
    if (((uint32_t)t->p[P_ED_FX] >> (n - 1)) & 1u)
        return 0;
    return (car >> (6 - n)) & 1u ? 1 : 2;
}

static void ydx_press(int p)
{
    track_t *t = TSEL;
    if (ypn_common_pad(t, p, -1))
        return;
    if (p >= 3 && p <= 8) {                     /* OP 1 .. OP 6 on / off */
        static const char *const N[6] = {"OP 1 ", "OP 2 ", "OP 3 ", "OP 4 ", "OP 5 ", "OP 6 "};
        int32_t off = (t->p[P_ED_FX] & 63) ^ (1 << (p - 3));
        yei_put(t, P_ED_FX, off);
        ui_say(N[p - 3], (off >> (p - 3)) & 1 ? "OFF" : ydx_op(t, p - 2) == 1 ? "ON CARRIER" : "ON MODULATOR");
        return;
    }
    switch (p) {
    case 9:                                     /* MONO: POLY (or UNISON) <-> LEGATO */
        yei_put(t, P_VOICE, t->p[P_VOICE] == V_LEGATO ? V_POLY : V_LEGATO);
        ui_say("MONO ", t->p[P_VOICE] == V_LEGATO ? "ON" : "OFF");
        break;
    case 10: ypn_unison(t); break;
    case 11: ypn_glide(t); break;
    case 12: ypn_switch(t, P_CHOR, &ydx_cho, YDX_CHO_DEF, "CHORUS "); break;
    case 13: ypn_lwave(t); break;
    case 14: ypn_switch(t, P_LD_AMP, &ydx_trm, YDX_TRM_DEF, "TREMOLO "); break;
    default: break;
    }
}

static int ydx_lit(int p)
{
    const track_t *t = TSEL;
    int c = ypn_common_lit(t, p, -1);
    if (c >= 0)
        return c;
    if (p >= 3 && p <= 8) {
        static const uint8_t L[3] = {0, 1, 45};  /* off, carrier (full), modulator (45 %) */
        return L[ydx_op(t, p - 2)];
    }
    switch (p) {
    case 9: return t->p[P_VOICE] == V_LEGATO;
    case 10: return t->p[P_VOICE] == V_UNISON;
    case 11: return t->p[P_GLIDE] != 0;
    case 12: return t->p[P_CHOR] != 0;
    case 13: return ypn_lwave_lit(t);
    case 14: return t->p[P_LD_AMP] != 0;
    default: return 0;
    }
}

static ypn_hold_t ydx_seq_h[2];
static void ydx_seq(int which, int held)
{
    track_t *t = TSEL;
    if (which == 0) {
        ypn_glide_next = 1;                     /* (a continuous value: there in ~25 ms, no jump on a sounding note) */
        ypn_momentary(&ydx_seq_h[0], t, P_E2, clamp(t->p[P_E2] + YDX_BRIGHT, -64, 63), held, "BRIGHT ");
    } else
        ypn_momentary(&ydx_seq_h[1], t, P_LD_SHP, ypn_more(t->p[P_LD_SHP], YDX_VIB), held, "VIBRATO ");
}

const yei_panel_t YEI_PDX7 = {
    .engi = ENGI_FM6,
    .logo = "J-DX7",
    .model = "DX7",
    .band = 0x3CCDu,    /* #3a986f */
    .band2 = 0x0903u,   /* #0c2118: the band at 22 % */
    .seg = 0x5EB4u,     /* #5ed4a1: the preset number, the bars' colour */
    .pg = {
        {"FM", YDX_COL0, {{"ALG", "ALGORITHM", P_E0, 1, 0}, {"FB", "FEEDBACK", P_E1, 1, 0},
                          {"TMB", "TIMBRE", P_E2, 2, 0}, {"RAT", "MOD RATIO", P_E3, 3, 0},
                          {"MTM", "MOD TIME", P_E4, 2, 0}, {"VEL", "VEL SENS", P_E5, 3, 0},
                          {"DTN", "DETUNE", P_E6, 0, 0}, {"GLI", "GLIDE", P_GLIDE, 0, 0}}, YDX_PA},
        {"ENV", YDX_COL1, {{"ATK", "ATTACK", P_ATK, 0, 0}, {"DEC", "DECAY", P_DEC, 0, 0},
                           {"REL", "RELEASE", P_REL, 0, 0}, {"VIB", "VIBRATO", P_LD_SHP, 0, YDX_COLLFO},
                           {"RTE", "LFO RATE", P_LRATE, 0, YDX_COLLFO}, {"DLY", "LFO DELAY", P_LFADE, 0, YDX_COLLFO},
                           {"MOD", "LFO > TIMBRE", P_LD_FLT, 0, YDX_COLLFO}, {"CHO", "CHORUS", P_CHOR, 0, 0}}, YDX_PL},
        YEI_FX_PAGE_LVL(YDX_COLFX, YDX_PC),
    },
    .pad = {
        {"KNOBS", YEI_PAD_PERF, "KNOB"}, {"RANGE", YEI_PAD_PERF, "RNG"}, YEI_PAD_FREE, {"OP 1", YDX_PA, "OP1"},
        {"OP 2", YDX_PA, "OP2"}, {"OP 3", YDX_PA, "OP3"}, {"OP 4", YDX_PA, "OP4"}, {"OP 5", YDX_PA, "OP5"},
        {"OP 6", YDX_PA, "OP6"}, {"MONO", YDX_PL}, {"UNISON", YDX_PL, "UNI"}, {"GLIDE", YDX_PL, "GLID"},
        {"CHORUS", YDX_PL, "CHO"}, {"LFO WAVE", YDX_PL}, {"TREMOLO", YDX_PL, "TREM"}, YEI_PAD_FREE,
    },
    .pad_press = ydx_press,
    .pad_lit = ydx_lit,
    .seq_btn = ydx_seq,
    .seq_name = {"BRIGHT", "VIBRATO"},
};
