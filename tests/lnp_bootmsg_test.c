/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7.2 (Jim on the SMK-37 Pro, 2026-12-28): a notice made at power-on is shown its whole time from the first
 * screen on, however long the splash was over it (UI_MS_TICKS=1, as the firmware is built). Before, the splash's time was
 * taken off it at the first screen. */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "editor_host.c"
int main(void)
{
    uint32_t t = 0, t0, want, bad = 0;
    harness_init();
    want = ui.msg_t * UI_TICK_MS;
    printf("bootmsg: \"%s\", %u ms\n", ui.msg, want);
    bad |= !want;
    fm1_ms += 3000u;                                     /* the splash */
    t0 = fm1_ms;
    while (ui.msg_t && t < 10000u)
        ui_frame(), t = fm1_ms - t0;
    bad |= t + 100u < want || t > want + 100u;
    printf("bootmsg: shown %u ms of %u: %s\n", t, want, bad ? "FAILED" : "ok");
    return (int)bad;
}
