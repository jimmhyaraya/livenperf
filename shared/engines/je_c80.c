/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-C80, shared by the J Edition (its DUAL, firmware/src/eng_dual.c, where it was written: 0.6.5's, 4d823bf6) and
 * LIVEnPERF (BLADE's number). Inspired by a classic 1977
 * eight-voice polysynth: a voice is two layers of one oscillator each, mixed into a 12 dB high-pass in series with a
 * 12 dB low-pass.
 *   C80_W1 C80_W2  layer I's and II's oscillator: SAW, PLS, SIN or a mix (bit 0 saw, 1 pulse, 2 sine, of the value + 1)
 *   C80_PW         the pulse's width, added to the track's SHP (0: as SHP says)
 *   C80_DET        layer II against layer I, cents (+-50)
 *   C80_BAL        0 layer I alone, 64 both at full level, 127 layer II alone
 *   C80_BRI C80_RES  the low-pass: cutoff, resonance; C80_HPF the high-pass's cutoff, C80_HR its resonance against
 *                  RES (64: as much). Both Q 0.5 .. 5: they never oscillate
 *   C80_SIN        the sines' level: they go past the filters, straight to the volume envelope
 *   C80_VB         velocity > brilliance, for the whole note
 *   C80_IL C80_AL C80_FA C80_FD C80_FR  the filters' envelope: from INITIAL LEVEL (signed) to ATTACK LEVEL in ATTACK
 *                  (1 ms .. 1 s), down to the knobs' cutoffs in DECAY, at the key-up to INITIAL LEVEL in RELEASE (both
 *                  10 ms .. 10 s). A step moves the low-pass by one step, the high-pass by 0.47 (100K against 47K)
 *   C80_RM C80_RS C80_RD C80_RA C80_RE  the ring modulator, a sine times the sum of the part's voices: how much (0 off),
 *                  speed (0.5 .. 200 Hz: a guess), its envelope's depth, attack, decay (a phrase's first key starts it)
 *   C80_SLOW       (LIVEnPERF's, optional: not built if the host does not define it) layer II swells in, 0 (at once: the
 *                  same samples as without it) .. 127 (3 s)
 * The key moves both filters an octave an octave (the filter chip's own input for its voltage; measured on one CS-80's
 * single notes, 1.2 .. 3 octaves apart: 0.8 .. 1.1). The LFO, the matrix, the velocity and the touch move the low-pass
 * 3.08 times as far as the high-pass (120K, 39K). The touch adds level (+ 3 dB) and vibrato too, and comes in ~0.1 s (100K, 1 uF).
 * The two layers share the filters' settings: one pair filters their sum.
 *
 * The host defines, before the include, each value above as its parameter's index in track_t.p, and
 *   C80_MEM(t)       the part's memory: sizeof(c80_part_t) bytes, zeros when the engine takes it
 *   C80_TOUCH(t)     the pressure, 0 .. 127 (0: the host's own routing brings it)
 *   C80_VEL(t, v)    the velocity played, 1 .. 127 (UNISON's voices hold a share of it)
 *   C80_MV(t, v, m)  what moves the cutoff from outside (steps, Q8): m->cutoff less the volume envelope's part
 *   C80_LAW          JE_OLD_LAW 1 only, a parameter's index, the sound's mark: 0 saved before 0.6.4 (an INITIAL LEVEL
 *                    that decays to 0 added to the volume envelope; a high-pass without resonance, the sine through the
 *                    filters), 1 0.6.4's (the key as the LFO, 3.08 to 1: 0.21 and 0.07), 2 this one
 * It calls c80_note_on, c80_block (once a block, before the voices), c80_render, c80_ring (after them) and c80_spread.
 * Voice state: ph[0], ph[1] the layers; s[0] s[1] the low-pass's integrators, s[4] s[5] the high-pass's (<< 7), s[2] the
 * balance, s[7] BRI (gliding), s[3] the touch (Q8), s[6] the filter envelope (steps, Q16) << 1 | its attack.
 * C80_LAW 0: the integrators as they are, s[3] the touch, s[6] the INITIAL LEVEL's share (Q24). */
#define C80_SWG 512                    /* RES's glide, Q8 a block (~45 ms the whole range) */
#define C80_BGL 1024                   /* BAL's (~23 ms) */

typedef struct {
    int32_t gs[2], gs1[2];             /* the sines' gains at the block's start and end (Q15) */
    int32_t res, resh, hpf;            /* the knobs' glides (Q8) */
    int32_t cl[NVOICE], ch[NVOICE];    /* the voices' cutoffs at the last block's end, + 1 (0: none) */
    int32_t re, rm, rm1;               /* the ring modulator's envelope (Q24), its share at the block's start and end */
    uint32_t rph, rinc;                /* .. its sine */
#ifdef C80_SLOW
    int32_t sw[NVOICE];                /* layer II's swell, 0 .. 32768; < 0: falling first (a note again) */
#endif
    uint8_t on, ratk;
} c80_part_t;
static inline c80_part_t *c80_part(const track_t *t) { return (c80_part_t *)C80_MEM(t); }
static const char *const N_C80_W[] = {"SAW", "PLS", "S+P", "SIN", "S+SI", "P+SI", "ALL"};
#define C80_WB(x) (((uint32_t)(x) % 7u) + 1u)          /* a wave's value -> its bits: 1 saw, 2 pulse, 4 sine */
/* the filter envelope's knobs to the tables' times (1 ms .. 10 s): ATTACK 1 ms .. 1 s, DECAY and RELEASE 10 ms .. 10 s */
#define C80_AT(x) ((clamp(x, 0, 127) * 95 + 63) / 127)
#define C80_DR(x) (32 + C80_AT(x))
/* the pulse's width (Q32 of a turn): half, +- 1/8 of a turn over SHP's range */
#define C80_PWM(p, m) (0x80000000u + (uint32_t)((((p)[C80_PW] ? clamp((m)->shape + ((p)[C80_PW] << 8), 1 << 8, 127 << 8) : (m)->shape) - (64 << 8)) * 32768))
#define C80_SGN 28086                  /* a layer's sine, past the filters: 3 Vpp against the saw's 3.5 */

#if JE_OLD_LAW
/* C80_LAW 0's s[6]: decaying; negative: ~ it, climbing to full in 4 blocks at most (a note again: no jump of the cutoff) */
#define C80_IL0(s) ((s) < 0 ? ~(s) : (s))
#endif
static void c80_note_on(track_t *t, voice_t *v)
{
    c80_part_t *ps = c80_part(t);
    uint32_t i, any = 0, vi = (uint32_t)(v - t->v) % NVOICE;
    for (i = 0; i < NVOICE; i++)
        any |= &t->v[i] != v && t->v[i].active ? 1u | (uint32_t)t->v[i].gate << 1 : 0u;
    if (!(any & 2u))
        ps->ratk = 1;                                  /* (a phrase's first key: the ring modulator's envelope) */
    if (v->env || v->env_out) {
#if JE_OLD_LAW
        if (!t->p[C80_LAW]) {
            v->s[6] = ~C80_IL0(v->s[6]);
            return;
        }
#endif
        v->s[6] |= 1;                                  /* the filter envelope's attack, from where it is */
#ifdef C80_SLOW
        if (t->p[C80_SLOW] && ps->sw[vi] > 512)
            ps->sw[vi] = -ps->sw[vi];                  /* (at 0 at once it was a click: it falls first) */
#endif
        return;
    }
    if (!any)
        ps->on = 0;                                    /* (from silence: the glides start at the knobs, c80_block) */
    v->ph[0] = 0;
    v->ph[1] = 0x40000000u;                            /* (a quarter turn apart: no cancelling at DET 0) */
    v->s[0] = v->s[1] = v->s[4] = v->s[5] = 0;
    v->s[7] = t->p[C80_BRI] << 8;
    v->s[2] = t->p[C80_BAL] << 8;
#if JE_OLD_LAW
    if (!t->p[C80_LAW]) {
        v->s[3] = C80_TOUCH(t);
        v->s[6] = 1 << 24;
        return;
    }
#endif
    v->s[3] = C80_TOUCH(t) << 8;
    v->s[6] = t->p[C80_IL] * 131072 | 1;               /* from INITIAL LEVEL */
    ps->cl[vi] = 0;
#ifdef C80_SLOW
    ps->sw[vi] = t->p[C80_SLOW] ? 0 : 32768;
#endif
}

/* a voice of UNISON started r (Q32, a turn of its note) sooner: layer II by the same time */
static void c80_spread(track_t *t, voice_t *v, uint32_t r)
{
    v->ph[0] += r;
    v->ph[1] += uni_turns(r, v->pitch16, t->p[C80_DET] * 16 / 100);
}

/* osc_saw, the correction only where the phase is within a step of the wrap: the same samples */
static inline int32_t c80_saw(uint32_t ph, uint32_t inc)
{
    int32_t s = (int32_t)(ph >> 16) - 32768;
    return ph + inc < inc + inc ? s - blep(ph, inc) : s;
}
/* n samples of a layer's saw and pulse (bits b) times g onto s; .. and of its sine, its gain g (Q8) ramped. Each in a
 * loop of its own: the choice of waves once a block, few values alive in each */
static void c80_wave(int32_t *s, uint32_t n, uint32_t b, uint32_t ph, uint32_t inc, uint32_t pw, int32_t g)
{
    const int32_t *e = s + n;
    if (b == 1u) {
        for (; s < e; ph += inc)
            *s++ += mulq15(c80_saw(ph, inc), g);
    } else if (b) {
        for (b &= 1u; s < e; ph += inc) {
            int32_t a = c80_saw(ph, inc), x = (a - c80_saw(ph + pw, inc)) >> 1;
            *s++ += mulq15(b ? a + x : x, g);
        }
    }
}
static void c80_sine(int32_t *s, uint32_t n, uint32_t ph, uint32_t inc, int32_t g, int32_t dg)
{
    const int32_t *e = s + n;
    if (g | dg)
        for (; s < e; ph += inc)
            *s++ += mulq15(sine_i(ph), (g += dg) >> 8);
}

/* tan(pi fc / FS), Q24, of a cutoff 0 .. 127 << 8 (30 Hz .. 16 kHz), by the pitch table and tan's series */
static int32_t c80_g(int32_t cut)
{
    uint32_t q = (uint32_t)clamp(cut, 0, 127 << 8) * 3506u + 6554u, p = 360u + (q >> 16), inc;
    int32_t x, x2, t, half = 0;
    inc = p > 2047u ? pitch_inc(p - 192u) << 1 : pitch_inc(p);
    inc += (uint32_t)mulq16(mulq16((int32_t)inc, q & 0xFFFFu), 237);   /* (2^(1/192) - 1 = 237 / 65536) */
    x = mulq16((int32_t)inc, 804) + (int32_t)(inc >> 18);              /* pi inc / 2^32, Q24 */
    if (x > 1 << 23)
        half = 1, x >>= 1;
    x2 = ((x >> 9) * (x >> 9)) >> 14;                 /* x^2, Q16 (x < 0.58) */
    t = mulq16(x, (uint32_t)x2);                      /* x^3 */
    x += t / 3;
    t = mulq16(t, (uint32_t)x2);                      /* x^5 */
    x += t * 2 / 15;
    x += mulq16(t, (uint32_t)x2) * 17 / 315;          /* x^7 */
    if (half) {
        t = ((x >> 9) * (x >> 9)) >> 6;               /* t^2, Q24 */
        x = (int32_t)((((uint32_t)x << 8) / (uint32_t)(((1 << 24) - t) >> 9)) << 8);
    }
    return x;
}
/* a resonance 0 .. 127 << 8 as the damping 1 / Q, Q15 halved: Q 0.5 .. 5, exponential (10 V: 0.5, 0 V: 5) */
static int32_t c80_k(int32_t r)
{
    static const uint16_t K[9] = {65535, 49144, 36854, 27636, 20724, 15541, 11654, 8739, 6554};
    int32_t i = r / 4064, f = r - i * 4064;
    return i >= 8 ? K[8] : K[i] + (K[i + 1] - K[i]) * f / 4064;
}
typedef struct { int32_t a1, a2, g; } c80_f_t;         /* Q16 (g: to a 4th from 1 up) */
/* mulq16 for a k under 2^18 (these): one 64-bit product, not two and their sum; the same result */
static inline int32_t c80_mul(int32_t a, int32_t k) { return (int32_t)(((int64_t)a * k) >> 16); }
static inline void c80_coef(c80_f_t *c, int32_t cut, int32_t k)
{
    uint32_t g = (uint32_t)c80_g(cut) >> 8, den = 65536u + (((g >> 2) * ((g + 2u * (uint32_t)k) >> 2)) >> 12);
    uint32_t a1 = 0xFFFFFFFFu / den;
    c->a1 = (int32_t)a1;
    c->a2 = (int32_t)((a1 * g) >> 16);
    c->g = (int32_t)(g > 65535u ? g & ~3u : g);
}

/* once a block, before the part's voices: the knobs' glides and the ring modulator's envelope */
static void c80_block(track_t *t)
{
    c80_part_t *ps = c80_part(t);
    const int16_t *p = t->p;
    int32_t bal = p[C80_BAL], x, k;
    int32_t rh = clamp(p[C80_RES] + p[C80_HR] - 64, 0, clamp(p[C80_HPF] * 8, 0, 127)) << 8;   /* (HPF at the bottom,
                                                        * 30 Hz: no peak there, a bass note's fundamental five times as loud) */
    if (!ps->on) {
        ps->res = p[C80_RES] << 8;
        ps->resh = rh;
        ps->hpf = p[C80_HPF] << 8;
        ps->rm1 = p[C80_RM] * 258;
    }
    ps->res += clamp((p[C80_RES] << 8) - ps->res, -C80_SWG, C80_SWG);
    ps->resh += clamp(rh - ps->resh, -C80_SWG, C80_SWG);
    je_cut_glide(&ps->hpf, p[C80_HPF]);              /* (JJ: the HPF's knob was heard in steps: the cutoff knobs' ramp) */
    for (k = 0; k < 2; k++) {
        x = C80_WB(k ? p[C80_W2] : p[C80_W1]) & 4u ? mulq15(clamp((k ? bal : 127 - bal) * 520, 0, 32767), mulq15(p[C80_SIN] * 258, C80_SGN)) : 0;
        ps->gs[k] = ps->on ? ps->gs1[k] : x;
        ps->gs1[k] = ps->gs[k] + clamp(x - ps->gs[k], -1024, 1024);
    }
    ps->on = 1;
    /* the ring modulator: 0.5 .. 200 Hz, 13.07 sixteenths of a semitone a step; its envelope lifts the speed by DEPTH */
    ps->rm = ps->rm1;
    ps->rm1 += clamp(p[C80_RM] * 258 - ps->rm1, -1024, 1024);
    if (ps->ratk) {
        ps->re += (int32_t)ENV_LIN[C80_AT(p[C80_RA])];
        if (ps->re >= 1 << 24)
            ps->re = 1 << 24, ps->ratk = 0;
    } else {
        ps->re -= mulq16(ps->re, ENV_EXP[C80_DR(p[C80_RE])]);
    }
    if (ps->rm | ps->rm1) {
        x = clamp((p[C80_RS] << 8) + (((ps->re >> 10) * p[C80_RD]) >> 6), 0, 127 << 8);
        ps->rinc = pitch_inc((uint32_t)((x * 13) >> 8) + ((uint32_t)x >> 12)) >> 4;
    }
}

/* the ring modulator on the part's voices summed, after them: out, and side (a host's second sum, or 0) */
static void c80_ring(track_t *t, int32_t *out, int32_t *side, uint32_t n)
{
    c80_part_t *ps = c80_part(t);
    uint32_t i;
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

#if JE_OLD_LAW
/* C80_LAW 0: the sounds saved before 0.6.4 */
static inline int32_t c80_osc0(uint32_t b, uint32_t ph, uint32_t inc, uint32_t pw, int32_t gs)
{
    int32_t s = 0;
    if (b & 1u)
        s = osc_saw(ph, inc);
    if (b & 2u)
        s += osc_pulse(ph, inc, pw);
    if (b & 4u)
        s += gs == 127 ? sine_i(ph) : mulq15(sine_i(ph), gs * 258);
    return s;
}
static void c80_render0(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    static const int16_t MIXG[8] = {0, 32767, 32767, 20000, 32767, 20000, 20000, 14000};   /* by the bits */
    const int16_t *p = t->p;
    uint32_t b1 = C80_WB(p[C80_W1]), b2 = C80_WB(p[C80_W2]), i, pw = C80_PWM(p, m);
    uint32_t inc1 = m->inc, inc2, pa = v->ph[0], pb = v->ph[1];
    int32_t bal = (v->s[2] = v->s[2] + clamp((p[C80_BAL] << 8) - v->s[2], -C80_SWG, C80_SWG)) >> 8, g1, g2;
    int32_t il = C80_IL0(v->s[6]), cut, hpc = p[C80_HPF] << 8, at;
    int32_t l1 = v->s[0], l2 = v->s[1], h1 = v->s[4], h2 = v->s[5];
    tsvf_t lp, hp;
    at = v->s[3] = v->s[3] + clamp((int32_t)C80_TOUCH(t) - v->s[3], -8, 8);   /* (~12 ms, no jump) */
    g1 = mulq15(clamp((127 - bal) * 520, 0, 32767), MIXG[b1]);
    g2 = mulq15(clamp(bal * 520, 0, 32767), MIXG[b2]);
    inc2 = cents_inc(m->pitch16, p[C80_DET], m->fine);
    if (at) {                                          /* the touch: vibrato from the LFO, up to +-0.5 semitone */
        int32_t d = mulq15((t->lfo_val * at) >> 7, 960);
        inc1 += (uint32_t)((int32_t)(inc1 >> 15) * d);
        inc2 += (uint32_t)((int32_t)(inc2 >> 15) * d);
    }
    cut = je_cut_glide(&v->s[7], p[C80_BRI]) + m->cutoff + ((64 * (je_key16(t, v) - 60 * 16)) >> 4) + (((il >> 9) * p[C80_IL]) >> 7) + at * 40;
    tsvf_coef(&lp, cut, p[C80_RES]);
    if (hpc) {
        hpc += (32 * (je_key16(t, v) - 60 * 16)) >> 4;      /* (half the key tracking of the low-pass) */
        tsvf_coef_k(&hp, hpc, 5793);                    /* (k = 1.41: no peak) */
    }
    for (i = 0; i < n; i++) {
        int32_t s = (mulq15(c80_osc0(b1, pa, inc1, pw, p[C80_SIN]), g1) + mulq15(c80_osc0(b2, pb, inc2, pw, p[C80_SIN]), g2)) >> 1;
        pa += inc1;
        pb += inc2;
        if (hpc) {                                     /* the high-pass first: the input less the band and the low */
            int32_t v3 = s - h2, v1 = (hp.a1 * h1 + hp.a2 * v3) >> 13, v2 = h2 + ((hp.a2 * h1 + hp.a3 * v3) >> 13);
            h1 = 2 * v1 - h1;
            h2 = 2 * v2 - h2;
            s = s - ((5793 * v1) >> 12) - v2;
        }
        s = clamp(tsvf_lp(&lp, s, &l1, &l2), -65000, 65000);   /* (the resonance's peak: mulq15 below) */
        out[i] += mulq15(mulq15(s, amp_at(m, i)), VOICE_FS) * 2;
    }
    v->ph[0] = pa;
    v->ph[1] = pb;
    v->s[0] = l1;
    v->s[1] = l2;
    v->s[4] = h1;
    v->s[5] = h2;
    if (v->s[6] < 0)
        v->s[6] = il >= 3 << 22 ? 1 << 24 : ~(il + (1 << 22));
    else
        v->s[6] = il - mulq16(il, ENV_EXP[p[C80_FD] ? C80_DR(p[C80_FD]) : p[P_DEC] & 127]);   /* (DEC's time; F-DECAY */
}                                                      /* turned: its own) */
#endif

static void c80_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
#if JE_OLD_LAW
    if (!t->p[C80_LAW]) {
        c80_render0(t, v, out, n, m);
        return;
    }
#endif
    static const int16_t MIXG[4] = {0, 32767, 32767, 20000};
    const int16_t *p = t->p;
    c80_part_t *ps = c80_part(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, b1 = C80_WB(p[C80_W1]) & 3u, b2 = C80_WB(p[C80_W2]) & 3u, i = 0, sb, nsb;
    uint32_t pw = C80_PWM(p, m);
    uint32_t inc1 = m->inc, inc2, pa = v->ph[0], pb = v->ph[1], sn = (uint32_t)(ps->gs[0] | ps->gs[1] | ps->gs1[0] | ps->gs1[1]);
    int32_t bal = (v->s[2] = v->s[2] + clamp((p[C80_BAL] << 8) - v->s[2], -C80_BGL, C80_BGL)) >> 8;
    int32_t g1 = mulq15(clamp((127 - bal) * 520, 0, 32767), MIXG[b1]), g2 = mulq15(clamp(bal * 520, 0, 32767), MIXG[b2]);
    int32_t s1 = ps->gs[0] << 8, s2 = ps->gs[1] << 8, ds1 = (ps->gs1[0] - ps->gs[0]) * 8, ds2 = (ps->gs1[1] - ps->gs[1]) * 8;
    int32_t l1 = v->s[0], l2 = v->s[1], h1 = v->s[4], h2 = v->s[5];
    int32_t at0 = v->s[3], at = at0 + ((C80_TOUCH(t) << 8) - at0) / 138, lv, dlv;   /* (100 ms; / : it lands within half a step) */
    int32_t il = p[C80_IL] * 65536, al = p[C80_AL] * 65536, fe = v->s[6] >> 1, fa = v->s[6] & 1;
    int32_t key = je_key16(t, v) - 60 * 16, kv = (key * 299) >> 4, mv, cl, ch, cl0 = ps->cl[vi] - 1, ch0 = ps->ch[vi] - 1;
    int32_t kl = c80_k(ps->res), kh = c80_k(ps->resh);
    int32_t mix[CTL], sines[CTL], amp0 = m->amp0, da = m->amp1 - amp0, ax = 0;   /* (ax: dsp.c amp_at's ramp) */
#ifdef C80_SLOW
    int32_t w0 = ps->sw[vi], w1, sl = p[C80_SLOW];     /* layer II's swell over the block */
#endif
#ifdef C80_SLOW
    {
        if (w0 < 0) {                                  /* a note again: down first (~10 ms), then it swells from there */
            w0 = -w0, w1 = w0 - (w0 >> 2);
            ps->sw[vi] = w1 > 512 && sl ? -w1 : w1;
        } else {                                       /* (SLOW to 0 under a note: full in 6 ms) */
            w1 = w0 + (sl ? 23774 / (5 + sl * sl * 19 / 100) : 4096);
            ps->sw[vi] = w1 = w1 > 32768 ? 32768 : w1;
        }
        if (w0 < 32768 || w1 < 32768) {
            s2 = ((ps->gs[1] * w0) >> 15) << 8, ds2 = (((ps->gs1[1] * w1) >> 15) - ((ps->gs[1] * w0) >> 15)) * (256 >> CTL_LOG2);
        }
    }
#endif
    /* the filter envelope, a block on */
    if (!v->gate) {
        fe += mulq16(il - fe, ENV_EXP[C80_DR(p[C80_FR])]);
        fa = 0;
    } else if (fa) {                                   /* (a straight line, INITIAL LEVEL to ATTACK LEVEL in ATTACK) */
        int32_t d = al - il, st;
        d = d < 0 ? -d : d;
        d = d < 65536 ? 65536 : d;
        st = (int32_t)(((uint32_t)d >> 10) * (ENV_LIN[C80_AT(p[C80_FA])] >> 8) >> 6) + 1;
        fe += clamp(al - fe, -st, st);
        fa = fe != al;
    } else {
        fe -= mulq16(fe, ENV_EXP[C80_DR(p[C80_FD])]);
    }
    v->s[6] = fe * 2 | fa;
    v->s[3] = at;
    lv = VOICE_FS * 256 + at0 * 78;                    /* the level, + 3 dB at full touch */
    dlv = (at - at0) * 78 / (int32_t)CTL;
    inc2 = cents_inc(m->pitch16, p[C80_DET], m->fine);
    if (at) {                                          /* the touch: vibrato from the LFO, up to +-0.5 semitone */
        int32_t d = mulq15((t->lfo_val * (at >> 4)) >> 11, 960);
        inc1 += (uint32_t)((int32_t)(inc1 >> 15) * d);
        inc2 += (uint32_t)((int32_t)(inc2 >> 15) * d);
    }
    /* what moves both: the key (kv: as far as the note, 14.02 steps an octave); 3.08 to 1 the LFO and the host's, the
     * velocity (from 84, the middle of what the keys give), the touch */
    mv = C80_MV(t, v, m) + ((((int32_t)C80_VEL(t, v) - 84) * p[C80_VB] * 115) >> 6) + ((at * 5) >> 5);
#if JE_OLD_LAW
    if (p[C80_LAW] < 2)
        mv += key * 4, kv = 0;
#endif
    cl = clamp(je_cut_glide(&v->s[7], p[C80_BRI]) + kv + mv + (fe >> 8), 0, 127 << 8);
    ch = clamp(ps->hpf + kv + ((mv * 83) >> 8) + (((fe >> 8) * 120) >> 8), 0, 127 << 8);
    if (cl0 < 0)
        cl0 = cl, ch0 = ch;
    ps->cl[vi] = cl + 1;
    ps->ch[vi] = ch + 1;
    nsb = cl - cl0 > 48 || cl0 - cl > 48 || ch - ch0 > 48 || ch0 - ch > 48 ? 4u : 1u;   /* (no steps: every 8 samples) */
    for (i = 0; i < n; i++)
        mix[i] = sines[i] = 0;
#ifdef C80_SLOW
    if (g2 && (w0 < 32768 || w1 < 32768)) {            /* (swelling: layer II first, apart, its level ramped) */
        int32_t q = w0 << 8, dq = (w1 - w0) * (256 >> CTL_LOG2);
        c80_wave(mix, n, b2, pb, inc2, pw, g2);
        for (i = 0; i < n; i++, q += dq)
            mix[i] = mulq15(mix[i], q >> 8);
        g2 = 0;
    }
#endif
    if (g1)
        c80_wave(mix, n, b1, pa, inc1, pw, g1);
    if (g2)
        c80_wave(mix, n, b2, pb, inc2, pw, g2);
    if (sn) {
        c80_sine(sines, n, pa, inc1, s1, ds1);
        c80_sine(sines, n, pb, inc2, s2, ds2);
    }
    i = 0;
    for (sb = 1; sb <= nsb; sb++) {
        uint32_t end = n * sb / nsb;
        c80_f_t lp, hp;
        c80_coef(&hp, ch0 + (ch - ch0) * (int32_t)sb / (int32_t)nsb, kh);
        c80_coef(&lp, cl0 + (cl - cl0) * (int32_t)sb / (int32_t)nsb, kl);
        for (; i < end; i++) {
            int32_t s = mix[i] << 6, v1, v2, v3;       /* (half of it, << 7) */
            v3 = s - h2;                               /* the high-pass: the input less the band and the low */
            v1 = c80_mul(h1, hp.a1) + c80_mul(v3, hp.a2);
            v2 = h2 + c80_mul(v1, hp.g);
            h1 = 2 * v1 - h1;
            h2 = 2 * v2 - h2;
            s -= 2 * c80_mul(v1, kh) + v2;
            v3 = s - l2;
            v1 = c80_mul(l1, lp.a1) + c80_mul(v3, lp.a2);
            v2 = l2 + c80_mul(v1, lp.g);
            l1 = 2 * v1 - l1;
            l2 = 2 * v2 - l2;
            s = clamp((v2 >> 7) + (sines[i] >> 1), -62000, 62000);   /* (the sines, past the filters) */
            out[i] += mulq15(mulq15(s, amp0 + ((ax + ((ax >> 31) & (CTL - 1))) >> CTL_LOG2)), (lv += dlv) >> 8) * 2;
            ax += da;
        }
    }
    v->ph[0] = pa + inc1 * n;
    v->ph[1] = pb + inc2 * n;
    v->s[0] = l1;
    v->s[1] = l2;
    v->s[4] = h1;
    v->s[5] = h2;
}
