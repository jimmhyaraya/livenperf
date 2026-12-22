/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.1 (Jim 2026-12-18): one word each, in the texts themselves: PRESET (was SOUND), BANK (was SONG), BANK LIST
 * (was SETLIST), B01 (was S01). GLO > SETUP NAMES (1.1, SONGS or BANKS said where drawn) is gone. lnp_names stays the
 * one place every text drawn goes through (gfx.c cv_text, text_w), as it is: the QA's probe (tests/qa show_test.c,
 * v20/nav_stage_test.c, run_smk.sh). The settings' side record (ui.c side_rec_t) and the editor's backup object 96
 * keep NAMES' 4 bytes: written as BANKS (the editor then says it the unit's way), an older record's read and left */
#include "lnp_lang.h"
#define LNG_ASIS 3                                      /* a text that starts with it: drawn as it is (ui_draw.c fit) */
static const char *lnp_names(const char *s)            /* (2.5) the loaded language's, where there is one (lnp_lang.h) */
{
    lng_hit = 0;
    if (*s == LNG_ASIS)
        return s + 1;
    if (s == lng_nm) {                                 /* (a language's own name has the pack's letters) */
        lng_hit = lng_p && s == LNG_H->name;
        return s;
    }
    return lng_on ? lng_tr(s) : s;
}
#define LNX_MK 0x4Eu
static void lnx_put(uint8_t *b) { b[0] = LNX_MK, b[1] = 1u, b[2] = b[3] = 0; }
static void lnx_take(const uint8_t *b) { (void)b; }
/* (1.1-2.0: NAMES = BANKS put the banks' list before the set's, lnp_ui.c lnp_pg_ord, lnp_stage.c lnp_open_lv1; 2.1: no
 * option sets it, 0: that order is the level tree's own) */
static uint8_t lnp_banks;
