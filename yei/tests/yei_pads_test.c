/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei 0.6: the SMK-37's pads as function buttons (hal/smk_input.h smk__pad_fn): the player's report, a pad of the panel
 * that switches two or three times for one press. The REAL detector on simulated pressure traces (0..1023, a sample a pad
 * every 2.4 ms, as the scan's): ADC noise, the finger's tremble round the old release threshold, a bouncy landing, the
 * rubber's spring back after the release, slow presses; one press = one hit, two taps 120..200 ms apart = two. The pads
 * as notes and J-BEAT's drums: the events of the detector before 0.6 (a copy of it below), sample for sample. TAP (pad 16:
 * "as a button"): soft and hard taps timed alike, from the touch, one a press, and the tempo that comes of them.
 *   cc -O1 -w -Ifirmware/hal -o build/host/yei_pads_test tests/yei_pads_test.c -lm        (N=2000 presses a case) */
#define BOARD_SMK37 1
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../firmware/hal/smk_input.h"
#ifndef SMK_FN_ON                                  /* (before 0.6) */
static uint16_t smk_pad_fn;
#endif

#define DT 2.4                                     /* ms a sample */
static int bad;
static void check(const char *what, int ok)
{
    printf("yei pads: %-92s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}
static uint32_t rs = 1;
static uint32_t rnd(void) { rs = rs * 1664525u + 1013904223u; return rs >> 8; }
static double fr(double a, double b) { return a + (b - a) * (rnd() % 100000u) / 1e5; }

/* the detector before 0.6 (hits and releases), for what must not change */
typedef struct { uint32_t base, st, peak, low; } old_t;
static int old_step(old_t *o, uint32_t raw)        /* > 0 a hit's velocity, -1 a release, 0 nothing */
{
    if (!o->st) {
        if (raw > o->base + 24u) { o->st = 1; o->peak = raw; }
        else if (o->base > raw) o->base--;
        else if (o->base < smk_trim_pad[0][0]) o->base += 2u;
        return 0;
    }
    if (o->st < 0x80u) {
        if (raw > o->peak) o->peak = raw;
        if (++o->st < 3u) return 0;
        o->st = 0x80; o->low = 0;
        return (int)smk_vel7(smk_curve(smk_trim_pad[0], o->peak));
    }
    if (raw < o->base + 12u) {
        if (++o->low >= 2u) { o->st = 0; return -1; }
    } else o->low = 0;
    return 0;
}

/* ---- the traces: pressure over time ---- */
static double tr[4096];                            /* one pad's pressure, a sample each */
static uint32_t tn;
static double idle_lv;                             /* the pad's level at rest */
static int spikes;
static void put(double v) { if (tn < 4096) tr[tn++] = v; }
static double ph1, ph2;
static double tremble(double amp)                  /* a finger: 8..12 Hz and 25..45 Hz */
{
    ph1 += 2 * M_PI * 10 * DT / 1000;
    ph2 += 2 * M_PI * 37 * DT / 1000;
    return amp * (0.6 * sin(ph1) + 0.4 * sin(ph2));
}
static void rest(double ms) { double t; for (t = 0; t < ms; t += DT) put(0); }
static void ramp(double a, double b, double ms, double tr_amp)
{
    double t;
    for (t = 0; t < ms; t += DT) put(a + (b - a) * t / ms + tremble(tr_amp));
}
enum { T_CLEAN, T_TREMBLE, T_LANDING, T_SPRING, T_SLOW, T_LONG, T_DOUBLE, T_DOUBLE120, T_NKIND };
static const char *const KIND[T_NKIND] = {
    "a clean press", "the finger trembles as it lets go", "a bouncy landing", "the rubber springs back after the release",
    "a slow press, a slow release", "held 0.6 s, the pressure wanders", "two taps 150..200 ms apart = two",
    "two quick taps 120..150 ms apart = two"};
static double pk_lo = 180, pk_hi = 900;             /* how hard (0..1023) */
static void tap(double peak, double ms) { ramp(0, peak, 7, 0); ramp(peak, peak * 0.8, ms - 17, peak * 0.04); ramp(peak * 0.8, 0, 10, 0); }
static void trace(int k)                           /* one press of the kind (T_DOUBLE*: two) */
{
    double pk = fr(pk_lo, pk_hi), g;
    tn = 0;
    ph1 = fr(0, 6); ph2 = fr(0, 6);
    rest(60);
    switch (k) {
    case T_CLEAN: tap(pk, fr(40, 160)); break;
    case T_TREMBLE:                                /* down to a few counts over the rest, trembling there */
        ramp(0, pk, 8, 0); ramp(pk, fr(18, 34), fr(40, 90), 4); g = fr(8, 24); ramp(g, g, fr(60, 180), fr(10, 22)); ramp(8, 0, 8, 0);
        break;
    case T_LANDING:
        ramp(0, pk * fr(0.3, 0.7), 4, 0); ramp(fr(0, 30), fr(0, 20), fr(5, 14), 0); ramp(20, pk, 6, 0);
        ramp(pk, pk * 0.8, fr(40, 100), pk * 0.05); ramp(pk * 0.8, 0, 10, 0);
        break;
    case T_SPRING:
        tap(pk, fr(40, 90)); rest(fr(5, 20)); g = pk * fr(0.08, 0.25); ramp(0, g, 6, 0); ramp(g, 0, fr(5, 20), 0); rest(fr(5, 15));
        g = fr(20, 70); ramp(0, g, 6, 0); ramp(g, 0, 8, 0);
        break;
    case T_SLOW: ramp(0, pk, fr(80, 200), 12); ramp(pk, 0, fr(120, 300), 12); break;
    case T_LONG: ramp(0, pk, 8, 0); for (g = 0; g < 6; g++) ramp(fr(130, pk), fr(130, pk), 100, 14); ramp(130, 0, 20, 6); break;
    default:
        g = k == T_DOUBLE ? fr(150, 200) : fr(120, 150);
        tap(pk, fr(45, 75));
        while (tn * DT < 60 + g) put(0);
        tap(fr(pk_lo, pk_hi), fr(45, 90));
        break;
    }
    for (g = 0; g < 130; g += DT) put(0);          /* (the next one: another press) */
}
static uint32_t sample(uint32_t i)                 /* + the pad's rest level, the ADC's noise (spikes: now and then a lone one) */
{
    double v = idle_lv + (tr[i] > 0 ? tr[i] : 0) + fr(-5, 5) + (!spikes || rnd() % 400u ? 0 : fr(60, 300));
    return v < 0 ? 0u : v > 1023 ? 1023u : (uint32_t)v;
}

static void fresh(uint32_t jr, uint32_t fn)
{
    uint32_t i;
    memset((void *)&fm1_in, 0, sizeof fm1_in);
    smk_trim_defaults();
    for (i = 0; i < SMK_NPAD; i++)
        fm1_in.pad_base[i] = 100u;                 /* (fm1_input_init) */
    smk_pad_jr = (uint8_t)jr;
    smk_pad_fn = (uint16_t)fn;
    smk_pad_hits = 0;
}

int main(void)
{
    uint32_t n = getenv("N") ? (uint32_t)atoi(getenv("N")) : 2000u, k, i, j, p = 5, was[T_NKIND][3], now[T_NKIND][3];
    char b[160];
    /* 1. the panel's function pads */
    for (k = 0; k < T_NKIND; k++) {
        uint32_t want = k >= T_DOUBLE ? 2u : 1u;
        old_t o = {100, 0, 0, 0};
        memset(was[k], 0, sizeof was[k]);
        memset(now[k], 0, sizeof now[k]);
        rs = 77u + k;
        for (i = 0; i < n; i++) {
            uint32_t h = 0, ho = 0;
            if (i % 50u == 0) {                    /* (another pad, its rest level) */
                fresh(1, 0xFFFFu);
                memset(&o, 0, sizeof o);
                o.base = 100;
                idle_lv = fr(4, 40);
                for (tr[0] = j = 0; j < 200; j++) { uint32_t raw = sample(0); smk__pad(p, raw); old_step(&o, raw); }
                smk_pad_hits = 0;
            }
            trace((int)k);
            for (j = 0; j < tn; j++) {
                uint32_t raw = sample(j);
                smk__pad(p, raw);
                ho += old_step(&o, raw) > 0;
                if (smk_pad_hits) { h++; smk_pad_hits = 0; }
            }
            was[k][ho < want ? 0 : ho == want ? 1 : 2]++;
            now[k][h < want ? 0 : h == want ? 1 : 2]++;
        }
        snprintf(b, sizeof b, "%s: %u presses, %u lost, %u repeated (the old detector: %u, %u)", KIND[k], n, now[k][0],
                 now[k][2], was[k][0], was[k][2]);
        check(b, now[k][1] == n);
    }
    /* 2. a touch under the threshold, and noise alone */
    fresh(1, 0xFFFFu);
    idle_lv = 20;
    rs = 5;
    spikes = 1;
    for (i = j = 0; i < 25000u; i++) {             /* a minute */
        tr[0] = i % 200u > 150u ? 50 : 0;
        smk__pad(p, sample(0));
        if (smk_pad_hits) { j++; smk_pad_hits = 0; }
    }
    snprintf(b, sizeof b, "a minute of brushes (50 of 1023), noise and lone spikes: %u hits", j);
    check(b, j == 0);
    /* 3. a pad held while its job changes (WRITE on J-BEAT: a function, then a drum): one press, one event */
    fresh(1, 0xFFFFu);
    idle_lv = 10;
    for (i = 0; i < 200; i++) smk__pad(p, 10);
    smk_pad_hits = 0;
    for (i = j = 0; i < 60; i++) {
        smk__pad(p, 600);
        if (smk_pad_hits) { j++; smk_pad_hits = 0; smk_pad_fn = 0x8007u; }
    }
    check("the pad's job changes with the hit (function -> drum): one event", j == 1);
    fresh(1, 0x8007u);
    for (i = 0; i < 200; i++) smk__pad(p, 10);
    smk_pad_hits = 0;
    for (i = j = 0; i < 60; i++) {
        smk__pad(p, 600);
        if (smk_pad_hits) { j++; smk_pad_hits = 0; smk_pad_fn = 0xFFFFu; }
    }
    check(".. (drum -> function): one event", j == 1);
    /* 4. notes and J-BEAT's drums: the old detector's events, sample for sample (velocity, release) */
    for (k = 0; k < 2; k++) {
        old_t o = {100, 0, 0, 0};
        uint32_t w = SMK_WHITE_NOTE[SMK_WHITE_OF_PAD(p)], ev = 0, diff = 0, was_on = 0;
        fresh(k, k ? 0x8007u : 0u);                /* 0: notes (no panel), 1: J-BEAT's (pads 4..15 drums) */
        rs = 991;
        for (i = 0; i < n; i++) {
            trace((int)(i % T_NKIND));
            for (j = 0; j < tn; j++) {
                uint32_t raw = sample(j), on;
                int e = old_step(&o, raw);
                smk__pad(p, raw);
                ev += e != 0;
                if (k) {
                    diff += (smk_pad_hits >> p & 1u) != (e > 0);
                    smk_pad_hits = 0;
                } else {
                    on = fm1_in.pnotes >> w & 1u;
                    diff += e > 0 ? !on || fm1_in.key_vel[SMK_KEY_F3 + w] != e : e < 0 ? on != 0 : on != was_on;
                    was_on = on;
                }
            }
        }
        snprintf(b, sizeof b, "%s: %u events as before, %u differ", k ? "J-BEAT's drums" : "the pads as notes (velocity, release)", ev, diff);
        check(b, ev > n && !diff);
    }
    /* 5. TAP: the same traces (soft ones too), one press = one TAP in the queue, with its time */
    spikes = 0;
    for (k = 0; k < T_NKIND; k++) {
        uint32_t want = k >= T_DOUBLE ? 2u : 1u, lost = 0, rep = 0;
        pk_lo = k == T_SLOW ? 120 : k >= T_DOUBLE ? 130 : 90;   /* (90: a feather's; the others' threshold takes ~105) */
        rs = 177u + k;
        for (i = 0; i < n; i++) {
            if (i % 50u == 0) {
                fresh(1, 0xFFFFu);
                smk_pad_tap = 16;
                idle_lv = fr(4, 40);
                for (tr[0] = j = 0; j < 200; j++) smk__pad(15, sample(0));
            }
            trace((int)k);
            smk_tap_n = 0;
            for (j = 0; j < tn; j++) smk__pad(15, sample(j));
            lost += smk_tap_n < want, rep += smk_tap_n > want;
        }
        snprintf(b, sizeof b, "TAP, %s, soft to hard (%.0f..900): %u, %u lost, %u repeated", KIND[k], pk_lo, n, lost, rep);
        check(b, !lost && !rep);
    }
    {   /* when: from the finger's touch to the time TAP gives (and to the moment it is known), soft and hard; the pad as
         * the other functions are, taken by the loop each 15 ms, as TAP was */
        static const double PK[3][2] = {{90, 160}, {300, 500}, {800, 1000}};
        static const char *const SAY[3] = {"soft", "medium", "hard"};
        double mean[3], mold[3], hi = -99, lo = 99, now_ms = 0;
        for (k = 0; k < 3u; k++) {
            double s = 0, so = 0, sk = 0;
            rs = 31u + k;
            for (i = 0; i < n; i++) {
                double t0 = 1000 + fr(0, 15), rise = fr(4, 12), pk = fr(PK[k][0], PK[k][1]), t, e, seen = 0, old = 0;
                uint32_t c96 = 0;
                fresh(1, 0xFFFFu);
                smk_pad_tap = 16;
                smk_tap_n = 0;
                idle_lv = 10;
                for (j = 0; j < 100; j++) smk__pad(15, 10 + rnd() % 8u);
                smk_tap_n = 0;
                for (t = 1000 - 24; t < 1060; t += DT) {
                    double v = t < t0 ? 0 : t < t0 + rise ? pk * (t - t0) / rise : pk;
                    uint32_t raw = (uint32_t)(10 + v + fr(0, 8));
                    fm1_ms = (uint32_t)t;
                    smk__pad(15, raw);
                    if (smk_tap_n && !seen) seen = t;
                    c96 = raw > fm1_in.pad_base[15] + SMK_FN_ON ? c96 + 1u : 0u;
                    if (c96 == 3u && !old) old = ceil(t / 15) * 15;
                }
                if (smk_tap_n != 1u) { check("TAP: a tap not counted once", 0); break; }
                e = (double)smk_tap_ms[0] - t0;
                hi = e > hi ? e : hi, lo = e < lo ? e : lo;
                s += e, sk += seen - t0, so += (old ? old : t0 + 60) - t0;
            }
            mean[k] = s / n, mold[k] = so / n;
            now_ms = sk / n > now_ms ? sk / n : now_ms;
            printf("yei pads:   a %-6s tap: its time %+.1f ms from the touch, known %.1f ms after it (before: %+.1f)\n", SAY[k],
                   mean[k], sk / n, mold[k]);
        }
        snprintf(b, sizeof b, "TAP's time, soft / medium / hard: %+.1f %+.1f %+.1f ms from the touch (all within %+.1f .. %+.1f)", mean[0],
                 mean[1], mean[2], lo, hi);
        check(b, fabs(mean[0] - mean[2]) < 2.5 && lo > -4 && hi < 6 && now_ms < 12);
    }
    {   /* the tempo: four taps on the beat, each as hard as it comes, one in four landing with a bounce: jr106.c jr_tap's sum,
         * against the time of the loop (15 ms) and the fraction cut off, as it was */
        static const uint32_t BPM[6] = {60, 90, 120, 180, 240, 300};
        double wn = 0, wo = 0, sn = 0, so = 0;
        uint32_t c = 0, miss = 0;
        for (k = 0; k < 6u; k++) {
            double T = 60000.0 / BPM[k], en = 0, eo = 0;
            rs = 91u + k;
            for (i = 0; i < n / 4u; i++) {
                double pk[4], rise[4], bn[4], t, first = 1000 + fr(0, 15), old[4];
                uint32_t m = 0, c96 = 0, up = 1, bpm, bold;
                fresh(1, 0xFFFFu);
                smk_pad_tap = 16;
                idle_lv = 10;
                for (j = 0; j < 100; j++) smk__pad(15, 10 + rnd() % 8u);
                smk_tap_n = 0;
                for (j = 0; j < 4u; j++) pk[j] = fr(100, 1000), rise[j] = fr(4, 12), bn[j] = rnd() % 4u ? 0 : fr(5, 14);
                for (t = 900; t < first + 3 * T + 120; t += DT) {
                    double v = 0, a;
                    uint32_t raw;
                    for (j = 0; j < 4u; j++) {
                        a = t - first - j * T;
                        if (a < 0 || a > 90) continue;
                        if (bn[j] > 0 && a < 4 + bn[j]) v = a < 4 ? pk[j] * .5 * a / 4 : 0;
                        else if (a -= bn[j] > 0 ? 4 + bn[j] : 0, a < rise[j]) v = pk[j] * a / rise[j];
                        else v = pk[j] * (a < 60 ? 1 : (90 - a) / 30);
                    }
                    raw = (uint32_t)(10 + (v > 0 ? v : 0) + fr(0, 8));
                    fm1_ms = (uint32_t)t;
                    smk__pad(15, raw);
                    c96 = raw > fm1_in.pad_base[15] + SMK_FN_ON ? c96 + 1u : 0u;
                    if (!c96) up = 1;
                    if (c96 == 3u && up && m < 4u && (!m || t - old[m - 1u] > 91)) old[m++] = ceil(t / 15) * 15, up = 0;
                }
                if (smk_tap_n != 4u) { miss++; continue; }
                bpm = (180000u + (smk_tap_ms[3] - smk_tap_ms[0]) / 2u) / (smk_tap_ms[3] - smk_tap_ms[0]);
                bold = m == 4u ? (uint32_t)(180000.0 / (old[3] - old[0])) : 0u;
                if (fabs((double)bpm - BPM[k]) > en) en = fabs((double)bpm - BPM[k]);
                if (m == 4u && fabs((double)bold - BPM[k]) > eo) eo = fabs((double)bold - BPM[k]);
                sn += fabs((double)bpm - BPM[k]) / BPM[k], so += m == 4u ? fabs((double)bold - BPM[k]) / BPM[k] : 0, c++;
            }
            printf("yei pads:   four taps at %3u BPM: at most %.0f off (before: %.0f)\n", BPM[k], en, eo);
            wn = en / BPM[k] > wn ? en / BPM[k] : wn, wo = eo / BPM[k] > wo ? eo / BPM[k] : wo;
        }
        snprintf(b, sizeof b, "TAP's tempo, 60 .. 300 BPM: %.2f %% off on average, %.1f %% at most (before: %.2f, %.1f), %u runs not 4 taps", 100 * sn / c,
                 100 * wn, 100 * so / c, 100 * wo, miss);
        check(b, wn < 0.04 && sn / c < 0.001 && !miss);
    }
    {   /* TAP: a minute of brushes and noise; a finger resting on the pad before it taps: the press's time, not the rest's */
        fresh(1, 0xFFFFu);
        smk_pad_tap = 16;
        smk_tap_n = 0;
        idle_lv = 20;
        rs = 5;
        spikes = 1;
        for (i = j = 0; i < 25000u; i++) {
            tr[0] = i % 200u > 150u ? 40 : 0;
            smk__pad(15, sample(0));
            j += smk_tap_n, smk_tap_n = 0;
        }
        snprintf(b, sizeof b, "TAP: a minute of brushes (40 of 1023), noise and lone spikes: %u", j);
        check(b, j == 0);
        spikes = 0;
        fresh(1, 0xFFFFu);
        smk_pad_tap = 16;
        smk_tap_n = 0;
        for (i = 0; i < 200u; i++) smk__pad(15, 10);
        for (i = 0; i < 100u; i++) fm1_ms = 1000u + i * 12u / 5u, smk__pad(15, 50);      /* 240 ms at rest on it */
        for (i = 0; i < 20u; i++) fm1_ms = 1240u + i * 12u / 5u, smk__pad(15, 400);
        check("TAP: a finger that rested 240 ms on the pad: the press's time", smk_tap_n == 1u && smk_tap_ms[0] >= 1236u && smk_tap_ms[0] <= 1243u);
        smk_pad_tap = 0;
    }
    {   /* (0.9.6) the buttons' lights: the part of the time each is lit, by LIGHTS: off, a courtesy light, lit */
        static const uint8_t GLOW[3] = {0, 1, 4};
        uint32_t g, i, col, k, ok = 1;
        for (g = 0; g < 3u; g++) {
            uint32_t on[SMK_NLED] = {0};
            for (i = 0; i < SMK_NLED; i++)
                fm1_led[i] = (uint8_t)(i % 3u);
            smk_glow = GLOW[g];
            for (k = 0; k < 2u; k++)                    /* (two frames, a group each) */
                for (smk__leds(), col = 0; col < 16u; col++)
                    for (i = 0; i < SMK_NLED; i++)      /* (smk__shift's word) */
                        if ((SMK_LEDC[i] >> 4) == smk_grp)
                            on[i] += !((SMK_COLW(col) & (col < smk_glow ? smk_ledg : smk_ledw)[smk_grp]) >> (SMK_LEDC[i] & 15u) & 1u);
            for (i = 0; i < SMK_NLED; i++)
                ok &= on[i] == (i % 3u == 0 ? 0u : i % 3u == 1u ? 16u : GLOW[g]);
        }
        check("the buttons' lights: LIGHTS OFF none, LOW 1/16, HIGH 1/4 of a lit one's time; a dark one dark", ok);
    }
    printf("yei pads: %s (%d FAIL)\n", bad ? "FAILED" : "all ok", bad);
    return bad != 0;
}
