/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.6: the tables the keyboards rebuild in RAM at boot (tab_ram.c) are the constant ones, to the bit */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "felucca_tables.h"
#include "../shared/engines/je_j8_tables.h"
#define UI_SMALL
#include "../firmware/src/tab_ram.c"
int main(void)
{
    static uint32_t e[1025];
    static int32_t s[512][2];
    int bad;
    tab_ram_make(e, s);
    bad = memcmp(e, FM6_EXP2, sizeof e) != 0 || memcmp(s, JU8_SATF, sizeof s) != 0;
    printf("tab_ram: %s\n", bad ? "FAIL, not the constant tables" : "ok");
    return bad;
}
