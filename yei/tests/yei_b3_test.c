/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-B3 (eng_tone.c, eng_wheel.c) against the original's service manual (Yei 0.6.5, TONE_LAW 1), the engine alone
 * (track_render). Each line prints TONE_LAW 0's number too (a sound saved before):
 *   TONE  each bar on the generator's tone, MIDI 24 .. 127: 91 tones, the foldback at both ends, nothing else; tempered
 *   PEDAL tones 1 .. 12 complex: the 3rd harmonic
 *   WHEEL a tone two keys share: one phase, + 3 dB each time (tone_rob), also on a voice taken from another key; no step
 *   BEND  a bar does not change octave with the pitch
 *   PERC  every note of a rolled chord; not with a key still down; FAST and SLOW, 3.5 dB apart, their times; fills again in
 *         34 ms with all keys up; the 1' bar off; NORMAL and SOFT
 *   VIB   3: +-26 cents (V3), smooth; the presets' LFO 6.87 Hz
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_b3_test tests/yei_b3_test.c -lm */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main
static int fails;
#define CHK(c, ...) (printf("yei b3: " __VA_ARGS__), printf("  %s\n", (c) ? "ok" : (fails++, "FAIL")))
#define T (&trk[0])
#define HZ(n) (440.0 * pow(2, ((n) - 69) / 12.0))
static double y[FS * 3];
static void run(double *q, double s)
{
    int32_t o[CTL];
    uint32_t b, i, n = (uint32_t)(s * FS / CTL);
    for (b = 0; b < n; b++) {
        engine_block(T);
        track_render(T, o, CTL);
        for (i = 0; q && i < CTL; i++)
            q[b * CTL + i] = o[i];
    }
}
/* INIT, dry: a registration, a percussion, a law; at rest, the percussion charged */
static void init(uint32_t reg, uint32_t perc, int law)
{
    uint32_t i;
    host_tracks_init();
    memset(T->v, 0, sizeof T->v);
    for (i = 0; i < P_E0; i++)
        T->p[i] = TP[i].def;
    host_preset(T, ENGI_TONE, 23);
    yei_preset_x(T->p, ENGI_TONE, 23);
    T->p[P_ATK] = 0, T->p[P_SUS] = 127, T->p[P_REL] = 20;
    T->p[P_E0] = (int16_t)reg, T->p[P_E4] = (int16_t)perc, T->p[P_E5] = T->p[P_E6] = T->p[P_E7] = 0;
    T->p[TONE_LAW] = (int16_t)law;
    T->rr = 0;
    midi_bend_target[0] = 0;
    run(0, 0.3);
}
static double tone(const double *x, uint32_t n, double f)   /* the amplitude at f (Hann) */
{
    double a = 0, b = 0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        double w = 1 - cos(2 * M_PI * i / n);
        a += x[i] * w * cos(2 * M_PI * f * i / FS), b += x[i] * w * sin(2 * M_PI * f * i / FS);
    }
    return 2 * sqrt(a * a + b * b) / n;
}
static double db(double x) { return 20 * log10(x + 1e-3); }
static void on(uint32_t n) { trk_note_on(T, n, 127); }
static void off(uint32_t n) { trk_note_off(T, n); }
/* the generator's tone of bar k for a key, the manual's rule (1 = MIDI 24), the keys under the manuals as pedals */
static int gen(int note, int k)
{
    static const int O[9] = {-12, 7, 0, 12, 19, 24, 28, 31, 36};
    int f = note - 23 + O[k];
    if (!k && f < 13)
        f += 12;
    while (f < 1)
        f += 12;
    while (f > 91)
        f -= 12;
    return f;
}
static void t_tone(void)
{
    int note, k, i, bad[2] = {0, 0}, law;
    for (law = 0; law < 2; law++)
        for (note = 24; note < 128; note += note < 36 ? 5 : note > 96 ? 7 : 3) {
            double w[92] = {0}, g, tot;
            init(15, 0, law);
            on((uint32_t)note);
            run(0, 0.2), run(y, 0.76);
            for (k = 0; k < 9; k++)
                w[gen(note, k)] += 1;
            for (i = 1, g = 0; i < 92; i++)
                g = fmax(g, w[i] ? tone(y, 32768, HZ(i + 23)) / w[i] : 0);
            for (i = 13; i < 92; i++) {                 /* (1 .. 12: their harmonics, t_pedal) */
                tot = tone(y, 32768, HZ(i + 23)) / g;
                if (note >= 36 && fabs(tot - w[i]) > 0.06)
                    bad[law] += 1, law && printf("  %d: tone %d %.2f, not %.0f\n", note, i, tot, w[i]);
                else if (note < 36 && w[i] && tot < 0.15)   /* (a complex tone's harmonics add or take) */
                    bad[law] += 1;
            }
        }
    CHK(!bad[1] && bad[0], "TONE  FULL, 24 .. 127: every bar on its tone of the 91, at its level, tempered: %d out (before: %d)", bad[1], bad[0]);
}
static void t_pedal(void)
{
    double h[2];
    int law;
    for (law = 0; law < 2; law++) {
        init(0, 0, law), on(28), run(0, 0.2), run(y, 0.7);
        h[law] = db(tone(y, 30000, 3 * HZ(28)) / tone(y, 30000, HZ(28)));
    }
    CHK(h[1] > -12 && h[1] < -7 && h[0] < -40, "PEDAL MIDI 28 (tone 5), 8': its 3rd harmonic %.1f dB (before: %.0f)", h[1], h[0]);
    init(0, 0, 1), on(36), run(0, 0.2), run(y, 0.7);
    h[0] = db(tone(y, 30000, 3 * HZ(36)) / tone(y, 30000, HZ(36)));
    CHK(h[0] < -40, "PEDAL MIDI 36 (tone 13): a sine, %.0f dB", h[0]);
}
static void t_wheel(void)
{
    int law, i;
    double lo[2] = {99, 99}, hi[2] = {-99, -99}, a, l, own = 0, st = 0;
    for (law = 0; law < 2; law++) {
        init(5, 0, law), on(60), run(0, 0.2), run(y, 0.3);
        a = tone(y, 12000, HZ(60));
        for (i = 0; i < 12; i++) {                      /* C3 (its 4'), then C4 (its 8'): 261.6 Hz */
            init(5, 0, law), on(48), run(0, 0.05 + 0.0137 * i), on(60), run(0, 0.2), run(y, 0.3);
            l = db(tone(y, 12000, HZ(60)) / a);
            lo[law] = fmin(lo[law], l), hi[law] = fmax(hi[law], l);
        }
    }
    CHK(lo[1] > 2.8 && hi[1] < 3.2, "WHEEL C3 then C4, the tone both have: %+.1f .. %+.1f dB over one key's (before: %+.1f .. %+.1f)", lo[1], hi[1], lo[0], hi[0]);
    init(5, 0, 1), on(60), run(0, 0.2), run(y, 0.3), a = tone(y, 12000, HZ(60));
    init(5, 0, 1);
    for (i = 0; i < 8; i++)                             /* every voice taken, C4 last: on one that sounded */
        on(48 + (uint32_t)i * 2u + (i > 5)), run(0, 0.1);
    run(y, 0.5);
    for (i = 1; i < 20000; i++)
        own = fmax(own, fabs(y[i] - y[i - 1]));
    on(84), run(y, 0.1);
    for (i = 1; i < 4000; i++)
        st = fmax(st, fabs(y[i] - y[i - 1]));
    run(y, 0.5);
    for (i = 1; i < 20000; i++)
        own = fmax(own, fabs(y[i] - y[i - 1]));
    CHK(st < own * 1.2, "WHEEL a ninth key takes a voice: the largest step %.0f (the chords' own %.0f)", st, own);
    init(5, 0, 1);
    for (i = 0; i < 8; i++)
        on(37 + (uint32_t)i), run(0, 0.03);
    on(48), run(0, 0.03), on(60);                       /* (both on voices that sounded) */
    for (i = 0; i < 8; i++)
        off(37 + (uint32_t)i);
    run(0, 0.6), run(y, 0.3);
    l = db(tone(y, 12000, HZ(60)) / a);
    CHK(fabs(l - 3) < 0.3, "WHEEL the same C3 and C4 on voices taken from other keys: %+.1f dB", l);
}
static void t_bend(void)
{
    int law;
    double d[2];
    for (law = 0; law < 2; law++) {
        init(15, 0, law), on(78), run(0, 0.2), run(y, 0.4);
        d[law] = tone(y, 16000, HZ(114));
        midi_bend_target[0] = 128;
        run(0, 0.2), run(y, 0.4);
        d[law] = db(tone(y, 16000, HZ(114.5)) / d[law]);
    }
    CHK(fabs(d[1]) < 0.3, "BEND  F#5's 1' bar (tone 91) bent 50 cents up: %+.1f dB (before: %+.0f, an octave down)", d[1], d[0]);
}
static double perc_at(double t, uint32_t n) { return tone(y + (uint32_t)(t * FS), 1800, HZ(n)); }
static void t_perc(void)
{
    static const uint8_t N[3] = {60, 64, 67};
    double p[2][3], f0, s0, f, s, soft, b0, b1, b2, q[3];
    int law, i;
    for (law = 0; law < 2; law++) {
        init(0, 2, law);
        for (i = 0; i < 3; i++)
            on(N[i]), run(0, 0.015);
        run(y, 0.13);
        for (i = 0; i < 3; i++)
            p[law][i] = db(tone(y, 5500, HZ(N[i] + 19)) / tone(y, 5500, HZ(N[i])));
    }
    CHK(p[1][2] > p[1][0] - 1 && p[1][1] > p[1][0] - 1 && p[1][0] > -12, "PERC  3RD, C E G 15 ms apart: %.1f %.1f %.1f dB to each 8' (before: %.1f %.1f %.1f)",
        p[1][0], p[1][1], p[1][2], p[0][0], p[0][1], p[0][2]);
    init(0, 2, 1), on(60), run(0, 1.5), on(72), run(y, 0.1);
    f = db(perc_at(0.01, 91) / tone(y, 4000, HZ(72)));
    CHK(f < -40, "PERC  a key while another stays down: none (%.0f dB)", f);
    init(0, 2, 1), on(72), run(y, 2);
    f0 = perc_at(0.0, 91), f = db(perc_at(0.4, 91) / f0), b1 = tone(y + FS / 4, 8000, HZ(72));
    init(0, 6, 1), on(72), run(y, 2);
    s0 = perc_at(0.0, 91), s = db(perc_at(1.55, 91) / s0);
    CHK(fabs(f + 18.3) < 2 && fabs(s + 17.4) < 2, "PERC  FAST after 0.4 s %.1f dB, SLOW after 1.55 s %.1f (0.38 s, 1.55 s)", f, s);
    f = db(f0 / s0);
    CHK(f > 2 && f < 4, "PERC  FAST %.1f dB over SLOW in their first 40 ms (3.5 at the key)", f);
    init(0, 4, 1), on(72), run(y, 1);
    soft = db(perc_at(0, 91) / f0), b2 = tone(y + FS / 4, 8000, HZ(72));
    init(0, 0, 1), on(72), run(y, 1);
    b0 = tone(y + FS / 4, 8000, HZ(72));
    CHK(soft < -5 && fabs(db(b2 / b0)) < 0.2 && db(b1 / b0) < -2.5, "PERC  SOFT %.1f dB, its bars %+.1f; NORMAL's bars %+.1f", soft, db(b2 / b0), db(b1 / b0));
    for (i = 0; i < 3; i++) {
        static const double UP[3] = {0.010, 0.034, 0.3};
        init(0, 2, 1), on(72), run(0, 2), off(72), run(0, UP[i]), on(72), run(y, 0.1);
        q[i] = db(perc_at(0, 91) / f0);
    }
    CHK(q[0] < -15 && q[1] > -12 && q[1] < -5 && fabs(q[2]) < 0.6, "PERC  played again after 10, 34, 300 ms up: %.1f %.1f %.1f dB", q[0], q[1], q[2]);
    init(15, 2, 1), on(60), run(0, 0.5), run(y, 0.3);
    f = db(tone(y, 12000, HZ(96)) / tone(y, 12000, HZ(60)));
    CHK(f < -40, "PERC  the 1' bar is off (%.0f dB)", f);
}
static void t_vib(void)
{
    static double z[8000];
    double lo = 1e9, hi = 0, f, r;
    uint32_t i, n = 0;
    init(0, 0, 1), T->p[P_LD_PIT] = 3, on(84), run(0, 0.5), run(y, 2);
    for (i = 1; i < 2 * FS - CTL; i++)
        if (y[i - 1] < 0 && y[i] >= 0 && n < 8000u) {
            z[n++] = i - 1 + y[i - 1] / (y[i - 1] - y[i]);
            if (n > 8u) {
                f = 8 * FS / (z[n - 1u] - z[n - 9u]);
                lo = fmin(lo, f), hi = fmax(hi, f);
            }
        }
    f = 600 * log2(hi / lo);
    r = LFO_INC[T->p[P_LRATE] & 127] / 4294967296.0 * FS / CTL;
    CHK(fabs(f - 26) < 2 && fabs(r - 6.87) < 0.35, "VIB   DEPTH 3: +-%.1f cents (V3: 26), the presets' LFO %.2f Hz (6.87)", f, r);
}
int main(void)
{
    uint32_t i, bad = 0;
    t_tone(), t_pedal(), t_wheel(), t_bend(), t_perc(), t_vib();
    for (i = 0; i < NELEM(TONE_PRESETS); i++) {
        host_tracks_init();
        host_preset(T, ENGI_TONE, i), yei_preset_x(T->p, ENGI_TONE, i);
        bad += T->p[TONE_LAW] != 1;
    }
    CHK(!bad, "every preset marked TONE_LAW");
    printf("yei b3: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
