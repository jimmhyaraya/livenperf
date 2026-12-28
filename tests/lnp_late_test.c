/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.7.2 (the J Edition's, 2026-12-27): a half buffer rendered past its deadline does not cost the next one too.
 * The real audio interrupt (firmware/src/audio.c fm1_alnk0_irq) on a simulated DMA and clock: the DMA goes from half to
 * half every HALF_US, sets the pending bit at each, and the interrupt's ack clears it, a later half's with it (the
 * hardware's one bit). Counted: the halves the DMA plays that nobody rendered since the last time (a click).
 *   1. halves within their time: none late, none lost
 *   2. one of 130 % now and then: late, none lost (before: the next one was lost each time)
 *   3. two of 160 % in a row: the interrupt lets go (the main loop has its turn), it never stays for ever
 * cc -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o build/host/lnp_late_test tests/lnp_late_test.c -lm */
#include "editor_host.c"
#define FM1_AUDIO_HALF 0x80u
static uint32_t clk, dma_n, pend, rendered[2], lost, cost_us, in_irq;
#define HALF_US (HALF_FRAMES * 1000000u / FS)
static void adv(uint32_t us)                             /* time goes on: the DMA at each half's end starts the other */
{
    uint32_t e = clk + us;
    while ((dma_n + 1u) * HALF_US <= e) {
        dma_n++, pend = 1;
        lost += !rendered[dma_n & 1u];                   /* (it starts one that was not rendered again) */
        rendered[(dma_n ^ 1u) & 1u] = 0;                 /* (the one it leaves is old now) */
    }
    clk = e;
}
#define fm1_ticks() (clk * FM1_TICKS_PER_US)
static uint8_t fm1_audio_pending(void) { return pend ? FM1_AUDIO_HALF : 0; }
static void fm1_audio_ack_aux(uint8_t p) { (void)p; }
static uint32_t fm1_audio_free_half(void) { return (dma_n & 1u) ^ 1u; }
static void fm1_audio_ack_half(void) { pend = 0; }
static void fm1_audio_init(int32_t *b, uint32_t n, void (*isr)(void), uint32_t p) { (void)b, (void)n, (void)isr, (void)p; }
void isr_alnk0(void) {}
static uint32_t wblk, whalf, wn, ev, ek, epct;
static void late_block(int32_t *o, uint32_t n)           /* a block's cost, in the half it was begun for */
{
    memset(o, 0, 8u * n);
    if (!wblk)
        cost_us = HALF_US * (ev && wn % ev < ek ? epct : 60u) / 100u, wn++, whalf = fm1_audio_free_half(), rendered[whalf] = 1;   /* (begun in time, or within it: in place before the DMA reads on) */
    adv(cost_us / (HALF_FRAMES / CTL));
    wblk = (wblk + 1u) % (HALF_FRAMES / CTL);
}
#undef FELUCCA_CPU1
#define FELUCCA_CPU1 0
#undef FELUCCA_UAC
#define FELUCCA_UAC 0
#define felucca_dbg lt_dbg
#define mix_block late_block
#define audio_silence lt_silence
#define audio_quiet lt_quiet
#include "../firmware/src/audio.c"
static int lt_quiet(void) { return 1; }

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_late: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)
static uint32_t run(uint32_t n, uint32_t every, uint32_t k, uint32_t pct)
{   /* n turns of the interrupt; the halves: k in a row of pct % every so many, the others 60 % */
    uint32_t i, most = 0;
    clk = dma_n = pend = lost = wblk = wn = 0, ev = every, ek = k, epct = pct, rendered[0] = rendered[1] = 1;
    memset(&felucca_dbg, 0, sizeof felucca_dbg);
    for (i = 0; i < n; i++) {
        uint32_t t;
        while (!pend)
            adv(1);
        t = clk;
        fm1_alnk0_irq();
        most = clk - t > most ? clk - t : most;
    }
    return most;
}
int main(void)
{
    uint32_t most;
    harness_init();
    run(400, 0, 0, 0);
    CHECK(!felucca_dbg.late && !lost, "in time: %u late, %u lost", (unsigned)felucca_dbg.late, (unsigned)lost);
    run(400, 10, 1, 130);
    CHECK(felucca_dbg.late >= 40u && !lost, "one of 130 %% each ten: %u late, %u lost", (unsigned)felucca_dbg.late, (unsigned)lost);
    most = run(400, 10, 2, 160);
    CHECK(most <= 4u * HALF_US && !felucca_dbg.in_audio, "two of 160 %% in a row: the interrupt ends (%u us)", (unsigned)most);
    most = run(50, 1, 1, 300);
    CHECK(most <= 7u * HALF_US, "never in time: it lets go each time (%u us of %u)", (unsigned)most, (unsigned)HALF_US);
    printf(fails ? "lnp_late: FAILED\n" : "lnp_late: ok\n");
    return fails != 0;
}
