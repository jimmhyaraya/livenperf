/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.0 (Jim 2026-12-17): FM6's algorithm drawn on the unit's screen (lnp_pages.c lnp_alg_draw, the ALG cell of
 * FM6's page 1 and the knob's large view). Checks:
 *   1. each of the 32 algorithms: the carriers (FM6_ALG's out bus 0) on the bottom row, every modulator above each
 *      operator it feeds, no two operators in the same place, nothing drawn outside the box given; DX7 algorithms 1,
 *      5 and 32 as the manual draws them
 *   2. on the screen: FM6's EDIT 1 draws it in the ALG cell (ALG = PAT: the patch's own algorithm, "PAT n"); another
 *      engine's page, FM6's EDIT 2, the drum track: not
 *   lnp_alg_test [DIR]    DIR: alg-01.ppm .. alg-32.ppm and the page, to look at */
#define LNP_ALG_TEST 1
#include "editor_host.c"
#include <string.h>

static int fails;
#define FAIL(...) (printf("lnp_alg_test: FAIL "), printf(__VA_ARGS__), printf("\n"), fails++)

static uint32_t page_titled(const char *ti)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (!strcmp(PAGES[i].title, ti))
            return i;
    return 0xFFu;
}
static void go(uint32_t page)
{
    lnp_stage = 0, ui.home = 0, ui.menu = 0;
    lnp_gd = 0;
    open_family(PAGES[page].fam);
    ui.page = (uint8_t)page;
    ui.fam_last[PAGES[page].fam] = (uint8_t)page;
    page_entered();
    ui.msg_t = 0;
    ui.force = 1;
    ui_frame();
    ui_frame();
}
static void ppm_screen(const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    unsigned i;
    if (!dir)
        return;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    if (!(f = fopen(path, "wb")))
        return;
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t q = swap16(screen[i]);
        uint8_t rgb[3] = {(uint8_t)((q >> 11) * 255 / 31), (uint8_t)(((q >> 5) & 63) * 255 / 63), (uint8_t)((q & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
static void ppm_canvas(const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    unsigned i;
    if (!dir)
        return;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    if (!(f = fopen(path, "wb")))
        return;
    fprintf(f, "P6\n%u %u\n255\n", (unsigned)cv_w, (unsigned)cv_h);
    for (i = 0; i < cv_w * cv_h; i++) {
        uint16_t q = swap16(cv_px[i]);
        uint8_t rgb[3] = {(uint8_t)((q >> 11) * 255 / 31), (uint8_t)(((q >> 5) & 63) * 255 / 63), (uint8_t)((q & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

/* 1. the layout of each algorithm, at the cell's size and at the large view's */
static void t_layouts(const char *dir)
{
    static const struct { int32_t x, y, w, h; } BOX[2] = {{6, 17, 110, 46}, {100, 10, 132, 84}};
    uint32_t a, k, j, b, x, y;
    for (b = 0; b < 2u; b++)
        for (a = 0; a < 32u; a++) {
            uint32_t car = fm6_carriers(a), seen = 0;
            cv_begin(240, 120, C_BLACK);
            cv_oy = 0;
            lnp_alg_draw(a, BOX[b].x, BOX[b].y, BOX[b].w, BOX[b].h, C_WHITE);
            for (k = 0; k < 6u; k++) {
                if (((car >> k) & 1u) != (lnp_alg_t_dep[k] == 0u))
                    FAIL("alg %u: operator %u carrier %u, row %u", a + 1u, 6u - k, (car >> k) & 1u, lnp_alg_t_dep[k]);
                for (j = 0; j < 6u; j++)
                    if (((lnp_alg_t_tg[k] >> j) & 1u) && lnp_alg_t_dep[k] <= lnp_alg_t_dep[j])
                        FAIL("alg %u: operator %u feeds %u but is not above it", a + 1u, 6u - k, 6u - j);
                for (j = 0; j < k; j++)
                    if (lnp_alg_t_cx[k] == lnp_alg_t_cx[j] && lnp_alg_t_dep[k] == lnp_alg_t_dep[j])
                        FAIL("alg %u: operators %u and %u in one place", a + 1u, 6u - k, 6u - j);
                seen |= lnp_alg_t_tg[k];
            }
            for (y = 0; y < cv_h; y++)                   /* nothing outside its box (the bracket: 3 px right, 2 up) */
                for (x = 0; x < cv_w; x++)
                    if (cv_px[y * cv_w + x] != swap16(C_BLACK) &&
                        ((int32_t)x < BOX[b].x || (int32_t)x > BOX[b].x + BOX[b].w + 3 || (int32_t)y < BOX[b].y - 3 ||
                         (int32_t)y >= BOX[b].y + BOX[b].h)) {
                        FAIL("alg %u (%s): a pixel at %u,%u outside its box", a + 1u, b ? "large" : "cell", x, y);
                        y = cv_h;
                        break;
                    }
            {
                char nm[16];
                snprintf(nm, sizeof nm, "alg%s-%02u", b ? "L" : "", a + 1u);
                ppm_canvas(dir, nm);
            }
        }
    /* DX7 1: 2 -> 1, 6 -> 5 -> 4 -> 3 (6 feeds back); 5: three pairs; 32: six carriers */
    lnp_alg_draw(0, 6, 17, 110, 46, C_WHITE);
    if (lnp_alg_t_tg[4] != 1u << 5 || lnp_alg_t_tg[0] != 1u << 1 || lnp_alg_t_tg[1] != 1u << 2 || lnp_alg_t_tg[2] != 1u << 3 ||
        lnp_alg_t_dep[0] != 3u)
        FAIL("alg 1: not 2>1, 6>5>4>3");
    lnp_alg_draw(4, 6, 17, 110, 46, C_WHITE);
    if (lnp_alg_t_tg[0] != 1u << 1 || lnp_alg_t_tg[2] != 1u << 3 || lnp_alg_t_tg[4] != 1u << 5)
        FAIL("alg 5: not 2>1, 4>3, 6>5");
    lnp_alg_draw(31, 6, 17, 110, 46, C_WHITE);
    for (k = 0; k < 6u; k++)
        if (lnp_alg_t_dep[k] || lnp_alg_t_tg[k])
            FAIL("alg 32: operator %u not a carrier alone", 6u - k);
    printf("lnp_alg_test: 1. 32 algorithms laid out (the cell and the large view)\n");
}

/* 2. the page: FM6's first row draws it while ALG is turned (2.7; before: EDIT 1, always); ALG = PAT shows the patch's */
static uint32_t cell_ink(void)                           /* the ALG cell's lit pixels, the graph's top-left quarter */
{
    uint32_t x, y, n = 0;
    for (y = G_OY + 20; y < G_OY + 62; y++)
        for (x = 6; x < 118; x++)
            n += screen[y * 240u + x] != swap16(C_BLACK);
    return n;
}
static void t_page(const char *dir)
{
    uint32_t e1 = page_titled("PANEL"), e2 = e1 + 1u, pat, a, pi, n0;   /* (2.7: the panel's first two rows; ALG is the
                                                         * first row's KNOB 1, drawn large while its value is lit) */
    if (e1 == 0xFFu) {
        FAIL("no PANEL page");
        return;
    }
    song.sel = 0;
    for (pi = 0; pi < ENGINES[ENGI_FM6]->npresets; pi++) {
        host_preset(&trk[0], ENGI_FM6, pi);
        trk[0].p[P_E0] = 0;                              /* ALG = PAT */
        go(e1);
        ui.hot_col = 0, ui.hot_t = 40;                   /* (KNOB 1 just turned) */
        ui_frame();
        ui_frame();
        if (!lnp_alg_on() || !lnp_panel_pic())
            FAIL("preset %u: the first row of FM6 not seen as the ALG page", pi);
        a = lnp_alg_now(&pat);
        if (!pat || a != (fm6_patch[0][FP_ALG] & 31u))
            FAIL("preset %u: ALG = PAT drew %u, the patch's is %u", pi, a + 1u, (fm6_patch[0][FP_ALG] & 31u) + 1u);
        n0 = cell_ink();
        if (n0 < 60u)
            FAIL("preset %u: the ALG cell nearly empty (%u px)", pi, n0);
        if (!pi)
            ppm_screen(dir, "page-fm6-pat");
        trk[0].p[P_E0] = 32;                             /* ALG 32: six carriers, one row */
        ui.hot_col = 0, ui.hot_t = 40;
        ui.force = 1;
        ui_frame();
        a = lnp_alg_now(&pat);
        if (pat || a != 31u)
            FAIL("preset %u: ALG 32 drew %u", pi, a + 1u);
        if (cell_ink() == n0)
            FAIL("preset %u: ALG 32 drawn as PAT's", pi);
        if (!pi)
            ppm_screen(dir, "page-fm6-32");
    }
    go(e2);
    if (lnp_alg_on())
        FAIL("FM6's EDIT 2 taken for the ALG page");
    host_preset(&trk[0], 0, 0);                          /* (another engine: its page 1 as before) */
    go(e1);
    if (lnp_alg_on())
        FAIL("engine 0's EDIT 1 taken for FM6's");
    printf("lnp_alg_test: 2. FM6's EDIT 1 draws the algorithm (%u presets, PAT and 32); other pages not\n",
           ENGINES[ENGI_FM6]->npresets);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : 0;
    harness_init();
    ui_frame();
    t_layouts(dir);
    t_page(dir);
    printf("lnp_alg_test: %s (%d failed)\n", fails ? "FAILED" : "OK", fails);
    return fails != 0;
}
