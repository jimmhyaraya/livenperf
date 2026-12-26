/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.6: FM6_EXP2 (J-DX7, J-8, J-OBX' octaves) and JU8_SATF (J-8's filter) in RAM, rebuilt at boot to the bit, for
 * ~7 KB of flash (JE_TAB_RAM 1: tools/build.py, the keyboards' builds). Every other build (the host tests, the emulator,
 * the VIBE) keeps them constant; tests/tab_ram_test.c compares both. Before the first block of audio */
#include "tab_ram.h"
UI_SMALL static void tab_ram_make(uint32_t *ex, int32_t (*sat)[2])
{
    uint32_t i;
    int32_t v = TR_SAT_V0, s = TR_SAT_S0;
    for (i = 0; i < 1024u; i++) {
        uint64_t a = TR_EXP_A[i >> 5], b = TR_EXP_B[i & 31u];
        ex[i] = (uint32_t)((a + b + (((uint64_t)(uint32_t)(a >> 8) * (uint32_t)(b >> 3)) >> 29) + 512u) >> 10);
    }
    TR_EXP_FIX(ex);
    ex[1024] = 1u << 30;
    for (i = 0; i < 512u; i++) {
        sat[i][0] = v, sat[i][1] = s;
        v += s;
        if (i < 255u)
            s += TR_SAT_D[i];
        else if (i > 255u && i < 511u)
            s -= TR_SAT_D[510u - i];
    }
}
