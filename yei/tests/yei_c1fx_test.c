/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* Yei Edition, two cores: the reverb and the delay on the second core (fx.c c1fx_*, voice.c c1v_job; console "c1fx 1").
 * The same phrase is played with the switch off (one core) and on (a thread as the second core, tests/c1_host.h), and
 * the mix before the master is kept for both, split into the dry signal (with the chorus) and the wet (what the effects
 * add, left and right). On against off:
 *   1 the dry signal is the same in the same block, the wet the same samples exactly one block later, while REV TIME,
 *     DLY TIME, both TYPEs, the sends and the sound change, with voices, without, with every share of the voices, and with two parts playing;
 *   2 the switch off with a second core there: the output is one core's;
 *   3 switched on and off while it sounds: no step in the wet beyond its own (a dip of two blocks);
 *   4 the second core stops (never starts the job; before the voices are done; in the middle of the effects, their state
 *     left torn): the output goes on, no loud step, the effects come back, the dry voices stay when only the effects
 *     were left, and the block is not rendered twice.
 *   cc -O1 -w -pthread -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_c1fx_test tests/yei_c1fx_test.c -lm
 *   (FELUCCA_JUNO=1)   env SHORT=1: a short scene (for -fsanitize=thread) */
#define YEI_POLY2() 1                   /* (voice.c: as many voices with one core as with two, to compare) */
#include "c1_host.h"
#undef C1_SPLIT
#define C1_SPLIT() 0u
static uint32_t turn, every;                            /* every: each share of the voices in turn */
static int8_t c1v_set;
#define C1FX_SHARE(q) (every ? turn++ % (q) : (q) / 2u)

/* the second core stopping: at job number stop_at, STOP_*; from then on there is none (as fm1_cpu1_hold) */
enum { STOP_NONE, STOP_START, STOP_VOICES, STOP_FX };
static uint32_t stop_at, stop_how, jobs, stopped, held;
static void torn(void);
static int t_run(void (*fn)(uint32_t), uint32_t arg)
{
    if (held)
        return 0;
    stopped = ++jobs == stop_at && stop_how;
    if (!stopped)
        return c1h_run(fn, arg);
    if (stop_how == STOP_FX && (arg & 255u) < (arg >> 8 & 255u))
        c1h_run(fn, arg & 0xFFFFu), c1h_wait();         /* the voices, not the effects */
    return 1;
}
static int t_wait(void)
{
    if (!stopped)
        return c1h_wait();
    if (stop_how == STOP_FX)
        torn();
    held = 1, stopped = 0;
    return -1;
}
static int t_wait_mark(void)
{
    if (stopped && stop_how == STOP_FX)
        return 0;
    return stopped ? t_wait() : c1h_wait_mark();
}
#undef C1_ON
#undef C1_RUN
#undef C1_WAIT
#undef C1_WAIT_MARK
#define C1_ON() (!c1h_off && !held)
#define C1_RUN(fn, arg) t_run(fn, arg)
#define C1_WAIT() t_wait()
#define C1_WAIT_MARK() t_wait_mark()
#define JR_HOST 1
#include <stdio.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#define main hostsim_main
#include "hostsim.c"
#undef main

static int fails;
static void chk(int ok, const char *what)
{
    printf("c1fx: %-104s %s\n", what, ok ? "ok" : "FAIL");
    fflush(stdout);
    fails += !ok;
}

/* the effects' state as a core stopped half way leaves it: a piece of a block done, words of the models anywhere */
static void torn(void)
{
    static uint32_t r = 7u;
    uint32_t i;
    jr_delay(c1fx.d, c1fx.w, 14u);
    fx.dly_w -= YEI_TAPE ? 7u : 14u;
    for (i = 0; i < 4u; i++) {
        fx.comb_i[i] = REV_COMB[i];                     /* (stored before its wrap) */
        fx.comb_lp[i] = (int32_t)(r = r * 1664525u + 1013904223u) >> 8;
    }
    fx.ap_i[0] = REV_AP[0], fx.ap_i[1] = REV_AP[1];
    for (i = 0; i < sizeof rev_cu / 4u; i += 3u)
        ((int32_t *)(void *)&rev_cu)[i] = (int32_t)(r = r * 1664525u + 1013904223u) >> 8;
    for (i = 0; i < CTL; i++)
        c1fx.w[i] = rev_side[i] = 0x01234567;
    hl.side = 1;
#if YEI_TAPE
    jd.lp = jd.hp = jd.in = 0x01234567;
#else
    for (i = 0; i < CTL; i++)
        jdly_side[i] = 0x01234567;
    jdly_on = 1;
#endif
}

#define NB 2600u
typedef struct {
    int32_t l[NB][CTL], r[NB][CTL];                     /* what goes into the master: the mix and the wet bus */
    int32_t o[NB][2 * CTL];
    uint32_t jobs, lost, act[NB];
} rec_t;

/* the phrase; dry: the REV and DLY sends at 0. sw: the block the switch goes on; sw2: off again */
typedef struct { uint32_t eng, pi, nb, edits, sw, sw2, every, stop_at, stop_how, dry, spread, two; } scene_t;
static void play(const scene_t *s, rec_t *R)
{
    static const uint8_t CH[8] = {0, 4, 7, 12, 16, 19, 24, 28};
    static int32_t o[2 * CTL];
    uint32_t b, i;
    track_t *t = &trk[0];
    host_tracks_init();
    c1h_off = s->sw >= NB;
    every = s->every, stop_at = s->stop_at, stop_how = s->stop_how;
    c1v_set = -1;
    host_preset(t, s->eng, s->pi);
    yei_preset_x((t)->p, s->eng, s->pi);
    t->p[P_VOICE] = V_POLY;
    t->p[P_SPRD] = s->spread;
    song.g[G_RTYPE] = 3, song.g[G_RSIZE] = 29, song.g[G_RDAMP] = 60;
    song.g[G_JDTYPE] = 1, song.g[G_JDTIME] = 30;
    scope_mix = 1;
    if (s->two) {                                       /* part 2 as well: its voices find the second core busy */
        host_preset(&trk[1], ENGI_LADDER, 1);
        yei_preset_x((&trk[1])->p, ENGI_LADDER, 1);
        trk[1].p[P_VOICE] = V_POLY;
        trk[1].p[P_REV] = trk[1].p[P_DLY] = s->dry ? 0 : 80;
    }
    for (b = 0; b < s->nb; b++) {
        if (s->two && b % 150u == 40u)
            for (i = 0; i < 3u; i++)
                (b % 300u == 40u ? trk_note_on(&trk[1], 60u + CH[i], 90u) : trk_note_off(&trk[1], 60u + CH[i]));
        if (b == 20u || b == 500u)
            for (i = 0; i < 8u; i++)
                trk_note_on(t, 40u + CH[i], 60u + 8u * i);
        if (b == 380u || b == 800u)
            for (i = 0; i < 8u; i++)
                trk_note_off(t, 40u + CH[i]);
        if (s->edits) {
            if (b >= 60u && b < 160u)
                song.g[G_RSIZE] = (int16_t)(29 + (b - 60u) / 2u);      /* REV TIME turned under the chord */
            if (b >= 200u && b < 240u)
                song.g[G_JDTIME] = (int16_t)(30 + (b - 200u));
            if (b == 260u) song.g[G_JDTYPE] = 5, song.g[G_JDINT] = 100;
            if (b == 420u) song.g[G_JDTYPE] = 3;
            if (b == 540u) song.g[G_RTYPE] = 2;
            if (b == 600u) host_preset_req(t, ENGI_TONE, 0);            /* another sound, as ui.c asks for it */
            if (b == 720u) song.g[G_RTYPE] = 0;
            if (b == 760u) song.g[G_JDTYPE] = 0;
            if (b == 960u) song.g[G_RTYPE] = 1;
            if (b == 1000u) song.g[G_RDAMP] = 20;
            if (b == 1040u) host_preset_req(t, ENGI_FM6, 0);            /* J-DX7: its voices are not shared */
            if (b == 1080u)
                for (i = 0; i < 3u; i++)
                    trk_note_on(t, 48u + CH[i], 100u);
            if (b == 1200u) song.g[G_RTYPE] = 3;
        }
        t->p[P_REV] = s->dry ? 0 : s->edits && b >= 300u && b < 340u ? 100 : 60;
        t->p[P_DLY] = s->dry ? 0 : 70;
        c1fx_on = b >= s->sw && b < s->sw2;
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {                     /* (mix_l, mix_r, wet: as the master took them) */
            R->l[b][i] = mix_l[i] + wet[i];
            R->r[b][i] = mix_r[i] + wet[i];
        }
        memcpy(R->o[b], o, sizeof o);
        for (i = 0; i < NVOICE; i++)
            R->act[b] += t->v[i].active != 0;
    }
    R->jobs = jobs, R->lost = c1fx_lost;
}
static rec_t *render(scene_t s)                         /* in a child: the firmware's state from power-on */
{
    rec_t *R = mmap(0, sizeof *R, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    int st = 0;
    pid_t p = fork();
    if (!p) {
        play(&s, R);
        _exit(0);
    }
    waitpid(p, &st, 0);
    if (st)
        chk(0, "a render ended by itself");
    return R;
}
static void drop(rec_t *R) { munmap(R, sizeof *R); }

/* on's block b = off's dry of b + off's wet of b - 1; off's dry: the same scene with the two sends at 0 */
static uint32_t late(const rec_t *off, const rec_t *dry, const rec_t *on, uint32_t nb, uint32_t from, uint64_t *wetsum)
{
    uint32_t b, i, bad = 0;
    for (b = from; b < nb; b++)
        for (i = 0; i < CTL; i++) {
            int32_t wl = off->l[b - 1u][i] - dry->l[b - 1u][i], wr = off->r[b - 1u][i] - dry->r[b - 1u][i];
            bad += on->l[b][i] != dry->l[b][i] + wl || on->r[b][i] != dry->r[b][i] + wr;
            *wetsum += (uint64_t)abs(wl) + (uint64_t)abs(wr);
        }
    return bad;
}
static int32_t step(const rec_t *R, uint32_t a, uint32_t b)   /* the output's largest second difference */
{
    int32_t m = 0;
    uint32_t i, c;
    for (i = a * CTL + 2u; i < b * CTL; i++)
        for (c = 0; c < 2u; c++) {
#define O(k) (R->o[(k) / CTL][2u * ((k) % CTL) + c])
            int32_t v = abs(O(i) - 2 * O(i - 1u) + O(i - 2u));
            m = v > m ? v : m;
        }
    return m;
}

#define OFF NB
int main(void)
{
    static const struct { uint32_t e, pi, sp; const char *n; uint32_t two; } SND[] = {
        {ENGI_POLYMOD, 0, 0, "J-PRO"}, {ENGI_TONE, 0, 0, "J-B3"}, {ENGI_JUNO, 0, 0, "J-106"},
        {ENGI_LADDER, 0, 100, "J-MINI, SPREAD"}, {ENGI_OBX, 0, 0, "J-OBX"}, {ENGI_FM6, 0, 0, "J-DX7"},
        {ENGI_POLYMOD, 0, 0, "J-PRO and J-MINI on part 2", 1}};
    uint32_t i, k, brief = getenv("SHORT") != 0;
    char m[200];
    if (!c1fx_on) {           /* (0.8.6 went out with the effects on this core: only the measuring
                                                         * script had them on the other) */
        printf("c1fx: the effects are not on the second core at power-on: FAIL\n");
        return 1;
    }
    for (i = 0; i < (brief ? 2u : 7u); i++) {
        scene_t s = {SND[i].e, SND[i].pi, brief ? 700u : 1500u, 1, OFF, OFF, 1, 0, 0, 0, SND[i].sp, SND[i].two}, d = s, n = s;
        rec_t *off, *dry, *on;
        uint64_t w = 0;
        uint32_t bad;
        d.dry = 1, n.sw = 0, n.sw2 = OFF;
        off = render(s), dry = render(d), on = render(n);
        bad = late(off, dry, on, s.nb, 3, &w);
        snprintf(m, sizeof m, "%s: the dry on time, the wet one block late, bit for bit (%u differ, %u jobs, wet %llu)", SND[i].n,
                 bad, on->jobs, (unsigned long long)(w / (2u * CTL * s.nb)));
        chk(!bad && on->jobs + 3u >= s.nb && w / (2u * CTL * s.nb) > 50u && !on->lost, m);
        drop(off), drop(dry), drop(on);
    }
    if (brief)
        return fails != 0;
    {                                                   /* the thread there, the switch off: today's output */
        scene_t s = {ENGI_POLYMOD, 0, 1500, 1, OFF, OFF, 0}, n = s;
        rec_t *a = render(s), *b;
        n.sw = NB - 1u;                                 /* (never reached: C1_ON, c1fx 0) */
        b = render(n);
        chk(!memcmp(a->o, b->o, sizeof a->o) && b->jobs >= 400u, "the switch off, two cores: the output bit for bit one core's");
        drop(a), drop(b);
    }
    for (k = 0; k < 2u; k++) {                          /* switched on, then off, under a held chord */
        scene_t s = {k ? ENGI_TONE : ENGI_POLYMOD, 0, 380, 0, OFF, OFF, 0}, n = s;
        rec_t *off = render(s), *on;
        int32_t own, got;
        n.sw = 200, n.sw2 = 300;
        on = render(n);
        own = step(off, 150, 370), got = step(on, 150, 370);
        snprintf(m, sizeof m, "%s: switched on and off under a chord: largest step %d, the sound's own %d", SND[k].n, got, own);
        chk(got <= own + own / 2 && on->jobs > 90u, m);
        chk(!memcmp(off->o, on->o, sizeof off->o[0] * 200u) && !memcmp(off->l[302], on->l[302], sizeof off->l[0] * 78u),
            "  before it and from the second block after it: bit for bit");
        drop(off), drop(on);
    }
    for (i = 0; i < 2u; i++)
        for (k = 0; k < 4u; k++) {                      /* the second core stops at block 250 (held chord), or in the tail */
            scene_t s = {i ? ENGI_TONE : ENGI_POLYMOD, 0, 1500, 0, OFF, OFF, 0}, n = s, d;
            static const char *HOW[4] = {"never starts a job", "before the voices are done", "in the effects", "in the effects, no voice sounding"};
            rec_t *off = render(s), *on, *dr;
            uint32_t at = k == 3u ? 1300u : 250u, b, j, zero = 0, bad = 0, back;
            int32_t own, got, pk = 0;
            double e0 = 0, e1 = 0;
            n.sw = 0, n.sw2 = OFF, n.stop_at = at - 1u, n.stop_how = k == 0u ? STOP_START : k == 1u ? STOP_VOICES : STOP_FX;
            on = render(n);
            d = n, d.dry = 1;
            dr = render(d);
            own = step(off, at - 100u, at + 60u), got = step(on, at - 10u, at + 60u);
            for (b = at - 10u; b < at + 60u; b++)
                for (j = 0; j < 2u * CTL; j++)
                    pk = abs(on->o[b][j]) > pk ? abs(on->o[b][j]) : pk;
            for (b = at + 10u; b < at + 60u; b++)       /* the voices of the first core go on */
                for (j = 0; j < CTL; j++)
                    zero += dr->l[b][j] != 0;
            for (b = at + 4u; b < at + 9u; b++)         /* the effects silent while they are cleared */
                for (j = 0; j < CTL; j++)
                    bad += on->l[b][j] != dr->l[b][j] || on->r[b][j] != dr->r[b][j];
            for (b = 700u; b < 790u; b++)               /* and back: the next chord has its reverb */
                for (j = 0; j < CTL; j++)
                    e0 += fabs((double)off->l[b][j] - off->r[b][j]), e1 += fabs((double)on->l[b][j] - on->r[b][j]);
            back = k == 3u || (e1 > 0.7 * e0 && e1 < 1.4 * e0);
            snprintf(m, sizeof m, "%s, the second core stops (%s): step %d (own %d), peak %d, wet back %.2f, voices %u -> %u",
                     SND[i].n, HOW[k], got, own, pk, e1 / (e0 + 1), on->act[at - 3u], on->act[at + 3u]);
            chk(on->lost == 1u && !bad && back && pk <= 32767 && (zero || k == 3u) &&
                (k < 2u ? got < 3 * own + 600 : got <= own + own / 2 + 200) && (k < 2u || on->act[at + 3u] == off->act[at + 3u]), m);
            if (k >= 2u) {                              /* only the effects were lost: every voice sample as it was */
                rec_t *od;
                scene_t q = s;
                q.dry = 1;
                od = render(q);
                chk(!memcmp(od->l, dr->l, sizeof od->l) && !memcmp(od->r, dr->r, sizeof od->r), "  the dry signal: bit for bit one core's");
                drop(od);
            }
            drop(off), drop(on), drop(dr);
        }
    printf("c1fx: %s\n", fails ? "FAILED" : "all ok");
    return fails != 0;
}
