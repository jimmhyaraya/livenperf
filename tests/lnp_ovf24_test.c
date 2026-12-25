/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ARAMAR SpA */
/* LIVEnPERF 2.4 (the Auditor's sound pass, DevOps' J-B3 case): no sum past 32 bits in the render, where its sign turns
 * (a click, a side for the other). Built with -fsanitize=signed-integer-overflow (stops at the first): 3 parts of the same
 * preset at LEVEL 127, 8 notes at velocity 127 each, over PAN, DRIVE, FILTER, every INSERT, the sends full, the
 * reverb and the delay at their ends, DUST, DUCK, the drums' 16 lanes and every PUNCH. Arguments: shard, shards */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
static int16_t gdef[G_COUNT];
static void run(uint32_t e, uint32_t p, uint32_t cf)
{
    static const uint8_t N[8] = {36, 43, 48, 52, 55, 60, 64, 72};
    int32_t o[2 * CTL];
    uint32_t k, b, i;
    host_tracks_init(), fm6_init();
    punch.req = -1, punch.cur = -1;
    memcpy(song.g, gdef, sizeof gdef);
    if (cf >= 14u) {
        int16_t *g = song.g;
        g[G_DFDBK] = g[G_DMIX] = g[G_RSIZE] = g[G_DRREV] = g[G_DRDLY] = g[G_DRLVL] = g[G_TXLVL] = 127;
        g[G_RDAMP] = g[G_DCOLOR] = cf & 1u ? 127 : 0;
        g[G_DUST] = cf > 17u ? 127 : 0, g[G_DUCK] = cf > 19u ? 127 : 0;
        g[G_FILT] = cf == 20u ? -50 : cf == 21u ? 50 : 0, g[G_TXSRC] = cf & 3u;
    }
    for (k = 0; k < 3u; k++) {
        if (e == ENGI_SAMPLE || e == ENGI_SLICE)
            host_example_preset(k, e, p, 1);
        host_preset_req(&trk[k], e, p);
    }
    fm6_poll();
    for (b = 0; b < 4u; b++)
        mix_block(o, CTL);
    fm6_poll();
    for (k = 0; k < 3u; k++) {
        int16_t *q = trk[k].p;
        q[P_LEVEL] = 127;
        if (cf & 1u)
            q[P_PAN] = k & 1u ? 63 : -64;
        if (cf)
            q[P_CHOR] = q[P_DLY] = q[P_REV] = 127;
        if (cf == 2u || cf == 3u)
            q[P_DIST] = cf == 2u ? 127 : 40;
        if (cf == 4u || cf == 5u)
            q[P_TFLT] = cf == 4u ? -40 : 40;
        if (cf >= 6u && cf < 14u)
            q[P_ITYPE] = (int16_t)(cf - 5u), q[P_IA] = 100, q[P_IB] = 110, q[P_IC] = 120, q[P_IMIX] = 127;
    }
    for (b = 0; b < 700u; b++) {
        for (k = 0; k < 3u; k++)
            for (i = 0; i < 8u; i++)
                if (b % 175u == 0)
                    trk_note_on(&trk[k], N[i] + b / 175u, 127);
                else if (b % 175u == 150u)
                    trk_note_off(&trk[k], N[i] + b / 175u);
        for (i = 0; cf >= 14u && b % 40u == 0 && i < 16u; i++)
            drum_on(36u + i, 127);
        if (cf >= 22u && b % 25u == 0)
            i = (b / 25u + p + cf * 7u) % (PUNCH_NFX + 2u), punch.req = (int8_t)(i < PUNCH_NFX ? (int)i : -1);
        mix_block(o, CTL);
    }
}
/* (2.6, Auditor) every PUNCH and FILTER with the mix at its limit (fx.c mix_block: 1190000): a sine, a square, noise, a constant */
static void hot(uint32_t f)
{
    static int32_t l[CTL], r[CTL];
    uint32_t sh, fl, b, i, rnd = 1u;
    for (sh = 0; sh < 4u; sh++)
        for (fl = 0; fl < 3u; fl++)
            for (b = 0; b < 400u; b++) {
                punch.req = (int8_t)(b >= 8u && b < 380u ? (int)f : -1);
                song.g[G_FILT] = (int16_t)(fl == 0u ? 0 : fl == 1u ? -50 : 50);
                for (i = 0; i < CTL; i++) {
                    uint32_t n = b * CTL + i;
                    rnd = rnd * 1664525u + 1013904223u;
                    l[i] = sh == 0u ? (sine_i(n * 9778000u) * 36) + 0 : sh == 1u ? (n / 200u & 1u ? 1190000 : -1190000)
                         : sh == 2u ? (rnd >> 31 ? 1190000 : -1190000) : 1190000;
                    r[i] = sh == 2u ? -l[i] : l[i];
                }
                punch_process(l, r, CTL);
                djf_process(l, r, CTL);
            }
}
int main(int argc, char **argv)
{
    uint32_t sh = argc > 2 ? (uint32_t)atoi(argv[1]) : 0, ns = argc > 2 ? (uint32_t)atoi(argv[2]) : 1u, e, p, cf, n = 0, bad = 0;
    host_tracks_init();
    memcpy(gdef, song.g, sizeof gdef);
    for (e = 0; e < NENGINES; e++)
        for (p = 0; ENGINES[e] != &ENG_RETIRED && p < ENGINES[e]->npresets; p++) {
            int st;
            if (n++ % ns != sh)
                continue;
            fflush(stdout);
            if (!fork()) {
                for (cf = 0; cf < 26u; cf++)
                    run(e, p, cf);
                _exit(0);
            }
            wait(&st);
            if (st)
                bad++, printf("FAIL %s %s\n", ENGINES[e]->name, ENGINES[e]->presets[p].name);
        }
    for (p = sh; p < PUNCH_NFX; p += ns) {
        int st;
        fflush(stdout);
        if (!fork())
            hot(p), _exit(0);
        wait(&st);
        if (st)
            bad++, printf("FAIL PUNCH %u at the mix's limit\n", p);
    }
    printf("lnp_ovf24: %u presets x 26 settings, shard %u of %u: %u failed\n", (n - sh + ns - 1u) / ns, sh, ns, bad);
    return bad != 0;
}
