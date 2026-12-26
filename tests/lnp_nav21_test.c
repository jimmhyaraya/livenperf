/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.1 (Jim 2026-12-18, "the presets first", v21/spec-nav-2.1): the navigation on the real firmware (the
 * editor's harness, the FM-1; -DBOARD_SMK37=1 the SMK-37's panel through the same roles), each case in its own process:
 *   1. the tree: level 1 PRESETS 1/3, BANKS 2/3, BANK LIST 3/3 in that order; level 2 PLACES first (BANK, NAME, DRUMS,
 *      LAYER, MIX after it: k/6). (2.2, Jim on the Elite: level 1 BANK PRESETS 1/4 (was PLACES), BANKS 2/4, ALL
 *      PRESETS 3/4 (was PRESETS), BANK ORDER 4/4 (was BANK LIST); level 2 BANK 1/5 .. MIX 5/5; SAVE on STAGE always
 *      BANK PRESETS on the preset playing, SAVE there edits the one marked; SAVE on BANKS: BANK, HOME there: BANKS.
 *      The two PRESETS footers whole, without the sound's name. Below, the 2.1 texts as they were, the 2.2 changes
 *      said where they are)
 *   2. STAGE: SAVE opens PRESETS, then the lists' page last shown (RAM); HOME back to STAGE, the preset as it was
 *   3. the lists, the wheels swapped (2.1, the coordinator: lnp_stage.c lnp_lists_wheel): the presets' wheel (printed
 *      PRESETS, EN_SELECT; the SMK's K3) walks the rows as KNOB 1, each heard on the keys' player; the banks' wheel
 *      (printed SELECT, EN_PRESET; K2) the lists, no wrap, out of PRESETS the preset chosen again; HOME: the preset
 *      chosen again. PUT IN BANK's places, BANK LIST's ADD row: the presets' wheel too; on PUT IN BANK's places
 *      the banks' wheel (the SMK's < >) does nothing (2.1, UX: it left them for BANKS unsaid)
 *   4. BANKS: SAVE loads the bank and opens PLACES; HOME: BANKS again
 *   5. BANK LIST: SAVE loads (the list stays); the ADD row: the picker
 *   6. STAGE, the levels' knob: the next / previous bank at once, STAGE kept; edits not saved: NOT SAVED, the turn that
 *      asked does not answer it, a detent after a rest does
 *   7. STAGE, the pages' knob: 2.0.1's sounds (the bank kept)
 *   8. the levels' knob elsewhere (PLACES, EDIT, GLO, the drums): nothing (the page, the sound, the bank kept); the
 *      pages' knob still walks a bank's pages (PLACES > BANK)
 *   9. HOME from a preset's or the drums' pages: back where their button opened them (PLACES, MIX, BANKS, STAGE)
 *  10. STAGE's help line: "SAVE: ALL PRESETS" in rehearsal; Show's HOME: BANK LIST (SMK PATCH: BANK LIST), still
 *  12. (2.1, UX on a6de79f) the texts: KNOB 4 PUT IN on PRESETS, BANK / OPEN on BANKS; the bank's pages by their own
 *      names (NAME 3/6, DRUMS 4/6); MIX's first column the place, not a squeezed name; ADD TO LIST, IN LIST; the tips
 *      (the wheels PRESET / BANK, ALGO: BPM, SEQ: THE DRUMS, A BANK CAN BE A SONG kept, no HOLD EDIT FOR SOUNDS) and
 *      the line under them; the welcome's EVERY PRESET BY TYPE OR ENGINE
 *  13. a notice belongs to its page: ENGINE .. from PRESETS gone on BANKS; NOT PUT IN BANK only from PUT IN BANK's
 *      places, gone on STAGE; a notice said with the page change stays
 *  14. (V21-04) a preset edited and not stored, the bank saved: every bank change of rehearsal asks NOT SAVED as an
 *      unsaved bank does (the levels' wheel, the SMK's < >, the pedal's BANK+, BANKS' and BANK LIST's SAVE); Show
 *      never asks
 *  15. QA's 2.1 pass: N21-01 the levels' wheel's NOT SAVED is a no to any other control (HOME, SAVE, EDIT, the presets'
 *      wheel): the next detent asks again, never goes unseen; N21-02 PRESETS left by any way but its SAVE (ENV, EDIT,
 *      FX, SEQ, GLO) gives the preset tried back; N21-03 BANKS keeps its row after a preset's page and HOME
 *  16. QA SMK on a6de79f: S21-01 a place picked on PRESETS (a pad) while a preset is tried: STAGE shows and plays that
 *      place's own preset, the bank clean; S21-05 STAGE > GLO > EDIT > HOME: GLO, then STAGE
 *  17. QA N21-05: PRESETS left with nothing moved (HOME, FX, SEL, ENV, LFO, EDIT) writes nothing to the flash
 *  18. QA N21-06: HOME held 3 s on PRESETS, a row tried: the preset given back first, Show without NOT SAVED. V21-05 /
 *      S21-08: a preset edited, the bank changed anyway (asked, then again; in Show; loaded by itself): the edit gone
 *      with it, no player keeps it; the next bank does not ask, SAVE and Show do not say PRESET NOT STORED
 *  19. PLACES > STORE onto the edited preset's own place: kept as a USER sound (its own, or a new one for a factory
 *      preset) that the place plays: nothing unsaved, no NOT SAVED; the bank loaded again has the edit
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
static void edit_preset(void)                       /* a preset's edit, not stored; the bank as saved */
{
    trk[0].p[P_ATK] = (int16_t)(trk[0].p[P_ATK] < 60 ? trk[0].p[P_ATK] + 20 : trk[0].p[P_ATK] - 20);
    frames(2);
}
static void pedal(uint32_t cc, uint32_t v)          /* a pedal's CC, as lnp_seq.c queues it */
{
    lnp_mq[lnp_mq_w % LNP_MQ] = cc << 7 | v;
    lnp_mq_w++;
    frames(2);
}
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
                           fails++; } } while (0)
#define FORK(...) do { int st_; fflush(stdout); pid_t p_ = fork(); if (!p_) { fails = 0; __VA_ARGS__; fflush(stdout); \
                       _exit(fails ? 1 : 0); } waitpid(p_, &st_, 0); if (!WIFEXITED(st_) || WEXITSTATUS(st_)) fails++; } while (0)

static const char *col_val(uint32_t c, int lb)      /* KNOB c's column as drawn now: its label or value */
{
    ui.force = 1, frames(1);
    return !lnp_view_cols_now() ? "?" : lb == 2 ? lnp_view.col[c].un : lb ? lnp_view.col[c].lb : lnp_view.col[c].val;
}
static int foot_is(const char *t, uint32_t k, uint32_t n)
{
    ui.force = 1, frames(1);
    return lnp_view_foot_now() && !strcmp(lnp_view.title, t) && lnp_view.k == k && lnp_view.n == n;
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
static int ink_at(const char *s, int32_t x0, int32_t y0, uint16_t c)   /* (QX) this text's ink on the screen there */
{
    int32_t x, y, ok = 1, ink = 0;
    cv_begin(240, 18, C_BLACK);
    cv_text(x0, 0, &FONT_S, s, c);
    for (y = 0; y < 18 && y0 + y < 240; y++)
        for (x = 0; x < 240; x++) {
            uint16_t a = cv_px[y * 240 + x], b = screen[(y0 + y) * 240 + x];
            if (a != C_BLACK)
                ink++, ok &= a == b || a == swap16(b);
        }
    return ok && ink > 10;
}
static int band_is(const char *s)                   /* (QX; 2.2: the bank line, NEXT / LAST BANK's band gone) STAGE's
                                                     * bank line across: outlined, this text centred, nothing else */
{
    int32_t x, y, ok = 1;
    cv_begin(240, 20, C_BLACK);
    lnp_rframe(2, 0, 236, 20, C_DIM);
    cv_text(120 - (int32_t)text_w(&FONT_S, s) / 2, 3, &FONT_S, s, C_DIM);
    for (y = 0; y < 20; y++)
        for (x = 0; x < 240; x++) {
            uint16_t a = cv_px[y * 240 + x], b = screen[(LNP_SYM->line + y) * 240 + x];
            ok &= a == b || a == swap16(b);
        }
    return ok;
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
    }
    lnp_set_save();                                      /* (2.3: the factory's 3 banks already there: saved all the same,
                                                          * the walk starts clean as before; the first frame marks the set
                                                          * to save, its autosave not yet due) */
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
        knob(EN_PRESET, 1), shot(d, "08-bank");
        press(B_HOME), shot(d, "09-banks-again");
        press(B_HOME), shot(d, "10-stage-again");
        knob(EN_PRESET, 1), shot(d, "11-stage-nextbank");
        for (i = 0; i < 5u; i++) {                       /* (the bank's pages: PLACES 1/6 .. MIX 6/6) */
            static const char *const NM[5] = {"13-bank-2", "14-name-3", "15-drums-4", "16-layer-5", "17-mix-6"};
            stage(); press(B_SAVE); knob(EN_PRESET, -2); knob(EN_PRESET, 1); press(B_SAVE);   /* (BANKS > SAVE: PLACES) */
            knob(EN_PRESET, (int32_t)i + 1), shot(d, NM[i]);
            press(B_HOME), press(B_HOME);
        }
        stage(); lnp_tips = 1; ui_input_ms = fm1_ms; fm1_ms += 21000; frames(2);
        for (i = 0; i < LNP_NTIP; i++) {                 /* (STAGE's tips, each) */
            char nm[16];
            snprintf(nm, sizeof nm, "20-tip-%02u", i);
            lnp_tip_on = 1, lnp_tip_i = (uint8_t)((i + LNP_NTIP - 1u) % LNP_NTIP), lnp_tip_t = fm1_ms - 9000u;
            ui.force = 1, frames(2), ppm(d, nm);
        }
        lnp_gd = 1, ui.force = 1, frames(3), ppm(d, "30-guide");
        lnp_gd = 0, ui.force = 1, frames(3);
        lnp_show = 1, lnp_stage = 1, shot(d, "12-show");
        return 0;
    }

    /* 1. the tree */
    FORK(static const uint32_t L1[4] = {GR_LSND, GR_LLIB, GR_BROWSE, GR_LSET};   /* (2.2, Jim on the Elite: four, */
         static const char *const T1[4] = {"BANK PRESETS", "BANKS", "ALL PRESETS", "BANK ORDER"};   /* in this order) */
         for (i = 0, n = 0; i < NPAGES; i++)
             if (PAGES[i].fam == FAM_SAVE && lnp_level(&PAGES[i]) == 1u) {
                 CHECK(n < 4u && PAGES[i].graph == L1[n] && !strcmp(PAGES[i].title, T1[n]), "level 1, page %u: %s", n,
                       PAGES[i].title);
                 lnp_open_graph(PAGES[i].graph); frames(2);
                 CHECK(page_pos(&k) == n + 1u && k == 4u, "%s: %u/%u", PAGES[i].title, page_pos(&k), k);
                 CHECK(n < 4u && !strcmp(lnp_sv_screen(), T1[n]), "STATE's SCREEN on %s: %s", PAGES[i].title,
                       lnp_sv_screen());   /* (2.1: the app's name, the screen's title) */
                 CHECK(n >= 4u || foot_is(T1[n], n + 1u, 4u), "%s %u/4 (%s %u/%u)", T1[n % 4u], n + 1u, lnp_view.title,
                       lnp_view.k, lnp_view.n);
                 n++;
             }
         CHECK(n == 4u, "four lists (%u)", n);
         lnp_open_graph(GR_LSONG); frames(2);
         CHECK(lnp_level(cur_page()) == 2u && page_pos(&k) == 1u && !strcmp(cur_page()->title, "BANK"),
               "BANK: the bank's first page (2.2; %u)", page_pos(&k));
         lnp_mix_pos(&k);
         CHECK(k == 5u, "the bank's pages: BANK NAME DRUMS LAYER MIX (%u)", k);
         CHECK(!strcmp(PAGES[page_of(GR_LSONG)].title, "BANK"), "SONG's page: BANK"));

    /* 2. STAGE: SAVE opens BANK PRESETS, always, on the preset playing (2.2, Jim: no page remembered); HOME back,
     *    nothing changed; the banks' wheel walks the four lists, no wrap */
    FORK(uint32_t e = TSEL->eng_req, p = TSEL->preset, pl = lnp_place, s0;
         press(B_SAVE);
         CHECK(!lnp_stage && g_now() == GR_LSND && lnp_snd_sel == pl, "STAGE > SAVE: BANK PRESETS, on the preset "
               "playing (%x, row %u, playing %u)", g_now(), lnp_snd_sel, pl);
         s0 = lnp_snd_sel;
         knob(EN_SELECT, 1);
         CHECK(g_now() == GR_LSND && lnp_snd_sel != s0, "BANK PRESETS, the presets' wheel: the rows (%u, was %u)",
               lnp_snd_sel, s0);
         press(B_HOME);                                  /* (BANK PRESETS as 2.1's PLACES: what was heard stays, 1.2) */
         CHECK(lnp_stage && lnp_cur == b0 && !lnp_unsaved(), "HOME: STAGE, the bank as it was (%u)", lnp_cur);
         e = TSEL->eng_req, p = TSEL->preset;
         press(B_SAVE); knob(EN_PRESET, 2);
         CHECK(g_now() == GR_BROWSE, "the banks' wheel +2: ALL PRESETS (%x)", g_now());
         knob(EN_SELECT, 3);
         CHECK(g_now() == GR_BROWSE && (TSEL->eng_req != e || TSEL->preset != p), "ALL PRESETS, a row tried");
         knob(EN_PRESET, -1);
         CHECK(g_now() == GR_LLIB && TSEL->eng_req == e && TSEL->preset == p && !lnp_unsaved(),
               "ALL PRESETS, a row tried, the banks' wheel -1: BANKS, the preset chosen again, nothing unsaved");
         knob(EN_PRESET, 2);
         CHECK(g_now() == GR_LSET, "the banks' wheel +2: BANK ORDER (%x)", g_now());
         knob(EN_PRESET, 1);
         CHECK(g_now() == GR_LSET, "the banks' wheel: no wrap past BANK ORDER");
         knob(EN_PRESET, -3);
         CHECK(g_now() == GR_LSND, "the banks' wheel -3: BANK PRESETS (%x)", g_now());
         knob(EN_PRESET, -1);
         CHECK(g_now() == GR_LSND, "the banks' wheel: no wrap before BANK PRESETS");
         knob(EN_PRESET, 3);
         CHECK(g_now() == GR_LSET, "the banks' wheel +3 at once: BANK ORDER (%x)", g_now());
         CHECK(foot_is("BANK ORDER", 4u, 4u) && !lnp_ft_bare, "BANK ORDER 4/4, the sound's name beside it (%s %u/%u)",
               lnp_view.title, lnp_view.k, lnp_view.n);
         press(B_HOME);
         CHECK(lnp_stage, "BANK ORDER > HOME: STAGE");
         press(B_SAVE);
         CHECK(g_now() == GR_LSND, "SAVE again: BANK PRESETS, not the page last shown (%x)", g_now());
         press(B_HOME); press(B_SAVE); knob(EN_PRESET, 1); press(B_HOME); press(B_SAVE);
         CHECK(g_now() == GR_LSND, "BANKS > HOME > SAVE: BANK PRESETS (%x)", g_now());
         knob(EN_PRESET, 1);
         CHECK(g_now() == GR_LLIB && lnp_slot == lnp_cur, "BANKS, on the bank loaded (%x)", g_now()));

    /* 3. PRESETS: the presets' wheel is KNOB 1 (the rows); ALGORITHM nothing on the lists (2.1, QA N21-11: the rows
     *    there are the preset heard, PUT IN BANK's place; AMP-01's rule and 2.0.1's ALL SOUNDS. Was: as KNOB 1) */
    FORK(uint32_t r0;
         press(B_SAVE); knob(EN_PRESET, 2);                  /* (2.2: ALL PRESETS 3/4) */
         r0 = lnp_bsel;
         knob(EN_SELECT, 1);
         CHECK(lnp_bsel != r0 && g_now() == GR_BROWSE, "PRESETS, the presets' wheel +1: the next row (%u, was %u)",
               lnp_bsel, r0);
         n = lnp_bsel;
         knob(EN_K1, -1);
         CHECK(lnp_bsel == r0, "KNOB 1 -1: back (%u)", lnp_bsel);
         knob(EN_ALGO, 1);
         CHECK(lnp_bsel == r0 && g_now() == GR_BROWSE, "ALGORITHM +1: nothing, the row kept (%u, N21-11)", lnp_bsel);
         /* SAVE: PUT IN BANK (BROWSE's USE, PUT ON's places) */
         press(B_SAVE);
         CHECK(lnp_pon_on(), "PRESETS > SAVE: PUT IN BANK's places");
         n = lnp_pon_row;
         knob(EN_SELECT, n ? -1 : 1);
         CHECK(lnp_pon_on() && g_now() == GR_BROWSE && lnp_pon_row != n,
               "the presets' wheel there: the places, as KNOB 1 (%u, was %u)", lnp_pon_row, n);
         n = lnp_pon_row;                        /* (2.1, UX: the banks' wheel, the SMK's < >, left for BANKS unsaid) */
         for (i = 0; i < 4u; i++) {
             knob(EN_PRESET, i & 1u ? -1 : 1);
             CHECK(lnp_pon_on() && g_now() == GR_BROWSE && lnp_pon_row == n, "the banks' wheel %+d on PUT IN BANK's "
                   "places: nothing (%x, row %u, was %u)", i & 1u ? -1 : 1, g_now(), lnp_pon_row, n);
         }
#if BOARD_SMK37
         for (i = 0; i < 2u; i++) {
             fm1_in.buttons |= 1u << (SMK_BTN_RIGHT - i); frames(3);
             fm1_in.buttons &= ~(3u << SMK_BTN_LEFT); frames(3);
             CHECK(lnp_pon_on() && g_now() == GR_BROWSE && lnp_pon_row == n, "SMK %s on PUT IN BANK's places: nothing "
                   "(%x, row %u)", i ? "<" : ">", g_now(), lnp_pon_row);
         }
#endif
         knob(EN_SELECT, n ? -1 : 1);
         CHECK(lnp_pon_on() && lnp_pon_row != n, "the presets' wheel after them: the places still (%u)", lnp_pon_row);
         press(B_HOME);
         CHECK(!lnp_pon_on() && g_now() == GR_BROWSE, "HOME: the list again");
         knob(EN_PRESET, -1);
         CHECK(g_now() == GR_LLIB, "the banks' wheel -1 on ALL PRESETS again: BANKS (%x)", g_now()));

    /* 4. BANKS: SAVE loads the bank and opens its pages, BANK first (2.2; PLACES in 2.1); HOME: BANKS */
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
         CHECK(lnp_cur == k && g_now() == GR_LSONG, "BANKS > SAVE: bank %u loaded (%u), BANK (%x)", k, lnp_cur, g_now());
         CHECK(foot_is("BANK", 1u, 5u), "BANK 1/5 (2.2; %s %u/%u)", lnp_view.title, lnp_view.k, lnp_view.n);
         knob(EN_PRESET, 1);
         CHECK(g_now() == GR_LNAME, "BANK > the pages' knob +1: NAME (%x)", g_now());
         knob(EN_PRESET, -1);
         CHECK(g_now() == GR_LSONG, "the pages' knob -1: BANK, no BANK PRESETS before it (%x)", g_now());
         knob(EN_PRESET, -1);
         CHECK(g_now() == GR_LSONG, "no wrap before BANK (%x)", g_now());
         press(B_HOME);
         CHECK(g_now() == GR_LLIB && lnp_slot == k, "BANK > HOME: BANKS, on the bank (%x)", g_now());
         press(B_SAVE); knob(EN_PRESET, 2); press(B_HOME);
         CHECK(g_now() == GR_LLIB, "DRUMS > HOME: BANKS (%x)", g_now());
         press(B_HOME);
         CHECK(lnp_stage, "BANKS > HOME: STAGE"));

    /* 5. BANK ORDER: SAVE loads (the list stays); the ADD row: the picker */
    FORK(press(B_SAVE); knob(EN_PRESET, 3);
         CHECK(g_now() == GR_LSET, "BANK ORDER");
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

    /* 8. the presets' knob elsewhere: nothing (2.5, Jim: SELECT turns the pages there, tests/lnp_select_test.c; 2.1 to 2.4
     * the other way round) */
    FORK(static const uint32_t G[3] = {GR_LNAME, GR_LSONG, GR_LSCNL};   /* (2.2: BANK PRESETS a list; 2.3: GLO's
                                                         * SETUP out, the levels' knob walks GLO's pages there:
                                                         * tests/lnp_glo23_test.c) */
         for (i = 0; i < 3u; i++) {
             uint32_t pg = page_of(G[i]), c = lnp_cur, pl;
             lnp_open_idx(pg); frames(2);
             if (G[i] == GR_LSND)
                 lnp_snd_sel = 0, frames(1);
             pl = lnp_snd_sel;
             {   /* (2.7, Jim 2026-12-25, UX definicion-de-controles 4: the presets' knob turns the pages as SELECT does,
                  * tests/lnp_wheels_test.c; still nothing edited) */
                 uint32_t pa, pb;
                 knob(EN_SELECT, 1); pa = ui.page; knob(EN_SELECT, -2); pb = ui.page;
                 CHECK(!lnp_stage && lnp_cur == c && lnp_snd_sel == pl && !lnp_unsaved(),
                       "%s: the presets' knob edits nothing", PAGES[pg].title);
                 lnp_open_idx(pg); frames(2);
                 knob(EN_PRESET, 1);
                 CHECK(ui.page == pa, "%s: the presets' knob +1 as SELECT's (page %u, SELECT's %u)", PAGES[pg].title, pa, ui.page);
                 knob(EN_PRESET, -2);
                 CHECK(ui.page == pb, "%s: the presets' knob -2 as SELECT's (page %u, SELECT's %u)", PAGES[pg].title, pb, ui.page);
             }
         }
         open_family(FAM_EDIT); frames(2);
         n = ui.page;
         knob(EN_SELECT, 1);
         CHECK(ui.page != n && cur_fam() == FAM_EDIT && !lnp_stage, "EDIT: the presets' knob: the next page (%u, was %u)", ui.page, n));

    /* 9. HOME from a preset's or the drums' pages: back where their button opened them */
    FORK(lnp_open_graph(GR_LSND); frames(2); press(B_EDIT);
         CHECK(cur_page()->fam == FAM_EDIT, "BANK PRESETS > EDIT");
         press(B_ENV);
         press(B_HOME);
         CHECK(g_now() == GR_LSND, "EDIT, ENV, HOME: BANK PRESETS (%x)", g_now()));
    FORK(uint32_t r;                                     /* (2.2, Jim: SAVE on BANK PRESETS edits the preset marked) */
         press(B_SAVE); knob(EN_SELECT, 1); r = lnp_snd_sel;
         press(B_SAVE);
         CHECK(cur_page()->fam == FAM_EDIT && lnp_place == r, "BANK PRESETS > SAVE: the marked preset's EDIT (%u, "
               "marked %u)", lnp_place, r);
         press(B_HOME);
         CHECK(g_now() == GR_LSND && lnp_snd_sel == r, "EDIT > HOME: BANK PRESETS, on it (%x, %u)", g_now(), lnp_snd_sel);
         press(B_HOME);
         CHECK(lnp_stage && lnp_place == r, "BANK PRESETS > HOME: STAGE, that preset chosen (%u)", lnp_place));
    FORK(press(B_SAVE); knob(EN_PRESET, 2); press(B_SAVE);   /* (2.2: PUT IN BANK from ALL PRESETS, where it ends) */
         CHECK(lnp_pon_on(), "ALL PRESETS > SAVE: PUT IN BANK's places");
         knob(EN_SELECT, 3);
         press(B_SAVE);
         CHECK(lnp_pon_on() && g_now() == GR_BROWSE && ui.msg_t && strstr(ui.msg, "REPLACE"), "PUT IN BANK, SAVE on a "
               "place: asked (%s)", ui.msg_t ? ui.msg : "");
         press(B_SAVE);
         CHECK(!lnp_pon_on() && g_now() == GR_BROWSE, "SAVE again: put in, ALL PRESETS again (%x, %s)", g_now(),
               ui.msg_t ? ui.msg : "");
         press(B_HOME);
         CHECK(lnp_stage, "ALL PRESETS > HOME: STAGE"));
    FORK(lnp_open_graph(GR_LSONG); frames(2); go_home(); frames(2); press(B_LFO);
         CHECK(cur_page()->fam == FAM_LFO, "MIX > LFO");
         press(B_HOME);
         CHECK(ui.home || (!lnp_stage && cur_page()->scope == SC_TRK), "LFO, HOME: MIX"));
    FORK(press(B_SAVE); knob(EN_PRESET, 1); press(B_SEQ);
         CHECK(g_now() == GR_LGRV, "BANKS > SEQ: GROOVE (%x)", g_now());
         knob(EN_PRESET, 2);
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
         CHECK(hint_is(BOARD_SMK37 ? "PARA: BANK PRESETS" : "SAVE: BANK PRESETS", 4), "STAGE's help: SAVE: BANK PRESETS"));
    FORK(lnp_show = 1; lnp_show_list = 0; lnp_cue = LNP_NONE; stage(); frames(3);
         CHECK(hint_is(BOARD_SMK37 ? "PATCH: BANK ORDER" : "HOME: BANK ORDER", BOARD_SMK37 ? -4 : 4), "Show's help: HOME: BANK ORDER");
         fm1_ms += 9000; frames(3);   /* (2.2, UX 13: alone on its line, centred, PCH DRP LAT above it) */
         CHECK(hint_is(BOARD_SMK37 ? "PATCH: BANK ORDER" : "HOME: BANK ORDER", BOARD_SMK37 ? -4 : 4), "Show's help: still, 9 s on");
         lnp_show_list = 1; frames(2);
         CHECK(!strcmp(lnp_sv_screen(), "SHOW BANK ORDER"), "Show's list: STATE's SCREEN SHOW BANK ORDER (%s)",
               lnp_sv_screen()));

    /* 12. the texts */
    FORK(press(B_SAVE);
         CHECK(foot_is("BANK PRESETS", 1u, 4u) && lnp_ft_bare, "BANK PRESETS 1/4, whole, no sound's name (2.2; %s %u/%u)",
               lnp_view.title, lnp_view.k, lnp_view.n);
         CHECK(!strcmp(lnp_sv_screen(), "BANK PRESETS"), "STATE's SCREEN BANK PRESETS (2.2; %s)", lnp_sv_screen());
         CHECK(!strcmp(col_val(3, 1), BOARD_SMK37 ? "PARA" : "SAVE"), "BANK PRESETS: KNOB 4's head (%s)", col_val(3, 1));
         knob(EN_PRESET, 2);
         CHECK(foot_is("ALL PRESETS", 3u, 4u) && lnp_ft_bare, "ALL PRESETS 3/4, whole, no sound's name (2.2; %s %u/%u)",
               lnp_view.title, lnp_view.k, lnp_view.n);
         CHECK(!strcmp(lnp_sv_screen(), "ALL PRESETS"), "STATE's SCREEN ALL PRESETS (2.2; %s)", lnp_sv_screen());
         CHECK(!strcmp(col_val(3, 0), "PUT IN"), "PRESETS: KNOB 4 PUT IN (%s)", col_val(3, 0));
         CHECK(!strcmp(col_val(3, 1), BOARD_SMK37 ? "PARA" : "SAVE"), "PRESETS: KNOB 4's head, the button as printed "
               "(%s)", col_val(3, 1));       /* (2.1, UX: the SMK's PARA, never SAVE) */
         knob(EN_PRESET, -1);
         CHECK(g_now() == GR_LLIB && !strcmp(col_val(0, 1), "BANK") && col_val(0, 0)[0] == 'B' &&
               !strcmp(col_val(3, 0), "OPEN"), "BANKS: BANK %s, KNOB 4 OPEN (%s %s)", col_val(0, 0), col_val(0, 1),
               col_val(3, 0));
         CHECK(!strcmp(col_val(3, 1), BOARD_SMK37 ? "PARA" : "SAVE"), "BANKS: KNOB 4's head (%s)", col_val(3, 1));
         knob(EN_PRESET, 2);
         CHECK(g_now() == GR_LSET && !strcmp(col_val(3, 1), BOARD_SMK37 ? "PARA" : "SAVE"),
               "BANK ORDER: KNOB 4's head (%s)", col_val(3, 1));
         CHECK(!strcmp(lnp_sv_screen(), "BANK ORDER"), "STATE's SCREEN BANK ORDER (2.2; %s)", lnp_sv_screen());
         knob(EN_PRESET, -2);
         CHECK(foot_is("BANKS", 2u, 4u) && !lnp_ft_bare, "BANKS 2/4, the sound's name beside it (%s %u/%u)",
               lnp_view.title, lnp_view.k, lnp_view.n);
         CHECK(!strcmp(lnp_sv_screen(), "BANKS"), "STATE's SCREEN BANKS (%s)", lnp_sv_screen());
         press(B_SAVE);
         {   /* (2.2: the bank's pages, five: BANK PRESETS is the lists') */
             static const char *const T[5] = {"BANK", "NAME", "DRUMS", "LAYER", "MIX"};
             for (i = 0; i < 5u; i++) {
                 if (i)
                     knob(EN_PRESET, 1);
                 CHECK(foot_is(T[i], i + 1u, 5u), "the bank's page %u: %s %u/5 (%s %u/%u)", i + 1u, T[i], i + 1u,
                       lnp_view.title, lnp_view.k, lnp_view.n);
                 CHECK(!strcmp(lnp_sv_screen(), T[i]), "the bank's page %u: STATE's SCREEN %s, as its title (%s)",
                       i + 1u, T[i], lnp_sv_screen());   /* (2.1, the coordinator: DRUMS, was PART DRUMS) */
             }
         }
         CHECK(!strcmp(col_val(0, 1), "PRESET") && !strcmp(col_val(0, 0), "1") && col_val(0, 2)[0] == '/',
               "MIX: PRESET 1/n, not a name squeezed (%s %s)", col_val(0, 0), col_val(0, 2)));
    FORK(press(B_SAVE); knob(EN_PRESET, 3); knob(EN_SELECT, 10); press(B_SAVE);
         CHECK(lnp_spk && foot_is("ADD TO LIST", lnp_view.k, lnp_view.n), "ADD: the picker, ADD TO LIST (%s)",
               lnp_view.title);
         knob(EN_PRESET, 1), knob(EN_PRESET, -1), knob(EN_PRESET, -3);
         CHECK(lnp_spk && foot_is("ADD TO LIST", lnp_view.k, lnp_view.n), "2.6: the banks' wheel stays in the picker (%s)",
               lnp_view.title));
    {
        int knobs = 0, algo = 0, seq = 0, song = 0, old = 0;
        for (i = 0; i < LNP_NTIP; i++) {
            knobs += !strcmp(LNP_TIPS[i], BOARD_SMK37 ? "K3: PRESET  K2: BANK" : "PRESETS=PRESET SELECT=BANK");
            algo += !strcmp(LNP_TIPS[i], BOARD_SMK37 ? "K4: BPM" : "ALGO: BPM");
            seq += !strcmp(LNP_TIPS[i], "SEQ: THE DRUMS");
            song += !strcmp(LNP_TIPS[i], "A BANK CAN BE A SONG");
            old += strstr(LNP_TIPS[i], "FOR SOUNDS") || strstr(LNP_TIPS[i], "ALGO: BPM ") ||
                   strstr(LNP_TIPS[i], "PRESET  ALGO") || strstr(LNP_TIPS[i], "PRESET  K4");
        }
        CHECK(knobs == 1 && algo == 1 && seq == 1 && song == 1 && !old && LNP_NTIP == (BOARD_SMK37 ? 26u : 15u),   /* (2.5: THE PAGES; 2.1, UX: the SMK's
              * K5-K8 tip two, K5 FILTER, K6 SPACE / K7 DUST, K8 PUNCH: 24 before) */
              "the tips: the wheels, ALGO: BPM, SEQ: THE DRUMS, A BANK CAN BE A SONG once each, nothing old (%u tips)",
              (unsigned)LNP_NTIP);
        CHECK(!strcmp(LNP_GD_SMALL[0], BOARD_SMK37 ? "PLAY FIRST, LEARN LATER" : "WELCOME TO LIVENPERF\nSAVE AGAIN: EDIT THE PRESET"),
              "the welcome: %s", LNP_GD_SMALL[0]);
    }
    FORK(stage(); lnp_tips = 1; lnp_set.rsv[2] |= LNP_R2_ALLS; frames(3);   /* (2.2, UX 11: one help line, the tip in */
         CHECK(hint_is(BOARD_SMK37 ? "PARA: BANK PRESETS" : "SAVE: BANK PRESETS", 4),   /* it: SAVE: BANK PRESETS, a unit */
               "STAGE: the unit as new, the footer SAVE: BANK PRESETS");   /* as new; the wheels with the list) */
         knob_now(EN_SELECT, 4); frames(2);   /* (2.2, Jim: the list from the fourth detent in a row) */
         CHECK(lnp_snd_listing() && hint_is(BOARD_SMK37 ? "K3: PRESET  K2: BANK" : "PRESETS=PRESET SELECT=BANK", 4),
               "STAGE: the presets' list, the footer names the wheels"));
    /* (2.3) the tip "SAVE: BANK PRESETS" of a unit as new: gone once taken, its own SAVE (it waited for ALL PRESETS, a
     * wheel further, so SAVE kept it), or ALL PRESETS by any way: back from a USER preset's EDIT (lnp_brw_back) too */
    FORK(stage(); lnp_tips = 1; lnp_set.rsv[2] |= LNP_R2_ALLS; frames(3);
         press(B_SAVE);
         CHECK(g_now() == GR_LSND && !(lnp_set.rsv[2] & LNP_R2_ALLS), "tip ALLS: SAVE taken, gone (%x, %02x)", g_now(),
               lnp_set.rsv[2]);
         press(B_HOME); stage();
         CHECK(!hint_is(BOARD_SMK37 ? "PARA: BANK PRESETS" : "SAVE: BANK PRESETS", 4) || !lnp_tip() ||
               strcmp(lnp_tip(), LNP_TIP_ALLS), "tip ALLS: not on STAGE again"));
    FORK(stage(); lnp_tips = 1; lnp_set.rsv[2] |= LNP_R2_ALLS; frames(3);
         lnp_stage = 0; lnp_brw_back(0); frames(3);     /* (ALL PRESETS opened back from EDIT: placed already) */
         CHECK(g_now() == GR_BROWSE && !(lnp_set.rsv[2] & LNP_R2_ALLS), "tip ALLS: ALL PRESETS back from EDIT, gone (%x, "
               "%02x)", g_now(), lnp_set.rsv[2]));

    /* 13b. (2.2, Jim on the Elite) ALL PRESETS: a row of another engine heard, no "ENGINE <name>" notice (the column
     *      names it), arriving or scrolling */
    FORK(uint32_t e0, seen = 0, moved = 0;
         press(B_SAVE); ui.msg_t = 0; knob(EN_PRESET, 2);
         CHECK(g_now() == GR_BROWSE, "13b: ALL PRESETS (%x)", g_now());
         seen |= ui.msg_t && !strncmp(ui.msg, "ENGINE ", 7);
         for (i = 0; i < 40u; i++) {
             e0 = TSEL->eng_req;
             ENC_ADD(EN_SELECT, 1); frames(2);
             moved |= TSEL->eng_req != e0;
             seen |= ui.msg_t && !strncmp(ui.msg, "ENGINE ", 7);
         }
         CHECK(moved && !seen, "13b: rows of other engines heard (%u), no ENGINE notice (%s)", moved,
               ui.msg_t ? ui.msg : ""));
    /* 13. a notice belongs to its page */
    FORK(press(B_SAVE); knob(EN_PRESET, 2); ui.msg_t = 0;
         knob(EN_K3, 1); frames(1);                     /* (2.2, Jim: the engine not said, the column names it; was: */
         CHECK(!(ui.msg_t && !strncmp(ui.msg, "ENGINE ", 7)), "ALL PRESETS, KNOB 3: no ENGINE notice (%s)",   /* said) */
               ui.msg_t ? ui.msg : "");
         ui_message("A NOTICE"); frames(1);             /* (a notice of this page: gone with it) */
         ENC_ADD(EN_PRESET, -1); frames(2);
         CHECK(g_now() == GR_LLIB && !ui.msg_t, "BANKS: ALL PRESETS' notice gone (%s)", ui.msg_t ? ui.msg : ""));
    FORK(press(B_SAVE); knob(EN_PRESET, 2); press(B_HOME);
         CHECK(lnp_stage && !(ui.msg_t && strstr(ui.msg, "PUT IN")), "ALL PRESETS > HOME: nothing said of PUT IN BANK (%s)",
               ui.msg_t ? ui.msg : ""));
    FORK(press(B_SAVE); knob(EN_PRESET, 2); press(B_SAVE);
         CHECK(lnp_pon_on(), "ALL PRESETS > SAVE: PUT IN BANK's places");
         bdown(B_HOME); frames(3); bup(B_HOME); frames(2);
         CHECK(!lnp_pon_on() && ui.msg_t && !strcmp(ui.msg, "NOT PUT IN BANK"), "places > HOME: NOT PUT IN BANK (%s)",
               ui.msg_t ? ui.msg : "");
         bdown(B_HOME); frames(3); bup(B_HOME); frames(2);
         CHECK(lnp_stage && !(ui.msg_t && !strcmp(ui.msg, "NOT PUT IN BANK")), "PRESETS > HOME: STAGE, the notice gone (%s)",
               ui.msg_t ? ui.msg : ""));
    FORK(press(B_SAVE); knob(EN_PRESET, 2); press(B_SAVE);   /* (2.2, UX: the notice goes with the next control:
                                                          * KNOB 2; ALL PRESETS 3/4, Jim) */
         CHECK(lnp_pon_on(), "ALL PRESETS > SAVE: PUT IN BANK's places");
         bdown(B_HOME); frames(3); bup(B_HOME); frames(2);
         CHECK(!lnp_pon_on() && g_now() == GR_BROWSE && ui.msg_t && !strcmp(ui.msg, "NOT PUT IN BANK"),
               "places > HOME: NOT PUT IN BANK on PRESETS (%s)", ui.msg_t ? ui.msg : "");
         fm1_ms += 300; frames(2);
         CHECK(ui.msg_t && !strcmp(ui.msg, "NOT PUT IN BANK"), "no control: still said (%s)", ui.msg_t ? ui.msg : "");
         knob_now(EN_K2, 1); frames(2);
         CHECK(g_now() == GR_BROWSE && !(ui.msg_t && !strcmp(ui.msg, "NOT PUT IN BANK")), "KNOB 2: the notice gone (%s)",
               ui.msg_t ? ui.msg : ""));
    FORK(lnp_open_graph(GR_LSND); frames(2);           /* (said in the pass that changes the page: it stays) */
         ui_message("KEEP ME"); go_home(); frames(2);
         CHECK(ui.msg_t && !strcmp(ui.msg, "KEEP ME"), "a notice said with the page change: kept (%s)", ui.msg);
         lnp_open_graph(GR_LSND); frames(2);
         CHECK(!ui.msg_t, "the next page change: gone"));

    /* 14. a preset edited, not stored: the bank changes ask */
    CHECK(!lnp_any_snd_edited(), "a bank loaded: no preset edited");
    FORK(uint32_t c = lnp_cur;
         edit_preset();
         CHECK(lnp_snd_edited(0) && !lnp_unsaved(), "a preset edited, not stored; the bank as saved");
         fm1_ms += 600; knob_now(EN_PRESET, 1);
         CHECK(lnp_cur == c && ui.msg_t && !strcmp(ui.msg, "NOT SAVED: AGAIN TO GO"), "STAGE, the levels' wheel: NOT SAVED "
               "asked, the bank kept (%u, %s)", lnp_cur, ui.msg);
         fm1_ms += 150; knob_now(EN_PRESET, 1);
         CHECK(lnp_cur == c, "the turn that asked never answers it");
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         CHECK(lnp_cur != c && lnp_stage, "a detent after a rest: the next bank (%u)", lnp_cur));
    FORK(uint32_t c = lnp_cur;                          /* the pedal's BANK+ (a CC learnt) */
         lnp_ped[LNP_PA_SONGU] = 20;
         edit_preset();
         fm1_ms += 1000; pedal(20, 127); pedal(20, 0);
         CHECK(lnp_cur == c && ui.msg_t && strstr(ui.msg, "NOT SAVED"), "pedal BANK+: NOT SAVED asked (%u, %s)", lnp_cur,
               ui.msg);
         fm1_ms += 500; pedal(20, 127); pedal(20, 0); frames(3);
         CHECK(lnp_cur != c, "pedal BANK+ again: the next bank (%u)", lnp_cur));
    FORK(uint32_t c = lnp_cur;                          /* BANKS' SAVE: another bank */
         press(B_SAVE); knob(EN_PRESET, 1);
         for (k = 0; k < LNP_SONGS && (k == lnp_cur || !lnp_used(k)); k++)
             ;
         lnp_slot = (uint8_t)k; frames(2);
         edit_preset();
         press(B_SAVE);
         CHECK(lnp_cur == c && g_now() == GR_LLIB && ui.msg_t && strstr(ui.msg, "NOT SAVED"),
               "BANKS > SAVE: NOT SAVED asked, the bank kept (%u, %s)", lnp_cur, ui.msg);
         press(B_SAVE);
         CHECK(lnp_cur == k, "BANKS > SAVE again: bank %u loaded (%u)", k, lnp_cur));
    FORK(uint32_t c = lnp_cur;                          /* BANK LIST's SAVE: another place */
         press(B_SAVE); knob(EN_PRESET, 3);
         lnp_pos = (uint8_t)(lnp_at(lnp_cur, lnp_spos) == 1 ? 2 : 1); frames(2);
         b1 = lnp_set.slot[lnp_pos];
         edit_preset();
         press(B_SAVE);
         CHECK(lnp_cur == c && g_now() == GR_LSET && ui.msg_t && strstr(ui.msg, "NOT SAVED"),
               "BANK LIST > SAVE: NOT SAVED asked, the bank kept (%u, %s)", lnp_cur, ui.msg);
         press(B_SAVE);
         CHECK(lnp_cur == b1, "BANK LIST > SAVE again: loaded (%u, wanted %u)", lnp_cur, b1));
    FORK(uint32_t c = lnp_cur;                          /* Show: never asks */
         edit_preset();
         lnp_show = 1; frames(2);
         lnp_step(1); frames(3);
         CHECK(lnp_cur != c && !(ui.msg_t && strstr(ui.msg, "NOT SAVED")), "Show: the next bank at once (%u)", lnp_cur));
    /* 15. QA's 2.1 pass */
    {
        static const uint32_t NO[4] = {B_HOME, B_SAVE, B_EDIT, 0xFFu};   /* (0xFF: the presets' wheel) */
        for (i = 0; i < 4u; i++)
            FORK(uint32_t c = lnp_cur;
                 song.g[G_SWING] = (int16_t)(song.g[G_SWING] + 7); lnp_hdr_touch(); frames(2);
                 fm1_ms += 600; knob_now(EN_PRESET, 1);
                 CHECK(lnp_cur == c && ui.msg_t && strstr(ui.msg, "NOT SAVED"), "N21-01: asked (%s)", ui.msg);
                 if (NO[i] == 0xFFu)
                     knob_now(EN_SELECT, 1), frames(2);
                 else if (NO[i] == B_SAVE)
                     press(B_SAVE), press(B_HOME);
                 else if (NO[i] == B_EDIT)
                     press(B_EDIT), press(B_HOME);
                 else
                     press(B_HOME);
                 CHECK(lnp_stage && !(ui.msg_t && strstr(ui.msg, "NOT SAVED")), "N21-01 %u: the question gone (%s)", i,
                       ui.msg_t ? ui.msg : "");
                 fm1_ms += 600; knob_now(EN_PRESET, 1); frames(2);
                 CHECK(lnp_cur == c && ui.msg_t && strstr(ui.msg, "NOT SAVED"),
                       "N21-01 %u: the next detent asks again, the bank kept (%u, %s)", i, lnp_cur, ui.msg);
                 fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
                 CHECK(lnp_cur != c, "N21-01 %u: and a detent after it goes (%u)", i, lnp_cur));
    }
    {
        static const uint32_t OUT[5] = {B_ENV, B_EDIT, B_FX, B_SEQ, B_GLO};
        for (i = 0; i < 5u; i++)
            FORK(uint32_t e = trk[0].eng_req, p = trk[0].preset, pl = lnp_place;
                 int16_t pp[P_NALL];
                 track_select(0); frames(2);
                 memcpy(pp, trk[0].p, sizeof pp);
                 press(B_SAVE); knob(EN_PRESET, 2);
                 CHECK(g_now() == GR_BROWSE, "N21-02: ALL PRESETS");
                 knob(EN_K1, 4);
                 CHECK(trk[0].eng_req != e || trk[0].preset != p, "N21-02: a row tried");
                 press(OUT[i]);
                 CHECK(g_now() != GR_BROWSE && trk[0].eng_req == e && trk[0].preset == p && !memcmp(pp, trk[0].p, sizeof pp),
                       "N21-02 %s: PRESETS left, the preset given back (%u %u, was %u %u)", B_NAME[OUT[i]],
                       trk[0].eng_req, trk[0].preset, e, p);
                 for (k = 0; k < 4u && !lnp_stage; k++)
                     press(B_HOME);
                 CHECK(lnp_stage && trk[0].eng_req == e && trk[0].preset == p && !lnp_unsaved() && lnp_place == pl,
                       "N21-02 %s, HOME..: STAGE, the bank as it was (%u %u, unsaved %d)", B_NAME[OUT[i]],
                       trk[0].eng_req, trk[0].preset, lnp_unsaved()));
    }
    FORK(press(B_SAVE); knob(EN_PRESET, -2); knob(EN_PRESET, 1);
         CHECK(g_now() == GR_LLIB, "N21-03: BANKS");
         k = (lnp_slot + 2u) % LNP_SONGS;
         lnp_slot = (uint8_t)k; frames(2);
         press(B_ENV); press(B_HOME);
         CHECK(g_now() == GR_LLIB && lnp_slot == k, "N21-03: ENV, HOME: BANKS on its row (%u, was %u)", lnp_slot, k);
         press(B_HOME); press(B_SAVE); knob(EN_PRESET, 1);   /* (2.2: BANK PRESETS first) */
         CHECK(g_now() == GR_LLIB && lnp_slot == lnp_cur, "N21-03: BANKS from STAGE: on the bank loaded (%u)", lnp_slot));

    /* 16. QA SMK on a6de79f */
    for (i = 0; i < 2u; i++)
        FORK(uint32_t p5 = lnp_place_of(4), t;
             lnp_play_place(lnp_place_of(0)); frames(2);
             CHECK(!lnp_unsaved(), "S21-01: the bank clean");
             press(B_SAVE); knob(EN_PRESET, 2);
             CHECK(g_now() == GR_BROWSE, "S21-01: ALL PRESETS");
             knob(EN_K1, 2);
#if BOARD_SMK37 && LNP_PADS
             lnp_smk_sound(p5);                         /* (the pad, PRESETS mode) */
#else
             lnp_play_place(p5);                        /* (as a pad picks it) */
#endif
             frames(2);
             if (i)
                 knob(EN_K1, 3);                        /* (tried again, on the new place's player) */
             press(B_HOME);
             t = song.sel;
             CHECK(lnp_stage && lnp_place == p5 && lnp_tsnd[t] == p5 && !lnp_snd_edited(t) && !lnp_unsaved(),
                   "S21-01 %u: STAGE on place 5, its own preset heard, the bank clean (place %u, player %u holds %u, "
                   "edited %d, unsaved %d)", i, lnp_place, t, lnp_tsnd[t], lnp_snd_edited(t), lnp_unsaved()));
    FORK(press(B_GLO); knob(EN_SELECT, 1);
         n = ui.page;
         CHECK(!lnp_stage && cur_page()->fam == FAM_GLO, "S21-05: STAGE > GLO, page 2");
         press(B_EDIT);
         CHECK(cur_page()->fam == FAM_EDIT, "S21-05: GLO > EDIT");
         press(B_HOME);
         CHECK(!lnp_stage && ui.page == n, "S21-05: EDIT > HOME: GLO's page again (%s)", lnp_stage ? "STAGE" : cur_page()->title);
         press(B_HOME);
         CHECK(lnp_stage, "S21-05: GLO > HOME: STAGE"));

    /* 17. N21-05: PRESETS left, nothing moved: nothing written */
    {
        static const uint32_t OUT[6] = {B_HOME, B_FX, B_SCL, B_ENV, B_LFO, B_EDIT};
        for (i = 0; i < 6u; i++)
            FORK(uint32_t w;
                 for (k = 0; k < 4u; k++)                /* (whatever waited written: the autosave's 20 s between two; */
                     fm1_ms += 30000, frames(20);        /* a unit as new: PRESETS' first opening measured too) */
                 w = fl_erases + fl_progs;
                 press(B_SAVE); knob(EN_PRESET, 2);
                 CHECK(g_now() == GR_BROWSE, "N21-05: ALL PRESETS");
                 fm1_ms += 1000; frames(5);
                 press(OUT[i]);
                 for (k = 0; k < 4u && !lnp_stage; k++)
                     press(B_HOME);
                 fm1_ms += 5000; frames(20);
                 fm1_ms += 60000; frames(20);
                 CHECK(lnp_stage && fl_erases + fl_progs == w && !lnp_unsaved(),
                       "N21-05 %s: PRESETS left with nothing moved, then STAGE: nothing written (%u writes)",
                       B_NAME[OUT[i]], fl_erases + fl_progs - w));
    }

    /* 18. N21-06, V21-05 */
    FORK(uint32_t e = trk[song.sel].eng_req, p = trk[song.sel].preset, t0;
         press(B_SAVE); knob(EN_PRESET, 2);
         CHECK(g_now() == GR_BROWSE, "N21-06: ALL PRESETS");
         knob(EN_K1, 4);
         CHECK(trk[song.sel].eng_req != e || trk[song.sel].preset != p, "N21-06: a row tried");
         bdown(B_HOME);
         for (t0 = fm1_ms; fm1_ms - t0 < 3300u && !lnp_show && !lnp_ask; fm1_ms += 20)
             frames(1);
         bup(B_HOME); frames(3);
         CHECK(lnp_show && !lnp_ask && trk[song.sel].eng_req == e && trk[song.sel].preset == p,
               "N21-06: HOME 3 s: Show at once, the preset given back (show %d, ask %d, %u %u, was %u %u)", lnp_show,
               lnp_ask, trk[song.sel].eng_req, trk[song.sel].preset, e, p));
    FORK(uint32_t c = lnp_cur, t;
         int16_t a = trk[0].p[P_ATK];
         edit_preset();
         fm1_ms += 600; knob_now(EN_PRESET, 1);
         CHECK(lnp_cur == c && ui.msg_t && strstr(ui.msg, "NOT SAVED"), "V21-05: asked (%s)", ui.msg);
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         CHECK(lnp_cur != c, "V21-05: again: the next bank (%u)", lnp_cur);
         for (t = 0; t < NPART; t++)
             CHECK(!lnp_snd_edited(t), "V21-05: the edit gone with the bank (player %u)", t);
         CHECK(trk[0].p[P_ATK] == a && !lnp_unsaved(), "V21-05: player 1's preset as stored (ATK %d, was %d)",
               trk[0].p[P_ATK], a);
         c = lnp_cur; fm1_ms += 3000; frames(3); ui.msg_t = 0;
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         CHECK(lnp_cur != c && !(ui.msg_t && strstr(ui.msg, "NOT SAVED")), "V21-05: the bank after it at once (%u, %s)",
               lnp_cur, ui.msg_t ? ui.msg : "");
         CHECK(!strcmp(lnp_saved_msg(), "BANK SAVED"), "S21-08: SAVE says BANK SAVED (%s)", lnp_saved_msg());
         lnp_home_mode(); frames(2);
         CHECK(lnp_show && !lnp_ask && !strstr(ui.msg, "NOT STORED"), "S21-08: HOME 3 s: Show, no PRESET NOT STORED (%s)",
               ui.msg));
    for (i = 0; i < 2u; i++)                            /* (S21-08: the bank loaded by itself, or changed in Show) */
        FORK(uint32_t c = lnp_cur, t;
             edit_preset();
             if (i)
                 lnp_show = 1, frames(2), lnp_step(1), frames(3), lnp_show_exit(), frames(2);
             else
                 lnp_load_now(lnp_set.slot[lnp_at(c, lnp_spos) == 1 ? 2 : 1]), frames(3);
             CHECK(lnp_cur != c, "S21-08 %u: another bank (%u)", i, lnp_cur);
             for (t = 0; t < NPART; t++)
                 CHECK(!lnp_snd_edited(t), "S21-08 %u: no edit left (player %u, place %u)", i, t, lnp_tsnd[t]);
             c = lnp_cur; fm1_ms += 3000; frames(3); ui.msg_t = 0;
             fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
             CHECK(lnp_cur != c && !(ui.msg_t && strstr(ui.msg, "NOT SAVED")), "S21-08 %u: the next bank at once (%u, %s)",
                   i, lnp_cur, ui.msg_t ? ui.msg : ""));

    /* 19. PLACES > STORE onto the preset's own place: the edit kept (a USER sound, the place plays it), nothing left to
     *     ask; the bank loaded again has it. Again: the same USER sound */
    FORK(uint32_t c = lnp_cur, t = song.sel, pl = lnp_tsnd[song.sel], n0 = up_count(), u;
         int16_t a;
         CHECK(t < NPART && pl < LNP_SNDS && user_of(&trk[t]) >= UP_SLOTS, "STORE: a factory preset on place %u", pl);
         trk[t].p[P_ATK] = (int16_t)(trk[t].p[P_ATK] < 60 ? trk[t].p[P_ATK] + 20 : trk[t].p[P_ATK] - 20);
         a = trk[t].p[P_ATK];
         frames(2);
         CHECK(lnp_snd_edited(t), "STORE: edited");
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)pl; frames(2);
         lnp_knob_snd(5, 1); frames(2);
         CHECK(ui.msg_t && strstr(ui.msg, "STORE"), "STORE: asked (%s)", ui.msg);
         lnp_knob_snd(5, 1); frames(2);
         u = user_of(&trk[t]);
         CHECK(ui.msg_t && strstr(ui.msg, "PRESET STORED IN U") && u < UP_SLOTS && up_count() == n0 + 1u,
               "STORE: a new USER sound (%s, user %u, %u used)", ui.msg, u, up_count());
         CHECK(!lnp_snd_edited(t) && !lnp_unsaved() && lnp_tsnd[t] == pl && trk[t].p[P_ATK] == a,
               "STORE: nothing unsaved, the edit heard (edited %d, unsaved %d, ATK %d)", lnp_snd_edited(t), lnp_unsaved(),
               trk[t].p[P_ATK]);
         CHECK(lnp_su(&lnp_song(c)->snd[pl]) == u + 1u, "STORE: place %u plays it (%u)", pl, lnp_su(&lnp_song(c)->snd[pl]));
         stage(); fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         CHECK(lnp_cur != c && !(ui.msg_t && strstr(ui.msg, "NOT SAVED")), "STORE: the next bank at once (%u, %s)", lnp_cur,
               ui.msg_t ? ui.msg : "");
         lnp_load_now(c); frames(3);
         t = lnp_place_trk(pl);
         CHECK(t < NPART && trk[t].p[P_ATK] == a && user_of(&trk[t]) == u && !lnp_snd_edited(t),
               "STORE: loaded again, the edit there (ATK %d, was %d)", t < NPART ? trk[t].p[P_ATK] : -1, a);
         track_select(t); frames(2);
         trk[t].p[P_ATK] = (int16_t)(a + 3); frames(2);
         CHECK(lnp_snd_edited(t), "STORE: a USER sound edited");
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)pl; frames(2);
         lnp_knob_snd(5, 1); frames(2); lnp_knob_snd(5, 1); frames(2);
         CHECK(user_of(&trk[t]) == u && up_count() == n0 + 1u && !lnp_snd_edited(t) && !lnp_unsaved(),
               "STORE again: into its own USER sound (user %u, %u used, %s)", user_of(&trk[t]), up_count(), ui.msg));
    FORK(uint32_t t = song.sel, pl = lnp_tsnd[song.sel];   /* (not edited: the place as before, no USER sound) */
         uint32_t n0 = up_count();
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)pl; frames(2);
         lnp_knob_snd(5, 1); frames(2); lnp_knob_snd(5, 1); frames(2);
         CHECK(ui.msg_t && !strcmp(ui.msg, "PRESET STORED") && up_count() == n0 && user_of(&trk[t]) >= UP_SLOTS,
               "STORE, nothing edited: PRESET STORED, no USER sound (%s, %u used)", ui.msg, up_count()));

#if BOARD_SMK37
    FORK(uint32_t c = lnp_cur;                          /* the SMK's >: as the wheel */
         edit_preset();
         fm1_in.buttons |= 1u << SMK_BTN_RIGHT; frames(3); fm1_in.buttons &= ~(3u << SMK_BTN_LEFT); frames(3);
         CHECK(lnp_cur == c && ui.msg_t && strstr(ui.msg, "NOT SAVED"), "SMK >: NOT SAVED asked (%u, %s)", lnp_cur, ui.msg);
         fm1_ms += 500;
         fm1_in.buttons |= 1u << SMK_BTN_RIGHT; frames(3); fm1_in.buttons &= ~(3u << SMK_BTN_LEFT); frames(3);
         CHECK(lnp_cur != c, "SMK > again: the next bank (%u)", lnp_cur));
#endif

#if BOARD_SMK37
    /* 11. the SMK-37: < and > on the lists walk them (a pages' step, lnp_smk.c), as K3 */
    FORK(press(B_SAVE);
         CHECK(g_now() == GR_LSND, "SMK: STAGE > PARA: BANK PRESETS (%x)", g_now());
         for (i = 0; i < 3u; i++) {
             fm1_in.buttons |= 1u << (SMK_BTN_RIGHT - (i == 2u)); frames(3);
             fm1_in.buttons &= ~(3u << SMK_BTN_LEFT); frames(3);
             CHECK(g_now() == (i == 0u ? GR_LLIB : i == 1u ? GR_BROWSE : GR_LLIB), "SMK: %s: %x", i == 2u ? "<" : ">", g_now());
         }
         press(B_HOME);
         CHECK(lnp_stage, "SMK: PATCH on BANKS: STAGE"));
#endif

    /* 20. (2.1, risks R1) PLACES > STORE over the player's own USER sound: other banks play it too, the question names it
     *     and the banks ("STORE U12: IN 2 BANKS", this one counted); only here, the question as before. A write that
     *     fails leaves the place, the USER sounds and the player as one: a new USER sound whose place was not written
     *     is gone again, the player on its preset, the edit still there (2.2, L1: an erase that fails too: said, "STORE
     *     FAILED: Uk LEFT"); its own USER sound: on place n already, the place first (it plays it already), a USER write
     *     that fails says so, the place still on it; onto another place (2.2, L1), the USER sound first: a USER write
     *     that fails writes nothing, a place's write that fails leaves the USER sound stored and the place as it was,
     *     "Uk STORED, NOT PLACED" */
    FORK(uint32_t c = lnp_cur, t = song.sel, pl = lnp_tsnd[song.sel], o = LNP_NONE, u, j;
         char q[24];
         edit_preset();
         t = song.sel, pl = lnp_tsnd[t];
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)pl; frames(2);
         lnp_knob_snd(5, 1); frames(2); lnp_knob_snd(5, 1); frames(2);
         u = user_of(&trk[t]);
         CHECK(u < UP_SLOTS && lnp_su(&lnp_song(c)->snd[pl]) == u + 1u, "R1: a USER sound for the edit (%u, %s)", u, ui.msg);
         trk[t].p[P_ATK] = (int16_t)(trk[t].p[P_ATK] < 60 ? trk[t].p[P_ATK] + 5 : trk[t].p[P_ATK] - 5); frames(2);
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)pl; frames(2);
         lnp_knob_snd(5, 1); frames(2);
         CHECK(lnp_snd_edited(t) && ui.arm == 0xD6u && strstr(ui.msg, "STORE PLACE") && !strstr(ui.msg, "BANKS"),
               "R1: its USER sound in this bank only: the question as before (%s)", ui.msg);
         lnp_disarm();
         for (j = 0; j < lnp_set.n && o == LNP_NONE; j++)
             if (lnp_set.slot[j] != c)
                 o = lnp_set.slot[j];
         CHECK(o != LNP_NONE && lnp_put_snd_to(o, 5, t, u) == 0 && lnp_user_songs(u) == 2u,
               "R1: another bank plays it too (bank %u, %u banks)", o, lnp_user_songs(u));
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)pl; frames(2);
         lnp_knob_snd(5, 1); frames(2);
         str_cpy(q, "STORE ", sizeof q), up_slot_label(q + 6, u), str_cpy(q + str_len(q), ": IN 2 BANKS", sizeof q - str_len(q));
         CHECK(ui.arm == 0xD6u && ui.msg_t && !strcmp(ui.msg, q), "R1: the question names it (%s, not %s)", ui.msg, q);
         CHECK(lnp_snd_edited(t) && lnp_su(&lnp_song(o)->snd[5]) == u + 1u, "R1: nothing stored yet");
         lnp_knob_snd(5, 1); frames(2);
         CHECK(user_of(&trk[t]) == u && !lnp_snd_edited(t) && strstr(ui.msg, "PRESET STORED IN U"),
               "R1: SAVE again: into it (user %u, %s)", user_of(&trk[t]), ui.msg));
    FORK(uint32_t c = lnp_cur, t, pl, n0, k, d;          /* (a new USER sound, the place's write fails) */
         int16_t a;
         edit_preset();
         t = song.sel, pl = lnp_tsnd[t], a = trk[t].p[P_ATK], n0 = up_count(), k = lnp_ufree();
         d = fl_progs; up_store(k, "R1"); d = fl_progs - d; up_put(k, 0, 0);   /* (the programs a USER write takes) */
         CHECK(t < NPART && pl < LNP_SNDS && user_of(&trk[t]) >= UP_SLOTS && up_count() == n0 && d > 0u,
               "R1 fail: a factory preset edited (%u programs)", d);
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)pl; frames(2);
         lnp_knob_snd(5, 1); frames(2);
         fl_fail_at = (int)d + 1;                        /* (the USER sound written, the bank's first program fails) */
         lnp_knob_snd(5, 1); frames(2); fl_fail_at = -1;
         CHECK(!strcmp(ui.msg, "STORE FAILED") && user_of(&trk[t]) >= UP_SLOTS && !up_used(k) && up_count() == n0,
               "R1 fail: no USER sound left, the player on its preset (%s, user %u, %u used)", ui.msg, user_of(&trk[t]),
               up_count());
         CHECK(lnp_snd_edited(t) && trk[t].p[P_ATK] == a && !lnp_su(&lnp_song(c)->snd[pl]) && lnp_tsnd[t] == pl,
               "R1 fail: the edit still there, the place as it was (place's user %u)", lnp_su(&lnp_song(c)->snd[pl])));
    FORK(uint32_t c = lnp_cur, t, pl, p2, u, d;          /* (its own USER sound: the place's write fails, then the USER's) */
         int16_t a, v[P_NALL];
         edit_preset();
         t = song.sel, pl = lnp_tsnd[t], p2 = (pl + 7u) % LNP_SNDS;
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)pl; frames(2);
         lnp_knob_snd(5, 1); frames(2); lnp_knob_snd(5, 1); frames(2);
         u = user_of(&trk[t]);
         trk[t].p[P_ATK] = (int16_t)(trk[t].p[P_ATK] < 60 ? trk[t].p[P_ATK] + 5 : trk[t].p[P_ATK] - 5); frames(2);
         a = trk[t].p[P_ATK];
         CHECK(u < UP_SLOTS && lnp_snd_edited(t), "R1 own: a USER sound edited (%u)", u);
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)p2; frames(2);   /* (another place: its write a real one) */
         lnp_knob_snd(5, 1); frames(2);
         fl_fail_at = 1;
         lnp_knob_snd(5, 1); frames(2); fl_fail_at = -1;
         up_cvalues(up_crec(u), v);
         CHECK(!strcmp(ui.msg, "STORE FAILED") && v[P_ATK] != a && user_of(&trk[t]) == u && lnp_snd_edited(t) &&
               lnp_su(&lnp_song(c)->snd[p2]) != u + 1u && lnp_tsnd[t] == pl,
               "R1 own, the place fails: nothing written (%s, stored ATK %d, edit %d)", ui.msg, v[P_ATK], a);
         d = fl_progs; lnp_put_snd(pl, t); d = fl_progs - d;   /* (its own place: on it already, nothing to write) */
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)pl; frames(2);
         lnp_knob_snd(5, 1); frames(2);
         fl_fail_at = (int)d + 1;                        /* (the place written, the USER sound's first program fails) */
         lnp_knob_snd(5, 1); frames(2); fl_fail_at = -1;
         up_cvalues(up_crec(u), v);
         CHECK(!strncmp(ui.msg, "STORE FAILED: U", 15) && v[P_ATK] != a && user_of(&trk[t]) == u && lnp_snd_edited(t) &&
               lnp_su(&lnp_song(c)->snd[pl]) == u + 1u && lnp_tsnd[t] == pl,
               "R1 own, the USER write fails: said, the place on it, the edit still there (%s, stored ATK %d)", ui.msg,
               v[P_ATK]));
    FORK(uint32_t c = lnp_cur, t, pl, p2, u, d;          /* (2.2, Auditor L1 of 2.1: its own USER sound onto another
                                                          * place: the USER sound first; the place's write fails: the
                                                          * USER sound stored, the player on it, that place as it was) */
         int16_t a, v[P_NALL];
         char nm[16], q[24];
         lnp_snd_t o;
         edit_preset();
         t = song.sel, pl = lnp_tsnd[t], p2 = (pl + 7u) % LNP_SNDS;
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)pl; frames(2);
         lnp_knob_snd(5, 1); frames(2); lnp_knob_snd(5, 1); frames(2);
         u = user_of(&trk[t]);
         CHECK(u < UP_SLOTS && !lnp_snd_edited(t), "L1 own: a USER sound (%u)", u);
         up_name(u, nm);
         d = fl_progs; up_store(u, nm); d = fl_progs - d;   /* (the programs a USER write takes; the same values) */
         trk[t].p[P_ATK] = (int16_t)(trk[t].p[P_ATK] < 60 ? trk[t].p[P_ATK] + 5 : trk[t].p[P_ATK] - 5); frames(2);
         a = trk[t].p[P_ATK];
         o = lnp_song(c)->snd[p2];
         CHECK(d > 0u && lnp_snd_edited(t) && lnp_su(&o) != u + 1u, "L1 own: edited, place %u another sound (%u programs)",
               p2, d);
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)p2; frames(2);
         lnp_knob_snd(5, 1); frames(2);
         fl_fail_at = (int)d + 1;                        /* (the USER sound written, the bank's first program fails) */
         lnp_knob_snd(5, 1); frames(2); fl_fail_at = -1;
         up_cvalues(up_crec(u), v);
         up_slot_label(q, u), str_cpy(q + str_len(q), " STORED, NOT PLACED", sizeof q - str_len(q));
         CHECK(!strcmp(ui.msg, q) && v[P_ATK] == a && user_of(&trk[t]) == u && !lnp_snd_edited(t) && lnp_tsnd[t] == pl &&
               !memcmp(&lnp_song(c)->snd[p2], &o, sizeof o) && lnp_su(&lnp_song(c)->snd[pl]) == u + 1u,
               "L1 own, the place fails: the USER sound stored, said, place %u as it was (%s, stored ATK %d, edit %d, "
               "edited %d)", p2, ui.msg, v[P_ATK], a, lnp_snd_edited(t)));
    FORK(uint32_t c = lnp_cur, t, pl, n0, k, d;          /* (2.2, Auditor L1 of 2.1: a new USER sound, the place's write
                                                          * fails, the rollback's too: said, the USER sound left) */
         int16_t a;
         char q[24];
         edit_preset();
         t = song.sel, pl = lnp_tsnd[t], a = trk[t].p[P_ATK], n0 = up_count(), k = lnp_ufree();
         d = fl_progs; up_store(k, "R1"); d = fl_progs - d; up_put(k, 0, 0);
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)pl; frames(2);
         lnp_knob_snd(5, 1); frames(2);
         fl_fail_from = (int)d + 1;                      /* (the USER sound written, then every program fails) */
         lnp_knob_snd(5, 1); frames(2); fl_fail_from = -1;
         str_cpy(q, "STORE FAILED: ", sizeof q), up_slot_label(q + 14, k), str_cpy(q + str_len(q), " LEFT", sizeof q - str_len(q));
         CHECK(!strcmp(ui.msg, q) && user_of(&trk[t]) >= UP_SLOTS && up_used(k) && up_count() == n0 + 1u,
               "L1 fail, the rollback fails: said, the USER sound left (%s, want %s, user %u, %u used)", ui.msg, q,
               user_of(&trk[t]), up_count());
         CHECK(lnp_snd_edited(t) && trk[t].p[P_ATK] == a && !lnp_su(&lnp_song(c)->snd[pl]) && lnp_tsnd[t] == pl,
               "L1 fail, the rollback fails: the edit still there, the place as it was"));

    /* 21. (2.1, QA fuzz B) PLACES > STORE onto another, empty place (an edited factory preset): that place is the bank's
     *     chosen one now, as PUT IN BANK records it: the bank loaded again plays it, the edit there; onto its own place
     *     nothing more to write */
    FORK(uint32_t c = lnp_cur, t = song.sel, m, u, h, sd;
         int16_t a;
         const lnp_song_t *s = lnp_song(c);
         for (m = 0; m < LNP_SNDS && lnp_snd_kind(s, m) != LNP_SND_EMPTY; m++)
             ;
         edit_preset();
         t = song.sel, a = trk[t].p[P_ATK];
         CHECK(m < LNP_SNDS && m != lnp_tsnd[t] && user_of(&trk[t]) >= UP_SLOTS, "B: an empty place %u", m);
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)m; frames(2);
         lnp_knob_snd(5, 1); frames(2); lnp_knob_snd(5, 1); frames(2);
         u = user_of(&trk[t]);
         CHECK(u < UP_SLOTS && lnp_tsnd[t] == m && lnp_place == m && !lnp_snd_edited(t) && !lnp_unsaved(),
               "B: stored in a USER sound, the player on place %u (%u, %s)", m, lnp_tsnd[t], ui.msg);
         CHECK(lnp_scn[0].snd[0] == m || lnp_parts_on, "B: the bank's chosen place %u (%u)", m, lnp_scn[0].snd[0]);
         stage(); fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         CHECK(lnp_cur != c && !(ui.msg_t && strstr(ui.msg, "NOT SAVED")), "B: the next bank at once (%u)", lnp_cur);
         lnp_load_now(c); frames(3);
         h = lnp_place_trk(m);
         CHECK(lnp_place == m && h < NPART && trk[h].p[P_ATK] == a && user_of(&trk[h]) == u,
               "B: loaded again, place %u chosen and playing the edit (place %u, player %u, ATK %d, want %d)", m, lnp_place,
               h, h < NPART ? trk[h].p[P_ATK] : -1, a);
         trk[h].p[P_ATK] = (int16_t)(a + 2); frames(2);
         lnp_set_save(); sd = lnp_set_dirty;
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)m; frames(2);
         lnp_knob_snd(5, 1); frames(2); lnp_knob_snd(5, 1); frames(2);
         CHECK(!sd && !lnp_set_dirty && user_of(&trk[h]) == u && !lnp_snd_edited(h),
               "B: STORE onto its own place: the list not written again (dirty %u)", lnp_set_dirty));
    /* 22. QA b12071a (QX): N21-10 the lists' NOT SAVED is its row's (another row, a knob, a button but SAVE, a key: a
     *     no, SAVE asks again); N21-11 ALGORITHM nothing on the three lists; L21-01 NOT INSTALLED gone with its row;
     *     F21-02 / M21-12 / M21-13 / M21-14 Show's BANK LIST empty said, its header's one form, STAGE's band said, a
     *     notice above the footer; F21-03 PLACES' INIT the row's; F21-04 TYPE's ---- only with a USER preset untyped;
     *     M21-15..M21-19 the texts whole, with room */
    {
        uint32_t k1 = LNP_SONGS, k2 = LNP_SONGS;           /* (BANKS: two banks side by side, not the one loaded) */
        for (k = 0; k + 1u < LNP_SONGS && k2 == LNP_SONGS; k++)
            if (k != lnp_cur && k + 1u != lnp_cur && lnp_used(k) && lnp_used(k + 1u))
                k1 = k, k2 = k + 1u;
        if (k2 == LNP_SONGS) {                            /* (none: made) */
            for (k = 0; k + 1u < LNP_SONGS && (k == lnp_cur || k + 1u == lnp_cur || lnp_used(k) || lnp_used(k + 1u)); k++)
                ;
            lnp_put(k, 1), lnp_put(k + 1u, 1), k1 = k, k2 = k + 1u;
            lnp_load_now(b0), frames(3), stage();
        }
        CHECK(k2 < LNP_SONGS, "N21-10: two banks side by side (%u %u)", k1, k2);
        for (i = 0; i < 4u + !BOARD_SMK37; i++)          /* 0 the row moved, 1 KNOB 2, 2 OCT+, 3 BANK LIST's row, 4 a key */
            FORK(uint32_t c = lnp_cur, want;
                 press(B_SAVE); knob(EN_PRESET, i == 3u ? 3 : 1);
                 CHECK(g_now() == (i == 3u ? GR_LSET : GR_LLIB), "N21-10 %u: the list (%x)", i, g_now());
                 if (i == 3u)
                     lnp_pos = (uint8_t)(lnp_at(lnp_cur, lnp_spos) == 1 ? 2 : 1);
                 else
                     lnp_slot = (uint8_t)k1;
                 frames(2);
                 edit_preset();
                 press(B_SAVE);
                 CHECK(lnp_cur == c && ui.msg_t && !strcmp(ui.msg, "NOT SAVED: AGAIN TO GO"), "N21-10 %u: asked (%s)", i,
                       ui.msg_t ? ui.msg : "");
                 if (i == 0u)
                     knob_now(EN_SELECT, 1), frames(2);  /* (the presets' wheel: the next row) */
                 else if (i == 1u)
                     knob_now(EN_K2, 1), frames(2);
                 else if (i == 2u)
                     press(B_OCTUP);
                 else if (i == 3u)
                     knob_now(EN_SELECT, lnp_pos == 1u ? 1 : -1), frames(2);
#if !BOARD_SMK37
                 else
                     fm1_in.notes |= 1u, frames(3), fm1_in.notes &= ~1u, frames(3);
#endif
                 want = i == 3u ? lnp_set.slot[lnp_pos % LNP_SETMAX] : lnp_slot;
                 CHECK(i == 3u || i == 0u ? (i == 3u ? lnp_pos != (lnp_at(c, lnp_spos) == 1 ? 2u : 1u) : lnp_slot == k2)
                                         : lnp_slot == k1, "N21-10 %u: the row (%u %u)", i, lnp_slot, lnp_pos);
                 CHECK(!(ui.msg_t && !strcmp(ui.msg, "NOT SAVED: AGAIN TO GO")), "N21-10 %u: the question gone (%s)", i,
                       ui.msg_t ? ui.msg : "");
                 press(B_SAVE);                           /* (within the 2 s: a question again, nothing loaded) */
                 CHECK(lnp_cur == c && ui.msg_t && !strcmp(ui.msg, "NOT SAVED: AGAIN TO GO"),
                       "N21-10 %u: SAVE asks again, the bank kept (%u, %s)", i, lnp_cur, ui.msg_t ? ui.msg : "");
                 press(B_SAVE);
                 CHECK(lnp_cur == want, "N21-10 %u: SAVE again on the same row: that bank (%u, want %u)", i, lnp_cur,
                       want));
        FORK(uint32_t c = lnp_cur;                      /* (a NOT SAVED asked elsewhere is no answer on the list) */
             lnp_ped[LNP_PA_SONGU] = 20;
             press(B_SAVE); knob(EN_PRESET, 1); lnp_slot = (uint8_t)k1; frames(2);
             edit_preset();
             pedal(20, 127); pedal(20, 0);
             CHECK(lnp_cur == c && ui.msg_t && strstr(ui.msg, "NOT SAVED"), "N21-10: the pedal asked (%s)", ui.msg);
             press(B_SAVE);
             CHECK(lnp_cur == c && ui.msg_t && strstr(ui.msg, "NOT SAVED"), "N21-10: BANKS' SAVE asks its own (%u)", lnp_cur));
    }
    FORK(uint32_t r, b = (uint32_t)song.g[G_BPM];       /* N21-11 */
         press(B_SAVE); knob(EN_PRESET, 1);
         r = lnp_slot; knob(EN_ALGO, 3);
         CHECK(g_now() == GR_LLIB && lnp_slot == r, "N21-11: BANKS, ALGORITHM: the row kept (%u, was %u)", lnp_slot, r);
         knob(EN_PRESET, 2); r = lnp_pos; knob(EN_ALGO, -2);
         CHECK(g_now() == GR_LSET && lnp_pos == r, "N21-11: BANK ORDER, ALGORITHM: the row kept (%u, was %u)", lnp_pos, r);
         knob(EN_PRESET, -1); press(B_SAVE);
         CHECK(lnp_pon_on(), "N21-11: PUT IN BANK's places");
         r = lnp_pon_row; knob(EN_ALGO, 1);
         CHECK(lnp_pon_on() && lnp_pon_row == r, "N21-11: PUT IN BANK, ALGORITHM: the place kept (%u, was %u)", lnp_pon_row,
               r);
         CHECK((uint32_t)song.g[G_BPM] == b, "N21-11: the tempo kept (%d)", song.g[G_BPM]));
    FORK(uint32_t r;                                     /* (2.2) N21-13: GLO's PEDAL MAP, REMOTE MAP (2.3: ALGORITHM
                                                          * walks GLO's pages, tests/lnp_glo23_test.c; the row kept) */
         lnp_open_graph(GR_LPED); frames(2);
         r = lnp_pact; knob(EN_ALGO, 3);
         CHECK(g_now() == GR_LPED && cur_fam() == FAM_GLO && lnp_pact == r,   /* (2.7: ALGORITHM nothing in GLO) */
               "N21-13: PEDAL MAP, ALGORITHM: the same page, the row kept (%u, was %u)", lnp_pact, r);
         lnp_open_graph(GR_LPED); frames(2);
         knob(EN_K1, 1);
         CHECK(lnp_pact == r + 1u, "N21-13: PEDAL MAP, KNOB 1: the next row (%u)", lnp_pact);
         lnp_open_graph(GR_LRMT); frames(2);
         r = lnp_rsel; knob(EN_ALGO, 3);
         CHECK(g_now() == GR_LRMT && cur_fam() == FAM_GLO && lnp_rsel == r,
               "N21-13: REMOTE MAP, ALGORITHM: the same page, the row kept (%u, was %u)", lnp_rsel, r);
         lnp_open_graph(GR_LRMT); frames(2);
         knob(EN_K1, 1);
         CHECK(lnp_rsel == r + 1u, "N21-13: REMOTE MAP, KNOB 1: the next row (%u)", lnp_rsel));
    FORK(uint32_t v, v2;                                 /* L21-01 */
         press(B_SAVE); knob(EN_PRESET, 2);
         CHECK(g_now() == GR_BROWSE, "L21-01: ALL PRESETS");
         lnp_smp_fb_on = 1;
         for (v = lnp_bnext(-1, 1); v < LNP_BN && lnp_beng(lnp_bsid(v)) != ENGI_SAMPLE; v = lnp_bnext((int32_t)v, 1))
             ;
         for (v2 = lnp_bnext(-1, 1); v2 < LNP_BN && lnp_beng(lnp_bsid(v2)) != ENGI_FM6; v2 = lnp_bnext((int32_t)v2, 1))
             ;                                           /* (an FM6 row: its TINE EP in the SAMPLE's place said no ENGINE) */
         CHECK(v < LNP_BN && v2 < LNP_BN, "L21-01: a SAMPLE row and an FM6 one (%u %u)", v, v2);
         lnp_bgo(v, 1); frames(2);
         CHECK(ui.msg_t && strstr(ui.msg, "NOT INSTALLED"), "L21-01: its notice (%s)", ui.msg_t ? ui.msg : "");
         lnp_bgo(v2, 1); frames(2);
         CHECK(!(ui.msg_t && strstr(ui.msg, "NOT INSTALLED")), "L21-01: another row, the notice gone (%s)",
               ui.msg_t ? ui.msg : "");
         for (v2 = lnp_bnext(-1, 1); v2 < LNP_BN && !(lnp_beng(lnp_bsid(v2)) == ENGI_FM6 && !(lnp_bsid(v2) & 0x8000u) &&
                                                     !bank_pi[bank_list[lnp_bsid(v2) % NBANK]]); v2 = lnp_bnext((int32_t)v2, 1))
             ;                                           /* (2.2: FM6's first preset, TINE EP: the one played for a SAMPLE) */
         CHECK(v2 < LNP_BN, "L21-01: FM6's TINE EP row (%u)", v2);
         lnp_bgo(v, 1); frames(2);
         CHECK(ui.msg_t && strstr(ui.msg, "NOT INSTALLED") && lnp_smp_subbed(song.sel), "L21-01: the SAMPLE row again, "
               "played as TINE EP (%s)", ui.msg_t ? ui.msg : "");
         lnp_bgo(v2, 1); frames(2);
         CHECK(!(ui.msg_t && strstr(ui.msg, "NOT INSTALLED")) && !lnp_smp_subbed(song.sel) &&
               trk[song.sel].eng_req == ENGI_FM6 && !trk[song.sel].preset, "L21-01 (2.2): TINE EP's row, the notice gone, "
               "TINE EP the track's own (%s)", ui.msg_t ? ui.msg : ""));
    FORK(int32_t y, x, ink = 0, bank;                    /* F21-02, M21-12, M21-14: Show's BANK LIST */
         char tg[24];
         lnp_show = 1; lnp_stage = 1; ui.force = 1; frames(3); ui.msg_t = 0; ui.force = 1; frames(2);
         bank = ink_at("BANK", 83, 2, C_GRAY);
         lnp_show_list = 1; ui.force = 1; frames(2);
         snprintf(tg, sizeof tg, "BANK ORDER %d/%u", lnp_at(lnp_cur, lnp_spos) + 1, lnp_set.n);
         ui_message("SHOW LOCK"); ui.force = 1; frames(1);
         CHECK(ink_at(tg, 236 - (int32_t)text_w(&FONT_S, tg), Y_FOOT + 10, C_GRAY), "M21-14: a notice, the footer %s whole", tg);
         CHECK(screen[(Y_FOOT - 20) * 240 + 120] == C_WHITE || screen[(Y_FOOT - 20) * 240 + 120] == swap16(C_WHITE),
               "M21-14: the notice above the footer's line");
         ui.msg_t = 0;
         lnp_set.n = 0; ui.force = 1; frames(2);
         CHECK(ink_at("THE LIST IS EMPTY", 120 - (int32_t)text_w(&FONT_S, "THE LIST IS EMPTY") / 2, 39, C_DIM),
               "F21-02 / M21-13: Show's BANK LIST empty: THE LIST IS EMPTY");
         for (y = 22; y < 195; y++)
             for (x = 0; x < 240; x++)
                 ink += screen[y * 240 + x] != C_BLACK;
         CHECK(ink > 100, "F21-02: not black (%d)", ink);
         lnp_show_list = 0; ui.force = 1; frames(2);
         CHECK(ink_at("BANK", 83, 2, C_GRAY) == bank && ink_at(bank ? "BANK --" : "--", 83, 2, C_GRAY),
               "M21-12: the header's one form, the list empty (BANK %s)", bank ? "kept" : "left out"));
    FORK(lnp_set.n = 0; stage(); ui.force = 1; frames(2);   /* M21-13 b: STAGE's bank line said (2.2: was the band) */
         CHECK(band_is("THE LIST IS EMPTY"), "M21-13: STAGE's bank line, the list empty: THE LIST IS EMPTY"));
    FORK(uint32_t pl = lnp_tsnd[song.sel], r, t;           /* F21-03: INIT on the row */
         const lnp_song_t *sg = lnp_song(lnp_cur);
         for (r = 0; r < LNP_SNDS && (r == pl || lnp_snd_kind(sg, r) != LNP_SND_PART); r++)
             ;
         CHECK(r < LNP_SNDS && pl < LNP_SNDS, "F21-03: a second place (%u, KEY %u)", r, pl);
         lnp_open_graph(GR_LSND); lnp_snd_sel = (uint8_t)r; frames(2);
         lnp_knob_snd(6, 1); frames(1);
         {
             char want[24];
             snprintf(want, sizeof want, "PLACE %u", r + 1u);
             CHECK(ui.msg_t && strstr(ui.msg, "INIT") && strstr(ui.msg, want), "F21-03: asked for the row (%s)", ui.msg);
         }
         lnp_knob_snd(6, 1); frames(2);
         t = song.sel;
         CHECK(ui.msg_t && !strcmp(ui.msg, "PRESET INIT") && t < NPART && lnp_tsnd[t] == r &&
               trk[t].preset == eng_init_pi(trk[t].eng_req),
               "F21-03: the row's preset INIT, the keys on it (%s, player %u on %u)", ui.msg, t, t < NPART ? lnp_tsnd[t] : 99u);
         lnp_snd_sel = (uint8_t)LNP_SNDS - 1u; frames(1);
         if (lnp_snd_kind(sg, LNP_SNDS - 1u) == LNP_SND_EMPTY) {
             lnp_knob_snd(6, 1); frames(1);
             CHECK(ui.msg_t && !strcmp(ui.msg, "EMPTY PLACE") && !ui.arm, "F21-03: an empty place, no question (%s)", ui.msg);
         });
    FORK(uint32_t u, none = 1, seen = 0;                 /* F21-04 */
         for (u = 0; u < UP_SLOTS; u++)
             none &= !up_used(u) || up_crec(u)->kind != 0u;
         press(B_SAVE); knob(EN_PRESET, 2);
         for (i = 0; i < 24u; i++)
             knob(EN_K2, 1), seen |= lnp_btype == 11u;
         CHECK(seen == !none, "F21-04: TYPE ---- %s (untyped USER presets: %s)", seen ? "a stop" : "skipped", none ? "none" : "some");
         CHECK(lnp_btype == 1u, "TYPE: FAV the end, no wrap (2.2, UX) (%u)", lnp_btype);
         for (i = 0; i < 24u; i++)
             knob(EN_K2, -1), seen |= lnp_btype == 11u;
         CHECK(seen == !none, "F21-04: the other way too");
         CHECK(lnp_btype == 0u, "TYPE: ALL the other end, no wrap to FAV (2.2, UX) (%u)", lnp_btype));
    FORK(press(B_SAVE); knob(EN_PRESET, 2);             /* M21-15 (2.2: ALL PRESETS 3/4) */
         for (i = 0; i < 40u && lnp_lib_eng != ENGI_SUPERSAW + 1u; i++)
             knob(EN_K3, 1);
         CHECK(!strcmp(col_val(2, 0), "SUPSAW"), "M21-15: ENGINE SUPERSAW's column: %s", col_val(2, 0));
         lnp_lib_eng = ENGI_POLYMOD + 1u;
         CHECK(!strcmp(col_val(2, 0), "J-PRO"), "M21-15: J-PRO: %s", col_val(2, 0));
         lnp_lib_eng = ENGI_STRINGS + 1u;
         CHECK(!strcmp(col_val(2, 0), "STRNGS"), "M21-15: STRINGS: %s", col_val(2, 0));
         lnp_lib_eng = ENGI_TINE + 1u;
         CHECK(!strcmp(col_val(2, 0), "TINE"), "M21-15: TINE as it is: %s", col_val(2, 0));
         press(B_HOME); press(B_HOME);
         lnp_open_graph(GR_LVEL); frames(2); vel_ed = (uint8_t)ENGI_SUPERSAW;
         CHECK(!strcmp(col_val(3, 0), "SUPSAW"), "M21-15: GLO KEY VELOCITY, SUPERSAW: %s", col_val(3, 0)));
    FORK(lnp_open_graph(GR_LPED); frames(2);            /* M21-16 */
         lnp_pact = LNP_PA_MUTE;
         CHECK(!strcmp(col_val(0, 0), "DRMUTE"), "M21-16: DR MUTE's column: %s", col_val(0, 0));
         lnp_pact = LNP_PA_MALL;
         CHECK(!strcmp(col_val(0, 0), "ALLMUT"), "M21-16: ALL MUTE's column: %s", col_val(0, 0));
         lnp_pact = LNP_PA_LATCH;
         CHECK(!strcmp(col_val(0, 0), "LATCH"), "M21-16: LATCH as it is: %s", col_val(0, 0)));
    {                                                   /* M21-17, M21-18, M21-19 */
        char v[12];
        const char *u, *nl = strchr(LNP_GD_SMALL[0], '\n');
        param_format(&TP[P_SLCR], 2, v, &u);
        CHECK(!strcmp(v, "REPT"), "M21-17: FX SLICE's third MODE whole: %s", v);
        CHECK(strlen("SAVED: PRESET UNSTORED") < sizeof ui.msg, "M21-18: the saved message fits ui.msg");
        CHECK(strlen("SAVED: PRESET UNSTORED") <= 22 && strlen("SHOW: PRESET NOT STORED") < sizeof ui.msg &&
              strlen("LOST: PRESET UNSTORED") <= 22, "NF-03: one form, 22 at most");
        CHECK(!nl || text_w(&FONT_S, nl + 1) <= 232, "M21-19: the welcome's second line, 4 px each side at least (%d)",
              nl ? (int)text_w(&FONT_S, nl + 1) : 0);
    }
    FORK(edit_preset();
         CHECK(!strcmp(lnp_saved_msg(), "SAVED: PRESET UNSTORED"), "M21-18, NF-03: %s", lnp_saved_msg()));
    FORK(int32_t x, y, bad = 0;                          /* M21-19: GLO KEY VELOCITY's lines and GROOVE's grid, room */
         lnp_open_graph(GR_LVEL); ui.force = 1; frames(2);
         for (y = Y_GRAPH; y < Y_GRAPH + 120; y++)
             for (x = 237; x < 240; x++)
                 bad += screen[y * 240 + x] != C_BLACK;
         CHECK(!bad, "M21-19: KEY VELOCITY, nothing on the 3 px at the right edge (%d)", bad);
         stage(); press(B_SEQ); ui.force = 1; frames(2);
         CHECK(cur_page()->graph == GR_LGRV, "M21-19: GROOVE (%x)", g_now());
         for (bad = 0, y = Y_GRAPH + 20; y < Y_GRAPH + 110; y++)
             for (x = 45; x < 48; x++)
                 bad += screen[y * 240 + x] != C_BLACK;
         CHECK(!bad, "M21-19: GROOVE, the lanes' names and the grid apart (%d)", bad));

    FORK(stage(); press(B_SEQ); press(B_SEQ);           /* M21-10 / M21-20: the drum, not SOUND */
         CHECK(on_drum_page() && !strcmp(col_val(0, 1), "DRUM"), "M21-10: GRID's KNOB 1: %s", col_val(0, 1));
         drum_black_pick(0);
         CHECK(!strncmp(ui.msg, "DRUM ", 5), "M21-20: a black key on GRID: %s", ui.msg));
    for (i = 0; i < LNP_NTIP; i++)                      /* M21-21: the parts hidden, no tip names them */
        CHECK(!strstr(LNP_TIPS[i], "PART"), "M21-21: tip %u: %s", i, LNP_TIPS[i]);
    /* 23. (2.1, QA fuzz, the coordinator) a bank cued in rehearsal with nothing to lose, a preset edited after it: when
     *     it would load (STOP, its bar, the same side again) it is not loaded, NOT SAVED asks; again within 2 s cues it
     *     again and it goes, no second question; after 2 s it asks again. A clean cue loads at STOP as before; another
     *     cued over the edit asks; Show never asks, its cue asks back in rehearsal */
#define NSV_ASKED() (ui.msg_t && strstr(ui.msg, "NOT SAVED"))
#define MSG_NOW() (ui.msg_t ? ui.msg : "")
    for (i = 0; i < 2u; i++)
        FORK(uint32_t c = lnp_cur, w;
             int16_t a;
             track_select(0); frames(2);
             press(B_PLAY); fm1_ms += 1000; frames(5);
             CHECK(song.playing, "20 STOP %u: playing", i);
             fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
             w = lnp_cue;
             CHECK(w != LNP_NONE && w != c && lnp_cur == c && !NSV_ASKED(), "20 STOP %u: clean: the next bank cued, no "
                   "question (%u, %s)", i, w, MSG_NOW());
             edit_preset(); a = trk[0].p[P_ATK];
             CHECK(lnp_snd_edited(0), "20 STOP %u: player 1's preset edited after the cue", i);
             press(B_PLAY); frames(5);
             CHECK(!song.playing && lnp_cur == c && lnp_cue == LNP_NONE && NSV_ASKED() && lnp_snd_edited(0) &&
                   trk[0].p[P_ATK] == a, "20 STOP %u: not loaded, NOT SAVED, the edit kept (bank %u, cue %u, edited %d, "
                   "%s)", i, lnp_cur, lnp_cue, lnp_snd_edited(0), MSG_NOW());
             if (i) {                                   /* (3.5 s gone (2.3.1, was 2 s): a question again, not an answer) */
                 fm1_ms += 3500; frames(2);
                 fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
                 CHECK(lnp_cur == c && NSV_ASKED() && lnp_snd_edited(0), "20 STOP: after 2 s the wheel asks again (%u, "
                       "%s)", lnp_cur, MSG_NOW());
             }
             fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
             CHECK(lnp_cur == w && !NSV_ASKED() && !lnp_snd_edited(0), "20 STOP %u: the wheel within 2 s: the bank goes, "
                   "the edit with it (%u, want %u, %s)", i, lnp_cur, w, MSG_NOW()));
    FORK(uint32_t c = lnp_cur, w;                       /* (a clean cue: at STOP, as before) */
         press(B_PLAY); fm1_ms += 1000; frames(5);
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         w = lnp_cue;
         press(B_PLAY); frames(5);
         CHECK(w != LNP_NONE && w != c && lnp_cur == w && lnp_cue == LNP_NONE && !NSV_ASKED(),
               "20 clean: the bank cued loads at STOP, no question (%u, want %u, %s)", lnp_cur, w, MSG_NOW()));
    FORK(uint32_t c = lnp_cur, w, k;                    /* (QUANT: on the bar) */
         track_select(0); frames(2);
         lnp_quant = 1;
         press(B_PLAY); fm1_ms += 1000; frames(5);
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         w = lnp_cue;
         CHECK(w != LNP_NONE && lnp_qsong && !NSV_ASKED(), "20 QUANT: clean: cued for the bar (%u, %s)", w, MSG_NOW());
         edit_preset();
         for (k = 0; k < 600u && lnp_cue != LNP_NONE; k++)
             frames(1);
         CHECK(song.playing && lnp_cur == c && lnp_cue == LNP_NONE && !lnp_qsong && NSV_ASKED() && lnp_snd_edited(0),
               "20 QUANT: on the bar: not loaded, NOT SAVED (bank %u, cue %u, %s)", lnp_cur, lnp_cue, MSG_NOW());
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         CHECK((lnp_cue == w || lnp_cur == w) && !NSV_ASKED(), "20 QUANT: the wheel within 2 s: cued again (or on this "
               "bar, a turn a little late), no question (%u, %s)", lnp_cue, MSG_NOW());
         for (k = 0; k < 600u && lnp_cur == c && !NSV_ASKED(); k++)
             frames(1);
         if (lnp_cur == c && !NSV_ASKED())
             press(B_PLAY), frames(5);
         CHECK(lnp_cur == w && !NSV_ASKED() && !lnp_snd_edited(0), "20 QUANT: it goes, no second question (%u, %s)",
               lnp_cur, MSG_NOW()));
    FORK(uint32_t c = lnp_cur, w, x;                    /* (another cued over the edit: asked; again: it goes) */
         track_select(0); frames(2);
         press(B_PLAY); fm1_ms += 1000; frames(5);
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         w = lnp_cue;
         x = lnp_at(w, lnp_qpos) + 1 < (int32_t)lnp_set.n ? lnp_set.slot[lnp_at(w, lnp_qpos) + 1] : LNP_NONE;
         CHECK(w != LNP_NONE && x != LNP_NONE, "20 re-cue: a bank cued, one after it (%u, %u)", w, x);
         edit_preset();
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         CHECK(lnp_cue == w && NSV_ASKED(), "20 re-cue: asked, the cue as it was (%u, want %u, %s)", lnp_cue, w,
               MSG_NOW());
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         CHECK(lnp_cue == x && !NSV_ASKED(), "20 re-cue: again within 2 s: the one after cued (%u, want %u, %s)", lnp_cue, x,
               MSG_NOW());
         press(B_PLAY); frames(5);
         CHECK(lnp_cur == x && !NSV_ASKED() && !lnp_snd_edited(0), "20 re-cue: STOP: it goes, no second question (%u, %s)",
               lnp_cur, MSG_NOW());
         (void)c);
    FORK(uint32_t c = lnp_cur, w;                       /* (Show: the cue goes at STOP, never asks) */
         track_select(0); frames(2);
         press(B_PLAY); fm1_ms += 1000; frames(5);
         lnp_show = 1; frames(2);
         lnp_step(1); frames(2);
         w = lnp_cue;
         edit_preset();
         press(B_PLAY); frames(5);
         CHECK(w != LNP_NONE && w != c && lnp_cur == w && !NSV_ASKED(), "20 Show: the cue goes at STOP, no question (%u, "
               "want %u, %s)", lnp_cur, w, MSG_NOW()));
    FORK(uint32_t c = lnp_cur, w;                       /* (cued in Show, rehearsal again, edited) */
         track_select(0); frames(2);
         press(B_PLAY); fm1_ms += 1000; frames(5);
         lnp_show = 1; frames(2);
         lnp_step(1); frames(2);
         w = lnp_cue;
         lnp_show_exit(); frames(2);
         CHECK(!lnp_show && song.playing && w != LNP_NONE && lnp_cue == w, "20 Show's cue: rehearsal, still cued (%u)",
               lnp_cue);
         ui.msg_t = 0;
         edit_preset();
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         CHECK(lnp_cue == w && lnp_cur == c && NSV_ASKED(), "20 Show's cue: the wheel asks (cue %u, %s)", lnp_cue,
               MSG_NOW());
         fm1_ms += 3000; frames(2); ui.msg_t = 0;
         press(B_PLAY); frames(5);
         CHECK(lnp_cur == c && lnp_cue == LNP_NONE && NSV_ASKED() && lnp_snd_edited(0), "20 Show's cue: STOP: asked, not "
               "loaded (%u, %s)", lnp_cur, MSG_NOW()));
    FORK(uint32_t c = lnp_cur, w;                       /* (the same side again, lnp_song_dir: the pads, < >) */
         track_select(0); frames(2);
         press(B_PLAY); fm1_ms += 1000; frames(5);
         lnp_song_dir(1); frames(2);
         w = lnp_cue;
         CHECK(w != LNP_NONE && w != c && !NSV_ASKED(), "20 again: cued (%u, %s)", w, MSG_NOW());
         edit_preset();
         lnp_song_dir(1); frames(2);
         CHECK(lnp_cur == c && lnp_cue == LNP_NONE && NSV_ASKED() && lnp_snd_edited(0), "20 again: asked, not loaded (%u, "
               "%s)", lnp_cur, MSG_NOW());
         fm1_ms += 300; lnp_song_dir(1); frames(2);
         CHECK(lnp_cue == w && !NSV_ASKED(), "20 again within 2 s: cued again (%u, %s)", lnp_cue, MSG_NOW());
         lnp_song_dir(1); frames(2);
         CHECK(lnp_cur == w && !NSV_ASKED() && !lnp_snd_edited(0), "20 again: the same side: at once (%u, %s)", lnp_cur,
               MSG_NOW()));

#if LNP_CHIP                     /* (2.7: CHIP retired: with -DLNP_CHIP=1) */
    /* 24. (2.1, QA fuzz, UBSan) CHIP picks LOFI or TRIO by its sid every block: a voice TRIO started (its s[5] the
     *     cutoff's drift, below 0 possible) rendered by LOFI after a sid turned down: the arp's step read in the table
     *     (eng_lofi.c lofi_render, was ARPS[ar][-1]); as the counter's same step above 0 */
    FORK(track_t *t = &trk[0];
         voice_t v1, v2;
         vmod_t m;
         int32_t o1[CTL] = {0}, o2[CTL] = {0};            /* (a render adds to it) */
         set_engine_of(t, 3u); apply_preset_to(t, 0); t->engine = t->eng_req;
         CHECK(ENGINES[t->eng_req] == &ENG_CHIP, "21: track 1 on CHIP (%u)", t->eng_req);
         t->p[P_E0] = CHIP_SID;                         /* (TRIO starts the voice) */
         memset(&v1, 0, sizeof v1);
         chip_note_on(t, &v1);
         v1.s[5] = -29;                                 /* (its drift: -28 after LOFI's count, (-28 / 28) % 3 = -1) */
         v2 = v1;
         v2.s[5] = 55;                                  /* (56 / 28 = 2: the same step) */
         t->p[P_E0] = 0, t->p[P_E6] = 2;                /* (LOFI now; the arp 0 4 7) */
         memset(&m, 0, sizeof m);
         m.pitch16 = 60 * 16, m.amp0 = m.amp1 = 32767;
         chip_render(t, &v1, o1, CTL, &m);
         chip_render(t, &v2, o2, CTL, &m);
         CHECK(!memcmp(o1, o2, sizeof o1) && v1.ph[0] == v2.ph[0], "21: LOFI on TRIO's voice: the arp's third step "
               "(the same sound as its counter above 0)"));

#endif
    /* 25. (2.1, QA fuzz, the coordinator) a row only tried on PRESETS is not "NOT SAVED": the pedal's BANK+ and a PC
     *     there change the bank at once (the preset tried given back first, as HOME does); a preset edited before
     *     PRESETS still asks, its edit kept, and again goes: the new bank clean, the edit not given back to it */
    for (i = 0; i < 3u; i++)
        FORK(uint32_t c = lnp_cur, e, p, w, at = (uint32_t)lnp_at(lnp_cur, lnp_spos) + 1u;
             int16_t a = 0;
             lnp_ped[LNP_PA_SONGU] = 20;
             track_select(0); frames(2);
             if (i == 2u)
                 edit_preset(), a = trk[0].p[P_ATK];
             press(B_SAVE); knob(EN_PRESET, 2);
             CHECK(g_now() == GR_BROWSE && song.sel == 0u, "22 %u: ALL PRESETS, track 1", i);
             e = trk[0].eng_req, p = trk[0].preset;
             knob(EN_SELECT, 4);
             CHECK((trk[0].eng_req != e || trk[0].preset != p) && lnp_nsv_lost(), "22 %u: a row tried (%u %u, was %u %u)", i,
                   trk[0].eng_req, trk[0].preset, e, p);
             w = at < lnp_set.n ? lnp_set.slot[at] : LNP_NONE;
             fm1_ms += 1000; ui.msg_t = 0;
             if (i == 1u)
                 lnp_mq[lnp_mq_w % LNP_MQ] = 0x8000u | at, lnp_mq_w++, frames(3);   /* (a PC: that place) */
             else
                 pedal(20, 127), pedal(20, 0), frames(3);
             if (i == 2u) {
                 CHECK(lnp_cur == c && NSV_ASKED() && lnp_snd_edited(0) && trk[0].p[P_ATK] == a, "22: edited before PRESETS: "
                       "pedal BANK+ asks, the edit kept (%u, %s, ATK %d, was %d)", lnp_cur, MSG_NOW(), trk[0].p[P_ATK], a);
                 fm1_ms += 500; pedal(20, 127); pedal(20, 0); frames(3);
             }
             CHECK(w != LNP_NONE && lnp_cur == w && (i == 2u || !NSV_ASKED()) && !lnp_nsv_lost(), "22 %u: the bank at once, "
                   "no NOT SAVED (%u, want %u, %s; unsaved %d)", i, lnp_cur, w, MSG_NOW(), lnp_nsv_lost());
             press(B_HOME); frames(3);
             CHECK(lnp_stage && !lnp_nsv_lost(), "22 %u: HOME: STAGE, the bank as it loads (unsaved %d)", i, lnp_nsv_lost()));

    /* 26. (2.1, QA S21-10 / S21-11, the coordinator) "NOT SAVED: AGAIN TO GO" is answered only by the control that
     *     asked, for the same bank: whoever asked (the pedal's BANK+, a PC, BANKS' and BANK LIST's SAVE, the levels'
     *     wheel, the SMK's > and a STAGE pad), a key, KNOB 1 or another bank control in between is a no (its text gone; another bank
     *     control asks its own), the same action again asks again, and once more goes. Nothing in between: the second
     *     goes, as before */
#if BOARD_SMK37 && LNP_PADS
#define NS_PATHS 7u
#elif BOARD_SMK37
#define NS_PATHS 6u
#else
#define NS_PATHS 5u
#endif
#define NS_ACT(pth) do { fm1_ms += 600; \
        if ((pth) == 0u) pedal(21, 127), pedal(21, 0), frames(3); \
        else if ((pth) == 1u) lnp_mq[lnp_mq_w % LNP_MQ] = 0x8000u | at1, lnp_mq_w++, frames(3); \
        else if ((pth) <= 3u) press(B_SAVE); \
        else if ((pth) == 4u) knob_now(EN_PRESET, 1), frames(3); \
        else if ((pth) == 5u) NS_GT(); \
        else NS_PAD(); } while (0)
#if BOARD_SMK37
#define NS_GT() (fm1_in.buttons |= 1u << SMK_BTN_RIGHT, fm1_in.pressed |= 1u << SMK_BTN_RIGHT, frames(3), \
                 fm1_in.buttons &= ~(3u << SMK_BTN_LEFT), frames(3))
#define NS_PAD() (smk__padq(at1, 100), frames(3), smk__padq(at1, 0), frames(3))   /* (PADS: BANKS, the set's place) */
#else
#define NS_GT() ((void)0)
#define NS_PAD() ((void)0)
#endif
    for (i = 0; i < NS_PATHS; i++)
        for (k = 0; k < 4u; k++)
            FORK(uint32_t c = lnp_cur, at1 = (uint32_t)lnp_at(lnp_cur, lnp_spos) + 1u, j;
                 lnp_ped[LNP_PA_SONGD] = 20, lnp_ped[LNP_PA_SONGU] = 21;
#if BOARD_SMK37 && LNP_PADS
                 if (i == 6u)
                     lnp_smk_play = 3u, frames(3);       /* (PADS: BANKS, the top row the set's places) */
#endif
                 if (i == 2u || i == 3u) {               /* (BANKS: another bank's row; BANK LIST: the next place's) */
                     press(B_SAVE); knob(EN_PRESET, i == 2u ? 1 : 3);   /* (2.2: BANKS 2/4, BANK ORDER 4/4) */
                     CHECK(g_now() == (i == 2u ? GR_LLIB : GR_LSET), "23 %u: the list (%x)", i, g_now());
                     for (j = 0; j < LNP_SONGS && (j == lnp_cur || !lnp_used(j)); j++)
                         ;
                     if (i == 2u)
                         lnp_slot = (uint8_t)j;
                     else
                         lnp_pos = (uint8_t)at1;
                     frames(2);
                 }
                 edit_preset();
                 ui.msg_t = 0;
                 NS_ACT(i);
                 CHECK(lnp_cur == c && NSV_ASKED(), "23 %u/%u: asked (%u, %s)", i, k, lnp_cur, MSG_NOW());
                 if (k == 0u) {                          /* (a key) */
                     fm1_ms += 300;
#if BOARD_SMK37
                     fm1_in.notes_pressed |= 1u << 3;
#endif
                     fm1_in.notes |= 1u << 3; frames(3);
                     fm1_in.notes &= ~(1u << 3); frames(3);
                 } else if (k == 1u) {                   /* (KNOB 1) */
                     fm1_ms += 300; knob(EN_K1, 1);
                 } else if (k == 2u) {                   /* (another bank control: its own question) */
                     NS_ACT(i == 0u || i == 1u || i >= 5u ? 4u : 0u);
                     CHECK(lnp_cur == c && NSV_ASKED(), "23 %u: another bank control asks its own, no bank (%u, %s)", i,
                           lnp_cur, MSG_NOW());
                 }
                 if (k < 2u)
                     CHECK(lnp_cur == c && !NSV_ASKED(), "23 %u/%u: another control: the question gone (%u, %s)", i, k,
                           lnp_cur, MSG_NOW());
                 if (k < 3u) {
                     NS_ACT(i);
                     CHECK(lnp_cur == c && NSV_ASKED(), "23 %u/%u: the same action again: asked again (%u, %s)", i, k,
                           lnp_cur, MSG_NOW());
                 }
                 NS_ACT(i);
                 CHECK(lnp_cur != c && !NSV_ASKED(), "23 %u/%u: again within 2 s: the bank goes (%u, %s)", i, k, lnp_cur,
                       MSG_NOW()));

    /* 27. (2.2, Auditor M1 of 2.1) the set not saved (STORE marks it: a scene's value changed, lnp_set_touch), playing,
     *     a bank loaded on QUANT's bar: nothing written at the bar; the scenes of the bank left are kept (read as
     *     stored: its colour; loaded again while playing: as edited), written once stopped (1.5 s, quiet). A second
     *     bank's own scenes changed in the same take: both kept. (2.2, Auditor M-1 / L-1 of 2.2) and nothing written
     *     while playing for it, nor for three or four banks, nor under COUNT IN; a fifth: the oldest dropped, said, still
     *     nothing written; in Show: kept in RAM (L-2b), written when Show is left */
#define WR() (fl_erases + fl_progs)
#define WAITS(k) (lnp_scn_of(k) && !(lnp_setobj_xip && lnp_scn_of(k) == lnp_setobj_xip->scn[k]))   /* (in RAM, not the flash) */
    FORK(uint32_t c = lnp_cur, w, wr, col, col2;
         for (k = 0; k < 4u; k++)                        /* (whatever waited, written) */
             fm1_ms += 30000, frames(20);
         track_select(0); frames(2);
         lnp_quant = 1;
         press(B_PLAY); fm1_ms += 1000; frames(5);
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
         w = lnp_cue;
         CHECK(song.playing && w != LNP_NONE && w != c && lnp_qsong, "27: cued for the bar (%u)", w);
         col = 1u + (lnp_scn_col(0) + 3u) % 8u;          /* (another colour, 1..8) */
         lnp_scn[0].col = (uint8_t)((lnp_scn[0].col & 0x80u) | col);
         lnp_set_touch();
         wr = WR();
         for (k = 0; k < 600u && lnp_cue != LNP_NONE; k++)
             frames(1);
         CHECK(song.playing && lnp_cur == w && WR() == wr, "27: on the bar: loaded, nothing written (bank %u, %u writes)",
               lnp_cur, WR() - wr);
         CHECK(lnp_set_dirty && lnp_song_col(c) == col - 1u, "27: the bank left: its scenes kept, as edited (dirty %u, "
               "colour %u, want %u)", lnp_set_dirty, lnp_song_col(c), col - 1u);
         lnp_load_now(c); frames(2);                     /* (back to it while playing: the same side again's way) */
         CHECK(song.playing && lnp_cur == c && WR() == wr && (lnp_scn[0].col & 15u) == col, "27: loaded again while "
               "playing: as edited, nothing written (colour %u, %u writes)", lnp_scn[0].col & 15u, WR() - wr);
         col2 = 1u + col % 8u;
         lnp_scn[0].col = (uint8_t)((lnp_scn[0].col & 0x80u) | col2);
         lnp_set_touch();
         lnp_load_now(w); frames(2);
         CHECK(lnp_cur == w && WR() == wr && lnp_song_col(c) == col2 - 1u, "27: edited again, left again: kept, nothing "
               "written (colour %u, %u writes)", lnp_song_col(c), WR() - wr);
         press(B_PLAY); frames(5);
         CHECK(!song.playing && WR() == wr, "27: STOP: nothing written at once (%u)", WR() - wr);
         fm1_ms += 2000; frames(20);
         CHECK(WR() > wr && !lnp_set_dirty && lnp_setobj_xip && (lnp_setobj_xip->scn[c][0].col & 15u) == col2,
               "27: stopped 1.5 s: the set written, the bank left's scenes in it (%u writes, dirty %u, stored colour %u, "
               "want %u)", WR() - wr, lnp_set_dirty, lnp_setobj_xip ? lnp_setobj_xip->scn[c][0].col & 15u : 99u, col2));
    FORK(uint32_t c = lnp_cur, w, x, wr, cc, cw;          /* (two banks' scenes in one take: both kept) */
         for (k = 0; k < 4u; k++)
             fm1_ms += 30000, frames(20);
         w = lnp_set.slot[((uint32_t)lnp_at(c, lnp_spos) + 1u) % lnp_set.n];
         x = lnp_set.slot[((uint32_t)lnp_at(c, lnp_spos) + 2u) % lnp_set.n];
         press(B_PLAY); fm1_ms += 1000; frames(5);
         cc = 1u + (lnp_scn_col(0) + 3u) % 8u;
         lnp_scn[0].col = (uint8_t)((lnp_scn[0].col & 0x80u) | cc);
         lnp_set_touch();
         wr = WR();
         lnp_load_now(w); frames(2);
         CHECK(song.playing && lnp_cur == w && WR() == wr, "27 two: the first left, nothing written (%u)", WR() - wr);
         cw = 1u + (lnp_scn_col(0) + 5u) % 8u;
         lnp_scn[0].col = (uint8_t)((lnp_scn[0].col & 0x80u) | cw);
         lnp_set_touch();
         lnp_load_now(x); frames(2);
         CHECK(lnp_cur == x && lnp_song_col(c) == cc - 1u && lnp_song_col(w) == cw - 1u, "27 two: both banks' scenes "
               "kept (colours %u %u, want %u %u)", lnp_song_col(c), lnp_song_col(w), cc - 1u, cw - 1u);
         CHECK(song.playing && WR() == wr && WAITS(c) && WAITS(w), "27 two: the second left while the first waits: "
               "nothing written while playing (%u flash operations, waiting %d %d)", WR() - wr, WAITS(c), WAITS(w));
         lnp_load_now(c); frames(2);                     /* (the first again: as edited, still nothing written) */
         CHECK(song.playing && WR() == wr && (lnp_scn[0].col & 15u) == cc, "27 two: the first loaded again: as edited "
               "(colour %u, want %u, %u writes)", lnp_scn[0].col & 15u, cc, WR() - wr);
         press(B_PLAY); frames(5); fm1_ms += 2000; frames(20);
         CHECK(!lnp_set_dirty && lnp_setobj_xip && (lnp_setobj_xip->scn[c][0].col & 15u) == cc &&
               (lnp_setobj_xip->scn[w][0].col & 15u) == cw && !WAITS(c) && !WAITS(w), "27 two: both stored once stopped"));
    FORK(uint32_t c = lnp_cur, b[6], wr, cl[6], j, n;    /* (three, four, five banks' scenes in one take) */
         for (k = 0; k < 4u; k++)
             fm1_ms += 30000, frames(20);
         for (k = 0; k < LNP_SONGS && lnp_set.n < 6u; k++)   /* (six banks in the set: copies of this one, stopped) */
             if (!lnp_used(k) && lnp_put(k, 1) == 0)
                 lnp_set_add(k);
         lnp_set_save(); lnp_load_now(c); frames(2);
         n = lnp_set.n < 6u ? lnp_set.n : 6u;
         CHECK(n == 6u && lnp_cur == c && !lnp_set_dirty, "27 many: a set of 6 banks (%u, dirty %u)", lnp_set.n,
               lnp_set_dirty);
         for (j = 0; j < n; j++)
             b[j] = lnp_set.slot[((uint32_t)lnp_at(c, lnp_spos) + j) % lnp_set.n];
         press(B_PLAY); fm1_ms += 1000; frames(5);
         wr = WR();
         for (j = 0; j + 1u < n; j++) {                  /* (bank j edited, left for bank j + 1, playing) */
             CHECK(lnp_cur == b[j], "27 many: on bank %u (%u)", b[j], lnp_cur);
             cl[j] = 1u + (lnp_scn_col(0) + 3u + j) % 8u;
             lnp_scn[0].col = (uint8_t)((lnp_scn[0].col & 0x80u) | cl[j]);
             lnp_set_touch();
             lnp_load_now(b[j + 1u]); frames(2);
             CHECK(song.playing && WR() == wr, "27 many: bank %u of %u left: nothing written while playing (%u flash "
                   "operations)", j + 1u, n - 1u, WR() - wr);
             CHECK(lnp_song_col(b[j]) == cl[j] - 1u, "27 many: bank %u kept as edited (%u, want %u)", j + 1u,
                   lnp_song_col(b[j]), cl[j] - 1u);
             if (j < 4u)
                 CHECK(!strstr(MSG_NOW(), "KEEP"), "27 many: %u waiting, none dropped (%s)", j + 1u, MSG_NOW());
         }
         if (n - 1u > 4u) {                              /* (a fifth: the oldest dropped, said by its name (2.3, Auditor
                                                          * L3 of 2.2: was STOP TO KEEP PARTS); the newest kept) */
             char nm0[13], lm[24];
             lnp_name(b[0], nm0);
             snprintf(lm, sizeof lm, "%s%s", strlen(nm0) < 12u ? "PARTS LOST: " : "PARTS LOST ", nm0);
             CHECK(!WAITS(b[0]) && WAITS(b[n - 2u]) && !strcmp(MSG_NOW(), lm),
                   "27 many: a fifth: the oldest dropped, said (%d %d, %s, want %s)", WAITS(b[0]), WAITS(b[n - 2u]),
                   MSG_NOW(), lm);
         }
         press(B_PLAY); frames(5);
         CHECK(WR() == wr, "27 many: STOP: nothing at once (%u)", WR() - wr);
         fm1_ms += 2000; frames(20);
         for (j = n - 1u > 4u ? n - 5u : 0u; j + 1u < n; j++)
             CHECK(lnp_setobj_xip && (lnp_setobj_xip->scn[b[j]][0].col & 15u) == cl[j] && !WAITS(b[j]),
                   "27 many: bank %u stored once stopped (%u, want %u)", j + 1u,
                   lnp_setobj_xip ? lnp_setobj_xip->scn[b[j]][0].col & 15u : 99u, cl[j]);
         CHECK(!lnp_set_dirty, "27 many: the set saved"));
    FORK(uint32_t c = lnp_cur, w, wr, cc, t;              /* (COUNT IN: its clicks are playing too: Auditor L-1) */
         for (k = 0; k < 4u; k++)
             fm1_ms += 30000, frames(20);
         w = lnp_set.slot[((uint32_t)lnp_at(c, lnp_spos) + 1u) % lnp_set.n];
         lnp_cin = 1;
         cc = 1u + (lnp_scn_col(0) + 3u) % 8u;
         lnp_scn[0].col = (uint8_t)((lnp_scn[0].col & 0x80u) | cc);
         lnp_set_touch();
         wr = WR();
         press(B_PLAY); frames(1);
         CHECK(ci_on && !song.playing, "27 count: counting in (ci_on %u, playing %u)", ci_on, song.playing);
         t = fm1_ms; fm1_ms += 2000; frames(1);          /* (the stopped save's 1.5 s gone by: not under the clicks) */
         CHECK(!ci_on || WR() == wr, "27 count: the set not written under COUNT IN's clicks (%u)", WR() - wr);
         fm1_ms = t;
         if (ci_on) {
             lnp_load_now(w); frames(1);
             CHECK(lnp_cur == w && WR() == wr && lnp_song_col(c) == cc - 1u, "27 count: a bank loaded counting in: "
                   "nothing written, the scenes left kept (%u flash operations, colour %u, want %u)", WR() - wr,
                   lnp_song_col(c), cc - 1u);
         }
         for (k = 0; k < 2000u && !song.playing; k++)
             frames(1);
         CHECK(song.playing && WR() == wr, "27 count: playing after it, nothing written (%u)", WR() - wr);
         press(B_PLAY); frames(5); fm1_ms += 2000; frames(20);
         CHECK(!lnp_set_dirty && lnp_setobj_xip && (lnp_setobj_xip->scn[c][0].col & 15u) == cc,
               "27 count: stored once stopped"));
    FORK(uint32_t c = lnp_cur, w, wr, cc;                 /* (Show entered playing, another bank there: Auditor L-2b) */
         for (k = 0; k < 4u; k++)
             fm1_ms += 30000, frames(20);
         w = lnp_set.slot[((uint32_t)lnp_at(c, lnp_spos) + 1u) % lnp_set.n];
         press(B_PLAY); fm1_ms += 1000; frames(5);
         cc = 1u + (lnp_scn_col(0) + 3u) % 8u;
         lnp_scn[0].col = (uint8_t)((lnp_scn[0].col & 0x80u) | cc);
         lnp_set_touch();
         wr = WR();
         lnp_show_enter(); frames(2);
         lnp_load_now(w); frames(2);
         CHECK(lnp_show && lnp_cur == w && WR() == wr && lnp_song_col(c) == cc - 1u, "27 show: a bank loaded in Show: "
               "the scenes left kept in RAM, nothing written (%u, colour %u, want %u)", WR() - wr, lnp_song_col(c), cc - 1u);
         press(B_PLAY); frames(5); fm1_ms += 2000; frames(20);
         CHECK(!song.playing && WR() == wr && lnp_song_col(c) == cc - 1u, "27 show: STOP in Show: nothing written, still "
               "kept (%u)", WR() - wr);
         lnp_show_exit(); frames(2); fm1_ms += 2000; frames(20);
         CHECK(!lnp_show && WR() > wr && lnp_setobj_xip && (lnp_setobj_xip->scn[c][0].col & 15u) == cc && !WAITS(c),
               "27 show: Show left: written (%u, stored colour %u, want %u)", WR() - wr,
               lnp_setobj_xip ? lnp_setobj_xip->scn[c][0].col & 15u : 99u, cc));
    FORK(uint32_t c = lnp_cur, w, wr;                     /* (nothing of the scenes changed: nothing waits, nothing written) */
         for (k = 0; k < 4u; k++)
             fm1_ms += 30000, frames(20);
         w = lnp_set.slot[((uint32_t)lnp_at(c, lnp_spos) + 1u) % lnp_set.n];
         press(B_PLAY); fm1_ms += 1000; frames(5);
         lnp_set_touch();
         wr = WR();
         lnp_load_now(w); frames(2);
         CHECK(lnp_cur == w && WR() == wr && !WAITS(c) && !WAITS(w) && lnp_set_dirty, "27 same: nothing waits, nothing "
               "written, the set still to save (%d, %u)", WAITS(c), WR() - wr));
    /* 27, 2.3 (Auditor L3 a of 2.2) the table full (four banks wait), the bank loaded is the oldest waiting one: it is not
     *     the one dropped (it came back without its edits), the next oldest is, said by its name */
    FORK(uint32_t c = lnp_cur, b[6], cl[6], j, n;
         for (k = 0; k < 4u; k++)
             fm1_ms += 30000, frames(20);
         for (k = 0; k < LNP_SONGS && lnp_set.n < 6u; k++)
             if (!lnp_used(k) && lnp_put(k, 1) == 0)
                 lnp_set_add(k);
         lnp_set_save(); lnp_load_now(c); frames(2);
         n = lnp_set.n < 6u ? lnp_set.n : 6u;
         CHECK(n >= 5u, "27 oldest: a set of 5 banks or more (%u)", lnp_set.n);
         for (j = 0; j < n; j++)
             b[j] = lnp_set.slot[((uint32_t)lnp_at(c, lnp_spos) + j) % lnp_set.n];
         press(B_PLAY); fm1_ms += 1000; frames(5);
         for (j = 0; j < 5u && j < n; j++) {             /* (banks 0..3 left edited: four wait; bank 4 edited) */
             CHECK(lnp_cur == b[j], "27 oldest: on bank %u (%u)", b[j], lnp_cur);
             cl[j] = 1u + (lnp_scn_col(0) + 3u + j) % 8u;
             lnp_scn[0].col = (uint8_t)((lnp_scn[0].col & 0x80u) | cl[j]);
             lnp_set_touch();
             if (j < 4u)
                 lnp_load_now(b[j + 1u]), frames(2);
         }
         CHECK(WAITS(b[0]) && WAITS(b[1]) && WAITS(b[2]) && WAITS(b[3]), "27 oldest: four wait");
         lnp_load_now(b[0]); frames(2);                  /* (bank 4 left for bank 0, the oldest waiting) */
         {
             char nm1[13], lm[24];
             lnp_name(b[1], nm1);
             snprintf(lm, sizeof lm, "%s%s", strlen(nm1) < 12u ? "PARTS LOST: " : "PARTS LOST ", nm1);
             CHECK(lnp_cur == b[0] && (lnp_scn[0].col & 15u) == cl[0], "27 oldest: bank 0 loaded as edited (colour %u, "
                   "want %u)", lnp_scn[0].col & 15u, cl[0]);
             CHECK(!WAITS(b[1]) && WAITS(b[4]) && WAITS(b[2]) && !strcmp(MSG_NOW(), lm), "27 oldest: the next oldest "
                   "dropped, said (%d %d, %s, want %s)", WAITS(b[1]), WAITS(b[4]), MSG_NOW(), lm);
         }
         press(B_PLAY); frames(5); fm1_ms += 2000; frames(20);
         CHECK(!lnp_set_dirty && lnp_setobj_xip && (lnp_setobj_xip->scn[b[0]][0].col & 15u) == cl[0] &&
               (lnp_setobj_xip->scn[b[4]][0].col & 15u) == cl[4], "27 oldest: banks 0 and 4 stored as edited"));
    /* 27, 2.3 (Auditor L4 of 2.2) a song bank restored from the editor after STOP, before the quiet save: what was sent
     *     wins, the scenes waiting for its songs are dropped (the set's save wrote them onto the songs sent) */
    FORK(uint32_t c = lnp_cur, w, wr, cc, oc, len = 0, bn;
         static uint8_t bbuf[LNP_BANK_LEN];
         const void *xp;
         for (k = 0; k < 4u; k++)
             fm1_ms += 30000, frames(20);
         w = lnp_set.slot[((uint32_t)lnp_at(c, lnp_spos) + 1u) % lnp_set.n];
         bn = (c / LNP_PER_BANK) % LNP_BANKS;
         xp = st_xip(OBJ_SONG0 + bn, &len);
         CHECK(xp && len == LNP_BANK_LEN, "27 editor: bank %u read (%u)", bn, len);
         if (xp && len == LNP_BANK_LEN)
             memcpy(bbuf, xp, len);
         oc = lnp_song_col(c);
         press(B_PLAY); fm1_ms += 1000; frames(5);
         cc = 1u + (lnp_scn_col(0) + 3u) % 8u;
         lnp_scn[0].col = (uint8_t)((lnp_scn[0].col & 0x80u) | cc);
         lnp_set_touch();
         lnp_load_now(w); frames(2);
         CHECK(WAITS(c), "27 editor: bank left while playing waits");
         press(B_PLAY); frames(5);
         wr = WR();
         CHECK(!song.playing && WAITS(c), "27 editor: stopped, still waiting");
         CHECK(lnp_on_bk_commit(LNP_BK_SET + 1u + bn, bbuf, LNP_BANK_LEN) == 0u, "27 editor: the bank taken");
         CHECK(!WAITS(c) && lnp_song_col(c) == oc, "27 editor: its songs' waiting scenes dropped (%d, "
               "colour %u, stored %u)", WAITS(c), lnp_song_col(c), oc);
         fm1_ms += 2000; frames(20);
         CHECK(!lnp_set_dirty && lnp_setobj_xip && lnp_song_col(c) == oc, "27 editor: the set's save after it: the "
               "song sent keeps its stored scenes (colour %u, want %u)", lnp_song_col(c), oc));
    /* 27, 2.3 (Auditor L1, L2 of 2.2) COUNT IN: the editor's BK_LIST, the SONG / NAME save, Show toggled (the mode with
     *     the set), NEW SONG and SEND TO write nothing under its clicks; what waits is written once stopped */
    FORK(uint32_t c = lnp_cur, wr, cc, t; int16_t bpm;
         for (k = 0; k < 4u; k++)
             fm1_ms += 30000, frames(20);
         lnp_cin = 1;
         cc = 1u + (lnp_scn_col(0) + 3u) % 8u;
         lnp_scn[0].col = (uint8_t)((lnp_scn[0].col & 0x80u) | cc);
         lnp_set_touch();
         bpm = (int16_t)(song.g[G_BPM] < 150 ? song.g[G_BPM] + 7 : song.g[G_BPM] - 7);
         song.g[G_BPM] = bpm;
         lnp_hdr_touch();
         wr = WR();
         press(B_PLAY); frames(1);
         CHECK(ci_on && !song.playing, "27 ci: counting in (ci_on %u, playing %u)", ci_on, song.playing);
         if (ci_on) {
             t = fm1_ms; fm1_ms += 2000; frames(1); fm1_ms = t;
             CHECK(!ci_on || (WR() == wr && lnp_hdr_t0), "27 ci: SONG / NAME not saved under the clicks (%u)", WR() - wr);
             wr = WR();
             lnp_on_bk_list();
             CHECK(WR() == wr, "27 ci: BK_LIST writes nothing (%u flash operations)", WR() - wr);
             wr = WR();
             lnp_spk = 1, lnp_addk = 0xFFu;
             lnp_level_down(GR_LSET);
             lnp_spk = 0;
             CHECK(WR() == wr && !strcmp(MSG_NOW(), "STOP TO SAVE"), "27 ci: NEW SONG: STOP TO SAVE, nothing "
                   "written (%u, %s)", WR() - wr, MSG_NOW());
         }
         for (k = 0; k < 2000u && !song.playing; k++)
             frames(1);
         CHECK(song.playing && WR() == wr, "27 ci: playing after it, nothing written (%u)", WR() - wr);
         press(B_PLAY); frames(5);
         for (k = 0; k < 4u; k++)                        /* (the clock goes on after STOP: SONG / NAME 30 s untouched) */
             fm1_ms += 30000, frames(20);
         CHECK(!lnp_set_dirty && !lnp_hdr_t0 && lnp_setobj_xip && (lnp_setobj_xip->scn[c][0].col & 15u) == cc &&
               lnp_song(c)->bpm == bpm, "27 ci: stored once stopped (dirty %u, header %u, bpm %d, want %d)",
               lnp_set_dirty, lnp_hdr_t0 != 0, lnp_song(c)->bpm, bpm));
    FORK(uint32_t wr, t;                                  /* (Show toggled counting in: the mode written once stopped) */
         for (k = 0; k < 4u; k++)
             fm1_ms += 30000, frames(20);
         lnp_cin = 1;
         wr = WR();
         press(B_PLAY); frames(1);
         CHECK(ci_on && !song.playing, "27 ci show: counting in");
         if (ci_on) {
             lnp_show_enter(); frames(1);
             CHECK(WR() == wr && !lnp_mode_pend, "27 ci show: Show entered counting in: nothing written, nothing to "
                   "write at STOP (%u)", WR() - wr);
             lnp_show_exit(); frames(1);
             CHECK(WR() == wr, "27 ci show: Show left: nothing written (%u)", WR() - wr);
             t = fm1_ms; fm1_ms += 2000; frames(1); fm1_ms = t;
             CHECK(!ci_on || WR() == wr, "27 ci show: nothing under the clicks (%u)", WR() - wr);
         }
         for (k = 0; k < 2000u && !song.playing; k++)
             frames(1);
         press(B_PLAY); frames(5); fm1_ms += 2000; frames(20);
         CHECK(!lnp_mode_pend && lnp_setobj_xip && !(lnp_setobj_xip->set.rsv[0] & LNP_R0_SHOW), "27 ci show: the mode "
               "stored as rehearsal"));

    /* 29. (2.2, Auditor L4 of 2.1) KNOB 4 GO on BANK LIST (lnp_knob_set's slot 3: KNOB 4 itself where there is no
     *     ACTION knob, LNP_SEQ_UI; here called as a frame's steps), edits not saved: one fast turn of detents over
     *     frames asks, it does not answer its own question; a detent after a rest goes */
    FORK(uint32_t c = lnp_cur, w;
         press(B_SAVE); knob(EN_PRESET, 3);             /* (2.2: BANK ORDER 4/4) */
         CHECK(g_now() == GR_LSET, "29: BANK ORDER (%x)", g_now());
         lnp_pos = (uint8_t)(lnp_at(lnp_cur, lnp_spos) == 1 ? 2 : 1); frames(2);
         w = lnp_set.slot[lnp_pos];
         edit_preset();
         ui.msg_t = 0;
         fm1_ms += 600;
         lnp_knob_set(3, 1); frames(1); fm1_ms += 20; lnp_knob_set(3, 1); frames(1); fm1_ms += 20; lnp_knob_set(3, 1);
         frames(3);
         CHECK(lnp_cur == c && lnp_cue == LNP_NONE && NSV_ASKED(), "29: a fast turn: asked, not answered (%u, %s)",
               lnp_cur, MSG_NOW());
         fm1_ms += 500;
         lnp_knob_set(3, 1); frames(3);
         CHECK(lnp_cur == w && !NSV_ASKED(), "29: a detent after a rest: it goes (%u, want %u, %s)", lnp_cur, w,
               MSG_NOW()));

    /* 30. (2.2, QA S21-15 / NF-01) the cue's question (a clean cue, an edit after it, STOP: "NOT SAVED: AGAIN TO GO") is
     *     a no to a pedal that asks for no bank (TAP, LATCH, PUNCH, DR MUTE) and to a STAGE pad that asks for none (the
     *     SMK's TAP pad): the wheel after it asks again, the edit kept. A BANK+ pedal still answers it (that bank) */
#if BOARD_SMK37 && LNP_PADS
#define CQ_N 6u
#else
#define CQ_N 5u
#endif
    for (k = 0; k < CQ_N; k++)
        FORK(uint32_t c = lnp_cur, w, j;
             static const uint8_t PA[5] = {LNP_PA_TAP, LNP_PA_LATCH, LNP_PA_PUNCH, LNP_PA_MUTE, LNP_PA_SONGU};
#if BOARD_SMK37 && LNP_PADS
             if (k == 5u)
                 lnp_smk_play = 0, frames(3);            /* (the pads' STAGE mode) */
#endif
             track_select(0); frames(2);
             press(B_PLAY); fm1_ms += 1000; frames(5);
             fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
             w = lnp_cue;
             edit_preset();
             press(B_PLAY); frames(5);
             CHECK(!song.playing && w != LNP_NONE && lnp_cur == c && lnp_cue == LNP_NONE && NSV_ASKED(),
                   "30 %u: STOP: the cue's question (%u, %s)", k, lnp_cur, MSG_NOW());
             fm1_ms += 300;
             if (k < 5u) {
                 j = lnp_ped[PA[k]];
                 pedal(j, 127), fm1_ms += 100, pedal(j, 0);
             }
#if BOARD_SMK37 && LNP_PADS
             else {
                 CHECK(lnp_smk_stage == 1u, "30: the pads on STAGE (%u)", lnp_smk_stage);
                 smk__padq(LNP_SP_TAP, 100), frames(3), smk__padq(LNP_SP_TAP, 0), frames(3);
             }
#endif
             if (k == 4u) {
                 CHECK(lnp_cur == w && !NSV_ASKED(), "30 BANK+: the pedal for that bank answers (%u, want %u, %s)", lnp_cur,
                       w, MSG_NOW());
             } else {
                 CHECK(lnp_cur == c && !NSV_ASKED(), "30 %u: the question gone (%u, %s)", k, lnp_cur, MSG_NOW());
                 fm1_ms += 300; knob_now(EN_PRESET, 1); frames(3);
                 CHECK(lnp_cur == c && NSV_ASKED() && lnp_snd_edited(0), "30 %u: then the wheel asks again, the edit kept "
                       "(%u, %s)", k, lnp_cur, MSG_NOW());
             });

    /* 31. (2.2, QA NF-02) a MIDI note the unit plays (its channel routed to a track) is a no to NOT SAVED's question, as
     *     a key of its own: the wheel's question and the cue's; the wheel after it asks again */
#define MNOTE(ch, n, v) (midi_in_q[mi_w % MQ] = ((v) ? 0x09u : 0x08u) | (((v) ? 0x90u : 0x80u) | (ch)) << 8 | \
                         (uint32_t)(n) << 16 | (uint32_t)(v) << 24, mi_w++, frames(2))
    for (k = 0; k < 2u; k++)
        FORK(uint32_t c = lnp_cur, ch;
             if (song.g[G_ROUTE] >= 2)                   /* (IN = CH n: PLAY's channel) */
                 ch = (uint32_t)song.g[G_ROUTE] - 2u;
             else
                 for (ch = 0; ch < 16u && !midi_track(ch); ch++)
                     ;
             CHECK(ch < 16u && song.g[G_ROUTE] != 1, "31: a channel that plays (%u, route %d)", ch, song.g[G_ROUTE]);
             track_select(0); frames(2);
             if (k) {                                    /* (the cue's question) */
                 press(B_PLAY); fm1_ms += 1000; frames(5);
                 fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
                 edit_preset();
                 press(B_PLAY); frames(5);
             } else {
                 edit_preset();
                 fm1_ms += 600; knob_now(EN_PRESET, 1); frames(3);
             }
             CHECK(lnp_cur == c && NSV_ASKED(), "31 %u: asked (%u, %s)", k, lnp_cur, MSG_NOW());
             fm1_ms += 300;
             MNOTE(ch, 60, 100); MNOTE(ch, 60, 0);
             CHECK(lnp_cur == c && !NSV_ASKED(), "31 %u: a MIDI note: the question gone (%s)", k, MSG_NOW());
             fm1_ms += 300; knob_now(EN_PRESET, 1); frames(3);
             CHECK(lnp_cur == c && NSV_ASKED() && lnp_snd_edited(0), "31 %u: the wheel asks again, the edit kept (%u, %s)",
                   k, lnp_cur, MSG_NOW()));

#if BOARD_SMK37
    /* 28. (2.2, Auditor L3 of 2.1) a MIDI pedal's TAP leaves no id for the next frame: the SMK's own pedal jack asking
     *     NOT SAVED just after it is answered by its own second press (was: keyed to the MIDI pedal, a third press) */
#define JACK(dn) (fm1_in.pedal = (uint16_t)((dn) ? (lnp_smk_ped0 > 512u ? 0u : 1000u) : lnp_smk_ped0), fm1_ms += 30, \
                  frames(1), fm1_ms += 30, frames(1))
    FORK(uint32_t c = lnp_cur;
         CHECK(lnp_smk_ped_ok && !lnp_parts_on, "28: the jack read, the parts hidden");
         edit_preset(); stage();
         ui.msg_t = 0;
         fm1_ms += 600;
         lnp_mq[lnp_mq_w % LNP_MQ] = lnp_ped[LNP_PA_TAP] << 7 | 127u, lnp_mq_w++;
         frames(1);                                      /* (TAP: at the end of this frame's lnp_poll) */
         JACK(1);
         CHECK(lnp_cur == c && NSV_ASKED(), "28: the jack asks (%u, %s)", lnp_cur, MSG_NOW());
         JACK(0);
         lnp_mq[lnp_mq_w % LNP_MQ] = lnp_ped[LNP_PA_TAP] << 7, lnp_mq_w++;
         frames(2);
         fm1_ms += 300;
         JACK(1);
         CHECK(lnp_cur != c && !NSV_ASKED(), "28: its second press goes (%u, %s)", lnp_cur, MSG_NOW());
         JACK(0));
#endif

    if (fails)
        printf("lnp_nav21: %d failures\n", fails);
    else
        printf("lnp_nav21: ok (2.2: the lists BANK PRESETS BANKS ALL PRESETS BANK ORDER, SAVE on STAGE always BANK PRESETS, SAVE / HOME, the levels' knob: banks on STAGE, "
               "rows in the lists, nothing elsewhere; HOME back where a preset's or the drums' pages opened)\n");
    return fails != 0;
}
