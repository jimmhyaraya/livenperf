/* SPDX-License-Identifier: Apache-2.0 */
/* stagedsp: see stagedsp.h.
 * Copyright (C) 2026 ARAMAR SpA. Licensed under the Apache License, Version 2.0 (LICENSE).
 * Build it as its own object: -O3 -ffp-contract=off, no -ffast-math. */
#include "stagedsp.h"

/* ---- decimator ----
 * A windowed sinc (J. F. Kaiser, "Nonrecursive digital filter design using the I0-sinh window function", 1974): cutoff
 * at half the low rate, beta 7.2; flat to 18 kHz at 44.1 kHz, -61 dB at 26.1 kHz (what would fold under 18 kHz).
 * Symmetric: its first half */
static const float SDS_FIR[SDS_DEC_TAPS / 2] = {
    -3.204628083e-06f, -1.188580894e-05f, -2.251178740e-05f, -3.288516904e-05f, -4.003726781e-05f, -4.075688109e-05f,
    -3.232735806e-05f, -1.334490763e-05f, 1.555683722e-05f, 5.126831196e-05f, 8.822078578e-05f, 1.189615720e-04f,
    1.352884413e-04f, 1.298209541e-04f, 9.776577013e-05f, 3.854122085e-05f, -4.311156560e-05f, -1.368701838e-04f,
    -2.276536151e-04f, -2.975761382e-04f, -3.288615698e-04f, -3.073211978e-04f, -2.258133845e-04f, -8.700178103e-05f,
    9.525353986e-05f, 2.963862877e-04f, 4.837326864e-04f, 6.211277404e-04f, 6.749561919e-04f, 6.207623197e-04f,
    4.492741091e-04f, 1.706275073e-04f, -1.842751403e-04f, -5.659683548e-04f, -9.123306800e-04f, -1.157678217e-03f,
    -1.243869220e-03f, -1.131710399e-03f, -8.106601217e-04f, -3.048525967e-04f, 3.261426127e-04f, 9.926839544e-04f,
    1.586426240e-03f, 1.996495714e-03f, 2.128269446e-03f, 1.921817157e-03f, 1.366751952e-03f, 5.104587147e-04f,
    -5.425513815e-04f, -1.641146690e-03f, -2.607342721e-03f, -3.263067915e-03f, -3.460198220e-03f, -3.109140128e-03f,
    -2.200947638e-03f, -8.184867343e-04f, 8.664911350e-04f, 2.611480345e-03f, 4.135241521e-03f, 5.159929413e-03f,
    5.457453785e-03f, 4.892866716e-03f, 3.457294810e-03f, 1.283866276e-03f, -1.357816435e-03f, -4.090070863e-03f,
    -6.476242455e-03f, -8.084808462e-03f, -8.559772275e-03f, -7.686762970e-03f, -5.443881286e-03f, -2.027655768e-03f,
    2.152572891e-03f, 6.514262368e-03f, 1.037269069e-02f, 1.303576773e-02f, 1.391071583e-02f, 1.260785311e-02f,
    9.025857464e-03f, 3.404293586e-03f, -3.667205935e-03f, -1.128829368e-02f, -1.833443589e-02f, -2.358247759e-02f,
    -2.586106662e-02f, -2.420737558e-02f, -1.800954882e-02f, -7.115061398e-03f, 8.111274868e-03f, 2.678997300e-02f,
    4.759290870e-02f, 6.886718634e-02f, 8.880350706e-02f, 1.056295038e-01f, 1.178047618e-01f, 1.241935221e-01f};

void sds_dec_reset(sds_dec *d)
{
    uint32_t i;
    for (i = 0; i < 2u * SDS_DEC_TAPS; i++)
        d->h[i] = 0;
    d->p = 0;
}

void sds_dec_run(sds_dec *d, const float *in, float *out, uint32_t n)
{
    uint32_t i, j, p = d->p;
    for (i = 0; i < n; i++) {
        float a[8] = {0, 0, 0, 0, 0, 0, 0, 0};          /* eight sums: the same bits scalar or in vectors */
        const float *q, *r;
        for (j = 0; j < SDS_OS; j++)                    /* (written twice: a straight run of TAPS to read) */
            d->h[p + j] = d->h[p + j + SDS_DEC_TAPS] = in[j];
        in += SDS_OS;
        p = p + SDS_OS == SDS_DEC_TAPS ? 0u : p + SDS_OS;
        q = d->h + p, r = d->h + p + SDS_DEC_TAPS - 8u;
        for (j = 0; j < SDS_DEC_TAPS / 2u; j += 8u, q += 8, r -= 8) {
            uint32_t k;
            for (k = 0; k < 8u; k++)
                a[k] += (q[k] + r[7u - k]) * SDS_FIR[j + k];
        }
        out[i] = ((a[0] + a[4]) + (a[1] + a[5])) + ((a[2] + a[6]) + (a[3] + a[7]));
    }
    d->p = p;
}

/* ---- the saturation ----
 * tanh to +-2, held after (a slope of 0.07 left there): an odd polynomial, within 1.5e-4; no division */
static inline float sds_sat(float x)
{
    float q;
    x = x < -2.0f ? -2.0f : x;
    x = x > 2.0f ? 2.0f : x;
    q = x * x;
    return x * (0.998995447f + q * (-0.324860075f + q * (0.112100861f + q * (-0.0289408233f +
           q * (0.00448063025f - q * 0.000298882232f)))));
}

/* ---- oscillators ----
 * A trivial saw with its step rounded over a sample either side (PolyBLEP: V. Valimaki and A. Huovilainen,
 * "Antialiasing oscillators in subtractive synthesis", IEEE Signal Processing Magazine, 2007), at the high rate */
static inline float sds_saw(uint32_t ph, float rdt)     /* rdt: 1 / the step a sample, in turns */
{
    float t = (float)(ph >> 1) * (1.0f / 2147483648.0f), a = t * rdt, b = (t - 1.0f) * rdt;
    float lo = a < 1.0f ? (a + a - a * a) - 1.0f : 0.0f, hi = b > -1.0f ? (b * b + b + b) + 1.0f : 0.0f;
    return ((t + t) - 1.0f) - (lo + hi);
}

static void sds_osc(uint32_t wave, uint32_t ph, uint32_t inc, uint32_t width, float level, float *x)
{
    uint32_t j, p[SDS_OS], st = inc / SDS_OS;
    float rdt = 4294967296.0f / (float)(st ? st : 1u);
    for (j = 0; j < SDS_OS; j++)
        p[j] = ph + st * j;
    if (wave == SDS_TRI) {
        for (j = 0; j < SDS_OS; j++) {                  /* (its harmonics fall as 1 / n^2: no correction needed here) */
            float t = (float)(int32_t)(p[j] >> 1) * (1.0f / 1073741824.0f);
            x[j] += level * (t < 1.0f ? (t + t) - 1.0f : 3.0f - (t + t));
        }
    } else if (wave == SDS_SAW) {
        for (j = 0; j < SDS_OS; j++)
            x[j] += level * sds_saw(p[j], rdt);
    } else {
        uint32_t w = wave == SDS_PULSE ? width : 0x80000000u;
        float half = level * 0.5f;
        for (j = 0; j < SDS_OS; j++)
            x[j] += half * (sds_saw(p[j], rdt) - sds_saw(p[j] + w, rdt));
    }
}

/* ---- the ladder ----
 * Four one-pole low-passes, trapezoidal ("topology preserving": V. Zavalishin, "The Art of VA Filter Design", 2012,
 * ch. 3 and 5), the output fed back through the saturating input (R. A. Moog, "A voltage-controlled low-pass high-pass
 * filter for audio signal processing", AES 1965; A. Huovilainen, "Non-linear digital implementation of the Moog ladder
 * filter", DAFx 2004). The feedback has no delay: its linear equation is solved at each sample of the high rate, then
 * the input saturates (Zavalishin, ch. 5 and 6), so the resonance is in tune at every cutoff and sings from k = 4.
 * Every sample waits for the one before; so up to SDS_LANES voices go side by side, one a lane of a vector. */
void sds_ladder_reset(sds_ladder *v)
{
    v->s[0] = v->s[1] = v->s[2] = v->s[3] = 0.0f;
}

static float sds_g_high(float g)                        /* tan(a) -> tan(a / SDS_OS) */
{
    uint32_t i;
    for (i = 1; i < SDS_OS; i <<= 1)                    /* halved: tan(a / 2) = tan(a) / (1 + sqrt(1 + tan(a)^2)) */
        g = g / (1.0f + __builtin_sqrtf(1.0f + g * g));
    return g;
}

/* L lanes, a constant where this is called: 1 or SDS_LANES (the loops over them become vectors) */
static inline __attribute__((always_inline)) void sds_ladder_lanes(sds_ladder *const *v, const sds_ladder_par *p,
                                                                   uint32_t c, float *out, uint32_t n, const uint32_t L)
{
    float s0[SDS_LANES], s1[SDS_LANES], s2[SDS_LANES], s3[SDS_LANES], g[SDS_LANES], dg[SDS_LANES], k[SDS_LANES];
    float dk[SDS_LANES], drv[SDS_LANES], amp[SDS_LANES], da[SDS_LANES], lev[3][SDS_LANES], rn = 1.0f / (float)n;
    uint32_t i, j, l, o;
    for (l = 0; l < L; l++) {
        const sds_ladder_par *q = &p[l < c ? l : 0u];   /* (a lane with no voice: the first's, silent) */
        const sds_ladder *w = v[l < c ? l : 0u];
        float g0 = sds_g_high(q->g0), g1 = sds_g_high(q->g1);
        g0 = g0 / (1.0f + g0), g1 = g1 / (1.0f + g1);
        g[l] = g0, dg[l] = (g1 - g0) * rn;
        k[l] = q->k0, dk[l] = (q->k1 - q->k0) * rn;
        drv[l] = q->drive;
        amp[l] = l < c ? q->amp0 : 0.0f, da[l] = l < c ? (q->amp1 - q->amp0) * (rn / (float)SDS_OS) : 0.0f;
        s0[l] = w->s[0], s1[l] = w->s[1], s2[l] = w->s[2], s3[l] = w->s[3];
        for (o = 0; o < 3u; o++)
            lev[o][l] = q->level0[o];
    }
    for (i = 0; i < n; i++, out += SDS_OS) {
        float x[SDS_LANES][SDS_OS] = {{0}}, xt[SDS_OS][SDS_LANES], r[SDS_LANES], h[SDS_LANES], gg[SDS_LANES];
        for (l = 0; l < L && l < c; l++) {              /* each voice's oscillators and mixer */
            const sds_ladder_par *q = &p[l];
            for (o = 0; o < 3u; o++) {
                lev[o][l] += (q->level1[o] - q->level0[o]) * rn;
                if (q->level0[o] != 0.0f || q->level1[o] != 0.0f)
                    sds_osc(q->wave[o], v[l]->ph[o], q->inc[o], q->width, lev[o][l], x[l]);
                v[l]->ph[o] += q->inc[o];
            }
            for (j = 0; j < SDS_OS; j++)
                x[l][j] = sds_sat(x[l][j] * drv[l]);
        }
        for (j = 0; j < SDS_OS; j++)
            for (l = 0; l < L; l++)
                xt[j][l] = x[l][j];
        for (l = 0; l < L; l++) {                       /* (cutoff and feedback glide over the block: no zipper) */
            float g2;
            g[l] += dg[l], k[l] += dk[l];
            gg[l] = g[l], g2 = g[l] * g[l];
            h[l] = 1.0f - g[l];
            r[l] = 1.0f / (1.0f + k[l] * (g2 * g2));
        }
        for (j = 0; j < SDS_OS; j++) {
            float sum[SDS_LANES] = {0};
            for (l = 0; l < L; l++) {
                /* what the stages give with no input, then the input that agrees with the output it makes */
                float y = s3[l] + gg[l] * (s2[l] + gg[l] * (s1[l] + gg[l] * s0[l])), d;
                y = sds_sat((xt[j][l] - k[l] * (h[l] * y)) * r[l]);
                d = (y - s0[l]) * gg[l], y = d + s0[l], s0[l] = y + d;
                d = (y - s1[l]) * gg[l], y = d + s1[l], s1[l] = y + d;
                d = (y - s2[l]) * gg[l], y = d + s2[l], s2[l] = y + d;
                d = (y - s3[l]) * gg[l], y = d + s3[l], s3[l] = y + d;
                amp[l] += da[l];
                sum[l] = y * amp[l];
            }
            out[j] += (sum[0] + sum[1]) + (sum[2] + sum[3]);
        }
    }
    for (l = 0; l < L && l < c; l++)
        v[l]->s[0] = s0[l], v[l]->s[1] = s1[l], v[l]->s[2] = s2[l], v[l]->s[3] = s3[l];
}

void sds_ladder_run(sds_ladder *const *v, const sds_ladder_par *p, uint32_t count, float *out, uint32_t n)
{
    for (; count; v += SDS_LANES, p += SDS_LANES, count -= count < SDS_LANES ? count : SDS_LANES) {
        if (count == 1u)
            sds_ladder_lanes(v, p, 1u, out, n, 1u);
        else
            sds_ladder_lanes(v, p, count < SDS_LANES ? count : SDS_LANES, out, n, SDS_LANES);
    }
}

/* ---- 2^x, log2 x, a turn's sine ---- (polynomials: for coefficients and slow modulation) */
static float sds_exp2(float x)
{
    union { float f; int32_t i; } u;
    int32_t k;
    x = x < -100.0f ? -100.0f : x > 100.0f ? 100.0f : x;
    k = (int32_t)x - (x < 0.0f);
    x -= (float)k;
    u.i = (k + 127) << 23;
    return u.f * (1.0f + x * (0.6951862f + x * (0.2276417f + x * 0.0771721f)));
}
float sds_log2(float x)                                 /* x > 0 */
{
    union { float f; int32_t i; } u;
    float e, m, z;
    u.f = x;
    e = (float)((u.i >> 23) - 127);
    u.i = (u.i & 0x7FFFFF) | 0x3F800000;
    m = u.f;
    z = (m - 1.41421356f) / (m + 1.41421356f);          /* ln m = ln sqrt 2 + 2 atanh z */
    return e + 0.5f + z * (2.88539082f + z * z * (0.96179694f + z * z * 0.57707816f));
}
static float sds_sin(uint32_t ph)                       /* a turn = 2^32; within 1e-6 (odd polynomial over a quarter) */
{
    float t = (float)(int32_t)ph * (1.0f / 2147483648.0f), q;
    t = t > 0.5f ? 1.0f - t : t < -0.5f ? -1.0f - t : t;
    q = t * t;
    return t * (3.14159265f + q * (-5.16771278f + q * (2.55016404f + q * (-0.599264529f + q * (0.0821458866f - q * 0.00737043f)))));
}

/* ---- reverb ----
 * A feedback delay network (J. Stautner and M. Puckette, "Designing multi-channel reverberators", Computer Music Journal,
 * 1982; J.-M. Jot and A. Chaigne, "Digital delay networks for designing artificial reverberators", AES 1991): 16 lines
 * mixed by a Hadamard matrix, each with the gain and the one-pole low-pass that give its length the wanted decay, so
 * all of them die at one rate at every frequency. In front, all-pass diffusers (M. R. Schroeder, "Natural sounding
 * artificial reverberation", JAES 1962). Every line's length moves slowly, each at its own rate, read with a
 * third-order Lagrange interpolation: no mode of the network stands still long enough to ring.
 * All lines are longer than a call's block: each step runs over the block or across the lines, in vectors. */
static const uint16_t SDS_REV_L[SDS_REV_LINES] = {      /* primes, 25 .. 80 ms at 44.1 kHz, about even in their logarithm */
    1123, 1213, 1307, 1409, 1523, 1637, 1759, 1901, 2053, 2213, 2381, 2557, 2767, 2971, 3203, 3449};
static const uint16_t SDS_REV_A[2][SDS_REV_AP] = {{113, 199, 317, 449}, {127, 181, 337, 421}};
/* each line's sign for the two inputs and the two outputs: bent sequences, whose Walsh spectrum is flat, so an echo is in
 * all the lines after one pass of the Hadamard matrix (a row of the matrix itself would stay in a few) */
static const float SDS_REV_IN[2][SDS_REV_LINES] = {
    {1, 1, 1, -1, 1, 1, 1, -1, 1, 1, 1, -1, -1, -1, -1, 1},
    {1, -1, 1, 1, 1, -1, 1, 1, -1, 1, -1, -1, 1, -1, 1, 1}};
static const float SDS_REV_OUT[2][SDS_REV_LINES] = {
    {1, 1, -1, -1, 1, -1, -1, 1, 1, 1, 1, 1, 1, -1, 1, -1},
    {1, 1, 1, 1, -1, -1, 1, 1, 1, -1, 1, -1, -1, 1, 1, -1}};
#define SDS_REV_MOD 14.0f                               /* samples either way */
#define SDS_REV_LMAX 3500u

#define SDS_REV_FLOOR 3e-7f                              /* -130 dB: a line's sample below it is silence */

void sds_reverb_reset(sds_reverb *r)
{
    unsigned char *f = (unsigned char *)r;
    uint32_t i;
    for (i = 0; i < sizeof *r; i++)
        f[i] = 0;                                       /* (0.0f: all bits 0) */
    for (i = 0; i < SDS_REV_LINES; i++)
        r->ph[i] = i * 0x9E3779B9u;
    r->depth = 1.0f, r->t_lo = -1.0f;
    r->quiet = SDS_REV_LMAX;
}

void sds_reverb_scale(sds_reverb *r, float g)
{
    uint32_t i, j, k;
    if (r->quiet >= SDS_REV_LMAX)                       /* (empty) */
        return;
    for (j = 0; j < SDS_REV_LINES; j++) {
        r->lp[j] *= g;
        for (i = 0; i < SDS_REV_LEN; i++)
            r->line[j][i] *= g;
    }
    for (k = 0; k < 2u; k++)
        for (j = 0; j < SDS_REV_AP; j++)
            for (i = 0; i < SDS_REV_APLEN; i++)
                r->ap[k][j][i] *= g;
}

static void sds_reverb_coef(sds_reverb *r, const sds_reverb_par *p)
{
    float w = p->f_hi / p->fs, c = sds_sin((uint32_t)(int32_t)((0.25f - (w > 0.5f ? 0.5f : w)) * 4294967296.0f));
    uint32_t j, first = r->t_lo < 0.0f;
    float lo = p->t_lo > 0.05f ? p->t_lo : 0.05f, hi = p->t_hi < lo ? (p->t_hi > 0.02f ? p->t_hi : 0.02f) : lo;
    r->t_lo = p->t_lo, r->t_hi = p->t_hi, r->w_hi = p->f_hi;
    for (j = 0; j < SDS_REV_LINES; j++) {
        float s = (float)SDS_REV_L[j] / p->fs, m, b;    /* -60 dB = 2^-9.96578 */
        r->gt[j] = sds_exp2(-9.96578428f * s / lo);
        m = sds_exp2(-2.0f * 9.96578428f * s * (1.0f / hi - 1.0f / lo));   /* the low-pass at f_hi, squared */
        if (m > 0.9999f)
            r->qt[j] = 0.0f;
        else {                                          /* (1 - q)^2 / (1 + q^2 - 2 q cos w) = m */
            b = (1.0f - m * c) / (1.0f - m);
            r->qt[j] = b - __builtin_sqrtf(b * b - 1.0f);
        }
        if (first)
            r->g[j] = r->gt[j], r->q[j] = r->qt[j];
    }
}

void sds_reverb_run(sds_reverb *r, const sds_reverb_par *p, const float *in, float *l, float *rr, uint32_t n)
{
    float y[SDS_REV_BLOCK][SDS_REV_LINES], s[2][SDS_REV_BLOCK], dg[SDS_REV_LINES], dq[SDS_REV_LINES], rn, pk = 0.0f, dp;
    uint32_t i, j, k, w = r->w;
    n = n > SDS_REV_BLOCK ? SDS_REV_BLOCK : n;
    if (!n)
        return;
    rn = 1.0f / (float)n;
    if (p->t_lo != r->t_lo || p->t_hi != r->t_hi || p->f_hi != r->w_hi)
        sds_reverb_coef(r, p);
    for (i = 0; i < n; i++) {
        float a = in[i] < 0.0f ? -in[i] : in[i];
        pk = a > pk ? a : pk;
    }
    if (pk == 0.0f && r->quiet >= SDS_REV_LMAX) {       /* (every line empty: at rest) */
        for (i = 0; i < n; i++)
            l[i] = rr[i] = 0.0f;
        return;
    }
    for (k = 0; k < 2u; k++) {                          /* the diffusers, a chain a side */
        for (i = 0; i < n; i++)
            s[k][i] = in[i];
        for (j = 0; j < SDS_REV_AP; j++) {
            float *b = r->ap[k][j];
            uint32_t len = SDS_REV_A[k][j];
            for (i = 0; i < n; i++) {
                float d = b[(w + i - len) & (SDS_REV_APLEN - 1u)], v = s[k][i] - 0.6f * d;
                b[(w + i) & (SDS_REV_APLEN - 1u)] = v;
                s[k][i] = d + 0.6f * v;
            }
        }
    }
    dp = p->hold ? r->depth - 0.004f : r->depth + 0.004f;   /* (held: the movement stops over ~0.2 s, then whole samples:
                                                         * the interpolation loses nothing) */
    r->depth = dp < 0.0f ? 0.0f : dp > 1.0f ? 1.0f : dp;
    for (j = 0; j < SDS_REV_LINES; j++) {               /* the lines read */
        const float *b = r->line[j];
        float d0 = r->d[j], d1, dd, x;
        uint32_t base = w - SDS_REV_L[j];
        r->ph[j] += (uint32_t)((float)n * (0.23f + 0.047f * (float)j) / p->fs * 4294967296.0f);   /* 0.23 .. 0.94 Hz */
        d1 = SDS_REV_MOD * r->depth * sds_sin(r->ph[j]);
        dd = (d1 - d0) * rn;
        r->d[j] = d1;
        for (i = 0; i < n; i++) {
            int32_t e;
            float f, a0, a1, a2, a3;
            x = d0 + dd * (float)i + 24.0f;             /* (> 0) */
            e = (int32_t)x, f = x - (float)e;
            a0 = b[(base + i + 24u - (uint32_t)e + 1u) & (SDS_REV_LEN - 1u)];
            a1 = b[(base + i + 24u - (uint32_t)e) & (SDS_REV_LEN - 1u)];
            a2 = b[(base + i + 24u - (uint32_t)e - 1u) & (SDS_REV_LEN - 1u)];
            a3 = b[(base + i + 24u - (uint32_t)e - 2u) & (SDS_REV_LEN - 1u)];
            y[i][j] = a1 + f * ((a2 - a0 * (1.0f / 3.0f) - a1 * 0.5f - a3 * (1.0f / 6.0f)) +
                                f * ((0.5f * (a0 + a2) - a1) + f * ((a3 - a0) * (1.0f / 6.0f) + 0.5f * (a1 - a2))));
        }
    }
    for (j = 0; j < SDS_REV_LINES; j++) {
        float gt = p->hold ? 1.0f : r->gt[j], qt = p->hold ? 0.0f : r->qt[j];
        dg[j] = (gt - r->g[j]) * rn, dq[j] = (qt - r->q[j]) * rn;
    }
    pk = 0.0f;
    for (i = 0; i < n; i++) {
        float *v = y[i], a[4] = {0, 0, 0, 0}, b[4] = {0, 0, 0, 0};
        for (j = 0; j < SDS_REV_LINES; j += 4u)         /* left, right: all the lines, other signs */
            for (k = 0; k < 4u; k++)
                a[k] += v[j + k] * SDS_REV_OUT[0][j + k], b[k] += v[j + k] * SDS_REV_OUT[1][j + k];
        l[i] = ((a[0] + a[1]) + (a[2] + a[3])) * 0.25f, rr[i] = ((b[0] + b[1]) + (b[2] + b[3])) * 0.25f;
        for (j = 0; j < SDS_REV_LINES; j++) {           /* each line's gain and low-pass, glided over the block */
            r->g[j] += dg[j], r->q[j] += dq[j];
            r->lp[j] = v[j] + (r->lp[j] - v[j]) * r->q[j];
            v[j] = r->lp[j] * r->g[j];
        }
        for (k = 1; k < SDS_REV_LINES; k <<= 1)         /* Hadamard */
            for (j = 0; j < SDS_REV_LINES; j += 2u * k) {
                uint32_t m;
                for (m = j; m < j + k; m++) {
                    float u = v[m], t = v[m + k];
                    v[m] = u + t, v[m + k] = u - t;
                }
            }
        for (j = 0; j < SDS_REV_LINES; j++) {
            float x = v[j] * 0.25f + (s[0][i] * SDS_REV_IN[0][j] + s[1][i] * SDS_REV_IN[1][j]) * 0.70710678f, t = x < 0.0f ? -x : x;
            x = t < SDS_REV_FLOOR ? 0.0f : x;           /* (down to silence, no denormals) */
            pk = t > pk ? t : pk;
            v[j] = x;
        }
    }
    for (j = 0; j < SDS_REV_LINES; j++)
        for (i = 0; i < n; i++)
            r->line[j][(w + i) & (SDS_REV_LEN - 1u)] = y[i][j];
    if (!p->hold)
        for (j = 0; j < SDS_REV_LINES; j++)
            r->g[j] = r->gt[j], r->q[j] = r->qt[j];
    r->w = w + n;
    r->quiet = pk >= SDS_REV_FLOOR ? 0u : r->quiet >= SDS_REV_LMAX ? SDS_REV_LMAX : r->quiet + n;
}

/* ---- amplifier ----
 * The usual model of a guitar preamplifier (J. Pakarinen and D. T. Yeh, "A review of digital techniques for modeling
 * vacuum-tube guitar amplifiers", Computer Music Journal, 2009): saturating stages with a coupling high-pass and a
 * low-pass between them, biased so the two halves of the wave clip apart. The curves and the corners are this library's
 * own, tuned by ear and measure; no product is copied. The cabinet is six biquads (R. Bristow-Johnson, "Cookbook formulae
 * for audio EQ biquad filter coefficients"): a closed box's low end and its steep fall above 4 kHz, with a low presence:
 * a peak of 4.5 dB, since more is an edge that tires */
static const struct { float f, q, db; uint8_t kind; } SDS_CABS[SDS_CAB] = {   /* kind 0 low-pass, 1 high-pass, 2 peak */
    {75.0f, 0.9f, 0.0f, 1}, {125.0f, 1.0f, 3.0f, 2}, {420.0f, 0.8f, -3.0f, 2},
    {2500.0f, 1.0f, 4.5f, 2}, {4300.0f, 0.9f, 0.0f, 0}, {5000.0f, 0.7f, 0.0f, 0}};

void sds_amp_reset(sds_amp *a)
{
    unsigned char *f = (unsigned char *)a;
    uint32_t i;
    for (i = 0; i < sizeof *a; i++)
        f[i] = 0;
    a->g1 = -1.0f;
}

static void sds_amp_cab(sds_amp *a, float fs)
{
    uint32_t i;
    a->fs = fs;
    for (i = 0; i < SDS_CAB; i++) {
        float w = SDS_CABS[i].f / fs, sn = sds_sin((uint32_t)(w * 4294967296.0f));
        float hs = sds_sin((uint32_t)(w * 2147483648.0f)), om = 2.0f * hs * hs, cs = 1.0f - om, al = sn / (2.0f * SDS_CABS[i].q);
        float A = sds_exp2(SDS_CABS[i].db * (3.32192809f / 40.0f)), b0, b1, b2, a0 = 1.0f + al, a2 = 1.0f - al;
        if (SDS_CABS[i].kind == 0)
            b1 = om, b0 = b2 = 0.5f * b1;
        else if (SDS_CABS[i].kind == 1)
            b1 = -1.0f - cs, b0 = b2 = -0.5f * b1;
        else
            b0 = 1.0f + al * A, b1 = -2.0f * cs, b2 = 1.0f - al * A, a0 = 1.0f + al / A, a2 = 1.0f - al / A;
        a->cb[i][0] = b0 / a0, a->cb[i][1] = b1 / a0, a->cb[i][2] = b2 / a0;
        a->cb[i][3] = -2.0f * cs / a0, a->cb[i][4] = a2 / a0;
    }
}

static inline float sds_lp1(float *z, float x, float c) { return *z += (x - *z) * c; }
static inline float sds_hp1(float *z, float x, float c) { return x - (*z += (x - *z) * c); }

void sds_amp_run(sds_amp *a, float gain1, float gain2, float fs, float *x, uint32_t n)
{
    float hi[SDS_OS], w = 6.28318531f / (fs * (float)SDS_OS), rn, d1, d2, *z = a->z;
    uint32_t i, j, k;
    if (!n)
        return;
    if (a->g1 < 0.0f)
        a->g1 = gain1, a->g2 = gain2;
    if (a->fs != fs)
        sds_amp_cab(a, fs);
    rn = 1.0f / (float)n, d1 = (gain1 - a->g1) * rn, d2 = (gain2 - a->g2) * rn;
    for (i = 0; i < n; i++) {
        const float *q;
        float y;
        a->up[a->p] = a->up[a->p + SDS_UP_TAPS] = x[i];
        a->p = a->p + 1u == SDS_UP_TAPS ? 0u : a->p + 1u;
        q = a->up + a->p;                               /* the oldest */
        for (j = 0; j < SDS_OS; j++) {                  /* the decimator's own filter, a phase each */
            float s = 0.0f;
            for (k = 0; k < SDS_UP_TAPS; k++) {
                uint32_t m = (SDS_UP_TAPS - 1u - k) * SDS_OS + j;
                s += q[k] * SDS_FIR[m < SDS_DEC_TAPS / 2u ? m : SDS_DEC_TAPS - 1u - m];
            }
            hi[j] = s * (float)SDS_OS;
        }
        a->g1 += d1, a->g2 += d2;
        for (j = 0; j < SDS_OS; j++) {
            float s = hi[j], lo, up;
            s = sds_hp1(&z[0], s, w * 120.0f);
            s = sds_lp1(&z[1], sds_sat(s * a->g1 + 0.25f) - 0.244780647f, w * 7000.0f);
            s = sds_hp1(&z[2], s, w * 60.0f);
            s = sds_lp1(&z[3], sds_sat(s * a->g2 - 0.35f) + 0.336290535f, w * 6000.0f);
            s = sds_hp1(&z[4], s, w * 40.0f);
            lo = sds_lp1(&z[5], s, w * 250.0f), up = s - sds_lp1(&z[6], s, w * 1800.0f);
            s = sds_sat((s * 0.8f + lo * 0.5f + up * 0.5f) * 1.6f);
            hi[j] = sds_lp1(&z[7], s, w * 9000.0f);
        }
        sds_dec_run(&a->dec, hi, &y, 1);
        for (j = 0; j < SDS_CAB; j++) {                 /* transposed direct form II */
            const float *b = a->cb[j];
            float *s = a->cz[j], o = b[0] * y + s[0];
            s[0] = b[1] * y - b[3] * o + s[1];
            s[1] = b[2] * y - b[4] * o;
            y = o;
        }
        x[i] = y;
    }
    a->g1 = gain1, a->g2 = gain2;
    for (j = 0; j < 9u; j++)                            /* (down to 0: no denormals) */
        z[j] = z[j] < 1e-12f && z[j] > -1e-12f ? 0.0f : z[j];
    for (j = 0; j < SDS_CAB * 2u; j++) {
        float *s = &a->cz[j >> 1][j & 1u];
        *s = *s < 1e-12f && *s > -1e-12f ? 0.0f : *s;
    }
}
