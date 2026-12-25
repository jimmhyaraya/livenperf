/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.6: REV TYPE's seven reverbs in stereo (fx.c: the wet bus is the mid, rev_side the left less the right).
 *   1 left / right: the correlation of a noise burst's and of twelve chords' wet, each type: 0.15 .. 0.65 for ROOM,
 *     AMBIENCE, STUDIO and SPRING (they were mono: 1.00), under 0.65 for HALL, PLATE and CATHEDRAL; the balance
 *   2 mono: the wet bus as before: SPRING and HALL's three bit for bit (hashes of ff42f687); ROOM's three against its old
 *     loop, which is kept here: over 70 dB under it (only its rounding changed: 4)
 *   3 no colour of its own in an ear: left and right against the mid in third octaves (HALL's: 0.8 dB); no resonance that
 *     stands out more than in HALL's; nothing on the side before the mid
 *   4 the end: exact silence, the wet and the side (ROOM held -1 for ever)
 *   5 REV TYPE turned (every pair) with the tail ringing and under a held chord: no click left, right or in the side alone,
 *     the side fades with the mid and nothing of the old one is left in it
 * VERBOSE=1: every number; COST=n: only runs type n's reverb for 10 s (callgrind)
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_rev_test tests/yei_rev_test.c -lm */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <stdarg.h>

static int fails, verbose;
static void chk(int ok, const char *f, ...)
{
    char m[256];
    va_list a;
    va_start(a, f);
    vsnprintf(m, sizeof m, f, a);
    va_end(a);
    printf("yei rev: %-126s %s\n", m, ok ? "ok" : "FAIL");
    fails += !ok;
}
#define NT 7u
static const char *const NM[NT] = {"ROOM", "HALL", "SPRING", "PLATE", "CATHEDRAL", "AMBIENCE", "STUDIO"};   /* jr106.c JR_RTN */
static const uint8_t TG[NT] = {0, 2, 1, 2, 2, 0, 0}, SZ[NT] = {60, 85, 70, 50, 127, 28, 42}, DP[NT] = {70, 60, 45, 20, 40, 85, 55};
static void type(uint32_t r) { song.g[G_RTYPE] = TG[r], song.g[G_RSIZE] = SZ[r], song.g[G_RDAMP] = DP[r]; }

static uint32_t xs = 1;
static double rnd(void)
{
    xs ^= xs << 13, xs ^= xs >> 17, xs ^= xs << 5;
    return (int32_t)xs / 2147483648.0;
}
#define N (4u * FS / CTL * CTL)
static int32_t in[N], M[N], S[N];                                   /* the send, the wet bus, the side */
static void rest(uint32_t r)                                        /* type r, everything silent */
{
    static int32_t z[CTL], w[CTL];
    uint32_t b;
    type(r);
    for (b = 0; b < 400u; b++)
        fx_buses(z, z, z, w, CTL);
    rev_clear();
    fx.sp_size = 0, fx.sp_ph = 0, hl.ph = 0;                        /* (the drifts from their start) */
}
static void wet_of(uint32_t n)
{
    static int32_t z[CTL], x[CTL];
    uint32_t t, i;
    for (t = 0; t < n; t += CTL) {
        memcpy(x, in + t, sizeof x);
        fx_buses(z, z, x, M + t, CTL);
        for (i = 0; i < CTL; i++)
            S[t + i] = hl.side ? rev_side[i] : 0;
    }
}
static void burst(double a, uint32_t len)
{
    uint32_t i;
    xs = 777;
    for (i = 0; i < N; i++)
        in[i] = i < len ? (int32_t)(a * rnd()) : 0;
}
static void chord(uint32_t k, double a, uint32_t len)
{
    static const uint8_t C[4][4] = {{0, 4, 7, 12}, {0, 3, 7, 10}, {0, 7, 12, 16}, {0, 5, 9, 14}};
    uint32_t i, j, h;
    static double x[N];
    memset(x, 0, sizeof x);
    for (j = 0; j < 4u; j++) {
        double f = 440 * pow(2, (40 + 5 * (int)(k % 5u) + (int)k / 5 + C[k % 4u][j] - 69) / 12.0);
        for (h = 1; h * f < 8000; h++)
            for (i = 0; i < len; i++)
                x[i] += sin(2 * M_PI * f * h * i / FS + h * j) / h;
    }
    for (i = 0; i < N; i++)
        in[i] = i < len ? (int32_t)(a * x[i] * (i < 400u ? i / 400.0 : i > len - 400u ? (len - i) / 400.0 : 1)) : 0;
}
static void lr(uint32_t a, uint32_t b, double *c, double *bal)      /* left / right: the correlation, the levels in dB */
{
    double x = 0, l2 = 1e-9, r2 = 1e-9;
    for (; a < b; a++) {
        double l = (double)M[a] + S[a], r = (double)M[a] - S[a];
        x += l * r, l2 += l * l, r2 += r * r;
    }
    *c = x / sqrt(l2 * r2), *bal = 10 * log10(l2 / r2);
}

/* -------------------------------------------------- 1 --- */
static void t_stereo(void)
{
    uint32_t r, k;
    for (r = 0; r < NT; r++) {
        double c0, c1, b0, b1, cs = 0, bs = 0, bw = 0, lo = TG[r] == 2u ? -0.5 : 0.15;
        burst(60000, FS / 50u);
        rest(r);
        wet_of(N);
        lr(0, FS / 10u, &c0, &b0);                                  /* (its first echoes, up to 100 ms) */
        lr(FS / 10u, FS, &c1, &b1);
        for (k = 0; k < 12u; k++) {
            double c, b;
            chord(k, 6000, FS / 2u);
            rest(r);
            wet_of(FS + FS / 4u / CTL * CTL);
            lr(FS / 10u, FS, &c, &b);
            cs += c / 12, bs += b * b / 12, bw = fabs(b) > bw ? fabs(b) : bw;
            if (verbose)
                printf("   %s chord %u: correlation %.2f, left / right %+.1f dB\n", NM[r], k, c, b);
        }
        chk(c0 > lo && c0 < 0.65 && c1 > lo && c1 < 0.65 && cs > lo && cs < 0.65 && fabs(b0) < 1.5 && fabs(b1) < 1.5 && bs < 9,
            "1 %-9s left / right correlation %.2f early, %.2f tail, %.2f chords; the balance %+.1f %+.1f dB, chords %.1f (worst %.1f)",
            NM[r], c0, c1, cs, b0, b1, sqrt(bs), bw);
    }
}

/* -------------------------------------------------- 2 --- */
static int32_t oc[4937], oa[997], olp[4];                           /* ROOM as it was (ff42f687) */
static uint16_t oi[4], oai[2];
static void old_room(const int32_t *x, int32_t *out, uint32_t n)
{
    uint32_t i, k;
    int32_t size = 25000 + song.g[G_RSIZE] * 50, damp = 32767 - song.g[G_RDAMP] * 200;
    for (i = 0; i < n; i++) {
        int32_t a = 0, *c = oc, v = mulq15(x[i], 2580) * RV_G;
        for (k = 0; k < 4u; k++) {
            int32_t o = c[oi[k]];
            olp[k] = o + RV_MUL(olp[k] - o, 32767 - damp, 15);
            c[oi[k]] = RV_CLAMP(v + RV_MUL(olp[k], size, 15));
            oi[k] = oi[k] + 1u >= REV_COMB[k] ? 0 : oi[k] + 1u;
            a += o;
            c += REV_COMB[k];
        }
        c = oa;
        for (k = 0; k < 2u; k++) {
            int32_t o = c[oai[k]];
            c[oai[k]] = RV_CLAMP(a + (o >> 1));
            a = o - a;
            oai[k] = oai[k] + 1u >= REV_AP[k] ? 0 : oai[k] + 1u;
            c += REV_AP[k];
        }
        out[i] = a / RV_G;
    }
}
static void t_mono(void)
{
    static const uint32_t H[NT] = {0, 0x6e3767beu, 0x2494644fu, 0x31fcb256u, 0xc30c9c87u, 0, 0};
    static int32_t R[N];
    uint32_t r, k, i;
    for (r = 0; r < NT; r++) {
        uint32_t h = 2166136261u;
        int32_t w = 0;
        double e = 0, p = 1e-9;
        for (k = 0; k < 3u; k++) {                                  /* a burst, a chord, the most the bus takes */
            if (k == 0u)
                burst(60000, FS / 50u);
            else if (k == 1u)
                chord(3, 9000, FS / 2u);
            else
                burst(400000, FS);
            rest(r);
            wet_of(N);
            for (i = 0; i < N; i++)
                h = (h ^ (uint32_t)M[i]) * 16777619u;
            if (TG[r])
                continue;
            memset(oc, 0, sizeof oc), memset(oa, 0, sizeof oa), memset(olp, 0, sizeof olp);
            for (i = 0; i < N; i++)
                in[i] = clamp(in[i], -RV_INMAX, RV_INMAX);
            for (i = 0; i < N; i += CTL)
                old_room(in + i, R + i, CTL);
            for (i = 0; i < N; i++) {
                w = abs(M[i] - R[i]) > w ? abs(M[i] - R[i]) : w;
                e += ((double)M[i] - R[i]) * ((double)M[i] - R[i]), p += (double)R[i] * R[i];
            }
        }
        if (TG[r])
            chk(h == H[r], "2 %-9s in mono (the wet bus): bit for bit as before (hash %08x)", NM[r], h);
        else
            chk(w <= 10 && p > e * 1e7, "2 %-9s in mono (the wet bus): at most %d of 32768 off the old loop, %.0f dB under it", NM[r], w, 10 * log10(p / (e + 1e-9)));
    }
}

/* -------------------------------------------------- 3 --- */
#define FN 8192u
static void fft(double *re, double *im)
{
    uint32_t i, j = 0, len, k;
    for (i = 1; i < FN; i++) {
        uint32_t bit = FN >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j |= bit;
        if (i < j) {
            double t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
    }
    for (len = 2; len <= FN; len <<= 1)
        for (k = 0; k < len / 2u; k++) {
            double c = cos(2 * M_PI * k / len), s = -sin(2 * M_PI * k / len);
            for (i = k; i < FN; i += len) {
                double xr = re[i + len / 2u] * c - im[i + len / 2u] * s, xi = re[i + len / 2u] * s + im[i + len / 2u] * c;
                re[i + len / 2u] = re[i] - xr, im[i + len / 2u] = im[i] - xi;
                re[i] += xr, im[i] += xi;
            }
        }
}
/* the tail's power spectrum (0.05 .. 0.8 s of a burst's wet, every frame as loud): of left (k 0), right (1), the mid (2) */
static void spec(uint32_t k, double *p)
{
    static double re[FN], im[FN];
    uint32_t t, i;
    memset(p, 0, FN / 2u * sizeof *p);
    for (t = FS / 20u; t + FN < 8u * FS / 10u; t += FN / 4u) {
        double e = 1e-9;
        for (i = 0; i < FN; i++) {
            double v = (double)M[t + i] + (k == 0u ? S[t + i] : k == 1u ? -S[t + i] : 0);
            re[i] = v * (0.5 - 0.5 * cos(2 * M_PI * i / FN)), im[i] = 0;
        }
        fft(re, im);
        for (i = 1; i < FN / 2u; i++)
            e += re[i] * re[i] + im[i] * im[i];
        for (i = 1; i < FN / 2u; i++)
            p[i] += (re[i] * re[i] + im[i] * im[i]) / e;
    }
}
static double band(const double *p, double f0, double f1)
{
    uint32_t i, a = (uint32_t)(f0 * FN / FS), b = (uint32_t)(f1 * FN / FS) + 1u;
    double s = 0;
    for (i = a; i < b; i++)
        s += p[i];
    return s / (b - a);
}
static double ring(const double *p)                                 /* the resonance that stands out most, 200 Hz .. 6 kHz */
{
    uint32_t i;
    double w = 0, d;
    for (i = 200u * FN / FS; i < 6000u * FN / FS; i++) {
        d = 10 * log10((p[i] + 1e-30) / (band(p, i * (double)FS / FN / 1.1225, i * (double)FS / FN * 1.1225) + 1e-30));
        w = d > w ? d : w;
    }
    return w;
}
static void t_colour(void)
{
    static double p[3][FN / 2u];
    uint32_t r, k, i;
    for (r = 0; r < NT; r++) {
        double s2 = 0, w = 0, rg[3], f;
        uint32_t n = 0, m0 = N, s0 = N;
        burst(120000, FS / 50u);
        rest(r);
        wet_of(N);
        for (i = N; i-- > 0;) {
            if (abs(M[i]) > 20)
                m0 = i;
            if (abs(S[i]) > 20)
                s0 = i;
        }
        for (k = 0; k < 3u; k++)
            spec(k, p[k]), rg[k] = ring(p[k]);
        for (k = 0; k < 2u; k++)
            for (f = 160; f < 9000; f *= 1.26, n++) {
                double d = 10 * log10(band(p[k], f / 1.1225, f * 1.1225) / band(p[2], f / 1.1225, f * 1.1225));
                s2 += d * d;
                w = fabs(d) > w ? fabs(d) : w;
                if (verbose)
                    printf("   %s %s %5.0f Hz %+.1f dB\n", NM[r], k ? "right" : "left ", f, d);
            }
        chk(sqrt(s2 / n) < 1.6 && w < 4.5 && rg[0] < rg[2] + 3.2 && rg[1] < rg[2] + 3.2 && s0 + 8u >= m0,
            "3 %-9s an ear against the mid, third octaves: %.1f dB (worst %.1f); rings %.1f %.1f dB, the mid %.1f; starts %u, the side %u",
            NM[r], sqrt(s2 / n), w, rg[0], rg[1], rg[2], m0, s0);
    }
}

/* -------------------------------------------------- 4 --- */
static void t_end(void)
{
    static int32_t z[CTL], w[CTL];
    static const double LV[3] = {300, 20000, 400000};
    uint32_t r, k, b, i, last[NT] = {0}, bad = 0;
    int32_t v[NT] = {0};
    for (r = 0; r < NT; r++)
        for (k = 0; k < 6u; k++) {
            if (k < 3u)
                burst(LV[k], FS / 4u);
            else
                chord(k, LV[k - 3u] / 4, FS / 2u);
            rest(r);
            wet_of(N);
            for (b = 0; b < 16u * FS / CTL; b++) {                  /* (20 s in all) */
                fx_buses(z, z, z, w, CTL);
                for (i = 0; i < CTL; i++) {
                    int32_t q = abs(w[i]) | (hl.side ? abs(rev_side[i]) : 0);
                    if (q)
                        last[r] = b * CTL + i > last[r] ? b * CTL + i : last[r];
                    if (q && b >= 15u * FS / CTL)
                        v[r] = q > v[r] ? q : v[r];
                }
            }
            bad += v[r] != 0;
        }
    chk(!bad, "4 silent after the tail, wet and side (6 sounds, up to the most the bus takes), the 20th second: %d %d %d %d %d %d %d", v[0],
        v[1], v[2], v[3], v[4], v[5], v[6]);
}

/* -------------------------------------------------- 5 --- */
#define RM (3u * FS)
static int32_t rl[RM], rr[RM], rs[RM];
static uint32_t rn;
static void run(uint32_t ms)
{
    static int32_t o[2 * CTL];
    uint32_t i, nb = ms * (FS / 1000u) / CTL + 1u;
    while (nb--) {
        mix_block(o, CTL);
        for (i = 0; i < CTL && rn < RM; i++, rn++)
            rl[rn] = o[2 * i], rr[rn] = o[2 * i + 1], rs[rn] = hl.side ? rev_side[i] : 0;
    }
}
static int32_t d2(const int32_t *x, uint32_t a, uint32_t b)
{
    int32_t m = 0, v;
    for (a = a < 2u ? 2u : a; a < b && a < rn; a++) {
        v = abs(x[a] - 2 * x[a - 1] + x[a - 2]);
        m = v > m ? v : m;
    }
    return m;
}
static double rms(const int32_t *x, uint32_t a, uint32_t b)
{
    double s = 1e-9;
    uint32_t i;
    for (i = a; i < b; i++)
        s += (double)x[i] * x[i];
    return sqrt(s / (b - a));
}
static void t_switch(void)
{
    uint32_t held, a, b, i, x, t0, n = 0, wa[3] = {0}, wb[3] = {0};
    double w[3] = {0}, keep = 1e9;
    int32_t left = 0;
    for (held = 0; held < 2u; held++)
        for (a = 0; a < NT; a++)
            for (b = 0; b < NT; b++) {
                double ref = 0;
                if (a == b)
                    continue;
                for (x = 0; x < 2u; x++) {                          /* 0: left alone, 1: turned at t0 */
                    host_tracks_init();
                    memset(trk[0].v, 0, sizeof trk[0].v);
                    host_preset(&trk[0], ENGI_JUNO, 0);
                    yei_preset_x(trk[0].p, ENGI_JUNO, 0);
                    type(a);
                    trk[0].p[P_DLY] = trk[0].p[P_CHOR] = 0, trk[0].p[P_REV] = 110, trk[0].p[P_REL] = held ? 40 : 0;
                    rest(a);
                    rn = 0;
                    run(20);
                    for (i = 0; i < 4u; i++)
                        trk_note_on(&trk[0], 48 + 5 * i, 110);
                    run(500);
                    if (!held) {
                        for (i = 0; i < 4u; i++)
                            trk_note_off(&trk[0], 48 + 5 * i);
                        run(50);
                    }
                    rn = 0;
                    run(100);
                    t0 = rn;
                    if (x)
                        type(b);
                    run(260);
                    if (!x)
                        ref = rms(rs, t0 + FS / 200u, t0 + FS / 66u);
                }
                n++;
                for (i = 0; i < 3u; i++) {                          /* left, right, the side alone */
                    const int32_t *q = i == 0u ? rl : i == 1u ? rr : rs;
                    int32_t o = d2(q, 0, t0), o2 = d2(q, t0 + FS / 5u, rn), e = d2(q, t0, t0 + FS / 5u);
                    double y;
                    o = o2 > o ? o2 : o;
                    y = e / (double)(o < 48 ? 48 : o);
                    if (verbose)
                        printf("   %s -> %s %s %s: d2 x%.2f\n", NM[a], NM[b], held ? "held" : "tail", i == 0u ? "L" : i == 1u ? "R" : "S", y);
                    if (y > w[i])
                        w[i] = y, wa[i] = a, wb[i] = b;
                }
                if (TG[a] != TG[b] && !held) {                      /* another model: the side goes down with the tail .. */
                    double y = 20 * log10(rms(rs, t0 + FS / 200u, t0 + FS / 66u) / ref);
                    keep = y < keep ? y : keep;
                    for (i = t0 + 64u * FS / 1000u; i < t0 + 68u * FS / 1000u; i++)   /* .. and is gone while the buffers are cleared */
                        left = abs(rs[i]) > left ? abs(rs[i]) : left;
                }
            }
    chk(w[0] <= 1.5 && w[1] <= 1.5, "5 REV TYPE turned, %u changes: worst d2 left x%.2f its own (%s -> %s), right x%.2f (%s -> %s)", n, w[0],
        NM[wa[0]], NM[wb[0]], w[1], NM[wa[1]], NM[wb[1]]);
    chk(w[2] <= 1.5 && keep > -6 && left == 0, "5   the side alone x%.2f (%s -> %s); 5 .. 15 ms on %.1f dB at worst; after the fade %d", w[2],
        NM[wa[2]], NM[wb[2]], keep, left);
}

int main(void)
{
    verbose = getenv("VERBOSE") != 0;
    host_tracks_init();
    if (getenv("COST")) {                                           /* 10 s of blocks: the reverb alone */
        static int32_t t[CTL];
        uint32_t r = (uint32_t)atoi(getenv("COST")) % NT, b;
        burst(30000, N);
        type(r);
        fx.rtype = TG[r];
        for (b = 0; b < 10u * FS / CTL; b++)
            rev_run(in + b * CTL % N, t, CTL), memset(t, 0, sizeof t);
        return 0;
    }
    t_stereo();
    t_mono();
    t_colour();
    t_end();
    t_switch();
    printf("yei rev: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
