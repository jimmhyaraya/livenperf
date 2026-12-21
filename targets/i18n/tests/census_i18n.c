/* SPDX-License-Identifier: GPL-3.0-only */
/* The languages' census build (census_i18n.mjs): the port's own census (targets/vibe/tests/census_main.c) with every
 * text and box of a frame logged. Not shipped. */
#define LNP_LANG 2
#define LG_LOG 1
#include "../../vibe/tests/census_main.c"
/* every name of the unit a word of the UI ("DRUMS", "EMPTY"...): none may come out translated */
static const char *const LG_TRAP[] = {"DRUMS", "EMPTY", "SAVE", "BANK", "USER 3", "NEXT", "LANGUAGE", "FREE"};
__attribute__((export_name("lg_test_names"))) uint32_t lg_test_names(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < LNP_SONGS; i++) {
        lnp_csong_t *s = (lnp_csong_t *)lnp_csong(i);   /* (the stored record: the census's flash is memory) */
        if (s)
            str_cpy(s->name, LG_TRAP[i % 8u], sizeof s->name), n++;
    }
    ui.force = 1;
    return n;
}
