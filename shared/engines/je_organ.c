/* SPDX-License-Identifier: GPL-3.0-only AND MIT
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments (the WHEEL engine: MIT, notice below kept)
 * Copyright (C) 2026 Jimmhy Araya (COMBO, the stereo rotary and its brake, the drive's ramps: GPL-3.0-only)
 *
 * From the J Edition's eng_wheel.c, that is Felucca-Engines' (its file is under the MIT licence: LICENSES/
 * MIT-Felucca-Engines.txt, "Permission is hereby granted, free of charge, ...": that notice still covers the original
 * WHEEL code here), with what LIVEnPERF's eng_drawbar.c had: the rotary in stereo, the drive's amount ramped. Both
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
 * ORG_REG(t) the registration 0..23, and the ids in t->p of ORG_SUB ORG_BODY ORG_TOP (-8..8) ORG_PERC (0..6)
 * ORG_CLICK ORG_DRIVE (0..127) ORG_ROT (0..2). */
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

/* the 16 registrations (and COMBO's 8), one digit per bar: 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1' */
static const char *const N_DRW_REG[] = {"FLUTE", "MELLO", "HOLLW", "SMOOT", "3BAR", "BLUES", "GOSPL", "ROCK",
                                        "TOPS", "CLARI", "REED", "STRNG", "CHAPL", "BRITE", "BASS", "FULL",
                                        "C-FLT", "C-248", "C-STR", "C-RED", "C-FUL", "C-BAS", "C-MIX", "C-SFT"};
static const char DRW_REG[DRW_NREG][DRW_NP + 1] = {
    "008000000", /* FLUTE  one soft flute */
    "008400000", /* MELLO  flute and octave */
    "800800000", /* HOLLW  sub and octave, hollow */
    "838000000", /* SMOOT  smooth comping */
    "888000000", /* 3BAR   the first three bars out */
    "888800000", /* BLUES  three bars and the octave */
    "888600006", /* GOSPL  body with a little shimmer */
    "888000888", /* ROCK   body and the top three */
    "800000888", /* TOPS   sub and the top only */
    "008080800", /* CLARI  odd harmonics, reedy-hollow */
    "008765432", /* REED   a falling slope, brassy */
    "006876540", /* STRNG  bright and thin */
    "004432000", /* CHAPL  soft, churchy */
    "008888000", /* BRITE  even bars, bright */
    "858000000", /* BASS   for the left hand */
    "888888888", /* FULL   everything */
    "008000000", /* C-FLT  COMBO: one 8' tab */
    "008808000", /* C-248  8' 4' 2' */
    "008606060", /* C-STR  thin and bright */
    "008080800", /* C-RED  odd footages, reedy */
    "808888888", /* C-FUL  all but the fifth below */
    "808000000", /* C-BAS  16' and 8', the bass keys */
    "008000888", /* C-MIX  8' and the mixture */
    "006400000", /* C-SFT  soft */
};
static const char *const N_DRW_PERC[] = {"OFF", "2ND", "3RD", "2SOFT", "3SOFT", "2SLOW", "3SLOW"};
static const char *const N_DRW_ROTR[] = {"OFF", "SLOW", "FAST"};

/* partial frequency / note frequency, as a shift-and-add of the note's increment; FOLD_LIM:
 * the note increment above which the partial would pass DRW_FOLD */
static const uint32_t DRW_FOLD_LIM[DRW_NP] = {
    DRW_FOLD * 2u, DRW_FOLD / 3u * 2u, DRW_FOLD, DRW_FOLD / 2u, DRW_FOLD / 3u, DRW_FOLD / 4u, DRW_FOLD / 5u,
    DRW_FOLD / 6u, DRW_FOLD / 8u,
};
static inline uint32_t drw_ratio(uint32_t k, uint32_t x)
{
    switch (k) {
    case 0: return x >> 1;
    case 1: return x + (x >> 1);
    case 2: return x;
    case 3: return x << 1;
    case 4: return x * 3u;
    case 5: return x << 2;
    case 6: return x * 5u;
    case 7: return x * 6u;
    default: return x << 3;
    }
}

#define DRW_DGL 48               /* the drive gain's glide, Q8 a block */
/* rotor speeds as phase increments per block (CTL samples): Hz * CTL / FS * 2^32 */
#define DRW_HZ(h) ((int32_t)((h) * 3116457.0))
static const int32_t DRW_ROT_SPD[2][3] = {
    {0, DRW_HZ(0.8), DRW_HZ(6.7)},   /* high rotor: OFF (stops), SLOW, FAST */
    {0, DRW_HZ(0.7), DRW_HZ(5.8)},   /* low rotor */
};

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
} organ_vc_t;

typedef struct {
    organ_trk_t t;
    organ_vc_t v[NVOICE];
} organ_part_t;
/* the bar level 0..8 of partial k: the registration plus SUB / BODY / TOP */
static int32_t drw_level(const track_t *t, uint32_t k)
{
    int32_t d = DRW_REG[ORG_REG(t) % DRW_NREG][k] - '0';
    d += t->p[k < 2u ? ORG_SUB : k < 4u ? ORG_BODY : ORG_TOP];
    return clamp(d, 0, 8);
}

/* once per block, before the voices: bar gains, percussion, click, drive, the rotors */
static void organ_block(track_t *t)
{
    organ_trk_t *T = &ORGAN_MEM(t)->t;
    const int16_t *p = t->p;
    uint32_t k, perc = (uint32_t)p[ORG_PERC] % 7u, rot = (uint32_t)p[ORG_ROT] % 3u;
    int32_t s = 0, lv[DRW_NP];
    uint32_t norm;
    for (k = 0; k < DRW_NP; k++) {
        lv[k] = perc && k == DRW_NP - 1u ? 0 : DRW_LV[drw_level(t, k)];   /* PERC on: the 1' bar is off */
        s += lv[k];
    }
    /* sum of the gains = 2.4 s / (s + 1.5) (s in units of a full bar): one bar 0.96, three 1.6,
     * all nine 2.06 */
    norm = (uint32_t)(2u * 39322u * 32768u) / (uint32_t)(s + 49152);
    if (perc == 1u || perc == 2u || perc == 5u || perc == 6u)
        norm = (norm * 23170u) >> 15;                   /* normal percussion: the bars -3 dB */
    for (k = 0; k < DRW_NP; k++)
        T->g[k] = (int32_t)(((uint32_t)lv[k] * norm) >> 15);
    T->combo = ORG_REG(t) % DRW_NREG >= DRW_COMBO;
    T->pk = perc ? (int32_t)(3u + ((perc - 1u) & 1u)) : DRW_NP;   /* 2ND: 4', 3RD: 2 2/3' */
    T->plev = perc == 3u || perc == 4u ? 12000 : 24000;
    T->pdec = perc >= 5u ? 65457u : 65219u;             /* tau 0.6 s / 0.15 s */
    T->clk = p[ORG_CLICK] * 180;
    for (k = 0; k < NVOICE && !(t->v[k].active && t->v[k].env_out); k++) {}
    T->dg0 = T->dg, T->dcomp0 = T->dcomp;
    if (p[ORG_DRIVE]) {                                 /* y = 6 / (2 + g) tanh(g x / 2), g 1 .. 4 */
        int32_t g = 256 + p[ORG_DRIVE] * 6;
        /* turned under a held key its gain is the note's too (up to twice): it glides, DRW_DGL a block (the whole range
         * in ~12 ms), each block ramped (it was a step a block, 4 to 30 % of the peak) */
        T->dg = k == NVOICE || !T->dw ? g : T->dg + clamp(g - T->dg, -DRW_DGL, DRW_DGL);
        T->dcomp = (6 * 256 * 256) / (512 + T->dg);
    }
    T->dw = clamp(T->dw + T->ddw, 0, 256);              /* switched on a sounding note: in or out in ~6 ms */
    T->ddw = clamp((p[ORG_DRIVE] ? 256 : 0) - T->dw, -32, 32);
    if (k == NVOICE)                                    /* (nothing sounds: at once) */
        T->dw = p[ORG_DRIVE] ? 256 : 0, T->ddw = 0;
    if (k == NVOICE || !T->dw)
        T->dg0 = T->dg, T->dcomp0 = T->dcomp;
    /* rotors: each speed eases to its target (high rotor tau ~0.37 s, low ~1.5 s) */
    for (k = 0; k < 2u; k++) {
        int32_t sp, c, sn, dep;
        T->rsp[k] += (DRW_ROT_SPD[k][rot] - T->rsp[k]) >> (k ? 11 : 9);
        sp = T->rsp[k];
        T->rph[k] += (uint32_t)sp;
        sn = sine_i(T->rph[k]);
        c = sine_i(T->rph[k] + 0x40000000u);
        dep = k ? 7000 : 13000;                         /* AM depth: low rotor 21 %, high 40 % */
        T->am[k] = 32767 - mulq15(dep, (32767 - c) >> 1);
        T->fm[k] = (sn * (sp >> (k ? 17 : 16))) >> 15;  /* Doppler: +-0.5 % fast (high), +-0.2 % (low) */
    }
    /* switched off, the rotors are heard slowing down, each at its own
     * pace (above); once slower than SLOW a rotor's share goes out with its speed: from FAST the high one is gone in
     * ~2 s, the low one in ~6. Another preset with no rotary: out in ~25 ms, as before */
    k = t->preset | (uint32_t)t->user << 8;
    if (T->pre != k)
        T->pre = k, T->fresh = 64;
    if (rot)
        T->brk = 1;
    else if (T->fresh)
        T->brk = 0;
    T->fresh -= T->fresh != 0;
    for (k = 0; k < 2u; k++) {
        int32_t slow = DRW_ROT_SPD[k][1], w = rot ? 32767 : 0;
        if (!rot && T->brk)
            w = T->rsp[k] >= slow ? 32767 : (T->rsp[k] >> 6) * 32767 / (slow >> 6);
        T->rwet[k] += (w - T->rwet[k]) >> 5;            /* ~25 ms */
        T->am[k] = 32767 - mulq15(T->rwet[k], 32767 - T->am[k]);
        T->fm[k] = mulq15(T->fm[k], T->rwet[k]);
#if ORGAN_STEREO
        T->pan[k] = mulq15(mulq15(k ? ORGAN_WIDTH_LO : ORGAN_WIDTH_HI, sine_i(T->rph[k])), T->rwet[k]);
#endif
    }
}

static void organ_note_on(track_t *t, voice_t *v)
{
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, k, held = 0;
    organ_vc_t *V = &ORGAN_MEM(t)->v[vi];
    for (k = 0; k < NVOICE; k++)                        /* single trigger: another key of the part held? */
        if (&t->v[k] != v && t->v[k].active && t->v[k].gate && t->v[k].stage != 4u)
            held = 1;
    if (!V->init) {                                     /* the wheels: spread start phases, then free running */
        for (k = 0; k < DRW_NP; k++)
            V->ph[k] = (k * 0x9E3779B9u) ^ (vi * 0x7F4A7C15u);
        V->nz = 0x13579BDF + (int32_t)vi;
        V->init = 1;
    }
    V->perc = held ? 0 : 32767;
    V->clk = 32767;
    V->hp = 0;
    V->gate = v->env || v->env_out ? 2 : 1;             /* 2: a voice still sounding (its click fades in, below) */
}

static void organ_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    organ_part_t *P = ORGAN_MEM(t);
    const organ_trk_t *T = &P->t;
    organ_vc_t *V = &P->v[(uint32_t)(v - t->v) % NVOICE];
    int32_t acc[CTL], perc1, clk0, clk1;
    uint32_t i, k;
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++)
        acc[i] = 0;
    perc1 = (int32_t)(((uint32_t)V->perc * T->pdec) >> 16);
    for (k = 0; k < DRW_NP; k++) {
        uint32_t x = m->inc, inc, ph = V->ph[k];
        int32_t g1 = T->g[k], g0 = V->gp[k], r;
        const int16_t *tb;
        if ((int32_t)k == T->pk)
            g1 += mulq15(T->plev, perc1);
        while (x > DRW_FOLD_LIM[k])                     /* fold back above ~6 kHz */
            x >>= 1;
        inc = drw_ratio(k, x);
        r = inc < DRW_XOVER;                            /* 1: the low rotor */
        tb = T->combo && inc < DRW_CMB_LIM ? WT_COMBO : SINE;
        g1 = mulq15(g1, T->am[r]);
        inc += (uint32_t)((int32_t)(inc >> 16) * T->fm[r]);
        V->gp[k] = g1;
        if (!g0 && !g1) {
            V->ph[k] = ph + inc * n;
            continue;
        }
        if (g0 == g1) {
            for (i = 0; i < n; i++) {
                ph += inc;
                acc[i] += (tb[ph >> 22] * g1) >> 15;
            }
        } else {                                        /* gain ramp over the block (CTL = 32) */
            int32_t gq = g0 << 5, dg = g1 - g0;
            for (i = 0; i < n; i++) {
                ph += inc;
                gq += dg;
                acc[i] += (tb[ph >> 22] * (gq >> 5)) >> 15;
            }
        }
        V->ph[k] = ph;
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
    if (T->ddw || (T->dw && T->dg != T->dg0)) {         /* overdrive, coming in, going out or its amount turned */
        int32_t dg = T->dg, dcomp = T->dcomp, d0 = T->dg0, c0 = T->dcomp0, w = T->dw * 32;
        for (i = 0; i < n; i++) {
            int32_t a = acc[i], y = (softclip((a * dg) >> 9) * dcomp) >> 8;
            if (d0 != dg) {
                int32_t y0 = (softclip((a * d0) >> 9) * c0) >> 8;
                y = y0 + (((y - y0) * (int32_t)i) >> CTL_LOG2);
            }
            w += T->ddw;                                /* (n = 32) */
            acc[i] = a + (((y - a) * w) >> 13);         /* (|y - a| < 2^18: no overflow) */
        }
    } else if (T->dw) {                                 /* overdrive */
        int32_t dg = T->dg, dcomp = T->dcomp;
        for (i = 0; i < n; i++)
            acc[i] = (softclip((acc[i] * dg) >> 9) * dcomp) >> 8;
    }
    for (i = 0; i < n; i++)                             /* acc: Q15 with headroom to 4.0 */
        out[i] += voice_amp(acc[i] >> 1, m, i) << 1;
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
