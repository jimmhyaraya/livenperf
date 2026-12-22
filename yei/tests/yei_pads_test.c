/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei 0.6: the SMK-37's pads as function buttons (hal/smk_input.h smk__pad_fn): the player's report, a pad of the panel
 * that switches two or three times for one press. The REAL detector on simulated pressure traces (0..1023, a sample a pad
 * every 2.4 ms, as the scan's): ADC noise, the finger's tremble round the old release threshold, a bouncy landing, the
 * rubber's spring back after the release, slow presses; one press = one hit, two taps 120..200 ms apart = two. The pads
 * as notes and J-BEAT's drums: the events of the detector before 0.6 (a copy of it below), sample for sample.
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
static void tap(double peak, double ms) { ramp(0, peak, 7, 0); ramp(peak, peak * 0.8, ms - 17, peak * 0.04); ramp(peak * 0.8, 0, 10, 0); }
static void trace(int k)                           /* one press of the kind (T_DOUBLE*: two) */
{
    double pk = fr(180, 900), g;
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
        tap(fr(180, 900), fr(45, 90));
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
    printf("yei pads: %s (%d FAIL)\n", bad ? "FAILED" : "all ok", bad);
    return bad != 0;
}
