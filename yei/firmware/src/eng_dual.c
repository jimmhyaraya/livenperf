/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* DUAL (LIVEnPERF Yei Edition, 2026-12-18): J-C80's engine, engine 16 (core.h ENGI_DUAL), written for the Yei Edition.
 * Inspired by a classic 1977 eight-voice polysynth: every voice is two layers (I and II) of one oscillator each, mixed
 * into a 12 dB high-pass filter in series with a 12 dB resonant low-pass filter, with an initial-level transient on
 * the filter, touch (channel pressure) opening the filter and adding vibrato, and a sub-oscillator style LFO.
 *   WAV1  layer I's oscillator: SAW, PLS, SIN or a mix of them (S+P, S+SI, P+SI, ALL): bit 0 saw, 1 pulse, 2 sine of
 *         the value + 1. PLS's width: the track's SHP (LFO > SHP: PWM), moved by PW (P_ED_FX, as J-MINI / J-PRO)
 *   WAV2  layer II's, the same
 *   DET   layer II's detune against layer I, in cents (+-50: the chorus-like thickness of the two layers)
 *   BAL   the layers' balance: 0 layer I alone, 64 both at full level, 127 layer II alone
 *   BRI   BRILLIANCE: the low-pass filter's cutoff (the track's ENV > FLT, LFO > FLT and the touch move it)
 *   RES   the low-pass filter's resonance
 *   HPF   the high-pass filter's cutoff (0: off, no cost)
 *   IL    the filter envelope's INITIAL LEVEL: a signed offset of the cutoff at the note's start that decays to 0
 *         with the envelope's DEC time; the ATTACK LEVEL is the track's ENV > FLT (the ADSR to the filter)
 * The LFO is the track's (SIN TRI SAW SQR S&H; LFO > PITCH / FLT / AMP / SHP). The touch: channel pressure (t->at,
 * MIDI 0xD0; J-C80's SEQ held sets it full) up to ~+20 filter steps and up to +-0.5 semitone of vibrato from the LFO.
 * The pitch wheel bends as ever: a ribbon's slide.
 *
 * Approximated, for the CPU (one voice at most ~1x JUNO's heaviest on the host, tests/yei_engines_test.c): the two
 * layers share the filter settings, so one HPF + LPF pair filters their sum (with linear filters and the same
 * settings, the same sound as a pair per layer at half the cost); the filter envelope is the ADSR (ATTACK LEVEL)
 * plus the decaying INITIAL LEVEL, not a separate IL / AL / A / D / R envelope; one oscillator per layer (the
 * waves mixed in fixed proportions, not each with its own level).
 * That is the law of every sound saved before Yei 0.6.4 (C80_LAW 0), sample by sample. The factory's sounds since then play
 * by the original's service manual (C80_LAW 1 and 2, dual_hw_render; 2: the presets since the recordings below):
 *   - the sine goes past the filters, straight to the volume envelope, at a level of its own (C80_SIN)
 *   - the filters' own envelope: from INITIAL LEVEL (P_E7, below 0 as the original's) up to ATTACK LEVEL (P_ED_FLT) in
 *     C80_FA (1 ms .. 1 s), down to the knobs' cutoffs in C80_FD (its sustain is 0), and at the key-up to INITIAL LEVEL
 *     in C80_FR (both 10 ms .. 10 s). A knob's step moves the low-pass by one step, the high-pass by 0.47 (100K against 47K)
 *   - the key, the LFO, the matrix, the velocity and the touch move the low-pass 3.08 times as far as the high-pass (120K, 39K)
 *   - C80_LAW 2: the key moves both filters an octave an octave (the filter chip has the key's voltage as an input of its
 *     own, KV; the 120K and 39K above are the KEYBOARD CONTROL sliders', in the middle here). Measured on one CS-80's
 *     single notes, 1.2 .. 3 octaves apart: BRASS 2 0.8, BRASS 3 1.0, BASS 1.1, STRING 1 (its high-pass) 0.95.
 *     C80_LAW 1: 0.21 and 0.07
 *   - both filters resonate, Q 0.5 .. 5 (RES the two; C80_HR the high-pass's share more or less), and never oscillate
 *   - a hard key is brighter, a soft one darker, for the whole note (C80_VB; it takes the place of voice.c's accent); the
 *     touch adds level too (+ 3 dB) and comes in ~0.1 s (100K, 1 uF)
 * The ring modulator (dual_ring, both laws: C80_RM 0, off, before 0.6.4): a sine times the sum of the part's voices, its
 * speed moved by an attack / decay envelope that a phrase's first key starts. Its range is a guess: 0.5 .. 200 Hz.
 * Voice state: ph[0] layer I, ph[1] layer II; s[0] s[1] the low-pass integrators, s[4] s[5] the high-pass ones
 * (kept over a retrigger: .keep), s[6] the INITIAL LEVEL transient (Q24). C80_LAW 1: the integrators << 7, s[3] the touch
 * (Q8), s[6] the filter envelope (cutoff steps, Q16) << 1 | its attack. */

/* the rest of the sound: the retired DIGITAL's operator values, kept by every store (as eng_obx.c); 0.6.3's sounds all
 * have their defaults (0, C80_SIN 127) */
#define C80_LAW P_FM2_ATK              /* 0: a sound saved before 0.6.4, 1: by the service manual, 2: .. the filters follow the key */
#define C80_FA P_FM1_ATK               /* the filter envelope's ATTACK, DECAY, RELEASE */
#define C80_FD P_FM1_DEC
#define C80_FR P_FM1_REL
#define C80_HR P_FM1_SUS               /* the high-pass's RESONANCE against the low-pass's (64: as much) */
#define C80_SIN P_FM1_LEVEL            /* the sines' level */
#define C80_VB P_FM2_DEC               /* velocity > brilliance */
#define C80_RM P_FM2_REL               /* RING MODULATOR: how much of it (0: off), speed, depth, attack, decay */
#define C80_RS P_FM3_ATK
#define C80_RD P_FM3_DEC
#define C80_RA P_FM3_REL
#define C80_RE P_FM4_ATK

typedef struct {
    int32_t gs[2], gs1[2];             /* the sines' gains at the block's start and end (Q15) */
    int32_t res, resh, hpf;            /* the knobs' glides (Q8) */
    int32_t cl[NVOICE], ch[NVOICE];    /* the voices' cutoffs at the last block's end, + 1 (0: none) */
    int32_t re, rm, rm1;               /* the ring modulator's envelope (Q24), its share at the block's start and end */
    uint32_t rph, rinc;                /* .. its sine */
    uint8_t on, ratk;
} dual_part_t;
ENG_MEM_FITS("DUAL", sizeof(dual_part_t));
static inline dual_part_t *dual_part(const track_t *t)
{
    return (dual_part_t *)ENG_MEM(t >= &trk[0] && t < &trk[NPART] ? t - trk : 0);
}
static int32_t obx_g(int32_t cut);     /* eng_obx.c: tan(pi fc / FS), Q24, of the same cutoffs (30 Hz .. 16 kHz) */
static const char *const N_DUAL_W[] = {"SAW", "PLS", "S+P", "SIN", "S+SI", "P+SI", "ALL"};
#define DUAL_WB(x) (((uint32_t)(x) % 7u) + 1u)     /* WAV value -> its bits: 1 saw, 2 pulse, 4 sine */

/* s[6]: the INITIAL LEVEL transient, Q24, decaying; negative: ~ it, climbing to full in 4 blocks at most (2.9 ms): a note
 * again on a sounding voice moved the cutoff there at once, a click (a negative IL shut the filter, a big one opened it) */
#define DUAL_IL(s) ((s) < 0 ? ~(s) : (s))
static void dual_note_on(track_t *t, voice_t *v)
{
    uint32_t i, any = 0;
    for (i = 0; i < NVOICE; i++)
        any |= &t->v[i] != v && t->v[i].active ? 1u | (uint32_t)t->v[i].gate << 1 : 0u;
    if (!(any & 2u))
        dual_part(t)->ratk = 1;                        /* (a phrase's first key: the ring modulator's envelope) */
    if (!any && !v->env && !v->env_out)
        dual_part(t)->on = 0;                          /* (from silence: the glides start at the knobs, dual_block) */
    if (!v->env && !v->env_out) {
        v->ph[0] = 0;
        v->ph[1] = 0x40000000u;                        /* (a quarter turn apart: no cancelling at DET 0) */
        v->s[7] = t->p[P_E4] << 8;                     /* (Yei 0.2: BRI glides, eng_ladder.c yei_cut_glide) */
        v->s[2] = t->p[P_E3] << 8;                     /* (Yei 0.5, QA C-01: the balance glides, LAYER SWAP) */
        v->s[3] = t->at;                               /* (.. and TOUCH's pressure) */
    }
    v->s[0] = v->s[1] = v->s[4] = v->s[5] = 0;
    if (t->p[C80_LAW]) {
        if (v->env || v->env_out) {
            v->s[6] |= 1;                              /* the filter envelope's attack, from where it is */
        } else {
            v->s[3] = t->at << 8;
            v->s[6] = t->p[P_E7] * 131072 | 1;         /* .. from INITIAL LEVEL */
            dual_part(t)->cl[(uint32_t)(v - t->v) % NVOICE] = 0;
        }
        return;
    }
    v->s[6] = v->env || v->env_out ? ~DUAL_IL(v->s[6]) : 1 << 24;   /* the INITIAL LEVEL, from full (Q24); a voice */
}                                                      /* still sounding climbs to it (DUAL_IL) */

/* one layer's oscillator: its waves (bits b) summed, scaled so a mix peaks as a single wave would */
static inline int32_t dual_osc(uint32_t b, uint32_t ph, uint32_t inc, uint32_t pw, int32_t gs)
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

/* the filter envelope's knobs to the tables' times (1 ms .. 10 s): ATTACK 1 ms .. 1 s, DECAY and RELEASE 10 ms .. 10 s */
#define C80_AT(x) ((clamp(x, 0, 127) * 95 + 63) / 127)
#define C80_DR(x) (32 + C80_AT(x))

static void dual_hw_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m);
static void dual_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    static const int16_t MIXG[8] = {0, 32767, 32767, 20000, 32767, 20000, 20000, 14000};   /* by the bits */
    const int16_t *p = t->p;
    uint32_t b1 = DUAL_WB(p[P_E0]), b2 = DUAL_WB(p[P_E1]), i;
    uint32_t pw = 0x80000000u + (uint32_t)((ladder_shape(t, m) - (64 << 8)) * 32768);
    uint32_t inc1 = m->inc, inc2, pa = v->ph[0], pb = v->ph[1];
    int32_t bal = (v->s[2] = v->s[2] + clamp((p[P_E3] << 8) - v->s[2], -YEI_SWG, YEI_SWG)) >> 8, g1, g2, il = DUAL_IL(v->s[6]), cut, hpc = p[P_E6] << 8, at;
    int32_t l1 = v->s[0], l2 = v->s[1], h1 = v->s[4], h2 = v->s[5];
    tsvf_t lp, hp;
    if (p[C80_LAW]) {
        dual_hw_render(t, v, out, n, m);
        return;
    }
    at = v->s[3] = v->s[3] + clamp((int32_t)t->at - v->s[3], -8, 8);   /* (0.5: TOUCH on / off, ~12 ms, no jump) */
    g1 = mulq15(clamp((127 - bal) * 520, 0, 32767), MIXG[b1]);
    g2 = mulq15(clamp(bal * 520, 0, 32767), MIXG[b2]);
    inc2 = cents_inc(m->pitch16, p[P_E2], m->fine);
    if (at) {                                          /* the touch: vibrato from the LFO, up to +-0.5 semitone */
        int32_t d = mulq15((t->lfo_val * at) >> 7, 960);
        inc1 += (uint32_t)((int32_t)(inc1 >> 15) * d);
        inc2 += (uint32_t)((int32_t)(inc2 >> 15) * d);
    }
    cut = yei_cut_glide(&v->s[7], p[P_E4]) + m->cutoff + ((64 * (yei_key16(t, v) - 60 * 16)) >> 4) + (((il >> 9) * p[P_E7]) >> 7) + at * 40;
    tsvf_coef(&lp, cut, p[P_E5]);
    if (hpc) {
        hpc += (32 * (yei_key16(t, v) - 60 * 16)) >> 4;      /* (half the key tracking of the low-pass) */
        tsvf_coef_k(&hp, hpc, 5793);                    /* (k = 1.41: no peak) */
    }
    for (i = 0; i < n; i++) {
        int32_t s = (mulq15(dual_osc(b1, pa, inc1, pw, p[C80_SIN]), g1) + mulq15(dual_osc(b2, pb, inc2, pw, p[C80_SIN]), g2)) >> 1;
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
        v->s[6] = il - mulq16(il, ENV_EXP[p[C80_FD] ? C80_DR(p[C80_FD]) : p[P_DEC] & 127]);   /* the INITIAL LEVEL */
}                                                      /* decays with DEC's time (F-DECAY turned: its own) */

/* ---- by the service manual (C80_LAW 1, 2) ---- */
/* a layer's gains: its saw and pulse into the filters, its sine past them (3 Vpp against the saw's 3.5) */
#define C80_SGN 28086

/* once a block, before the part's voices: the knobs' glides and the ring modulator's envelope */
static void dual_block(track_t *t)
{
    dual_part_t *ps = dual_part(t);
    const int16_t *p = t->p;
    int32_t bal = p[P_E3], x, k;
    int32_t rh = clamp(p[P_E5] + p[C80_HR] - 64, 0, clamp(p[P_E6] * 8, 0, 127)) << 8;   /* (HPF at the bottom, 30 Hz: no */
                                                       /* peak there, a bass note's fundamental five times as loud) */
    if (!ps->on) {
        ps->res = p[P_E5] << 8;
        ps->resh = rh;
        ps->hpf = p[P_E6] << 8;
        ps->rm1 = p[C80_RM] * 258;
    }
    ps->res += clamp((p[P_E5] << 8) - ps->res, -YEI_SWG, YEI_SWG);
    ps->resh += clamp(rh - ps->resh, -YEI_SWG, YEI_SWG);
    ps->hpf += clamp((p[P_E6] << 8) - ps->hpf, -YEI_CGL, YEI_CGL);
    for (k = 0; k < 2; k++) {
        x = DUAL_WB(p[P_E0 + k]) & 4u ? mulq15(clamp((k ? bal : 127 - bal) * 520, 0, 32767), mulq15(p[C80_SIN] * 258, C80_SGN)) : 0;
        ps->gs[k] = ps->on ? ps->gs1[k] : x;
        ps->gs1[k] = ps->gs[k] + clamp(x - ps->gs[k], -1024, 1024);
    }
    ps->on = 1;
    /* the ring modulator: 0.5 .. 200 Hz (a guess: the manual gives no range), 13.07 sixteenths of a semitone a step;
     * its envelope lifts the speed by DEPTH */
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

/* the ring modulator on the part's voices summed (voice.c track_render, after them): out, and side, SPREAD's left ones */
static void dual_ring(track_t *t, int32_t *out, int32_t *side, uint32_t n)
{
    dual_part_t *ps = dual_part(t);
    uint32_t i;
    if (!(ps->rm | ps->rm1))
        return;
    for (i = 0; i < n; i++) {
        int32_t w = ps->rm + (((ps->rm1 - ps->rm) * (int32_t)i) >> CTL_LOG2);
        int32_t c = mulq15(sine_i(ps->rph) - 32767, w);        /* x + w (x sin - x), to the last bit (QA Y64-04) */
        ps->rph += ps->rinc;
        out[i] += (int32_t)(((int64_t)out[i] * c) >> 15);
        if (side)
            side[i] += (int32_t)(((int64_t)side[i] * c) >> 15);
    }
}

/* a resonance 0 .. 127 << 8 as the damping 1 / Q, Q15 halved: Q 0.5 .. 5, exponential (10 V: 0.5, 0 V: 5) */
static int32_t dual_k(int32_t r)
{
    static const uint16_t K[9] = {65535, 49144, 36854, 27636, 20724, 15541, 11654, 8739, 6554};
    int32_t i = r / 4064, f = r - i * 4064;
    return i >= 8 ? K[8] : K[i] + (K[i + 1] - K[i]) * f / 4064;
}
typedef struct { uint32_t a1, a2, g, sh; } dual_f_t;   /* Q16; g / 4 with sh 2 from g = 1 up */
static inline void dual_coef(dual_f_t *c, int32_t cut, int32_t k)
{
    uint32_t g = (uint32_t)obx_g(cut) >> 8, den = 65536u + (((g >> 2) * ((g + 2u * (uint32_t)k) >> 2)) >> 12);
    c->a1 = 0xFFFFFFFFu / den;
    c->a2 = (c->a1 * g) >> 16;
    c->sh = g > 65535u ? 2u : 0u;
    c->g = g >> c->sh;
}

/* n samples of a layer's saw and pulse (bits b, as dual_osc) times g onto s; .. and of its sine, its gain g (Q8) ramped.
 * Each in a loop of its own: the choice of waves once a block, few values alive in each */
static void dual_wave(int32_t *s, uint32_t n, uint32_t b, uint32_t ph, uint32_t inc, uint32_t pw, int32_t g)
{
    const int32_t *e = s + n;
    if (b == 1u) {
        for (; s < e; ph += inc)
            *s++ += mulq15(yei_saw(ph, inc), g);
    } else if (b) {
        for (b &= 1u; s < e; ph += inc) {
            int32_t a = yei_saw(ph, inc), x = (a - yei_saw(ph + pw, inc)) >> 1;
            *s++ += mulq15(b ? a + x : x, g);
        }
    }
}
static void dual_sine(int32_t *s, uint32_t n, uint32_t ph, uint32_t inc, int32_t g, int32_t dg)
{
    const int32_t *e = s + n;
    if (g | dg)
        for (; s < e; ph += inc)
            *s++ += mulq15(sine_i(ph), (g += dg) >> 8);
}

static void dual_hw_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    static const int16_t MIXG[4] = {0, 32767, 32767, 20000};
    const int16_t *p = t->p;
    dual_part_t *ps = dual_part(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, b1 = DUAL_WB(p[P_E0]), b2 = DUAL_WB(p[P_E1]), i = 0, sb, nsb;
    uint32_t pw = 0x80000000u + (uint32_t)((ladder_shape(t, m) - (64 << 8)) * 32768);
    uint32_t inc1 = m->inc, inc2, pa = v->ph[0], pb = v->ph[1], sn = (uint32_t)(ps->gs[0] | ps->gs[1] | ps->gs1[0] | ps->gs1[1]);
    int32_t bal = (v->s[2] = v->s[2] + clamp((p[P_E3] << 8) - v->s[2], -YEI_SWG, YEI_SWG)) >> 8;
    int32_t g1 = mulq15(clamp((127 - bal) * 520, 0, 32767), MIXG[b1 & 3u]), g2 = mulq15(clamp(bal * 520, 0, 32767), MIXG[b2 & 3u]);
    int32_t s1 = ps->gs[0] << 8, s2 = ps->gs[1] << 8, ds1 = (ps->gs1[0] - ps->gs[0]) * 8, ds2 = (ps->gs1[1] - ps->gs[1]) * 8;
    int32_t l1 = v->s[0], l2 = v->s[1], h1 = v->s[4], h2 = v->s[5];
    int32_t at0 = v->s[3], at = at0 + ((t->at << 8) - at0) / 138, lv, dlv;   /* (100 ms; / : it lands within half a step) */
    int32_t il = p[P_E7] * 65536, al = p[P_ED_FLT] * 65536, fe = v->s[6] >> 1, fa = v->s[6] & 1;
    int32_t key = yei_key16(t, v) - 60 * 16, kv = p[C80_LAW] > 1 ? (key * 299) >> 4 : 0;
    int32_t mv, vel = v->vel, cl, ch, cl0 = ps->cl[vi] - 1, ch0 = ps->ch[vi] - 1;
    int32_t kl = dual_k(ps->res), kh = dual_k(ps->resh);
    int32_t mix[CTL], sines[CTL], amp0 = m->amp0, da = m->amp1 - amp0, ax = 0;   /* (ax: dsp.c amp_at's ramp) */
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
    inc2 = cents_inc(m->pitch16, p[P_E2], m->fine);
    if (at) {                                          /* the touch: vibrato from the LFO, up to +-0.5 semitone */
        int32_t d = mulq15((t->lfo_val * (at >> 4)) >> 11, 960);
        inc1 += (uint32_t)((int32_t)(inc1 >> 15) * d);
        inc2 += (uint32_t)((int32_t)(inc2 >> 15) * d);
    }
    /* what moves both: the key (C80_LAW 2: kv, as far as the note, 14.02 steps an octave); 3.08 to 1 the LFO and the
     * matrix (m->cutoff, less voice.c's envelope and accent), C80_LAW 1's key, the velocity (from 84, the
     * middle of what the keys give; UNISON's is a share of it) and the touch */
    mv = m->cutoff - ((m->envq15 * p[P_ED_FLT]) >> 7) - (vel > 100 ? (m->envq15 * ((vel - 100) * 8) / 9) >> 7 : 0);
    if (p[P_VOICE] == V_UNISON)
        vel = clamp(vel * 100 / 36, 1, 127);
    mv += (p[C80_LAW] > 1 ? 0 : key * 4) + (((vel - 84) * p[C80_VB] * 115) >> 6) + ((at * 5) >> 5);
    cl = clamp(yei_cut_glide(&v->s[7], p[P_E4]) + kv + mv + (fe >> 8), 0, 127 << 8);
    ch = clamp(ps->hpf + kv + ((mv * 83) >> 8) + (((fe >> 8) * 120) >> 8), 0, 127 << 8);
    if (cl0 < 0)
        cl0 = cl, ch0 = ch;
    ps->cl[vi] = cl + 1;
    ps->ch[vi] = ch + 1;
    nsb = cl - cl0 > 48 || cl0 - cl > 48 || ch - ch0 > 48 || ch0 - ch > 48 ? 4u : 1u;   /* (no steps: every 8 samples) */
    for (i = 0; i < n; i++)
        mix[i] = sines[i] = 0;
    if (g1)
        dual_wave(mix, n, b1 & 3u, pa, inc1, pw, g1);
    if (g2)
        dual_wave(mix, n, b2 & 3u, pb, inc2, pw, g2);
    if (sn) {
        dual_sine(sines, n, pa, inc1, s1, ds1);
        dual_sine(sines, n, pb, inc2, s2, ds2);
    }
    i = 0;
    for (sb = 1; sb <= nsb; sb++) {
        uint32_t end = n * sb / nsb;
        dual_f_t lp, hp;
        dual_coef(&hp, ch0 + (ch - ch0) * (int32_t)sb / (int32_t)nsb, kh);
        dual_coef(&lp, cl0 + (cl - cl0) * (int32_t)sb / (int32_t)nsb, kl);
        for (; i < end; i++) {
            int32_t s = mix[i] << 6, v1, v2, v3;       /* (half of it, << 7) */
            v3 = s - h2;                               /* the high-pass: the input less the band and the low */
            v1 = mulq16(h1, hp.a1) + mulq16(v3, hp.a2);
            v2 = h2 + mulq16(v1 * (1 << hp.sh), hp.g);
            h1 = 2 * v1 - h1;
            h2 = 2 * v2 - h2;
            s -= 2 * mulq16(v1, (uint32_t)kh) + v2;
            v3 = s - l2;
            v1 = mulq16(l1, lp.a1) + mulq16(v3, lp.a2);
            v2 = l2 + mulq16(v1 * (1 << lp.sh), lp.g);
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


static const preset_t DUAL_PRESETS[] = {
    /* name, {WAV1, WAV2, DET, BAL, BRI, RES, HPF, INITIAL LEVEL}, {A D S R} of the volume, ATTACK LEVEL, mono, FX
     * (0.6.4: set again for the original's filters and envelope, the rest of each in DUAL_Y; the filters are given for the
     * key C4, the basses' for A0 .. A1: C80_LAW 2)
     * bank 1: brass, leads, bass */
    {"Dual Brass", {0, 0, 7, 64, 70, 26, 6, -30}, {30, 84, 112, 64}, 22, 0, FX(0, 20, 16, 48)},
    {"Brass Swell", {0, 2, 9, 64, 64, 30, 8, -40}, {50, 100, 116, 82}, 26, 0, FX(0, 24, 20, 60)},
    {"Soft Horns", {0, 4, 5, 60, 58, 14, 10, -26}, {34, 90, 110, 66}, 16, 0, FX(0, 20, 16, 56)},
    {"Bright Stab", {0, 2, 11, 64, 62, 34, 14, -10}, {0, 66, 60, 40}, 40, 0, FX(0, 10, 20, 40)},
    {"Touch Lead", {0, 1, 6, 64, 66, 36, 4, -16}, {4, 80, 116, 44}, 18, 1, FX(0, 10, 30, 40)},
    {"Sine Lead", {3, 4, 4, 48, 54, 14, 0, 0}, {6, 80, 120, 40}, 8, 1, FX(0, 20, 34, 44)},
    {"Glide Lead", {2, 0, 12, 64, 70, 42, 8, -12}, {2, 76, 110, 40}, 34, 1, FX(0, 10, 30, 36)},
    {"Fat Bass", {0, 1, 8, 64, 71, 36, 0, 0}, {0, 64, 90, 24}, 50, 1, FX(0, 0, 0, 8)},
    /* bank 2: strings, pads, choirs, sweeps */
    {"Dual String", {0, 0, 14, 64, 66, 10, 30, -14}, {56, 90, 120, 76}, 6, 0, FX(0, 40, 16, 64)},
    {"Slow String", {1, 0, 12, 64, 62, 12, 26, -24}, {84, 100, 122, 90}, 8, 0, FX(0, 40, 20, 70)},
    {"Warm Pad", {2, 4, 10, 64, 54, 16, 4, -20}, {68, 100, 118, 88}, 8, 0, FX(0, 36, 20, 68)},
    {"Glass Pad", {3, 1, 9, 72, 76, 40, 40, -10}, {60, 96, 112, 90}, 16, 0, FX(0, 30, 30, 70)},
    {"Air Choir", {5, 3, 6, 64, 50, 70, 44, -6}, {70, 100, 118, 84}, 6, 0, FX(0, 40, 16, 72)},
    {"Dark Sweep", {0, 2, 16, 64, 36, 80, 4, -10}, {40, 118, 110, 96}, 44, 0, FX(0, 30, 30, 70)},
    {"Rising Tide", {2, 0, 10, 64, 56, 76, 8, -50}, {90, 118, 124, 100}, 14, 0, FX(0, 30, 30, 72)},
    {"PWM Ens.", {1, 1, 8, 64, 64, 14, 20, -12}, {50, 90, 120, 80}, 5, 0, FX(0, 36, 16, 62)},
    /* bank 3: bells, keys, plucks, bass, init */
    {"Tine Bells", {3, 4, 50, 64, 84, 16, 30, 0}, {0, 96, 0, 92}, 20, 0, FX(0, 20, 30, 64)},
    {"Chime Keys", {5, 3, 31, 56, 70, 26, 20, 0}, {0, 88, 20, 70}, 32, 0, FX(0, 20, 24, 56)},
    {"Dual Piano", {4, 3, 8, 50, 58, 14, 12, 0}, {0, 90, 30, 60}, 38, 0, FX(0, 30, 16, 44)},
    {"Touch Clav", {1, 0, 4, 64, 68, 40, 40, 0}, {0, 70, 30, 24}, 50, 0, FX(0, 10, 10, 30)},
    {"Pluck Harp", {0, 3, 7, 60, 52, 28, 12, 0}, {0, 84, 0, 80}, 48, 0, FX(0, 20, 24, 60)},
    {"Deep Bass", {0, 3, 6, 56, 63, 26, 0, 0}, {0, 70, 100, 28}, 42, 1, FX(0, 0, 0, 6)},
    {"Wah Bass", {1, 0, 10, 64, 63, 86, 0, -20}, {0, 72, 90, 28}, 56, 1, FX(0, 0, 0, 6)},
    {"Init", {0, 0, 7, 64, 70, 10, 0, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
};
/* (0.6.4) by the service manual: the filter envelope's ATTACK (1 ms x 1000^(v/127)), DECAY and RELEASE (10 ms x ..), the
 * high-pass's resonance against RES (64: as much), the sines' level, velocity > brilliance; no ring modulator (pad 1's) */
typedef struct { uint8_t fa, fd, fr, hr, sin, vb; } dual_y_t;
static const dual_y_t DUAL_Y[NELEM(DUAL_PRESETS)] = {
    {78, 88, 72, 44, 100, 50},                                    /* DUAL BRASS: 70 ms, 1.2 s */
    {114, 100, 84, 44, 100, 40},                                  /* BRASS SWELL: 0.5 s, 2.3 s */
    {82, 84, 72, 50, 80, 45},                                     /* SOFT HORNS */
    {20, 62, 50, 50, 100, 60},                                    /* BRIGHT STAB */
    {50, 84, 60, 44, 100, 60},                                    /* TOUCH LEAD */
    {40, 80, 60, 64, 110, 40},                                    /* SINE LEAD */
    {30, 80, 60, 44, 100, 50},                                    /* GLIDE LEAD */
    {0, 66, 40, 34, 100, 50},                                     /* FAT BASS */
    {96, 100, 84, 64, 100, 25},                                   /* DUAL STRING: 0.19 s */
    {114, 104, 94, 64, 100, 25},                                  /* SLOW STRING */
    {112, 106, 92, 60, 80, 30},                                   /* WARM PAD */
    {90, 96, 92, 84, 90, 30},                                     /* GLASS PAD */
    {100, 100, 90, 40, 60, 20},                                   /* AIR CHOIR */
    {122, 118, 104, 10, 100, 30},                                 /* DARK SWEEP: 0.8 s, 6 s */
    {127, 112, 104, 10, 100, 30},                                 /* RISING TIDE: 1 s */
    {92, 96, 84, 64, 100, 25},                                    /* PWM ENSEMBLE */
    {0, 90, 96, 64, 100, 50},                                     /* TINE BELLS */
    {0, 80, 74, 60, 100, 50},                                     /* CHIME KEYS */
    {0, 78, 66, 60, 90, 60},                                      /* DUAL PIANO */
    {0, 58, 40, 70, 100, 60},                                     /* TOUCH CLAV */
    {0, 66, 84, 60, 90, 50},                                      /* PLUCK HARP */
    {0, 68, 44, 50, 110, 50},                                     /* DEEP BASS */
    {56, 68, 44, 10, 100, 50},                                    /* WAH BASS */
    {0, 70, 60, 64, 127, 0},                                      /* INIT */
};
static void dual_preset_y(int16_t *p, uint32_t pi)     /* engines.c yei_preset_x, after DUAL_X */
{
    const dual_y_t *y = &DUAL_Y[pi % NELEM(DUAL_Y)];
    p[C80_LAW] = 2;
    p[C80_FA] = y->fa;
    p[C80_FD] = y->fd;
    p[C80_FR] = y->fr;
    p[C80_HR] = y->hr;
    p[C80_SIN] = y->sin;
    p[C80_VB] = y->vb;
}
#define DUAL_LV(trim) P_LEVEL + 1, 104 + (trim)
#define DUAL_GL(g) P_GLIDE + 1, (g)      /* ms an octave (voice.c gl_rate): 36 51, 40 62, 72 261 */
#define DUAL_VIB(d, r) P_LD_PIT + 1, (d), P_LRATE + 1, (r)
/* the rest of each preset (engines.c yei_preset_x): up to four (track parameter id + 1, value) pairs */
static const yei_px_t DUAL_X[NELEM(DUAL_PRESETS)] = {
    {{DUAL_LV(-34)}},                                             /* DUAL BRASS */
    {{DUAL_VIB(1, 80), DUAL_LV(-37)}},                            /* BRASS SWELL */
    {{DUAL_LV(-27)}},                                             /* SOFT HORNS */
    {{DUAL_LV(-28)}},                                             /* BRIGHT STAB */
    {{DUAL_GL(40), DUAL_LV(-30)}},                                /* TOUCH LEAD */
    {{DUAL_VIB(2, 84), DUAL_GL(36), DUAL_LV(-30)}},               /* SINE LEAD */
    {{DUAL_GL(72), DUAL_LV(-30)}},                                /* GLIDE LEAD */
    {{P_TRANS + 1, -12, DUAL_LV(-22)}},                           /* FAT BASS */
    {{P_LD_SHP + 1, 20, DUAL_LV(-34)}},                           /* DUAL STRING */
    {{P_LD_SHP + 1, 24, DUAL_VIB(1, 76), DUAL_LV(-34)}},          /* SLOW STRING */
    {{DUAL_LV(-29)}},                                             /* WARM PAD */
    {{DUAL_LV(-37)}},                                             /* GLASS PAD */
    {{DUAL_VIB(1, 70), DUAL_LV(-33)}},                            /* AIR CHOIR */
    {{P_LD_FLT + 1, 10, P_LRATE + 1, 30, DUAL_LV(-42)}},          /* DARK SWEEP */
    {{DUAL_LV(-42)}},                                             /* RISING TIDE */
    {{P_LD_SHP + 1, 40, P_LRATE + 1, 60, DUAL_LV(-32)}},          /* PWM ENSEMBLE */
    {{DUAL_LV(-26)}},                                             /* TINE BELLS */
    {{DUAL_LV(-20)}},                                             /* CHIME KEYS */
    {{DUAL_LV(-23)}},                                             /* DUAL PIANO */
    {{DUAL_LV(-19)}},                                             /* TOUCH CLAV */
    {{DUAL_LV(-24)}},                                             /* PLUCK HARP */
    {{P_TRANS + 1, -24, DUAL_LV(-24)}},                           /* DEEP BASS */
    {{P_TRANS + 1, -24, P_LWAVE + 1, 4, DUAL_LV(-26)}},           /* WAH BASS */
    {{DUAL_LV(-35)}},                                             /* INIT */
};
#undef DUAL_LV
#undef DUAL_GL
#undef DUAL_VIB

static const engine_t ENG_DUAL = {
    .name = "DUAL",
    .page_title = {"LAYERS", "FILTER"},
    .edit = {
        {"WAV1", F_ENUM, 0, 6, 0, N_DUAL_W, 0},
        {"WAV2", F_ENUM, 0, 6, 0, N_DUAL_W, 0},
        {"DET", F_INT, -50, 50, 7, 0, "ct"},
        {"BAL", F_PCT, 0, 127, 64, 0, 0},
        {"BRI", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 20, 0, 0},
        {"HPF", F_CUTOFF, 0, 127, 0, 0, 0},
        {"IL", F_BIPCT, -64, 63, 0, 0, 0},
    },
    .presets = DUAL_PRESETS,
    .npresets = NELEM(DUAL_PRESETS),
    .knob = {P_E4, P_E5, P_E3, P_E2},
    .poly = 8,                     /* eight voices (tests/yei_engines_test.c: a voice <= JUNO's heaviest) */
    .keep = 0x33u,                 /* the filters' integrators over a retrigger */
    .mem = sizeof(dual_part_t),
    .block = dual_block,
    .note_on = dual_note_on,
    .render = dual_render,
};
