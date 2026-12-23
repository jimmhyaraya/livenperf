/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-PRO's panel (the five-voice polysynth with POLY MOD; POLYMOD, eng_polymod.c, engine 15), on the panel
 * framework (yei_panel.h). (0.6.10, JJ) In the order of the original's panel, left to right, so that who knows it finds
 * every control where it is, and a knob reads as the original's does: 0.0 .. 10.0 by its own law (yfive_kshow; the laws:
 * tools/yei_p5_presets.py, their tables in yei_p5_patches.h), a program's sheet readable against the screen.
 *   K1..K8   MOD:     POLY-MOD's two amounts, FILT ENV and OSC B | LFO FREQUENCY | (WHEEL-MOD's SOURCE MIX: no noise
 *                     source yet, the knob left empty) | GLIDE
 *            OSC:     (the page it opens on) OSC A FREQUENCY, PULSE WIDTH | OSC B FREQUENCY, FINE, PULSE WIDTH | MIXER:
 *                     OSC A, OSC B, NOISE. The two FREQUENCY knobs read the original's 0 .. 10 (four octaves in
 *                     semitones, 2.5 the key as played): they share the track's TRANS, set to the lower of the two
 *            FILTER:  CUTOFF, RESONANCE, ENVELOPE AMOUNT, KEYBOARD (OFF, 20 %: what a sound of before 0.6.4 has, FULL) |
 *                     its ATTACK DECAY SUSTAIN RELEASE (the amplifier's: the faders)
 *            FX:      J-106's, INSERT in K1 (VOLUME: the FX faders')
 *   PADS     POLY-MOD's destinations FREQ A, PW A, FILTER (each on / off) | LFO SHAPE (SAW, TRI, SQUARE) | WHEEL-MOD's destinations: FREQ
 *            (OFF, A, B, A+B), PW (OFF, A, A+B), FILTER (the LFO reaches them by the wheel: voice.c) | UNISON |
 *            A SAW, A PULSE (each on / off: both, or none), SYNC | B SAW, B TRI, B PULSE (so), LO FREQ | (TAP: the
 *            framework's)
 *   A sound of before (POLY MOD by its routes, PRO_PMDST 0; no WHEEL-MOD, PRO_WM 127) plays as it did and shows what
 *   it has in these words; the first press of one of those pads turns it into the original's kind (yf_new, yf_wm).
 *   SEQ      vibrato (LFO > PITCH at least 3), a switch */
#include "yei_panels_common.h"

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, each page a shade of it (pages: the bar colour, +10 % lightness; FX
 * darker, -10 %; the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define YF_COL0 0xE66Bu   /* #e3cf5c */
#define YF_COL1 0xEEF1u   /* #eadc88 */
#define YF_COLFX 0xDE06u   /* #dcc230 */
#define YF_COLLFO 0xF757u   /* #f3ebbc */
#define YF_PA 0xFFD900u          /* the synth's pads */

#define YF_KFA (YEI_K_OWN + 0u)    /* OSC A FREQUENCY */
#define YF_KFB (YEI_K_OWN + 1u)    /* OSC B FREQUENCY */
#define YF_KPWB (YEI_K_OWN + 2u)   /* OSC B PULSE WIDTH */
#define YF_KKBD (YEI_K_OWN + 3u)   /* the filter's KEYBOARD */

/* KEY TRACK's positions as PM_TRK keeps them (0: what every sound before 0.6.4 has) */
static const uint8_t YF_TRK[3] = {1, 0, 2};
static uint32_t yf_trk(const track_t *t) { return t->p[PM_TRK] == 1 ? 0u : t->p[PM_TRK] == 2 ? 2u : 1u; }

/* POLY MOD as the original has it; a sound of before: its route into the destinations and the two amounts, once */
static uint32_t yf_dst(const track_t *t)            /* bit 0 FREQ A, 1 PW A, 2 FILTER */
{
    static const uint8_t R[6] = {1, 1, 2, 2, 4, 5};   /* PMR_EA BA EPW BPW BFL ALL */
    return t->p[PRO_PMDST] ? (uint32_t)t->p[PRO_PMDST] & 7u : t->p[P_E4] ? R[(uint32_t)t->p[P_E5] % 6u] : 0u;
}
static void yf_new(track_t *t)
{
    int32_t rt = t->p[P_E5], amt = t->p[P_E4], d = (int32_t)yf_dst(t);
    if (t->p[PRO_PMDST])
        return;
    yei_put(t, PRO_PMB, rt == PMR_EA || rt == PMR_EPW ? 0 : amt);
    if (rt == PMR_BA || rt == PMR_BPW || rt == PMR_BFL)
        yei_put(t, P_E4, 0);
    yei_put(t, PRO_PMDST, d | 8);
}
/* the waves lit: A's bit 0 SAW, 1 PULSE; B's bit 0 SAW, 1 TRI, 2 PULSE (LO FREQ apart) */
static uint32_t yf_wa(const track_t *t)
{
    return t->p[PRO_PMDST] & 16 ? 0u : t->p[PRO_WMORE] & 1 ? 3u : t->p[P_E0] & 1 ? 2u : 1u;
}
static uint32_t yf_wb(const track_t *t)
{
    uint32_t w = (uint32_t)t->p[PRO_WMORE] >> 1 & 7u;
    if (t->p[PRO_PMDST] & 32)
        return 0;
    return (t->p[P_E1] & 3) == 3 ? w : w | 1u << (t->p[P_E1] & 3);
}
static void yf_set_wb(track_t *t, uint32_t w, int low)
{
    yf_new(t);
    yei_put(t, PRO_WMORE, (t->p[PRO_WMORE] & ~14) | (int32_t)(w << 1));
    yei_put(t, PRO_PMDST, (t->p[PRO_PMDST] & ~32) | (w ? 0 : 32));
    yei_put(t, P_E1, low ? 3 : w & 1u ? 0 : w & 2u ? 1 : w & 4u ? 2 : 0);
}
/* WHEEL-MOD: a sound of before has none (PRO_WM 127); the first press of one of its pads gives it the original's, the
 * LFO's depths the wheel's from there on */
static void yf_wm(track_t *t)
{
    if (t->p[PRO_WM] < 8)
        return;
    yei_put(t, PRO_WM, 0);
    yei_put(t, P_LD_PIT, 6);
    yei_put(t, P_LD_SHP, 40);
    yei_put(t, P_LD_FLT, 30);
    yei_put(t, PRO_WMORE, t->p[PRO_WMORE] & ~112);
}
static uint32_t yf_wmf(const track_t *t)            /* WHEEL-MOD FREQ: 0 OFF, 1 A, 2 B, 3 A+B */
{
    if (t->p[PRO_WM] >= 8 || !(t->p[PRO_WM] & 1))
        return 0;
    return t->p[PRO_WMORE] & 64 ? 1u : t->p[PRO_WMORE] & 32 ? 2u : 3u;
}
static uint32_t yf_wmp(const track_t *t)            /* WHEEL-MOD PW: 0 OFF, 1 A, 2 A+B */
{
    return t->p[PRO_WM] >= 8 || !(t->p[PRO_WM] & 2) ? 0u : t->p[PRO_WMORE] & 16 ? 2u : 1u;
}

static const uint8_t YF_LW[3] = {2, 1, 3};         /* N_LWAVE: SAW, TRI, SQUARE */
static uint32_t yf_lw(const track_t *t)             /* 0 SAW 1 TRI 2 SQUARE; 3: another (a sound of before: SINE, S&H; SAW next) */
{
    return t->p[P_LWAVE] == 2 ? 0u : t->p[P_LWAVE] == 1 ? 1u : t->p[P_LWAVE] == 3 ? 2u : 3u;
}
static void yfive_press(int p)
{
    track_t *t = TSEL;
    static const char *const DN[3] = {"POLY-MOD FREQ A ", "POLY-MOD PW A ", "POLY-MOD FILTER "};
    static const char *const AB[4] = {"OFF", "A", "B", "A+B"};
    uint32_t w;
    switch (p) {
    case 0: case 1: case 2:                     /* POLY-MOD's destinations */
        yf_new(t);
        yei_put(t, PRO_PMDST, t->p[PRO_PMDST] ^ (1 << p));
        ui_say(DN[p], t->p[PRO_PMDST] >> p & 1 ? "ON" : "OFF");
        break;
    case 3: {                                   /* the LFO's SHAPE, the original's three: SAW -> TRI -> SQUARE */
        static const char *const LN[3] = {"SAW", "TRIANGLE", "SQUARE"};
        w = (yf_lw(t) + 1u) % 3u;
        yei_put(t, P_LWAVE, YF_LW[w]);
        ui_say("LFO ", LN[w]);
        break;
    }
    case 4:                                     /* WHEEL-MOD FREQ: OFF -> A -> B -> A+B */
        w = (yf_wmf(t) + 1u) % 4u;
        yf_wm(t);
        yei_put(t, PRO_WM, (t->p[PRO_WM] & ~1) | (w ? 1 : 0));
        yei_put(t, PRO_WMORE, (t->p[PRO_WMORE] & ~96) | (w == 1u ? 64 : w == 2u ? 32 : 0));
        ui_say("WHEEL-MOD FREQ ", AB[w]);
        break;
    case 5:                                     /* WHEEL-MOD PW: OFF -> A -> A+B */
        w = (yf_wmp(t) + 1u) % 3u;
        yf_wm(t);
        yei_put(t, PRO_WM, (t->p[PRO_WM] & ~2) | (w ? 2 : 0));
        yei_put(t, PRO_WMORE, (t->p[PRO_WMORE] & ~16) | (w == 2u ? 16 : 0));
        ui_say("WHEEL-MOD PW ", AB[w == 2u ? 3u : w]);
        break;
    case 6:
        yf_wm(t);
        yei_put(t, PRO_WM, t->p[PRO_WM] ^ 4);
        ui_say("WHEEL-MOD FILTER ", t->p[PRO_WM] & 4 ? "ON" : "OFF");
        break;
    case 7:
        ypn_unison(t);
        break;
    case 8: case 9:                             /* A's waves: each on / off */
        w = yf_wa(t) ^ (1u << (p - 8));
        yf_new(t);
        yei_put(t, PRO_WMORE, (t->p[PRO_WMORE] & ~1) | (w == 3u));
        yei_put(t, PRO_PMDST, (t->p[PRO_PMDST] & ~16) | (w ? 0 : 16));
        yei_put(t, P_E0, (t->p[P_E0] & 2) | (w == 2u));
        ui_say(p == 8 ? "OSC A SAW " : "OSC A PULSE ", w >> (p - 8) & 1u ? "ON" : "OFF");
        break;
    case 10:
        yei_put(t, P_E0, (t->p[P_E0] & 3) ^ 2);
        ui_say("SYNC ", t->p[P_E0] & 2 ? "ON" : "OFF");
        break;
    case 11: case 12: case 13: {                /* B's waves: so */
        static const char *const WB[3] = {"OSC B SAW ", "OSC B TRI ", "OSC B PULSE "};
        w = yf_wb(t) ^ (1u << (p - 11));
        yf_set_wb(t, w, (t->p[P_E1] & 3) == 3);
        ui_say(WB[p - 11], w >> (p - 11) & 1u ? "ON" : "OFF");
        break;
    }
    case 14:                                    /* LO FREQ on / off, B's waves kept */
        w = yf_wb(t);
        yf_set_wb(t, w, (t->p[P_E1] & 3) != 3);
        ui_say("OSC B LO FREQ ", (t->p[P_E1] & 3) == 3 ? "ON" : "OFF");
        break;
    default:
        break;
    }
}

static int yfive_lit(int p)
{
    const track_t *t = TSEL;
    switch (p) {
    case 0: case 1: case 2: return (int)(yf_dst(t) >> p & 1u);
    case 3: return yf_lw(t) < 3u ? ypn_step(yf_lw(t), 3) : 1;   /* (a sound of before, SINE or S&H: the pad's own colour, its name on the screen) */
    case 4: return ypn_off_step(yf_wmf(t), 4);
    case 5: return ypn_off_step(yf_wmp(t), 3);
    case 6: return t->p[PRO_WM] < 8 && (t->p[PRO_WM] & 4);
    case 7: return t->p[P_VOICE] == V_UNISON;
    case 8: case 9: return (int)(yf_wa(t) >> (p - 8) & 1u);
    case 10: return (t->p[P_E0] & 2) != 0;
    case 11: case 12: case 13: return (int)(yf_wb(t) >> (p - 11) & 1u);
    case 14: return (t->p[P_E1] & 3) == 3;
    default: return 0;
    }
}

/* a knob as the original's reads: tenths 0 .. 100 into v ("7.5"), the bar's 0 .. 100 back */
static int yf_tenths(char *v, int32_t x)
{
    x = clamp(x, 0, 100);
    fmt_int(v, x / 10);
    v += str_len(v);
    *v++ = '.', *v++ = (char)('0' + x % 10), *v = 0;
    return (int)x;
}
static int32_t yf_inv(const int8_t *tab, int32_t x)   /* the knob position (tenths) whose value is nearest to x */
{
    int32_t i;
    for (i = 0; i < 100 && tab[i] < x; i++)
        ;
    return i && x - tab[i - 1] < tab[i] - x ? i - 1 : i;
}
/* the two FREQUENCY knobs: semitones 0 .. 60 from the bottom of the original's (12: the key as played); the knob is not
 * even (P5_FQ: what the sheets' texts give), so its tenths between the points */
#define YF_FMAX 60
static int32_t yf_fq10(int32_t st)
{
    uint32_t i;
    st = clamp(st, 0, YF_FMAX);
    for (i = 1; i < 10u && P5_FQ[i][1] < st; i++)
        ;
    return P5_FQ[i - 1u][0] + ((st - P5_FQ[i - 1u][1]) * (P5_FQ[i][0] - P5_FQ[i - 1u][0]) * 2 + (P5_FQ[i][1] - P5_FQ[i - 1u][1])) /
                                  (2 * (P5_FQ[i][1] - P5_FQ[i - 1u][1]));
}
/* DECAY / RELEASE: the original's programs have their own, longer law (eng_polymod.c yei_pro_k), the table's; another
 * sound's value is 165 / 127 of it shorter */
static int32_t yf_rel10(const track_t *t, uint32_t id)
{
    return yf_inv(P5_T_REL, t->p[PM_LAW] == 2 ? t->p[id] : t->p[id] * 127 / 165);
}
static int32_t yf_fa(const track_t *t) { return t->p[P_TRANS] + 12 + t->p[PRO_FRQA]; }
static int32_t yf_fb(const track_t *t) { return t->p[P_TRANS] + 12 + t->p[P_E2]; }
static int yfive_kshow(const track_t *t, uint32_t id, char *v)
{
    int32_t x;
    switch (id) {
    case YF_KFA: return yf_tenths(v, yf_fq10(yf_fa(t)));
    case YF_KFB:
        return yf_tenths(v, (t->p[P_E1] & 3) == 3 ? (t->p[P_E2] * 1000 / 36 + 5) / 10 : yf_fq10(yf_fb(t)));
    case YF_KPWB: return yf_tenths(v, 50 + ((t->p[PRO_PWB] ? t->p[PRO_PWB] - 64 : 0) * 200 / 21 + (t->p[PRO_PWB] >= 64 ? 5 : -5)) / 10);
    case YF_KKBD: {
        static const char *const KN[3] = {"OFF", "20 %", "FULL"};
        str_cpy(v, KN[yf_trk(t)], 24);
        return (int)yf_trk(t) * 50;
    }
    case P_ED_FX:
        x = t->p[P_ED_FX];
        return yf_tenths(v, 50 + (x * 200 / 21 + (x >= 0 ? 5 : -5)) / 10);
    case P_ED_FLT:
        x = t->p[P_ED_FLT];
        return yf_tenths(v, x < 0 ? 0 : (x * 2000 / 63 + 10) / 20);
    case P_GLIDE: return yf_tenths(v, (t->p[P_GLIDE] * 100 / 8 + 5) / 10);
    case P_LRATE: return yf_tenths(v, yf_inv(P5_T_LFO, t->p[P_LRATE]));
    case P_E6: return yf_tenths(v, yf_inv(P5_T_CUT, t->p[P_E6] + (t->p[PM_TRK] == 1 ? 28 : 0)));
    case PM_FATK: return yf_tenths(v, yf_inv(P5_T_ATK, t->p[PM_FATK]));
    case PM_FDEC: case PM_FREL: case P_DEC: case P_REL: return yf_tenths(v, yf_rel10(t, id));
    case P_ATK: return yf_tenths(v, yf_inv(P5_T_ATK, t->p[P_ATK]));
    default: return -1;
    }
}
static void yfive_kturn(track_t *t, uint32_t id, int32_t s)
{
    int32_t low = (t->p[P_E1] & 3) == 3, a = clamp(yf_fa(t), 0, YF_FMAX), b = clamp(yf_fb(t), 0, YF_FMAX), base;
    switch (id) {
    case YF_KFA: case YF_KFB:
        if (id == YF_KFB && low) {                      /* (LO FREQ: B's rate, its own) */
            yei_put(t, P_E2, clamp(t->p[P_E2] + s, 0, 36));
            return;
        }
        if (id == YF_KFA)
            a = clamp(a + s, 0, YF_FMAX);
        else
            b = clamp(b + s, 0, YF_FMAX);
        base = low ? a : a < b ? a : b;                 /* TRANS: the lower of the two; the other above it */
        base = clamp(base, clamp((a > b ? a : b) - (low ? 48 : 36), 0, 36), 36);
        yei_put(t, P_TRANS, base - 12);
        yei_put(t, PRO_FRQA, clamp(a - base, 0, 48));
        if (!low)
            yei_put(t, P_E2, clamp(b - base, 0, 36));
        return;
    case YF_KPWB:
        yei_put(t, PRO_PWB, clamp((t->p[PRO_PWB] ? t->p[PRO_PWB] : 64) + s, 1, 127));
        return;
    case YF_KKBD:
        if (t->p[PM_LAW] == 2)                          /* (the original's: OFF or FULL) */
            yei_put(t, PM_TRK, s > 0 ? 2 : 1);
        else
            yei_put(t, PM_TRK, YF_TRK[clamp((int32_t)yf_trk(t) + (s > 0 ? 1 : -1), 0, 2)]);
        return;
    default:
        return;
    }
}

/* a pad of several options: the one chosen as its label */
static const char *yfive_label(int p)
{
    static const char *const LW[4] = {"LFO SAW", "LFO TRI", "LFO SQR", 0}, *const WF[4] = {0, "FRQ A", "FRQ B", "FRQ A+B"},
                      *const WP[3] = {0, "PW A", "PW A+B"};
    const track_t *t = TSEL;
    return p == 3 ? (yf_lw(t) < 3u ? LW[yf_lw(t)] : t->p[P_LWAVE] == 4 ? "LFO S&H" : "LFO SIN") : p == 4 ? WF[yf_wmf(t)] : p == 5 ? WP[yf_wmp(t)] : 0;
}
static ypn_hold_t yf_seq;
static void yfive_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    ypn_momentary(&yf_seq, t, P_LD_PIT, ypn_more(t->p[P_LD_PIT], 3), held, "VIBRATO ");
}

#define YF_NO {"", 0, YEI_K_NONE, 0, 0}
const yei_panel_t YEI_PFIVE = {
    .tint = {{0xD1EB00, 0xFF8E00}, {0xD1EB00, 0xFFD900, 0xFF8E00}, {0xD1EB00, 0xF0DF00, 0xFFBE00, 0xFF8E00}},   /* (0.6.10, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .engi = ENGI_POLYMOD,
    .logo = "J-PRO",
    .model = "PRO",
    .band = 0xB4C5u,   /* #b79a28 */
    .band2 = 0x2901u,   /* #282209: the band at 22 % */
    .seg = 0xE66Bu,   /* #e3cf5c: the preset number, the bars' colour */
    .pg = {
        {"MOD", YF_COL1, {{"ENV", "PM FILT ENV", P_E4, 0, 0}, {"B", "PM OSC B", PRO_PMB, 0, 0}, YF_NO,
                           {"FRQ", "LFO FREQ", P_LRATE, 0, YF_COLLFO}, YF_NO, YF_NO, YF_NO,
                           {"GLI", "GLIDE", P_GLIDE, 0, 0}}},
        {"OSC", YF_COL0, {{"FRQ", "A FREQUENCY", YF_KFA, 0, 0}, {"PW", "A PULSE W", P_ED_FX, 0, 0},
                           {"FRQ", "B FREQUENCY", YF_KFB, 0, 0}, {"FIN", "B FINE", PRO_FINEB, 0, 0},
                           {"PW", "B PULSE W", YF_KPWB, 0, 0}, {"A", "OSC A", PRO_MIXA, 0, YF_COLLFO},
                           {"B", "OSC B", P_E3, 0, YF_COLLFO}, {"NOI", "NOISE", PRO_NOISE, 0, YF_COLLFO}}},
        {"FILTER", YF_COL1, {{"CUT", "CUTOFF", P_E6, 0, 0}, {"RES", "RESONANCE", P_E7, 0, 0},
                              {"ENV", "ENV AMOUNT", P_ED_FLT, 0, 0}, {"KBD", "KEYBOARD", YF_KKBD, 1, 0},
                              {"ATK", "F-ATTACK", PM_FATK, 0, 0}, {"DEC", "F-DECAY", PM_FDEC, 0, 0},
                              {"SUS", "F-SUSTAIN", PM_FSUS, 0, 0}, {"REL", "F-RELEASE", PM_FREL, 0, 0}}},
        YEI_FX_PAGE_INS(YF_COLFX),
    },
    .pad = {
        {"PM FREQ A", YF_PA, "PM FRQ"}, {"PM PW A", YF_PA, "PM PW"}, {"PM FILTER", YF_PA, "PM FILT"},
        {"LFO SHAPE", YF_PA, "LFO SHP"}, {"WM FREQ", YF_PA, "WM FRQ"}, {"WM PW", YF_PA, "WM PW"},
        {"WM FILTER", YF_PA, "WM FILT"}, {"UNISON", YF_PA, "UNI"}, {"A SAW", YF_PA}, {"A PULSE", YF_PA, "A PLS"},
        {"SYNC", YF_PA}, {"B SAW", YF_PA}, {"B TRI", YF_PA}, {"B PULSE", YF_PA, "B PLS"},
        {"B LO FREQ", YF_PA, "LO FRQ"}, YEI_PAD_FREE,
    },
    .pad_press = yfive_press,
    .pad_lit = yfive_lit,
    .seq_btn = yfive_seq,
    .seq_name = {"VIBRATO"},
    .page0 = 1,
    .kshow = yfive_kshow,
    .kturn = yfive_kturn,
    .pad_label = yfive_label,
};
