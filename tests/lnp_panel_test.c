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
 *  10. .. and every knob whose words changed with it: the pieces drawn are what the whole screen drawn again gives
 *  11. (UX 24-Dec) J-PRO's switches as groups, a knob each: looking changes no value; a sound of 2.6 shows what it has in
 *      the groups' words; a detent walks none, each alone, two, all, and the ends hold; the first one set makes the
 *      sound the original's kind; a word of before (the LFO's SINE, the filter's KEYBOARD 1/2) stays until the group is
 *      turned, and the first detent never leaves none lit; the two WIDTHs 0.0 .. 10 with the square at 5.0; LO FREQ leaves B's KEYBOARD as it shows; the cutoff one dial over CUT and what is past it, A's FREQUENCY
 *      without the bit of B's KEYBOARD; no group of WHEEL-MOD on the FM-1 (no wheel). A value no knob has is one a
 *      group moves (4), ROUT apart: the destinations stand in its place */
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
#define JE_SW(lab, name, g, n, ...) nlab++, nbad += strlen(lab) != 3 || !name[0] || n < 1 || n > 3;
#define JE_PAD(n, name, lab, f)
#define JE_SEQ(name)
static void list_check(void)
{
#include "../shared/engines/je_106_panel.h"
}
static uint32_t rowpg[8], rows, npages;                  /* the panel's rows shown (PAGES' places), EDIT's pages in all */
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
/* the values an engine's groups move: each group on its panel set to every state from the sound as it is */
static uint8_t reach[P_NALL];
static void reached(uint32_t e)
{
    const synpanel_t *q = ENGINES[e]->panel;
    uint32_t i, j;
    int32_t s;
    int16_t keep[P_NALL];
    const char *old;
    memset(reach, 0, sizeof reach);
    memcpy(keep, TSEL->p, sizeof keep);
    for (i = 0; q && ENGINES[e]->sw && i < q->n; i++)
        if (q->k[i].id >= P_SW0 && q->k[i].id < P_SW0 + P_SWN) {
            const synsw_t *w = &ENGINES[e]->sw->sw[q->k[i].id - P_SW0];
            for (s = 0; s <= (w->n ? (1 << w->n) - 1 : w->top); s++) {
                ENGINES[e]->sw->v(TSEL->p, q->k[i].id - P_SW0, s, &old);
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
        CHECK(on == 1u || (!on && (reach[id] || (e == ENGI_POLYMOD && id == P_E5))),
              "%s: its value %s is on the panel once, or in a group (%u)", ENGINES[e]->name, l, on);
    }
}
static const char *shown(uint32_t slot) { static char s[16]; lnp_panel_val(cur_page(), slot, s, 0); return s; }
/* to the row of the selected sound's panel with the place id; its KNOB there (0 .. 3), 9: no such place */
static uint32_t go(uint32_t id)
{
    uint32_t r, k;
    press(B_HOME); press(B_EDIT);
    count();
    for (r = 0; r < rows; r++) {
        for (k = 0; k < 4u; k++)
            if (page_id(cur_page(), k) == id)
                return k;
        knob(EN_PRESET, 1);
    }
    return 9u;
}
static int32_t grp(uint32_t g) { const char *o; return ENGINES[ENGI_POLYMOD]->sw->v(TSEL->p, g, -1, &o); }

int main(void)
{
    const synpanel_t *pn = ENGINES[ENGI_DCO]->panel;
    uint32_t i, k, e;
    int r0;
    harness_init();
    frames(10);
    engine(ENGI_DCO);
    CHECK(pn && pn->n && pn->n % 8u == 0u, "the J-106 has a panel");
    press(B_EDIT);
    /* 1 */
    count();
    CHECK(rows && cur_page() == &PAGES[rowpg[0]] && row() >= 0, "EDIT: the first row with a knob (%d)", row());
    CHECK(rows > lnp_panel_pages(pn) - 1u && rows <= 2u * lnp_panel_pages(pn), "its rows (%u, %u pages)", rows, lnp_panel_pages(pn));
    lnp_view_foot_now();
    /* (after 2.7, UX: the engine's name at the foot; VOICE and VOICE 2 one page) */
    CHECK(!strcmp(lnp_view.title, "J-106") && lnp_view.k == 1u && lnp_view.n == lnp_panel_pages(pn) + npages - rows - 1u,
          "the footer: J-106 1/%u (%s %u/%u)", lnp_panel_pages(pn) + npages - rows - 1u, lnp_view.title, (unsigned)lnp_view.k, (unsigned)lnp_view.n);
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
        knob(EN_PRESET, 1);
        CHECK(row() > was, "SELECT: the next row (%d after %d)", row(), was);
    }
    if (npages > rows) {                                 /* (the pages every sound has follow: VOICE ...) */
        knob(EN_PRESET, 1);
        fm1_ms += 3000; frames(2); ui.msg_t = 0; ui.force = 1; frames(3);
        lnp_view_foot_now();
        CHECK(row() < 0 && lnp_view.k == lnp_panel_pages(pn) + 1u && lnp_view.n == lnp_panel_pages(pn) + npages - rows - 1u,
              "after the panel: the next page, counted on (%s %u/%u)", lnp_view.title, (unsigned)lnp_view.k, (unsigned)lnp_view.n);
        {   /* (after 2.7, UX 24-Dec, Jim: the pages after the panel drawn as it) VOICE and VOICE 2: one page of two rows */
            const char *sec = 0, *nm;
            uint32_t k0 = lnp_view.k;
            char v[16];
            CHECK(lnp_vp_row(cur_page()) == 0 && !strcmp(lnp_view.title, "VOICE"), "after the panel: VOICE, drawn as the panel (%d, %s)", lnp_vp_row(cur_page()), lnp_view.title);
            nm = lnp_row_name(LNP_VP0 * 4u + 1u, &sec);
            CHECK(nm && !strcmp(nm, "AMOUNT") && !strcmp(sec, "GLIDE"), "its second knob: GLIDE AMOUNT (%s)", nm ? nm : "-");
            nm = lnp_row_name(LNP_VP0 * 4u + 5u, &sec);
            CHECK(nm && !strcmp(nm, "DETUNE") && !strcmp(sec, "VOICES"), "the row below: VOICES DETUNE (%s)", nm ? nm : "-");
            CHECK(!lnp_row_name(LNP_VP0 * 4u + 9u, &sec) && !lnp_row_name(LNP_VP0 * 4u + 12u, &sec), "FILTER: one knob, no row below");
            TSEL->p[P_GLIDE] = 127; lnp_row_val(cur_page(), 1, v, 1);
            CHECK(!strcmp(v, "10"), "GLIDE at its end: 10 (%s)", v);
            TSEL->p[P_GLIDE] = 64; lnp_row_val(cur_page(), 1, v, 1);
            CHECK(!strcmp(v, "5.0"), "half way: 5.0 (%s)", v);
            TSEL->p[P_GLIDE] = 0;
            knob(EN_PRESET, 1);
            fm1_ms += 3000; frames(2); ui.msg_t = 0; ui.force = 1; frames(3);
            lnp_view_foot_now();
            CHECK(lnp_vp_row(cur_page()) == 1 && !strcmp(lnp_view.title, "VOICE") && lnp_view.k == k0, "PAGES on: its second row, the same page of the count (%d, %s %u)", lnp_vp_row(cur_page()), lnp_view.title, (unsigned)lnp_view.k);
            knob(EN_PRESET, -1);
            fm1_ms += 3000; frames(2); ui.msg_t = 0; ui.force = 1; frames(3);
            CHECK(lnp_vp_row(cur_page()) == 0, "and back");
        }
        {   /* (stages 2 and 3) ENV, LFO, FX, SEL and ARP: every page of the sound drawn as a panel, each knob that moves
             * something under a name and a section */
            static const uint8_t F[] = {FAM_ENV, FAM_LFO, FAM_FX, FAM_SCL, FAM_ARP};
            uint32_t fi, pi, c, np = 0, bad = 0, un = 0;
            uint8_t pg0 = ui.page;
            for (fi = 0; fi < NELEM(F); fi++)
                for (pi = 0; pi < NPAGES; pi++) {
                    const page_t *pg = &PAGES[pi];
                    int r;
                    if (pg->fam != F[fi] || !page_shown(pg) || pg->scope == SC_SONG || pg->scope == SC_DRUM)
                        continue;
                    ui.page = (uint8_t)pi, ui.home = 0;
                    r = lnp_vp_row(pg);
                    if (r < 0) {
                        if (pg->graph == GR_NONE || pg->graph == GR_INS || pg->graph == GR_ADSR || pg->graph == GR_LFO || pg->graph == GR_FX)
                            bad++, printf("  not a panel: %s\n", pg->title);
                        continue;
                    }
                    np++;
                    for (c = 0; c < 4u; c++) {
                        int16_t *vp = 0;
                        const char *sec = 0, *nm = lnp_row_name((uint32_t)(LNP_VP0 + r) * 4u + c, &sec);
                        const param_desc_t *d = page_desc(pg, c, &vp);
                        if (d && vp && d->label && d->label[0] != '-' && !(nm && sec) && !(r == 22 && c && !TSEL->p[P_ITYPE]))
                            un++, printf("  no name: %s knob %u\n", pg->title, c + 1u);
                    }
                }
            ui.page = pg0;
            CHECK(np >= 10u && !bad && !un, "ENV, LFO, FX, SEL, ARP: %u pages drawn as panels (%u not, %u knobs without a name)", np, bad, un);
        }
        knob(EN_PRESET, -1);
    }
    for (i = 1; i < rows; i++)
        knob(EN_PRESET, -1);
    CHECK(row() == r0, "SELECT back to the first row (%d)", row());
    knob(EN_PRESET, -1);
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
        knob(EN_PRESET, 1);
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
        CHECK(!strcmp(lnp_view.title, ENGINES[e]->name) && lnp_view.k == 1u && lnp_view.n == npages - rows, "%s: its name, 1/%u (%u/%u)", ENGINES[e]->name, npages - rows, (unsigned)lnp_view.k, (unsigned)lnp_view.n);
        { const param_desc_t *d = &ENGINES[e]->edit[0];
          if (!d->names && d->fmt == F_PCT && d->min == 0) { TSEL->p[P_E0] = d->max; CHECK(!strcmp(shown(0), "10"), "%s: 0.0 .. 10 (%s)", ENGINES[e]->name, shown(0)); } }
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
    /* (2.8, UX 24-Dec) ENV DEST and the LFO's pages of a synth with a panel: no value the panel has is there too; the
     * pages stay; an empty place turns nothing; a synth without a panel keeps every place */
    for (e = 0; e < NENGINES; e++) {
        const synpanel_t *q = ENGINES[e]->panel;
        uint32_t pgs = 0, left = 0;
        if (ENG_HIDDEN(e) || !ENGINES[e]->npresets)
            continue;
        engine(e);
        for (i = 0; i < NPAGES; i++) {
            const page_t *pg = &PAGES[i];
            if (pg->scope != SC_TRACK || !(pg->fam == FAM_LFO || (pg->fam == FAM_ENV && pg->id[0] == P_ED_FLT)))
                continue;
            pgs += page_shown(pg) != 0;
            for (k = 0; k < 4u; k++) {
                uint32_t id = page_id(pg, k), v = id == P_ED_FLT && ENGINES[e]->fltv ? ENGINES[e]->fltv : id, j;
                if (!q) {
                    CHECK(id == pg->id[k], "%s has no panel: %s keeps its place %u", ENGINES[e]->name, pg->title, (unsigned)k);
                    continue;
                }
                left += id != 0xFFu;
                for (j = 0; id != 0xFFu && j < q->n; j++)
                    CHECK(q->k[j].id != v, "%s: %s shows a value its panel has (place %u, id %u)", ENGINES[e]->name, pg->title, (unsigned)k, (unsigned)id);
                if (id == 0xFFu && pg->id[k] != 0xFFu) {
                    int16_t *vp = 0;
                    CHECK(!page_desc(pg, k, &vp) && !vp, "%s: %s's empty place %u has no value to turn", ENGINES[e]->name, pg->title, (unsigned)k);
                }
            }
        }
        CHECK(pgs == 4u, "%s: ENV DEST and the LFO's three pages are all there (%u)", ENGINES[e]->name, (unsigned)pgs);
        CHECK(!q || left >= 4u, "%s: places are left on them (%u)", ENGINES[e]->name, (unsigned)left);
    }
    engine(ENGI_POLYMOD);
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].scope == SC_TRACK && PAGES[i].fam == FAM_LFO && PAGES[i].id[1] == P_LWAVE)
            CHECK(page_id(&PAGES[i], 1) == 0xFFu && page_id(&PAGES[i], 0) == 0xFFu && page_id(&PAGES[i], 2) == P_LPHASE,
                  "J-PRO: the LFO page has no WAVE (the panel's SHAPE switches) and no RATE, PHASE stays");
    engine(ENGI_JU8);
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].scope == SC_TRACK && PAGES[i].fam == FAM_ENV && PAGES[i].id[0] == P_ED_FLT)
            CHECK(page_id(&PAGES[i], 0) == 0xFFu, "J-8: ENV DEST's FLT is the panel's ENV (.fltv): not there too");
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
    { uint32_t bad = 0, n = 0, ngrp = 0;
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
                  if (id >= P_SW0 && id < P_SW0 + P_SWN && ENGINES[e]->sw) {   /* (11: a group, none lit and all) */
                      const synsw_t *w = &ENGINES[e]->sw->sw[id - P_SW0];
                      const char *old;
                      int16_t all[P_NALL];
                      memcpy(all, TSEL->p, sizeof all);
                      ENGINES[e]->sw->v(TSEL->p, id - P_SW0, k < 4u ? 0 : w->n ? (1 << w->n) - 1 : w->top, &old);
                      frames(2);
                      memcpy(was, screen, sizeof was);
                      ui.force = 1; frames(2);
                      if (memcmp(was + 22 * 240, screen + 22 * 240, 196u * 240u * sizeof was[0]) && bad++ < 6u)
                          printf("   %s row %u group %u: the pieces are not the whole\n", ENGINES[e]->name, r, k & 3u);
                      n++, ngrp++;
                      memcpy(TSEL->p, all, sizeof all);
                      frames(2);
                      continue;
                  }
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
                  knob(EN_PRESET, 1);
          }
      }
      CHECK(!bad && n > 300u && ngrp >= 16u, "drawn in pieces: the screen all of it drawn again gives (%u of %u turns differ; %u of groups)", bad, n, ngrp); }
    /* (QA S27-10; after 2.7: no sound of before is left, eng_polymod.c) J-PRO, POLY MOD's two amounts each on its knob: a
     * factory sound is the original's kind as loaded, OSC B turned stays turned, a switch after it takes nothing back */
    { uint32_t pi, ke, kb, ks;
      int16_t *p = TSEL->p;
      for (pi = 0; pi < ENGINES[ENGI_POLYMOD]->npresets && strcmp(ENGINES[ENGI_POLYMOD]->presets[pi].name, "GROWL BASS"); pi++)
          ;
      press(B_HOME); set_engine_of(TSEL, ENGI_POLYMOD); apply_preset_to(TSEL, pi); TSEL->engine = TSEL->eng_req; frames(10);
      CHECK(p[P_X5] == (1 | 8) && p[P_E4] == 0 && p[P_X6] == 76, "GROWL BASS: the original's kind, B on FREQ A 76 (%d %d %d)", p[P_X5], p[P_E4], p[P_X6]);
      ke = go(P_E4); CHECK(ke < 4u && !strcmp(shown(ke), "0.0"), "its FILT ENV: 0.0 (%s)", ke < 4u ? shown(ke) : "-");
      kb = go(P_X6); CHECK(kb < 4u && !strcmp(shown(kb), "6.0"), "its OSC B: 6.0 (%s)", kb < 4u ? shown(kb) : "-");
      CHECK(p[P_X5] == (1 | 8) && p[P_E4] == 0 && p[P_X6] == 76, "looked at: no value changed");
      knob(EN_K1 + kb, 1);
      CHECK(p[P_X5] == (1 | 8) && p[P_X6] == 77 && p[P_E4] == 0, "OSC B a detent up: the original's kind, B 77, the envelope 0 (%d %d %d)", p[P_X5], p[P_X6], p[P_E4]);
      ks = go(P_SW0 + PRO_SW_PMDST); knob(EN_K1 + ks, 1);
      CHECK(p[P_X6] == 77 && p[P_E4] == 0, "DEST turned after it: OSC B as turned (%d %d)", p[P_X6], p[P_E4]);
      press(B_HOME); engine(ENGI_POLYMOD);                /* SYNC SWEEP: E > A 70 */
      kb = go(P_X6); CHECK(kb < 4u && !strcmp(shown(kb), "0.0"), "SYNC SWEEP's OSC B: 0.0 (%s)", kb < 4u ? shown(kb) : "-");
      ke = go(P_E4); CHECK(ke < 4u && !strcmp(shown(ke), "5.5"), "its FILT ENV: 5.5 (%s)", ke < 4u ? shown(ke) : "-");
      knob(EN_K1 + ke, -1);
      CHECK(p[P_X5] == (1 | 8) && p[P_E4] == 69 && p[P_X6] == 0, "FILT ENV a detent down: the original's kind, 69, B 0 (%d %d %d)", p[P_X5], p[P_E4], p[P_X6]); }
    /* 11 */
    { uint32_t h, wk, seq[9], ok = 1;
      static const uint8_t WALK[8] = {1, 2, 4, 3, 5, 6, 7, 7};
      int16_t *p = TSEL->p;
      press(B_HOME); engine(ENGI_POLYMOD);                /* SYNC SWEEP: A's saw with SYNC, B's saw, POLY MOD E>A 70 */
      h = sum();
      k = go(0xFEu);                                      /* (every row looked at) */
      CHECK(k == 9u && sum() == h, "J-PRO: its rows looked at, no value changed");
      k = go(P_SW0 + PRO_SW_PMDST); CHECK(k < 4u && !strcmp(shown(k), "FRQ A"), "a sound of 2.6, its route E>A: FRQ A (%s)", k < 4u ? shown(k) : "-");
      k = go(P_SW0 + PRO_SW_WAVA); CHECK(k < 4u && !strcmp(shown(k), "SAW"), "A's wave: SAW (%s)", shown(k));
      k = go(P_SW0 + PRO_SW_SYNC); CHECK(k < 4u && !strcmp(shown(k), "ON"), "SYNC: ON (%s)", shown(k));
      k = go(P_SW0 + PRO_SW_BMODE); CHECK(k < 4u && !strcmp(shown(k), "KBD"), "B's mode: KBD alone (%s)", shown(k));
      CHECK(sum() == h, ".. and still no value changed");
      wk = go(P_SW0 + PRO_SW_WAVB);
      CHECK(wk < 4u && grp(PRO_SW_WAVB) == 1 && !strcmp(shown(wk), "SAW"), "B's wave: SAW (%s)", shown(wk));
      for (i = 0; i < 8u; i++) { knob(EN_K1 + wk, 1); seq[i] = (uint32_t)grp(PRO_SW_WAVB); ok &= seq[i] == WALK[i + 1u > 7u ? 7u : i + 1u]; }
      CHECK(ok, "a detent a step: each alone, two, all, and the end holds (%u %u %u %u %u %u %u %u)", seq[0], seq[1], seq[2], seq[3], seq[4], seq[5], seq[6], seq[7]);
      CHECK(!strcmp(shown(wk), "ALL"), "all three lit: ALL (%s)", shown(wk));
      CHECK(p[P_X5] == (1 | 8) && p[P_X6] == 0 && p[P_E4] == 70, "the first one set: the original's kind, its route the destination (%d, %d, %d)", p[P_X5], p[P_X6], p[P_E4]);
      for (i = 0; i < 9u; i++) knob(EN_K1 + wk, -1);
      CHECK(grp(PRO_SW_WAVB) == 0 && !strcmp(shown(wk), "NONE") && (p[P_X5] & 32), "back to none lit, and it holds: NONE, B not heard (%s, %d)", shown(wk), p[P_X5]);
      knob(EN_K1 + wk, 1);
      /* LO FREQ: B's KEYBOARD as it shows */
      k = go(P_SW0 + PRO_SW_BMODE);
      knob(EN_K1 + k, 1);
      CHECK(grp(PRO_SW_BMODE) == 3 && (p[P_E1] & 3) == 3 && (p[P_X13] & 64), "LO FRQ on: KBD still lit, its bit the other way (%d, %d, %d)", grp(PRO_SW_BMODE), p[P_E1], p[P_X13]);
      knob(EN_K1 + k, -1);
      CHECK(grp(PRO_SW_BMODE) == 2 && (p[P_E1] & 3) == 0 && !(p[P_X13] & 64) && grp(PRO_SW_WAVB) == 1, "and off: B's saw again (%d, %d)", grp(PRO_SW_BMODE), p[P_E1]);
      /* the words of before */
      k = go(P_SW0 + PRO_SW_FKBD);
      p[P_X1] = 1; frames(2);
      CHECK(k < 4u && !strcmp(shown(k), "1/2"), "the filter's KEYBOARD of before: 1/2 (%s)", shown(k));
      knob(EN_K1 + k, -1); CHECK(p[P_X1] == 0 && !strcmp(shown(k), "OFF"), "turned left: OFF (%d)", p[P_X1]);
      p[P_X1] = 1; knob(EN_K1 + k, 1); CHECK(p[P_X1] == 2 && !strcmp(shown(k), "ON"), "turned right: ON (%d)", p[P_X1]);
      k = go(P_SW0 + PRO_SW_LFO);
      p[P_LWAVE] = 0, p[P_X14] = 0; frames(2);
      h = sum();
      CHECK(k < 4u && !strcmp(shown(k), "SINE"), "the LFO's wave of before: SINE (%s)", shown(k));
      knob(EN_K1 + k, -1); CHECK(sum() == h, "turned left: as it is");
      knob(EN_K1 + k, 1); CHECK(p[P_X14] == (0x30 | 2) && !strcmp(shown(k), "TRI"), "turned right: TRI, never none lit (UX) (%d, %s)", p[P_X14], shown(k));
      /* (UX) the two widths on one scale, the square 5.0; B's 0 of before is the square and turns from there */
      k = go(PRO_PWAK);
      p[P_X0] = 0, p[P_X4] = 0; frames(2);
      CHECK(k < 4u && !strcmp(shown(k), "5.0"), "A's width, the square: 5.0 (%s)", shown(k));
      knob(EN_K1 + k, -1); CHECK(p[P_X0] == -1, "a detent down: -1 (%d)", p[P_X0]);
      k = go(PRO_PWBK);
      CHECK(k < 4u && !strcmp(shown(k), "5.0"), "B's width, 0 of before: 5.0 too (%s)", shown(k));
      knob(EN_K1 + k, 1); CHECK(p[P_X4] == 65, "a detent up: from the square, 65 (%d)", p[P_X4]);
      for (i = 0; i < 100u; i++) knob(EN_K1 + k, -1);
      CHECK(p[P_X4] == 1 && !strcmp(shown(k), "0.0"), "to its narrow end: 1, never the 0 that is the square (%d, %s)", p[P_X4], shown(k));
      for (i = 0; i < 160u; i++) knob(EN_K1 + k, 1);
      CHECK(p[P_X4] == 127 && !strcmp(shown(k), "10"), "to its wide end: 10 (%d, %s)", p[P_X4], shown(k));
      /* (UX) the knob last turned an empty place of this row: the large line is the row's first knob, not blank */
      k = go(P_GLIDE);
      { uint32_t px = 0, j;
        ui.hot_col = 3; ui.force = 1; frames(2);
        for (j = 23u * 240u; j < 49u * 240u; j++) px += screen[j] != 0;
        CHECK(k == 0u && page_id(cur_page(), 3) == 0xFFu && px > 200u, "the large line over an empty place: the row's first knob (%u px)", (unsigned)px); }
      /* the two dials */
      k = go(PRO_CUTALL);
      p[P_E6] = 100, p[P_X17] = 10; frames(2);            /* (steps away from the ends: none) */
      CHECK(k < 4u && !strcmp(shown(k), "6.7"), "the cutoff: 100, 140 of the dial's 207: 6.7 (%s)", shown(k));
      knob(EN_K1 + k, 1); CHECK(p[P_E6] == 101 && p[P_X17] == 0, "a detent: 101, all in CUT (%d, %d)", p[P_E6], p[P_X17]);
      for (i = 0; i < 90u; i++) knob(EN_K1 + k, 1);
      CHECK(p[P_E6] == 127 && p[P_X17] == 40 && !strcmp(shown(k), "10"), "to its end: 127 and 40 more, 10 (%d, %d, %s)", p[P_E6], p[P_X17], shown(k));
      knob(EN_K1 + k, -1); CHECK(p[P_E6] == 127 && p[P_X17] == 39, "one back: past CUT's end first (%d, %d)", p[P_E6], p[P_X17]);
      for (i = 0; i < 260u; i++) knob(EN_K1 + k, -1);
      frames(2);
      CHECK(p[P_E6] == 0 && p[P_X17] == 80 && !strcmp(shown(k), "0.0"), "to its start: 0 and 40 under, 0.0 (%d, %d, %s)", p[P_E6], p[P_X17], shown(k));
      mlu.on = 1, mlu.pick = 0; knob(EN_K1 + k, 1);       /* (Auditor A2: 2.6 took CUTOFF from its page) */
      CHECK(mlu.pick && mlu.id == P_E6, "MIDI LEARN on, the cutoff's dial turned: CUTOFF's value taken (%d, %d)", mlu.pick, mlu.id);
      mlu.on = 0, mlu.pick = 0;
      k = go(PRO_FRQAK);
      p[P_X13] = 64 | 5; frames(2);
      CHECK(k < 4u && !strcmp(shown(k), "5"), "A's FREQUENCY: its semitones (%s)", shown(k));
      for (i = 0; i < 60u; i++) knob(EN_K1 + k, 1);
      CHECK(p[P_X13] == (64 | 48), "to its end: 48, B's KEYBOARD bit kept (%d)", p[P_X13]);
#if !BOARD_SMK37
      CHECK(go(P_SW0 + PRO_SW_WMFREQ) == 9u && go(P_SW0 + PRO_SW_WMREST) == 9u && go(P_X15) == 9u, "the FM-1: no place of WHEEL-MOD's");
#else
      CHECK(go(P_SW0 + PRO_SW_WMFREQ) < 4u && go(P_SW0 + PRO_SW_WMREST) < 4u && go(P_X15) < 4u, "the SMK-37: WHEEL-MOD's three places");
#endif
      /* (after 2.7) the RELEASE switch: lit in every sound of before; off, the mark in P_X19's bit 1, the knobs kept */
      k = go(P_SW0 + PRO_SW_REL);
      CHECK(k < 4u && grp(PRO_SW_REL) == 1 && !(p[P_X19] & 2) && !strcmp(shown(k), "ON"), "the RELEASE switch has its place, lit (%u, %s)", k, k < 4u ? shown(k) : "-");
      { int16_t rel = p[P_REL], fr = p[P_X11], x5 = p[P_X5];
        knob(EN_K1 + k, -1);
        CHECK(grp(PRO_SW_REL) == 0 && (p[P_X19] & 2) && p[P_REL] == rel && p[P_X11] == fr && p[P_X5] == x5 && !strcmp(shown(k), "OFF"),
              "turned left: off, both RELEASE knobs and POLY MOD as they were (%d, %s)", p[P_X19], shown(k));
        knob(EN_K1 + k, 1);
        CHECK(grp(PRO_SW_REL) == 1 && !(p[P_X19] & 2), "and on again (%d)", p[P_X19]); } }
    {   /* (QA S27-05) the filter's ATTACK at its end, then turned on ENV > ENV FLT: no steps past 127 left under it */
        int16_t *p = TSEL->p;
        uint32_t k = 9u, r, j;
        p[P_X8] = 127, p[P_X18] = 27;
        press(B_HOME); press(B_ENV);
        for (r = 0; r < 8u && k == 9u; r++) {
            for (j = 0; j < 4u; j++)
                if (page_id(cur_page(), j) == P_X8)
                    k = j;
            if (k == 9u)
                knob(EN_PRESET, 1);
        }
        CHECK(k < 4u, "ENV FLT's ATK found");
        knob(EN_K1 + k, -1);
        CHECK(p[P_X8] < 127 && p[P_X18] == 0, "one detent down there: under 127, the steps past it gone (%d, %d)", p[P_X8], p[P_X18]);
        for (j = 0; j < 40u && p[P_X8] < 127; j++) knob(EN_K1 + k, 1);
        CHECK(p[P_X8] == 127 && p[P_X18] == 0 && grp(PRO_FATKD - P_SW0) == 127, "and up again: 127, not the end at once (%d, %d)", p[P_X8], p[P_X18]);
    }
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
    /* (2.8, UX 24-Dec) LFO on a synth with RATE on its panel: the row of EDIT with RATE, then LFO, LFO 2, LFO DEST,
     * then the row again; RATE's place lit; no value changed; from EDIT's row the button goes to the LFO's pages; HOME
     * goes back to where the button was pressed; a synth without a panel and the drums as before */
    for (e = 0; e < NENGINES; e++) {
        const synpanel_t *q = ENGINES[e]->panel;
        uint32_t pos, h, first;
        if (!q || ENG_HIDDEN(e))
            continue;
        press(B_HOME); press(B_HOME);
        engine(e);
        for (pos = 0; pos < q->n && q->k[pos].id != P_LRATE; pos++)
            ;
        CHECK(pos < q->n, "%s has RATE on its panel", ENGINES[e]->name);
        h = sum();
        first = ui.home ? 0xFFu : ui.page;
        bdown(B_LFO); frames(3);
        CHECK(!ui.home && cur_page()->fam == FAM_EDIT && cur_page()->id[0] == P_PK0 + (pos & ~3u) && ui.hot_t && ui.hot_col == (pos & 3u),
              "%s: LFO opens EDIT's row with RATE, RATE lit (%s, place %u)", ENGINES[e]->name, cur_page()->title, (unsigned)ui.hot_col);
        bup(B_LFO); frames(3);
        { static const uint8_t want[3] = {P_LRATE, P_LSYNC, P_LD_PIT};
          for (k = 0; k < 3u; k++) {
              press(B_LFO);
              CHECK(cur_page()->fam == FAM_LFO && cur_page()->id[0] == want[k], "%s: LFO again %u: the LFO's page %u (%s)", ENGINES[e]->name, (unsigned)k + 1u, (unsigned)k + 1u, cur_page()->title);
          } }
        press(B_LFO);
        CHECK(cur_page()->fam == FAM_EDIT && cur_page()->id[0] == P_PK0 + (pos & ~3u), "%s: after LFO DEST, the row with RATE again (%s)", ENGINES[e]->name, cur_page()->title);
        CHECK(sum() == h, "%s: the button changed no value", ENGINES[e]->name);
        press(B_HOME);
        CHECK((ui.home ? 0xFFu : ui.page) == first || lnp_stage, "%s: HOME goes back to where LFO was pressed", ENGINES[e]->name);
        press(B_EDIT);                                   /* reached by EDIT: on RATE's row the button goes to the LFO */
        for (k = 0; k < 8u && !(cur_page()->fam == FAM_EDIT && cur_page()->id[0] == P_PK0 + (pos & ~3u)); k++)
            press(B_EDIT);
        if (cur_page()->fam == FAM_EDIT && cur_page()->id[0] == P_PK0 + (pos & ~3u)) {
            press(B_LFO);
            CHECK(cur_page()->fam == FAM_LFO && cur_page()->id[0] == P_LRATE, "%s: on RATE's row by EDIT, LFO opens the LFO's first page (%s)", ENGINES[e]->name, cur_page()->title);
        }
    }
    press(B_HOME); press(B_HOME);
    engine(0);                                           /* ANALOG: no panel */
    press(B_LFO);
    CHECK(cur_page()->fam == FAM_LFO && cur_page()->id[0] == P_LRATE, "ANALOG: LFO opens the LFO page, as before (%s)", cur_page()->title);
    press(B_LFO);
    CHECK(cur_page()->fam == FAM_LFO && cur_page()->id[0] == P_LSYNC, "ANALOG: again, LFO 2 (%s)", cur_page()->title);
    press(B_HOME); press(B_HOME);
    /* (2.8, UX) HOME after LFO: back to where LFO was pressed. From STAGE, after one press and after two; from another
     * row of EDIT: where HOME went from that row without LFO */
    {
        static const uint8_t EJ[2] = {ENGI_DCO, ENGI_FM6};
        uint32_t n, st[3];
        for (e = 0; e < 2u; e++) {
            for (n = 1; n <= 2u; n++) {
                for (k = 0; k < 6u && !lnp_stage; k++)
                    press(B_HOME);
                engine(EJ[e]);
                CHECK(lnp_stage, "%s: on STAGE", ENGINES[EJ[e]]->name);
                for (k = 0; k < n; k++)
                    press(B_LFO);
                CHECK(!lnp_stage && cur_page()->fam == (n == 1u ? FAM_EDIT : FAM_LFO), "%s: STAGE, LFO x %u: %s", ENGINES[EJ[e]]->name, (unsigned)n, cur_page()->title);
                press(B_HOME);
                CHECK(lnp_stage, "%s: STAGE, LFO x %u, HOME: STAGE again", ENGINES[EJ[e]]->name, (unsigned)n);
            }
            for (n = 0; n < 2u; n++) {                   /* EDIT's last row (not RATE's), HOME; the same with LFO between */
                const page_t *row = 0;
                for (k = 0; k < 6u && !lnp_stage; k++)
                    press(B_HOME);
                engine(EJ[e]);
                press(B_EDIT);
                for (k = 0; k < 12u; k++) {
                    const page_t *pg = cur_page();
                    uint32_t j, has = 0;
                    for (j = 0; j < 4u; j++)
                        has |= page_id(pg, j) == P_LRATE;
                    if (pg->fam == FAM_EDIT && lnp_panel_row(pg) >= 0 && !has)
                        row = pg;
                    if (row)
                        break;
                    press(B_EDIT);
                }
                CHECK(row != 0, "%s: a row of EDIT without RATE", ENGINES[EJ[e]]->name);
                if (n)
                    press(B_LFO);
                press(B_HOME);
                st[n] = (uint32_t)lnp_stage << 8 | (uint32_t)ui.home;   /* (the screen: STAGE keeps the last page under it, here RATE's row) */
            }
            CHECK(st[0] == st[1], "%s: EDIT's other row, LFO, HOME: where HOME went from that row (%x, %x)", ENGINES[EJ[e]]->name, (unsigned)st[0], (unsigned)st[1]);
        }
    }
    /* (2.8, QA S28-02, S28-03) FX SENDS is drawn with TONE under it: each row says whose its own values are, whichever of
     * the two pages is the one turned (the sends are the preset's, TONE the bank's); a name over one knob alone is
     * whose only (INSERT: PRESET over WET was cut at the screen's edge) */
    {
        static const uint8_t PG[3] = {P_DIST, P_TFLT, P_IMIX};
        for (k = 0; k < 6u && !lnp_stage; k++)
            press(B_HOME);
        engine(0);
        TSEL->p[P_ITYPE] = 1;
        for (e = 0; e < 3u; e++) {
            const char *s1 = "", *s2 = "", *s3 = "";
            for (k = 0; k < 12u && !(cur_page()->fam == FAM_FX && cur_page()->scope == SC_TRACK && cur_page()->id[0] == PG[e]); k++)
                press(B_FX);
            CHECK(cur_page()->id[0] == PG[e], "the FX page of value %u reached (%s)", (unsigned)PG[e], cur_page()->title);
            if (e < 2u) {
                lnp_row_name(LNP_VP0 * 4u + 16u * 4u, &s1);
                lnp_row_name(LNP_VP0 * 4u + 17u * 4u, &s2);
                CHECK(strstr(s1, "PRESET") && !strstr(s1, "BANK") && !strcmp(s2, "BANK"),
                      "FX SENDS on %s: the sends say PRESET, TONE says BANK (%s; %s)", cur_page()->title, s1, s2);
            } else {
                lnp_row_name(LNP_VP0 * 4u + 23u * 4u, &s3);
                CHECK(!strcmp(s3, "PRESET"), "FX COLOR: over WET alone, whose only (%s)", s3);
                lnp_row_name(LNP_VP0 * 4u + 22u * 4u + 1u, &s3);
                CHECK(strstr(s3, ": PRESET") != 0, "over the INSERT's knobs: its name and whose (%s)", s3);
            }
        }
        TSEL->p[P_ITYPE] = 0;
    }
    /* (2.8, QA S28-04) J-PRO, the LFO's page with SQUARE lit: the wave goes up from the note, to twice a wave's height;
     * its top is on the screen (it was above the drawing: only the upright lines were seen) */
    {
        uint32_t x, y, run, top = 0;
        for (k = 0; k < 6u && !lnp_stage; k++)
            press(B_HOME);
        engine(ENGI_POLYMOD);
        TSEL->p[P_X14] = (int16_t)((TSEL->p[P_X14] & ~0x7F) | 0x30 | 4);
        for (k = 0; k < 12u && !(cur_page()->fam == FAM_LFO && cur_page()->id[0] == P_LSYNC); k++)
            press(B_LFO);
        CHECK(cur_page()->id[0] == P_LSYNC, "J-PRO's second LFO page reached (%s)", cur_page()->title);
        ui.force = 1, frames(6);
        for (y = 24; y < 70u; y++)
            for (x = 1, run = 0; x < 240u; x++) {
                run = screen[y * 240u + x] && screen[y * 240u + x] == screen[y * 240u + x - 1u] ? run + 1u : 0;
                if (run == 40u)
                    top++;
            }
        CHECK(top >= 1u, "the square's top is drawn (%u long lines above the centre)", (unsigned)top);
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
