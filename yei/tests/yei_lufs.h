/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.6: loudness as the ear weights it, for the host tests: ITU-R BS.1770-4's K weighting (two biquads,
 * designed for FS). tests/yei_level_test.c, tests/yei_engines_test.c */
#ifndef YEI_LUFS_H
#define YEI_LUFS_H
#include <math.h>
#include <string.h>
typedef struct { double b0, b1, b2, a1, a2, x1, x2, y1, y2; } bq_t;
/* one sample through a biquad */
static double bq_run(bq_t *q, double x)
{
    double y = q->b0 * x + q->b1 * q->x1 + q->b2 * q->x2 - q->a1 * q->y1 - q->a2 * q->y2;
    q->x2 = q->x1, q->x1 = x, q->y2 = q->y1, q->y1 = y;
    return y;
}
/* one channel's two filters (the standard gives them at 48 kHz): y = bq_run(&q[1], bq_run(&q[0], x)); the loudness of
 * a stretch: db10(mean of l^2 + r^2, full scale 1) - 0.691 */
static void k_init(bq_t q[2])
{
    const double pi = 3.14159265358979323846;
    double K = tan(pi * 1681.974450955533 / FS), Q = 0.7071752369554196, V = pow(10.0, 3.999843853973347 / 20.0);
    double B = pow(V, 0.4996667741545416), a = 1.0 + K / Q + K * K;
    memset(q, 0, 2 * sizeof *q);
    q[0].b0 = (V + B * K / Q + K * K) / a, q[0].b1 = 2.0 * (K * K - V) / a, q[0].b2 = (V - B * K / Q + K * K) / a;
    q[0].a1 = 2.0 * (K * K - 1.0) / a, q[0].a2 = (1.0 - K / Q + K * K) / a;
    K = tan(pi * 38.13547087602444 / FS), Q = 0.5003270373238773, a = 1.0 + K / Q + K * K;
    q[1].b0 = 1.0, q[1].b1 = -2.0, q[1].b2 = 1.0;
    q[1].a1 = 2.0 * (K * K - 1.0) / a, q[1].a2 = (1.0 - K / Q + K * K) / a;
}
static double db10(double x) { return 10.0 * log10(x > 1e-12 ? x : 1e-12); }
#endif
