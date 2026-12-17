/* SPDX-License-Identifier: GPL-3.0-only */
/* The screen font (gfx.c cv_text, tools/gen_font.py). SLOOP 2.6: Terminus Bold, in capitals only, stored at 1 bit a
 * pixel (5376 bytes instead of 21504). Checked: every character 32..255 draws exactly the BDF's pixels of its capital
 * (assets/fonts/ter-u16b.bdf, read here); every glyph of FONT_S (1x, Latin-1) and FONT_L (2x) in several colours, at
 * several offsets (clipped at every edge of the canvas, and with a graph y offset), hashed, and the same through the
 * 4-bit format (anti-aliased fonts); the advance and bitmap widths (text_w: the layout of 2.5, unchanged); the data
 * size. Exit status: the number of failed checks.
 * LIVEnPERF (2026-12-05, Jim): FONT_S holds ASCII only (32..126); every other character draws as '?', checked here
 * against the BDF; the hashes below are of that font (the glyphs 32..126 the same pixels and widths as before).
 * LIVEnPERF 2.0 (image D, UX 2026-12-17): S = the LNP letter 8x16 (assets/fonts/lnp-8x16.bdf, Spleen with the 4 and
 * Y redrawn), L its own 16 x 32 letter (lnp-16x32b.bdf; no longer S at 2x): both checked pixel for pixel against
 * their BDF; the advances are still 2.5's (8 and 16: no layout moves). LNP_FONT_L=lnp-16x32.bdf builds (the
 * comparison emulator) pass -DFONT_L_BDF and -DFONT_L_ANY (no fixed hash). */
#include <stdint.h>
#define FONT_S_HASH 0x91658aecu         /* the LNP letter 8x16, capitals, ASCII */
#define FONT_L_HASH 0x8168d596u         /* the LNP letter 16x32 (3 px strokes) */
#ifndef FONT_L_BDF
#define FONT_L_BDF "assets/fonts/lnp-16x32b.bdf"
#endif
#define NG ((uint32_t)FONT_S.last - FONT_S.first + 1u)   /* FONT_S's glyphs */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static void lcd_sync(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { (void)x; (void)y; (void)w; (void)h; (void)p; }
#define __attribute__(x)         /* (as tests/hostsim.c: gfx.c puts its canvas in the pool section, which clang on
                                 * macOS refuses for a host build; sloop-lab, 11/10/2026) */
#include "../firmware/src/gfx.c"
static int bad;
static void check(int ok, const char *what) { printf("font: %-70s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }
static uint32_t hash_cv(uint32_t h)
{
    uint32_t i;
    for (i = 0; i < cv_w * cv_h; i++)
        h = (h ^ cv_px[i]) * 16777619u;
    return h;
}
static uint32_t render_all(const felucca_font_t *f, uint32_t ch_hi)
{
    static const uint16_t COL[4] = {0xFFFFu, 0x07E0u, 0xF81Fu, 0x39E7u};
    static const int32_t XY[6][3] = {{0, 0, 0}, {5, 3, 0}, {-3, 0, 0}, {50, -5, 0}, {52, 30, 0}, {10, 4, -9}};
    uint32_t h = 0x811C9DC5u, c, k, i;
    char s[2] = {0, 0};
    for (c = f->first; c <= ch_hi; c++)
        for (k = 0; k < 4u; k++)
            for (i = 0; i < 6u; i++) {
                cv_begin(64, 48, 0);
                cv_oy = XY[i][2];
                s[0] = (char)c;
                cv_text(XY[i][0], XY[i][1], f, s, COL[k]);
                cv_oy = 0;
                h = hash_cv(h);
            }
    cv_begin(240, 40, 0);                                   /* a line of text, as the pages draw it */
    cv_text(2, 2, &FONT_S, "SLOOP 2.5 HUGELTON BPM 96 -12.5 dB", 0xFFFFu);
    cv_text(2, 18, &FONT_S, "\xdc\xe9\xb0\xb1 kick snare", 0x07E0u);
    return hash_cv(h);
}
static uint32_t capital(uint32_t c) { return (c >= 'a' && c <= 'z') || (c >= 0xE0u && c <= 0xFEu && c != 0xF7u) ? c - 32u : c; }
/* a BDF's bitmaps (full-cell glyphs, as the LNP letters): rows of 8 or 16 pixels a character, left-aligned in 16 bits */
static uint16_t bdf[256][32];
static uint8_t bdf_has[256];
static int bdf_read(const char *path, int rows)
{
    FILE *f = fopen(path, "r");
    char ln[128];
    int enc = -1, row = -1;
    if (!f) return 0;
    memset(bdf, 0, sizeof bdf), memset(bdf_has, 0, sizeof bdf_has);
    while (fgets(ln, sizeof ln, f)) {
        unsigned v;
        if (!strncmp(ln, "ENCODING ", 9)) enc = atoi(ln + 9), row = -1;
        else if (!strncmp(ln, "BITMAP", 6)) row = 0;
        else if (!strncmp(ln, "ENDCHAR", 7)) { if (enc >= 0 && enc < 256 && row == rows) bdf_has[enc] = 1; row = -1; }
        else if (row >= 0 && row < rows && enc >= 0 && enc < 256 && sscanf(ln, "%x", &v) == 1)
            bdf[enc][row++] = (uint16_t)(rows == 16 ? v << 8 : v);
    }
    fclose(f);
    return 1;
}
/* every character c0..c1 of font f: the BDF's pixels of its capital, nothing else in its (cell + 2 pad) box */
static uint32_t bdf_wrong(const felucca_font_t *f, uint32_t cw, uint32_t c0, uint32_t c1, uint32_t *n)
{
    uint32_t c, x, y, wrong = 0, bw = cw + 2u * f->pad;
    char s[2] = {0, 0};
    for (c = c0; c <= c1; c++) {
        uint32_t k = capital(c);
        if (c >= 127u && c < 160u) continue;            /* (C1 controls: '?') */
        if (!bdf_has[k] || k > f->last) k = '?';        /* (LIVEnPERF: past the font, '?') */
        cv_begin(bw, f->h, 0);
        s[0] = (char)c;
        cv_text(f->pad, 0, f, s, 0xFFFFu);
        for (y = 0; y < f->h; y++)
            for (x = 0; x < bw; x++) {
                int on = x >= f->pad && x < f->pad + cw && ((bdf[k][y] >> (15u - (x - f->pad))) & 1u);
                wrong += (cv_px[y * bw + x] != 0) != on;
            }
        (*n)++;
    }
    return wrong;
}

int main(int argc, char **argv)
{
    uint32_t hs = render_all(&FONT_S, 255u), hl = render_all(&FONT_L, 95u), c, n = 0, wrong, adv = 1;
    if (argc > 1) {
        printf("%08x %08x %u %u\n", hs, hl, (unsigned)sizeof FONT_S_DATA, (unsigned)sizeof FONT_L_DATA);
        return 0;
    }
    {
        uint32_t x;
        int got = bdf_read("assets/fonts/lnp-8x16.bdf", 16);
        wrong = got ? bdf_wrong(&FONT_S, 8u, 32u, 255u, &n) : 1u;
        check(got && n == 191u && wrong == 0, "every character 32..255: the LNP letter 8x16, its capital (past ASCII: '?')");
        n = 0, got = bdf_read(FONT_L_BDF, 32);
        wrong = got ? bdf_wrong(&FONT_L, 16u, 32u, 126u, &n) : 1u;
        check(got && n == 95u && wrong == 0, "FONT_L: every character 32..126, the LNP letter 16x32 (past '_': '?')");
        cv_begin(240, 16, 0); cv_text(0, 0, &FONT_S, "kick snare h\xfcgelton", 0xFFFFu); x = hash_cv(1u);
        cv_begin(240, 16, 0); cv_text(0, 0, &FONT_S, "KICK SNARE H\xdcGELTON", 0xFFFFu);
        check(x == hash_cv(1u) && text_w(&FONT_S, "kick") == text_w(&FONT_S, "KICK"), "lower case shows as capitals, in the same place");
    }
    check(hs == FONT_S_HASH, "FONT_S: every glyph, 4 colours, 6 places (clipped)");
#ifndef FONT_L_ANY
    check(hl == FONT_L_HASH, "FONT_L: every glyph, 4 colours, 6 places (clipped)");
#endif
    for (c = 0; c < NG; c++) adv &= FONT_S.adv[c] == 8u;
    for (c = 0; c < 64u; c++) adv &= FONT_L.adv[c] == 16u;
    check(adv && FONT_S.h == 16u && FONT_L.h == 32u, "advances 8 and 16, heights 16 and 32: the layout of 2.5 (nothing moves)");
    {   /* the 4-bit path (anti-aliased fonts) still draws: FONT_S unpacked to 2 pixels a byte, the same pixels */
        static uint8_t d4[21504];
        static uint16_t off4[224];
        uint32_t n4 = 0;
        felucca_font_t s4 = FONT_S;
        uint32_t g, y, xx;
        n = 0;
        for (g = 0; g < NG; g++)
            n4 += FONT_S.h * ((FONT_S.bw[g] + 1u) / 2u);
        for (g = 0; g < NG; g++) {
            uint32_t w = FONT_S.bw[g], bpr = (w + 1u) / 2u;
            off4[g] = (uint16_t)n;
            for (y = 0; y < FONT_S.h; y++)
                for (xx = 0; xx < w; xx++) {
                    uint32_t i = y * w + xx, on = (FONT_S_DATA[FONT_S_OFF[g] + i / 8u] >> (7u - i % 8u)) & 1u;
                    if (on)
                        d4[n + y * bpr + xx / 2u] |= (uint8_t)(xx & 1u ? 15u : 15u << 4);
                }
            n += FONT_S.h * bpr;
        }
        s4.data = d4; s4.off = off4; s4.bits = 0;
        check(n == n4 && render_all(&s4, 255u) == FONT_S_HASH, "the 4-bit format (anti-aliased fonts) still draws the same pixels");
    }
    check(sizeof FONT_S_DATA == NG * 24u && NG == 95u && FONT_S.bits == 1u, "S at 1 bit a pixel: 95 glyphs, 2280 bytes");
    check(sizeof FONT_L_DATA == 64u * 80u && FONT_L.bits == 1u && FONT_L.sh == 0u, "L its own bitmaps at 1 bit a pixel: 64 glyphs, 5120 bytes");
    printf("%s\n", bad ? "FONT TEST FAILED" : "font test passed");
    return bad;
}
