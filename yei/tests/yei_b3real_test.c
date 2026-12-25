/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-B3 as wired (je_b3.c, TONE_LAW 2), through mix_block, the reverb off:
 *   BARS  a step is 3 dB, and a bar's level is the same whatever the others are at
 *   VIB   V1, V2, V3: a third, a half and the whole of +-26 cents; none on the percussion
 *   PERC  a chord's first keys only, not a key added to held ones; FAST and SLOW; the 1' bar off
 *   CLICK a slow key's contacts take longer to close than a fast one's
 *   TURN  no control clicks when it is moved under a held chord (more than the chord's own edges)
 *   END   silence after the keys, the brake as well
 *   WILD  300 x 1 s of random keys, controls and bends: no overflow (build with ASan / UBSan), bounded
 *   cc -O1 -w -pthread -DFELUCCA_JUNO=1 -DFELUCCA_CPU2=1 -Ibuild/gen -Ifirmware/src -Itests -o X tests/yei_b3real_test.c -lm */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main
static int fails;
#define CHK(c, ...) (printf("yei b3 real: " __VA_ARGS__), printf("  %s\n", (c) ? "ok" : (fails++, "FAIL")))
#define T (&trk[0])
#define MAXN (FS * 4)
static double y[MAXN + CTL];
static double run(double *q, double s)                  /* left + right; the largest sample */
{
    int32_t o[2 * CTL];
    uint32_t b, i, n = (uint32_t)(s * FS / CTL);
    double pk = 0;
    for (b = 0; b < n; b++) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            pk = fmax(pk, fmax(fabs((double)o[2 * i]), fabs((double)o[2 * i + 1])));
            if (q)
                q[b * CTL + i] = o[2 * i] + (double)o[2 * i + 1];
        }
    }
    return pk;
}
static void init(const char *reg, int vib, int perc, int drive, int rot, int click)
{
    int i;
    host_tracks_init();
    memset(T->v, 0, sizeof T->v);
    for (i = 0; i < P_E0; i++)
        T->p[i] = TP[i].def;
    host_preset(T, ENGI_TONE, 23);
    yei_preset_x(T->p, ENGI_TONE, 23);
    T->p[P_ATK] = 0, T->p[P_SUS] = 127, T->p[P_REL] = 0;
    for (i = P_E0; i <= P_E7; i++)
        T->p[i] = 0;
    T->p[TONE_LAW] = 2;
    for (i = 0; i < 9; i++)
        T->p[B3_BAR(i)] = (int16_t)(reg[i] - '0');
    T->p[B3_VON] = vib > 0, T->p[B3_VSEL] = (int16_t)(vib ? vib - 1 : 0), T->p[B3_PERC] = (int16_t)perc;
    T->p[ORG_DRIVE] = (int16_t)drive, T->p[ORG_ROT] = (int16_t)rot, T->p[ORG_CLICK] = (int16_t)click;
    T->p[P_LD_PIT] = 0, T->p[P_VINT] = 0;
    T->rr = 0;
    midi_bend_target[0] = 0;
    run(0, 1.5);
}
static double tone(const double *x, uint32_t n, double f)
{
    double a = 0, b = 0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        double w = 1 - cos(2 * M_PI * i / n);
        a += x[i] * w * cos(2 * M_PI * f * i / FS), b += x[i] * w * sin(2 * M_PI * f * i / FS);
    }
    return 2 * sqrt(a * a + b * b) / n;
}
static double db(double v) { return 20 * log10(v + 1e-6); }
#define HZ(n) (440.0 * pow(2, ((n) - 69) / 12.0))
static double level(const char *reg, int note, double f)
{
    init(reg, 0, 0, 0, 0, 0);
    trk_note_on(T, note, 100);
    run(0, 0.3);
    run(y, 0.5);
    return db(tone(y, FS / 2, f));
}
static double cents(int vib)                            /* half the swing of the 8' tone's pitch */
{
    double f = HZ(72), lo = 1e9, hi = -1e9, a = 0, b = 0, pp = 0;
    uint32_t i, n = 0;
    init("008000000", vib, 0, 0, 0, 0);
    trk_note_on(T, 72, 100);
    run(0, 0.5);
    run(y, 1);
    for (i = 0; i < FS - CTL; i++) {                    /* turned down to 0 Hz, 2 poles of 60 Hz */
        static double a2, b2;
        double c = 2 * M_PI * f * i / FS, k = 0.0085, p, d;
        a += k * (y[i] * cos(c) - a), b += k * (y[i] * -sin(c) - b);
        a2 += k * (a - a2), b2 += k * (b - b2);
        if (i % 441)
            continue;
        p = atan2(b2, a2), d = remainder(p - pp, 2 * M_PI), pp = p;
        if (++n > 12) {
            d = 1200 * log2(1 + d * FS / 441 / (2 * M_PI) / f);
            lo = fmin(lo, d), hi = fmax(hi, d);
        }
    }
    return (hi - lo) / 2;
}
static uint32_t rnd(void) { static uint32_t s = 1; return s = s * 1664525u + 1013904223u, s >> 12; }
static double edge(const double *x, uint32_t n)         /* the sharpest corner: the 4th difference */
{
    double m = 0;
    uint32_t i;
    for (i = 4; i < n; i++)
        m = fmax(m, fabs(x[i] - 4 * x[i - 1] + 6 * x[i - 2] - 4 * x[i - 3] + x[i - 4]));
    return m;
}
int main(void)
{
    double a, b, c, w = 0, m = 0;
    int i, j;
    char r[10];
    a = level("008000000", 60, HZ(60));
    for (i = 1; i < 8; i++) {
        sprintf(r, "00%d000000", i);
        w = fmax(w, fabs(a - level(r, 60, HZ(60)) - 3 * (8 - i)));
    }
    CHK(w < 0.8, "BARS a step 3 dB, worst %.2f dB off", w);
    b = level("888888888", 60, HZ(60));
    CHK(fabs(a - b) < 0.3, "BARS the 8' alone %.1f dB, among nine %.1f", a, b);
    a = cents(1), b = cents(3), c = cents(5);
    CHK(a > 7 && a < 10.5 && b > 11 && b < 15 && c > 23 && c < 29, "VIB   V1 %.1f V2 %.1f V3 %.1f cents", a, b, c);
    /* percussion: its tone with every bar in */
    for (i = 0; i < 2; i++) {
        double q[4];
        init("000000000", 0, 1 | (i ? 4 : 0), 0, 0, 0);
        trk_note_on(T, 60, 100);
        run(y, 3);
        q[0] = db(tone(y + 1000, 4410, HZ(72)));
        for (j = 1; j < 60 && db(tone(y + 1000 + j * 2205, 4410, HZ(72))) > q[0] - 20; j++)
            ;
        q[1] = j * 0.05;
        trk_note_on(T, 67, 100);
        run(y, 0.3);
        q[2] = db(tone(y + 1000, 4410, HZ(79)));
        CHK(i ? q[1] > 0.3 && q[1] < 0.6 : q[1] > 1.3 && q[1] < 2.2, "PERC  %s: -20 dB in %.2f s", i ? "FAST" : "SLOW", q[1]);
        CHK(q[2] < q[0] - 20, "PERC  a key added to a held one: %.1f dB", q[2] - q[0]);
    }
    init("000000008", 0, 1 | 4, 0, 0, 0);
    trk_note_on(T, 48, 100);
    run(0, 2);
    CHK(run(y, 0.5) < 40, "PERC  the 1' bar is off");
    /* contacts: when a bar by itself is heard, over 9 bars and 5 keys */
    for (i = 0; i < 2; i++) {
        double t = 0;
        for (j = 0; j < 45; j++) {
            uint32_t k;
            strcpy(r, "000000000"), r[j % 9] = '8';
            init(r, 0, 0, 0, 0, 127);
            trk_note_on(T, 50 + j / 9 * 3, i ? 127 : 1);
            run(y, 0.3);
            for (a = 0, k = FS / 5; k < FS / 4; k++)
                a = fmax(a, fabs(y[k]));
            for (k = 0; fabs(y[k]) < 0.3 * a; k++)
                ;
            t += k * 1000.0 / FS / 45;
        }
        i ? (c = t) : (b = t);
    }
    CHK(b > c + 2, "CLICK a contact, mean of 45: slow key %.1f ms, fast %.1f", b, c);
    /* turned under a chord */
    {
        static const struct { const char *n; int id, lo, hi, vib, perc, drive, rot; } M[] = {
            {"8' BAR", B3_BAR(2), 0, 8, 0, 0, 0, 1}, {"1' BAR", B3_BAR(8), 0, 8, 0, 0, 0, 1},
            {"VIBRATO ON", B3_VON, 0, 1, 5, 0, 0, 1}, {"VIBRATO KIND", B3_VSEL, 0, 5, 1, 0, 0, 1},
            {"PERCUSSION", B3_PERC, 0, 1, 0, 0, 0, 1}, {"DRIVE", ORG_DRIVE, 0, 127, 0, 0, 0, 1},
            {"LEVER", ORG_ROT, 0, 2, 0, 0, 0, 1}, {"CLICK", ORG_CLICK, 0, 127, 0, 0, 0, 1}};
        for (i = 0; i < 8; i++) {
            double still;
            init("888000000", M[i].vib, M[i].perc, M[i].drive, M[i].rot, 0);
            T->p[M[i].id] = (int16_t)M[i].lo;
            trk_note_on(T, 48, 100), trk_note_on(T, 55, 100), trk_note_on(T, 64, 100);
            run(0, 1);
            run(y, 1);
            still = edge(y, FS - CTL);
            T->p[M[i].id] = (int16_t)M[i].hi;
            run(0, 1);
            run(y, 1);
            still = fmax(still, edge(y, FS - CTL));
            for (a = 0, j = 0; j < 40; j++) {
                T->p[M[i].id] = (int16_t)(j & 1 ? M[i].hi : M[i].lo);
                run(y, 0.03 + (rnd() % 100) * 0.0002);
                a = fmax(a, edge(y, (uint32_t)(0.03 * FS / CTL) * CTL));
            }
            init("888000000", M[i].vib, M[i].perc, M[i].drive, M[i].rot, 0);
            trk_note_on(T, 48, 100), trk_note_on(T, 55, 100), trk_note_on(T, 64, 100);
            run(y, 0.05);
            b = edge(y, (uint32_t)(0.05 * FS / CTL) * CTL);
            CHK(a <= fmax(b, 1.5 * still), "TURN  %-12s corner %.0f, at rest %.0f, the keys' own %.0f", M[i].n, a, still, b);
        }
    }
    for (i = 0; i < 3; i++) {
        init("888888888", 6, 1, 100, i, 127);
        for (j = 0; j < 8; j++)
            trk_note_on(T, 48 + 3 * j, 100);
        run(0, 1);
        for (j = 0; j < 8; j++)
            trk_note_off(T, 48 + 3 * j);
        run(0, 1);
        a = run(0, 0.5);
        CHK(a < 8, "END   lever %d: %.0f of 32767 left", i, a);
    }
    for (i = 0; i < 300; i++) {
        uint8_t h[16] = {0};
        if (i % 10 == 0)
            init("888888888", 6, 1, 127, 2, 127);
        for (j = 0; j < 60; j++) {
            uint32_t k = rnd() % 16;
            if (rnd() % 3) {
                if (h[k])
                    trk_note_off(T, h[k]), h[k] = 0;
                else
                    trk_note_on(T, h[k] = 1 + rnd() % 127, 1 + rnd() % 127);
            }
            switch (rnd() % 9) {
            case 0: T->p[B3_BAR(rnd() % 9)] = rnd() % 9; break;
            case 1: T->p[B3_VON] = rnd() & 1; break;
            case 2: T->p[B3_VSEL] = rnd() % 6; break;
            case 3: T->p[B3_PERC] = rnd() & 15; break;
            case 4: T->p[ORG_DRIVE] = rnd() & 127; break;
            case 5: T->p[ORG_CLICK] = rnd() & 127; break;
            case 6: T->p[ORG_ROT] = rnd() % 3; break;
            case 7: midi_bend_target[0] = (int32_t)(rnd() % 16384) - 8192; break;
            }
            m = fmax(m, run(0, 0.016));
        }
        for (j = 0; j < 16; j++)
            if (h[j])
                trk_note_off(T, h[j]);
    }
    {                                                   /* DRIVE: 0 clean, then little by little, the chord as loud */
        static const int D[6] = {0, 1, 25, 64, 100, 127};
        double im[6], lv[6], a = 1e9, b = -1e9;
        int up = 1;
        for (i = 0; i < 6; i++) {
            double e = 0;
            init("888000000", 0, 0, D[i], 0, 0);
            trk_note_on(T, 55, 100), trk_note_on(T, 58, 100), trk_note_on(T, 62, 100), trk_note_on(T, 65, 100);
            run(0, 0.3), run(y, 0.7);
            for (j = 0; j < 22050; j++)
                e += y[j] * y[j];
            lv[i] = db(sqrt(e / 22050));
            im[i] = db(tone(y, 22050, 2 * HZ(65) - HZ(58))) - lv[i];    /* 2 f1 - f2: no wheel there */
            up &= !i || im[i] > (i < 4 ? im[i - 1] : im[2]) + 3;
            a = fmin(a, lv[i]), b = fmax(b, lv[i]);
        }
        CHK(im[0] < -60 && im[1] < -40 && up, "DRIVE 0 1 25 64 100 127: the chord's intermodulation %.0f %.0f %.0f %.0f %.0f %.0f dB",
            im[0], im[1], im[2], im[3], im[4], im[5]);
        CHK(fabs(lv[1] - lv[0]) < 0.3 && b - a < 4, "DRIVE its level: %.1f dB at its first step, %.1f between the ends", lv[1] - lv[0], b - a);
    }
    {                                                   /* VOLUME SOFT; and the sounds of before, the first control moved, a chord held */
        static const uint8_t N[4] = {55, 58, 62, 65};
        double lo = 0, hi = 0, st = 0, e0, e1, d0, d1;
        for (i = 0; i < 2; i++) {
            init("888000000", 0, i ? 16 : 0, 0, 0, 0);
            trk_note_on(T, 60, 100);
            run(0, 0.3), run(y, 0.5);
            *(i ? &e1 : &e0) = tone(y, 22050, HZ(60));
        }
        CHK(fabs(db(e1 / e0) + 6) < 0.3, "SOFT  VOLUME SOFT %.1f dB", db(e1 / e0));
        for (i = 0; i < 24; i++) {
            uint32_t q, nn;
            init("888000000", 0, 0, 0, 0, 0);
            host_preset(T, ENGI_TONE, i);
            yei_preset_x(T->p, ENGI_TONE, i);
            T->p[TONE_LAW] = 1, T->p[P_REV] = T->p[P_DLY] = T->p[P_VINT] = 0;
            nn = T->p[P_VOICE] ? 1u : 4u;
            for (q = 0; q < nn; q++)
                trk_note_on(T, N[q], 90);
            run(0, 1), run(y, 1);
            for (e0 = d0 = 0, q = 2; q < 44000u; q++)
                e0 += y[q] * y[q], d0 = fmax(d0, fabs(y[q] - 2 * y[q - 1] + y[q - 2]));
            b3_up(T->p);
            for (q = 0; q < 2; q++)                     /* (on from the last two samples: the step itself too) */
                y[q] = y[44096u - 2u + q];
            run(y + 2, 1);
            for (e1 = d1 = 0, q = 2; q < 44000u; q++)
                e1 += q > 8000u ? y[q] * y[q] * 44000 / 36000 : 0, d1 = fmax(d1, fabs(y[q] - 2 * y[q - 1] + y[q - 2]));
            lo = fmin(lo, db(sqrt(e1 / e0))), hi = fmax(hi, db(sqrt(e1 / e0)));
            st = fmax(st, d1 / (d0 + 100));
        }
        CHK(lo > -3 && hi < 4.5, "UP    the 24 sounds, the first control moved: %.1f .. %+.1f dB", lo, hi);
        CHK(st < 2, "UP    .. a held chord: the sharpest corner %.2f of its own", st);
    }
    CHK(m > 1000 && m < 60000, "WILD  peak %.0f", m);
    printf(fails ? "yei b3 real: %d FAIL\n" : "yei b3 real: all ok\n", fails);
    return fails != 0;
}
