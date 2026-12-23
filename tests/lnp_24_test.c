/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.4 (Jim 2026-12-21: one 2.4, the list), FM-1 and SMK-37, ASan + UBSan.
 *   A1 QA B-1: SAVE held's other answers (GLO SAVES ITSELF, STOP TO SAVE) kept while SAVE is down, their whole time
 *      from the release
 *   A2 QA B-1: STORE USER 1 IN 2 BANKS kept while held: still a question at the release, its whole time; SAVE tapped
 *      then stores
 *   A3 QA B-2: another message said while SAVE is down (a knob): not kept, its own time
 *   A4 QA B-3: a STAGE knob turned during EMPTY GRID NOT SAVED: the notice stays, the knob turned
 *   A5 QA B-5: every USER groove full, the GRID emptied: SAVE held saves the bank (NO DRUM HITS), GLO / SAVE enters SHOW
 *   A6 the SMK's PARA (SAVE) on ALL PRESETS' row, KNOB 4 PUT IN: PUT IN BANK's places open (QA L231-5: seen by the
 *      page's title, which stays; the places are drawn over the list)
 *   A7 SMK: GLO > MIDI 2 > BEND (1..12) is the pitch wheel's range too (was 2 fixed)
 *   A8 SMK: GLO > SETUP's WHEELS (the wheels alone); in CONTROL the receiver's SysEx 09 runs it
 *   A10 CC 120 on the drums' own channel (OTHER, IN = CH n): their ringing hits cut (Jim's list for 2.4)
 *   A11 CC 121 RESET ALL CONTROLLERS on PLAY's channel: the bend, the sustain, the pressure back
 *   A13 SMK: BANKS' pads on GRID / KIT / DRUM keep the page (QA M-1 on fed7bd05)
 *   A12 QA 12: a KNOB 4 question that ran out: a SAVE within 2 s does not run the first action (LOAD)
 *   A9 SMK: BUTTON MAP > KNOBS REL/ABS (the controller's knobs, a DAW's), kept with the setlist (rmt[54] bit 4); a backup
 *      with bits 3 (2.0.1 STOP > NOTE) and 4 taken
 *   2.5 (backlog-despues-2.4): B5 SHOW with only a preset edited: said once, HOME held again enters; B6 the tempo's
 *      autosave failed: said, NOT SAVED; B7 the GRID's autosave waits for the editor's transfer; B8 TIMED OUT not on
 *      another page; B9 CC 22 / 23 (hidden PART- / PART+) free for another action or a remote control; B10 SMK: a short
 *      travel says so, not its rest; B20 a settings backup with a bad panel map taken; B22 leaving a bank, its header
 *      saved on its own tuning
 */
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
#define MIDI3(st, ch, a, b) (midi_in_q[mi_w % MQ] = ((st) >> 4) | ((st) | (ch)) << 8 | (uint32_t)(a) << 16 | \
                             (uint32_t)(b) << 24, mi_w++, frames(1))
static uint32_t drums_ringing(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NDRUM; i++)
        n += drums.v[i].active != 0;
    return n;
}
static void users_clear(void)
{
    uint32_t s;
    for (s = 0; s < LNP_UGR; s++)
        if (lnp_ugr(s))
            lnp_ugr_save(s, 1);
}

static void to_edit(void)                            /* the selected track's EDIT 1 (a preset's own page) */
{
    lnp_stage = 0, ui.home = 0, ui.menu = 0;
    track_select(0);
    open_family(FAM_EDIT);
    frames(3);
    ui.msg_t = 0;
}
static void edit_e0(void) { static int d = 5; knob(EN_K1, d); d = -d; }   /* (back and forth: never at its end) */
static uint32_t place0(void) { return lnp_tsnd[0]; }
static void msg_next(void) { ui.msg_t = 1; frames(2); }   /* (the first message gone by itself: the second) */

int main(void)
{
    harness_init();
    frames(10);
#if BOARD_SMK37
    frames(30);
    if (lnp_gd) {                                         /* (the SMK's first power-on guide: closed) */
        bdown(B_HOME); frames(1); bdown(B_SAVE); frames(2); bup(B_SAVE); bup(B_HOME); frames(4);
    }
#endif
    CHECK(lnp_cur != LNP_NONE, "a bank loaded");

    FORK(uint32_t f;                                      /* A1 GLO */
         stage(); press(B_GLO); frames(3); ui.msg_t = 0;
         CHECK(lnp_in_glo(), "A1: GLO open");
         bdown(B_SAVE); frames(300);                      /* (6 s held) */
         CHECK(msg_is("GLO SAVES ITSELF"), "A1: 6 s held: GLO SAVES ITSELF still shown (%s)", ui.msg_t ? ui.msg : "");
         bup(B_SAVE); frames(2);
         CHECK(msg_is("GLO SAVES ITSELF") && ui.msg_t + 3u >= UI_MSG_T, "A1: released: its whole time (%u)", ui.msg_t);
         for (f = 0; f < UI_MSG_T + 3u; f++) frames(1);
         CHECK(!msg_is("GLO SAVES ITSELF"), "A1: then gone"));
    FORK(stage(); song.playing = 1;                       /* A1 playing */
         bdown(B_SAVE); frames(200);
         CHECK(msg_is("STOP TO SAVE"), "A1: playing, 4 s held: STOP TO SAVE still shown (%s)", ui.msg_t ? ui.msg : "");
         bup(B_SAVE); frames(2);
         CHECK(msg_is("STOP TO SAVE") && ui.msg_t + 3u >= UI_MSG_T, "A1: released: its whole time (%u)", ui.msg_t);
         song.playing = 0);

    FORK(uint32_t a = lnp_cur, b = LNP_SONGS, k;          /* A2 */
         users_clear();
         for (k = 0; k < LNP_SONGS; k++)
             if (k != a && lnp_used(k)) {
                 b = k;
                 break;
             }
         stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         hold(B_SAVE);
         lnp_load_now(b); frames(3);
         drums_to(LNP_NGROOVE + 2u);
         stage(); hold(B_SAVE);
         lnp_load_now(a); frames(3);
         stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         bdown(B_SAVE); frames(300);                      /* (6 s held: longer than the question's 3.5 s) */
         CHECK(msg_is("STORE USER 1 IN 2 BANKS") && ui.arm, "A2: 6 s held: still asked (%s, arm %u)",
               ui.msg_t ? ui.msg : "", ui.arm);
         bup(B_SAVE); frames(2);
         CHECK(msg_is("STORE USER 1 IN 2 BANKS") && ui.arm && ui.arm_t + 3u >= UI_ARM_T && ui.msg_t + 3u >= UI_ARM_T,
               "A2: released: the question's whole time (%u %u)", ui.msg_t, ui.arm_t);
         frames(UI_ARM_T / 2u);
         press(B_SAVE);
         CHECK(!lnp_grv_edited() && msg_is("GRV USER 1 + BANK SAVED"), "A2: SAVE tapped: stored (%s)",
               ui.msg_t ? ui.msg : ""));

    FORK(stage(); bdown(B_SAVE); frames(100);             /* A3 */
         CHECK(msg_is("BANK SAVED"), "A3: BANK SAVED (%s)", ui.msg_t ? ui.msg : "");
         knob(EN_K2, 3);
         CHECK(ui.msg_t && !msg_is("BANK SAVED"), "A3: the knob's value said (%s)", ui.msg_t ? ui.msg : "");
         frames(150);
         CHECK(!ui.msg_t || ui.msg_t <= UI_MSG_T, "A3: its own time, not held (%u)", ui.msg_t);
         bup(B_SAVE); frames(2));

    FORK(int16_t f0;                                      /* A4 */
         stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         memset(TDRUM->dstep, 0, sizeof TDRUM->dstep); frames(2);
         stage(); lnp_ask = 1; ui.force = 1; frames(2);
         press(B_GLO);
         CHECK(lnp_show && msg_is("EMPTY GRID NOT SAVED"), "A4: SHOW, said (%s)", ui.msg_t ? ui.msg : "");
         f0 = song.g[G_FILT];
         knob_now(EN_K1, 5); frames(2);
         CHECK(msg_is("EMPTY GRID NOT SAVED") && song.g[G_FILT] != f0, "A4: the notice stays, FILTER turned (%s, %d)",
               ui.msg_t ? ui.msg : "", song.g[G_FILT]);
         lnp_show = 0; song.playing = 0);
    FORK(stage(); knob_now(EN_K1, 5); frames(2);          /* A4's control: a knob's value said */
         CHECK(ui.msg_t && !strncmp(ui.msg, "FILTER", 6), "A4: control: FILTER said (%s)", ui.msg_t ? ui.msg : ""));

    FORK(uint32_t i; lnp_song_t was;                      /* A5 */
         for (i = 0; i < LNP_UGR; i++)
             lnp_ugr_save(i, 0);
         drums_to(2); stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         memset(TDRUM->dstep, 0, sizeof TDRUM->dstep); frames(2);
         stage(); song.g[G_BPM] = (int16_t)(song.g[G_BPM] + 7);
         memcpy(&was, lnp_song(lnp_cur), sizeof was);
         hold(B_SAVE);
         CHECK(msg_is("NO DRUM HITS") && memcmp(&was, lnp_song(lnp_cur), sizeof was), "A5: SAVE held: the bank saved (%s)",
               ui.msg_t ? ui.msg : ""));
    FORK(uint32_t i;                                      /* A5 SHOW */
         for (i = 0; i < LNP_UGR; i++)
             lnp_ugr_save(i, 0);
         drums_to(2); stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         memset(TDRUM->dstep, 0, sizeof TDRUM->dstep); frames(2);
         stage(); lnp_ask = 1; ui.force = 1; frames(2);
         press(B_GLO);
         CHECK(lnp_show && msg_is("EMPTY GRID NOT SAVED"), "A5: SHOW entered (show %u, %s)", lnp_show, ui.msg_t ? ui.msg : "");
         lnp_show = 0; song.playing = 0);

    FORK(uint32_t i;                                      /* A6 */
         stage(); track_select(0); frames(2);
         lnp_open_graph(GR_BROWSE);
         lnp_stage = 0, ui.home = 0, ui.menu = 0, ui.msg_t = 0;
         lnp_bsel = lnp_bnext(0, 1); lnp_act = 0; ui.force = 1; frames(3);
         printf("A6: graph %u act %u acts g %u\n", cur_page()->graph, lnp_act, lnp_brw_g());
         press(B_SAVE);
         i = lnp_pon_on();
         CHECK(i, "A6: PUT IN BANK's places open (graph %u, usub %u, msg %s)", cur_page()->graph, lnp_usub,
               ui.msg_t ? ui.msg : ""));

#if BOARD_SMK37
    CHECK(smk_wcal_centred(500, 520, 100, 920) && smk_wcal_centred(386, 392, 100, 920) &&   /* QA M-2: the rest centred */
          !smk_wcal_centred(267, 270, 100, 920) && !smk_wcal_centred(750, 756, 100, 920) &&  /* within 15 % of the */
          !smk_wcal_centred(500, 500, 600, 600), "QA M-2: WHEELS' rest window");             /* travel, no travel no */
    {                                                    /* QA M-2R: the rest read again with the wheel let go */
        smk_wcal_t c;
        memset(&c, 0, sizeof c);
        CHECK(smk_wcal_pitch(&c, 630, 634, 100, 920) && smk_wcal_rest(&c, 510, 514, 100, 920) && c.pc == 512,
              "QA M-2R: the spring's rest (%d)", c.pc);
        CHECK(!smk_wcal_rest(&c, 918, 920, 100, 920) && !smk_wcal_rest(&c, 480, 540, 100, 920) && c.pc == 512,
              "QA M-2R: held or moving: as taught (%d)", c.pc);
    }
    FORK(uint32_t r;                                      /* A6, as QA: STAGE, PARA, > >, PARA */
         stage(); press(B_SAVE); frames(10);
         for (r = 0; r < 2u; r++) {
             fm1_in.buttons |= 1u << SMK_BTN_RIGHT; fm1_in.pressed |= 1u << SMK_BTN_RIGHT; fm1_press_ms = fm1_ms; frames(3);
             fm1_in.buttons &= ~(1u << SMK_BTN_RIGHT); fm1_in.released |= 1u << SMK_BTN_RIGHT; frames(10);
         }
         printf("A6 smk: graph %u bsel %u act %u g %u\n", cur_page()->graph, lnp_bsel, lnp_act, lnp_brw_g());
         ui.msg_t = 0;
         press(B_SAVE); frames(5);
         CHECK(lnp_pon_on(), "A6 smk: PUT IN BANK's places open (graph %u, usub %u, msg %s)", cur_page()->graph, lnp_usub,
               ui.msg_t ? ui.msg : "");
         {
             char nm[16];                                /* (2.5, UX I3: the title, the preset under it) */
             lnp_up_name(nm);
             ui.force = 1; frames(2);
             CHECK(ink_at("PUT IN BANK?", 120 - (int32_t)text_w(&FONT_S, "PUT IN BANK?") / 2, Y_GRAPH + 4, C_WHITE),
                   "A6 smk: PUT IN BANK? on the screen");
             CHECK(ink_at(nm, 120 - (int32_t)text_w(&FONT_S, nm) / 2, Y_GRAPH + 20, C_HI), "A6 smk: \"%s\" under it", nm);
         });
    FORK(uint32_t b0, g0;                                 /* A13 (QA M-1 on fed7bd05): BANKS' pads on GRID */
         stage(); press(B_SEQ); press(B_SEQ); frames(3);
         g0 = cur_page()->graph;
         CHECK(on_drum_page(), "A13: on the drums (graph %u)", g0);
         b0 = lnp_cur; ui.msg_t = 0;
         lnp_smk_st_poll(1u << 1);                         /* (the top row's 2nd: the set's place 2) */
         frames(5);
         printf("A13: cur %u -> %u graph %u -> %u msg %s\n", b0, lnp_cur, g0, cur_page()->graph, ui.msg_t ? ui.msg : "");
         CHECK(lnp_cur != b0 && on_drum_page() && cur_page()->graph == g0, "A13: another bank, the GRID kept (graph %u)",
               cur_page()->graph);
         CHECK(ui.msg_t && !strncmp(ui.msg, "BANK ", 5), "A13: said (%s)", ui.msg_t ? ui.msg : "");
         ui.msg_t = 0;
         lnp_smk_st_poll(1u << 8);                         /* (the bottom row's 1st: a preset) */
         frames(5);
         CHECK(on_drum_page() && cur_page()->graph == g0, "A13: a preset, the GRID kept (graph %u)", cur_page()->graph));
    FORK(uint32_t st;                                     /* A7: main.c smk_wheels' call, with lnp_smk_poll's range */
         for (st = 1; st <= 12u; st += 11u) {
             smk_pw_t pw = {0};
             song.g[G_BEND] = (int16_t)st;
             frames(2);
             CHECK(bend_up == st && bend_dn == st, "A7: BEND %u: the wheel's range (%u %u)", st, bend_up, bend_dn);
             (void)smk_pw_bend(&pw, &wcal, 500, fm1_ms, bend_up, bend_dn);
             CHECK(smk_pw_bend(&pw, &wcal, 700, fm1_ms, bend_up, bend_dn) == (int32_t)st * 4096, "A7: BEND %u: full up", st);
             CHECK(smk_pw_bend(&pw, &wcal, 300, fm1_ms, bend_up, bend_dn) == -(int32_t)st * 4096, "A7: BEND %u: full down", st);
         });
    FORK(uint32_t i, w = 0;                               /* A8 */
         for (i = 0; i < sizeof LNP_ACTS / sizeof LNP_ACTS[0]; i++)
             if (LNP_ACTS[i].g == GR_LSETUP && LNP_ACTS[i].n == 3u && (LNP_ACTS[i].a[1] >> 3) == LA_WHEELS &&
                 (LNP_ACTS[i].a[1] & 7u) == 6u)
                 w = 1;
         CHECK(w, "A8: GLO > SETUP: WHEELS after CALIB");
         lnp_ctl_want = 1; frames(3);
         {
             static const uint8_t F[] = {0x7D, 0x4C, 0x50, 0x09};
             CHECK(lnp_ctl_frame(F, sizeof F) == 1 && lnp_ctl_wc == 1u, "A8: CONTROL: SysEx 09 taken");
         }
         frames(2);
         CHECK(!lnp_ctl_wc, "A8: then run (its screens; none here)");
         lnp_ctl_want = 0; frames(3));
    FORK(const lnp_setobj_t *o;                           /* A9 */
         lnp_open_graph(GR_LMAP); frames(2);
         CHECK(!lnp_ctl_abs && !strcmp(col_val(2, 1), "KNOBS") && !strcmp(col_val(2, 0), "REL"),
               "A9: BUTTON MAP > KNOBS: REL by default (%s %s)", col_val(2, 1), col_val(2, 0));
         knob(EN_K3, 1);
         CHECK(lnp_ctl_abs == 1u && !strcmp(col_val(2, 0), "ABS"), "A9: KNOBS: ABS (%u %s)", lnp_ctl_abs, col_val(2, 0));
         lnp_ped[LNP_PA_STOP] = 0xC5u;                    /* (a STOP > NOTE 69: bit 3 too) */
         o = lnp_set_stage();
         CHECK((o->rmt[54] & (LNP_RMT_CABS | LNP_RMT_STOPHI)) == (LNP_RMT_CABS | LNP_RMT_STOPHI),
               "A9: kept with the setlist, bit 4 (%02x)", o->rmt[54]);
         CHECK(lnp_bk_set_ok(o, sizeof *o), "A9: a backup with bits 3 and 4 taken (2.3 refused bit 3)");
         lnp_ctl_abs = 0, lnp_rmt_get(o->rmt);
         CHECK(lnp_ctl_abs == 1u, "A9: read back");
         knob(EN_K3, -1);
         CHECK(!lnp_ctl_abs, "A9: REL again"));
#endif
    FORK(uint32_t r;                                      /* A10 */
         for (r = 0; r < 2u; r++) {
             song.g[G_ROUTE] = (int16_t)(r ? 2 + 0 : 0);  /* (OTHER, then IN = CH 1) */
             song.g[G_DRCH] = 10;
             frames(2);
             MIDI3(0x90u, 9u, 36u, 120u);
             CHECK(drums_ringing(), "A10 (route %u): a kick on the drums' channel rings", r);
             MIDI3(0xB0u, 9u, 120u, 0u);
             CHECK(!drums_ringing(), "A10 (route %u): CC 120 on the drums' channel: cut (%u)", r, drums_ringing());
         });
    FORK(uint32_t ch = lnp_pch - 1u;                      /* A11 */
         track_t *t;
         track_select(0); frames(2);
         t = TSEL;
         MIDI3(0xE0u, ch, 0u, 100u);
         MIDI3(0xB0u, ch, 64u, 127u);
         MIDI3(0xD0u, ch, 90u, 0u);
         CHECK(t->bend != 0 && ch_sus[ch] != 0u, "A11: bent, sustained (%d %u)", t->bend, ch_sus[ch]);
#if LNP_PADS
         CHECK(lnp_at_ext[0] == 90u, "A11: pressure (%u)", lnp_at_ext[0]);
#else
         CHECK(perf_at[0] == 90u, "A11: pressure (%u)", perf_at[0]);
#endif
         MIDI3(0xB0u, ch, 121u, 0u);
         CHECK(t->bend == 0 && ch_sus[ch] == 0u && !ch_bend[ch], "A11: CC 121: no bend, no sustain (%d %u)", t->bend, ch_sus[ch]);
         CHECK(!sus_on[trk_index(t) % NTRK], "A11: CC 121: the track's pedal let go too, no note hanging (QA M-1 on 28abc69f)");
#if LNP_PADS
         CHECK(lnp_at_ext[0] == 0u, "A11: CC 121: no pressure (%u)", lnp_at_ext[0]);
#else
         CHECK(perf_at[0] == 0u, "A11: CC 121: no pressure (%u)", perf_at[0]);
#endif
         );
    FORK(uint32_t c0, n0 = lnp_set.n, i;                  /* A12 (QA 12) */
         lnp_open_graph(GR_LSET); frames(3);
         lnp_pos = 1; lnp_act = 1; ui.force = 1; frames(2);
         c0 = lnp_cur;
         press(B_SAVE);
         CHECK(ui.arm == 0xDCu, "A12: REMOVE asks (%02x)", ui.arm);
         for (i = 0; i < 180u; i++) { fm1_ms += 20; frames(1); }   /* (a tick a frame here: UI_ARM_T) */
         CHECK(!ui.arm && lnp_act == 0, "A12: ran out, KNOB 4 back on LOAD (%02x %u act %u)", ui.arm, ui.arm_t, lnp_act);
         press(B_SAVE);
         CHECK(msg_is("TIMED OUT: PICK AGAIN") && lnp_cur == c0 && lnp_set.n == n0, "A12: a late SAVE: nothing (%s)",
               ui.msg_t ? ui.msg : "");
         press(B_SAVE);
         CHECK(lnp_cur != c0 && lnp_set.n == n0, "A12: SAVE again: LOAD as ever"));
    {   /* A14 (UX on fed7bd05) SHOW's question: "<GLO> OR <SAVE>: KEEP + SHOW" fits the line */
        int32_t w = (int32_t)(text_w(&FONT_S, lnp_bname(B_GLO)) + text_w(&FONT_S, " OR ") + text_w(&FONT_S, lnp_bname(B_SAVE)) +
                              text_w(&FONT_S, ": KEEP + SHOW"));
        CHECK(8 + w <= 236, "A14: %s OR %s: KEEP + SHOW fits (%d px)", lnp_bname(B_GLO), lnp_bname(B_SAVE), (int)(8 + w));
    }
    FORK(track_t *t; int e0;                              /* A15 (UX on fed7bd05) KBD HOLD: playing; the arp on: an edit
                                                           * again (QA M-1 on 28abc69f: kept with the sound, as 2.3.2) */
         stage(); track_select(0); frames(3); t = TSEL;
         e0 = lnp_snd_edited(0);
         t->p[P_AHOLD] = 1; frames(3);
         CHECK(lnp_snd_edited(0) == e0, "A15: KBD HOLD does not mark the sound (%d)", lnp_snd_edited(0));
         t->p[P_AHOLD] = 0; t->p[P_AMODE] = 1; frames(3);
         CHECK(lnp_snd_edited(0) != e0, "A15: the arp turned on marks the sound, BANK SAVED keeps it (%d)", lnp_snd_edited(0)));
    FORK(track_t *t; int16_t v0;                          /* UX on b09082ad: a preset edited, not stored: the red mark */
         stage(); track_select(0); frames(3); t = TSEL; fm1_ms += 400; frames(3);
         CHECK(!lnp_dirty(), "UX: nothing edited: no mark");
         v0 = t->p[P_DIST]; t->p[P_DIST] = (int16_t)(v0 > 20 ? v0 - 9 : v0 + 9); fm1_ms += 400; frames(3);
         CHECK(lnp_snd_edited(0) && lnp_dirty(), "UX: the preset edited: the mark (%d %d)", lnp_snd_edited(0), lnp_dirty());
         t->p[P_DIST] = v0; fm1_ms += 400; frames(3);
         CHECK(!lnp_dirty(), "UX: back as stored: no mark"));
    FORK(stage(); frames(3); lnp_set_dirty = 0, lnp_hdr_t0 = 0;   /* Auditor: held back over 10 s by a drone: the mark */
         lnp_set_touch(); lnp_set_t0 = fm1_ms - 5000u; CHECK(!lnp_as_late(), "AUTO: 5 s waiting: no mark");
         lnp_set_t0 = fm1_ms - 10500u; CHECK(lnp_as_late(), "AUTO: 10.5 s waiting, stopped: the mark");
         song.playing = 1; CHECK(!lnp_as_late(), "AUTO: playing: no mark"); song.playing = 0;
         lnp_set_dirty = 0; lnp_hdr_t0 = (fm1_ms - 11000u) | 1u; CHECK(lnp_as_late(), "AUTO: SONG's too");
         lnp_hdr_t0 = 0; CHECK(!lnp_as_late(), "AUTO: saved: no mark"));
    FORK(char en[8];                                      /* A16 (UX) GROOVE's footer: "DR" */
         track_select(0); lnp_open_graph(GR_LGRV); frames(3);
         CHECK(cur_page()->graph == GR_LGRV, "A16: on GROOVE");
         (void)lnp_foot_badge(TSEL, en);
         CHECK(str_eq(en, "DR"), "A16: the badge says DR (%s)", en);
         CHECK(cur_btn() == B_SEQ, "(2.6) GROOVE: SEQ's light, as GRID, KIT, DRUM (%u)", cur_btn()));
    FORK(lnp_pact = LNP_PA_SONGU;                         /* A17 (Jim 2026-12-21) PEDAL: PART- / PART+ gone */
         lnp_knob_ped(0, 1);
         CHECK(lnp_pact == LNP_PA_TAP, "A17: after BANK+ comes TAP (%u)", lnp_pact);
         lnp_knob_ped(0, -1);
         CHECK(lnp_pact == LNP_PA_SONGU, "A17: back: BANK+ (%u)", lnp_pact);
         CHECK(LNP_PA_HID(LNP_PA_SCND) && LNP_PA_HID(LNP_PA_SCNU) && !LNP_PA_HID(LNP_PA_SONGD) && !LNP_PA_HID(LNP_PA_SONGU),
               "A17: PART- / PART+ hidden, BANK- / BANK+ there"));
    FORK(track_t *t; int16_t v0;                          /* B5 */
         stage(); track_select(0); frames(3); t = TSEL;
         v0 = t->p[P_DIST]; t->p[P_DIST] = (int16_t)(v0 > 20 ? v0 - 9 : v0 + 9); frames(3);
         CHECK(lnp_any_snd_edited() && !lnp_unsaved(), "B5: only the preset edited (%d %d)", lnp_any_snd_edited(), lnp_unsaved());
         bdown(B_HOME); frames(200); bup(B_HOME); frames(3);
         CHECK(!lnp_show && !lnp_ask && msg_is("PRESET NOT SAVED: AGAIN") && lnp_any_snd_edited(), "B5: said, not in (show %u, %s)",
               lnp_show, ui.msg_t ? ui.msg : "");
         bdown(B_HOME); frames(200); bup(B_HOME); frames(3);
         CHECK(lnp_show && msg_is("SHOW: PRESET NOT STORED") && lnp_any_snd_edited(), "B5: held again: SHOW (%s)", ui.msg_t ? ui.msg : "");
         lnp_song_dir(1); frames(3);
         CHECK(msg_is("PRESET EDIT NOT KEPT") && !lnp_any_snd_edited(), "B5: SHOW, the next bank: said (%s)", ui.msg_t ? ui.msg : "");
         fm1_ms += 3000; frames(9); lnp_song_dir(1); frames(3);
         CHECK(!msg_is("PRESET EDIT NOT KEPT"), "B5: once (%s)", ui.msg_t ? ui.msg : ""));
    FORK(track_t *t; int16_t v0;                          /* B5: too late, asked again; nothing edited: at once */
         stage(); track_select(0); frames(3); t = TSEL;
         v0 = t->p[P_DIST]; t->p[P_DIST] = (int16_t)(v0 > 20 ? v0 - 9 : v0 + 9); frames(3);
         bdown(B_HOME); frames(200); bup(B_HOME); frames(3); fm1_ms += 9000; frames(3);
         bdown(B_HOME); frames(200); bup(B_HOME); frames(3);
         CHECK(!lnp_show && msg_is("PRESET NOT SAVED: AGAIN"), "B5: 9 s later: asked again (show %u)", lnp_show);
         t->p[P_DIST] = v0; frames(3); fm1_ms += 9000; frames(3);
         bdown(B_HOME); frames(200); bup(B_HOME); frames(3);
         CHECK(lnp_show, "B5: nothing edited: SHOW at once"));
#define B5_ASK() stage(); track_select(0); frames(3); t = TSEL; v0 = t->p[P_DIST]; \
         t->p[P_DIST] = (int16_t)(v0 > 20 ? v0 - 9 : v0 + 9); frames(3); HOLD_HOME()
#define HOLD_HOME() bdown(B_HOME); frames(200); bup(B_HOME); frames(3)
    FORK(track_t *t; int16_t v0; uint32_t i;              /* B5: its time from the release, the second hold begun in it */
         stage(); track_select(0); frames(3); t = TSEL; v0 = t->p[P_DIST];
         t->p[P_DIST] = (int16_t)(v0 > 20 ? v0 - 9 : v0 + 9); frames(3);
         bdown(B_HOME); frames(200);
         for (i = 0; i < 300u; i++) { fm1_ms += 20; frames(1); }
         CHECK(!lnp_show && msg_is("PRESET NOT SAVED: AGAIN"), "B5: HOME kept down: still said (%s)", ui.msg_t ? ui.msg : "");
         bup(B_HOME); frames(1);
         for (i = 0; i < 80u; i++) { fm1_ms += 20; frames(1); }   /* (~3 s) */
         CHECK(msg_is("PRESET NOT SAVED: AGAIN"), "B5: 3 s after the release: still said");
         HOLD_HOME();
         CHECK(lnp_show, "B5: begun in time: SHOW"));
    FORK(track_t *t; int16_t v0;                          /* B5: another control, a short HOME: no */
         B5_ASK(); CHECK(msg_is("PRESET NOT SAVED: AGAIN"), "B5: asked");
         press(B_OCTUP);
         CHECK(!msg_is("PRESET NOT SAVED: AGAIN"), "B5: OCT+: gone (%s)", ui.msg_t ? ui.msg : "");
         HOLD_HOME(); CHECK(!lnp_show && msg_is("PRESET NOT SAVED: AGAIN"), "B5: then asked again");
         bdown(B_HOME); frames(20); bup(B_HOME); frames(3);
         CHECK(!msg_is("PRESET NOT SAVED: AGAIN"), "B5: HOME let go early: gone");
         HOLD_HOME(); CHECK(!lnp_show, "B5: asked again"));
    FORK(track_t *t; int16_t v0; uint32_t i;              /* B5: the bank too: one question, today's */
         song.g[G_BPM] = (int16_t)(song.g[G_BPM] + 3); lnp_hdr_man = 1;
         B5_ASK(); CHECK(lnp_ask && !lnp_show && !msg_is("PRESET NOT SAVED: AGAIN"), "B5: the bank too: the question");
         press(B_GLO); CHECK(lnp_show && msg_is("SAVED - SHOW"), "B5: KEEP (%s)", ui.msg_t ? ui.msg : "");
         for (i = 0; i < 90u && !msg_is("PRESET NOT STORED"); i++) { fm1_ms += 20; frames(1); }
         CHECK(msg_is("PRESET NOT STORED"), "B5: then the preset's (%s)", ui.msg_t ? ui.msg : ""));
    FORK(song.g[G_BPM] = (int16_t)(song.g[G_BPM] + 3);    /* B6 */
         lnp_hdr_touch(); fl_fail_from = 1; fm1_ms += 2000; frames(3); fl_fail_from = -1;
         CHECK(msg_is("AUTO SAVE FAILED") && lnp_unsaved(), "B6: said, NOT SAVED (%s, %d)", ui.msg_t ? ui.msg : "", lnp_unsaved());
         stage(); hold(B_SAVE);
         CHECK(!lnp_unsaved() && lnp_song(lnp_cur)->bpm == song.g[G_BPM], "B6: SAVE held writes it (%d)", lnp_unsaved()));
    FORK(uint32_t i;                                      /* B7 */
         drums_to(2); stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         for (i = 0; i < 90u; i++) { ed_bk_put = 1; fm1_ms += 100; frames(1); }
         CHECK(ed_bk_put && lnp_grv_edited(), "B7: 9 s, the editor sending: not written (put %u, edited %d)", (unsigned)ed_bk_put, lnp_grv_edited());
         ed_bk_put = 0;
         for (i = 0; i < 90u; i++) { fm1_ms += 100; frames(1); }
         CHECK(!lnp_grv_edited(), "B7: the transfer over: saved by itself"));
    FORK(uint32_t i;                                      /* B8 */
         lnp_open_graph(GR_LSET); frames(3);
         lnp_pos = 1; lnp_act = 1; ui.force = 1; frames(2);
         press(B_SAVE);
         for (i = 0; i < 180u; i++) { fm1_ms += 20; frames(1); }
         CHECK(!ui.arm && lnp_arm_out_t, "B8: ran out");
         lnp_open_graph(GR_LPED); frames(3); press(B_SAVE);
         CHECK(!msg_is("TIMED OUT: PICK AGAIN"), "B8: another page: its own SAVE (%s)", ui.msg_t ? ui.msg : ""));
    FORK(uint32_t was;                                    /* B9 */
         lnp_play = 2, lnp_rctl = 1, lnp_pedset = 1; lnp_rmt_sync(); lnp_ped_sync();
         CHECK(!lnp_pa_yield(LNP_PA_SCND) && (lnp_pmap[22 >> 5] >> 22 & 1u), "B9: CC 22 steps the banks as before");
         lnp_pact = LNP_PA_SONGU; was = lnp_ped[LNP_PA_SONGU];
         CHECK(was == 21u && !lnp_ped_busy(22u) && lnp_ped_busy(24u), "B9: 22 free to pick, TAP's 24 not");
         lnp_ped[LNP_PA_SONGU] = 22u; lnp_ped_sync();
         CHECK(lnp_pa_yield(LNP_PA_SCND) && !lnp_pa_yield(LNP_PA_SCNU), "B9: given to BANK+, PART- yields, PART+ not");
         lnp_ped[LNP_PA_SONGU] = was; lnp_ped_sync();
         CHECK(!lnp_pa_yield(LNP_PA_SCND), "B9: back: CC 22 as it was");
         lnp_rsel = 0;
         CHECK(!lnp_rc_busy(22u) && lnp_rc_busy(24u), "B9: a remote control may take it");
         lnp_rmt_take(0x8000u | (lnp_cch - 1u) << 8 | 22u, 1);
         CHECK(msg_is("LEARNED") && lnp_rc[0] == 22u && !(lnp_pmap[0] >> 22 & 1u) && (lnp_rmap[0] >> 22 & 1u),
               "B9: LEARN: the remote's, not the pedal's (%s)", ui.msg_t ? ui.msg : "");
         lnp_parts_on = 1; lnp_ped_sync();
         CHECK(!lnp_pa_yield(LNP_PA_SCND), "B9: the parts shown: the map says it, no yielding"));
#if BOARD_SMK37
    {   /* B10: a short travel, its rest off the middle: what lnp_wheel_setup asks first, before the rest */
        smk_wcal_t w = {0};
        CHECK(!smk_wcal_pitch(&w, 520, 520, 490, 550) && !smk_wcal_centred(500, 504, 490, 550) &&
              smk_wcal_pitch(&w, 512, 512, 0, 1023), "B10: too little travel, whatever the rest");
    }
#endif
    FORK(persist_t p; uint32_t rc;                        /* B20 */
         persist_fill(&p); p.palette = 1; memset(&p.panel, 0xFF, sizeof p.panel);
         { panel_t was = panel;
           rc = settings_restore(&p, sizeof p);
           CHECK(!rc && settings.palette == 1u && !memcmp(&was, &panel, sizeof was),
                 "B20: a bad panel map: the rest taken, this unit's kept (rc %u)", rc); });
    printf("lnp_24: %s (%s)\n", fails ? "FAILED" : "ok", BOARD_SMK37 ? "SMK-37" : "FM-1");
    return fails != 0;
}
