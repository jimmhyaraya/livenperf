/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-PRO's panel (the five-voice polysynth with POLY MOD; POLYMOD, eng_polymod.c, engine 15), on the panel
 * framework (yei_panel.h). (0.7, JJ) In the order of the original's panel, left to right, so that who knows it finds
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

/* Yei 0.1.1 colours (P2 LIVEnPERF): one hue per synth, the same tone on every page (JJ, 25-Dec;
 * the LFO knobs paler, +22 %); the pads the same hue at full saturation */
#define YF_COL0 0xE66Bu   /* #e3cf5c */
#define YF_COL1 YF_COL0
#define YF_COLFX YF_COL0
#define YF_COLLFO 0xF757u   /* #f3ebbc */
#define YF_PA 0xFFD900u          /* the synth's pads */

#define YF_KFA (YEI_K_OWN + 0u)    /* OSC A FREQUENCY */
#define YF_KFB (YEI_K_OWN + 1u)    /* OSC B FREQUENCY */
#define YF_KPWB (YEI_K_OWN + 2u)   /* OSC B PULSE WIDTH */
#define YF_KKBD (YEI_K_OWN + 3u)   /* the filter's KEYBOARD */
#define YF_KMIX (YEI_K_OWN + 4u)   /* WHEEL-MOD's SOURCE MIX: LFO .. NOISE */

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
    int16_t v[3];
    if (!pro_newform(t->p, v))                          /* (eng_polymod.c: the one conversion, a factory load's too) */
        return;
    yei_put(t, PRO_PMB, v[0]);
    if (v[1] != t->p[P_E4])
        yei_put(t, P_E4, v[1]);
    yei_put(t, PRO_PMDST, v[2]);
}
/* B's KEYBOARD switch (je_pro.c: PRO_FRQA's bit 6, the other way in LO FREQ, so a sound of before is as it was) */
static int yf_bkbd(const track_t *t) { return (t->p[P_E1] & 3) == 3 ? (t->p[PRO_FRQA] & 64) != 0 : !(t->p[PRO_FRQA] & 64); }
/* LO FREQ by B's lit wave and B in the mixer (PRO_LOWAVE): from the first press of LO FREQ, B's KEYBOARD or one of
 * B's waves; a sound saved before keeps the triangle until then */
static void yf_lomark(track_t *t)
{
    int32_t n = pro_cutn(t->p);
    if (!PRO_LOWAVE(t->p))
        yei_put(t, PRO_CUTP, n > 0 ? n : n < 0 ? 40 - n : 0);   /* (CUTOFF where it was) */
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
/* (0.7, JJ) every switch of the original a pad, on or off, in its section's colour; two pages of them (KNOB BANK twice).
 * The switches: */
enum { YF_PMF, YF_PMP, YF_PMV, YF_LSAW, YF_LTRI, YF_LSQR, YF_WFA, YF_WFB, YF_WPA, YF_WPB, YF_WFLT, YF_ASAW, YF_APLS,
       YF_SYNC, YF_BSAW, YF_BTRI, YF_BPLS, YF_LO, YF_UNI, YF_REL, YF_FKBD, YF_BKBD, YF_NFN, YF_NONE = 255 };
/* .. and where each one is: the order of the pads, page 1's 15 and page 2's (the framework's 16 .. 30); a table: the
 * order is the original's panel, left to right, as JJ reads it */
#define YF_ORDER_1 YF_PMF, YF_PMP, YF_PMV, YF_NONE, YF_NONE, YF_LSAW, YF_LTRI, YF_LSQR, \
                   YF_WFA, YF_WFB, YF_WPA, YF_WPB, YF_WFLT, YF_NONE, YF_NONE
#define YF_ORDER_2 YF_ASAW, YF_APLS, YF_SYNC, YF_NONE, YF_NONE, YF_NONE, YF_NONE, YF_FKBD, \
                   YF_BSAW, YF_BTRI, YF_BPLS, YF_LO, YF_BKBD, YF_UNI, YF_REL
static const uint8_t YF_AT[31] = {YF_ORDER_1, YF_NONE, YF_ORDER_2};
/* (Jim, 23-Dec: on / off only, off dark, on the synth's colour, every pad the same) */
#define YF_C_PM YF_PA
#define YF_C_LFO YF_PA
#define YF_C_WM YF_PA
#define YF_C_A YF_PA
#define YF_C_B YF_PA
#define YF_C_GEN YF_PA
#define YF_D_YF_PMF {"PM FREQ A", YF_C_PM, "FREQ A"}
#define YF_D_YF_PMP {"PM PW A", YF_C_PM, "PW A"}
#define YF_D_YF_PMV {"PM FILTER", YF_C_PM, "FILTER"}
#define YF_D_YF_LSAW {"LFO SAW", YF_C_LFO, "~SAW"}
#define YF_D_YF_LTRI {"LFO TRI", YF_C_LFO, "~TRI"}
#define YF_D_YF_LSQR {"LFO SQR", YF_C_LFO, "~SQR"}
#define YF_D_YF_WFA {"WM FREQ A", YF_C_WM, "FREQ A"}
#define YF_D_YF_WFB {"WM FREQ B", YF_C_WM, "FREQ B"}
#define YF_D_YF_WPA {"WM PW A", YF_C_WM, "PW A"}
#define YF_D_YF_WPB {"WM PW B", YF_C_WM, "PW B"}
#define YF_D_YF_WFLT {"WM FILTER", YF_C_WM, "FILTER"}
#define YF_D_YF_ASAW {"A SAW", YF_C_A, "~SAW"}
#define YF_D_YF_APLS {"A PULSE", YF_C_A, "~PLS"}
#define YF_D_YF_SYNC {"SYNC", YF_C_A, "SYNC"}
#define YF_D_YF_BSAW {"B SAW", YF_C_B, "~SAW"}
#define YF_D_YF_BTRI {"B TRI", YF_C_B, "~TRI"}
#define YF_D_YF_BPLS {"B PULSE", YF_C_B, "~PLS"}
#define YF_D_YF_LO {"B LO FREQ", YF_C_B, "LO FREQ"}
#define YF_D_YF_UNI {"UNISON", YF_C_GEN, "UNISON"}
#define YF_D_YF_REL {"RELEASE", YF_C_GEN, "RELEASE"}
#define YF_D_YF_FKBD {"FLT KBD", YF_C_GEN, "KBD"}
#define YF_D_YF_BKBD {"B KBD", YF_C_B, "KBD"}
#define YF_D_YF_NONE YEI_PAD_FREE
#define YF_P(f) YF_D_##f

/* the LFO's shapes lit, bits 0 SAW 1 TRI 2 SQUARE: the switches' (PRO_LFS 48 ..), else the one of P_LWAVE (a sound of
 * before; its SINE or S&H: none of the three, and it goes on sounding until one is pressed) */
static uint32_t yf_lfo(const track_t *t)
{
    if ((t->p[PRO_LFS] & 0x70) == 0x30)
        return (uint32_t)t->p[PRO_LFS] & 7u;
    return t->p[P_LWAVE] == 2 ? 1u : t->p[P_LWAVE] == 1 ? 2u : t->p[P_LWAVE] == 3 ? 4u : 0u;
}
static int32_t yf_lfs(const track_t *t) { return (t->p[PRO_LFS] & 0x50) == 0x10 ? t->p[PRO_LFS] : 16; }   /* (.. as the new kind) */
/* WHEEL-MOD's five: bits 0 FREQ A, 1 FREQ B, 2 PW A, 3 PW B, 4 FILTER */
static uint32_t yf_wmd(const track_t *t)
{
    int32_t w = t->p[PRO_WM], m = t->p[PRO_WMORE];
    uint32_t d = 0;
    if (w >= 8)
        return 0;
    if (w & 1)
        d |= m & 64 ? 1u : m & 32 ? 2u : 3u;
    if (w & 2)
        d |= ((t->p[PRO_LFS] & 0x58) == 0x18 ? 0u : 4u) | (m & 16 ? 8u : 0u);
    return d | (w & 4 ? 16u : 0u);
}
static void yf_set_wmd(track_t *t, uint32_t d)
{
    yf_wm(t);
    yei_put(t, PRO_WM, (d & 3u ? 1 : 0) | (d & 12u ? 2 : 0) | (d & 16u ? 4 : 0));
    yei_put(t, PRO_WMORE, (t->p[PRO_WMORE] & ~112) | ((d & 3u) == 1u ? 64 : (d & 3u) == 2u ? 32 : 0) | (d & 8u ? 16 : 0));
    yei_put(t, PRO_LFS, (yf_lfs(t) & ~8) | ((d & 12u) == 8u ? 8 : 0));
}
static ypn_keep_t yf_kb;                        /* 1 + the KEYBOARD the filter's pad puts back */
static void yfive_press(int p)
{
    track_t *t = TSEL;
    static const char *const SAY[YF_NFN] = {"P-MOD FREQ A ", "P-MOD PW A ", "P-MOD FILT ", "LFO SAW ", "LFO TRI ",
        "LFO SQUARE ", "W-MOD FREQ A ", "W-MOD FREQ B ", "W-MOD PW A ", "W-MOD PW B ", "W-MOD FILTER ",
        "OSC A SAW ", "OSC A PULSE ", "SYNC ", "OSC B SAW ", "OSC B TRI ", "OSC B PULSE ", "B LO FREQ ", "", "RELEASE ", "FILTER KBD ", "OSC B KBD "};
    uint32_t w, f = p >= 0 && p < 31 ? YF_AT[p] : YF_NONE;
    int on = 0;
    switch (f) {
    case YF_PMF: case YF_PMP: case YF_PMV:      /* POLY-MOD's destinations */
        yf_new(t);
        yei_put(t, PRO_PMDST, t->p[PRO_PMDST] ^ (1 << (f - YF_PMF)));
        on = t->p[PRO_PMDST] >> (f - YF_PMF) & 1;
        break;
    case YF_LSAW: case YF_LTRI: case YF_LSQR:   /* the LFO's SHAPE: each on / off, their sum (none: no LFO) */
        w = yf_lfo(t) ^ (1u << (f - YF_LSAW));
        yei_put(t, PRO_LFS, (yf_lfs(t) & 0x18) | 0x20 | (int32_t)w);
        on = (int)(w >> (f - YF_LSAW) & 1u);
        break;
    case YF_WFA: case YF_WFB: case YF_WPA: case YF_WPB: case YF_WFLT:   /* WHEEL-MOD's destinations */
        w = yf_wmd(t) ^ (1u << (f - YF_WFA));
        yf_set_wmd(t, w);
        on = (int)(w >> (f - YF_WFA) & 1u);
        break;
    case YF_UNI:
        ypn_unison(t);
        if (t->p[PM_LAW] == 3 && t->p[P_VOICE] == V_UNISON) {   /* (the original's programs: its UNISON, the lowest
                                                                 * key and every voice tuned the same, yei_p5_presets.py) */
            yei_put(t, P_PRIO, 1);
            yei_put(t, P_DETUNE, 6);
        }
        return;
    case YF_FKBD:                               /* the filter's KEYBOARD switch: full, or none */
        if (t->p[PM_TRK] == 2) {                /* (off: what it had, KEYBOARD's 20 % too) */
            yei_put(t, PM_TRK, ypn_kept(&yf_kb, 2) - 1);
        } else {
            ypn_keep(&yf_kb, (int16_t)(t->p[PM_TRK] + 1));
            yei_put(t, PM_TRK, 2);
        }
        on = t->p[PM_TRK] == 2;
        break;
    case YF_REL:                                /* the RELEASE switch: off, the short fall whatever the knobs say */
        yf_new(t);
        yei_put(t, PRO_PMDST, t->p[PRO_PMDST] ^ 64);
        on = !(t->p[PRO_PMDST] & 64);
        break;
    case YF_ASAW: case YF_APLS:                 /* A's waves: each on / off */
        w = yf_wa(t) ^ (1u << (f - YF_ASAW));
        yf_new(t);
        yei_put(t, PRO_WMORE, (t->p[PRO_WMORE] & ~1) | (w == 3u));
        yei_put(t, PRO_PMDST, (t->p[PRO_PMDST] & ~16) | (w ? 0 : 16));
        yei_put(t, P_E0, (t->p[P_E0] & 2) | (w == 2u));
        on = (int)(w >> (f - YF_ASAW) & 1u);
        break;
    case YF_SYNC:
        yei_put(t, P_E0, (t->p[P_E0] & 3) ^ 2);
        on = (t->p[P_E0] & 2) != 0;
        break;
    case YF_BSAW: case YF_BTRI: case YF_BPLS:   /* B's waves: so */
        w = yf_wb(t) ^ (1u << (f - YF_BSAW));
        yf_set_wb(t, w, (t->p[P_E1] & 3) == 3);
        yf_lomark(t);
        on = (int)(w >> (f - YF_BSAW) & 1u);
        break;
    case YF_LO:                                 /* LO FREQ on / off, B's waves kept */
        w = yf_wb(t);
        on = yf_bkbd(t);
        yf_set_wb(t, w, (t->p[P_E1] & 3) != 3);
        yf_lomark(t);
        if (yf_bkbd(t) != on)                   /* (B's KEYBOARD stays as its pad shows: the bit is the other way in LO FREQ) */
            yei_put(t, PRO_FRQA, t->p[PRO_FRQA] ^ 64);
        on = (t->p[P_E1] & 3) == 3;
        break;
    case YF_BKBD:                               /* B's KEYBOARD switch: off, B at middle C's pitch (in LO FREQ: one rate) */
        yf_lomark(t);
        yei_put(t, PRO_FRQA, t->p[PRO_FRQA] ^ 64);
        on = yf_bkbd(t);
        break;
    default:
        return;
    }
    ui_say(SAY[f], on ? "ON" : "OFF");
}

static int yfive_lit(int p)
{
    const track_t *t = TSEL;
    uint32_t f = p >= 0 && p < 31 ? YF_AT[p] : YF_NONE;
    switch (f) {
    case YF_PMF: case YF_PMP: case YF_PMV: return (int)(yf_dst(t) >> (f - YF_PMF) & 1u);
    case YF_LSAW: case YF_LTRI: case YF_LSQR: return (int)(yf_lfo(t) >> (f - YF_LSAW) & 1u);
    case YF_WFA: case YF_WFB: case YF_WPA: case YF_WPB: case YF_WFLT: return (int)(yf_wmd(t) >> (f - YF_WFA) & 1u);
    case YF_UNI: return t->p[P_VOICE] == V_UNISON;
    case YF_FKBD: return t->p[PM_TRK] == 2;
    case YF_REL: return !(t->p[PRO_PMDST] & 64) || !(t->p[PRO_PMDST] & 8);   /* (a sound of before: its release as the knob says) */
    case YF_ASAW: case YF_APLS: return (int)(yf_wa(t) >> (f - YF_ASAW) & 1u);
    case YF_SYNC: return (t->p[P_E0] & 2) != 0;
    case YF_BSAW: case YF_BTRI: case YF_BPLS: return (int)(yf_wb(t) >> (f - YF_BSAW) & 1u);
    case YF_LO: return (t->p[P_E1] & 3) == 3;
    case YF_BKBD: return yf_bkbd(t);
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
    if (x >= 127)
        return 100;                                     /* (JJ) the knob's top reads 10.0, also where the table ends before it */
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
    return yf_inv(P5_T_REL, PRO_LONG(t->p, id) ? t->p[id] : t->p[id] * 127 / 165);
}
static int32_t yf_fa(const track_t *t) { return t->p[P_TRANS] + 12 + (t->p[PRO_FRQA] & 63); }   /* (bit 6: B's KEYBOARD) */
static int32_t yf_fb(const track_t *t) { return t->p[P_TRANS] + 12 + t->p[P_E2]; }
static int yfive_kshow(const track_t *t, uint32_t id, char *v)
{
    int32_t x;
    switch (id) {
    case YF_KFA: return yf_tenths(v, yf_fq10(yf_fa(t)));
    case YF_KFB:
        return yf_tenths(v, (t->p[P_E1] & 3) == 3 ? (t->p[P_E2] * 1000 / 36 + 5) / 10 : yf_fq10(yf_fb(t)));
    case YF_KPWB:
        if (t->p[PM_LAW] == 3)                          /* (the original's pulse as measured: 12 % a mark, a square at 4.7) */
            return yf_tenths(v, t->p[PRO_PWB] >= 127 ? 100 : t->p[PRO_PWB] == 1 ? 0 : clamp((((t->p[PRO_PWB] ? t->p[PRO_PWB] - 64 : 0) + 72) * 125 + 96) / 192, 0, 100));
        return yf_tenths(v, 50 + ((t->p[PRO_PWB] ? t->p[PRO_PWB] - 64 : 0) * 200 / 21 + (t->p[PRO_PWB] >= 64 ? 5 : -5)) / 10);
    case YF_KMIX:                                       /* (the original's dial: 5 LFO .. 0 .. 5 NOISE) */
        x = t->p[PRO_WMIX] > 100 ? 0 : t->p[PRO_WMIX];
        v[0] = x < 50 ? 'L' : 'N';
        yf_tenths(v + (x != 50), x < 50 ? 50 - x : x - 50);
        return x;
    case YF_KKBD: {
        static const char *const KN[3] = {"OFF", "20 %", "FULL"};
        str_cpy(v, KN[yf_trk(t)], 24);
        return (int)yf_trk(t) * 50;
    }
    case P_ED_FX:
        x = t->p[P_ED_FX];
        if (t->p[PM_LAW] == 3)
            return yf_tenths(v, x >= 63 ? 100 : x <= -64 ? 0 : clamp(((x + 72) * 125 + 96) / 192, 0, 100));   /* (JJ: the knob's ends read 10.0 and 0.0: past 8.8 the original's pulse is closed too) */
        return yf_tenths(v, 50 + (x * 200 / 21 + (x >= 0 ? 5 : -5)) / 10);
    case P_ED_FLT:
        x = t->p[P_ED_FLT];
        return yf_tenths(v, x < 0 ? 0 : (x * 2000 / 63 + 10) / 20);
    case P_GLIDE: return yf_tenths(v, (t->p[P_GLIDE] * 100 / 8 + 5) / 10);
    case P_LRATE: return yf_tenths(v, yf_inv(P5_T_LFO, t->p[P_LRATE]));
    case P_E6:                                          /* (the original's CUTOFF as measured, one scale for every sound: the
                                                         * same filter reads the same; with KEYBOARD it follows the key, not TRANS) */
        x = t->p[P_E6] + PRO_CUTN(t->p) + pro_cutoff(t->p);
        if (x >= 127)                                   /* (past the table's 127: the law itself, 7.1 + 14.02 a mark) */
            return yf_tenths(v, clamp((x * 1000 - 6399) / 1402, 0, 100));
        return yf_tenths(v, x <= 7 ? 0 : yf_inv(P5_T_CUT, x));   /* (0.7.4: the knob goes on under the value's 0: PRO_CUTN) */
    case PM_FATK: {                                     /* (0.7.4: to the original's 10, the value's 154) */
        int32_t i;
        x = PRO_FAX(t->p);
        for (i = 0; i < 100 && P5_T_FATK[i] < x; i++)
            ;
        return yf_tenths(v, i && x - P5_T_FATK[i - 1] < P5_T_FATK[i] - x ? i - 1 : i);
    }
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
        base = low ? a : a < b ? a : b;                 /* TRANS: the lower of the two, by octaves (QA Y70-05: MIDI IN, which has no
                                                         * TRANS, in tune); the other above it, up to the knob's whole way (QA
                                                         * Y70-16, JJ: B at its top no longer drags A up) */
        base = clamp(base, 0, 36) / 12 * 12;
        if (t->p[PM_TRK] != 1 && base - 12 != t->p[P_TRANS]) {   /* (QA Y70-34) the filter follows the key, not these two
                                                         * knobs: what TRANS moves it, CUTOFF takes back */
            int32_t c = t->p[P_E6] + PRO_CUTN(t->p) + pro_cutoff(t->p);
            yei_put(t, P_TRANS, base - 12);
            c = clamp(c - pro_cutoff(t->p), -40, 167);
            yei_put(t, PRO_CUTP, pro_cutp(t->p, c));
            yei_put(t, P_E6, clamp(c, 0, 127));
        }
        yei_put(t, P_TRANS, base - 12);
        yei_put(t, PRO_FRQA, (t->p[PRO_FRQA] & 64) | clamp(a - base, 0, YF_FMAX));
        if (!low)
            yei_put(t, P_E2, clamp(b - base, 0, YF_FMAX));
        return;
    case YF_KMIX:
        yei_put(t, PRO_WMIX, clamp((t->p[PRO_WMIX] > 100 ? 0 : t->p[PRO_WMIX]) + s, 0, 100));
        return;
    case YF_KPWB:
        yei_put(t, PRO_PWB, clamp((t->p[PRO_PWB] ? t->p[PRO_PWB] : 64) + s, 1, 127));
        return;
    case YF_KKBD:
        if (t->p[PM_LAW] >= 2)                          /* (the original's: OFF or FULL) */
            yei_put(t, PM_TRK, s > 0 ? 2 : 1);
        else
            yei_put(t, PM_TRK, YF_TRK[clamp((int32_t)yf_trk(t) + (s > 0 ? 1 : -1), 0, 2)]);
        return;
    default:
        return;
    }
}

static const yei_psec_t YF_KS_MOD[] = {{"POLY-MOD", 0, 1}, {"LFO", 2, 2, 1}, {"WHEEL-MOD", 3, 3, 2}, {"GLIDE", 4, 4, 1}, {0}},
                        YF_KS_FX[] = {{"SOUND", 0, 0}, {"REVERB", 1, 2, 2}, {"ECHO", 3, 6, 1}, {"OUTPUT", 7, 7}, {0}},
                        YF_KS_OSC[] = {{"OSC A", 0, 1}, {"OSC B", 2, 4, 1}, {"MIXER", 5, 7, 2}, {0}},
                        YF_KS_FLT[] = {{"FILTER", 0, 3}, {"FILTER", 4, 7}, {0}};   /* (one block on the original, its envelope in it) */
static const char *const YF_DIAL[YEI_NPG][8] = {
    {"FILT ENV", "OSC B", "FREQUENCY", "SOURCE MIX", "TIME", 0, 0, 0},
    {"FREQUENCY", "PULSE WIDTH", "FREQUENCY", "FINE", "PULSE WIDTH", "OSC A", "OSC B", "NOISE"},
    {"CUTOFF", "RESONANCE", "ENV AMOUNT", "KEYBOARD", "ATTACK", "DECAY", "SUSTAIN", "RELEASE"},
    {"VINTAGE", "TIME", "LEVEL", "HEADS", "TIME", "REPEAT", "LEVEL", "LEVEL"}};
static uint32_t yfive_kparam(uint32_t id)
{
    return id == YF_KFA ? PRO_FRQA : id == YF_KFB ? P_E2 : id == YF_KPWB ? PRO_PWB : id == YF_KMIX ? PRO_WMIX : P_COUNT;
}
static ypn_hold_t yf_seq;
static void yfive_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    if (t->p[PRO_WM] < 8) {                             /* (QA Y70-03) WHEEL-MOD: its LFO comes by the wheel alone: SEQ is the
                                                         * wheel all the way, and back (the wheel itself moved: its own again) */
        if (held > 0) {
            t->mw = t->mw ? 0 : 127;
            jr_seq_mw = t->mw ? (uint8_t)(1u + trk_index(t)) : 0;   /* (QA Y70-13: a load takes it back) */
            ui_say("WHEEL-MOD ", t->mw ? "ON" : "OFF");
        }
        return;
    }
    ypn_momentary(&yf_seq, t, P_LD_PIT, ypn_more(t->p[P_LD_PIT], 3), held, "VIBRATO ");
}

#define YF_NO {"", 0, YEI_K_NONE, 0, 0}
#define YF_PADS_(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o) \
    YF_P(a), YF_P(b), YF_P(c), YF_P(d), YF_P(e), YF_P(f), YF_P(g), YF_P(h), YF_P(i), YF_P(j), YF_P(k), YF_P(l), YF_P(m), YF_P(n), YF_P(o)
#define YF_PADS(x) YF_PADS_(x)
/* the sections (with the order above) */
static const yei_psec_t YF_SEC[] = {{"POLY-MOD", 0, 2}, {"LFO", 5, 7}, {"WHEEL-MOD", 8, 12},
                                    {"OSC A", 16, 18}, {"FILTER", 23, 23}, {"OSC B", 24, 28}, {0}};
static const yei_pad_t YF_PAD2[15] = {YF_PADS(YF_ORDER_2)};
const yei_panel_t YEI_PFIVE = {
    .tint = {{0xD1EB00, 0xFF8E00}, {0xD1EB00, 0xFFD900, 0xFF8E00}, {0xD1EB00, 0xF0DF00, 0xFFBE00, 0xFF8E00}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .engi = ENGI_POLYMOD,
    .logo = "J-PRO",
    .ename = "AMPLIFIER",
    .model = "PRO",
    .band = 0x62A3u,   /* #625518 */
    .band2 = 0x2901u,   /* #282209: the band at 22 % */
    .seg = 0xE66Bu,   /* #e3cf5c: the preset number, the bars' colour */
    .pg = {
        {"MOD", YF_COL1, {{"ENV", "POLY-MOD FILT ENV", P_E4, 0, 0}, {"B", "POLY-MOD OSC B", PRO_PMB, 0, 0},
                           {"FRQ", "LFO FREQUENCY", P_LRATE, 0, YF_COLLFO},
                           {"MIX", "SOURCE MIX", YF_KMIX, 0, 0}, {"TIM", "GLIDE", P_GLIDE, 0, 0}, YF_NO, YF_NO, YF_NO}},   /* (JJ, UX: four knobs, the top row) */
        {"OSC", YF_COL0, {{"FRQ", "OSC A FREQUENCY", YF_KFA, 0, 0}, {"PW", "OSC A PULSE WIDTH", P_ED_FX, 4, 0},
                           {"FRQ", "OSC B FREQUENCY", YF_KFB, 0, 0}, {"FIN", "OSC B FINE", PRO_FINEB, 0, 0},
                           {"PW", "OSC B PULSE WIDTH", YF_KPWB, 0, 0}, {"A", "OSC A", PRO_MIXA, 0, YF_COLLFO},
                           {"B", "OSC B", P_E3, 0, YF_COLLFO}, {"NOI", "NOISE", PRO_NOISE, 0, YF_COLLFO}}},
        {"FILTER", YF_COL1, {{"CUT", "CUTOFF", P_E6, 0, 0}, {"RES", "RESONANCE", P_E7, 0, 0},
                              {"ENV", "ENVELOPE AMOUNT", P_ED_FLT, 0, 0}, {"KBD", "KEYBOARD", YF_KKBD, 0, 0},
                              {"ATK", "FILTER ATTACK", PM_FATK, 0, 0}, {"DEC", "FILTER DECAY", PM_FDEC, 0, 0},
                              {"SUS", "FILTER SUSTAIN", PM_FSUS, 0, 0}, {"REL", "FILTER RELEASE", PM_FREL, 0, 0}}},
        YEI_FX_PAGE_INS(YF_COLFX),
    },
    .pad = {YF_PADS(YF_ORDER_1), YEI_PAD_FREE},
    .pad2 = YF_PAD2,
    .psec = YF_SEC,
    .pad_press = yfive_press,
    .pad_lit = yfive_lit,
    .seq_btn = yfive_seq,
    .seq_name = {"VIBRATO"},
    .page0 = 1,
    .kshow = yfive_kshow,
    .kturn = yfive_kturn,
    .kparam = yfive_kparam,
    .ksec = {YF_KS_MOD, YF_KS_OSC, YF_KS_FLT, YF_KS_FX},
    .kdial = YF_DIAL,
};
