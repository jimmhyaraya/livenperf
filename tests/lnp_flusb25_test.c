/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ARAMAR SpA */
/* LIVEnPERF 2.5 (QA S24-R1): hal/lnp_flash_usb.h on a modelled SIE: a host that takes one packet each ms, an erase of 17
 * and of 50 ms, a page of 2 ms. No frame of the host's without a packet, 44.1 frames a ms (48 at 48 kHz), the last frame
 * held; not recording: the USB never touched; a SIE that does not answer: given up, the erase not held. ASan + UBSan */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define FM1_INLINE static inline
#define FM1_TICKS_PER_US 24u
static uint32_t tk;                                    /* TIMER4 */
#define FM1_T4_CNT (tk)
static uint32_t dead, touched, idx, csr, done, data, cnt, frames, last_ok = 1, host_n, host_miss, host_t, hold_bad;
static uint32_t *txp, buf[49];
static uint32_t fm1_usb_sie_on(void) { touched++; return 1; }
static void fm1_usb_sie_wr_start(uint32_t r, uint32_t v)
{
    tk += 24u, done = !dead;
    if (r == 14u) idx = v;
    if (r == 17u) { if (idx != 4u) last_ok = 0; csr = v; }
}
static void fm1_usb_sie_rd_start(uint32_t r) { tk += 24u, done = !dead; data = r == 17u && idx == 4u ? csr : 0xFFu; }
static uint32_t fm1_usb_sie_done(void) { tk += 2u; return done; }
static uint32_t fm1_usb_sie_data(void) { return data; }
static void fm1_usb_ep4_send(void *p, uint32_t n) { if (csr & 1u) last_ok = 0; txp = p, cnt = n; }
#include "../firmware/hal/lnp_flash_usb.h"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
static void wait_ms(uint32_t ms, uint32_t hold)         /* the flash's wait loop, the host beside it */
{
    uint32_t t0 = tk, i;
    host_t = tk;
    while (tk - t0 < ms * 24000u) {
        fl_usb_keep();
        tk += 5u * 24u;                                /* (the status read) */
        if (tk - host_t >= 24000u) {
            host_t += 24000u, host_n++;
            if (!(csr & 1u)) {
                host_miss++;
            } else {
                for (i = 0; i < cnt / 4u; i++)
                    hold_bad += txp[i] != hold;
                frames += cnt / 4u, csr = 0;
            }
        }
    }
}
static void begin(uint32_t hold, int r48)
{
    memset(&fl_usb, 0, sizeof fl_usb);
    fl_usb.buf = buf, fl_usb.hold = hold, fl_usb.frames = r48 ? 48u : 44u, fl_usb.step = r48 ? 0u : 100u, fl_usb.on = 1;
    csr = 0, frames = host_n = host_miss = hold_bad = 0, last_ok = 1, touched = 0;
}
int main(void)
{
    uint32_t t0;
    tk = 0xFFFFFFFFu - 24000u * 5u;                    /* (the counter wraps in the first erase) */
    begin(0x00030002u, 0), wait_ms(17, 0x00030002u);
    CHECK(host_n >= 16u && !host_miss && !hold_bad && last_ok, "17 ms: %u frames of the host's, %u empty", host_n, host_miss);
    begin(7u, 0), wait_ms(50, 7u);
    CHECK(!host_miss && !hold_bad && frames >= host_n * 441u / 10u - 1u && frames <= host_n * 441u / 10u + 1u,
          "50 ms: 44.1 a ms (%u in %u)", frames, host_n);
    begin(7u, 1), wait_ms(50, 7u);
    CHECK(!host_miss && frames == host_n * 48u, "48 kHz: %u in %u", frames, host_n);
    begin(7u, 0), wait_ms(2, 7u);
    CHECK(!host_miss, "a page");
    begin(7u, 0), fl_usb.on = 0, wait_ms(17, 7u);
    CHECK(!touched && host_miss == host_n, "not recording: the USB not touched");
    begin(7u, 0), dead = 1, t0 = tk, fl_usb_keep(), fl_usb_keep();
    CHECK(!fl_usb.on && tk - t0 < 24000u, "a dead SIE: given up in %u us", (tk - t0) / 24u);
    printf("lnp_flusb25: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
