/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-C80 (eng_dual.c on shared/engines/je_c80b.c), its two whole channels against the original's service manual, the engine
 * alone (track_render):
 *   SIN  the sine reaches the output past the filters: LPF and HPF do not move it, its level does
 *   RES  the resonance at the cutoff, low-pass and high-pass: Q 0.5 (0) .. 5 (127), and never a sound of its own
 *   ENV  the filters' envelope: from - INITIAL LEVEL to ATTACK LEVEL, back to the cutoffs, at the key-up to - INITIAL
 *        LEVEL; the low-pass 2.1 times as far as the high-pass
 *   KEY  both filters an octave an octave
 *   MOD  the velocity and the touch to the brilliance (3.08 to 1) and to the level
 *   CHN  the channels apart: each its feet, filter and envelopes; MIX; DETUNE; BEND
 *   TON  the 22 tones: each is known again; the sounds of the factory are two of them; none silent, none like another
 *   RING the ring modulator: a sine times the voices (two side tones, the note gone), 0.5 .. 200 Hz, its envelope
 *   ENS  CHORUS and TREMOLO: off the output is the voices' to the bit; on, the sides differ and move; off again, off
 *   OLD  a sound of before (law 0 .. 2) becomes one of these, in range, and sounds
 *   SAFE any values, eight loud keys: inside the headroom
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_c80_test tests/yei_c80_test.c -lm
 * (build it with -fsanitize=signed-integer-overflow -fsanitize=integer-divide-by-zero too) */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main
static int fails;
#define CHK(c, ...) (printf("yei c80: " __VA_ARGS__), printf("  %s\n", (c) ? "ok" : (fails++, "FAIL")))
#define T (&trk[0])
#define V1(x) T->p[C8_V(0, x)]
#define V2(x) T->p[C8_V(1, x)]
/* channel I alone, a saw, organ-like, the filters open and unmoved: and what a case sets over it */
static void init(void)
{
    uint32_t i, k;
    host_tracks_init();
    memset(T->v, 0, sizeof T->v);
    for (i = 0; i < P_E0; i++)
        T->p[i] = TP[i].def;
    host_preset(T, ENGI_DUAL, 23);
    yei_preset_x(T->p, ENGI_DUAL, 23);
    for (k = 0; k < 2u; k++) {
        for (i = 0; i < C8_NV; i++)
            T->p[C8_V(k, i)] = 0;
        T->p[C8_V(k, C8_WAV)] = 1, T->p[C8_V(k, C8_LPF)] = 127, T->p[C8_V(k, C8_S)] = 127, T->p[C8_V(k, C8_LEV)] = 127;
        T->p[C8_V(k, C8_R)] = T->p[C8_V(k, C8_VL)] = T->p[C8_V(k, C8_TI)] = 127;
    }
    T->p[C8_MIX] = 0, T->p[C8_BRI] = T->p[C8_RES] = 64, T->p[C8_FEET] = 7, T->p[C8_DET] = 0, T->p[C8_IPB] = 0;
    T->p[C8_CHO] = T->p[C8_RM] = 0, T->p[P_VOICE] = V_POLY;
    T->at = 0;
    T->rr = 0;
    c8_apart = 0;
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
/* the filters' cutoffs now, in steps (voice 0, channel I) */
static double cutl(void) { return (c8_part(T)->v[0][0].cl - 1) / 256.0; }
static double cuth(void) { return (c8_part(T)->v[0][0].ch - 1) / 256.0; }

static void sine_path(void)
{
    static const int16_t C[4][2] = {{127, 0}, {40, 0}, {10, 0}, {127, 90}};
    double a[4], s;
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        init();
        V1(C8_WAV) = 0, V1(C8_SIN) = 127, V1(C8_LPF) = C[i][0], V1(C8_HPF) = C[i][1];
        trk_note_on(T, 69, 100);
        run(0, 8192), run(rec, 16384);
        a[i] = db(tone(rec, 16384, 440));
    }
    CHK(fabs(a[1] - a[0]) < .1 && fabs(a[2] - a[0]) < .1 && fabs(a[3] - a[0]) < .1,
        "SIN  A4's sine, dB from LPF 127: LPF 40 %.1f, 10 %.1f, HPF 90 %.1f (the original: 0, past the filters)",
        a[1] - a[0], a[2] - a[0], a[3] - a[0]);
    init();
    V1(C8_WAV) = 0, V1(C8_SIN) = 64;
    trk_note_on(T, 69, 100);
    run(0, 8192), run(rec, 16384);
    s = db(tone(rec, 16384, 440)) - a[0];
    CHK(fabs(s + 5.95) < .2, "SIN  its level at half: %.1f dB (-6)", s);
}

/* the gain at the cutoff against the open filter, a saw at C1: its harmonics around fc, the highest */
static double qof(int hp, int res, int gen)
{
    static double y0[FS * 2];
    double f0 = HZ(24), g = 0;
    uint32_t h, n = 65536, hm = 0;
    int pass, d;
    for (d = -1; d < 2; d++) {                          /* (three cutoffs: one falls on a harmonic) */
        for (pass = 0; pass < 2; pass++) {
            init();
            T->p[C8_RES] = (int16_t)gen;                /* (RESONANCE, half of it) */
            if (pass) {
                V1(hp ? C8_RH : C8_RL) = (int16_t)res;
                V1(hp ? C8_HPF : C8_LPF) = (int16_t)(100 + d);
            }
            trk_note_on(T, 24, 100);
            run(0, 32768), run(pass ? rec : y0, n);
        }
        {   /* (the key moves the cutoff: where it is) */
            double fc = 30 * pow(16000 / 30.0, (hp ? cuth() : cutl()) / 127.0);
            hm = (uint32_t)(fc / f0 + .5);
            for (h = hm > 3u ? hm - 3u : 1u; h < hm + 4u; h++) {
                double r = tone(rec, n, f0 * h) / tone(y0, n, f0 * h);
                g = r > g ? r : g;
            }
        }
    }
    return g;
}
#define LW(x) ((x) + ((x) - 100) * 79 / 128.0)          /* (je_c80b.c C8_LAWC) */
static void res(void)
{
    double l0 = qof(0, 0, 0), l1 = qof(0, 127, 127), h0 = qof(1, 0, 0), h1 = qof(1, 127, 127), t = 0, m = qof(0, 127, 64);
    uint32_t i, c;
    CHK(fabs(l1 - 5) < .5, "RES  low-pass at its cutoff, RES L 127: x%.2f (Q 5)", l1);
    CHK(fabs(m - 3.45) < .2, "RES  .. with RESONANCE in the middle: x%.2f (Q 3.45)", m);
    CHK(fabs(h1 - 5) < .5, "RES  high-pass at its cutoff, RES H 127: x%.2f (Q 5)", h1);
    CHK(h0 < 1.05 && l0 < 1.05, "RES  0: x%.2f, x%.2f around it, no peak (Q 0.5)", l0, h0);
    /* never self-oscillating: both resonances full on the same cutoff, the waves gone */
    for (c = 10; c < 128u; c += 9) {
        init();
        V1(C8_RL) = V1(C8_RH) = 127, V1(C8_LPF) = V1(C8_HPF) = (int16_t)c;
        trk_note_on(T, 48, 127);
        run(0, 16384);
        V1(C8_WAV) = 0;
        run(0, 88192), run(rec, 8192);
        for (i = 0; i < 8192u; i++)
            t = fabs(rec[i]) > t ? fabs(rec[i]) : t;
    }
    CHK(t < 200, "RES  both full on one cutoff, the waves gone: %.0f left at most (never a sound of its own)", t);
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
    init();
    V1(C8_LPF) = V1(C8_HPF) = 80, V1(C8_IL) = 40, V1(C8_AL) = 80;     /* (0.36 of a lever's step a step, INITIAL 0.31 of it; the law 1.58) */
    V1(C8_FA) = V1(C8_FD) = V1(C8_FR) = 84;
    trk_note_on(T, 60, 100);
    run(0, CTL);
    c0 = cutl();
    t1 = CTL * 1000.0 / FS + reach(LW(104.4), .1, 8000);
    c1 = cutl(), h1 = cuth();
    t2 = reach(LW(80), .75, 9000);
    run(0, FS / CTL * 12 * CTL);
    c2 = cutl(), h2 = cuth();
    trk_note_off(T, 60);
    t3 = reach(LW(76.3), .45, 9000);
    CHK(c0 < LW(76.3) + 6 && fabs(c1 - LW(104.4)) < .2 && fabs(c2 - LW(80)) < .3 && t3 < 9000 * CTL * 1000.0 / FS,
        "ENV  LPF 80, INITIAL -4, ATTACK +24: from %.1f to %.1f, held %.1f, let go %.1f", c0, c1, c2, cutl());
    CHK(fabs((c1 - c2) / (h1 - h2) - 2.33) < .05, "ENV  the low-pass moves x%.2f as far as the high-pass (2.33: as a recorded one's)", (c1 - c2) / (h1 - h2));
    CHK(t2 > 2200 && t2 < 3700 && t3 > 700 && t3 < 2600, "ENV  D R at 84: %.0f, %.0f ms (2900: three times, as a recorded one's; twice 970)  A %.0f", t2, t3, t1);
    for (k = 0; k < 2; k++) {
        init();
        V1(C8_LPF) = 80, V1(C8_IL) = 40, V1(C8_AL) = 80;
        V1(C8_FA) = V1(C8_FD) = V1(C8_FR) = (int16_t)(k * 127);
        trk_note_on(T, 60, 100);
        t1 = reach(LW(104.4), .1, 40000), t2 = reach(LW(80), .75, 56000);
        trk_note_off(T, 60);
        t3 = reach(LW(76.3), .45, 20000);
        CHK(k ? t1 > 250 && t1 < 5000 && t2 > 21000 && t2 < 36000 && t3 > 10000 && t3 < 25000 : t1 < 6 && t2 < 40 && t3 < 28,
            "ENV  A D R at %d: %.1f, %.0f, %.0f ms", k * 127, t1, t2, t3);
    }
}

static void key(void)
{
    double c[2], h[2];
    uint32_t i;
    for (i = 0; i < 2u; i++) {
        init();
        V1(C8_LPF) = 60, V1(C8_HPF) = 80;
        trk_note_on(T, i ? 84 : 36, 100);
        run(0, 320);
        c[i] = cutl(), h[i] = cuth();
    }
    c[1] = (c[1] - c[0]) / 127 * log2(16000 / 30.0) / 4, h[1] = (h[1] - h[0]) / 127 * log2(16000 / 30.0) / 4;
    CHK(fabs(c[1] - 1) < .01 && fabs(h[1] - 1) < .01, "KEY  C2 to C6: the low-pass %.3f octaves an octave, the high-pass %.3f", c[1], h[1]);
}

static void mods(void)
{
    static const uint8_t V[3] = {100, 127, 60};
    double c[3], h[3], l[3], l0, l1;
    uint32_t i, k;
    for (i = 0; i < 3u; i++) {
        init();
        V1(C8_LPF) = V1(C8_HPF) = 60, V1(C8_IB) = 127;
        trk_note_on(T, 60, V[i]);
        run(0, 4096);
        c[i] = cutl(), h[i] = cuth();
        run(rec, 8192), l[i] = db(rms(rec, 8192));
    }
    CHK(c[1] > c[0] + 5 && c[2] < c[0] - 5 && fabs((c[1] - c[0]) / (h[1] - h[0]) - 3.08) < .08 && l[1] > l[0] + .5 && l[2] < l[0] - 2,
        "MOD  velocity 60, 100, 127, INITIAL BRILLIANCE full: %+.1f, 0, %+.1f steps, x%.2f the high-pass's (3.08); the level %+.1f, 0, %+.1f dB",
        c[2] - c[0], c[1] - c[0], (c[1] - c[0]) / (h[1] - h[0]), l[2] - l[0], l[1] - l[0]);
    for (k = 0; k < 2u; k++) {                          /* (a tone's touch to its LEVEL) */
        init();
        V1(C8_WAV) = 0, V1(C8_TA) = k ? 127 : 0, V1(C8_SIN) = 127, V1(C8_LPF) = 60, V1(C8_HPF) = 75, V1(C8_AB) = 127;
        trk_note_on(T, 69, 100);
        run(0, 8192), run(rec, 8192);
        c[0] = cutl(), h[0] = cuth(), l0 = rms(rec, 8192);
        T->at = 127;
        run(0, FS / CTL * CTL), run(rec, 8192);
        c[1] = cutl(), h[1] = cuth(), l1 = rms(rec, 8192);
        CHK(fabs((c[1] - c[0]) / (h[1] - h[0]) - 3.08) < .08 && fabs(db(l1 / l0) - k * 9) < .3,
            "MOD  touch, AFTER BRILLIANCE full: the low-pass %+.1f steps, the high-pass %+.1f, the level %+.1f dB (%u)",
            c[1] - c[0], h[1] - h[0], db(l1 / l0), k * 9u);
    }
}

static void channels(void)
{
    static const double FT[6] = {.5, 1, 1.498307, 2, 2.996614, 4};
    double a, b, w = 0, c, f;
    uint32_t i;
    for (i = 0; i < 6u; i++) {                          /* I's feet and II's, each alone */
        init();
        V1(C8_WAV) = V2(C8_WAV) = 0, V1(C8_SIN) = V2(C8_SIN) = 127;
        T->p[C8_FEET] = (int16_t)(i + 6 * (5 - i)), T->p[C8_MIX] = 64;
        trk_note_on(T, 57, 100);
        run(0, 8192), run(rec, 32768);
        a = tone(rec, 32768, 220 * FT[i]), b = tone(rec, 32768, 220 * FT[5 - i]), c = rms(rec, 32768) * sqrt(2);
        f = fabs(sqrt(a * a + b * b) / c - 1);
        w = f > w ? f : w;
    }
    CHK(w < .02, "CHN  FEET 16' 8' 5 1/3' 4' 2 2/3' 2' of I and II: each where it says (%.1f %% elsewhere at most)", w * 100);
    init();                                             /* I's low-pass shut, II open; I's release short, II's long */
    V1(C8_LPF) = 0, V1(C8_SIN) = 127, V1(C8_WAV) = 0, V1(C8_R) = 0, V2(C8_R) = 100, V2(C8_WAV) = 1;
    T->p[C8_MIX] = 64, T->p[C8_FEET] = 1 + 6 * 3;
    trk_note_on(T, 57, 100);
    run(0, 8192), run(rec, 16384);
    a = tone(rec, 16384, 220), b = tone(rec, 16384, 440);
    trk_note_off(T, 57);
    run(0, 4096), run(rec, 16384);
    CHK(db(tone(rec, 16384, 220) / a) < -50 && db(tone(rec, 16384, 440) / b) > -12,
        "CHN  0.1 s after the key-up, I's RELEASE 0 and II's 100: I %.0f dB, II %.1f dB", db(tone(rec, 16384, 220) / a), db(tone(rec, 16384, 440) / b));
    init();
    T->p[C8_MIX] = 127, V1(C8_SIN) = 127, V1(C8_WAV) = V2(C8_WAV) = 0;
    trk_note_on(T, 57, 100);
    run(0, 8192), run(rec, 8192);
    CHK(rms(rec, 8192) < 1, "CHN  MIX all II: I gone (%.1f)", rms(rec, 8192));
    init();
    T->p[C8_MIX] = 127, V2(C8_SIN) = 127, V2(C8_WAV) = 0, T->p[C8_DET] = 50, T->p[C8_FEET] = 7;
    trk_note_on(T, 69, 100);
    run(0, 8192), run(rec, 65536);
    f = 440 * pow(2, 50 / 1200.0);
    CHK(tone(rec, 65536, f) > .98 * rms(rec, 65536) * sqrt(2), "CHN  DETUNE II + 50: at %.1f Hz (%.1f %%)", f,
        100 * tone(rec, 65536, f) / rms(rec, 65536) / sqrt(2));
    init();                                             /* BEND: from under the note to it */
    V1(C8_WAV) = 0, V1(C8_SIN) = 127, T->p[C8_IPB] = 127;
    trk_note_on(T, 69, 100);
    run(rec, 2048), a = 0;
    for (i = 256; i < 2047u; i++)
        a += (rec[i] < 0) != (rec[i + 1] < 0);
    a = a / 2 * FS / 1791.0;
    run(0, FS), run(rec, 32768);
    CHK(a < 432 && tone(rec, 32768, 440) > .98 * rms(rec, 32768) * sqrt(2), "CHN  BEND full: %.0f Hz in the first 45 ms, then the note's", a);
}

static void tones(void)
{
    uint32_t k, n, i, bad = 0, quiet = 0;
    double l[2][C8_NT], c;
    for (k = 0; k < 2u; k++)
        for (n = 0; n < C8_NT; n++) {
            init();
            c8_tone(T->p, k, n);
            T->p[C8_MIX] = k ? 127 : 0;
            if (c8_tone_of(T->p, k) != (int32_t)n)
                bad++;
            T->p[C8_V(k, C8_R)] = 99;                   /* (SUSTAIN's: still that tone) */
            if (c8_tone_of(T->p, k) != (int32_t)n)
                bad++;
            T->p[C8_V(k, C8_LPF)] ^= 1;
            if (c8_tone_of(T->p, k) >= 0)
                bad++;
            T->p[C8_V(k, C8_LPF)] ^= 1;
            trk_note_on(T, 60, 100);
            for (i = 0, l[k][n] = -200; i < 8u; i++)
                run(rec, 8192), c = db(rms(rec, 8192)), l[k][n] = c > l[k][n] ? c : l[k][n];
            quiet += l[k][n] < 36;
        }
    CHK(!bad, "TON  the 22 tones known again, a value moved: PANEL (%u wrong)", bad);
    printf("yei c80: TON  loudest 0.2 s of each at C4, dB: I");
    for (n = 0; n < C8_NT; n++)
        printf(" %.0f", l[0][n]);
    printf(" | II");
    for (n = 0; n < C8_NT; n++)
        printf(" %.0f", l[1][n]);
    printf("\n");
    CHK(!quiet, "TON  none silent (%u)", quiet);
    for (i = bad = 0; i < NELEM(DUAL_PRESETS); i++) {
        init();
        host_preset(T, ENGI_DUAL, i);
        yei_preset_x(T->p, ENGI_DUAL, i);
        for (n = 0; n < P_COUNT; n++) {
            const param_desc_t *d = param_desc_of(ENGI_DUAL, n);
            bad += T->p[n] < d->min || T->p[n] > d->max;
        }
    }
    {   /* the SUB OSCILLATOR's vibrato: fine at the start (cents are its 1/16 semitones, Q8, x 6.25 / 256), two octaves at the end, rising */
        int32_t d, a = 0, up = 1;
        for (d = 1; d < 128; d++, a = c8_vib(32767, d - 1))
            up &= c8_vib(32767, d) >= a;
        CHK(up && c8_vib(32767, 5) * 625 / 25600 == 3 && c8_vib(32767, 8) * 625 / 25600 == 9 && c8_vib(32767, 127) > 16 * 256 * 23,
            "VIB  SUB > VCO: %d and %d cents at 5 and 8, %d at the end", (int)(c8_vib(32767, 5) * 625 / 25600), (int)(c8_vib(32767, 8) * 625 / 25600), (int)(c8_vib(32767, 127) / 256 * 25 / 4));
    }
    CHK(!bad, "TON  the factory's %u sounds: every value in its range (%u out)", (unsigned)NELEM(DUAL_PRESETS), bad);
}

static void ring(void)
{
    double f0 = HZ(69), a, b, c, fm;
    init();
    V1(C8_WAV) = 0, V1(C8_SIN) = 127;
    trk_note_on(T, 69, 100);
    run(0, 8192), run(rec, 32768);
    a = tone(rec, 32768, f0);
    init();
    V1(C8_WAV) = 0, V1(C8_SIN) = 127;
    T->p[C8_RM] = 127, T->p[C8_RS] = 127, T->p[C8_RD] = 0;
    trk_note_on(T, 69, 100);
    run(0, FS), fm = c8_part(T)->rinc * (double)FS / 4294967296.0;
    run(rec, 32768);
    b = tone(rec, 32768, f0 - fm), c = tone(rec, 32768, f0 + fm);
    CHK(fabs(fm - 200) < 6 && fabs(db(b / a) + 6) < .5 && fabs(db(c / a) + 6) < .5 && db(tone(rec, 32768, f0) / a) < -50,
        "RING at full, speed 10: %.1f Hz (E), the side tones %.1f %.1f dB, the note %.0f dB", fm, db(b / a), db(c / a), db(tone(rec, 32768, f0) / a));
    init();
    T->p[C8_RM] = 64, T->p[C8_RS] = 0, T->p[C8_RD] = 127, T->p[C8_RA] = 84, T->p[C8_RE] = 84;
    trk_note_on(T, 69, 100);
    run(0, 97 * FS / 1000 / CTL * CTL);
    a = c8_part(T)->rinc * (double)FS / 4294967296.0;
    run(0, 3 * FS / CTL * CTL);
    b = c8_part(T)->rinc * (double)FS / 4294967296.0;
    CHK(a > 150 && b < .6, "RING its envelope, DEPTH full: %.0f Hz after ATTACK, %.2f Hz after DECAY", a, b);
}

/* the ensemble alone: a sine of 440 through it */
static void ens(void)
{
    static int32_t in[CTL], l[CTL], r[CTL];
    uint32_t m, b, i, ph = 0;
    for (m = 1; m < 3u; m++) {
        double el = 0, er = 0, ed = 0, e0 = 0, lo = 1e9, hi = 0;
        init();
        T->p[C8_CHO] = (int16_t)m, T->p[C8_CSP] = 80, T->p[C8_CDP] = 100;
        for (b = 0; b < 4 * FS / CTL; b++) {
            double x = 0;
            for (i = 0; i < CTL; i++, ph += 42852281u)
                in[i] = osc_sine(ph) >> 1;
            c8_ens(T, in, l, r, CTL);
            for (i = 0; i < CTL && b > 200u; i++)
                el += (double)l[i] * l[i], er += (double)r[i] * r[i], ed += (double)(l[i] - r[i]) * (l[i] - r[i]), e0 += (double)in[i] * in[i],
                    x = fabs(l[i]) > x ? fabs(l[i]) : x;
            if (b > 200u && b % 4u == 0u)
                lo = x < lo ? x : lo, hi = x > hi ? x : hi;
        }
        CHK(fabs(db(sqrt(el / er))) < (m == 1u ? 1.5 : 1) && fabs(db(sqrt((el + er) / 2 / e0))) < 3 && ed > .02 * el,
            "ENS  %s: left %+.1f dB, right %+.1f dB of the straight sound, their difference %.1f dB", m == 1u ? "CHORUS" : "TREMOLO",
            db(sqrt(el / e0)), db(sqrt(er / e0)), db(sqrt(ed / el)));
        T->p[C8_CHO] = 0;
        for (b = 0; b < 40u; b++)
            c8_ens(T, in, l, r, CTL);
        CHK(!c8_ens_on(T) && !memcmp(l, in, sizeof in) && !memcmp(r, in, sizeof in), "ENS  .. and off: the straight sound to the bit");
    }
}

static void old(void)
{
    uint32_t r, i, s = 7, bad = 0, quiet = 0;
#define RND(lo, hi) ((lo) + (int32_t)((s = s * 1103515245u + 12345u) >> 8) % ((hi) - (lo) + 1))
    for (r = 0; r < 300u; r++) {
        init();
        for (i = 0; i < P_COUNT; i++)
            if (i >= P_E0 || (i >= P_FM1_ATK && i <= P_FM4_LEVEL) || i == P_ED_FLT || i == P_LD_SHP || i == P_ED_FX || i == P_CHOR)
                T->p[i] = (int16_t)(i >= P_E0 ? RND(0, 127) : RND(TP[i].min, TP[i].max));
        T->p[P_E7] = (int16_t)RND(-64, 63), T->p[P_E2] = (int16_t)RND(-50, 50), T->p[P_SUS] = 100, T->p[P_ATK] = 0;
        T->p[C8_LAW] = (int16_t)RND(0, 2);
        c8_up(T->p);
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(ENGI_DUAL, i);
            if (T->p[i] < d->min || T->p[i] > d->max) {
                if (!bad++)
                    printf("yei c80: OLD  parameter %u = %d, %d .. %d\n", i, T->p[i], d->min, d->max);
            }
        }
    }
    for (r = 0; r < 300u; r++) {                        /* .. and 0.9.5 to 0.9.7's: the same values, fewer */
        int16_t o[P_COUNT];
        init();
        for (i = 0; i < P_COUNT; i++)
            if (c8_desc(i))
                T->p[i] = (int16_t)RND(c8_desc(i)->min, c8_desc(i)->max);
        T->p[C8_CHO] = (int16_t)RND(0, 2), T->p[P_ITYPE] = (int16_t)RND(0, 3), T->p[C8_LAW] = 3;
        for (i = 0; i < P_COUNT; i++)
            o[i] = T->p[i];
        c8_up(T->p);
        for (i = 0; i < 2u; i++) {
            uint32_t k;
            for (k = 0; k < C8_VL; k++)
                bad += T->p[C8_V(i, k)] != (k == C8_WAV ? o[C8_V(i, k)] & 3 : o[C8_V(i, k)]);
            bad += T->p[C8_V(i, C8_VL)] != 127 || T->p[C8_V(i, C8_TI)] != 127 || T->p[C8_V(i, C8_TA)] != (o[C8_V(i, C8_WAV)] & 4 ? 127 : 0);
        }
        bad += T->p[P_ITYPE] || T->p[C8_CHO] != o[C8_CHO] || T->p[C8_KBL] != 64 || T->p[C8_KBH] != 64 || T->p[C8_KLL] != 64 || T->p[C8_KLH] != 64 ||
               T->p[C8_ST] || T->p[C8_TS] || T->p[C8_TF] || T->p[C8_TV] != 16;
    }
    CHK(!bad && T->p[C8_LAW] == 4, "OLD  300 sounds of before at random: every value in its range (%u out)", bad);
}

/* no two voices in tune (0.9.10): II against I, key by key; and INITIAL BRILLIANCE's spike: a firm key's, not a soft one's */
static void apart(void)
{
    double lo = 99, hi = -99, d, b[2][3];
    uint32_t i, j;
    for (i = 0; i < 8u; i++) {
        init();
        c8_apart = 1, T->rr = (uint8_t)i;
        trk_note_on(T, 69, 100);
        run(0, FS / CTL * CTL);
        for (j = 0; j < NVOICE && !T->v[j].gate; j++) {}
        d = (c8_part(T)->dr[j][0] - c8_part(T)->dr[j][1]) / 4096.0;
        lo = d < lo ? d : lo, hi = d > hi ? d : hi;
    }
    CHK(hi < 8 && lo > -8 && hi - lo > .2, "OWN  II against I, wherever a key falls: %.1f .. %.1f cents", lo, hi);
    for (i = 0; i < 2u; i++) {
        init();
        V1(C8_LPF) = 50, V1(C8_IB) = 100;
        trk_note_on(T, 69, i ? 98 : 80);
        run(0, CTL), b[i][0] = cutl();
        run(0, FS / 100 / CTL * CTL), b[i][1] = cutl();
        run(0, FS / 20 / CTL * CTL), b[i][2] = cutl();
    }
    CHK(b[1][0] > b[1][2] + 8 && b[1][1] < b[1][0] - 5 && fabs(b[0][0] - b[0][2]) < .5,
        "KICK a firm key's low-pass at 0, 10, 60 ms: %.0f %.0f %.0f; a soft one's: %.0f %.0f %.0f", b[1][0], b[1][1], b[1][2], b[0][0], b[0][1], b[0][2]);
}
/* the player's levers (0.9.8): KEYBOARD CONTROL, the touch to the SUB OSCILLATOR, SUSTAIN, GLISSANDO, VCF LEVEL, INITIAL LEVEL */
static double keyrms(uint32_t key, uint32_t vel)
{
    trk_note_on(T, key, vel);
    run(0, 8192), run(rec, 8192);
    return db(rms(rec, 8192));
}
static void levers(void)
{
    static const uint8_t KEY[5] = {36, 51, 66, 81, 96};
    double l[5], c[5], d, e;
    uint32_t i, k, q;
    for (k = 0; k < 4u; k++) {                          /* LEVEL and BRILLIANCE, each lever at an end */
        for (i = 0; i < 5u; i++) {
            for (q = 0; q < 2u; q++) {
                init();
                V1(C8_LPF) = k == 3u ? 60 : 95, V1(C8_LEV) = 40;
                if (q)
                    T->p[k == 0u ? C8_KLL : k == 1u ? C8_KLH : k == 2u ? C8_KBL : C8_KBH] = k & 1u ? 127 : 0;
                d = keyrms(KEY[i], 100), e = cutl();
                l[i] = q ? d - l[i] : d, c[i] = q ? e - c[i] : e;
            }
        }
        if (k < 2u)
            CHK(fabs(l[k ? 4 : 0] - (k ? 8.9 : -9)) < .2 && fabs(l[k ? 3 : 1] - (k ? 4.45 : -4.5)) < .2 && fabs(l[2]) < .1 && fabs(l[k ? 0 : 4]) < .1 && fabs(l[k ? 1 : 3]) < .1,
                "KBD  LEVEL %s: %+.1f %+.1f %+.1f %+.1f %+.1f dB at five keys", k ? "HIGH +5" : "LOW -5", l[0], l[1], l[2], l[3], l[4]);
        else
            CHK(fabs(c[k == 3u ? 4 : 0]) > 20 && fabs(c[k == 3u ? 3 : 1]) > 20 && !c[2] && !c[k == 3u ? 0 : 4] && !c[k == 3u ? 1 : 3],
                "KBD  BRILLIANCE %s: %+.1f %+.1f %+.1f %+.1f %+.1f steps", k == 3u ? "HIGH +5" : "LOW -5", c[0], c[1], c[2], c[3], c[4]);
    }
    for (i = 0; i < 3u; i++) {                          /* INITIAL LEVEL 0: every key as loud; VCF LEVEL */
        static const uint8_t V[3] = {30, 84, 127};
        init();
        V1(C8_TI) = 0;
        l[i] = keyrms(60, V[i]);
    }
    CHK(fabs(l[0] - l[1]) < .3 && fabs(l[2] - l[1]) < .1, "TCH  INITIAL LEVEL 0, velocity 30 84 127: %+.2f 0 %+.2f dB", l[0] - l[1], l[2] - l[1]);
    for (i = 0; i < 3u; i++) {
        init();
        V1(C8_VL) = i == 0u ? 127 : i == 1u ? 64 : 0;
        l[i] = keyrms(60, 100);
    }
    CHK(fabs(l[1] - l[0] + 5.95) < .2 && l[2] < -100, "VCA  VCF LEVEL at half %.2f dB, at 0 %.0f", l[1] - l[0], l[2]);
    init();                                             /* the touch: SPEED and VCF */
    T->p[P_LRATE] = 40, T->p[C8_TS] = 127, T->p[C8_TF] = 127, T->p[P_LWAVE] = 0, V1(C8_LPF) = 60;
    trk_note_on(T, 60, 100);
    run(0, FS / CTL * CTL);
    for (i = 0, c[0] = 999, c[1] = -999; i < 1500u; i++)
        run(0, CTL), c[0] = cutl() < c[0] ? cutl() : c[0], c[1] = cutl() > c[1] ? cutl() : c[1];
    q = track_lfo_inc(T), T->at = 127, k = track_lfo_inc(T);
    run(0, FS / CTL * CTL);
    for (i = 0, c[2] = 999, c[3] = -999; i < 1500u; i++)
        run(0, CTL), c[2] = cutl() < c[2] ? cutl() : c[2], c[3] = cutl() > c[3] ? cutl() : c[3];
    CHK(q == LFO_INC[40] && k == LFO_INC[127] && c[1] - c[0] < .01 && c[3] - c[2] > 60, "TCH  full touch: the SUB OSCILLATOR x%.0f as fast, the low-pass %.0f steps wide (%.1f without)",
        (double)k / q, c[3] - c[2], c[1] - c[0]);
    for (i = 0; i < 2u; i++) {                          /* SUSTAIN's TIME; I and II */
        init();
        V1(C8_R) = 40, T->p[C8_ST] = i ? 80 : 0;
        l[0] = keyrms(60, 100);
        trk_note_off(T, 60);
        for (c[i] = 0; c[i] < 9000 && (run(rec, 256), db(rms(rec, 256))) > l[0] - 20; c[i] += 256000. / FS)
            ;
    }
    CHK(c[1] > 3 * c[0], "SUS  RELEASE 40, 20 dB down in %.0f ms; TIME 80: %.0f", c[0], c[1]);
    for (i = 0; i < 2u; i++) {
        init();
        V1(C8_R) = 110, T->p[C8_CHO] = (int16_t)(i * 8);
        (void)keyrms(48, 100);
        trk_note_off(T, 48);
        run(0, 2048), run(rec, 4096), l[0] = db(tone(rec, 4096, 130.81));
        trk_note_on(T, 79, 100);
        run(0, 8192), run(rec, 16384), l[1 + i] = db(tone(rec, 16384, 130.81)) - l[0];
    }
    CHK(l[1] > -12 && l[2] < -40, "SUS  a new key, the one dying: I %+.1f dB, II %+.1f", l[1], l[2]);
    for (i = 0; i < 4u; i++) {                          /* a portamento let go; GLISSANDO: whole semitones all the way */
        uint32_t bad = 0, seen = 0, was = 0;
        int32_t p0;
        init();
        T->p[P_GLIDE] = 100, T->p[C8_CHO] = (int16_t)((i & 1u) * 8 + (i >> 1) * 4), V1(C8_R) = 120, V1(C8_WAV) = 0, V1(C8_SIN) = 127;
        trk_note_on(T, 48, 100);
        run(0, 8192), trk_note_off(T, 48), run(0, 8192);
        trk_note_on(T, 60, 100);
        for (k = 0; k < NVOICE && !(T->v[k].active && T->v[k].note == 60); k++)
            ;
        for (q = 0; q < 200u; q++) {
            run(0, CTL);
            p0 = c8_step(T, je_key16(T, &T->v[k]));
            bad += (i >> 1) && p0 % 16;
            seen += (uint32_t)p0 != was, was = (uint32_t)p0;
        }
        trk_note_off(T, 60);
        p0 = T->v[k].pitch_cur;
        run(0, 16384);
        CHK(!bad && (i & 1u ? T->v[k].pitch_cur > p0 + 16 : T->v[k].pitch_cur == p0) && seen >= 2u,
            "GLS  %s, SUSTAIN %s: let go at %.2f, half a second on %.2f", i >> 1 ? "GLISSANDO" : "PORTAMENTO", i & 1u ? "II" : "I", p0 / 16., T->v[k].pitch_cur / 16.);
    }
}

/* any values of the sound, eight loud keys: inside the voice's headroom */
static void stress(void)
{
    uint32_t r, i, b, s = 1;
    int32_t o[CTL], pk = 0;
    for (r = 0; r < 400u; r++) {
        init();
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(ENGI_DUAL, i);
            uint32_t k, x = 0;
            for (k = 0; k < C8_NV; k++)
                x |= i == C8_V(0, k) || i == C8_V(1, k);
            if (x || i >= P_E0 || i == P_LD_FLT || i == P_LD_PIT || i == P_LRATE || i == P_LWAVE || i == P_SPRD || i == P_VOICE ||
                c8_desc(i))
                T->p[i] = (int16_t)(RND(0, 2) ? RND(d->min, d->max) : RND(0, 1) ? d->min : d->max);
        }
        T->at = (uint8_t)RND(0, 127);
        for (i = 0; i < 8u; i++)
            trk_note_on(T, 24 + RND(0, 80), 127);
        for (b = 0; b < 500u; b++) {
            if (b == 300u)
                trk_all_off(T);
            if (b == 150u)
                V1(C8_LPF) = (int16_t)RND(0, 127), V2(C8_HPF) = (int16_t)RND(0, 127);
            engine_block(T);
            track_render(T, o, CTL);
            for (i = 0; i < CTL; i++)
                pk = abs(o[i]) > pk ? abs(o[i]) : pk;
        }
    }
    CHK(pk < 8 * 8 * 32768, "SAFE 400 sounds at random, eight loud keys: the voices' sum %d at most (%d fits the mix)", pk, 8 * 8 * 32768);
}

int main(void)
{
    host_tracks_init();
    sine_path();
    res();
    env();
    key();
    mods();
    apart();
    channels();
    tones();
    ring();
    ens();
    old();
    levers();
    stress();
    printf("yei c80: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
