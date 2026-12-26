/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition: the synth's name never leaves the top left (JJ, 25-Dec), and what the screen says fits beside it.
 *   N-1  every knob, pad (both banks) and fader of every synth: the name's pixels, and the battery's, are the same with its notice as without
 *   N-2  each of those notices, and the framework's (listed), in the font of the status bar, ends before the battery;
 *        the ones that fell to the small font are printed
 *   N-3  a synth picked says nothing (its name is there); J-FAV does
 *   N-5  AF_T (tools/gen_aa_font.py T_CHARS) has every letter of every name
 * cc -O1 -w -pthread -Ibuild/gen -Ifirmware/src -Itests -o X tests/yei_name_test.c -lm */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
static int cfails;
#define CK(c, ...) do { int ok_ = !!(c); printf("yei name: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); cfails += !ok_; } while (0)
static uint16_t ref[240 * 24];
static uint32_t nbad, wbad, sbad, seen_n;
static char seen[800][28];
static int32_t name_w;
static void head(uint16_t *o) { memcpy(o, host_screen, 240u * 24u * 2u); }
static void look(const char *who)
{
    static uint16_t now[240 * 24];
    uint32_t i, x, y, room = (uint32_t)(JR_BAT_X - 4 - (jr_logo_w(jr_pn()) + 8));
    if (!ui.msg_t || !ui.msg[0])
        return;
    ui.force = 1, ui_draw(), head(now);
    for (y = 0; y < 24u; y++)
        for (x = 0; x < 240u; x++)
            if ((x < (uint32_t)name_w || x >= (uint32_t)JR_BAT_X - 4u) && now[y * 240u + x] != ref[y * 240u + x]) {
                nbad++, printf("  name or battery gone: %s, \"%s\"\n", who, ui.msg);
                y = 24;
                break;
            }
    for (i = 0; i < seen_n && strcmp(seen[i], ui.msg); i++)
        ;
    if (i == seen_n && seen_n < 800u) {
        strcpy(seen[seen_n++], ui.msg);
        if (text_w(&AF_M, ui.msg) > (int32_t)room) {
            int cut = text_w(&AF_S, ui.msg) > (int32_t)room;
            sbad++, wbad += cut;
            printf("  %s %-10s \"%s\" %d of %u\n", cut ? "CUT  " : "small", who, ui.msg, (int)text_w(&AF_M, ui.msg), room);
        }
    }
    ui.msg_t = 0, ui.msg[0] = 0;
}
int main(void)
{
    static const char *const FW[] = {"PAGE, NUMBER", "LOSE? AGAIN", "HOLD: FACTORY", "2 S: FACTORY", "FAV: NO SOUND", "32: REPLACE?",
        "SAVE: FULL 128", "ALL: FACTORY", "ECO 10.0 DOWN", "REV 10.0 DOWN", "VOL 10.0 DOWN", "CH 10.0 DOWN", "FAV: HOLD BT",
        "HOLD: CANCEL", "STOP FIRST", "FAV 25-32", "OLD DATA GONE", "CANCELLED", "FACTORY", "NO CHANGES", "HOLD: NO ARP", "SWITCHES"};
    uint32_t g, k, b, r;
    ydir = ".";
    ysetup();
    for (g = 0; g < (uint32_t)YEI_NPRESET / YEI_GSIZE; g++) {
        if (g == YEI_GU || !yg_count(g))
            continue;
        yload(g * YEI_GSIZE);
        jr_page = jr_pads = jr_pk = jr_arpg = jr_plv = jr_patch = 0;
        ui.msg_t = 0, ui.ml.on = 0, ui.force = 1, ydraw(), head(ref);
        name_w = jr_logo_w(jr_pn());
        for (k = 0; k < NELEM(FW); k++)
            ui_message(FW[k]), look(jr_pn()->logo);
        for (r = 0; r < 4u; r++)                        /* (radio pads and those with four states: round once) */
            for (b = 0; b < 2u; b++)
                for (k = 0; k < 16u; k++) {
                    yload(g * YEI_GSIZE + r * 3u), jr_patch = 0;
                    jr_page = jr_pads = jr_pk = jr_arpg = jr_plv = 0, jr_view_t = 0, jr_pshown = jr_pn();
                    fm1_ms += 3000;
                    ui.msg_t = 0, jr_pp2 = (uint8_t)(b && jr_pn()->pad2);
                    for (uint32_t q = 0; q < 5u; q++)
                        jr_pad(k + 0u), look(jr_pn()->logo), fm1_ms += 900;
                    jr_page = (uint8_t)(b ? 1 : 0);
                    jr_turn(k & 7u, k & 8u ? 1 : -1), look(jr_pn()->logo);
                }
        for (b = 0; b < 2u; b++) {
            smk_fbank = b;
            jr_fbank_say(), look(jr_pn()->logo);
            for (k = 0; k < 4u; k++)
                for (r = 0; r < 128u; r += 127u)
                    b ? jr_ffx(k, r) : (void)0, look(jr_pn()->logo);
        }
        smk_fbank = 0;
    }
    /* N-4: a knob's name as its original's panel prints it, and its value, in the PADS pages' line (10 .. 230): never one over the other */
    uint32_t lbad = 0, lmax = 0;
    for (g = 0; g < (uint32_t)YEI_NPRESET / YEI_GSIZE; g++) {
        if (g == YEI_GU || !yg_count(g))
            continue;
        yload(g * YEI_GSIZE);
        for (jr_page = 0; jr_page < jr_npage(jr_pn()); jr_page++)
            for (k = 0; k < 8u; k++)
                for (r = 0; jr_knob(k) && r < 60u; r++) {
                    char n[JR_KN], v[24];
                    uint32_t w;
                    fm1_ms += 40;
                    jr_turn(k, r < 20u ? -8 : 8);
                    jr_kshow(k, n, v);
                    w = (uint32_t)(text_w(&AF_M, n) + text_w(&AF_M, v)) + (jr_kglobal(jr_knob(k)) ? 14u : 0u);
                    lmax = w > lmax ? w : lmax;
                    if (w > 214u || strlen(n) >= JR_KN - 1u)
                        lbad++, printf("  %s \"%s\" \"%s\" %u\n", jr_pn()->logo, n, v, w), r = 60u;
                }
        jr_page = 0;
    }
    ui.msg_t = 0, ui.msg[0] = 0;
    CK(!lbad, "N-4  every knob's name and value fit their line (the longest %u of 214, %u do not)", lmax, lbad);
    CK(!nbad && seen_n > 100u, "N-1  %u notices on every synth: the name stays (%u gone)", seen_n, nbad);
    CK(!wbad, "N-2  .. each whole before the battery (%u in the small font, %u cut)", sbad, wbad);
    lbad = 0;
    for (g = 0; g < (uint32_t)YEI_NPRESET / YEI_GSIZE; g++)
        if (g == YEI_GU || yg_count(g)) {
            yload(g * YEI_GSIZE);
            for (const char *c = jr_pn()->model; *c; c++)
                lbad += glyph_at(&AF_T, (uint8_t)*c) < 0;
        }
    CK(!lbad, "N-5  the names' letters are all in their face (%u missing)", lbad);
    yload(0), ui.msg_t = 0, ui.msg[0] = 0;
    ui_message("X"), jr_synth_jump(1);
    CK(!ui.msg_t, "N-3  the next synth says nothing: \"%s\"", ui.msg);
    printf("yei name: %s\n", cfails ? "FAILED" : "all ok");
    return cfails != 0;
}
