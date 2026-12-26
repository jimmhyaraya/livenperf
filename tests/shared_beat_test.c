/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-BEAT (shared/engines/je_beat.c) and the kits of LIVEnPERF it sounds in (firmware/src/drum_beat.c).
 * 1. the same values give the same samples as the J Edition's eng_drum.c / drum_voice.c: every kit, a note a lane, the knobs
 *    at their design, their ends and two mixtures, a re-strike while it rings, the choke: the hashes in GOLD, made by this
 *    same file built in the J Edition's host (-DBEAT_GEN, its sources before it took the shared file: prints the table)
 * 2. 808 and VINTAGE: every lane, TUNE and DECAY over their ranges, soft and hard: bounded, audible, ends; TUNE moves the
 *    pitch a semitone a step, DECAY the length; the lanes J-BEAT lacks and the other kits play their dsnd_t
 * 3. a re-strike starts its own voice over, no step at the join; a closed hat chokes the open one, no step
 * 4. a user kit's drum FROM 808 is that drum, its LEVEL and TUNE on it; SYN1 (the copy of 808) plays its dsnd_t
 *   gcc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o out tests/shared_beat_test.c -lm */
#ifndef BEAT_GEN
#define BEAT_OWN 1                                       /* (every kit, the J Edition's TUNE range) */
#define BEAT_K10 1
#define BEAT_K55 1
#define BEAT_K77 1
#define BEAT_KMIX 1
#define BEAT_SPAN 320
#endif
#define main hostsim_main
#include "hostsim.c"
#undef main

/* KIT as the J Edition stores it, and its row here (0 Felucca's own) */
static const uint8_t KITV[9] = {0, 4, 5, 6, 7, 8, 9, 10, 11};
static const uint8_t NT[12] = {36, 38, 39, 42, 46, 45, 37, 56, 63, 75, 49, 41};
static const uint8_t KN[7][5] = {                        /* TUNE TONE DECY SNAP DRV */
    {64, 64, 64, 64, 0}, {0, 0, 0, 0, 0}, {127, 127, 127, 127, 127}, {90, 20, 40, 110, 30}, {40, 100, 90, 30, 90},
    {0, 127, 20, 127, 64}, {127, 0, 110, 0, 10}};
#define NKN 7u
static uint32_t hash(uint32_t h, const int32_t *y, uint32_t n)
{
    while (n--)
        h = (h ^ (uint32_t)*y++) * 16777619u;
    return h;
}
static const int8_t ST[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -7};   /* (its GM map's semitones; checked by the hashes) */
#ifdef BEAT_GEN
static uint32_t one(uint32_t kit, uint32_t q, uint32_t kn, uint32_t vel)
{
    track_t *t = &trk[0];
    voice_t *v = &t->v[0];
    vmod_t m;
    int32_t y[CTL];
    uint32_t b, i, h = 2166136261u;
    memset(drum_kit_of(t), 0, sizeof(drum_lane_t) * DV_NLANE);
    memset(v, 0, sizeof *v);
    memset(&m, 0, sizeof m);
    t->p[P_E0] = KITV[kit], t->p[P_E5] = 100, t->p[P_E6] = 0;
    t->p[P_E1] = KN[kn][0], t->p[P_E2] = KN[kn][1], t->p[P_E3] = KN[kn][2], t->p[P_E4] = KN[kn][3], t->p[P_E7] = KN[kn][4];
    for (i = 0; i < 8u; i++)
        t->p[P_LN0 + i] = 127;
    m.amp0 = m.amp1 = 25000;
    v->note = NT[q], v->vel = vel, v->active = 1;
    drum_note_on(t, v);
    for (b = 0; b < 700u; b++) {
        if (b == 150u)                                   /* (struck again) */
            drum_note_on(t, v);
        if (b == 400u)
            dv_choke(&drum_lane_of(t, v)->v);
        memset(y, 0, sizeof y);
        drum_render(t, v, y, CTL, &m);
        h = hash(h, y, CTL);
    }
    return h;
}
int main(void)
{
    uint32_t k, q, n;
    host_tracks_init();
    trk[0].engine = ENGI_DRUM;
    for (k = 0; k < 9u; k++) {
        printf("    {");
        for (q = 0; q < 12u; q++) {
            uint32_t h = 0;
            for (n = 0; n < NKN; n++)
                h = h * 31u + one(k, q, n, n & 1u ? 60 : 120);
            printf("0x%08Xu%s", h, q < 11u ? ", " : "");
        }
        printf("},\n");
    }
    return 0;
}
#else
static const uint32_t GOLD[9][12] = {
#include "shared_beat_gold.h"
};
static int fails;
static void check(int ok, const char *s, int a, int b)
{
    if (!ok)
        fails++, printf("FAIL %s (%d, %d)\n", s, a, b);
}
static const uint8_t TYPE[12] = {DVT_PUNCH, DVT_SNARE, DVT_CLAP, DVT_HATC, DVT_HATO, DVT_TOM, DVT_RIM, DVT_BELL, DVT_CONGA,
                                 DVT_CLAVE, DVT_CYM, DVT_TOM};
static const uint8_t LANE[12] = {0, 1, 2, 3, 4, 5, 6, 7, 5, 6, 7, 5};
static uint32_t one(uint32_t kit, uint32_t q, uint32_t kn, uint32_t vel)
{
    static beat_t L;
    uint32_t b, i, h = 2166136261u, type = kit ? DV_KTYPE(kit, LANE[q]) : TYPE[q];
    int32_t y[CTL];
    dv_param_t k;
    memset(&L, 0, sizeof L);
    beat_init(&L, type);
    dv_default(&k, type);
    k.decay = clamp(k.decay + KN[kn][2] - 64, 0, 127);
    k.tone = clamp(k.tone + KN[kn][1] - 64, 0, 127);
    k.extra = clamp(k.extra + KN[kn][3] - 64, 0, 127);
    k.accent = clamp(clamp(100 * (int32_t)vel * 4, 0, 65536) >> 9, 0, 127);
    k.tune = ST[q] * 16 + (KN[kn][0] - 64) * 3;
    if (kit)
        k.tune = clamp(k.tune, -192, 192);               /* (the J Edition's BEAT_SPAN) */
    dv_trigger(&L.v);
    for (b = 0; b < 700u; b++) {
        if (b == 150u)
            dv_trigger(&L.v);
        if (b == 400u)
            dv_choke(&L.v);
        beat_run(&L, &k, 256, KN[kn][4], y, CTL);
        for (i = 0; i < CTL; i++)
            y[i] = mulq15(mulq15(y[i], 25000), 24000) * 2;   /* (its voice_amp) */
        beat_tail(&L, y, CTL);
        h = hash(h, y, CTL);
    }
    return h;
}
static int32_t rec[FS * 8];
static uint32_t nrec;
static int sounding(void)
{
    uint32_t i, a = 0;
    for (i = 0; i < NDRUM; i++)
        a += drums.v[i].active;
    return (int)a;
}
static void run(uint32_t blocks)
{
    while (blocks--) {
        int32_t l[CTL] = {0}, r[CTL] = {0}, x[CTL] = {0};
        drums_render(l, r, x, x, CTL);
        if (nrec + CTL <= sizeof rec / 4u)
            memcpy(rec + nrec, l, sizeof l), nrec += CTL;
    }
}
static void fresh(uint32_t kit)
{
    memset(&drums, 0, sizeof drums);
    memset(drum_tune, 0, sizeof drum_tune), memset(drum_dec, 0, sizeof drum_dec);
    drums.set = -2, nrec = 0;
    song.g[G_DRLVL] = 100, song.g[G_DRREV] = song.g[G_DRDLY] = 0;
    TDRUM->p[P_E0] = (int16_t)kit;
    run(1);
    nrec = 0;
}
static int32_t peak(uint32_t a, uint32_t b)
{
    int32_t p = 0;
    for (; a < b && a < nrec; a++)
        p = abs(rec[a]) > p ? abs(rec[a]) : p;
    return p;
}
static int32_t step2(uint32_t a, uint32_t b)             /* the largest second difference: a step or a corner */
{
    int32_t p = 0;
    for (a = a < 2u ? 2u : a; a < b && a < nrec; a++) {
        int32_t d = abs(rec[a] - 2 * rec[a - 1] + rec[a - 2]);
        p = d > p ? d : p;
    }
    return p;
}
static uint32_t length(void)                             /* to -30 dB, samples */
{
    int32_t p = peak(0, nrec) / 32;
    uint32_t i = nrec;
    while (i && abs(rec[i - 1]) < p)
        i--;
    return i;
}
static double pitch(uint32_t a, uint32_t b)              /* zero crossings */
{
    uint32_t n = 0, f = 0, l = 0;
    for (; a < b; a++)
        if (rec[a - 1] < 0 && rec[a] >= 0) {
            if (!n++) f = a;
            l = a;
        }
    return n > 1 ? (n - 1) * (double)FS / (l - f) : 0;
}
int main(void)
{
    static const uint8_t K[2] = {DRUM_SAMPLED, DRUM_SAMPLED + 4};
    uint32_t k, q, n, l, worst = 0, beats = 0;
    int32_t t_max = 0;
    host_tracks_init();
    for (k = 0; k < 9u; k++)
        for (q = 0; q < 12u; q++) {
            uint32_t h = 0;
            for (n = 0; n < NKN; n++)
                h = h * 31u + one(k, q, n, n & 1u ? 60 : 120);
            check(h == GOLD[k][q], "the J Edition's samples: kit, drum", k, q);
        }
    for (k = 0; k < 2u; k++)
        for (l = 0; l < DRUM_LANES; l++) {
            int32_t t, d, semi, vel;
            uint32_t len[8], dl = ds_lane(LANE_NOTE[l], &semi);
            const dbt_lane_t *m = dbt_of(K[k] - DRUM_SAMPLED, dl);
            beats += m != 0;
            for (t = DRUM_TUNE_MIN; t <= DRUM_TUNE_MAX; t++)
                for (d = DRUM_DEC_MIN; d <= DRUM_DEC_MAX; d++)
                    for (vel = 1; vel < 128; vel += 63) {
                        fresh(K[k]);
                        drum_tune[l] = t, drum_dec[l] = d;
                        drum_on(LANE_NOTE[l], vel);
                        if (vel == 64 && !t)
                            run(FS * 7u / CTL);
                        else
                            run(FS / 8u / CTL);
                        check(peak(0, nrec) < 65536, "bounded: kit, lane", k, l);
                        if (vel > 1)
                            check(peak(0, nrec) > 300, "audible: kit, lane", k, l);
                        if (vel == 64 && !t)
                            check(!sounding(), "ends: kit, lane", k, l), len[d + 4] = length();
                    }
            if (m) {
                check(len[0] < len[4] && len[4] < len[7], "DECAY: kit, lane", k, l);
                if (dl == 0u || dl == 5u || dl == 6u) {  /* TUNE, where a pitch is to be read */
                    double f[2];
                    for (t = 0; t < 2; t++) {
                        fresh(K[k]);
                        drum_tune[l] = t ? 7 : -8;
                        drum_on(LANE_NOTE[l], 100);
                        run(FS / 4u / CTL);
                        f[t] = pitch(FS / 12u, FS / 5u);
                    }
                    check(fabs(12 * log2(f[1] / f[0]) - 15) < .7, "TUNE's 15 semitones: kit, lane", k, l);
                }
            }
            /* a re-strike in its ring: one voice, no step before the new hit's own attack */
            fresh(K[k]);
            run(1);                                      /* (its first sample is part of its attack) */
            drum_on(LANE_NOTE[l], 110);
            run(12);
            n = nrec;
            q = step2(0, n);
            drum_on(LANE_NOTE[l], 110);
            run(12);
            if (m) {
                check(sounding() == 1, "one voice a drum: kit, lane", k, l);
                t = step2(n, n + 64u);
                /* (the cut sample falls 1/64 a sample: a corner of that size, never a step) */
                if (q < (uint32_t)peak(0, n) / 48u)
                    q = (uint32_t)peak(0, n) / 48u;
                worst = q && (uint32_t)(t * 100 / (int32_t)q) > worst ? (uint32_t)(t * 100 / (int32_t)q) : worst;
                check(t <= (int32_t)q * 3 / 2 + 60, "no click on a re-strike: its corner, the hit's", t, q);
            } else {
                check(drums.synth[0] == 1, "its dsnd_t: kit, lane", k, l);
            }
        }
    check(beats == 22, "J-BEAT's lanes, 12 and 10 (PEDAL is the closed hat)", beats, 0);
    for (k = 0; k < 2u; k++) {                           /* the choke */
        fresh(K[k]);
        drum_on(46, 120);
        run(20);
        n = nrec, q = step2(n - 512u, n);
        drum_on(42, 1);
        run(40);
        check(sounding() == 1 || peak(n + 512u, nrec) < 400, "the open hat choked", k, peak(n + 512u, nrec));
        check(step2(n, nrec) <= (int32_t)q * 2, "no click on the choke", step2(n, nrec), q);
    }
    for (k = 0; k < 2u; k++) {                           /* J-BEAT's and dsnd_t voices together: each its own */
        static int32_t sum[FS / 2];
        static const uint8_t N[5] = {36, 38, 42, 43, 49};
        memset(sum, 0, sizeof sum);
        for (l = 0; l < 6u; l++) {
            fresh(K[k]);
            for (q = 0; q < 5u; q++)
                if (l == 5u || q == l)
                    rng_state = 12345, drum_on(N[q], 100);   /* (a dsnd_t's noise: its seed) */
            run(FS / 2u / CTL);
            for (n = 0, t_max = 0; n < nrec; n++)
                if (l < 5u)
                    sum[n] += rec[n];
                else if (abs(sum[n] - rec[n]) > t_max)
                    t_max = abs(sum[n] - rec[n]);
        }
        check(t_max <= 16, "five drums at once, the sum of each", k, t_max);
    }
    for (k = 0; k < DS_NKITS; k++)                       /* every other kit: as before */
        for (l = 0; l < 16u; l++)
            if (k != 0u && k != 4u)
                check(!dbt_of(k, l), "the other kits: their dsnd_t", k, l);
    {   /* a user kit: its snare FROM 808, -6 dB, +2; the rest FROM TRAP */
        static int32_t a[4096];
        uint8_t *u = lnp_ukt[0];
        uint32_t i;
        double ra = 0, rb = 0;
        memset(u, 0, LNP_UKT_SZ);
        u[0] = LNP_UKT_USED, u[1] = 5, u[2] = LNP_UKT_VER;
        for (i = 0; i < 16u; i++)
            u[LNP_UKT_DR + 3 * i] = 5;
        u[LNP_UKT_DR + 3 * 2] = 0, u[LNP_UKT_DR + 3 * 2 + 1] = 2, u[LNP_UKT_DR + 3 * 2 + 2] = (uint8_t)-6;
        lnp_ukt_fix(u);
        fresh(DRUM_SAMPLED);
        drum_tune[2] = 2;
        drum_on(38, 100), run(128);
        memcpy(a, rec, sizeof a);
        fresh(DRUM_UKT);
        drum_on(38, 100), run(128);
        check(drums.synth[0] == 2, "K1's snare is J-BEAT's", drums.synth[0], 0);
        for (i = 0; i < 4096u; i++)
            ra += (double)a[i] * a[i], rb += (double)rec[i] * rec[i];
        check(fabs(10 * log10(rb / ra) + 6) < .2, "its LEVEL, TUNE (dB x 100)", (int)(1000 * log10(rb / ra)), 0);
        fresh(DRUM_UKT);
        drum_on(36, 100), run(2);
        check(drums.synth[0] == 1 && drums.sv[0].ds.d == &DS_KITS[5].s[0], "K1's kick is TRAP's", 0, 0);
        fresh(DRUM_SYN);
        drum_on(36, 100), run(2);
        check(drums.synth[0] == 1, "SYN1 plays its dsnd_t", 0, 0);
    }
    printf("J-BEAT: 9 kits x 12 drums x %u settings as the J Edition's; 808 and VINTAGE, %u lanes; re-strike's corner at most %u %% "
           "of the hit's own; %s\n", NKN, beats, worst, fails ? "FAIL" : "PASS");
    return fails != 0;
}
#endif
