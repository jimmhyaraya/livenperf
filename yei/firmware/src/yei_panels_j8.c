/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-8's panel, the original's (its owner's manual and its panel; UX's drawing, JJ's yes of 26-Dec): JU8,
 * eng_ju8.c, engine 20, on the panel framework (yei_panel.h). What is a slider or a knob there is a knob here, what is a
 * switch or a button a pad, in the order of the panel.
 *   K1..K8   LFO:    LFO: RATE, DELAY, WAVE | FREQ: LFO, ENV-1 (VCO MOD, to the VCOs PADS 1 picks) | PULSE: PWM
 *            VCO:    VCO-1: X-MOD, RANGE (16' 8' 4' 2'), WAVE | VCO-2: RANGE (16' .. 2' by semitones, whatever VCO-1's),
 *                    FINE, WAVE | MIX
 *            VCF:    HPF | VCF: CUTOFF, RESO, ENV, LFO, KEY (KEY FOLLOW) | VCA: LEVEL (the preset's, FX's too), LFO (0 .. 3)
 *            ENV-1:  ATTACK DECAY SUST RELEASE | BEND: to the VCOs, to the VCF | PORTA: TIME
 *            FX:     as every synth's
 *            the four faders: ENV-2
 *   PADS 1   FREQ MOD: VCO 1, 1+2 or VCO 2 | PWM: LFO, Man or Env 1 | VCO-2: Syn, Low Frq || VCF: 24 dB, Env 1 (off: ENV-2) |
 *            ENVELOPES: Key 1, Inv 1, Key 2 (KEY FOLLOW of ENV-1, ENV-1 inverted, KEY FOLLOW of ENV-2)
 *   PADS 2   ASSIGN: Solo, Uni, Ply 1 or Ply 2 | MOD: the wheel's LFO to the VCOs, to the VCF | PORTA: On, Upp (a SPLIT's
 *            UPPER alone) || KEY MODE: Dual, Spl (held and a key: UPPER's lowest), Whl | PANEL: Low, Upp (the layer the
 *            knobs and the rest are for: yei_panels_j8pair.c) | BEND: VCO 1, VCO 2, VCF (pad 16 too)
 *   ENV-1's K8: BALANCE of the two layers */
#include "yei_panels_common.h"
#ifdef ENGI_JU8

/* one hue per synth (yei_panels_five.c): J-8 a light red */
#define YJ8_COL0 0xDB0Cu   /* #df6262 */
#define YJ8_COLFX YJ8_COL0

/* its own knobs */
enum { YJ8_LW = YEI_K_OWN, YJ8_R1, YJ8_R2, YJ8_VL, YJ8_BAL };

static uint32_t pair_mode(void);                        /* yei_panels_j8pair.c */
static void pair_press(uint32_t m);
static void pair_porta(uint32_t up);
static void pair_show(uint32_t k);
static void pair_put(uint32_t id, int32_t v);
#define YJ8_TU (pair_mode() ? &trk[0] : TSEL)           /* the instrument's own switches: with the pair */

enum { YJ8_D1, YJ8_D12, YJ8_D2, YJ8_PL, YJ8_PM, YJ8_PE, YJ8_SYN, YJ8_LOW, YJ8_24, YJ8_FE, YJ8_KF1, YJ8_INV, YJ8_KF2,
       YJ8_SOLO = 16, YJ8_UNI, YJ8_PLY1, YJ8_PLY2, YJ8_MV, YJ8_MF, YJ8_PON, YJ8_PUP, YJ8_DUAL, YJ8_SPL, YJ8_WHL, YJ8_PLOW, YJ8_PUPP, YJ8_BV1, YJ8_BV2, YJ8_BVF };

static int yj8_on(int p)
{
    const int16_t *q = TSEL->p;
    uint32_t dest = (uint32_t)(q[J8_DEST] & 3) % 3u, pw = (uint32_t)q[J8_PWMD] % 3u;
    int32_t v = q[P_VOICE];
    if (!(YEI_PAIR & 1) && p >= YJ8_PUP && p <= YJ8_PUPP)      /* (left out: free pads) */
        return 0;
    switch (p) {
    case YJ8_D1: return dest == 1u;
    case YJ8_D12: return dest == 0u;
    case YJ8_D2: return dest == 2u;
    case YJ8_PL: return pw == 0u;
    case YJ8_PM: return pw == 1u;
    case YJ8_PE: return pw == 2u;
    case YJ8_SYN: case YJ8_LOW: return q[J8_V2MD] >> (p - YJ8_SYN) & 1;
    case YJ8_24: return q[J8_SLOPE] != 0;
    case YJ8_FE: return q[J8_FSEL] & 1;
    case YJ8_INV: return q[J8_FSEL] >> 1 & 1;
    case YJ8_KF1: return q[J8_SW] & 1;
    case YJ8_KF2: return q[J8_SW] >> 1 & 1;
    case YJ8_SOLO: return v == V_MONO || v == V_LEGATO;
    case YJ8_UNI: return v == V_UNISON;
    case YJ8_PLY1: return v == V_POLY && !(q[J8_SW] & 4);
    case YJ8_PLY2: return v == V_POLY && (q[J8_SW] & 4);
    case YJ8_MV: case YJ8_MF: return q[J8_FSEL] >> (p - YJ8_MV + 2) & 1;
    case YJ8_PON: q = YJ8_TU->p; return (q[J8_SW] & 8) && !(ju8_keym(q) & 4);
    case YJ8_PUP: return ju8_keym(YJ8_TU->p) >> 2 & 1;
    case YJ8_DUAL: case YJ8_SPL: return pair_mode() == (uint32_t)p - YJ8_DUAL + 1u;
    case YJ8_WHL: return pair_mode() == 0u;
    case YJ8_PLOW: case YJ8_PUPP: return pair_mode() && (TSEL == &trk[0]) == (p == YJ8_PUPP);
    case YJ8_BV1: case YJ8_BV2: case YJ8_BVF: return q[J8_SW] >> (p - YJ8_BV1 + 4) & 1;
    default: return 0;
    }
}

/* the switches between two that have a name each (JJ): always lit, a shade each, the pad says the one chosen */
static const yei_opt_t YJ8_OPT[] = {{"LOW FREQ", {"NORMAL|FREQ", "LOW|FREQ"}}, {"24 DB", {"12 dB", "24 dB"}}, {"VCF ENV-1", {"ENV-2", "ENV-1"}},
                                   {"ENV-1 INV", {"ENV-1|NORMAL", "ENV-1|INV"}}, {0}};
static int yj8_lit(int p)
{
    return p == YJ8_LOW || p == YJ8_24 || p == YJ8_FE || p == YJ8_INV ? ypn_step(yj8_on(p) != 0, 2) : yj8_on(p);
}

static void yj8_press(int p)
{
    /* what it says; ending in a space: ON or OFF after it */
    static const char *const SAY[32] = {"MOD: VCO 1", "MOD: VCO 1+2", "MOD: VCO 2", "PWM: LFO", "PWM: MANUAL", "PWM: ENV-1", "SYNC ",
        "LOW FREQ ", 0, 0, "ENV-1 KEY ", "ENV-1 INV ", "ENV-2 KEY ", 0, 0, 0, "SOLO", "UNISON", "POLY 1", "POLY 2", "MOD VCO ",
        "MOD VCF ", "PORTA ", "PORTA UPPER ", "DUAL", "SPLIT", "WHOLE", "LOWER", "UPPER", "BEND VCO 1 ", "BEND VCO 2 ", "BEND VCF "};
    track_t *t = TSEL;
    int32_t sw = t->p[J8_SW];
    uint32_t k;
    switch (p) {
    case YJ8_D1: case YJ8_D12: case YJ8_D2:
        yei_put(t, J8_DEST, (t->p[J8_DEST] & 12) | (p == YJ8_D1 ? 1 : p == YJ8_D2 ? 2 : 0));
        break;
    case YJ8_PL: case YJ8_PM: case YJ8_PE: yei_put(t, J8_PWMD, p - YJ8_PL); break;
    case YJ8_SYN: case YJ8_LOW: yei_put(t, J8_V2MD, (t->p[J8_V2MD] & 3) ^ 1 << (p - YJ8_SYN)); break;
    case YJ8_24:
        yei_put(t, J8_SLOPE, t->p[J8_SLOPE] ? 0 : 127);
        ui_two("VCF ", "12 DB", "24 DB", t->p[J8_SLOPE] != 0);
        return;
    case YJ8_FE:
        yei_put(t, J8_FSEL, t->p[J8_FSEL] ^ 1);
        ui_two("VCF ", "ENV-2", "ENV-1", t->p[J8_FSEL] & 1);
        return;
    case YJ8_INV: yei_put(t, J8_FSEL, t->p[J8_FSEL] ^ 2); break;
    case YJ8_KF1: yei_put(t, J8_SW, sw ^ 1); break;
    case YJ8_KF2: yei_put(t, J8_SW, sw ^ 2); break;
    case YJ8_SOLO: yei_put(t, P_VOICE, V_MONO); break;
    case YJ8_UNI: yei_put(t, P_VOICE, V_UNISON); break;
    case YJ8_PLY1: case YJ8_PLY2:
        yei_put(t, J8_SW, p == YJ8_PLY2 ? sw | 4 : sw & ~4);
        yei_put(t, P_VOICE, V_POLY);
        break;
    case YJ8_MV: case YJ8_MF: yei_put(t, J8_FSEL, t->p[J8_FSEL] ^ 4 << (p - YJ8_MV)); break;
    case YJ8_PON: case YJ8_PUP: pair_porta(p == YJ8_PUP); break;
    case YJ8_DUAL: case YJ8_SPL: case YJ8_WHL: pair_press(p == YJ8_WHL ? 0u : (uint32_t)p - YJ8_DUAL + 1u); break;
    case YJ8_PLOW: case YJ8_PUPP:
        if (!pair_mode()) {                         /* (one layer: nothing to choose) */
            ui_message("WHOLE");
            return;
        }
        pair_show(p == YJ8_PLOW);
        break;
    case YJ8_BV1: case YJ8_BV2: case YJ8_BVF: yei_put(t, J8_SW, sw ^ 16 << (p - YJ8_BV1)); break;
    default: return;
    }
    k = str_len(SAY[p]);
    if (p == YJ8_LOW)                                       /* (two names on the original: VCO-2's FREQ, ENV-1's polarity) */
        ui_two("VCO 2 ", "NORM", "LOW", yj8_on(p));
    else if (p == YJ8_INV)
        ui_two("ENV-1 ", "NORM", "INV", yj8_on(p));
    else
        ui_say(SAY[p], SAY[p][k - 1u] != ' ' ? "" : yj8_lit(p) ? "ON" : "OFF");
}

/* the LFO's four waves of P_LWAVE's five (SINE, the saw going down, SQUARE, RANDOM), the VCA LFO's four positions */
static const uint8_t YJ8_WV[4] = {0, 2, 3, 4}, YJ8_VA[4] = {0, 30, 68, 127};
static uint32_t yj8_lw(const track_t *t) { int32_t w = t->p[P_LWAVE]; return w < 2 ? 0u : (uint32_t)(w - 1) & 3u; }
static uint32_t yj8_va(const track_t *t) { return ypn_near(t->p[P_LD_AMP], YJ8_VA, 4); }
static int yj8_kshow(const track_t *t, uint32_t id, char *v)
{
    static const char *const W[4] = {"SIN", "SAW", "SQR", "RND"}, *const FT[4] = {"16'", "8'", "4'", "2'"};
    int32_t x;
    switch (id) {
    case YJ8_LW:
        x = (int32_t)yj8_lw(t);
        str_cpy(v, W[x], 24);
        return x * 100 / 3;
    case YJ8_R1:
        x = J8_R1(t->p);
        str_cpy(v, FT[x], 24);
        return x * 100 / 3;
    case YJ8_R2:                                    /* its feet, or semitones from 8' */
        x = clamp(t->p[J8_TUN2], -12, 24);
        if (x % 12 == 0)
            str_cpy(v, FT[x / 12 + 1], 24);
        else {
            v[0] = '+';
            fmt_int(v + (x > 0), x);
        }
        return (x + 12) * 100 / 36;
    case YJ8_VL:
        x = (int32_t)yj8_va(t);
        fmt_int(v, x);
        return x * 100 / 3;
    case YJ8_BAL:                                   /* 0 in the middle, 10 a layer alone: which (WHOLE: nothing to balance) */
        if (!pair_mode()) {
            str_cpy(v, "-", 24);
            return 0;
        }
        return ypn_ends(v, clamp(trk[0].p[J8_BAL], 0, 127), "L ", "U ", "0.0");
    case J8_MIX:                                    /* (VCO-1 .. MIX .. VCO-2) */
        return ypn_ends(v, jr_target(t, J8_MIX), "V1 ", "V2 ", "MIX");
    default: return -1;
    }
}
static void yj8_kturn(track_t *t, uint32_t id, int32_t s)
{
    int32_t d = s > 0 ? 1 : -1;
    switch (id) {
    case YJ8_LW: yei_put(t, P_LWAVE, YJ8_WV[clamp((int32_t)yj8_lw(t) + d, 0, 3)]); break;
    case YJ8_R1: yei_put(t, J8_DEST, (t->p[J8_DEST] & 3) | clamp(J8_R1(t->p) + d, 0, 3) << 2); break;
    case YJ8_R2: yei_put(t, J8_TUN2, clamp(t->p[J8_TUN2] + s, -12, 24)); break;
    case YJ8_VL: yei_put(t, P_LD_AMP, YJ8_VA[clamp((int32_t)yj8_va(t) + d, 0, 3)]); break;
    case YJ8_BAL:
        if (pair_mode())
            pair_put(J8_BAL, clamp(trk[0].p[J8_BAL] + s, 0, 127));
        else
            ui_message("WHOLE");
        break;
    default: break;
    }
}
/* (0.9.8) the pads' line: both layers' sounds, the one PANEL shows white; WHOLE: the last knob, as every synth */
static int yj8_phead(char *a, char *b)
{
    char n[17];
    if (!pair_mode())
        return -1;
    jr_name_of(jr_cur(&trk[1]), n);
    str_cpy(a, "L ", 24), str_cpy(a + 2, n, 14);
    jr_name_of(jr_cur(&trk[0]), n);
    str_cpy(b, "U ", 24), str_cpy(b + 2, n, 14);
    return TSEL == &trk[0];
}
static const char *yj8_pgname(uint32_t pg)              /* the layer the page is of */
{
    static const char *const N[2][YEI_NPG] = {{"LFO U", "VCO U", "VCF U", "ENV U", 0}, {"LFO L", "VCO L", "VCF L", "ENV L", 0}};
    return pair_mode() ? N[TSEL != &trk[0]][pg % YEI_NPG] : 0;
}
static uint32_t yj8_kparam(uint32_t id)
{
    return id == YJ8_LW ? P_LWAVE : id == YJ8_R2 ? J8_TUN2 : id == YJ8_VL ? P_LD_AMP : P_COUNT;   /* (RANGE 1 shares its parameter) */
}
/* the waves as the panel draws them */
#define YI YEI_ICON_END
static const int8_t YJ8_WI[6][20] = {
    {-12, 0, -9, -6, -6, -8, -3, -6, 3, 6, 6, 8, 9, 6, 12, 0, YI, YI},                      /* a sine */
    {-12, 7, 0, -8, 12, 7, YI, YI},                                                         /* a triangle */
    {-12, 7, 12, -8, 12, 7, YI, YI},                                                        /* a saw up */
    {-12, 7, -12, -8, 12, 7, YI, YI},                                                       /* .. down */
    {-12, 7, -12, -8, 0, -8, 0, 7, 12, 7, 12, -8, YI, YI},                                  /* a square */
    {-12, 7, -12, -8, -6, -8, -6, 7, 12, 7, 12, -8, YI, YI}};                               /* a pulse */
static const int8_t *yj8_kicon(const track_t *t, uint32_t id)
{
    static const uint8_t L[4] = {0, 3, 4, 9}, W1[4] = {1, 2, 5, 4}, W2[4] = {0, 2, 5, 9};
    uint32_t k = id == YJ8_LW ? L[yj8_lw(t)] : id == J8_WAV1 ? W1[t->p[J8_WAV1] & 3] : id == J8_WAV2 ? W2[t->p[J8_WAV2] & 3] : 9u;
    return k < 6u ? YJ8_WI[k] : 0;
}
#undef YI

/* the sections: a name over its knobs or pads, and which of the synth's colours they are (jr106.c JR_GC); one of no name only that */
static const yei_psec_t YJ8_KS_0[] = {{"LFO", 0, 2, 1}, {"FREQ MOD", 3, 4, 2}, {"PULSE WIDTH", 5, 5}, {0}};
static const yei_psec_t YJ8_KS_1[] = {{"VCO-1", 0, 2, 2}, {"VCO-2", 3, 5, 1}, {"", 6, 6}, {0}};
static const yei_psec_t YJ8_KS_2[] = {{"HPF", 0, 0, 1}, {"VCF", 1, 5}, {"VCA", 6, 7, 2}, {0}};
static const yei_psec_t YJ8_KS_3[] = {{"ENV-1", 0, 3, 1}, {"BENDER", 4, 5, 2}, {"", 6, 6}, {"", 7, 7, 2}, {0}};
static const yei_psec_t YJ8_KS_FX[] = {{"SOUND", 0, 0}, {"REVERB", 1, 2, 2}, {"ECHO", 3, 6, 1}, {"OUTPUT", 7, 7}, {0}};
static const yei_psec_t YJ8_PSEC[] = {{"FREQ MOD", 0, 2, 2}, {"PULSE WIDTH MOD", 3, 5}, {"VCO-2", 6, 7, 1}, {"VCF", 8, 9},
    {"ENVELOPES", 10, 12, 1}, {"ASSIGN MODE", 16, 19, 2}, {"MOD", 20, 21, 1}, {"BENDER", 29, 31, 2}, {"", 22, 23},
#if YEI_PAIR & 1
    {"KEY MODE", 24, 26, 1}, {"PANEL", 27, 28},
#endif
    {0}};
static const char *const YJ8_DIAL[YEI_NPG][8] = {
    {"RATE", "DELAY TIME", "WAVE FORM", "LFO MOD", "ENV MOD", "MOD", 0, 0},
    {"CROSS MOD", "RANGE", "WAVEFORM", "RANGE", "FINE TUNE", "WAVEFORM", "SOURCE MIX", 0},
    {"CUT OFF", "CUT OFF FREQ", "RES", "ENV MOD", "LFO MOD", "KEY FOLLOW", "LEVEL", "LFO MOD"},
    {"ATTACK", "DECAY", "SUSTAIN", "RELEASE", "VCO", "VCF", "PORTAMENTO", YEI_PAIR & 1 ? "BALANCE" : 0},
    {"VINTAGE", "TIME", "LEVEL", "HEADS", "TIME", "REPEAT", "LEVEL", "LEVEL"}};
static const yei_pad_t YJ8_PAD2[16] = {
    {"SOLO", "SOLO"}, {"UNISON", "UNISON"}, {"POLY 1", "POLY|1"}, {"POLY 2", "POLY|2"},
    {"MOD VCO", "VCO"}, {"MOD VCF", "VCF"}, {"PORTA ON", "PORTA|ON"},
#if YEI_PAIR & 1
    {"PORTA UPPER", "PORTA|UPPER"}, {"DUAL", "DUAL"}, {"SPLIT", "SPLIT"}, {"WHOLE", "WHOLE"}, {"LOWER", "LOWER"}, {"UPPER", "UPPER"},
#else
    YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE,
#endif
    {"BEND VCO 1", "VCO-1"}, {"BEND VCO 2", "VCO-2"}, {"BEND VCF", "VCF"}};
#define YJ8_NONE {"", 0, YEI_K_NONE, 0, 0}
const yei_panel_t YEI_PJ8 = {
    .engi = ENGI_JU8,
    .logo = "J-8",
    .ename = "ENV-2",
    .model = "8",
    .band = 0x9186u,   /* #943031 */
    .band2 = 0x2061u,   /* #240c0c: the band at 22 % */
    .seg = 0xDB0Cu,   /* #df6262: the preset number, the bars' colour */
    .pg = {
        {"LFO", YJ8_COL0, {{"RTE", "LFO RATE", P_LRATE, 0, 0}, {"DLY", "LFO DELAY TIME", P_LFADE, 0, 0}, {"WAV", "LFO WAVE FORM", YJ8_LW, 0, 0},
            {"LFO", "VCO LFO MOD", J8_VLFO, 0, 0}, {"ENV", "VCO ENV MOD", J8_VENV, 0, 0}, {"PWM", "PULSE WIDTH MOD", J8_PW, 0, 0},
            YJ8_NONE, YJ8_NONE}},
        {"VCO", YJ8_COL0, {{"XMD", "CROSS MOD", J8_XMOD, 0, 0}, {"RG1", "VCO-1 RANGE", YJ8_R1, 0, 0}, {"WV1", "VCO-1 WAVEFORM", J8_WAV1, 1, 0},
            {"RG2", "VCO-2 RANGE", YJ8_R2, 0, 0}, {"FIN", "VCO-2 FINE TUNE", J8_FINE, 3, 0}, {"WV2", "VCO-2 WAVEFORM", J8_WAV2, 1, 0},
            {"MIX", "SOURCE MIX", J8_MIX, 0, 0}, YJ8_NONE}},
        {"VCF", YJ8_COL0, {{"HPF", "HPF CUT OFF FREQ", J8_HPF, 0, 0}, {"CUT", "VCF CUT OFF FREQ", J8_CUT, 0, 0}, {"RES", "VCF RES", J8_RES, 0, 0},
            {"ENV", "VCF ENV MOD", J8_FENV, 0, 0}, {"LFO", "VCF LFO MOD", J8_FLFO, 0, 0}, {"KEY", "VCF KEY FOLLOW", J8_FKEY, 0, 0},
            {"LVL", "VCA LEVEL", P_LEVEL, 0, 0}, {"VLF", "VCA LFO MOD", YJ8_VL, 0, 0}}},
        {"ENV-1", YJ8_COL0, {{"A1", "ENV-1 ATTACK", J8_E1A, 0, 0}, {"D1", "ENV-1 DECAY", J8_E1D, 0, 0},
            {"S1", "ENV-1 SUSTAIN", J8_E1S, 0, 0}, {"R1", "ENV-1 RELEASE", J8_E1R, 0, 0}, {"BVO", "BEND VCO", J8_BVCO, 0, 0},
            {"BVF", "BEND VCF", J8_BVCF, 0, 0}, {"PRT", "PORTAMENTO TIME", P_GLIDE, 0, 0}, 
#if YEI_PAIR & 1
            {"BAL", "BALANCE", YJ8_BAL, 0, 0}}},
#else
            YJ8_NONE}},
#endif
        YEI_FX_PAGE_INS(YJ8_COLFX),
    },
    .pad = {
        {"MOD VCO 1", "VCO-1"}, {"MOD 1+2", "1+2"}, {"MOD VCO 2", "VCO-2"}, {"PWM LFO", "LFO"},
        {"PWM MAN", "MAN"}, {"PWM ENV-1", "ENV-1"}, {"SYNC", "SYNC"}, {"LOW FREQ", "LOW|FREQ"},
        {"24 DB", "24 dB"}, {"VCF ENV-1", "ENV-1"}, {"ENV-1 KEY", "ENV-1|KEY"}, {"ENV-1 INV", "ENV-1|INV"},
        {"ENV-2 KEY", "ENV-2|KEY"}, YEI_PAD_FREE, YEI_PAD_FREE, YEI_PAD_FREE,
    },
    .pad2 = YJ8_PAD2,
    .npad2 = 16,
    .psec = YJ8_PSEC,
    .opt = YJ8_OPT,
    .pad_press = yj8_press,
    .pad_lit = yj8_lit,
    .kshow = yj8_kshow,
    .kturn = yj8_kturn,
    .kparam = yj8_kparam,
    .ksec = {YJ8_KS_0, YJ8_KS_1, YJ8_KS_2, YJ8_KS_3, YJ8_KS_FX},
    .kdial = YJ8_DIAL,
    .kicon = yj8_kicon,
    .phead = yj8_phead,
    .pgname = yj8_pgname,
};
#endif /* ENGI_JU8 */
