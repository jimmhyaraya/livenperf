/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Small-canvas renderer (no full framebuffer). Draw text/lines into
 * an off-screen strip, then blit it in one DMA transfer. Pixels are stored
 * byte-swapped (the panel takes RGB565 big-endian). */
/* UI_SMALL: the screens' and the buttons' functions (panel.c, ui*.c, icons.c; never in the audio
 * path) are compiled for size (clang minsize, as -Oz). 2.7: the drums' SOUND page and the favourites
 * made the image overflow the flash (XIP); this gives it back with nothing taken out. */
#ifndef UI_SMALL
#if defined(__clang__)
#define UI_SMALL __attribute__((minsize))
#else
#define UI_SMALL
#endif
#endif
typedef struct {               /* proportional, see tools/gen_font.py */
    uint8_t h;
    uint8_t pad;               /* bitmap starts this many pixels left of the pen */
    uint8_t first, last;
    uint8_t sh;                /* 1: the bitmaps are another font's, drawn at 2x (L = S at 2x, no copy) */
    const uint8_t *adv;        /* advance per glyph */
    const uint8_t *bw;         /* bitmap width per glyph (starts FONT_PAD left of the pen) */
    const uint16_t *off;       /* byte offset of each glyph */
    const uint8_t *data;
    uint8_t bits;              /* SLOOP 2.6: 1 = 1 bit a pixel (a pixel font: glyph rows one after the other, high
                                * bit first, each glyph from a whole byte); 0 = 2 pixels a byte, alpha 0..15 */
} felucca_font_t;
#include "felucca_font.h"

#define CV_MAX (240u * 124u)      /* the graph strip is 240 x 124 */
static uint16_t cv_px[CV_MAX] __attribute__((section(".pool")));
static uint32_t cv_w, cv_h;
static int32_t cv_oy;            /* y offset for graph drawing */

#define RGB(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
static uint16_t pal_bg;                  /* SLOOP 2.7: the background, black unless a theme says (palette_set) */
#define C_BLACK pal_bg                   /* the background (and dark text on a light tile) */
static uint16_t pal_hi = 0xFFFFu;        /* the accent: white unless a theme says (palette_set) */
#define C_WHITE pal_hi               /* accent only: what is being touched / where we are */
/* The screen is five steps of one colour, darkest to brightest, plus white.
 * Palettes are picked in the HOME-hold menu (COLOR). */
typedef struct {
    const char *name;
    uint16_t c[5];
} palette_t;
static const palette_t PALETTES[] = {
    {"GREEN", {RGB(0, 40, 12), RGB(0, 84, 30), RGB(16, 140, 54), RGB(56, 200, 92), RGB(120, 255, 146)}},
    {"AMBER", {RGB(74, 44, 8), RGB(122, 76, 16), RGB(176, 112, 32), RGB(255, 181, 74), RGB(255, 226, 176)}},
    /* (LIVEnPERF's identity, "amber night", its default: lines #4A2C08, labels #B07020, text #FFB54A, values #FFE2B0) */
    {"CYAN", {RGB(0, 30, 50), RGB(0, 62, 96), RGB(16, 112, 160), RGB(56, 172, 222), RGB(140, 222, 255)}},
    {"RED", {RGB(52, 8, 8), RGB(100, 18, 14), RGB(170, 36, 26), RGB(226, 64, 48), RGB(255, 112, 92)}},
    {"GRAY", {RGB(40, 40, 40), RGB(80, 80, 80), RGB(130, 130, 130), RGB(186, 186, 186), RGB(226, 226, 226)}},
};
#define NPALETTES (sizeof(PALETTES) / sizeof(PALETTES[0]))
static uint16_t pal[5];
#define C_LINE pal[0]                /* 1 rules, separators */
#define C_DIM pal[1]                 /* 2 inactive, empty steps, units */
#define C_GRAY pal[2]                /* 3 labels */
#define C_AMB pal[3]                 /* 4 secondary text */
#define C_HI pal[4]                  /* 5 values, curves */

/* SLOOP 2.7: your own theme, made in the web editor (its Theme page): the five steps of the screen and the four
 * tracks' colours, with a name. MENU > COLOR shows it after MONO (theme_on: panel.c lights_word bit 30; the
 * palette number stays a built-in one, the one an older SLOOP shows). Kept in the settings object's side record
 * (project.c, storage.c st_side): an older SLOOP never reads it, and forgets it when it saves its settings. */
#define THEME_MAGIC 0x324D4854u                  /* "THM2" (2.7 beta 2: with the accent) */
#define THEME_MAGIC1 0x314D4854u                 /* "THM1": the first beta's, 36 bytes (its CRC where hi is now),
                                                  * taken with a white accent (black on a light background) */
typedef struct {
    uint32_t magic;
    char name[8];                                /* ASCII, 0-padded (not terminated when 8 long) */
    uint16_t c[5];                               /* the screen, faintest .. strongest (as a palette), RGB565 */
    uint16_t trk[4];                             /* the tracks' colours (knobs, tiles, meters), RGB565 */
    uint16_t bg;                                 /* the background, RGB565 (0 black: as before) */
    uint16_t hi;                                 /* the accent (what is touched, the cursor, the play head) */
    uint16_t rsv;                                /* 0 */
    uint32_t crc;                                /* CRC-32 (storage.c st_crc32) of the 36 bytes before it */
} theme_t;
_Static_assert(sizeof(theme_t) == 40u, "theme layout (the editor's Theme page writes these bytes)");
static theme_t theme;                            /* the theme there is (theme_valid: project.c theme_check passed) */
static uint8_t theme_valid, theme_on;
/* the tracks' colours: full, two thirds, one third (LIVEnPERF, Jim 2026-12-04: SLOOP's, muted and warm for the amber) */
static const uint16_t TE_COL_DEF[4] = {RGB(110, 155, 224), RGB(108, 190, 140), RGB(227, 207, 92), RGB(224, 102, 74)};
static const uint16_t TE_MID_DEF[4] = {RGB(73, 103, 149), RGB(72, 126, 93), RGB(151, 138, 61), RGB(149, 68, 49)};
static const uint16_t TE_DIM_DEF[4] = {RGB(36, 51, 74), RGB(36, 63, 46), RGB(75, 69, 30), RGB(74, 34, 24)};
static uint16_t TE_COL[4] = {RGB(110, 155, 224), RGB(108, 190, 140), RGB(227, 207, 92), RGB(224, 102, 74)};
static uint16_t TE_MID[4] = {RGB(73, 103, 149), RGB(72, 126, 93), RGB(151, 138, 61), RGB(149, 68, 49)};
static uint16_t TE_DIM[4] = {RGB(36, 51, 74), RGB(36, 63, 46), RGB(75, 69, 30), RGB(74, 34, 24)};
static uint16_t rgb565_scale(uint32_t c, uint32_t num, uint32_t den)
{
    uint32_t r = ((c >> 11) & 31u) * num / den, g = ((c >> 5) & 63u) * num / den, b = (c & 31u) * num / den;
    return (uint16_t)(r << 11 | g << 5 | b);
}
static uint32_t st_crc32(const void *p, uint32_t n);   /* storage.c (zlib CRC-32, as the editor's) */
/* a channel of an RGB565 colour on 0..255 (as the editor reads it: x * 8, x * 4, x * 8) */
static int32_t rgb565_ch(uint32_t c, uint32_t k)
{
    return k == 0u ? (int32_t)((c >> 11) & 31u) * 8 : k == 1u ? (int32_t)((c >> 5) & 63u) * 4 : (int32_t)(c & 31u) * 8;
}
/* one colour stands out from the background: one channel 96 or more apart */
static int theme_apart(uint32_t c, uint32_t bg)
{
    uint32_t k;
    for (k = 0; k < 3u; k++) {
        int32_t d = rgb565_ch(c, k) - rgb565_ch(bg, k);
        if (d >= 96 || d <= -96)
            return 1;
    }
    return 0;
}
/* a theme as the editor sends it and flash keeps it: its magic, its CRC, a name of printable ASCII, and the strongest
 * step and the accent standing out from the background (a screen whose values or menu cursor cannot be seen would hide
 * the way back to COLOR). A first-beta THM1 (36 bytes) is turned into a THM2 in *t */
static int theme_check(theme_t *t)
{
    uint32_t k;
    if (t->magic == THEME_MAGIC1) {
        if (((uint32_t)t->hi | (uint32_t)t->rsv << 16) != st_crc32(t, 32u))
            return 0;
        t->hi = theme_apart(0xFFFFu, t->bg) ? 0xFFFFu : 0u;
        t->rsv = 0;
        t->magic = THEME_MAGIC;
        t->crc = st_crc32(t, __builtin_offsetof(theme_t, crc));
    }
    if (t->magic != THEME_MAGIC || t->crc != st_crc32(t, __builtin_offsetof(theme_t, crc)))
        return 0;
    for (k = 0; k < sizeof t->name; k++)
        if (t->name[k] && (t->name[k] < 0x20 || t->name[k] > 0x7E))
            return 0;
    return theme_apart(t->c[4], t->bg) && theme_apart(t->hi, t->bg);
}
/* colour c at a / n over the background (antialiased text and icons) */
static uint16_t rgb565_over(uint32_t c, uint32_t a, uint32_t n)
{
    uint32_t b = pal_bg, r, g, bl;
    r = (((b >> 11) & 31u) * (n - a) + ((c >> 11) & 31u) * a) / n;
    g = (((b >> 5) & 63u) * (n - a) + ((c >> 5) & 63u) * a) / n;
    bl = ((b & 31u) * (n - a) + (c & 31u) * a) / n;
    return (uint16_t)(r << 11 | g << 5 | bl);
}
static int theme_shown(void) { return theme_on && theme_valid; }
/* (2.7) the greys of the TE-style pages (tiles, empty steps, labels, secondary text) are drawn for black: on a theme's
 * background, each the same share of the way from it toward white (a dark one) or black (a light one). On black: as
 * ever. te_gray() does it for any grey */
static const uint16_t TE_G_DEF[4] = {RGB(26, 26, 30), RGB(54, 54, 60), RGB(118, 118, 126), RGB(196, 196, 204)};
static uint16_t te_g[4] = {RGB(26, 26, 30), RGB(54, 54, 60), RGB(118, 118, 126), RGB(196, 196, 204)};
#define TE_G1 te_g[0]                    /* tiles */
#define TE_G2 te_g[1]                    /* empty steps, dial tracks */
#define TE_G3 te_g[2]                    /* labels */
#define TE_G4 te_g[3]                    /* secondary text */
static uint16_t te_gray(uint32_t c)
{
    uint32_t bg = pal_bg, k, out = 0;
    static const uint8_t SH[3] = {11, 5, 0}, MX[3] = {31, 63, 31};
    int light;
    if (!bg)
        return (uint16_t)c;
    light = ((bg >> 11) & 31u) * 2u * 299u + ((bg >> 5) & 63u) * 587u + (bg & 31u) * 2u * 114u > 31500u;
    for (k = 0; k < 3u; k++) {
        int32_t m = MX[k], b = (int32_t)((bg >> SH[k]) & (uint32_t)m), x = (int32_t)((c >> SH[k]) & (uint32_t)m);
        out |= (uint32_t)(b + ((light ? 0 : m) - b) * x / m) << SH[k];
    }
    return (uint16_t)out;
}

static void palette_set(uint32_t i)              /* built-in palette i, or the theme when it is chosen (2.7) */
{
    uint32_t k;
    int cu = theme_shown();
    for (k = 0; k < 5u; k++)
        pal[k] = cu ? theme.c[k] : PALETTES[i % NPALETTES].c[k];
    pal_bg = cu ? theme.bg : 0u;
    pal_hi = cu ? theme.hi : 0xFFFFu;
    for (k = 0; k < 4u; k++)
        te_g[k] = te_gray(TE_G_DEF[k]);
    if (!cu && i % NPALETTES == 1u) {            /* (LIVEnPERF, AMBER: the TE pages' greys from the palette, no grey) */
        te_g[0] = RGB(40, 24, 4);
        te_g[1] = pal[0];
        te_g[2] = pal[2];
        te_g[3] = pal[3];
    }
    for (k = 0; k < 4u; k++) {
        TE_COL[k] = cu ? theme.trk[k] : TE_COL_DEF[k];
        TE_MID[k] = cu ? rgb565_scale(theme.trk[k], 2u, 3u) : TE_MID_DEF[k];
        TE_DIM[k] = cu ? rgb565_scale(theme.trk[k], 1u, 3u) : TE_DIM_DEF[k];
    }
}

static inline uint16_t swap16(uint32_t c) { return (uint16_t)(((c >> 8) & 0xFFu) | ((c & 0xFFu) << 8)); }

static void cv_begin(uint32_t w, uint32_t h, uint16_t bg)
{
    uint32_t i, n;
    if (w * h > CV_MAX)
        h = CV_MAX / w;
    lcd_sync();                     /* the last blit may still read cv_px */
    cv_w = w;
    cv_h = h;
    n = w * h;
    for (i = 0; i < n; i++)
        cv_px[i] = swap16(bg);
}

static void cv_blit(uint32_t x, uint32_t y) { lcd_blit(x, y, cv_w, cv_h, cv_px); }

/* canvas rows r0 .. cv_h-1 only, to screen row y + r0 */
static void cv_blit_from(uint32_t x, uint32_t y, uint32_t r0)
{
    if (r0 < cv_h)
        lcd_blit(x, y + r0, cv_w, cv_h - r0, cv_px + r0 * cv_w);
}

#ifdef LNP_CUT_CHECK
static uint32_t lnp_clipped;                            /* (the host check: a text's pixels the canvas left out) */
#endif
static inline void cv_pset(int32_t x, int32_t y, uint16_t c)
{
    y += cv_oy;
    if ((uint32_t)x < cv_w && (uint32_t)y < cv_h)
        cv_px[(uint32_t)y * cv_w + (uint32_t)x] = swap16(c);
#ifdef LNP_CUT_CHECK
    else if ((uint32_t)y < cv_h)
        lnp_clipped++;
#endif
}

static void cv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t x1 = x + w, y1 = y + h + cv_oy, i;
    uint16_t sc = swap16(c);
    y += cv_oy;                             /* clipped once, then filled row by row */
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x1 > (int32_t)cv_w)
        x1 = (int32_t)cv_w;
    if (y1 > (int32_t)cv_h)
        y1 = (int32_t)cv_h;
    for (; y < y1; y++)
        for (i = x; i < x1; i++)
            cv_px[(uint32_t)y * cv_w + (uint32_t)i] = sc;
}

static void cv_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int32_t dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int32_t err = dx + dy, guard = 2000;
    while (guard--) {                       /* bounded: a line is never longer than 480 px */
        int32_t e2 = 2 * err;               /* both tests use the same error value */
        cv_pset(x0, y0, c);
        if (x0 == x1 && y0 == y1)
            break;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

/* glyph index of a character: the screen shows capitals only (SLOOP 2.6: bold capitals read better on the
 * small screen), so lower case folds to upper case, Latin-1 too (\xfc -> \xdc; not the division sign, nor sharp
 * s and y diaeresis, which have none); anything missing (and C1 controls) draws as '?' */
static uint32_t glyph(const felucca_font_t *f, uint32_t ch)
{
    if ((ch >= 'a' && ch <= 'z') || (ch >= 0xE0u && ch <= 0xFEu && ch != 0xF7u))
        ch -= 32u;
    if (ch < f->first || ch > f->last || (ch >= 127u && ch < 160u))
        ch = '?';
    return ch - f->first;
}

/* text, alpha-blended onto the background with colour c; returns the end x */
#ifdef LNP_CUT_CHECK          /* LIVEnPERF (Jim 2026-12-08: nothing may be cut on the screen): the host tests note every
                                * text cut (fit) or past the canvas' edge (cv_text), tests/run_tests.sh "screen cuts" */
static void lnp_cut(const char *kind, const char *s, int32_t a, int32_t b);
#define LNP_CUT(k, s, a, b) lnp_cut(k, s, a, b)
#define LNP_CUTN(b, n) ((str_len(b) > (uint32_t)(n) ? lnp_cut("chop", b, (int32_t)(n), (int32_t)str_len(b)) : (void)0), (b)[n] = 0)
#else
#define LNP_CUT(k, s, a, b) ((void)0)
#define LNP_CUTN(b, n) ((b)[n] = 0)
#endif
#include "lnp_names.h"                                /* LIVEnPERF 1.1: SONGS or BANKS, where drawn */
static int32_t text_w(const felucca_font_t *f, const char *s);
static uint8_t cv_kx = 1, cv_ky = 1;   /* LIVEnPERF 2.2 (reading at 1 m): a 1-bit font's pixel drawn kx wide, ky tall */
static int32_t cv_text(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    uint16_t ramp[16];
    uint32_t a, tr;
#ifdef LNP_CUT_CHECK
    const char *s0 = s;
    int32_t x0 = x;
    lnp_clipped = 0;
#endif
    for (a = 0; a < 16u; a++)
        ramp[a] = rgb565_over(c, a, 15u);              /* (on black: c * a / 15, as before) */
    s = lnp_names(s);                                  /* (LIVEnPERF 1.1: GLO > SETUP NAMES) */
    tr = lng_on && lng_hit;
    for (; *s; s++) {
        uint32_t gi, gx, gy, w, bpr, sh = f->sh, adv;
        int32_t pad = f->pad;
        const uint8_t *gd = 0;
        if (tr && (uint8_t)*s >= 0x80u) {              /* (LIVEnPERF 2.5) a language pack's letter */
            gd = lng_glyph(&s, f->h > 16u, &w, &sh);
            adv = w, pad = 0;
        }
        if (!gd) {
            gi = glyph(f, (uint8_t)*s);
            w = f->bw[gi];
            gd = f->data + f->off[gi];
            adv = f->adv[gi], sh = f->sh, pad = f->pad;
        }
        if (f->bits == 1u) {                           /* on / off pixels: full colour where a bit is set */
            uint32_t sw = w >> sh, fh = f->h, i;
            if (!sh && cv_kx == 1u && cv_ky == 1u) {   /* (2.5: the usual one, its bits in order: the same pixels) */
                int32_t px0 = x - pad;
                for (gy = 0, i = 0; gy < fh; gy++)
                    for (gx = 0; gx < w; gx++, i++) {
                        uint32_t v = (uint32_t)gd[i >> 3] << (i & 7u) & 0xFFu;
                        if (!v) {                      /* (nothing more in this byte) */
                            uint32_t n = 7u - (i & 7u);
                            gx += n, i += n;
                            if (gx >= w)
                                i -= gx - w + 1u, gx = w - 1u;
                            continue;
                        }
                        if (v & 0x80u)
                            cv_pset(px0 + (int32_t)gx, y + (int32_t)gy, ramp[15]);
                    }
                x += (int32_t)adv;
                continue;
            }
            for (gy = 0; gy < fh; gy++)
                for (gx = 0; gx < w; gx++) {
                    i = (gy >> sh) * sw + (gx >> sh);
                    if (!((gd[i >> 3] >> (7u - (i & 7u))) & 1u))
                        continue;
                    {                                   /* LIVEnPERF 2.2: scaled (lnp_gfx.h lnp_textk) */
                        int32_t px = x + ((int32_t)gx - pad) * cv_kx, py = y + (int32_t)gy * cv_ky;
                        cv_rect(px, py, cv_kx, cv_ky, ramp[15]);
#ifdef LNP_CUT_CHECK
                        if ((px < 0 || px + cv_kx > (int32_t)cv_w) && (uint32_t)(py + cv_oy) < cv_h)
                            lnp_clipped++;
#endif
                    }
                }
            x += (int32_t)adv * cv_kx;
            continue;
        }
        bpr = ((w >> f->sh) + 1u) / 2u;
        for (gy = 0; gy < f->h; gy++)
            for (gx = 0; gx < w; gx++) {
                uint32_t sx = gx >> f->sh, v = gd[(gy >> f->sh) * bpr + sx / 2u];
                v = (sx & 1u) ? (v & 15u) : (v >> 4);
                if (v)
                    cv_pset(x - f->pad + (int32_t)gx, y + (int32_t)gy, ramp[v]);
            }
        x += (int32_t)adv;
    }
#ifdef LNP_CUT_CHECK
    if (lnp_clipped)                                     /* (a pixel of it past the canvas' left or right edge) */
        LNP_CUT("edge", s0, x0, (int32_t)cv_w);
#endif
    return x;
}

static int32_t text_w(const felucca_font_t *f, const char *s)
{
    int32_t w = 0;
    for (s = lnp_names(s); *s; s++) {                  /* (LIVEnPERF 1.1: GLO > SETUP NAMES) */
        uint32_t gw, sh;
        if (lng_on && lng_hit && (uint8_t)*s >= 0x80u && lng_glyph(&s, f->h > 16u, &gw, &sh))
            w += (int32_t)gw;                          /* (2.5) a language pack's letter */
        else
            w += f->adv[glyph(f, (uint8_t)*s)];
    }
    return w;
}
#ifdef LNP_CUT_CHECK
#include <stdio.h>
static char lnp_cuts[512][80];
static uint32_t lnp_ncut;
static void lnp_cut_dump(void)
{
    uint32_t i;
    for (i = 0; i < lnp_ncut; i++)
        printf("CUT %s\n", lnp_cuts[i]);
}
static void lnp_cut(const char *kind, const char *s, int32_t a, int32_t b)
{
    char e[80];
    uint32_t i;
#ifdef LNP_CUT_WHERE                                    /* (-O0: where it was cut, for addr2line) */
    snprintf(e, sizeof e, "%s [%s] %d/%d %p %p", kind, s, (int)a, (int)b, __builtin_return_address(0), __builtin_return_address(1));
#else
    snprintf(e, sizeof e, "%s [%s] %d/%d", kind, s, (int)a, (int)b);
#endif
    for (i = 0; i < lnp_ncut; i++)
        if (str_eq(lnp_cuts[i], e))
            return;
    if (!lnp_ncut)
        atexit(lnp_cut_dump);
    if (lnp_ncut < 512u)
        str_cpy(lnp_cuts[lnp_ncut++], e, sizeof e);
}
#endif

/* one-shot: text in a box, cleared to black, blitted */
static void draw_text_box(uint32_t x, uint32_t y, uint32_t w, const felucca_font_t *f, const char *s,
                          uint16_t c, int align)
{
    int32_t tw = text_w(f, s), tx = 0;
    cv_begin(w, f->h, C_BLACK);
    if (align == 1)
        tx = ((int32_t)w - tw) / 2;
    else if (align == 2)
        tx = (int32_t)w - tw;
    cv_text(tx, 0, f, s, c);
    cv_blit(x, y);
    lcd_sync();                     /* one-shots (boot, crash, UBOOT, update) finish here */
}
