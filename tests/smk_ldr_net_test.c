/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 1.4 (Jim 2026-12-13): the SMK-37's sample slot USR2 (0xEB000-0xFEFFF) lies over the stock USR resources
 * 0xF4000-0xFDFFF. The app may write there; the update loader (firmware/loader/loader.c: FL_LDR_NET, its own
 * FL_RANGE_OK) never: its allow-list and, independently, the RAM driver's net (FL_PROTECTED) refuse every USR sector.
 * Build with -DBOARD_SMK37=1 -Ifirmware/hal. */
#include <stdint.h>
#include <stdio.h>
#include "fm1_cc.h"
#if !BOARD_SMK37
#error "build with -DBOARD_SMK37=1"
#endif
#define FL_RANGE_OK(off, n) FL_LDR_RANGE_OK(off, n)   /* as loader.c */
#define FL_LDR_NET 1
#include "fm1_flash_map.h"

int main(void)
{
    uint32_t s, bad = 0, net = 0, ok_app = 1;
    for (s = FL_USRRES_LO; s < FL_USRRES_HI; s += 0x1000u) {
        bad += FL_GUARD(s, 0x1000u) || FL_GUARD(s + 0xF00u, 256u) || FL_LDR_RANGE_OK(s, 0x1000u);
        net += FL_PROTECTED(s, 0x1000u) && FL_PROTECTED(s + 0xF00u, 256u);   /* even with an allow-list that let it */
    }
    for (s = FL_APP_LO; s < FL_APP_HI; s += 0x1000u)
        ok_app &= FL_GUARD(s, 0x1000u);
    net += !FL_PROTECTED(0xBB000u, 0x5000u) && FL_PROTECTED(0xF3000u, 0x2000u) && FL_PROTECTED(0xFD000u, 0x2000u) &&
           !FL_PROTECTED(0xEB000u, 0x9000u) && !FL_PROTECTED(0xFE000u, 0x1000u);
    printf("smk loader net: the stock USR 0xF4000-0xFDFFF refused (allow-list %s, net %s), the app area allowed %s\n",
           bad ? "FAIL" : "ok", net == 11u ? "ok" : "FAIL", ok_app ? "ok" : "FAIL");
    return bad || net != 11u || !ok_app;
}
