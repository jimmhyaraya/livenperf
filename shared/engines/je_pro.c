/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-PRO, shared (README.md here): the 1978 five-voice polysynth's sound. From LIVEnPERF 1.1's POLYMOD, tuned by the Yei
 * Edition 0.6.4 against the original's service manual (revision 3); this is the Yei's file (yei/firmware/src/
 * eng_polymod.c, with 654bc22a's fix), the names apart. Two oscillators, A synced to B when its wave says so, and its
 * POLY MOD: the filter's envelope and oscillator B bend A's pitch, A's pulse width or the filter, at audio rate; then a
 * 4-pole low-pass.
 *   filter env  an ADSR of its own (pro_fenv), the attack an RC's curve; POLY MOD's envelope too, and FILTER ENV full is
 *               9 octaves (the host's part of it in m->cutoff, the same again here)
 *   volume      nothing under ~0.12 of the envelope, then straight (pro_amp): the original's last transistor; a release
 *               is 40 dB down in 2.4 time constants, not 4.6
 *   filter      four TPT stages, the loop solved with no delay: the resonance in tune (1 V an octave) and the same at
 *               every cutoff; it sings from 8.25 of 10
 *   POLY MOD    in octaves. Full: the envelope +4 octaves to A's pitch (+2.7 at half); B +-7.5 semitones, +-3.5 octaves
 *               to the filter, +-55 points of width as a triangle, and from 0 up twice that as a saw or a pulse (those
 *               are not centred on 0 in the original). The filter follows B every 2 samples
 *   pulse       4 .. 96 % wide, and as high as the saw, peak to peak
 *   SYNC        A restarts where B wrapped, inside the sample, the step band-limited
 *
 * The host defines, before the include, the places of the engine's values:
 *   PRO_WAVA 0 SAW 1 PLS 2 SAWS 3 PLSS (S: synced to B)   PRO_WAVB 0 SAW 1 TRI 2 PLS 3 LOW (an LFO for POLY MOD, not heard)
 *   PRO_TUNB 0 .. 36 semitones (LOW: its rate, 0.25 .. 80 Hz)   PRO_MIXB PRO_PMOD PRO_CUT PRO_RES 0 .. 127
 *   PRO_ROUT PRO_R_*   PRO_PW -64 .. 63 (0: the square)   PRO_FATK PRO_FDEC PRO_FSUS PRO_FREL 0 .. 127
 *   PRO_TRACK(p)  how the cutoff follows the key: 0 not, 1 a fifth an octave (what it always was), 2 an octave an octave
 *   PRO_WAS(t, id)  optional: the value (PRO_MIXB, PRO_PMOD, PRO_RES) the last block was made with: one that moved goes
 *               there sample by sample (LIVEnPERF; without it: at the block's edge)
 *   PRO_LAW     with JE_OLD_LAW: 0 in a sound saved before 0.6.4 (pro_render_063, sample by sample as it was)
 * The voices of a part are the host's too (engine_t.poly): the J Edition 5, as the original; LIVEnPERF 8 (sounds stored with
 * chords of six notes and more). Nothing here counts them.
 *   optional, the original's mixer and waves, each 0 in a sound of before (the host names their places with PRO_MORE):
 *               PRO_MIXA 0 .. 127 A's level (127 in a sound of before)   PRO_NOISE 0 .. 127 white noise into the filter
 *               PRO_WMORE bit 0 A's other wave too, bits 1 .. 3 B's SAW, TRI, PLS added to its own
 *               PRO_PWB 1 .. 127 B's pulse width (64, and 0: the square); PRO_WMORE bit 4: B's width moves with A's (the
 *               LFO on both, the original's WHEEL MOD to PW A and PW B)
 *               PRO_WMORE bits 5, 6: the LFO's vibrato not on A, not on B (the host takes it out of the pitch and
 *               gives it in PRO_LFO16, 1/16 semitones)
 *               PRO_FINEB 0 .. 127 B's FINE, up to a semitone above
 *               PRO_FRQA 0 .. 48 A above the key, semitones
 *               PRO_PMDST 0: PRO_ROUT's routes; else POLY MOD as the original has it, bit 0 FREQ A, 1 PW A, 2 FILTER
 *               (bit 3 alone: none of them), bit 4 A, bit 5 B with no wave lit (not heard):
 *               PRO_FRQA bit 6 (64; the semitones are its low six bits): B's KEYBOARD the other way from what a sound
 *               of before has: B at middle C's pitch whatever the key; in LO FREQ (PRO_WAVB 3) B's rate follows the key,
 *               an octave an octave from middle C (the host's switch: on = bit 6 in LO FREQ, bit 6 clear out of it)
 *               LO FREQ's wave: PRO_WMORE's bits 1 .. 3, SAW, TRI, PLS, summed if more than one; none lit: the triangle
 *               (what LO FREQ always was). With POLY MOD as the original has it, LO FREQ's B is in the mixer at PRO_MIXB
 *               PRO_PMOD is the filter envelope's amount and PRO_PMB oscillator B's, both to every destination lit
 * It gives pro_note_on, pro_fenv (engine_t.fenv: Q15), pro_amp (engine_t.amp) and pro_render. */
#ifndef PRO_FATKK                       /* optional: the filter envelope's ATTACK coefficient a block (Q16), the host's law
                                         * (a value past 127) */
#define PRO_FATKK(p) (1u + ((ENV_EXP[(p)[PRO_FATK] & 127] * 21u) >> 6))
#endif
#ifndef PRO_EXPK                        /* optional: the filter envelope's DECAY / RELEASE coefficient (Q16), the host's law */
#define PRO_EXPK(p, id, rel) ENV_EXP[(p)[id] & 127]
#endif
#ifndef PRO_FENV                        /* the filter envelope's reach here (e: Q15), on top of the voice's own, the same:
                                         * 9 octaves in all at 63 */
#define PRO_FENV(e, p) (((e) * (p)[P_ED_FLT]) >> 7)
#endif
#ifndef PRO_CUTX                        /* optional: more CUTOFF than the value's 127 holds, in its steps << 8 (the
                                        * original's 8.6 .. 10 with the filter's KEYBOARD on: heard on the low keys) */
#define PRO_CUTX(p) 0
#endif
#ifndef PRO_LOWAVE                      /* optional: 0 = a sound stored before LO FREQ took B's lit wave and its place in the
                                        * mixer: the triangle alone, out of the mixer, as it was saved */
#define PRO_LOWAVE(p) 1
#endif
#ifndef PRO_WAS
#define PRO_WAS(t, id) ((t)->p[id])
#endif
#define PRO_FE_ATK (1 << 25)           /* s[7]: the filter envelope, Q24, and its attack's flag */
#define PRO_FE_VAL ((1 << 25) - 1)
#define PRO_FE_TOP 21810381            /* the attack's target: 1.3 (Q24) */
#define PRO_WMAX 15073                 /* the pulse's width: this far from the half (Q15 of a turn: 46 points) */
#ifndef PRO_ACUT                        /* optional (LIVEnPERF 2.7): how far A is turned down in the mixer, 0 .. 127, for a
                                         * firmware that keeps that and not the level (0 is then a sound of before) */
#define PRO_ACUT(p) (127 - clamp((p)[PRO_MIXA], 0, 127))
#endif
#ifndef PRO_WFULL                       /* optional: 1 = the pulse's width goes all the way, as the original's: at 0 and at 10
                                        * (and where POLY MOD or the wheel push it past) the pulse closes and is silent */
#define PRO_WFULL(p) 0
#endif
#define PRO_WLIM(p) (PRO_WFULL(p) ? 16383 : PRO_WMAX)
#ifndef PRO_BFILT                       /* optional: B's most on the filter with POLY MOD as the original has it, in q8
                                         * steps a unit of its amount: 99 = 3.5 octaves each way (what it was) */
#define PRO_BFILT(p) 99
#endif
#ifndef PRO_LOMOD                       /* optional: the LFO on B (l: PRO_LFO16, 0 when it is not on B) on LO FREQ's rate r */
#define PRO_LOMOD(p, r, l) (r)
#endif
#ifndef PRO_LORATE                      /* optional: LO FREQ's rate for B's FREQUENCY t (semitones), a phase step a sample */
#define PRO_LORATE(p, t) ((uint32_t)((t) * (t) / 4 + 1) * 24348u)
#endif
#ifndef PRO_PMODC                       /* optional: POLY-MOD FILT ENV's reach on A's pitch for the amount a (0 .. 127), 1/256
                                         * semitone at the envelope's top; a host may give it between two amounts (a knob
                                         * turned: no steps) */
#define PRO_PMODC(t, p, a) ((a) * (4936 - 16 * (a)) / 30)
#endif
#ifndef PRO_EPWX                        /* optional: how far FILT ENV at its most moves A's pulse width, in 16ths of a
                                         * whole turn (16: one turn) */
#define PRO_EPWX(p) 16
#endif
#ifndef PRO_BPW                         /* optional: B's most on A's pulse width, a unit of its amount (142: 0.55 of a turn) */
#define PRO_BPW(p) 142
#endif
#ifndef PRO_LOPH                        /* optional: where B is when a silent voice starts (its phase). The original's
                                         * oscillators never stop, so in LO FREQ each voice of a chord is somewhere else
                                         * along B's wave (Sawtooth Arpeggiator: the notes take turns) */
#define PRO_LOPH(t, v) 0u
#endif
enum { PRO_R_EA, PRO_R_BA, PRO_R_EPW, PRO_R_BPW, PRO_R_BFL, PRO_R_ALL };   /* E>A B>A E>PW B>PW B>FL ALL */

static void pro_note_on(track_t *t, voice_t *v)
{
    if (!v->env && !v->env_out) {                     /* (Yei 0.2: the ladder's states too, as eng_ladder.c) */
        v->ph[0] = 0;
        v->ph[1] = PRO_LOPH(t, v);
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = v->s[6] = 0;
        v->s[5] = t->p[PRO_CUT] << 8;                    /* (eng_ladder.c je_cut_glide: from the knob) */
        v->s[7] = 0;
        v->ph[2] = 0;
    }
    v->s[7] |= PRO_FE_ATK;                             /* the filter envelope: its attack, from where it is */
}

#if JE_OLD_LAW
/* the filter envelope is its own: by the new laws, and in a sound of before once one of its four was touched */
static inline int pro_own(const int16_t *p)
{
    return p[PRO_LAW] || p[PRO_FATK] || p[PRO_FDEC] || p[PRO_FSUS] != 127 || p[PRO_FREL];
}
#endif
/* a block of the filter envelope, before the voice's modulation is made; env: the volume's. Q15 */
static int32_t pro_fenv(track_t *t, voice_t *v, int32_t env)
{
    const int16_t *p = t->p;
    int32_t f = v->s[7] & PRO_FE_VAL, atk = v->s[7] & PRO_FE_ATK;
#if JE_OLD_LAW
    if (!pro_own(p))
        return env;
#endif
    if (!v->gate) {
        atk = 0;
        f -= mulq16(f, PRO_EXPK(p, PRO_FREL, 1));
    } else if (atk) {
        f = p[PRO_FATK] > 0 ? f + mulq16(PRO_FE_TOP - f, PRO_FATKK(p)) : 1 << 24;
        if (f >= 1 << 24)
            f = 1 << 24, atk = 0;
    } else {
        f += mulq16(clamp(p[PRO_FSUS], 0, 127) * 132104 - f, PRO_EXPK(p, PRO_FDEC, 0));   /* (127: 1.0) */
    }
    f = clamp(f, 0, 1 << 24);
    v->s[7] = f | atk | (v->s[7] & ~(PRO_FE_ATK | PRO_FE_VAL));   /* (.. and POLY MOD > FILTER's share, pro_render) */
    return f >= 1 << 24 ? 32767 : f >> 9;
}

/* the volume's law (engine_t.amp): 1.136 e - 0.136, its foot rounded between 0.04 and 0.2. A release there: over */
static int32_t pro_amp(track_t *t, voice_t *v, int32_t e)
{
    int32_t d = e - 1311;
#if JE_OLD_LAW
    if (!t->p[PRO_LAW])
        return e;
#endif
    if (e >= 6554)
        return e - (((32767 - e) * 4456) >> 15);
    e = d > 0 ? (((d * d) >> 13) * 29) >> 5 : 0;        /* 3.55 d^2 (Q15: 3.55 / 32768 = 29 / 2^18) */
    if (!e && v->stage == 3 && !v->env_out)
        v->env = 0;                                     /* (silent: the voice is free) */
    return e;
}

/* the cutoff the key adds (q8; d: 1/16 semitones from C4) */
static inline int32_t pro_track(const int16_t *p, int32_t d)
{
    uint32_t k = (uint32_t)PRO_TRACK(p);
    return !k ? 0 : k == 2u ? (d * 4786) >> 8 : (64 * d) >> 4;   /* (14.02 steps an octave) */
}

#ifndef JE_HOT
#define JE_HOT                                  /* the host's: where a voice's loop goes (fast memory) .. */
#define JE_FAR(f) f                             /* .. and a call from there to a function that stays in the flash */
#endif
/* mulq16 for a k under 2^16 (these): one 64-bit product, not two and their sum; the same result */
static inline __attribute__((always_inline)) int32_t pro_mul(int32_t a, uint32_t k) { return (int32_t)(((int64_t)a * (int32_t)k) >> 16); }

/* one TPT one-pole stage (LIVEnPERF 1.1's ladder) */
static inline __attribute__((always_inline)) int32_t pro_tpt(int32_t x, int32_t *s, int32_t gk)
{
    int32_t v = pro_mul(x - *s, (uint32_t)gk), y = v + *s;
    *s = y + v;
    return y;
}

#if JE_OLD_LAW
/* what was saved before 0.6.4 (0.6.3's code), and its ladder, LIVEnPERF 1.1's (Q12, the output fed back a sample late) */
static inline int32_t pro_lad_gk(int32_t cut)
{
    int32_t ci, g;
    cut = clamp(cut, 0, 127 << 8);
    ci = cut >> 8;
    g = SVF_G[ci];
    if (ci < 127)
        g += ((SVF_G[ci + 1] - g) * (cut & 255)) >> 8;
    return (int32_t)(((uint32_t)g << 16) / (uint32_t)(4096 + g));
}
static inline int32_t pro_lad4(int32_t x, int32_t *st, int32_t gk, int32_t k)
{
    int32_t y = softclip(x - ((k * st[4]) >> 12));
    y = pro_tpt(y, &st[0], gk);
    y = pro_tpt(y, &st[1], gk);
    y = pro_tpt(y, &st[2], gk);
    y = pro_tpt(y, &st[3], gk);
    st[4] = y;
    return y;
}
static inline int32_t pro_shape063(const track_t *t, const vmod_t *m)
{
    return t->p[PRO_PW] ? clamp(m->shape + (t->p[PRO_PW] << 8), 1 << 8, 127 << 8) : m->shape;
}
static __attribute__((noinline)) void pro_render_063(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t wa = (uint32_t)p[PRO_WAVA] & 3u, wb = (uint32_t)p[PRO_WAVB] & 3u, rt = (uint32_t)p[PRO_ROUT] % 6u, i;
    uint32_t sync = wa >= 2u, pls = wa & 1u, low = wb == 3u, ia = m->inc, ib, pa = v->ph[0], pb = v->ph[1];
    uint32_t pw = 0x80000000u + (uint32_t)((pro_shape063(t, m) - (64 << 8)) << 15);   /* (Yei: + PW) */
    int32_t mixb = low ? 0 : p[PRO_MIXB] * 258, amt = p[PRO_PMOD] * 258, k = p[PRO_RES] * 15600 / 127, st[5], gk;
    int32_t env = mulq15(m->envq15, amt), cut;
    int sa = rt == PRO_R_EA || rt == PRO_R_ALL, sb = rt == PRO_R_BA || rt == PRO_R_ALL;   /* A's pitch from the env / B */
    int wpe = rt == PRO_R_EPW, wpb = rt == PRO_R_BPW, fb = rt == PRO_R_BFL || rt == PRO_R_ALL;
    int32_t dc = v->s[6], bl = sync || dc;            /* the synced A's DC (its cycles cut short: up to half the level, */
    for (i = 0; i < 5u; i++)                          /* a thump at each note's end) out, ~14 Hz, Q9; no sync: as it was */
        st[i] = v->s[i];
    v->s[5] &= 32767;                                 /* (pro_render's own part of it) */
    cut = je_cut_glide(&v->s[5], p[PRO_CUT]) + PRO_CUTX(p) + m->cutoff + pro_track(p, je_key16(t, v) - 60 * 16);
    if (low)
        ib = (uint32_t)(p[PRO_TUNB] * p[PRO_TUNB] / 4 + 1) * 24348u;                        /* 0.25 .. 80 Hz */
    else {
        ib = pitch_inc((uint32_t)clamp(m->pitch16 + p[PRO_TUNB] * 16, 0, 2047));
        if (m->fine)
            ib += (uint32_t)((int32_t)(ib >> 12) * m->fine);
    }
    if (wpe)
        pw += (uint32_t)env << 15;                                                 /* (the env narrows the pulse) */
    gk = pro_lad_gk(cut);
    for (i = 0; i < n; i++) {
        int32_t b = wb == 1u ? osc_tri(pb) : wb == 2u ? osc_pulse(pb, ib, 0x80000000u) : osc_saw(pb, ib), a, s, mq;
        uint32_t pb0 = pb, inc = ia, w = pw;
        if (low)
            b = osc_tri(pb);
        mq = mulq15(b, amt);
        if (sa || sb) {                                                             /* A's pitch: up to an octave either way */
            int32_t d = (sa ? env : 0) + (sb ? mq : 0);
            inc = (uint32_t)clamp((int32_t)(((int64_t)ia * (32768 + clamp(d, -16384, 32767))) >> 15), 0, 0x7FFFFFFF);
        }
        if (wpb)
            w += (uint32_t)(mq >> 1) << 16;
        if (fb && !(i & 7u))
            gk = pro_lad_gk(cut + (mq >> 3));                                           /* (B in the filter: up to ~16 steps) */
        a = pls ? osc_pulse(pa, inc, w) : osc_saw(pa, inc);
        pa += inc;
        pb += ib;
        if (sync && pb < pb0)                                                       /* B wrapped: A starts over */
            pa = 0;
        s = (a >> 1) + (mulq15(b, mixb) >> 1);
        s = pro_lad4(s, st, gk, k);
        if (bl) {
            int32_t d = dc >> 9;
            dc += sync ? s - d : -d;                    /* (sync just off: it lets go) */
            s = clamp(s - d, -65000, 65000);
        }
        out[i] += mulq15(mulq15(s, amp_at(m, i)), VOICE_FS) << 1;
    }
    v->ph[0] = pa;
    v->ph[1] = pb;
    for (i = 0; i < 5u; i++)
        v->s[i] = st[i];
    v->s[6] = !sync && dc > -512 && dc < 512 ? 0 : dc;
}

#endif

/* a stage's coefficient g / (1 + g), g = tan(pi fc / FS), Q16, of the cutoff steps 0 .. 127 (30 Hz .. 16 kHz, CUTOFF_HZ):
 * straight from the frequency (SVF_G's Q12 is up to 3 % off at the bottom: half a semitone of a singing filter) */
#ifndef LNP_TAB_HOT                     /* (a host that orders its image: a place for the table every block reads) */
#define LNP_TAB_HOT
#endif
static const uint16_t PRO_G[129] LNP_TAB_HOT = {
    140, 147, 154, 162, 170, 179, 188, 197, 207, 218, 229, 240,
    253, 265, 279, 293, 307, 323, 339, 356, 374, 393, 413, 434,
    456, 479, 503, 528, 554, 582, 612, 642, 674, 708, 744, 781,
    820, 861, 904, 949, 997, 1046, 1099, 1153, 1211, 1271, 1334, 1400,
    1470, 1542, 1619, 1699, 1782, 1870, 1962, 2059, 2160, 2265, 2376, 2492,
    2614, 2741, 2874, 3013, 3158, 3311, 3470, 3636, 3810, 3992, 4182, 4381,
    4588, 4804, 5030, 5266, 5512, 5768, 6035, 6314, 6604, 6906, 7220, 7548,
    7888, 8243, 8611, 8994, 9391, 9804, 10233, 10677, 11139, 11617, 12113, 12627,
    13159, 13710, 14281, 14871, 15482, 16114, 16767, 17443, 18141, 18864, 19610, 20382,
    21181, 22007, 22862, 23747, 24663, 25614, 26601, 27626, 28693, 29804, 30965, 32180,
    33455, 34796, 36214, 37716, 39318, 41034, 42884, 44893, 44893,
};
/* The filter: four stages, what they give at once fed back k times. Its chip in the Rev 3 (the CEM3320) leaves the signal
 * clean and bends only what comes back, in its resonance cell (JJ, by ear): softly, by PRO_BACK of the filter's output,
 * some 0.95 V where a full saw is some 1.33 V (estimated: the voice's schematic and the chip's sheet), so a loud sound
 * keeps its body under resonance. PRO_FTOP: where the chip itself clips, 12 V from top to bottom.
 * At cutoff c (q8), feedback k (Q13): y = cx x + cy S by the loop solved without the bend, S what the stages hold;
 * cx = G^4 a, Q14, cy = (1 - G) a, Q16, a = 1 / (1 + k G^4); kb: k PRO_BACK, the most that comes back, halved */
#define PRO_BACK 11700
#define PRO_FTOP 65000                          /* (74000 by the voltages: kept inside what the volume multiplies) */
typedef struct { uint32_t g; int32_t cx; uint32_t cy; int32_t kb; } pro_coef_t;
static inline void pro_coef(pro_coef_t *q, int32_t c, uint32_t k)
{
    uint32_t i, g, g4, a;
    c = clamp(c, 0, 127 << 8);
    i = (uint32_t)c >> 8;
    q->g = g = PRO_G[i] + (((uint32_t)(PRO_G[i + 1u] - PRO_G[i]) * ((uint32_t)c & 255u)) >> 8);
    g4 = (g * g) >> 16;
    g4 = (g4 * g4) >> 16;
    a = 0xFFFFFFFFu / (65536u + ((k * g4) >> 13));
    a = a > 65535u ? 65535u : a;
    q->cx = (int32_t)((g4 * a) >> 18);
    q->cy = ((65536u - g) * a) >> 16;
    q->kb = (int32_t)((k * PRO_BACK) >> 14);
}
/* a sample of it: the stages st[0..3] Q15 << 7. x under 131072 */
static inline __attribute__((always_inline)) int32_t pro_filter(int32_t x, int32_t *st, const pro_coef_t *q)
{
    uint32_t g = q->g;
    int32_t S = st[3] + pro_mul(st[2] + pro_mul(st[1] + pro_mul(st[0], g), g), g);
    int32_t y = ((x * q->cx) >> 14) + (pro_mul(S, q->cy) >> 7);
    x = (x - ((softclip((y * (32768 * 256 / PRO_BACK)) >> 8) * q->kb) >> 14)) * 128;
    x = pro_tpt(x, &st[0], (int32_t)g);
    x = pro_tpt(x, &st[1], (int32_t)g);
    x = pro_tpt(x, &st[2], (int32_t)g);
    return clamp(pro_tpt(x, &st[3], (int32_t)g) >> 7, -PRO_FTOP, PRO_FTOP);
}
/* inc up d octaves (Q15, -1 .. 1.99), at most 3/8 of a turn a sample: 2^f by a parabola, exact at whole octaves */
static inline uint32_t pro_exp(uint32_t inc, int32_t d)
{
    int32_t f = d & 32767, r = pro_mul((int32_t)inc, (uint32_t)(32768 + ((f * (21512 + ((f * 11256) >> 15))) >> 15)));
    d = (d >> 15) + 1;                                  /* (r: half of it) */
    f = (int32_t)((3u << 29) >> d);
    return (uint32_t)(r > f ? f : r) << d;
}
/* osc_saw for inc < half a turn: one test a sample instead of two away from the wrap (the same to the last bit) */
static inline int32_t pro_saw(uint32_t ph, uint32_t inc)
{
    int32_t s = (int32_t)(ph >> 16) - 32768;
    return ph + inc < inc + inc ? s - blep(ph, inc) : s;
}
/* the pulse, W wide: two saws (the same to the last bit). Its plain part stays in the loop and the samples beside an edge,
 * a few in a hundred, go out of it: a whole pulse in one function was a call at every sample on the instrument (0.9.0: Elec
 * Piano's peak up 6 points), and both edges inside every loop are 1.4 KB more of code to fetch */
static JE_HOT int32_t pro_edge(uint32_t ph, uint32_t inc, uint32_t p2)
{
    return blep(p2, inc) - blep(ph, inc);
}
static inline __attribute__((always_inline)) int32_t pro_pls(uint32_t ph, uint32_t inc, uint32_t w)
{
    uint32_t p2 = ph + w, i2 = inc + inc;
    int32_t s = (int32_t)(ph >> 16) - (int32_t)(p2 >> 16);
    if (ph + inc < i2 || p2 + inc < i2)
        s += pro_edge(ph, inc, p2);
    return s >> 1;
}
/* oscillator A, band-limited, and plain (SYNC's step is measured on that): the saw at half scale, the pulse as high */
static inline int32_t pro_osc(uint32_t pls, uint32_t ph, uint32_t inc, uint32_t w)
{
    return pls ? pro_pls(ph, inc, w) : pro_saw(ph, inc) >> 1;
}
static inline int32_t pro_plain(uint32_t pls, uint32_t ph, uint32_t w)
{
    int32_t s = (int32_t)(ph >> 16) - 32768;
    return (pls ? s - ((int32_t)((ph + w) >> 16) - 32768) : s) >> 1;
}

/* A's loop with B bending it, sample by sample. BOTH: A's two waves at once; BLIM: B's reach on A's pitch kept within
 * pro_exp's -1 .. 1.99 octaves, which one wave of B at a pitch never leaves (its 0 .. 65535 or -32768 .. 32767 times at
 * most 20447 of 32768; QA swept every pitch and width: -20128 .. 61021) and two or three summed, or a very slow B, do. Twice below, so a sound with neither pays for neither (LIVEnPERF 2.7: the Pro's
 * load; the same to the last bit) */
#define PRO_BEND(BOTH, BLIM) \
        for (i = 0; i < n; i++) {                                                                                                \
            uint32_t inc = sb ? pro_exp(ia, BLIM(mulq15(bb[i], sb))) : ia;   /* (pro_exp: -1 .. 1.99 octaves) */                 \
            int32_t a;                                                                                                           \
            ia += (uint32_t)dia;                                                                                                 \
            if (wm | dwm) {                                                                                                      \
                w = (1u << 31) + ((uint32_t)clamp(pw0 + 2 * mulq15(bb[i] >> 1, wm), -PRO_WLIM(p), PRO_WLIM(p)) << 17);                    \
                pw0 += dw, wm += dwm;                                                                                            \
            } else {                                                                                                             \
                w += (uint32_t)dw;                                                                                               \
            }                                                                                                                    \
            if (sync && pb < ib) {                      /* B wrapped since the last sample: A starts over there */               \
                uint32_t d = ib >> 15, tq = d ? pb / d : 0u, i2 = inc >> 15, pre, u;                                             \
                int32_t h;                                                                                                       \
                tq = tq > 32767u ? 32767u : tq;         /* how long ago, Q15 of a sample */                                      \
                pre = pa - tq * i2;                     /* where A was then */                                                   \
                h = pro_plain(pls, 0, w) - pro_plain(pls, pre, w);   /* the step */                                              \
                if (BOTH)                                                                                                        \
                    h += pro_plain(!pls, 0, w) - pro_plain(!pls, pre, w);                                                        \
                if (pa >= inc)                          /* (A about to wrap by itself: its own is in already) */                 \
                    mix[i] += ((h >> 2) * (int32_t)((tq * tq) >> 15)) >> 14;                                                     \
                pa = tq * i2;                                                                                                    \
                u = 32767u - tq;                                                                                                 \
                a = pro_plain(pls, pa, w) + (BOTH ? pro_plain(!pls, pa, w) : 0) - (((h >> 2) * (int32_t)((u * u) >> 15)) >> 14); \
            } else {                                                                                                             \
                if (BOTH) {                             /* (the two waves: A's saw computed once, the same sample) */            \
                    int32_t s_ = pro_saw(pa, inc);                                                                               \
                    a = ((s_ - pro_saw(pa + w, inc)) >> 1) + (s_ >> 1);                                                          \
                } else {                                                                                                         \
                    a = pro_osc(pls, pa, inc, w);                                                                                \
                }                                                                                                                \
            }                                                                                                                    \
            pa += inc;                                                                                                           \
            pb += ib;                                                                                                            \
            mix[i + 1u] += a;                                                                                                    \
        }
#define PRO_LIM1(x) (x)
#define PRO_LIM3(x) clamp(x, -32768, 65535)

/* s[4]: the mix's last sample and, below bit 8, PW, which goes from the last block's to this one's sample by sample. With
 * JE_OLD_LAW the mix's alone, as 0.6.5's sounds have it: PW moves at the block's edge, and s[4] is pro_render_063's too */
#if JE_OLD_LAW
#define PRO_S4_MIX(s) (s)
#define PRO_S4_PW(s, pw) (pw)
#define PRO_S4(mix, pw) (mix)
#else
#define PRO_S4_MIX(s) ((s) >> 8)
#define PRO_S4_PW(s, pw) (((s) & 255) - 128)
#define PRO_S4(mix, pw) ((mix) * 256 + (pw) + 128)
#endif
/* voice state: s[0..3] the filter's stages (Q15 << 7), s[4] PW and, from bit 8, the mix's last sample (the mix runs one
 * late: SYNC's step reaches back into it), s[5] CUT's glide and, from bit 15, the last block's cutoff, s[6] the output's DC, s[7] the
 * filter envelope, ph[2] A's increment at the last block's end (POLY MOD's envelope on it) */
/* the noise: a generator a part (one for all, two parts with NOISE drew from one sequence, and on two cores at once:
 * QA S27-06). Kept as the state ^ its seed, so a part starts at its seed with no table: the first part's 22222 and
 * sequence are what they always were */
static uint32_t pro_rngs[NTRK];
/* .. and the voices of a part draw from it one after the other, so where a voice's draws start depends on the ones before
 * it. pro_prep takes them for a voice's block (n steps in one, the same sequence to the last bit): a host that renders a
 * part's voices on both cores defines PRO_SPLIT(t) as 1 while it does, and calls pro_prep itself for each voice it is
 * going to render, in the voices' order, on one core, before the first render. Else pro_render_new calls it */
#ifndef PRO_SPLIT
#define PRO_SPLIT(t) 0
#endif
static uint32_t pro_vrng[NTRK][NVOICE];                 /* a voice's block: the state its first draw starts from */
static void pro_prep(track_t *t, voice_t *v, uint32_t n)
{
    uint32_t ti = (uint32_t)(t - trk) % NTRK, rk = 22222u + ti * 0x9E3779B9u, x, a = 1664525u, c = 1013904223u;
    if (t->p[PRO_NOISE] <= 0)
        return;
#if JE_OLD_LAW
    if (!t->p[PRO_LAW])
        return;
#endif
    pro_vrng[ti][(uint32_t)(v - t->v) % NVOICE] = x = pro_rngs[ti] ^ rk;
    for (; n; n >>= 1) {                                /* x after n steps: the step doubled, taken where n has a bit */
        if (n & 1u)
            x = x * a + c;
        c *= a + 1u;
        a *= a;
    }
    pro_rngs[ti] = x ^ rk;
}
static void pro_render_new(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t wa = (uint32_t)p[PRO_WAVA] & 3u, wb = (uint32_t)p[PRO_WAVB] & 3u, rt = (uint32_t)p[PRO_ROUT] % 6u, i;
    uint32_t sync = wa >= 2u, pls = wa & 1u, low = wb == 3u, ia = m->inc, ib, pa = v->ph[0], pb = v->ph[1];
    uint32_t k = (uint32_t)clamp(p[PRO_RES], 0, 127) * 312682u / 1000u, fp = rt == PRO_R_BFL || rt == PRO_R_ALL;   /* 4 at 104.8 */
    int32_t amt = clamp(p[PRO_PMOD], 0, 127), mixb = low ? 0 : p[PRO_MIXB] * 258, sb = 0, wm = 0, fm = 0, dia = 0;
    int32_t off = wb == 0u || wb == 2u ? 32768 : 0;     /* B's saw and pulse: from 0 up */
    int32_t glide = v->s[5] & 32767, c0 = (int32_t)((uint32_t)v->s[5] >> 15) - 32513, c1, cc;
    uint32_t kk;
    int32_t st[4] = {v->s[0], v->s[1], v->s[2], v->s[3]}, prev = PRO_S4_MIX(v->s[4]), dc = v->s[6], bl;
    int32_t pw = m->shape - (64 << 8) + p[PRO_PW] * 256, pw0;
    int32_t am0 = clamp(PRO_WAS(t, PRO_PMOD), 0, 127), dmix = 0, dwm = 0, dfm = 0, dw = 0;   /* (a value turned: its ramp) */
    uint32_t k0 = (uint32_t)clamp(PRO_WAS(t, PRO_RES), 0, 127) * 312682u / 1000u;
    int32_t mix[CTL + 1], bb[CTL], amp0 = m->amp0, da = m->amp1 - amp0, ax = 0;   /* (ax: dsp.c amp_at's ramp) */
    uint32_t w = 1u << 31, seg, bz;
    pro_coef_t q;
#ifdef PRO_MORE
#define PRO_PWBV(p) ((p)[PRO_PWB] ? (p)[PRO_PWB] - 64 : 0)   /* 1 .. 127 around 64; 0, what every store had: the middle */
    uint32_t more = (uint32_t)p[PRO_WMORE], both = more & 1u, lw = low && !PRO_LOWAVE(p) ? 0u : (more >> 1) & 7u;
    /* B's wave: its own; in LO FREQ the ones lit (the triangle if none is, as LO FREQ always was), the first of them here
     * and the others added as above */
    uint32_t we = !low ? wb : !lw || lw & 2u ? 1u : lw & 1u ? 0u : 2u, xb = lw & ~(we == 0u ? 1u : we == 1u ? 2u : 4u);
    uint32_t wbw = (1u << 31) + ((uint32_t)clamp(PRO_PWBV(p) * 256, -PRO_WLIM(p), PRO_WLIM(p)) << 17), pa0, w0;
    int32_t acut = PRO_ACUT(p), nl = clamp(p[PRO_NOISE], 0, 127) * 258, mixb0, dmix0, m0 = 0, bs[CTL];
#ifdef PRO_NO_ROUT                                      /* a host with no sound of PRO_ROUT's kind left (each made the */
    uint32_t pmn = (uint32_t)p[PRO_PMDST] | 8u, pmd = (uint32_t)p[PRO_PMDST] & 7u;   /* original's as it is loaded, je_pro_sw.h pro_sw_new) */
#else
    uint32_t pmn = (uint32_t)p[PRO_PMDST], pmd = pmn & 7u;   /* (pmn: POLY MOD as the original's, with no destination too) */
#endif
    uint32_t kbd = (uint32_t)p[PRO_FRQA] & 64u, lmx = low && pmn && PRO_LOWAVE(p);   /* (B's KEYBOARD the other way; LO FREQ's B in the mixer) */
    int32_t la = more & 96u && !(more & 32u) ? PRO_LFO16 : 0, lb = more & 96u && !(more & 64u) ? PRO_LFO16 : 0;
    int32_t ab = pmn ? clamp(p[PRO_PMB], 0, 127) : amt, ab0 = pmn ? ab : am0;
    int32_t fa = clamp(p[PRO_FRQA] & 63, 0, 48) * 16;        /* A above the key, semitones (the original's FREQUENCY of A) */
    uint32_t eA = pmn ? pmd & 1u : rt == PRO_R_EA || rt == PRO_R_ALL, bA = pmn ? pmd & 1u : rt == PRO_R_BA || rt == PRO_R_ALL;
    uint32_t ePW = pmn ? pmd >> 1 & 1u : rt == PRO_R_EPW, bPW = pmn ? pmd >> 1 & 1u : rt == PRO_R_BPW, eF = pmd >> 2 & 1u;
#else
    enum { both = 0, xb = 0, wbw = 1u << 31, eF = 0, la = 0, lb = 0, fa = 0, lmx = 0, kbd = 0 };
    uint32_t we = wb;
    int32_t ab = amt, ab0 = am0;
    uint32_t eA = rt == PRO_R_EA || rt == PRO_R_ALL, bA = rt == PRO_R_BA || rt == PRO_R_ALL, ePW = rt == PRO_R_EPW, bPW = rt == PRO_R_BPW;
#endif

#ifdef PRO_MORE
    if (pmn)
        fp = eF && ab;
    off = we == 0u || we == 2u ? 32768 : 0;
    if (lmx)                                            /* LO FREQ: B is in the mixer all the same, at its level */
        mixb = p[PRO_MIXB] * 258;
    if (pmn & 16u)                                      /* A with no wave lit: not heard */
        acut = 127;
    if (more & 16u)                                     /* B's width with A's: what moves A's (the LFO), on its own */
        wbw = (1u << 31) + ((uint32_t)clamp(PRO_PWBV(p) * 256 + m->shape - (64 << 8), -PRO_WLIM(p), PRO_WLIM(p)) << 17);
#ifdef PRO_LFS                                          /* optional: 16 .. 63 with bit 3: what moves the widths, not A's */
    if ((p[PRO_LFS] & 0x58) == 0x18)
        pw = p[PRO_PW] * 256;
#endif
#endif
    if (c0 == -32513)                                   /* (a fresh note: every value where it is) */
        am0 = amt, ab0 = ab, k0 = k, pw0 = pw;
    else {
        pw0 = pw + (PRO_S4_PW(v->s[4], p[PRO_PW]) - p[PRO_PW]) * 256;
        if ((!low || lmx) && PRO_WAS(t, PRO_MIXB) != p[PRO_MIXB])
            dmix = mixb, mixb = PRO_WAS(t, PRO_MIXB) * 258, dmix = (dmix - mixb) / (int32_t)n;
    }
#ifdef PRO_MORE
    if (pmn & 32u)                                      /* B with no wave lit: not heard (it still bends) */
        mixb = 0, dmix = 0;
#endif
    if (low) {
        ib = PRO_LOMOD(p, PRO_LORATE(p, p[PRO_TUNB]), lb);                /* 0.25 .. 80 Hz */
        if (kbd) {                                      /* KEYBOARD on: that at middle C, an octave an octave from it */
            int32_t d = m->pitch16 - 60 * 16 + 192 * 8, o = d / 192 - 8;
            uint64_t x = pro_exp(ib, (d % 192) * 512 / 3);
            x = o < 0 ? x >> -o : x << o;
            ib = x > 0x7FFFFFFFu ? 0x7FFFFFFFu : (uint32_t)x;
        }
    } else {
        ib = pitch_inc((uint32_t)clamp((kbd ? 60 * 16 : m->pitch16) + p[PRO_TUNB] * 16 + lb, 0, 2047));   /* (KEYBOARD off: middle C's) */
        if (m->fine)
            ib += (uint32_t)((int32_t)(ib >> 12) * m->fine);
#ifdef PRO_MORE
        if (p[PRO_FINEB])                               /* B's FINE: up to a semitone above (1/127 of it a step) */
            ib += (uint32_t)((int32_t)(ib >> 12) * (clamp(p[PRO_FINEB], 0, 127) * 244 / 127));
#endif
    }
    if (la | fa) {                                           /* (the LFO on A's pitch alone, or on B's: the host left it out) */
        ia = pitch_inc((uint32_t)clamp(m->pitch16 + la + fa, 0, 2047));
        if (m->fine)
            ia += (uint32_t)((int32_t)(ia >> 12) * m->fine);
    }
    /* the envelope on A's pitch: 1306 x - 538 x^2 sixteenths of a semitone (768 at the top) */
    if (eA && (amt || PRO_PMODC(t, p, amt))) {
        int32_t e = mulq15(m->envq15, PRO_PMODC(t, p, amt)), f = clamp(((m->pitch16 + la + fa) << 4) + e, 0, 2047 << 4);   /* (1/256 st) */
        ia = pitch_inc((uint32_t)f >> 4);
        ia += (uint32_t)((int32_t)(ia >> 12) * (((f & 15) * 15) >> 4));
        if (m->fine)
            ia += (uint32_t)((int32_t)(ia >> 12) * m->fine);
        if (v->ph[2]) {
            dia = (int32_t)(ia - v->ph[2]) / (int32_t)n;
            i = v->ph[2];
        } else {
            i = ia;
        }
        v->ph[2] = ia;
        ia = i;
    } else {
        v->ph[2] = 0;
    }
    if (bA)
        sb = ab * 161;                                 /* 0.624 octave (Q15) */
    if (ePW)
        pw += mulq15(m->envq15, amt * 258) * PRO_EPWX(p) / 16, pw0 += mulq15(m->envq15, am0 * 258) * PRO_EPWX(p) / 16;   /* (the envelope narrows the pulse: */
    if (bPW && (pls || both))                           /* a whole turn) */
        wm = ab0 * PRO_BPW(p), dwm = (ab - ab0) * PRO_BPW(p) / (int32_t)n;   /* 0.55 of a turn */
    i = (uint32_t)v->s[7] >> 26;                        /* (QA Y64-03) the filter's share, 0 .. 60: a pad brings it in and */
    i = c0 == -32513 ? (fp ? 60u : 0u) : fp ? (i < 60u ? i + 4u : 60u) : i ? i - 4u : 0u;   /* out in 11 ms, no step */
    v->s[7] = (int32_t)((uint32_t)(v->s[7] & (PRO_FE_ATK | PRO_FE_VAL)) | i << 26);
    fm = ab * PRO_BFILT(p) * (int32_t)i / 60;           /* 12573: 3.5 octaves (q8 steps) */
    if (ab != ab0 && i)
        dfm = fm, fm = ab0 * PRO_BFILT(p) * (int32_t)i / 60, dfm = (dfm - fm) / (int32_t)n;
    bl = sync || fm || dfm ? 2 : dc != 0;               /* a synced A has DC, and so has a filter that B moves: out (~14 Hz) */
    if (!wm && !dwm) {
        pw = clamp(pw, -PRO_WLIM(p), PRO_WLIM(p)), pw0 = clamp(pw0, -PRO_WLIM(p), PRO_WLIM(p));
        w += (uint32_t)pw0 << 17;
        dw = pw == pw0 ? 0 : (pw - pw0) * (1 << 14) / (int32_t)n * 8;   /* (no division for a width at rest) */
    } else {
        dw = (pw - pw0) / (int32_t)n;
    }

    c1 = je_cut_glide(&glide, p[PRO_CUT]) + PRO_CUTX(p) + m->cutoff + PRO_FENV(m->envq15, p) +
         pro_track(p, je_key16(t, v) - 60 * 16);
    if (eF)                                             /* (the original's FILT ENV to FILTER: 3.5 octaves more at full) */
        c1 += mulq15(m->envq15, amt * 99);
    c1 = clamp(c1, -(127 << 8), 254 << 8);
    if (c0 == -32513)                                   /* (a fresh note) */
        c0 = c1;
    v->s[5] = (int32_t)((uint32_t)glide | (uint32_t)(c1 + 32513) << 15);
    cc = c1;
    c0 = c1 - c0 > 48 || c0 - c1 > 48 ? c0 : c1;
    if (k != k0)                                        /* (RES turned: with the cutoff's steps) */
        cc = c0;
    kk = k0;
    pro_coef(&q, cc, kk);

    /* a loop for each part of it, few values alive in each: B (its share of the mix in mix[], itself, from 0 up, in bb[]),
     * A, the filter. mix[] runs a sample late */
    mix[0] = prev;
#ifdef PRO_MORE
    mixb0 = mixb, dmix0 = dmix;
#endif
    bz = !(mixb | dmix);
    if (!(mixb | dmix | sb | wm | dwm | fm | dfm)) {    /* (B not heard, bends nothing) */
        for (i = 0; i < n; i++)
            mix[i + 1u] = 0;
    } else {
        uint32_t ph = pb;
#ifdef PRO_MORE
        uint32_t xq = xb;
        if (we == 1u && xb == 4u) {                     /* triangle and pulse, the heaviest sounds' B: the loops below in one */
            for (i = 0; i < n; i++, ph += ib, mixb += dmix) {
                int32_t b = osc_tri(ph), c = pro_pls(ph, ib, wbw);
                mix[i + 1u] = (mulq15(b, mixb) >> 1) + mulq15(c, mixb);
                bb[i] = clamp(b + c * 2 + 32768, -98304, 98304);
            }
            xq = 0;
        } else
#endif
        if (we == 0u) {
            if (bz)                                         /* (not heard, it only bends: its share is none) */
                for (i = 0; i < n; i++, ph += ib)
                    mix[i + 1u] = 0, bb[i] = pro_saw(ph, ib) + off;
            else
                for (i = 0; i < n; i++, ph += ib, mixb += dmix) {
                    int32_t b = pro_saw(ph, ib);
                    mix[i + 1u] = mulq15(b, mixb) >> 1;
                    bb[i] = b + off;
                }
        } else if (we == 2u) {
            for (i = 0; i < n; i++, ph += ib, mixb += dmix) {
                int32_t b = pro_pls(ph, ib, wbw);
                mix[i + 1u] = mulq15(b, mixb);
                bb[i] = b * 2 + off;
            }
        } else if (bz) {
            for (i = 0; i < n; i++, ph += ib)
                mix[i + 1u] = 0, bb[i] = osc_tri(ph);
        } else {
            for (i = 0; i < n; i++, ph += ib, mixb += dmix) {
                int32_t b = osc_tri(ph);
                mix[i + 1u] = mulq15(b, mixb) >> 1;
                bb[i] = b;
            }
        }
#ifdef PRO_MORE
        if (xq & 1u)                                    /* B's other waves, as the original adds them */
            for (i = 0, ph = pb, mixb = mixb0; i < n; i++, ph += ib, mixb += dmix0) {
                int32_t b = pro_saw(ph, ib);
                mix[i + 1u] += mulq15(b, mixb) >> 1, bb[i] += b + 32768;
            }
        if (xq & 2u)
            for (i = 0, ph = pb, mixb = mixb0; i < n; i++, ph += ib, mixb += dmix0) {
                int32_t b = osc_tri(ph);
                mix[i + 1u] += mulq15(b, mixb) >> 1, bb[i] += b;
            }
        if (xq & 4u)
            for (i = 0, ph = pb, mixb = mixb0; i < n; i++, ph += ib, mixb += dmix0) {
                int32_t b = pro_pls(ph, ib, wbw);
                mix[i + 1u] += mulq15(b, mixb), bb[i] += b * 2 + 32768;
            }
        if (xq && (sb | wm | dwm | fm | dfm))           /* (Core: two or three waves summed, up to six units, times POLY MOD's
                                                         * most went past 32 bits: three units at the most, which every sum of
                                                         * two waves but SAW + PULSE stays within) */
            for (i = 0; i < n; i++)
                bb[i] = clamp(bb[i], -98304, 98304);
#endif
    }
#ifdef PRO_MORE
    if (acut) {                                         /* A by itself in mix[], B's share kept aside */
        m0 = mix[0];
        if (!bz)
            for (i = 0; i < n; i++)
                bs[i] = mix[i + 1u], mix[i + 1u] = 0;
    }
    pa0 = pa, w0 = w;
#endif
    if (!(sync | (uint32_t)(sb | wm | dwm | dia))) {    /* A by itself */
        if (pls) {
            for (i = 0; i < n; i++, pa += ia)
                w += (uint32_t)dw, mix[i + 1u] += pro_pls(pa, ia, w);
        } else {
            for (i = 0; i < n; i++, pa += ia)
                mix[i + 1u] += pro_saw(pa, ia) >> 1;
        }
#ifdef PRO_MORE
        if (both) {                                     /* the other wave, the same phase */
            if (pls) {
                for (i = 0; i < n; i++, pa0 += ia)
                    mix[i + 1u] += pro_saw(pa0, ia) >> 1;
            } else {
                for (i = 0; i < n; i++, pa0 += ia)
                    w0 += (uint32_t)dw, mix[i + 1u] += pro_pls(pa0, ia, w0);
            }
        }
#endif
        pb += ib * n;
    } else if (!(sync | (uint32_t)(sb | dia)) && !both && pls) {   /* B on the pulse's width alone: PRO_BEND with nothing else in it */
        for (i = 0; i < n; i++, pa += ia) {
            w = (1u << 31) + ((uint32_t)clamp(pw0 + 2 * mulq15(bb[i] >> 1, wm), -PRO_WLIM(p), PRO_WLIM(p)) << 17);
            pw0 += dw, wm += dwm;
            mix[i + 1u] += pro_pls(pa, ia, w);
        }
        pb += ib * n;
    } else {
        if (!both && !xb && ib >= 0x18000u) {            /* (QA S27-18: a B this slow, LO FREQ's 2, takes blep past 32 bits
                                                         * at its wrap and B past its range: the bound stays) */
    PRO_BEND(0, PRO_LIM1)
        } else {
    PRO_BEND(both, PRO_LIM3)
        }
    }
#ifdef PRO_MORE
    if (acut) {                                         /* A's level, then B back */
        int32_t ga = (127 - acut) * 258;
        mix[0] = m0 + mulq15(mix[0] - m0, ga);
        if (bz)
            for (i = 0; i < n; i++)
                mix[i + 1u] = mulq15(mix[i + 1u], ga);
        else
            for (i = 0; i < n; i++)
                mix[i + 1u] = bs[i] + mulq15(mix[i + 1u], ga);
    }
    if (nl) {                                           /* white noise, as high as the saw at full */
        uint32_t rng;
        if (!PRO_SPLIT(t))
            JE_FAR(pro_prep)(t, v, n);
        rng = pro_vrng[(uint32_t)(t - trk) % NTRK][(uint32_t)(v - t->v) % NVOICE];
        for (i = 0; i < n; i++) {
            rng = rng * 1664525u + 1013904223u;
            mix[i + 1u] += mulq15((int32_t)(rng >> 16) - 32768, nl) >> 1;
        }
    }
#endif
    prev = mix[n];
    seg = fm | dfm ? 2u : c0 != c1 || k0 != k ? 8u : n;
    for (i = 0; i < n;) {
        uint32_t end = i + seg;
        if ((c0 != c1 || k0 != k) && !(i & 7u)) {       /* a cutoff that moves: four times a block */
            cc = c0 + ((c1 - c0) * (int32_t)(i + 8u)) / (int32_t)n;
            kk = k0 + (uint32_t)((int32_t)(k - k0) * (int32_t)(i + 8u) / (int32_t)n);
            if (seg != 2u)
                pro_coef(&q, cc, kk);
        }
        if (seg == 2u)
            pro_coef(&q, cc + 2 * mulq15(bb[i] >> 1, fm), kk), fm += dfm * 2;
        for (; i < end; i++) {
            int32_t x = pro_filter(mix[i], st, &q);
            if (bl) {
                int32_t d = dc >> 9;
                dc += bl == 2 ? x - d : -d;             /* (just off: it lets go) */
                x = clamp(x - d, -65000, 65000);
            }
            out[i] += mulq15(mulq15(x, amp0 + ((ax + ((ax >> 31) & (CTL - 1))) >> CTL_LOG2)), VOICE_FS) << 1;
            ax += da;
        }
    }
    v->ph[0] = pa;
    v->ph[1] = pb;
    for (i = 0; i < 4u; i++)
        v->s[i] = st[i];
    v->s[4] = PRO_S4(prev, p[PRO_PW]);
    v->s[6] = bl < 2 && dc > -512 && dc < 512 ? 0 : dc;
}

static JE_HOT void pro_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
#if JE_OLD_LAW
    if (!t->p[PRO_LAW]) {
        JE_FAR(pro_render_063)(t, v, out, n, m);
        return;
    }
#endif
    pro_render_new(t, v, out, n, m);
}
