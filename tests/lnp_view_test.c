/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0-A A5: the page's model for a port (lnp_view.h, lnp_view.c), on the real firmware (the editor's harness:
 * ui_input, ui_draw, the songs). Built with LNP_VIEW 1, as a port builds it.
 *   1. a sound's page: the four columns as draw_column got them (label, value, unit, gauge), the title without its
 *      k / n and the k / n apart, the footer's track and sound; "now" while it is on screen
 *   2. ver: the same frame again changes nothing; a knob turned changes it
 *   3. the setlist (SETLIST, GR_LSET): its rows (tag, name, the selected one), kept on the frames it is not drawn
 *      again, dropped when the screen is another
 *   4. GLO: the title is GLO's page name, k / n its place
 *   5. lnp_view_head: BPM, the transport, the set, SHOW, the message and its kind (a notice, a question armed)
 *   6. bipolar: some page's column is (a parameter's range across 0), and only such ones
 *   7. SOUNDS: each row's engine, USER and track, the list's 16 and the selected place; BROWSE: engine, favourite,
 *      USER, the list's length
 *   8. (2.0) lnp_view_sounds: the song's list as lnp_nsounds / lnp_place_of / lnp_place_info give it, the chosen
 *      one's position, first (the chosen one on the second of 4 rows), each one's player, the drums
 *   9. (2.0, QA QF-62) every page shown, a song loaded, the parts hidden: frames with nothing changed leave ver as it
 *      was (LAYER drew its column 0 twice a frame, "" then SOUND: ver +2 a frame, the FM-1's column drawn again)
 *  10. (2.0, QA QF-63) the FM-1's STAGE hint in Show names the knob as printed, as rehearsal does: PRESETS, not SELECT
 *      (the pixels of the hint's band against the text drawn alone)
 *  11. (2.0, QA QF-61) MIX, the song's level's last page, in the pages' frame as its siblings: the pick top left, the
 *      four columns (SOUND LEVEL SWING PAN), the footer "MIX n/n" after "LAYER n-1/n"; still with nothing changed */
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

static void bipolar(void)
{
    uint32_t p, c, n = 0, bad = 0;
    for (p = 0; p < NPAGES; p++) {
        if (PAGES[p].fam == FAM_GLO || PAGES[p].scope == SC_STEP)
            continue;
        go(p);
        if (!lnp_view_cols_now() || on_drum_page())     /* (the drums' pages: their own columns, below) */
            continue;
        for (c = 0; c < 4u; c++) {
            int16_t *vp;
            const param_desc_t *d = page_desc(cur_page(), c, &vp);
            if (lnp_view.col[c].bipolar)
                n++, bad += !(d && d->min < 0 && d->max > 0);
        }
    }
    CHECK(n > 0u && !bad, "bipolar columns: %u, %u not a signed range", n, bad);
    {   /* (2.0.1, QA VBF-SCR-13) the drums' pages: what centres, what picks (no gauge) */
        static const struct { uint8_t dp; int8_t bip, none0, none1; } DP[3] = {{0, -1, 1, 1}, {1, 3, 1, 0}, {2, 1, 1, 0}};
        uint32_t i;
        for (i = 0; i < 3u; i++) {
            go(page_of(GR_NONE, FAM_ENV));
            song.sel = TRK_DRUM, studio_open(SC_DRUM);
            drum_page = DP[i].dp, ui.force = 1;
            ui_frame(), ui_frame(), ui_frame();
            CHECK(on_drum_page() && lnp_view_cols_now(), "drums page %u: its columns", DP[i].dp);
            for (c = 0; c < 4u; c++)
                CHECK(lnp_view.col[c].bipolar == ((int)c == DP[i].bip), "drums page %u column %u (%s): bipolar %u",
                      DP[i].dp, c, lnp_view.col[c].lb, lnp_view.col[c].bipolar);
            CHECK(lnp_view.col[0].ratio == -1 && (lnp_view.col[1].ratio == -1) == DP[i].none1 &&
                  lnp_view.col[2].ratio >= 0, "drums page %u: no gauge where a column picks (%d %d %d)", DP[i].dp,
                  lnp_view.col[0].ratio, lnp_view.col[1].ratio, lnp_view.col[2].ratio);
        }
        drum_page = 0, song.sel = 0;
        go(page_of(GR_NONE, FAM_ENV));
    }
}

static void lists(void)
{
    uint32_t p = page_of(GR_LSND, 0), i, eng = 0;
    go(p);
    CHECK(lnp_view_rows_now() && lnp_view.total == LNP_SNDS && lnp_view.pos == lnp_snd_sel,
          "SOUNDS: total %u pos %u", lnp_view.total, lnp_view.pos);
    for (i = 0; i < lnp_view.nrows; i++)
        eng += lnp_view.row[i].eng[0] != 0;
    CHECK(eng >= 6u && lnp_view.nrows == LNP_LROWS && strcmp(lnp_view.row[5].eng, "DRUM") != 0 &&   /* (2.0: MY ATUN's */
          lnp_view.row[5].eng[0], "SOUNDS: engines (%u, %u rows, row 6 %s)", eng, lnp_view.nrows,   /* 6 a sound, its */
          lnp_view.row[5].eng);                         /* drums apart; 2.3: 6 rows shown, was 7, the marked one 20 px) */
    CHECK(lnp_view.row[0].trk == 0u, "SOUNDS: T1 plays sound 1 (%u)", lnp_view.row[0].trk);
    p = page_of(GR_BROWSE, 0);
    go(p);
    lnp_btype = 0, lnp_bsel = LNP_BN;                    /* (ALL; the first row, as on entering) */
    lnp_bfix(1);
    ui.force = 1;
    ui_frame();
    ui_frame();
    CHECK(lnp_view_rows_now() && lnp_view.total > 7u && lnp_view.pos < lnp_view.total, "BROWSE: total %u pos %u (%u rows)",
          lnp_view.total, lnp_view.pos, lnp_view.nrows);
    for (i = 0, eng = 0; i < lnp_view.nrows; i++)
        eng += lnp_view.row[i].eng[0] != 0;
    CHECK(eng >= 5u, "BROWSE: engines (%u of %u)", eng, lnp_view.nrows);
    {   /* (2.6.1; 2.7, found by Port) a J- engine's USER sound keeps marks in its kind byte: its TYPE is still its own, in the
         * filter and on its row; never "----" */
        uint32_t k = UP_SLOTS - 1u, was = TSEL->eng_req, wp = TSEL->preset;
        uint16_t wu = TSEL->user;
        set_engine_of(TSEL, ENGI_DCO), apply_preset_to(TSEL, 0), TSEL->engine = TSEL->eng_req;
        CHECK(up_store(k, "JTYPE") == 0 || up_used(k), "a J-106 sound stored in USER");
        CHECK(up_used(k) && (up_crec(k)->kind & 0xC0u), "its record carries the marks (%02x)", up_crec(k)->kind);
        if (up_used(k) && up_kind(k)) {
            lnp_btype = up_kind(k) + 2u;
            CHECK(lnp_bok(LNP_BO + k), "BROWSE: TYPE %u shows the J-106 USER sound", lnp_btype - 2u);
            lnp_btype = 11u;
            CHECK(!lnp_bok(LNP_BO + k), "BROWSE: not under ----");
            CHECK(strcmp(lnp_u_kind(up_kind(k)), "----") != 0, "its tag is its type");
        }
        up_put(k, 0, 0);
        {   /* (2.6.1; 2.7, QA S27-08) USER > NAME saved: the record's marks stay, the sound loads as it was stored.
             * Every engine, its first presets: stored, renamed and its TYPE set, another sound on, loaded, compared */
            uint32_t e, pi, i;
            for (e = 0; e < NENGINES; e++) {
                int bad = 0;
                uint32_t k0 = 0, k1 = 0;
                if (ENG_HIDDEN(e) || !ENGINES[e]->npresets)
                    continue;
                for (pi = 0; pi < ENGINES[e]->npresets && pi < 4u; pi++) {
                    int16_t a[P_NALL];
                    set_engine_of(TSEL, e), apply_preset_to(TSEL, pi), TSEL->engine = TSEL->eng_req;
                    memcpy(a, TSEL->p, sizeof a);
                    if (up_store(k, "RENAME"))
                        continue;
                    k0 = up_crec(k)->kind;
                    lnp_urn_start(k), lnp_urn_nm[0] = 'X', lnp_urn_k = 3, lnp_urn_save();
                    k1 = up_crec(k)->kind;
                    bad += (k0 & 0xC0u) != (k1 & 0xC0u) || up_kind(k) != 3u;
                    set_engine_of(TSEL, e ? 0u : 21u), apply_preset_to(TSEL, 1), TSEL->engine = TSEL->eng_req;
                    bad += up_load(k) != 0 || TSEL->eng_req != e;
                    for (i = 0; i < P_NALL; i++)
                        bad += TSEL->p[i] != a[i] && !param_kept(i);
                    up_put(k, 0, 0);
                }
                CHECK(!bad, "%s: a USER sound renamed is the sound stored (%d off, marks %02x -> %02x)", ENGINES[e]->name, bad, k0, k1);
            }
            lnp_urn = 0;
        }
        set_engine_of(TSEL, was), apply_preset_to(TSEL, wp), TSEL->engine = TSEL->eng_req, TSEL->user = wu;
        lnp_btype = 0;
    }
    lnp_btype = 1, lnp_bnf = 0;                          /* FAV, none yet: the graph says so, no rows */
    ui.force = 1;
    ui_frame();
    CHECK(!lnp_view_rows_now(), "BROWSE FAV, none: the rows of ALL still there (%u)", lnp_view.nrows);
    lnp_btype = 0;
}

static void head(void)
{
    lnp_vhead_t h;
    song.g[G_BPM] = 123;
    ui_message("HELLO");
    lnp_view_head(&h);
    CHECK(h.bpm == 123u && !strcmp(h.msg, "HELLO") && h.set_n == lnp_set.n && h.beats >= 2u,
          "head: BPM %u, msg %s, set %u", h.bpm, h.msg, h.set_n);
    CHECK(h.screen[0] && h.msg_kind == 1u, "head: the screen's name, a notice (%u)", h.msg_kind);
    ui.arm = 0xE2u, ui.arm_t = 60;
    lnp_view_head(&h);
    CHECK(h.msg_kind == 2u, "head: a question armed (%u)", h.msg_kind);
    ui.arm = 0, ui.arm_t = 0;
}

static void sounds(void)
{
    lnp_vsounds_t v;
    uint32_t i, n, k;
    char nm[16], eng[10];
    lnp_view_sounds(&v);
    n = lnp_nsounds();
    CHECK(v.n == (n < 16u ? n : 16u), "sounds: n %u, the core's %u", v.n, n);
    CHECK(n > 4u, "sounds: the test song has more than 4 sounds (%u)", n);
    for (i = 0; i < v.n; i++) {
        k = lnp_place_info(lnp_place_of(i), nm, eng);
        CHECK(v.s[i].place == lnp_place_of(i) && v.s[i].kind == k && k && !strcmp(v.s[i].nm, nm) &&
              !strcmp(v.s[i].eng, eng), "sounds: row %u (place %u, %s %s)", i, v.s[i].place, v.s[i].nm, v.s[i].eng);
        CHECK(v.s[i].trk == (lnp_place_trk(v.s[i].place) < NTRK ? lnp_place_trk(v.s[i].place) : 0xFFu),
              "sounds: row %u's player", i);
    }
    for (i = 0; i < v.n; i++) {                          /* each one chosen in turn: sel, first, its player */
        lnp_play_place(v.s[i].place);
        ui_frame();
        lnp_view_sounds(&v);
        CHECK(v.sel == i, "sounds: chose row %u, sel %u", i, v.sel);
        CHECK(v.first == (i < 1u ? 0u : i - 1u > v.n - 4u ? v.n - 4u : i - 1u), "sounds: row %u, first %u", i, v.first);
        CHECK(v.first <= v.sel && v.sel < v.first + 4u, "sounds: row %u not among the 4 shown", i);
        CHECK(v.s[i].trk < 3u && v.s[i].trk == song.sel, "sounds: row %u's player %u, keys %u", i, v.s[i].trk, song.sel);
        CHECK(!v.s[i].ring, "sounds: the chosen one has no ring mark");
    }
    CHECK(v.level == (uint8_t)TDRUM->p[P_LEVEL] && !strcmp(v.kitnm, DRUM_KIT_NAMES[drum_kit()]) && v.groove[0],
          "sounds: drums (level %u, kit %s, groove %s)", v.level, v.kitnm, v.groove);
    k = v.muted;
    lnp_drums_mute_toggle();
    lnp_view_sounds(&v);
    CHECK(v.muted == !k, "sounds: drums mute %u", v.muted);
    lnp_drums_mute_toggle();
    lnp_place = 0xFFu;
    lnp_view_sounds(&v);
    CHECK(v.sel == 0xFFu && v.first == 0u, "sounds: no choice (sel %u first %u)", v.sel, v.first);
}

static void still(void)
{
    uint32_t i, v, n = 0;
    if (lnp_cur == LNP_NONE)
        lnp_put(1, 1), lnp_set_save();
    lnp_parts_on = 0;
    for (i = 0; i < NPAGES; i++) {
        if (!page_shown(&PAGES[i]))
            continue;
        go(i);
        ui_frame(), ui_frame(), ui_frame();
        v = lnp_view.ver;
        ui_frame(), ui_frame(), ui_frame(), ui_frame();
        CHECK(lnp_view.ver == v, "page %u (%s, graph %u): drawn again with nothing changed (ver +%u in 4 frames)", i,
              PAGES[i].title, PAGES[i].graph, lnp_view.ver - v);
        n++;
    }
    CHECK(n > 20u, "pages shown: %u", n);
}

static int hint_is(const char *s, int32_t x0)   /* STAGE's last line, x0..236: this text, centred, and nothing else */
{
    int32_t x, y, ok = 1, ink = 0, xe;
    cv_begin(240, 18, C_BLACK);
    cv_text(x0 < 0 ? -x0 : x0 + ((236 - x0) - text_w(&FONT_S, s)) / 2, 0, &FONT_S, s, C_DIM);   /* (x0 < 0: left
                                                     * at -x0, 2.2: the SMK's in Show, its pads' mode right of it) */
    xe = x0 < 0 ? -x0 + text_w(&FONT_S, s) : 236;
    x0 = x0 < 0 ? 0 : x0;
    for (y = 0; y < 18 && LNP_SY_HELP + y < 240; y++)   /* (2.2: the help's row, rehearsal 222, Show 227) */
        for (x = x0; x < xe; x++) {
            uint16_t a = cv_px[y * 240 + x], b = screen[(LNP_SY_HELP + y) * 240 + x];
            ink += a != C_BLACK;
            ok &= a == b || a == swap16(b);
        }
    return ok && ink > 20;
}
static void show_hint(void)
{
    if (lnp_cur == LNP_NONE)
        lnp_put(1, 1), lnp_set_save();
    lnp_cue = LNP_NONE, ui.msg_t = 0;
    lnp_stage = 1, lnp_show = 1, ui.home = 0, ui.menu = 0, ui.force = 1;
    ui_frame(), ui_frame(), ui_frame();
    CHECK(hint_is(BOARD_SMK37 ? "PATCH: BANK ORDER" : "HOME: BANK ORDER", BOARD_SMK37 ? -4 : 4) && !hint_is("PRESETS: PRESET", 4),   /* (2.2:
                                                          * alone on its line, centred, UX 13) */
          "Show's hint: HOME: BANK ORDER (BF-F-02; 2.1, QA N21-04: was EDIT<BANK>GLO; 2.2: was HOME: BANK LIST)");
    lnp_show = 0, lnp_stage = 0, ui.force = 1;
    ui_frame();
}

static void mix_frame(void)
{
    uint32_t i, mix = 0xFFu, pick = 0, x, y, k = 0, v;
    if (lnp_cur == LNP_NONE)
        lnp_put(1, 1), lnp_set_save();
    lnp_parts_on = 0, lnp_show = 0;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].scope == SC_TRK)
            mix = i;
    CHECK(mix != 0xFFu, "no MIX (TRACKS) page");
    go(page_of(GR_LSCNL, 0));
    k = lnp_view.k;
    CHECK(!strcmp(lnp_view.title, "LAYER") && lnp_view.n >= 2u, "LAYER: %s %u/%u", lnp_view.title, k, lnp_view.n);
    go(mix);
    ui.msg_t = 0, ui.force = 1;
    ui_frame(), ui_frame();
    CHECK(lnp_view_cols_now() && !strcmp(lnp_view.col[0].lb, "PRESET") && !strcmp(lnp_view.col[1].lb, "LEVEL") &&
          !strcmp(lnp_view.col[2].lb, "SWING") && !strcmp(lnp_view.col[3].lb, "PAN"), "MIX: the four columns (%s %s %s %s)",
          lnp_view.col[0].lb, lnp_view.col[1].lb, lnp_view.col[2].lb, lnp_view.col[3].lb);
    CHECK(lnp_view_foot_now() && !strcmp(lnp_view.title, "MIX") && lnp_view.k == k + 1u && lnp_view.k == lnp_view.n,
          "MIX's footer: %s %u/%u (LAYER %u)", lnp_view.title, lnp_view.k, lnp_view.n, k);
    cv_begin(240, 20, C_BLACK);                          /* the pick: lnp_pick_draw's bars, as the header draws them */
    lnp_pick_draw(lnp_pick_lv());
    for (y = 0; y < 18u; y++)
        for (x = 0; x < 16u; x++) {
            uint16_t a = cv_px[y * 240u + x], b = screen[y * 240u + x];
            pick += a != C_BLACK && (a == b || a == swap16(b));
            pick -= a != b && a != swap16(b) ? 1000u : 0u;
        }
    CHECK(pick > 20u && pick < 1000u, "MIX: the pick top left (%u px)", pick);
    v = lnp_view.ver;
    ui_frame(), ui_frame(), ui_frame();
    CHECK(lnp_view.ver == v, "MIX drawn again with nothing changed");
    go(page_of(GR_LSET, 0));
}

/* (2.0.1, Jim 2026-12-18) STAGE: the chosen sound big; (2.2, Jim 2026-12-18) each of the first three detents in a row
 * changes the preset and keeps it big, the fourth within 1 s of the one before (or four at once) shows the list, until
 * 1 s after the last (2.0.1: the second) */
static void stage_big(void)
{
    uint32_t i;
    if (lnp_cur == LNP_NONE)
        lnp_put(1, 1), lnp_set_save();
    lnp_stage = 1, lnp_show = 0, ui.home = 0, ui.menu = 0, ui.force = 1;
    fm1_ms += 2000u;
    ui_frame();
    if (lnp_nsounds() < 5u) {
        CHECK(0, "STAGE big: the song has %u sounds", lnp_nsounds());
        return;
    }
    lnp_play_place(lnp_place_of(0));
    ui_frame();
    CHECK(!lnp_snd_listing(), "STAGE: the chosen sound big");
    for (i = 1; i <= 3u; i++) {
        lnp_sound_knob(1);
        fm1_ms += 300u, ui_frame();
        CHECK(!lnp_snd_listing() && lnp_list_pos(lnp_place) == i, "STAGE: detent %u in a row, the next sound (%u), still "
              "big", i, lnp_list_pos(lnp_place));
    }
    lnp_sound_knob(1);
    fm1_ms += 300u, ui_frame();
    CHECK(lnp_snd_listing() && lnp_list_pos(lnp_place) == 4u, "STAGE: a fourth within 1 s: the list (%u)",
          lnp_list_pos(lnp_place));
    for (i = 0; i < 5u; i++)
        fm1_ms += 100u, ui_frame();
    CHECK(lnp_snd_listing(), "STAGE: the list ~0.9 s after the last detent (ui_frame: 16 ms each)");
    fm1_ms += 200u, ui_frame();
    CHECK(!lnp_snd_listing(), "STAGE: 1 s after the last: big again");
    fm1_ms += 2000u;
    lnp_sound_knob(1), fm1_ms += 300u, ui_frame();
    lnp_sound_knob(1), fm1_ms += 300u, ui_frame();
    fm1_ms += 1100u, ui_frame();
    lnp_sound_knob(1), fm1_ms += 300u, ui_frame();
    lnp_sound_knob(1), fm1_ms += 300u, ui_frame();
    CHECK(!lnp_snd_listing(), "STAGE: two, a rest of 1.4 s, two: still big (counted again after the rest)");
    fm1_ms += 2000u;
    lnp_sound_knob(-3);
    ui_frame();
    CHECK(!lnp_snd_listing(), "STAGE: three detents at once: still big");
    fm1_ms += 2000u;
    lnp_sound_knob(-4);
    ui_frame();
    CHECK(lnp_snd_listing(), "STAGE: four detents at once: the list");
    fm1_ms += 2000u, ui_frame();
    fm1_ms = (fm1_ms + 2u) & ~1u, ui_frame();            /* (QA AMP-S-02: knobs in one pass, an even ms) */
    CHECK(!lnp_snd_listing(), "STAGE: big again");
    for (i = 0; i < 4u; i++)
        lnp_sound_knob(1);
    ui_frame();
    CHECK(lnp_snd_listing(), "STAGE: four detents in one pass at an even ms: the list");
    fm1_ms += 2000u, ui_frame();
    lnp_stage = 0, ui.force = 1;
    ui_frame();
}

int main(void)
{
    harness_init();
    ui_frame();
    sound_page();
    glo_page();
    set_list();
    bipolar();
    lists();
    head();
    sounds();
    still();
    show_hint();
    stage_big();
    mix_frame();
    if (fails)
        return 1;
    printf("lnp_view: ok (columns, bipolar, title k/n, footer, rows, SOUNDS / BROWSE, head, the song's sounds, pages still, Show's hint, STAGE big, MIX's frame)\n");
    return 0;
}
