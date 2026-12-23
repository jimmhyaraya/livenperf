/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7: a synth's panel on the pages (Jim 2026-12-23: the J Edition's way of editing an engine, one list for
 * both firmwares). The real firmware on the editor's harness, the FM-1's panel, the J-106 (shared/engines/
 * je_106_panel.h through eng_dco.c):
 *   1. EDIT opens the panel's first row; its pages are the list's rows with a knob, in the list's order, and no other
 *      EDIT page of the engine is left (the old EDIT 1, EDIT 2, MORE); the footer counts the panel's pages, EDIT k/n
 *   2. KNOB 1-4 turn the lit row's values, the list's; a place the list leaves empty turns nothing
 *   3. SELECT goes a row on and back, stopping at the ends; EDIT again goes on and comes round to the first
 *   4. every value of the engine's old pages is on the panel (none is lost with them)
 *   5. an engine with no list keeps its pages: EDIT 1 first
 *   6. the list itself: three letters, a name under the knob of at most 7, a section for each */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "editor_host.c"

static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; edges_btn |= 1u << panel.btn[b]; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); }
static void press(uint32_t b) { bdown(b); frames(3); bup(b); frames(3); }
static void knob(uint32_t e, int32_t s) { encs[panel.enc[e]] += s; frames(3); fm1_ms += 500; frames(2); }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
                           fails++; } } while (0)
static void engine(uint32_t e) { set_engine_of(TSEL, e); apply_preset_to(TSEL, 0); TSEL->engine = TSEL->eng_req; frames(10); }
static int row(void) { return lnp_panel_row(cur_page()); }
static uint32_t sum(void) { uint32_t i, h = 0; for (i = 0; i < P_NALL; i++) h = h * 31u + (uint16_t)TSEL->p[i]; return h; }

/* the list once more, as text: what the firmware's table drops */
static int nlab, nbad;
#define JE_PANEL(logo, model)
#define JE_PAGE(t)
#define JE_KNOB(lab, name, v, show) nlab++, nbad += strlen(lab) != 3 || !name[0] || show > 3;
#define JE_DIAL(s, n) nbad += !n[0] || strlen(n) > 7 || !s[0];
#define JE_KNOB_NONE nlab++;
#define JE_PAD(n, name, lab, f)
#define JE_SEQ(name)
static void list_check(void)
{
#include "../shared/engines/je_106_panel.h"
}

int main(void)
{
    const synpanel_t *pn = ENGINES[ENGI_DCO]->panel;
    uint32_t i, k, n, rows = 0, first = 0xFF, seen = 0;
    int r0;
    harness_init();
    frames(10);
    engine(ENGI_DCO);
    CHECK(pn && lnp_panel_pages(pn) >= 1u, "the J-106 has a panel");
    press(B_EDIT);
    /* 1 */
    for (i = 0; i < P_PKN / 4u; i++) {
        uint32_t any = 0;
        for (k = 0; k < 4u; k++)
            any |= pn->title[i / 2u] && pn->k[i * 4u + k].id != 0xFFu;
        if (any && first == 0xFFu)
            first = i;
        rows += any;
    }
    CHECK(row() == (int)first, "EDIT: the first row with a knob (%d, %u)", row(), first);
    for (i = 0, n = 0; i < NPAGES; i++)
        if (PAGES[i].fam == FAM_EDIT && page_shown(&PAGES[i])) {
            n++;
            CHECK(PAGES[i].scope != SC_ENGINE && !(PAGES[i].id[0] >= P_X0 && PAGES[i].id[0] < P_NALL),
                  "no old EDIT page left (%s)", PAGES[i].title);
            seen += PAGES[i].id[0] >= P_PK0 && PAGES[i].id[0] < P_PK0 + P_PKN;
        }
    CHECK(seen == rows, "a page a row with a knob (%u pages, %u rows)", seen, rows);
    lnp_view_foot_now();
    CHECK(!strcmp(lnp_view.title, "EDIT") && lnp_view.k == 1u && lnp_view.n == lnp_panel_pages(pn) + n - rows,
          "the footer: EDIT 1/%u (%s %u/%u)", lnp_panel_pages(pn) + n - rows, lnp_view.title, (unsigned)lnp_view.k, (unsigned)lnp_view.n);
    /* 2 */
    for (k = 0; k < 4u; k++) {
        uint32_t id = pn->k[first * 4u + k].id, h = sum();
        int16_t v0 = id != 0xFFu ? TSEL->p[id] : 0;
        knob(EN_K1 + k, TSEL->p[id != 0xFFu ? id : 0] > 60 ? -3 : 3);
        if (id == 0xFFu)
            CHECK(sum() == h, "KNOB %u: an empty place, nothing turned", k + 1u);
        else {
            int16_t v1 = TSEL->p[id];
            CHECK(v1 != v0, "KNOB %u turns the list's value %u (%d)", k + 1u, id, v0);
            TSEL->p[id] = v0;
            CHECK(sum() == h, "KNOB %u: and no other", k + 1u);
            TSEL->p[id] = v1;
        }
    }
    /* 3 */
    r0 = row();
    for (i = 1; i < rows; i++) {
        int was = row();
        knob(EN_PRESET, 1);
        CHECK(row() > was, "SELECT: the next row (%d after %d)", row(), was);
    }
    if (n > rows) {                                      /* (the pages every sound has follow: VOICE ...) */
        knob(EN_PRESET, 1);
        fm1_ms += 3000; frames(2); ui.msg_t = 0; ui.force = 1; frames(3);
        lnp_view_foot_now();
        CHECK(row() < 0 && lnp_view.k == lnp_panel_pages(pn) + 1u && lnp_view.n == lnp_panel_pages(pn) + n - rows,
              "after the panel: the next page, counted on (%s %u/%u)", lnp_view.title, (unsigned)lnp_view.k, (unsigned)lnp_view.n);
        knob(EN_PRESET, -1);
    }
    for (i = 1; i < rows; i++)
        knob(EN_PRESET, -1);
    CHECK(row() == r0, "SELECT back to the first row (%d)", row());
    knob(EN_PRESET, -1);
    CHECK(row() == r0, "SELECT stops at the first row");
    for (i = 0; i < n; i++) {
        int was = row();
        press(B_EDIT);
        CHECK(i + 1u < rows ? row() > was : i + 1u < n ? row() < 0 : row() == r0, "EDIT: the next page, round to the first (%d after %d)", row(), was);
    }
    /* 4 */
    for (i = 0; i < 8u + (uint32_t)ENGINES[ENGI_DCO]->xn; i++) {
        uint32_t id = i < 8u ? P_E0 + i : P_X0 + (i - 8u), on = 0;
        for (k = 0; k < P_PKN; k++)
            on |= pn->k[k].id == id;
        CHECK(on, "the engine's value %u is on the panel", id);
    }
    /* 5 */
    engine(0);                                           /* (ANALOG) */
    press(B_HOME); press(B_EDIT);
    CHECK(row() < 0 && cur_page()->scope == SC_ENGINE && cur_page()->id[0] == P_E0, "ANALOG: EDIT 1 first (%s)", cur_page()->title);
    /* 6 */
    list_check();
    CHECK(nlab % 8 == 0 && nlab / 8 == (int)lnp_panel_pages(pn) && !nbad, "the list: pages of eight, names that fit (%d, %d bad)", nlab, nbad);
    printf(fails ? "FAILED: %d\n" : "PASS: the J-106's panel on the pages\n", fails);
    return fails != 0;
}
