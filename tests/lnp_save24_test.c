/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.4 (QA Web G-1): SAVE held while ALL PRESETS lets a preset be heard stores the bank as it was before, its
 * preset's edit still there, never the one heard; FM-1 and SMK-37, ASan + UBSan.
 *   W1 a factory preset edited in its place, W2 a USER preset, W3 nothing tried: as before,
 *   W4 a USER preset opened with EDIT from ALL PRESETS: SAVE held stores it alone, the bank as it was,
 *   W5 PUT IN BANK still puts in the one heard, W6 the filters hide the bank's row: every preset shown again, W7 a NEW preset: it alone, W8
 *   PUT IN BANK's places open: closed,
 *   W9 NOT SAVED asked before SHOW: < >, a pedal change no bank under it (UX K1) */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "editor_host.c"

#if BOARD_SMK37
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
static void hold(uint32_t b) { bdown(b); frames(90); bup(b); frames(3); }   /* (1.4 s: SAVE held) */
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

static int msg_is(const char *s) { return ui.msg_t && str_eq(ui.msg, s); }
static void all_presets(void) { lnp_open_graph(GR_BROWSE); lnp_stage = 0, ui.home = 0, ui.menu = 0; ui.force = 1; frames(4); ui.msg_t = 0; }
static void try_rows(int n) { uint32_t v = lnp_bsel; while (n-- > 0) v = lnp_bnext((int32_t)v, 1); lnp_bgo(v, 1); frames(4); }
static int mark(void) { fm1_ms += 400; frames(2); return lnp_dirty(); }   /* the header's red mark */
static uint32_t place(void) { return lnp_tsnd[song.sel % NPART]; }
static void same_place(const lnp_song_t *was, const char *w)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    uint32_t n = place();
    CHECK(s->snd[n].engine == was->snd[n].engine && s->snd[n].preset == was->snd[n].preset &&
              s->snd[n].user == was->snd[n].user, "%s: the place's preset stored as it was (%u/%u, was %u/%u)", w,
          s->snd[n].engine, s->snd[n].preset, was->snd[n].engine, was->snd[n].preset);
}

int main(void)
{
    harness_init();
    frames(10);
#if BOARD_SMK37
    frames(30);
    if (lnp_gd) {
        bdown(B_HOME); frames(1); bdown(B_SAVE); frames(2); bup(B_SAVE); bup(B_HOME); frames(4);
    }
#endif
    CHECK(lnp_cur != LNP_NONE, "a bank loaded");
    FORK(lnp_song_t was; int16_t d; uint32_t e, p;        /* W1 */
         stage(); track_select(0); frames(3);
         e = TSEL->eng_req, p = TSEL->preset, was = *lnp_song(lnp_cur);
         d = TSEL->p[P_DIST] = (int16_t)(TSEL->p[P_DIST] > 60 ? 20 : 90); frames(3);
         all_presets(); try_rows(2);
         CHECK(TSEL->eng_req != e || TSEL->preset != p, "W1: another preset heard");
         hold(B_SAVE);
         CHECK(msg_is("BANK SAVED"), "W1: BANK SAVED (%s)", ui.msg_t ? ui.msg : "");
         same_place(&was, "W1");
         CHECK(TSEL->eng_req == e && TSEL->preset == p && TSEL->p[P_DIST] == d, "W1: its preset and its edit play (%d)", TSEL->p[P_DIST]);
         CHECK(lnp_bsel == lnp_btv(), "W1: the list on its row");
         try_rows(3); press(B_HOME);
         CHECK(TSEL->eng_req == e && TSEL->preset == p && TSEL->p[P_DIST] == d, "W1: heard again, HOME: given back");
         lnp_load_now(lnp_cur); frames(5);
         CHECK(TSEL->eng_req == e && TSEL->preset == p, "W1: the bank loaded again: its preset"));
    FORK(lnp_song_t was; uint32_t k = lnp_ufree();        /* W2 */
         stage(); track_select(0); frames(3);
         TSEL->p[P_DIST] = (int16_t)(TSEL->p[P_DIST] > 60 ? 20 : 90); frames(3);
         open_family(FAM_EDIT); lnp_stage = 0, ui.home = 0; frames(3);
         hold(B_SAVE);
         was = *lnp_song(lnp_cur);
         CHECK(user_of(TSEL) == k, "W2: the place on a USER preset");
         all_presets(); try_rows(2);
         CHECK(user_of(TSEL) != k, "W2: another heard");
         hold(B_SAVE);
         CHECK(msg_is("BANK SAVED") && str_eq(lnp_mq2, "PREVIEW NOT IN THE BANK"), "W2: said (%s, %s)", ui.msg_t ? ui.msg : "", lnp_mq2);
         same_place(&was, "W2");
         CHECK(user_of(TSEL) == k && !lnp_unsaved(), "W2: the USER preset plays, nothing unsaved"));
    FORK(lnp_song_t was; uint32_t v; int16_t l;           /* W3 */
         stage(); track_select(0); frames(3); was = *lnp_song(lnp_cur);
         all_presets(); v = lnp_bsel;
         l = TSEL->p[P_LEVEL] = (int16_t)(TSEL->p[P_LEVEL] - 7);
         hold(B_SAVE);
         CHECK(msg_is("BANK SAVED") && !lnp_mq2[0] && lnp_bsel == v && TSEL->p[P_LEVEL] == l,
               "W3: nothing tried: BANK SAVED alone, its LEVEL kept (%s, %s, %d)", ui.msg_t ? ui.msg : "", lnp_mq2, TSEL->p[P_LEVEL]);
         same_place(&was, "W3"));
    FORK(lnp_song_t was; uint32_t k = lnp_ufree(), e, p; char nm[16]; int16_t d;   /* W4 */
         stage(); track_select(0); frames(3); e = TSEL->eng_req, p = TSEL->preset, was = *lnp_song(lnp_cur);
         CHECK(up_store(k, lnp_up_name(nm)) == 0, "W4: a USER preset");
         all_presets(); lnp_bgo(LNP_BO + k, 1); frames(4);
         CHECK(user_of(TSEL) == k, "W4: heard");
         lnp_brw_act(LA_EDIT); frames(3);
         CHECK(lnp_uedit == k + 1u, "W4: its EDIT pages");
         d = TSEL->p[P_DIST] = (int16_t)(TSEL->p[P_DIST] > 60 ? 21 : 91); frames(3);
         hold(B_SAVE);
         CHECK(ui.msg_t && !memcmp(ui.msg, "PRESET U", 8) && lnp_uedit == k + 1u, "W4: PRESET Unn SAVED (%s)", ui.msg_t ? ui.msg : "");
         CHECK(!lnp_snd_edited(0) && user_of(TSEL) == k && TSEL->p[P_DIST] == d, "W4: stored, still open");
         same_place(&was, "W4");
         hold(B_SAVE); same_place(&was, "W4, not edited");
         press(B_HOME); press(B_HOME); stage();
         CHECK(TSEL->eng_req == e && TSEL->preset == p && user_of(TSEL) >= UP_SLOTS, "W4: out: the bank's own preset plays"));
    FORK(uint32_t e, p, n;                                /* W5 */
         stage(); track_select(0); frames(3); all_presets(); try_rows(2);
         e = TSEL->eng_req, p = TSEL->preset;
         lnp_act = 0; press(B_SAVE); CHECK(lnp_pon_on(), "W5: PUT IN BANK's places");
         for (n = 0; n < LNP_SNDS && lnp_snd_kind(lnp_song(lnp_cur), n) == LNP_SND_PART; n++)
             ;
         lnp_pon_row = (uint8_t)n; frames(2); press(B_SAVE); frames(3);
         hold(B_SAVE);
         CHECK(lnp_song(lnp_cur)->snd[n].engine == e && lnp_song(lnp_cur)->snd[n].preset == p, "W5: put in place %u, SAVE held keeps it", n + 1u);
         CHECK(TSEL->eng_req == e && TSEL->preset == p, "W5: it plays"));
    FORK(lnp_song_t was; uint32_t e;                      /* W6 */
         stage(); track_select(0); frames(3); e = TSEL->eng_req; was = *lnp_song(lnp_cur);
         all_presets(); lnp_lib_eng = (uint8_t)((e + 1u) % NENGINES + 1u); while (ENG_HIDDEN(lnp_lib_eng - 1u)) lnp_lib_eng++;
         lnp_bgo(lnp_bnext(-1, 1), 1); frames(3);
         hold(B_SAVE); same_place(&was, "W6");
         CHECK(!lnp_lib_eng && lnp_bsel == lnp_btv(), "W6: its row shown"));
    FORK(lnp_song_t was; uint32_t k = lnp_ufree(), e, n;   /* W7 a NEW preset: on its EDIT, on its row */
         for (n = 0; n < 2u; n++) {
             stage(); track_select(0); frames(3); e = TSEL->eng_req; was = *lnp_song(lnp_cur);
             all_presets(); lnp_lib_eng = (uint8_t)(ENGI_TINE + 1u), lnp_btype = 2; lnp_bgo(0, 0); lnp_brw_act(LA_NEW); frames(3);
             CHECK(lnp_uedit && TSEL->eng_req == ENGI_TINE, "W7: NEW's EDIT");
             TSEL->p[P_DIST] = 77; frames(3);
             if (n) { press(B_HOME); CHECK(lnp_bnew && !lnp_bsel, "W7: its row, not saved"); }
             k = lnp_ufree(); hold(B_SAVE); frames(3);
             CHECK(up_used(k) && user_of(TSEL) == k && TSEL->p[P_DIST] == 77, "W7.%u: stored in USER (%s)", n, ui.msg_t ? ui.msg : "");
             same_place(&was, "W7");
             press(B_HOME); press(B_HOME); stage();
             CHECK(TSEL->eng_req == e && !lnp_unsaved() && !lnp_any_snd_edited(), "W7.%u: out: the bank's own plays, nothing NOT SAVED", n);   /*
                                                          * (2.5, QA Web G-2; 1.4.3 kept it on its row's SAVE) */
         });
    FORK(uint32_t k = lnp_ufree(); int16_t d;             /* W10 (2.5, QA Web) the USER preset of the place, edited from ALL PRESETS */
         stage(); track_select(0); frames(3); TSEL->p[P_DIST] = (int16_t)(TSEL->p[P_DIST] > 60 ? 20 : 90); frames(3);
         open_family(FAM_EDIT); lnp_stage = 0, ui.home = 0; frames(3); hold(B_SAVE);
         CHECK(user_of(TSEL) == k && !lnp_unsaved(), "W10: the place on a USER preset");
         all_presets(); lnp_bgo(LNP_BO + k, 1); frames(4); lnp_brw_act(LA_EDIT); frames(3);
         d = TSEL->p[P_DIST] = 55; frames(3); hold(B_SAVE); frames(3);
         press(B_HOME); press(B_HOME); stage();
         CHECK(user_of(TSEL) == k && TSEL->p[P_DIST] == d && !lnp_unsaved() && !lnp_any_snd_edited(), "W10: STAGE plays it as stored (%d)", TSEL->p[P_DIST]));
    FORK(lnp_song_t was; stage(); track_select(0); frames(3); was = *lnp_song(lnp_cur);   /* W8 over PUT IN BANK's places */
         all_presets(); try_rows(2); lnp_act = 0; press(B_SAVE); CHECK(lnp_pon_on(), "W8: PUT IN BANK");
         hold(B_SAVE); same_place(&was, "W8"); CHECK(!lnp_pon_on(), "W8: its places closed"));
    FORK(uint32_t c = lnp_cur, i, e;                      /* W9 (UX K1) NOT SAVED asked: no bank change under it */
         stage(); track_select(0); frames(3); e = TSEL->eng_req;
         song.g[G_SWING] = (int16_t)(song.g[G_SWING] == 60 ? 55 : 60); TSEL->p[P_LEVEL] = (int16_t)(TSEL->p[P_LEVEL] - 9); fm1_ms += 400; frames(3);
         lnp_home_mode(); frames(2);
         CHECK(lnp_ask, "W9: NOT SAVED asked");
         for (i = 0; i < 3u; i++) {
#if BOARD_SMK37
             fm1_in.buttons |= 1u << SMK_BTN_RIGHT; frames(3); fm1_in.buttons &= ~(1u << SMK_BTN_RIGHT); frames(6);
#else
             lnp_song_dir(1); frames(9);
#endif
         }
         for (i = 0; i < 3u; i++) { lnp_step(1); frames(4); }   /* (a pedal's BANK+) */
         CHECK(lnp_ask && lnp_cur == c && lnp_cue == LNP_NONE && TSEL->eng_req == e, "W9: < > and the pedal: still asked, the bank kept (%u, %u)", lnp_cur, c);
         press(B_HOME); frames(3);
         CHECK(!lnp_ask && lnp_cur == c && lnp_unsaved(), "W9: cancelled, the edit there");
         lnp_step(1); frames(4); CHECK(lnp_cur == c, "W9: then asked as ever"); lnp_step(1); frames(6);
         CHECK(lnp_cur != c, "W9: again: goes"));
    FORK(uint32_t r = lnp_pfx, c; int via;                /* 2.5, QA Web S-7: PUNCH's effect in Show: Show's, not kept */
         stage(); lnp_show_enter(); frames(3);
         for (via = 0; via < 2; via++) {
             c = (r + 3u) % PUNCH_NFX;
             if (via) lnp_rdv[3] = (uint8_t)(0x80u | (c * 128u + PUNCH_NFX - 1u) / PUNCH_NFX), frames(2); else lnp_stage_knob(3, 1), lnp_stage_knob(3, 1), lnp_stage_knob(3, 1);
             CHECK(lnp_pfx == c, "S-7: Show, way %d: another effect (%u, was %u)", via, lnp_pfx, r);
             lnp_step(1); frames(4);
             CHECK(lnp_show && lnp_pfx == c, "S-7: the next bank: kept (%u)", lnp_pfx);
             if (via) lnp_boot(), frames(5);              /* (powered on in Show) */
             CHECK(lnp_show && lnp_pfx == (via ? r : c), "S-7: still in Show (%d %u)", lnp_show, lnp_pfx);
             if (via) lnp_stage_knob(3, 1), frames(2);
             lnp_show_exit(); frames(3);
             CHECK(!lnp_show && lnp_pfx == r && lnp_setobj_xip && ((lnp_setobj_xip->set.rsv[2] >> 2) & 31u) == r,
                   "S-7: out: rehearsal's (%u, was %u)", lnp_pfx, r);
             lnp_show_enter(); frames(3);
         }
         lnp_show_exit(); frames(3);
         lnp_stage_knob(3, 1); CHECK(lnp_pfx != r && lnp_set_dirty, "S-7: rehearsal: kept with the set as before"));
    FORK(uint32_t c = lnp_cur;                 /* 2.5, QA Web S-8: listening is not editing: the red mark */
         stage(); track_select(0); frames(3); mark();
         CHECK(!mark(), "S-8: nothing edited: no mark");
         all_presets(); try_rows(2);
         CHECK(lnp_unsaved() && !mark(), "S-8: a preset heard: no mark (%d)", lnp_unsaved());
         press(B_HOME); stage(); CHECK(lnp_cur == c, "S-8: out"));
    FORK(int16_t d;                                       /* (edited before: the mark stays, HOME gives the edit back) */
         stage(); track_select(0); frames(3);
         d = TSEL->p[P_DIST] = (int16_t)(TSEL->p[P_DIST] > 60 ? 20 : 90); frames(3);
         CHECK(mark(), "S-8: edited: the mark");
         all_presets(); CHECK(mark(), "S-8: ALL PRESETS: still");
         try_rows(2); CHECK(mark(), "S-8: another heard: still");
         press(B_HOME); CHECK(mark() && TSEL->p[P_DIST] == d, "S-8: back, the edit there: the mark"));
    FORK(stage(); track_select(0); frames(3); all_presets();   /* QA S25-03 */
         TSEL->p[P_LEVEL] = (int16_t)(TSEL->p[P_LEVEL] - 9); frames(3); try_rows(2);
         CHECK(mark(), "S25-03: a level moved, another preset heard: the mark");
         hold(B_SAVE); CHECK(msg_is("BANK SAVED") && !mark(), "S25-03: SAVE held: none");
         try_rows(3); CHECK(!mark(), "S25-03: another heard: none");
         press(B_HOME); CHECK(!mark(), "S25-03: out: none"));
    FORK(stage(); track_select(0); frames(3);             /* (BPM saved by itself while a preset is heard: the mark goes) */
         song.g[G_BPM] = (int16_t)(song.g[G_BPM] + 3); lnp_hdr_touch();
         all_presets(); try_rows(2);
         CHECK(lnp_hdr_t0 && lnp_unsaved_said(), "S25-03: BPM moved: the mark");
         fm1_ms += 2000; frames(6);
         CHECK(!lnp_hdr_t0 && !mark(), "S25-03: BPM, saved by itself: no mark"));
    FORK(stage(); track_select(0); frames(3); all_presets(); try_rows(2);   /* (put in the bank: an edit) */
         CHECK(!mark(), "S-8: heard: no mark");
         hold(B_SAVE); try_rows(3); CHECK(!mark(), "S-8: stored, another heard: no mark");
         lnp_bun_take(); CHECK(mark(), "S-8: kept in the bank: the mark"));
    printf("lnp_save24: %s (%s)\n", fails ? "FAILED" : "ok", BOARD_SMK37 ? "SMK-37" : "FM-1");
    return fails != 0;
}
