/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-C80 with its two channels whole, for the Yei Edition (its DUAL) and LIVEnPERF. Inspired by a classic 1977 eight-voice
 * polysynth: every key plays two complete synthesizers, I and II, each with its own oscillator, two filters, two
 * envelopes and amplifier; je_c80.c is the one before, whose two layers shared the filters and the envelopes.
 * What is known and where from: the original's service manual (its circuit and its 22 tones' resistors). E: estimated.
 *
 * A channel's values (C8_V(k, x) gives the index in track_t.p of channel k's value x), 0 .. 127 where not said:
 *   C8_PSPD C8_PWM C8_PW   the pulse: its width's own sine (0.13 .. 40 Hz, E), how far, the width 50 .. 90 %
 *   C8_WAV    bits: 1 saw, 2 pulse (the same level each, summed)
 *   C8_NOI    noise into the filters, the saw's level at full
 *   C8_HPF C8_RH C8_LPF C8_RL   a 12 dB high-pass into a 12 dB low-pass, each its resonance, Q 0.5 .. 5
 *   C8_IL C8_AL C8_FA C8_FD C8_FR   the filters' envelope, no sustain: from - IL up to + AL in ATTACK (1 ms .. 1 s), back
 *             to the cutoffs in DECAY, to - IL at the key-up in RELEASE (10 ms .. 10 s); the high-pass 0.47 as far
 *   C8_SIN    a sine, past the filters
 *   C8_A C8_D C8_S C8_R C8_LEV   the amplifier's envelope (the same times) and level
 *   C8_IB C8_AB   the velocity and the touch to the brilliance
 *   C8_VL     VCF LEVEL: what the filters give to the amplifier
 *   C8_TI C8_TA   the velocity to the level (127: all of it; 0: every key as one of 84, E) and the touch (127: + 9 dB, E)
 * .. and of both: C8_FEET (I + 6 x II: 16' 8' 5 1/3' 4' 2 2/3' 2'), C8_DET (II against I, +- 50 cents), C8_MIX (0 I alone, 64
 * both, 127 II alone), C8_BRI C8_RES (all the filters, 64: as they are set), C8_IPB (each note bends up to its pitch), the
 * ring modulator C8_RM C8_RS C8_RD C8_RA C8_RE (as je_c80.c), and the ensemble after the voices: C8_CHO (0 off, 1 chorus,
 * 2 tremolo), C8_CSP C8_CDP (its speed and depth). C8_CHO's bits above: 4 GLISSANDO, 8 SUSTAIN II.
 * What the player's levers add: C8_ST, SUSTAIN: the least both RELEASEs of the amplifiers take; the touch to the SUB OSCILLATOR's C8_TS
 * SPEED (the host's: c8_rate), C8_TV VCO (straight: 16 a quarter tone at full touch, E) and C8_TF VCF; KEYBOARD CONTROL:
 * C8_KBL C8_KBH the brilliance and C8_KLL C8_KLH the level of the low and the high keys, 64 nothing: from the keyboard's
 * middle key on, straight, to its ends (E: that key, 32 of the cutoffs' steps and 9 dB there; the high-pass 0.32 as far:
 * 120K to 39K).
 * SUSTAIN I: every note let go dies by itself, at the pitch it had (its key's voltage is held); II: a new key ends those
 * still dying, and one let go in a portamento goes on with it. GLISSANDO: the portamento by semitones. The pitch is the
 * host's: c8_hold, c8_step.
 * The key moves all the filters an octave an octave; the host's LFO (the SUB OSCILLATOR; its
 * vibrato by c8_vib), the velocity and the touch the
 * low-pass 3.08 times as far as the high-pass (39K, 120K), BRILLIANCE 3.1 (220K, 680K). A channel's resonance and
 * RESONANCE count the same, half each (220K, 220K): with it in the middle a Q of 0.9 to 2.8.
 *
 * The host defines, before the include, C8_V and those of both, C8_MEM(t) (the part's c8_part_t, zeros when the engine
 * takes it), C8_TOUCH(t), C8_VEL(t, v) as je_c80.c's; it calls c8_note_on, c8_block (once a block, before the voices),
 * c8_done (the envelopes here end a voice), c8_render, c8_ring after them, c8_ens where the part turns stereo. */
enum { C8_PSPD, C8_PWM, C8_PW, C8_WAV, C8_NOI, C8_HPF, C8_RH, C8_LPF, C8_RL, C8_IL, C8_AL, C8_FA, C8_FD, C8_FR, C8_SIN,
       C8_A, C8_D, C8_S, C8_R, C8_LEV, C8_IB, C8_AB, C8_VL, C8_TI, C8_TA, C8_NV };

#define C8_SWG 512                     /* a value's glide, Q8 a block (~45 ms the whole range) */
#define C8_SGN 28086                   /* the sine against the saw: 3 Vpp to 3.5 */
#define C8_LN 1024u                    /* the ensemble's line: 512 stages at ~22 kHz and more, 23 ms */

typedef struct {
    int32_t l1, l2, h1, h2;            /* the filters' integrators, << 7 */
    int32_t fe, ev;                    /* the filters' envelope (steps, Q16), the amplifier's (Q24) */
    int32_t kk;                        /* a key's own blow to the brilliance, dying at once (Q8 steps) */
    int32_t cl, ch, a;                 /* the cutoffs (+ 1, 0: none yet) and the gain at the last block's end */
    uint8_t fa, ea;                    /* attacking */
} c8_ch_t;
typedef struct {
    c8_ch_t v[NVOICE][2];
    int32_t at[NVOICE], pb[NVOICE];    /* the touch (Q8), the bend still to go (Q8 of 1/16 semitone) */
    int32_t lp[2], hp[2], rl[2], rh[2], pw[2], pd[2];   /* the knobs' glides (Q8) */
    int32_t g[2], gs[2], gn[2], gs0[2];    /* the channels' gains (LEVEL and MIX), the sines' (and at the block's start), the noises' */
    uint32_t pph[2], w[2];             /* the width's sine, and the width now */
    int32_t re, rm, rm1;               /* the ring modulator's envelope (Q24), its share at the block's start and end */
    uint32_t rph, rinc, rng;
    int16_t nz[CTL];                   /* this block's noise */
    int32_t ln[C8_LN], ew, et;         /* the ensemble's line; how much of it now (Q15), of the tremolo */
    uint32_t lw, eph[2];               /* .. where it is written, its two sines */
    int32_t vl[2], vl0[2];             /* VCF LEVEL, gliding: now and at the block's start */
    int32_t ol[2];                     /* the way out's low-pass */
    struct { int32_t kl, kh, il, al, su, fr, fa, fd, ar, aa, ad; } b[2];   /* c8_block's, for every voice of the block: the resonances, */
                                       /* the envelopes' levels and steps */
    int32_t dr[NVOICE][2], dv[NVOICE][2];  /* each oscillator's own drift: where it is and where it goes, Q12 cents */
    uint8_t dn[NVOICE][2];             /* .. and for how long yet, 8 blocks each */
    uint32_t drng, dtick;
    uint8_t on, ratk, cut[NVOICE];     /* .. cut: let go, and ended by a new key (SUSTAIN II) */
} c8_part_t;
static inline c8_part_t *c8_part(const track_t *t) { return (c8_part_t *)C8_MEM(t); }
#define C8_P(t, k, x) ((int32_t)(t)->p[C8_V(k, x)])
/* what the levers and the envelope add up to, to the filters' steps: an octave each 8.9 of theirs. The boards give how
 * much each counts against the others, not the chip's octaves a volt, nor where it lies: measured on eight phrases of a
 * recorded one, with the levers as its panel shows them; its KEY is exact, a wire to the chip */
#define C8_LAWC(x) ((x) + (((x) - 25600) * 79 >> 7))
#define C8_HLOW 1100                                    /* .. the high-pass's that much lower (E) */
#define C8_DRIFT (1 << 12)                               /* cents, Q12: the farthest an oscillator wanders (E) */
static const int8_t C8_OWN[2][8] = {{-14, 24, -30, 40, 10, -38, 6, -4}, {15, -26, 39, -44, 34, 22, -40, 12}};   /* 1/16 cents */
#define C8_AIR 48                                       /* what is left of the top on the way out, of 64 (E) */
/* INITIAL BRILLIANCE is heard twice: all the note as bright as the blow, and over it, from a firm key on, a short spike
 * (a recorded one's solo: 17 dB of its 5 to 8 kHz gone in 10 ms, and none of it in the soft keys; the shares E) */
#if defined JR_HOST || defined C8_TEST
static int32_t c8_apart = 1;           /* (0: all in tune, for a test) */
#else
#define c8_apart 1
#endif
#define C8_KV 84
#define C8_KICK 25
#define C8_KT 11
#define C8_Q 1205                                       /* .. and what its resonance starts from (E) */
/* a time's value to the tables': ATTACK 1 ms .. 1 s, DECAY and RELEASE 10 ms .. 10 s */
#define C8_AT(x) (((x) * 95 + 63) / 127)
#define C8_DR(x) (32 + C8_AT(x))
/* .. longer than the tables', as that recorded one's: the filters' DECAY takes three times its own, their RELEASE twice */
/* the amplifier's: a tone's own RELEASE is a third of what the lever SUSTAIN gives at the same number (that recorded one: 20 dB down in
 * 90 ms and in 18, two tones of 61 and 36 with the lever near SHORT) */
static inline int32_t c8_rel(int32_t r, int32_t st)
{
    r = C8_DR(r) - 7, st = C8_DR(st) + 8;
    return clamp(r > st ? r : st, 0, 127);
}
/* the amplifier opens from a sixth of its envelope: what falls does not fade for ever, it comes to an end, faster and
 * faster in dB (that recorded one: 3 dB in the first 100 ms of a release, 6 in the second, 17 in the fourth) */
#define C8_TH (1 << 24) / 6
static inline int32_t c8_dk(int32_t i) { return i < 128 ? ENV_EXP[i] : (ENV_EXP[i - 16] * 81 + 128) >> 8; }

/* tan(pi fc / FS), Q20, at a cutoff of 0 .. 128 steps (30 Hz .. 16 kHz, 14.02 an octave) */
static const uint32_t C8_TAN[129] = {
    2241, 2355, 2474, 2599, 2731, 2869, 3015, 3168, 3328, 3497, 3674, 3860,
    4056, 4262, 4478, 4705, 4943, 5194, 5457, 5733, 6024, 6329, 6650, 6987,
    7341, 7713, 8104, 8515, 8947, 9400, 9877, 10377, 10903, 11456, 12037, 12647,
    13288, 13962, 14669, 15413, 16194, 17015, 17878, 18784, 19736, 20737, 21788, 22893,
    24054, 25273, 26555, 27901, 29316, 30803, 32365, 34007, 35732, 37544, 39449, 41450,
    43553, 45764, 48086, 50527, 53093, 55788, 58622, 61600, 64730, 68019, 71477, 75112,
    78933, 82950, 87173, 91614, 96283, 101192, 106355, 111786, 117498, 123507, 129829, 136481,
    143483, 150853, 158612, 166783, 175389, 184456, 194012, 204086, 214710, 225918, 237747, 250239,
    263437, 277388, 292146, 307769, 324321, 341872, 360501, 380297, 401357, 423793, 447732, 473317,
    500714, 530111, 561732, 595833, 632720, 672756, 716374, 764100, 816578, 874606, 939181, 1011576,
    1093435, 1186925, 1294961, 1421561, 1572433, 1755961, 1984995, 2280290, 2671728
};
/* mulq15's like, the high word alone: a k / 2^32 */
static inline __attribute__((always_inline)) int32_t c8_hi(int32_t a, int32_t k) { return (int32_t)(((int64_t)a * k) >> 32); }
typedef struct { int32_t d, k, g; } c8_f_t;            /* 1 / (1 + g (g + 1 / Q)), Q31; 1 / Q + g, Q28; g, Q29 */
static inline void c8_coef(c8_f_t *c, int32_t cut, int32_t k)
{
    uint32_t i = (uint32_t)cut >> 8, g, r;
    g = (C8_TAN[i] + (((C8_TAN[i + 1u] - C8_TAN[i]) >> 4) * ((uint32_t)cut & 255u) >> 4)) >> 4;   /* Q16 */
    r = g + 2u * (uint32_t)k;
    c->d = (int32_t)(0xFFFFFFFFu / (65536u + (((g >> 2) * (r >> 2)) >> 12)) << 15);
    c->k = (int32_t)(r << 12);
    c->g = (int32_t)(g << 13);
}
/* a resonance 0 .. 127 << 8 as the damping 1 / Q, Q15 halved: Q 0.5 .. 5, exponential (10 V: 0.5, 0 V: 5) */
static int32_t c8_k(int32_t r)
{
    static const uint16_t K[9] = {65535, 49144, 36854, 27636, 20724, 15541, 11654, 8739, 6554};
    int32_t i = r / 4064, f = r - i * 4064;
    return i >= 8 ? K[8] : K[i] + (K[i + 1] - K[i]) * f / 4064;
}

/* the SUB OSCILLATOR to the VCO, its depth 0 .. 127, in 1/16 semitones, Q8: by its square, fine at the start (a played one
 * measured between 4 and 10 cents either way) to two octaves (E) */
static inline int32_t c8_vib(int32_t lfo, int32_t d) { return (lfo * (d * d * 3)) >> 14; }

/* the host's: a note let go stays where its portamento was (SUSTAIN I); the pitch of a glide, by semitones; the SUB
 * OSCILLATOR's rate with the touch on it */
static inline int c8_hold(const track_t *t, const voice_t *v) { return !v->gate && !(t->p[C8_CHO] & 8); }
static inline int32_t c8_step(const track_t *t, int32_t p16) { return t->p[C8_CHO] & 4 ? (p16 + 8) & ~15 : p16; }
static inline int32_t c8_rate(const track_t *t, int32_t r) { return clamp(r + ((C8_TOUCH(t) * t->p[C8_TS]) >> 7), 0, 127); }
/* KEYBOARD CONTROL: its two levers at a key (1/16 semitones), +- 64 << 8 at the ends of 61 keys */
static int32_t c8_kc(int32_t key, int32_t lo, int32_t hi)
{
    int32_t x = key - 66 * 16;
    return x < 0 ? (lo - 64) * (x < -480 ? 480 : -x) * 8 / 15 : (hi - 64) * (x > 480 ? 480 : x) * 8 / 15;
}
/* .. as a gain, Q12: 9 dB either way */
static int32_t c8_kg(int32_t q)
{
    int32_t x = (q * 3) >> 7, i = x >> 8, f = x & 255;                                    /* octaves, Q8: 384 at the most */
    int32_t g = 4096 + ((f * (43024 + f * 88)) >> 12);
    return i >= 0 ? g << i : g >> -i;
}

static void c8_note_on(track_t *t, voice_t *v)
{
    c8_part_t *ps = c8_part(t);
    uint32_t i, k, any = 0, vi = (uint32_t)(v - t->v) % NVOICE;
    for (i = 0; i < NVOICE; i++)
        any |= &t->v[i] != v && t->v[i].active ? 1u | (uint32_t)t->v[i].gate << 1 : 0u;
    ps->cut[vi] = 0;
    if (t->p[C8_CHO] & 8)
        for (i = 0; i < NVOICE; i++)
            ps->cut[i] |= &t->v[i] != v && !t->v[i].gate;
    if (!(any & 2u))
        ps->ratk = 1;                                  /* (a phrase's first key: the ring modulator's envelope) */
    ps->pb[vi] = -(int32_t)t->p[C8_IPB] * 256 * 48 / 127;          /* (up to 3 semitones under, E) */
    if (!any && !v->env_out)
        ps->on = 0, ps->ol[0] = ps->ol[1] = 0;         /* (from silence: the glides start at the knobs, and the way out empty: */
    /* what a sound faded under its keys had left there clicked) */
    if (!v->env_out) {
        for (k = 0; k < 2u; k++) {                     /* (they run on by themselves: a key finds them anywhere, but II a fifth of a turn */
            /* behind I, 1/64 either way: in step, a low key's first pulses added up to a thump 10 dB over the rest;
            /* .. nor with an edge at once) */
            ps->drng = ps->drng * 1664525u + 1013904223u;
            v->ph[k] = !c8_apart ? k << 30 : k ? v->ph[0] - 0x33333333u + (ps->drng >> 5) - (1u << 26) : 0x40000000u + (ps->drng >> 4) * 9u;
        }
        ps->at[vi] = C8_TOUCH(t) << 8;
        memset(ps->v[vi], 0, sizeof ps->v[vi]);
        for (k = 0; k < 2u; k++)
            ps->v[vi][k].fe = -C8_P(t, k, C8_IL) * 10240;
    }
    for (k = 0; k < 2u; k++)
        ps->v[vi][k].fa = ps->v[vi][k].ea = 1,         /* (sounding: the attacks from where they are) */
        ps->v[vi][k].kk = clamp((int32_t)C8_VEL(t, v) - C8_KV, 0, 14) * C8_P(t, k, C8_IB) * C8_KICK >> 4;
}
static int c8_done(track_t *t, voice_t *v)
{
    const c8_ch_t *c = c8_part(t)->v[(uint32_t)(v - t->v) % NVOICE];
    return !v->gate && !c[0].ea && !c[1].ea && c[0].ev <= C8_TH && c[1].ev <= C8_TH;
}
/* (in the loops only what a sample away from an edge needs: the edge's own part is a call) */
static __attribute__((noinline)) int32_t c8_edge(uint32_t ph, uint32_t inc) { return blep(ph, inc); }
#define C8_NEAR(ph, i2) __builtin_expect((ph) + inc < (i2), 0)     /* a sample from the wrap; i2: twice inc */
static inline __attribute__((always_inline)) int32_t c8_sine(uint32_t ph)      /* sine_i, in the loop */
{
    const int16_t *q = &SINE[ph >> 22];
    int32_t a = q[0], b = q[1];                        /* (SINE has 1025: its last is its first) */
    return a + (((b - a) * (int32_t)((ph >> 7) & 0x7FFFu)) >> 15);
}
static inline void c8_to(int32_t *x, int32_t to, int32_t st) { *x += clamp(to - *x, -st, st); }

/* once a block, before the part's voices */
static void c8_block(track_t *t)
{
    c8_part_t *ps = c8_part(t);
    const int16_t *p = t->p;
    int32_t x, mix = p[C8_MIX], res = p[C8_RES];
    uint32_t i, k, nz = 0;
    for (k = 0; k < 2u; k++) {
        int32_t lp = C8_P(t, k, C8_LPF) << 8, hp = C8_P(t, k, C8_HPF) << 8, rl = clamp(((C8_P(t, k, C8_RL) + res) << 7) + 2 * C8_Q, 0, 127 << 8),
                rh = clamp(((C8_P(t, k, C8_RH) + res) << 7) + 2 * C8_Q, 0, clamp(C8_LAWC(hp - C8_HLOW), 0, 3968) << 3),      /* (at the bottom, 30 Hz, no peak) */
                m = clamp((k ? mix : 127 - mix) * 520, 0, 32767), g = mulq15(C8_P(t, k, C8_LEV) * 258, m),
                gs = mulq15(C8_P(t, k, C8_SIN) * 258, C8_SGN), gn = C8_P(t, k, C8_NOI) * 258,
                pw = C8_P(t, k, C8_PW) << 8, pd = C8_P(t, k, C8_PWM) << 8, st = ps->on ? C8_SWG : 1 << 20;
        if (ps->on) {
            je_cut_glide(&ps->lp[k], lp >> 8), je_cut_glide(&ps->hp[k], hp >> 8);
        } else {
            ps->lp[k] = lp, ps->hp[k] = hp;
        }
        c8_to(&ps->rl[k], rl, st), c8_to(&ps->rh[k], rh, st), c8_to(&ps->pw[k], pw, st), c8_to(&ps->pd[k], pd, st);
        ps->gs0[k] = ps->on ? ps->gs[k] : gs;
        x = C8_P(t, k, C8_VL) * 32768 / 127;
        ps->vl0[k] = ps->on ? ps->vl[k] : x;
        if (!ps->on)
            ps->vl[k] = x;
        c8_to(&ps->vl[k], x, 1024);
        c8_to(&ps->g[k], g, st * 2), c8_to(&ps->gs[k], gs, st * 2), c8_to(&ps->gn[k], gn, st * 2);
        nz |= (uint32_t)ps->gn[k];
        ps->b[k].kl = c8_k(ps->rl[k]), ps->b[k].kh = c8_k(ps->rh[k]);
        ps->b[k].il = -C8_P(t, k, C8_IL) * 10240, ps->b[k].al = C8_P(t, k, C8_AL) * 32768, ps->b[k].su = C8_P(t, k, C8_S) * 132104;
        ps->b[k].fr = c8_dk((C8_P(t, k, C8_FR) > p[C8_ST] ? C8_DR(C8_P(t, k, C8_FR)) : C8_DR(p[C8_ST])) + 8);
        ps->b[k].ar = ENV_EXP[c8_rel(C8_P(t, k, C8_R), p[C8_ST])];
        ps->b[k].fa = ENV_EXP[clamp(C8_AT(C8_P(t, k, C8_FA)) - 1, 0, 127)], ps->b[k].fd = c8_dk(C8_DR(C8_P(t, k, C8_FD)) + 16);
        ps->b[k].aa = ENV_EXP[C8_AT(C8_P(t, k, C8_A))], ps->b[k].ad = ENV_EXP[C8_DR(C8_P(t, k, C8_D))];
        /* the width: 50 .. 90 %, turned by its sine */
        ps->pph[k] += pitch_inc((uint32_t)C8_P(t, k, C8_PSPD) * 13u) >> 1;                     /* (0.13 .. 40 Hz) */
        x = clamp(ps->pw[k] + mulq15(sine_i(ps->pph[k]), ps->pd[k]), -127 << 8, 127 << 8);
        ps->w[k] = 0x80000000u + (uint32_t)(x * 52840);
    }
    /* no two of the sixteen oscillators are in tune: each has its own place and wanders a little around it, to another
     * every 0.2 to 0.6 s, so what sounds together beats, each key its own way (a recorded one's II against I, key by key:
     * + 1.8, - 3.1, + 4.3, - 8.9 cents, the same key twice among them; which voice has which, E) */
    if (!(++ps->dtick & 7u))
        for (i = 0; i < NVOICE; i++)
            for (k = 0; k < 2u; k++) {
                if (!ps->dn[i][k]) {
                    ps->drng = ps->drng * 1664525u + 1013904223u;
                    ps->dn[i][k] = (uint8_t)(34u + (ps->drng >> 26));
                    ps->dv[i][k] = C8_OWN[k][i] * 256 + (((int32_t)(ps->drng << 6 >> 16) - 32768) * C8_DRIFT >> 15);
                }
                ps->dn[i][k]--;
                ps->dr[i][k] += (ps->dv[i][k] - ps->dr[i][k]) / 24;
            }
    if (nz)
        for (i = 0; i < CTL; i++) {
            ps->rng = ps->rng * 1664525u + 1013904223u;
            ps->nz[i] = (int16_t)(ps->rng >> 16);
        }
    /* the ring modulator: 0.5 .. 200 Hz, 13.07 sixteenths of a semitone a step; its envelope lifts the speed by DEPTH */
    ps->rm = ps->on ? ps->rm1 : p[C8_RM] * 258;
    ps->on = 1;
    ps->rm1 = ps->rm + clamp(p[C8_RM] * 258 - ps->rm, -1024, 1024);
    if (ps->ratk) {
        ps->re += (int32_t)ENV_LIN[C8_AT(p[C8_RA])];
        if (ps->re >= 1 << 24)
            ps->re = 1 << 24, ps->ratk = 0;
    } else {
        ps->re -= mulq16(ps->re, ENV_EXP[C8_DR(clamp(p[C8_RE], 0, 127))]);
    }
    if (ps->rm | ps->rm1) {
        x = clamp((p[C8_RS] << 8) + (((ps->re >> 10) * p[C8_RD]) >> 6), 0, 127 << 8);
        ps->rinc = pitch_inc((uint32_t)((x * 13) >> 8) + ((uint32_t)x >> 12)) >> 4;
    }
}

/* 1 - e^(- 2 pi 5700 / FS), rounded: it comes to nothing */
static inline int32_t c8_lo(int32_t d) { return (int32_t)(((int64_t)d * 1140 + 1024) >> 11); }
/* the ring modulator on the part's voices summed, after them, and what is lost above 5.7 kHz on the way out, 6 dB an
 * octave (measured on that recorded one, E): out, and side (a host's second sum, or 0) */
static void c8_ring(track_t *t, int32_t *out, int32_t *side, uint32_t n)
{
    c8_part_t *ps = c8_part(t);
    int32_t o0 = ps->ol[0], o1 = ps->ol[1];
    uint32_t i;
    for (i = 0; i < n; i++)
        o0 += c8_lo(out[i] - o0), out[i] = o0 + ((out[i] - o0) >> 6) * C8_AIR;
    if (side)
        for (i = 0; i < n; i++)
            o1 += c8_lo(side[i] - o1), side[i] = o1 + ((side[i] - o1) >> 6) * C8_AIR;
    else
        o1 = 0;
    ps->ol[0] = o0, ps->ol[1] = o1;
    if (!(ps->rm | ps->rm1))
        return;
    for (i = 0; i < n; i++) {
        int32_t w = ps->rm + (((ps->rm1 - ps->rm) * (int32_t)i) >> CTL_LOG2);
        int32_t c = mulq15(sine_i(ps->rph) - 32767, w);        /* x + w (x sin - x), to the last bit */
        ps->rph += ps->rinc;
        out[i] += (int32_t)(((int64_t)out[i] * c) >> 15);
        if (side)
            side[i] += (int32_t)(((int64_t)side[i] * c) >> 15);
    }
}

/* n samples of a channel: its oscillator into s, then the filters, the sine and the amplifier onto out. Loops of their
 * own: few values alive in each */
static void c8_wave(int32_t *s, uint32_t n, uint32_t b, uint32_t ph, uint32_t inc, uint32_t pw)
{
    const int32_t *e = s + n;
    uint32_t i2 = inc + inc, p2 = ph + pw;
    if (b == 1u) {
        for (; s < e; ph += inc) {
            int32_t x = (int32_t)(ph >> 16) - 32768;
            if (C8_NEAR(ph, i2))
                x -= c8_edge(ph, inc);
            *s++ = x;
        }
    } else if (b == 2u) {
        for (; s < e; ph += inc, p2 += inc) {
            int32_t x = (int32_t)(ph >> 16) - (int32_t)(p2 >> 16);
            if (C8_NEAR(ph, i2))
                x -= c8_edge(ph, inc);
            if (C8_NEAR(p2, i2))
                x += c8_edge(p2, inc);
            *s++ = x >> 1;
        }
    } else if (b) {
        for (; s < e; ph += inc, p2 += inc) {
            int32_t x = (int32_t)(ph >> 16) - 32768, y = (int32_t)(p2 >> 16) - 32768;
            if (C8_NEAR(ph, i2))
                x -= c8_edge(ph, inc);
            if (C8_NEAR(p2, i2))
                y -= c8_edge(p2, inc);
            *s++ = x + ((x - y) >> 1);
        }
    } else {
        while (s < e)
            *s++ = 0;
    }
}
static void c8_filt(c8_ch_t *c, int32_t *x, uint32_t n, const c8_f_t *hp, const c8_f_t *lp)
{
    int32_t l1 = c->l1, l2 = c->l2, h1 = c->h1, h2 = c->h2, d = hp->d, k = hp->k, g = hp->g, u, v, w, *e = x + n;
    int32_t ld = lp->d, lk = lp->k, lg = lp->g;
    for (; x < e; x++) {
        u = c8_hi((*x << 6) - h2 - c8_hi(h1, k) * 16, d);          /* half the high-pass's output */
        v = c8_hi(u, g) * 16;                          /* .. to its band */
        h1 += v;
        h2 += c8_hi(h1, g) * 16;                       /* .. to its low */
        h1 += v;
        u = c8_hi(2 * u - l2 - c8_hi(l1, lk) * 16, ld);
        v = c8_hi(u, lg) * 16;
        l1 += v;
        w = c8_hi(l1, lg) * 8;
        l1 += v;
        *x = l2 + w;
        l2 += 2 * w;
    }
    c->l1 = l1, c->l2 = l2, c->h1 = h1, c->h2 = h2;
}

static void c8_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    static const uint16_t FT[6] = {0, 192, 192 + 112, 384, 384 + 112, 576};      /* 1/16 semitones over 16' */
    c8_part_t *ps = c8_part(t);
    const int16_t *p = t->p;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, k, i, sb, nsb;
    int32_t at = ps->at[vi], key = c8_step(t, je_key16(t, v)) - 60 * 16, kv = (key * 299) >> 4, pit, fin, mv, bri = p[C8_BRI] - 64, vel;
    int32_t x[CTL], kb = c8_kc(key + 60 * 16, p[C8_KBL], p[C8_KBH]) >> 1, kg = c8_kg(c8_kc(key + 60 * 16, p[C8_KLL], p[C8_KLH]));
    at = ps->at[vi] = v->gate ? at + ((C8_TOUCH(t) << 8) - at) / 138 : at - at / 32;   /* (100 ms; / : it lands within half */
    /* a step; the finger gone, 23: the brilliance falls first, E) */
    ps->pb[vi] += (47 - ps->pb[vi]) / 48;                              /* (~35 ms, E) */
    pit = m->pitch16 + (ps->pb[vi] >> 8) - 192;
    fin = m->fine + (at ? mulq15((t->lfo_val * (at >> 4)) >> 11, (p[C8_TV] * 15) >> 1) : 0) + (((ps->pb[vi] & 255) * 948) >> 14);
    vel = mulq15(v->vel * 258, VOICE_FS);
    for (k = 0; k < 2u; k++) {
        c8_ch_t *c = &ps->v[vi][k];
        uint32_t b = (uint32_t)C8_P(t, k, C8_WAV), inc = cents_inc(clamp(pit + FT[(k ? p[C8_FEET] / 6 : p[C8_FEET]) % 6], 0, 2047),
                                                                     k ? p[C8_DET] : 0, fin + ((ps->dr[vi][k] * 607) >> 20) * c8_apart), ph = v->ph[k];
        int32_t il = ps->b[k].il, al = ps->b[k].al, fe = c->fe, ev = c->ev, a0 = c->a, a1, cl, ch, cl0, ch0;
        int32_t kl, kh, da, vk = vel, *s, *o;
        const int32_t *e;
        /* the envelopes, a block on */
        if (!v->gate) {
            fe += mulq16(il - fe, ps->b[k].fr);
            ev -= mulq16(ev, ps->cut[vi] ? (int32_t)ENV_EXP[40] : ps->b[k].ar) + 64;
            c->fa = c->ea = 0;
        } else {
            if (c->fa) {                               /* (a charge, cut at ATTACK LEVEL; ATTACK's time counts as DECAY's: a recorded one is brightest at once) */
                int32_t top = al + ((al - il) >> 4) + 65536;
                fe += mulq16(top - fe, ps->b[k].fa);
                if (fe >= al)
                    fe = al, c->fa = 0;
            } else {
                fe -= mulq16(fe, ps->b[k].fd);
            }
            if (c->ea) {
                ev += mulq16((1 << 24) + (1 << 20) + 65536 - ev, ps->b[k].aa);
                c->ea = ev < 1 << 24;
                ev = ev > 1 << 24 ? 1 << 24 : ev;
            } else {
                ev += mulq16(ps->b[k].su - ev, ps->b[k].ad);
            }
        }
        ev = ev < 0 ? 0 : ev;
        c->fe = fe, c->ev = ev;
        c->kk -= c->kk / C8_KT;
        if (C8_P(t, k, C8_TI) < 127)                   /* (towards a key of 84) */
            vk = vel * 84 / clamp(C8_VEL(t, v), 1, 127), vk += (vel - vk) * C8_P(t, k, C8_TI) / 127;
        a1 = ev > C8_TH ? (ev - C8_TH) / 5 * 6 : 0;    /* the gain, Q26: room for eight times its end */
        a1 = c8_hi(c8_hi(a1 << 6, ps->g[k] << 16) << 1, vk << 16);
        a1 = c8_hi(a1, ((4096 + (at >> 8) * C8_P(t, k, C8_TA) * 7448 / 16129) * kg >> 12) << 15);
        c->a = a1 = c8_hi(a1 << 3, m->amp1 << 16);
        v->ph[k] = ph + inc * n;
        /* what moves both filters: the key as far as the note; 3.08 to 1 the LFO and the host's, the velocity (from 84, the
         * middle of what the keys give), the touch; BRILLIANCE 22.5 steps and 7.3 either way */
        mv = m->cutoff + (p[C8_TF] ? (t->lfo_val * (((at >> 4) * p[C8_TF]) >> 11)) >> 7 : 0) + ((((int32_t)C8_VEL(t, v) - 84) * C8_P(t, k, C8_IB) * 165) >> 6) + (((at >> 3) * C8_P(t, k, C8_AB)) >> 6);
        fe = c8_hi(fe, 0x009BF000);                    /* (5 V by 47K beside the levers' 10.6 by 39K, 50 steps; 38 as measured) */
        cl = clamp(C8_LAWC(ps->lp[k] + fe + bri * 90 + kb) + mv + kv + c->kk, 0, 127 << 8);
        ch = clamp(C8_LAWC(ps->hp[k] - C8_HLOW + ((fe * 110) >> 8) + bri * 29 + ((kb * 83) >> 8)) + ((mv * 83) >> 8) + kv, 0, 127 << 8);
        cl0 = c->cl ? c->cl - 1 : cl, ch0 = c->cl ? c->ch - 1 : ch;
        c->cl = cl + 1, c->ch = ch + 1;
        if (!(a0 | a1)) {                              /* silent: its filters rest */
            c->l1 = c->l2 = c->h1 = c->h2 = 0;
            continue;
        }
        c8_wave(x, n, b & 3u, ph, inc, ps->w[k]);
        if (ps->gn[k])
            for (i = 0; i < n; i++)
                x[i] += mulq15(ps->nz[i], ps->gn[k]);
        if (!(a0 | c->l1 | c->l2 | c->h1 | c->h2))     /* (the oscillator never stopped: no step into the filters, a thump) */
            c->h2 = x[0] << 6;
        kl = ps->b[k].kl, kh = ps->b[k].kh;
        nsb = cl - cl0 > 48 || cl0 - cl > 48 || ch - ch0 > 48 || ch0 - ch > 48 ? 4u : 1u;   /* (no steps: every 8 samples) */
        for (sb = 0; sb < nsb; sb++) {
            c8_f_t lp, hp;
            c8_coef(&hp, ch0 + (ch - ch0) * (int32_t)(sb + 1u) / (int32_t)nsb, kh);
            c8_coef(&lp, cl0 + (cl - cl0) * (int32_t)(sb + 1u) / (int32_t)nsb, kl);
            c8_filt(c, x + n * sb / nsb, n / nsb, &hp, &lp);
        }
        if (ps->vl[k] < 32768 || ps->vl0[k] < 32768) {
            int32_t vg = ps->vl0[k] << CTL_LOG2, dg = ps->vl[k] - ps->vl0[k];
            for (i = 0; i < n; i++, vg += dg)
                x[i] = c8_hi(x[i], vg >> CTL_LOG2 << 15) * 4;
        }
        da = (a1 - a0) >> (CTL_LOG2 - 1);
        a0 *= 2;
        if (ps->gs[k] | ps->gs0[k]) {                  /* the sine, past the filters */
            int32_t gs = ps->gs0[k] << 5, dg = ps->gs[k] - ps->gs0[k];
            for (s = x, e = x + n, o = out; s < e; s++, ph += inc, gs += dg, a0 += da)
                *o++ += c8_hi(*s + mulq15(c8_sine(ph), gs >> 5) * 64, a0) >> 1;
        } else {
            for (s = x, e = x + n, o = out; s < e; s++, a0 += da)
                *o++ += c8_hi(*s, a0) >> 1;
        }
    }
}

/* the ensemble, where the part turns stereo: b to l and r. The original: two sines, a slow one and one 4.5 times as fast,
 * each upright and turned over, move the clocks of a line of two halves; as CHORUS the halves go beside the straight
 * sound, as TREMOLO four amplifiers move the sides against each other as well. The line's times, the depths and the
 * speeds are E: its clock is not on the drawings. A recorded one's flute told the two sines' shares (its copies 8 cents
 * either way at 1.56 Hz, its level at twice 0.35) and is DEPTH and SPEED near the middle */
static int c8_ens_on(const track_t *t) { return (t->p[C8_CHO] & 3) || c8_part(t)->ew; }
static void c8_ens(track_t *t, const int32_t *b, int32_t *l, int32_t *r, uint32_t n)
{
    c8_part_t *ps = c8_part(t);
    int32_t sp = t->p[C8_CSP], dp = t->p[C8_CDP], w0 = ps->ew, t0 = ps->et, dw, dt, a[2], d0[2], dd[2], m0, m1, k;
    uint32_t i, inc = pitch_inc((uint32_t)sp * 7u) >> 6, w = ps->lw;            /* 0.13 .. 5 Hz a sample */
    c8_to(&ps->ew, t->p[C8_CHO] & 3 ? 32767 : 0, 1024);
    c8_to(&ps->et, (t->p[C8_CHO] & 3) == 2 ? 32767 : 0, 1024);
    dw = (ps->ew - w0) >> CTL_LOG2, dt = (ps->et - t0) >> CTL_LOG2;
    for (k = 0; k < 2; k++) {                          /* (the block's start and end) */
        a[k] = (sine_i(ps->eph[0]) + sine_i(ps->eph[1])) >> 1;
        if (!k)
            ps->eph[0] += inc * n, ps->eph[1] += (inc * n >> 1) * 9u;
    }
    for (k = 0; k < 2; k++) {                          /* 3.9 ms (the comb: a breath sings at 256 Hz, JJ and measured) and up to 1.9 either way, Q12 samples */
        int32_t e0 = (k ? -a[0] : a[0]) * dp >> 5, e1 = (k ? -a[1] : a[1]) * dp >> 5;    /* (Q12: in whole Q8 steps */
        d0[k] = (43968 << 4) + e0 * 165 / 64, dd[k] = (e1 - e0) * 165 / 64 >> CTL_LOG2;         /* a pure tone hissed, JJ) */
    }
    m0 = mulq15(a[0], dp * 160), m1 = (mulq15(a[1], dp * 160) - m0) >> CTL_LOG2;
    for (i = 0; i < n; i++, w++) {
        int32_t x = b[i] >> 1, y[2], g, w8 = w0 >> 3;
        ps->ln[w % C8_LN] = x;
        for (k = 0; k < 2; k++) {
            uint32_t at = w - ((uint32_t)d0[k] >> 12);
            int32_t p = ps->ln[at % C8_LN], q = ps->ln[(at - 1u) % C8_LN];
            y[k] = p + (((q - p) >> 2) * ((d0[k] & 4095) >> 2) >> 8);
            d0[k] += dd[k];
        }
        g = (y[1] - y[0]) >> 6;                        /* as CHORUS one line for both sides, the other a quarter in it on the */
        g = g * (int32_t)((8192 + (t0 * 3 >> 2)) >> 9);        /* right (JJ: nearly one, in the middle; and one line cancels */
        y[1] = y[0] + g;                               /* deeper than the sum of two); as TREMOLO a line a side */
        g = mulq15(m0, t0);
        g >>= 3, x = b[i] - (((x >> 3) * w8) >> 9);
        y[0] = x + (((y[0] * 3 >> 4) * w8) >> 9), y[1] = x + (((y[1] * 3 >> 4) * w8) >> 9);
        l[i] = y[0] + (((y[0] >> 6) * g) >> 6);
        r[i] = y[1] - (((y[1] >> 6) * g) >> 6);
        m0 += m1, w0 += dw, t0 += dt;
    }
    ps->lw = w;
}
