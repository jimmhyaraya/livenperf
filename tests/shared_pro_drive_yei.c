/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Prints the hashes of the J Edition's own J-PRO (tests/shared_pro_drive.h says how to build it, in the J Edition) */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main
#include "shared_pro_drive.h"
int main(void)
{
    uint32_t c;
    int32_t pk;
    host_tracks_init();
    for (c = 0; c < 200u; c++)
        printf("0x%08Xu,%s", pd_case(c, &pk), c % 8u == 7u ? "\n" : " ");
    return 0;
}
