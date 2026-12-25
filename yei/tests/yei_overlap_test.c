/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* Yei Edition: the two cores render a part's voices at the same time (tests/lnp_overlap.h says how it is known). Each
 * engine that shares its voices (voice.c C1V_ENGINES) plays a chord of six: the firmware's own share, and 2 voices.
 *   cc -O1 -w -pthread -finstrument-functions -DFELUCCA_JUNO=1 -Ibuild/gen -Ifirmware/src -Itests \
 *      -o build/host/yei_overlap_test tests/yei_overlap_test.c -lm
 *   -DTURNS=1 makes the double run the whole job inside C1_RUN, one core after the other: the test must FAIL */
#include "lnp_overlap.h"
#include "c1_host.h"
#undef C1_SPLIT
#define C1_SPLIT() 0u                               /* (no parts to the thread: it takes voices) */
#ifdef TURNS
static int turns_run(void (*fn)(uint32_t), uint32_t arg)
{
    int r = c1h_run(fn, arg);
    c1h_wait();
    return r;
}
#undef C1_RUN
#define C1_RUN(fn, arg) turns_run(fn, arg)
#endif
#define JR_HOST 1
#include <sys/wait.h>
#include <unistd.h>
#define main hostsim_main
#include "hostsim.c"
#undef main

static int scene(uint32_t e, int share)
{
    static const uint8_t CH[6] = {0, 4, 7, 12, 16, 19};
    static int32_t o[2 * CTL];
    char name[32];
    uint32_t b, i;
    host_tracks_init();
    host_preset(&trk[0], e, 0);
    yei_preset_x(trk[0].p, e, 0);
    trk[0].p[P_VOICE] = 0;                          /* POLY */
    c1v_set = (int8_t)share;
    for (i = 0; i < NENGINES; i++)
        ov_voice_fn((const void *)ENGINES[i]->render);
    ov.run = (const void *)c1h_run, ov.wait = (const void *)c1h_wait;
    for (b = 0; b < 200u && ov.shared - ov.met < OV_MISS_MAX; b++) {
        if (b == 5u)
            for (i = 0; i < 6u; i++)
                trk_note_on(&trk[0], 48u + CH[i], 70u + 10u * i);
        if (b < 20u) {
            mix_block(o, CTL);
            continue;
        }
        ov_begin();
        mix_block(o, CTL);
        ov_end();
    }
    snprintf(name, sizeof name, share < 0 ? "%s auto" : "%s %d", ENGINES[e]->name, share);
    return ov_report(name, 100);
}

int main(void)
{
    static const int SHARES[] = {-1, 2};
    uint32_t e, m, n = 0, bad = 0;
    for (e = 0; e < NENGINES; e++)
        for (m = 0; eng_ok(e) && (C1V_ENGINES >> e & 1u) && m < 2u; m++) {
            int st = 0;
            pid_t pid;
            fflush(stdout);
            if (!(pid = fork())) {
                int r = scene(e, SHARES[m]);
                fflush(stdout);
                _exit(r);
            }
            waitpid(pid, &st, 0);
            n++, bad += !WIFEXITED(st) || WEXITSTATUS(st);
        }
    printf("yei_overlap_test: %u cases, %u fail\n", n, bad);
    return bad || !n;
}
