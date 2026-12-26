/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.7: FREEZE's reverb lines and diffusers halved a piece a block (punch.c freeze_half): the same sound, bit for bit, as all
 * at once. Built twice: with -DFRZ_STEP=100000u it prints the output's hash and how many samples it halved in its worst
 * block; the other takes both: the hash the same, the work of a block a fifth at most. A chord with the reverb full, FREEZE
 * held and let go at every distance (a block, less than the lines take, long), its key again at once */
#include <stdio.h>
#include <stdlib.h>
#include "editor_host.c"
static uint32_t left(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NELEM(frz_left); i++)
        n += frz_left[i];
    return n;
}
int main(int argc, char **argv)
{
    static const uint8_t N[] = {48, 55, 60, 64, 67, 72};
    static const uint16_t HOLD[] = {1, 2, 5, 13, 22, 40, 43, 44, 60, 300, 900}, GAP[] = {1, 2, 9, 30, 200};
    static int32_t o[2 * CTL];
    uint32_t i, h, g, b, hash = 2166136261u, worst = 0, froze = 0, loud = 0;
    harness_init();
    song.sel = 0;
    host_preset(&trk[0], ENGI_POLYMOD, 8);
    trk[0].p[P_REV] = 127;
    for (h = 0; h < NELEM(HOLD); h++)
        for (g = 0; g < NELEM(GAP); g++) {
            for (i = 0; i < NELEM(N); i++)
                if (!((h + g) & 1u))
                    trk_note_on(&trk[0], N[i] + g, 100);
                else
                    trk_note_off(&trk[0], N[i] + g - 1u);
            for (b = 0; b < (uint32_t)HOLD[h] + GAP[g] + 40u; b++) {
                uint32_t was = rev_frz, l0 = left(), l1;
                punch.req = b < HOLD[h] ? PX_FREEZE : -1;
                mix_block(o, CTL);
                l1 = left();
                if (rev_frz && !was)
                    froze++, l0 += (sizeof rev_line + sizeof rev_ap) / 2u;
                if (l0 - l1 > worst)
                    worst = l0 - l1;
                for (i = 0; i < 2u * CTL; i++)
                    hash = (hash ^ (uint32_t)o[i]) * 16777619u;
                loud += rev_frz && (rev_l[5] > 100 || rev_l[5] < -100);   /* (something held) */
            }
        }
    if (argc < 3) {
        printf("%u %u\n", hash, worst);
        return 0;
    }
    i = hash == (uint32_t)strtoul(argv[1], 0, 10) && worst * 5u <= (uint32_t)strtoul(argv[2], 0, 10) && froze > 20u && loud > 1000u;
    printf("FREEZE %u times: %s; at most %u samples halved in a block (%s at once): %s\n", froze,
           hash == (uint32_t)strtoul(argv[1], 0, 10) ? "the same sound" : "ANOTHER SOUND", worst, argv[2], i ? "PASS" : "FAIL");
    return !i;
}
