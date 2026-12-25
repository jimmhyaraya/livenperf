/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.3 (QA on 2.2 7d63fec1, matriz v23: mal-uso MU-01 / MU-02 / MU-03, cambios C-01 / C-02 / C-04, smk-fm1
 * G1 / M3 / M4 / M5), on the real firmware (the editor's harness, the FM-1; -DBOARD_SMK37=1 the SMK-37), each case in
 * its own process:
 *   Q1  BANK PRESETS (the lists' level 1): a preset edited, not stored: KNOB 1 or the presets' wheel against the end
 *       stop does nothing; a row away asks NOT SAVED: AGAIN TO GO, the turn that asked never answers, a detent after
 *       a rest goes; the preset's own row again gives the edit back. Nothing edited: at once, as before
 *   Q2  ARP's values (MODE ...) are the preset's: an edit of them is an edit (PRESET UNSTORED, NOT SAVED at a bank
 *       change, the player kept on STAGE's presets' wheel); its PAT (MODE PAT, the bank's) as before
 *   Q3  the GRID edited, SAVE held: a USER groove stored, the bank on it, the bank loaded again plays it; a groove
 *       chosen (not ROCK) and SAVE held: that one comes back
 *   Q4  a bank loaded (the power-on's first too): its own drum LEVEL / REVERB / DELAY, not the last bank's (lnp_drlink)
 *   Q12 (SMK) ENGINE's pad 16 RESET over an edit, rehearsal: asked first (PAD 16 AGAIN: RESET), the same pad again
 *       resets, another pad is a no; nothing to lose, or Show (nothing kept there): at once
 *   Q14 BANKS' ERASE on the bank loaded: the question names it (ERASE LOADED)
 *   Q15 NEW BANK named half way, HOME: the name it had when made, not the half one */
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
static uint32_t g_now(void) { return lnp_stage ? 0xFFFFu : ui.home ? 0xFFFEu : cur_page()->graph; }
static void stage(void) { lnp_stage = 1; ui.home = 0; ui.force = 1; frames(4); ui.msg_t = 0; }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_qa23a: FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); \
                           printf("\n"); fails++; } } while (0)
#define FORK(...) do { int st_; fflush(stdout); pid_t p_ = fork(); if (!p_) { fails = 0; __VA_ARGS__; fflush(stdout); \
                       _exit(fails ? 1 : 0); } waitpid(p_, &st_, 0); if (!WIFEXITED(st_) || WEXITSTATUS(st_)) fails++; } while (0)
static int msg_is(const char *m) { return ui.msg_t && !strcmp(ui.msg, m); }
static const char *msg(void) { return ui.msg_t ? ui.msg : ""; }
static int16_t atk0;                                     /* the edit's value (track 1's ATK) */
static void edit_preset(void)                            /* a preset's edit, not stored; the bank as saved */
{
    trk[0].p[P_ATK] = (int16_t)(trk[0].p[P_ATK] < 60 ? trk[0].p[P_ATK] + 20 : trk[0].p[P_ATK] - 20);
    atk0 = trk[0].p[P_ATK];
    frames(2);
}
static uint32_t steps_on(void)
{
    uint32_t i, l, n = 0;
    for (i = 0; i < NSTEP; i++)
        for (l = 0; l < DRUM_LANES; l++)
            n += dstep_has(&TDRUM->dstep[i], l) != 0;
    return n;
}
static void drums_to(uint32_t ix)                        /* the bank's drums: 0 OFF, 1 KEYS, 1 + g */
{
    lnp_scn[0].drum = (uint8_t)(ix ? (ix - 1u) << 1 | 1u : 0u);
    lnp_scene_apply(0, 1);
    frames(2);
}
static void lists_on_row(uint32_t r)                     /* BANK PRESETS (STAGE > SAVE), its row r the preset playing */
{
    stage();
    track_select(0);
    lnp_place = (uint8_t)r;
    lnp_tsnd[0] = (uint8_t)r;
    frames(2);
    press(B_SAVE);
}

int main(void)
{
    uint32_t i, c;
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
    }
    lnp_set_save();
    if (lnp_cur == LNP_NONE)
        lnp_load_now(lnp_set.slot[0]);
    frames(5);
    stage();
    c = lnp_cur;
    CHECK(lnp_cur != LNP_NONE && lnp_set.n >= 2u && !lnp_unsaved() && !lnp_any_snd_edited(),
          "a bank loaded, two in the list, nothing edited (%u)", lnp_set.n);
    CHECK(lnp_tsnd[0] == 0u && lnp_snd_kind(lnp_song(c), 0) == LNP_SND_PART && lnp_snd_kind(lnp_song(c), 1) == LNP_SND_PART,
          "track 1 on place 1; places 1 and 2 presets (%u)", lnp_tsnd[0]);

    /* Q1 */
    FORK(lists_on_row(0); edit_preset();
         CHECK(g_now() == GR_LSND && lnp_snd_sel == 0u && lnp_snd_edited(0), "BANK PRESETS on row 1, the preset edited");
         knob(EN_K1, -1);
         CHECK(lnp_snd_sel == 0u && trk[0].p[P_ATK] == atk0 && lnp_snd_edited(0) && !msg_is("NOT SAVED: AGAIN TO GO"),
               "Q1: KNOB 1 against the end stop: nothing, the edit kept (%d, %d; %s)", trk[0].p[P_ATK], atk0, msg());
         knob(EN_SELECT, -1);
         CHECK(lnp_snd_sel == 0u && trk[0].p[P_ATK] == atk0 && lnp_snd_edited(0),
               "Q1: the presets' wheel against the end stop: nothing, the edit kept (%d)", trk[0].p[P_ATK]);
         press(B_HOME); frames(2);
         CHECK(lnp_stage && trk[0].p[P_ATK] == atk0 && lnp_snd_edited(0), "Q1: HOME: STAGE, the edit there (%d)",
               trk[0].p[P_ATK]));
    FORK(lists_on_row(0); edit_preset();
         fm1_ms += 600; knob_now(EN_K1, 1); frames(2);
         CHECK(lnp_snd_sel == 0u && trk[0].p[P_ATK] == atk0 && msg_is("NOT SAVED: AGAIN TO GO"),
               "Q1: KNOB 1 a row away, the preset edited: NOT SAVED asked, nothing heard (%u, %s)", lnp_snd_sel, msg());
         fm1_ms += 100; knob_now(EN_K1, 1); frames(2);
         CHECK(lnp_snd_sel == 0u && trk[0].p[P_ATK] == atk0, "Q1: the turn that asked never answers it (%u)", lnp_snd_sel);
         fm1_ms += 600; knob_now(EN_K1, 1); frames(2);
         CHECK(lnp_snd_sel == 1u && !msg_is("NOT SAVED: AGAIN TO GO"), "Q1: a detent after a rest: the next row (%u)",
               lnp_snd_sel);
         fm1_ms += 600; knob_now(EN_K1, -1); frames(2);
         CHECK(lnp_snd_sel == 0u && trk[0].p[P_ATK] == atk0 && lnp_snd_edited(0),
               "Q1: row 1 again: the edit given back (%d, %d)", trk[0].p[P_ATK], atk0);
         press(B_HOME); frames(2);
         CHECK(lnp_stage && trk[0].p[P_ATK] == atk0 && lnp_tsnd[0] == 0u, "Q1: HOME: the edit kept (%d)", trk[0].p[P_ATK]));
    FORK(lists_on_row(0); edit_preset();
         fm1_ms += 600; knob_now(EN_SELECT, 1); frames(2);
         CHECK(lnp_snd_sel == 0u && trk[0].p[P_ATK] == atk0 && msg_is("NOT SAVED: AGAIN TO GO"),
               "Q1: the presets' wheel a row away: NOT SAVED asked (%u, %s)", lnp_snd_sel, msg());
         fm1_ms += 600; knob_now(EN_SELECT, 1); frames(2);
         CHECK(lnp_snd_sel == 1u, "Q1: the wheel again after a rest: the next row (%u)", lnp_snd_sel));
    FORK(lists_on_row(0); edit_preset();                 /* (another control: a no) */
         fm1_ms += 600; knob_now(EN_K1, 1); frames(2);
         CHECK(msg_is("NOT SAVED: AGAIN TO GO"), "Q1: asked (%s)", msg());
         fm1_ms += 600; knob_now(EN_K3, 1); frames(2);
         fm1_ms += 600; knob_now(EN_K1, 1); frames(2);
         CHECK(lnp_snd_sel == 0u && msg_is("NOT SAVED: AGAIN TO GO") && trk[0].p[P_ATK] == atk0,
               "Q1: KNOB 3 between: asked again, not gone (%u, %s)", lnp_snd_sel, msg()));
    FORK(lists_on_row(0);                                /* (nothing edited: at once, as ever) */
         knob(EN_K1, 1);
         CHECK(lnp_snd_sel == 1u && !msg_is("NOT SAVED: AGAIN TO GO"), "Q1: nothing edited: the next row at once (%u)",
               lnp_snd_sel));

    /* Q2 */
    FORK(stage(); track_select(0); frames(2);
         trk[0].p[P_ARATE] = (int16_t)(trk[0].p[P_ARATE] ? 0 : 1); frames(2);   /* (2.4: RATE; the arp on/off is playing) */
         CHECK(lnp_snd_edited(0) && !strcmp(lnp_saved_msg(), "SAVED: PRESET UNSTORED"),
               "Q2: ARP's RATE edited: the preset edited (%s)", lnp_saved_msg());
         fm1_ms += 600; knob_now(EN_PRESET, 1); frames(2);
         CHECK(lnp_cur == c && msg_is("NOT SAVED: AGAIN TO GO"), "Q2: a bank change asks NOT SAVED (%u, %s)", lnp_cur,
               msg()));
    FORK(stage(); track_select(0); frames(2);
         trk[0].p[P_ARATE] = (int16_t)(trk[0].p[P_ARATE] > TP[P_ARATE].min ? trk[0].p[P_ARATE] - 1 : trk[0].p[P_ARATE] + 1);
         frames(2);
         CHECK(lnp_snd_edited(0), "Q2: ARP's RATE edited: the preset edited"));
    FORK(stage(); track_select(0); frames(2);
         trk[0].p[P_AMODE] = AM_PAT; frames(2);
         CHECK(!lnp_snd_edited(0), "Q2: MODE PAT: the bank's (lnp_unsaved), not the preset's edit"));
    FORK(stage(); track_select(0); frames(2);
         CHECK(!lnp_snd_edited(0) && !lnp_snd_edited(1) && !lnp_snd_edited(2), "Q2: as loaded: no arp edit");
         lnp_load_now(c); frames(3);
         CHECK(!lnp_any_snd_edited(), "Q2: the bank loaded again: nothing edited");
         for (i = 0; i < 4u; i++) { fm1_ms += 600; knob(EN_SELECT, 1); }
         CHECK(!lnp_any_snd_edited(), "Q2: STAGE's presets walked: nothing edited (%u)", lnp_place));

    /* Q3 */
    FORK(stage(); drums_to(2);
         CHECK(lnp_drum_grv() == 1u && steps_on(), "Q3: ROCK");
         for (i = 0; i < LNP_UGR; i++) if (lnp_ugr(i)) lnp_ugr_save(i, 1);
         lnp_drum_go(0, 1); frames(2);
         knob(EN_K3, dstep_has(&TDRUM->dstep[drum_cursor], drum_lane) ? -1 : 1);
         CHECK(lnp_grv_edited(), "Q3: the GRID edited");
         { uint32_t n = steps_on(), k = lnp_cur;
           hold(B_SAVE);
           CHECK(lnp_drum_grv() == LNP_NGROOVE + 1u && !lnp_grv_edited(), "Q3: SAVE held: USER 1, the bank on it (%u, %s)",
                 lnp_drum_grv(), msg());
           lnp_load_now(k); frames(3);
           CHECK(lnp_drum_grv() == LNP_NGROOVE + 1u && steps_on() == n, "Q3: loaded again: USER 1, its hits (%u, %u/%u)",
                 lnp_drum_grv(), steps_on(), n); });
    FORK(stage(); drums_to(4);
         { uint32_t g = lnp_drum_grv(), k = lnp_cur;
           CHECK(g == 3u, "Q3: the third groove chosen (%u)", g);
           hold(B_SAVE); frames(150);
           lnp_load_now(k); frames(3);
           CHECK(lnp_drum_grv() == g, "Q3: SAVE held, loaded again: the groove chosen, not ROCK (%u)", lnp_drum_grv()); });

    /* Q4 */
    FORK(uint32_t a = lnp_set.slot[0], b = lnp_set.slot[1];
         lnp_load_now(a); frames(3);
         TDRUM->p[P_LEVEL] = 100, TDRUM->p[P_REV] = 30; frames(2);
         CHECK(song.g[G_DRLVL] == 100 && song.g[G_DRREV] == 30, "Q4: the kit's level 100, reverb 30 (%d)", song.g[G_DRLVL]);
         CHECK(lnp_put(a, 1) == 0, "Q4: bank A saved");
         lnp_load_now(b); frames(3);
         TDRUM->p[P_LEVEL] = 60, TDRUM->p[P_REV] = 90; frames(2);
         CHECK(lnp_put(b, 1) == 0, "Q4: bank B saved");
         lnp_load_now(a); frames(3);
         CHECK(TDRUM->p[P_LEVEL] == 100 && song.g[G_DRLVL] == 100, "Q4: A again: 100 (%d)", TDRUM->p[P_LEVEL]);
         lnp_load_now(b); frames(3);
         CHECK(TDRUM->p[P_LEVEL] == 60 && song.g[G_DRLVL] == 60, "Q4: B again: 60 (%d)", TDRUM->p[P_LEVEL]);
         song.g[G_DRLVL] = 59, song.g[G_DRREV] = 89;     /* (power-on: the settings' values restored before the bank
                                                          * loads, not what lnp_drlink saw last) */
         lnp_boot(); frames(3);
         CHECK(lnp_cur == a && TDRUM->p[P_LEVEL] == 100 && song.g[G_DRLVL] == 100 && TDRUM->p[P_REV] == 30 &&
               song.g[G_DRREV] == 30, "Q4: power-on on A: its own level / reverb (%d %d, %d %d)", TDRUM->p[P_LEVEL],
               song.g[G_DRLVL], TDRUM->p[P_REV], song.g[G_DRREV]));

#if BOARD_SMK37
    /* Q12 */
    FORK(stage(); track_select(0); frames(2);
         { track_t *t = &trk[0];
           int16_t v8[LNP_EGV], e0;
           CHECK(lnp_eg_has(t) && lnp_eg_saved(t, v8), "Q12: track 1's engine has ENGINE's pads (%u)", t->eng_req);
           lnp_eg_tap(LNP_EG_RESET); frames(2);
           CHECK(msg_is("FM6 RESET") || strstr(msg(), "RESET"), "Q12: nothing edited: RESET at once (%s)", msg());
           t->p[P_E0] = e0 = (int16_t)(v8[0] > 0 ? v8[0] - 1 : v8[0] + 1); frames(2);
           lnp_eg_tap(LNP_EG_RESET); frames(2);
           CHECK(t->p[P_E0] == e0 && msg_is("PAD 16 AGAIN: RESET"), "Q12: edited: asked first, nothing reset (%d, %s)",
                 t->p[P_E0], msg());
           lnp_eg_tap(LNP_EG_RESET); frames(2);
           CHECK(t->p[P_E0] == v8[0], "Q12: pad 16 again: reset (%d, %d)", t->p[P_E0], v8[0]);
           t->p[P_E0] = e0; frames(2);
           lnp_eg_tap(LNP_EG_RESET); frames(2);
           lnp_eg_tap(0); t->p[P_E0] = e0; frames(2);
           lnp_eg_tap(LNP_EG_RESET); frames(2);
           CHECK(t->p[P_E0] == e0 && msg_is("PAD 16 AGAIN: RESET"), "Q12: another pad between: a no, asked again (%s)",
                 msg()); });
    FORK(stage(); track_select(0); frames(2);           /* (Show: nothing kept there, RESET at once as ever) */
         { track_t *t = &trk[0];
           int16_t v8[LNP_EGV];
           lnp_eg_saved(t, v8);
           lnp_show_enter(); frames(2);
           CHECK(lnp_show, "Q12: Show");
           t->p[P_E0] = (int16_t)(v8[0] > 0 ? v8[0] - 1 : v8[0] + 1); frames(2);
           lnp_eg_tap(LNP_EG_RESET); frames(2);
           CHECK(t->p[P_E0] == v8[0] && !msg_is("PAD 16 AGAIN: RESET"), "Q12: Show: RESET at once (%d, %s)", t->p[P_E0],
                 msg()); });
#endif

    /* Q14 */
    FORK(stage(); lnp_open_graph(GR_LLIB); frames(2);
         lnp_slot = (uint8_t)lnp_cur;
         lnp_knob(GR_LLIB, 2, 1); frames(1);
         CHECK(ui.arm && strstr(msg(), "ERASE LOADED") && lnp_used(lnp_cur), "Q14: ERASE on the bank loaded: named so (%s)",
               msg());
         lnp_knob(GR_LLIB, 2, 1); frames(1);
         CHECK(!lnp_used(lnp_slot) && lnp_cur == LNP_NONE, "Q14: asked again: erased (%u)", lnp_cur));
    FORK(stage(); lnp_open_graph(GR_LLIB); frames(2);
         lnp_slot = (uint8_t)lnp_set.slot[1];
         lnp_knob(GR_LLIB, 2, 1); frames(1);
         CHECK(ui.arm && strstr(msg(), "ERASE") && !strstr(msg(), "LOADED"), "Q14: another bank: as ever (%s)", msg()));

    /* Q15 */
    FORK(char nm0[13], nm1[13];
         stage(); lnp_name(lnp_cur, nm0);
         lnp_open_graph(GR_LSET); frames(2);
         lnp_pos = lnp_set.n; frames(1);
         press(B_SAVE);
         lnp_addk = 0xFFu; frames(1);
         press(B_SAVE); frames(2);
         CHECK(g_now() == GR_LNAME && lnp_newnm && lnp_cur != c, "Q15: NEW BANK made, its NAME (%x, %u)", g_now(), lnp_cur);
         { uint32_t k = lnp_cur;
           lnp_name(k, nm0);
           knob(EN_K3, 3); fm1_ms += 2000; frames(200);
           lnp_name(k, nm1);
           CHECK(strcmp(nm0, nm1), "Q15: a letter changed (%s -> %s)", nm0, nm1);
           press(B_HOME);
           CHECK(g_now() == GR_LSET && msg_is("NAME NOT SAVED") && !lnp_newnm, "Q15: HOME: BANK ORDER, NAME NOT SAVED (%x, %s)",
                 g_now(), msg());
           fm1_ms += 2000; frames(200);
           lnp_name(k, nm1);
           CHECK(lnp_used(k) && !strcmp(nm0, nm1), "Q15: HOME: the name it was made with (%s, %s; %s)", nm0, nm1, msg()); });

    printf(fails ? "lnp_qa23a: %d FAILED\n" : "lnp_qa23a: all passed\n", fails);
    return fails ? 1 : 0;
}
