/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF boot splash (fork of SLOOP, based on Felucca).
 * Step 0 of the fork: the only change from SLOOP is this boot screen. The wordmark is drawn
 * as text (no bitmap), "LIVE" in white, "n" in grey, "PERF" in the four track colours, scaled
 * up 3/2 in place; under it "MADE FOR LIVE ARTISTS", the version,
 * the lineage and the author. */
#ifndef UI_SMALL                 /* compiled for size: not the audio path (gfx.c UI_SMALL); the host tests: nothing */
#define UI_SMALL
#endif

#define LNP_NAME    "LIVEnPERF"
#ifndef LNP_VERSION                      /* (a release build: the package's, tools/build.py --release) */
#define LNP_VERSION "0.6"
#endif
#if LNP_TEST
#define LNP_TEST_TAG " TEST"                             /* (the hardware tests' build: lnp_test.c) */
#else
#define LNP_TEST_TAG ""
#endif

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

UI_SMALL static const char *lnp_version(void) { return "v" LNP_VERSION LNP_TEST_TAG; }   /* (GLO > INFO) */
/* the boot screen: the wordmark, the tagline, the version, where it comes from, the author */
UI_SMALL static void sloop_splash(void)
{
    static const char *const T[5] = {"MADE FOR", "LIVE ARTISTS", "v" LNP_VERSION LNP_TEST_TAG, "based on sloop / felucca",
                                     "by jimmhy araya"};
    static const uint8_t Y[5] = {0, 30, 66, 84, 102};
    const uint16_t C[5] = {C_WHITE, C_WHITE, RGB(196, 196, 204), RGB(96, 96, 104), RGB(196, 196, 204)};
    uint32_t i;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    lnp_logo_draw(36);
    cv_begin(240, 120, C_BLACK);
    for (i = 0; i < 5u; i++) {
        const felucca_font_t *f = i < 2u ? &FONT_L : &FONT_S;
        cv_text(120 - text_w(f, T[i]) / 2, Y[i], f, T[i], C[i]);
    }
    cv_blit(0, 96);
}
