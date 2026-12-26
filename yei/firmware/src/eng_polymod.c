/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* POLYMOD (J-PRO, engine 15: core.h ENGI_POLYMOD), five voices: the 1978 five-voice polysynth's sound. The engine is
 * shared with LIVEnPERF: shared/engines/je_pro.c (its description there). Here: where its values are, the pages, the
 * knobs, the factory sounds.
 *   WAVA  oscillator A: SAW, PLS, SAWS, PLSS (S: hard-synced to B)
 *   WAVB  oscillator B: SAW, TRI, PLS, LOW (a low-frequency B: an LFO for POLY MOD, not heard)
 *   TUNB  B above A, in semitones (LOW: its rate, 0.25 .. 80 Hz)        MIXB  B's level in the mix
 *   PMOD  the POLY MOD amount; ROUT where it goes: E>A (envelope to A's pitch), B>A, E>PW, B>PW, B>FL, ALL
 *   CUT   the filter's cutoff; RES its resonance                       P_ED_FX  PW, the pulse's width (0: the square)
 *   PM_LAW 0: a sound saved before 0.6.4, which plays as it did (pro_render_063); 1: by the service manual (the factory
 *          sounds and what is saved from them)
 *   PM_FATK FDEC FSUS FREL  the filter's own envelope, POLY MOD's too (0 0 127 0 without the mark: the volume's)
 *   PM_TRK KEY TRACK: 0 a fifth an octave (what it always was), 1 none, 2 an octave an octave */
#define PM_FATK P_FM1_ATK              /* (the retired DIGITAL's operator values: every store keeps them) */
#define PM_FDEC P_FM1_DEC
#define PM_FSUS P_FM1_SUS
#define PM_FREL P_FM1_REL
#define PM_LAW P_FM2_ATK
#define PM_TRK P_FM2_DEC
#define PRO_WAVA P_E0
#define PRO_WAVB P_E1
#define PRO_TUNB P_E2
#define PRO_MIXB P_E3
#define PRO_PMOD P_E4
#define PRO_ROUT P_E5
#define PRO_CUT P_E6
#define PRO_RES P_E7
#define PRO_PW P_ED_FX
#define PRO_FATK PM_FATK
#define PRO_FDEC PM_FDEC
#define PRO_FSUS PM_FSUS
#define PRO_FREL PM_FREL
#define PRO_LAW PM_LAW
#define PRO_MORE 1                     /* the original's mixer and waves (je_pro.c): 0 in every sound of before */
#define PRO_MIXA P_FM2_SUS             /* (an operator's sustain: 127 in every store) */
#define PRO_NOISE P_FM2_REL
#define PRO_WMORE P_FM3_ATK
#define PRO_PWB P_FM3_DEC
#define PRO_PMDST P_FM3_REL
#define PRO_PMB P_FM4_ATK
#define PRO_FINEB P_FM4_REL
#define PRO_FRQA P_FM4_DEC
#define PRO_LFS P_FM3_SUS              /* (0.7) 16 .. 63 (bit 4, not bit 6): bit 3 WHEEL-MOD's PW not on A; with bit 5 too the LFO's shapes summed, bits 0 SAW 1 TRI 2 SQUARE (voice.c lfo_wave); else, every store's: as before */
#define PRO_WMIX P_FM4_SUS             /* (0.7) WHEEL-MOD's SOURCE MIX (voice.c): 1 .. 100 % noise, the rest the LFO; 0 and 127 (every store's): the LFO alone */
#define PRO_CUTP P_FM1_LEVEL           /* (0.7) the original's programs (PM_LAW 3): CUTOFF past the value's 127, 1 .. 40 steps more
                                        * (the sheets' 8.6 .. 10 with KEYBOARD); 0 and the rest (every store's): none */
#define PRO_LOWAVE(p) ((p)[PRO_CUTP] <= 80 || ((p)[PM_LAW] == 3 && (p)[PRO_CUTP] != 127))   /* (.. and the mark of LO FREQ by B's lit wave, B in the mixer: any value but
                                                * every store's 127; the pads set it, yei_panels_five.c) */
#include JE_SRC(je_pro_laws.h)             /* (the original's laws: one code with LIVEnPERF) */
#define PRO_WFULL(p) ((p)[PM_LAW] == 3 && (p)[PRO_CUTP] != 127)   /* (the original's programs, from this build on) */
/* the same programs: B on the filter (shared/engines/je_pro_laws.h) */
#define PRO_BFILT(p) (!PRO_WFULL(p) ? 99 : ((p)[P_E1] & 3) == 3 ? je_pro_bfilt_lo((p)[PRO_PMB]) : JE_PRO_BFILT_AUDIO)
/* (.. and B on A's pulse width: a triangle narrows it and never closes it; a saw closes it for most of its ramp, see
 * JE_PRO_BPW_SAW in shared/engines/je_pro_laws.h. 0.7.2 read "never silent" on a chord whose voices take turns) */
#define PRO_BPW(p) (!PRO_WFULL(p) ? 142 : ((p)[P_E1] & 3) == 0 || ((p)[PRO_WMORE] & 2) ? JE_PRO_BPW_SAW : JE_PRO_BPW)
/* (0.7.9) LO FREQ on the same programs: a voice that starts from silence finds B where it would be had it never stopped,
 * each voice somewhere else (the original's oscillators run on: Sawtooth Arpeggiator's chord sounds a note at a time) */
static inline uint32_t yei_pro_loph(uint32_t i)        /* i: the voice's place in its part */
{
    extern uint32_t yei_pro_tick;
    return (i + 1u) * 0x9E3779B9u + yei_pro_tick * 0x00C6EF37u;
}
#define PRO_LOPH(t, v) (PRO_WFULL((t)->p) && ((t)->p[P_E1] & 3) == 3 ? yei_pro_loph((uint32_t)((v) - (t)->v)) : 0u)
#define PRO_EPWX(p) (PRO_WFULL(p) ? je_pro_epwx(clamp((p)[PRO_PMOD], 0, 127)) : 16)
/* (0.7.8, JJ 30: Slow Sync Sweep, POLY-MOD's FILT ENV turned: the sweep moved in steps) the amount as the envelope's
 * reach on A's pitch takes it: after the knob, 35 ms behind (Q12; yei_pro_block moves it once a block), so a step
 * of the knob, up to 0.64 semitone of a synced A, is a short glide. At rest: the amount itself, bit for bit. A part
 * that is silent, or a jump of more than 32 (another sound): there at once */
static int32_t yei_pmq[NTRK];
static int32_t yei_pro_pmodc(const track_t *t)
{
    int32_t q = yei_pmq[(uint32_t)(t - trk) % NTRK], a = q >> 12, f = q & 4095;
    int32_t c0 = a * (4936 - 16 * a) / 30, c1 = (a + 1) * (4936 - 16 * (a + 1)) / 30;
    return c0 + (((c1 - c0) * f) >> 12);
}
#define PRO_PMODC(t, p, a) JE_FAR(yei_pro_pmodc)(t)
/* (.. and LO FREQ's rate as the original's knob has it. (0.7.5) Measured on the rev. 2, on the sidebands B leaves around
 * a held note: FREQUENCY 0, 0.53 Hz (Sawtooth Arpeggiator: a saw every 1.9 s); 3, 7.75 Hz (Pulse Width Mod); 4, 12.5 Hz
 * (Random Arpeggiator); 5.5, 25.25 Hz (Sweeping Harmonics): 8.2 semitones a mark from 3 up, and so past 5.5 (not
 * measured there, nor between 0 and 3: a straight line in semitones). 0.7.2 to 0.7.4 had 0.53 Hz doubling every two
 * marks, from a wrong reading of the Random Arpeggiator (its pattern's 0.4 s for B's period): 2.1 Hz at 4 */
#define PRO_LORATE(p, t) (PRO_WFULL(p) ? je_pro_lo(t) : (uint32_t)((t) * (t) / 4 + 1) * 24348u)
/* (0.7.5, QA Y74-4) WHEEL-MOD's FREQ B with B in LO FREQ: the LFO moves B's rate as it moves its pitch (the original's
 * B is one oscillator, LO FREQ its range; Random Arpeggiator: the wheel did nothing). l: 1/16 semitones */
#define PRO_LOMOD(p, r, l) (PRO_WFULL(p) && (l) ? je_pro_lomod(r, l) : (r))
/* CUTOFF past the value's two ends, in its steps: 1 .. 40 over a value at its top, 41 .. 80 under one at 0 (0.7.4: to the
 * original's 10.0 and 0.0. QA Y70-29: only at that end: a CC that moves it drops the steps more). (0.9.10, JJ) in every
 * sound, not only the original's programs; there 81 .. 126 (81 .. 113 under, 114 .. 126 over) are the same steps of a sound
 * in LO FREQ that keeps its triangle (PRO_LOWAVE) */
static int32_t pro_cutn(const int16_t *p)
{
    int32_t n = p[PRO_CUTP], old = p[PM_LAW] != 3 && n > 80 && n < 127;
    if (p[P_E6] == 127)
        return n >= 1 && n <= 40 ? n : old && n > 113 ? n - 113 : 0;
    if (p[P_E6] == 0)
        return n >= 41 && n <= 80 ? 40 - n : old && n <= 113 ? 80 - n : 0;
    return 0;
}
/* .. what PRO_CUTP is to be for the value c, -40 .. 167 (CUTOFF itself its 0 .. 127) */
static int32_t pro_cutp(const int16_t *p, int32_t c)
{
    int32_t n = p[PRO_CUTP], old = p[PM_LAW] != 3 && (p[P_E1] & 3) == 3 && n > 80;
    if (old)
        return c > 127 ? 113 + clamp(c - 127, 1, 13) : c < 0 ? 80 + clamp(-c, 1, 33) : 127;
    return c > 127 ? c - 127 : c < 0 ? 40 - c : n == 127 ? 127 : 0;   /* (QA Y70-28: a sound saved before the mark keeps its 127) */
}
/* .. and what the original's CUTOFF has over the value (its 0.0 .. 10.0: 7.1 + 14.02 a mark, measured): with KEYBOARD on, 33
 * steps less (the key at C4 adds none here), and the key counts, not TRANS; 20 %, a fifth of both */
static int32_t pro_cutoff(const int16_t *p)
{
    return p[PM_TRK] == 1 ? 33 : p[PM_TRK] == 2 || p[PM_LAW] == 3 ? p[P_TRANS] * 7 / 6 : 26 + p[P_TRANS] / 4;
}
#define PRO_CUTN(p) pro_cutn(p)
#define PRO_CUTX(p) (PRO_CUTN(p) << 8)
#define PRO_WM P_FM4_LEVEL            /* WHEEL-MOD (voice.c): 127, every store's: none (the wheel a vibrato); else bit 0 FREQ, 1 PW, 2 FILTER */
#if YEI && FELUCCA_CPU2                 /* (two cores: voices render at once, each its own; voice.c) */
extern int32_t yei_pro_l16[NVOICE];
#define PRO_LFO16 yei_pro_l16[(uint32_t)(v - t->v) % NVOICE]
#else
int32_t yei_pro_lfo16;                  /* (voice.c: the LFO's part of the pitch, when A or B does without it) */
#define PRO_LFO16 yei_pro_lfo16
#endif
/* (0.7) DECAY and RELEASE in a sound with PM_LAW 2 (the original's programs): the original's knob at 10 is some 30 s to a tenth (one recording: 5.8 = 0.6 s, x 2.5 a step), the
 * tables' 127 a tenth of that. Its 0 .. 127 are 165 steps of the tables'; past their end the same curve 16 times
 * slower: the table 38 steps back (a sixteenth of the time), one block in 16 (0: no step this block). RELEASE off
 * (PRO_PMDST bit 6): the short one, the knob's value kept. id: P_DEC, P_REL or the filter envelope's */
uint32_t yei_pro_tick;                  /* (voice.c esync_coef: the blocks of a J-PRO part) */
#define PRO_PMDST_ P_FM3_REL
/* (0.9.10, JJ) .. and in the other sounds, whose 127 is the original's 7.8: the filter envelope's DECAY and RELEASE turned
 * past it take the original's law, each by its bit of PRO_FAP (32, 64; 127, every store's: none) */
#define PRO_FAP P_FM2_LEVEL
#define PRO_LBIT(id) ((id) == PM_FDEC ? 32 : (id) == PM_FREL ? 64 : 0)
#define PRO_LONG(p, id) ((p)[PM_LAW] >= 2 || ((p)[PRO_FAP] != 127 && ((p)[PRO_FAP] & PRO_LBIT(id))))
static uint32_t yei_pro_k(const int16_t *p, uint32_t id, int rel)
{
    uint32_t i = (uint32_t)p[id] & 127u;
    int lng = PRO_LONG(p, id);
    if (rel && (p[PRO_PMDST_] & 72) == 72) {            /* (QA Y70-07: in any sound the pads have touched) */
        i = lng ? i * 165u / 127u : i;
        return ENV_EXP[i < 40u ? i : 40u];              /* (QA Y70-14: never longer than the knob's) */
    }
    if (!lng)
        return ENV_EXP[i];
    return je_pro_envk(i, yei_pro_tick);                /* (shared/engines/je_pro_laws.h) */
}
#define PRO_EXPK(p, id, rel) yei_pro_k(p, id, rel)
/* (0.7.4) F-ATTACK past the value's 127, to 154 (the original's knob from 8.4 to 10; yei_p5_patches.h P5_T_FATK): the same
 * curve 16 times slower, the table 39 steps back (twice the time every 9.87), one block in 16. Up to 127: as it was.
 * (QA Y74-1: a stored value is a byte, 127 its most) the steps more are PRO_FAP's 1 .. 27 (its low five bits), over an F-ATTACK at 127;
 * its 0, 127 (every store's) and the rest: none. An older build opens such a sound at 8.4 */
#define PRO_FAN(p) ((p)[PRO_FAP] != 127 && ((p)[PRO_FAP] & 31) <= 27 ? (p)[PRO_FAP] & 31 : 0)
#define PRO_FAX(p) ((p)[PM_FATK] + ((p)[PM_FATK] == 127 ? PRO_FAN(p) : 0))
static inline uint32_t yei_pro_fa(const int16_t *p) { return je_pro_fatk(PRO_FAX(p), yei_pro_tick); }
#define PRO_FATKK(p) yei_pro_fa(p)
/* (0.7) PM_LAW 3: the original's programs as measured on the original, a note at a time (tools/yei_p5_presets.py):
 * its filter envelope reaches 11.2 octaves at full, 1.12 a mark of its ENV AMT; here 94 steps of them, the voice's own
 * 63 (voice.c). (2: 9 octaves, the first test builds' programs and what was saved from them) */
/* (0.7.3, JJ: ENV AMOUNT turned was a staircase, 1.5 semitones a step with the envelope up) its amount glides like the
 * cutoff's knob, a block at a time for the whole part (voice.c track_render: yei_pro_block; a part that is silent: at the
 * knob at once, so a note after a load starts where the sound has it). At rest the same number as before */
#define YEI_PRO_BLOCK 1
static int32_t pro_fa[NTRK], pro_fa_now;               /* q8 */
static uint8_t pro_fa_on[NTRK];                        /* the part sounded in the block before */
static void yei_pro_block(uint32_t ti, const int16_t *p, int sounding)
{
    int32_t d = (p[P_ED_FLT] << 8) - pro_fa[ti], r = (d < 0 ? -d : d) >> 5;
    if (r < 5)
        r = 5;
    int32_t g = clamp(p[PRO_PMOD], 0, 127) << 12, e = g - yei_pmq[ti];
    yei_pmq[ti] = !(sounding && pro_fa_on[ti]) || e > (32 << 12) || e < -(32 << 12) || (e > -48 && e < 48) ? g
                  : yei_pmq[ti] + e / 48;              /* (0.7.8: POLY-MOD's FILT ENV amount on A's pitch, above) */
    pro_fa[ti] = sounding && pro_fa_on[ti] ? pro_fa[ti] + clamp(d, -r, r) : p[P_ED_FLT] << 8;
    pro_fa_on[ti] = (uint8_t)sounding;
    pro_fa_now = pro_fa[ti];
}
#define PRO_FENV(e, p) ((p)[PM_LAW] == 3 ? JE_PRO_FENV(e, pro_fa_now) : (int32_t)(((int64_t)(e) * pro_fa_now) >> 15))
#define PRO_TRACK(p) ((p)[PM_TRK] == 1 ? 0 : (p)[PM_TRK] == 2 ? 2 : 1)
#if FELUCCA_CPU2
static uint8_t c1v_on;                                 /* voice.c: this block's voices are rendered on both cores */
#define PRO_SPLIT(t) c1v_on
#endif
#include JE_SRC(je_pro.c)
#define polymod_fenv pro_fenv          /* (voice.c track_render) */
enum { PMR_EA = PRO_R_EA, PMR_BA = PRO_R_BA, PMR_EPW = PRO_R_EPW, PMR_BPW = PRO_R_BPW, PMR_BFL = PRO_R_BFL, PMR_ALL = PRO_R_ALL };   /* (yei_panels_five.c) */
/* the values above as the knobs and a load see them (params.c track_desc) */
static const param_desc_t PRO_PD_FRQA = {"FRQA", F_INT, 0, 112, 0, 0, "st"}, PRO_PD_PWB = {"PWB", F_PCT, 0, 127, 0, 0, 0}   /* (QA Y70-01: 1 .. 127 around 64; a load is fitted to this range) */;
static const param_desc_t *pro_desc(uint32_t id) { return id == PRO_FRQA ? &PRO_PD_FRQA : id == PRO_PWB ? &PRO_PD_PWB : 0; }
static const char *const N_PM_WA[] = {"SAW", "PLS", "SAWS", "PLSS"};
static const char *const N_PM_WB[] = {"SAW", "TRI", "PLS", "LOW"};
static const char *const N_PM_RT[] = {"E>A", "B>A", "E>PW", "B>PW", "B>FL", "ALL"};

#include "yei_p5_patches.h"
static const preset_t POLYMOD_PRESETS[] = {
    /* name, {WAVA, WAVB, TUNB, MIXB, PMOD, ROUT, CUT, RES}, {A D S R}, fenv, mono (LIVEnPERF's 0..11, as they were;
     * their glide and transpose: POLYMOD_X; 0.6.4: all retuned for the new laws, the envelope times a little longer
     * for the volume's, FILTER ENV half, RES for the same feedback) */
    {"Sync Sweep", {2, 0, 7, 0, 70, 0, 100, 24}, {0, 96, 94, 36}, 10, 1, FX(0, 10, 24, 24)},                  /* P11 */
    {"Poly Brass", {0, 0, 7, 70, 0, 0, 52, 20}, {18, 86, 103, 46}, 22, 0, FX(0, 20, 12, 30)},
    {"Bell Mod", {1, 1, 19, 60, 44, 3, 80, 16}, {0, 78, 64, 68}, 6, 0, FX(0, 20, 30, 50)},
    {"Warm Poly", {0, 3, 12, 0, 18, 3, 60, 14}, {56, 94, 112, 87}, 8, 0, FX(0, 40, 20, 60)},
    {"Init", {0, 0, 7, 60, 0, 0, 70, 16}, {0, 64, 127, 20}, 0, 0, FX(0, 0, 0, 0)},
    /* (LIVEnPERF after 1.2.3, Jim 2026-12-13: more factory sounds; after INIT, so the stored numbers stay) */
    {"Poly Pad", {0, 0, 12, 50, 0, 0, 56, 8}, {66, 94, 116, 87}, 10, 0, FX(0, 40, 20, 60)},
    {"PWM String", {1, 3, 0, 0, 26, 3, 64, 8}, {47, 94, 121, 77}, 5, 0, FX(0, 30, 16, 50)},
    {"Bell Pad", {0, 1, 19, 40, 24, 4, 66, 16}, {37, 94, 103, 96}, 5, 0, FX(0, 30, 30, 60)},
    {"Sync Brass", {2, 0, 5, 0, 36, 0, 60, 16}, {10, 86, 103, 46}, 18, 0, FX(0, 20, 12, 30)},                /* P21 */
    {"Growl Bass", {2, 0, 7, 40, 76, 1, 78, 32}, {0, 76, 94, 24}, 25, 1, FX(0, 0, 0, 6)},
    {"Metal Keys", {1, 1, 24, 40, 50, 3, 70, 16}, {0, 78, 50, 58}, 10, 0, FX(0, 20, 24, 40)},
    {"Sweep Lead", {2, 2, 12, 0, 84, 0, 70, 24}, {2, 86, 112, 40}, 15, 1, FX(0, 0, 30, 26)},
    /* (Yei Edition: J-PRO's group P, banks 2 and 3) */
    {"Oct Brass", {0, 0, 12, 60, 0, 0, 50, 16}, {20, 86, 103, 46}, 23, 0, FX(0, 20, 12, 30)},
    {"Scream Syn", {2, 0, 0, 0, 110, 0, 84, 36}, {0, 86, 103, 36}, 15, 1, FX(0, 0, 26, 24)},
    {"80s Sync", {2, 2, 0, 40, 64, 0, 80, 16}, {2, 78, 94, 36}, 10, 1, FX(0, 10, 24, 24)},
    {"Strings 5", {1, 3, 0, 0, 20, 3, 70, 8}, {56, 94, 121, 87}, 4, 0, FX(0, 40, 16, 56)},
    {"Glass Bell", {1, 1, 24, 30, 110, 1, 95, 8}, {0, 86, 0, 90}, 0, 0, FX(0, 20, 30, 56)},                 /* P31 */
    {"Clav 5", {1, 0, 12, 40, 0, 0, 80, 24}, {0, 94, 0, 24}, 25, 0, FX(0, 0, 10, 16)},
    {"Choir Pad", {0, 3, 20, 0, 15, 4, 58, 34}, {56, 94, 112, 87}, 10, 0, FX(0, 40, 20, 60)},
    {"Fifth Stab", {0, 0, 7, 60, 0, 0, 56, 24}, {0, 78, 62, 26}, 28, 0, FX(0, 10, 16, 24)},
    {"Pluck 5", {1, 1, 12, 40, 0, 0, 82, 8}, {0, 88, 0, 70}, 15, 0, FX(0, 20, 24, 40)},
    {"Wow Bass", {0, 0, 12, 60, 0, 0, 30, 50}, {0, 70, 77, 24}, 30, 1, FX(0, 0, 0, 6)},
    {"Pulse Bass", {1, 2, 12, 50, 0, 0, 40, 24}, {0, 70, 86, 20}, 20, 1, FX(0, 0, 0, 6)},
    {"Wah Chord", {0, 3, 30, 0, 30, 4, 60, 40}, {0, 64, 127, 36}, 0, 0, FX(0, 20, 16, 30)},
    /* (the original's factory programs, from its panel: yei_p5_patches.h) */
    P5_PRESETS
};
#define POLYMOD_OWN (NELEM(POLYMOD_PRESETS) - P5_N)
#define POLYMOD_GL(g) P_GLIDE + 1, (g)   /* ms an octave (voice.c gl_rate): 30 39, 35 49, 38 56 */
#define POLYMOD_LV(trim) P_LEVEL + 1, 104 + (trim)
/* (Yei Edition) the rest of each preset, as LADDER_X (eng_ladder.c) */
static const yei_px_t POLYMOD_X[NELEM(POLYMOD_PRESETS)] = {
    {{POLYMOD_GL(30), POLYMOD_LV(-12)}},   /* SYNC SWEEP */
    {{POLYMOD_LV(-24)}},   /* POLY BRASS */
    {{POLYMOD_LV(-18)}},   /* BELL MOD */
    {{POLYMOD_LV(-18)}},   /* WARM POLY */
    {{POLYMOD_LV(-25)}},   /* INIT */
    {{POLYMOD_LV(-26)}},   /* POLY PAD */
    {{POLYMOD_LV(-28)}},   /* PWM STRING */
    {{POLYMOD_LV(-21)}},   /* BELL PAD */
    {{POLYMOD_LV(-19)}},   /* SYNC BRASS */
    {{P_TRANS + 1, -24, POLYMOD_LV(-9)}},   /* GROWL BASS */
    {{POLYMOD_LV(-17)}},   /* METAL KEYS */
    {{POLYMOD_GL(38), POLYMOD_LV(-12)}},   /* SWEEP LEAD */
    {{POLYMOD_LV(-24)}},   /* OCT BRASS */
    {{POLYMOD_GL(35), POLYMOD_LV(-12)}},   /* SCREAM SYN */
    {{POLYMOD_GL(30), POLYMOD_LV(-15)}},   /* 80S SYNC */
    {{P_LD_PIT + 1, 1, P_LRATE + 1, 84, POLYMOD_LV(-29)}},   /* STRINGS 5 */
    {{POLYMOD_LV(-20)}},   /* GLASS BELL */
    {{P_ED_FX + 1, 40, POLYMOD_LV(-27)}},   /* CLAV 5 */
    {{POLYMOD_LV(-18)}},   /* CHOIR PAD */
    {{POLYMOD_LV(-19)}},   /* FIFTH STAB */
    {{POLYMOD_LV(-23)}},   /* PLUCK 5 */
    {{P_TRANS + 1, -24, POLYMOD_LV(-5)}},   /* WOW BASS */
    {{P_TRANS + 1, -24, P_ED_FX + 1, 20, POLYMOD_LV(-14)}},   /* PULSE BASS */
    {{POLYMOD_LV(-18)}},   /* WAH CHORD */
};
/* (0.6.4) .. and its filter envelope, POLY MOD's (PM_FATK DEC SUS REL), and KEY TRACK (PM_TRK) */
static const uint8_t POLYMOD_FE[NELEM(POLYMOD_PRESETS)][5] = {
    {0, 102, 30, 60, 2},       /* SYNC SWEEP: as two sync sounds of the original, measured (A from +2.0 octaves over B
                                * down to +0.5 in 0.8 s; the cutoff follows the key, ~18 times the note) */
    {50, 92, 86, 50, 0},       /* POLY BRASS */
    {0, 86, 40, 74, 2},        /* BELL MOD */
    {66, 98, 100, 86, 0},      /* WARM POLY */
    {0, 84, 64, 50, 0},        /* INIT */
    {80, 102, 100, 88, 0},     /* POLY PAD */
    {60, 96, 100, 78, 0},      /* PWM STRING */
    {50, 100, 80, 96, 2},      /* BELL PAD */
    {46, 94, 72, 50, 0},       /* SYNC BRASS */
    {0, 86, 70, 40, 0},        /* GROWL BASS */
    {0, 82, 30, 60, 2},        /* METAL KEYS */
    {76, 112, 40, 60, 0},      /* SWEEP LEAD */
    {54, 94, 82, 50, 0},       /* OCT BRASS */
    {0, 110, 50, 50, 0},       /* SCREAM SYN */
    {0, 98, 0, 50, 0},         /* 80S SYNC */
    {66, 96, 100, 86, 0},      /* STRINGS 5 */
    {0, 90, 0, 90, 2},         /* GLASS BELL */
    {0, 90, 0, 30, 2},         /* CLAV 5 */
    {70, 98, 96, 86, 0},       /* CHOIR PAD */
    {0, 84, 34, 30, 0},        /* FIFTH STAB */
    {0, 82, 0, 70, 2},         /* PLUCK 5 */
    {56, 84, 60, 30, 0},       /* WOW BASS */
    {0, 80, 60, 30, 0},        /* PULSE BASS */
    {0, 84, 64, 50, 0},        /* WAH CHORD */
};
/* (0.7.6, QA Y75-3) a sound of before (PRO_PMDST 0: one route and one amount) as the original's panel has it: the
 * route's destinations lit and the two amounts, FILT ENV's and OSC B's, each on its knob. The same sound (the 24 own
 * presets rendered both ways: the same bytes); done when a pad of POLY-MOD's or one of the two knobs is first touched,
 * not at a load: ROUT set from outside still works on a sound not touched. v[3]: PRO_PMB, P_E4, PRO_PMDST; 0: it is of the new kind already */
static int pro_newform(const int16_t *p, int16_t *v)
{
    static const uint8_t R[6] = {1, 1, 2, 2, 4, 5};    /* PRO_R_EA BA EPW BPW BFL ALL: bit 0 FREQ A, 1 PW A, 2 FILTER */
    int32_t rt = p[P_E5], amt = p[P_E4];
    if (p[PRO_PMDST])
        return 0;
    v[0] = (int16_t)(rt == PRO_R_EA || rt == PRO_R_EPW ? 0 : amt);
    v[1] = (int16_t)(rt == PRO_R_BA || rt == PRO_R_BPW || rt == PRO_R_BFL ? 0 : amt);
    v[2] = (int16_t)((amt ? R[(uint32_t)rt % 6u] : 0) | 8);
    return 1;
}
static void polymod_preset_x(int16_t *p, uint32_t pi)
{
    uint32_t i;
    if (pi >= POLYMOD_OWN) {                    /* every value of the panel */
        for (i = 0; i < sizeof P5_ID; i++)
            p[P5_ID[i]] = P5_V[pi - POLYMOD_OWN][i];
        p[PM_LAW] = 3;                          /* (the original's times: yei_pro_k; its filter envelope: PRO_FENV) */
        return;
    }
    for (i = 0; i < 4u; i++)
        p[PM_FATK + i] = POLYMOD_FE[pi][i];
    p[PM_TRK] = POLYMOD_FE[pi][4];
    p[PM_LAW] = 1;
}
#undef POLYMOD_GL
#undef POLYMOD_LV

/* (polymod_spread: engines.c yei_uni_spread, Yei Edition: voice.c has moved ph[0] already) */

static const engine_t ENG_POLYMOD = {
    .name = "POLYMOD",
    .page_title = {"OSC", "MOD+FLT"},
    .edit = {
        {"WAVA", F_ENUM, 0, 3, 0, N_PM_WA, 0},
        {"WAVB", F_ENUM, 0, 3, 0, N_PM_WB, 0},
        {"TUNB", F_INT, 0, 60, 7, 0, "st"},
        {"MIXB", F_PCT, 0, 127, 60, 0, 0},
        {"PMOD", F_PCT, 0, 127, 0, 0, 0},
        {"ROUT", F_ENUM, 0, 5, 0, N_PM_RT, 0},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 20, 0, 0},
    },
    .presets = POLYMOD_PRESETS,
    .npresets = NELEM(POLYMOD_PRESETS),
    .knob = {P_E4, P_E6, P_E7, P_REL},
    .poly = 5,                     /* (Yei Edition: J-PRO, five voices; LIVEnPERF: 0, all) */
    .note_on = pro_note_on,
    .amp = pro_amp,
    .render = pro_render,
};
