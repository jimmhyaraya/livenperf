/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0: the pads' four modes and the faders' table on a board that is not the SMK-37 (LNP_PADS, LNP_FADERS on
 * the FM-1's host build, as a port sets them: the VIBE), through the API a port calls (lnp_pads.c):
 *   1. a unit as new: SOUNDS; the mode steps STAGE -> PLAY -> SOUNDS -> SONG+TRACKS and round
 *   2. away from STAGE in STAGE mode: a pad is the white key n (not taken, its release not taken either)
 *   3. STAGE: T1..DR select, PUNCH and DROP while held, LATCH toggles; the lights by pad number (the selected track full)
 *   4. SOUNDS: pad n the song's sound n into the selected track
 *   5. PLAY: a note on the selected track, its pressure, its release
 *   6. SONG+TRACKS: a track pad held 0.5 s mutes it, a tap selects
 *   7. the faders: pickup (no jump: the message says which way), caught, the dead band, a new context caught again
 * On the editor harness's RAM flash; the main loop's lnp_pads_poll after ui_leds, as main.c. */
#define LNP_ATUN 1
#define LNP_PADS 1
#define LNP_FADERS 1
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_pads: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_pads_poll(); lnp_poll(); } }
static void tap(uint32_t n) { lnp_pad_in(n, 100); frames(1); lnp_pad_in(n, 0); frames(1); }
static uint8_t c[16][3];
static int rgb(uint32_t n, uint32_t r, uint32_t g, uint32_t b)
{
    lnp_pads_rgb(c);
    return c[n][0] == r && c[n][1] == g && c[n][2] == b;
}

int main(void)
{
    uint32_t i;
    int32_t lv;
    harness_init();
    frames(3);
    /* 1 */
    CHECK(lnp_smk_play == 2u, "a unit as new: SOUNDS (%u)", lnp_smk_play);
    for (i = 0; i < 4u; i++)
        lnp_pads_mode_next();
    CHECK(lnp_smk_play == 2u && !strcmp(ui.msg, "PADS: SOUNDS"), "four steps: round (%u, %s)", lnp_smk_play, ui.msg);
    lnp_smk_play = 0;
    /* 2 */
    lnp_stage = 0;
    frames(2);
    CHECK(lnp_smk_stage == 0u && lnp_pad_pick == 0u, "away from STAGE: no pad taken");
    CHECK(lnp_pad_in(3, 100) == 0 && lnp_pad_in(3, 0) == 0, "away from STAGE: pad 3 the white key, its release too");
    CHECK(lnp_pad_in(16, 100) == 0, "pad 16: none");
    /* 3 */
    lnp_stage = 1;
    frames(2);
    CHECK(lnp_smk_stage == 1u && lnp_pad_pick == 0xFFFFu, "STAGE: every pad taken");
    tap(1);
    CHECK(song.sel == 1u, "STAGE: pad 1 (bottom row, second) selects T2 (%u)", song.sel);
    tap(3);
    CHECK(song.sel == 3u, "STAGE: pad 3 selects DR (%u)", song.sel);
    tap(0);
    CHECK(song.sel == 0u, "STAGE: pad 0 selects T1 (%u)", song.sel);
    frames(1);
    CHECK(rgb(0, 40, 124, 255) && rgb(1, 30 >> 2, 204 >> 2, 112 >> 2), "STAGE: T1 lit full, T2 dim (%u %u %u)", c[1][0],
          c[1][1], c[1][2]);
    lnp_pad_in(4, 100);
    frames(1);
    CHECK(lnp_pon && punch.req == (int8_t)lnp_pfx, "STAGE: pad 4 held, PUNCH");
    frames(1);                                           /* (the lights: the frame after, as ui_leds comes first) */
    CHECK(rgb(4, 255, 60, 0), "STAGE: PUNCH lit full while it acts");
    lnp_pad_in(4, 0);
    frames(1);
    CHECK(!lnp_pon && punch.req == -1, "STAGE: pad 4 let go, PUNCH off");
    lnp_pad_in(5, 100);
    frames(1);
    CHECK(lnp_drop, "STAGE: pad 5 held, DROP");
    lnp_pad_in(5, 0);
    frames(1);
    CHECK(!lnp_drop, "STAGE: pad 5 let go, DROP off");
    tap(6);
    CHECK(lnp_latch, "STAGE: pad 6, LATCH on");
    tap(6);
    CHECK(!lnp_latch, "STAGE: pad 6 again, LATCH off");
    lnp_pad_in(4, 100);                                  /* (held when the mode changes: let go with it) */
    frames(1);
    lnp_smk_play = 1;
    frames(2);
    CHECK(!lnp_pon && lnp_pad_pick == 0u, "STAGE left with PUNCH held: PUNCH let go");
    lnp_pad_in(4, 0);
    /* 4 */
    lnp_smk_play = 2;
    frames(2);
    CHECK(lnp_smk_stage == 2u && lnp_pad_pick == 0xFFFFu, "SOUNDS: every pad taken");
    if (lnp_cur != LNP_NONE) {
        uint32_t want = 0;
        while (want < 16u && lnp_snd_kind(lnp_song(lnp_cur), want) != LNP_SND_PART)
            want++;
        if (want < 16u) {
            tap(want < 8u ? want + 8u : want - 8u);      /* (sound n: the top row first, as the hardware's slots) */
            frames(2);
            CHECK(lnp_tsnd[song.sel] == want, "SOUNDS: sound %u into T%u (%u; %s)", want + 1u, song.sel + 1u,
                  lnp_tsnd[song.sel], ui.msg);
        }
    }
    /* 5 */
    lnp_smk_play = 1;
    lnp_stage = 0;
    song.sel = 0;
    frames(2);
    CHECK(lnp_pad_play && !lnp_smk_stage, "PLAY: the pads play");
    CHECK(lnp_pad_in(0, 100) == 1 && lnp_pp_note[8] != 0u && lnp_pp_trk[8] == 0u, "PLAY: pad 0 a note on T1 (%u)",
          lnp_pp_note[8]);
    lnp_pad_press(0, 90);
    CHECK(lnp_pp_v[8] == 90u, "PLAY: pad 0's pressure (%u)", lnp_pp_v[8]);
    lnp_pad_press(1, 90);
    CHECK(lnp_pp_v[9] == 0u, "PLAY: a pad not down, no pressure");
    frames(1);
    CHECK(lnp_pad_in(0, 0) == 1 && lnp_pp_note[8] == 0u && lnp_pp_v[8] == 0u, "PLAY: pad 0 let go");
    /* 6 */
    lnp_smk_play = 3;
    lnp_stage = 1;
    frames(2);
    CHECK(lnp_smk_stage == 3u, "SONG+TRACKS (%u)", lnp_smk_stage);
    lnp_pad_in(2, 100);
    for (i = 0; i < 40u; i++)                            /* (0.6 s) */
        frames(1);
    CHECK(trk[2].p[P_MUTE] && !strcmp(ui.msg, "TRACK MUTED"), "SONG+TRACKS: pad 2 held, T3 muted (%s)", ui.msg);
    lnp_pad_in(2, 0);
    frames(2);
    CHECK(song.sel == 0u, "SONG+TRACKS: the held one does not select (%u)", song.sel);
    lnp_pad_in(2, 100);
    for (i = 0; i < 40u; i++)
        frames(1);
    lnp_pad_in(2, 0);
    frames(1);
    CHECK(!trk[2].p[P_MUTE], "SONG+TRACKS: held again, T3 on");
    tap(1);
    CHECK(song.sel == 1u, "SONG+TRACKS: pad 1 tapped, T2 selected (%u)", song.sel);
    /* 7 */
    lnp_smk_play = 0;
    lnp_stage = 0;
    song.sel = 0;
    frames(2);
    trk[0].p[P_LEVEL] = 100;
    lnp_fader_in(0, 10);                                 /* (A1, the factory's: T1 LEVEL; the first: only seen) */
    lnp_fader_in(0, 20);
    CHECK(trk[0].p[P_LEVEL] == 100 && !strcmp(ui.msg, "A1: UP TO 78%"), "fader A1 below T1's LEVEL: no jump (%d, %s)",
          trk[0].p[P_LEVEL], ui.msg);
    lnp_fader_in(0, 105);
    CHECK(trk[0].p[P_LEVEL] == 105, "fader A1 past it: caught, LEVEL 105 (%d)", trk[0].p[P_LEVEL]);
    lnp_fader_in(0, 106);
    CHECK(trk[0].p[P_LEVEL] == 105, "fader A1 +1: the dead band (%d)", trk[0].p[P_LEVEL]);
    lnp_fader_in(0, 127);
    CHECK(trk[0].p[P_LEVEL] == 127, "fader A1 at the end: always reachable (%d)", trk[0].p[P_LEVEL]);
    lv = trk[0].p[P_LEVEL];
    song.sel = 1;                                        /* (a new context: caught again) */
    lnp_fader_in(0, 40);
    lnp_fader_in(0, 50);
    CHECK(trk[0].p[P_LEVEL] == lv, "a new context: fader A1 caught again first (%d)", trk[0].p[P_LEVEL]);
    lnp_fader_in(5, 30);                                 /* (B2, the factory's: SPACE) */
    lnp_fader_in(5, (uint32_t)fx_space + 10u > 127u ? 0u : (uint32_t)fx_space + 10u);
    lnp_fader_in(8, 50);                                 /* (slot 8: none, nothing) */
    {   /* (2.0, QA QF-05) a fader moved in SHOW: given back when Show ends, the song not "unsaved" */
        int16_t sv;
        CHECK(lnp_cur != LNP_NONE, "QF-05: a song loaded (%u)", lnp_cur);
        song.sel = 0;
        lnp_show_enter();
        frames(2);
        sv = trk[0].p[P_LEVEL] = 90;
        lnp_fader_in(0, 90);
        lnp_fader_in(0, 40);
        CHECK(trk[0].p[P_LEVEL] == 40, "QF-05: in SHOW, fader A1 moves T1's LEVEL (%d)", trk[0].p[P_LEVEL]);
        lnp_show_exit();
        frames(2);
        CHECK(trk[0].p[P_LEVEL] == sv && !lnp_unsaved(), "QF-05: Show left, T1's LEVEL as before (%d), not unsaved",
              trk[0].p[P_LEVEL]);
    }
    printf(fails ? "lnp_pads: FAILED\n" : "lnp_pads: ok\n");
    return fails ? 1 : 0;
}
