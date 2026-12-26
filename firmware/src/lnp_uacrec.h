/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.7: the computer starts to record while the part plays near the limit (DevOps on the Pro: 2 late halves in 20
 * starts at the heaviest load; 2.6.2 none in 40). The copy for the USB takes about 6 % of a half and began at once, with the
 * voices still under the 92 % of a keyboard that is not recorded. Now the limit is the recording's (85 %, audio.c
 * SHED_NOW: uac.rec) from the moment the host takes our packets, and the copy starts once two halves in a row have been
 * under it: 12 ms on a normal load, longer only while voices are being taken away, REC_MAX halves (93 ms) at most. Until
 * then the host gets silence, as it always did before the ring is primed.
 * In place of uac_render_start in the audio ISR, at the end of the image (app.ld .lnp_tail): nothing of the audio moves.
 * audio.c includes it after shed_over; tests/uac_test.c alone */
#ifndef LNP_TAIL
#define LNP_TAIL section(".lnp_tail")
#endif
#define REC_MIN 3u                             /* the halves that start before the copy: two rendered under the new limit */
#define REC_MAX 17u
static __attribute__((noinline, LNP_TAIL)) void uac_rec_start(void)   /* audio ISR, before a half renders */
{
    uint32_t on = uac.alt && usb.config && uac.flowing, k = uac.rec_n;
    uac.rec = (uint8_t)on;
    if (!on)
        k = 0;
    else if (k < REC_MAX)
        k = ++k >= REC_MIN && !(shed_over & 3u) ? REC_MAX : k;
    uac.rec_n = (uint8_t)k;
    if (on && k < REC_MAX) {
        uac.feed = 0;
        uac.go = 0;                             /* (silence packets) */
        return;
    }
    uac_render_start();
}
