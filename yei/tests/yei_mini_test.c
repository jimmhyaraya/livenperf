/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.6.4: J-MINI (LADDER, eng_ladder.c) against its original's service manual, by measuring, with the same
 * sources as the firmware (through hostsim.c). The sounds marked MINI_LAW:
 *   1. the resonance: EMPH 127 sings on CUT's frequency from CUT 20 to 120, and starts to at the same EMPH everywhere;
 *      the low end EMPH takes: 1 / (1 + k), nothing of it given back;
 *   2. the waves as high as each other (the original's 3.5 V); PW: 50, 28.6, 14.3 %;
 *   3. CONTOUR: 8.3 octaves at 63, its own ADS beside the volume's, F-DECAY after the key; TRACK 0, 1/3, 2/3, 1;
 *      the whistle plays its keys in tune; oscillator 3's interval and wave;
 *   4. the oscillators run free: no two notes alike, none much softer;
 *   5. a sound from before 0.6.4: its contour the volume's until F-ATTACK, F-DECAY or F-SUSTAIN is moved; a voice that
 *      goes from the one law to the other while it sounds stays bounded; every factory preset is marked;
 *   6. CPU: a voice against the same sound without the mark (CPU=0: skipped).
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_mini_test tests/yei_mini_test.c -lm */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <math.h>
#include <stdarg.h>
static int fails;
static char mbuf[256];
static const char *msg_(const char *f, ...)
{
    va_list a;
    va_start(a, f);
    vsnprintf(mbuf, sizeof mbuf, f, a);
    va_end(a);
    return mbuf;
}
#define CHK(ok, ...) do { int ok_ = (ok); printf("yei mini: %-104s %s\n", msg_(__VA_ARGS__), ok_ ? "ok" : "FAIL"); fails += !ok_; } while (0)
static track_t *const T = &trk[0];
#define NB 4200u                       /* blocks: 3 s */
static double y[NB * CTL];
/* a plain sound of the new law: one saw, the filter open, no contour */
static void fresh(int law)
{
    uint32_t i;
    memset(T->v, 0, sizeof T->v);
    memset(gl_p, 0, sizeof gl_p);
    T->rr = 0;                                          /* (the first voice) */
    T->eng_req = T->engine = ENGI_LADDER;
    for (i = 0; i < P_COUNT; i++)
        T->p[i] = i < P_E0 ? TP[i].def : 0;
    T->p[P_ATK] = 0, T->p[P_SUS] = 127, T->p[P_REL] = 0, T->p[P_E5] = 127;
    T->p[P_LD_PIT] = T->p[P_LD_FLT] = 0;
    T->p[MINI_LAW] = (int16_t)law;
    T->p[MINI_TRK] = law ? 1 : 0;
    T->mw = 0;
}
static void run(uint32_t b0, uint32_t n)
{
    int32_t o[CTL];
    uint32_t b, i;
    for (b = b0; b < b0 + n; b++) {
        track_render(T, o, CTL);
        for (i = 0; i < CTL; i++)
            y[b * CTL + i] = o[i];
    }
}
/* the ladder alone: the oscillators' phases held at 0 increments would still be heard, so a voice rings from a kick with
 * the mix at nothing: a triangle at its zero crossing, standing still */
static void still(voice_t *v)
{
    v->ph[0] = 0x40000000u;                             /* (osc_tri 0) */
}
/* pitch 0: a frequency and level of what sings after a kick */
static double sing(int cut, int emph, double *amp)
{
    voice_t *v = &T->v[0];
    vmod_t m;
    int32_t o[CTL];
    uint32_t b, i, n = 0, tot = 0;
    double first = -1, last = 0, p = 0, pk = 0;
    fresh(1);
    T->p[P_E0] = 1, T->p[P_E5] = (int16_t)cut, T->p[P_E6] = (int16_t)emph;
    v->gate = 1, v->vel = 100, v->pitch16 = v->pitch_cur = 960;
    mini_note_on(T, v);
    memset(&m, 0, sizeof m);
    m.shape = 64 << 8, m.amp0 = m.amp1 = 32767, m.pitch16 = 960;
    v->s[0] = 1 << 20;
    for (b = 0; b < NB; b++) {
        memset(o, 0, sizeof o);
        still(v);
        ladder_render(T, v, o, CTL, &m);
        for (i = 0; i < CTL; i++, tot++) {
            if (b >= NB * 2u / 3u) {
                if (fabs(o[i]) > pk)
                    pk = fabs(o[i]);
                if (p < 0 && o[i] >= 0) {
                    last = tot - o[i] / (o[i] - p), n++;
                    if (first < 0)
                        first = last;
                }
            }
            p = o[i];
        }
    }
    *amp = pk;
    return n > 1u ? (n - 1u) * (double)FS / (last - first) : 0;
}
static double cut_hz(double c) { return 30.0 * pow(16000 / 30.0, c / 127); }
static double power(uint32_t a, uint32_t n, double f)    /* the level of f in y[a ..] */
{
    double c = 0, s = 0, w = 0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        double h = .5 - .5 * cos(2 * M_PI * (i + .5) / n);
        c += h * y[a + i] * cos(2 * M_PI * f * i / FS), s += h * y[a + i] * sin(2 * M_PI * f * i / FS), w += h;
    }
    return 2 * sqrt(c * c + s * s) / w;
}
static double rms(uint32_t a, uint32_t n)
{
    double e = 0;
    uint32_t i;
    for (i = 0; i < n; i++)
        e += y[a + i] * y[a + i];
    return sqrt(e / n);
}
static double db(double r) { return 20 * log10(r + 1e-12); }

static void t_filter(void)
{
    int c, e, lo = 200, hi = 0;
    double worst = 0, amp, a0 = 1e9, a1 = 0, g0, g;
    for (c = 20; c <= 120; c += 10) {
        double f = sing(c, 127, &amp), ct = 1200 * log2(f / cut_hz(c));
        int on = 0;
        for (e = 114; e <= 127 && !on; e++) {
            double a;
            sing(c, e, &a);
            if (a > 150)
                on = e;
        }
        printf("yei mini:   CUT %3d %7.1f Hz: sings at %7.1f (%+.1f ct) level %.0f, from EMPH %d\n", c, cut_hz(c), f, ct, amp, on);
        if (fabs(ct) > fabs(worst))
            worst = ct;
        a0 = amp < a0 ? amp : a0, a1 = amp > a1 ? amp : a1;
        lo = on < lo ? on : lo, hi = on > hi ? on : hi;
    }
    CHK(fabs(worst) < 8, "EMPH 127 sings on CUT from 53 Hz to 11 kHz: at most %+.1f cents off (before: -72 .. -748)", worst);
    CHK(lo >= 119 && hi <= 123, "it starts at EMPH %d .. %d at every CUT (before: 90 .. never)", lo, hi);
    CHK(a1 / a0 < 1.5, "as loud at every CUT: within %.1f dB", db(a1 / a0));
    fresh(1);
    T->p[P_E0] = 1, T->p[P_E5] = 80;                    /* a triangle at 65 Hz under a filter at 1.6 kHz */
    trk_note_on(T, 36, 30);
    run(0, 1400);
    g0 = power(22050, 22050, 65.406);
    for (e = 64; e <= 127; e += 63) {
        double k = e * 34406 / 127 / 8192.0;
        T->p[P_E6] = (int16_t)e;
        run(0, 1400);
        g = db(power(22050, 22050, 65.406) / g0);
        CHK(fabs(g + db(1 + k)) < 1.0, "the low end at EMPH %d: %.1f dB (the original's %.1f; before %.1f)", e, g, -db(1 + k),
            e == 64 ? -6.0 : -7.9);
    }
}
static void t_waves(void)
{
    static const char *const N[4] = {"SAW", "TRI", "SQR", "PLS"};
    static const struct { int pw; double w; } W[5] = {{0, 50}, {-38, 28.6}, {38, 71.4}, {-63, 14.3}, {63, 85.7}};
    uint32_t w, i, ph;
    int k;
    for (w = 0; w < 4u; w++) {
        int32_t lo = 1 << 30, hi = -(1 << 30);
        for (i = 0, ph = 0; i < 4000u; i++, ph += 10000000u) {
            int32_t s = 0;
            mini_wave(&s, 1, w, ph, 10000000u, 0x80000000u, 32768);
            lo = s < lo ? s : lo, hi = s > hi ? s : hi;
        }
        CHK(hi - lo > 32000 && hi - lo < 33500, "%s: %.2f of the saw's height (before: SQR PLS 0.50)", N[w], (hi - lo) / 32768.0);
    }
    for (k = 0; k < 5; k++) {                           /* the part of a period the pulse is high, filter open */
        uint32_t hi = 0, a = 11025;
        double mx = -1e9, mn = 1e9;
        fresh(1);
        T->p[P_E0] = 3, T->p[P_ED_FX] = (int16_t)W[k].pw;
        trk_note_on(T, 36, 100);
        run(0, 1400);
        for (i = 0; i < 26972u; i++)                    /* (40 periods) */
            mx = y[a + i] > mx ? y[a + i] : mx, mn = y[a + i] < mn ? y[a + i] : mn;
        for (i = 0; i < 26972u; i++)
            hi += y[a + i] > (mx + mn) / 2;
        CHK(fabs(fmin(100.0 * hi / 26972, 100 - 100.0 * hi / 26972) - fmin(W[k].w, 100 - W[k].w)) < 1.0,
            "PULSE, PW %+d: %.1f %% wide (the original's 50, 28.6, 14.3)", W[k].pw, 100.0 * hi / 26972);
    }
}
/* the cutoff a voice's filter has now, in CUT steps */
static double cut_now(void) { return (T->v[0].s[7] - 1) / 256.0; }
static void t_contour(void)
{
    double c0, c1, c2, l1, f, amp;
    int k, n;
    fresh(1);
    T->p[P_E5] = 5, T->p[P_ED_FLT] = 63, T->p[MINI_FDEC] = 90, T->p[MINI_FSUS] = 0;
    trk_note_on(T, 48, 100);
    run(0, 3);
    c1 = cut_now();
    run(3, 2700);
    c0 = cut_now(), l1 = rms(2600 * CTL, 100 * CTL);
    CHK(fabs((c1 - c0) / 14.02 - 8.3) < 0.25, "CONTOUR 63: %.1f octaves (the original's 8.3; before 4.5)", (c1 - c0) / 14.02);
    CHK(T->v[0].env_out > 25000, "the filter closed (CUT %.0f -> %.0f) while the volume holds (%d)", c1, c0, (int)T->v[0].env_out);
    fresh(1);
    T->p[P_E5] = 5, T->p[P_ED_FLT] = 63, T->p[MINI_FDEC] = 80, T->p[MINI_FSUS] = 127, T->p[P_REL] = 100;
    trk_note_on(T, 48, 100);
    run(0, 200);
    c1 = cut_now();
    trk_note_off(T, 48);
    run(0, 90);                                         /* F-DECAY 80: 72 ms its time constant, 65 ms on */
    c2 = cut_now();
    CHK(c1 - c2 > 116 * .5 && c1 - c2 < 116 * .7, "the key let go: the filter falls by F-DECAY (%.0f -> %.0f after 65 ms), the volume by RELEASE", c1, c2);
    for (k = 1; k <= 4; k++) {
        fresh(1);
        T->p[P_E5] = 40, T->p[MINI_TRK] = (int16_t)k;
        trk_note_on(T, 84, 80);                       /* (under the accent) */
        run(0, 4);
        c1 = cut_now() - 40;
        CHK(fabs(c1 / 28.04 - (k - 1) / 3.0) < .01, "TRACK %d: %.2f octaves an octave", k, c1 / 28.04);
    }
    for (n = 36; n <= 72; n += 12) {                    /* the whistle alone, on its keys */
        voice_t *v = &T->v[0];
        double hz = 440 * pow(2, (n - 69) / 12.0), p = 0, first = -1, last = 0;
        int32_t o[CTL];
        uint32_t b, i, z = 0;
        fresh(1);
        T->p[P_E0] = 1, T->p[P_E6] = 127, T->p[MINI_TRK] = 4, T->p[P_E5] = 44;
        trk_note_on(T, (uint32_t)n, 80);
        v->s[0] = 1 << 20;
        for (b = 0; b < NB; b++) {
            still(v);
            track_render(T, o, CTL);
            for (i = 0; i < CTL; i++) {
                if (b > NB / 2u && p < 0 && o[i] >= 0) {
                    last = b * CTL + i - o[i] / (o[i] - p), z++;
                    if (first < 0)
                        first = last;
                }
                p = o[i];
            }
        }
        f = (z - 1u) * (double)FS / (last - first);
        /* (CUT 44 is 16 cents over C4: CUT's own step) */
        CHK(fabs(1200 * log2(f / hz) - 16) < 8, "TRACK FULL, EMPH 127, key %d: whistles at %.1f Hz (%+.0f cents, CUT 44's own +16)", n, f, 1200 * log2(f / hz));
    }
    (void)l1, (void)amp;
}
static void t_osc3(void)
{
    static const int8_t IV[4] = {-12, 0, 7, 12};
    int k;
    for (k = 0; k < 4; k++) {
        double f = 440 * pow(2, (60 + IV[k] - 69) / 12.0), a, b;
        fresh(1);
        T->p[P_E0] = 1, T->p[P_E4] = 0;
        T->p[MINI_O3] = (int16_t)(1 + 1 + 4 * k);
        trk_note_on(T, 60, 60);
        run(0, 1500);
        a = power(8000, 32768, k == 1 ? 3 * f : f);
        T->p[P_E4] = 127;
        if (k == 1)
            T->p[MINI_O3] = (int16_t)(1 + 4 * k);       /* (unison: a saw's 2nd harmonic, which the triangle has not) */
        run(0, 1500);
        b = power(8000, 32768, k == 1 ? 2 * f : f);
        CHK(b > 4 * a + 20, "OSC 3 at %+d: %.1f Hz appears (%.0f -> %.0f)", IV[k], k == 1 ? 2 * f : f, a, b);
    }
}
static void t_free(void)
{
    static double a[8][400];
    double lo = 1e9, hi = 0, r;
    uint32_t i, k, same = 0;
    for (k = 0; k < 24u; k++) {
        fresh(1);
        T->p[P_E3] = T->p[P_E4] = 127, T->p[MINI_O3] = 5;   /* three saws in unison, no detune: the worst case */
        trk_note_on(T, 60, 100);
        run(0, 200);
        r = rms(2000, 4000);
        lo = r < lo ? r : lo, hi = r > hi ? r : hi;
        if (k < 8u) {
            for (i = 0; i < 400u; i++)
                a[k][i] = y[i];
            for (i = 0; i < k; i++)
                same += !memcmp(a[k], a[i], sizeof a[k]);
        }
    }
    CHK(!same && hi / lo < 1.7, "the oscillators run free: 24 notes, none like another, %.1f dB between the loudest and the softest", db(hi / lo));
    {   /* (QA Y64-02) .. whatever the two waves are, PW 0 and 50: a triangle under a square came out near opposite */
        double worst = 0;
        uint32_t w, at = 0;
        for (w = 0; w < 32u; w++) {
            lo = 1e9, hi = 0;
            for (k = 0; k < 16u; k++) {
                fresh(1);
                T->p[P_E0] = w & 3u, T->p[P_E1] = w >> 2 & 3u, T->p[P_ED_FX] = w & 16u ? 50 : 0;
                T->p[P_E2] = 2, T->p[P_E3] = 127, T->p[P_E5] = 60;      /* (dark: the fundamentals) */
                trk_note_on(T, 48, 100);
                run(0, 210);
                r = rms(0, 6600);
                lo = r < lo ? r : lo, hi = r > hi ? r : hi;
            }
            if (hi / lo > worst)
                worst = hi / lo, at = w;
        }
        CHK(worst < 1.33, "the same key 16 times, 16 pairs of waves at PW 0 and 50: at most %.1f dB apart (%u + %u, PW %u)", db(worst), at & 3u, at >> 2 & 3u, at & 16u ? 50u : 0u);
    }
}
static void load(uint32_t pi)
{
    uint32_t i;
    fresh(0);
    for (i = 0; i < P_E0; i++)
        T->p[i] = TP[i].def;
    host_preset(T, ENGI_LADDER, pi);
    yei_preset_x(T->p, ENGI_LADDER, pi);
}
static void t_old(void)
{
    uint32_t pi, i, bad = 0, big = 0;
    double c;
    for (pi = 0; pi < NELEM(LADDER_PRESETS); pi++) {
        load(pi);
        for (i = 0; i < P_COUNT; i++)
            bad += T->p[i] < (i < P_E0 ? TP[i].min : ENG_LADDER.edit[i - P_E0].min) ||
                   T->p[i] > (i < P_E0 ? TP[i].max : ENG_LADDER.edit[i - P_E0].max);
        bad += T->p[MINI_LAW] != 3 || T->p[MINI_TRK] < 1 || T->p[MINI_TRK] > 4 || T->p[MINI_O3] < 1 || T->p[MINI_O3] > 16;
    }
    CHK(!bad, "%u factory presets: marked, every value in its range", (unsigned)NELEM(LADDER_PRESETS));
    fresh(0);                                           /* a sound without the mark: F-SUSTAIN moved: the contour its own */
    T->p[P_E5] = 40, T->p[P_ED_FLT] = 60;
    trk_note_on(T, 60, 100);
    run(0, 600);
    c = power(9600, 8192, 261.63 * 8);
    T->p[MINI_FSUS] = 0, T->p[MINI_FDEC] = 60;
    run(0, 600);
    c /= power(9600, 8192, 261.63 * 8);
    CHK(c > 10, "a sound saved before: F-SUSTAIN 0 closes its filter alone (%.0f dB at 2 kHz)", db(c));
    for (pi = 0; pi < NELEM(LADDER_PRESETS); pi++) {    /* the mark on and off under a sounding note */
        double was;
        load(pi);
        trk_note_on(T, 48, 127);
        run(0, 300);
        was = 0;
        for (i = 0; i < 300u * CTL; i++)
            was = fabs(y[i]) > was ? fabs(y[i]) : was;
        for (i = 0; i < 40u; i++) {
            T->p[MINI_LAW] = (int16_t)(i & 3u);
            run(0, 7);
            for (uint32_t j = 0; j < 7u * CTL; j++)
                big += fabs(y[j]) > 2.5 * was + 2000;
        }
    }
    CHK(!big, "a voice that changes law while it sounds stays bounded");
}
static double ns_of(int law, int emph, double best)
{
    struct timespec a, b;
    int32_t o[CTL];
    uint32_t i, k;
    for (k = 0; k < 2u; k++) {
        double t;
        fresh(law);
        T->p[P_E3] = T->p[P_E4] = 100, T->p[P_E5] = 60, T->p[P_E6] = (int16_t)emph, T->p[P_E7] = 30, T->p[P_E2] = 7;
        T->p[P_ED_FLT] = 30, T->p[P_DEC] = 110, T->p[P_SUS] = 60, T->p[MINI_FDEC] = law ? 110 : 0, T->p[MINI_FSUS] = law ? 20 : 127;
        for (i = 0; i < 8u; i++)
            trk_note_on(T, 40 + 5 * i, 100);
        clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &a);
        for (i = 0; i < 600u; i++)
            track_render(T, o, CTL);
        clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &b);
        t = ((b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec)) / (600.0 * CTL * 8);
        best = t < best ? t : best;
    }
    return best;
}
int main(void)
{
    host_tracks_init();
    t_filter();
    t_waves();
    t_contour();
    t_osc3();
    t_free();
    t_old();
    if (!getenv("CPU") || atoi(getenv("CPU"))) {
        double o = 1e9, n = 1e9;
        for (int k = 0; k < 40; k++)                    /* (in turns: the machine's other work falls on both) */
            o = ns_of(0, 50, o), n = ns_of(1, 50, n);
        CHK(n < 1.7 * o, "CPU: %.1f ns a sample and voice, %.2f x the same sound before 0.6.4 (%.1f)", n, n / o, o);
    }
    printf("yei mini: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
