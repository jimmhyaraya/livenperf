/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.3 (UX bateria-propuesta-2.3, the coordinator's answers): the drums' branch on the real firmware (the
 * editor's harness, the FM-1; -DBOARD_SMK37=1 the SMK-37's panel through the same roles), each case in its own process:
 *   D1  GROOVE's KNOB 1 loads at once: OFF, KEYS, the 30 grooves, the same list as DRUMS 3/5's KNOB 2; the scene's drums,
 *       the steps, the drums' mute; GROOVE shows the bank's (Jim: OFF shown as OFF, not a stale ROCK)
 *   D2  the GRID shows the bank's groove, "GRV 1/30 ROCK"; OFF / KEYS: no grid, what to do, 240 px, its knobs nothing
 *   D3  the GRID edited: "ROCK  EDITED"; SAVE held: into the first free USER, the bank on it, "GRV USER 1 + BANK SAVED";
 *       a USER edited: itself; none free: "NO FREE USER GROOVE" (2.3.1: the bank not saved either), the edit kept; not edited: as ever
 *   D4  the groove changed with the GRID edited (GROOVE's KNOB 1, DRUMS 3/5's KNOB 2): NOT SAVED: AGAIN TO GO, the
 *       turn that asked never answers, a detent after a rest does
 *   D5  GROOVE's KNOB 4: none, STORE, CLEAR (no ENTER, no LOAD); none: SAVE says HOLD SAVE TO SAVE; STORE into KNOB 2's
 *       USER, CLEAR it (SAVE twice)
 *   D6  HOME from the four pages back where the drums were opened: STAGE, a list, a preset's page (and from it where it
 *       would have gone), DRUMS 3/5 (SAVE); SEQ inside never changes it; not known: STAGE, never DRUMS 3/5
 *   D7  SEQ inside: GROOVE, GRID, KIT, DRUM, GROOVE
 *   D8  the texts: GROOVE k/4, no GROOVES, the help EDIT IT, THEN HOLD SAVE; a bank loaded again: its groove as stored */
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
static int ink_at(const char *s, int32_t x0, int32_t y0, uint16_t c)   /* this text's ink on the screen there */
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
static void drums_to(uint32_t ix)                    /* the bank's drums: 0 OFF, 1 KEYS, 1 + g (as loaded, cut) */
{
    lnp_scn[0].drum = (uint8_t)(ix ? (ix - 1u) << 1 | 1u : 0u);
    lnp_scene_apply(0, 1);
    frames(2);
}
static uint32_t steps_on(void)                       /* the drum steps' hits */
{
    uint32_t i, l, n = 0;
    for (i = 0; i < NSTEP; i++)
        for (l = 0; l < DRUM_LANES; l++)
            n += dstep_has(&TDRUM->dstep[i], l) != 0;
    return n;
}
static void grid_edit(void)                          /* on the GRID: the hit under the cursor turned over (KNOB 3) */
{
    knob(EN_K3, dstep_has(&TDRUM->dstep[drum_cursor], drum_lane) ? -1 : 1);
}
static char tt[32];
static const char *grid_title(void) { lnp_grid_title(tt); return tt; }
static int msg_is(const char *m) { return ui.msg_t && !strcmp(ui.msg, m); }
static void users_clear(void)
{
    uint32_t s;
    for (s = 0; s < LNP_UGR; s++)
        if (lnp_ugr(s))
            lnp_ugr_save(s, 1);
}

int main(void)
{
    uint32_t i;
    harness_init();
    frames(10);
#if BOARD_SMK37
    frames(30);
    if (lnp_gd) {
        bdown(B_HOME); frames(1); bdown(B_SAVE); frames(2); bup(B_SAVE); bup(B_HOME); frames(4);
    }
#endif
    if (lnp_cur == LNP_NONE || lnp_set.n < 2u) {
        for (i = 1; lnp_set.n < 2u && i < 4u; i++)
            if (!lnp_used(i))
                lnp_put(i, 1), lnp_set_add(i);
        lnp_set_save();
    }
    if (lnp_cur == LNP_NONE)
        lnp_load_now(lnp_set.slot[0]);
    users_clear();
    frames(5);
    stage();
    CHECK(lnp_cur != LNP_NONE && !lnp_parts_on, "a bank loaded, the parts hidden");
    drums_to(2);
    CHECK(lnp_drum_grv() == 1u && !lnp_grv_edited() && steps_on(), "the bank on ROCK, its steps, nothing edited");

    /* D1 */
    FORK(drums_to(0); lnp_grv_sel = 1; stage(); press(B_SEQ);
         CHECK(g_now() == GR_LGRV && !strcmp(col_val(0, 0), "OFF") && lnp_grv_sel == 0u,
               "D1: the bank OFF: GROOVE shows OFF, not a ROCK of before (%s, %u)", col_val(0, 0), lnp_grv_sel);
         CHECK(TDRUM->p[P_MUTE] && !steps_on(), "D1: OFF: the drums muted, no steps");
         knob(EN_K1, 1);
         CHECK(lnp_scn[0].drum == 1u && !TDRUM->p[P_MUTE] && !strcmp(col_val(0, 0), "KEYS") && lnp_set_dirty,
               "D1: KNOB 1: KEYS, in the bank at once, the drums on (%u, %s)", lnp_scn[0].drum, col_val(0, 0));
         knob(EN_K1, 1);
         CHECK(lnp_scn_groove(&lnp_scn[0]) == 1u && lnp_groove_now == 1u && steps_on() && !TDRUM->p[P_MUTE] &&
               TDRUM->seq_active && !strcmp(col_val(0, 0), "1") && !strcmp(col_val(0, 2), "/30"),
               "D1: KNOB 1: ROCK loaded, heard (%u, %s%s)", lnp_scn[0].drum, col_val(0, 0), col_val(0, 2));
         knob(EN_K1, 3);
         CHECK(lnp_scn_groove(&lnp_scn[0]) == 4u && lnp_groove_now == 4u && lnp_grv_sel == 4u, "D1: three on: BALAD");
         knob(EN_K1, -40);
         CHECK(lnp_scn[0].drum == 0u && TDRUM->p[P_MUTE] && !steps_on(), "D1: back to OFF: muted, emptied");
         knob(EN_K1, 40);
         CHECK(lnp_drum_ix() == LNP_NGALL + 1u, "D1: the list's end: USER 8 (%u)", lnp_drum_ix()));
    FORK(lnp_open_graph(GR_LSCN2); frames(2);              /* D1: one list, DRUMS 3/5's KNOB 2 the same */
         knob(EN_K2, 2);
         CHECK(lnp_drum_grv() == 3u && lnp_groove_now == 3u, "D1: DRUMS 3/5 KNOB 2: POP loaded (%u)", lnp_drum_grv());
         knob(EN_K2, -3);
         CHECK(lnp_drum_ix() == 1u && !steps_on(), "D1: DRUMS 3/5 KNOB 2: KEYS");
         press(B_SAVE);
         CHECK(g_now() == GR_LGRV && !strcmp(col_val(0, 0), "KEYS"), "D1: DRUMS 3/5 > SAVE: GROOVE on KEYS (%s)", col_val(0, 0)));

    /* D2 */
    FORK(stage(); press(B_SEQ); press(B_SEQ);
         CHECK(on_drum_page() && !drum_page && !strcmp(grid_title(), "GRV 1/30 ROCK"), "D2: GRID: %s", grid_title());
         drums_to(0); stage(); press(B_SEQ); press(B_SEQ); ui.force = 1; frames(2);
         CHECK(on_drum_page() && !drum_page && !strcmp(grid_title(), "GRV --") && ink_at("DRUMS OFF", 12, Y_GRAPH + 40, C_DIM) &&
               ink_at(lnp_bw("KNOB 1 ON GROOVE: PICK ONE"), 12, Y_GRAPH + 58, C_DIM), "D2: OFF: no grid, what to do");
         knob(EN_K3, 1); knob(EN_K2, 3); knob(EN_K3, 1);
         CHECK(!steps_on() && msg_is("DRUMS OFF"), "D2: OFF: the GRID's knobs nothing (%u)", steps_on());
         drums_to(1); stage(); press(B_SEQ); press(B_SEQ); ui.force = 1; frames(2);
         CHECK(ink_at("KEYS: NO GROOVE PLAYS", 12, Y_GRAPH + 40, C_DIM), "D2: KEYS: said what it is");
         CHECK(!lnp_grid_shown(), "D2: KEYS: REC records no grid"));
    {   /* D2: every new line fits 240 px from where it is drawn */
        static const char *const T[] = {"DRUMS OFF", "KEYS: NO GROOVE PLAYS", "KNOB 1 ON GROOVE: PICK ONE",
                                        "EDIT IT, THEN HOLD SAVE", "EMPTY: SEQ OPENS GRID,", "BALAD  EDITED",
                                        "GRV 30/30 USER 8", "USER 8  EDITED", "SHUFL  EDITED"};
        for (i = 0; i < sizeof T / sizeof T[0]; i++)
            CHECK(14 + text_w(&FONT_S, lnp_bw(T[i])) <= 238, "D2: \"%s\" fits (%d px)", lnp_bw(T[i]),
                  (int)text_w(&FONT_S, lnp_bw(T[i])));
        CHECK(text_w(&FONT_S, "GRV USER 1 + BANK SAVED") <= 236 && strlen("GRV USER 1 + BANK SAVED") < sizeof ui.msg,
              "D3: the message fits its bar");
    }

    /* D3 */
    FORK(stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         CHECK(lnp_grv_edited() && !strcmp(grid_title(), "ROCK  EDITED"), "D3: edited: %s", grid_title());
         hold(B_SAVE);
         CHECK(msg_is("GRV USER 1 + BANK SAVED"), "D3: SAVE held: %s", ui.msg_t ? ui.msg : "");
         CHECK(lnp_ugr(0) && lnp_drum_grv() == LNP_NGROOVE + 1u && !lnp_grv_edited() && !lnp_unsaved() && on_drum_page(),
               "D3: into USER 1, the bank on it, nothing edited, the GRID still (%u)", lnp_drum_grv());
         CHECK(!strcmp(grid_title(), "GRV 23/30 U1 ROCK"), "D3: %s", grid_title());   /* (2.4, UX: its origin; was "USER 1") */
         lnp_set_save(); lnp_load_now(lnp_cur); frames(3);
         CHECK(lnp_drum_grv() == LNP_NGROOVE + 1u && !lnp_grv_edited() && steps_on(), "D3: the bank again: on USER 1");
         stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         CHECK(!strcmp(grid_title(), "U1 ROCK  EDITED"), "D3: %s", grid_title());   /* (2.4; was "USER 1  EDITED") */
         hold(B_SAVE);
         CHECK(msg_is("GRV USER 1 + BANK SAVED") && !lnp_ugr(1) && lnp_drum_grv() == LNP_NGROOVE + 1u && !lnp_grv_edited(),
               "D3: a USER edited: itself (%s)", ui.msg_t ? ui.msg : "");
         {   /* (2.4, UX "U1 ROCK") its origin kept, in the setlist object, read again at power-on; none after CLEAR */
             char b[12];
             CHECK(lnp_ugo[0] == 1u, "D3: USER 1 from ROCK (%u)", lnp_ugo[0]);
             lnp_set_save(); lnp_ugo[0] = 0; lnp_setobj_find();
             lnp_groove_long(LNP_NGROOVE + 1u, b, 9u);
             CHECK(lnp_ugo[0] == 1u && !strcmp(b, "U1 ROCK"), "D3: read again: %s", b);
             CHECK(lnp_bk_set_ok(lnp_setobj_xip, lnp_setobj_len), "D3: the setlist object a backup takes");
             lnp_groove_long(LNP_NGROOVE + 1u, b, 7u);
             lnp_ugo[0] = 4u;                          /* (BALAD: cut to 7 letters, the U1 kept) */
             lnp_groove_long(LNP_NGROOVE + 1u, b, 7u);
             CHECK(!strcmp(b, "U1 BALA"), "D3: cut: %s", b);
             lnp_ugo[0] = 1u;
             CHECK(lnp_ugr_save(0, 1) == 0 && lnp_ugo[0] == 0u, "D3: CLEAR: no origin (%u)", lnp_ugo[0]);
             lnp_groove_long(LNP_NGROOVE + 1u, b, 9u);
             CHECK(!strcmp(b, "USER 1"), "D3: cleared: %s", b);
         });
    FORK(for (i = 0; i < LNP_UGR; i++) lnp_ugr_save(i, 0);   /* D3: none free */
         drums_to(2); stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         hold(B_SAVE);
         CHECK(msg_is("NO FREE USER GROOVE") && lnp_drum_grv() == 1u && lnp_grv_edited() && lnp_unsaved(),
               "D3: no USER free: said, ROCK edited still (unsaved: 2.3, V23-01; 2.3.1: the bank not saved) (%s)", ui.msg_t ? ui.msg : ""));
    FORK(drums_to(2); stage(); press(B_SEQ); press(B_SEQ); grid_edit();   /* (2.3, QA: SHOW entered, the GRID edited) */
         press(B_HOME);
         CHECK(lnp_stage, "V23-01 SHOW: STAGE");
         bdown(B_HOME); frames(200); bup(B_HOME); frames(3);   /* (2.4: not saved by itself while a button is held) */
         CHECK(lnp_ask && !lnp_show && lnp_grv_edited(), "V23-01 SHOW: HOME held asks first, the edit kept (ask %u show %u)",
               lnp_ask, lnp_show);
         press(B_GLO);
         CHECK(lnp_show && !lnp_grv_edited() && !lnp_unsaved(), "V23-01 SHOW: GLO saves it (a USER groove), then SHOW (%s)",
               ui.msg_t ? ui.msg : ""));
    FORK(for (i = 0; i < LNP_UGR; i++) lnp_ugr_save(i, 0);   /* (V23-01 SHOW: no USER free, the GRID not saved by itself) */
         drums_to(2); stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         press(B_HOME);
         bdown(B_HOME); frames(200); bup(B_HOME); frames(3);
         CHECK(lnp_ask && !lnp_show && lnp_grv_edited(), "V23-01 SHOW: HOME held asks first, the edit kept (ask %u show %u)",
               lnp_ask, lnp_show);
         press(B_EDIT);
         CHECK(lnp_show && !lnp_grv_edited(), "V23-01 SHOW: EDIT puts the saved one back, then SHOW (%s)",
               ui.msg_t ? ui.msg : ""));
    FORK(for (i = 0; i < LNP_UGR; i++) lnp_ugr_save(i, 0);   /* (2.4: no USER free, else saved by itself in 1.5 s) */
         drums_to(2); stage(); press(B_SEQ); press(B_SEQ); grid_edit();   /* (2.3, QA VIBE V23-01) */
         CHECK(lnp_grv_edited() && lnp_unsaved(), "V23-01: the GRID edited: the bank unsaved");
         press(B_HOME); { uint32_t b0 = lnp_cur; fm1_ms += 1000; knob_now(EN_PRESET, lnp_at(lnp_cur, lnp_spos) > 0 ? -1 : 1);
         CHECK(lnp_cur == b0 && ui.msg_t && strstr(ui.msg, "NOT SAVED") && lnp_grv_edited(),
               "V23-01: the next bank asks, the edit kept (%s)", ui.msg); });
    FORK(stage(); press(B_SEQ); press(B_SEQ);           /* D3: not edited: as ever */
         hold(B_SAVE);
         CHECK(msg_is("BANK SAVED") && !lnp_ugr(0) && lnp_drum_grv() == 1u, "D3: not edited: %s", ui.msg_t ? ui.msg : ""));
    FORK(stage(); press(B_SEQ); grid_edit();             /* (GROOVE: knob 3 nothing; the GRID's edit, GROOVE says it) */
         press(B_SEQ); grid_edit(); press(B_SEQ); press(B_SEQ); press(B_SEQ);
         CHECK(g_now() == GR_LGRV && lnp_grv_edited(), "D3: GROOVE after the GRID edited");
         ui.force = 1; frames(2);
         CHECK(ink_at("ROCK  EDITED", 14, Y_GRAPH + 2, C_HI), "D3: GROOVE's title ROCK  EDITED");
         hold(B_SAVE);                                   /* (SAVE held on GROOVE too, no action run, no page change) */
         CHECK(g_now() == GR_LGRV && msg_is("GRV USER 1 + BANK SAVED") && lnp_ugr(0) && !lnp_grv_edited(),
               "D3: GROOVE, SAVE held: %s", ui.msg_t ? ui.msg : "");
         knob(EN_K1, -1);
         CHECK(lnp_drum_grv() == LNP_NGROOVE && !msg_is("NOT SAVED: AGAIN TO GO"), "D3: stored: KNOB 1 goes at once"));

    /* 2.4 (Jim: one rule, the GRID saved by itself as SONG / NAME): stopped, 5 s untouched (Auditor M5; was 1.5 s) */
    FORK(stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         fm1_ms += 700; frames(2);
         CHECK(lnp_grv_edited() && !lnp_ugr(0), "2.4: 0.7 s after the edit: not yet");
         drum_cursor = (uint8_t)((drum_cursor + 1u) % 16u); grid_edit(); fm1_ms += 700; frames(2);
         CHECK(lnp_grv_edited() && !lnp_ugr(0), "2.4: edited again: 5 s again");
         fm1_ms += 3700; frames(2);
         CHECK(lnp_grv_edited() && !lnp_ugr(0), "2.4: 5.1 s after the first edit, 4.4 s after the last: not yet");
         fm1_ms += 1000; frames(3);
         CHECK(!lnp_grv_edited() && lnp_ugr(0) && lnp_drum_grv() == LNP_NGROOVE + 1u && msg_is("AUTO SAVED: GRV USER 1"),
               "2.4: saved by itself into USER 1 (%s)", ui.msg_t ? ui.msg : "");
         fm1_ms += 2000; frames(3);
         CHECK(!lnp_set_dirty && !lnp_unsaved(), "2.4: the set saved by itself, the bank saved");
         lnp_load_now(lnp_cur); frames(3);
         CHECK(lnp_drum_grv() == LNP_NGROOVE + 1u && !lnp_grv_edited() && steps_on(), "2.4: loaded again: on USER 1 (%u)",
               lnp_drum_grv());
         press(B_SEQ); press(B_SEQ);
         grid_edit(); fm1_ms += 5100; frames(3); fm1_ms += 100; frames(3);
         CHECK(!lnp_grv_edited() && !lnp_ugr(1) && lnp_drum_grv() == LNP_NGROOVE + 1u, "2.4: its own USER: itself"));
    FORK(stage(); press(B_SEQ); press(B_SEQ); grid_edit();   /* 2.4, QA G-1: the set written with the USER, before AUTO SAVED */
         fm1_ms += 5100; frames(3);
         CHECK(msg_is("AUTO SAVED: GRV USER 1") && !lnp_set_dirty && ui.msg_t > UI_MSG_T,
               "QA G-1: AUTO SAVED said with the set already written, 2.5 s (%d %u)", lnp_set_dirty, (unsigned)ui.msg_t);
         drums_to(1u + 5u); press(B_SEQ); press(B_SEQ);   /* (QA M-3, the coordinator: another factory groove tried: */
         grid_edit(); fm1_ms += 5100; frames(3); fm1_ms += 100; frames(3);   /* its own USER again, not a new one) */
         CHECK(!lnp_grv_edited() && lnp_drum_grv() == LNP_NGROOVE + 1u && !lnp_ugr(1) && msg_is("AUTO SAVED: GRV USER 1"),
               "QA M-3: the bank's own USER 1 again (%u, U2 %d, %s)", lnp_drum_grv(), lnp_ugr(1) != 0, ui.msg_t ? ui.msg : ""));
    FORK(stage(); lnp_parts_on = 1;                     /* 2.4, Auditor B-P: PARTS ON, part 2's autosave never takes */
         lnp_scn[1] = lnp_scn[0]; lnp_scn[1].used = LNP_SCN_USED; lnp_scene = 0; drums_to(1u + 3u);   /* part 1's USER */
         press(B_SEQ); press(B_SEQ); grid_edit(); fm1_ms += 5100; frames(3); fm1_ms += 2000; frames(3);
         uint32_t h1 = lnp_drum_hash();
         press(B_HOME); frames(3); stage();
         lnp_scn[1].drum = (uint8_t)(5u << 1 | 1u); lnp_scene = 1; lnp_scene_apply(1, 1); frames(2);
         press(B_SEQ); press(B_SEQ); grid_edit();
         fm1_ms += 5100; frames(3); fm1_ms += 2000; frames(3);
         lnp_scene = 0; lnp_scene_apply(0, 1); frames(2);
         CHECK(lnp_scn_groove(&lnp_scn[1]) != lnp_scn_groove(&lnp_scn[0]) || lnp_drum_hash() == h1,
               "Auditor B-P: part 1 keeps its groove (%u %u)", lnp_scn_groove(&lnp_scn[0]), lnp_scn_groove(&lnp_scn[1])));
    FORK(stage(); press(B_SEQ); press(B_SEQ); grid_edit();   /* 2.4, QA G-3: autosaved, then kept by SAVE held: never */
         fm1_ms += 5100; frames(3);                      /* taken again by the autosave */
         CHECK(msg_is("AUTO SAVED: GRV USER 1"), "QA G-3: autosaved into USER 1 (%s)", ui.msg_t ? ui.msg : "");
         hold(B_SAVE); frames(3);
         drums_to(1u + 5u); press(B_SEQ); press(B_SEQ);
         grid_edit(); fm1_ms += 5100; frames(3); fm1_ms += 100; frames(3);
         CHECK(!lnp_grv_edited() && lnp_drum_grv() == LNP_NGROOVE + 2u && lnp_ugr(0) && lnp_ugr(1) &&
               msg_is("AUTO SAVED: GRV USER 2"),
               "QA G-3: kept by SAVE held: a new USER 2, USER 1 kept (%u, %s)", lnp_drum_grv(), ui.msg_t ? ui.msg : "");
         drums_to(1u + 3u); press(B_SEQ); press(B_SEQ);  /* (another factory groove: the draft USER 2 again) */
         grid_edit(); fm1_ms += 5100; frames(3); fm1_ms += 100; frames(3);
         CHECK(lnp_drum_grv() == LNP_NGROOVE + 2u && !lnp_ugr(2), "QA G-3: the bank's own USER 2 again (%u)", lnp_drum_grv());
                                                         /* (QA M-7: USER 2 edited in place: the player's) */
         drum_cursor = (uint8_t)((drum_cursor + 3u) % 16u); grid_edit(); fm1_ms += 5100; frames(3); fm1_ms += 100; frames(3);
         CHECK(lnp_drum_grv() == LNP_NGROOVE + 2u && !lnp_ugw[1], "QA M-7: edited in place, no draft (%u)", lnp_ugw[1]);
         drums_to(1u + 4u); press(B_SEQ); press(B_SEQ);
         grid_edit(); fm1_ms += 5100; frames(3); fm1_ms += 100; frames(3);
         CHECK(lnp_drum_grv() == LNP_NGROOVE + 3u, "QA M-7: then a new USER 3 (%u)", lnp_drum_grv()));
#define DRAFT stage(); press(B_SEQ); press(B_SEQ); grid_edit(); fm1_ms += 5100; frames(3); fm1_ms += 2000; frames(3); \
        CHECK(lnp_ugw[0] == lnp_cur + 1u && lnp_ugh[0] == lnp_ugr_hash(0), "QA G-4: the draft (%u)", lnp_ugw[0])
#define NEXT(w) drums_to(1u + 5u); press(B_SEQ); press(B_SEQ); grid_edit(); fm1_ms += 5100; frames(3); fm1_ms += 100; \
        frames(3); CHECK(lnp_drum_grv() == LNP_NGROOVE + 2u && lnp_ugr(0), w ": USER 1 kept, USER 2 (%u)", lnp_drum_grv())
    FORK(DRAFT; CHECK(!lnp_grv_store(0), "stored"); NEXT("QA G-4a: STORE by hand"));
    FORK(DRAFT; CHECK(!lnp_ugr_save(0, 1) && !lnp_ugw[0], "cleared"); CHECK(!lnp_ugr_save(0, 0), "stored");
         NEXT("QA G-4b: CLEAR, STORE"));
    FORK(DRAFT; lnp_ugh[0] ^= 1u; NEXT("QA G-4d: changed by an older version"));
    FORK(DRAFT; lnp_ugw[0] = 20u; CHECK(!lnp_put(lnp_cur, 1) && !lnp_ugw[0], "QA G-4c: another bank's draft, this bank "
         "saved on it: kept"));
    FORK(DRAFT; lnp_ugw[0] = 20u; CHECK(!lnp_put(19u, 0) && !lnp_ugw[0], "QA M-8: its bank erased: no draft"));
    FORK(DRAFT; lnp_ugw[0] = 20u; drums_to(1u + 5u); CHECK(!lnp_put(19u, 1) && !lnp_ugw[0], "QA M-8: stored over"));
    FORK(stage(); press(B_SEQ); press(B_SEQ); grid_edit();   /* 2.4, QA M-6: whose USER it is kept in the set: power off */
         fm1_ms += 5100; frames(3); fm1_ms += 2000; frames(3);
         CHECK(!lnp_set_dirty && lnp_ugw[0] == lnp_cur + 1u, "QA M-6: USER 1 the bank's, the set written (%u)",
               (unsigned)lnp_ugw[0]);
         lnp_ugw[0] = 0, lnp_ugh[0] = 0; lnp_setobj_find(); lnp_load_now(lnp_cur); frames(3);
         CHECK(lnp_ugw[0] == lnp_cur + 1u, "QA M-6: read again from the set (%u)", (unsigned)lnp_ugw[0]);
         drums_to(1u + 5u); press(B_SEQ); press(B_SEQ);
         grid_edit(); fm1_ms += 5100; frames(3); fm1_ms += 100; frames(3);
         CHECK(lnp_drum_grv() == LNP_NGROOVE + 1u && !lnp_ugr(1), "QA M-6: after power off: USER 1 again (%u)",
               lnp_drum_grv()));
    FORK(stage(); press(B_SEQ); press(B_SEQ); grid_edit();   /* 2.4: playing: not written, at the stop */
         song.playing = 1;
         fm1_ms += 5100; frames(3); fm1_ms += 200; frames(3);
         CHECK(lnp_grv_edited() && !lnp_ugr(0), "2.4: playing: not saved");
         song.playing = 0;
         fm1_ms += 200; frames(3);
         CHECK(!lnp_grv_edited() && lnp_ugr(0), "2.4: stopped: saved"));
    FORK(for (i = 0; i < LNP_UGR; i++) lnp_ugr_save(i, 0);   /* 2.4: no USER free: NOT SAVED as ever */
         drums_to(2); stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         fm1_ms += 5100; frames(3); fm1_ms += 200; frames(3);
         CHECK(lnp_grv_edited() && lnp_unsaved() && lnp_drum_grv() == 1u && msg_is("NO FREE USER GROOVE"),
               "2.4: no USER free: left NOT SAVED, said (QA M-3)"));
    FORK(stage(); press(B_SEQ); press(B_SEQ); grid_edit();   /* 2.4: SHOW never writes */
         lnp_show = 1; fm1_ms += 5100; frames(3); fm1_ms += 200; frames(3);
         CHECK(lnp_grv_edited() && !lnp_ugr(0), "2.4: SHOW: not saved"); lnp_show = 0);

    FORK(lnp_asoff = 1;                                 /* 2.4, Jim: GLO > SETUP AUTOSAVE OFF: SAVE held only, NOT SAVED */
         stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         fm1_ms += 5100; frames(3); fm1_ms += 200; frames(3);
         CHECK(lnp_grv_edited() && lnp_unsaved() && !lnp_ugr(0), "2.4 OFF: the GRID not saved by itself");
         hold(B_SAVE);
         CHECK(msg_is("GRV USER 1 + BANK SAVED") && !lnp_grv_edited() && !lnp_unsaved(), "2.4 OFF: SAVE held (%s)",
               ui.msg_t ? ui.msg : "");
         song.g[G_BPM] += 7; lnp_hdr_touch();
         fm1_ms += 3000; frames(3); fm1_ms += 200; frames(3);
         CHECK(!lnp_hdr_t0 && lnp_unsaved() && lnp_song(lnp_cur)->bpm != song.g[G_BPM], "2.4 OFF: BPM NOT SAVED, not written");
         CHECK(lnp_nsv_lost(), "2.4 OFF: a bank change asks for the BPM (QA G-2)");
         hold(B_SAVE);
         CHECK(!lnp_unsaved() && lnp_song(lnp_cur)->bpm == song.g[G_BPM], "2.4 OFF: SAVE held writes the BPM"));
    FORK(stage(); song.g[G_BPM] += 7; lnp_hdr_touch();   /* 2.4 ON: the BPM saved by itself, AUTO SAVED */
         fm1_ms += 1600; frames(3);
         CHECK(msg_is("AUTO SAVED") && !lnp_unsaved() && lnp_song(lnp_cur)->bpm == song.g[G_BPM], "2.4 ON: AUTO SAVED (%s)",
               ui.msg_t ? ui.msg : ""));
    {   /* GLO > SETUP: AUTOSAVE, KNOB 2, kept with the set (rmt[54] bit 5) */
        uint8_t r[56];
        lnp_asoff = 1; lnp_rmt_put(r);
        CHECK((r[54] & LNP_RMT_NOAS) != 0, "2.4: AUTOSAVE OFF kept in rmt[54] bit 5");
        lnp_asoff = 0; lnp_rmt_put(r);
        CHECK(!(r[54] & LNP_RMT_NOAS), "2.4: AUTOSAVE ON: bit 5 clear");
        CHECK(text_w(&FONT_S, "AUTO SAVED: GRV USER 1") <= 236 && strlen("AUTO SAVED: GRV USER 1") < sizeof ui.msg,
              "2.4: the message fits its bar");
    }

    /* D4 */
    FORK(for (i = 0; i < LNP_UGR; i++) lnp_ugr_save(i, 0);   /* (2.4: no USER free: D4 asks) */
         stage(); press(B_SEQ); press(B_SEQ); grid_edit(); press(B_SEQ); press(B_SEQ); press(B_SEQ);
         CHECK(g_now() == GR_LGRV, "D4: GROOVE");
         fm1_ms += 1000; knob_now(EN_K1, 1);
         CHECK(msg_is("NOT SAVED: AGAIN TO GO") && lnp_drum_grv() == 1u && lnp_grv_edited(), "D4: asked, ROCK kept");
         fm1_ms += 100; knob_now(EN_K1, 1); fm1_ms += 100; knob_now(EN_K1, 1);
         CHECK(lnp_drum_grv() == 1u && lnp_grv_edited(), "D4: the turn that asked: no answer");
         fm1_ms += 600; knob_now(EN_K1, 1); frames(2);
         CHECK(lnp_drum_grv() == 2u && !lnp_grv_edited() && !msg_is("NOT SAVED: AGAIN TO GO"), "D4: again: ROCK 2 (%u)",
               lnp_drum_grv()));
    FORK(for (i = 0; i < LNP_UGR; i++) lnp_ugr_save(i, 0);   /* (2.4: no USER free: D4 asks) */
         stage(); press(B_SEQ); press(B_SEQ); grid_edit(); press(B_SEQ); press(B_SEQ); press(B_SEQ);
         fm1_ms += 1000; knob_now(EN_K1, 1);
         CHECK(msg_is("NOT SAVED: AGAIN TO GO"), "D4: asked");
         fm1_ms += 4000; knob_now(EN_K1, 1);         /* (2.3.1: the question's window 3.5 s, was 2 s) */
         CHECK(lnp_drum_grv() == 1u && msg_is("NOT SAVED: AGAIN TO GO"), "D4: after the 3.5 s: asked again"));
    FORK(for (i = 0; i < LNP_UGR; i++) lnp_ugr_save(i, 0);   /* (2.4: no USER free: D4 asks) */
         stage(); press(B_SEQ); press(B_SEQ); grid_edit(); lnp_open_graph(GR_LSCN2); frames(2);
         fm1_ms += 1000; knob_now(EN_K2, 1);
         CHECK(msg_is("NOT SAVED: AGAIN TO GO") && lnp_drum_grv() == 1u, "D4: DRUMS 3/5's KNOB 2 asks too");
         fm1_ms += 600; knob_now(EN_K2, 1); frames(2);
         CHECK(lnp_drum_grv() == 2u, "D4: DRUMS 3/5, again: ROCK 2"));
    FORK(stage(); press(B_SEQ); knob(EN_K1, 1);         /* D4: not edited: no question */
         CHECK(lnp_drum_grv() == 2u && !msg_is("NOT SAVED: AGAIN TO GO"), "D4: not edited, no question"));

    FORK(for (i = 0; i < LNP_UGR; i++) lnp_ugr_save(i, 0);   /* 2.4, QA N-1: no USER free, CLEAR one: the autosave tried again */
         stage(); press(B_SEQ); press(B_SEQ); grid_edit(); fm1_ms += 5100; frames(3);
         CHECK(lnp_grv_edited() && lnp_ga_x, "QA N-1: not saved (%s)", ui.msg_t ? ui.msg : "");
         stage(); press(B_SEQ); knob(EN_K2, 2); knob(EN_K4, 2);
         CHECK(!strcmp(col_val(3, 0), "CLEAR") && !strcmp(col_val(1, 0), "3"), "QA N-1: CLEAR of USER 3");
         press(B_SAVE); press(B_SAVE);
         CHECK(!lnp_ugr(2) && lnp_grv_edited(), "QA N-1: cleared, the GRID's edit still there (%s)", ui.msg);
         fm1_ms += 5100; frames(3); fm1_ms += 100; frames(3);
         CHECK(!lnp_grv_edited() && lnp_ugr(2) && lnp_drum_grv() == LNP_NGROOVE + 3u, "QA N-1: then saved by itself, USER 3 "
               "(%u, %s)", lnp_drum_grv(), ui.msg_t ? ui.msg : ""));
    FORK(uint32_t a = lnp_cur, b;                       /* 2.5, QA Web S-3: the bank that names the USER cleared, erased */
         for (b = 0; b < LNP_SONGS && (b == a || !lnp_used(b)); b++) ;
         for (i = 0; i < LNP_UGR; i++) lnp_ugr_save(i, 0);
         lnp_load_now(b); frames(3); drums_to(1u + LNP_NGROOVE + 3u); stage(); hold(B_SAVE);
         lnp_load_now(a); frames(3);
         stage(); press(B_SEQ); knob(EN_K2, 2); knob(EN_K4, 2); press(B_SAVE); press(B_SAVE);
         CHECK(!lnp_ugr(2) && lnp_ugr_in(2, LNP_NONE), "S-3: USER 3 cleared, bank %u names it (%s)", b + 1u, ui.msg);
         stage(); press(B_SEQ); press(B_SEQ); grid_edit(); fm1_ms += 5100; frames(3);
         CHECK(lnp_grv_edited() && lnp_ga_x, "S-3: not saved (%s)", ui.msg_t ? ui.msg : "");
         lnp_slot = (uint8_t)b; lnp_knob_lib(2, 1); lnp_knob_lib(2, 1);
         CHECK(!lnp_used(b) && lnp_cur == a, "S-3: the other bank erased (%s)", ui.msg_t ? ui.msg : "");
         fm1_ms += 5100; frames(3); fm1_ms += 100; frames(3);
         CHECK(!lnp_grv_edited() && lnp_ugr(2), "S-3: then saved by itself (%s)", ui.msg_t ? ui.msg : ""));
    FORK(int32_t y; int sh;                             /* 2.5, QA Web S-9: no groove: DRUMS OFF, MUTED the player's alone */
         for (sh = 0; sh < 2; sh++) {
             lnp_show = (uint8_t)sh; y = LNP_SYM->drum + 2;
             drums_to(1); lnp_drums_mute(0); stage(); stage();
             CHECK(ink_at("DRUMS", 31 - text_w(&FONT_S, "DRUMS") / 2, y, RGB(255, 60, 60)), "S-9: show %d: on: DRUMS, red", sh);
             lnp_drums_mute(1); stage(); stage();
             CHECK(ink_at("MUTED", 31 - text_w(&FONT_S, "MUTED") / 2, y, C_GRAY), "S-9: show %d: muted: MUTED", sh);
             drums_to(0); stage(); stage();
             CHECK(ink_at("DRUMS", 31 - text_w(&FONT_S, "DRUMS") / 2, y, C_GRAY) && ink_at("OFF", 68, y, C_DIM),
                   "S-9: show %d: no groove: DRUMS OFF, gray", sh);
             if (!sh) continue;                         /* (UX: SEQ in Show turns them on: played on the keys, not kept) */
             lnp_drums_mute_toggle(); stage(); stage();
             CHECK(ink_at("DRUMS", 31 - text_w(&FONT_S, "DRUMS") / 2, y, RGB(255, 60, 60)) && ink_at("KEYS", 68, y, C_HI) &&
                       !(lnp_scn[0].drum & 1u), "S-9: Show, turned on: DRUMS KEYS, red");
             lnp_drums_mute_toggle(); stage(); stage();
             CHECK(ink_at("OFF", 68, y, C_DIM), "S-9: Show, off again: DRUMS OFF");
             lnp_drums_mute_toggle(); lnp_show_exit(); frames(3); stage(); stage();
             CHECK(ink_at("OFF", 68, LNP_SYM->drum + 2, C_DIM), "S-9: out of Show: OFF");
         });
    FORK(uint32_t us, h;                                /* 2.5, QA Web S-5: STORE: the bank on its USER in the flash */
         stage(); press(B_SEQ); knob(EN_K2, 2); knob(EN_K4, 1);
         lnp_act_run = 1, lnp_knob_grv(2, 1), lnp_act_run = 0;                            /* (STORE itself: no frame after, the power cut) */
         CHECK(msg_is("STORED IN USER 3") && !lnp_set_dirty, "S-5: STORE (%s)", ui.msg);
         h = lnp_ugr_hash(2);
         lnp_boot(); frames(5);
         CHECK(lnp_drum_grv() == LNP_NGROOVE + 3u && lnp_ugr_hash(2) == h, "S-5: powered on: the bank on USER 3 (%u)", lnp_drum_grv());
         for (us = 0; us < LNP_UGR; us++)
             CHECK((lnp_ugr(us) != 0) == (us == 2u), "S-5: USER %u", us + 1u));
    FORK(uint32_t a = lnp_cur, b;                       /* 2.4, QA N-2: CLEAR of a USER other banks play says how many */
         for (b = 0; b < LNP_SONGS && (b == a || !lnp_used(b)); b++) ;
         lnp_ugr_save(2, 0);
         lnp_load_now(b); frames(3); drums_to(1u + LNP_NGROOVE + 3u); stage(); hold(B_SAVE);
         CHECK(lnp_ugr_in(2, a) == 1u, "QA N-2: another bank on USER 3 (%u)", lnp_ugr_in(2, a));
         lnp_load_now(a); frames(3);
         stage(); press(B_SEQ); knob(EN_K2, 2); knob(EN_K4, 2); press(B_SAVE);
         CHECK(lnp_ugr(2) && ui.arm && msg_is("AGAIN: CLEAR, 1 BANK"), "QA N-2: asked, the bank said (%s)", ui.msg);
         knob(EN_K2, -1); knob(EN_K2, 1);               /* (another control: a no) */
         CHECK(lnp_ugr(2) && !ui.arm, "QA N-2: a knob: no");
         press(B_SAVE);
         CHECK(lnp_ugr(2) && msg_is("AGAIN: CLEAR, 1 BANK"), "QA N-2: asked again (%s)", ui.msg);
         press(B_SAVE);
         CHECK(!lnp_ugr(2) && msg_is("GROOVE CLEARED"), "QA N-2: SAVE again: cleared (%s)", ui.msg));
    FORK(uint32_t a = lnp_cur, b, k, h;                  /* 2.5, QA Web S-1, S-2: STORE into a USER other banks play, or
                                                          * one cleared they still name: asked, how many; a no writes nothing */
         for (b = 0; b < LNP_SONGS && (b == a || !lnp_used(b)); b++) ;
         lnp_ugr_save(2, 0);
         lnp_load_now(b); frames(3); drums_to(1u + LNP_NGROOVE + 3u); stage(); hold(B_SAVE);
         lnp_load_now(a); frames(3);
         for (k = 0; k < 2u; k++) {
             if (k) lnp_ugr_save(2, 1);
             CHECK((lnp_ugr(2) != 0) == !k, "S-%u: USER 3", k + 1u);
             h = lnp_ugr_hash(2);
             stage(); press(B_SEQ); knob(EN_K2, -7); knob(EN_K2, 2); knob(EN_K4, -2); knob(EN_K4, 1); press(B_SAVE);
             CHECK(ui.arm && msg_is(k ? "AGAIN: STORE, 2 BANKS" : "AGAIN: STORE, 1 BANK") && lnp_ugr_hash(2) == h, "S-%u: asked, the bank said (%s)", k + 1u, ui.msg);
             press(B_SAVE);
             CHECK(lnp_ugr(2) && msg_is("STORED IN USER 3"), "S-%u: SAVE again: stored (%s)", k + 1u, ui.msg);
         });

    /* D5 */
    FORK(stage(); press(B_SEQ);
         CHECK(!strcmp(col_val(3, 0), ""), "D5: KNOB 4: no action first (%s)", col_val(3, 0));
         press(B_SAVE);
         CHECK(g_now() == GR_LGRV && msg_is(BOARD_SMK37 ? "HOLD PARA TO SAVE" : "HOLD SAVE TO SAVE"),
               "D5: SAVE tapped: %s", ui.msg_t ? ui.msg : "");
         {
             static const int32_t ST[] = {1, 1, 1, -2, 1};   /* (2.3, QA MU-04: the list stops at CLEAR, no wrap) */
             char seen[64] = "";
             for (i = 0; i < 5u; i++) {
                 knob(EN_K4, ST[i]);
                 strcat(seen, col_val(3, 0)), strcat(seen, "|");
             }
             CHECK(!strcmp(seen, "STORE|CLEAR|CLEAR||STORE|"), "D5: KNOB 4: %s", seen);
         }
         CHECK(!strcmp(col_val(1, 1), "USER") && !strcmp(col_val(1, 0), "1"), "D5: STORE: USER 1 (%s %s)",
               col_val(1, 1), col_val(1, 0));
         knob(EN_K2, 2);
         CHECK(!strcmp(col_val(1, 0), "3"), "D5: KNOB 2: USER 3");
         CHECK((!strcmp(col_val(1, 2), "FREE") || !strcmp(col_val(1, 2), "FULL")) &&
               text_w(&FONT_S, "8") + 3u + text_w(&FONT_S, "FULL") <= 54u && text_w(&FONT_S, "USER") <= 54u - LABEL_X,
               "D5: USER n FULL / FREE, whole (UX 2.3: was USER F)");
         press(B_SAVE);
         CHECK(lnp_ugr(2) && lnp_drum_grv() == LNP_NGROOVE + 3u && msg_is("STORED IN USER 3"), "D5: STORE: %s",
               ui.msg_t ? ui.msg : "");
         knob(EN_K4, 1); knob(EN_K2, -1); knob(EN_K2, 1);   /* (STORE into a full USER: SAVE twice) */
         press(B_SAVE);
         CHECK(ui.arm && strstr(ui.msg, "AGAIN: STORE USER 3"), "D5: STORE onto USER 3: asked (%s)", ui.msg);
         press(B_SAVE);
         CHECK(msg_is("STORED IN USER 3"), "D5: SAVE again: stored (%s)", ui.msg);
         knob(EN_K4, 2);
         CHECK(!strcmp(col_val(3, 0), "CLEAR") && !strcmp(col_val(1, 0), "3"), "D5: CLEAR of USER 3");
         press(B_SAVE);
         CHECK(lnp_ugr(2) && ui.arm && strstr(ui.msg, "AGAIN: CLEAR USER 3"), "D5: CLEAR: asked first (%s)", ui.msg);
         press(B_SAVE);
         CHECK(!lnp_ugr(2) && !steps_on() && msg_is("GROOVE CLEARED"), "D5: CLEAR: SAVE again, gone, the bank's steps too"));
    FORK(stage(); press(B_SEQ);                      /* (2.3, Auditor B2) STORE, CLEAR playing: not written, said */
         knob(EN_K4, 1);
         song.playing = 1;
         press(B_SAVE);
         CHECK(!lnp_ugr(0) && !ui.arm && msg_is("STOP TO STORE"), "B2: STORE playing: refused (%s)", ui.msg);
         song.playing = 0;
         knob(EN_K4, -2); knob(EN_K4, 1);                /* (an action chosen expires: chosen again) */
         CHECK(!strcmp(col_val(3, 0), "STORE"), "B2: STORE again (%s)", col_val(3, 0));
         press(B_SAVE);
         CHECK(lnp_ugr(0) && msg_is("STORED IN USER 1"), "B2: STORE stopped: stored (%s)", ui.msg);
         knob(EN_K4, -2); knob(EN_K4, 2);
         CHECK(!strcmp(col_val(3, 0), "CLEAR"), "B2: CLEAR (%s)", col_val(3, 0));
         song.playing = 1;
         press(B_SAVE);
         CHECK(lnp_ugr(0) && !ui.arm && msg_is("STOP TO CLEAR"), "B2: CLEAR playing: refused (%s)", ui.msg);
         song.playing = 0);
    FORK(const lnp_acts_t *t; stage(); press(B_SEQ); t = lnp_acts();
         for (i = 0; t && i < t->n; i++)
             CHECK((t->a[i] >> 3) != LA_ENTER && (t->a[i] >> 3) != LA_LOAD, "D5: no ENTER, no LOAD (%u)", i));

    {   /* (2.3, QA VIBE V23-05) GLO > SEQ once or more, HOME: back on GLO */
        uint32_t nseq;
        for (nseq = 1; nseq <= 3u; nseq++)
            FORK(uint8_t pg, k; stage(); press(B_GLO); pg = ui.page;
                 CHECK(cur_page()->fam == FAM_GLO, "V23-05: GLO");
                 for (k = 0; k < nseq; k++)
                     press(B_SEQ);
                 press(B_HOME);
                 CHECK(!lnp_stage && ui.page == pg, "V23-05: GLO > SEQ x%u > HOME: GLO (stage %d, %x, %s)", nseq, lnp_stage,
                       g_now(), PAGES[ui.page].title));
    }
    {   /* (2.6.3, UX) FX from GRID, KIT and DRUM: the drums' effects, not the sound's; HOME back on that page,
         * STAGE and the sound on the keys again; from a sound's page, the sound's as ever */
        uint32_t nseq;
        for (nseq = 2; nseq <= 4u; nseq++)
            FORK(uint32_t k, g, dp, was; int16_t sp[P_NALL], dp0[P_NALL]; stage(); was = song.sel;
                 for (k = 0; k < nseq; k++)
                     press(B_SEQ);
                 g = g_now(); dp = drum_page;
                 memcpy(sp, trk[was].p, sizeof sp); memcpy(dp0, TDRUM->p, sizeof dp0);
                 press(B_FX); frames(30);
                 CHECK(cur_page()->fam == FAM_FX && is_drum(TSEL) && page_for_drum(cur_page()), "FX from the drums' page %u: theirs (%s, track %u)", nseq, cur_page()->title, song.sel);
                 knob(EN_K1, 9); frames(4);
                 CHECK(!memcmp(sp, trk[was].p, sizeof sp), "drums' page %u, FX: the sound untouched", nseq);
                 CHECK(TDRUM->p[P_TFLT] != dp0[P_TFLT], "drums' page %u, FX: the drums' FILTER turned", nseq);
                 press(B_HOME); frames(4);
                 CHECK(g_now() == g && (g == GR_LGRV || drum_page == dp), "FX, HOME: back on the drums' page %u (%x)", nseq, g_now());
                 press(B_HOME); frames(4);
                 CHECK(lnp_stage && song.sel == was, "and HOME: STAGE, the keys on the sound (%u, %u)", song.sel, was));
        FORK(uint32_t was; stage(); was = song.sel; press(B_SEQ); press(B_SEQ); press(B_FX); press(B_ENV); frames(4);
             CHECK(song.sel == was && cur_page()->fam == FAM_ENV, "GRID > FX > ENV: the sound's (%u)", song.sel));
        FORK(uint32_t was; stage(); was = song.sel; press(B_EDIT); press(B_FX); frames(4);
             CHECK(song.sel == was && cur_page()->fam == FAM_FX && cur_page()->id[0] == P_DIST, "EDIT > FX: the sound's"));
    }
    /* (2.3, QA VIBE V23-04, UX) a preset's page opened from the drums: HOME back on the drums, then where they go */
    FORK(stage(); press(B_SEQ); press(B_SEQ); press(B_SEQ);
         CHECK(on_drum_page() && drum_page == 1u, "V23-04: STAGE > SEQ x3: KIT");
         press(B_ENV);
         CHECK(!on_drum_page() && cur_page()->fam == FAM_ENV, "V23-04: KIT > ENV");
         press(B_HOME);
         CHECK(on_drum_page() && drum_page == 1u, "V23-04: ENV, HOME: KIT (%x)", g_now());
         press(B_HOME);
         CHECK(lnp_stage, "V23-04: KIT, HOME: STAGE"));
    FORK(stage(); press(B_SAVE); knob(EN_PRESET, 1); press(B_SEQ);
         CHECK(g_now() == GR_LGRV, "V23-04: BANKS > SEQ: GROOVE");
         press(B_EDIT); press(B_FX);
         CHECK(cur_page()->fam == FAM_FX, "V23-04: GROOVE > EDIT > FX");
         press(B_HOME);
         CHECK(cur_page()->fam == FAM_EDIT, "V23-04: FX, HOME: EDIT");
         press(B_HOME);
         CHECK(g_now() == GR_LGRV, "V23-04: EDIT, HOME: GROOVE (%x)", g_now());
         press(B_HOME);
         CHECK(g_now() == GR_LLIB, "V23-04: GROOVE, HOME: BANKS (%x)", g_now()));
    /* D6: HOME's four origins, and none */
    FORK(stage(); press(B_SEQ); press(B_SEQ); press(B_SEQ);
         CHECK(on_drum_page() && drum_page == 1u, "D6: STAGE > SEQ x3: KIT");
         press(B_HOME);
         CHECK(lnp_stage, "D6: KIT, HOME: STAGE"));
    FORK(stage(); press(B_SAVE); knob(EN_PRESET, 1);
         CHECK(g_now() == GR_LLIB, "D6: BANKS (%x)", g_now());
         press(B_SEQ); press(B_SEQ); press(B_SEQ); press(B_SEQ);
         CHECK(on_drum_page() && drum_page == 2u, "D6: BANKS > SEQ x4: DRUM");
         press(B_HOME);
         CHECK(g_now() == GR_LLIB, "D6: DRUM, HOME: BANKS (%x)", g_now()));
    FORK(uint8_t pg; stage(); press(B_EDIT); pg = ui.page;
         CHECK(!lnp_stage && cur_page()->fam == FAM_EDIT, "D6: STAGE > EDIT");
         press(B_SEQ); press(B_SEQ); press(B_SEQ);
         CHECK(on_drum_page() && drum_page == 1u, "D6: EDIT > SEQ x3: KIT");
         press(B_HOME);
         CHECK(!lnp_stage && ui.page == pg && cur_page()->fam == FAM_EDIT && !is_drum(TSEL),
               "D6: KIT, HOME: EDIT, on the sound (%x, %s)", g_now(), PAGES[ui.page].title);
         press(B_HOME);
         CHECK(lnp_stage, "D6: EDIT, HOME: STAGE, as it would have"));
    FORK(uint8_t pg; stage(); press(B_SAVE); knob(EN_PRESET, 1); press(B_SAVE);   /* (BANKS > SAVE: the bank's pages) */
         lnp_open_graph(GR_LSCN2); frames(2); pg = ui.page;
         press(B_SAVE);
         CHECK(g_now() == GR_LGRV, "D6: DRUMS 3/5 > SAVE: GROOVE");
         press(B_SEQ);
         CHECK(on_drum_page() && !drum_page, "D6: SEQ: GRID");
         press(B_HOME);
         CHECK(ui.page == pg && g_now() == GR_LSCN2, "D6: GRID, HOME: DRUMS 3/5 (%x)", g_now()));
    FORK(stage(); press(B_SEQ); press(B_SEQ); lnp_ret = 0; lnp_from_stg = 0;
         press(B_HOME);
         CHECK(lnp_stage && g_now() != GR_LSCN2, "D6: no way back known: STAGE, not DRUMS 3/5 (%x)", g_now()));
    FORK(lnp_open_graph(GR_LSCN2); frames(2); press(B_SEQ); press(B_SEQ);
         press(B_HOME);
         CHECK(g_now() == GR_LSCN2, "D6: DRUMS 3/5 > SEQ: HOME back there (%x)", g_now()));

    /* D7 */
    FORK(static const char *const W[5] = {"GROOVE", "GRID", "KIT", "DRUM", "GROOVE"};
         stage(); press(B_SEQ);
         for (i = 0; i < 5u; i++) {
             CHECK(foot_is(W[i], i % 4u + 1u, 4u), "D7: SEQ %u: %s %u/%u (%s)", i, lnp_view.title, lnp_view.k, lnp_view.n, W[i]);
             CHECK(!strcmp(lnp_view.sound, "BANK DRUMS"), "the footer: BANK DRUMS (%s)", lnp_view.sound);
             if (i < 4u)
                 press(B_SEQ);
         }
         press(B_HOME);
         CHECK(lnp_stage, "D7: the walk round, HOME: STAGE still"));

    /* D8 */
    FORK(drums_to(LNP_NGROOVE + 2u); stage(); press(B_SEQ);   /* (USER 1 empty: the help) */
         CHECK(lnp_drum_grv() == LNP_NGROOVE + 1u && !steps_on(), "D8: an empty USER");
         ui.force = 1; frames(2);
         CHECK(ink_at(lnp_bw("EDIT IT, THEN HOLD SAVE"), 14, Y_GRAPH + 48, C_DIM), "D8: the help");
         CHECK(!strcmp(lnp_sv_screen(), "GROOVE"), "D8: STATE's SCREEN GROOVE (%s)", lnp_sv_screen()));
    FORK(stage(); press(B_SEQ); press(B_SEQ); grid_edit();   /* a bank loaded again: as stored */
         CHECK(lnp_grv_edited(), "the GRID edited");
         lnp_load_now(lnp_cur); frames(3);
         CHECK(!lnp_grv_edited() && lnp_drum_grv() == 1u, "a bank loaded again: its ROCK as stored"));

    /* K1-K5 (UX's annex, the coordinator): KIT 3/4 and DRUM 4/4 */
    FORK(char t[32]; stage(); press(B_SEQ); press(B_SEQ); press(B_SEQ);
         CHECK(on_drum_page() && drum_page == 1u, "K1: KIT");
         snprintf(t, sizeof t, "KIT %s", DRUM_KIT_NAMES[drum_kit()]);
         ui.force = 1; frames(2);
         CHECK(ink_at(t, 12, Y_GRAPH + 1, C_HI) && 12 + text_w(&FONT_S, t) <= 238, "K1: KIT's title \"%s\"", t);
         press(B_SEQ); drum_lane = 0; ui.force = 1; frames(2);
         lnp_lane_up(t, 0); snprintf(t + strlen(t), sizeof t - strlen(t), " - %s", DRUM_KIT_NAMES[drum_kit()]);
         CHECK(drum_page == 2u && ink_at(t, 12, Y_GRAPH + 1, C_HI), "K2: DRUM's title \"%s\"", t);
         CHECK(ink_at("TUNE, DECAY: THIS BANK", 12, Y_GRAPH + 106, C_DIM), "K3 B: DRUM says TUNE, DECAY are the bank's"));   /* (2.4; was THIS KIT) */
    {   /* K1 / K2: every kit's and drum's title fits */
        char t[32];
        uint32_t k, l, w = 0;
        for (k = 0; k < DRUM_KITS; k++)
            for (l = 0; l < DRUM_LANES; l++) {
                snprintf(t, sizeof t, k < DRUM_UKT ? "KIT %s" : "%s WWWWWWWW", DRUM_KIT_NAMES[k]);
                w = text_w(&FONT_S, t) > w ? text_w(&FONT_S, t) : w;
                lnp_lane_up(t, l); snprintf(t + strlen(t), sizeof t - strlen(t), " - %s", DRUM_KIT_NAMES[k]);
                w = text_w(&FONT_S, t) > w ? text_w(&FONT_S, t) : w;
            }
        CHECK(12 + w <= 238, "K1 / K2: the widest title fits (%u px)", w);
    }
    FORK(int16_t lv; stage(); press(B_SEQ); press(B_SEQ); press(B_SEQ); press(B_SEQ);   /* K4 */
         CHECK(drum_page == 2u && !strcmp(col_val(3, 0), ""), "K4: DRUM's KNOB 4: no action first (%s)", col_val(3, 0));
         drum_lane = 0; drum_tune[0] = 3; drum_dec[0] = -2; drum_tune[5] = 2; lv = song.g[G_DRLVL];
         press(B_SAVE);
         CHECK(drum_tune[0] == 3 && msg_is(BOARD_SMK37 ? "HOLD PARA TO SAVE" : "HOLD SAVE TO SAVE"), "K4: none: %s", ui.msg);
         knob(EN_K4, 1);
         CHECK(!strcmp(col_val(3, 0), "RESET") && song.g[G_DRLVL] == lv, "K4: KNOB 4 RESET, not LEVEL (%s)", col_val(3, 0));
         press(B_SAVE);
         CHECK(ui.arm && drum_tune[0] == 3 && strstr(ui.msg, "RESET KICK"), "K4: RESET asked (%s)", ui.msg);
         press(B_SAVE);
         CHECK(!drum_tune[0] && !drum_dec[0] && drum_tune[5] == 2 && !strcmp(col_val(3, 0), ""), "K4: KICK reset, the others kept");
         knob(EN_K4, 2);
         CHECK(!strcmp(col_val(3, 0), "RST ALL"), "K4: RESET ALL (%s)", col_val(3, 0));
         press(B_SAVE); press(B_SAVE);
         CHECK(!drum_tune[5], "K4: all 16 reset"));
    FORK(uint32_t c; for (c = 0; c < 4u; c++) FORK(stage(); press(B_SEQ); press(B_SEQ); press(B_SEQ);   /* K5 */
         CHECK(!lnp_unsaved(), "K5: the bank saved");
         knob(EN_K1 + c, c ? 5 : 1);
         CHECK(lnp_unsaved(), "K5: KIT's KNOB %u: the bank NOT SAVED", c + 1u);
         press(B_HOME); CHECK(lnp_stage, "K5: HOME: STAGE"); { uint32_t b0 = lnp_cur; fm1_ms += 1000; knob_now(EN_PRESET, lnp_at(lnp_cur, lnp_spos) > 0 ? -1 : 1);
         CHECK(lnp_cur == b0 && ui.msg_t && strstr(ui.msg, "NOT SAVED"), "K5: KNOB %u, the next bank: asked (%s)", c + 1u, ui.msg); }));
    FORK(uint32_t b0 = lnp_cur, b1, i2, k0; frames(2); k0 = drum_kit();   /* (2.4, Jim: TUNE / DECAY the bank's; 2.3 the kit's) */
         for (i2 = 0; i2 < lnp_set.n && lnp_set.slot[i2] == b0; i2++)
             ;
         b1 = i2 < lnp_set.n ? lnp_set.slot[i2] : b0;
         CHECK(b1 != b0 && !lnp_unsaved(), "T: two banks, the first saved");
         drum_tune[3] = 4; drum_dec[3] = -1; frames(2);
         CHECK(lnp_dtw_tuned(k0) && lnp_unsaved(), "T: TUNE moved: the bank's, NOT SAVED (%d)", lnp_unsaved());
         stage(); hold(B_SAVE); frames(2);
         CHECK(!lnp_unsaved() && lnp_dtw_row, "T: SAVE held: kept with the bank (row %u)", lnp_dtw_row);
         lnp_load_now(b1); frames(3);
         CHECK(!drum_tune[3] && !drum_dec[3], "T: another bank: none of the first's (%d %d)", drum_tune[3], drum_dec[3]);
         TDRUM->p[P_E0] = (int16_t)k0; frames(2);      /* (the same kit, tuned another way) */
         drum_tune[3] = -2; frames(2);
         stage(); hold(B_SAVE); frames(2);
         CHECK(!lnp_unsaved() && drum_tune[3] == -2, "T: the second bank, same kit, its own -2 saved");
         lnp_load_now(b0); frames(3);
         CHECK(drum_kit() == k0 && drum_tune[3] == 4 && drum_dec[3] == -1, "T: the first bank again: its 4 / -1 (%d %d)",
               drum_tune[3], drum_dec[3]);
         drum_tune[3] = 6; frames(2);                  /* (an edit not saved: gone with the bank, the stored one back) */
         CHECK(lnp_unsaved(), "T: edited again: NOT SAVED");
         lnp_load_now(b1); frames(3);
         CHECK(drum_tune[3] == -2, "T: the second: -2 (%d)", drum_tune[3]);
         lnp_load_now(b0); frames(3);
         CHECK(drum_tune[3] == 4, "T: the first, its edit not saved: 4 as stored (%d)", drum_tune[3]);
         TDRUM->p[P_E0] = (int16_t)(k0 + 1u); frames(2);
         CHECK(!drum_tune[3] && !lnp_dtw_tuned(k0 + 1u), "T: another kit in the bank: its drums as the kit has them");
         TDRUM->p[P_E0] = (int16_t)k0; frames(2);
         CHECK(drum_tune[3] == 4, "T: its kit again: 4"));

    printf("lnp_drum23: %s (D1-D8, HOME's origins, SEQ round, %s)\n", fails ? "FAILED" : "ok",
           BOARD_SMK37 ? "SMK-37" : "FM-1");
    return fails ? 1 : 0;
}
