/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF J Edition: the envelope and the LFO, the 0.6.4 law, the switches with no click)
 * Derived from Ultramaster KR-106 (GPL-3.0), Copyright (C) Karl LaRocca, David Mansfield */
/* J-106 (README.md here: the contract): Jr-106's eng_juno.c (github.com/fabiolopesmusic/Jr-106) as the J Edition tuned it
 * (its eng_juno.c, juno_env.h, juno_chorus.c). Fixed point, no float. A Juno-106 voice, the constants measured on hardware:
 *   DCO      saw and pulse (PWM) from one oscillator, band-limited (polyBLEP); a square sub-oscillator an octave
 *            below; white noise. The mix as the 106's (KR-106): PULSE +3.4 dB over SAW, SUB and NOISE by their
 *            measured slider curves (JUNO_SUBG, JUNO_NZG)
 *   VCF      the KR-106's model of the 106's filter (KR106VCF_OPTIMIZED.h): a 4-pole TPT cascade (the IR3109) with its
 *            feedback solved with no delay; the input and the cascade's output share the BA662's differential pair
 *            (its tanh, weakly driven through the 100K:1.5K divider: it bounds the self-oscillation and leaves the
 *            passband clean), so the resonance lifts the input as on the hardware; the 106's resonance curve
 *            (ResK_J106; the Juno-60's ResK_J6 for the C/D patches), the KR-106's peak-pull compensation of the
 *            cutoff, k faded near Nyquist. The four stages linear (the hardware's per-stage OTA tanh is barely
 *            driven at a patch's levels, and it would cost four divisions a sample a voice here)
 *   HPF      the 106's 4 positions: 0 bass boost (+10.5 dB, pole 59 Hz, zero 170 Hz; +1.4 dB above), 1 flat, 2 236 Hz, 3 754 Hz
 *            (first order)
 *   CUT      the 106's VCF FREQ slider (0..127) through its measured DAC curve (JUNO_CUT)
 *   KYBD     key tracking of the cutoff (the 106 firmware's arithmetic, by the key: RANGE does not move it)
 *   ENV, LFO and KYBD are added to CUT in slider steps before the DAC curve, as the 106 does (juno_cut_mod:
 *            the host puts it in m->cutoff)
 *   VCA      the ADSR through the 106's VCA curve (the Juno-60's for the C/D patches), or GATE
 *   ENV, LFO the 106's own firmware's (below): once a loop of its voice CPU, 4.23 ms; glide the host's (vmod_t)
 *   CHORUS   I / II / I+II, stereo, on the sum of the voices: je_106_chorus.h
 * Voice state: s[0] s[1] s[4] s[5] the 4 integrators, s[6] the HPF (s[3] its remainder, bit 15 a new note for juno_env,
 * and in its top half its gain + 2048, 0: none yet), s[2] the noise, s[7] what the envelope's RC holds (the Juno-60's: the
 * level its release started from), ph[1] the sub, ph[2] the FREQ slider's glide.
 * The host defines, before the include, where each value is:
 *   JUNO_WAVE 0 SAW 1 PLS 2 both 3 none; JUNO_PWM SUB NOISE CUTF (the VCF's FREQ) RES KYBD 0..127; JUNO_HPF 0..3;
 *   JUNO_VCA 0 ENV 1 GATE; ENV's and the LFO's depths and P_ATK .. P_REL, P_LRATE, P_LFADE (the sliders, 0..127) are the
 *   common ones; JUNO_MEM(t) the part's juno_part_t; JUNO_MODEL(p) (JE_OLD_LAW only): bit 0 the Juno-60, bit 1 the
 *   service manual's law; JUNO_PWM_SUM 1: PWM still counts with the LFO on it
 * and calls: note_on, render, amp; a block: juno_loop_adv, juno_lfo_inc / _smooth / _fade, juno_env a voice, juno_chorus */
#include "je_106_tables.h"
#include "je_106_chorus.h"
#ifndef JUNO_PWM_SUM
#define JUNO_PWM_SUM 0
#endif
#if JE_OLD_LAW
#define JUNO_KT(t) (JUNO_MODEL((t)->p) & 1 ? JUNO_K60 : JUNO_K106)
#define JUNO_PULLT(p) (JUNO_MODEL(p) & 2 ? (JUNO_MODEL(p) & 1 ? JUNO_PULL60 : JUNO_PULL106) : JUNO_MODEL(p) & 1 ? JUNO_PULL60_V : JUNO_PULL106_V)
#define JUNO_CUT_AT(p, i) (JUNO_MODEL(p) & 2 ? (int32_t)JUNO_CUT[i] + JUNO_CUT0 : JUNO_CUT_V[i])
#else
#undef JUNO_MODEL
#define JUNO_MODEL(p) 2
#define JUNO_KT(t) JUNO_K106
#define JUNO_PULLT(p) JUNO_PULL106
#define JUNO_CUT_AT(p, i) ((int32_t)JUNO_CUT[i] + JUNO_CUT0)
#endif
#ifdef JUNO_TEST_K
static int32_t juno_test_k = -1;                     /* tests: a fixed k (Q12) */
#endif

/* ---- the envelope and the LFO, as the 106's voice CPU makes them (the KR-106's KR106ADSR.h, KR106LFO.h: the firmware's
 * arithmetic, its loop measured on hardware): both move once a loop, every 4.23 ms, in integers, and the analog side
 * smooths the steps (an RC of 0.69 ms). ATK, DEC, REL, LFO RATE and DELAY are the sliders' own positions, so their travel is
 * the original's: attack 1 ms .. 3.3 s, a straight line; decay and release a multiply a loop, cut to whole numbers (a long
 * tail ends sooner than an exponential's); LFO 0.04 .. 30 Hz; DELAY a silence, then a ramp */
typedef struct {
    uint32_t acc;                     /* the loop's phase */
    uint32_t hold, ramp;              /* the LFO's DELAY: the silence's count, then the ramp's */
    int32_t lfo, pwm;                 /* the LFO after its RC (track_t.lfo_val's), and after PWM's slower one; Q15 << 8 */
    uint16_t k0, k1;                  /* the RC's share in this block, before and after the loop's step */
    uint8_t tick;                     /* the loop's step falls in this block */
} juno_loop_t;
typedef struct {                      /* a part's: the host's memory, cleared at power-on (JUNO_MEM) */
    juno_loop_t loop;
    int32_t nf[NVOICE];               /* the noise source's low-pass, a voice */
    juno_chorus_t ch;
} juno_part_t;
#define JLOOP(t) (&((juno_part_t *)JUNO_MEM(t))->loop)

/* the block's clock (once a block, before the voices) */
static __attribute__((noinline)) void juno_loop_adv(track_t *t)
{
    juno_loop_t *j = JLOOP(t);
    uint32_t old = j->acc;
    j->acc += JENV_STEP;
    j->tick = j->acc < old;
    if (j->tick) {
        uint32_t q = j->acc / (JENV_STEP / 16u);        /* sixteenths of the block after the step */
        q = q > 16u ? 16u : q;
        j->k0 = JENV_K[16u - q];
        j->k1 = JENV_K[q];
    } else
        j->k0 = JENV_K[16];
}

/* the CPU's 16 x 16 multiply of three 8-bit products (the low bytes' left out) */
static uint32_t juno_mul(uint32_t v, uint32_t c)
{
    return (v >> 8) * (c >> 8) + (((v >> 8) * (c & 255u)) >> 8) + (((v & 255u) * (c >> 8)) >> 8);
}

static void juno_env_step(const track_t *t, voice_t *v)
{
    uint32_t e = (uint32_t)v->env >> 10, sus = (uint32_t)clamp(t->p[P_SUS], 0, 127) << 7;
    switch (v->stage) {
    case 1:
        e += jenv_atk(t->p[P_ATK] & 127);
        if (e >= 0x3FFFu) {
            e = 0x3FFFu;
            v->stage = 2;
        }
        break;
    case 2:
        e = e > sus ? sus + juno_mul(e - sus, jenv_dr(t->p[P_DEC] & 127)) : sus;
        break;
    case 3:
        e = juno_mul(e, jenv_dr(t->p[P_REL] & 127));
        if (!e) {
            v->stage = 0;
            v->active = 0;
        }
        break;
    case 4:                                             /* given up for another part: track_render fades it */
        return;
    default:
        e = 0;
        break;
    }
    v->env = (int32_t)(e << 10);
}

/* one block of the envelope, Q15; s[7]: what the RC holds, Q24. A new note's first step is made at once (s[3]'s bit 15,
 * juno_note_on), as the firmware does */
static int32_t juno_env(const track_t *t, voice_t *v)
{
    const juno_loop_t *j = JLOOP(t);
    int32_t y = v->s[7];
    if (v->s[3] & 32768) {
        v->s[3] &= ~32768;
        juno_env_step(t, v);
    }
    y += mulq16(v->env - y, j->k0);
    if (j->tick) {
        juno_env_step(t, v);
        y += mulq16(v->env - y, j->k1);
    }
    v->s[7] = y;
    return y >> 9;
}

/* the LFO's steps (t->lfo_val: this block's wave) through the RCs: the VCF's as the envelope's; PWM's 3.2 ms (69K, 0.047 uF) */
static void juno_lfo_smooth(track_t *t)
{
    juno_loop_t *j = JLOOP(t);
    int32_t x = t->lfo_val * 256;
    j->lfo += mulq16(x - j->lfo, j->tick ? j->k1 : j->k0);
    j->pwm += mulq16(x - j->pwm, 13305);
    t->lfo_val = j->lfo >> 8;
}
/* DCO LFO (P_LD_PIT, half the slider's byte) by the firmware's curve: fine at first, +-4 semitones at the top. The
 * vibrato in 1/16 semitones, Q8 */
static int32_t juno_vib(int32_t lfo, int32_t d)
{
    int32_t i = 2 * (d < 0 ? -d : d), c = i < 3 ? 0 : i < 64 ? i - 2 : i < 96 ? 2 * i - 66 : 4 * i - 256;
    c = c > 255 ? 255 : c;
    return ((d < 0 ? -lfo : lfo) * (c * 257)) >> 17;
}

/* the LFO's DELAY starts over (the first key after none) */
static void juno_lfo_rest(track_t *t)
{
    juno_loop_t *j = JLOOP(t);
    j->hold = j->ramp = 0;
}
/* RATE's step of the loop: a quarter of a cycle takes a whole number of loops */
static uint32_t juno_lfo_inc(const track_t *t) { return (1u << 30) / jlfo_pass(t->p[P_LRATE] & 127); }
static void juno_lfo_fade(track_t *t)
{
    juno_loop_t *j = JLOOP(t);
    uint32_t d = (uint32_t)t->p[P_LFADE] & 127u, a = jenv_atk(d);
    if (!j->tick)
        return;
    if (a < 0x3FFFu && j->hold < 0x4000u) {
        j->hold += a;
        t->lfo_fade = 0;
        return;
    }
    j->ramp += j->ramp < 65536u ? JLFO_RAMP[d >> 4] : 0u;
    t->lfo_fade = j->ramp >= 65280u ? 32767 : (int32_t)((j->ramp >> 8) * 32767u / 255u);
}

/* ---- the voice */
#define JUNO_CGL 64                                   /* the FREQ glide: q8 a block (32 samples) */

/* ENV and the LFO in slider steps (Q8), as the 106 adds them: ENV up to 2 x P_ED_FLT steps, the LFO up to P_LD_FLT / 2
 * (+-3.5 octaves at 64, service manual; the old law / 4) */
static inline int32_t juno_cut_mod(const int16_t *p, int32_t lfo, int32_t env)
{
    return ((env * p[P_ED_FLT]) >> 6) + ((lfo * p[P_LD_FLT]) >> (JUNO_MODEL(p) & 2 ? 8 : 9));
}

static void juno_note_on(track_t *t, voice_t *v)
{
    v->ph[1] = v->ph[0] >> 1;                         /* sub: half the DCO's phase (a flip-flop) */
    v->ph[2] = (uint32_t)(clamp(t->p[JUNO_CUTF], 0, 127) << 8);   /* the FREQ glide starts at the slider */
    v->s[3] = (v->s[3] & 32767) | 32768;              /* .. and the HPF at its switch (32768: a new note, juno_env) */
    v->s[7] = 0;
    /* the filter keeps its states, as the hardware's (and the KR-106's) runs between notes: a self-oscillating patch
     * sounds at once, at its level, instead of growing out of the noise (slow at a low cutoff). A voice that never
     * sounded, self-oscillating: a nudge to start from */
    if (!(v->s[0] | v->s[1] | v->s[4] | v->s[5]) &&
        (JUNO_KT(t))[clamp(t->p[JUNO_RES], 0, 127)] > 16384)
        v->s[5] = 13107;                              /* 0.05 (Q18) */
    if (!v->s[2])
        v->s[2] = 0x2468ACE + (int32_t)v->age;        /* noise */
}

/* (QA Y06-03) an inverted ENV opens the filter while a note dies: the next one closes it at once on what it holds, which
 * then falls slowly, a thump much louder than the note (NOISE SWEEP again: 17 dB of limiter). Under such an ENV a new
 * note takes the filter's charge down to what was heard of it (the VCA's level: nothing from silence), the host smooths
 * the step. Not a self-oscillating one: it sings from what it holds. 1: done */
static int juno_drain(track_t *t, voice_t *v)
{
    static const uint8_t S[5] = {0, 1, 4, 5, 6};
    int32_t a = clamp(v->env_out, 0, 32767);
    uint32_t i;
    if (t->p[P_ED_FLT] >= 0 || (JUNO_KT(t))[clamp(t->p[JUNO_RES], 0, 127)] > 16384)
        return 0;
    for (i = 0; i < 5u; i++)
        v->s[S[i]] = (int32_t)(((int64_t)v->s[S[i]] * a) >> 15);
    return 1;
}

/* n / d in Q24 (n < d < 2^24) by 32-bit long division, 8 bits a step: the firmware has no 64-bit division */
static inline uint32_t juno_div24(uint32_t n, uint32_t d)
{
    uint32_t q = (n << 8) / d, rm = (n << 8) % d;
    q = q << 8 | (rm << 8) / d;
    rm = (rm << 8) % d;
    return q << 8 | (rm << 8) / d;
}

/* one TPT one-pole stage (linear, as the IR3109's OTA stage at the levels a patch reaches): y = s + g1 (x - s),
 * s = 2y - s; g1 Q24 (64-bit products: the cutoff keeps its precision down to 20 Hz). Rounded with dither: at a low
 * cutoff a fixed rounding swallowed small signals and the self-oscillation never started; with dither the mean is
 * exact */
/* a x k / 2^24 (k Q24, below 1; |a| < 2^30) as the high word of one 32 x 32 multiply: kh = k << 8 when k < 1/2 (a as it is), else k << 7
 * (2 a): two, for juno_vcf. The dither's bits below the product's (its low 8 are 0) carry nothing: d, 32 bits, needs no mask */
#define JHI(a, kh, two) ((int32_t)(((int64_t)((a) * (1 << (two))) * (kh)) >> 32))
#define JSTAGE(x, st, y, d) do { (y) = (int32_t)(((int64_t)(((x) - (st)) * (1 << two)) * g1h + (int64_t)(uint32_t)(d)) >> 32) + (st); \
                                 (st) = (int32_t)(2u * (uint32_t)(y) - (uint32_t)(st)); } while (0)

/* a saw's sample at its band-limited edge (within inc of it, ph + inc <= 2 inc; elsewhere it is ph >> 16). Out of line: a few samples a
 * cycle, and their divisions would push the loops out of the registers and the cache */
static __attribute__((noinline)) int32_t juno_edge(uint32_t ph, uint32_t inc) { return osc_saw(ph, inc); }
static __attribute__((noinline)) int32_t juno_sub_edge(uint32_t ph, uint32_t inc)
{
    return (juno_edge(ph, inc) - juno_edge(ph + 0x80000000u, inc)) >> 1;
}

/* how many of the next n samples no band-limited edge touches: the edge is w of phase away, and from one inc before it on they are its.
 * One division a run, not a test a sample */
static inline uint32_t juno_run(uint32_t w, uint32_t inc, uint32_t n)
{
    uint32_t e = (w - 1u) / inc;
    return e < n ? e : n;
}
/* the pulse of two saws (+ 32768), +3.4 dB over the saw, as the 106; with SAW (sm, so) the first one too */
#define JPLS(a, b) (((a) & sm) - so + (((((a) - (b)) >> 1) * 53084) >> 15))

/* the filter's levels: the KR-106's units (an oscillator's saw peaks at 0.6) in Q18 (the states' resolution: at a
 * low cutoff a one-pole's rounding noise grows as 1 / sqrt(g); Q15 left the passband ~50 dB over it) */
#define JKR_IN 4915                 /* our oscillator units (a saw's peak 32768) to the KR's, x 0.6, Q13 (>> 10: Q18) */
#define JKR_DIRECT 4653             /* the direct input path (the 10K into the filter's input node): 0.142, Q15 */
#define JKR_RATIO 2130              /* the input at the BA662's +IN relative to the feedback: 0.065, Q15 */
#define JKR_OUT 12015               /* the output: the KR's makeup (8.59) x 0.3415 (the passband at our level: a
                                     * voice at RES 0 as before, our units / 4), Q12 */

typedef struct {                      /* the VCF's block: its coefficients, then its state */
    int32_t g1h, gmh, invh, k, kfb, ikfb, lim, nl;
    int32_t s0, s1, s2, s3, nst;
} juno_vcf_t;

/* the BA662's tanh of what reaches it (Q15). Out of line: past juno_vcf's lim, where a loud resonance alone takes it */
static __attribute__((noinline)) int32_t juno_ba(int32_t d, int32_t kfb) { return softclip(((clamp(d, -960000, 960000) >> 3) * kfb) >> 12); }

/* the filter's samples, x[] in our units in and out. two (a constant: one copy of the loop each): g1 is 1/2 or more (JHI) */
static inline __attribute__((always_inline)) void juno_vcf(juno_vcf_t *f, int32_t *x, uint32_t n, int two)
{
    const int32_t g1h = f->g1h, gmh = f->gmh, invh = f->invh, k = f->k, kfb = f->kfb, ikfb = f->ikfb, lim = f->lim, nl = f->nl;
    int32_t s0 = f->s0, s1 = f->s1, s2 = f->s2, s3 = f->s3, nst = f->nst;
    do {
        int32_t S, d, o, u, y0, y1, y2, y3, xi = (*x * JKR_IN) >> 10;   /* the KR's units, Q18 (|x| < 270000: fits) */
        uint32_t dth = noise32(&nst);
        xi = (xi + ((((int32_t)(dth >> 16) - 32768) * nl) >> 15)) >> 3;   /* the filter's noise (nl) */
        /* the cascade's output with no input (the zero-delay predictor), with the last stage's (1 - g1) */
        S = s1 + JHI(s0, g1h, two);
        S = s2 + JHI(S, g1h, two);
        S = s3 + JHI(S, g1h, two);
        S = JHI(S, gmh, 1);
        /* the BA662: the input (at +IN) and the filter's output (at -IN) share the differential pair, its tanh: softclip, whose
         * two limits and d's are one test here (within lim its table's index is under 256) */
        d = ((xi * JKR_RATIO) >> 12) - S;
        if ((uint32_t)(d + lim) <= (uint32_t)(2 * lim)) {
            int32_t e = ((d >> 3) * kfb) >> 12, a = e < 0 ? -e : e;
            const int16_t *T = &TANH_Q15[a >> 8];
            o = T[0] + (((T[1] - T[0]) * (a & 255)) >> 8);
            o = e < 0 ? -o : o;
        } else
            o = juno_ba(d, kfb);
        o = (o * ikfb) >> 12;                          /* (the tanh in Q15, its output back in Q18, >> 3) */
        /* the filter's input node: the direct path plus the resonance's OTA current, solved with no delay */
        u = ((xi * JKR_DIRECT) >> 12) + ((k * o) >> 9);
        u = JHI(u, invh, 1);
        JSTAGE(u, s0, y0, dth << 8);
        JSTAGE(y0, s1, y1, dth << 6);
        JSTAGE(y1, s2, y2, dth << 4);
        JSTAGE(y2, s3, y3, dth);
        *x++ = ((y3 >> 3) * (JKR_OUT >> 2)) >> 10;     /* Q18 to our units (>> 3, >> 2 first: fits) */
    } while (--n);
    f->s0 = s0, f->s1 = s1, f->s2 = s2, f->s3 = s3, f->nst = nst;
}

/* the 106's HPF: y less (2, 3) or plus (0: + 1.88 x, + 9 dB) its low band, hs: that and its step's remainder (kept: a rounded one-pole
 * this slow stopped moving under |y - hl| < 119, a dead zone: grit on quiet notes, an offset after them). YEI-A-10: the products in
 * unsigned, wrapping as the int32 ones did (same output), defined */
static __attribute__((noinline)) void juno_hpf(int32_t *hs, int32_t *x, uint32_t n, int32_t ha, int32_t hq, int fx2)
{
    int32_t hl = hs[0], he = hs[1], g = hq >> 5, up = hq > 0 && fx2 ? hq * 3 : 0;
    do {
        int32_t y = *x, e = (int32_t)((uint32_t)(y - hl) * (uint32_t)ha + (uint32_t)he);
        hl += e >> 15;
        he = e & 32767;
        if (up)                                        /* 0: the summer's direct path too, + 1.4 dB (service manual) */
            y += (int32_t)(((int64_t)y * up) >> 20);
        *x++ = y + ((int32_t)((uint32_t)hl * (uint32_t)g) >> 10);
    } while (--n);
    hs[0] = hl, hs[1] = he;
}

/* (each a call of its own: inside juno_render its variables took registers from the loop) */
static __attribute__((noinline)) void juno_vcf_lo(juno_vcf_t *f, int32_t *x, uint32_t n) { juno_vcf(f, x, n, 0); }
static __attribute__((noinline)) void juno_vcf_hi(juno_vcf_t *f, int32_t *x, uint32_t n) { juno_vcf(f, x, n, 1); }

static void juno_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t wave = (uint32_t)p[JUNO_WAVE], i, hpf = (uint32_t)p[JUNO_HPF];
    int32_t sub = JUNO_SUBG[clamp(p[JUNO_SUB], 0, 127)], nz = JUNO_NZG[clamp(p[JUNO_NOISE], 0, 127)];
    int32_t res = clamp(p[JUNO_RES], 0, 127);
    int fx2 = JUNO_MODEL(p) & 2;
    /* the cutoff as the 106 makes it: all of it added in slider steps (q8; the firmware's DAC), then the DAC curve.
     * m->cutoff (the host's: juno_cut_mod): ENV adds up to 2 x P_ED_FLT steps, the LFO up to P_LD_FLT / 2; KYBD:
     * 0.74 step a semitone at 127 (the 106 firmware: note x 3/8, x KYBD x 2 / 256), by the key: RANGE (P_TRANS)
     * does not move the filter (as on the KR-106) */
    int32_t cb = (int32_t)v->ph[2], cs;
    /* the FREQ slider glides (JUNO_CGL q8 a block, ~0.35 step a ms): the knob's steps become a sweep (ph[2]: where
     * this voice's slider is, note_on puts it at the slider) */
    cb += clamp((clamp(p[JUNO_CUTF], 0, 127) << 8) - cb, -JUNO_CGL, JUNO_CGL);
    v->ph[2] = (uint32_t)cb;
    cs = clamp(cb + m->cutoff + ((p[JUNO_KYBD] * (je_key16(t, v) - p[P_TRANS] * 16 - 60 * 16) * 3) >> 5), 0, (127 << 8) - 1);
    int32_t c0 = JUNO_CUT_AT(p, cs >> 8), c1 = JUNO_CUT_AT(p, (cs >> 8) + 1);
    int32_t cut = c0 + (((c1 - c0) * (cs & 255)) >> 8);
    int32_t k, ha, gq;
    uint32_t g1, G;
    juno_vcf_t f;
    uint32_t ci;
    /* PWM: MAN = the slider (PWM, and the Juno-60's ENV through P_ED_SHP); LFO (P_LD_SHP): from 50 % up to the slider,
     * one way only, as the 106 (P_LD_SHP = half the slider; PWM plays no part) */
#if JUNO_PWM_SUM
    /* (LIVEnPERF: no dead knob) .. the LFO's sweep starts at the slider's width; at 50 % as the 106's */
    int32_t pwq = clamp((p[JUNO_PWM] << 8) + (p[P_LD_SHP] ? ((m->shape - (64 << 8)) >> 1) + (p[P_LD_SHP] << 7) : m->shape - (64 << 8)), 0, 127 << 8);
#else
    int32_t pwq = p[P_LD_SHP] ? clamp(((m->shape - (64 << 8)) >> 1) + (p[P_LD_SHP] << 7), 0, 127 << 8)
                              : clamp((p[JUNO_PWM] << 8) + m->shape - (64 << 8), 0, 127 << 8);
#endif
    uint32_t pw = 0x80000000u + (uint32_t)pwq * 59440u;      /* 50 % .. 95 % */
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], inc = m->inc, inc2 = m->inc >> 1;
    int32_t hs[2] = {v->s[6], v->s[3] & 32767};
    /* the HPF's switch moved on a sounding note: the low band's gain (Q10: + 1.88 x, 0, - 1) goes there in ~12 ms, 1/16 a
     * block, no step (a click of up to the note's own level) */
    int32_t hg = v->s[3] >> 16 ? (v->s[3] >> 16) - 2048 : 9999, hq, hd, ht = hpf == 0u ? 1925 : hpf == 1u ? 0 : -1024;
    /* the noise source's own low-pass, 4.8 kHz (330K, 100 pF: service manual, p. 13) */
    int32_t *nfp = &((juno_part_t *)JUNO_MEM(t))->nf[(uint32_t)(v - t->v) % NVOICE], nf = *nfp, nk = fx2 ? 16286 : 32768;
    int on_saw = wave == 0u || wave == 2u, on_pls = wave == 1u || wave == 2u;
    int32_t x[CTL];

    /* the block's coefficients, as the KR-106's UpdateCoeffs: g = tan(pi fc / FS) x the peak-pull compensation */
    cut = clamp(cut, -20480, (127 << 8) - 1);
    ci = (uint32_t)(cut + 20480) >> 8;                 /* tan(pi fc / FS), Q20 */
    gq = juno_gq(ci);
    gq += ((juno_gq(ci + 1u) - gq) * ((cut + 20480) & 255)) >> 8;   /* (neighbours less than 2^23 apart: fits) */
#ifdef JUNO_TEST_K
    k = juno_test_k >= 0 ? juno_test_k : (JUNO_KT(t))[res];
#else
    k = (JUNO_KT(t))[res];                             /* Q12, 0 .. 4.4 (J106) / 4.9 (J60) */
#endif
    /* at 1x (no decimator after the filter) a resonant peak close to Nyquist folds: k fades to 0 between fc 0.35 FS
     * (g = tan(0.35 pi) = 1.963) and 0.45 FS (6.314), as the KR-106 at 1x */
    if (gq > 2058000)
        k = gq >= 6620000 ? 0 : k * ((6620000 - gq) >> 8) / 17820;   /* (32-bit: 20000 x 17820 fits) */
    {
        int64_t gp = ((int64_t)gq * (JUNO_PULLT(p))[res]) >> 12;
        gq = gp > (10 << 20) ? 10 << 20 : (int32_t)gp;
    }
    g1 = juno_div24((uint32_t)gq, (1u << 20) + (uint32_t)gq);   /* g / (1 + g), Q24 */
    G = (uint32_t)(((uint64_t)g1 * g1) >> 24);
    G = (uint32_t)(((uint64_t)G * G) >> 24);           /* g1^4 */
    f.g1h = (int32_t)(g1 << (g1 < 1u << 23 ? 8 : 7)), f.gmh = (int32_t)(((1u << 24) - g1) << 7);   /* (JHI's; g1 > 0) */
    f.invh = (int32_t)((0xFFFFFFFFu / (65536u + (uint32_t)(((uint64_t)(uint32_t)k * G) >> 20))) << 15);   /* 1 / (1 + k G), Q16 (k G: Q24 -> Q16) */
    f.k = k;
    /* the BA662's feedback: weakly driven through the 100K:1.5K divider; kFbScale = 4.2 x clamp(k - 2.5, 0.3, 1) */
    f.kfb = (clamp(k - 10240, 1229, 4096) * 17203) >> 12;   /* Q12 */
    f.ikfb = (int32_t)((1u << 24) / (uint32_t)f.kfb);      /* 1 / kFbScale, Q12 */
    if (!hg && ht)
        hs[0] = 0;                                     /* (from flat: what it held is old) */
    hd = hg == 9999 ? 0 : clamp(ht - hg, -64, 64);     /* .. sample by sample (QA Y06-05), from hq / 32 */
    hg = hg == 9999 ? ht : hg + hd;
    hq = (hg - hd) * 32;
    ha = !hg && !hd ? 0 : hpf == 3u ? 3337 : hpf == 0u ? 275 : 1085;   /* HPF / shelf, Q15 */
    f.s0 = v->s[0], f.s1 = v->s[1], f.s2 = v->s[4], f.s3 = v->s[5], f.nst = v->s[2];
    {   /* the filter's own noise (the OTAs' bias currents, as the KR-106): 0.01 when the filter is quiet, so a patch with
         * no oscillator and the resonance up starts to sing on its own; it fades as the signal grows (energy: the
         * states and, when an oscillator plays, its level), Q18 */
        int64_t e = (int64_t)(f.s0 < 0 ? -f.s0 : f.s0) + (f.s1 < 0 ? -f.s1 : f.s1) + (f.s2 < 0 ? -f.s2 : f.s2) + (f.s3 < 0 ? -f.s3 : f.s3) +
                    (on_saw || on_pls || sub || nz ? 157286 : 0);
        f.nl = (int32_t)(687080u / (262u + (uint32_t)(e > 0x3FFFFFFF ? 0x3FFFFFFF : e)));   /* 0.01 x 262 / (262 + e) */
    }

    /* the sample loops: one job each over the block (x[]), so that each keeps what it uses in registers, and a job with nothing to do
     * is not run: the DCO, SUB, NOISE, the filter, the HPF, the VCA */
    if (on_pls) {
        int32_t sm = on_saw ? -1 : 0, so = on_saw ? 32768 : 0;
        int32_t *y = x, *end = x + n, *e;
        while (y < end) {                                  /* (osc_pulse, its first saw this one; both + 32768) */
            uint32_t q = ph0 + pw;
            if (ph0 + inc <= 2u * inc || q + inc <= 2u * inc) {   /* (a band-limited edge) */
                int32_t a = juno_edge(ph0, inc) + 32768, b = juno_edge(q, inc) + 32768;
                *y++ = JPLS(a, b);
                ph0 += inc;
                continue;
            }
            for (e = y + juno_run(-ph0 < -q ? -ph0 : -q, inc, (uint32_t)(end - y)); y < e; ph0 += inc) {
                int32_t a = (int32_t)(ph0 >> 16), b = (int32_t)((ph0 + pw) >> 16);
                *y++ = JPLS(a, b);
            }
        }
    } else if (on_saw) {
        int32_t *y = x, *end = x + n, *e;
        while (y < end) {
            if (ph0 + inc <= 2u * inc) {
                *y++ = juno_edge(ph0, inc);
                ph0 += inc;
                continue;
            }
            for (e = y + juno_run(-ph0, inc, (uint32_t)(end - y)); y < e; ph0 += inc)
                *y++ = (int32_t)(ph0 >> 16) - 32768;
        }
    } else {
        for (i = 0; i < n; i++)
            x[i] = 0;
        ph0 += inc * n;
    }
    if (sub) {
        int32_t *y = x, *end = x + n, *e;
        while (y < end) {
            int32_t lv = ph1 >> 31 ? 2 * sub : -2 * sub;
            uint32_t k0;
            if (((ph1 + inc2) & 0x7FFFFFFFu) <= inc) {     /* an edge: every half cycle */
                *y++ += (juno_sub_edge(ph1, inc2) * sub) >> 13;
                ph1 += inc2;
                continue;
            }
            k0 = juno_run(0x80000000u - (ph1 & 0x7FFFFFFFu), inc2, (uint32_t)(end - y));
            ph1 += inc2 * k0;
            e = y + k0;
            do                                             /* (away from its edges: flat) */
                *y++ += lv;
            while (y < e);
        }
    } else
        ph1 += inc2 * n;
    if (nz) {
        int32_t r = f.nst;                                 /* (the filter's dither below: the same draws) */
        for (i = 0; i < n; i++) {
            nf += (((int32_t)(noise32(&r) >> 17) - 16384 - nf) * nk) >> 15;
            x[i] += (nf * nz) >> 13;
        }
    }
    f.lim = 128 * f.ikfb - 8;
    if (g1 < 1u << 23)
        juno_vcf_lo(&f, x, n);
    else
        juno_vcf_hi(&f, x, n);
    if (ha && !hd)                                     /* the 106's HPF */
        juno_hpf(hs, x, n, ha, hq, fx2);
    else if (ha)                                       /* (its switch moving: the gain's step a sample; n = 32) */
        for (i = 0; i < n; i++)
            juno_hpf(hs, x + i, 1, ha, hq += hd, fx2);
    {   /* the VCA: amp_at's ramp by its step, not a multiply a sample (the bias: its rounding toward amp0) */
        int32_t da = m->amp1 - m->amp0, am = m->amp0 * CTL + (da < 0 ? CTL - 1 : 0);
        for (i = 0; i < n; i++, am += da)
            out[i] += mulq15(mulq15(clamp(x[i], -65535, 65535), am >> CTL_LOG2), VOICE_FS) * 2;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[0] = f.s0;
    v->s[1] = f.s1;
    v->s[4] = f.s2;
    v->s[5] = f.s3;
    v->s[6] = hs[0];
    v->s[3] = hs[1] | (hg + 2048) << 16;
    v->s[2] = f.nst;
    *nfp = nf;
}
#undef JSTAGE
#undef JHI
#undef JPLS

/* VCA (JUNO_VCA: 0 ENV, 1 GATE): in GATE the level follows the key, the
 * VCF keeps the ADSR (as the 106) */
static int32_t juno_amp(track_t *t, voice_t *v, int32_t adsr)
{
    const int16_t *tb;
    int32_t i, f;
#if JE_OLD_LAW
    int j60 = JUNO_MODEL(t->p) & 1;                    /* a Juno-60 patch (C/D): its release and VCA */
#endif
    if (t->p[JUNO_VCA])
        return v->gate ? 32767 : 0;
#if JE_OLD_LAW
    /* the Juno-60's release (the C/D patches): its IR3R01 discharges toward -0.1, below zero (the KR-106), so a tail
     * ends in a finite time, sooner from a lower sustain. Felucca's release falls toward 0 from E0 (the level at the
     * key's release, kept in s[7]): env = adsr (1 + 0.1 / E0) - 0.1 is the same curve */
    if (j60 && v->stage == 1u) {                       /* the attack: the RC's curve (JUNO_ATK60) */
        i = clamp(adsr, 0, 32767) >> 10;
        f = adsr & 1023;
        adsr = i >= 32 ? 32767 : JUNO_ATK60[i] + (((JUNO_ATK60[i + 1] - JUNO_ATK60[i]) * f) >> 10);
    }
    if (j60) {
        if (v->stage != 3u)
            v->s[7] = 0;
        else {
            if (!v->s[7])
                v->s[7] = adsr > 0 ? adsr : 1;
            adsr += clamp(adsr, 0, 32767) * 3277 / v->s[7] - 3277;   /* (32-bit: fits) */
        }
    }
    tb = j60 ? JUNO_VCA60 : JUNO_VCA106;
#else
    tb = JUNO_VCA106;
#endif
    /* ENV: the ADSR through the VCA's curve (the 106's, or the 60's for the C/D patches): tails fall as the Juno's */
    adsr = clamp(adsr, 0, 32767);
    i = adsr >> 8;
    f = adsr & 255;
    return tb[i] + (((tb[i + 1] - tb[i]) * f) >> 8);
}
