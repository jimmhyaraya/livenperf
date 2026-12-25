/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.0 (DevOps on the Elite: SysEx frames lost while idle on STAGE, the main loop held ~117 ms): the stage at
 * rest, USB powered (the battery's bars stepping every 0.6 s), the hint turning every 4 s, a tip moving, sends only
 * their strips, never the whole screen; and what the strips leave on the screen is what a whole redraw draws.
 *   lnp_stage_strip_test          (FM-1; -DBOARD_SMK37=1 the SMK-37's) */
#define LNP_ATUN 1
#define LNP_NO_CALIB 1
#include "editor_host.c"
#include <string.h>

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_stage_strip_test: FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); \
                           printf("\n"); fails++; } } while (0)
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static uint16_t shot[240 * 240];

static void same_as_whole(const char *when)               /* the screen now, then drawn whole: the same pixels */
{
    uint32_t i, d = 0;
    memcpy(shot, screen, sizeof shot);
    ui.force = 1;
    ui_draw();
    for (i = 0; i < 240u * 240u; i++)
        d += shot[i] != screen[i];
    CHECK(!d, "%s: %u pixels differ from the whole screen drawn", when, d);
}

/* simulated seconds on STAGE untouched: the largest transfer of a frame, the frames that sent the whole screen */
static void idle(uint32_t secs, uint32_t *maxpx, uint32_t *whole, uint32_t *strips)
{
    uint32_t t0 = fm1_ms;
    *maxpx = *whole = *strips = 0;
    while (fm1_ms - t0 < secs * 1000u) {
        host_blit_px = 0;
        frames(1);
        if (host_blit_px > *maxpx)
            *maxpx = host_blit_px;
        *whole += host_blit_px >= 240u * 120u;
        *strips += host_blit_px && host_blit_px < 240u * 120u;
    }
}

int main(void)
{
    uint32_t mx, wh, st, b0;
    harness_init();
    frames(10);
    lnp_gd = 0;                                          /* (the SMK's first-run GUIDE: over every page) */
    lnp_stage = 1, ui.home = 0, ui.menu = 0;
    lnp_tips = 0;                                        /* 1. no tips: the battery and the hint's turns only */
    ui.force = 1;
    frames(6);
    ui.msg_t = 0;
    frames(160);                                         /* (past the start's settling, ~1.5 s: once) */
    idle(30, &mx, &wh, &st);
    printf("lnp_stage_strip_test: 1. 30 s on STAGE, USB on: %u whole screens, %u strips, at most %u px a frame\n", wh, st, mx);
    CHECK(usb.config && wh == 0u, "the whole screen sent %u times at rest", wh);
    CHECK(st >= 40u, "the battery's bars not redrawn (%u strips in 30 s)", st);
    CHECK(mx <= 240u * 40u, "a frame sent %u px", mx);          /* (the battery's and the hint's strips at once) */
    same_as_whole("after the battery's and the hint's strips");
    b0 = (uint32_t)batt_shown();
    fm1_ms += 600;
    frames(1);
    CHECK((uint32_t)batt_shown() != b0, "the battery's bars did not step");
    same_as_whole("right after a battery step");
#if !LNP_TIPS_OFF
    lnp_tips = 1;                                        /* 2. the tips on: one comes after the time at rest, wide ones move */
    lnp_set.rsv[2] &= (uint8_t)~LNP_R2_ALLS;             /* (not a unit as new: its one tip held, LNP_TIP_ALLS, the turns) */
    lnp_tip_t = fm1_ms;
    ui.force = 1;
    frames(2);
    idle(120, &mx, &wh, &st);
    printf("lnp_stage_strip_test: 2. 120 s with tips: %u whole screens, %u strips, at most %u px a frame\n", wh, st, mx);
    CHECK(wh <= 40u, "%u whole screens in 120 s with tips (a tip moving: its band only)", wh);
    same_as_whole("with a tip");
    {   /* (QA BF2-01; 2.2, UX 11: the bulb's band gone, the tips in the footer, a window x 8 .. 232) every tip, at rest
         * and moved to its end: its text inside the window, never past it; a moved one ends near it (its last letter
         * seen) */
        uint32_t i, x, y, r, l, nt = sizeof LNP_TIPS / sizeof LNP_TIPS[0];
        uint16_t col = C_DIM;
        for (i = 0; i < nt; i++) {
            uint32_t ph;
            for (ph = 0; ph < 2u; ph++) {
                lnp_tip_on = 1, lnp_tip_i = (uint8_t)i, lnp_tip_t = fm1_ms - (ph ? 7000u : 0u);
                ui.force = 1;
                ui_draw();
                CHECK(lnp_tip_i == i, "tip %u: another one shown", i);
                for (r = 0, l = 240, y = LNP_SY_HELP; y < LNP_SY_HELP + 16u; y++)
                    for (x = 0; x < 240u; x++)
                        if (screen[y * 240u + x] == col || screen[y * 240u + x] == swap16(col)) {
                            r = x > r ? x : r;
                            l = x < l ? x : l;
                        }
                CHECK(r < 232u && l >= 8u, "tip %u \"%s\"%s: its text at x %u .. %u (the window 8 .. 232)", i,
                      lnp_bw(LNP_TIPS[i]), ph ? " moved" : "", l, r);
                if (ph && text_w(&FONT_S, lnp_bw(LNP_TIPS[i])) > 224u)
                    CHECK(r >= 220u, "tip %u moved: its end not seen (rightmost x %u)", i, r);
                CHECK(ph || !BOARD_SMK37 || text_w(&FONT_S, lnp_bw(LNP_TIPS[i])) <= 224u, "SMK-37 tip %u \"%s\": %u px, wider "
                      "than the footer's 224 (2.1, UX: whole, never moving)", i, lnp_bw(LNP_TIPS[i]),
                      (unsigned)text_w(&FONT_S, lnp_bw(LNP_TIPS[i])));
                CHECK(ph || strlen(lnp_bw(LNP_TIPS[i])) <= 30u, "tip %u \"%s\": past 30 letters (the window moves "
                      "28 of them, tb 40)", i, lnp_bw(LNP_TIPS[i]));
            }
        }
    }
    lnp_tips = 0;
#endif
    usb.config = 0;                                      /* 3. on the battery: the bars stand still */
    ui.force = 1;
    frames(2);
    idle(10, &mx, &wh, &st);
    CHECK(wh == 0u, "on the battery: %u whole screens", wh);
    same_as_whole("on the battery");
    printf("lnp_stage_strip_test: %s (%d failed)\n", fails ? "FAILED" : "OK", fails);
    return fails != 0;
}
