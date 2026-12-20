/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.5: J-TAPE's tapes for the host tests. The user sample slots USR1 / USR2 as a RAM image (the firmware
 * reads them through SMP_USER_XIP: include this before hostsim.c), filled either
 *   - with a synthetic set (tape_slots_synth): a tone of a few harmonics per zone, roots 48 / 60 (USR1) and 72 (USR2),
 *     11025 Hz IMA ADPCM, looped, as tools/gen_tapes.py lays them out (the real tapes are not GPL and never in the
 *     repository: CI tests with these), or
 *   - with a pack tools/gen_tapes.py made (tape_slots_pack: "YEITAPE1", then per slot a header and its data), the
 *     TAPES=FILE.yeitape of the tests.
 * Then smp_user_scan(0), (1), as the firmware does at power-on and after an upload. */
#pragma once
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

static uint32_t host_slots[3u * 0x14000u / 4u];          /* USR1..3 */
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * 0x14000u)

#define TS_RATE 11025u
static const int16_t TS_STEP[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060,
    1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484,
    7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t TS_IDX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

/* IMA ADPCM of x[0..n-1] into out (low nibble first); the state (predictor, index) at sample ls into *lp, *li */
static uint32_t ts_ima(const int16_t *x, uint32_t n, uint8_t *out, uint32_t ls, int16_t *lp, uint8_t *li)
{
    int32_t pred = 0, idx = 0;
    uint32_t i;
    memset(out, 0, (n + 1u) / 2u);
    for (i = 0; i < n; i++) {
        int32_t step = TS_STEP[idx], d = x[i] - pred, code = 0, vd;
        if (i == ls) {
            *lp = (int16_t)pred;
            *li = (uint8_t)idx;
        }
        if (d < 0) {
            code = 8;
            d = -d;
        }
        if (d >= step) code |= 4, d -= step;
        if (d >= step >> 1) code |= 2, d -= step >> 1;
        if (d >= step >> 2) code |= 1;
        vd = step >> 3;                           /* (the decoder's sum: eng_sample.c sample_next) */
        if (code & 4) vd += step;
        if (code & 2) vd += step >> 1;
        if (code & 1) vd += step >> 2;
        pred += (code & 8) ? -vd : vd;
        pred = pred < -32768 ? -32768 : pred > 32767 ? 32767 : pred;
        idx += TS_IDX[code & 7];
        idx = idx < 0 ? 0 : idx > 88 ? 88 : idx;
        out[i >> 1] |= (uint8_t)(code << ((i & 1u) * 4u));
    }
    return (n + 1u) / 2u;
}

static void ts_put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }

/* slot k: zones of roots root[0..nz-1] (key ranges lo..hi), each 2 s of a tone, looped from 0.5 s to the end */
static void ts_slot(uint32_t k, const char *name, const uint8_t *root, const uint8_t *lo, const uint8_t *hi, uint32_t nz)
{
    uint8_t *s = (uint8_t *)host_slots + k * 0x14000u, *h = s, *z;
    uint32_t i, j, off = 0, n = 2u * TS_RATE, ls = TS_RATE / 2u;
    static int16_t x[2u * TS_RATE];
    memset(s, 0xFF, 0x14000u);
    memset(h, 0, 512u);
    ts_put32(h, 0x504D5346u);                     /* "FSMP" */
    h[4] = 1, h[5] = 0, h[6] = (uint8_t)nz, h[7] = 0;
    for (i = 0; i < 8u && name[i]; i++)
        h[8 + i] = (uint8_t)name[i];
    for (j = 0; j < nz; j++) {
        double f = 440.0 * pow(2.0, (root[j] - 69) / 12.0), per = TS_RATE / f;
        int16_t lp = 0;
        uint8_t li = 0;
        /* a whole number of periods in the loop (no click at its seam): the loop's length rounded to periods */
        uint32_t nper = (uint32_t)((n - ls) / per), end = ls + (uint32_t)(nper * per + 0.5);
        for (i = 0; i < n; i++)
            x[i] = (int16_t)((i < TS_RATE / 16u ? (double)i / (TS_RATE / 16u) : 1.0) * 6000.0 * (sin(2 * M_PI * f * i / TS_RATE) + 0.5 * sin(4 * M_PI * f * i / TS_RATE) +
                                       0.25 * sin(6 * M_PI * f * i / TS_RATE)));
        z = h + 32u + j * 28u;
        ts_put32(z, off);
        off += ts_ima(x, end, s + 512u + off, ls, &lp, &li);
        off += off & 1u;
        ts_put32(z + 4, end);
        ts_put32(z + 8, ls);
        ts_put32(z + 12, end - 1u);
        ts_put32(z + 16, TS_RATE * 65536u / 44100u);
        z[20] = (uint8_t)(root[j] * 16), z[21] = (uint8_t)((root[j] * 16) >> 8);
        z[22] = (uint8_t)lp, z[23] = (uint8_t)((uint16_t)lp >> 8);
        z[24] = li, z[25] = lo[j], z[26] = hi[j], z[27] = 1;
    }
    ts_put32(h + 16, off);                         /* data_len (crc not checked by the firmware) */
}

static void tape_slots_synth(void)
{
    static const uint8_t R0[2] = {48, 60}, L0[2] = {0, 55}, H0[2] = {54, 66};
    static const uint8_t R1[1] = {72}, L1[1] = {67}, H1[1] = {127};
    ts_slot(0, "TEST1", R0, L0, H0, 2);
    ts_slot(1, "TEST2", R1, L1, H1, 1);
}

static void tape_slots_clear(void)
{
    memset(host_slots, 0xFF, sizeof host_slots);
}

/* a pack from tools/gen_tapes.py: 1 loaded, 0 not (no file, or not a pack) */
static int tape_slots_pack(const char *path)
{
    static uint8_t b[2u * 0x14000u + 64u];
    FILE *f = fopen(path, "rb");
    size_t n, at = 8;
    uint32_t k, len;
    if (!f)
        return 0;
    n = fread(b, 1, sizeof b, f);
    fclose(f);
    if (n < 8 || memcmp(b, "YEITAPE1", 8))
        return 0;
    tape_slots_clear();
    for (k = 0; k < 2u; k++) {
        uint8_t *s = (uint8_t *)host_slots + k * 0x14000u;
        len = (uint32_t)b[at] | (uint32_t)b[at + 1] << 8 | (uint32_t)b[at + 2] << 16 | (uint32_t)b[at + 3] << 24;
        if (len > 512u || at + 4 + len > n)
            return 0;
        memcpy(s, b + at + 4, len);
        at += 4 + len;
        len = (uint32_t)b[at] | (uint32_t)b[at + 1] << 8 | (uint32_t)b[at + 2] << 16 | (uint32_t)b[at + 3] << 24;
        if (len > 0x14000u - 512u || at + 4 + len > n)
            return 0;
        memcpy(s + 512u, b + at + 4, len);
        at += 4 + len;
    }
    return 1;
}
