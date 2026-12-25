/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.6.4: J-PRO (POLYMOD, eng_polymod.c) against the service manual of the original five-voice (revision 3):
 * what is measured here, and in brackets the original's figure. Each line prints 0.6.3's too (PM_LAW 0: what a sound
 * saved before plays through).
 *   the filter: it sings from 8.25 of the dial (between 7 and 9.5), over the whole cutoff range, in tune (1 V an octave);
 *   KEY TRACK 0 / a fifth / 1 : 1; POLY MOD: the envelope to A's pitch (+2.7 octaves at 5, +4 at 10), B to it (+-7 .. 8
 *   semitones, a saw 0 .. +13 / 16) and to the filter (+-3.2 .. 3.8 octaves), the pulse's width (all but the ends), its
 *   height (the saw's), the volume's law (a release 40 dB down in ~2.2 time constants), SYNC's rubbish between the
 *   harmonics (13 dB less than 0.6.3), the filter envelope on its own; every preset by the new laws; random sounds
 *   bounded; CPU a voice.
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_pro_test tests/yei_pro_test.c -lm   (CPU=1: ns too) */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main

static int fails;
#define CHK(ok, ...) do { int ok_ = (ok); printf("yei pro: "); printf(__VA_ARGS__); printf("  %s\n", ok_ ? "ok" : "FAIL"); fails += !ok_; } while (0)

static void load(track_t *t, uint32_t pi)               /* as ui.c apply_preset_to, with the extras */
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    host_preset(t, ENGI_POLYMOD, pi);
    yei_preset_x(t->p, ENGI_POLYMOD, pi);
}
static track_t *plain(int law)                          /* INIT, A alone, the filter open and still */
{
    track_t *t = &trk[0];
    host_tracks_init();
    memset(t->v, 0, sizeof t->v);
    load(t, 4);
    t->p[P_E0] = t->p[P_E1] = 0, t->p[P_E2] = 0, t->p[P_E3] = 0, t->p[P_E4] = 0;
    t->p[P_E6] = 127, t->p[P_E7] = 0;
    t->p[P_ATK] = 0, t->p[P_SUS] = 127, t->p[P_REL] = 0, t->p[P_ED_FLT] = 0;
    t->p[PM_LAW] = law;
    t->p[PM_FATK] = 0, t->p[PM_FDEC] = 0, t->p[PM_FSUS] = 127, t->p[PM_FREL] = 0;
    return t;
}
static voice_t *vo(track_t *t)                          /* the voice that sounds */
{
    uint32_t i;
    for (i = 0; i < NVOICE && !t->v[i].active; i++)
        ;
    return &t->v[i % NVOICE];
}
static double buf[2 * FS];
static void render(track_t *t, double *x, uint32_t n)
{
    int32_t o[CTL];
    uint32_t f, i;
    for (f = 0; f < n; f += CTL) {
        engine_block(t);
        track_render(t, o, CTL);
        for (i = 0; i < CTL && f + i < n; i++)
            if (x)
                x[f + i] = o[i];
    }
}
/* the turns A's phase makes in 1000 blocks (under 1378 Hz: less than one a block) */
static double pitch_a(track_t *t)
{
    double s = 0;
    uint32_t b, was = vo(t)->ph[0];
    int32_t o[CTL];
    for (b = 0; b < 1000u; b++) {
        engine_block(t);
        track_render(t, o, CTL);
        s += (uint32_t)(vo(t)->ph[0] - was), was = vo(t)->ph[0];
    }
    return s;
}
/* .. as a note, semitones */
static double st_of(double turns) { return 69.0 + 12.0 * log2(turns / 4294967296.0 / (1000.0 * CTL / FS) / 440.0); }

/* ---- the filter alone: struck, then left */
static double ring(int law, int32_t cut, int32_t res, double *hz)
{
    int32_t st[5] = {0}, i, y, py = 0, gk = lad_gk(cut), k = res * 15600 / 127;
    pro_coef_t q;
    double pk = 0, first = 0, last = 0;
    uint32_t n = 0;
    pro_coef(&q, cut, (uint32_t)res * 312682u / 1000u);
    for (i = 0; i < 6 * (int32_t)FS; i++) {
        int32_t x = i < 400 ? 16000 : 0;
        y = law ? pro_filter(x, st, &q) : lad4(x, st, gk, k);
        if (i > 4 * (int32_t)FS) {
            pk = abs(y) > pk ? abs(y) : pk;
            if (py < 0 && y >= 0) {
                double at = i - (double)y / (y - py);
                if (!n++)
                    first = at;
                last = at;
            }
        }
        py = y;
    }
    *hz = n > 2 ? (n - 1) * FS / (last - first) : 0;
    return pk;
}
static void filter(void)
{
    static const uint8_t C[] = {8, 20, 40, 60, 80, 100, 112, 124};
    uint32_t i, law;
    for (law = 0; law < 2u; law++)
        for (i = 0; i < NELEM(C); i++) {
            double f0 = 30.0 * pow(16000.0 / 30.0, C[i] / 127.0), hz = 0, pk = ring((int)law, C[i] << 8, 127, &hz), ct, h;
            int32_t r;
            ct = hz > 0 ? 1200 * log2(hz / f0) : 0;
            for (r = 60; r < 127 && ring((int)law, C[i] << 8, r, &h) < 400; r++)
                ;
            if (law)
                CHK(pk > 3000 && fabs(ct) < 12 && r >= 103 && r <= 108, "filter at %5.0f Hz, RES 10: sings, peak %5.0f, %+5.1f cents; from %.2f of the dial (7 .. 9.5)", f0, pk, ct, r / 12.7);
            else if (pk < 400)
                printf("yei pro:   (0.6.3 at %5.0f Hz: silent)\n", f0);
            else
                printf("yei pro:   (0.6.3 at %5.0f Hz: %+.0f cents, from %.2f)\n", f0, ct, r / 12.7);
        }
}
static double cut_of(const voice_t *v) { return ((int32_t)((uint32_t)v->s[5] >> 15) - 32513) / 256.0 * 9.0588 / 127.0; }   /* octaves */
static void track(void)
{
    static const double W[3] = {0.214, 0, 1};
    int k;
    for (k = 0; k < 3; k++) {
        double c[2];
        int i;
        for (i = 0; i < 2; i++) {
            track_t *t = plain(1);
            t->p[P_E6] = 60, t->p[PM_TRK] = k;
            trk_note_on(t, 48 + 24 * i, 100);
            render(t, 0, 640);
            c[i] = cut_of(vo(t));
        }
        CHK(fabs((c[1] - c[0]) / 2 - W[k]) < 0.005, "KEY TRACK %d: the filter follows %.3f octaves an octave (%.2f)", k, (c[1] - c[0]) / 2, W[k]);
    }
}
static void polym(void)
{
    static const struct { int am, law; double want, tol; } E[4] = {{64, 1, 32.6, 0.7}, {127, 1, 48, 0.5}, {64, 0, 0, 99}, {127, 0, 0, 99}};
    double d;
    int i;
    for (i = 0; i < 4; i++) {
        track_t *t = plain(E[i].law);
        double r;
        trk_note_on(t, 24, 100);
        render(t, 0, 640);
        r = st_of(pitch_a(t));
        t = plain(E[i].law);
        t->p[P_E4] = E[i].am, t->p[P_E5] = PMR_EA;
        trk_note_on(t, 24, 100);
        render(t, 0, 640);
        d = st_of(pitch_a(t)) - r;
        if (E[i].law)
            CHK(fabs(d - E[i].want) < E[i].tol, "POLY MOD %3d, the envelope to A: %+.1f semitones (%+.1f)", E[i].am, d, E[i].want);
        else
            printf("yei pro:   (0.6.3 at %d: %+.1f)\n", E[i].am, d);
    }
    {
        double u = 12 * log2(pro_exp(1u << 24, mulq15(32767, 127 * 161)) / 16777216.0), l = 12 * log2(pro_exp(1u << 24, mulq15(-32768, 127 * 161)) / 16777216.0),
               s = 12 * log2(pro_exp(1u << 24, mulq15(65535, 127 * 161)) / 16777216.0), f = mulq15(32767, 127 * 99) / 256.0 / 127 * 9.0588;
        CHK(u > 7 && u < 8 && l < -7 && l > -8 && s > 13 && s < 16, "POLY MOD 10, B to A: a triangle %+.1f .. %+.1f semitones (+-7 .. 8), a saw 0 .. %+.1f (13 .. 16)", l, u, s);
        CHK(f > 3.2 && f < 3.8, "POLY MOD 10, B to the filter: a triangle +-%.2f octaves (3.2 .. 3.8), a saw 0 .. %.1f", f, 2 * f);
    }
}
static double duty(int law, int ps, int rt, int am, double *pp)
{
    track_t *t = plain(law);
    double lo = 1e9, hi = -1e9;
    uint32_t i, n = 0;
    t->p[P_E0] = 1, t->p[P_ED_FX] = ps, t->p[P_E5] = rt, t->p[P_E4] = am;
    trk_note_on(t, 36, 100);
    render(t, 0, FS / 2);
    render(t, buf, FS / 2);
    for (i = 0; i < FS / 2u; i++)
        lo = buf[i] < lo ? buf[i] : lo, hi = buf[i] > hi ? buf[i] : hi;
    for (i = 0; i < FS / 2u; i++)
        n += buf[i] > (lo + hi) / 2;
    *pp = hi - lo;
    return 100.0 * n / (FS / 2u);
}
static void pulse(void)
{
    double pp, ps, a, b, c, e, oa, ob, oe;
    track_t *t = plain(1);
    uint32_t i;
    trk_note_on(t, 36, 100);
    render(t, 0, FS / 2);
    render(t, buf, FS / 2);
    for (a = b = i = 0; i < FS / 2u; i++)
        a = buf[i] < a ? buf[i] : a, b = buf[i] > b ? buf[i] : b;
    ps = b - a;
    oa = duty(0, -64, PMR_EA, 0, &pp), ob = duty(0, 63, PMR_EA, 0, &pp), oe = duty(0, 0, PMR_EPW, 127, &pp);
    printf("yei pro:   (0.6.3: width %.1f .. %.1f %%, POLY MOD to %.1f, height %.2f of the saw's)\n", ob, oa, oe, pp / ps);
    a = duty(1, -64, PMR_EA, 0, &pp), b = duty(1, 63, PMR_EA, 0, &pp), e = duty(1, 0, PMR_EPW, 127, &pp), c = duty(1, 0, PMR_EA, 0, &pp);
    CHK(fabs(a + b - 100) < 1 && fmin(a, b) < 5 && fmin(a, b) > 3 && fabs(c - 50) < 0.5, "the pulse %.1f .. %.1f %% wide, %.1f in the middle", fmin(a, b), fmax(a, b), c);
    CHK(fabs(fabs(e - 50) - 46) < 1, "POLY MOD 10, the envelope to the width: %.1f %%", e);
    CHK(fabs(20 * log10(pp / ps)) < 0.8, "the pulse's height against the saw's: %+.2f dB (0)", 20 * log10(pp / ps));
}
/* the signal clean, only the feedback bent (the Rev 3's chip): a sine through the filter, its level and what is not it */
static double sine(int32_t amp, int32_t res, double *thd)
{
    int32_t st[5] = {0}, i, N = 44100, cut = 60 << 8;
    pro_coef_t q;
    double re = 0, im = 0, p = 0, a;
    pro_coef(&q, cut, (uint32_t)res * 312682u / 1000u);
    for (i = 0; i < 2 * N; i++) {
        double w = 2 * M_PI * 100.0 * i / FS, y = pro_filter((int32_t)lrint(amp * sin(w)), st, &q);
        if (i >= N)
            re += y * cos(w), im += y * sin(w), p += y * y;
    }
    a = 2 * sqrt(re * re + im * im) / N;
    *thd = 10 * log10((p / N - a * a / 2 + 1e-9) / (a * a / 2));
    return 20 * log10(a / amp);
}
static void clean(void)
{
    double d0, d1, d2, g0 = sine(32768, 0, &d0), g1 = sine(1000, 90, &d1), g2 = sine(32768, 90, &d2);
    CHK(d0 < -60 && fabs(g0) < 0.7, "the filter without resonance, two full waves loud: %+.1f dB, distortion %.0f dB (under -60)", g0, d0);
    CHK(g2 - g1 > 0.5, "RES 7, 100 Hz under a 578 Hz cutoff: a loud sound keeps %.1f dB more of its body than a quiet one (over 0.5)", g2 - g1);
}
/* the volume's attack: the envelope chip's curve, half way in a third of the time, the top when the line got there */
static void attack(void)
{
    int law;
    for (law = 0; law < 2; law++) {
        track_t *t = plain(law);
        uint32_t half = 0, top = 0, n = 0, want = (1u << 24) / ENV_LIN[80];
        t->p[P_ATK] = 80;
        trk_note_on(t, 60, 127);
        while (!top && n < 4 * want) {
            render(t, 0, CTL), n++;
            if (!half && vo(t)->env >= 1 << 23)
                half = n;
            if (vo(t)->env >= 1 << 24)
                top = n;
        }
        CHK(abs((int)top - (int)want) <= (int)want / 50 + 2 && fabs(half / (double)top - (law ? 0.33 : 0.5)) < 0.03,
            "%s: ATTACK reaches the top in %u ticks (%u), half way at %.2f", law ? "attack" : "a sound of before 0.6.4", top, want, half / (double)top);
    }
}
static void volume(void)
{
    int law;
    for (law = 0; law < 2; law++) {
        track_t *t = plain(law);
        double tau = -(double)CTL / log(1 - ENV_EXP[100] / 65536.0), a0;
        uint32_t n = 0;
        t->p[P_REL] = 100;
        trk_note_on(t, 60, 127);
        render(t, 0, 3200);
        a0 = vo(t)->env_out;
        trk_note_off(t, 60);
        while (vo(t)->active && vo(t)->env_out > a0 / 100)
            render(t, 0, CTL), n += CTL;
        if (law)
            CHK(n / tau > 2 && n / tau < 2.6, "a release 40 dB down in %.2f time constants (~2.2)", n / tau);
        else
            printf("yei pro:   (0.6.3: %.2f)\n", n / tau);
    }
}
/* what is not a harmonic of f, dB under the whole (0 .. 16 kHz), by a 1 s Blackman-Harris DFT on every Hz: f whole */
static double rubbish(const double *x, double f)
{
    static double re[65536], im[65536];
    double tot = 1e-9, h = 1e-9;
    uint32_t N = 65536, i, j, l;
    for (i = 0; i < N; i++) {
        double p = 2 * M_PI * i / N;
        re[i] = i < 2 * FS ? x[i] * (0.35875 - 0.48829 * cos(p) + 0.14128 * cos(2 * p) - 0.01168 * cos(3 * p)) : 0, im[i] = 0;
    }
    for (i = 1, j = 0; i < N; i++) {
        uint32_t b = N >> 1;
        for (; j & b; b >>= 1)
            j ^= b;
        j ^= b;
        if (i < j) {
            double q = re[i]; re[i] = re[j], re[j] = q;
        }
    }
    for (l = 2; l <= N; l <<= 1)
        for (i = 0; i < N; i += l)
            for (j = 0; j < l / 2; j++) {
                double w = -2 * M_PI * j / l, c = cos(w), s = sin(w), a = re[i + j + l / 2], b = im[i + j + l / 2];
                double u = a * c - b * s, v = a * s + b * c;
                re[i + j + l / 2] = re[i + j] - u, im[i + j + l / 2] = im[i + j] - v;
                re[i + j] += u, im[i + j] += v;
            }
    for (i = 20; i < N * 16000u / FS; i++) {
        double hz = (double)i * FS / N, k = floor(hz / f + 0.5), e = re[i] * re[i] + im[i] * im[i];
        tot += e;
        if (fabs(hz - k * f) < 4.5 * FS / N)
            h += e;
    }
    return 10 * log10((tot - h) / tot + 1e-12);
}
static void sync_(void)
{
    static const uint8_t N[3] = {48, 72, 96};
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        double r[3];
        int k;
        for (k = 0; k < 3; k++) {                       /* 0.6.3, now, now without SYNC */
            track_t *t = plain(k > 0);
            t->p[P_E0] = k < 2 ? 2 : 0;
            t->p[P_E4] = k < 2 ? (k ? 9 : 70) : 0, t->p[P_E5] = PMR_EA;   /* A about 6 semitones up */
            trk_note_on(t, N[i], 100);
            render(t, 0, FS / 2);
            render(t, buf, 2 * FS);
            r[k] = rubbish(buf, pitch_inc(N[i] * 16u) * (double)FS / 4294967296.0);
        }
        CHK(r[1] < r[0] - 10, "SYNC, note %u: between the harmonics %.1f dB (0.6.3: %.1f; no SYNC: %.1f)", N[i], r[1], r[0], r[2]);
    }
}
static void fenv(void)
{
    track_t *t = plain(1);
    double c0, c1;
    int32_t a;
    t->p[P_E6] = 40, t->p[P_ED_FLT] = 32, t->p[PM_FDEC] = 90, t->p[PM_FSUS] = 0;
    trk_note_on(t, 60, 100);
    render(t, 0, CTL);
    c0 = cut_of(vo(t));
    render(t, 0, 2 * FS);
    c1 = cut_of(vo(t)), a = vo(t)->env_out;
    CHK(fabs(c0 - c1 - 4.5) < 0.1 && a > 25000, "FILTER ENV 5: %.2f octaves, over while the volume is held (4.5; 0.6.3: 2.3)", c0 - c1);
    t = plain(0);                                       /* a sound of before: the faders', until an F- knob is touched */
    t->p[PM_TRK] = 0;
    CHK(!pro_own(t->p) && pro_fenv(t, vo(t), 12345) == 12345, "a sound of before: the filter follows the volume's envelope");
    t->p[PM_FDEC] = 90;
    CHK(pro_own(t->p), ".. and its own once F-DECAY is turned");
}
static void presets(void)
{
    uint32_t i, k, bad = 0;
    for (i = 0; i < NELEM(POLYMOD_PRESETS); i++) {
        host_tracks_init();
        load(&trk[0], i);
        bad += (trk[0].p[PM_LAW] != (i < POLYMOD_OWN ? 1 : 3)) || trk[0].p[PM_TRK] > 2;   /* (0.7: the original's programs: 3) */
        for (k = 0; k < P_COUNT; k++) {
            const param_desc_t *d = k >= P_E0 ? &ENG_POLYMOD.edit[k - P_E0] : &TP[k];
            if (trk[0].p[k] < d->min || trk[0].p[k] > d->max)
                bad++, printf("  preset %u value %u = %d (%d .. %d)\n", (unsigned)i, (unsigned)k, trk[0].p[k], d->min, d->max);
        }
    }
    CHK(!bad, "%u presets by the new laws, every value in range", (unsigned)NELEM(POLYMOD_PRESETS));
}
static void fuzz(void)
{
    static const uint8_t KN[] = {P_DETUNE, P_ED_FX, P_ED_FLT, P_LRATE, P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LWAVE, P_ATK, P_DEC, P_SUS, P_REL, P_ED_SHP, P_ED_PIT, P_TRANS,
                                 P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7, PM_FATK, PM_FDEC, PM_FSUS, PM_FREL, PM_TRK};
    track_t *t = &trk[0];
    double pk = 0;
    uint32_t i, j, r = 12345, n = getenv("FUZZ") ? (uint32_t)atoi(getenv("FUZZ")) : 3000u;
    int32_t o[CTL];
    host_tracks_init();
    load(t, 0);
    for (i = 0; i < n; i++) {
        for (j = 0; j < 4u; j++) {
            uint32_t id = KN[(r = r * 1664525u + 1013904223u) / 65536u % sizeof KN];
            const param_desc_t *d = id >= P_E0 ? &ENG_POLYMOD.edit[id - P_E0] : &TP[id];
            t->p[id] = (int16_t)(id == PM_TRK ? (r >> 8) % 3u : d->min + (int32_t)((r >> 8) % (uint32_t)(d->max - d->min + 1)));
        }
        trk_note_on(t, 24u + (r >> 12) % 84u, 1u + (r >> 20) % 127u);
        for (j = 0; j < 40u; j++) {
            uint32_t q;
            engine_block(t);
            track_render(t, o, CTL);
            for (q = 0; q < CTL; q++)
                pk = abs(o[q]) > pk ? abs(o[q]) : pk;
        }
        trk_note_off(t, 24u + (r >> 12) % 84u);
    }
    CHK(pk < 5 * 65536 * 2 && pk > 1000, "%u random sounds: the peak of five voices %.0f", n, pk);
}
static void cpu(void)
{
    static const uint8_t N[5] = {48, 55, 60, 64, 71};
    double sum[2] = {0, 0}, mx = 0;
    uint32_t i, j, k, law;
    int32_t o[CTL];
    for (i = 0; i < NELEM(POLYMOD_PRESETS); i++) {
        double ns[2];
        for (law = 0; law < 2u; law++) {
            ns[law] = 1e9;
            for (j = 0; j < 12u; j++) {
                struct timespec a, b;
                track_t *t = &trk[0];
                host_tracks_init();
                memset(t->v, 0, sizeof t->v);
                load(t, i);
                t->p[P_VOICE] = V_POLY, t->p[P_SUS] = 127, t->p[PM_LAW] = (int16_t)law;
                for (k = 0; k < 5u; k++)
                    trk_note_on(t, N[k], 100);
                clock_gettime(CLOCK_MONOTONIC, &a);
                for (k = 0; k < 700u; k++) {
                    engine_block(t);
                    track_render(t, o, CTL);
                }
                clock_gettime(CLOCK_MONOTONIC, &b);
                ns[law] = fmin(ns[law], ((b.tv_sec - a.tv_sec) * 1e9 + b.tv_nsec - a.tv_nsec) / (700.0 * CTL * 5));
            }
            sum[law] += ns[law];
        }
        mx = fmax(mx, ns[1] / ns[0]);
        printf("yei pro:   %-12s %5.1f -> %5.1f ns a sample a voice (%.2f)\n", POLYMOD_PRESETS[i].name, ns[0], ns[1], ns[1] / ns[0]);
    }
    printf("yei pro: CPU: the mean %.2f of 0.6.3's, the most %.2f\n", sum[1] / sum[0], mx);
}
/* (QA Y64-03) the pad PM > FILT pressed over a held note, 12 times at other places of the wave: what it changes (against
 * the same note left alone) comes in gradually. B moved the filter 3.5 octaves within a sample. The largest change of
 * the difference from one sample to the next in the first 8 (later a new pitch moves the edges as well), of the note's own peak */
static double route_1(uint32_t pi, uint32_t k)
{
    static double x[2][256];
    double pk = 0, w = 0, d;
    uint32_t i, r;
    for (r = 0; r < 2u; r++) {
        track_t *t = &trk[0];
        host_tracks_init();
        memset(t->v, 0, sizeof t->v);
        rng_state = 0x1234567u;
        load(t, pi);
        t->p[P_SUS] = 127;
        render(t, 0, (300u + 7u * k) * CTL);
        trk_note_on(t, 48, 100);
        render(t, 0, 200u * CTL);
        render(t, buf, 4000u);
        if (r)
            t->p[P_E5] = t->p[P_E5] == PMR_BFL || t->p[P_E5] == PMR_ALL ? PMR_EA : PMR_BFL;
        render(t, x[r], 256u);
    }
    for (i = 0; i < 4000u; i++)
        pk = fabs(buf[i]) > pk ? fabs(buf[i]) : pk;
    for (i = 0; i < 8u; i++) {
        d = fabs(x[1][i] - x[0][i] - (i ? x[1][i - 1] - x[0][i - 1] : 0));
        w = d > w ? d : w;
    }
    return w / pk;
}
static void route(void)
{
    uint32_t pi, k, at = 0;
    double w = 0, a;
    route_1(0, 0);                      /* (not counted: preset 0 glides, and its first note came from the last test's) */
    for (pi = 0; pi < 24u; pi++)
        for (k = 0; k < 12u; k++) {
            a = route_1(pi, k);
            if (a > w)
                w = a, at = pi;
        }
    CHK(w < 0.2, "POLY MOD > FILTER on or off under a held note: at most %.2f of its peak in a sample (preset %u)", w, (unsigned)at);
}
/* (0.7.9) B in LO FREQ never stops in the original, so each voice of a chord finds it somewhere else: Sawtooth
 * Arpeggiator (video: a held chord whose notes sound one at a time, about a third of B's 1.9 s ramp each, because
 * the saw narrows A's pulse until it shuts). Hypothesis: a voice from silence starts B at its own phase, and B's
 * saw shuts the pulse for over half of its ramp. Elsewhere (B at audio rate) the phase still starts at 0. */
static void lovoice(void)
{
    static const uint8_t N[4] = { 56, 60, 63, 67 };
    track_t *t = &trk[0];
    uint32_t i, j, k, n = 0, quiet = 0, fr = 0;
    uint32_t ph[4];
    double mn = 1.0, pk = 0, e[80];
    host_tracks_init();
    memset(t->v, 0, sizeof t->v);
    load(t, 54);
    for (i = 0; i < 4u; i++)
        trk_note_on(t, N[i], 100);
    for (i = 0; i < NVOICE && n < 4u; i++)
        if (t->v[i].active)
            ph[n++] = t->v[i].ph[1];
    for (i = 0; i < n; i++)
        for (j = i + 1u; j < n; j++) {
            double d = fabs((double)(int32_t)(ph[i] - ph[j])) / 4294967296.0;
            mn = d < mn ? d : mn;
        }
    CHK(n == 4u && mn > 0.05, "Saw Arp, a chord of 4: every voice starts B somewhere else (nearest two %.2f of a turn apart)", mn);
    host_tracks_init();
    memset(t->v, 0, sizeof t->v);
    load(t, 54);
    trk_note_on(t, 60, 100);
    for (k = 0; k < 2u; k++) {                  /* 4 s: two of B's ramps */
        render(t, buf, 2 * FS);
        for (i = 0; i < 40u; i++, fr++) {
            double m = 0;
            for (j = 0; j < FS / 20u; j++) {
                double a = fabs(buf[i * (FS / 20u) + j]);
                m = a > m ? a : m;
            }
            e[fr] = m, pk = m > pk ? m : pk;
        }
    }
    for (i = 0; i < fr; i++)
        quiet += e[i] < pk * 0.05;
    CHK(pk > 200 && quiet * 100u > fr * 50u && quiet * 100u < fr * 85u,
        "Saw Arp, one note 4 s: B's saw shuts A's pulse for most of its ramp (silent %u %% of the time, peak %.0f)",
        (unsigned)(quiet * 100u / fr), pk);
    host_tracks_init();
    memset(t->v, 0, sizeof t->v);
    load(t, 4);
    trk_note_on(t, 60, 100);
    CHK(vo(t)->ph[1] == 0, "a program with B at audio rate: a voice from silence still starts B at 0");
}
int main(void)
{
    filter();
    track();
    polym();
    pulse();
    clean();
    attack();
    volume();
    sync_();
    fenv();
    presets();
    route();
    lovoice();
    fuzz();
    if (getenv("CPU"))
        cpu();
    printf("yei pro: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
