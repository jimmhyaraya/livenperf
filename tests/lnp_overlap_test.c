/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* LIVEnPERF: the two cores render a part's voices at the same time (tests/lnp_overlap.h says how it is known). Each
 * engine that shares its voices plays a chord of eight with the drums; the firmware's own share, and 3 and 5 voices.
 *   cc -O1 -w -pthread -finstrument-functions -DLNP_SEQ_UI=1 -DLNP_TEXTURE=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
 *      -o build/host/lnp_overlap_test tests/lnp_overlap_test.c -lm
 *   CORES=2 build/host/lnp_overlap_test          (CORES=2 is set here when it is not given) */
#include "lnp_overlap.h"
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <sys/wait.h>

static int scene(uint32_t e, int32_t share)
{
    static const uint8_t KEYS[8] = {40, 47, 52, 55, 59, 62, 64, 69};
    static int32_t o[2 * CTL];
    char name[32];
    uint32_t b, i;
    host_tracks_init();
    song.g[G_BPM] = 128;
    for (i = 0; i < 16u; i += 2u) {
        uint8_t n[2] = {42, 36};
        put_step(TDRUM, i, i % 4u ? 1u : 2u, n, ST_NOTE, 0u);
    }
    host_preset(&trk[0], e, 0);
    trk[0].p[P_VOICE] = 0;                          /* POLY */
    song.sel = 0;
    transport_req = 1;
    cpu1_host_mode();
    cpu1_voices = share;
    for (i = 0; i < NENGINES; i++)
        ov_voice_fn((const void *)ENGINES[i]->render), ov_voice_fn((const void *)ENGINES[i]->vs_render);
    ov.run = (const void *)cpu1_run, ov.wait = (const void *)cpu1_wait;
    for (b = 0; b < 200u && ov.shared - ov.met < OV_MISS_MAX; b++) {
        if (b == 5u)
            for (i = 0; i < 8u; i++)
                trk_note_on(&trk[0], KEYS[i], 70u + 7u * i);
        if (b < 20u) {                              /* (the preset settles, the notes start) */
            mix_block(o, CTL);
            continue;
        }
        ov_begin();
        mix_block(o, CTL);
        ov_end();
    }
    snprintf(name, sizeof name, share < 0 ? "%s auto" : "%s %d", ENGINES[e]->name, (int)share);
    return ov_report(name, 100);
}

int main(void)
{
    static const int32_t SHARES[] = {-1, 3, 5};
    uint32_t e, m, n = 0, bad = 0;
    setenv("CORES", "2", 0);
    for (e = 0; e < NENGINES; e++)
        for (m = 0; ENGINES[e]->vs_render && m < 3u; m++) {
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
    printf("lnp_overlap_test: %u cases, %u fail\n", n, bad);
    return bad || !n;
}
