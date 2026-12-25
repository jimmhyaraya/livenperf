/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya
 * Yei Edition: J-CZ1's TONE MIX, a second sound of the group over the track's (je_cz1.c cz_mix_t, voice.c cz_mix_play,
 * yei_store.c yei_mix_poll).
 *   X-1  off, whatever it remembers: every sound bit for bit as without it, eight notes
 *   X-2  on: the first sound as alone and the second under it: the mix is their sum; four notes; off again: eight
 *   X-3  its LEVEL: 9 the second sound's own, down evenly; the second's octaves
 *   X-4  another second sound while notes sound: those end, the next ones have it; no block out of bounds
 *   X-5  the user's version of the second sound; saved with the first, loaded back
 *   X-6  MONO, LEGATO, every pair of the 24 with random notes: both voices released, silence at the end
 *   cc -O1 -w -pthread -DFELUCCA_JUNO=1 -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_czmix_test tests/yei_czmix_test.c -lm */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
#include <math.h>
static int cfails;
#define CK(c, ...) do { int ok_ = !!(c); printf("yei czmix: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); cfails += !ok_; } while (0)
#define NB 1200u                                           /* blocks of a take: 0.87 s */
static int32_t A[NB * CTL], B[NB * CTL], M[NB * CTL];
static uint32_t RS = 77;
static uint32_t rn(uint32_t n) { RS = RS * 1664525u + 1013904223u; return (RS >> 8) % n; }
static uint32_t most;                                      /* the most voices at once */
static void blk(track_t *t, int32_t *o)
{
    int32_t b[2 * CTL];
    uint32_t i, n = 0;
    memset(b, 0, sizeof b);
    engine_block(t);
    track_render(t, b, CTL);
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active != 0;
    most = n > most ? n : most;
    for (i = 0; o && i < CTL; i++)
        o[i] = b[2 * i];
}
static uint32_t busy(const track_t *t) { uint32_t i, n = 0; for (i = 0; i < NVOICE; i++) n += t->v[i].active && t->v[i].gate; return n; }
static void quiet(track_t *t)                              /* all let go, silence, every state as at power-on */
{
    trk_all_off(t);
    for (uint32_t i = 0; i < 40u; i++)
        blk(t, 0);
    memset(CZ_MEM(t)->v, 0, sizeof CZ_MEM(t)->v);
    CZ_MEM(t)->rng = 1;
    memset(t->v, 0, sizeof t->v);
    t->rr = 0;
}
static void put(uint32_t pr) { yload(YEI_GZ * YEI_GSIZE + pr); ycz_full(TSEL); TSEL->p[P_VINT] = 0; }
static void take(int32_t *o, const uint8_t *n, uint32_t nn)
{
    track_t *t = TSEL;
    uint32_t i, k;
    quiet(t);
    most = 0;
    for (i = 0; i < NB; i++) {
        for (k = 0; k < nn; k++) {
            if (i == 4u + k)
                trk_note_on(t, n[k], 100);
            if (i == 700u)
                trk_note_off(t, n[k]);
        }
        blk(t, o + i * CTL);
    }
}
static double rms(const int32_t *a) { double s = 0; uint32_t i; for (i = 0; i < NB * CTL; i++) s += (double)a[i] * a[i]; return sqrt(s / (NB * CTL)); }

int main(void)
{
    static const uint8_t C1[1] = {57}, C8[8] = {48, 52, 55, 59, 62, 65, 69, 72};
    static int16_t keep[P_COUNT];
    static const uint8_t PA[6] = {23, 1, 3, 17, 16, 6}, PB[6] = {17, 5, 0, 14, 2, 22};
    track_t *t;
    uint32_t i, k, j, bad;
    double w = 0;
    ysetup();
    t = TSEL;
    for (i = bad = 0; i < 24u; i++) {
        put(i);
        take(A, C8, 8);
        k = most;
        put(i);
        ycz_tmix(t, 1 + (int32_t)((i + 5u) % 24u), 7, 0);
        yei_mix_poll();
        take(B, C8, 8);
        bad += memcmp(A, B, sizeof A) != 0 || most != k || cz_mix_on(t);
    }
    CK(!bad, "X-1 off: the 24 sounds bit for bit as without it (%u bad)", bad);
    for (i = bad = 0; i < 6u; i++) {
        double e = 0, s = 0;
        put(PB[i]);
        k = (uint32_t)t->p[P_TRANS];
        take(B, C1, 1);
        put(PA[i]);
        k = k != (uint32_t)t->p[P_TRANS];
        take(A, C1, 1);
        ycz_tmix(t, 1 + PB[i], 9, 1);
        yei_mix_poll();
        take(M, C1, 1);
        j = most;
        take(M, C8, 8);
        bad += j != 2u || most != (t->p[P_VOICE] ? 2u : 8u) || busy(t) || trk_npoly(t) != 4u;
        take(M, C1, 1);
        s = rms(M), e = sqrt(rms(A) * rms(A) + rms(B) * rms(B));
        if (!k && fabs(20 * log10(s / e)) > w)
            w = fabs(20 * log10(s / e));
        bad += rms(M) <= rms(A) * 0.9;
        ycz_tmix(t, 1 + PB[i], 9, 0);
        take(M, C1, 1);
        bad += memcmp(M, A, sizeof A) != 0 || trk_npoly(t) != NVOICE;
    }
    CK(!bad && w < 1.5, "X-2 on: both sounds, their energies added (within %.1f dB), four notes; off: eight, as before (%u bad)", w, bad);
    {   /* LEVEL and the octaves: a silent first sound (its DCA 0) leaves the second alone */
        double lv[10];
        put(23);
        for (k = 0; k < 8u; k++)
            CZ_TONE(t)->level[2][k] = CZ_TONE(t)->level[5][k] = 0;
        for (i = 1, bad = 0; i <= 9u; i++) {
            ycz_tmix(t, 1 + 17, (int32_t)i, 1);
            yei_mix_poll();
            take(M, C1, 1);
            lv[i] = rms(M);
            bad += i > 1u && (lv[i] <= lv[i - 1u] || fabs(lv[i] / lv[1] - i) > 0.12 * i);
        }
        CK(!bad, "X-3 LEVEL 1 .. 9: %.0f .. %.0f, even steps (%u bad)", lv[1], lv[9], bad);
        put(17);
        take(B, C1, 1);
        w = LEVEL_Q12[t->p[P_LEVEL]];                        /* (LEVEL is the mixer's, after this) */
        put(23);
        t->p[P_LEVEL] = 127;
        for (k = 0; k < 8u; k++)
            CZ_TONE(t)->level[2][k] = CZ_TONE(t)->level[5][k] = 0;
        ycz_tmix(t, 1 + 17, 9, 1);
        yei_mix_poll();
        take(M, C1, 1);
        printf("  alone %.0f, as a second sound at 9 %.0f (%+.2f dB)\n", rms(B), rms(M) * LEVEL_Q12[127] / w, 20 * log10(rms(M) * LEVEL_Q12[127] / w / rms(B)));
        CK(fabs(20 * log10(rms(M) * LEVEL_Q12[127] / w / rms(B))) < 0.5, "X-3 at 9 the level it has by itself");
    }
    {   /* another one while it sounds */
        put(1);
        ycz_tmix(t, 1 + 5, 6, 1), yei_mix_poll();
        quiet(t);
        for (i = 0, bad = 0, w = 0; i < 6000u; i++) {
            int32_t o[CTL];
            if (!(i % 50u))
                trk_note_on(t, 40u + (i / 50u * 7u) % 40u, 100);
            if (i % 50u == 37u && i > 200u)
                trk_note_off(t, 40u + ((i - 200u) / 50u * 7u) % 40u);
            if (!(i % 131u))
                ycz_tmix(t, 1 + (int32_t)rn(24), 1 + (int32_t)rn(9), rn(5) != 0), yei_mix_poll();
            blk(t, o);
            for (k = 0; k < CTL; k++)
                w = fabs(o[k]) > w ? fabs(o[k]) : w;
        }
        CK(w > 100 && w < 200000, "X-4 a second sound chosen while notes sound, 45 times: peak %.0f", w);
    }
    {   /* the user's version, a save, a load */
        double a, b;
        put(17);
        for (k = 0; k < 8u; k++)
            CZ_TONE(t)->level[2][k] = CZ_TONE(t)->level[5][k] = 0;
        i = (uint32_t)yei_store_save((uint16_t)(YEI_GZ * YEI_GSIZE + 17u));
        put(1);
        ycz_tmix(t, 1 + 17, 7, 1), yei_mix_poll();
        take(M, C1, 1), b = rms(M);
        yei_store_reset((uint16_t)(YEI_GZ * YEI_GSIZE + 17u));
        yei_mix_poll();
        take(M, C1, 1), a = rms(M);
        put(1);
        take(A, C1, 1);
        CK(a > 1.05 * b && fabs(b / rms(A) - 1) < 0.01, "X-5 the user's version of the second sound (a silent one here), its reset (%.0f %.0f %.0f)", b, a, rms(A));
        ycz_tmix(t, 1 + 17, 7, 1), yei_mix_poll();
        memcpy(keep, t->p, sizeof keep);
        take(A, C1, 1);
        i = (uint32_t)yei_store_save((uint16_t)(YEI_GZ * YEI_GSIZE + 2u));
        yload(YEI_GA * YEI_GSIZE);
        yload(YEI_GZ * YEI_GSIZE + 2u);
        yei_mix_poll();
        take(B, C1, 1);
        CK(t->p[CF_MIX] == 18 && t->p[CF_MIXL] == 7 && cz_mix_on(t) && !memcmp(keep, t->p, sizeof keep) && !memcmp(A, B, sizeof A),
           "X-5 saved with the first sound: back, bit for bit");
        yei_store_reset((uint16_t)(YEI_GZ * YEI_GSIZE + 2u));
    }
    for (i = bad = 0; i < 24u * 24u; i++) {
        uint8_t on[16] = {0};
        put(i / 24u);
        t->p[P_VOICE] = i % 3u == 1u ? V_MONO : i % 3u == 2u ? V_LEGATO : t->p[P_VOICE];
        ycz_tmix(t, 1 + (int32_t)(i % 24u), 1 + (int32_t)(i % 9u), 1), yei_mix_poll();
        quiet(t);
        for (j = 0; j < 40u; j++) {
            k = rn(16);
            on[k] ^= 1;
            on[k] ? trk_note_on(t, 40u + k * 3u, 30u + rn(97)) : trk_note_off(t, 40u + k * 3u);
            for (uint32_t b = 1u + rn(12); b--;)
                blk(t, 0);
        }
        for (k = 0; k < 16u; k++)
            on[k] ? trk_note_off(t, 40u + k * 3u) : (void)0;
        bad += busy(t) != 0;
        for (j = 0; j < 40000u; j++) {
            blk(t, 0);
            for (k = 0; k < NVOICE && !t->v[k].active; k++)
                ;
            if (k == NVOICE)
                break;
        }
        bad += j == 40000u;
    }
    CK(!bad, "X-6 576 pairs, POLY MONO LEGATO, random notes: every voice let go and ended (%u bad)", bad);
    {                                                       /* a turn never touches a voice's sound under it (QA, CZF-3) */
        uint32_t late = 0, seen = 0;
        uint8_t mine[NVOICE];
        int16_t ref[NVOICE];
        for (i = bad = 0; i < 24u; i++) {
            cz_part_t *z = CZ_MEM(t);
            put(i);
            ycz_tmix(t, 1 + (int32_t)((i + 7u) % 24u), 9, 1), yei_mix_poll();
            quiet(t);
            for (j = 0; j < 24u; j++) {
                if (!(j % 5u))                              /* notes held through one turn or several, let go now and then */
                    trk_note_on(t, 45u + (j / 5u) * 4u, 100);
                if (j % 10u == 8u)
                    trk_note_off(t, 45u + (j / 10u) * 4u);
                blk(t, 0);
                ycz_tmix(t, 1 + (int32_t)((i + 8u + j) % 24u), 9, 1);
                for (uint32_t b = 0; b < 40u; b++) {
                    for (k = 0; k < NVOICE; k++)
                        mine[k] = t->v[k].active ? z->v[k].mx : 0, ref[k] = mine[k] ? z->mix[mine[k] - 1u].ref : 0;
                    yei_mix_poll();
                    for (k = 0; k < NVOICE; k++)
                        if (mine[k])
                            seen++, bad += z->mix[mine[k] - 1u].ref != ref[k];
                    blk(t, 0);
                }
                late += !cz_mix_on(t);                      /* .. and is there for the next note in 40 blocks */
            }
        }
        CK(!bad && !late && seen > 10000u, "X-7 TONE turned under held notes: what sounds keeps its sound, the next has the new one (%u looked at, %u bad, %u late)", seen, bad, late);
    }
    printf("yei czmix: %s (%d FAIL)\n", cfails ? "FAILED" : "all ok", cfails);
    return cfails != 0;
}
