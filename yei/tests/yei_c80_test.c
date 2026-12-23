/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-C80 (eng_dual.c) against the original's service manual (Yei 0.6.4, C80_LAW 1), the engine alone (track_render):
 *   SIN  the sine reaches the output past the filters: BRI and HPF do not move it, C80_SIN does
 *   RES  the resonance at the cutoff, low-pass and high-pass: Q 0.5 (RES 0) .. 5 (127), and never a sound of its own
 *   ENV  the filter envelope: from INITIAL LEVEL to ATTACK LEVEL (1 ms .. 1 s), to 0 and at the key-up to INITIAL LEVEL
 *        (10 ms .. 10 s); the low-pass 2.1 times as far as the high-pass
 *   KEY  C80_LAW 2: both filters an octave an octave; C80_LAW 1: 0.21 and 0.07 of it
 *   MOD  velocity, touch: 3.08 times as far; the touch + 3 dB in ~0.1 s
 *   RING the ring modulator: a sine times the voices (two side tones, the note gone), 0.5 .. 200 Hz, its envelope
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_c80_test tests/yei_c80_test.c -lm
 * With -DC80_BASE it builds on 0.6.3's tree and prints that engine's numbers, no checks. */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main
static int fails;
#ifdef C80_BASE
#define CHK(c, ...) ((void)(c), printf("yei c80 (0.6.3): " __VA_ARGS__), printf("\n"))
#define CUTL 0
#else
#define CHK(c, ...) (printf("yei c80: " __VA_ARGS__), printf("  %s\n", (c) ? "ok" : (fails++, "FAIL")))
#endif
#define T (&trk[0])
/* INIT, one voice, organ-like, the filters open: and what a case sets over it */
static void init(void)
{
    uint32_t i;
    host_tracks_init();
    memset(T->v, 0, sizeof T->v);
    for (i = 0; i < P_E0; i++)
        T->p[i] = TP[i].def;
    host_preset(T, ENGI_DUAL, 23);
    yei_preset_x(T->p, ENGI_DUAL, 23);
    T->p[P_ATK] = 0, T->p[P_SUS] = 127, T->p[P_REL] = 127;
    T->p[P_E3] = 0;                                     /* layer I alone */
    T->p[P_E4] = 127, T->p[P_E5] = 0, T->p[P_E6] = 0, T->p[P_E7] = 0;
    T->at = 0;
    T->rr = 0;
    engine_block(T);
}
static double rec[FS * 2];
static void run(double *y, uint32_t n)                  /* n samples, a multiple of CTL (y 0: thrown away) */
{
    int32_t o[CTL];
    uint32_t b, i;
    for (b = 0; b < n / CTL; b++) {
        engine_block(T);
        track_render(T, o, CTL);
        for (i = 0; y && i < CTL; i++)
            y[b * CTL + i] = o[i];
    }
}
static double tone(const double *y, uint32_t n, double f)   /* the amplitude at f (Hann) */
{
    double a = 0, b = 0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        double w = 1 - cos(2 * M_PI * i / n);
        a += y[i] * w * cos(2 * M_PI * f * i / FS), b += y[i] * w * sin(2 * M_PI * f * i / FS);
    }
    return 2 * sqrt(a * a + b * b) / n;
}
static double rms(const double *y, uint32_t n)
{
    double s = 0;
    uint32_t i;
    for (i = 0; i < n; i++)
        s += y[i] * y[i];
    return sqrt(s / n);
}
static double db(double x) { return 20 * log10(x + 1e-9); }
#define HZ(n) (440.0 * pow(2, ((n) - 69) / 12.0))
/* the filters' cutoffs now, in steps (voice 0) */
static double cutl(void)
{
#ifdef C80_BASE
    voice_t *v = &T->v[0];
    return (v->s[7] + (((v->env >> 9) * T->p[P_ED_FLT]) >> 7) + (((DUAL_IL(v->s[6]) >> 9) * T->p[P_E7]) >> 7) + v->s[3] * 40) / 256.0;
#else
    return (dual_part(T)->cl[0] - 1) / 256.0;
#endif
}
static double cuth(void)
{
#ifdef C80_BASE
    return T->p[P_E6];
#else
    return (dual_part(T)->ch[0] - 1) / 256.0;
#endif
}

static void sine_path(void)
{
    static const int16_t C[4][2] = {{127, 0}, {40, 0}, {10, 0}, {127, 90}};
    double a[4], s;
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        init();
        T->p[P_E0] = 3;
        T->p[P_E4] = C[i][0], T->p[P_E6] = C[i][1];
        trk_note_on(T, 69, 100);
        run(0, 8192), run(rec, 16384);
        a[i] = db(tone(rec, 16384, 440));
    }
    CHK(fabs(a[1] - a[0]) < .1 && fabs(a[2] - a[0]) < .1 && fabs(a[3] - a[0]) < .1,
        "SIN  A4's sine, dB from BRI 127: BRI 40 %.1f, BRI 10 %.1f, HPF 90 %.1f (the original: 0, past the filters)",
        a[1] - a[0], a[2] - a[0], a[3] - a[0]);
#ifndef C80_BASE
    init();
    T->p[P_E0] = 3, T->p[C80_SIN] = 64;
    trk_note_on(T, 69, 100);
    run(0, 8192), run(rec, 16384);
    s = db(tone(rec, 16384, 440)) - a[0];
    CHK(fabs(s + 5.95) < .2, "SIN  its level at half: %.1f dB (-6)", s);
#endif
}

/* the gain at the cutoff against the open filter, a saw at C1: its harmonics around fc, the highest */
static double qof1(int hp, int res, int d)
{
    static double y0[FS * 2];
    double f0 = HZ(24), fc = 30 * pow(16000 / 30.0, 64 / 127.0), g = 0;
    uint32_t h, n = 65536;
    int pass;
    for (pass = 0; pass < 2; pass++) {
        init();
#ifndef C80_BASE
        T->p[C80_LAW] = 1;                              /* (the same filters; 2 would close the open one at C1) */
#endif
        T->p[P_E5] = 0;
        if (pass) {
            T->p[P_E5] = (int16_t)res;
            /* (the key moves the cutoff: back by it) */
            if (hp)
                T->p[P_E6] = 64 + 3 + d;
            else
                T->p[P_E4] = 64 + 9 + d;
        }
        trk_note_on(T, 24, 100);
        run(0, 32768), run(pass ? rec : y0, n);
    }
    h = (uint32_t)(fc / f0 + .5);
    for (h -= 3; h < (uint32_t)(fc / f0 + .5) + 4u; h++) {
        double r = tone(rec, n, f0 * h) / tone(y0, n, f0 * h);
        g = r > g ? r : g;
    }
    return g;
}
static double qof(int hp, int res)                      /* (the cutoffs of three steps: one falls on a harmonic) */
{
    double g = 0, q;
    int d;
    for (d = -1; d < 2; d++)
        q = qof1(hp, res, d), g = q > g ? q : g;
    return g;
}
static void res(void)
{
    double l0 = qof(0, 0), l1 = qof(0, 127), h0 = qof(1, 0), h1 = qof(1, 127), t;
    uint32_t i, c;
    CHK(fabs(l1 - 5) < .3, "RES  low-pass at its cutoff, RES 127: x%.2f (Q 5)", l1);
    CHK(fabs(h1 - 5) < .5, "RES  high-pass at its cutoff, RES 127: x%.2f (Q 5)", h1);
    CHK(h0 < 1.05 && l0 < 1.05, "RES  RES 0: x%.2f, x%.2f around it, no peak (Q 0.5)", l0, h0);
#ifndef C80_BASE
    CHK(dual_k(0) == 65535 && dual_k(127 << 8) == 6554 && abs(dual_k(16256) - 20724) < 60,
        "RES  Q: %.2f at 0, %.2f at 64, %.2f at 127", 65536. / 2 / dual_k(0), 65536. / 2 / dual_k(16384), 65536. / 2 / dual_k(127 << 8));
    /* never self-oscillating: both resonances full on the same cutoff, the waves gone (balance on a sine of level 0) */
    for (c = 10, t = 0; c < 128u; c += 9) {
        init();
        T->p[P_E1] = 3, T->p[C80_SIN] = 0;
        T->p[P_E5] = 127, T->p[C80_HR] = 127;
        T->p[P_E4] = T->p[P_E6] = (int16_t)c;
        trk_note_on(T, 48, 127);
        run(0, 16384);
        T->p[P_E3] = 127;
        run(0, 88192), run(rec, 8192);
        for (i = 0; i < 8192u; i++)
            t = fabs(rec[i]) > t ? fabs(rec[i]) : t;
    }
    CHK(t < 200, "RES  both full on one cutoff, the waves gone: %.0f left at most (never a sound of its own)", t);
#endif
}

/* ms from now until the low-pass is within e steps of c */
static double reach(double c, double e, uint32_t max)
{
    uint32_t b;
    for (b = 0; b < max; b++) {
        run(0, CTL);
        if (fabs(cutl() - c) <= e)
            break;
    }
    return (b + 1) * CTL * 1000.0 / FS;
}
static void env(void)
{
    double c0, c1, h1, c2, h2, t1, t2, t3;
    int k;
#ifdef C80_BASE
    init();
    T->p[P_E4] = 60, T->p[P_E7] = -20, T->p[P_ED_FLT] = 40;
    T->p[P_ATK] = 60, T->p[P_DEC] = 80, T->p[P_REL] = 80, T->p[P_SUS] = 64;
    trk_note_on(T, 60, 100);
    run(0, CTL);
    c0 = cutl();
    for (c1 = 0, k = 0; k < 3000; k++)
        run(0, CTL), c1 = cutl() > c1 ? cutl() : c1;
    c2 = cutl();
    trk_note_off(T, 60);
    run(0, 3 * FS / CTL * CTL);
    CHK(1, "ENV  BRI 60, IL -20, AL 40, SUS half: starts at %.0f, top %.0f, held %.0f, let go %.0f; the high-pass stays", c0, c1, c2, cutl());
#else
    init();
    T->p[P_E4] = 60, T->p[P_E6] = 60, T->p[P_E7] = -20, T->p[P_ED_FLT] = 40;
    T->p[C80_FA] = 84, T->p[C80_FD] = 84, T->p[C80_FR] = 84;
    trk_note_on(T, 60, 100);
    run(0, CTL);
    c0 = cutl();
    t1 = CTL * 1000.0 / FS + reach(100, .01, 4000);
    c1 = cutl(), h1 = cuth();
    t2 = reach(60, .5, 9000);
    run(0, FS / CTL * 4 * CTL);
    c2 = cutl(), h2 = cuth();
    trk_note_off(T, 60);
    t3 = reach(40, .3, 9000);
    CHK(c0 < 41.5 && c1 == 100 && fabs(c2 - 60) < .1 && t3 < 9000,
        "ENV  BRI 60, IL -20, AL 40: from %.1f to %.1f, held %.1f, let go %.1f", c0, c1, c2, cutl());
    CHK(fabs((c1 - c2) / (h1 - h2) - 2.13) < .05, "ENV  the low-pass moves x%.2f as far as the high-pass (2.13: 100K, 47K)", (c1 - c2) / (h1 - h2));
    CHK(fabs(t1 / 97 - 1) < .08 && fabs(t2 / 960 - 1) < .15 && t3 > 700 && t3 < 1100, "ENV  A D R at 84: %.0f, %.0f, %.0f ms (97, 970, 970)", t1, t2, t3);
    for (k = 0; k < 2; k++) {
        init();
        T->p[P_E4] = 60, T->p[P_E7] = -20, T->p[P_ED_FLT] = 40;
        T->p[C80_FA] = T->p[C80_FD] = T->p[C80_FR] = (int16_t)(k * 127);
        trk_note_on(T, 60, 100);
        t1 = reach(100, .01, 4000), t2 = reach(60, .4, 20000);
        trk_note_off(T, 60);
        t3 = reach(40, .2, 20000);
        CHK(k ? fabs(t1 / 1000 - 1) < .06 && t2 > 8000 && t2 < 12000 && t3 > 8000 && t3 < 12000 : t1 < 2.3 && t2 < 13 && t3 < 13,
            "ENV  A D R at %d: %.1f, %.0f, %.0f ms (%s)", k * 127, t1, t2, t3, k ? "1 s, 10 s, 10 s" : "1, 10, 10 ms");
    }
#endif
}

static void key(void)
{
#ifndef C80_BASE
    double c[2], h[2];
    uint32_t i, l;
    for (l = 1; l < 3u; l++) {
        for (i = 0; i < 2u; i++) {
            init();
            T->p[C80_LAW] = (int16_t)l, T->p[P_E4] = 60, T->p[P_E6] = 60;
            trk_note_on(T, i ? 84 : 36, 100);
            run(0, 320);
            c[i] = cutl(), h[i] = cuth();
        }
        c[1] = (c[1] - c[0]) / 127 * log2(16000 / 30.0) / 4, h[1] = (h[1] - h[0]) / 127 * log2(16000 / 30.0) / 4;
        CHK(l > 1 ? fabs(c[1] - 1) < .01 && fabs(h[1] - 1) < .01 : fabs(c[1] - .214) < .005 && fabs(h[1] - .069) < .005,
            "KEY  law %u, C2 to C6: the low-pass %.3f octaves an octave, the high-pass %.3f", l, c[1], h[1]);
    }
#endif
}

static void mods(void)
{
    double c[3], h[3], l0, l1, ms;
    uint32_t i, vv[3];
#ifndef C80_BASE
    static const uint8_t V[3] = {100, 127, 60};
    for (i = 0; i < 3u; i++) {
        init();
        T->p[P_E4] = 60, T->p[P_E6] = 60, T->p[C80_VB] = 127;
        trk_note_on(T, 60, V[i]);
        run(0, 320);
        c[i] = cutl(), h[i] = cuth(), vv[i] = T->v[0].vel;   /* (after the synth's VELOCITY curve) */
    }
    CHK(fabs(c[1] - c[0] - (vv[1] - vv[0]) * .891) < .1 && fabs(c[2] - c[0] + (vv[0] - vv[2]) * .891) < .1 && fabs((c[1] - c[0]) / (h[1] - h[0]) - 3.08) < .05,
        "MOD  velocity %u, %u, %u in the voice, V > BRI full: %+.1f, 0, %+.1f steps, x%.2f the high-pass's (3.08)", vv[2], vv[0], vv[1], c[2] - c[0], c[1] - c[0],
        (c[1] - c[0]) / (h[1] - h[0]));
#endif
    init();
    T->p[P_E0] = 3, T->p[P_E4] = 60, T->p[P_E6] = 20, T->p[P_LRATE] = 0;
    trk_note_on(T, 69, 100);
    run(0, 8192), run(rec, 8192);
    c[0] = cutl(), h[0] = cuth(), l0 = rms(rec, 8192);
    T->at = 127;
    ms = 0;
#ifndef C80_BASE
    for (i = 0; i < 1000u && T->v[0].s[3] < 127 * 256 * 632 / 1000; i++)
        run(0, CTL);
    ms = i * CTL * 1000.0 / FS;
#endif
    run(0, FS / CTL * CTL), run(rec, 8192);
    c[1] = cutl(), h[1] = cuth(), l1 = rms(rec, 8192);
    CHK(fabs((c[1] - c[0]) / (h[1] - h[0]) - 3.08) < .05 && fabs(db(l1 / l0) - 3) < .3 && fabs(ms - 100) < 15,
        "MOD  touch: the low-pass %+.1f steps, the high-pass %+.1f, the level %+.1f dB, 63 %% of it in %.0f ms", c[1] - c[0], h[1] - h[0],
        db(l1 / l0), ms);
}

#ifndef C80_BASE
static void ring(void)
{
    double f0 = HZ(69), a, b, c, fm;
    init();
    T->p[P_E0] = 3;
    trk_note_on(T, 69, 100);
    run(0, 8192), run(rec, 32768);
    a = tone(rec, 32768, f0);
    init();
    T->p[P_E0] = 3;
    T->p[C80_RM] = 127, T->p[C80_RS] = 127;
    trk_note_on(T, 69, 100);
    run(0, FS), fm = dual_part(T)->rinc * (double)FS / 4294967296.0;
    run(rec, 32768);
    b = tone(rec, 32768, f0 - fm), c = tone(rec, 32768, f0 + fm);
    CHK(fabs(fm - 200) < 6 && fabs(db(b / a) + 6) < .5 && fabs(db(c / a) + 6) < .5 && db(tone(rec, 32768, f0) / a) < -50,
        "RING at full, speed 10: %.1f Hz (a guess), the side tones %.1f %.1f dB, the note %.0f dB", fm, db(b / a), db(c / a), db(tone(rec, 32768, f0) / a));
    init();
    T->p[C80_RM] = 64, T->p[C80_RS] = 0, T->p[C80_RD] = 127, T->p[C80_RA] = 84, T->p[C80_RE] = 84;
    trk_note_on(T, 69, 100);
    run(0, 97 * FS / 1000 / CTL * CTL);
    a = dual_part(T)->rinc * (double)FS / 4294967296.0;
    run(0, 3 * FS / CTL * CTL);
    b = dual_part(T)->rinc * (double)FS / 4294967296.0;
    CHK(a > 150 && b < .6, "RING its envelope, DEPTH full: %.0f Hz after ATTACK, %.2f Hz after DECAY", a, b);
}
#endif

#ifndef C80_BASE
/* any values of the sound, eight loud keys: inside the voice's headroom (build it with -fsanitize=signed-integer-overflow
 * -fsanitize=integer-divide-by-zero too) */
static void stress(void)
{
    static const uint8_t ID[] = {C80_FA, C80_FD, C80_FR, C80_HR, C80_SIN, C80_VB, C80_RM, C80_RS, C80_RD, C80_RA, C80_RE,
                                 P_ED_FLT, P_LD_FLT, P_LD_SHP, P_LD_PIT, P_ED_FX, P_LRATE, P_LWAVE, P_SPRD, P_VOICE};
    uint32_t r, i, b, s = 1;
    int32_t o[CTL], pk = 0;
#define RND(lo, hi) ((lo) + (int32_t)((s = s * 1103515245u + 12345u) >> 8) % ((hi) - (lo) + 1))
    for (r = 0; r < 400u; r++) {
        init();
        for (i = 0; i < NELEM(ID); i++)
            T->p[ID[i]] = (int16_t)(RND(0, 2) ? RND(TP[ID[i]].min, TP[ID[i]].max) : RND(0, 1) ? TP[ID[i]].min : TP[ID[i]].max);
        for (i = 0; i < 8u; i++)
            T->p[P_E0 + i] = (int16_t)(RND(0, 2) ? RND(ENG_DUAL.edit[i].min, ENG_DUAL.edit[i].max) : ENG_DUAL.edit[i].max);
        T->at = (uint8_t)RND(0, 127);
        for (i = 0; i < 8u; i++)
            trk_note_on(T, 24 + RND(0, 80), 127);
        for (b = 0; b < 500u; b++) {
            if (b == 300u)
                trk_all_off(T);
            if (b == 150u)
                T->p[P_E4] = (int16_t)RND(0, 127), T->p[P_E6] = (int16_t)RND(0, 127);
            engine_block(T);
            track_render(T, o, CTL);
            for (i = 0; i < CTL; i++)
                pk = abs(o[i]) > pk ? abs(o[i]) : pk;
        }
    }
    CHK(pk < 8 * 8 * 32768, "SAFE 400 sounds at random, eight loud keys: the voices' sum %d at most (%d fits the mix)", pk, 8 * 8 * 32768);
}
#endif

int main(void)
{
    host_tracks_init();
    sine_path();
    res();
    env();
    key();
    mods();
#ifndef C80_BASE
    ring();
    stress();
#endif
    printf("yei c80: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
