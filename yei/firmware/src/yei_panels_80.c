/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-C80's panel (inspired by a classic 1977 eight-voice polysynth; DUAL, eng_dual.c, engine 16), its two
 * channels as the original's panel has them (its service manual's drawing; UX), on the panel framework (yei_panel.h).
 *   Ch II    pad 15 of both pages: the channel the pages VCO, VCF and VCA, the faders, FEET, the waves and the tones are of;
 *            dark I, lit II. Not the sound's: any load shows I
 *   K1..K8   MAIN:    MIX, BRILLIANCE, RESONANCE (all the filters'), PITCH BEND (each note up to its pitch) | SUB OSCILLATOR:
 *                     SPEED, VCO, VCF, VCA
 *            VCO:     the pulse's SPEED, PWM, PW, NOISE | HPF, its RESONANCE, LPF, its RESONANCE
 *            VCF:     its envelope: INITIAL LEVEL (down), ATTACK LEVEL, ATTACK DECAY RELEASE
 *            VCA:     VCF LEVEL, SINE, LEVEL | TOUCH: INITIAL (the velocity) to BRILLIANCE and LEVEL, AFTER to both
 *            MOD:     RING MODULATOR: ATTACK DECAY DEPTH SPEED MODULATION | DETUNE II, PORTAMENTO, the ensemble's SPEED
 *            KEYS:    TOUCH to the SUB OSCILLATOR's SPEED, VCO, VCF | SUSTAIN's TIME | KEYBOARD CONTROL: BRILLIANCE LOW and
 *                     HIGH, LEVEL LOW and HIGH, -5 .. +5
 *            FX:      as every synth's; the faders' fourth there the ensemble's DEPTH
 *   PADS 1   FEET (six) | pulse, saw (each on / off) | SUB OSCILLATOR's wave: sine, saw down, saw up, square, noise |
 *            GLISSANDO (off: PORTAMENTO), SUSTAIN II (off: I)
 *   PADS 2   the TONE SELECTOR, the channel's 11 tones and PANEL: lit by itself once a value of the channel is moved, pressed
 *            it brings back what the channel had before a tone was taken | TREMOLO, CHORUS
 *   SEQ      TOUCH, a switch: full pressure */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, the same tone on every page (JJ, 25-Dec;
 * the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define Y80_COL0 0xB3F8u   /* #b77fc4 */
#define Y80_COLFX Y80_COL0
#define Y80_COLLFO 0xE67Cu   /* #e2cce7 */
#define Y80_PA 0xCF00FFu         /* the synth's pads */
#define Y80_K(x) (YEI_K_OWN0 + (x))    /* the channel's value x (je_c80b.c C8_PSPD ..) */

enum { Y8_FT0, Y8_PLS = 6, Y8_SAW, Y8_L0, Y8_GLS = 13, Y8_CH, Y8_SUS, Y8_T0, Y8_PNL = 27, Y8_TRM, Y8_CHO, Y8_CH2 };

static uint32_t y80_gen;               /* the load the channel shown was chosen after, + 1 */
static uint8_t y80_c;
static uint32_t y80_ch(void) { return y80_gen == jr_load_gen + 1u ? y80_c : 0u; }
static struct { uint32_t gen; int16_t v[C8_NV]; } y80_pnl[2];    /* PANEL: a channel's own values, from before a tone */

static int32_t y80_feet(const track_t *t, uint32_t k) { return (k ? t->p[C8_FEET] / 6 : t->p[C8_FEET]) % 6; }
static int y80_lit(int p)
{
    const track_t *t = TSEL;
    uint32_t k = y80_ch();
    int32_t n;
    if (p < Y8_PLS)
        return y80_feet(t, k) == p;
    if (p >= Y8_L0 && p < Y8_L0 + 5) {
        static const uint8_t W[5] = {0, 1, 2, 3, 4};   /* (N_LWAVE; 1, the triangle's place: J-C80's saw down, voice.c lfo_wave) */
        return t->p[P_LWAVE] == W[p - Y8_L0];
    }
    if (p >= Y8_T0 && p <= Y8_PNL) {
        n = c8_tone_of(t->p, k);
        return n < 0 ? p == Y8_PNL : p == Y8_T0 + n;
    }
    switch (p) {
    case Y8_PLS: return t->p[C8_V(k, C8_WAV)] >> 1 & 1;
    case Y8_SAW: return t->p[C8_V(k, C8_WAV)] & 1;
    /* (a channel, a lever's two ends: a name each, always lit, the pad says the one chosen: JJ) */
    case Y8_CH: case Y8_CH2: return ypn_step(k != 0, 2);
    case Y8_TRM: return (t->p[C8_CHO] & 3) == 2;
    case Y8_CHO: return (t->p[C8_CHO] & 3) == 1;
    case Y8_GLS: return ypn_step(t->p[C8_CHO] >> 2 & 1, 2);
    case Y8_SUS: return ypn_step(t->p[C8_CHO] >> 3 & 1, 2);
    default: return 0;
    }
}

static void y80_press(int p)
{
    static const char *const FN[6] = {"16'", "8'", "5 1/3'", "4'", "2 2/3'", "2'"},
        *const LN[5] = {"SINE", "SAW DOWN", "SAW UP", "SQUARE", "NOISE"};
    static const uint8_t W[5] = {0, 1, 2, 3, 4};
    track_t *t = TSEL;
    uint32_t k = y80_ch(), i;
    int32_t a = y80_feet(t, 0), b = y80_feet(t, 1);
    const char *c = k ? "II " : "I ";
    if (p < Y8_PLS) {
        yei_put(t, C8_FEET, k ? a + 6 * p : p + 6 * b);
        ui_say(c, FN[p]);
    } else if (p == Y8_PLS || p == Y8_SAW) {
        yei_put(t, C8_V(k, C8_WAV), t->p[C8_V(k, C8_WAV)] ^ (p == Y8_PLS ? 2 : 1));
        ui_say(p == Y8_PLS ? "PULSE " : "SAW ", y80_lit(p) ? "ON" : "OFF");
    } else if (p >= Y8_L0 && p < Y8_L0 + 5) {
        yei_put(t, P_LWAVE, W[p - Y8_L0]);
        ui_say("SUB OSC ", LN[p - Y8_L0]);
    } else if (p == Y8_CH || p == Y8_CH2) {
        y80_c = !k, y80_gen = jr_load_gen + 1u;
        ui_two("CHANNEL ", "I", "II", !k);
    } else if (p == Y8_TRM || p == Y8_CHO) {
        yei_put(t, C8_CHO, (t->p[C8_CHO] & 12) | (y80_lit(p) ? 0 : p == Y8_CHO ? 1 : 2));
        ui_say(p == Y8_CHO ? "CHORUS " : "TREMOLO ", y80_lit(p) ? "ON" : "OFF");
    } else if (p == Y8_GLS || p == Y8_SUS) {
        yei_put(t, C8_CHO, t->p[C8_CHO] ^ (p == Y8_GLS ? 4 : 8));
        if (p == Y8_GLS)
            ui_two("", "PORTAM", "GLISS", t->p[C8_CHO] >> 2 & 1);
        else
            ui_two("SUSTAIN ", "I", "II", t->p[C8_CHO] >> 3 & 1);
    } else if (p == Y8_PNL) {
        if (c8_tone_of(t->p, k) < 0)
            return;
        if (y80_pnl[k].gen != jr_load_gen + 1u) {
            ui_message("TURN A KNOB");
            return;
        }
        for (i = 0; i < C8_NV; i++)
            if (i != C8_R)                          /* (RELEASE: the SUSTAIN lever, no tone's: QA Y96-1) */
                yei_put(t, C8_V(k, i), y80_pnl[k].v[i]);
        ui_say(c, "PANEL");
    } else if (p >= Y8_T0 && p < Y8_PNL) {
        if (c8_tone_of(t->p, k) < 0) {                 /* (PANEL's: kept, its pad brings them back) */
            for (i = 0; i < C8_NV; i++)
                y80_pnl[k].v[i] = t->p[C8_V(k, i)];
            y80_pnl[k].gen = jr_load_gen + 1u;
        }
        for (i = 0; i < C8_NV; i++)
            if (i != C8_R)                          /* (RELEASE: the SUSTAIN lever, no tone's: QA Y96-1) */
                yei_put(t, C8_V(k, i), c8_tval(k, (uint32_t)(p - Y8_T0), i));
        ui_say(c, C8_TN[k][p - Y8_T0]);
    }
}

/* the channel's knobs */
static uint32_t y80_kparam(uint32_t id)
{
    return id >= Y80_K(0u) && id < Y80_K((uint32_t)C8_NV) ? C8_V(y80_ch(), id - Y80_K(0u)) : P_COUNT;
}
static int y80_kshow(const track_t *t, uint32_t id, char *v)
{
    uint32_t q = y80_kparam(id);
    int32_t x;
    if (id == C8_RM && t->p[id] == 0)                  /* (its own way down: OFF) */
        return str_cpy(v, "OFF", 24), 0;
    if (id == C8_KBL || id == C8_KBH || id == C8_KLL || id == C8_KLH) {     /* -5.0 .. +5.0 */
        x = t->p[id] - 64;
        if (x)
            *v++ = x < 0 ? '-' : '+';
        jr_fmt10(v, x < 0 ? -x : x, 0, x < 0 ? 128 : 126);
        return (int)(t->p[id] * 100 / 127);
    }
    if (id == C8_MIX)                                  /* (the lever between I and II: 0 in its middle, 10 one channel alone) */
        return ypn_ends(v, jr_target(t, id), "I ", "II ", "0.0");
    if (q == P_COUNT)
        return -1;
    x = t->p[q];
    if (id == Y80_K(C8_PW)) {                          /* (the original's 50 .. 90 %) */
        fmt_int(v, 50 + (x * 40 + 63) / 127);
        str_cpy(v + str_len(v), "%", 2);
        return (int)(x * 100 / 127);
    }
    if (id == Y80_K(C8_IL) || id == Y80_K(C8_AL)) {    /* (0 .. -5, 0 .. +5) */
        if (x)
            *v++ = id == Y80_K(C8_IL) ? '-' : '+';
        jr_fmt10(v, x, 0, 254);
        return (int)(x * 100 / 127);
    }
    jr_fmt10(v, x, 0, 127);
    return (int)(x * 100 / 127);
}
static void y80_kturn(track_t *t, uint32_t id, int32_t s)
{
    uint32_t q = y80_kparam(id);
    if (q != P_COUNT)
        yei_put(t, q, clamp(t->p[q] + s, 0, 127));
}
static int32_t y80_adsr(track_t *t, uint32_t i, int32_t v)
{
    uint32_t q = C8_V(1, C8_A + (i & 3u));
    if (!y80_ch())
        return -1;                                     /* (channel I's are the host's) */
    if (v >= 0)
        yei_put(t, q, clamp(v, 0, 127));
    return t->p[q];
}
static const char *y80_pgname(uint32_t pg)
{
    static const char *const N[3][2] = {{"VCO I", "VCO II"}, {"VCF I", "VCF II"}, {"VCA I", "VCA II"}};
    return pg >= 1u && pg <= 3u ? N[pg - 1u][y80_ch()] : 0;
}
/* the PADS pages' line: both tones */
static int y80_phead(char *a, char *b)
{
    int32_t n = c8_tone_of(TSEL->p, 0), m = c8_tone_of(TSEL->p, 1);
    str_cpy(a, "I  ", 24), str_cpy(a + 3, n < 0 ? "PANEL" : C8_TN[0][n], 21);
    str_cpy(b, "II  ", 24), str_cpy(b + 4, m < 0 ? "PANEL" : C8_TN[1][m], 20);
    return y80_ch() != 0;
}

static ypn_hold_t y80_vib;
static void y80_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    if (held > 0) {                             /* TOUCH: pressure full while on (0.5, a switch: a tap on, a tap */
        if (ypn_live(&y80_vib))                 /* off, on the track it was set on) */
            y80_vib.t->at = 0;
        else
            t->at = 127;
    }
    ypn_momentary(&y80_vib, t, P_LD_PIT, ypn_more(t->p[P_LD_PIT], 2), held, "TOUCH ");
}

/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t Y80_KS_0[] = {{"MIX", 0, 0}, {"OVERALL", 1, 2, 1}, {"TOUCH RESPONSE", 3, 3, 2}, {"SUB OSCILLATOR", 4, 7}, {0}};
static const yei_psec_t Y80_KS_1[] = {{"VCO", 0, 3}, {"VCF", 4, 7, 1}, {0}};
static const yei_psec_t Y80_KS_2[] = {{"VCF ENV", 0, 4}, {0}};
static const yei_psec_t Y80_KS_A[] = {{"VCA", 0, 2}, {"", 3, 6, 1}, {"INITIAL", 3, 4, 1, 1}, {"AFTER", 5, 6, 1, 1}, {0}};
static const yei_psec_t Y80_KS_K[] = {{"TOUCH RESPONSE", 0, 2}, {"SUSTAIN", 3, 3, 1}, {"KEYBOARD CONTROL", 4, 7, 2}, {0}};
static const yei_psec_t Y80_KS_3[] = {{"RING MODULATOR", 0, 3}, {"RING MOD", 4, 4}, {"CH II", 5, 5, 1}, {"PORTAMENTO", 6, 6, 2}, {"CHORUS", 7, 7, 1}, {0}};
static const yei_psec_t Y80_KS_FX[] = {{"SOUND", 0, 0}, {"REVERB", 1, 2, 2}, {"ECHO", 3, 6, 1}, {"OUTPUT", 7, 7}, {0}};
static const yei_psec_t Y80_PSEC[] = {{"\2FEET", 0, 5}, {"\2VCO", 6, 7}, {"SUB OSCILLATOR", 8, 12},
                                      {"\2TONE SELECTOR", 16, 23}, {"\2TONE", 24, 27}, {"EFFECT", 28, 29}, {0}};
static const char *const Y80_DIAL[YEI_NPG][8] = {
    {"I - II", "BRILLIANCE", "RESONANCE", "PITCHBEND", "SPEED", "VCO", "VCF", "VCA"},
    {"SPEED", "PWM", "PW", "NOISE", "HPF", "RES H", "LPF", "RES L"},
    {"IL", "AL", "ATTACK", "DECAY", "RELEASE", 0, 0, 0},
    {"VCF LEVEL", "SINE", "LEVEL", "BRILLIANCE", "LEVEL", "BRILLIANCE", "LEVEL", 0},
    {"ATTACK TIME", "DECAY TIME", "DEPTH", "SPEED", "MODULATION", "DETUNE", "TIME", "SPEED"},
    {"SPEED", "VCO", "VCF", "TIME", "BRILLIANCE LOW", "BRILLIANCE HIGH", "LEVEL LOW", "LEVEL HIGH"},
    {"VINTAGE", "TIME", "LEVEL", "HEADS", "TIME", "REPEAT", "LEVEL", "LEVEL"}};
#define Y80_NO {"", 0, YEI_K_NONE, 0, 0}
static const yei_pad_t Y80_PAD2[15] = {
    {"TONE 1", Y80_PA, "STRING 1"}, {"TONE 2", Y80_PA, "STRING 3"}, {"TONE 3", Y80_PA, "BRASS 1"}, {"TONE 4", Y80_PA, "FLUTE"},
    {"TONE 5", Y80_PA, "ELECTRIC PIANO"}, {"TONE 6", Y80_PA, "CLAVI 1"}, {"TONE 7", Y80_PA, "HARPSI 1"}, {"TONE 8", Y80_PA, "ORGAN 1"},
    {"TONE 9", Y80_PA, "GUITAR 1"}, {"TONE 10", Y80_PA, "FUNKY 1"}, {"TONE 11", Y80_PA, "FUNKY 3"}, {"PANEL", Y80_PA, "PANEL"},
    {"TREMOLO", Y80_PA, "TREMOLO"}, {"CHORUS", Y80_PA, "CHORUS"}, {"CHANNEL", Y80_PA, "CH II"}};
static const char *y80_label(int i)                    /* (channel II's tones; the switches of two names) */
{
    static const char *const L[11] = {"STRING 2", "STRING 4", "BRASS 2", "BRASS 3", "BASS", "CLAVI 2", "HARPSI 2", "ORGAN 2", "GUITAR 2", "FUNKY 2", "FUNKY 4"};
    int32_t c = TSEL->p[C8_CHO];
    if (i == Y8_CH || i == Y8_CH2)
        return y80_ch() ? "CH II" : "CH I";
    if (i == Y8_GLS)
        return c & 4 ? "GLISS- ANDO" : "PORTA- MENTO";
    if (i == Y8_SUS)
        return c & 8 ? "SUSTAIN II" : "SUSTAIN I";
    return i >= Y8_T0 && i < Y8_PNL && y80_ch() ? L[i - Y8_T0] : 0;
}
const yei_panel_t YEI_P80 = {
    .engi = ENGI_DUAL,
    .logo = "J-C80",
    .ename = "VCA",
    .model = "C80",
    .band = 0x7210u,   /* #734083 */
    .band2 = 0x1884u,   /* #1e1122: the band at 22 % */
    .seg = 0xB3F8u,   /* #b77fc4: the preset number, the bars' colour */
    .pg = {
        {"MAIN", Y80_COL0, {{"MIX", "MIX I - II", C8_MIX, 0, 0}, {"BRI", "BRILLIANCE", C8_BRI, 0, 0},
            {"RES", "RESONANCE", C8_RES, 0, 0}, {"BND", "PITCHBEND", C8_IPB, 0, 0},
            {"SPD", "SUB OSC SPEED", P_LRATE, 0, Y80_COLLFO}, {"VCO", "SUB OSC VCO", P_LD_PIT, 0, Y80_COLLFO},
            {"VCF", "SUB OSC VCF", P_LD_FLT, 0, Y80_COLLFO}, {"VCA", "SUB OSC VCA", P_LD_AMP, 0, Y80_COLLFO}}},
        {"VCO", Y80_COL0, {{"SPD", "PWM SPEED", Y80_K(C8_PSPD), 0, 0}, {"PWM", "PWM", Y80_K(C8_PWM), 0, 0},
            {"PW", "PULSE WIDTH", Y80_K(C8_PW), 0, 0}, {"NOI", "NOISE", Y80_K(C8_NOI), 0, 0},
            {"HPF", "HPF", Y80_K(C8_HPF), 0, 0}, {"RSH", "RES H", Y80_K(C8_RH), 0, 0},
            {"LPF", "LPF", Y80_K(C8_LPF), 0, 0}, {"RSL", "RES L", Y80_K(C8_RL), 0, 0}}},
        {"VCF", Y80_COL0, {{"IL", "VCF IL", Y80_K(C8_IL), 0, 0}, {"AL", "VCF AL", Y80_K(C8_AL), 0, 0},
            {"F-A", "VCF ATTACK", Y80_K(C8_FA), 0, 0}, {"F-D", "VCF DECAY", Y80_K(C8_FD), 0, 0},
            {"F-R", "VCF RELEASE", Y80_K(C8_FR), 0, 0}, Y80_NO, Y80_NO, Y80_NO}},
        {"VCA", Y80_COL0, {{"VL", "VCF LEVEL", Y80_K(C8_VL), 0, 0}, {"SIN", "SINE LEVEL", Y80_K(C8_SIN), 0, 0},
            {"LVL", "VCA LEVEL", Y80_K(C8_LEV), 0, 0}, {"IBR", "INITIAL BRILLIANCE", Y80_K(C8_IB), 0, 0},
            {"ILV", "INITIAL LEVEL", Y80_K(C8_TI), 0, 0}, {"ABR", "AFTER BRILLIANCE", Y80_K(C8_AB), 0, 0},
            {"ALV", "AFTER LEVEL", Y80_K(C8_TA), 0, 0}, Y80_NO}},
        {"MOD", Y80_COL0, {{"R-A", "RING ATTACK TIME", C8_RA, 0, 0}, {"R-D", "RING DECAY TIME", C8_RE, 0, 0},
            {"R-E", "RING DEPTH", C8_RD, 0, 0}, {"R-S", "RING SPEED", C8_RS, 0, 0},
            {"R-M", "RING MODULATION", C8_RM, 0, 0}, {"DET", "DETUNE CH II", C8_DET, 2, 0},
            {"PRT", "PORTAMENTO", P_GLIDE, 0, 0}, {"CSP", "CHORUS SPEED", C8_CSP, 0, Y80_COLLFO}}},
        {"KEYS", Y80_COL0, {{"TSP", "TOUCH SPEED", C8_TS, 0, 0}, {"TVO", "TOUCH VCO", C8_TV, 0, 0},
            {"TVF", "TOUCH VCF", C8_TF, 0, 0}, {"SUS", "SUSTAIN TIME", C8_ST, 0, 0},
            {"BLO", "BRILLIANCE LOW", C8_KBL, 0, 0}, {"BHI", "BRILLIANCE HIGH", C8_KBH, 0, 0},
            {"LLO", "LEVEL LOW", C8_KLL, 0, 0}, {"LHI", "LEVEL HIGH", C8_KLH, 0, 0}}},
        YEI_FX_PAGE_INS(Y80_COLFX),                    /* (0.6: LEVEL last, INSERT first) */
    },
    .pad = {
        {"16'", Y80_PA, "16'"}, {"8'", Y80_PA, "8'"}, {"5 1/3'", Y80_PA, "5 1/3'"}, {"4'", Y80_PA, "4'"},
        {"2 2/3'", Y80_PA, "2 2/3'"}, {"2'", Y80_PA, "2'"}, {"PULSE", Y80_PA, "~SQR"}, {"SAW", Y80_PA, "~INV"},
        {"SUB SINE", Y80_PA, "~SINE"}, {"SUB DOWN", Y80_PA, "~INV"}, {"SUB UP", Y80_PA, "~SAW"}, {"SUB SQR", Y80_PA, "~SQR"},
        {"SUB NOISE", Y80_PA, "NOISE"}, {"GLISSANDO", Y80_PA, "GLISS- ANDO"}, {"CHANNEL", Y80_PA, "CH II"}, {"SUSTAIN", Y80_PA, "SUSTAIN II"},
    },
    .pad2 = Y80_PAD2,
    .psec = Y80_PSEC,
    .pad_press = y80_press,
    .pad_lit = y80_lit,
    .pad_label = y80_label,
    .seq_btn = y80_seq,
    .seq_name = {"TOUCH"},
    .ksec = {Y80_KS_0, Y80_KS_1, Y80_KS_2, Y80_KS_A, Y80_KS_3, Y80_KS_K, Y80_KS_FX},
    .kdial = Y80_DIAL,
    .kshow = y80_kshow,
    .kturn = y80_kturn,
    .kparam = y80_kparam,
    .pgname = y80_pgname,
    .adsr = y80_adsr,
    .phead = y80_phead,
};
