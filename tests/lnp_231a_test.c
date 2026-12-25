/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.3.1 (the coordinator's list, the Auditor's notes on 2.3): on the real firmware (the editor's harness, the
 * FM-1; -DBOARD_SMK37=1 the SMK-37's panel through the same roles), each case in its own process:
 *   P1  MIDI CC 120 (ALL SOUND OFF) on PLAY's channel with LATCH on an arpeggio: the voices cut, LATCH off (said), the
 *       arpeggio silent for good (it played again ~800 ms later: Jim on 2.3); LATCH without an arp (KBD HOLD) the same
 *       with another track selected since LATCH went on: PLAY's channel still ends it
 *   P2  CC 123 (ALL NOTES OFF): LATCH stays on, its arpeggio plays on (the sustain's rule: what holds, holds)
 *   P3  MULTI, two channels on two tracks: 123 / 120 on one end that channel's notes and voices only, the other track
 *       sounds on; 120 ends what that track sent to MIDI OUT (a note-off goes out), not the other's
 *   G1  GLO's CLICK (TUNE, DUCK), changed just after an autosave: written ~2 s after the touch, not after the autosave's
 *       20 s gap; the stored working project holds it
 *   G2  ... never while playing: written once stopped
 *   M1  (-DLNP_SEQ_UI=1: SLOOP's menu, which LIVEnPERF's build stubs out) the menu closed during the COUNT IN, PLAY's
 *       wait for the 1 or in SHOW: nothing written then (settings_later); stopped: written at once (as before)
 *   B1  backup object 98 PUT: rc 0 only once the working project is written (the values stored), rc 2 for CLICK 1
 *       (REC: GLO offers OFF / ON) or 3 and a TUNE out of range (nothing changed), rc 3 playing, rc 6 in SHOW; GET sends
 *       a stored REC as OFF */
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
static void knob(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(3); }
static void stage(void) { lnp_stage = 1; ui.home = 0; ui.force = 1; frames(4); ui.msg_t = 0; }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
                           fails++; } } while (0)
#define FORK(...) do { int st_; fflush(stdout); pid_t p_ = fork(); if (!p_) { fails = 0; __VA_ARGS__; fflush(stdout); \
                       _exit(fails ? 1 : 0); } waitpid(p_, &st_, 0); if (!WIFEXITED(st_) || WEXITSTATUS(st_)) fails++; } while (0)
#define WR() (fl_erases + fl_progs)
static int msg_is(const char *m) { return ui.msg_t && !strcmp(ui.msg, m); }

#define MNOTE(ch, n, v) (midi_in_q[mi_w % MQ] = ((v) ? 0x09u : 0x08u) | (((v) ? 0x90u : 0x80u) | (ch)) << 8 | \
                         (uint32_t)(n) << 16 | (uint32_t)(v) << 24, mi_w++, frames(1))
#define MCC(ch, cc, v) (midi_in_q[mi_w % MQ] = 0x0Bu | (0xB0u | (ch)) << 8 | (uint32_t)(cc) << 16 | (uint32_t)(v) << 24, \
                        mi_w++, frames(1))

static uint32_t voices(const track_t *t)               /* the track's voices sounding */
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active != 0;
    return n;
}
static uint32_t heard_over(const track_t *t, uint32_t nf)   /* frames with a voice of t, over nf frames */
{
    uint32_t k = 0;
    while (nf--) {
        frames(1);
        k += voices(t) != 0u;
    }
    return k;
}
static uint32_t play_ch(void) { return song.g[G_ROUTE] >= 2 ? (uint32_t)song.g[G_ROUTE] - 2u : lnp_pch - 1u; }
static int held(uint32_t ti, uint32_t n) { return (mi_trk_held[ti][n >> 5] >> (n & 31u)) & 1u; }

/* P1 / P2: LATCH on track 0 (an arp: am), two notes played and let go over MIDI on PLAY's channel, then cc */
static void latch_case(int32_t am, uint32_t cc)
{
    uint32_t ch = play_ch();
    track_t *t;
    track_select(0); frames(2);
    t = TSEL;
    t->p[P_AMODE] = (int16_t)am;
    frames(2);
    lnp_latch_tgl(); frames(2);
    CHECK(lnp_latch && lnp_lat_p == t, "LATCH on track 0 (%x)", lnp_latch);
    MNOTE(ch, 60, 100); MNOTE(ch, 64, 100); MNOTE(ch, 60, 0); MNOTE(ch, 64, 0);
    CHECK(heard_over(t, 90) > 20u, "LATCH (arp %d): the notes let go sound on", am);
    ui.msg_t = 0;
    MCC(ch, cc, 0);
    if (cc == 120u) {
        frames(1);
        CHECK(!lnp_latch && !lnp_lat_p && msg_is("LATCH OFF"), "120: LATCH off, said (%x, %s)", lnp_latch, ui.msg);
        CHECK(!t->nheld && !kh_any(t), "120: the arpeggio's and KBD HOLD's notes gone (%u)", t->nheld);
        CHECK(heard_over(t, 180) == 0u, "120 (arp %d): silent for 3 s (the arpeggio played again ~800 ms later)", am);
    } else {
        CHECK(lnp_latch && lnp_lat_p == t, "123: LATCH stays on (%x)", lnp_latch);
        CHECK(heard_over(t, 90) > 20u, "123 (arp %d): what LATCH holds sounds on", am);
    }
}

/* P3: MULTI: tracks 0 and 1 on their own channels A, B (route 0) */
#define CHA 4u
#define CHB 5u
static void multi_two(void)
{
    lnp_multi = 1;
    lnp_rmt_sync();
    song.g[G_CH1] = CHA + 1u, song.g[G_CH2] = CHB + 1u;
    frames(3);
    CHECK(!song.g[G_ROUTE] && midi_own(CHA) == &trk[0] && midi_own(CHB) == &trk[1], "MULTI: A track 0's, B track 1's "
          "(route %d)", song.g[G_ROUTE]);
    trk[0].p[P_AMODE] = trk[1].p[P_AMODE] = 0;
    trk[0].p[P_MUTE] = trk[1].p[P_MUTE] = 0, song.solo = 0, lnp_hush = 0;   /* (a bank's track 1 may be silent) */
    MNOTE(CHA, 60, 100); MNOTE(CHB, 67, 100);
    frames(2);
    CHECK(held(0, 60) && held(1, 67) && voices(&trk[0]) && voices(&trk[1]), "MULTI: both held, both sound");
}

/* G1 / G2: the working project as stored, its CLICK */
static int stored_click(void)
{
    static project_t q;
    int n = st_load(OBJ_AUTOSAVE, &proj_tmp, sizeof proj_tmp);
    return proj_import(&q, &proj_tmp, n) ? q.g[G_CLOCK] : -1;
}
/* G1 / G2: GLO's CLICK turned (GLOBAL's KNOB 1), an autosave just done */
static void click_turn(int32_t s)
{
    press(B_GLO);
    CHECK(cur_fam() == FAM_GLO && cur_page()->id[0] == G_CLOCK, "GLO: GLOBAL, CLICK on KNOB 1 (%s)", cur_page()->title);
    autosave_ms = fm1_ms;                                /* (an autosave this moment: its 20 s gap from now) */
    knob(EN_K1, s);
}

static uint32_t put98(int click, int tune, int duck)
{
    uint8_t r[10] = {'G', 1, 3, 0};
    r[4] = (uint8_t)click, r[5] = (uint8_t)((uint16_t)click >> 8);
    r[6] = (uint8_t)tune, r[7] = (uint8_t)((uint16_t)tune >> 8);
    r[8] = (uint8_t)duck, r[9] = (uint8_t)((uint16_t)duck >> 8);
    return lnp_on_bk_commit(98u, r, sizeof r);
}

int main(void)
{
    uint32_t i;
    harness_init();
    frames(10);
#if !LNP_SEQ_UI                                          /* (SLOOP's menu is only in the LNP_SEQ_UI build: M1 alone) */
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
    fm1_ms += 30000; frames(130);                        /* (whatever the start left: written) */
    CHECK(lnp_cur != LNP_NONE && !song.playing, "a bank loaded, stopped");

    /* P1, P2 */
    FORK(latch_case(1, 120u));
    FORK(latch_case(0, 120u));
    FORK(latch_case(1, 123u));
    FORK(uint32_t ch = play_ch();                        /* (LATCH on track 0, track 1 selected since: PLAY's channel) */
         track_select(0); frames(2);
         TSEL->p[P_AMODE] = 1; frames(2);
         lnp_latch_tgl(); frames(2);
         MNOTE(ch, 60, 100); MNOTE(ch, 60, 0);
         track_select(1); frames(2);
         CHECK(lnp_latch && heard_over(&trk[0], 90) > 20u, "LATCH on track 0, track 1 selected: sounds on");
         MCC(ch, 120u, 0); frames(1);
         CHECK(!lnp_latch && !trk[0].nheld && heard_over(&trk[0], 120) == 0u, "120 on PLAY's channel: LATCH off, track 0 "
               "silent (%x)", lnp_latch));

    /* P3 */
    FORK(multi_two();
         MCC(CHA, 123u, 0); frames(2);
         CHECK(!held(0, 60) && held(1, 67), "123 on A: A's note ended, B's held (%u %u)", held(0, 60), held(1, 67));
         CHECK(voices(&trk[1]), "123 on A: track 1 sounds on"));
    FORK(multi_two();
         mo_r = mo_w;
         mo_set[0][1] |= 1u << 8, mo_ch[0] = (uint8_t)CHA;   /* (note 40 out on A, note 41 out on B: as the arp sent) */
         mo_set[1][1] |= 1u << 9, mo_ch[1] = (uint8_t)CHB;
         MCC(CHA, 120u, 0); frames(2);
         CHECK(!voices(&trk[0]) && voices(&trk[1]) && held(1, 67), "120 on A: track 0 silent, track 1 sounds on "
               "(%u %u)", voices(&trk[0]), voices(&trk[1]));
         {
             uint32_t k, off = 0;
             for (k = mo_r; k != mo_w; k++)
                 off += midi_out_q[k % MQ] == (0x08u | (0x80u | CHA) << 8 | 40u << 16);
             CHECK(off == 1u && !mo_set[0][1] && ((mo_set[1][1] >> 9) & 1u), "120 on A: track 0's MIDI OUT note ended "
                   "(%u note-offs), track 1's not", off);
         }
         MCC(CHB, 120u, 0); frames(2);
         CHECK(!voices(&trk[1]) && !held(1, 67), "120 on B: track 1 silent too"));

    /* G1: stopped: written within ~2 s of the touch, not after the 20 s gap */
    FORK(uint32_t w0, t0, k;
         int c0 = stored_click();
         song.g[G_CLOCK] = 0;
         stage(); fm1_ms += 30000; frames(130);
         CHECK(stored_click() == 0, "CLICK OFF stored first (%d, was %d)", stored_click(), c0);
         click_turn(1);
         CHECK(song.g[G_CLOCK] == 2, "CLICK ON (%d)", song.g[G_CLOCK]);
         w0 = WR(); t0 = fm1_ms;
         for (k = 0; k < 200u && stored_click() != 2; k++)
             frames(1);
         CHECK(stored_click() == 2 && WR() > w0 && fm1_ms - t0 <= 3000u, "CLICK ON stored %u ms after the touch "
               "(%d; ~2 s wanted, the autosave's gap 20 s)", fm1_ms - t0, stored_click());
         CHECK(fm1_ms - t0 >= 1000u, "... not before the knob rests (%u ms)", fm1_ms - t0));

    /* G2: playing: nothing; stopped: written */
    FORK(uint32_t w0, t0, k;
         song.g[G_CLOCK] = 0;
         stage(); fm1_ms += 30000; frames(130);
         press(B_PLAY); frames(10);
         CHECK(song.playing, "playing");
         click_turn(1);
         w0 = WR();
         frames(300);
         CHECK(WR() == w0 && stored_click() == 0, "playing: nothing written in 5 s (%u writes)", WR() - w0);
         press(B_GLO); press(B_PLAY); frames(4);
         CHECK(!song.playing, "stopped");
         t0 = fm1_ms;
         for (k = 0; k < 250u && stored_click() != 2; k++)
             frames(1);
         CHECK(stored_click() == 2 && fm1_ms - t0 <= 3500u, "stopped: CLICK ON stored %u ms after STOP", fm1_ms - t0));

#else
    stage();
    fm1_ms += 30000; frames(130);
    /* M1 */
    {
        static const char *const W[4] = {"stopped", "COUNT IN", "WAIT 1", "SHOW"};
        for (i = 0; i < 4u; i++)
            FORK(uint32_t w0;
                 stage();
                 settings.palette = (uint8_t)((settings.palette + 1u) % NPALETTES);   /* (a setting changed in the menu) */
                 ui.menu = 1;
                 settings_later = 0;
                 if (i == 1u) ci_on = 1;
                 if (i == 2u) lnp_w1 = 1;
                 if (i == 3u) lnp_show = 1;
                 w0 = WR();
                 menu_close();
                 if (!i) {
                     CHECK(WR() > w0, "the menu closed stopped: the settings written at once");
                 } else {
                     CHECK(WR() == w0 && settings_later, "the menu closed (%s): nothing written, later (%u)", W[i],
                           WR() - w0);
                     ci_on = 0, lnp_w1 = 0;
                     if (i == 3u) {
                         frames(200);
                         CHECK(WR() == w0, "SHOW: still nothing written (%u)", WR() - w0);
                         lnp_show = 0;
                     }
                     ui_input_ms = fm1_ms - 10000u;
                     frames(400);
                     CHECK(WR() > w0, "%s over: the settings written", W[i]);
                 });
    }
#endif
#if !LNP_SEQ_UI
    /* B1 */
    FORK(uint32_t w0, rc;
         stage(); song.g[G_CLOCK] = 0, song.g[G_TUNE] = 0, song.g[G_DUCK] = 0;
         fm1_ms += 30000; frames(130);
         w0 = WR();
         rc = put98(2, 7, 40);
         CHECK(rc == 0u && WR() > w0 && song.g[G_CLOCK] == 2 && song.g[G_TUNE] == 7 && song.g[G_DUCK] == 40,
               "98 PUT: rc %u, written (%u)", rc, WR() - w0);
         CHECK(stored_click() == 2, "98 PUT: the stored project holds CLICK ON at the answer (%d)", stored_click());
         w0 = WR();
         CHECK(put98(2, 7, 40) == 0u && WR() == w0, "98 PUT again, the same: rc 0, nothing written (%u)", WR() - w0);
         CHECK(put98(1, 0, 0) == 2u && song.g[G_CLOCK] == 2 && song.g[G_TUNE] == 7, "98 PUT CLICK 1 (REC): rc 2, nothing "
               "changed");
         CHECK(put98(3, 0, 0) == 2u && put98(-1, 0, 0) == 2u, "98 PUT CLICK 3, -1: rc 2");
         CHECK(put98(0, 51, 0) == 2u && put98(0, 0, 128) == 2u && song.g[G_CLOCK] == 2, "98 PUT TUNE 51, DUCK 128: rc 2");
         CHECK(put98(0, -50, 127) == 0u && stored_click() == 0, "98 PUT CLICK OFF, TUNE -50, DUCK 127: rc 0, stored");
         {
             uint32_t len = 0;
             const uint8_t *b;
             song.g[G_CLOCK] = 1;
             b = lnp_on_bk_obj(98u, &len);
             CHECK(b && len == 10u && b[4] == 0 && b[5] == 0, "98 GET: a stored REC sent as OFF (%u)", b ? b[4] : 99u);
             song.g[G_CLOCK] = 2;
             b = lnp_on_bk_obj(98u, &len);
             CHECK(b && b[4] == 2, "98 GET: ON as 2");
         }
         lnp_show = 1;
         CHECK(put98(2, 0, 0) == 6u, "98 PUT in SHOW: rc 6");
         lnp_show = 0;
         press(B_PLAY); frames(5);
         CHECK(song.playing && put98(2, 0, 0) == 3u, "98 PUT playing: rc 3"));
#endif

    /* (2.6, UX on the VIBE) FX held in Show, Show left, FX let go before 1 s: still STAGE, no FX page; a tap later is one */
    FORK(stage(); lnp_show_enter(); frames(5); bdown(B_FX); frames(4); lnp_show_exit(); frames(4); bup(B_FX); frames(4);
         CHECK(lnp_stage && !lnp_show, "FX let go after Show: STAGE");
         stage(); press(B_FX);
         CHECK(!lnp_stage && cur_page()->fam == FAM_FX, "FX tapped in rehearsal: its page"));

    printf(fails ? "lnp_231a: %d FAILED\n" : "lnp_231a: ok\n", fails);
    return fails ? 1 : 0;
}
