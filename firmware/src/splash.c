/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF boot splash (fork of SLOOP, based on Felucca).
 * Step 0 of the fork: the only change from SLOOP is this boot screen. The wordmark is drawn
 * as text (no bitmap), "LIVE" in white, "n" in grey, "PERF" in the four track colours, scaled
 * up 3/2 in place; under it "HELLO WORLD", the version and the lineage. */
#ifndef UI_SMALL                 /* compiled for size: not the audio path (gfx.c UI_SMALL); the host tests: nothing */
#define UI_SMALL
#endif

#define LNP_NAME    "LIVEnPERF"
#define LNP_VERSION "0.1"

/* FONT_L is FONT_S doubled (2 x 2 screen pixels per font pixel), so a 3/2 scale gives 3 x 3 blocks: sharp,
 * 216 px wide for the 9 letters. Drawn small at the top left, then scaled in place from the end (each
 * source pixel lies before its destination, so nothing is overwritten before it is read). */
UI_SMALL static void lnp_logo_draw(uint32_t y)
{
    static const char L[9] = {'L', 'I', 'V', 'E', 'n', 'P', 'E', 'R', 'F'};
    uint32_t i, w = text_w(&FONT_L, LNP_NAME), h = FONT_L.h, W = w * 3u / 2u, H = h * 3u / 2u, off, r, x;
    int32_t px = 0;
    char c[2] = {0, 0};
    if (W > 240u) {                                     /* (never with 9 letters: keep it as it is) */
        W = w;
        H = h;
    }
    off = (240u - W) / 2u;
    cv_begin(240, H, C_BLACK);
    for (i = 0; i < 9u; i++) {                          /* LIVE white, n grey, P E R F the four track colours */
        uint16_t col = C_WHITE;
        if (i == 4u)
            col = RGB(140, 140, 150);
        else if (i > 4u)
            col = TE_COL_DEF[i - 5u];
        c[0] = L[i];
        px = cv_text(px, 0, &FONT_L, c, col);
    }
    for (r = H; r-- > 0;)
        for (x = W; x-- > 0;)
            cv_px[r * 240u + off + x] = cv_px[(r * h / H) * 240u + x * w / W];
    for (r = 0; r < H; r++)                             /* (the small one's left-over columns) */
        for (x = 0; x < off; x++)
            cv_px[r * 240u + x] = swap16(C_BLACK);
    cv_blit(0, y);
}

/* the boot screen: the wordmark, HELLO WORLD, the version, where it comes from */
UI_SMALL static void sloop_splash(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    lnp_logo_draw(56);
    const char *v = FELUCCA_VERSION;
    if (v[0] == 'S' && v[1] == 'L' && v[5] == ' ')
        v += 6;                                         /* "SLOOP 2.8.5" -> "2.8.5" */
    cv_begin(240, 66, C_BLACK);
    cv_text(120 - text_w(&FONT_L, "HELLO WORLD") / 2, 0, &FONT_L, "HELLO WORLD", C_WHITE);
    cv_text(120 - text_w(&FONT_S, "v" LNP_VERSION) / 2, 30, &FONT_S, "v" LNP_VERSION, RGB(196, 196, 204));
    cv_text(120 - text_w(&FONT_S, "based on sloop / felucca") / 2, 48, &FONT_S,
            "based on sloop / felucca", RGB(96, 96, 104));
    cv_blit(0, 126);
    (void)v;
}
