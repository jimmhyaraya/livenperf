/* SPDX-License-Identifier: GPL-3.0-only */
/* hal/fm1_flash_wait.h on a modelled part (DevOps P4, from felucca-bsp): the busy bit clears after `busy_us`; the clock
 * moves 7 us per status read. A part done in time: 0; done late: -4 (and only once it is done); a part never done: the
 * reset at the extended bound, never a return while busy. */
#include <stdint.h>
#include <stdio.h>
#include <setjmp.h>
#define RAMINL static inline
static uint32_t now_ticks, busy_us, reads, resets;
static jmp_buf jb;
#define T4_CNT (now_ticks)
static uint8_t fl_rdsr(uint8_t cmd)
{
    (void)cmd;
    reads++;
    now_ticks += 7u * 24u;
    return now_ticks / 24u < busy_us ? 1u : 0u;
}
static void fl_reset_busy(void) { resets++; longjmp(jb, 1); }
#include "../firmware/hal/fm1_flash_wait.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("flash_wait: FAIL %s\n", m); fails++; } } while (0)
static int run(uint32_t busy, uint32_t normal, uint32_t ext, uint32_t *took)
{
    now_ticks = 1000u * 24u, busy_us = 1000u + busy, reads = 0;
    if (setjmp(jb))
        return 99;
    return fl_wait_issued(1000u * 24u, normal, ext, took);
}
int main(void)
{
    uint32_t took = 0;
    CHECK(run(300000u, 500000u, 2000000u, &took) == 0 && took >= 300000u && took < 300020u, "erase in 300 ms: 0");
    CHECK(run(900000u, 500000u, 2000000u, &took) == -4 && took >= 900000u && !resets, "erase in 900 ms: -4, once it is done");
    CHECK(run(5000000u, 500000u, 2000000u, &took) == 99 && resets == 1, "erase never done: the reset at 2 s");
    CHECK(run(2000u, 10000u, 50000u, &took) == 0, "program in 2 ms: 0");
    CHECK(run(30000u, 10000u, 50000u, &took) == -4 && resets == 1, "program in 30 ms: -4");
    now_ticks = 0xFFFFFFFFu - 24u * 100u, busy_us = 0;   /* (the counter wraps under it: the difference holds) */
    {
        uint32_t i = now_ticks;
        busy_us = 0;
        CHECK(!setjmp(jb) && fl_wait_issued(i, 500000u, 2000000u, &took) == 0 && took < 100u, "across the wrap: 0");
    }
    printf("flash_wait: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
