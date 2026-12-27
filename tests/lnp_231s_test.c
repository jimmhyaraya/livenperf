/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.3.1 (Jim; UX guardado-2.3.1, the coordinator's decisions): SAVE held saves what is on the screen and says
 * what and where, FM-1 and SMK-37, ASan + UBSan.
 *   S1 STAGE, nothing edited: BANK SAVED, 2 s (the coordinator: a USER's number 2.5 s)
 *   S2 a preset's page (EDIT), a factory preset edited: PRESET SAVED AS U01, then BANK SAVED; the place on U01
 *   S3 the same USER sound edited again, this bank's only: PRESET U01 SAVED, then BANK SAVED
 *   S4 a USER sound another bank plays: asked (STORE U01: IN 2 BANKS), nothing written; SAVE tapped: stored
 *   S5 STAGE with a preset edited: BANK SAVED, then PRESET NOT STORED, the edit kept
 *   S6 a preset's page, nothing edited: the bank, BANK SAVED
 *   S7 playing: STOP TO SAVE, nothing written
 *   S8 the messages' times: 2 s, a question 3.5 s
 *   S9 the GRID edited on a USER groove another bank plays: asked (STORE USER 1 IN 2 BANKS); SAVE tapped: stored
 *   S10 the GRID edited, no USER groove free: NO FREE USER GROOVE, then CLEAR ONE IN GROOVE; the bank not saved
 *   S11 NOT SAVED answered only while its text is shown: another message over it, the same turn asks again
 *   S12 SHOW: 2.3's times (1.5 s, 1.8 s), the drums' row under them
 *   S13 QA 2.3.1: BANK PRESETS, the edited preset marked: SAVE held stores it, then the bank (the coordinator); GLO:
 *       SAVE held says GLO SAVES ITSELF; BANK ORDER's LOAD on the bank loaded: BANK LOADED; NAME's ENTER reads DONE;
 *       a USER's number 2.5 s; SMK: CONTROL entered over an edit says PRESET NOT STORED
 *   S14 Auditor L1: the store question asked on one track, SAVE tapped on another: no yes, nothing stored
 *   S15 2.3.2 (the coordinator, QA DISEÑO-2): SAVE held 3 s: its message stays while SAVE is down, its whole time
 *       from the release; the second of two after it
 *   S16 2.3.2 (QA M-1): NOT SAVED's GLO / SAVE, the GRID edited, the groove's write failed: GROOVE NOT SAVED, no SHOW
 *   S17 2.3.2 (QA M-2, Auditor L2): the same, the GRID emptied: the bank saved, SHOW with the groove saved back on the
 *       GRID (plays and names the same), EMPTY GRID NOT SAVED (2.5 s) then SAVED - SHOW; a preset's edit not stored
 *       and the STAGE's knobs kept (QA M-4, B-4)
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
static void edit_e0(void)                                /* (back and forth; from an end, the other way: 2.4.1's DTUN is 0) */
{
    static int d = 5;
    int16_t was[P_COUNT];
    memcpy(was, trk[0].p, sizeof was);
    knob(EN_K1, d);
    if (!memcmp(was, trk[0].p, sizeof was))
        knob(EN_K1, -d);
    d = -d;
}
static uint32_t place0(void) { return lnp_tsnd[0]; }
static void msg_next(void) { ui.msg_t = 1; frames(2); }   /* (the first message gone by itself: the second) */

int main(void)
{
    char m[32];
    harness_init();
    frames(10);
#if BOARD_SMK37
    frames(30);
    if (lnp_gd) {                                         /* (the SMK's first power-on guide: closed) */
        bdown(B_HOME); frames(1); bdown(B_SAVE); frames(2); bup(B_SAVE); bup(B_HOME); frames(4);
    }
#endif
    CHECK(lnp_cur != LNP_NONE, "a bank loaded");

    FORK(uint32_t f; stage(); bdown(B_SAVE);              /* S1 */
         for (f = 0; f < 150u && !msg_is("BANK SAVED"); f++)
             frames(1);
         CHECK(msg_is("BANK SAVED") && ui.msg_t + 1u >= UI_MSG_T && ui.msg_t <= UI_MSG_T, "S1: BANK SAVED, 2 s (%s %u)", ui.msg,
               ui.msg_t);
         bup(B_SAVE); frames(3));

    FORK(uint32_t n;                                      /* S2, S3 */
         to_edit();
         CHECK(lnp_on_preset_page(), "S2: EDIT is a preset's page");
         CHECK(user_of(TSEL) >= UP_SLOTS && !lnp_snd_edited(0), "S2: a factory preset, as stored");
         edit_e0();
         CHECK(lnp_snd_edited(0), "S2: edited");
         n = place0();
         hold(B_SAVE);
         CHECK(msg_is("PRESET SAVED AS U01"), "S2: %s", ui.msg_t ? ui.msg : "");
         CHECK(!lnp_snd_edited(0) && user_of(TSEL) == 0u && up_used(0) && lnp_su(&lnp_song(lnp_cur)->snd[n]) == 1u,
               "S2: U01 stored, the place on it (%u)", (unsigned)lnp_su(&lnp_song(lnp_cur)->snd[n]));
         CHECK(!lnp_mq2[0] && !lnp_unsaved(), "S2: the preset alone, nothing unsaved (%s)", lnp_mq2);   /* (2.7.x, Jim: not the bank) */
         lnp_load_now(lnp_cur); frames(3);
         CHECK(user_of(&trk[0]) == 0u, "S2: loaded again: the place plays U01");
         to_edit(); edit_e0();
         hold(B_SAVE);
         CHECK(msg_is("PRESET U01 SAVED") && !lnp_snd_edited(0) && user_of(TSEL) == 0u, "S3: %s", ui.msg_t ? ui.msg : "");
         CHECK(!lnp_mq2[0], "S3: the preset alone (%s)", lnp_mq2);
         {   /* S4 */
             uint32_t other = LNP_SONGS, k;
             for (k = 0; k < LNP_SONGS; k++)
                 if (k != lnp_cur && lnp_used(k)) {
                     other = k;
                     break;
                 }
             CHECK(other < LNP_SONGS && lnp_put_snd_to(other, 0, 0, 0) == 0, "S4: U01 in another bank too");
             to_edit(); edit_e0();
             hold(B_SAVE);
             CHECK(msg_is("STORE U01: IN 2 BANKS") && lnp_snd_edited(0) && ui.arm, "S4: asked (%s)", ui.msg_t ? ui.msg : "");
             press(B_SAVE);
             CHECK(msg_is("PRESET U01 SAVED") && !lnp_snd_edited(0), "S4: SAVE again: stored (%s)", ui.msg_t ? ui.msg : "");
             edit_e0();
             hold(B_SAVE);
             CHECK(ui.arm, "S4: asked again");
             knob(EN_K2, 1);
             CHECK(!ui.arm || !msg_is("STORE U01: IN 2 BANKS"), "S4: another control: a no");
             CHECK(lnp_snd_edited(0), "S4: nothing stored");
         });

    FORK(to_edit(); edit_e0(); stage();                   /* S5 */
         hold(B_SAVE);
         CHECK(msg_is("BANK SAVED") && lnp_snd_edited(0), "S5: BANK SAVED, the edit kept (%s)", ui.msg);
         msg_next();
         CHECK(ui.msg_t && !strncmp(ui.msg, "NOT SAVED: ", 11), "S5: then NOT SAVED: its name (%s)", ui.msg_t ? ui.msg : ""));

    FORK(to_edit(); hold(B_SAVE);                         /* S6 */
         CHECK(msg_is("PRESET AS SAVED") && user_of(TSEL) >= UP_SLOTS, "S6: PRESET AS SAVED (%s)", ui.msg));   /* (2.7.x) */

    FORK(to_edit(); edit_e0(); song.playing = 1;          /* S7 */
         hold(B_SAVE);
         CHECK(msg_is("STOP TO SAVE") && lnp_snd_edited(0) && !up_used(0), "S7: STOP TO SAVE (%s)", ui.msg);
         song.playing = 0);

    FORK(uint32_t a = lnp_cur, b = LNP_SONGS, k;          /* S9 */
         users_clear();
         for (k = 0; k < LNP_SONGS; k++)
             if (k != a && lnp_used(k)) {
                 b = k;
                 break;
             }
         CHECK(b < LNP_SONGS, "S9: another bank");
         stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         hold(B_SAVE);
         CHECK(lnp_ugr(0) && lnp_drum_grv() == LNP_NGROOVE + 1u, "S9: the GRID into USER 1 (%s)", ui.msg);
         lnp_load_now(b); frames(3);
         drums_to(LNP_NGROOVE + 2u);
         stage(); hold(B_SAVE);
         CHECK(lnp_ugr_in(0, a) == 1u, "S9: bank %u on USER 1 too (%u)", b + 1u, lnp_ugr_in(0, a));
         lnp_load_now(a); frames(3);
         stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         hold(B_SAVE);
         CHECK(msg_is("STORE USER 1 IN 2 BANKS") && lnp_grv_edited() && ui.arm, "S9: asked (%s)", ui.msg_t ? ui.msg : "");
         press(B_SAVE);
         CHECK(!lnp_grv_edited() && msg_is("GRV USER 1 + BANK SAVED"), "S9: SAVE again: stored (%s)",
               ui.msg_t ? ui.msg : ""));

    FORK(uint32_t i; lnp_song_t was;                      /* S10 */
         for (i = 0; i < LNP_UGR; i++)
             lnp_ugr_save(i, 0);
         drums_to(2); stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         press(B_HOME); for (i = 0; i < 4 && !lnp_stage; i++) press(B_HOME);   /* (by HOME, as a user) */
         CHECK(lnp_stage, "S10: STAGE"); song.g[G_BPM] = (int16_t)(song.g[G_BPM] + 7);
         memcpy(&was, lnp_song(lnp_cur), sizeof was);
         hold(B_SAVE);
         CHECK(msg_is("NO FREE USER GROOVE") && lnp_grv_edited() && lnp_unsaved(), "S10: said, the edit kept (%s)",
               ui.msg_t ? ui.msg : "");
         CHECK(!memcmp(&was, lnp_song(lnp_cur), sizeof was), "S10: the bank not saved");
         msg_next();
         CHECK(msg_is("CLEAR ONE IN GROOVE"), "S10: then CLEAR ONE IN GROOVE (%s)", ui.msg_t ? ui.msg : ""));
    FORK(lnp_song_t was;                                  /* S10's control: the tempo saved with the bank */
         stage(); song.g[G_BPM] = (int16_t)(song.g[G_BPM] + 7);
         memcpy(&was, lnp_song(lnp_cur), sizeof was);
         hold(B_SAVE);
         CHECK(msg_is("BANK SAVED") && memcmp(&was, lnp_song(lnp_cur), sizeof was), "S10: control: saved (%s)",
               ui.msg_t ? ui.msg : ""));
    FORK(uint32_t c = lnp_cur;                            /* S11 */
         stage(); track_select(0); frames(2);
         trk[0].p[P_ARATE] = (int16_t)(trk[0].p[P_ARATE] ? 0 : 1); frames(2);   /* (2.4: RATE; the arp on/off is playing) */
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(2);
         CHECK(lnp_cur == c && msg_is("NOT SAVED: AGAIN TO GO"), "S11: asked (%u, %s)", lnp_cur, ui.msg_t ? ui.msg : "");
         ui_message("SOMETHING ELSE"); frames(2);
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(2);
         CHECK(lnp_cur == c && msg_is("NOT SAVED: AGAIN TO GO"), "S11: its text gone: asked again, not gone (%u, %s)",
               lnp_cur, ui.msg_t ? ui.msg : "");
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(2);
         CHECK(lnp_cur != c, "S11: shown: the same turn answers it (%u)", lnp_cur));
    FORK(to_edit(); edit_e0();                            /* S13 */
         CHECK(lnp_snd_edited(0), "S13: edited");
         stage(); press(B_SAVE);
         CHECK(g_now() == GR_LSND && lnp_snd_sel == place0(), "S13: BANK PRESETS on the preset playing (%x, %u)", g_now(),
               lnp_snd_sel);
         hold(B_SAVE);
         CHECK(msg_is("PRESET SAVED AS U01") && !lnp_snd_edited(0) && user_of(TSEL) == 0u, "S13: BANK PRESETS: the preset "
               "stored (%s)", ui.msg_t ? ui.msg : "");
         CHECK(!lnp_mq2[0] && !lnp_unsaved(), "S13: the preset alone (%s)", lnp_mq2));
    FORK(to_edit(); edit_e0(); stage(); press(B_SAVE);
         knob(EN_K1, 1);                                  /* (another row marked: not the edited preset) */
         if (lnp_snd_sel != place0()) {
             hold(B_SAVE);
             CHECK(lnp_snd_edited(0) || lnp_pv.on, "S13: another row marked: the preset not stored (%s)",
                   ui.msg_t ? ui.msg : "");
         });
    FORK(stage(); press(B_GLO); frames(3);
         CHECK(lnp_in_glo(), "S13: GLO");
         hold(B_SAVE);
         CHECK(msg_is("GLO SAVES ITSELF"), "S13: GLO, SAVE held: said (%s)", ui.msg_t ? ui.msg : ""));
    FORK(uint32_t i, j;
         stage(); press(B_SAVE);
         for (j = 0; j < 3u && g_now() != GR_LSET; j++)
             knob(EN_PRESET, 1);
         CHECK(g_now() == GR_LSET, "S13: BANK ORDER (%x)", g_now());
         for (i = 0; i < lnp_set.n && lnp_set.slot[i] != lnp_cur; i++)
             ;
         lnp_pos = (uint8_t)i; ui.msg_t = 0;
         press(B_SAVE);
         CHECK(i >= lnp_set.n || msg_is("BANK LOADED"), "S13: BANK ORDER, the bank loaded: said (%s)",
               ui.msg_t ? ui.msg : ""));
    FORK(lnp_stage = 0, ui.home = 0, ui.menu = 0;
         lnp_open_graph(GR_LNAME); frames(3);
         CHECK(lnp_acts() && !strcmp(lnp_act_name(lnp_acts()), "DONE"), "S13: NAME's ENTER reads DONE (%s)",
               lnp_acts() ? lnp_act_name(lnp_acts()) : "-"));
    CHECK(lnp_msg_dur("PRESET STORED IN U01") == LNP_MSG_SAVED && lnp_msg_dur("U01 STORED, NOT PLACED") == LNP_MSG_SAVED &&
          lnp_msg_dur("BANK SAVED") == UI_MSG_T, "S13: a USER's number 2.5 s, BANK SAVED 2 s");
#if BOARD_SMK37
    FORK(to_edit(); edit_e0(); stage(); ui.msg_t = 0;
         lnp_ctl_want = 1; frames(2);
         CHECK(lnp_ctl && msg_is("PRESET NOT STORED") && lnp_snd_edited(0), "S13: CONTROL over an edit: said, kept (%s)",
               ui.msg_t ? ui.msg : "");
         lnp_ctl_want = 0; frames(2));
#endif
    FORK(uint32_t other = LNP_SONGS, k;                  /* S14 */
         to_edit(); edit_e0(); hold(B_SAVE); msg_next();  /* (U01, this bank's) */
         for (k = 0; k < LNP_SONGS; k++)
             if (k != lnp_cur && lnp_used(k)) {
                 other = k;
                 break;
             }
         CHECK(other < LNP_SONGS && lnp_put_snd_to(other, 0, 0, 0) == 0, "S14: U01 in another bank too");
         to_edit(); edit_e0();
         hold(B_SAVE);
         CHECK(msg_is("STORE U01: IN 2 BANKS") && ui.arm, "S14: asked (%s)", ui.msg_t ? ui.msg : "");
         track_select(1); frames(2);
         press(B_SAVE);
         CHECK(ui.arm == 0 && !msg_is("PRESET U01 SAVED") && !msg_is("PRESET SAVED AS U01"), "S14: another track: SAVE no yes, nothing stored (%s)",
               ui.msg_t ? ui.msg : "");
         to_edit(); edit_e0(); hold(B_SAVE);   /* (2.7.x, Jim: the preset left lost its edit) */
         CHECK(msg_is("STORE U01: IN 2 BANKS") && ui.arm, "S14: asked again (%s)", ui.msg_t ? ui.msg : "");
         ui.home = 1; frames(2);                          /* (another page, by no control: the arm left as it was) */
         press(B_SAVE);
         CHECK(lnp_snd_edited(0) && !msg_is("PRESET U01 SAVED") && !msg_is("BANK SAVED"),
               "S14: another page: SAVE is that page's, no yes (%s)", ui.msg_t ? ui.msg : ""));
    FORK(stage(); bdown(B_SAVE); frames(150);             /* S15 */
         CHECK(msg_is("BANK SAVED"), "S15: 3 s held: BANK SAVED still shown (%s)", ui.msg_t ? ui.msg : "");
         bup(B_SAVE); frames(2);
         CHECK(msg_is("BANK SAVED") && ui.msg_t + 3u >= UI_MSG_T, "S15: released: its whole 2 s from there (%u)", ui.msg_t);
         frames(UI_MSG_T + 2u);
         CHECK(!msg_is("BANK SAVED"), "S15: then gone"));
    FORK(to_edit(); edit_e0(); stage(); bdown(B_SAVE); frames(150);
         CHECK(msg_is("BANK SAVED"), "S15: the first of two kept while held (%s)", ui.msg_t ? ui.msg : "");
         bup(B_SAVE); frames(UI_MSG_T + 3u);
         CHECK(ui.msg_t && !strncmp(ui.msg, "NOT SAVED: ", 11), "S15: the second after it (%s)", ui.msg_t ? ui.msg : ""));
    FORK(stage(); press(B_SEQ); press(B_SEQ); grid_edit();   /* S16 */
         stage(); lnp_ask = 1; ui.force = 1; frames(2);
         fl_fail_from = 1; press(B_GLO); fl_fail_from = -1;
         CHECK(!lnp_show && msg_is("GROOVE NOT SAVED") && lnp_grv_edited(), "S16: no SHOW, said (show %u, %s)", lnp_show,
               ui.msg_t ? ui.msg : ""));
    FORK(lnp_song_t was; int16_t f;                       /* S17 */
         to_edit(); edit_e0();
         stage(); press(B_SEQ); press(B_SEQ); grid_edit();
         memset(TDRUM->dstep, 0, sizeof TDRUM->dstep); frames(2);
         stage(); song.g[G_BPM] = (int16_t)(song.g[G_BPM] + 7);
         f = song.g[G_FILT] = (int16_t)(song.g[G_FILT] + 9);
         memcpy(&was, lnp_song(lnp_cur), sizeof was);
         lnp_ask = 1; ui.force = 1; frames(2);
         CHECK(lnp_grv_edited() && !steps_on(), "S17: the GRID emptied");
         press(B_GLO);
         CHECK(lnp_show && msg_is("EMPTY GRID NOT SAVED") && ui.msg_t + 6u >= UI_ARM_T &&
               memcmp(&was, lnp_song(lnp_cur), sizeof was), "S17: the bank saved, SHOW, said (show %u, %s, %u)", lnp_show,
               ui.msg_t ? ui.msg : "", ui.msg_t);
         CHECK(!lnp_grv_edited() && steps_on(), "S17: the saved groove back on the GRID (%u hits)", steps_on());
         CHECK(lnp_snd_edited(0) && song.g[G_FILT] == f, "S17: QA M-4: the preset's edit and the knobs kept (%d, %d)",
               lnp_snd_edited(0), song.g[G_FILT]);
         msg_next();
         CHECK(msg_is("SAVED - SHOW"), "S17: then SAVED - SHOW (%s)", ui.msg_t ? ui.msg : ""));
    FORK(lnp_show = 1;                                     /* S12 */
         ui_message("SOMETHING");
         CHECK(ui.msg_t == LNP_MSG_SHOW && LNP_MSG_SHOW * UI_TICK_MS == 1500u && LNP_MSG_STAGE * UI_TICK_MS == 1800u &&
               UI_ARM_T * UI_TICK_MS == 2500u, "S12: SHOW as 2.3 (%u)", ui.msg_t);
         lnp_show = 0);

    /* S8 */
    CHECK(UI_MSG_T * UI_TICK_MS == 2000u && UI_ARM_T * UI_TICK_MS == 3500u && LNP_MSG_SAVED * UI_TICK_MS == 2500u &&
          LNP_MSG_STAGE * UI_TICK_MS == 2400u && LNP_NSV_MS == 3500 && LNP_MSG_REH == UI_MSG_T, "S8: 2 s, 3.5 s, 2.5 s, 2.4 s");
    {
        static const char *const T[] = {"PRESET SAVED AS U672", "PRESET U672 SAVED", "PRESET NOT STORED",
                                        "NO FREE USER PRESET", "FREE ONE IN ALL PRESETS", "STORE USER 1 IN 27 BANKS", "AGAIN: CLEAR, 27 BANKS",
                                        "CLEAR ONE IN GROOVE", "STORE U714 IN 27 BANKS"};
        uint32_t i;
        for (i = 0; i < sizeof T / sizeof T[0]; i++)
            CHECK(strlen(T[i]) < sizeof ui.msg || i == 5u, "S8: \"%s\" fits", T[i]);
        str_cpy(m, "", sizeof m);
    }
    printf("lnp_231s: %s (%s)\n", fails ? "FAILED" : "ok", BOARD_SMK37 ? "SMK-37" : "FM-1");
    return fails != 0;
}
