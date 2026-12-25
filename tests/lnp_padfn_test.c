/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.5: the SMK-37's pads as function buttons (hal/smk_input.h smk__pad_fn), from the Yei Edition's own test
 * (yei_pads_test.c), on its player's report: a pad that switches two or three times for one press. The REAL detector on
 * simulated pressure traces (0..1023, a sample a pad every 2.4 ms, as the scan's): ADC noise, the finger's tremble round
 * the old release threshold, a bouncy landing, the rubber's spring back, slow presses; soft (80 of 1023) to hard: one
 * press = one hit, two taps 120..200 ms apart = two. The pads as notes: the events of the detector as it was (a copy of
 * it below), sample for sample. The hit's time (TAP's): from the finger's touch, soft or hard alike.
 *   cc -O1 -w -Ifirmware/hal -o build/host/lnp_padfn_test tests/lnp_padfn_test.c -lm      (N=2000 presses a case) */
#define BOARD_SMK37 1
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../firmware/hal/smk_input.h"

#define DT 2.4                                     /* ms a sample */
static int bad;
static void check(const char *what, int ok)
{
    printf("pad fn: %-92s %s\n", what, ok ? "ok" : "FAIL");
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
enum { T_CLEAN, T_TREMBLE, T_LANDING, T_SPRING, T_SLOW, T_LONG, T_DOUBLE, T_DOUBLE120, T_DOUBLESOFT, T_NKIND };
static const char *const KIND[T_NKIND] = {
    "a clean press", "the finger trembles as it lets go", "a bouncy landing", "the rubber springs back after the release",
    "a slow press, a slow release", "held 0.6 s, the pressure wanders", "two taps 150..200 ms apart = two",
    "two quick taps 120..150 ms apart = two", "two soft taps (80..130) 130..180 ms apart = two"};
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
        g = k == T_DOUBLE ? fr(150, 200) : k == T_DOUBLESOFT ? fr(130, 180) : fr(120, 150);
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

static void fresh(uint32_t pick)
{
    uint32_t i;
    memset((void *)&fm1_in, 0, sizeof fm1_in);
    memset((void *)smk_fn, 0, sizeof smk_fn);
    smk_trim_defaults();
    for (i = 0; i < SMK_NPAD; i++)
        fm1_in.pad_base[i] = 100u;                 /* (fm1_input_init) */
    smk_pad_pick = (uint16_t)pick;
    smk_pick_hits = 0;
    smk_pad_asn = 0;
    memset((void *)smk_pad_note, 0, sizeof smk_pad_note);
}
static uint32_t take(void) { uint32_t h = smk_pick_hits != 0; smk_pick_hits = 0; return h; }

int main(void)
{
    uint32_t n = getenv("N") ? (uint32_t)atoi(getenv("N")) : 2000u, k, i, j, p = 5, oldrep = 0;
    char b[200];
    for (k = 0; k < T_NKIND; k++) {
        uint32_t want = k >= T_DOUBLE ? 2u : 1u, lost = 0, rep = 0, wl = 0, wr = 0;
        old_t o;
        pk_hi = k == T_DOUBLESOFT ? 130 : 900;
        pk_lo = k == T_DOUBLESOFT ? 80 : k == T_SLOW ? 120 : k >= T_DOUBLE ? 130 : 90;
        rs = 77u + k;
        for (i = 0; i < n; i++) {
            uint32_t h = 0, ho = 0;
            if (i % 50u == 0) {                    /* (another pad, its rest level) */
                fresh(0xFFFFu);
                memset(&o, 0, sizeof o);
                o.base = 100;
                idle_lv = fr(4, 40);
                for (tr[0] = j = 0; j < 200; j++) { uint32_t raw = sample(0); smk__pad(p, raw); old_step(&o, raw); }
                take();
            }
            trace((int)k);
            for (j = 0; j < tn; j++) {
                uint32_t raw = sample(j);
                smk__pad(p, raw);
                ho += old_step(&o, raw) > 0;
                h += take();
            }
            lost += h < want, rep += h > want, wl += ho < want, wr += ho > want;
        }
        oldrep += wr;
        snprintf(b, sizeof b, "%s, soft to hard: %u, %u lost, %u repeated (2.4: %u, %u)", KIND[k], n, lost, rep, wl, wr);
        check(b, !lost && !rep);
    }
    pk_hi = 900;
    check("(the traces do make the old detector repeat)", oldrep > n / 10u);
    fresh(0xFFFFu);
    idle_lv = 20;
    rs = 5;
    spikes = 1;
    for (i = j = 0; i < 25000u; i++) {             /* a minute */
        tr[0] = i % 200u > 150u ? 40 : 0;
        smk__pad(p, sample(0));
        j += take();
    }
    spikes = 0;
    snprintf(b, sizeof b, "a minute of brushes (40 of 1023), noise and lone spikes: %u hits", j);
    check(b, j == 0);
    fresh(0xFFFFu);                                /* the pads' job changes with the hit (a pad that opens a mode) */
    for (i = 0; i < 200; i++) smk__pad(p, 10);
    take();
    for (i = j = 0; i < 60; i++) {
        smk__pad(p, 600);
        if (take()) j++, smk_pad_pick = 0;
    }
    check("the pad held while the pads turn to notes: one hit, no note", j == 1 && !fm1_in.pnotes);
    for (i = 0; i < 60; i++) smk__pad(p, 10);
    for (i = 0; i < 60; i++) smk__pad(p, 600);
    check(".. let go and pressed again: its note", fm1_in.pnotes != 0 && !take());
    smk_pad_pick = 0xFFFFu;
    for (i = j = 0; i < 60; i++) smk__pad(p, 600), j += take();
    for (i = 0; i < 60; i++) smk__pad(p, 10), j += take();
    check("a note held while the pads turn to functions: no hit, its note let go", j == 0 && !fm1_in.pnotes);
    {   /* the pads as notes: as before, sample for sample */
        old_t o = {100, 0, 0, 0};
        uint32_t w = SMK_WHITE_NOTE[SMK_WHITE_OF_PAD(p)], ev = 0, diff = 0, was_on = 0;
        fresh(0);
        pk_lo = 60;
        rs = 991;
        for (i = 0; i < n; i++) {
            trace((int)(i % T_NKIND));
            for (j = 0; j < tn; j++) {
                uint32_t raw = sample(j), on;
                int e = old_step(&o, raw);
                smk__pad(p, raw);
                ev += e != 0;
                on = fm1_in.pnotes >> w & 1u;
                diff += e > 0 ? !on || fm1_in.key_vel[SMK_KEY_F3 + w] != e : e < 0 ? on != 0 : on != was_on;
                was_on = on;
            }
        }
        snprintf(b, sizeof b, "the pads as notes (velocity, release): %u events as before, %u differ", ev, diff);
        check(b, ev > n && !diff && !smk_pick_hits);
    }
    for (k = 0; k < T_NKIND; k++) {                /* (2.5.1, QA S25-07) DRUMS > GRID: a step as a function's */
        uint32_t want = k >= T_DOUBLE ? 2u : 1u, wrong = 0, was;
        pk_hi = k == T_DOUBLESOFT ? 130 : 900;
        pk_lo = k == T_DOUBLESOFT ? 80 : k == T_SLOW ? 120 : k >= T_DOUBLE ? 130 : 90;
        rs = 77u + k;
        for (i = 0; i < n; i++) {
            uint32_t h = 0;
            if (i % 50u == 0) {
                fresh(0), smk_pad_grid = 1, idle_lv = fr(4, 40);
                for (tr[0] = j = 0; j < 200; j++) smk__pad(p, sample(0));
            }
            trace((int)k);
            was = fm1_in.pnotes;
            for (j = 0; j < tn; j++)
                smk__pad(p, sample(j)), h += (fm1_in.pnotes & ~was) != 0, was = fm1_in.pnotes;
            wrong += h != want || was;
        }
        snprintf(b, sizeof b, "GRID, %s: %u, %u wrong", KIND[k], n, wrong);
        check(b, !wrong);
    }
    pk_hi = 900;
    fresh(0), smk_pad_grid = 1;                    /* a step held as the page goes, the finger light by then: its key up */
    for (i = 0; i < 60; i++) smk__pad(p, 10);
    for (i = 0; i < 20; i++) smk__pad(p, 600);
    j = fm1_in.pnotes != 0;
    for (i = 0; i < 4; i++) smk__pad(p, 105);
    smk_pad_grid = 0;
    for (i = 0; i < 40; i++) smk__pad(p, 10);
    check("a step let go as the GRID goes: its key up", j && !fm1_in.pnotes);
    {   /* (QA S25-08) a pad held soft to hard as the GRID comes, goes, or both: its key up when let go, once, no step */
        uint32_t lv, m, stuck = 0, twice = 0, next = 0;
        for (lv = 26; lv <= 900; lv += lv < 120 ? 2 : 60)
            for (m = 0; m < 6u; m++) {             /* m & 1: pressed on the GRID; m >> 1: changes while held, 1..3 */
                uint32_t was = 0, h = 0, c;
                fresh(0), smk_pad_grid = m & 1u;
                for (i = 0; i < 200; i++) smk__pad(p, 10);
                for (c = 0; c <= (m >> 1) + 1u; c++) {
                    for (i = 0; i < 40; i++) smk__pad(p, 10 + lv), h += (fm1_in.pnotes & ~was) != 0, was = fm1_in.pnotes;
                    if (c <= m >> 1)
                        smk_pad_grid ^= 1u;
                }
                for (i = 0; i < 60; i++) smk__pad(p, 10), h += (fm1_in.pnotes & ~was) != 0, was = fm1_in.pnotes;
                stuck += was != 0, twice += h > 1u;
                for (i = 0; i < 40; i++) smk__pad(p, 500), h += (fm1_in.pnotes & ~was) != 0, was = fm1_in.pnotes;
                next += !was;
                for (i = 0; i < 60; i++) smk__pad(p, 10);
                stuck += fm1_in.pnotes != 0;
            }
        snprintf(b, sizeof b, "held as the GRID comes or goes, 26..900: %u stuck, %u twice, %u next ones lost", stuck, twice, next);
        check(b, !stuck && !twice && !next);
    }
    {   /* (the Auditor's) any pressure on three pads while the GRID and the pads' jobs come and go: every key up in the end */
        static const int L[14] = {0, 0, 0, 5, 14, 20, 28, 35, 45, 60, 80, 120, 300, 700};
        uint32_t s, q, stuck = 0, hits = 0, was;
        for (s = 1; s <= 10u * n; s++) {
            int lv[3] = {0, 0, 0}, to[3] = {0, 0, 0}, r;
            fresh(0);
            smk_pad_grid = smk_pad_piano = smk_pad_drums = smk_pad_steps = smk_pad_daw = 0;
            for (q = 0; q < SMK_NPAD; q++) fm1_in.pad_base[q] = smk_trim_pad[q][0];
            rs = s * 7919u + 3u;
            for (i = was = 0; i < 700u; i++) {
                if (i < 500u && rnd() % 14u == 0) smk_pad_grid ^= 1u;
                if (i < 500u && s % 3u && rnd() % 25u == 0) smk_pad_pick = (uint16_t)(rnd() & 1u ? 0xFFFFu : rnd());
                if (i < 500u && s % 3u == 2u) {
                    if (rnd() % 50u == 0) smk_pad_piano ^= 1u;
                    if (rnd() % 50u == 0) smk_pad_drums ^= 1u;
                    if (rnd() % 50u == 0) smk_pad_steps ^= 1u;
                    if (rnd() % 80u == 0) smk_pad_daw ^= 1u;
                }
                for (q = 0; q < 3u; q++) {
                    if (rnd() % 9u == 0) to[q] = L[rnd() % 14u];
                    lv[q] += (to[q] - lv[q]) * (int)(1u + rnd() % 4u) / 4;
                    r = (int)smk_trim_pad[q + 3u][0] + (i < 500u ? lv[q] + (int)(rnd() % 5u) - 2 : 0);
                    smk__pad(q + 3u, r < 0 ? 0u : (uint32_t)r);
                }
                hits += (fm1_in.pnotes & ~was) != 0, was = fm1_in.pnotes;
            }
            for (q = r = 0; q < SMK_NPAD; q++) r |= smk_pad_note[q];
            stuck += fm1_in.pnotes || r;
        }
        smk_pad_grid = smk_pad_piano = smk_pad_drums = smk_pad_steps = smk_pad_daw = 0;
        snprintf(b, sizeof b, "at random, the pads' jobs changing under three fingers: %u walks, %u hits, %u stuck", 10u * n, hits, stuck);
        check(b, hits > n && !stuck);
    }
    smk_pad_grid = 0;
    {   /* the hit's time, TAP's */
        static const double PK[3][2] = {{90, 160}, {300, 500}, {800, 1000}};
        double mean[3], hi = -99, lo = 99;
        for (k = 0; k < 3u; k++) {
            double s = 0;
            rs = 31u + k;
            for (i = 0; i < n; i++) {
                double t0 = 1000 + fr(0, 15), rise = fr(4, 12), pk = fr(PK[k][0], PK[k][1]), t, e;
                uint32_t c = 0;
                fresh(0xFFFFu);
                for (j = 0; j < 100; j++) smk__pad(15, 10 + rnd() % 8u);
                take();
                for (t = 1000 - 24; t < 1060; t += DT) {
                    double v = t < t0 ? 0 : t < t0 + rise ? pk * (t - t0) / rise : pk;
                    fm1_ms = (uint32_t)t;
                    smk__pad(15, (uint32_t)(10 + v + fr(0, 8)));
                    c += take();
                }
                if (c != 1u) { check("a tap not counted once", 0); break; }
                e = (double)smk_pick_ms - t0;
                hi = e > hi ? e : hi, lo = e < lo ? e : lo, s += e;
            }
            mean[k] = s / n;
        }
        snprintf(b, sizeof b, "the hit's time, soft / medium / hard: %+.1f %+.1f %+.1f ms from the touch (%+.1f .. %+.1f)", mean[0], mean[1],
                 mean[2], lo, hi);
        check(b, fabs(mean[0] - mean[2]) < 2.5 && lo > -4 && hi < 6);
    }
    printf("%s\n", bad ? "lnp_padfn: FAIL" : "lnp_padfn: ok");
    return bad != 0;
}
