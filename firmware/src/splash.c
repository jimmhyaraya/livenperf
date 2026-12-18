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
 * and its amp left, a keyboard right, and the wordmark under it (lnp_splash.h, tools/gen_lnp_splash.py: 64 colours, runs
 * per row, ~15.8 KB); the lines under it as text, so the version is the build's. The picture goes through the canvas in
 * strips (CV_MAX rows of 240 at most) */
#include "lnp_splash.h"
UI_SMALL static const uint8_t *lnp_spl_rows(const uint8_t *p, uint32_t rows)   /* into the canvas begun; p after them */
{
    uint32_t i = 0, end, x, n, b;
    uint16_t c;
    for (end = rows * LNP_SPL_W; i < end;) {
        for (x = 0; x < LNP_SPL_W; x += n) {
            b = *p++;
            n = b & 3u;
            if (!n)
                n = *p++;
            if (n > LNP_SPL_W - x)
                n = LNP_SPL_W - x;                      /* (never: a row ends with its runs) */
            c = swap16(LNP_SPL_PAL[(b >> 2) % (sizeof LNP_SPL_PAL / sizeof LNP_SPL_PAL[0])]);
            for (b = 0; b < n; b++)
                cv_px[i++] = c;
        }
    }
    return p;
}

UI_SMALL static const char *lnp_version(void) { return "v" LNP_VERSION LNP_TEST_TAG; }   /* (GLO > INFO) */
/* the boot screen: the picture (the stage, the wordmark), who made it, the version (2.1, Jim: the credits to SLOOP
 * and Felucca only in GLO > INFO and the documentation, the band with room) */
UI_SMALL static void sloop_splash(void)
{
    static const char *const T[2] = {"by jimmhy araya", "v" LNP_VERSION LNP_TEST_TAG};
    static const uint8_t Y[2] = {8, 30};
    const uint16_t C[2] = {RGB(197, 198, 205), RGB(176, 112, 32)};
    const uint8_t *p = LNP_SPL;
    uint32_t i, y, n;
    for (y = 0; y < LNP_SPL_H; y += n) {
        n = LNP_SPL_H - y < CV_MAX / LNP_SPL_W ? LNP_SPL_H - y : CV_MAX / LNP_SPL_W;
        cv_begin(LNP_SPL_W, n, C_BLACK);
        p = lnp_spl_rows(p, n);
        cv_blit(0, y);
    }
    cv_begin(240, 240u - LNP_SPL_H, C_BLACK);
    for (i = 0; i < 2u; i++)
        cv_text(120 - text_w(&FONT_S, T[i]) / 2, Y[i], &FONT_S, T[i], C[i]);
    cv_blit(0, LNP_SPL_H);
}
