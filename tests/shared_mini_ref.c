/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Prints the hashes of shared_mini_test.c (law 1) and shared_mini_old_test.c (0 and 2) from the J Edition's own sources. In
 * its yei/ of 4d823bf6 (0.6.5):  gcc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o ref <here>/tests/shared_mini_ref.c -lm */
#define main hostsim_main
#include <hostsim.c>                 /* (that tree's: -Itests) */
#undef main
#define DRIVE_YEI
#define SETO3(p, x) ((p)[MINI_O3] = (int16_t)((x) + 1 > 0 ? (x) + 1 : 0))
#define SETTRK(p, x) ((p)[MINI_TRK] = (int16_t)((x) + 1 > 0 ? (x) + 1 : 0))
#define SETLAW(p, x) ((p)[MINI_LAW] = (int16_t)(x))
#define MINI_PW P_ED_FX
#define MINI_CUT P_E5
#define MINI_EMPH P_E6
#define DRIVE_ON ladder_note_on
#define DRIVE_RENDER ladder_render
#include "shared_mini_drive.h"
int main(void)
{
    uint32_t k, law;
    for (law = 0; law < 3u; law++)
        for (printf("law %u\n", (unsigned)law), k = 0; k < NCASE; k++)
            printf("%s0x%08xu,%s", k % 6u ? "" : "    ", (unsigned)voice_hash(k, law), k % 6u == 5u ? "\n" : " ");
    return 0;
}
