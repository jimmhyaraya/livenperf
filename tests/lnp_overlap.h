/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* Do the two cores WORK AT THE SAME TIME on a part's voices? The other two-core tests compare the output, and that is
 * the same, bit for bit, when the cores take turns: 4c9f7867 passed them all and was slower on the keyboard. This one
 * marks when each core starts and ends each voice and fails when the two never overlap.
 *
 * Nothing of the firmware changes: built with -finstrument-functions, the compiler calls __cyg_profile_func_enter and
 * _exit around every function. An engine's render counts as one voice (the outermost call only), and the two functions
 * of the host double that hand the job over and wait for it give the block's phases.
 *
 * A host's thread may take longer to wake up than a voice takes to render, so the clock alone would fail by chance.
 * The first voice each core renders in a block therefore holds until the other core is inside a voice too, OV_HOLD_MS at
 * most: if the code lets both work at once they meet there always, however loaded the machine; if it does not, never.
 *
 * What it does not say: how much is gained. Times here are the host's; the keyboard's are measured on the keyboard. */
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define OV_NOI __attribute__((no_instrument_function))
#define OV_HOLD_MS 300
#define OV_FN 128u
#define OV_MISS_MAX 3u                              /* (blocks that miss: enough to say so) */

enum { OV_BEFORE, OV_DURING, OV_AFTER };            /* of the job: not handed over yet, handed over, waited for */

static struct {
    const void *voice[OV_FN], *run, *wait;
    uint32_t nvoice;
    pthread_t core0;
    int armed, phase;                               /* phase: core 0's alone */
    int in[2];                                      /* (atomic) this core reached its first voice of the block */
    uint32_t cnt[2][3];                             /* voices: [core][phase it began in; core 1's all in DURING] */
    int64_t t0[2], t1[2];                           /* the first voice's start and the last one's end, ns */
    uint32_t shared, met, before, after, span, total, worst0, worst1;
    int64_t ns0, ns1, both;
} ov;
static __thread int ov_core = -1, ov_depth;

static OV_NOI int64_t ov_now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

static OV_NOI void ov_voice_fn(const void *f)
{
    uint32_t i;
    for (i = 0; f && i < ov.nvoice; i++)
        if (ov.voice[i] == f)
            return;
    if (f && ov.nvoice < OV_FN)
        ov.voice[ov.nvoice++] = f;
}

static OV_NOI int ov_is_voice(const void *f)
{
    uint32_t i;
    for (i = 0; i < ov.nvoice; i++)
        if (ov.voice[i] == f)
            return 1;
    return 0;
}

OV_NOI void __cyg_profile_func_enter(void *f, void *from)
{
    int c;
    (void)from;
    if (!__atomic_load_n(&ov.armed, __ATOMIC_ACQUIRE))
        return;
    if (ov_core < 0)
        ov_core = !pthread_equal(pthread_self(), ov.core0);
    c = ov_core;
    if (!c && !ov_depth && f == ov.run)
        ov.phase = OV_DURING;
    else if (!c && !ov_depth && f == ov.wait)
        ov.phase = ov.phase == OV_DURING ? OV_AFTER : ov.phase;
    if (!ov_is_voice(f) || ov_depth++)
        return;
    {
        int ph = c ? OV_DURING : ov.phase;
        uint32_t first = !(ov.cnt[c][0] + ov.cnt[c][1] + ov.cnt[c][2]);
        ov.cnt[c][ph]++;
        if (first)
            ov.t0[c] = ov_now();
        if (ph == OV_DURING && ov.cnt[c][ph] == 1u) {
            int64_t end = ov_now() + (int64_t)OV_HOLD_MS * 1000000;
            __atomic_store_n(&ov.in[c], 1, __ATOMIC_RELEASE);
            while (!__atomic_load_n(&ov.in[!c], __ATOMIC_ACQUIRE) && ov_now() < end)
                sched_yield();
        }
    }
}

OV_NOI void __cyg_profile_func_exit(void *f, void *from)
{
    (void)from;
    if (ov_core < 0 || !ov_depth || !ov_is_voice(f))
        return;
    if (!--ov_depth)
        ov.t1[ov_core] = ov_now();
}

/* around one mix_block. A block in which core 1 rendered no voice is not looked at. The
 * tests play one part alone, so a voice is always that part's */
static OV_NOI void ov_begin(void)
{
    ov.core0 = pthread_self();
    ov.phase = OV_BEFORE;
    memset(ov.cnt, 0, sizeof ov.cnt);
    ov.in[0] = ov.in[1] = 0;
    __atomic_store_n(&ov.armed, 1, __ATOMIC_RELEASE);
}

static OV_NOI void ov_end(void)
{
    uint32_t p = ov.cnt[0][OV_BEFORE], d = ov.cnt[0][OV_DURING], q = ov.cnt[0][OV_AFTER], v = ov.cnt[1][OV_DURING];
    int64_t a, b;
    __atomic_store_n(&ov.armed, 0, __ATOMIC_RELEASE);
    if (!v || !(p + d + q))
        return;                                     /* one core had them all: nothing to overlap */
    a = ov.t0[0] > ov.t0[1] ? ov.t0[0] : ov.t0[1];
    b = ov.t1[0] < ov.t1[1] ? ov.t1[0] : ov.t1[1];
    ov.shared++;
    ov.met += b > a;
    ov.before += p, ov.after += q;
    ov.total += p + d + q + v;
    ov.span += p + (d > v ? d : v) + q;             /* the voices the block lasts, were they all as long */
    ov.ns0 += ov.t1[0] - ov.t0[0], ov.ns1 += ov.t1[1] - ov.t0[1];
    ov.both += b > a ? b - a : 0;
}

/* 0: they overlap in every block shared, and core 0 renders none of its voices with core 1 idle */
static OV_NOI int ov_report(const char *name, uint32_t least)
{
    const char *why = 0;
    if (ov.shared < least && ov.met == ov.shared)
        why = "too few blocks shared: it proves nothing";
    else if (ov.met < ov.shared)
        why = "THE CORES TAKE TURNS: core 0's voices and core 1's never at once";
    else if (ov.before || ov.after)
        why = "core 0 renders voices while core 1 has none (before the hand-off or after the wait)";
    printf("%-10s %4u blocks shared, %4u with both cores in a voice at once; core 0's voices before the hand-off %u, after "
           "the wait %u; %.2f voices a block last as %.2f; %s\n", name, ov.shared, ov.met, ov.before, ov.after,
           ov.shared ? (double)ov.total / ov.shared : 0., ov.shared ? (double)ov.span / ov.shared : 0., why ? why : "ok");
    return why != 0;
}
