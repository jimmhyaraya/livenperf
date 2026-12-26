/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 1.4.2: the LEDs' scan from the flash's wait loop (src/felucca.c includes it, before fm1_flash.h; hal/ because
 * it drives registers: build.py keeps every register access in hal/) */
#pragma once
/* LIVEnPERF 1.4.2 (Jim: the lights blinked at every save): the LEDs are multiplexed from the 10 kHz tick (fm1_input_tick,
 * one column or one step each 100 us); an erase stops the interrupts ~50 ms, so one column or one group stayed lit and
 * the rest went dark. The scan goes on from the flash's wait loop (fm1_flash_wait.h FL_WAIT_IDLE), the same steps
 * without the keys: inlined into the RAM code, so registers and RAM only (no call, no table in the flash: build.py
 * checks .ram_text for calls). The tick takes over where it left off */
static uint8_t fl_leds_ready;                       /* main.c, after fm1_input_init: the erases of before (persist_boot,
                                                     * ota_boot_cleanup) leave the LEDs alone (Auditor M2) */
#if BOARD_SMK37
FM1_INLINE void fl_leds_keep(void)
{
    static uint32_t t, w;
    uint32_t col, next, now = FM1_T4_CNT;
    if (!fl_leds_ready || now - t < 100u * FM1_TICKS_PER_US)
        return;
    t = now;
    col = smk_col;
    if (col == 0u)
        smk__common(smk_grp);
    smk__latch();                                   /* the word shifted the step before */
    next = (col + 1u) & 15u;
    smk_col = (uint8_t)next;
    if (next == 0u)
        smk_grp = (uint8_t)(smk_grp ^ 1u);          /* (smk__leds' turn, the words as they were) */
    w = SMK_COLW(next) & (next < smk_glow ? smk_ledg[smk_grp] : next < smk_mid ? smk_ledm[smk_grp] : smk_ledw[smk_grp]) &
        smk_muxw;
    SMK_SPI2_CON |= 0x4000u;
    SMK_SPI2_ADR = (uint32_t)(uintptr_t)&w;
    SMK_SPI2_CNT = 4u;
}
#else
FM1_INLINE void fl_led_lines(uint32_t m)            /* fm1__led_lines without its tables: bits 1..4 = PA9 PA10 PH6 PH9 */
{
    uint32_t a = FM1_PR(FM1_PA, FM1_OUT) & ~(3u << 9), h = FM1_PR(FM1_PH, FM1_OUT) & ~(1u << 6 | 1u << 9);
    FM1_PR(FM1_PA, FM1_OUT) = a | (m >> 1 & 1u) << 9 | (m >> 2 & 1u) << 10;
    FM1_PR(FM1_PH, FM1_OUT) = h | (m >> 3 & 1u) << 6 | (m >> 4 & 1u) << 9;
}
FM1_INLINE void fl_leds_keep(void)
{
    static uint32_t t;
    uint32_t p, n, w, i, lit, dim, now = FM1_T4_CNT;
    if (!fl_leds_ready || now - t < 100u * FM1_TICKS_PER_US)
        return;
    t = now;
    p = fm1__tick_col;
    n = p + 1u == FM1_NCOL ? 0u : p + 1u;
    w = 0xFFFFu ^ (1u << n) ^ (n < 2u ? 1u << (11u + n) : 0u);
    fl_led_lines(0);
    for (i = 0; i < 16u; i++) {                     /* fm1__sr_word: PA4 data, PA3 clock, PA1 latch */
        if (w & (0x8000u >> i))
            FM1_PR(FM1_PA, FM1_OUT) |= 1u << 4;
        else
            FM1_PR(FM1_PA, FM1_OUT) &= ~(1u << 4);
        FM1_PR(FM1_PA, FM1_OUT) |= 1u << 3;
        FM1_PR(FM1_PA, FM1_OUT) &= ~(1u << 3);
    }
    FM1_PR(FM1_PA, FM1_OUT) |= 1u << 1;
    FM1_PR(FM1_PA, FM1_OUT) &= ~(1u << 1);
    lit = fm1_led[n];
    dim = (fm1_led_dim[n] | (fm1_led_bg_ns ? fm1_led_bg[n] : 0u)) & ~lit;
    if (dim) {                                      /* the glow and the backlight: one short pulse (FM1_GLOW_NS) */
        fl_led_lines(lit | dim);
        while (FM1_T4_CNT - now < FM1__NS_T(FM1_GLOW_NS))
            ;
    }
    fl_led_lines(lit);
    fm1__tick_col = (uint8_t)n;
}
#endif
