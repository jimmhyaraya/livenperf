/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya
 * The voice (dco_note_on, dco_render, dco_amp): Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab), from Jr-106's
 * eng_juno.c; derived from Ultramaster KR-106 (GPL-3.0), Copyright (C) Karl LaRocca, David Mansfield */
/* DCO (LIVEnPERF 1.1, Jim 2026-12-11: the classic engines): the early-80s six-voice polysynth's sound. Since after
 * 1.2.3 (Jim 2026-12-13) its voice is Jr-106's (github.com/fabiolopesmusic/Jr-106, eng_juno.c, GPL-3.0-only,
 * Copyright (C) 2026 Fabio Lopes Music; its constants and curves from Ultramaster's KR-106, GPL-3.0, Karl LaRocca and
 * David Mansfield: dco_tables.h), adapted to LIVEnPERF's eight parameters (the same as 1.1's: a stored DCO sound loads
 * as it was), the chorus on the part after its voices (eng_bbd.c bbd_juno, engine_t.post):
 *   PLS   the pulse: 0 off, 1..127 on (+3.4 dB over the saw, as the 106), its width from 50 % to ~6 % (plus SHP)
 *   SAW   the saw's level; SUB the square an octave down and NOIS the noise, through the 106's slider curves
 *   HPF   the 106's four positions: 0 a bass boost (a shelf), 1 flat, 2 ~236 Hz, 3 ~754 Hz
 *   CUT   the VCF's FREQ through the 106's DAC curve (ENV, LFO and the keys added in slider steps, the keys at half
 *         KYBD, as Jr-106's default); RES its resonance, the 106's curve (self-oscillates from ~120)
 *   CHOR  OFF, I, II, I+II
 * The VCF: the KR-106's 4-pole TPT cascade with its feedback solved with no delay, through the BA662's tanh; the VCA:
 * the ADSR through the 106's measured curve (dco_amp); its chorus (juno_chorus.c) as eng_bbd.c bbd_juno, stereo by the part's side channel. Not
 * taken from Jr-106: the Juno-60 mode, GATE, the KYBD slider, its fx.c chorus and its changes to voice.c
 * (m->cutoff here is LIVEnPERF's, also in slider steps).
 * Voice state (Jr-106's): s[0] s[1] s[4] s[5] the 4 integrators, s[6] the HPF (s[3] its remainder), s[2] the noise,
 * ph[1] the sub, ph[2] the FREQ slider's glide. */
#include "dco_tables.h"
static const char *const N_DCO_HPF[] = {"0", "1", "2", "3"};
static const char *const N_DCO_CH[] = {"OFF", "I", "II", "I+II"};

#define DCO_CGL 64                                    /* the FREQ glide: q8 a block (32 samples) */
#define DCO_KYBD 64                                   /* the keys' share of the cutoff (Jr-106's KYBD default) */

static void dco_note_on(track_t *t, voice_t *v)
{
    if (!v->env && !v->env_out) {                     /* a fresh voice (a retrigger keeps its filter, as the 106) */
        v->ph[0] = 0;
        v->s[0] = v->s[1] = v->s[3] = v->s[4] = v->s[5] = v->s[6] = 0;
    }
    v->ph[1] = v->ph[0] >> 1;                         /* sub: half the DCO's phase (a flip-flop) */
    v->ph[2] = (uint32_t)(clamp(t->p[P_E5], 0, 127) << 8);   /* the FREQ glide starts at the knob */
    /* self-oscillating: a nudge to start from (the 106's filter runs between notes) */
    if (!(v->s[0] | v->s[1] | v->s[4] | v->s[5]) && JUNO_K106[clamp(t->p[P_E6], 0, 127)] > 16384)
        v->s[5] = 13107;                              /* 0.05 (Q18) */
    if (!v->s[2])
        v->s[2] = 0x2468ACE + (int32_t)v->age;        /* noise */
}

/* n / d in Q24 (n < d < 2^24) by 32-bit long division, 8 bits a step: no 64-bit division here (Jr-106) */
static inline int64_t dco_div24(uint32_t n, uint32_t d)
{
    uint32_t q = (n << 8) / d, rm = (n << 8) % d;
    q = q << 8 | (rm << 8) / d;
    rm = (rm << 8) % d;
    return (int64_t)(q << 8 | (rm << 8) / d);
}

/* one TPT one-pole stage (Jr-106): y = s + g1 (x - s), s = 2y - s; g1 Q24; rounded with dither (at a low cutoff a
 * fixed rounding swallowed small signals and the self-oscillation never started) */
#define DSTAGE(x, st, y, d) do { int32_t vv_ = (int32_t)(((int64_t)((x) - (st)) * g1 + (int64_t)(d)) >> 24); \
                                 (y) = vv_ + (st); (st) = (y) + vv_; } while (0)
#define DKR_IN 4915                 /* our oscillator units (a saw's peak 32768) to the KR-106's, x 0.6, Q13 (>> 10: Q18) */
#define DKR_DIRECT 4653             /* the direct input path: 0.142, Q15 */
#define DKR_RATIO 2130              /* the input at the BA662's +IN relative to the feedback: 0.065, Q15 */
#define DKR_OUT 12015               /* the output, Q12 */

static void dco_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t i, hpf = (uint32_t)p[P_E4] & 3u;
    int32_t ls = clamp(p[P_E1], 0, 127) * 258, on_pls = p[P_E0] > 0;
    int32_t sub = JUNO_SUBG[clamp(p[P_E2], 0, 127)] >> 2, nz = JUNO_NZG[clamp(p[P_E3], 0, 127)] >> 2;
    int32_t res = clamp(p[P_E6], 0, 127), cb = (int32_t)v->ph[2], cs, cut, k, kfb, ikfb, ha, nl;
    uint32_t pw = 0x80000000u - (uint32_t)(on_pls ? p[P_E0] - 1 : 0) * 0x00E60000u +
                  (uint32_t)((m->shape - (64 << 8)) << 15);
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], inc = m->inc, inc2 = m->inc >> 1, ci;
    int32_t s0 = v->s[0], s1 = v->s[1], s2 = v->s[4], s3 = v->s[5], hl = v->s[6], he = v->s[3], nst = v->s[2];
    int64_t gq, g1, g2, G, inv;
    /* the cutoff as the 106 makes it: the knob (gliding: its steps become a sweep), ENV / LFO and the keys added in
     * slider steps (q8), then the DAC curve; the keys by the key (RANGE, P_TRANS, does not move the filter) */
    cb += clamp((clamp(p[P_E5], 0, 127) << 8) - cb, -DCO_CGL, DCO_CGL);
    v->ph[2] = (uint32_t)cb;
    cs = clamp(cb + m->cutoff + ((DCO_KYBD * (v->pitch16 - p[P_TRANS] * 16 - 60 * 16) * 3) >> 5), 0, (127 << 8) - 1);
    cut = JUNO_CUT[cs >> 8] + (((JUNO_CUT[(cs >> 8) + 1] - JUNO_CUT[cs >> 8]) * (cs & 255)) >> 8);
    /* the block's coefficients, as the KR-106's UpdateCoeffs: g = tan(pi fc / FS) x the peak-pull compensation */
    cut = clamp(cut, -20480, (127 << 8) - 1);
    ci = (uint32_t)(cut + 20480) >> 8;
    gq = JUNO_GQ20[ci] + ((((int64_t)JUNO_GQ20[ci + 1] - JUNO_GQ20[ci]) * ((cut + 20480) & 255)) >> 8);
    k = JUNO_K106[res];                                /* Q12, 0 .. 4.4 */
    if (gq > 2058000)                                  /* a peak near Nyquist folds: k fades out (0.35 .. 0.45 FS) */
        k = gq >= 6620000 ? 0 : k * (int32_t)((6620000 - gq) >> 8) / 17820;
    gq = (gq * JUNO_PULL106[res]) >> 12;
    if (gq > (10 << 20))
        gq = 10 << 20;
    g1 = dco_div24((uint32_t)gq, (uint32_t)((1 << 20) + gq));   /* g / (1 + g), Q24 */
    g2 = (g1 * g1) >> 24;
    G = (g2 * g2) >> 24;                               /* g1^4 */
    inv = 0xFFFFFFFFu / (uint32_t)(65536 + ((k * G) >> 20));   /* 1 / (1 + k G), Q16 */
    kfb = (clamp(k - 10240, 1229, 4096) * 17203) >> 12;   /* the BA662's feedback scale, Q12 */
    ikfb = (int32_t)((1u << 24) / (uint32_t)kfb);
    ha = hpf == 2u ? 1085 : hpf == 3u ? 3337 : hpf == 0u ? 275 : 0;   /* HPF / shelf, Q15 */
    {   /* the filter's own noise: 0.01 when quiet (a patch with the resonance up sings on its own), less as it fills */
        int64_t e = (int64_t)(s0 < 0 ? -s0 : s0) + (s1 < 0 ? -s1 : s1) + (s2 < 0 ? -s2 : s2) + (s3 < 0 ? -s3 : s3) +
                    (ls || on_pls || sub || nz ? 157286 : 0);
        nl = (int32_t)(687080u / (262u + (uint32_t)(e > 0x3FFFFFFF ? 0x3FFFFFFF : e)));
    }
    for (i = 0; i < n; i++) {
        int32_t x = 0, S, d, o, u, y0, y1, y2, y3, y;
        uint32_t dth = noise32(&nst);
        if (ls)
            x += mulq15(osc_saw(ph0, inc), ls);
        if (on_pls)
            x += (osc_pulse(ph0, inc, pw) * 53084) >> 15;  /* +3.4 dB over the saw, as the 106 */
        if (sub)
            x += (osc_pulse(ph1, inc2, 0x80000000u) * sub) >> 13;
        if (nz)
            x += (((int32_t)(dth >> 17) - 16384) * nz) >> 13;
        ph0 += inc;
        ph1 += inc2;
        x = (clamp(x, -400000, 400000) * DKR_IN) >> 10;   /* the KR's units, Q18 */
        x += (((int32_t)(dth >> 16) - 32768) * nl) >> 15;
        /* the cascade's output with no input (the zero-delay predictor), with the last stage's (1 - g1) */
        S = s3 + (int32_t)((g1 * (s2 + (int32_t)((g1 * (s1 + (int32_t)((g1 * s0) >> 24))) >> 24))) >> 24);
        S = (int32_t)(((int64_t)S * ((1 << 24) - g1)) >> 24);
        /* the BA662: the input and the filter's output share the differential pair, its tanh */
        d = clamp((((x >> 3) * DKR_RATIO) >> 12) - S, -960000, 960000);
        o = (softclip(((d >> 3) * kfb) >> 12) * ikfb) >> 9;
        u = (int32_t)(((int64_t)((((x >> 3) * DKR_DIRECT) >> 12) + ((k * (o >> 3)) >> 9)) * inv) >> 16);
        DSTAGE(u, s0, y0, dth & 0xFFFFFFu);
        DSTAGE(y0, s1, y1, (dth >> 2) & 0xFFFFFFu);
        DSTAGE(y1, s2, y2, (dth >> 4) & 0xFFFFFFu);
        DSTAGE(y2, s3, y3, (dth >> 8) & 0xFFFFFFu);
        y = ((y3 >> 3) * (DKR_OUT >> 2)) >> 10;        /* Q18 to our units / 4 */
        if (ha) {                                      /* the 106's HPF (the step's remainder kept: no dead zone) */
            int32_t e = (y - hl) * ha + he;
            hl += e >> 15;
            he = e & 32767;
            y = hpf ? y - hl : y + ((hl * 1925) >> 10);   /* 0: + 1.88 x the bass (+9 dB) */
        }
        y = clamp(y, -65535, 65535);
        out[i] += mulq15(mulq15(y, amp_at(m, i)), VOICE_FS) << 2;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[0] = s0;
    v->s[1] = s1;
    v->s[4] = s2;
    v->s[5] = s3;
    v->s[6] = hl;
    v->s[3] = he;
    v->s[2] = nst;
}
#undef DSTAGE

/* the VCA: the ADSR through the 106's measured curve (KR-106 kVCATableHW): tails fall as the 106's */
static int32_t dco_amp(track_t *t, voice_t *v, int32_t adsr)
{
    int32_t i, f;
    (void)t, (void)v;
    adsr = clamp(adsr, 0, 32767);
    i = adsr >> 8;
    f = adsr & 255;
    return JUNO_VCA106[i] + (((JUNO_VCA106[i + 1] - JUNO_VCA106[i]) * f) >> 8);
}

static void dco_post(track_t *t, int32_t *out, uint32_t n)
{
    uint32_t mode = (uint32_t)t->p[P_E7] & 3u, m0 = (uint32_t)pe_was(t, P_E7) & 3u;
    bbd_t *b = (bbd_t *)eng_arena_of(t, ENGI_DCO);
    if (m0 != mode)                                     /* LIVEnPERF 2.2: CHOR moved, a crossfade (eng_bbd.c) */
        bbd_juno_move(b, out, n, m0, mode, (uint32_t)(t - trk));
    else if (mode)
        bbd_juno(b, out, n, mode, (uint32_t)(t - trk));   /* (the arena's bbd; the 106's chorus) */
    else
        bbd_feed(b, out, n);                            /* (LIVEnPERF 2.2: off, the line kept, for when it comes on) */
}

static void dco_spread(track_t *t, voice_t *v, uint32_t r)
{
    (void)t;
    v->ph[0] += r;
    v->ph[1] += r >> 1;
}

static const preset_t DCO_PRESETS[] = {
    /* name, {PLS, SAW, SUB, NOIS, HPF, CUT, RES, CHOR}, {A D S R}, fenv, mono (HPF: 0 boost, 1 flat) */
    {"DCO PAD", {0, 110, 40, 0, 1, 58, 10, 2}, {70, 90, 115, 80}, 14, 0, FX(0, 0, 20, 50), XP(P_LRATE + 1, 30, P_LD_SHP + 1, 30)},
    {"DCO BASS", {40, 90, 100, 0, 0, 34, 30, 0}, {0, 60, 60, 18}, 50, 1, FX(0, 0, 0, 6)},
    {"DCO STRING", {0, 120, 0, 0, 2, 66, 0, 1}, {50, 90, 120, 70}, 8, 0, FX(0, 0, 20, 50)},
    {"DCO BRASS", {0, 120, 50, 0, 1, 44, 20, 1}, {14, 80, 100, 36}, 44, 0, FX(0, 0, 14, 30)},
    {"DCO KEYS", {64, 60, 30, 0, 1, 50, 16, 3}, {0, 70, 60, 40}, 36, 0, FX(0, 0, 20, 36)},
    {"INIT", {0, 110, 0, 0, 1, 70, 10, 1}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    /* (LIVEnPERF after 1.2.3, Jim 2026-12-13: more factory sounds; after INIT, so the stored numbers stay) */
    {"CHORUS PAD", {0, 110, 40, 0, 1, 60, 10, 3}, {80, 90, 115, 90}, 14, 0, FX(0, 0, 20, 56)},
    {"WARM STR", {0, 120, 0, 0, 2, 62, 0, 3}, {60, 90, 120, 70}, 8, 0, FX(0, 0, 16, 50)},
    {"HOUSE CHRD", {0, 110, 30, 0, 1, 80, 30, 2}, {0, 80, 50, 20}, 60, 0, FX(0, 0, 24, 26)},
    {"PULSE LEAD", {30, 0, 40, 0, 1, 66, 30, 1}, {2, 70, 110, 30}, 30, 1, FX(0, 0, 26, 24), XP(P_GLIDE + 1, 24)},
    {"PLUCK KEYS", {64, 40, 0, 0, 1, 56, 20, 1}, {0, 70, 30, 40}, 60, 0, FX(0, 0, 24, 30)},
    {"SQUARE BAS", {64, 0, 100, 0, 0, 30, 20, 0}, {0, 60, 90, 20}, 40, 1, FX(0, 0, 0, 6), XP(P_TRANS + 1, -24)},
};

static const engine_t ENG_DCO = {
    "DCO", {"OSC", "FLT"},
    {
        {"PLS", F_INT, 0, 127, 0, 0, 0},
        {"SAW", F_PCT, 0, 127, 110, 0, 0},
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
        {"NOIS", F_PCT, 0, 127, 0, 0, 0},
        {"HPF", F_ENUM, 0, 3, 0, N_DCO_HPF, 0},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 10, 0, 0},
        {"CHOR", F_ENUM, 0, 3, 1, N_DCO_CH, 0},
    },
    DCO_PRESETS, sizeof(DCO_PRESETS) / sizeof(DCO_PRESETS[0]), 1, dco_note_on, dco_render,
    0x4E1F, {P_E5, P_E6, P_E7, P_REL}, 6, dco_amp, 0, 0, 0, 0, dco_spread, dco_post,
};
