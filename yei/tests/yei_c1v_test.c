/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* Yei Edition, two cores: a part's voices rendered on both (voice.c c1v_job). Every factory sound of every synth plays
 * a phrase (a chord of six, struck again while it sounds, released, another), some with SPREAD, some with VINTAGE, with the mod wheel up
 * in the second half; rendered with no second core and again with a thread as the second core (tests/c1_host.h)
 * taking every share of the voices in turn. The two must be bit for bit the same. Built without FELUCCA_CPU2 (ONE=1)
 * it prints the one-core firmware's hashes, to compare with (tests/yei_c1v.sh). Under -fsanitize=thread anything two
 * voices of a part share while they render is a race.
 *   cc -O1 -w -pthread -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_c1v_test tests/yei_c1v_test.c -lm
 *   (FELUCCA_JUNO=1)   env ENG=name: one engine; LIST=1: print every hash; NOISE=1: the synth's noise forced on, off
 *   and on again while it sounds; ENG=JU8's PAIR=1, 2: its KEY MODE, DUAL and SPLIT */
#ifndef ONE
#define YEI_POLY2() 1                   /* (voice.c: as many voices with one core as with two, to compare) */
#include "c1_host.h"
#undef C1_SPLIT
#define C1_SPLIT() 0u                               /* (no parts to the thread: it takes voices) */
static uint32_t c1v_turn;
#define C1V_SHARE(q) (1u + c1v_turn++ % ((q) - 1u))  /* every share in turn */
#endif
#define JR_HOST 1
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#define main hostsim_main
#include "hostsim.c"
#undef main

/* the noises a part's voices share */
static void noise(track_t *t, uint32_t on)
{
    if (t->engine == ENGI_POLYMOD)
        t->p[PRO_NOISE] = on ? 90 : 0;
    if (t->engine == ENGI_OBX)
        t->p[OBX_NOISE] = on ? 90 : 0;
    if (t->engine == ENGI_LADDER)
        t->p[MINI_SW] = (int16_t)(on ? t->p[MINI_SW] | 8 : t->p[MINI_SW] & ~8), t->p[MINI_NL] = 90;
    if (t->engine == ENGI_PHASE)
        t->p[CZ_LINE] = on ? 2 : 0, t->p[CZ_L2L] = 127;
}
/* J-CZ1's complete sounds (FULL=1), and with TONE MIX (FULL=2): the second sound of any of the 24, as yei_store.c yei_mix_poll
 * leaves it; NOISE: in the second one alone */
static void cz_mixed(track_t *t, uint32_t pi, uint32_t how)
{
    cz_mix_t *m = &CZ_MEM(t)->mix[0];
    uint32_t n = (pi + 5u) % ENGINES[ENGI_PHASE]->npresets;
    cz_convert(t->p, CZ_TONE(t));
    if (how < 2u)
        return;
    host_preset(&trk[1], ENGI_PHASE, n);
    yei_preset_x(trk[1].p, ENGI_PHASE, n);
    memcpy(m->p, trk[1].p, sizeof m->p);
    host_preset(&trk[1], ENGI_JUNO, 0);
    cz_convert(m->p, &m->q);
    m->ref = 3, m->oct = (int16_t)(pi % 3u) - 1, m->g = 30000;
    if (getenv("NOISE"))
        m->p[CZ_LINE] = 2, m->p[CF_SEL] = 2;
    CZ_MEM(t)->cur = 1;
    t->p[CF_MIX] = 3, t->p[CF_MIXL] = 8;
}
static uint64_t render(uint32_t idx, int dual, uint32_t *taken)
{
    static const uint8_t CH[6] = {0, 4, 7, 12, 16, 19};
    static int32_t o[2 * CTL];
    uint64_t h = 0xCBF29CE484222325ull;
    uint32_t b, i, k, e = idx >> 8, pi = idx & 255u;
    track_t *t = &trk[0];
    host_tracks_init();
#ifndef ONE
    c1h_off = !dual;
#endif
    host_preset(t, e, pi);
    yei_preset_x(t->p, e, pi);                      /* the rest of the factory sound, as ui.c apply_preset_rec */
    if (getenv("FULL") && e == ENGI_PHASE)
        cz_mixed(t, pi, (uint32_t)atoi(getenv("FULL")));
    if (pi & 1u)
        t->p[P_SPRD] = 100;
    if (pi % 3u == 2u)
        t->p[P_VINT] = 10;                          /* VINTAGE: worked out before the voices are shared */
    if (getenv("PAIR") && e == ENGI_JU8) {           /* PAIR=1 DUAL, 2 SPLIT: LOWER the sound after, on the second track */
        host_preset(&trk[1], e, (pi + 1u) % ENGINES[e]->npresets);
        yei_preset_x(trk[1].p, e, (pi + 1u) % ENGINES[e]->npresets);
        trk[1].p[P_VINT] = t->p[P_VINT];
        ju8_pair = (uint8_t)atoi(getenv("PAIR"));
    }
    for (b = 0; b < 60u; b++)
        mix_block(o, CTL);
    for (b = 0; b < 520u; b++) {                    /* 1.5 s */
        int base = 48;
        if (getenv("NOISE") && !getenv("FULL") && (b == 0u || b == 90u || b == 180u || b == 400u))
            noise(t, b != 90u);
        if (b == 0u || b == 120u)                   /* the chord, and again while it sounds */
            for (i = 0; i < 6u; i++)
                trk_note_on(t, (uint32_t)(base + CH[i]), 70u + 10u * i);
        if (b == 250u)
            for (i = 0; i < 6u; i++)
                trk_note_off(t, (uint32_t)(base + CH[i]));
        if (b == 300u) {
            t->mw = 100;
            for (i = 0; i < 4u; i++)
                trk_note_on(t, (uint32_t)(base + 5 + CH[i]), 110);
        }
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            uint32_t u = (uint32_t)o[i];
            for (k = 0; k < 4u; k++) {
                h ^= (u >> (8u * k)) & 0xFFu;
                h *= 0x100000001B3ull;
            }
        }
    }
#ifndef ONE
    *taken = c1v_blocks;
#else
    *taken = 0;
#endif
    (void)dual;
    return h | 1u;
}

static uint64_t render_fork(uint32_t idx, int dual, uint32_t *taken)
{
    int fd[2];
    uint64_t h = 0;
    pid_t pid;
    *taken = 0;
    if (pipe(fd))
        return 0;
    pid = fork();
    if (!pid) {
        h = render(idx, dual, taken);
        if (write(fd[1], &h, sizeof h) != sizeof h || write(fd[1], taken, sizeof *taken) != sizeof *taken)
            _exit(2);
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], &h, sizeof h) != sizeof h || read(fd[0], taken, sizeof *taken) != sizeof *taken)
        h = 0;
    close(fd[0]);
    waitpid(pid, 0, 0);
    return h;
}

int main(void)
{
    uint32_t e, pi, i, n = 0, bad = 0, none = 0, tk;
    int list = getenv("LIST") != 0;
    const char *only = getenv("ENG");
    c1fx_on = 0;                                        /* (the voices alone: the effects on the second core come a block
                                                         * late, yei_c1fx_test.c) */
    for (e = 0; e < NENGINES; e++)
      for (pi = 0; eng_ok(e) && pi < ENGINES[e]->npresets && pi < 256u; pi++) {
        if (only && strcmp(only, ENGINES[e]->name))
            continue;
        i = e << 8 | pi;
        {
        uint64_t h0 = render_fork(i, 0, &tk), h1;
        if (!h0)
            continue;
        n++;
#ifdef ONE
        printf("%u %016llx\n", i, (unsigned long long)h0);
#else
        h1 = render_fork(i, 1, &tk);
        if (list)
            printf("%u %016llx\n", i, (unsigned long long)h0);
        if (h1 != h0)
            bad++, fprintf(stderr, "c1v: sound %u: two cores %016llx, one %016llx (%u blocks shared)\n", i, (unsigned long long)h1,
                           (unsigned long long)h0, tk);
        none += !tk;
#endif
        }
      }
#ifndef ONE
    fprintf(stderr, "c1v: %u sounds, %u differ with two cores, %u never shared a block: %s\n", n, bad, none, bad ? "FAILED" : "ok");
#endif
    return bad != 0;
}
