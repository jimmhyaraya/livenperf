/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-106, the engine LIVEnPERF and the J Edition share (shared/engines/je_106.c), in LIVEnPERF's host (eng_dco.c):
 *   1 the same values give the J Edition's samples (tests/shared_106_ref.h, made by this file built in its tree: a hash where
 *     nothing of the host comes in, else the level of each 1/16 of the phrase, both sides, within three steps of 0.4 dB: a
 *     note's first block rises before its velocity here, after it there)
 *   2 every value over its range, alone and at random: bounded, silent after its notes
 *   3 no click: a retrigger (with ENV inverted too), a knob or a switch turned under a held note
 *   4 from25: every factory sound of the old engine, and random ones: in range, heard
 *   5 a USER sound stored and loaded: the same values
 *   gcc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o out tests/shared_106_test.c -lm
 *   the reference: in the J Edition's tree (yei/), gcc -O2 -w -DREF_YEI=1 -DJR_HOST=1 -Ibuild/gen -Ifirmware/src -Itests
 *     -o out a/copy/of/shared_106_test.c -lm && ./out > .../shared_106_ref.h (a copy: its own hostsim.c is the one wanted) */
#ifdef REF_YEI
#define main hostsim_main
#include "hostsim.c"
#undef main
#else
#include "editor_host.c"                               /* (hostsim.c and the stores) */
#endif
#include <math.h>

typedef struct {
    const char *n;
    int16_t wave, pwm, sub, nois, hpf, cut, res, chor, kybd, vca, a, d, s, r, edf, eds, lr, lw, lf, lp, lc, ls, vc, gl;
    uint8_t exact;
} pt_t;
static const pt_t P[] = {
    /*           W PWM SUB NZ H CUT RES C KY V  A   D   S   R    ENV SHP  LR LW LF LP LC LS  VC GL exact */
    {"saw",      0, 0, 0, 0, 1, 70, 10, 0, 64, 0, 20, 40, 100, 40, 0, 0, 40, 1, 0, 0, 0, 0, 0, 0, 1},
    {"brass",    0, 0, 60, 0, 1, 35, 20, 0, 90, 0, 10, 50, 60, 40, 30, 0, 40, 1, 0, 0, 0, 0, 0, 0, 1},
    {"boost",    2, 40, 90, 20, 0, 50, 40, 0, 40, 0, 12, 40, 80, 50, 15, 0, 40, 1, 0, 0, 0, 0, 0, 0, 1},
    {"hpf 3",    1, 60, 0, 40, 3, 90, 60, 0, 127, 0, 10, 40, 80, 50, -20, 20, 40, 1, 0, 0, 0, 0, 0, 0, 1},
    {"sings",    3, 0, 0, 0, 1, 50, 127, 0, 127, 0, 20, 40, 100, 40, 0, 0, 40, 1, 0, 0, 0, 0, 0, 0, 1},
    {"pwm lfo",  2, 0, 30, 0, 2, 70, 10, 0, 64, 0, 30, 40, 100, 60, 5, 0, 60, 1, 30, 0, 20, 50, 0, 0, 1},
    {"s&h off",  0, 0, 0, 60, 1, 60, 80, 0, 64, 0, 20, 40, 100, 40, 0, 0, 90, 3, 0, 0, 30, 0, 0, 0, 1},
    {"vibrato",  0, 0, 0, 0, 1, 80, 10, 0, 64, 0, 20, 40, 100, 40, 0, 0, 80, 1, 20, 40, 0, 0, 0, 0, 0},
    {"chorus 1", 0, 0, 40, 0, 1, 70, 10, 1, 64, 0, 20, 40, 100, 40, 0, 0, 40, 1, 0, 0, 0, 0, 0, 0, 0},
    {"chorus 2", 2, 30, 40, 0, 0, 70, 10, 2, 64, 0, 20, 40, 100, 40, 0, 0, 40, 1, 0, 0, 0, 0, 0, 0, 0},
    {"chorus 3", 1, 10, 0, 30, 2, 80, 40, 3, 64, 0, 20, 40, 100, 40, 0, 0, 40, 1, 0, 0, 0, 0, 0, 0, 0},
    {"gate",     1, 0, 60, 0, 1, 60, 60, 0, 64, 1, 0, 20, 60, 30, 10, 0, 40, 1, 0, 0, 0, 0, 0, 0, 0},
    {"snappy",   0, 0, 40, 0, 1, 60, 30, 1, 64, 0, 0, 10, 0, 0, 30, 0, 40, 1, 0, 0, 0, 0, 0, 0, 0},
    {"inverted", 2, 20, 40, 0, 1, 90, 50, 0, 64, 0, 0, 20, 60, 70, -40, 0, 40, 1, 0, 0, 0, 0, 0, 0, 0},
};
#define NP (sizeof P / sizeof P[0])
#define NW 16u
typedef struct { uint32_t h; uint8_t l[NW], r[NW]; } ref_t;
#ifdef REF_YEI
#define E_ ENGI_JUNO
#define SETP(q, x) ((q)[P_E0] = (x)->wave, (q)[P_E1] = (x)->pwm, (q)[P_E2] = (x)->sub, (q)[P_E3] = (x)->nois, (q)[P_E6] = (x)->hpf, \
                    (q)[P_E4] = (x)->cut, (q)[P_E5] = (x)->res, (q)[P_E7] = (x)->kybd, (q)[P_FTYPE] = (x)->vca, (q)[P_CHOR] = (x)->chor, (q)[P_ED_FX] = 2)
#else
#define E_ ENGI_DCO
#define SETP(q, x) ((q)[P_E0] = (x)->wave, (q)[P_E1] = (x)->pwm, (q)[P_E2] = (x)->sub, (q)[P_E3] = (x)->nois, (q)[P_E4] = (x)->hpf, \
                    (q)[P_E5] = (x)->cut, (q)[P_E6] = (x)->res, (q)[P_E7] = (x)->chor, (q)[P_X0] = (x)->kybd, (q)[P_X1] = (x)->vca)
#include "shared_106_ref.h"
#endif
static void setp(int16_t *q, const pt_t *x)
{
    SETP(q, x);
    q[P_ATK] = x->a, q[P_DEC] = x->d, q[P_SUS] = x->s, q[P_REL] = x->r, q[P_ED_FLT] = x->edf, q[P_ED_SHP] = x->eds;
    q[P_LRATE] = x->lr, q[P_LWAVE] = x->lw, q[P_LFADE] = x->lf, q[P_LD_PIT] = x->lp, q[P_LD_FLT] = x->lc, q[P_LD_SHP] = x->ls;
    q[P_VOICE] = x->vc, q[P_GLIDE] = x->gl, q[P_LTRIG] = 1, q[P_ED_PIT] = 0, q[P_LD_AMP] = 0, q[P_ESYNC] = 0;
}
static track_t *part(void)
{
    host_tracks_init();
    trk[0].engine = trk[0].eng_req = E_;
    return &trk[0];
}
static int32_t L[CTL], Rr[CTL];
static uint32_t blk(track_t *t)                       /* a block of the part: its two sides */
{
    uint32_t i, n = track_render(t, L, CTL);
#ifdef REF_YEI
    static int32_t b[CTL];
    memcpy(b, L, sizeof b);
    juno_chorus(&jch[0], (uint32_t)t->p[P_CHOR], 2u, b, L, Rr, CTL);
#else
    const int32_t *s = lnp_side_of(t, L);
    for (i = 0; i < CTL; i++) {
        int32_t m = L[i], d = s ? s[i] : 0;
        L[i] = m + d, Rr[i] = m - d;
    }
#endif
    return n;
}
/* the phrase: a chord, a retrigger as it dies, a bass; 1.5 s */
static void phrase(const pt_t *x, ref_t *R)
{
    track_t *t = part();
    uint32_t b, i, nb = 3u * FS / 2u / CTL;
    double e[NW] = {0}, f[NW] = {0};
    setp(t->p, x);
    R->h = 2166136261u;
    for (b = 0; b < nb; b++) {
        if (b == 4u || b == nb / 2u + 1u)   /* (a window's start: the first block's rise is the host's) */
            trk_note_on(t, 48, 100), trk_note_on(t, 55, 80), trk_note_on(t, 63, 100);
        if (b == nb * 3u / 8u || b == nb * 5u / 6u)
            trk_note_off(t, 48), trk_note_off(t, 55), trk_note_off(t, 63);
        if (b == nb * 3u / 4u + 1u)
            trk_note_on(t, 36, 100);
        if (b == nb * 7u / 8u)
            trk_note_off(t, 36);
        blk(t);
        for (i = 0; i < CTL; i++) {
            R->h = (R->h ^ (uint32_t)L[i]) * 16777619u;
            e[b * NW / nb] += (double)L[i] * L[i], f[b * NW / nb] += (double)Rr[i] * Rr[i];
        }
    }
    for (i = 0; i < NW; i++) {                        /* (0.4 dB a step) */
        e[i] = 10 * log10(e[i] * NW / nb / CTL + 1), f[i] = 10 * log10(f[i] * NW / nb / CTL + 1);
        R->l[i] = (uint8_t)(e[i] * 2.5 + 0.5), R->r[i] = (uint8_t)(f[i] * 2.5 + 0.5);
    }
}
#ifdef REF_YEI
int main(void)
{
    uint32_t i, k;
    printf("/* made by tests/shared_106_test.c built in the J Edition's tree (its J-106, Yei 0.6.4's law): do not edit */\nstatic const ref_t REF[NP] = {\n");
    for (i = 0; i < NP; i++) {
        ref_t R;
        int fd[2];
        pipe(fd);
        if (!fork()) {
            velo_set(0, VELO_NORMAL), velo_set_lo(0, 1);
            phrase(&P[i], &R), write(fd[1], &R, sizeof R), _exit(0);
        }
        read(fd[0], &R, sizeof R), wait(0);
        printf("    {0x%08Xu, {", R.h);
        for (k = 0; k < NW; k++) printf("%u%s", R.l[k], k < NW - 1u ? ", " : "}, {");
        for (k = 0; k < NW; k++) printf("%u%s", R.r[k], k < NW - 1u ? ", " : "}},");
        printf("   /* %s */\n", P[i].n);
    }
    printf("};\n");
    return 0;
}
#else
static int fails;
#define CHK(ok, ...) do { if (!(ok)) { printf("shared 106: FAIL "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
/* in a child, from power-on; its result */
#define CHILD(T, r, ...) do { int fd_[2]; pipe(fd_); fflush(stdout); if (!fork()) { __VA_ARGS__; write(fd_[1], &r, sizeof r); _exit(0); } \
                               read(fd_[0], &r, sizeof r); wait(0); close(fd_[0]); close(fd_[1]); } while (0)
static uint32_t rs = 12345u;
static uint32_t rnd(uint32_t n) { rs = rs * 1664525u + 1013904223u; return (rs >> 12) % n; }

static int32_t pkb(void)
{
    int32_t p = 0;
    uint32_t i;
    for (i = 0; i < CTL; i++)
        p = abs(L[i]) > p ? abs(L[i]) : p, p = abs(Rr[i]) > p ? abs(Rr[i]) : p;
    return p;
}
/* every voice: the peak, and what is left at the end */
static void loud(const int16_t *set, uint32_t nset, int32_t *pk, int32_t *rest)
{
    track_t *t = part();
    uint32_t b, i;
    int16_t *q = t->p;
    setp(q, &P[2]);
    q[P_REL] = 5;
    for (i = 0; i < nset; i++)
        q[set[2 * i]] = set[2 * i + 1];
    *pk = *rest = 0;
    for (b = 0; b < 700u; b++) {
        if (b == 2u || b == 300u)
            for (i = 0; i < JUNO_POLY; i++)
                trk_note_on(t, 30u + 11u * i, 127);
        if (b == 280u || b == 500u)
            trk_all_off(t);
        blk(t);
        *pk = pkb() > *pk ? pkb() : *pk;
        if (b >= 690u && q[P_REL] < 10)
            *rest = pkb() > *rest ? pkb() : *rest;
    }
}
/* (160: the corner of voice.c's PE_DIP ramps, a switch's, on the loudest bass, about -40 dB.)
 * the most the output's second difference reaches in the blocks [b0, b1): a step stands out on a dark sound */
static int32_t d2max(track_t *t, uint32_t n, int32_t z[4])
{
    int32_t m = 0, a;
    uint32_t i;
    while (n--) {
        blk(t);
        for (i = 0; i < CTL; i++) {
            a = abs(L[i] - 2 * z[0] + z[1]), m = a > m ? a : m;
            a = abs(Rr[i] - 2 * z[2] + z[3]), m = a > m ? a : m;
            z[1] = z[0], z[0] = L[i], z[3] = z[2], z[2] = Rr[i];
        }
    }
    return m;
}
typedef struct { const char *n; int16_t id, v0, v1; } kn_t;
static const kn_t KN[] = {
    {"WAVE", P_E0, 0, 1}, {"WAVE off", P_E0, 2, 3}, {"PWM", P_E1, 0, 127}, {"SUB", P_E2, 0, 127}, {"NOIS", P_E3, 0, 127}, {"HPF 0-3", P_E4, 0, 3},
    {"HPF 1-0", P_E4, 1, 0}, {"CUT", P_E5, 20, 60}, {"RES", P_E6, 0, 100}, {"CHOR I", P_E7, 0, 1}, {"CHOR II-off", P_E7, 2, 0},
    {"CHOR I-I+II", P_E7, 1, 3}, {"KYBD", P_X0, 0, 127}, {"VCA gate", P_X1, 0, 1}, {"VCA env", P_X1, 1, 0}, {"SUS", P_SUS, 127, 20},
    {"SUS up", P_SUS, 20, 127}, {"ENV", P_ED_FLT, 0, 40}, {"LFO FLT", P_LD_FLT, 0, 60},
};
int main(void)
{
    uint32_t i, k, j;
    /* 1 */
    for (i = 0; i < NP && !BOARD_SMK37; i++) {          /* (the SMK's velocity curve is another) */
        ref_t R;
        int d = 0;
        CHILD(ref_t, R, phrase(&P[i], &R));
        for (k = 0; k < NW; k++) {
            int a = abs(R.l[k] - REF[i].l[k]), b = abs(R.r[k] - REF[i].r[k]);
            d = a > d ? a : d, d = b > d ? b : d;
        }
        if (P[i].exact)
            CHK(R.h == REF[i].h, "%s: not the J Edition's samples (%d)", P[i].n, d);
        else
            CHK(d <= 3, "%s: %.1f dB from the J Edition's", P[i].n, d * 0.4);
    }
    /* 2 */
    {
        static const int16_t ID[] = {P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7, P_X0, P_X1, P_ATK, P_DEC, P_SUS, P_REL, P_ED_FLT,
                                     P_ED_SHP, P_ED_PIT, P_LRATE, P_LWAVE, P_LFADE, P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP, P_TRANS,
                                     P_LSYNC, P_ESYNC, P_LPOL, P_VOICE, P_GLIDE};
        int32_t top = 0;
        for (i = 0; i < NELEM(ID); i++)
            for (k = 0; k < 4u; k++) {
                const param_desc_t *d = up_desc(ENGI_DCO, (uint32_t)ID[i]);
                int16_t s[2] = {ID[i], (int16_t)(d->min + (d->max - d->min) * (int32_t)k / 3)};
                int32_t r[2];
                CHILD(int32_t, r, loud(s, 1, &r[0], &r[1]));
                CHK(r[0] > 0 && r[0] < 1400000 && r[1] < 64, "%s %d: peak %d, left %d", d->label, s[1], r[0], r[1]);
                top = r[0] > top ? r[0] : top;
            }
        for (j = 0; j < 150u; j++) {
            int16_t s[2 * NELEM(ID)];
            int32_t r[2];
            for (i = 0; i < NELEM(ID); i++) {
                const param_desc_t *d = up_desc(ENGI_DCO, (uint32_t)ID[i]);
                s[2 * i] = ID[i], s[2 * i + 1] = (int16_t)(d->min + (int32_t)rnd((uint32_t)(d->max - d->min + 1)));
            }
            CHILD(int32_t, r, loud(s, NELEM(ID), &r[0], &r[1]));
            CHK(r[0] < 1400000 && r[1] < 64, "random %u: peak %d, left %d", j, r[0], r[1]);
            top = r[0] > top ? r[0] : top;
        }
        printf("shared 106: %u voices at most %d (one 24000)\n", JUNO_POLY, top);
    }
    /* 3 */
    for (i = 0; i < NELEM(KN) + 4u; i++) {
        int32_t r[2], z[4] = {0};
        CHILD(int32_t, r, {
            track_t *t = part();
            setp(t->p, &P[0]);
            t->p[P_E0] = 2, t->p[P_E5] = 45, t->p[P_E6] = 0, t->p[P_E2] = 60, t->p[P_ATK] = 0, t->p[P_REL] = 60;
            if (i < NELEM(KN)) {
                t->p[KN[i].id] = KN[i].v0;
                trk_note_on(t, 45, 100);
                d2max(t, 300, z), r[0] = d2max(t, 120, z);
                t->p[KN[i].id] = KN[i].v1;
                r[1] = d2max(t, 40, z);
                { int32_t e = (d2max(t, 60, z), d2max(t, 120, z)); r[0] = e > r[0] ? e : r[0]; }   /* (the new sound's own) */
            } else {                                    /* again in its release; held; ENV inverted; GATE */
                uint32_t c = i - NELEM(KN);
                t->p[P_ED_FLT] = c == 2u ? -40 : 0, t->p[P_E5] = c == 2u ? 70 : 45, t->p[P_X1] = c == 3u, t->p[P_REL] = c == 2u ? 80 : 60;
                trk_note_on(t, 45, 100);
                r[0] = d2max(t, 300, z);
                if (c != 1u)
                    trk_note_off(t, 45), k = (uint32_t)d2max(t, 60, z), r[0] = (int32_t)k > r[0] ? (int32_t)k : r[0];
                trk_note_on(t, 45, 100);
                r[1] = d2max(t, 60, z);
            }
        });
        CHK(r[1] <= r[0] * 2 + (BOARD_SMK37 ? 400 : 160), "%s: a step of %d, the sound's own %d", i < NELEM(KN) ? KN[i].n : "retrigger", r[1], r[0]);
        if (getenv("VERBOSE"))
            printf("%s %d / %d\n", i < NELEM(KN) ? KN[i].n : "retrigger", r[1], r[0]);
    }
    /* 4: PLS SAW SUB NOIS HPF CUT RES CHOR, ADSR, ENV > FLT as 2.5.1 had them */
    {
        static const int8_t O[12][13] = {
            {0, 110, 40, 0, 1, 58, 10, 2, 70, 90, 115, 80, 14}, {40, 90, 100, 0, 0, 34, 30, 0, 0, 60, 60, 18, 50},
            {0, 120, 0, 0, 2, 66, 0, 1, 50, 90, 120, 70, 8}, {0, 120, 50, 0, 1, 44, 20, 1, 14, 80, 100, 36, 44},
            {64, 60, 30, 0, 1, 50, 16, 3, 0, 70, 60, 40, 36}, {0, 110, 0, 0, 1, 70, 10, 1, 0, 64, 127, 16, 0},
            {0, 110, 40, 0, 1, 60, 10, 3, 80, 90, 115, 90, 14}, {0, 120, 0, 0, 2, 62, 0, 3, 60, 90, 120, 70, 8},
            {0, 110, 30, 0, 1, 80, 30, 2, 0, 80, 50, 20, 60}, {30, 0, 40, 0, 1, 66, 30, 1, 2, 70, 110, 30, 30},
            {64, 40, 0, 0, 1, 56, 20, 1, 0, 70, 30, 40, 60}, {64, 0, 100, 0, 0, 30, 20, 0, 0, 60, 90, 20, 40}};
        for (i = 0; i < 12u + 200u; i++) {
            int16_t p[P_NALL], q[P_NALL];
            int32_t r[2];
            up_defs(ENGI_DCO, p);
            for (k = 0; k < 13u; k++) {
                static const uint8_t ID[13] = {P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7, P_ATK, P_DEC, P_SUS, P_REL, P_ED_FLT};
                p[ID[k]] = i < 12u ? O[i][k] : (int16_t)(k == 4u || k == 7u ? rnd(4) : k == 12u ? (int32_t)rnd(128) - 64 : rnd(128));
            }
            if (i >= 12u)
                p[P_LRATE] = (int16_t)rnd(128), p[P_LFADE] = (int16_t)rnd(128), p[P_LD_PIT] = (int16_t)(rnd(128) - 64), p[P_LD_FLT] = (int16_t)(rnd(128) - 64),
                p[P_LD_SHP] = (int16_t)(rnd(128) - 64), p[P_ED_SHP] = (int16_t)(rnd(128) - 64), p[P_ED_FX] = (int16_t)(rnd(128) - 64),
                p[P_ESYNC] = (int16_t)rnd(2), p[P_AT] = LNP_AT_PACK(rnd(11), LNP_AT_SHAPE, (int32_t)rnd(128) - 64);
            memcpy(q, p, sizeof q);
            dco_from25(q);
            memcpy(p, q, sizeof q);
            up_clampv(ENGI_DCO, q);
            CHK(!memcmp(p, q, sizeof q), "from25 %u: out of range", i);
            CHK(LNP_AT_DST(q[P_AT]) == (i < 12u ? LNP_AT_DST(TP[P_AT].def) : LNP_AT_SHAPE), "from25 %u: AFTERTOUCH's place", i);
            if (i < 12u) {
                CHILD(int32_t, r, {
                    track_t *t = part();
                    memcpy(t->p, q, sizeof q);
                    trk_note_on(t, 48, 100);
                    for (r[0] = r[1] = 0, k = 0; k < 300u; k++)
                        blk(t), r[0] = pkb() > r[0] ? pkb() : r[0];
                });
                CHK(r[0] > 1000, "from25 %u: heard (%d)", i, r[0]);
            }
        }
    }
    /* a chord of JUNO_POLY sounds whole */
    CHILD(uint32_t, k, {
        track_t *t = part();
        setp(t->p, &P[0]);
        for (i = 0; i < JUNO_POLY; i++) trk_note_on(t, 40u + 5u * i, 100);
        for (i = 0; i < 400u; i++) blk(t);
        for (i = k = 0; i < NVOICE; i++) k += t->v[i].active && t->v[i].gate && t->v[i].env_out > 8000;
    });
    CHK(k == JUNO_POLY, "a chord of %u: %u sound", JUNO_POLY, k);
    /* 5 */
    for (i = 0; i < ENG_DCO.npresets; i++) {
        up_crec_t c;
        int16_t p[P_NALL], q[P_NALL];
        up_defs(ENGI_DCO, p);
        for (k = 0; k < 8u; k++)
            p[P_E0 + k] = ENG_DCO.presets[i].e[k];
        p[P_X0] = (int16_t)(i * 8u & 127u), p[P_X1] = (int16_t)(i & 1u);
        up_pack(&c, ENGI_DCO, "T", p, 0);
        up_cvalues(&c, q);
        CHK(!memcmp(p, q, sizeof p), "stored and loaded, preset %u", i);
    }
    /* 6 (Jim on the FM-1: a hiss under RAIN PLUCK as it died) the chorus keeps a signal under 64: a level of 40 comes out as
     * it is on both sides, dry and wet, and of -40 its mirror; it came out 0 and -64 */
    {
        static juno_chorus_t ch;
        int32_t in[CTL], l[CTL], r[CTL], o[2][2];
        for (k = 0; k < 2u; k++) {
            memset(&ch, 0, sizeof ch);
            for (i = 0; i < CTL; i++) in[i] = k ? -40 : 40;
            for (i = 0; i < 400u; i++) juno_chorus(&ch, 2u, 2u, in, l, r, CTL);
            o[k][0] = l[CTL - 1], o[k][1] = r[CTL - 1];
        }
        CHK(o[0][0] > 70 && o[0][0] < 100 && abs(o[0][0] - o[0][1]) <= 2, "the chorus, a level of 40: %d and %d out", o[0][0], o[0][1]);
        CHK(abs(o[0][0] + o[1][0]) <= 2 && abs(o[0][1] + o[1][1]) <= 2, "the chorus, a level of -40: %d and %d out", o[1][0], o[1][1]);
    }
    printf("shared 106: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
#endif
