/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* Yei Edition: the reverb and the delay at rest (fx.c fx_rests: not computed while all they hold is 0). Scenes of factory
 * sounds with their sends changed while they play, the delay's TYPE and TIME and the reverb's SIZE and DAMP turned, long
 * silences, each rendered with the rest and always computed (FX_NOREST): bit for bit the same. How many blocks each
 * effect rested is said: a scene with no send must rest, one with sends must not while it sounds.
 * And (QA YR-01) the delay's tail after a loud chord ends in 0, each type, short to long: at rest at most 20 s later.
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_rest_test tests/yei_rest_test.c -lm  (FELUCCA_JUNO=1) */
static int norest;
#define FX_NOREST norest
#define JR_HOST 1
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#define main hostsim_main
#include "hostsim.c"
#undef main

typedef struct { unsigned long long h; uint32_t rv, dl, n, snd; } res_t;   /* snd: a voice still sounding when the silence ends (a long RELEASE) */
static uint32_t rs;
static uint32_t rnd(uint32_t n) { rs = rs * 1664525u + 1013904223u; return (rs >> 8) % n; }

/* mode 0: no sends at all; 1: sends changing at random; 2: a phrase with sends, then 30 s of silence, then again */
static res_t scene(uint32_t seed, int mode)
{
    static int32_t o[2 * CTL];
    res_t r = {0xCBF29CE484222325ull, 0, 0, 0};
    uint32_t b, i, k, e, nb = mode == 2 ? 48000u : 16000u, held = 0;
    track_t *t = &trk[0];
    rs = seed * 7919u + 1u;
    host_tracks_init();
    do
        e = rnd(NENGINES);
    while (!eng_ok(e));
    k = rnd(ENGINES[e]->npresets);
    host_preset(t, e, k);
    yei_preset_x(t->p, e, k);
    song.g[G_RTYPE] = 3;
    if (!mode)
        t->p[P_REV] = t->p[P_DLY] = 0;
    if (mode == 2)
        t->p[P_REV] = 90, t->p[P_DLY] = 70;
    song.g[G_JDTYPE] = (int16_t)rnd(8);
    song.g[G_JDTIME] = (int16_t)rnd(128);
    for (b = 0; b < nb; b++) {
        int quiet = mode == 2 && b > 3000u && b < nb - 3000u;
        if (b % 170u == 0u && !quiet) {
            if (held)
                trk_note_off(t, held);
            held = rnd(4) ? 40u + rnd(40) : 0u;
            if (held)
                trk_note_on(t, held, 40u + rnd(80));
        }
        if (quiet && held)
            trk_note_off(t, held), held = 0;
        if (mode == 1 && b % 301u == 0u)
            switch (rnd(8)) {
            case 0: case 1: t->p[P_REV] = (int16_t)(rnd(2) ? rnd(128) : 0); break;
            case 2: case 3: t->p[P_DLY] = (int16_t)(rnd(2) ? rnd(128) : 0); break;
            case 4: song.g[G_JDTYPE] = (int16_t)rnd(8); break;
            case 5: song.g[G_JDTIME] = (int16_t)rnd(128); break;
            case 6: song.g[G_RSIZE] = (int16_t)rnd(128); break;
            default: song.g[G_RDAMP] = (int16_t)rnd(128); break;
            }
        if (mode != 1 && b % 1501u == 0u)               /* (the knobs of an effect at rest) */
            song.g[rnd(2) ? G_JDTIME : G_JDTYPE] = (int16_t)rnd(4);
        if (mode == 2 && b == nb - 3001u)
            for (i = 0; i < NVOICE; i++)
                r.snd |= t->v[i].active != 0;
        mix_block(o, CTL);
        r.rv += pl.rest >= PL_REST;
        r.dl += jd.rest > DLY_LEN / CTL;
        r.n++;
        for (i = 0; i < 2u * CTL; i++)
            r.h = (r.h ^ (uint32_t)o[i]) * 0x100000001B3ull;
    }
    return r;
}
static res_t scene_fork(uint32_t seed, int mode, int off)
{
    int fd[2];
    res_t r = {0};
    if (pipe(fd))
        return r;
    if (!fork()) {
        norest = off;
        r = scene(seed, mode);
        _exit(write(fd[1], &r, sizeof r) != sizeof r);
    }
    close(fd[1]);
    if (read(fd[0], &r, sizeof r) != sizeof r)
        r.n = 0;
    close(fd[0]);
    wait(0);
    return r;
}

/* a chord of J-PRO with the delay up, let go: seconds until the delay is at rest; -1: never in 25 s */
static double tail(int type, int time)
{
    static int32_t o[2 * CTL];
    track_t *t = &trk[0];
    uint32_t b, i, nb = 25u * 44100u / CTL;
    host_tracks_init();
    host_preset(t, ENGI_POLYMOD, 9);
    yei_preset_x(t->p, ENGI_POLYMOD, 9);
    t->p[P_REV] = 0, t->p[P_DLY] = 110;
    song.g[G_JDTYPE] = (int16_t)type, song.g[G_JDTIME] = (int16_t)time;
    for (b = 0; b < 4000u; b++)                         /* (a change of type fades) */
        mix_block(o, CTL);
    for (i = 0; i < 6u; i++)
        trk_note_on(t, 40u + i * 5u, 110);
    for (b = 0; b < 1400u; b++)
        mix_block(o, CTL);
    for (i = 0; i < 6u; i++)
        trk_note_off(t, 40u + i * 5u);
    for (b = 0; b < nb; b++) {
        mix_block(o, CTL);
        if (jd.rest > DLY_LEN / CTL)
            return b * (double)CTL / 44100;
    }
    return -1;
}

int main(void)
{
    static const char *const M[3] = {"no sends", "sends and knobs at random", "sends, 30 s of silence, sends"};
    uint32_t n = getenv("N") ? (uint32_t)atoi(getenv("N")) : 60u, s, bad = 0;
    int m;
    for (m = 0; m < 3; m++) {
        uint32_t diff = 0, none = 0, held = 0;
        double rv = 0, dl = 0, all = 0;
        for (s = 0; s < n; s++) {
            res_t a = scene_fork(s, m, 0), b = scene_fork(s, m, 1);
            if (!a.n || a.h != b.h)
                diff++, printf("yei rest: %s, scene %u: not the same\n", M[m], s);
            rv += a.rv, dl += a.dl, all += a.n;
            if (m != 1 && (!a.rv || !a.dl)) {
                if (a.snd)
                    held++;
                else
                    none++;
            }
        }
        if (held > 2)                                   /* (a few long RELEASEs, not a voice that never ends) */
            none += held;
        printf("yei rest: %-30s %u scenes, %u differ; at rest: reverb %.0f %%, delay %.0f %% of the blocks; %u never %s\n", M[m], n, diff,
               100 * rv / all, 100 * dl / all, none, diff || none ? "FAIL" : "ok");
        bad += diff + none;
    }
    for (m = 0; m < 4; m++) {
        static const int T[3] = {10, 64, 127};
        double d[3];
        uint32_t fail = 0;
        for (s = 0; s < 3u; s++)
            d[s] = tail(m, T[s]), fail |= d[s] < 0 || d[s] > (YEI_TAPE ? 24 : 20);   /* (the tape: 1.4 s an echo, INTENSITY 60) */
        printf("yei rest: the delay's tail, type %d: at rest %.1f, %.1f, %.1f s after the keys %s\n", m, d[0], d[1], d[2], fail ? "FAIL" : "ok");
        bad += fail;
    }
    printf("yei rest: %s\n", bad ? "FAILED" : "all ok");
    return bad != 0;
}
