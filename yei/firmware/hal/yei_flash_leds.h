/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* (from LIVEnPERF 1.4.2, hal/lnp_flash_leds.h) The buttons' lights are scanned from the 10 kHz tick (smk_input.h
 * fm1_input_tick); an erase of the flash stops the interrupts for ~50 ms, so the word of that tick stayed: half the
 * lights dark and, since the courtesy lights, those of the other half at full if it was one of theirs. The scan goes on
 * from the flash's wait loop (fm1_flash.h FL_WAIT_IDLE), the same steps without the keys. Inlined into the RAM code:
 * registers and RAM only, no call. The tick takes over where it left off */
#pragma once
#if BOARD_SMK37
static uint8_t fl_leds_ready;                       /* main.c, after fm1_input_init: an erase before it leaves them alone */
FM1_INLINE void fl_leds_keep(void)
{
    static uint32_t t, w;
    uint32_t col = smk_col, next, now = FM1_T4_CNT;
    if (!fl_leds_ready || now - t < 100u * FM1_TICKS_PER_US)
        return;
    t = now;
    if (col == 0u)
        smk__common(smk_grp);
    smk__latch();                                   /* the word shifted the step before */
    next = (col + 1u) & 15u;
    smk_col = (uint8_t)next;
    if (next == 0u)
        smk_grp = (uint8_t)(smk_grp ^ 1u);          /* (smk__leds' turn, the words as they were) */
    w = SMK_COLW(next) & (next < smk_glow ? smk_ledg[smk_grp] : smk_ledw[smk_grp]) & smk_muxw;
    SMK_SPI2_CON |= 0x4000u;
    SMK_SPI2_ADR = (uint32_t)(uintptr_t)&w;
    SMK_SPI2_CNT = 4u;
}
#define FL_WAIT_IDLE() fl_leds_keep()
#endif
