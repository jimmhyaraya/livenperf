/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.1 (Jim 2026-12-18, "the presets first", v21/spec-nav-2.1): the navigation on the real firmware (the
 * editor's harness, the FM-1; -DBOARD_SMK37=1 the SMK-37's panel through the same roles), each case in its own process:
 *   1. the tree: level 1 PRESETS 1/3, BANKS 2/3, BANK LIST 3/3 in that order; level 2 PLACES first (BANK, NAME, DRUMS,
 *      LAYER, MIX after it: k/6)
 *   2. STAGE: SAVE opens PRESETS, then the lists' page last shown (RAM); HOME back to STAGE, the preset as it was
 *   3. the lists, the wheels swapped (2.1, the coordinator: lnp_stage.c lnp_lists_wheel): the presets' wheel (printed
 *      PRESETS, EN_SELECT; the SMK's K3) walks the rows as KNOB 1, each heard on the keys' player; the banks' wheel
 *      (printed SELECT, EN_PRESET; K2) the lists, no wrap, out of PRESETS the preset chosen again; HOME: the preset
 *      chosen again. PUT IN BANK's places, BANK LIST's ADD row: the presets' wheel too
 *   4. BANKS: SAVE loads the bank and opens PLACES; HOME: BANKS again
 *   5. BANK LIST: SAVE loads (the list stays); the ADD row: the picker
 *   6. STAGE, the levels' knob: the next / previous bank at once, STAGE kept; edits not saved: NOT SAVED, the turn that
 *      asked does not answer it, a detent after a rest does
 *   7. STAGE, the pages' knob: 2.0.1's sounds (the bank kept)
 *   8. the levels' knob elsewhere (PLACES, EDIT, GLO, the drums): nothing (the page, the sound, the bank kept); the
 *      pages' knob still walks a bank's pages (PLACES > BANK)
 *   9. HOME from a preset's or the drums' pages: back where their button opened them (PLACES, MIX, BANKS, STAGE)
 *  10. STAGE's help line: "SAVE: ALL PRESETS" in rehearsal (Show's EDIT<SONG>GLO: tests/lnp_view_test.c)
 *  lnp_nav21_test shots DIR: the screens as PPM images (STAGE, the lists, PLACES) */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "editor_host.c"

#if BOARD_SMK37                                          /* (the SMK's HAL: fm1_in's edges and steps, tests/qa/smk_test.c) */
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_smk_poll(); lnp_poll(); } }
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; fm1_in.pressed |= 1u << panel.btn[b]; fm1_press_ms = fm1_ms; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); fm1_in.released |= 1u << panel.btn[b]; }
#define ENC_ADD(e, s) (fm1_in.enc_steps[panel.enc[e]] = (int16_t)(fm1_in.enc_steps[panel.enc[e]] + (s)))
#else
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; edges_btn |= 1u << panel.btn[b]; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); }
#define ENC_ADD(e, s) (encs[panel.enc[e]] += (s))
#endif
static void press(uint32_t b) { bdown(b); frames(3); bup(b); frames(3); }
static void knob(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(3); fm1_ms += 500; frames(2); }
static void knob_now(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(1); }   /* (a turn: no rest after) */
static uint32_t page_of(uint32_t graph)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].graph == graph)
            return i;
    return 0xFFu;
}
static uint32_t g_now(void) { return lnp_stage ? 0xFFFFu : ui.home ? 0xFFFEu : cur_page()->graph; }
static void stage(void) { lnp_stage = 1; ui.home = 0; ui.force = 1; frames(4); ui.msg_t = 0; }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
                           fails++; } } while (0)
#define FORK(...) do { int st_; fflush(stdout); pid_t p_ = fork(); if (!p_) { fails = 0; __VA_ARGS__; fflush(stdout); \
                       _exit(fails ? 1 : 0); } waitpid(p_, &st_, 0); if (!WIFEXITED(st_) || WEXITSTATUS(st_)) fails++; } while (0)

static int hint_is(const char *s, int32_t x0)   /* STAGE's last line, x0..236: this text, centred, and nothing else */
{
    int32_t x, y, ok = 1, ink = 0;
    cv_begin(240, 18, C_BLACK);
    cv_text(x0 + ((236 - x0) - text_w(&FONT_S, s)) / 2, 0, &FONT_S, s, C_DIM);
    for (y = 0; y < 18; y++)
        for (x = x0; x < 236; x++) {
            uint16_t a = cv_px[y * 240 + x], b = screen[(LNP_SY_FOOT + 2 + y) * 240 + x];
            ink += a != C_BLACK;
            ok &= a == b || a == swap16(b);
        }
    return ok && ink > 20;
}
static void ppm(const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    unsigned i;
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
static void shot(const char *dir, const char *nm) { fm1_ms += 3000; frames(2); ui.msg_t = 0; ui.force = 1; frames(3); ppm(dir, nm); }

int main(int argc, char **argv)
{
    uint32_t b0, b1, i, n, k;
    harness_init();
    frames(10);
#if BOARD_SMK37
    frames(30);                                          /* (the faders settle; the guide closed: PATCH + PARA) */
    if (lnp_gd) {
        bdown(B_HOME); frames(1); bdown(B_SAVE); frames(2); bup(B_SAVE); bup(B_HOME); frames(4);
    }
#endif
    if (lnp_cur == LNP_NONE || lnp_set.n < 3u) {         /* (three banks in the list: the walk has a middle) */
        for (i = 1; lnp_set.n < 3u && i < 4u; i++)
            if (!lnp_used(i))
                lnp_put(i, 1), lnp_set_add(i);
        lnp_set_save();
    }
    if (lnp_cur == LNP_NONE)
        lnp_load_now(lnp_set.slot[0]);
    frames(5);
    stage();
    b0 = lnp_cur;
    CHECK(lnp_cur != LNP_NONE && lnp_set.n >= 3u && !lnp_unsaved(), "a bank loaded, three in the list (%u)", lnp_set.n);
    if (argc > 2 && !strcmp(argv[1], "shots")) {
        const char *d = argv[2];
        shot(d, "01-stage");
        press(B_SAVE), shot(d, "02-presets");
        knob(EN_SELECT, 3), shot(d, "03-presets-row3");
        knob(EN_PRESET, 1), shot(d, "04-banks");
        knob(EN_PRESET, 1), shot(d, "05-banklist");
        press(B_SAVE), shot(d, "06-banklist-loaded");
        knob(EN_PRESET, -1), press(B_SAVE), shot(d, "07-places");
        knob(EN_SELECT, 1), shot(d, "08-bank");
        press(B_HOME), shot(d, "09-banks-again");
        press(B_HOME), shot(d, "10-stage-again");
        knob(EN_PRESET, 1), shot(d, "11-stage-nextbank");
        lnp_show = 1, lnp_stage = 1, shot(d, "12-show");
        return 0;
    }

    /* 1. the tree */
    FORK(static const uint32_t L1[3] = {GR_BROWSE, GR_LLIB, GR_LSET};
         static const char *const T1[3] = {"PRESETS", "BANKS", "BANK LIST"};
         for (i = 0, n = 0; i < NPAGES; i++)
             if (PAGES[i].fam == FAM_SAVE && lnp_level(&PAGES[i]) == 1u) {
                 CHECK(n < 3u && PAGES[i].graph == L1[n] && !strcmp(PAGES[i].title, T1[n]), "level 1, page %u: %s", n,
                       PAGES[i].title);
                 lnp_open_graph(PAGES[i].graph); frames(2);
                 CHECK(page_pos(&k) == n + 1u && k == 3u, "%s: %u/%u", PAGES[i].title, page_pos(&k), k);
                 n++;
             }
         CHECK(n == 3u, "three lists (%u)", n);
         lnp_open_graph(GR_LSND); frames(2);
         CHECK(lnp_level(cur_page()) == 2u && page_pos(&k) == 1u && !strcmp(cur_page()->title, "PLACES"),
               "PLACES: the bank's first page (%u)", page_pos(&k));
         lnp_mix_pos(&k);
         CHECK(k == 6u, "the bank's pages: PLACES BANK NAME DRUMS LAYER MIX (%u)", k);
         CHECK(!strcmp(PAGES[page_of(GR_LSONG)].title, "BANK"), "SONG's page: BANK"));

    /* 2. STAGE: SAVE opens PRESETS (at first), then the lists' page last shown; HOME back, nothing changed */
    FORK(uint32_t e = TSEL->eng_req, p = TSEL->preset, pl = lnp_place;
         press(B_SAVE);
         CHECK(!lnp_stage && g_now() == GR_BROWSE, "STAGE > SAVE: PRESETS (%x)", g_now());
         knob(EN_SELECT, 2);
         CHECK(g_now() == GR_BROWSE && (TSEL->eng_req != e || TSEL->preset != p),
               "PRESETS, the presets' wheel: the rows heard on the keys' player, PRESETS kept (%x)", g_now());
         press(B_HOME);
         CHECK(lnp_stage && TSEL->eng_req == e && TSEL->preset == p && lnp_place == pl && lnp_cur == b0,
               "HOME: STAGE, the preset chosen again (%u %u, was %u %u)", TSEL->eng_req, TSEL->preset, e, p);
         press(B_SAVE); knob(EN_SELECT, 3);
         CHECK(g_now() == GR_BROWSE && (TSEL->eng_req != e || TSEL->preset != p), "PRESETS, a row tried");
         knob(EN_PRESET, 1);
         CHECK(g_now() == GR_LLIB && TSEL->eng_req == e && TSEL->preset == p && !lnp_unsaved(),
               "PRESETS, a row tried, the banks' wheel: BANKS, the preset chosen again, nothing unsaved");
         knob(EN_PRESET, 1);
         CHECK(g_now() == GR_LSET, "the banks' wheel +2: BANK LIST (%x)", g_now());
         knob(EN_PRESET, 1);
         CHECK(g_now() == GR_LSET, "the banks' wheel: no wrap past BANK LIST");
         knob(EN_PRESET, -2);
         CHECK(g_now() == GR_BROWSE, "the banks' wheel -2: PRESETS (%x)", g_now());
         knob(EN_PRESET, -1);
         CHECK(g_now() == GR_BROWSE, "the banks' wheel: no wrap before PRESETS");
         knob(EN_PRESET, 2);
         CHECK(g_now() == GR_LSET, "the banks' wheel +2 at once: BANK LIST (%x)", g_now());
         press(B_HOME);
         CHECK(lnp_stage, "BANK LIST > HOME: STAGE");
         press(B_SAVE);
         CHECK(g_now() == GR_LSET, "SAVE again: BANK LIST, the page last shown (%x)", g_now());
         press(B_HOME); press(B_SAVE); knob(EN_PRESET, -1); press(B_HOME); press(B_SAVE);
         CHECK(g_now() == GR_LLIB && lnp_slot == lnp_cur, "SAVE: BANKS, on the bank loaded (%x)", g_now()));

    /* 3. PRESETS: the presets' wheel is KNOB 1 (the rows), ALGORITHM too (the wheels swapped on the lists) */
    FORK(uint32_t r0;
         press(B_SAVE);
         r0 = lnp_bsel;
         knob(EN_SELECT, 1);
         CHECK(lnp_bsel != r0 && g_now() == GR_BROWSE, "PRESETS, the presets' wheel +1: the next row (%u, was %u)",
               lnp_bsel, r0);
         n = lnp_bsel;
         knob(EN_K1, -1);
         CHECK(lnp_bsel == r0, "KNOB 1 -1: back (%u)", lnp_bsel);
         knob(EN_ALGO, 1);
         CHECK(lnp_bsel == n, "ALGORITHM +1: as KNOB 1 (%u)", lnp_bsel);
         /* SAVE: PUT IN BANK (BROWSE's USE, PUT ON's places) */
         press(B_SAVE);
         CHECK(lnp_pon_on(), "PRESETS > SAVE: PUT IN BANK's places");
         n = lnp_pon_row;
         knob(EN_SELECT, n ? -1 : 1);
         CHECK(lnp_pon_on() && g_now() == GR_BROWSE && lnp_pon_row != n,
               "the presets' wheel there: the places, as KNOB 1 (%u, was %u)", lnp_pon_row, n);
         press(B_HOME);
         CHECK(!lnp_pon_on() && g_now() == GR_BROWSE, "HOME: the list again"));

    /* 4. BANKS: SAVE loads the bank and opens PLACES; HOME: BANKS */
    FORK(press(B_SAVE); knob(EN_PRESET, 1);
         CHECK(g_now() == GR_LLIB, "BANKS (%x)", g_now());
         k = lnp_slot;
         knob(EN_SELECT, 1);
         CHECK(g_now() == GR_LLIB && lnp_slot != k, "BANKS, the presets' wheel: the rows (%u, was %u)", lnp_slot, k);
         for (k = 0; k < LNP_SONGS && (k == lnp_cur || !lnp_used(k)); k++)
             ;
         CHECK(k < LNP_SONGS, "another bank saved");
         lnp_slot = (uint8_t)k; frames(2);
         press(B_SAVE);
         CHECK(lnp_cur == k && g_now() == GR_LSND, "BANKS > SAVE: bank %u loaded (%u), PLACES (%x)", k, lnp_cur, g_now());
         knob(EN_SELECT, 1);
         CHECK(g_now() == GR_LSONG, "PLACES > the pages' knob +1: BANK (%x)", g_now());
         press(B_HOME);
         CHECK(g_now() == GR_LLIB, "BANK > HOME: BANKS (%x)", g_now());
         press(B_HOME);
         CHECK(lnp_stage, "BANKS > HOME: STAGE"));

    /* 5. BANK LIST: SAVE loads (the list stays); the ADD row: the picker */
    FORK(press(B_SAVE); knob(EN_PRESET, 2);
         CHECK(g_now() == GR_LSET, "BANK LIST");
         lnp_pos = (uint8_t)(lnp_at(lnp_cur, lnp_spos) == 1 ? 2 : 1); frames(2);
         b1 = lnp_set.slot[lnp_pos];
         press(B_SAVE);
         CHECK(lnp_cur == b1 && g_now() == GR_LSET, "BANK LIST > SAVE: LOAD (%u, wanted %u), the list kept (%x)", lnp_cur,
               b1, g_now());
         knob(EN_SELECT, 10);
         CHECK(lnp_pos == lnp_set.n && g_now() == GR_LSET, "the presets' wheel: down to the ADD row (%u of %u)", lnp_pos,
               lnp_set.n);
         press(B_SAVE);
         CHECK(lnp_spk, "ADD: the picker");
         press(B_HOME);
         CHECK(!lnp_spk && g_now() == GR_LSET, "HOME: out of the picker"));

    /* 6. STAGE, the levels' knob: the next / previous bank at once */
    FORK(int32_t a = lnp_at(lnp_cur, lnp_spos);
         knob(EN_PRESET, 1);
         CHECK(lnp_stage && lnp_at(lnp_cur, lnp_spos) == a + 1, "STAGE, levels' knob +1: the next bank (%d, was %d)",
               lnp_at(lnp_cur, lnp_spos), a);
         knob(EN_PRESET, -1);
         CHECK(lnp_stage && lnp_at(lnp_cur, lnp_spos) == a, "-1: back (%d)", lnp_at(lnp_cur, lnp_spos)));
    FORK(uint32_t c = lnp_cur;
         song.g[G_SWING] = (int16_t)(song.g[G_SWING] + 7); lnp_hdr_touch(); frames(2);
         CHECK(lnp_unsaved(), "an edit not saved");
         knob_now(EN_PRESET, 1);
         CHECK(lnp_cur == c && ui.msg_t && strstr(ui.msg, "NOT SAVED"), "edits: NOT SAVED asked, the bank kept (%s)", ui.msg);
         for (i = 0; i < 6u; i++) {
             fm1_ms += 150; knob_now(EN_PRESET, 1);
         }
         CHECK(lnp_cur == c, "the turn that asked never answers it (%u)", lnp_cur);
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         CHECK(lnp_cur != c && lnp_stage, "a detent after a rest: the next bank (%u)", lnp_cur));

    /* 7. STAGE, the pages' knob: the sounds (2.0.1), the bank kept */
    FORK(uint32_t c = lnp_cur, p0;
         lnp_play_place(lnp_place_of(0)); frames(2); p0 = lnp_place;
         knob(EN_SELECT, 1);
         CHECK(lnp_cur == c && lnp_place != p0 && lnp_stage, "STAGE, the pages' knob: the next sound, the bank kept"));

    /* 8. the levels' knob elsewhere: nothing */
    FORK(static const uint32_t G[4] = {GR_LSND, GR_LSONG, GR_LSCNL, GR_LSETUP};
         for (i = 0; i < 4u; i++) {
             uint32_t pg = page_of(G[i]), c = lnp_cur, pl;
             lnp_open_idx(pg); frames(2);
             if (G[i] == GR_LSND)
                 lnp_snd_sel = 0, frames(1);
             pl = lnp_snd_sel;
             knob(EN_PRESET, 1); knob(EN_PRESET, -2);
             CHECK(ui.page == pg && !lnp_stage && lnp_cur == c && lnp_snd_sel == pl && !lnp_unsaved(),
                   "%s: the levels' knob does nothing (page %u, was %u)", PAGES[pg].title, ui.page, pg);
         }
         open_family(FAM_EDIT); frames(2);
         n = ui.page;
         knob(EN_PRESET, 1);
         CHECK(ui.page == n && !lnp_stage, "EDIT: the levels' knob does nothing"));

    /* 9. HOME from a preset's or the drums' pages: back where their button opened them */
    FORK(lnp_open_graph(GR_LSND); frames(2); press(B_EDIT);
         CHECK(cur_page()->fam == FAM_EDIT, "PLACES > EDIT");
         press(B_ENV);
         press(B_HOME);
         CHECK(g_now() == GR_LSND, "EDIT, ENV, HOME: PLACES (%x)", g_now()));
    FORK(lnp_open_graph(GR_LSONG); frames(2); go_home(); frames(2); press(B_LFO);
         CHECK(cur_page()->fam == FAM_LFO, "MIX > LFO");
         press(B_HOME);
         CHECK(ui.home || (!lnp_stage && cur_page()->scope == SC_TRK), "LFO, HOME: MIX"));
    FORK(press(B_SAVE); knob(EN_PRESET, 1); press(B_SEQ);
         CHECK(g_now() == GR_LGRV, "BANKS > SEQ: GROOVE (%x)", g_now());
         knob(EN_SELECT, 2);
         CHECK(on_drum_page(), "the pages' knob: the drums' KIT");
         press(B_HOME);
         CHECK(g_now() == GR_LLIB, "KIT, HOME: BANKS (%x)", g_now()));
    FORK(press(B_SEQ);
         CHECK(g_now() == GR_LGRV, "STAGE > SEQ: GROOVE");
         press(B_HOME);
         CHECK(lnp_stage, "GROOVE, HOME: STAGE"));
    FORK(press(B_EDIT); press(B_HOME);
         CHECK(lnp_stage, "STAGE > EDIT > HOME: STAGE"));

    /* 10. STAGE's help line */
    FORK(lnp_tips = 0; stage(); frames(3);
         CHECK(hint_is(BOARD_SMK37 ? "PARA: ALL PRESETS" : "SAVE: ALL PRESETS", 4), "STAGE's help: SAVE: ALL PRESETS"));

#if BOARD_SMK37
    /* 11. the SMK-37: < and > on the lists walk them (a pages' step, lnp_smk.c), as K3 */
    FORK(lnp_lists_pg = 0xFFu; press(B_SAVE);
         CHECK(g_now() == GR_BROWSE, "SMK: STAGE > PARA: PRESETS (%x)", g_now());
         for (i = 0; i < 3u; i++) {
             fm1_in.buttons |= 1u << (SMK_BTN_RIGHT - (i == 2u)); frames(3);
             fm1_in.buttons &= ~(3u << SMK_BTN_LEFT); frames(3);
             CHECK(g_now() == (i == 0u ? GR_LLIB : i == 1u ? GR_LSET : GR_LLIB), "SMK: %s: %x", i == 2u ? "<" : ">", g_now());
         }
         press(B_HOME);
         CHECK(lnp_stage, "SMK: PATCH on BANKS: STAGE"));
#endif

    if (fails)
        printf("lnp_nav21: %d failures\n", fails);
    else
        printf("lnp_nav21: ok (the lists PRESETS BANKS BANK LIST, PLACES first, SAVE / HOME, the levels' knob: banks on STAGE, "
               "rows in the lists, nothing elsewhere; HOME back where a preset's or the drums' pages opened)\n");
    return fails != 0;
}
