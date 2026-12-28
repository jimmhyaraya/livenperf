/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF boot splash (fork of SLOOP, based on Felucca): the picture (1.4.2), the author, the lineage, the version. */
#ifndef UI_SMALL                 /* compiled for size: not the audio path (gfx.c UI_SMALL); the host tests: nothing */
#define UI_SMALL
#endif

#define LNP_NAME    "LIVEnPERF"
#ifndef LNP_VERSION                      /* (a release build: the package's, tools/build.py --release) */
#include "lnp_ver.h"
#define LNP_VERSION LNP_DEV_VERSION      /* (2.2: a development build's "X.Y-DEV", lnp_ver.h; was "0.9" since 0.9) */
#endif
#if LNP_TEST
#define LNP_TEST_TAG " TEST"                             /* (the hardware tests' build: lnp_test.c) */
#else
#define LNP_TEST_TAG ""
#endif

/* LIVEnPERF 1.4.2 (Jim 2026-12-15, approved): the boot screen a picture, a stage with the M2 mic in the middle, a guitar
 * and its amp left, a keyboard right, and the wordmark under it (lnp_splash.h, tools/gen_lnp_splash.py: 64 colours, 2.6:
 * a range coder's, 6 KB, was 15.8 in runs, the same picture); the lines under it as text, so the version is the build's. The picture goes through the canvas in
 * strips (CV_MAX rows of 240 at most) */
#ifndef FELUCCA_LOGO_TEXT                /* 1: a build whose flash is full (tools/build.py), the wordmark as text, no picture */
#define FELUCCA_LOGO_TEXT 0
#endif
#if !FELUCCA_LOGO_TEXT
#include "lnp_splash.h"
typedef struct {
    const uint8_t *p;
    uint32_t rng, code;
    uint16_t pr[192];                                    /* the chances of a 0, 12 bits: "as the left", "as above", colour */
    uint8_t row[3][LNP_SPL_W + 3u];                      /* this row and the two before, two pixels in (0 past the edges) */
} lnp_spl_t;
UI_SMALL static uint32_t lnp_spl_bit(lnp_spl_t *s, uint32_t c)
{
    uint32_t p = s->pr[c], b = (s->rng >> 12) * p, r = s->code >= b;
    if (r) {
        s->code -= b;
        s->rng -= b;
        s->pr[c] = (uint16_t)(p - (p >> 4));
    } else {
        s->rng = b;
        s->pr[c] = (uint16_t)(p + ((4096u - p) >> 4));
    }
    for (; s->rng < 1u << 24; s->rng <<= 8)
        s->code = s->code << 8 | *s->p++;
    return r;
}
UI_SMALL static void lnp_spl_open(lnp_spl_t *s)
{
    uint32_t i;
    memset(s, 0, sizeof *s);
    s->p = LNP_SPL;
    s->rng = 0xFFFFFFFFu;
    for (i = 0; i < 4u; i++)
        s->code = s->code << 8 | *s->p++;
    for (i = 0; i < 192u; i++)
        s->pr[i] = 2048;
}
UI_SMALL static void lnp_spl_row(lnp_spl_t *s, uint32_t y, uint16_t *out)     /* row y (0, 1, 2.. in order) */
{
    uint8_t *r = s->row[y % 3u] + 2;
    const uint8_t *a = s->row[(y + 2u) % 3u] + 2, *aa = s->row[(y + 1u) % 3u] + 2;
    uint32_t x, c, v;
    for (x = 0; x < LNP_SPL_W; x++) {
        uint32_t l = r[(int32_t)x - 1], u = a[x], ul = a[(int32_t)x - 1];
        c = (uint32_t)(l == u) | (uint32_t)(l == ul) << 1 | (uint32_t)(u == ul) << 2 | (uint32_t)(u == a[x + 1u]) << 3 |
            (uint32_t)(l == r[(int32_t)x - 2]) << 4 | (uint32_t)(u == aa[x]) << 5;
        if (lnp_spl_bit(s, c))
            v = l;
        else if (u != l && lnp_spl_bit(s, 64u + c))
            v = u;
        else {
            for (v = 1; v < 64u;)
                v = v * 2u + lnp_spl_bit(s, 128u + v);
            v &= 63u;
        }
        r[x] = (uint8_t)v;
        out[x] = swap16(LNP_SPL_PAL[v]);
    }
}
_Static_assert(sizeof LNP_SPL_PAL / sizeof LNP_SPL_PAL[0] == 64u, "an index of 6 bits");
#else
#define LNP_SPL_W 240u
#define LNP_SPL_H 187u
#endif

UI_SMALL static const char *lnp_version(void) { return "v" LNP_VERSION LNP_TEST_TAG; }   /* (GLO > INFO) */
/* the boot screen: the picture (the stage, the wordmark), who made it, the version (2.1, Jim: the credits to SLOOP
 * and Felucca only in GLO > INFO and the documentation, the band with room) */
UI_SMALL static void sloop_splash(void)
{
    static const char *const T[2] = {"by jimmhy araya, jaime medel", "v" LNP_VERSION LNP_TEST_TAG};
    static const uint8_t Y[2] = {8, 30};
    const uint16_t C[2] = {RGB(197, 198, 205), RGB(176, 112, 32)};
#if FELUCCA_LOGO_TEXT
    uint32_t i;
    lcd_fill(0, 0, LNP_SPL_W, LNP_SPL_H, C_BLACK);
    cv_begin(240, 40, C_BLACK);
    cv_text(120 - text_w(&FONT_L, LNP_NAME) / 2, 4, &FONT_L, LNP_NAME, C[0]);
    cv_blit(0, 80);
#else
    lnp_spl_t s;
    uint32_t i, y, n;
    lnp_spl_open(&s);
    for (y = 0; y < LNP_SPL_H; y += n) {
        n = LNP_SPL_H - y < CV_MAX / LNP_SPL_W ? LNP_SPL_H - y : CV_MAX / LNP_SPL_W;
        cv_begin(LNP_SPL_W, n, C_BLACK);
        for (i = 0; i < n; i++)
            lnp_spl_row(&s, y + i, cv_px + i * LNP_SPL_W);
        cv_blit(0, y);
    }
#endif
    cv_begin(240, 240u - LNP_SPL_H, C_BLACK);
    for (i = 0; i < 2u; i++)
        cv_text(120 - text_w(&FONT_S, T[i]) / 2, Y[i], &FONT_S, T[i], C[i]);
    cv_blit(0, LNP_SPL_H);
}
