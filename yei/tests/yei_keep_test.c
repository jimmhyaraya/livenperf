/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* what a user saved must not change its sound when an engine changes (Yei 0.6.4: the J-106 by the service manual).
 * The sounds of tests/yei_keep_data.h are 0.6.3's factory presets as a U slot kept them then (every parameter, f7fdfd77),
 * played here on the engine of now; the hash of every sample must be 0.6.3's.
 * J-PRO: its 24, and 22 of them with up to eleven knobs and pads moved (a user's edits) by 0.6.3's own build.
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_keep_test tests/yei_keep_test.c -lm
 * The table: on 0.6.3's own tree with -DKEEP_WRITE=0,9,18.. (preset numbers), its output > tests/yei_keep_data.h
 * The last 50 are 0.6.4's (102f79e4), written by its own tree: J-C80, J-OBX, J-B3, J-MINI, J-PRO, J-CZ1.
 * Then 0.6.5's (2ee93936's tree), J-8 with SYNC: its three presets, and five with a user's edits (waves, TUN2, MIX, XMOD, PW).
 * Its mark (eng_ju8.c J8_LAW): a factory preset has it, the U slots, the store and a project keep it and what has none.
 * (-DKEEP_REHASH there: the hashes of the sounds already in the table, a line each, after a change of play()) */
#define YEI_LEVEL_LIB 1
#include "yei_level_test.c"
typedef struct { uint16_t idx; uint32_t hash; int16_t p[P_COUNT]; } keep_t;
#ifndef KEEP_WRITE
static const keep_t K[] = {
#include "yei_keep_data.h"
};
#endif
/* preset idx loaded (its synth, and what is not a parameter), then the saved values p over it on a part at rest */
static void put(uint32_t idx, const int16_t *p)
{
    static track_t t0;
    int32_t o[2 * CTL];
    uint32_t j;
    uint8_t e, er;
    t0 = *TSEL;
    jr_load_q(idx, 1);
    for (j = 0; j < 60u; j++)
        blk1(o);
    e = TSEL->engine, er = TSEL->eng_req;
    *TSEL = t0;                                         /* (the free-running phases as at power-on) */
    TSEL->engine = e, TSEL->eng_req = er;
    memcpy(TSEL->p, p, sizeof TSEL->p);
    for (j = 0; j < NTRK; j++)
        memset(&juno_part[j].ch, 0, sizeof juno_part[j].ch);
    vage = 0;
    for (j = 0; j < NTRK; j++)                          /* (the other parts' LFOs draw from the same generator) */
        if (&trk[j] != TSEL)
            trk[j].p[P_LRATE] = trk[j].p[P_ED_FX] = 0, trk[j].lfo_ph = 0;
    rng_state = 0x1234567u;
    for (j = 0; j < 100u; j++)
        blk1(o);
}
static uint32_t play(void)
{
    static const uint8_t N[4] = {41, 60, 64, 72};
    uint32_t h = 2166136261u, b, i, k;
    int32_t o[2 * CTL];
    for (b = 0; b < 1400u; b++) {
        if (b == 0u || b == 1000u)
            for (k = 0; k < 4u; k++)
                midi_in_q[mi_w++ % MQ] = (b ? 0x8008u : 0x9009u) | (uint32_t)N[k] << 16 | 100u << 24;
        if (b == 500u)                                  /* (QA Y64-01: the MOD wheel, 90) */
            midi_in_q[mi_w++ % MQ] = 0xB00Bu | 1u << 16 | 90u << 24;
        blk1(o);
        for (i = 0; i < CTL; i++)
            h = (h ^ (uint32_t)(mix_l[i] + wet[i])) * 16777619u, h = (h ^ (uint32_t)(mix_r[i] + wet[i])) * 16777619u;
    }
    return h;
}
#ifdef KEEP_WRITE
static const uint16_t IDX[] = {KEEP_WRITE};
#define NK (sizeof IDX / sizeof *IDX)
#else
#define NK (sizeof K / sizeof *K)
#endif
/* in a child process (nothing carries over): the preset's own values (p 0), or the hash of p played */
static void child(uint32_t idx, const int16_t *p, int16_t *q, uint32_t *h)
{
    int fd[2];
    int32_t o[2 * CTL];
    uint32_t j;
    (void)!pipe(fd);
    fflush(stdout);
    if (!fork()) {
        if (p) {
            put(idx, p);
            *h = play();
            (void)!write(fd[1], h, sizeof *h);
        } else {
            jr_load_q(idx, 1);
            for (j = 0; j < 60u; j++)
                blk1(o);
            (void)!write(fd[1], TSEL->p, sizeof TSEL->p);
        }
        _exit(0);
    }
    close(fd[1]);
    (void)!read(fd[0], p ? (void *)h : (void *)q, p ? sizeof *h : sizeof TSEL->p);
    close(fd[0]);
    wait(0);
}
#ifndef KEEP_WRITE
/* J-8's mark (eng_ju8.c J8_LAW), 2 in every sound that has played: a factory preset has it, a sound saved before gets it with
 * its values brought to today's ranges (ju8_up) at its first block; once, and kept through a U slot, the store of the user's
 * versions, a project and the switch of synth */
static uint32_t mark_check(void)
{
    static const uint32_t P = 872u;                     /* J-8's Sync Lead */
    static int16_t old[P_COUNT];
    int fails = 0;
    uint32_t i, h0 = 0;
    int16_t q[P_COUNT], r[P_COUNT];
    for (i = 0; i < NK; i++)
        if (K[i].idx == P && K[i].p[J8_XMOD] == 0)
            memcpy(old, K[i].p, sizeof old);
    child(P, 0, q, 0);
#define MK(c, s) do { if (!(c)) { fails++; printf("yei keep: J-8's mark: %s   FAIL\n", s); } } while (0)
    MK(q[J8_LAW] == 2 && !q[P_CHOR] && !q[P_TRANS], "a factory preset has it");
    MK(old[J8_LAW] != 2, "a sound of 0.6.5 has none");
    memcpy(r, old, sizeof r);
    ju8_up(r);
    MK(r[J8_LAW] == 2 && r[J8_SW] == J8_SW_DEF, "a sound of 0.6.5 gets it");
    memcpy(q, r, sizeof q);
    ju8_up(q);
    MK(!memcmp(q, r, sizeof q), "once");
    child(P, r, 0, &h0);
    MK(h0, "it sounds");
    jr_load_q(P, 1);
    TSEL->p[J8_CUT] = 77;                               /* (a user's edit) */
    MK(up_store(3, "KEEP") == 3, "saved in a U slot");  /* (3: no flash here, in RAM) */
    MK(yei_store_save((uint16_t)P) == 0, "saved over its preset");
    MK(project_save(1) >= 0, "saved in a project");
    jr_load_q(0, 1);
    MK(TSEL->p[J8_LAW] == TP[J8_LAW].def, "another synth has none");
    MK(up_load(3) == 0 && TSEL->p[J8_LAW] == 2 && TSEL->p[J8_CUT] == 77, "a U slot keeps it");
    jr_load_q(0, 1);
    MK(yei_store_apply((uint16_t)P) == 0 && TSEL->p[J8_LAW] == 2 && TSEL->p[J8_CUT] == 77, "a user's version keeps it");
    jr_load_q(0, 1);
    project_load(1);
    MK(TSEL->eng_req == ENGI_JU8 && TSEL->p[J8_LAW] == 2 && TSEL->p[J8_CUT] == 77, "a project keeps it");
    yei_store_reset((uint16_t)P);
#undef MK
    return (uint32_t)fails;
}
#endif
int main(void)
{
    uint32_t i, bad = 0, h = 0;
    ui_power_on();
    fm1_ms = 100000u;
    jr_boot();
    jr_force = 0, jr_patch = jr_write = 0, ui.home = 1;
    fm1_in.notes = fm1_in.buttons = 0;
    song.master_q12 = MASTER_FULL;
    for (i = 0; i < NK; i++) {
#ifdef KEEP_WRITE
        int16_t q[P_COUNT];
        uint32_t j;
        char nm[20];
        if (!jr_name_of(IDX[i], nm))                    /* (no such preset) */
            continue;
        child(IDX[i], 0, q, 0);
        child(IDX[i], q, 0, &h);
        printf("{%u, 0x%08Xu, {", IDX[i], (unsigned)h);
        for (j = 0; j < P_COUNT; j++)
            printf("%d%s", q[j], j + 1u < P_COUNT ? "," : "}},\n");
#else
        child(K[i].idx, K[i].p, 0, &h);
#ifdef KEEP_REHASH
        printf("%u 0x%08X\n", K[i].idx, (unsigned)h);
        continue;
#endif
        if (h != K[i].hash)
            printf("yei keep: preset %u as saved in %s: another sound   FAIL\n", K[i].idx + 1u, i < 122u ? "0.6.3" : i < 172u ? "0.6.4" : "0.6.5"), bad++;
#endif
    }
#ifndef KEEP_WRITE
    bad += mark_check();
    printf("yei keep: %u sounds saved in 0.6.3, 0.6.4 and 0.6.5 sound the same, sample by sample: %s (%u FAIL)\n", (unsigned)NK, bad ? "FAILED" : "ok", bad);
#endif
    return bad != 0;
}
