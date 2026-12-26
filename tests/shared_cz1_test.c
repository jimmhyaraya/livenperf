/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.6: J-CZ1 (PHASE), the engine shared with the J Edition (shared/engines/je_cz1.c).
 *   a  the same values give the same samples as the J Edition's own eng_cz.c: NC sounds drawn at random, a note held and
 *      let go. HASH was printed by this file built in its tree (0.6.5, 4d823bf6; je_cz1.c put
 *      in that tree with JE_OLD_LAW 1 gives its samples too, CZ_HW 0 and 1):
 *      gcc -O2 -w -DYEI_SIDE -DJR_HOST=1 -Ibuild/gen -Ifirmware/src -Itests -o x <this file> -lm
 *   b  every value over its range, and all of them at random: the peak bounded, no DC
 *   c  no click: a value turned from one end to the other, a note let go, struck again, given up, the sound changed
 *      (the grain of an attack or a release: tests/lnp_phase25_test.c)
 *   d  a sound of the engine before (from25): every factory one of it in range and as loud
 *   e  a USER sound: stored, loaded, the same 24 values
 *   f  the ENV DCW page follows the volume, a turn makes it its own from there
 *   g  a glide goes to its note; UNISON
 *   gcc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o out tests/shared_cz1_test.c -lm */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifdef YEI_SIDE
#define main hostsim_main
#include "hostsim.c"
#undef main
#else
#include "editor_host.c"
#endif
#include <math.h>
#ifdef YEI_SIDE
static const uint8_t XI[16] = {P_FM2_ATK, P_FM2_DEC, P_FM2_SUS, P_FM2_REL, P_FM1_ATK, P_FM1_DEC, P_FM1_SUS, P_FM1_REL,
                               P_FM1_LEVEL, P_FM4_LEVEL, P_FM3_LEVEL, P_FM2_LEVEL, P_FM3_SUS, P_FM3_ATK, P_FM3_DEC, P_FM3_REL};
#else
static const uint8_t XI[16] = {CZ_L2W, CZ_L2P, CZ_L2L, CZ_KFW, CZ_DA, CZ_DD, CZ_DS, CZ_DR,
                               CZ_DLINK, CZ_L1D, CZ_L1L, CZ_L2D, CZ_L2T, CZ_KFA, CZ_PT, CZ_PA};
#endif
static const uint8_t XM[16] = {8, 48, 127, 9, 127, 127, 127, 127, 127, 127, 127, 127, 127, 9, 127, 127},
                     XD[16] = {0, 0, 127, 0, 0, 0, 127, 0, 127, 127, 127, 127, 127, 0, 0, 0},
                     EM[8] = {7, 8, 127, 127, 127, 2, 127, 127};
#define NC 80u
#define NB 1700u
static track_t *const T = &trk[0];
static int32_t y[NB * CTL];
static uint32_t at, seed;
static uint32_t rnd(uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 12) % n; }
static void plain(void)                                 /* the engine's defaults, no effects */
{
    uint32_t i;
    memset(trk[0].v, 0, sizeof trk[0].v);
    host_tracks_init();
    host_preset(T, ENGI_PHASE, 0);
    for (i = 0; i < P_E0; i++)
        T->p[i] = TP[i].def;
    T->p[P_DLY] = T->p[P_REV] = T->p[P_CHOR] = T->p[P_DIST] = T->p[P_AMODE] = 0;
    T->p[P_VOICE] = V_POLY, T->p[P_ATK] = 0, T->p[P_DEC] = 64, T->p[P_SUS] = 127, T->p[P_REL] = 40;
    for (i = 0; i < 8u; i++)
        T->p[P_E0 + i] = i == 2u ? 60 : i == 3u ? 64 : 0;
    for (i = 0; i < 16u; i++)
        T->p[XI[i]] = XD[i];
#ifdef YEI_SIDE
    T->p[P_FM4_DEC] = 1;
    memset(CZ_MEM(T), 0, sizeof(cz_part_t));
#else
    memset(eng_arena_of(T, ENGI_PHASE), 0, sizeof(cz_part_t));
#endif
    at = 0;
}
static void draw(void)                                  /* a sound at random */
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        T->p[P_E0 + i] = (int16_t)(i > 3u && rnd(3) ? 0 : rnd(EM[i] + 1u));
    for (i = 0; i < 16u; i++)
        if (!rnd(2))
            T->p[XI[i]] = (int16_t)rnd(XM[i] + 1u);
    T->p[P_ATK] = (int16_t)(rnd(2) ? 0 : rnd(90)), T->p[P_DEC] = (int16_t)rnd(128), T->p[P_SUS] = (int16_t)rnd(128);
    T->p[P_REL] = (int16_t)((T->p[XI[13]] ? 95 : 40) + rnd(32));   /* (its host holds a release under ~2 ms back after the
                                                         * velocity, ours in the engine: not to the last bit) */
}
static void run(uint32_t n)
{
    while (n-- && at < NB) {
        memset(y + CTL * at, 0, CTL * sizeof y[0]);
        engine_block(T);
        track_render(T, y + CTL * at++, CTL);
    }
}
static uint32_t one(uint32_t c)
{
    uint32_t h = 2166136261u, j, note;
    seed = 7u + c * 7919u;
    plain(), draw();
    note = 28u + rnd(70);
    trk_note_on(T, note, 127), run(300), trk_note_off(T, note), run(200);
    for (j = 0; j < at * CTL; j++)
        h = (h ^ (uint32_t)y[j]) * 16777619u;
    if (getenv("DUMP") && (uint32_t)atoi(getenv("DUMP")) == c)   /* (both sides: where they part) */
        fwrite(y, 4, at * CTL, stderr);
    return h;
}
/* (2.7) the complete instrument: its forty tones (c 0 .. 39), then forty at random (every envelope, wave, line, DETUNE, key
 * follow, vibrato), a note held and let go, a second one over its tail */
#define NF 80u
static uint32_t onef(uint32_t c)
{
    uint32_t h = 2166136261u, j, k, i, note;
    cz_tone_t *q;
    seed = 11u + c * 6007u;
    plain();
#ifdef YEI_SIDE
    q = &cz_tone[0];
#else
    q = &cz_tb[0][2];
#endif
    cz_book_load(T->p, q, c % 40u);
    if (c >= 40u) {
        T->p[CF_W1A] = (int16_t)rnd(8), T->p[CF_W1B] = (int16_t)rnd(9), T->p[CF_W2A] = (int16_t)(1u + rnd(8)), T->p[CF_W2B] = (int16_t)rnd(9);
        T->p[CF_SEL] = (int16_t)rnd(4), T->p[CZ_LINE] = (int16_t)rnd(3), T->p[CF_NEG] = (int16_t)rnd(2), T->p[CF_OCT] = (int16_t)rnd(4);
        T->p[CF_NOTE] = (int16_t)rnd(12), T->p[CF_FINE] = (int16_t)rnd(61);
        for (k = 0; k < 2u; k++)
            T->p[CF_KFW(k)] = (int16_t)rnd(10), T->p[CF_KFA(k)] = (int16_t)rnd(10);
        T->p[P_LWAVE] = (int16_t)(1u + rnd(3)), T->p[P_LRATE] = (int16_t)rnd(128), T->p[P_LFADE] = (int16_t)rnd(100);
        cz_vdepth_set(T->p, (int32_t)rnd(100), (int)rnd(2));
        for (k = 0; k < CZ_NENV; k++) {
            q->end[k] = (uint8_t)(1u + rnd(8)), q->sus[k] = (uint8_t)rnd(q->end[k]);
            for (i = 0; i < 8u; i++)
                q->rate[k][i] = (uint8_t)rnd(100), q->level[k][i] = (uint8_t)rnd(100);
        }
    }
#ifdef YEI_SIDE
    T->p[P_LEVEL] = TP[P_LEVEL].def;
#else
    T->p[CZ_TREF] = CZ_T_LIVE;
#endif
    note = 28u + rnd(70);
    trk_note_on(T, note, 127), run(300), trk_note_off(T, note), run(100);
    trk_note_on(T, note + 3u, 127), run(100), trk_note_off(T, note + 3u), run(200);
    for (j = 0; j < at * CTL; j++)
        h = (h ^ (uint32_t)y[j]) * 16777619u;
    if (getenv("DUMPF") && (uint32_t)atoi(getenv("DUMPF")) == c)
        fwrite(y, 4, at * CTL, stderr);
    return h;
}
#ifdef YEI_SIDE
int main(void)
{
    uint32_t c;
    for (c = 0; c < NC; c++)
        printf("0x%08Xu,%s", one(c), c % 8u == 7u ? "\n" : " ");
    printf("\n");
    for (c = 0; c < NF; c++)
        printf("0x%08Xu,%s", onef(c), c % 8u == 7u ? "\n" : " ");
    return 0;
}
#else
static const uint32_t HASHF[NF] = {                      /* (by the J Edition's a56674de; E.ORGAN 1, the eighth:
                                                          * its own, 11 samples of the mix's tail after it are 1 to 4 apart) */
    0xE65A538Au, 0x6C012285u, 0xAD0334BEu, 0x5857DE61u, 0xEBC819B5u, 0x54A7F178u, 0xE076752Cu, 0x1883BE26u,
    0x9642F720u, 0xE77C98EDu, 0x5D065E6Cu, 0xFF1DAD2Eu, 0x5E5A9071u, 0xDDA114BAu, 0x8620BD7Cu, 0x36606120u,
    0x39EDFCECu, 0x1152F9ECu, 0x4C18C802u, 0x0B829B1Au, 0x6A6FAFB7u, 0xEF504B44u, 0x3DFA57C0u, 0xB31E525Bu,
    0xC594F455u, 0x23535082u, 0x428DA5C3u, 0x6BC757F0u, 0xEDF1DFD5u, 0x3408B3BAu, 0x585E92D8u, 0x2F7090BFu,
    0xB84E903Eu, 0xF8545AEFu, 0x1BE4C372u, 0xE863462Du, 0x6F3E47E0u, 0x1FCD2EE5u, 0x293EB800u, 0xCA65F753u,
    0x9721E3C5u, 0xA5E741A6u, 0xC3AB6B3Eu, 0x9721E3C5u, 0x7ED92B83u, 0x04F73784u, 0xE7E97144u, 0x15DFF535u,
    0xC879B22Fu, 0xD9EB8A71u, 0x51E4B2BFu, 0xC3237B34u, 0x509F3F24u, 0x2BCAB3A4u, 0xB29FA1A8u, 0x9721E3C5u,
    0x5F2B35BEu, 0x9721E3C5u, 0x439B14CAu, 0x3A3FE05Bu, 0x2402A76Fu, 0xDF9CA822u, 0x7B1805A1u, 0x4B5776E8u,
    0x39B8100Au, 0xD3BDE60Bu, 0x9721E3C5u, 0x84C37959u, 0xD2DAFACCu, 0x9721E3C5u, 0xF5DC67CBu, 0xDB7883C2u,
    0xF37ECAB0u, 0x7ECAE5D8u, 0x1DB1BB95u, 0x9721E3C5u, 0x05673D2Fu, 0x902A3EB7u, 0x9721E3C5u, 0x8B877E64u,
};
static const uint32_t HASH[NC] = {
    0x04ED1EC7u, 0x01DB5F53u, 0x288CDF19u, 0x4544F879u, 0xA8113527u, 0x2591C08Du, 0x2905AA29u, 0x40C09D0Eu,
    0x35C82BD1u, 0xF126CD15u, 0x17DD482Du, 0xA1F49848u, 0xF9AFE8C1u, 0xE9276C8Eu, 0xB05FB2ACu, 0x465C4985u,
    0x423921DFu, 0xB8D817FFu, 0xB55CE76Cu, 0xEC04849Du, 0xECECD9A3u, 0x3F2F7DB9u, 0xAB60BF01u, 0x93F198FFu,
    0x2A66C62Bu, 0x7948845Du, 0xE1B926A3u, 0x81D09B55u, 0xEEAED4AAu, 0x4F5FC10Bu, 0x8E76A759u, 0xD35AB295u,
    0x5D2C80FEu, 0x1A428DB3u, 0xAD037693u, 0xDC68A351u, 0x1DB0F0CBu, 0x4FC25F2Fu, 0xC3DD2B89u, 0xBC797BB6u,
    0xF659B51Bu, 0x0FA98211u, 0xA6DC535Fu, 0xB4459D27u, 0x4883929Fu, 0xC3775AF9u, 0xF5D400B3u, 0x5DB5D09Bu,
    0xB5EA385Du, 0xB5509339u, 0xCEFD3587u, 0xF8CC88FCu, 0x1283E57Fu, 0x8004FF67u, 0xE1146BCAu, 0xA231F739u,
    0x89A3E131u, 0x16CB59FDu, 0x0FABBB5Cu, 0xBE89E22Fu, 0x9F0495DFu, 0x4C41926Du, 0xDC0E5171u, 0x0A71FB8Au,
    0x43FC0132u, 0xA29AF2B5u, 0x9FBE46DBu, 0xD9CE92CDu, 0xF1EFCCC3u, 0x3BB7B52Bu, 0xCB9B3699u, 0x8F313BE5u,
    0xC29A4FD1u, 0x8539B80Bu, 0x780EF334u, 0x68DE1F85u, 0x051D2DB7u, 0x408880AFu, 0x551CDEF1u, 0xA7EF6F4Fu,
};
#ifndef BOARD_SMK37
#define BOARD_SMK37 0
#endif
static int fails;
static void check(int ok, const char *m) { printf("cz1: %-112s %s\n", m, ok ? "ok" : "FAIL"); fails += !ok; }
static int32_t peak(uint32_t a, uint32_t b)
{
    int32_t m = 0;
    uint32_t j;
    for (j = a * CTL; j < b * CTL; j++)
        m = abs(y[j]) > m ? abs(y[j]) : m;
    return m;
}
static double step(uint32_t a, uint32_t b)              /* the largest step between two samples */
{
    double m = 0;
    uint32_t j;
    for (j = a * CTL + !a; j < b * CTL; j++)
        m = fmax(m, fabs((double)y[j] - y[j - 1u]));
    return m;
}
static double rms(uint32_t a, uint32_t b, double *dc)
{
    double q = 0, d = 0;
    uint32_t j;
    for (j = a * CTL; j < b * CTL; j++)
        q += (double)y[j] * y[j], d += y[j];
    d /= (b - a) * CTL;
    if (dc)
        *dc = d;
    return sqrt(q / ((b - a) * CTL));
}
/* the factory sounds of the engine before (2.5.1): the EDIT values, A D S R, the level trim, and as they sounded: the
 * RMS (dB, the trim in) of C3 C4 G4 at velocity 100 from 45 to 250 ms, and the second after */
static const struct { int8_t e[8]; uint8_t v[4]; int8_t tr; float body, sus; } OLD[] = {
    {{5, 0, 36, 70, 0, 0, 72, 0}, {0, 64, 64, 22}, 15, 85.3, 85.1}, {{3, 0, 40, 70, 0, 0, 0, 0}, {0, 80, 20, 50}, -11, 73.6, 67.1},
    {{0, 4, 50, 40, 12, 0, 0, 0}, {50, 90, 105, 75}, -21, 74.3, 73.1}, {{5, 0, 60, 60, 0, 0, 0, 0}, {0, 70, 30, 60}, 14, 75.6, 74.1},
    {{0, 0, 30, 90, 0, 0, 0, 0}, {8, 70, 90, 40}, -18, 76.7, 76.5}, {{0, 0, 70, 60, 6, 0, 0, 0}, {2, 70, 110, 30}, -9, 81.5, 78.9},
    {{1, 4, 45, 30, 14, 0, 0, 0}, {70, 90, 115, 85}, -24, 71.9, 73.5}, {{6, 0, 80, 90, 0, 0, 0, 0}, {0, 70, 60, 40}, 6, 76.6, 76.1},
    {{3, 0, 30, 40, 0, 0, 40, 50}, {0, 70, 80, 46}, -9, 81.1, 80.8}, {{0, 0, 50, 60, 6, 0, 0, 80}, {2, 70, 110, 46}, -18, 78.5, 78.0},
    {{0, 0, 60, 64, 0, 0, 0, 0}, {0, 64, 127, 16}, -29, 74.0, 74.0}};
static uint32_t inside(const int16_t *v)                /* values out of the engine's ranges */
{
    uint32_t i, n = 0;
    for (i = 0; i < P_NALL; i++)
        n += v[i] < up_desc(ENGI_PHASE, i)->min || v[i] > up_desc(ENGI_PHASE, i)->max;
    return n;
}

int main(void)
{
    char m[200];
    static int16_t m2[P_NALL];
    uint32_t c, i, k, bad = 0;
    harness_init();
    for (c = 0; c < NC; c++)
        bad += one(c) != HASH[c];
    snprintf(m, sizeof m, "a: %u sounds as the J Edition's, sample for sample (%u differ)", NC, bad);
    if (!BOARD_SMK37)                                   /* (the SMK's velocity curve is another: LNP_VEL_SMK) */
        check(!bad, m);
    for (bad = c = 0; c < NF; c++)
        bad += onef(c) != HASHF[c];
    snprintf(m, sizeof m, "a: %u complete tones (the book's 40, 40 random) as the J Edition's (%u differ)", NF, bad);
    if (!BOARD_SMK37)
        check(!bad, m);
    {   /* b */
        int32_t pk = 0, q;
        double dc, d = 0;
        for (k = 0; k < 24u; k++)
            for (c = 0; c < 6u; c++) {
                static const uint8_t F[6] = {0, 1, 32, 64, 96, 127}, N[3] = {24, 57, 108};
                uint32_t id = k < 8u ? P_E0 + k : XI[k - 8u], mx = k < 8u ? EM[k] : XM[k - 8u];
                plain();
                T->p[P_E4] = 7, T->p[P_E0] = (int16_t)(c * 7u / 5u);
                T->p[id] = (int16_t)(F[c] * mx / 127u);
                trk_note_on(T, N[c % 3u], 127), run(300);
                q = peak(0, at), pk = q > pk ? q : pk;
            }
        for (c = 0; c < 200u; c++) {
            seed = 99u + c * 7919u;
            plain(), draw();
            T->p[P_DEC] = 0, T->p[P_REL] = 0, T->p[P_SUS] = 127, T->p[CZ_FOLD] = T->p[CZ_SUB] = 0, T->p[CZ_LINE] &= 1;
            trk_note_on(T, 40u + rnd(40), 127), run(1500);
            q = peak(0, at), pk = q > pk ? q : pk;
            rms(700, 1500, &dc), d = fmax(d, fabs(dc));
        }
        snprintf(m, sizeof m, "b: each value over its range, 200 at random: the peak %d (one voice, of 131071), DC %.0f at most", pk, d);
        check(pk > 20000 && pk < 131072 && d < 600, m);     /* (part of a cycle is left in the window) */
    }
    {   /* c: against the sound's own steps, before and after */
        double w = 0, own, x;
        uint32_t wk = 0;
        for (k = 0; k < 28u; k++)
            for (c = 0; c < 2u; c++) {
                uint32_t id = k < 8u ? P_E0 + k : k < 24u ? XI[k - 8u] : k == 24u ? P_ED_FLT : k == 25u ? P_LD_FLT : k == 26u ? P_ATK : P_SUS;
                int32_t lo = k < 24u ? 0 : up_desc(ENGI_PHASE, id)->min, hi = k < 8u ? EM[k] : k < 24u ? XM[k - 8u] : up_desc(ENGI_PHASE, id)->max;
                plain();
                T->p[P_E4] = 7;
                T->p[id] = (int16_t)(c ? hi : lo);
                trk_note_on(T, 45, 100), run(400);
                T->p[id] = (int16_t)(c ? lo : hi);
                run(500);
                own = fmax(step(200, 400), step(700, 900)), x = step(400, 480) / (own + 200);
                if (id == CZ_L2P || id == P_E7 || id == P_LD_FLT)          /* (their way there has steps of its own) */
                    own = fmax(own, step(440, 700)), x = step(400, 404) / (own + 200);
                if (getenv("V"))
                    printf("%s %d: %.2f\n", up_desc(ENGI_PHASE, id)->label, (int)c, x);
                if (x > w)
                    w = x, wk = id;
            }
        snprintf(m, sizeof m, "c: each value turned from end to end under a note: %.2f x the sound's own steps at most (%s)", w,
                 up_desc(ENGI_PHASE, wk)->label);
        check(w < 1.35, m);
        for (w = 0, i = 0; i < ENG_PHASE.npresets; i++)  /* let go (REL 0), struck again in the fade of a voice given up, the sound */
            for (k = 0; k < 4u; k++) {                   /* changed */
                plain();
                host_preset(T, ENGI_PHASE, i);
                T->p[P_VOICE] = V_POLY, T->p[P_GLIDE] = 0, T->p[P_SUS] = 127, T->p[P_LD_PIT] = 0, T->p[CZ_DS] = 60, T->p[P_TRANS] = 0;
                if (k == 0u)
                    T->p[P_REL] = 0;
                trk_note_on(T, 45, 100), run(500);
                if (k == 0u)
                    trk_note_off(T, 45);
                else if (k == 3u)
                    sound_change(T), T->p[P_E2] = 0;
                else
                    voice_kill(&T->v[T->v[0].active ? 0 : 1]);
                if (k == 2u)
                    run(1), trk_note_on(T, 45, 100);
                run(40);
                own = fmax(step(300, 500), k == 2u ? step(0, 300) : 0), x = step(500, 540) / (own + 200);   /* (2: its strike) */
                if (getenv("V"))
                    printf("%s %u: %.2f\n", ENG_PHASE.presets[i].name, k, x);
                if (k == 2u && CZ_ISFULL(T->p))          /* (a complete tone's RATE 99 on a wave under way: its own edge, as */
                    continue;                            /* the J Edition's: SYN ORGAN 15866 there 16626) */
                w = fmax(w, x);
            }
        snprintf(m, sizeof m, "c: let go at REL 0, given up, taken back, another sound: %.2f x the sound's own steps at most", w);
        check(w < 1.35, m);
    }
    {   /* d */
        double w = 0;
        for (bad = 0, i = 0; i < NELEM(OLD); i++) {
            double b = 0, s = 0;
            for (k = 0; k < 3u; k++) {
                static const uint8_t N[3] = {48, 60, 67};
                int16_t v[P_NALL];
                up_crec_t cr;
                plain();
                for (c = 0; c < 8u; c++)
                    T->p[P_E0 + c] = OLD[i].e[c];
                for (c = 0; c < 4u; c++)
                    T->p[P_ATK + c] = OLD[i].v[c];
                T->p[P_ED_FX] = OLD[i].tr;
                up_pack(&cr, ENGI_PHASE, "OLD", T->p, 0), cr.kind &= (uint8_t)~UP_KIND_X;   /* a record of 2.5.1 */
                for (c = 0; c < 12u; c++)
                    cr.p[UP_XAT[c]] = (int8_t)TP[UP_XAT[c]].def;
                cr.p[P_LEVEL] = 104, cr.p[P_PAN] = cr.p[P_FTYPE] = cr.p[P_LD_SHP] = cr.p[P_ED_SHP] = 0;
                up_cvalues(&cr, v);
                bad += inside(v);
                memcpy(T->p, v, sizeof v);
                trk_note_on(T, N[k], 100), run(1340), trk_note_off(T, N[k]);
                b += pow(rms(60, 340, 0), 2) / 3, s += pow(rms(340, 1340, 0), 2) / 3;
            }
            b = 10 * log10(b + 1) + T->p[P_ED_FX] / 2.0 - OLD[i].body, s = 10 * log10(s + 1) + T->p[P_ED_FX] / 2.0 - OLD[i].sus;
            bad += T->p[CZ_DLINK] != 127 || T->p[CZ_L2L] != 127;
            w = fmax(w, fmax(fabs(b), fabs(s)));
            if (getenv("V"))
                printf("%u: %.1f %.1f\n", i, b, s);
        }
        snprintf(m, sizeof m, "d: the eleven sounds of the engine before: in range (%u out), within %.1f dB of what they were", bad, w);
        check(!bad && w < (BOARD_SMK37 ? 4.5 : 2.5), m);    /* (the SMK's curve: 2 dB less at velocity 100) */
        for (bad = 0, c = 0; c < 500u; c++) {            /* and any other */
            int16_t v[P_NALL];
            seed = c * 77u + 5u;
            plain();
            memcpy(v, T->p, sizeof v);
            for (i = 0; i < 8u; i++)
                v[P_E0 + i] = (int16_t)rnd(i == 5u ? 2u : EM[i] + 1u);
            for (i = P_ATK; i <= P_LD_AMP; i++)
                v[i] = (int16_t)(TP[i].min + (int32_t)rnd((uint32_t)(TP[i].max - TP[i].min + 1)));
            phase_from25(v);
            bad += inside(v);
        }
        snprintf(m, sizeof m, "d: 500 sounds of it at random: every value in range (%u out)", bad);
        check(!bad, m);
    }
    {   /* e */
        for (bad = 0, c = 0; c < 300u; c++) {
            up_crec_t cr;
            int16_t v[P_NALL];
            seed = c * 131u + 3u;
            plain(), draw();
            up_pack(&cr, ENGI_PHASE, "NEW", T->p, 1), up_cvalues(&cr, v);
            for (i = P_E0; i < P_NALL; i++)
                bad += v[i] != T->p[i] && (i < P_X4 || i > P_X7) && i < P_X20;
            for (i = 0; i < P_E0; i++)
                bad += v[i] != T->p[i] && i != P_LEVEL;
        }
        for (i = 0; i < ENG_PHASE.npresets; i++) {
            host_preset(T, ENGI_PHASE, i);
            bad += inside(T->p);
        }
        snprintf(m, sizeof m, "e: a USER sound stored and loaded: the same values; the factory's all in range (%u wrong)", bad);
        check(!bad, m);
    }
    {   /* i (2.7) the envelopes edited, kept with a USER sound: the store in the last bank's places */
        cz_tone_t q, r;
        uint32_t n;
        int rc = 0;
        up_hi = 1;                                       /* (the banks past 1.4's: no songs there) */
        cz_store = czt_get;
        for (bad = c = 0; c < 200u; c++) {               /* what goes in comes out */
            up_crec_t e;
            seed = 5u + c;
            cz_tone_init(&q);
            for (k = 0; k < CZ_NENV; k++) {
                q.end[k] = (uint8_t)(1u + rnd(8)), q.sus[k] = (uint8_t)rnd(q.end[k]);
                for (i = 0; i < 8u; i++)
                    q.rate[k][i] = i < q.end[k] ? (uint8_t)rnd(100) : 0, q.level[k][i] = i + 1u < q.end[k] ? (uint8_t)rnd(100) : 0;
            }
            czt_pack(&e, &q);
            for (i = 0; i < 108u; i++) {
                uint32_t e6 = i < 96u ? i >> 4 : (i - 96u) % 6u, j = i & 15u;
                bad += czt_val((uint8_t *)&e + 1, i, -1) != (i >= 102u ? q.end[e6] - 1u : i >= 96u ? q.sus[e6] : j < 8u ? q.rate[e6][j] : q.level[e6][j - 8u]);
            }
        }
        check(!bad, "i: a tone's envelopes in 90 bytes and back: 200 at random");
        for (bad = c = 0; c < UP_PER_BANK; c++) {        /* 42 sounds edited, stored, each with its own */
            host_preset(T, ENGI_PHASE, NELEM(PHASE_X) + c % 40u), cz_poll();
            cz_own(T->p, 1)->rate[2][0] = (uint8_t)(c + 7u);
            rc |= up_store(c, "CZ T");
            bad += T->p[CZ_TREF] != (int16_t)(CZ_T_STORE + c) || cz_tone_of(T)->rate[2][0] != c + 7u;
        }
        check(!rc && !bad, "i: 42 sounds stored, the part plays on with its own");
        memset(cz_tr, 0, sizeof cz_tr);
        for (bad = c = 0; c < UP_PER_BANK; c++) {
            bad += up_load(c) || (cz_poll(), cz_tone_of(T)->rate[2][0] != c + 7u) || !CZ_ISFULL(T->p);
            cz_book_load(m2, &r, c % 40u);
            q = *cz_tone_of(T), q.rate[2][0] = r.rate[2][0];
            for (k = 0; k < CZ_NENV; k++)
                bad += q.end[k] != r.end[k] || q.sus[k] != r.sus[k] || memcmp(q.rate[k], r.rate[k], q.end[k]) || memcmp(q.level[k], r.level[k], q.end[k] - 1u);
        }
        check(!bad, "i: loaded: each its own envelopes");
        host_preset(T, ENGI_PHASE, NELEM(PHASE_X)), cz_poll(), cz_own(T->p, 1)->rate[2][0] = 99, cz_tb[0][2].level[1][0] = 3;
        cz_say = 0, rc = up_store(60, "ONE MORE");
        check(rc == 4 && cz_say && !up_used(60) && T->p[CZ_TREF] == CZ_T_LIVE, "i: a 43rd: said, nothing written, the edit still there");
        check(!strcmp(cz_say, "NO ROOM: 42 J-CZ1 ENVS"), "i: and why: the 42 taken");
        {   /* (QA V27-CZ1) a sound of a version before in one of the places: it takes it, and only the web app frees it */
            up_crec_t o = *up_crec(UP_SLOTS + 3u), s = *up_crec(0);
            s.engine = 0, s.kind = 0, up_putc(UP_SLOTS + 3u, &s);
            cz_say = 0, rc = up_store(60, "ONE MORE");
            check(rc == 4 && !up_used(60) && cz_say && !strcmp(cz_say, "NO ROOM: USE WEB EDITOR"), "i: old sounds there: said so");
            up_putc(UP_SLOTS + 3u, &o);
        }
        rc = up_store(9, "OVER");
        check(!rc && up_load(9) == 0 && (cz_poll(), cz_tone_of(T)->level[1][0] == 3) && up_load(8) == 0 && (cz_poll(), cz_tone_of(T)->rate[2][0] == 15),
              "i: over one of them: its place taken, the others as they were");
        up_put(20, 0, 0);
        host_preset(T, ENGI_PHASE, NELEM(PHASE_X) + 5u), cz_poll(), cz_own(T->p, 1)->rate[2][0] = 55;
        check(!up_store(60, "FREED") && T->p[CZ_TREF] == (int16_t)(CZ_T_STORE + 20u), "i: one erased: its place free");
        host_preset(T, ENGI_PHASE, NELEM(PHASE_X) + 5u), cz_poll(), cz_own(T->p, 1)->rate[2][0] = 55;
        check(!up_store(61, "TWIN") && T->p[CZ_TREF] == (int16_t)(CZ_T_STORE + 20u), "i: the same envelopes: one place");
        host_preset(T, ENGI_PHASE, NELEM(PHASE_X) + 5u), cz_poll(), T->p[CF_FINE] = 9;
        check(!up_store(62, "BOOK") && T->p[CZ_TREF] == 6 && !up_load(62) && T->p[CZ_TREF] == 6 && T->p[CF_FINE] == 9, "i: a book tone's envelopes: named, no place taken");
        for (n = 0, i = 0; i < UP_SLOTS; i++)
            n += up_used(i);
        check(n == 41u + 3u, "i: no place of the store's is a USER sound");
        for (i = 0; i < UP_SLOTS; i++)
            if (up_used(i))
                up_put(i, 0, 0);
    }
    {   /* f: the page, through the knob */
        int16_t *vp;
        song.sel = 0;
        host_preset(T, ENGI_PHASE, 10);                  /* INIT: DCW follows the volume */
        T->p[P_ATK] = 11, T->p[P_DEC] = 52, T->p[P_SUS] = 93, T->p[P_REL] = 34;
        lnp_stage = 0, ui.home = 0, ui.menu = 0;
        for (i = 0; i < NPAGES && !(PAGES[i].id[0] == P_X8); i++)
            ;
        page_desc(&PAGES[i], 1, &vp);
        bad = page_shown(&PAGES[i]) == 0 || vp != &T->p[P_DEC];
        k = param_touch(T, P_X9) != 0;
        bad += !k || T->p[CZ_DA] != 11 || T->p[CZ_DD] != 52 || T->p[CZ_DS] != 93 || T->p[CZ_DR] != 34 || T->p[CZ_DLINK];
        page_desc(&PAGES[i], 1, &vp);
        bad += vp != &T->p[CZ_DD] || param_touch(T, P_X9) != 0;
        snprintf(m, sizeof m, "f: ENV DCW shows the volume's, a turn makes it its own from there, once");
        check(!bad, m);
    }
    {   /* g */
        double f = 0;
        plain();
        T->p[P_VOICE] = V_MONO, T->p[P_GLIDE] = 60, T->p[P_E2] = T->p[P_E3] = 0;
        trk_note_on(T, 45, 100), run(200), trk_note_on(T, 57, 100), run(900);
        for (k = 0, i = (at - 689u) * CTL; i < at * CTL; i++)
            k += y[i - 1u] < 0 && y[i] >= 0;             /* A3 for half a second */
        f = k * 2.0;
        T->p[P_VOICE] = V_UNISON, T->p[P_DETUNE] = 40, T->p[CZ_L2P] = 7;
        trk_all_off(T), run(100), trk_note_on(T, 50, 127), run(400);
        snprintf(m, sizeof m, "g: a glide to A3 gets there (%.0f Hz); UNISON, line 2 a fifth up: the peak %d of 8 voices", f, peak(at - 400u, at));
        check(fabs(f - 220) <= 2 && peak(at - 400u, at) < 8 * 65536, m);
    }
    printf("cz1: %d failed\n", fails);
    return fails;
}
#endif
