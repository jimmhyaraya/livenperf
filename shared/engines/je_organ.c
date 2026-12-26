/* SPDX-License-Identifier: GPL-3.0-only AND MIT
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments (the WHEEL engine: MIT, notice below kept)
 * Copyright (C) 2026 Jimmhy Araya (COMBO, the stereo rotary and its brake, the drive's ramps: GPL-3.0-only)
 *
 * From the J Edition's eng_wheel.c, that is Felucca-Engines' (its file is under the MIT licence: LICENSES/
 * MIT-Felucca-Engines.txt, "Permission is hereby granted, free of charge, ...": that notice still covers the original
 * WHEEL code here), with what LIVEnPERF's eng_drawbar.c had: the rotary in stereo, the drive's amount ramped (the J Edition 0.6.5 has it too). Both
 * descend from one file. As a whole: GPL-3.0-only. */
/* ORGAN: J-B3 (a tonewheel organ) and J-FISA (a transistor combo organ): one code, REG says which. Felucca's own design.
 *
 * Partials: nine sines per voice at the classic drawbar footages, 16' 5 1/3' 8' 4' 2 2/3' 2'
 * 1 3/5' 1 1/3' 1' (0.5, 1.5, 1, 2, 3, 4, 5, 6, 8 times the note), each with a level 0..8
 * (about 3 dB a step). One shared sine table (plain lookup), one free-running integer phase
 * per partial: a note starts wherever its wheels are, as on the real generators. A partial
 * above ~6 kHz folds back an octave (as the top of a tonewheel set does), so nothing aliases.
 * Partials at level 0 are skipped (their phase still runs).
 *
 * Registration: 8 knobs cannot hold 9 drawbars, so REG picks one of 16 drawbar settings
 * (DRW_REG: our list of common registrations) and SUB / BODY / TOP add -8..+8 to its sub
 * bars (16', 5 1/3'), its body (8', 4') and its upper bars (2 2/3' .. 1'). The louder the
 * registration, the less each bar gets (a soft normalisation: full bars are louder than one
 * bar, but they do not stack up to clipping).
 *
 * PERC: a decaying partial on the 2nd (4') or 3rd (2 2/3') harmonic, normal or soft, fast
 * or slow. Single trigger: it only strikes on a note that starts while no other key of the
 * part is held (legato playing gets none). With PERC on the 1' bar is silent and, at normal
 * level, the bars drop by ~3 dB, as on the real circuit.
 * CLICK: a short burst of high-passed noise at the key contact (half as loud at the release).
 * DRIVE: a per-voice soft overdrive (tanh); for chord growl add the track's DIST.
 * ROTR: a cheap rotary speaker effect: two rotors (a low one and a high one, split by partial
 * frequency at ~800 Hz) that spin SLOW or FAST and ramp between the speeds (the high rotor in
 * ~1 s, the low one in ~4 s); each gives its partials an amplitude and a pitch (Doppler)
 * modulation whose depth follows its speed. All of it is folded into the per-block partial
 * gains and increments: no delay line, no per-sample cost. OFF is a brake: they are heard slowing
 * down, each at its own pace, then out.
 *
 * One generator (the J Edition 0.6.5, by the original's service manual; DRW_LAW): the tonewheel registrations, 91 tones
 * (1 = MIDI 24 .. 91 = MIDI 114) for every key. It overrules what is above on the partials' pitch and PERC's trigger:
 *   - a bar plays the tempered tone nearest its harmonic (the fifths 2 cents flat, 1 3/5' 14 sharp), and past tone 91 the
 *     one an octave down, by the KEY: a bend or a vibrato no longer throws a bar an octave
 *   - the 16' bar's lowest octave (MIDI 36..47) repeats the octave above. Under it the pedals' tones: 1..12 are complex,
 *     odd harmonics (WT_COMBO)
 *   - a tone is one wheel, whoever plays it: two bars of a key on one tone sound once, as loud as both (and cost one
 *     partial), and a key takes the phase of the tones the others already sound: octaves add up the same every time
 *   - keys on one tone load its pickup: the tone grows as the root of the sum of their squares, not as their sum, so a big
 *     chord is as loud beside the other synths as before (up to 5 dB over it if they just add up; the manual gives no
 *     value). One key is not touched
 *   - the percussion is one envelope for all keys (organ_block): every note of a rolled chord has it. A capacitor empties
 *     from the first key (0.38 s fast, 1.55 s slow; the tube's gain taken as its voltage squared) and fills again only with
 *     all keys up (34 ms); FAST 3.5 dB over SLOW
 * Its vibrato is the scanner's: the track's LFO > PITCH, 8.8 cents a step (3: V3, +-26), in each host's voice.c.
 *
 * COMBO: REG 16..23 are the transistor combo organ's registrations (the 60s' portable organs: garage, ska, surf, psych):
 * the same nine footages, each a soft square of 7 harmonics (WT_COMBO) instead of a sine, below ~3 kHz (above it the
 * sine: nothing aliases). Its vibrato is the track's LFO > PITCH. PERC, CLICK, DRIVE and ROTR as on the wheels.
 *
 * Envelope: an organ gate (the presets set A 0, S 127, a short R); the track ADSR still applies.
 * Cost: per sample and partial one table lookup and a multiply-add (a gain ramp only for the partials whose gain moved);
 * the bar levels, the rotors and the percussion run once per block.
 *
 * The output is mono, the rotors' loudness and pitch in it. Their left and right is the host's mix, after its effects:
 *   ORGAN_STEREO   organ_side(): each rotor's half swung by its own turn, a side channel (LIVEnPERF: eng_bbd.c)
 *   ORGAN_ROT_PAN  organ_rot_pan(): one pan for the whole sound (the J Edition: fx.c mix_part)
 *   neither        mono
 *
 * The host defines, before the include: ORGAN_MEM(t) the part's organ_part_t (zeroed when another engine had it),
 * (optional) ORG_TABS(t) the combo organ's tabs, 5 bits, 0 for the registration;
 * ORG_REG(t) the registration 0..23, and the ids in t->p of ORG_SUB ORG_BODY ORG_TOP (-8..8) ORG_PERC (0..6)
 * ORG_CLICK ORG_DRIVE (0..127) ORG_ROT (0..2), ORG_UNISON(t) (the part's keys are detuned
 * voices: no tone in common). With JE_OLD_LAW also ORG_LAW(t): 0, a sound saved before the one generator
 * (it plays as it was, sample by sample), or J-FISA's. */
#include "je_common.h"
#ifndef ORGAN_STEREO
#define ORGAN_STEREO 0
#endif
#ifndef ORGAN_ROT_PAN
#define ORGAN_ROT_PAN 0
#endif
#define ORGAN_WIDTH_HI 1640      /* ORGAN_STEREO's width, Q12: the high rotor's half +-3.5 dB left against right, */
#define ORGAN_WIDTH_LO 740       /* the low one's +-1.6 */
#define ORGAN_PAN_DEPTH 18000    /* ORGAN_ROT_PAN's, Q15: +-55 %, L / R gains 1 +- p */
#define DRW_NP 9                 /* partials */
#define DRW_FOLD 584366000u      /* ~6 kHz as a phase increment: partials above fold down an octave */
#define DRW_XOVER 77915000u      /* ~800 Hz: below the low rotor, above the high rotor */
#define DRW_NREG 24u             /* 16 wheel registrations, then 8 COMBO ones */
#define DRW_COMBO 16u
#define DRW_CMB_LIM 292183000u   /* ~3 kHz: a COMBO partial above it is a sine (WT_COMBO's 7th harmonic < Nyquist) */
#include "je_organ_tables.h"

/* drawbar level 0..8 -> Q15, 3 dB a step */
static const uint16_t DRW_LV[9] = {0, 2920, 4125, 5827, 8231, 11627, 16423, 23198, 32767};

/* the 16 registrations (and COMBO's 8), one digit (4 bits) per bar: 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1' */
static const char *const N_DRW_REG[] = {"FLUTE", "MELLOW", "HOLLOW", "SMOOTH", "888", "BLUES", "GOSPEL", "ROCK",
                                        "TOPS", "CLARNT", "REED", "STRING", "CHAPEL", "BRIGHT", "BASS", "FULL",
                                        "FLUTE", "8 4 2", "STRING", "REED", "FULL", "BASS", "MIX", "SOFT"};
#define DRW_R(a, b, c, d, e, f, g, h, i) {a << 4 | b, c << 4 | d, e << 4 | f, g << 4 | h, i << 4}
static const uint8_t DRW_REG[DRW_NREG][DRW_NP / 2u + 1u] = {
    DRW_R(0, 0, 8, 0, 0, 0, 0, 0, 0), /* FLUTE  one soft flute */
    DRW_R(0, 0, 8, 4, 0, 0, 0, 0, 0), /* MELLOW flute and octave */
    DRW_R(8, 0, 0, 8, 0, 0, 0, 0, 0), /* HOLLOW sub and octave, hollow */
    DRW_R(8, 3, 8, 0, 0, 0, 0, 0, 0), /* SMOOTH smooth comping */
    DRW_R(8, 8, 8, 0, 0, 0, 0, 0, 0), /* 3 BARS the first three bars out */
    DRW_R(8, 8, 8, 8, 0, 0, 0, 0, 0), /* BLUES  three bars and the octave */
    DRW_R(8, 8, 8, 6, 0, 0, 0, 0, 6), /* GOSPEL body with a little shimmer */
    DRW_R(8, 8, 8, 0, 0, 0, 8, 8, 8), /* ROCK   body and the top three */
    DRW_R(8, 0, 0, 0, 0, 0, 8, 8, 8), /* TOPS   sub and the top only */
    DRW_R(0, 0, 8, 0, 8, 0, 8, 0, 0), /* CLARNT odd harmonics, reedy-hollow */
    DRW_R(0, 0, 8, 7, 6, 5, 4, 3, 2), /* REED   a falling slope, brassy */
    DRW_R(0, 0, 6, 8, 7, 6, 5, 4, 0), /* STRING bright and thin */
    DRW_R(0, 0, 4, 4, 3, 2, 0, 0, 0), /* CHAPEL soft, churchy */
    DRW_R(0, 0, 8, 8, 8, 8, 0, 0, 0), /* BRIGHT even bars, bright */
    DRW_R(8, 5, 8, 0, 0, 0, 0, 0, 0), /* BASS   for the left hand */
    DRW_R(8, 8, 8, 8, 8, 8, 8, 8, 8), /* FULL   everything */
    DRW_R(0, 0, 8, 0, 0, 0, 0, 0, 0), /* FLUTE  COMBO: one 8' tab */
    DRW_R(0, 0, 8, 8, 0, 8, 0, 0, 0), /* 8 4 2  8' 4' 2' */
    DRW_R(0, 0, 8, 6, 0, 6, 0, 6, 0), /* STRING thin and bright */
    DRW_R(0, 0, 8, 0, 8, 0, 8, 0, 0), /* REED   odd footages, reedy */
    DRW_R(8, 0, 8, 8, 8, 8, 8, 8, 8), /* FULL   all but the fifth below */
    DRW_R(8, 0, 8, 0, 0, 0, 0, 0, 0), /* BASS   16' and 8', the bass keys */
    DRW_R(0, 0, 8, 0, 0, 0, 8, 8, 8), /* MIX    8' and the mixture */
    DRW_R(0, 0, 6, 4, 0, 0, 0, 0, 0), /* SOFT   soft */
};
static const char *const N_DRW_PERC[] = {"OFF", "2ND", "3RD", "2 SOFT", "3 SOFT", "2 SLOW", "3 SLOW"};
static const char *const N_DRW_ROTR[] = {"OFF", "SLOW", "FAST"};

/* FOLD_LIM: the note increment above which the partial would pass DRW_FOLD */
static const uint32_t DRW_FOLD_LIM[DRW_NP] = {
    DRW_FOLD * 2u, DRW_FOLD / 3u * 2u, DRW_FOLD, DRW_FOLD / 2u, DRW_FOLD / 3u, DRW_FOLD / 4u, DRW_FOLD / 5u,
    DRW_FOLD / 6u, DRW_FOLD / 8u,
};
static const uint8_t DRW_RATIO2[DRW_NP] = {1, 3, 2, 4, 6, 8, 10, 12, 16};       /* twice the ratio */

/* rotor speeds as phase increments per block (CTL samples): Hz * CTL / FS * 2^32 */
#define DRW_HZ(h) ((int32_t)((h) * 3116457.0))
static const int32_t DRW_ROT_SPD[2][3] = {
    {0, DRW_HZ(0.8), DRW_HZ(6.7)},   /* high rotor: OFF (stops), SLOW, FAST */
    {0, DRW_HZ(0.7), DRW_HZ(5.8)},   /* low rotor */
};

#if JE_OLD_LAW || defined(ORG_LAW)          /* (the second: tests/shared_organ_test.c) */
#define DRW_LAW(t) (ORG_REG(t) % DRW_NREG < DRW_COMBO && ORG_LAW(t))
#else
#define DRW_LAW(t) (ORG_REG(t) % DRW_NREG < DRW_COMBO)
#endif
typedef struct {                 /* per part, once per block (organ_block) */
    int32_t g[DRW_NP];           /* bar gains, Q15, normalised */
    int32_t pk, plev;            /* percussion: partial (DRW_NP = off), level Q15 */
    uint32_t pdec;               /* its decay per block, Q16 */
    int32_t clk;                 /* click level Q15 */
    int32_t dg, dcomp;           /* drive gain, Q8; output compensation, Q8 */
    int32_t dg0, dcomp0;         /* the last block's: a drive turned on a sounding note goes from one to the other */
    int32_t dw, ddw;             /* the drive's share, 0 .. 256, at this block's start; its step (on or off: ~6 ms) */
    uint32_t rph[2];             /* rotor phases (0 high, 1 low) */
    int32_t rsp[2];              /* rotor speeds (phase increment per block) */
    int32_t rwet[2];             /* rotary amount, Q15, per rotor (out as the rotor stops) */
    uint32_t pre;                /* the preset last seen */
    uint8_t brk, fresh;          /* a rotary switched off: its rotors slow down heard; blocks since another preset */
    uint8_t combo;               /* a COMBO registration: WT_COMBO below DRW_CMB_LIM */
    uint8_t law;                 /* DRW_LAW: one generator */
    uint8_t moved;               /* .. a bar's gain or a key's moved: rob again (else as the last block's) */
    uint16_t loud[NVOICE];       /* .. the keys that sound: envelope, Q8, << 8 | note + 1; 0: none */
    uint16_t rob[92];            /* .. a tone's gain by the keys that share it, Q15 - 32767 (0: whole) (tone_rob) */
    int32_t pcap;                /* .. the percussion's capacitor, Q30 */
    int32_t am[2];               /* this block's amplitude, Q15, per rotor */
    int32_t fm[2];               /* this block's pitch offset, Q16 of the increment, per rotor */
#if ORGAN_STEREO
    int32_t pan[2], pan0[2];     /* each rotor's left / right swing, Q12: this block's, the last's */
    int32_t xlp;                 /* the two rotors' split on the part's sound */
#endif
#if ORGAN_ROT_PAN
    int32_t rpan;                /* the pan at the last block's end */
#endif
} organ_trk_t;

typedef struct {                 /* per voice */
    uint32_t ph[DRW_NP];
    int32_t gp[DRW_NP];          /* each partial's gain at the end of the last block (the ramp start) */
    int32_t perc;                /* percussion envelope, Q15 */
    int32_t clk;                 /* click envelope, Q15 */
    int32_t nz, hp;              /* click noise state, its high-pass state */
    uint8_t gate, init;
    uint8_t key, join;           /* (DRW_LAW) map's note + 1; 2, 1: another key on a sounding voice (tone_join) */
    uint8_t map[DRW_NP];         /* (DRW_LAW) each bar: the bar that plays its tone | its octave + 8 << 4 (tone_map) */
    uint8_t tn[DRW_NP];          /* (DRW_LAW) .. and that tone, 1 .. 91 */
    int32_t g[DRW_NP];           /* (DRW_LAW) the bars' gains (organ_trk_t.g), each on the bar that plays its tone */
} organ_vc_t;

typedef struct {
    organ_trk_t t;
    organ_vc_t v[NVOICE];
} organ_part_t;
/* one generator (DRW_LAW, above) */
#define TONE_CAP (1 << 30)
static const int8_t TONE_OCT[DRW_NP] = {-1, 0, 0, 1, 1, 2, 2, 2, 3};      /* a bar's tone over the 8' one: octaves */
static const uint8_t TONE_SEM[DRW_NP] = {0, 7, 0, 0, 7, 0, 4, 7, 0};      /* .. and semitones */
static const uint8_t TONE_DN[DRW_NP] = {0, 1, 0, 2, 1, 3, 6, 4, 5};       /* the bar an octave under it (none: itself) */
#define TONE_TO(m, k) ((m)[k] & 15u)
#define TONE_O(m, k) ((int32_t)((m)[k] >> 4) - 8)
static void tone_fold(const organ_trk_t *T, organ_vc_t *V)
{
    uint32_t k;
    memset(V->g, 0, sizeof V->g);
    for (k = 0; k < DRW_NP; k++)
        V->g[TONE_TO(V->map, k)] += T->g[k];
}
static void tone_map(const organ_trk_t *T, organ_vc_t *V, uint32_t note, uint32_t join)
{
    uint32_t k, j;
    int32_t f, o;
    if (V->key == note + 1u)
        return;
    if (join)                                           /* sounding: down over a block, the phases, up over the next */
        V->join = 2;
    V->key = (uint8_t)(note + 1u);
    for (k = 0; k < DRW_NP; k++) {
        o = TONE_OCT[k], j = k;
        f = (int32_t)note - 23 + 12 * o + TONE_SEM[k];
        if (!k && f < 13)
            f += 12, o++, j = 2;
        for (; f < 1; f += 12)
            o++;
        for (; f > 91; f -= 12)
            o--, j = TONE_DN[j];
        V->map[k] = (uint8_t)(j | (uint32_t)(o + 8) << 4);
        V->tn[k] = (uint8_t)f;
    }
    tone_fold(T, V);
}
/* v's phases from the voices that sound the same tones (between two blocks: all at the same instant) */
static void tone_join(const track_t *t, const voice_t *v, organ_vc_t *V)
{
    uint32_t i, k, j;
    for (k = 0; k < DRW_NP; k++) {
        const organ_vc_t *W = V - (v - t->v);
        for (i = 0; i < NVOICE; i++, W++) {
            const voice_t *w = &t->v[i];
            if (W == V || !w->active || W->join || w->fine != v->fine || W->key != w->note + 1u)   /* (UNISON: detuned) */
                continue;
            for (j = 0; j < DRW_NP; j++)
                if (W->tn[j] == V->tn[k] && TONE_TO(W->map, j) == j) {
                    V->ph[k] = W->ph[j];
                    i = NVOICE;
                    break;
                }
        }
    }
    for (k = 0; k < DRW_NP; k++)
        V->ph[k] = V->ph[TONE_TO(V->map, k)];
}
/* each tone's gain for the keys that sound it now: sqrt(sum a^2) / sum a, by their envelopes (it moves with them) */
static void tone_rob(organ_part_t *P)
{
    static const uint16_t RT[18] = {0, 8192, 11585, 14189, 16384, 18318, 20066, 21674, 23170, 24576, 25905, 27170, 28378, 29537,
                                    30652, 31727, 32767, 32767};     /* sqrt(i / 16), Q15 */
    const organ_vc_t *V = P->v;
    uint32_t sq[92], sum[92], i, k, q;
    memset(sq, 0, sizeof sq);
    memset(sum, 0, sizeof sum);
    for (i = 0; i < NVOICE; i++, V++) {
        uint32_t e = P->t.loud[i] >> 8;
        for (k = 0; k < DRW_NP && e; k++) {
            uint32_t a = ((uint32_t)V->g[k] >> 4) * e >> 8;     /* <= 4200: 8 of them squared fit */
            sum[V->tn[k]] += a, sq[V->tn[k]] += a * a;
        }
    }
    for (i = 0; i < 92u; i++) {
        P->t.rob[i] = 0;
        q = sum[i] * sum[i];
        if (sq[i] < q && q > 4096u) {                   /* (two keys or more) */
            q = sq[i] / (q >> 8);                       /* Q8, 1/8 .. 1 */
            k = q >> 4 > 16u ? 16u : q >> 4;
            P->t.rob[i] = (uint16_t)(32767 - (RT[k] + (((RT[k + 1u] - RT[k]) * (int32_t)(q & 15u)) >> 4)));
        }
    }
}

/* once per block, before the voices: bar gains, percussion, click, drive, the rotors */
#ifdef ORG_TABS
/* the combo organ's five 8' and 4' tabs, any of them together (ORG_TABS(t): bit 0 FLUTE 8, 1 OBOE 8, 2 TRUMPET 8,
 * 3 STRING 8, 4 FLUTE 4; 0: the registration plays), each a list of footages as DRW_REG's: ours, by ear and by what
 * such tabs are (a flute the fundamental, an oboe its 3rd to 5th, a trumpet all of them, a string thin). A footage in
 * two tabs: the higher of them and 3 dB a tab more */
static const uint8_t ORG_TAB[5][DRW_NP / 2u + 1u] = {
    DRW_R(0, 0, 8, 0, 0, 0, 0, 0, 0),
    DRW_R(0, 0, 4, 6, 8, 7, 6, 3, 0),
    DRW_R(0, 0, 8, 7, 7, 6, 6, 5, 4),
    DRW_R(0, 0, 3, 4, 5, 6, 6, 6, 6),
    DRW_R(0, 0, 0, 8, 0, 0, 0, 0, 0),
};
static uint32_t organ_tab(uint32_t m, uint32_t k)        /* footage k's level 0..8 with the tabs m */
{
    uint32_t i, l = 0, d;
    for (i = 0; i < 5u; i++) {
        d = !((m >> i) & 1u) ? 0u : k & 1u ? ORG_TAB[i][k >> 1] & 15u : ORG_TAB[i][k >> 1] >> 4;
        l = !d || !l ? l + d : (l > d ? l : d) + 1u;
    }
    return l < 8u ? l : 8u;
}
#endif
static void organ_block(track_t *t)
{
    organ_part_t *P = ORGAN_MEM(t);
    organ_trk_t *T = &P->t;
    const int16_t *p = t->p;
    uint32_t k, on = 0, held = 0, perc = (uint32_t)p[ORG_PERC] % 7u, rot = (uint32_t)p[ORG_ROT] % 3u;
    int32_t s = 0, lv[DRW_NP];
    uint32_t norm, reg = ORG_REG(t) % DRW_NREG;
    for (k = 0; k < DRW_NP; k++) {                      /* a bar's level 0..8: the registration plus SUB / BODY / TOP */
        uint32_t d = DRW_REG[reg][k >> 1];
#ifdef ORG_TABS
        if (ORG_TABS(t))
            d = organ_tab(ORG_TABS(t), k) * 17u;
#endif
        int32_t l = (int32_t)(k & 1u ? d & 15u : d >> 4) + p[k < 2u ? ORG_SUB : k < 4u ? ORG_BODY : ORG_TOP];
        s += lv[k] = DRW_LV[clamp(l, 0, 8)];
    }
    if (perc)                                           /* PERC on: the 1' bar is off */
        s -= lv[8], lv[8] = 0;
    /* sum of the gains = 2.4 s / (s + 1.5) (s in units of a full bar): one bar 0.96, three 1.6,
     * all nine 2.06 */
    norm = (uint32_t)(2u * 39322u * 32768u) / (uint32_t)(s + 49152);
    if (perc == 1u || perc == 2u || perc == 5u || perc == 6u)
        norm = (norm * 23170u) >> 15;                   /* normal percussion: the bars -3 dB */
    for (k = 0; k < DRW_NP; k++) {
        s = (int32_t)(((uint32_t)lv[k] * norm) >> 15);
        T->moved |= s != T->g[k];
        T->g[k] = s;
    }
    T->combo = reg >= DRW_COMBO;
    T->pk = perc ? (int32_t)(3u + ((perc - 1u) & 1u)) : DRW_NP;   /* 2ND: 4', 3RD: 2 2/3' */
    T->plev = perc == 3u || perc == 4u ? 12000 : 24000;
    T->pdec = perc >= 5u ? 65457u : 65219u;             /* tau 0.6 s / 0.15 s */
    k = DRW_LAW(t);
#if JE_OLD_LAW
    if (T->law != k)                                    /* (the mark changed under a held note: rob is of before) */
        T->moved |= 2u;
#endif
    T->law = (uint8_t)k;
    for (k = 0; k < NVOICE; k++) {
        const voice_t *v = &t->v[k];
        organ_vc_t *V = &P->v[k];
        uint32_t e = 0;
        if (T->moved & 1u)
            tone_fold(T, V);
        if (v->active) {
            on |= (uint32_t)v->env_out;
            held |= v->gate && v->stage != 4u;
            if (T->law && V->join == 1u)
                tone_join(t, v, V), V->join = 0;
            if (T->law && !V->join && V->key == v->note + 1u && !ORG_UNISON(t))     /* (UNISON: no tone in common) */
                e = (uint32_t)clamp(v->env_out, 0, 32767) >> 7;
            e = e ? e << 8 | V->key : 0;
        }
        if (e != T->loud[k])
            T->loud[k] = (uint16_t)e, T->moved |= 2u;
    }
    if (T->law) {
        if (perc >= 5u)
            T->plev = 16040;                            /* SLOW: -3.5 dB */
        if (held)
            T->pcap -= ((T->pcap >> 10) * (perc >= 5u ? 491 : 2000)) >> 10;
        else
            T->pcap += ((TONE_CAP - T->pcap) >> 15) * 692;
        k = perc >= 5u ? 65475u : 65411u;               /* (a key let go: its own share goes on down) */
        T->pdec = (k * k) >> 16;
        if (T->moved)
            tone_rob(P);
    }
    T->moved = 0;
    T->clk = p[ORG_CLICK] * 180;
    T->dg0 = T->dg, T->dcomp0 = T->dcomp;
    if (p[ORG_DRIVE]) {                                 /* y = 6 / (2 + g) tanh(g x / 2) */
        T->dg = 256 + p[ORG_DRIVE] * 6;                 /* 1 .. 4 */
        T->dcomp = (6 * 256 * 256) / (512 + T->dg);
    }
    if (!T->dw && !T->ddw)
        T->dg0 = T->dg, T->dcomp0 = T->dcomp;           /* (it was off: at once, its share comes in) */
    T->dw = clamp(T->dw + T->ddw, 0, 256);              /* switched on a sounding note: in or out in ~6 ms */
    T->ddw = clamp((p[ORG_DRIVE] ? 256 : 0) - T->dw, -32, 32);
    if (!on)                                            /* (nothing sounds: at once) */
        T->dw = p[ORG_DRIVE] ? 256 : 0, T->ddw = 0, T->dg0 = T->dg, T->dcomp0 = T->dcomp;
    k = t->preset | (uint32_t)t->user << 8;
    if (T->pre != k)
        T->pre = k, T->fresh = 64;
    if (rot)
        T->brk = 1;
    else if (T->fresh)
        T->brk = 0;
    T->fresh -= T->fresh != 0;
    for (k = 0; k < 2u; k++) {
        const int32_t *spd = DRW_ROT_SPD[k];
        /* rotors: each speed eases to its target (high rotor tau ~0.37 s, low ~1.5 s) */
        int32_t sp = T->rsp[k] += (spd[rot] - T->rsp[k]) >> (k ? 11 : 9), w = rot ? 32767 : 0, sn, c;
        T->rph[k] += (uint32_t)sp;
        sn = sine_i(T->rph[k]);
        c = sine_i(T->rph[k] + 0x40000000u);
        /* switched off, the rotors are heard slowing down, each at its own pace; once slower than SLOW a rotor's share goes
         * out with its speed: from FAST the high one is gone in ~2 s, the low one in ~6. Another preset with no rotary: out
         * in ~25 ms, as before */
        if (!rot && T->brk)
            w = sp >= spd[1] ? 32767 : (sp >> 6) * 32767 / (spd[1] >> 6);
        w = T->rwet[k] += (w - T->rwet[k]) >> 5;        /* ~25 ms */
        /* AM depth: low rotor 21 %, high 40 %; Doppler: +-0.5 % fast (high), +-0.2 % (low) */
        T->am[k] = 32767 - mulq15(w, mulq15(k ? 7000 : 13000, (32767 - c) >> 1));
        T->fm[k] = mulq15((sn * (sp >> (k ? 17 : 16))) >> 15, w);
#if ORGAN_STEREO
        T->pan[k] = mulq15(mulq15(k ? ORGAN_WIDTH_LO : ORGAN_WIDTH_HI, sn), w);
#endif
    }
}

static void organ_note_on(track_t *t, voice_t *v)
{
    organ_part_t *P = ORGAN_MEM(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, k, held = 0, other = 0, on = v->env || v->env_out;
    organ_vc_t *V = &P->v[vi];
    for (k = 0; k < NVOICE; k++)
        if (&t->v[k] != v && t->v[k].active) {
            other = 1;
            held |= t->v[k].gate && t->v[k].stage != 4u;    /* single trigger: another key of the part held? */
        }
    if (!V->init) {                                     /* the wheels: spread start phases, then free running */
        for (k = 0; k < DRW_NP; k++)
            V->ph[k] = (k * 0x9E3779B9u) ^ (vi * 0x7F4A7C15u);
        V->nz = 0x13579BDF + (int32_t)vi;
        V->init = 1;
    }
    if (DRW_LAW(t)) {
        tone_map(&P->t, V, v->note, other && on);
        if (!on)
            tone_join(t, v, V), V->join = 0;
        held = 1;                                       /* (its percussion: the part's, organ_render) */
    }
    V->perc = held ? 0 : 32767;
    V->clk = 32767;
    V->hp = 0;
    V->gate = on ? 2 : 1;                               /* 2: a voice still sounding (its click fades in, below) */
}

typedef struct {
    uint32_t ph, inc;
    int32_t g, dg;                                      /* its gain, Q15; moving: Q20 (<< 5) and its step */
    const int16_t *tb;
} organ_pt_t;

static void organ_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    organ_part_t *P = ORGAN_MEM(t);
    const organ_trk_t *T = &P->t;
    organ_vc_t *V = &P->v[(uint32_t)(v - t->v) % NVOICE];
    int32_t acc[CTL], perc1, clk0, clk1, amp, damp;
    uint32_t i, k, pk = (uint32_t)T->pk, xs[3], nc = 0, nr = DRW_NP;
    organ_pt_t L[DRW_NP + 1u], *A;                      /* the partials that sound: still ones from 0, moving ones to the end */
    if (n > CTL)
        n = CTL;
    memset(acc, 0, sizeof acc);
    perc1 = (int32_t)(((uint32_t)V->perc * T->pdec) >> 16);
    if (T->law) {
        xs[0] = m->inc;                                 /* 2^(4 / 12), 2^(7 / 12) */
        xs[1] = m->inc + (uint32_t)(((uint64_t)m->inc * 1116352409u) >> 32);
        xs[2] = m->inc + (uint32_t)(((uint64_t)m->inc * 2140212599u) >> 32);
        if (v->gate)
            perc1 = mulq15(T->pcap >> 15, T->pcap >> 15);
        perc1 = clamp(perc1, 0, 32767);
        tone_map(T, V, v->note, 0);                     /* (LEGATO: no note-on) */
        if (pk < DRW_NP)
            pk = TONE_TO(V->map, pk);
    }
    for (k = 0; k < DRW_NP; k++) {
        uint32_t x = m->inc, inc, ph = V->ph[k];
        int32_t g1 = T->law ? V->g[k] : T->g[k], g0 = V->gp[k], r;
        const int16_t *tb = SINE;
        if (k == pk)
            g1 += mulq15(T->plev, perc1);
        if (T->law) {
            int32_t o = TONE_O(V->map, k);
            x = xs[(TONE_SEM[k] + 1u) >> 2];
            inc = o < 0 ? x >> -o : x << o;
            g1 = V->join ? 0 : mulq15(g1, 32767 - T->rob[V->tn[k]]);
            if (V->tn[k] <= 12u)
                tb = WT_COMBO;                          /* (the complex tones) */
        } else {
            while (x > DRW_FOLD_LIM[k])                 /* fold back above ~6 kHz */
                x >>= 1;
            inc = (x * DRW_RATIO2[k]) >> 1;
            if (T->combo && inc < DRW_CMB_LIM)
                tb = WT_COMBO;
        }
        r = inc < DRW_XOVER;                            /* 1: the low rotor */
        inc += (uint32_t)((int32_t)(inc >> 16) * T->fm[r]);
        V->ph[k] = ph + inc * n;
        if (!(g0 | g1))                                 /* (silent: only its phase goes on) */
            continue;
        V->gp[k] = g1 = mulq15(g1, T->am[r]);
        A = g0 == g1 ? &L[nc++] : &L[--nr];
        A->ph = ph, A->inc = inc, A->tb = tb;
        A->g = g0, A->dg = g1 - g0;
    }
    V->join = V->join == 2u;
    /* two partials at once (one read and one write of acc for both): their gains still, then moving over the block */
    for (A = L; nc >= 2u; nc -= 2u, A += 2) {
        uint32_t p0 = A[0].ph, p1 = A[1].ph, i0 = A[0].inc, i1 = A[1].inc;
        int32_t g0 = A[0].g, g1 = A[1].g, *q = acc;
        const int16_t *t0 = A[0].tb, *t1 = A[1].tb;
        do {
            int32_t a;
            p0 += i0, a = (t0[p0 >> 22] * g0) >> 15;
            p1 += i1, a += (t1[p1 >> 22] * g1) >> 15;
            *q++ += a;
        } while (q != acc + n);
    }
    if (nc)
        L[--nr] = *A;                                   /* (one still left: with the moving) */
    for (A = L + nr; A < L + DRW_NP; A += 2) {
        uint32_t p0 = A[0].ph, p1 = A[1].ph, i0 = A[0].inc, i1 = A[1].inc;
        int32_t g0 = A[0].g << 5, g1 = A[1].g << 5, d0 = A[0].dg, d1 = A[1].dg, *q = acc;       /* (CTL = 32) */
        const int16_t *t0 = A[0].tb, *t1 = A[1].tb;
        if (A == L + DRW_NP - 1) {                      /* the last alone */
            do {
                p0 += i0, g0 += d0;
                *q++ += (t0[p0 >> 22] * (g0 >> 5)) >> 15;
            } while (q != acc + n);
            break;
        }
        do {
            int32_t a;
            p0 += i0, g0 += d0, a = (t0[p0 >> 22] * (g0 >> 5)) >> 15;
            p1 += i1, g1 += d1, a += (t1[p1 >> 22] * (g1 >> 5)) >> 15;
            *q++ += a;
        } while (q != acc + n);
    }
    V->perc = perc1;
    /* key click: high-passed noise, at the key contact and (half) at the release */
    if (V->gate && !v->gate) {
        V->gate = 0;
        if (v->stage != 4u)                             /* (given up, no key let go: no click) */
            V->clk = 16384;
    }
    clk0 = mulq15(V->clk, T->clk);
    if (clk0 > 16) {
        int32_t nst = V->nz, hp = V->hp, dc;
        V->clk = (V->clk * 3) >> 2;                     /* tau ~2.5 ms */
        clk1 = mulq15(V->clk, T->clk);
        if (V->gate == 2u)                              /* (as from silence, where the VCA opens over this block) */
            clk0 = 0;
        dc = clk1 - clk0;
        clk0 <<= 5;
        for (i = 0; i < n; i++) {
            int32_t z = (int32_t)(noise32(&nst) >> 17) - 16384, y = z - hp;
            hp += y >> 3;
            clk0 += dc;
            acc[i] += (y * (clk0 >> 5)) >> 15;
        }
        V->nz = nst;
        V->hp = hp;
    }
    V->gate = V->gate != 0;
    if (T->ddw || (T->dw && T->dg != T->dg0)) {         /* overdrive, coming in, going out or its knob moving */
        int32_t d0 = T->dg0, dd = T->dg - d0, c0 = T->dcomp0, dc = T->dcomp - c0, w = T->dw * 32;
        for (i = 0; i < n; i++) {
            int32_t a = acc[i], dg = d0 + ((dd * (int32_t)(i + 1u)) >> CTL_LOG2), y;
            y = (softclip((a * dg) >> 9) * (c0 + ((dc * (int32_t)(i + 1u)) >> CTL_LOG2))) >> 8;
            w += T->ddw;                                /* (n = 32) */
            acc[i] = a + (((y - a) * w) >> 13);         /* (|y - a| < 2^18: no overflow; w 8192: y) */
        }
    }
    /* voice_amp, its ramp by steps: the same values */
    damp = m->amp1 - m->amp0;
    amp = (m->amp0 << CTL_LOG2) + (damp < 0 ? (int32_t)CTL - 1 : 0);
    if (T->dw && !T->ddw && T->dg == T->dg0) {          /* overdrive */
        int32_t dg = T->dg, dcomp = T->dcomp;
        for (i = 0; i < n; i++, amp += damp)
            out[i] += mulq15(mulq15((softclip((acc[i] * dg) >> 9) * dcomp) >> 9, amp >> CTL_LOG2), VOICE_FS) << 1;
        return;
    }
    for (i = 0; i < n; i++, amp += damp)                /* acc: Q15 with headroom to 4.0 */
        out[i] += mulq15(mulq15(acc[i] >> 1, amp >> CTL_LOG2), VOICE_FS) << 1;
}

#if ORGAN_STEREO
/* the rotary's left and right: b, the part's mono block (after its effects, as an organ's amplifier feeds its speaker),
 * split at ~800 Hz, each rotor's half swung left and right by its turn, a quarter turn from its loudest -> sd, to add to
 * the left and take from the right: a mono sum is as it was. 0: no rotary, sd not written */
static int organ_side(const track_t *t, const int32_t *b, int32_t *sd)
{
    organ_trk_t *T = &ORGAN_MEM(t)->t;
    int32_t lp = T->xlp, h = T->pan0[0], l = T->pan0[1], i, dh = T->pan[0] - h, dl = T->pan[1] - l;
    if (!(h | l | T->pan[0] | T->pan[1]))
        return 0;
    T->pan0[0] = T->pan[0], T->pan0[1] = T->pan[1];
    for (i = 0; i < (int32_t)CTL; i++) {
        int32_t x = b[i], ph = h + ((dh * i) >> CTL_LOG2), pl = l + ((dl * i) >> CTL_LOG2);
        lp += ((x - lp) * 7) >> 6;                      /* ~800 Hz */
        sd[i] = (((x - lp) >> 4) * ph + (lp >> 4) * pl) >> 8;
    }
    T->xlp = lp;
    return 1;
}
#endif
#if ORGAN_ROT_PAN
/* the rotors as one pan, the high rotor (the horn) most of it, the low one under it; its depth follows the rotors'
 * amount. Q15 at this block's start (*p0, the last block's end) and end (*p1); 0 back: no rotary, mono */
static int organ_rot_pan(const track_t *t, int32_t *p0, int32_t *p1)
{
    organ_trk_t *T = &ORGAN_MEM(t)->t;
    int on = T->rwet[0] > 64 || T->rwet[1] > 64;
    int32_t s = (mulq15(sine_i(T->rph[0]), T->rwet[0]) * 3 + mulq15(sine_i(T->rph[1] + 0x40000000u), T->rwet[1])) >> 2;
    *p0 = T->rpan;
    *p1 = T->rpan = on ? mulq15(s, ORGAN_PAN_DEPTH) : 0;
    return on || *p0 != 0;                              /* (rwet eases out and stops under 32) */
}
#endif
