/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.5 (Jim 2026-12-21): the loaded language. Where its pack lies (one place: LNG_OFF, LNG_XIP; the web editor
 * writes it, editor_lang.c), its check at boot, and GLO > LANGUAGE (UX, ux/2.5): GLO's last page, always in English, so
 * the way back is the PRESETS knob to its end and KNOB 1 to the left. Chosen at once, kept with the setlist (rmt[54]
 * bit 6) by itself, also with SAVING MANUAL; no bank is marked edited. */
#define LNG_OFF FL_LNG_LO                                /* the pack's flash, LNG_MAX B: the end of the app area */
#ifndef LNG_XIP                                          /* the host tests: their image of the flash */
#define LNG_XIP() fm1_xip_ptr(LNG_OFF)
#endif
UI_SMALL static void lnp_lang_upd(void)                  /* what is drawn: the pack's when it is chosen and good */
{
    uint8_t on = lng_want && lng_p;
    if (on != lng_on)
        lng_on = on, ui.force = 1;
}
UI_SMALL static void lnp_lang_boot(void)                 /* once the flash above FL_PLAIN_LO reads plain (project.c) */
{
#if LNP_LNGP && FELUCCA_FLASH
    lng_open(LNG_XIP(), LNG_MAX, st_crc32);
#endif
}
UI_SMALL static void lnp_lang_set(uint32_t on)
{
    if (!lng_p || on == lng_want)
        return;
    lng_want = (uint8_t)on;
    lnp_lang_upd();
    lnp_set_touch();
}
UI_SMALL static void lnp_lang_code(char *b)              /* "ES"; b holds 3 */
{
    b[0] = (char)(LNG_H->code[0] - 32), b[1] = (char)(LNG_H->code[1] - 32), b[2] = 0;
}
UI_SMALL static void lnp_cols_lang(void)
{
    char v[3] = "EN";
    uint32_t c;
    if (lng_on)
        lnp_lang_code(v);
    draw_column(0, "LANG", v, "", lng_p ? VAL(0u) : C_DIM, -1, ICON_NONE);
    for (c = 1; c < 4u; c++)
        draw_column(c, "", "", "", C_DIM, -1, ICON_AUTO);
}
UI_SMALL static void lnp_lang_row(int32_t y, const char *code, const char *name, int sel)
{
    if (sel)
        lnp_rrect(4, y, 232, 32, C_AMB);
    cv_text(12, y + 8, &FONT_S, code, sel ? C_BLACK : C_GRAY);
    lng_nm = name;
    lnp_textk(48, y + 10, name, sel ? C_BLACK : C_WHITE, 2, 1);
    lng_nm = 0;
}
UI_SMALL static void lnp_graph_lang(void)
{
    char b[24];
    lnp_lang_row(6, "EN", "ENGLISH", !lng_on);
    if (!lng_p) {
        cv_text(12, 50, &FONT_S, lng_bad ? "LANGUAGE FILE DAMAGED" : "NO OTHER LANGUAGE LOADED", lng_bad ? RGB(255, 60, 60) : C_GRAY);
        cv_text(12, 70, &FONT_S, lng_bad ? "LOAD IT AGAIN: WEB EDITOR" : "LOAD ONE: WEB EDITOR", C_GRAY);
        return;
    }
    lnp_lang_code(b);
    lnp_lang_row(42, b, LNG_H->name, lng_on);
    if (LNG_H->cat != LNG_CAT)
        cv_text(12, 82, &FONT_S, "SOME TEXT STAYS ENGLISH", C_DIM);
    if (lng_on) {
        str_cpy(b, lng_kname(0), sizeof b);
        str_cpy(b + str_len(b), " LEFT: ENGLISH", sizeof b - str_len(b));
        cv_text(120 - text_w(&FONT_S, b) / 2, 104, &FONT_S, b, C_HI);
    }
}
