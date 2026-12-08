/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF hardware tests, the LNP_TEST=1 build only (felucca.c, after lcd.c; never a release: tools/build.py names
 * it felucca-X.Y-test.fwsc). What has to come before the rest of the unit:
 *   - the screen's hash (lnp_dhash.h) on every lcd_blit / lcd_fill from here on;
 *   - the watchdog: TEST sub 8 stops its feeding 100 ms after the reply (lnp_t_wdt), to see a reset by it.
 * The commands themselves: lnp_test.c (lnp.c); st_save counted and capped: felucca.c, after storage.c. */
#define LNP_TEST_H
static volatile uint32_t fm1_ms;                         /* (core.h's, after: a tentative definition, the same) */
#include "lnp_dhash.h"
__attribute__((noinline)) static void lnp_t_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    lnp_dh_prim(1u, x, y, w, h, px, 0);
    lcd_blit(x, y, w, h, px);
}
__attribute__((noinline)) static void lnp_t_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    lnp_dh_prim(2u, x, y, w, h, 0, c);
    lcd_fill(x, y, w, h, c);
}
#define lcd_blit lnp_t_blit
#define lcd_fill lnp_t_fill
static uint32_t lnp_t_wdt;                               /* (0: fed; else the ms from which it is not) */
__attribute__((noinline)) static void lnp_t_wdt_feed(void)   /* (0.9: one copy, the FM-1's room) */
{
    if (!lnp_t_wdt || (int32_t)(fm1_ms - lnp_t_wdt) < 0)
        fm1_wdt_feed();
}
#define fm1_wdt_feed lnp_t_wdt_feed
