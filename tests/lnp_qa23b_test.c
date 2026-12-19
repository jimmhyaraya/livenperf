/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.3 (QA matriz v23 on 2.2, second pass): on the real firmware (the editor's harness, the FM-1;
 * -DBOARD_SMK37=1 the SMK-37's panel through the same roles), each case in its own process:
 *   Q7  the bank's header (BPM, SWING, KEY, SCALE; NAME's SIG, CHAR): a burst of knob steps writes no flash; the
 *       header saved once, 1.5 s after the last step, stopped (polled in an even ms: fm1_ms - (fm1_ms | 1) was
 *       0xFFFFFFFF, a save a step: QA M2)
 *   Q6  HOME held 0.7..3 s and let go: a tap (a level up), as a short one; 3 s: SHOW, its let-go nothing more; SHOW
 *       left with 3 s again, its let-go nothing more either
 *   Q13 KNOB 4's action list stops at its ends (QA MU-04): a detent left of the first never lands on ERASE / CLEAR /
 *       ENTRY (BANKS, BANK PRESETS, GROOVE, DRUM's RESET ALL); right of the last, the last
 *   Q10 (SMK) PRESETS' pads on the drums' pages (GROOVE, GRID, KIT, DRUM): the preset chosen, said, the page kept; the
 *       drums left (ENV): the keys on the preset the pad chose
 *   Q9  GRID: a key writes its step (SLOOP's step entry, the title EDITED): the hit written is heard as it is written
 *       (an audition of the row's drum), a hit cleared silent */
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
static void knob(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(3); fm1_ms += 500; frames(2); }
static void knob_now(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(1); }   /* (a turn: no rest after) */
static uint32_t g_now(void) { return lnp_stage ? 0xFFFFu : ui.home ? 0xFFFEu : cur_page()->graph; }
static void stage(void) { lnp_stage = 1; ui.home = 0; ui.force = 1; frames(4); ui.msg_t = 0; }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
                           fails++; } } while (0)
#define FORK(...) do { int st_; fflush(stdout); pid_t p_ = fork(); if (!p_) { fails = 0; __VA_ARGS__; fflush(stdout); \
                       _exit(fails ? 1 : 0); } waitpid(p_, &st_, 0); if (!WIFEXITED(st_) || WEXITSTATUS(st_)) fails++; } while (0)
#define WR() (fl_erases + fl_progs)
static int msg_is(const char *m) { return ui.msg_t && !strcmp(ui.msg, m); }

/* Q7: on page g, n steps of knob e, one a frame (16 ms: a fast turn), even ms and odd ms; no write during the burst,
 * the header saved once after the rest, nothing more after */
static void q7_burst(uint32_t g, uint32_t e, int32_t dir, uint32_t n, uint32_t odd)
{
    uint32_t i, w0, w1, b0 = (uint32_t)song.g[G_BPM];
    lnp_open_graph(g); frames(2);
    fm1_ms += 2000; frames(2);                           /* (whatever opening the page left: saved first) */
    fm1_ms = (fm1_ms & ~1u) | odd;
    w0 = WR();
    for (i = 0; i < n; i++) {                            /* (the main loop polls in the step's own ms, as on the unit) */
        ENC_ADD(e, (i & 1u) && g == GR_LNAME && e == EN_K3 ? -dir : dir);
        ui_input(); lnp_poll();
        frames(1);
    }
    w1 = WR();
    CHECK(w1 == w0 && lnp_hdr_t0, "Q7: %s KNOB %u, %u steps in %u ms (%s ms): %u flash writes, none expected", cur_page()->title,
          e - EN_K1 + 1u, n, n * 16u, odd ? "odd" : "even", w1 - w0);
    fm1_ms += 1600; frames(3);
    CHECK(WR() > w1 && !lnp_hdr_t0, "Q7: %s KNOB %u: saved once after the rest (%u writes, t0 %u)", cur_page()->title,
          e - EN_K1 + 1u, WR() - w1, lnp_hdr_t0);
    if (g == GR_LSONG && e == EN_K1)
        CHECK(lnp_song(lnp_cur)->bpm == song.g[G_BPM] && song.g[G_BPM] != (int16_t)b0, "Q7: the BPM stored (%d)",
              song.g[G_BPM]);
}

static void home_for(uint32_t ms) { bdown(B_HOME); frames(ms / 16u); bup(B_HOME); frames(3); }
static uint32_t q6_after(uint32_t g, uint32_t ms)    /* from page g, HOME held ms: where it lands (a fork) */
{
    int st;
    pid_t p;
    fflush(stdout);
    if (!(p = fork())) {
        lnp_open_graph(g); frames(3);
        home_for(ms);
        _exit((int)(g_now() & 0xFFu) ^ (lnp_show ? 0x80 : 0));
    }
    waitpid(p, &st, 0);
    return WIFEXITED(st) ? (uint32_t)WEXITSTATUS(st) : 0xFFFu;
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
    frames(5);
    stage();
    CHECK(lnp_cur != LNP_NONE && !song.playing, "a bank loaded, stopped");

    /* Q7 */
    FORK(q7_burst(GR_LSONG, EN_K1, 1, 10, 0); q7_burst(GR_LSONG, EN_K1, 1, 10, 1));
    FORK(q7_burst(GR_LSONG, EN_K3, 1, 25, 0));           /* KEY: round the 12 twice, and one */
    FORK(q7_burst(GR_LSONG, EN_K2, 1, 8, 0); q7_burst(GR_LSONG, EN_K4, 1, 4, 0));
    FORK(q7_burst(GR_LNAME, EN_K1, 1, 3, 0); q7_burst(GR_LNAME, EN_K3, 1, 13, 0));

    /* Q6 */
    {
        static const uint32_t G[] = {GR_LSONG, GR_LNAME, GR_LGRV};
        static const uint32_t MS[] = {800, 1500, 2600};
        uint32_t j, tap, at;
        for (i = 0; i < sizeof G / sizeof G[0]; i++) {
            tap = q6_after(G[i], 48);
            CHECK(tap != (G[i] & 0xFFu), "Q6: graph %x: a HOME tap goes somewhere (%x)", G[i], tap);
            for (j = 0; j < sizeof MS / sizeof MS[0]; j++) {
                at = q6_after(G[i], MS[j]);
                CHECK(at == tap, "Q6: graph %x: HOME held %u ms: as a tap (%x, the tap %x)", G[i], MS[j], at, tap);
            }
        }
    }
    FORK(lnp_open_graph(GR_LSONG); frames(3);
         home_for(3300);
         CHECK(lnp_show && !lnp_show_list && g_now() == 0xFFFFu, "Q6: HOME held 3 s: SHOW, its let-go no tap (list %u)",
               lnp_show_list);
         home_for(3300);
         CHECK(!lnp_show && lnp_stage, "Q6: HOME held 3 s in SHOW: out of it, on STAGE (%x)", g_now());
         home_for(1000);
         CHECK(!lnp_show, "Q6: STAGE: HOME 1 s: no SHOW"));

    /* Q13 */
    {
        static const uint32_t G[] = {GR_LLIB, GR_LSND, GR_LGRV, GR_LSCN2, GR_LNAME};
        for (i = 0; i < sizeof G / sizeof G[0]; i++)
            FORK(const lnp_acts_t *t;
                 lnp_open_graph(G[i]); frames(3);
                 t = lnp_acts();
                 CHECK(t && lnp_act == 0u, "Q13: graph %x: an action list, on its first (%u)", G[i], lnp_act);
                 if (t) {
                     knob(EN_K4, -1);
                     CHECK(lnp_act == 0u && !ui.arm, "Q13: %s: KNOB 4 -1 on the first: the first still (%s)", cur_page()->title,
                           lnp_act_name(t));
                     knob(EN_K4, -5);
                     CHECK(lnp_act == 0u, "Q13: %s: -5: the first still (%s)", cur_page()->title, lnp_act_name(t));
                     knob(EN_K4, 20);
                     CHECK(lnp_act == t->n - 1u, "Q13: %s: +20: the last (%u of %u)", cur_page()->title, lnp_act, t->n);
                     knob(EN_K4, 1);
                     CHECK(lnp_act == t->n - 1u, "Q13: %s: past the last: the last still (%u)", cur_page()->title, lnp_act);
                     knob(EN_K4, -1);
                     CHECK(lnp_act == (t->n > 1u ? t->n - 2u : 0u), "Q13: %s: one back (%u)", cur_page()->title, lnp_act);
                 });
    }
    FORK(stage(); press(B_SEQ); press(B_SEQ); press(B_SEQ); press(B_SEQ);   /* DRUM: none, RESET, RESET ALL */
         CHECK(on_drum_page() && drum_page == 2u && !lnp_drst, "Q13: DRUM, KNOB 4 none (%u %u)", drum_page, lnp_drst);
         knob(EN_K4, -1);
         CHECK(!lnp_drst, "Q13: DRUM: KNOB 4 -1 on none: none still, not RESET ALL (%u)", lnp_drst);
         knob(EN_K4, 5);
         CHECK(lnp_drst == 2u, "Q13: DRUM: +5: RESET ALL, the last (%u)", lnp_drst);
         knob(EN_K4, 1);
         CHECK(lnp_drst == 2u, "Q13: DRUM: past the last: RESET ALL still (%u)", lnp_drst));

    /* Q9 */
    FORK(uint32_t heard, k, idx, had, j;
         stage(); press(B_SEQ); press(B_SEQ);
         CHECK(on_drum_page() && !drum_page && grid_keys_on(), "Q9: GRID, the keys its steps");
         drum_cursor = 0; idx = 0;
         for (j = 0; j < 2u; j++) {
             had = dstep_has(&TDRUM->dstep[idx], drum_lane) != 0;
             heard = 0;
             aud_lanes = 0;
             fm1_in.notes |= 1u;
#if BOARD_SMK37
             fm1_in.notes_pressed |= 1u;
#endif
             for (k = 0; k < 4u; k++) {
                 frames(1);
                 heard |= aud_lanes;
             }
             fm1_in.notes &= ~1u; frames(3);
             CHECK((dstep_has(&TDRUM->dstep[idx], drum_lane) != 0) == !had, "Q9: the key turned step 1 over (%u)", had);
             if (!had)
                 CHECK(heard == 1u << drum_lane, "Q9: the hit written heard: lane %u (%x)", drum_lane, heard);
             else
                 CHECK(!heard, "Q9: a hit cleared: silent (%x)", heard);
             if (!j)
                 CHECK(lnp_grv_edited(), "Q9: the GRID EDITED");
         });

#if BOARD_SMK37
    /* (2.3.1, Jim) the GRID's pads in reading order: the top row (hardware pads 0-7) steps 1-8, the bottom (8-15) 9-16 */
    FORK(uint32_t p;
         lnp_smk_play = 0;                               /* (the pads' STAGE mode: on the GRID, its steps; PRESETS: Q10) */
         stage(); press(B_SEQ); press(B_SEQ);
         CHECK(on_drum_page() && !drum_page && grid_keys_on() && smk_pad_grid, "G231: GRID: the pads in reading order");
         drum_cursor = 0;
         for (p = 0; p < 16u; p += 8u) {
             uint32_t idx = p, had = dstep_has(&TDRUM->dstep[idx], drum_lane) != 0;
             smk__padq(p, 100), frames(3), smk__padq(p, 0), frames(3);
             CHECK((dstep_has(&TDRUM->dstep[idx], drum_lane) != 0) == !had, "G231: pad %u (%s row) turned step %u over",
                   p + 1u, p < 8u ? "top" : "bottom", idx + 1u);
         }
         stage();
         CHECK(!smk_pad_grid, "G231: STAGE: the pads as before"));
#endif

    /* Q10 */
#if BOARD_SMK37
    {
        uint32_t n;
        for (n = 1; n <= 4u; n++)
            FORK(uint32_t p, p0 = lnp_place, j, dp, g;
                 lnp_smk_play = 2;
                 stage();
                 for (j = 0; j < n; j++)
                     press(B_SEQ);
                 g = g_now(), dp = drum_page;
                 CHECK(n == 1u ? g == GR_LGRV : on_drum_page(), "Q10: SEQ x%u: a drums' page (%x)", n, g);
                 for (p = 0; p < 16u && (p == p0 || lnp_list_pos(p) == LNP_NONE); p++)
                     ;
                 CHECK(p < 16u, "Q10: another preset to choose");
                 ui.msg_t = 0;
                 smk__padq(p, 100), frames(3), smk__padq(p, 0), frames(3);
                 CHECK(lnp_place == p, "Q10: SEQ x%u: pad %u: its preset chosen (%u)", n, p + 1u, lnp_place);
                 CHECK(g_now() == g && (n == 1u || (on_drum_page() && drum_page == dp && is_drum(TSEL))),
                       "Q10: SEQ x%u: pad %u: the page kept (%x, was %x)", n, p + 1u, g_now(), g);
                 CHECK(ui.msg_t && !strncmp(ui.msg, "PRESET ", 7), "Q10: SEQ x%u: said (%s)", n, ui.msg_t ? ui.msg : "");
                 press(B_ENV);
                 CHECK(!on_drum_page() && song.sel < NPART && lnp_tsnd[song.sel] == p,
                       "Q10: SEQ x%u: ENV: the chosen preset's (%u, %u)", n, song.sel, song.sel < NPART ? lnp_tsnd[song.sel] : 99u));
    }
#endif

    printf(fails ? "lnp_qa23b: %d FAILED\n" : "lnp_qa23b: all passed\n", fails);
    return fails != 0;
}
