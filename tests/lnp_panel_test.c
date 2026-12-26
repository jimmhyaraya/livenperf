/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7: a synth's panel on the pages (Jim 2026-12-23: the J Edition's way of editing an engine, one list for
 * both firmwares). The real firmware on the editor's harness, the FM-1's panel, the J-106 (shared/engines/
 * je_106_panel.h through eng_dco.c):
 *   1. EDIT opens the panel's first row; its pages are the list's rows with a knob, in the list's order, and no other
 *      EDIT page of the engine is left (the old EDIT 1, EDIT 2, MORE); the footer counts the panel's pages, EDIT k/n
 *   2. KNOB 1-4 turn the lit row's values, the list's; a place the list leaves empty turns nothing
 *   3. SELECT goes a row on and back, stopping at the ends; EDIT again goes on and comes round to the first
 *   4. every value of the engine's old pages is on the panel (none is lost with them)
 *   5. the values as shown: 0.0 .. 10, a signed one on the same scale (-10 .. 10), words cut to four letters; RANGE is
 *      the transpose in octaves: 16', 8', 4', a detent each, from a value between to the nearest octave that way
 *   6. an engine with no list: its EDIT 1 and EDIT 2 are the two rows of one page, 0 .. 100, no value lost
 *   7. the list itself: three letters a knob, pages of eight; the words: a name under a knob at most 7 letters
 *   8. LNP_PANEL_SHORT (the FM-1, Jim 2026-12-23): no name under a knob is built; there the value's own short label
 *      (CUT); the sections' names as the list has them. Run both ways (run_tests.sh)
 *   9. a value turned draws its own knob and the large line only
 *  10. .. and every knob whose words changed with it: the pieces drawn are what the whole screen drawn again gives */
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
#if LNP_PANEL_SHORT
#define JE_DIAL(s, n) nbad += !JE_NAMES[JE_N_##s][0] || JE_N_##s >= JE_N_SEC;
#else
#define JE_DIAL(s, n) nbad += strlen(JE_NAMES[JE_N_##n]) > 7 || !JE_NAMES[JE_N_##s][0] || JE_N_##s >= JE_N_SEC;
#endif
#define JE_KNOB_NONE nlab++;
#define JE_PAD(n, name, lab, f)
#define JE_SEQ(name)
static void list_check(void)
{
#include "../shared/engines/je_106_panel.h"
}
static uint32_t rowpg[P_PKN / 4u], rows, npages;                  /* the panel's rows shown (PAGES' places), EDIT's pages in all */
static void count(void)
{
    uint32_t i;
    rows = npages = 0;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == FAM_EDIT && page_shown(&PAGES[i])) {
            npages++;
            CHECK(PAGES[i].scope != SC_ENGINE, "no old EDIT page left (%s)", PAGES[i].title);
            if (PAGES[i].id[0] >= P_PK0 && PAGES[i].id[0] < P_PK0 + P_PKN)
                rowpg[rows++] = i;
        }
}
/* (2.7) the values the panel's places over several move (core.h synsw_t): each set to its ends from the sound as it is */
static uint8_t reach[P_NALL];
static void reached(uint32_t e)
{
    const synpanel_t *q = ENGINES[e]->panel;
    uint32_t i, j;
    int32_t v;
    int16_t keep[P_NALL];
    const char *old;
    memset(reach, 0, sizeof reach);
    memcpy(keep, TSEL->p, sizeof keep);
    for (i = 0; q && ENGINES[e]->sw && i < q->n; i++)
        if (q->k[i].id >= P_SW0 && q->k[i].id < P_SW0 + P_SWN) {
            for (v = 0; v < 2; v++) {
                ENGINES[e]->sw->v(TSEL->p, q->k[i].id - P_SW0, v ? ENGINES[e]->sw->sw[q->k[i].id - P_SW0].top : 0, &old);
                for (j = 0; j < P_NALL; j++)
                    reach[j] |= TSEL->p[j] != keep[j];
            }
            memcpy(TSEL->p, keep, sizeof keep);
        }
}
static void all_on(uint32_t e)                           /* every value of the engine's EDIT pages is on a row, once */
{
    uint32_t i, r, k;
    reached(e);
    for (i = 0; i < 8u + (uint32_t)ENGINES[e]->xn && i < 16u; i++) {   /* (EDIT 1 .. 4; ENV FLT and the like stay) */
        uint32_t id = i < 8u ? P_E0 + i : P_X0 + (i - 8u), on = 0;
        const char *l = i < 8u ? ENGINES[e]->edit[i].label : eng_x(ENGINES[e], i - 8u)->label;
        if (!l || !l[0] || l[0] == '-' || (i >= 8u && !ENGINES[e]->panel))
            continue;
        for (r = 0; r < rows; r++)
            for (k = 0; k < 4u; k++)
                on += page_id(&PAGES[rowpg[r]], k) == id;
        for (r = 0, k = 0; r < P_PKN; r++)                 /* (a value with switches: a place each, LNP_SW) */
            k |= lnp_sw_at(e, r) && lnp_sw_at(e, r)->id == id;
        CHECK(on == 1u || (k && on >= 1u) || (!on && (reach[id] || (e == ENGI_POLYMOD && id == P_E5) ||   /* (J-PRO's ROUT: its destinations' switches) */
              (e == ENGI_PHASE && (id == P_E6 || id == P_E7 || id == P_X1 || id == P_X2)))),   /* (J-CZ1's of the engine before, that the instrument has not) */
              "%s: its value %s is on the panel once (%u)", ENGINES[e]->name, l, on);
    }
}
static const char *shown(uint32_t slot) { static char s[16]; lnp_panel_val(cur_page(), slot, s, 0); return s; }
static uint32_t go(uint32_t id)                          /* (EDIT's row with the value id; its knob, 9: none) */
{
    uint32_t r, k;
    press(B_HOME); press(B_EDIT);
    for (r = 0; r < 60u; r++) {
        for (k = 0; k < 4u; k++)
            if (page_id(cur_page(), k) == id)
                return k;
        knob(EN_SELECT, 1);
    }
    return 9u;
}

int main(void)
{
    const synpanel_t *pn = ENGINES[ENGI_DCO]->panel;
    uint32_t i, k, e;
    int r0;
    harness_init();
    frames(10);
    {   /* (the rows: P_PKN places, four a page, all of them in a line; ids that are no value's and not 0xFF) */
        uint32_t p, nr = 0;
        for (p = 0; p < NPAGES; p++)
            nr += PAGES[p].scope == SC_TRACK && PAGES[p].id[0] == P_PK0 + 4u * nr && PAGES[p].id[3] == P_PK0 + 4u * nr + 3u;
        CHECK(nr == P_PKN / 4u && P_PKN >= 48u && P_PK0 + P_PKN <= 0xFFu && P_PK0 >= P_NALL, "the panel's rows: %u of %u", (unsigned)nr, (unsigned)(P_PKN / 4u));
    }
    engine(ENGI_DCO);
    CHECK(pn && pn->n && pn->n % 8u == 0u, "the J-106 has a panel");
    press(B_EDIT);
    /* 1 */
    count();
    CHECK(rows && cur_page() == &PAGES[rowpg[0]] && row() >= 0, "EDIT: the first row with a knob (%d)", row());
    CHECK(rows > lnp_panel_pages(pn) - 1u && rows <= 2u * lnp_panel_pages(pn), "its rows (%u, %u pages)", rows, lnp_panel_pages(pn));
    lnp_view_foot_now();
    CHECK(!strcmp(lnp_view.title, "EDIT") && lnp_view.k == 1u && lnp_view.n == lnp_panel_pages(pn) + npages - rows,
          "the footer: EDIT 1/%u (%s %u/%u)", lnp_panel_pages(pn) + npages - rows, lnp_view.title, (unsigned)lnp_view.k, (unsigned)lnp_view.n);
    /* 2 */
    for (k = 0; k < 4u; k++) {
        uint32_t id = page_id(cur_page(), k), h = sum();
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
        knob(EN_SELECT, 1);
        CHECK(row() > was, "SELECT: the next row (%d after %d)", row(), was);
    }
    if (npages > rows) {                                 /* (the pages every sound has follow: VOICE ...) */
        knob(EN_SELECT, 1);
        fm1_ms += 3000; frames(2); ui.msg_t = 0; ui.force = 1; frames(3);
        lnp_view_foot_now();
        CHECK(row() < 0 && lnp_view.k == lnp_panel_pages(pn) + 1u && lnp_view.n == lnp_panel_pages(pn) + npages - rows,
              "after the panel: the next page, counted on (%s %u/%u)", lnp_view.title, (unsigned)lnp_view.k, (unsigned)lnp_view.n);
        knob(EN_SELECT, -1);
    }
    for (i = 1; i < rows; i++)
        knob(EN_SELECT, -1);
    CHECK(row() == r0, "SELECT back to the first row (%d)", row());
    knob(EN_SELECT, -1);
    CHECK(row() == r0, "SELECT stops at the first row");
    for (i = 0; i < npages; i++) {
        int was = row();
        press(B_EDIT);
        CHECK(i + 1u < rows ? row() > was : i + 1u < npages ? row() < 0 : row() == r0, "EDIT: the next page, round to the first (%d after %d)", row(), was);
    }
    /* 4 */
    all_on(ENGI_DCO);
    /* 5 (the first row: LFO RATE, LFO DELAY, DCO LFO, PWM; the last: RANGE, WAVE, VCA, CHORUS) */
    CHECK(page_id(cur_page(), 0) == P_LRATE && page_id(cur_page(), 2) == P_LD_PIT, "the first row: RATE .. LFO");
    TSEL->p[P_LRATE] = 0; CHECK(!strcmp(shown(0), "0.0"), "0 is 0.0 (%s)", shown(0));
    TSEL->p[P_LRATE] = 127; CHECK(!strcmp(shown(0), "10"), "the top is 10 (%s)", shown(0));
    TSEL->p[P_LRATE] = 64; CHECK(!strcmp(shown(0), "5.0"), "the middle is 5.0 (%s)", shown(0));
    { const param_desc_t *d = track_desc(TSEL, P_LD_PIT);
      CHECK(d->min < 0, "DCO LFO is signed");
      TSEL->p[P_LD_PIT] = 0; CHECK(!strcmp(shown(2), "0.0"), "a signed one: 0 is 0.0 (%s)", shown(2));
      TSEL->p[P_LD_PIT] = d->max; CHECK(!strcmp(shown(2), "10"), "its top is 10 (%s)", shown(2));
      TSEL->p[P_LD_PIT] = d->min; CHECK(!strcmp(shown(2), "-10"), "its bottom is -10 (%s)", shown(2));
      TSEL->p[P_LD_PIT] = (int16_t)(d->min / 2); CHECK(shown(2)[0] == '-' && shown(2)[1] >= '4' && shown(2)[1] <= '5' && shown(2)[2] == '.', "half way down: -5 (%s)", shown(2)); }
    for (i = 1; i < rows; i++)
        knob(EN_SELECT, 1);
    if (LNP_PANEL_SW)                                    /* (the FM-1: CHORUS' two switches are the row after) */
        knob(EN_SELECT, -1);
    CHECK(page_id(cur_page(), 0) == P_TRANS, "the last row: RANGE first");
    { static const int8_t FROM[6] = {0, 12, 0, -12, 5, -5}, STEP[6] = {1, 1, -1, -1, 1, -1}, TO[6] = {12, 12, -12, -12, 12, -12};
      static const char *const FT[3] = {"16'", "8'", "4'"};
      for (i = 0; i < 6u; i++) {
          TSEL->p[P_TRANS] = FROM[i];
          knob(EN_K1, STEP[i] * 3);
          CHECK(TSEL->p[P_TRANS] == TO[i], "RANGE: from %d a turn of %d: %d (%d)", FROM[i], STEP[i], TO[i], TSEL->p[P_TRANS]);
          CHECK(!strcmp(shown(0), FT[TO[i] / 12 + 1]), "RANGE %d is %s (%s)", TO[i], FT[TO[i] / 12 + 1], shown(0));
      }
      TSEL->p[P_TRANS] = 5; knob(EN_K1, -1); CHECK(TSEL->p[P_TRANS] == 0, "RANGE: from 5 down: 8' (%d)", TSEL->p[P_TRANS]);
      TSEL->p[P_TRANS] = 19; CHECK(!strcmp(shown(0), "+19") || !strcmp(shown(0), "19"), "another value: in semitones (%s)", shown(0));
      knob(EN_K1, 1); CHECK(TSEL->p[P_TRANS] == 19, "RANGE: no further than the sound is (%d)", TSEL->p[P_TRANS]);
      knob(EN_K1, -1); CHECK(TSEL->p[P_TRANS] == 12, "RANGE: from 19 down: 4' (%d)", TSEL->p[P_TRANS]);
      TSEL->p[P_TRANS] = 0; }
    CHECK(strlen(shown(1)) <= 4u && strlen(shown(2)) <= 4u && strlen(shown(3)) <= 4u, "the switches' words: four letters");
#if LNP_PANEL_SW
    {   /* 5b (Jim 2026-12-25, UX fm1-interruptores-con-giro): a switch a place: right on, left off; the first detent
         * lights it only; a bit of the value the sound has. J-106: RANGE, PLS, SAW, the VCA's ENV; then CHORUS I, II */
        const char *sec = 0;
        uint32_t h;
        CHECK(page_id(cur_page(), 1) == P_E0 && page_id(cur_page(), 2) == P_E0 && page_id(cur_page(), 3) == P_X1,
              "RANGE's row: PLS and SAW the WAVE's, ENV the VCA's");
        CHECK(!strcmp(lnp_panel_name(17, &sec), "PLS") && !strcmp(sec, "DCO") && !strcmp(lnp_panel_name(18, &sec), "SAW") &&
              !strcmp(lnp_panel_name(19, &sec), "ENV") && !strcmp(sec, "VCA"), "their names and sections");
        TSEL->p[P_E0] = 0, TSEL->p[P_X1] = 0, TSEL->p[P_E7] = 0; frames(2);
        h = sum();
        CHECK(!strcmp(shown(1), "OFF") && !strcmp(shown(2), "ON") && !strcmp(shown(3), "ON"), "WAVE SAW, VCA ENV: PLS OFF, SAW ON, ENV ON (%s)", shown(1));
        fm1_ms += 5000;
        knob(EN_K2, 1); CHECK(TSEL->p[P_E0] == 0 && sum() == h, "PLS: the first detent changes nothing (%d)", TSEL->p[P_E0]);
        knob(EN_K2, 1); CHECK(TSEL->p[P_E0] == 2 && !strcmp(shown(1), "ON"), "PLS: the second sets it: S+P (%d)", TSEL->p[P_E0]);
        knob(EN_K2, 1); CHECK(TSEL->p[P_E0] == 2, "PLS: right again, on as it was (%d)", TSEL->p[P_E0]);
        knob(EN_K3, -2); CHECK(TSEL->p[P_E0] == 1 && !strcmp(shown(2), "OFF") && !strcmp(shown(1), "ON"), "SAW: two detents left: off, PLS alone (%d)", TSEL->p[P_E0]);
        knob(EN_K2, -2); CHECK(TSEL->p[P_E0] == 3, "PLS off too: WAVE OFF (%d)", TSEL->p[P_E0]);
        knob(EN_K2, -2); CHECK(TSEL->p[P_E0] == 3, "PLS: left again, off as it was (%d)", TSEL->p[P_E0]);
        knob(EN_K3, 2); CHECK(TSEL->p[P_E0] == 0, "SAW on: WAVE SAW (%d)", TSEL->p[P_E0]);
        fm1_ms += 5000;
        knob(EN_K3, -1); CHECK(TSEL->p[P_E0] == 0, "SAW: a detent after 3 s is a first one again (%d)", TSEL->p[P_E0]);
        knob(EN_K2, 1); knob(EN_K3, -1); CHECK(TSEL->p[P_E0] == 0, "a detent on another switch between: a first one again (%d)", TSEL->p[P_E0]);
        knob(EN_K4, -2); CHECK(TSEL->p[P_X1] == 1 && !strcmp(shown(3), "OFF"), "the VCA's ENV off: GATE (%d)", TSEL->p[P_X1]);
        knob(EN_K4, 2); CHECK(TSEL->p[P_X1] == 0 && sum() == h, "and on: ENV; no other value moved");
        knob(EN_SELECT, 1);
        CHECK(page_id(cur_page(), 0) == P_E7 && page_id(cur_page(), 1) == P_E7 && page_id(cur_page(), 2) == 0xFFu, "the row after: CHORUS I, II");
        CHECK(!strcmp(lnp_panel_name(20, &sec), "I") && !strcmp(sec, "CHORUS") && !strcmp(lnp_panel_name(21, &sec), "II"), "their names");
        knob(EN_K1, 2); CHECK(TSEL->p[P_E7] == 1 && !strcmp(shown(0), "ON") && !strcmp(shown(1), "OFF"), "CHORUS I (%d)", TSEL->p[P_E7]);
        knob(EN_K2, 2); CHECK(TSEL->p[P_E7] == 3, "and II: I+II (%d)", TSEL->p[P_E7]);
        knob(EN_K1, -2); CHECK(TSEL->p[P_E7] == 2, "I off: II (%d)", TSEL->p[P_E7]);
        knob(EN_K2, -2); CHECK(TSEL->p[P_E7] == 0 && sum() == h, "II off: OFF; no other value moved (%d)", TSEL->p[P_E7]);
        knob(EN_SELECT, -1);
    }
#endif
    /* 6: every engine without a list */
    for (e = 0; e < NENGINES; e++) {
        if (ENG_HIDDEN(e))
            continue;
        if (ENGINES[e]->panel) {                         /* (a synth with a list: every value of its old pages on it) */
            press(B_HOME); engine(e); press(B_EDIT);
            count();
            CHECK(row() >= 0 && rows >= lnp_panel_pages(ENGINES[e]->panel), "%s: its panel's rows (%u)", ENGINES[e]->name, rows);
            all_on(e);
            continue;
        }
        press(B_HOME);
        engine(e);
        press(B_EDIT);
        count();
        CHECK(rows >= 1u && rows <= 2u && row() == 0 && page_id(cur_page(), 0) == P_E0, "%s: EDIT 1 is the first row (%u rows, %d)", ENGINES[e]->name, rows, row());
        all_on(e);
        lnp_view_foot_now();
        CHECK(!strcmp(lnp_view.title, "EDIT") && lnp_view.k == 1u && lnp_view.n == 1u + npages - rows, "%s: EDIT 1/%u (%u/%u)", ENGINES[e]->name, 1u + npages - rows, (unsigned)lnp_view.k, (unsigned)lnp_view.n);
        { const param_desc_t *d = &ENGINES[e]->edit[0];
          if (!d->names && d->fmt == F_PCT && d->min == 0) { TSEL->p[P_E0] = d->max; CHECK(!strcmp(shown(0), "100"), "%s: 0 .. 100 (%s)", ENGINES[e]->name, shown(0)); } }
    }
    /* 7 */
    list_check();
    CHECK(nlab == (int)pn->n && !nbad, "the list: pages of eight, names that fit (%d, %d bad)", nlab, nbad);
    CHECK(sizeof JE_NAMES / sizeof JE_NAMES[0] == (LNP_PANEL_SHORT ? JE_N_SEC : JE_N_N), "the words built");
    for (i = 0; i < sizeof JE_NAMES / sizeof JE_NAMES[0]; i++)
        CHECK(JE_NAMES[i][0] && strlen(JE_NAMES[i]) <= 10u, "the word %u (%s)", i, JE_NAMES[i]);
    /* 8: the FM-1 (LNP_PANEL_SHORT): the sections as the list has them, under a knob the value's own short label */
    engine(ENGI_DCO);
    for (i = 0; i < pn->n; i++) {
        const char *sec = 0, *nm = lnp_panel_name(i, &sec);
        if (lnp_sw_at(ENGI_DCO, i)) { CHECK(nm && sec && strlen(nm) <= 3u, "a switch: its name and section"); continue; }
        if (pn->k[i].id == 0xFFu) { CHECK(!nm, "an empty place has no name"); continue; }
        CHECK(nm && nm[0] && sec && !strcmp(sec, JE_NAMES[pn->k[i].s & (LNP_PANEL_SHORT ? 63u : 255u)]), "knob %u: a name and its section", i);
#if LNP_PANEL_SHORT
        CHECK(sizeof(synknob_t) == 2u && strlen(nm) <= 6u, "knob %u: the short label (%s)", i, nm);
        if (pn->k[i].id == JUNO_CUTF) CHECK(!strcmp(nm, "CUT") && !strcmp(sec, "VCF"), "VCF's FREQ is CUT here (%s)", nm);
        if (pn->k[i].id == P_ED_FLT) CHECK(!strcmp(nm, "ENV"), "VCF's ENV, not the label's FLT (%s)", nm);
        if (pn->k[i].id == P_LD_FLT) CHECK(!strcmp(nm, "LFO"), "VCF's LFO, not the label's FLT (%s)", nm);
        if (pn->k[i].id == P_LD_SHP) CHECK(!strcmp(nm, "PWLFO"), "PWM LFO (%s)", nm);
#else
        CHECK(!strcmp(nm, JE_NAMES[pn->k[i].n]), "knob %u: the list's name", i);
        if (pn->k[i].id == JUNO_CUTF) CHECK(!strcmp(nm, "FREQ") && !strcmp(sec, "VCF"), "VCF's FREQ (%s)", nm);
#endif
    }
#if LNP_PANEL_SHORT
    {   /* (Marketing, 2.7) PWLFO is the pulse width's LFO only: J-8's knob picks the VCOs, J-DX7's is the vibrato */
        static const uint8_t E2[2] = {ENGI_JU8, ENGI_FM6};
        static const char *const W2[2] = {"VCO", "VIB"};
        for (e = 0; e < 2u; e++) {
            const synpanel_t *q = ENGINES[E2[e]]->panel;
            int seen = 0;
            engine(E2[e]);
            for (i = 0; q && i < q->n; i++)
                if (q->k[i].id == P_LD_SHP) {
                    const char *sec = 0, *nm = lnp_panel_name(i, &sec);
                    seen = 1;
                    CHECK(nm && !strcmp(nm, W2[e]), "%s: LFO > SHP's own name, not PWLFO (%s)", ENGINES[E2[e]]->name, nm ? nm : "-");
                }
            CHECK(seen, "%s has the knob", ENGINES[E2[e]]->name);
        }
    }
#endif
    for (e = 0; e < NENGINES; e++) {                     /* (UX) in a row no section has two knobs of one name */
        const synpanel_t *q = ENGINES[e]->panel;
        if (!q)
            continue;
        engine(e);
        for (i = 0; i < q->n; i++)
            for (k = i + 1u; k < q->n && k / 4u == i / 4u; k++) {
                const char *s1 = 0, *s2 = 0, *n1 = lnp_panel_name(i, &s1), *n2 = lnp_panel_name(k, &s2);
                CHECK(!n1 || !n2 || strcmp(s1, s2) || strcmp(n1, n2), "%s: %s has two %s in a row", ENGINES[e]->name, s1, n1);
            }
    }
    /* 11 (Jim 2026-12-25: a knob a switch, none grouped) J-PRO: every switch of the original's in a place of its own;
     * looking changes nothing; the first detent only lights it; one switch moves no other of its group */
    { static const uint8_t SW[] = {PRO_S_PMA, PRO_S_PMW, PRO_S_PMF, PRO_S_LSAW, PRO_S_LTRI, PRO_S_LSQR, PRO_S_ASAW, PRO_S_APLS, PRO_S_SYNC,
          PRO_S_BSAW, PRO_S_BTRI, PRO_S_BPLS, PRO_S_BLO, PRO_S_BKBD, PRO_S_FKBD, PRO_S_REL,
#if BOARD_SMK37
          PRO_S_WFA, PRO_S_WFB, PRO_S_WPA, PRO_S_WPB, PRO_S_WFL,
#endif
      };
      int16_t *p = TSEL->p;
      const synsws_t *sw = ENGINES[ENGI_POLYMOD]->sw;
      const char *old;
      uint32_t h, j, m0;
      press(B_HOME); engine(ENGI_POLYMOD); frames(4);
      h = sum();
      CHECK(go(0xFEu) == 9u && sum() == h, "J-PRO: its rows looked at, no value changed");
      for (i = 0; i < sizeof SW; i++) {
          k = go(SW[i]);
          CHECK(k < 4u && lnp_panel_swv(cur_page(), k) >= 0, "J-PRO: the switch %u has its place", i);
          if (k > 3u)
              continue;
          for (j = 0, m0 = 0; j < sizeof SW; j++)
              m0 |= (uint32_t)sw->v(p, SW[j] - P_SW0, -1, &old) << j;
          h = sum(), fm1_ms += 5000;
          knob(EN_K1 + k, m0 >> i & 1u ? -1 : 1);
          CHECK(sum() == h, "switch %u: the first detent changes nothing", i);
          knob(EN_K1 + k, m0 >> i & 1u ? -1 : 1);
          for (j = 0; j < sizeof SW; j++)
              m0 ^= (uint32_t)sw->v(p, SW[j] - P_SW0, -1, &old) << j;
          /* (the LFO's first shape set: SINE gone; WHEEL-MOD's first: its own only) */
          CHECK(m0 == 1u << i, "switch %u: it turned, no other (%x)", i, m0);
          CHECK(!strcmp(shown(k), sw->v(p, SW[i] - P_SW0, -1, &old) ? "ON" : "OFF"), "switch %u: its box says it (%s)", i, shown(k));
      }
      k = go(PRO_MIXA); CHECK(k < 4u && p[P_X12] == 0 && !strcmp(shown(k), "10"), "A's level: full, 10 (%s)", k < 4u ? shown(k) : "-");
      k = go(PRO_FRQAK); CHECK(k < 4u, "A's FREQUENCY has its place");
      p[P_X13] = 64 | 5; frames(2); CHECK(!strcmp(shown(k), "5"), "A's FREQUENCY: its semitones (%s)", shown(k));
      for (i = 0; i < 60u; i++) knob(EN_K1 + k, 1);
      CHECK(p[P_X13] == (64 | 48), "to its end: 48, B's KEYBOARD bit kept (%d)", p[P_X13]);
      /* a dial whose value goes on in another: page_id says the value (a fader, MIDI LEARN), the knob goes past it */
      p[P_E6] = 120, p[P_X17] = 0;
      k = go(P_E6); CHECK(k < 4u && lnp_panel_vp(cur_page(), k), "CUTOFF's place is CUT's");
      for (i = 0; i < 80u && k < 4u; i++) knob(EN_K1 + k, 1);
      CHECK(p[P_E6] == 127 && p[P_X17] == 40 && !strcmp(shown(k), "10"), "to its end: 127 and 40 more, 10 (%d, %d, %s)", p[P_E6], p[P_X17], shown(k));
      for (i = 0; i < 240u; i++) knob(EN_K1 + k, -1);
      CHECK(p[P_E6] == 0 && p[P_X17] == 80 && !strcmp(shown(k), "0.0"), "to its bottom: 0 and 40 less, 0.0 (%d, %d, %s)", p[P_E6], p[P_X17], shown(k));
#if !BOARD_SMK37
      CHECK(go(P_X15) == 9u, "the FM-1: no place of WHEEL-MOD's (no wheel)");
#endif
      press(B_HOME); engine(ENGI_DCO); press(B_EDIT); }
    /* 12 J-CZ1: the instrument's panel. Looking at a sound of before changes nothing; the first turn of the tone's makes it
     * a complete one; its six envelopes; a tone of the book's keeps its envelopes until one is turned; ATK .. REL are the
     * volume's */
    { int16_t *p = TSEL->p;
      const synsws_t *sw = ENGINES[ENGI_PHASE]->sw;
      const char *old;
      const cz_tone_t *q;
      uint32_t h, j;
#define CV(i) sw->v(p, (i) - P_SW0, -1, &old)
#define CT(i, n) do { for (j = 0; j < (uint32_t)((n) < 0 ? -(n) : (n)); j++) fm1_ms += 500, knob(EN_K1 + k, (n) < 0 ? -1 : 1); } while (0)
      press(B_HOME); engine(ENGI_PHASE); apply_preset(0); frames(4);
      h = sum();
      CHECK(go(0xFEu) == 9u && sum() == h && !CZ_ISFULL(p), "J-CZ1: its rows looked at, no value changed");
      k = go(CZ_S_RING); CHECK(k < 4u, "RING has its place");
      j = (uint32_t)CV(CZ_S_L1); CHECK(CV(CZ_S_L1) + CV(CZ_S_L2) + CV(CZ_S_L12) + CV(CZ_S_L11) == 1, "one LINE SELECT lit");
      k = go(CZ_S_L1); CT(CZ_S_L1, 2);
      CHECK(CZ_ISFULL(p) && p[CZ_TREF] == CZ_T_LIVE && CV(CZ_S_L1) && !CV(CZ_S_L12), "LINE SELECT 1: a complete tone now (%d %d)", p[CZ_HW], p[CZ_TREF]);
      k = go(CZ_S_RING); CT(CZ_S_RING, 2); CHECK(!CV(CZ_S_RING) && p[CZ_LINE] != 1, "RING with one line: not set");
      CHECK(!strcmp(ui.msg, "USE 1+2' OR 1+1'"), "and said (%s)", ui.msg);
      k = go(CZ_S_L12); CT(CZ_S_L12, 2); CHECK(CV(CZ_S_L12) && !CV(CZ_S_L1), "1+2'");
      k = go(CZ_S_RING); CT(CZ_S_RING, 2); CHECK(CV(CZ_S_RING) && !CV(CZ_S_NOISE), "RING");
      k = go(CZ_S_NOISE); CT(CZ_S_NOISE, 2); CHECK(!CV(CZ_S_RING) && CV(CZ_S_NOISE), "NOISE: not both");
      /* FIRST and SECOND: one of the two from 6 .. 8 */
      k = go(CZ_S_W1A); CT(CZ_S_W1A, 9); CHECK(CV(CZ_S_W1A) == 8 && !strcmp(shown(k), "8"), "FIRST to its end: 8 (%s)", shown(k));
      CT(CZ_S_W1A, -12); CHECK(CV(CZ_S_W1A) == 1 && !strcmp(shown(k), "1"), "to its least: 1 (%s)", shown(k));
      k = go(CZ_S_W1B); CT(CZ_S_W1B, -9); CHECK(!strcmp(shown(k), "OFF"), "SECOND off (%s)", shown(k));
      CT(CZ_S_W1B, 8); CHECK(CV(CZ_S_W1B) == 8, "SECOND 8");
      k = go(CZ_S_W1A); CT(CZ_S_W1A, 6); CHECK(CV(CZ_S_W1A) == 7 && CV(CZ_S_W1B) == 5, "FIRST 7: SECOND to 5 (%d %d)", CV(CZ_S_W1A), CV(CZ_S_W1B));
      /* a tone of the book's */
      press(B_HOME); apply_preset(NELEM(PHASE_X) + 31u); frames(4);
      CHECK(CZ_ISFULL(p) && p[CZ_TREF] == 32, "VOICE 1: the book's 32 (%d)", p[CZ_TREF]);
      h = sum(); CHECK(go(0xFEu) == 9u && sum() == h, "a complete tone's rows looked at, no value changed");
      k = go(CZ_S_FINE); CT(CZ_S_FINE, 3); CHECK(p[CZ_TREF] == 32, "a value that is not an envelope's: those of the book");
      k = go(CZ_S_ENV); CT(CZ_S_ENV, -6); CHECK(!strcmp(shown(k), "DCO1"), "ENV: DCO1 (%s)", shown(k));
      CT(CZ_S_ENV, 1); CHECK(!strcmp(shown(k), "DCW1") && p[CZ_TREF] == 32, "DCW1 (%s): only shown", shown(k));
      q = cz_tone_of(TSEL);
      i = q->rate[1][0];
      k = go(CZ_S_RATE); CT(CZ_S_RATE, i > 50u ? -1 : 1);
      CHECK(p[CZ_TREF] == CZ_T_LIVE && cz_tone_of(TSEL)->rate[1][0] == (i > 50u ? i - 1u : i + 1u), "RATE of DCW1's first step (%u from %u)", cz_tone_of(TSEL)->rate[1][0], i);
      k = go(CZ_S_STEP); CT(CZ_S_STEP, 8); q = cz_tone_of(TSEL);
      CHECK(CV(CZ_S_STEP) == q->end[1], "STEP stops at END (%d, %u)", CV(CZ_S_STEP), q->end[1]);
      k = go(CZ_S_LEVEL); ui.msg[0] = 0; CT(CZ_S_LEVEL, 1); CHECK(!strcmp(ui.msg, "END: LEVEL 0") && CV(CZ_S_LEVEL) == 0, "END's level is 0 (%s)", ui.msg);
      k = go(CZ_S_END); CT(CZ_S_END, -8); CHECK(q->end[1] == q->sus[1] + 1u, "END: after SUSTAIN (%u %u)", q->end[1], q->sus[1]);
      k = go(CZ_S_SUS); CT(CZ_S_SUS, 8); CHECK(q->sus[1] == q->end[1] - 1u, "SUSTAIN: before END");
      CT(CZ_S_SUS, -8); CHECK(!strcmp(shown(k), "OFF"), "SUSTAIN off (%s)", shown(k));
      /* ENV's four: the volume's envelopes */
      press(B_HOME); apply_preset(NELEM(PHASE_X) + 31u); frames(4);
      CHECK(p[P_ATK] == ((99 - cz_tone_of(TSEL)->rate[CZE_DCA][0]) * 127 + 49) / 99, "ATK is DCA's first RATE (%d)", p[P_ATK]);
      frames(4); CHECK(p[CZ_TREF] == 32, "nothing turned: the book's still");
      p[P_ATK] = 100; frames(3);
      CHECK(p[CZ_TREF] == CZ_T_LIVE && cz_tone_of(TSEL)->rate[CZE_DCA][0] == 99 - 78, "a fader: ATK 100, RATE 21 (%u)", cz_tone_of(TSEL)->rate[CZE_DCA][0]);
      i = cz_tone_of(TSEL)->rate[CZE_DCA][1]; frames(4);
      CHECK(cz_tone_of(TSEL)->rate[CZE_DCA][1] == i && cz_tone_of(TSEL)->rate[CZE_DCA][0] == 21, "once");
      apply_preset(NELEM(PHASE_X) + 31u); frames(4);
      CHECK(p[CZ_TREF] == 32 && p[P_ATK] != 100, "the preset again: as it was");
#undef CV
#undef CT
      press(B_HOME); engine(ENGI_DCO); press(B_EDIT); }
    /* 9: a turn draws its knob and the large line, not the screen (the first lights the knob: all of it) */
    engine(ENGI_DCO);
    encs[panel.enc[EN_K1]] += 1; frames(3);
    { uint32_t px = host_blit_px, p2;                    /* (2.8: the smaller of two turns: the header's own 240 x 20, */
      encs[panel.enc[EN_K1]] += 1; frames(2);            /* drawn when one of its marks changes, fell in the first one's */
      px = host_blit_px - px, p2 = host_blit_px;         /* frames with the long names and no WAVE, the SMK-37's now) */
      encs[panel.enc[EN_K1]] += 1; frames(2);
      p2 = host_blit_px - p2, px = p2 < px ? p2 : px;
      CHECK(px >= 240u * 28u + 60u * 62u && px < 240u * 180u / 3u, "a turn's pixels: one knob and the large line (%u)", (unsigned)px); }
    /* 10 (QA S27-02): drawn in pieces, the screen is what all of it drawn again gives: a knob whose words hang on
     * another's value (PHYS's STRC is ROOT with MODEL at SYMP, NOISE's DENS by its MODE) is drawn again with it.
     * Every engine, every row, each value to its least and its most */
    { uint32_t bad = 0, n = 0;
      static uint16_t was[240 * 240];
      for (e = 0; e < NENGINES; e++) {
          uint32_t r;
          if (ENG_HIDDEN(e))
              continue;
          press(B_HOME); engine(e); press(B_EDIT);
          count();
          for (r = 0; r < rows; r++) {
              for (k = 0; k < 8u; k++) {
                  uint32_t id = page_id(cur_page(), k & 3u), id2;
                  int16_t *vp, keep;
                  const param_desc_t *d = page_desc(cur_page(), k & 3u, &vp);
                  if (id == 0xFFu || !d || !vp)
                      continue;
                  keep = *vp;
                  *vp = (int16_t)(k < 4u ? d->min : d->max);
                  frames(2);
                  memcpy(was, screen, sizeof was);
                  ui.force = 1; frames(2);
                  if (memcmp(was + 22 * 240, screen + 22 * 240, 196u * 240u * sizeof was[0])) {
                      if (bad++ < 6u)
                          printf("   %s row %u knob %u to its %s: the pieces are not the whole\n", ENGINES[e]->name, r, k & 3u, k < 4u ? "least" : "most");
                  }
                  n++;
                  (void)id2;
                  *vp = keep;
                  frames(2);
              }
              if (r + 1u < rows)
                  knob(EN_SELECT, 1);
          }
      }
      CHECK(!bad && n > 300u, "drawn in pieces: the screen all of it drawn again gives (%u of %u turns differ)", bad, n); }
    {   /* (QA S27-04) a list of names over a 0 .. 127: a name a detent (16 detents a name before) */
        int16_t *p;
        uint32_t k, j;
        char a[16];
        press(B_HOME); engine(ENGI_PHYS);
        p = TSEL->p, p[P_E0] = PM_SYMP, p[P_E1] = 0; frames(4);
        k = go(P_E1);
        strcpy(a, k < 4u ? shown(k) : "?");
        knob(EN_K1 + k, 1);
        CHECK(k < 4u && !strcmp(a, "OCT") && !strcmp(shown(k), "5TH") && p[P_E1] == 16, "PHYS SYMP, CHRD: a detent, the next chord (%s, %s, %d)", a, shown(k), p[P_E1]);
        for (j = 0; j < 6u; j++) knob(EN_K1 + k, 1);
        CHECK(!strcmp(shown(k), "ROOT"), "7 detents: the last (%s)", shown(k));
        knob(EN_K1 + k, 1); knob(EN_K1 + k, -1);
        CHECK(!strcmp(shown(k), "7TH"), "one back from the end: the one before (%s)", shown(k));
        press(B_HOME); engine(ENGI_NOISE);
        p = TSEL->p, p[P_E0] = NZ_META, p[P_E5] = 0; frames(4);
        k = go(P_E5);
        strcpy(a, k < 4u ? shown(k) : "?");
        knob(EN_K1 + k, 1);
        CHECK(k < 4u && !strcmp(a, "127") && !strcmp(shown(k), "127B"), "NOISE META, LEN: a detent, the next register (%s, %s)", a, shown(k));
        for (j = 0; j < 6u; j++) knob(EN_K1 + k, 1);
        CHECK(!strcmp(shown(k), "7"), "7 detents: the last (%s)", shown(k));
    }
    {   /* (QA S262-2) J-8's TUN2 with SYNC at LOFRQ: its "list" is one name, the value's own text in Hz: a detent a step,
         * not a name (S27-04's rule took it for a list of one: a detent either way put it at -24 and held it there) */
        int16_t *p;
        uint32_t k;
        press(B_HOME); engine(ENGI_JU8);
        p = TSEL->p, p[J8_V2MD] = 2, p[J8_TUN2] = 0; frames(4);
        k = go(J8_TUN2);
        CHECK(k < 4u, "J-8's TUN2 found (%u)", k);
        knob(EN_K1 + k, 1);
        CHECK(p[J8_TUN2] == 1, "LOFRQ, TUN2: a detent up, a step (%d)", p[J8_TUN2]);
        knob(EN_K1 + k, 1); knob(EN_K1 + k, 1);
        CHECK(p[J8_TUN2] == 3, "two more: 3 (%d)", p[J8_TUN2]);
        knob(EN_K1 + k, -1);
        CHECK(p[J8_TUN2] == 2, "and one down: 2 (%d)", p[J8_TUN2]);
    }
    printf(fails ? "FAILED: %d\n" : "PASS: the synths' panels on the pages\n", fails);
    return fails != 0;
}
