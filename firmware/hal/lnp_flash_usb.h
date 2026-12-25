/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ARAMAR SpA */
/* LIVEnPERF 2.5 (QA S24-R1; DevOps on the Elite, 2026-12-22): the USB audio stream kept going from the flash's wait loop
 * (src/felucca.c FL_WAIT_IDLE, as lnp_flash_leds.h). An erase stops the interrupts ~17 ms (Elite) to ~50 ms, so no packet
 * is queued and a Mac, 17 of its frames empty, recorded 220 to 275 ms of silence before it took the stream up again, the
 * note going on underneath. Here a packet goes out as soon as the last has gone, the last frame held (src/usb.c
 * uac_packet's underrun: no step); the ring is not touched, its music goes on after it.
 * Inlined into the RAM code: registers and RAM only, no call, no table in the flash (tools/build.py checks .ram_text). The
 * SIE is the TIMER5 interrupt's (usb_poll, uac_service): with the interrupts off nobody else is in the middle of it, and
 * those two set INDEX before every use. */
#pragma once
typedef struct {
    uint32_t *buf;                                  /* EP4's packet (src/usb.c ep4tx), free once TxPktRdy is clear */
    uint32_t hold, frames, acc, step;               /* the frame held; frames a ms: `frames`, one more each time acc >= 1000 */
    uint32_t t, sent;                               /* TIMER4 at the last look; the packets sent */
    volatile uint32_t on;                           /* set before a write while a computer records, 0 after */
} fl_usb_t;
static fl_usb_t fl_usb;
FM1_INLINE uint32_t fl_sie_end(void)                /* the SIE's access done; 0: it does not answer */
{
    uint32_t n = 2000u;
    while (!fm1_usb_sie_done())
        if (!--n)
            return 0;
    return 1u;
}
FM1_INLINE void fl_usb_keep(void)
{
    volatile uint32_t *d;                           /* (volatile: the loop never becomes a call to memset) */
    uint32_t now, n, i;
    if (!fl_usb.on)
        return;
    now = FM1_T4_CNT;
    if (now - fl_usb.t < 250u * FM1_TICKS_PER_US)   /* (4 looks a ms, the host takes one packet) */
        return;
    fl_usb.t = now;
    if (!fm1_usb_sie_on())
        return;
    fm1_usb_sie_wr_start(14u, 4u);                  /* INDEX = EP4 */
    if (!fl_sie_end())
        goto dead;
    fm1_usb_sie_rd_start(17u);                      /* TXCSR1 */
    if (!fl_sie_end())
        goto dead;
    if (fm1_usb_sie_data() & 1u)                    /* still queued */
        return;
    n = fl_usb.frames;
    fl_usb.acc += fl_usb.step;
    if (fl_usb.acc >= 1000u)
        fl_usb.acc -= 1000u, n++;
    d = fl_usb.buf;
    for (i = 0; i < n; i++)
        d[i] = fl_usb.hold;
    fm1_usb_ep4_send(fl_usb.buf, n * 4u);
    fm1_usb_sie_wr_start(17u, 1u);                  /* TxPktRdy */
    if (!fl_sie_end())
        goto dead;
    fl_usb.sent++;
    return;
dead:
    fl_usb.on = 0;                                  /* (usb.c's own count finds it dead later) */
}
