/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* Yei Edition, two cores: one core until power-off (hal/fm1_cpu1.h fm1_c1_bar). The device's own fm1_cpu1.h on Linux:
 * its registers are pages mapped at their addresses, TIMER4 a thread's clock, core 1 a thread that runs the real
 * fm1_c1_main when C1_CON lets it out of hold. A start that answers; a job done; a job that never comes back (2), a job
 * read wrong (1): held, and after a warm reset (every static as the boot clears it, .noinit as it was) not started
 * again (3), not even let out of hold; after a power-off (.noinit anything else) it starts.
 *   cc -O1 -w -pthread -no-pie -Ifirmware/hal -Itests -o build/host/yei_c1bar_test tests/yei_c1bar_test.c */
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
__asm__(".macro csync\n mfence\n .endm\n");
#define FM1_CPU1_USED 1
#include "fm1_cpu1.h"
uint32_t _c1_ustack[FM1_C1_STACK_WORDS + 64], _c1_sstack_top[1];
void fm1_c1_entry(void) {}

static int fails, outs;                             /* outs: times core 1 was let out of hold */
#define CK(ok, what) do { printf("yei c1bar: %-86s %s\n", what, (ok) ? "ok" : "FAIL"); fails += !(ok); } while (0)

static void *timer4(void *x)
{
    struct timespec ts;
    for (;;) {
        clock_gettime(CLOCK_MONOTONIC, &ts);
        FM1_C1_T4 = (uint32_t)(((uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec) * 24u / 1000u);
    }
    return x;
}
static void *core1(void *x)
{
    while ((FM1_C1_CON & 0xAu) != 0x8u)             /* enabled, not held */
        ;
    __atomic_add_fetch(&outs, 1, __ATOMIC_SEQ_CST);
    fm1_c1_main();
    return x;
}
static volatile uint32_t did, stuck = 1;
static void job(uint32_t a) { did = a; }
static void job_mark(uint32_t a) { did = a; fm1_cpu1_mark(); }
static void job_lost(uint32_t a) { (void)a; while (stuck) ; }

/* one run from a reset to the next, in a process of its own (core 1's thread cannot be stopped): bar in and out by a
 * shared page, as .noinit; how: 0 plays, 1 a wrong job, 2 a lost one, 3 and 4 the same waiting for the mark
 * (the voices' part of a job with the effects), 5 a job whose mark comes. -> start's result, gave_up, times out of hold */
typedef struct { uint32_t bar[2]; int start, why, outs, on, ran, wait, stack; } run_t;
static run_t *S;
static void boot(int how)
{
    pid_t pid = fork();
    if (pid) {
        waitpid(pid, 0, 0);
        return;
    }
    pthread_t a, b;
    memcpy(&fm1_c1_bar, S->bar, sizeof S->bar);
    FM1_C1_CON = 0x2u;
    pthread_create(&a, 0, timer4, 0);
    pthread_create(&b, 0, core1, 0);
    while (!FM1_C1_T4)
        ;
    S->start = fm1_cpu1_start();
    S->ran = fm1_cpu1_run(job, 77u);
    S->wait = S->ran ? fm1_cpu1_wait() : 9;
    S->ran = S->ran && did == 77u;
    if ((how == 1 || how == 3) && fm1_c1_on) {
        fm1_c1_mb.fn = job;                         /* a check word that does not fit the job */
        fm1_c1_mb.arg = 5u;
        fm1_c1_mb.check = 1u;
        fm1_c1_mb.job++;
        S->wait = how == 3 ? fm1_cpu1_wait_mark() : fm1_cpu1_wait();
    }
    if ((how == 2 || how == 4) && fm1_cpu1_run(job_lost, 0))
        S->wait = how == 4 ? fm1_cpu1_wait_mark() : fm1_cpu1_wait();
    if (how == 5 && fm1_cpu1_run(job_mark, 78u)) {
        S->wait = fm1_cpu1_wait_mark();
        S->ran = did == 78u;                        /* (before the job's end is waited for) */
        S->wait |= fm1_cpu1_wait();
    }
    S->why = fm1_c1_gave_up;
    S->on = fm1_c1_on;
    S->outs = outs;
    S->stack = (int)fm1_cpu1_stack_used();
    memcpy(S->bar, &fm1_c1_bar, sizeof S->bar);
    _exit(0);
}

static int page(uint32_t a)
{
    return mmap((void *)(uintptr_t)a, 0x1000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1,
                0) == (void *)(uintptr_t)a;
}
int main(void)
{
    if (!page(0x10000u) || !page(0x1EEE000u) || !page(0x1EEF000u) || !page(0x1C7F000u)) {
        printf("yei c1bar: the registers' pages cannot be mapped here: SKIPPED\n");
        return 2;
    }
    S = mmap(0, sizeof *S, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    S->bar[0] = 0x5A5A1234u, S->bar[1] = 1u;        /* power-on: whatever the RAM holds */
    boot(0);
    CK(S->start == 0 && S->on && S->ran && S->wait == 0 && !S->why && S->outs == 1, "power-on: it starts and does its job");
    CK(S->bar[0] == 0x5A5A1234u, "nothing barred while it answers");
    boot(2);
    CK(S->wait == -1 && !S->on && S->why == 2, "a job that does not come back: given up (2), held");
    boot(0);
    CK(S->start == -1 && !S->on && !S->ran && S->why == 3 && S->outs == 0, "a reset: not started, never let out of hold (3)");
    CK(S->stack == 0, "its stack reads 0 bytes used");
    boot(0);
    CK(S->start == -1 && S->why == 3 && S->outs == 0, "another reset: the same");
    S->bar[0] = S->bar[1] = 0;
    boot(1);
    CK(S->start == 0 && S->wait == -1 && !S->on && S->why == 1, "power-off and on: it starts; a job read wrong: given up (1)");
    boot(0);
    CK(S->start == -1 && S->why == 3 && S->outs == 0, "a reset: not started (3)");
    S->bar[1] = 0x31415u;
    boot(0);
    CK(S->start == 0 && S->on, "a bar whose word is not 1 is no bar");
    S->bar[0] = S->bar[1] = 0;
    boot(5);
    CK(S->start == 0 && S->on && S->ran && S->wait == 0 && !S->why && !S->bar[1], "a job in two parts: its mark, then its end; nothing barred");
    boot(4);
    CK(S->wait == -1 && !S->on && S->why == 2, "a mark that does not come: given up (2), held");
    boot(0);
    CK(S->start == -1 && S->why == 3 && S->outs == 0, "a reset: not started (3)");
    S->bar[0] = S->bar[1] = 0;
    boot(3);
    CK(S->start == 0 && S->wait == -1 && !S->on && S->why == 1, "power-off and on; a job read wrong, the mark waited for: given up (1)");
    boot(0);
    CK(S->start == -1 && S->why == 3 && S->outs == 0, "a reset: not started (3)");
    printf("yei c1bar: %s\n", fails ? "FAILED" : "all ok");
    return fails != 0;
}
