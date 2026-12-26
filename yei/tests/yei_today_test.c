/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition (0.9.4): a J-B3, J-MINI or J-OBX sound saved by a version that had the engines of before (TONE_LAW 0 1,
 * MINI_LAW 0 1 2, OBX_HW 0 1 2) comes in whole: it loads with no error, on today's engine, every control inside its range and where it
 * was, about as loud, and is kept as it then is.
 *   A  a preset's user version (yei_store.c), as the editor writes it (YEI_PUT)      B  a U slot (upreset.c)
 *   C  a project                                       D  an editor's values one by one, the mark before the rest
 *   E  saved again and loaded: the same; every factory sound on today's engine
 *   cc -O1 -w -pthread -DFELUCCA_JUNO=1 -DFELUCCA_CPU2=1 -Ibuild/gen -Ifirmware/src -Itests -o X tests/yei_today_test.c -lm */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
#include <math.h>
static int cfails;
#define CK(c, ...) do { int ok_ = !!(c); printf("yei today: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); cfails += !ok_; } while (0)
static int32_t ob[2 * CTL];
static double loud(void)                                /* a chord of the sound in TSEL, dB */
{
    static const uint8_t N[3] = {48, 55, 64};
    track_t *t = TSEL;
    double e = 0;
    uint32_t i, b, n = t->p[P_VOICE] == V_POLY ? 3u : 1u;
    int16_t s[4] = {t->p[P_REV], t->p[P_DLY], t->p[P_CHOR], t->p[P_DIST]};
    t->p[P_REV] = t->p[P_DLY] = t->p[P_CHOR] = t->p[P_DIST] = 0;
    for (b = 0; b < 600u; b++)
        mix_block(ob, CTL);
    for (i = 0; i < n; i++)
        trk_note_on(t, N[i], 100);
    for (b = 0; b < (t->engine == ENGI_TONE ? 4990u : 700u); b++) {   /* (J-B3: three turns of its cabinet) */
        mix_block(ob, CTL);
        for (i = 0; i < 2u * CTL; i++)
            e += (double)ob[i] * ob[i];
    }
    for (i = 0; i < n; i++)
        trk_note_off(t, N[i]);
    t->p[P_REV] = s[0], t->p[P_DLY] = s[1], t->p[P_CHOR] = s[2], t->p[P_DIST] = s[3];
    return 10 * log10(e / (700 * 2 * CTL) + 1e-9);
}
/* sound pi of engine e as a version before saved it: its values, its LEVEL and its mark */
static void before(int16_t *p, uint32_t e, uint32_t pi, int32_t law)
{
    static const uint8_t LV[24] = {76, 76, 72, 81, 74, 71, 72, 87, 72, 72, 74, 76, 76, 75, 74, 80, 70, 74, 73, 72, 75, 73, 76, 72};
    track_t *t = TSEL;
    const preset_t *f = &ENGINES[e]->presets[pi];
    uint32_t i;
    yload((e == ENGI_TONE ? YEI_GH : e == ENGI_OBX ? YEI_GX : YEI_GM) * YEI_GSIZE + pi);
    for (i = 0; i < P_COUNT; i++)
        p[i] = t->p[i];
    if (e == ENGI_OBX) {
        for (i = 0; i < 8u; i++)
            p[P_E0 + i] = f->e[i];
        for (i = P_FM1_ATK; i <= P_FM4_LEVEL; i++)
            p[i] = TP[i].def;
        obx_preset_was(p, pi);
        p[OBX_HW] = (int16_t)law;
        if (pi % 3u == 1u)
            p[P_TRANS] = -7, p[P_LD_PIT] = 12, p[P_LD_FLT] = 25, p[OBX_LDST] = pi % 2u + 1u;
        return;
    }
    for (i = P_FM1_ATK; i <= P_FM4_LEVEL; i++)
        if (e == ENGI_TONE || i >= P_FM2_SUS || i == P_FM1_REL)
            p[i] = TP[i].def;                           /* (what today's panel keeps there) */
    if (e == ENGI_TONE) {
        p[P_LEVEL] = LV[pi], p[TONE_LAW] = (int16_t)law;
        p[P_LD_PIT] = pi % 4u;                          /* (its pad VIB ON) */
        for (i = 0; i < 8u; i++)
            p[P_E0 + i] = f->e[i];
    } else {
        p[MINI_LAW] = (int16_t)law;
        if (!law) {
            p[MINI_TRK] = p[MINI_O3] = p[MINI_FATK] = p[MINI_FDEC] = 0, p[MINI_FSUS] = 127;
        } else if (law == 2) {
            mini_up((p[MINI_LAW] = 1, p));
            p[MINI_LAW] = 2;
        }
    }
}
static uint32_t whole(const track_t *t, uint32_t e, const int16_t *was)   /* what is not as it should be */
{
    static const uint8_t KEEP[] = {P_ATK, P_DEC, P_SUS, P_REL, P_REV, P_DLY, P_CHOR, P_DIST, P_GLIDE, P_VINT, P_VOICE, P_TRANS};
    uint32_t i, bad = 0;
    bad += eng_idx(t->eng_req) != e;
    for (i = 0; i < P_COUNT; i++)
        bad += t->p[i] < param_desc_of(e, i)->min || t->p[i] > param_desc_of(e, i)->max;
    for (i = 0; i < sizeof KEEP; i++)
        bad += t->p[KEEP[i]] != was[KEEP[i]] && !(e == ENGI_OBX && KEEP[i] == P_TRANS);
    if (e == ENGI_OBX) {
        static const uint8_t K[] = {OBX_WAV1, OBX_WAV2, OBX_DET, OBX_CUT, OBX_RES, OBX_FENV, OBX_PW, OBX_FATK, OBX_FDEC, OBX_FSUS, OBX_FREL,
                                    OBX_SYNC, OBX_NOISE, OBX_POLE, OBX_DRIFT, P_LRATE, P_LWAVE, P_LFADE, P_LD_SHP, P_SPRD};
        for (i = 0; i < sizeof K; i++)
            bad += t->p[K[i]] != was[K[i]];
        bad += t->p[OBX_HW] != 4 || t->p[OBX_MRATE] != 42 || t->p[OBX_MSW] != OBX_MSW_DEF || t->p[P_TRANS] || t->p[OBX_FRQ1] - 60 != was[P_TRANS] ||
               t->p[OBX_FRQ2] != was[P_TRANS] + was[OBX_FRQ2] || (t->p[OBX_TRK] != 0) != (was[OBX_TRK] != 0) ||
               (t->p[OBX_PENV] != 0) != (was[OBX_PENV] != 0) || !(t->p[OBX_SW] & 3) ||
               (t->p[P_LD_PIT] != 0) != (was[P_LD_PIT] || was[P_LD_FLT]) || t->p[OBX_LDST] >> 2 != (was[OBX_LDST] ? was[OBX_LDST] : 3);
        return bad;
    }
    if (e == ENGI_TONE) {
        bad += t->p[TONE_LAW] != 2 || t->p[P_E5] != was[P_E5] || t->p[P_E6] != was[P_E6] || t->p[P_E7] != was[P_E7];
        for (i = 0; i < 9u; i++)
            bad += t->p[B3_BAR(i)] != drw_level(was, i);
        bad += (t->p[B3_VON] != 0) != (was[P_LD_PIT] != 0) || (t->p[B3_PERC] & 1) != (was[P_E4] != 0);
    } else {
        bad += t->p[MINI_LAW] != 4 || t->p[P_E2] != was[P_E2] || t->p[P_E3] != was[P_E3] || t->p[P_E4] != was[P_E4] ||
               t->p[P_E5] != was[P_E5] || t->p[P_E6] != was[P_E6] || t->p[P_E7] != was[P_E7];
        for (i = 0; i < 2u; i++)                        /* (1 and 2: their wave and octave on the knobs) */
            bad += (uint32_t)(t->p[i ? MINI_S2 : MINI_S1] % 7) != (uint32_t)"\2\0\3\6"[was[i ? P_E1 : P_E0] & 3];
    }
    return bad;
}
static void rec_of(up_rec_t *r, const int16_t *p, uint32_t e)
{
    uint32_t i;
    memcpy(TSEL->p, p, sizeof TSEL->p);                 /* (yei_store_save's record, its values then the old ones) */
    memset(r, 0, sizeof *r);
    r->used = UP_USED, r->ver = UP_VER, r->np = P_COUNT, r->engine = (uint8_t)e;
    memcpy(r->name, "Old one", 8);
    for (i = 0; i < P_COUNT; i++)
        up_set_value(r, i, p[i]);
}
int main(void)
{
    static const uint8_t E[3] = {ENGI_TONE, ENGI_LADDER, ENGI_OBX}, G[3] = {YEI_GH, YEI_GM, YEI_GX}, MK[3] = {TONE_LAW, MINI_LAW, OBX_HW},
        NOW[3] = {2, 4, 4};
    uint32_t k, pi, i, bad[5] = {0}, n = 0;
    int32_t law;
    double lo = 99, hi = -99;
    ysetup();
    smk_master = 1023, song.master_q12 = 1600;
    for (k = 0; k < 3u; k++)
        for (pi = 0; pi < (k == 2u ? 48u : 24u); pi++)
            for (law = 0; law < 3 - (int32_t)!k; law++) {
                static int16_t p[P_COUNT], q[P_COUNT];
                uint32_t id = G[k] * YEI_GSIZE + pi;
                up_rec_t r;
                double a, b;
                before(p, E[k], pi, law), n++;
                yload(id), a = loud();                  /* today's factory sound of the same name */
                rec_of(&r, p, E[k]);
                yload(G[(k + 1u) % 3u] * YEI_GSIZE);
                bad[0] += ys_put_rec(id, &r) != 0;
                yload(id), bad[0] += whole(TSEL, E[k], p), b = loud() - a;
                if (getenv("V"))
                    printf("%s %2u law %d: %+.1f dB (%.1f)\n", ENGINES[E[k]]->name, pi + 1u, (int)law, b, a);
                if (law)
                    lo = b < lo ? b : lo, hi = b > hi ? b : hi;
                memcpy(q, TSEL->p, sizeof q);           /* E */
                bad[4] += yei_store_save((uint16_t)id) != 0;
                yload(G[(k + 1u) % 3u] * YEI_GSIZE), yload(id);
                bad[4] += memcmp(q, TSEL->p, sizeof q) != 0;
                yei_store_reset((uint16_t)id);
                yload(id);
                memcpy(TSEL->p, p, sizeof p);           /* C: a project of before, by its own bytes */
                project_save(1);
                yload(G[(k + 1u) % 3u] * YEI_GSIZE);
                project_load(1), bad[2] += whole(TSEL, E[k], p);
                yload(id);                              /* D */
                TSEL->p[MK[k]] = (int16_t)law;
                for (i = 0; i < P_COUNT; i++) {
                    TSEL->p[i] = p[i];
                    fm1_ms += 3, jr_today();
                }
                fm1_ms += 100, jr_today(), bad[3] += TSEL->p[MK[k]] != law;
                fm1_ms += 300, jr_today(), bad[3] += whole(TSEL, E[k], p);
                yload(id);
                bad[4] += TSEL->p[MK[k]] != NOW[k];
            }
    CK(!bad[0], "A   %u sounds of before as a preset's user version: whole, on today's engine (%u bad)", n, bad[0]);
    CK(lo > -4 && hi < 4, "A   .. as loud as today's factory sound, within %.1f .. %+.1f dB (but those of before 0.6.4)", lo, hi);
    CK(!bad[2], "C   .. in a project (%u bad)", bad[2]);
    CK(!bad[3], "D   .. value by value, the mark first: brought over once they are all there (%u bad)", bad[3]);
    CK(!bad[4], "E   saved again and loaded: the same; the factory's on today's engine (%u bad)", bad[4]);
    printf(cfails ? "yei today: %d FAIL\n" : "yei today: all ok\n", cfails);
    return cfails != 0;
}
