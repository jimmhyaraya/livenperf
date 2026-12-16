/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0-A A5: the page's model for a port (lnp_view.h, lnp_view.c), on the real firmware (the editor's harness:
 * ui_input, ui_draw, the songs). Built with LNP_VIEW 1, as a port builds it.
 *   1. a sound's page: the four columns as draw_column got them (label, value, unit, gauge), the title without its
 *      k / n and the k / n apart, the footer's track and sound; "now" while it is on screen
 *   2. ver: the same frame again changes nothing; a knob turned changes it
 *   3. the setlist (SETLIST, GR_LSET): its rows (tag, name, the selected one), kept on the frames it is not drawn
 *      again, dropped when the screen is another
 *   4. GLO: the title is GLO's page name, k / n its place
 *   5. lnp_view_head: BPM, the transport, the set, SHOW, the message */
#define LNP_ATUN 1
#define LNP_VIEW 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_view: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint32_t page_of(uint32_t graph, uint32_t fam)    /* the first page with this graph (GR_NONE: of this family) */
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (graph != GR_NONE ? PAGES[i].graph == graph : PAGES[i].fam == fam)
            return i;
    return 0xFFu;
}
static void go(uint32_t page)
{
    lnp_stage = 0, ui.home = 0, ui.menu = 0;
    ui.page = (uint8_t)page;
    ui.force = 1;
    ui_frame();
    ui_frame();
}

static void sound_page(void)
{
    uint32_t p = page_of(GR_NONE, FAM_ENV), v, c;
    lnp_vhead_t h;
    CHECK(p != 0xFFu, "no ENV page");
    go(p);
    CHECK(lnp_view_cols_now() && lnp_view_foot_now(), "ENV: columns and footer drawn this frame");
    for (c = 0; c < 4u; c++)
        CHECK(lnp_view.col[c].lb[0] && lnp_view.col[c].ratio >= -1 && lnp_view.col[c].ratio <= 1000,
              "ENV column %u (%s %s, %d)", c, lnp_view.col[c].lb, lnp_view.col[c].val, lnp_view.col[c].ratio);
    CHECK(!strcmp(lnp_view.col[0].lb, ui.big_l[0]) || !strncmp(lnp_view.col[0].lb, ui.big_l[0], strlen(ui.big_l[0])),
          "column 0 as the FM-1 drew it (%s / %s)", lnp_view.col[0].lb, ui.big_l[0]);
    CHECK(lnp_view.title[0] && !strchr(lnp_view.title, '/') && lnp_view.n >= 1u && lnp_view.k >= 1u &&
          lnp_view.k <= lnp_view.n, "ENV: title %s, %u/%u", lnp_view.title, lnp_view.k, lnp_view.n);
    CHECK(lnp_view.track == song.sel, "the footer's track");
    v = lnp_view.ver;
    ui_frame();
    CHECK(lnp_view.ver == v, "a frame with nothing changed changes ver (%u -> %u)", v, lnp_view.ver);
    encs[EN_K1] = 3;                                     /* KNOB 1 */
    ui_frame();
    ui_frame();
    CHECK(lnp_view.ver != v, "KNOB 1 turned: ver the same");
    lnp_view_head(&h);
    CHECK(h.bpm == (uint16_t)song.g[G_BPM] && !h.stage && !h.show, "the head on a page (BPM %u)", h.bpm);
}

static void glo_page(void)
{
    uint32_t p = page_of(GR_LPLAY, 0);
    CHECK(p != 0xFFu, "no GLO > PLAY page");
    go(p);
    CHECK(lnp_view_foot_now() && lnp_view.n > 1u && lnp_view.k >= 1u, "GLO: k / n (%s %u/%u)", lnp_view.title,
          lnp_view.k, lnp_view.n);
    CHECK(lnp_view_cols_now() && !strcmp(lnp_view.col[0].lb, "QUANT"), "GLO > PLAY: QUANT (%s)", lnp_view.col[0].lb);
}

static void set_list(void)
{
    uint32_t p = page_of(GR_LSET, 0), i, n;
    char nm[13];
    CHECK(p != 0xFFu, "no SETLIST page");
    go(p);
    CHECK(lnp_view_rows_now(), "SETLIST: rows (%u)", lnp_view.nrows);
    n = lnp_view.nrows;
    CHECK(n >= 1u && lnp_view.sel < n && lnp_view.row[lnp_view.sel].sel, "SETLIST: one row selected (%u of %u)",
          lnp_view.sel, n);
    for (i = 0; i < n; i++)
        if (lnp_view.row[i].tag[0] && strcmp(lnp_view.row[i].tag, "+") && i < lnp_set.n) {
            lnp_name(lnp_set.slot[i], nm);
            CHECK(!strncmp(lnp_view.row[i].nm, nm, 8), "SETLIST row %u: %s (the set's %s)", i, lnp_view.row[i].nm, nm);
            break;
        }
    ui_frame();
    ui_frame();
    CHECK(lnp_view_rows_now() && lnp_view.nrows == n, "SETLIST: the rows kept on frames it is not drawn");
    go(page_of(GR_NONE, FAM_ENV));
    CHECK(!lnp_view_rows_now(), "ENV: the setlist's rows still shown as this screen's");
}

static void head(void)
{
    lnp_vhead_t h;
    song.g[G_BPM] = 123;
    ui_message("HELLO");
    lnp_view_head(&h);
    CHECK(h.bpm == 123u && !strcmp(h.msg, "HELLO") && h.set_n == lnp_set.n && h.beats >= 2u,
          "head: BPM %u, msg %s, set %u", h.bpm, h.msg, h.set_n);
    CHECK(h.screen[0], "head: the screen's name");
}

int main(void)
{
    harness_init();
    ui_frame();
    sound_page();
    glo_page();
    set_list();
    head();
    if (fails)
        return 1;
    printf("lnp_view: ok (columns, title k/n, footer, rows, head)\n");
    return 0;
}
