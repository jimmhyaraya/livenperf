/* SPDX-License-Identifier: GPL-3.0-only */
/* The end of an erase or a page program (fm1_flash.h), after felucca-bsp's chip/fm1_flash_wait.h (hugelton/felucca-bsp,
 * Nov 2026; written again here). The includer supplies RAMINL, fl_rdsr(cmd), T4_CNT (24 MHz, free-running) and
 * fl_reset_busy() (does not return). Its host test: tests/flash_wait_test.c.
 *
 * Before (SLOOP 2.8.5, Felucca up to 1.8): a part still busy at the bound (500 ms erase, 10 ms program) gave -4 and the
 * driver turned the XIP back on while the part was still erasing or programming; a NOR part answers no read then, so the
 * next code fetched from the flash was garbage. A slower part (the UC25HQ80 is reported slower) now finishes first:
 *   busy clear within `normal` us: 0; later but before `extended`: -4 (the same code as before, the write did end);
 *   still busy at `extended`: fl_reset_busy() (the part reset, then the chip): never back to the XIP while busy.
 * issued: T4_CNT read before the command went out; *took gets the microseconds to the read that saw it clear. */
#pragma once
#define FL_ERR_LATE_READY (-4)
#ifndef FL_WAIT_IDLE                /* LIVEnPERF 1.4.2: the includer's work while the part is busy (felucca.c: the LEDs' */
#define FL_WAIT_IDLE() ((void)0)    /* scan); RAM-resident, as the loop: registers and RAM only */
#endif
RAMINL int fl_wait_issued(uint32_t issued, uint32_t normal, uint32_t extended, uint32_t *took_us)
{
    for (;;) {
        uint32_t status, dt;
        FL_WAIT_IDLE();
        status = fl_rdsr(0x05), dt = (T4_CNT - issued) / 24u;
        if (!(status & 1u)) {
            *took_us = dt;
            return dt <= normal ? 0 : FL_ERR_LATE_READY;
        }
        if (dt >= extended)
            fl_reset_busy();
    }
}
