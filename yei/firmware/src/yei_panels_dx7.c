/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* LIVEnPERF Yei Edition: J-DX7's panel (a six-operator FM synth in the spirit of the mid-80s digital ones; FM6,
 * eng_fm6.c, engine 12: Felucca's FM6 (je_dx7.c) around the msfa core of Dexed, Apache-2.0; the Yei's own patches and
 * presets, yei_dx7_patches.h), on the panel framework (yei_panel.h). A preset is a whole six-operator patch; the panel
 * plays it through macros (eng_fm6.c fm6_sync), as an FM synth with eight knobs is played, not programmed:
 *   K1..K8   FM:   ALGORITHM (1..32: how the six operators are wired), FEEDBACK (0..7), TIMBRE (the level of every
 *                  modulator: darker .. brighter, 0 = the patch's), MOD RATIO (the modulators' ratio: + / - whole
 *                  steps, another family of partials), MOD TIME (the modulators' envelopes: - shorter, + longer: how
 *                  fast the brightness dies), VEL SENS (added to every operator's velocity sensitivity), DETUNE (the
 *                  carriers apart), GLIDE
 *            LFO:  TREMOLO (LFO > AMP: pad 15's depth), UNI DETUNE (UNISON's), TUNE (global), VIBRATO (the LFO to the
 *                  pitch, in cents: LFO > SHP, eng_fm6.c), LFO SPEED, LFO DELAY, LFO > TIMBRE (a wah of the brightness),
 *                  SPREAD. (0.6.3, JJ: ATTACK DECAY RELEASE were here, the faders' own values, and CHORUS, FX fader 4's)
 *            the faders: the carriers' envelopes from the patch's own: ATTACK 0 = the patch's, up: slower; DECAY and
 *                  RELEASE 5.0 = the patch's, below shorter, above longer
 *            FX:   J-106's with INSERT first
 *   PADS     MOD TIME (0.6: FM K5's: SHORT, the brightness dies at once -> NORMAL, the sound's own -> LONG, it stays. Not
 *            FEEDBACK, FM K2's: heard on 10 of the 64 presets only) RANGE VIBRATO (0.6; SEQ PLAY up to 0.5: LFO > SHP on / off,
 *            LFO K4's depth kept) | OP 1 .. OP 6: each operator on / off (P_ED_FX's bits; the message says CARRIER or
 *            MODULATOR) | VOICE (0.6.3: POLY, MONO, UNISON) | LFO TRIG | GLIDE (on /
 *            off, the time on FM K8 kept) | CHORUS (on / off, the amount, FX fader 4, kept) | LFO WAVE | TREMOLO (LFO >
 *            AMP on / off) | (TAP: the framework's)
 *   SEQ      BRIGHT: TIMBRE up (the modulators about 8 dB louder), a switch
 *   the mod wheel: vibrato (eng_fm6.c); velocity: the synth's VELOCITY curve (yei_velo.h) into the patch's own
 *   sensitivities (level and brightness) */
#include "yei_panels_common.h"

/* one hue per synth: mint green, every page the same tone (as the others: the LFO knobs
 * paler) */
#define YDX_COL0 0x5EB4u    /* #5ed4a1 */
#define YDX_COL1 YDX_COL0
#define YDX_COLFX YDX_COL0
#define YDX_COLLFO 0xB77Au  /* #b6ecd5 */
#define YDX_PA 0x00FFA0u          /* the synth's pads (0.6: 0x50FFB4 on the LEDs was nearly white) */
#define YDX_CHO_DEF 40
#define YDX_TRM_DEF 40
#define YDX_BRIGHT 14             /* SEQ: TIMBRE + 14 (about 8 dB of modulator level) */
#define YDX_VIB 8                 /* VIBRATO with no depth kept: LFO > SHP 8 = 24 cents */

static ypn_keep_t ydx_cho, ydx_trm, ydx_vib;
static ypn_keep_t ydx_mtm;                /* MOD TIME: the sound's own + 100 */

/* MOD TIME's position: 0 SHORT, 1 the sound's own, 2 LONG */
static uint32_t ydx_mt(const track_t *t) { return t->p[P_E4] <= -32 ? 0u : t->p[P_E4] >= 32 ? 2u : 1u; }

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
    if (ypn_common_pad(t, p, 10))
        return;
    if (p >= 3 && p <= 8) {                     /* OP 1 .. OP 6 on / off */
        static const char *const N[6] = {"OP 1 ", "OP 2 ", "OP 3 ", "OP 4 ", "OP 5 ", "OP 6 "};
        int32_t off = (t->p[P_ED_FX] & 63) ^ (1 << (p - 3));
        yei_put(t, P_ED_FX, off);
        ui_say(N[p - 3], (off >> (p - 3)) & 1 ? "OFF" : ydx_op(t, p - 2) == 1 ? "CARRIER" : "MODUL");
        return;
    }
    switch (p) {
    case 0: {
        static const char *const MT[3] = {"SHORT", "NORMAL", "LONG"};
        uint32_t k = ydx_mt(t);
        if (k == 1u)
            ypn_keep(&ydx_mtm, (int16_t)(t->p[P_E4] + 100));
        k = (k + 1u) % 3u;
        yei_put(t, P_E4, k == 0u ? -64 : k == 2u ? 63 : ypn_kept(&ydx_mtm, 100) - 100);
        ui_say("MOD TIME ", MT[k]);
        break;
    }
    case 2: ypn_switch(t, P_LD_SHP, &ydx_vib, YDX_VIB, "VIBRATO "); break;
    case 9: ypn_voice(t); break;                /* POLY, MONO, UNISON */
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
    int c = ypn_common_lit(t, p, 10);
    if (c >= 0)
        return c;
    if (p >= 3 && p <= 8)
        return ydx_op(t, p - 2) != 0;               /* (on / off: a modulator as bright as a carrier since 0.6) */
    switch (p) {
    case 0: return ypn_step(ydx_mt(t), 3);
    case 2: return t->p[P_LD_SHP] != 0;
    case 9: return ypn_voice_lit(t);
    case 11: return t->p[P_GLIDE] != 0;
    case 12: return t->p[P_CHOR] != 0;
    case 13: return ypn_lwave_lit(t);
    case 14: return t->p[P_LD_AMP] != 0;
    default: return 0;
    }
}

static ypn_hold_t ydx_seq_h;
static void ydx_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    ypn_glide_next = 1;                         /* (a continuous value: there in ~25 ms, no jump on a sounding note) */
    ypn_momentary(&ydx_seq_h, t, P_E2, clamp(t->p[P_E2] + YDX_BRIGHT, -64, 63), held, "BRIGHT ");
}

/* (0.7, JJ) the pads of several options: the one chosen as the label (yei_panel.h opt) */
static const yei_opt_t ydx_opt[] = {{"RANGE", {"RANGE 32'", "RANGE 16'", "RANGE 8'", "RANGE 4'"}}, {"VOICE", {"POLY", "MONO", "UNISON"}}, {"LFO WAVE", {"LFO SINE", "LFO SAW", "LFO SQUARE", "LFO S/H"}}, {"LFO TRIG", {"TRIG ON", "TRIG OFF"}}, {"MOD TIME", {"MOD SHORT", "MOD NORMAL", "MOD LONG"}}, {0}};
/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t YDX_KS_0[] = {{"ALGORITHM", 0, 1}, {"OSCILLATOR", 2, 3, 1}, {"MODULATORS", 4, 6, 2}, {"PORTAMENTO", 7, 7, 1}, {0}};
static const yei_psec_t YDX_KS_1[] = {{"LFO", 0, 4}, {"EXTRA", 5, 7, 1}, {0}};
static const yei_psec_t YDX_KS_FX[] = {{"SOUND", 0, 0}, {"REVERB", 1, 2, 2}, {"ECHO", 3, 6, 1}, {"OUTPUT", 7, 7}, {0}};
/* the LFO's SPEED and DELAY as the original counts them, 0 .. 99 */
static int ydx_kshow(const track_t *t, uint32_t id, char *v)
{
    int32_t x;
    if (id != P_LRATE && id != P_LFADE)
        return -1;
    x = jr_target(t, id);
    fmt_int(v, (x * 99 + 63) / 127);
    return (int)(x * 100 / 127);
}
static const char *const YDX_DIAL[YEI_NPG][8] = {
    {"NUMBER", "FEEDBACK", "RATIO", "DETUNE", "LEVEL", "TIME", "VELOCITY", "TIME"},
    {"SPEED", "DELAY", "PMD", "AMD", "TIMBRE", "UNISON", "SPREAD", "TUNE"},
    {"VINTAGE", "TIME", "LEVEL", "HEADS", "TIME", "REPEAT", "LEVEL", "LEVEL"}};
const yei_panel_t YEI_PDX7 = {
    .tint = {{0x00D9C6, 0x24FF63}, {0x00D9C6, 0x00FFA0, 0x24FF63}, {0x00D9C6, 0x00F2AD, 0x0DFF8B, 0x24FF63}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .opt = ydx_opt,
    .engi = ENGI_FM6,
    .logo = "J-DX7",
    .model = "DX7",
    .band = 0x2308u,   /* #206141 */
    .band2 = 0x0903u,   /* #0c2118: the band at 22 % */
    .seg = 0x5EB4u,     /* #5ed4a1: the preset number, the bars' colour */
    .pg = {
        {"FM", YDX_COL0, {{"ALG", "ALGORITHM", P_E0, 1, 0}, {"FB", "FEEDBACK", P_E1, 1, 0},
            {"RAT", "MOD RATIO", P_E3, 3, 0}, {"DTN", "DETUNE", P_E6, 0, 0},
            {"TMB", "TIMBRE", P_E2, 2, 0}, {"MTM", "MOD TIME", P_E4, 2, 0},
            {"VEL", "KEY VELOCITY SENS", P_E5, 3, 0}, {"GLI", "PORTAMENTO TIME", P_GLIDE, 0, 0}}},
        {"LFO", YDX_COL1, {{"SPD", "LFO SPEED", P_LRATE, 0, YDX_COLLFO}, {"DLY", "LFO DELAY", P_LFADE, 0, YDX_COLLFO},
            {"VIB", "LFO PMD", P_LD_SHP, 0, YDX_COLLFO}, {"TRM", "LFO AMD", P_LD_AMP, 0, YDX_COLLFO},
            {"MOD", "LFO > TIMBRE", P_LD_FLT, 0, YDX_COLLFO}, {"UNI", "UNI DETUNE", P_DETUNE, 0, 0},
            {"SPR", "SPREAD", P_SPRD, 0, 0}, {"TUN", "TUNE", YEI_K_TUNE, 2, 0}}},
        YEI_FX_PAGE_INS(YDX_COLFX),
    },
    .pad = {
        {"MOD TIME", YDX_PA, "MOD TIME"}, {"RANGE", YDX_PA, "RANGE"}, {"VIBRATO", YDX_PA, "VIBRATO"}, {"OP 1", YDX_PA, "OP 1"},
        {"OP 2", YDX_PA, "OP 2"}, {"OP 3", YDX_PA, "OP 3"}, {"OP 4", YDX_PA, "OP 4"}, {"OP 5", YDX_PA, "OP 5"},
        {"OP 6", YDX_PA, "OP 6"}, {"VOICE", YDX_PA, "VOICE"}, {"LFO TRIG", YDX_PA, "LFO TRIG"}, {"GLIDE", YDX_PA, "GLIDE"},
        {"CHORUS", YDX_PA, "CHORUS"}, {"LFO WAVE", YDX_PA, "LFO WAVE"}, {"TREMOLO", YDX_PA, "TREMOLO"}, YEI_PAD_FREE,
    },
    .kshow = ydx_kshow,
    .pad_press = ydx_press,
    .pad_lit = ydx_lit,
    .seq_btn = ydx_seq,
    .seq_name = {"BRIGHT"},
    .ksec = {YDX_KS_0, YDX_KS_1, YDX_KS_FX},
    .kdial = YDX_DIAL,
};
