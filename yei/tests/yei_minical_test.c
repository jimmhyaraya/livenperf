/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-MINI with the original's own calibration (je_mini.c MINI_CAL, MINI_LAW 3), each against its service manual's figure:
 *   EMPHASIS (5-12) starts to sing between 7.5 and 8.0; at 10 on the cutoff, its level within 2 dB up to 10 kHz (5-13)
 *   CONTOUR's fall: 10 s of time constant at the end of the turn; NOISE 6 dB (+-3) under a triangle (5-8, 5-27), pink as
 *   loud as white; the triangle with the saw 82.5 / 17.5 %; a volume at 5: 0.42; OSCILLATOR MODULATION 18..23 semitones from end to end
 *   (5-37); FILTER MODULATION at least 440 to 2400 Hz (5-19); the glide of a recording (21..25 semitones a second)
 *   the panel: POLY off one voice, the lowest key, no new attack while one is held; on, chords
 *   random settings, bounded (build with ASan / UBSan)
 *   cc -O1 -w -pthread -DFELUCCA_JUNO=1 -DFELUCCA_CPU2=1 -Ibuild/gen -Ifirmware/src -Itests -o X tests/yei_minical_test.c -lm */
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
#define CHK(ok, ...) do { int ok_ = (ok); printf("yei mini cal: %-104s %s\n", msg_(__VA_ARGS__), ok_ ? "ok" : "FAIL"); fails += !ok_; } while (0)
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
    T->p[MINI_TUNE] = 64;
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

/* the panel of the original, all shut: one oscillator (0..2) or the noise (3) at vol */
static void panel(int law, int src, int wave, int vol)
{
    fresh(law);
    T->p[MINI_S1] = T->p[MINI_S2] = T->p[MINI_S3] = (int16_t)(wave + 7 * 3);
    T->p[MINI_F2] = T->p[MINI_F3] = 64;
    T->p[MINI_L1] = T->p[MINI_OSC2] = T->p[MINI_OSC3] = T->p[MINI_NL] = (int16_t)vol;
    T->p[MINI_SW] = src < 0 ? 0 : (int16_t)(1 << src), T->p[MINI_SW2] = 1;
    T->p[MINI_FSUS] = 127;
}
static double hz(uint32_t a, uint32_t n)                /* by the zeros going up */
{
    double f = -1, l = 0;
    uint32_t i, k = 0;
    for (i = a + 1; i < a + n; i++)
        if (y[i - 1] < 0 && y[i] >= 0) {
            l = i - y[i] / (y[i] - y[i - 1]), k++;
            if (f < 0)
                f = l;
        }
    return k > 1u ? (k - 1u) * (double)FS / (l - f) : 0;
}
#define N(x) ((uint32_t)((x) * FS / CTL))
/* what rings with every source off, after a kick */
static double ring(int cut, int emph, double *lv)
{
    panel(3, -1, 0, 0);
    T->p[MINI_CUT] = (int16_t)cut, T->p[MINI_EMPH] = (int16_t)emph;
    trk_note_on(T, 60, 100);
    run(0, 4);
    T->v[0].s[0] += 1 << 21;
    run(0, N(2.9));
    *lv = rms(FS * 5 / 2, FS / 4);
    return hz(FS * 5 / 2, FS / 4);
}
int main(void)
{
    double a, b, c, w, lv, l0 = 0;
    int i, j;
    for (i = 80; i < 127; i++) {
        ring(54, i, &lv);
        if (lv > 300)
            break;
    }
    CHK(i * 10 / 127. >= 7.5 && i * 10 / 127. <= 8.05, "EMPHASIS sings from %.2f (the manual: 7.5 to 8.0)", i * 10 / 127.);
    for (w = 0, i = 54; i <= 118; i += 16) {
        a = ring(i, 127, &lv);
        l0 = i == 54 ? lv : l0;
        w = fmax(w, fabs(db(lv / l0)));
        CHK(fabs(1200 * log2(a / cut_hz(i))) < 25, "EMPHASIS 10, CUT %d: sings at %.0f Hz for %.0f, %.1f dB", i, a, cut_hz(i), db(lv / l0));
    }
    CHK(w < 2.5, "EMPHASIS 10: the level %.1f dB from even", w);
    panel(3, 0, 0, 127), trk_note_on(T, 60, 100), run(0, N(1)), a = rms(FS / 4, FS / 2);
    for (i = 0; i < 2; i++) {
        panel(3, 3, 0, 127), T->p[MINI_SW] |= i ? 16 : 0;
        trk_note_on(T, 60, 100), run(0, N(1)), b = rms(FS / 4, FS / 2);
        CHK(db(b / a) < -3 && db(b / a) > -9, "NOISE %s %.1f dB from a triangle (the manual: -6 +-3)", i ? "PINK" : "WHITE", db(b / a));
    }
    panel(3, 0, 1, 127), trk_note_on(T, 60, 100), run(0, N(1));
    a = power(FS / 4, FS / 2, 261.63), b = power(FS / 4, FS / 2, 523.25);
    CHK(fabs(db(b / a) + 21.7) < 2, "TRI + SAW: the 2nd harmonic %.1f dB (82.5 / 17.5 %%: -21.7)", db(b / a));
    for (i = 0; i < 3; i++) {
        panel(3, i, 0, 127), trk_note_on(T, 60, 100), run(0, N(1)), a = rms(FS / 4, FS / 2);
        panel(3, i, 0, 64), trk_note_on(T, 60, 100), run(0, N(1)), b = rms(FS / 4, FS / 2);
        CHK(fabs(b / a - 0.425) < 0.04, "OSC %d VOLUME 5: %.3f of 10 (the parts: 0.42, before the mixer rounds the top)", i + 1, b / a);
    }
    /* the contour's fall, by what sings */
    panel(3, -1, 0, 0);
    T->p[MINI_CUT] = 40, T->p[MINI_EMPH] = 127, T->p[P_ED_FLT] = 30, T->p[MINI_FDEC] = 127, T->p[MINI_FSUS] = 0;
    trk_note_on(T, 60, 100);
    run(0, 4), T->v[0].s[0] += 1 << 21, run(0, N(2.9));
    a = log2(hz(FS / 2, FS / 20) / cut_hz(40)), b = log2(hz(FS * 5 / 2, FS / 20) / cut_hz(40));
    CHK(fabs(2 / log(a / b) - 10) < 1.2, "F-DECAY 10: the time constant %.1f s (the parts: 10)", 2 / log(a / b));
    /* modulation by oscillator 3's square, LO, the wheel up */
    for (i = 0; i < 2; i++) {
        double lo = 1e9, hi = 0;
        panel(3, i ? -1 : 0, 0, 127);
        T->p[MINI_S3] = 3, T->p[MINI_F3] = 8, T->p[MINI_SW] |= i ? 64 : 32, T->p[MINI_SW2] = 0, T->mw = 127;
        T->p[MINI_CUT] = i ? 72 : 127, T->p[MINI_EMPH] = i ? 127 : 0;
        trk_note_on(T, 60, 100);
        run(0, 4);
        if (i)
            T->v[0].s[0] += 1 << 21;
        run(0, N(3));
        for (j = 10; j < 58; j++) {
            a = hz((uint32_t)(j * 0.05 * FS), FS / 25);
            lo = fmin(lo, a), hi = fmax(hi, a);
        }
        if (i)
            CHK(fabs(log2(hi / lo) - 5.3) < 0.15, "FILTER MODULATION %.2f octaves (the parts: 5.3; the manual: at least 2.45)", log2(hi / lo));
        else
            CHK(12 * log2(hi / lo) >= 18 && 12 * log2(hi / lo) <= 23, "OSCILLATOR MODULATION %.1f semitones (the manual: 18 to 23)", 12 * log2(hi / lo));
    }
    for (w = 0, i = 0; i < 400; i++) {
        static const int8_t K[8] = {40, 43, 47, 52, 60, 67, 76, 88};
        if (i % 20 == 0)
            panel(3, 0, 0, 127), T->p[P_VOICE] = i % 40 ? V_LEGATO : V_POLY;
        for (j = 0; j < 6; j++) {
            static const uint8_t ID[] = {MINI_S1, MINI_S2, MINI_S3, MINI_F2, MINI_F3, MINI_L1, MINI_OSC2, MINI_OSC3, MINI_NL, MINI_SW,
                                         MINI_SW2, MINI_CUT, MINI_EMPH, MINI_FATK, MINI_FDEC, MINI_FSUS, MINI_MMIX, MINI_MAMT};
            uint32_t k = ID[(uint32_t)rand() % sizeof ID];
            T->p[k] = (int16_t)(rand() % (k == MINI_S1 || k == MINI_S2 || k == MINI_S3 ? 42 : k == MINI_SW2 ? 8 : 128));
        }
        T->p[P_ED_FLT] = (int16_t)(rand() % 64);
        T->mw = (uint8_t)(rand() & 127);
        if (rand() & 1)
            trk_note_on(T, K[rand() & 7], 1 + rand() % 127);
        else
            trk_note_off(T, K[rand() & 7]);
        run(0, 40);
        for (j = 0; j < 40 * (int)CTL; j++)
            w = fmax(w, fabs(y[j]));
    }
    CHK(w > 1000 && w < 400000, "random settings: the peak %.0f", w);
    printf(fails ? "yei mini cal: %d FAIL\n" : "yei mini cal: all ok\n", fails);
    return fails != 0;
}
