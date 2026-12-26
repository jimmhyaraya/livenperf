/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#define M_PI 3.14159265358979323846
#define INFINITY __builtin_inff()
#define NAN __builtin_nanf("")
#define fabsf __builtin_fabsf
#define fabs __builtin_fabs
#define sqrtf __builtin_sqrtf
#define sqrt __builtin_sqrt
#define floorf __builtin_floorf
#define floor __builtin_floor
#define ceilf __builtin_ceilf
#define truncf __builtin_truncf
#define isnan __builtin_isnan
#define isinf __builtin_isinf
float sinf(float), cosf(float), tanf(float), expf(float), logf(float), powf(float, float), log10f(float), tanhf(float),
      exp2f(float), log2f(float), fmodf(float, float), roundf(float), atan2f(float, float), atanf(float);
double sin(double), cos(double), exp(double), log(double), pow(double, double), log10(double), tanh(double),
       fmod(double, double), round(double), exp2(double), log2(double), atan(double), atan2(double, double);
long lrintf(float);
