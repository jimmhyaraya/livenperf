/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-PRO (POLYMOD, LIVEnPERF 1.1), engine 13. Since 2.6 the sound is the engine shared with the J Edition, shared/engines/
 * je_pro.c (its description there); here the places of its values, the knobs, the factory sounds and a sound of before
 * 2.6 made into this one's (polymod_from25). EDIT 1 and 2 as they were; EDIT 3: PW, TRK (how the cutoff follows the
 * key); ENV FLT: the filter's own envelope, POLY MOD's too. PLS's width: PW, and the track's SHP (LFO > SHP for PWM) */
#define PRO_WAVA P_E0
#define PRO_WAVB P_E1
#define PRO_TUNB P_E2
#define PRO_MIXB P_E3
#define PRO_PMOD P_E4
#define PRO_ROUT P_E5
#define PRO_CUT P_E6
#define PRO_RES P_E7
#define PRO_PW P_X0
#define PRO_TRACK(p) (p)[P_X1]         /* (OFF HALF FULL) */
#define PRO_FATK P_X8
#define PRO_FDEC P_X9
#define PRO_FSUS P_X10
#define PRO_FREL P_X11
#define PRO_WAS(t, id) pe_was(t, id)
/* (2.7) the places of je_pro.c's optional values (below: POLYMOD_XEDIT): the original's mixer and waves. Each 0, and A's
 * level 127, is the sound of 2.6. voice.c's part: the LFO's shapes (PRO_LFS 48 .. 63: bits 0 SAW, 1 TRI, 2 SQUARE summed;
 * with bit 3 in 16 .. 63, WHEEL-MOD's PW not on A), WHEEL-MOD (PRO_WM 8 .. 15: the wheel brings the LFO to bit 0 FREQ, 1 PW,
 * 2 FILTER, and is no vibrato; under 8: as 2.6), its SOURCE MIX (PRO_WMIX 1 .. 100 % noise), and the vibrato kept off A or
 * B (PRO_WMORE bits 5, 6: taken out of the pitch and given here, 1/16 semitones). CUTOFF past the value's 127: PRO_CUTP,
 * 0 .. 40 steps more */
#define PRO_MORE 1
#ifndef PRO_TEST_ROUT                  /* (tests/shared_pro_test.c: the engine whole, as the J Edition builds it) */
#define PRO_NO_ROUT 1
#endif
static int32_t lnp_pro_lfo16[NTRK];                    /* (a part each: two J-PRO parts render at once, one a core) */
#define PRO_TI ((uint32_t)(t - trk) % NTRK)
#define PRO_LFO16 lnp_pro_lfo16[PRO_TI]
/* (2.7, the Yei Edition's 0.7.3, JJ: ENV AMOUNT turned was heard as a staircase with the envelope up, as the cutoff's
 * knob was, je_common.h) the envelope's amount and what CUTOFF has past 10 glide as the cutoff's knob does, a block at a
 * time for the whole part (voice.c track_render: lnp_pro_block); a part that is silent: at the knobs at once, so a note
 * after a load starts where the sound has them. At rest the same numbers as before */
static int32_t lnp_pro_g[NTRK][2];   /* q8: ENV AMOUNT, CUT + */
/* (the Yei Edition's 0.7.8) POLY-MOD's FILT ENV amount as it reaches A's pitch: 35 ms after the knob (Q12), a step of it a
 * short glide; a part that was silent, or a jump of more than 32 (another sound): there at once */
static int32_t lnp_pro_pmq[NTRK];
static int32_t lnp_pro_pmodc(uint32_t ti)
{
    int32_t q = lnp_pro_pmq[ti], a = q >> 12, f = q & 4095;
    int32_t c0 = a * (4936 - 16 * a) / 30, c1 = (a + 1) * (4936 - 16 * (a + 1)) / 30;
    return c0 + (((c1 - c0) * f) >> 12);
}
#define PRO_PMODC(t, p, a) lnp_pro_pmodc(PRO_TI)
static uint8_t lnp_pro_gon[NTRK];                      /* the part sounded in the block before */
static uint32_t lnp_pro_tk[NTRK];        /* the part's blocks counted (F-ATTACK past 127, below) */
/* (the Yei Edition's 0.7.4) CUTOFF's steps past its value, P_X17: 1 .. 40 over a CUTOFF at 127; 41 .. 80 under one at 0,
 * to the original's 0.0; anywhere else none (a CC that brings the cutoff down drops them) */
static inline int32_t lnp_pro_cutn(const int16_t *p)
{
    int32_t n = p[P_X17];
    return p[P_E6] == 127 && n >= 1 && n <= 40 ? n : p[P_E6] == 0 && n >= 41 && n <= 80 ? 40 - n : 0;
}
static void lnp_pro_block(uint32_t ti, const int16_t *p, int sounding)
{
    int32_t to[2], d, r;
    uint32_t i;
    to[0] = p[P_ED_FLT] << 8, to[1] = lnp_pro_cutn(p) << 8;
    for (i = 0; i < 2u; i++) {
        d = to[i] - lnp_pro_g[ti][i], r = (d < 0 ? -d : d) >> 5;
        if (r < JE_CGL_MIN)
            r = JE_CGL_MIN;
        lnp_pro_g[ti][i] = sounding && lnp_pro_gon[ti] ? lnp_pro_g[ti][i] + clamp(d, -r, r) : to[i];
    }
    d = clamp(p[P_E4], 0, 127) << 12, r = d - lnp_pro_pmq[ti];
    lnp_pro_pmq[ti] = !(sounding && lnp_pro_gon[ti]) || r > (32 << 12) || r < -(32 << 12) || (r > -48 && r < 48) ? d
                      : lnp_pro_pmq[ti] + r / 48;
    lnp_pro_gon[ti] = (uint8_t)sounding;
    ++lnp_pro_tk[ti];
}
/* (2.7, the Yei Edition's 0.7.4) F-ATTACK past the value's 127, to 154: the original's knob from 8.4 to 10. The same
 * curve 16 times slower, the table 39 steps back, one block in 16. A value holds 127 at most (a record, the wire): the
 * steps more are P_X18's 1 .. 27, over an F-ATTACK at 127; its 0, every sound's of before: none. The knob: PRO_FATKD */
#define PRO_FAP P_X18
static inline int32_t lnp_pro_fax(const int16_t *p) { return p[P_X8] + (p[P_X8] == 127 ? clamp(p[PRO_FAP], 0, 27) : 0); }
#include "../../shared/engines/je_pro_laws.h"           /* (the original's laws: one code with the Yei Edition) */
static inline uint32_t lnp_pro_fak(const int16_t *p, uint32_t ti) { return je_pro_fatk(lnp_pro_fax(p), lnp_pro_tk[ti]); }
#define PRO_FATKK(p) lnp_pro_fak(p, PRO_TI)
#define PRO_CUTX(p) lnp_pro_g[PRO_TI][1]
/* (after 2.7) the original's laws, a sound's own mark: P_X19's bit 0 (0 in every sound of 2.7 and before: those play as
 * they did). With it the sound is one of the original's programs as the Yei Edition plays it (its PM_LAW 3 with
 * PRO_CUTP set): the pulse's width goes all the way and closes, B in LO FREQ runs at the original knob's rates and the
 * LFO on B moves that rate, B reaches the filter and A's pulse width as measured, the envelopes' DECAY and RELEASE are
 * the original's times (voice.c esync_coef for the amplifier's) and the filter envelope reaches 11.2 octaves. A sound
 * brought over from the Yei Edition has it; nothing on the unit sets it yet */
#define LNP_PRO_ORIG(p) ((p)[P_X19] & 1)
#define PRO_WFULL(p) LNP_PRO_ORIG(p)
#define PRO_BFILT(p) (!LNP_PRO_ORIG(p) ? 99 : ((p)[P_E1] & 3) == 3 ? je_pro_bfilt_lo((p)[P_X6]) : JE_PRO_BFILT_AUDIO)
/* (B's saw shuts A's pulse; the Yei Edition 0.7.9) */
#define PRO_BPW(p) (!LNP_PRO_ORIG(p) ? 142 : ((p)[P_E1] & 3) == 0 || ((p)[P_X3] & 2) ? JE_PRO_BPW_SAW : JE_PRO_BPW)
/* (.. and B in LO FREQ runs on, each voice at its own point of the wave) */
#define PRO_LOPH(t, v) (LNP_PRO_ORIG((t)->p) && ((t)->p[P_E1] & 3) == 3 ? \
                        ((uint32_t)((v) - (t)->v) + 1u) * 0x9E3779B9u + lnp_pro_tk[PRO_TI] * 0x00C6EF37u : 0u)
#define PRO_LORATE(p, t) (LNP_PRO_ORIG(p) ? je_pro_lo(t) : (uint32_t)((t) * (t) / 4 + 1) * 24348u)
#define PRO_LOMOD(p, r, l) (LNP_PRO_ORIG(p) && (l) ? je_pro_lomod(r, l) : (r))
#define PRO_EPWX(p) (LNP_PRO_ORIG(p) ? je_pro_epwx(clamp((p)[PRO_PMOD], 0, 127)) : 16)   /* (the Yei Edition 0.7.7: J-PRO's sound 2) */
/* the RELEASE switch off (P_X19's bit 1; the Yei Edition's PRO_PMDST bit 6): the two envelopes' RELEASE the short
 * one, never past the table's 40, the knobs' values kept. Its 0, every sound of before: RELEASE on */
#define LNP_PRO_RELOFF(p) (((p)[P_X19] & 2) != 0)
#define PRO_SW_RELOFF(p) LNP_PRO_RELOFF(p)
#define PRO_SW_RELSET(p, off) ((p)[P_X19] = (int16_t)(((p)[P_X19] & ~2) | ((off) ? 2 : 0)))
static inline uint32_t lnp_pro_envk(const int16_t *p, uint32_t id, uint32_t ti, int rel)
{
    uint32_t i = (uint32_t)p[id] & 127u, x = LNP_PRO_ORIG(p) ? i * 165u / 127u : i;
    if (rel && LNP_PRO_RELOFF(p))
        return ENV_EXP[x < 40u ? x : 40u];
    return LNP_PRO_ORIG(p) ? je_pro_envk(i, lnp_pro_tk[ti]) : ENV_EXP[i];
}
#define PRO_EXPK(p, id, rel) lnp_pro_envk(p, id, PRO_TI, rel)
#define PRO_FENV(e, p) (LNP_PRO_ORIG(p) ? JE_PRO_FENV(e, lnp_pro_g[PRO_TI][0]) : (int32_t)(((int64_t)(e) * lnp_pro_g[PRO_TI][0]) >> 15))
#define LNP_PRO_WM(p) ((p)[P_X16] >= 8)
#define PRO_NOISE P_X2
#define PRO_WMORE P_X3
#define PRO_PWB P_X4
#define PRO_PMDST P_X5
#define PRO_PMB P_X6
#define PRO_FINEB P_X7
/* (A's level is kept as how far it is turned down, 127 - level: 0, what a sound of 2.6 has in every one of these
 * places, is then A full whatever path brings it: a 2.6 editor's 96 values, a file of before. The knob: PRO_MIXA below) */
#define PRO_ACUT(p) clamp((p)[P_X12], 0, 127)
#define PRO_FRQA P_X13
#define PRO_LFS P_X14
#define PRO_WMIX P_X15
#define PRO_WM P_X16
#define PRO_CUTP P_X17
#ifdef PRO_TEST_OLD                    /* (tests/shared_pro_test.c: the engine as the J Edition builds it, every law) */
#undef JE_OLD_LAW
#define JE_OLD_LAW 1
#define PRO_LAW P_X23                  /* (no value of the engine's here) */
#endif
#define PRO_SPLIT(t) CV_ON(t)                          /* (voice.c cv_go: its voices on both cores this block) */
#include "../../shared/engines/je_pro.c"
#ifdef PRO_TEST_OLD
#undef JE_OLD_LAW
#define JE_OLD_LAW 0
#endif

static const char *const N_PM_WA[] = {"SAW", "PLS", "SAWS", "PLSS"};
static const char *const N_PM_WB[] = {"SAW", "TRI", "PLS", "LOFRQ"};
static const char *const N_PM_RT[] = {"E>A", "B>A", "E>PW", "B>PW", "B>FL", "ALL"};
static const char *const N_PM_TK[] = {"OFF", "1/2", "1/1"};

static const preset_t POLYMOD_PRESETS[] = {
    /* name, {WAVA, WAVB, TUNB, MIXB, PMOD, ROUT, CUT, RES}, {A D S R}, fenv, mono. (2.6) The J Edition's, by its table
     * (after 2.7: each the original's kind, as je_pro_sw.h pro_sw_new makes it: POLY MOD's two amounts, PMOD the
     * envelope's and PMX's the oscillator B's, and its destinations; ROUT, what it had, read by nothing);
     * 0 .. 11 are the numbers 2.5's banks name: each has the sound nearest to what it had. GLIDE: its ms an octave (39
     * 49 56) on this scale */
    {"SYNC SWEEP", {2, 0, 7, 0, 70, 0, 100, 24}, {0, 96, 94, 36}, 10, 1, FX(0, 10, 0, 0), XP(P_GLIDE + 1, 50)},
    {"POLY BRASS", {0, 0, 7, 70, 0, 0, 52, 20}, {18, 86, 103, 46}, 22, 0, FX(0, 20, 0, 0)},
    {"BELL MOD", {1, 1, 19, 60, 0, 3, 80, 16}, {0, 78, 64, 68}, 6, 0, FX(0, 20, 0, 0)},
    {"CHOIR PAD", {0, 3, 20, 0, 0, 4, 58, 34}, {56, 94, 112, 87}, 10, 0, FX(0, 40, 0, 0)},
    {"INIT", {0, 0, 7, 60, 0, 0, 70, 16}, {0, 64, 127, 20}, 0, 0, FX(0, 0, 0, 0)},
    {"POLY PAD", {0, 0, 12, 50, 0, 0, 56, 8}, {66, 94, 116, 87}, 10, 0, FX(0, 40, 0, 0)},
    {"PWM STRING", {1, 3, 0, 0, 0, 3, 64, 8}, {47, 94, 121, 77}, 5, 0, FX(0, 30, 0, 0)},
    {"BELL HAZE", {0, 1, 19, 40, 0, 4, 66, 16}, {37, 94, 103, 96}, 5, 0, FX(0, 30, 0, 0)},
    {"SYNC BRASS", {2, 0, 5, 0, 36, 0, 60, 16}, {10, 86, 103, 46}, 18, 0, FX(0, 20, 0, 0)},
    {"GROWL BASS", {2, 0, 7, 40, 0, 1, 78, 32}, {0, 76, 94, 24}, 25, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -24)},
    {"SNAP KEYS", {1, 0, 12, 40, 0, 0, 80, 24}, {0, 94, 0, 24}, 25, 0, FX(0, 0, 0, 0)},
    {"SWEEP LEAD", {2, 2, 12, 0, 84, 0, 70, 24}, {2, 86, 112, 40}, 15, 1, FX(0, 0, 0, 0), XP(P_GLIDE + 1, 56)},
    {"SCREAM", {2, 0, 0, 0, 110, 0, 84, 36}, {0, 86, 103, 36}, 15, 1, FX(0, 0, 0, 0), XP(P_GLIDE + 1, 54)},
    {"SHARD BELL", {1, 1, 24, 30, 0, 1, 95, 8}, {0, 86, 0, 90}, 0, 0, FX(0, 20, 0, 0)},
    {"80S SYNC", {2, 2, 0, 40, 64, 0, 80, 16}, {2, 78, 94, 36}, 10, 1, FX(0, 10, 0, 0), XP(P_GLIDE + 1, 50)},
    {"WAH CHORD", {0, 3, 30, 0, 0, 4, 60, 40}, {0, 64, 127, 36}, 0, 0, FX(0, 20, 0, 0)},
    {"QUACK BASS", {0, 0, 12, 80, 0, 0, 30, 50}, {0, 70, 77, 24}, 30, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -24)},   /* (MIXB 60 there: its level) */
};
#define PMX(pw, trk, dst, pmb, a, d, s, r) {pw, trk, 0, 0, 0, dst, pmb, 0, a, d, s, r}
enum { POLYMOD_NX = 12 };                 /* how many P_X a preset's row has (2.7: 24 in all, the rest at their defaults) */
static const int8_t POLYMOD_X[][POLYMOD_NX] = {               /* PW TRK, POLY MOD's destinations (8: the kind) and B's amount, ENV FLT's ATK DEC SUS REL */
    PMX(0, 2, 9, 0, 0, 102, 30, 60), /* SYNC SWEEP */
    PMX(0, 1, 8, 0, 50, 92, 86, 50), /* POLY BRASS */
    PMX(0, 2, 10, 44, 0, 86, 40, 74), /* BELL MOD */
    PMX(0, 1, 12, 15, 70, 98, 96, 86), /* CHOIR PAD */
    PMX(0, 1, 8, 0, 0, 84, 64, 50), /* INIT */
    PMX(0, 1, 8, 0, 80, 102, 100, 88), /* POLY PAD */
    PMX(0, 1, 10, 26, 60, 96, 100, 78), /* PWM STRING */
    PMX(0, 2, 12, 24, 50, 100, 80, 96), /* BELL HAZE */
    PMX(0, 1, 9, 0, 46, 94, 72, 50), /* SYNC BRASS */
    PMX(0, 1, 9, 76, 0, 86, 70, 40), /* GROWL BASS */
    PMX(40, 2, 8, 0, 0, 90, 0, 30), /* SNAP KEYS */
    PMX(0, 1, 9, 0, 76, 112, 40, 60), /* SWEEP LEAD */
    PMX(0, 1, 9, 0, 0, 110, 50, 50), /* SCREAM */
    PMX(0, 2, 9, 110, 0, 90, 0, 90), /* SHARD BELL */
    PMX(0, 1, 9, 0, 0, 98, 0, 50), /* 80S SYNC */
    PMX(0, 1, 12, 30, 0, 84, 64, 50), /* WAH CHORD */
    PMX(0, 1, 8, 0, 56, 84, 60, 30), /* QUACK BASS */
};
#undef PMX
_Static_assert(NELEM(POLYMOD_X) == NELEM(POLYMOD_PRESETS), "a row of P_X a preset");

static void polymod_spread(track_t *t, voice_t *v, uint32_t r)
{
    v->ph[0] += r;
    v->ph[1] += uni_turns(r, v->pitch16, t->p[P_E2] * 16);
}

/* a USER sound of the POLYMOD of before 2.6. The old one, against je_pro.c: one envelope for both; the volume straight
 * with it; FILTER ENV half as far; the feedback 3.81 at 127 (4.85 now); a pulse 6 dB under the saw's height; SHP an
 * eighth of a turn of width (a half now); POLY MOD linear, B's saw and pulse centred on 0: E>A up to an octave, B>A +-1
 * of the frequency, E>PW and B>PW a quarter of a turn, B>FL +-16 steps */
UI_SMALL static void polymod_from25(int16_t *p)
{
    int32_t wa = p[P_E0] & 3, wb = p[P_E1] & 3, pa = wa & 1, a = clamp(p[P_E4], 0, 127), i, c, tr = p[P_ED_FX];
    int32_t off = wb == 0 || wb == 2;                   /* B from 0 up now */
    for (i = 0; i < 4; i++)                             /* the filter's envelope: the volume's */
        p[P_X8 + i] = p[P_ATK + i];
    p[P_X0] = 0, p[P_X1] = 1;
    p[P_ATK] = (int16_t)(p[P_ATK] - p[P_ATK] / 16);     /* the volume's by the new law, as long and as loud */
    if (p[P_SUS] > 0)
        p[P_SUS] = (int16_t)clamp((p[P_SUS] * 250 + 4318) / 284, 0, 127);
    if (p[P_SUS] < 127)
        p[P_DEC] = (int16_t)clamp(p[P_DEC] + 6, 0, 127);
    p[P_REL] = (int16_t)clamp(p[P_REL] + 6, 0, 127);
    p[P_ED_FLT] = (int16_t)(p[P_ED_FLT] / 2);
    p[P_E7] = (int16_t)((p[P_E7] * 100 + 63) / 127);
    p[P_ED_SHP] = (int16_t)(p[P_ED_SHP] / 4), p[P_LD_SHP] = (int16_t)(p[P_LD_SHP] / 4);
    if (((p[P_AT] >> 4) & 7) == 3)                      /* (AFTERTOUCH to SHAPE: lnp_core.h LNP_AT_*, its AMOUNT) */
        p[P_AT] = (int16_t)((p[P_AT] & 127) + (p[P_AT] >> 7) / 4 * 128);
    if (pa)                                             /* (the pulse twice as high) */
        tr -= 12;
    if (pa && wb != 2)                                  /* B's level against A's */
        p[P_E3] = (int16_t)clamp(p[P_E3] * 2, 0, 127);
    else if (!pa && wb == 2)
        p[P_E3] = (int16_t)(p[P_E3] / 2);
    switch (a ? p[P_E5] : -1) {
    case PRO_R_EA: case PRO_R_ALL:                      /* as high: 3072 log2(1 + a / 127), 1/256 semitone */
        c = a * (171 * 128 - 44 * a) / 127 * 24 / 127;
        for (i = 0; i < 127 && i * (4936 - 16 * i) / 30 < c; i++)
            ;
        a = i;
        break;
    case PRO_R_BA:
        a = clamp(a * 37 / 16, 0, wa < 2 ? 72 : 127);   /* (not synced, in octaves it goes sharp: 17 cents at 72, 50 at */
        if (off && wa < 2)                              /* 127; and from 0 up, out of tune) */
            p[P_E1] = 1;
        break;
    case PRO_R_EPW: a = (a + 2) / 4; break;
    case PRO_R_BPW:
        if (off)
            p[P_X0] = (int16_t)(-a * 32 / 127);
        a = (a * 29 + 32) / 64;
        break;
    case PRO_R_BFL:
        if (off)
            p[P_E6] = (int16_t)clamp(p[P_E6] - a * 16 / 127, 0, 127);
        a = (a * 21 + 32) / 64;
        break;
    default: break;
    }
    p[P_E4] = (int16_t)a;
    p[P_ED_FX] = (int16_t)clamp(tr - 2, -64, 63);       /* (2.7: 1 dB, the filter that keeps its body under resonance) */
}

/* (2.7) the original's mixer, waves and WHEEL-MOD (je_pro.c's optional values; voice.c): P_X2 .. 7 and 12 .. 17. Every one
 * at its default is the sound of 2.6. A USER record keeps them packed (lnp_xpack.h LNP_XPK_PRO) */
static const int8_t POLYMOD_XPK[] = {LNP_XPK_PRO(LNP_XPK_ROW) -1};
_Static_assert(0 LNP_XPK_PRO(LNP_XPK_SUM) <= LNP_XPK_BITS, "J-PRO's packed values fit");
static const param_desc_t POLYMOD_XEDIT[NPX] = {
    [0] = {"PW", F_PW, -64, 63, 0, 0, "\143"}, [1] = {"TRK", F_ENUM, 0, 2, 1, N_PM_TK, 0},
    [8] = {"ATK", F_TIME, 0, 127, 0, 0, 0}, [9] = {"DEC", F_TIME, 0, 127, 84, 0, 0},
    [10] = {"SUS", F_PCT, 0, 127, 64, 0, 0}, [11] = {"REL", F_TIME, 0, 127, 50, 0, 0},
    [2] = {"NOIS", F_PCT, 0, 127, 0, 0, 0}, [3] = {"WAV+", F_INT, 0, 127, 0, 0, 0}, [4] = {"PWB", F_PCT, 0, 127, 0, 0, 0},
    [5] = {"DEST", F_INT, 0, 63, 0, 0, 0}, [6] = {"OSCB", F_PCT, 0, 127, 0, 0, 0}, [7] = {"FINB", F_PCT, 0, 127, 0, 0, 0},
    [12] = {"ACUT", F_PCT, 0, 127, 0, 0, 0}, [13] = {"FRQA", F_INT, 0, 112, 0, 0, "st"}, [14] = {"LFS", F_INT, 0, 63, 0, 0, 0},
    [15] = {"MIX", F_INT, 0, 100, 0, 0, "%"}, [16] = {"WMOD", F_INT, 0, 15, 0, 0, 0}, [17] = {"CUT+", F_INT, 0, 80, 0, 0, 0}, [18] = {"ATK+", F_INT, 0, 27, 0, 0, 0},
    [19] = {"ORIG", F_INT, 0, 3, 0, 0, 0},              /* (LNP_PRO_ORIG: the original's laws) */
};

/* (2.7, UX 24-Dec) the original's switches as groups, a knob each (shared/engines/je_pro_sw.h: what each means in the
 * values above). WHEEL-MOD is on from PRO_WM 8; the filter's KEYBOARD: TRK's FULL and OFF, its 1/2 a sound of before.
 * Two dials over more than a value: the cutoff, PRO_CUT and PRO_CUTP as one 0 .. 207 (40 steps under the value's 0, 40 over its 127), and A's
 * FREQUENCY, PRO_FRQA without the bit of B's KEYBOARD; and the two WIDTHs, 0.0 .. 10 with the square at 5.0 both. No RELEASE switch yet (it comes with the original's envelope
 * laws) */
#define PRO_SW_WMON(p) ((p)[PRO_WM] >= 8)
#define PRO_SW_WM0 8
#define PRO_SW_TRK P_X1
#define PRO_SW_TRK_ON 2
#define PRO_SW_TRK_OFF 0
/* (a sound of before in LO FREQ: B was not in the mixer; the original's kind has it there at its level: that level
 * to 0, the same sound) */
#define PRO_SW_ONNEW(p) do { if (((p)[PRO_WAVB] & 3) == 3) (p)[PRO_MIXB] = 0; } while (0)
#if !BOARD_SMK37
#define JE_NO_WHEEL 1
#endif
#include "../../shared/engines/je_pro_sw.h"
#undef JE_NO_WHEEL
/* (after 2.7) no sound of PRO_ROUT's kind is played: one amount and a route, 2.6's and every factory sound's. Each is
 * made the original's kind as it comes into a part (a preset, a USER sound, a song, the web app: wherever J-DX7's patch
 * is fetched, engines.c), the same sound but the route ALL, and je_pro.c has none of that kind's code (PRO_NO_ROUT) */
static void lnp_pro_loaded(const track_t *t)
{
    uint32_t tr = (uint32_t)(t - trk);
    if (tr < NTRK && t->eng_req == ENGI_POLYMOD)
        pro_sw_new(trk[tr].p);
}
/* The panel's places over several values (core.h synsw_t): six dials, then the original's switches, one a place (Jim
 * 2026-12-25: a knob a switch, none grouped): each is lamp `& 7` of je_pro_sw.h's group `>> 4` */
enum { PRO_CUTALL = P_SW0, PRO_FRQAK, PRO_PWAK, PRO_PWBK, PRO_MIXA, PRO_FATKD, PRO_S0,
       PRO_S_PMA = PRO_S0, PRO_S_PMW, PRO_S_PMF, PRO_S_LSAW, PRO_S_LTRI, PRO_S_LSQR, PRO_S_ASAW, PRO_S_APLS, PRO_S_SYNC,
       PRO_S_BSAW, PRO_S_BTRI, PRO_S_BPLS, PRO_S_BLO, PRO_S_BKBD, PRO_S_FKBD, PRO_S_REL,
       PRO_S_WFA, PRO_S_WFB, PRO_S_WPA, PRO_S_WPB, PRO_S_WFL, PRO_S_END };
_Static_assert(PRO_S_END <= P_SW0 + P_SWN, "the places' ids");
#define PRO_LAMP(g, k) (uint8_t)((g) << 4 | (k))
static const uint8_t PRO_LAMPS[] = {
    PRO_LAMP(PRO_SW_PMDST, 0), PRO_LAMP(PRO_SW_PMDST, 1), PRO_LAMP(PRO_SW_PMDST, 2),
    PRO_LAMP(PRO_SW_LFO, 0), PRO_LAMP(PRO_SW_LFO, 1), PRO_LAMP(PRO_SW_LFO, 2),
    PRO_LAMP(PRO_SW_WAVA, 0), PRO_LAMP(PRO_SW_WAVA, 1), PRO_LAMP(PRO_SW_SYNC, 0),
    PRO_LAMP(PRO_SW_WAVB, 0), PRO_LAMP(PRO_SW_WAVB, 1), PRO_LAMP(PRO_SW_WAVB, 2),
    PRO_LAMP(PRO_SW_BMODE, 0), PRO_LAMP(PRO_SW_BMODE, 1), PRO_LAMP(PRO_SW_FKBD, 0), PRO_LAMP(PRO_SW_REL, 0),
#if BOARD_SMK37
    PRO_LAMP(PRO_SW_WMFREQ, 0), PRO_LAMP(PRO_SW_WMFREQ, 1),
    PRO_LAMP(PRO_SW_WMREST, 0), PRO_LAMP(PRO_SW_WMREST, 1), PRO_LAMP(PRO_SW_WMREST, 2),
#endif
};
UI_SMALL static int32_t polymod_swv(int16_t *p, uint32_t g, int32_t set, const char **old)
{
    int32_t v;
    *old = 0;
    switch (g + P_SW0) {
    case PRO_CUTALL:
        v = set < 0 ? clamp(p[PRO_CUT], 0, 127) + lnp_pro_cutn(p) : set - 40;   /* (-40 .. 167, the knob's 0 .. 207) */
        if (set >= 0)
            p[PRO_CUT] = (int16_t)clamp(v, 0, 127), p[PRO_CUTP] = (int16_t)(v > 127 ? v - 127 : v < 0 ? 40 - v : 0);
        return v + 40;
    case PRO_FATKD:                                      /* (the filter's ATTACK, 0 .. 154 over its value and PRO_FAP) */
        if (set >= 0)
            p[P_X8] = (int16_t)(set > 127 ? 127 : set), p[PRO_FAP] = (int16_t)(set > 127 ? set - 127 : 0);
        return lnp_pro_fax(p);
    case PRO_FRQAK:
        if (set >= 0)
            p[PRO_FRQA] = (int16_t)((p[PRO_FRQA] & 64) | set);
        return clamp(p[PRO_FRQA] & 63, 0, 48);
    case PRO_PWAK:                                       /* (UX: the two widths on one scale, the square at 5.0) */
        if (set >= 0)
            p[PRO_PW] = (int16_t)(set - 64);
        return clamp(p[PRO_PW] + 64, 0, 127);
    case PRO_PWBK:                                       /* (B's: 0, what every sound of before has, is the square, 64) */
        if (set >= 0)
            p[PRO_PWB] = (int16_t)(set < 1 ? 1 : set);
        return p[PRO_PWB] ? clamp(p[PRO_PWB], 1, 127) : 64;
    case PRO_MIXA:                                       /* (A's level, kept as 127 - level: PRO_ACUT) */
        if (set >= 0)
            p[P_X12] = (int16_t)(127 - set);
        return 127 - clamp(p[P_X12], 0, 127);
    default: break;
    }
    g -= PRO_S0 - P_SW0;
    if (g >= sizeof PRO_LAMPS)
        return 0;
    {
        uint32_t k = PRO_LAMPS[g] & 15u, m = pro_sw_get(p, PRO_LAMPS[g] >> 4, old);
        if (set >= 0) {
            m = (m & ~(1u << k)) | (set ? 1u : 0u) << k;
            pro_sw_set(p, PRO_LAMPS[g] >> 4, m);
            m = pro_sw_get(p, PRO_LAMPS[g] >> 4, old);
        }
        return (int32_t)(m >> k & 1u);
    }
}
#define PSW(i) [(i) - P_SW0]
static const synsws_t POLYMOD_SW = {polymod_swv, {
    PSW(PRO_CUTALL) = {207, P_E6, "CUT"}, PSW(PRO_FRQAK) = {48, 0, "FRQA"}, PSW(PRO_PWAK) = {127, P_X0, "PW"},
    PSW(PRO_PWBK) = {127, P_X4, "PWB"}, PSW(PRO_MIXA) = {127, 0, "MIXA"}, PSW(PRO_FATKD) = {154, P_X8, "ATK"},
    PSW(PRO_S_PMA) = {1, 0, "FRQ A"}, PSW(PRO_S_PMW) = {1, 0, "PW A"}, PSW(PRO_S_PMF) = {1, 0, "FILT"},
    PSW(PRO_S_LSAW) = {1, 0, "SAW"}, PSW(PRO_S_LTRI) = {1, 0, "TRI"}, PSW(PRO_S_LSQR) = {1, 0, "SQR"},
    PSW(PRO_S_ASAW) = {1, 0, "SAW"}, PSW(PRO_S_APLS) = {1, 0, "PLS"}, PSW(PRO_S_SYNC) = {1, 0, "SYNC"},
    PSW(PRO_S_BSAW) = {1, 0, "SAW"}, PSW(PRO_S_BTRI) = {1, 0, "TRI"}, PSW(PRO_S_BPLS) = {1, 0, "PLS"},
    PSW(PRO_S_BLO) = {1, 0, "LO FR"}, PSW(PRO_S_BKBD) = {1, 0, "KEYB"}, PSW(PRO_S_FKBD) = {1, 0, "KEYB"},
    PSW(PRO_S_REL) = {1, 0, "REL"},
#if BOARD_SMK37
    PSW(PRO_S_WFA) = {1, 0, "FRQ A"}, PSW(PRO_S_WFB) = {1, 0, "FRQ B"}, PSW(PRO_S_WPA) = {1, 0, "PW A"},
    PSW(PRO_S_WPB) = {1, 0, "PW B"}, PSW(PRO_S_WFL) = {1, 0, "FILT"},
#endif
}};
#undef PSW
/* LFO > WAVE turns nothing once the panel's three shapes are set (voice.c lfo_wave) */
static const param_desc_t PRO_PD_NONE = {"--", F_INT, 0, 0, 0, 0, 0};
static const param_desc_t *polymod_cdesc(const track_t *t, uint32_t id)
{
    return id == P_LWAVE && (t->p[PRO_LFS] & 0x70) == 0x30 ? &PRO_PD_NONE : 0;
}
/* (2.7) the panel, from the shared list (lnp_panel.h) */
static const synpanel_t POLYMOD_PANEL = {
#define JE_PANEL_LIST "../../shared/engines/je_pro_panel.h"
#include "lnp_panel.h"
};
static const engine_t ENG_POLYMOD = {
    "J-PRO", {"OSC", "MOD+FLT"},
    {
        {"WAVA", F_ENUM, 0, 3, 0, N_PM_WA, 0},
        {"WAVB", F_ENUM, 0, 3, 0, N_PM_WB, 0},
        {"TUNB", F_INT, 0, 36, 7, 0, "st"},
        {"MIXB", F_PCT, 0, 127, 60, 0, 0},
        {"FENV", F_PCT, 0, 127, 0, 0, 0},              /* (2.7, UX: the FM-1 shows these under the knobs) */
        {"ROUT", F_ENUM, 0, 5, 0, N_PM_RT, 0},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 16, 0, 0},
    },
    POLYMOD_PRESETS, NELEM(POLYMOD_PRESETS), 1, pro_note_on, pro_render,
    0xE8A4, {P_E4, P_E6, P_E7, P_REL}, .amp = pro_amp, .spread = polymod_spread,
    .xedit = POLYMOD_XEDIT, .xn = NPX, .xpw = POLYMOD_NX, .xpk = POLYMOD_XPK, .xpre = POLYMOD_X[0], .fenv = pro_fenv, .from25 = polymod_from25, .xtitle = {"MORE"}, .sw = &POLYMOD_SW,
    .panel = &POLYMOD_PANEL, .cdesc = polymod_cdesc,
};
