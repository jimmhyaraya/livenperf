/* SPDX-License-Identifier: Apache-2.0 */
/* stagedsp: high quality building blocks for software synthesizers on small computers.
 * Copyright (C) 2026 ARAMAR SpA. Licensed under the Apache License, Version 2.0 (LICENSE).
 *
 * C99, single precision, no allocation, no libm, no globals: every state is the caller's. The same input gives the same
 * bits on x86-64, AArch64 and WebAssembly when stagedsp.c is compiled without -ffast-math and with -ffp-contract=off
 * (build it as its own object; README.txt). Written from published methods; the source of each is named where it is
 * used. No code or tables from any other project. */
#ifndef STAGEDSP_H
#define STAGEDSP_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define SDS_OS 8                        /* oversampling of the non-linear blocks */

/* ---- decimator: SDS_OS times the rate down to the rate (a Kaiser-windowed sinc) ---- */
#define SDS_DEC_TAPS 192                /* 24 samples at the low rate: 11.9 samples of latency */
#define SDS_DEC_LATENCY 12
typedef struct { float h[2 * SDS_DEC_TAPS]; uint32_t p; } sds_dec;
void sds_dec_reset(sds_dec *d);
/* n samples out from n * SDS_OS in */
void sds_dec_run(sds_dec *d, const float *in, float *out, uint32_t n);

/* ---- ladder voice: three oscillators, a mixer that saturates, a 4-pole low-pass ladder whose feedback has no delay ---- */
enum { SDS_SAW, SDS_TRI, SDS_SQUARE, SDS_PULSE };       /* peaks at level 1: saw, triangle +-1, square, pulse +-1/2 */
#define SDS_LANES 4u                    /* voices worked out side by side */
typedef struct {
    float s[4];                         /* the stages */
    uint32_t ph[3];                     /* the oscillators' phases, a turn = 2^32 */
} sds_ladder;
typedef struct {                        /* a block's values; 0 at its start, 1 at its end */
    uint32_t wave[3];                   /* SDS_SAW .. */
    uint32_t inc[3];                    /* a turn = 2^32, per sample at the low rate */
    uint32_t width;                     /* SDS_PULSE: the second edge, a turn = 2^32 */
    float level0[3], level1[3];
    float drive;                        /* into the mixer's saturation, 1 = clean at low level */
    float g0, g1;                       /* cutoff: tan(pi * fc / fs), fs the low rate */
    float k0, k1;                       /* feedback, 0 ..; it sings from 4 */
    float amp0, amp1;                   /* the voice's gain */
} sds_ladder_par;
void sds_ladder_reset(sds_ladder *v);
/* count voices, v[i] with p[i]: adds n * SDS_OS samples at the high rate to out */
void sds_ladder_run(sds_ladder *const *v, const sds_ladder_par *p, uint32_t count, float *out, uint32_t n);

float sds_log2(float x);                /* within 2e-6, x > 0: for coefficients */

/* ---- reverb: mono in, stereo out; 16 modulated delay lines ---- */
#define SDS_REV_LINES 16u
#define SDS_REV_LEN 4096u               /* a line's memory (a power of 2) */
#define SDS_REV_AP 4u                   /* diffusers a side */
#define SDS_REV_APLEN 512u
#define SDS_REV_BLOCK 64u               /* samples a call at most */
typedef struct {
    float line[SDS_REV_LINES][SDS_REV_LEN], ap[2][SDS_REV_AP][SDS_REV_APLEN];
    float lp[SDS_REV_LINES], g[SDS_REV_LINES], q[SDS_REV_LINES];   /* the damping's state; loop gain, damping now */
    float d[SDS_REV_LINES];             /* each line's modulation now, samples */
    float depth;                        /* its share now, 0 .. 1 (0 while held) */
    uint32_t w, ph[SDS_REV_LINES];
    float t_lo, t_hi, w_hi;             /* what gt, qt were made for */
    float gt[SDS_REV_LINES], qt[SDS_REV_LINES];
    uint32_t quiet;                     /* samples of silence in and out: past a line's length, nothing runs */
} sds_reverb;
typedef struct {
    float fs;
    float t_lo;                         /* seconds to -60 dB, lows */
    float t_hi, f_hi;                   /* the same at f_hi Hz (t_hi <= t_lo) */
    uint32_t hold;                      /* 1: what is in stays, no loss (a freeze) */
} sds_reverb_par;
void sds_reverb_reset(sds_reverb *r);
void sds_reverb_scale(sds_reverb *r, float g);         /* everything still sounding in it, times g */
/* n (<= SDS_REV_BLOCK) samples; l, r: written */
void sds_reverb_run(sds_reverb *r, const sds_reverb_par *p, const float *in, float *l, float *rr, uint32_t n);

/* ---- amplifier: three saturating stages at the high rate with filters between them, and a loudspeaker cabinet ---- */
#define SDS_UP_TAPS (SDS_DEC_TAPS / SDS_OS)
#define SDS_CAB 6u
typedef struct {
    float up[2 * SDS_UP_TAPS];          /* the interpolator's input */
    float z[9];                         /* the filters between the stages */
    float cz[SDS_CAB][2], cb[SDS_CAB][5];   /* the cabinet's biquads: state, coefficients */
    float g1, g2, fs;                   /* now; fs: what cb was made for */
    uint32_t p;
    sds_dec dec;
} sds_amp;
void sds_amp_reset(sds_amp *a);
/* n samples in place (+-1 a loud voice), through gain1 and gain2 (the two stages' drive, 0.5 .. 10), at fs; 24 samples late */
void sds_amp_run(sds_amp *a, float gain1, float gain2, float fs, float *x, uint32_t n);

#ifdef __cplusplus
}
#endif
#endif
