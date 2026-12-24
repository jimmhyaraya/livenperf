/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0: the pads' four modes and the faders' table on a board that is not the SMK-37 (LNP_PADS, LNP_FADERS on
 * the FM-1's host build, as a port sets them: the VIBE), through the API a port calls (lnp_pads.c):
 *   1. a unit as new: SOUNDS; the mode steps STAGE -> PLAY -> SOUNDS -> SONGS -> ENGINE and round, ENGINE kept
 *   2. away from STAGE in STAGE mode: a pad is the white key n (not taken, its release not taken either)
 *   3. STAGE: (2.0 "sounds") SOUND- SOUND+ TAP (2.1; was STOP >) DRUMS, PUNCH and DROP while held, LATCH toggles; the
 *      lights by pad number
 *   3b. (2.1, Jim 2026-12-18) STAGE's TAP pad (number 2): REC's TAP at the hit's ms (the series' tempo, momentary: not
 *      unsaved), white on a tap, its light PLAY's (from the clock: stopped with the background clock mid on the 1, low
 *      on the beats, dark between; playing full on the 1, mid on the beats; no clock dim), in SHOW nothing written;
 *      STAGE only (SONG+TRACKS' pad 2 still STOP >, SOUNDS' a place)
 *   4. SOUNDS: pad n chooses the song's place n (an empty one said, dark)
 *   5. PLAY: a note on the chosen sound's player, its pressure, its release
 *   6. SONG+TRACKS: SOUND+, DRUMS, LATCH
 *   7. the faders: pickup (no jump: the message says which way), caught, the dead band, a new context caught again
 *   8. (2.0.1) ENGINE: every engine's row, pad by pad (its value, its light, a knob's value lit), the spec's table
 *      (label and the last pad's value), RESET, SHOW (given back at its end and at a part change, nothing written,
 *      no red mark), the drums: dark, NO ENGINE
 * On the editor harness's RAM flash; the main loop's lnp_pads_poll after ui_leds, as main.c. */
#define LNP_ATUN 1
#define LNP_PADS 1
#define LNP_FADERS 1
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_pads: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_pads_poll(); lnp_poll(); } }
static void tap(uint32_t n) { lnp_pad_in(n, 100); frames(1); lnp_pad_in(n, 0); frames(6); }   /* (2.5: 112 ms, a finger's) */
static void taps(uint32_t pad, uint32_t n, uint32_t f)   /* (2.1) n taps on a pad, f frames apart (16 ms each, the
                                                          * audio in them) */
{
    while (n--) {
        lnp_pad_in(pad, 100);
        frames(1);
        lnp_pad_in(pad, 0);
        frames(f - 1u);
    }
}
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
    {   /* (2.0.1) STAGE > PLAY > SOUNDS > SONGS > ENGINE > STAGE */
        static const char *const W[5] = {"PADS: BANKS", "PADS: ENGINE", "PADS: STAGE", "PADS: PLAY", "PADS: PRESETS"};   /* (2.1 names) */
        for (i = 0; i < 5u; i++) {
            lnp_pads_mode_next();
            CHECK(lnp_smk_play == (3u + i) % 5u && !strcmp(ui.msg, W[i]), "step %u: mode %u (%s)", i, lnp_smk_play, ui.msg);
        }
        for (i = 0; i < 5u; i++) {                       /* (2.6) and back */
            lnp_pads_mode_step(-1);
            CHECK(lnp_smk_play == (6u - i) % 5u && !strcmp(ui.msg, W[(8u - i) % 5u]), "step back %u: mode %u (%s)", i, lnp_smk_play, ui.msg);
        }
    }
    CHECK(lnp_smk_play == 2u && !strcmp(ui.msg, "PADS: PRESETS"), "five steps: round (%u, %s)", lnp_smk_play, ui.msg);
    lnp_smk_play = 4;                                    /* (2.0.1: ENGINE kept in the setlist object, 0xA4) */
    lnp_set_touch();
    lnp_set_save();
    lnp_smk_play = 0;
    lnp_set_read();
    CHECK(lnp_smk_play == 4u && lnp_setobj_xip->ext[6] == 0xA4u, "ENGINE kept (%u, ext[6] %02X)", lnp_smk_play,
          lnp_setobj_xip->ext[6]);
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
    {   /* (2.0 "sounds") the bottom row's first four: SOUND- SOUND+ STOP > DRUMS */
        uint32_t n = lnp_nsounds(), at0;
        CHECK(n >= 2u, "STAGE: the song has sounds (%u)", n);
        lnp_play_place(lnp_place_of(0));
        frames(1);
        at0 = lnp_list_pos(lnp_place);
        CHECK(at0 == 0u, "STAGE: the first sound chosen (%u)", at0);
        frames(1);
        CHECK(rgb(0, 0, 0, 0) && !rgb(1, 0, 0, 0), "STAGE: on the first, SOUND- dark, SOUND+ lit");
        tap(1);
        CHECK(lnp_list_pos(lnp_place) == 1u, "STAGE: pad 1, SOUND+: the second sound (%u)", lnp_list_pos(lnp_place));
        tap(0);
        CHECK(lnp_list_pos(lnp_place) == 0u, "STAGE: pad 0, SOUND-: the first again (%u)", lnp_list_pos(lnp_place));
        tap(3);
        CHECK(lnp_drums_muted() && !strcmp(ui.msg, "DRUMS MUTED"), "STAGE: pad 3, DRUMS: muted (%s)", ui.msg);
        frames(1);
        CHECK(rgb(3, 255 >> 5, 98 >> 5, 26 >> 5), "STAGE: DRUMS muted, barely lit (%u %u %u)", c[3][0], c[3][1], c[3][2]);
        tap(3);
        CHECK(!lnp_drums_muted() && !strcmp(ui.msg, "DRUMS ON"), "STAGE: pad 3 again, DRUMS on (%s)", ui.msg);
        frames(1);
    }
    {   /* 3b (2.1, Jim 2026-12-18) TAP TEMPO on STAGE's pad 2 (was STOP >) */
        uint32_t t0, i, st, l, top[5] = {0}, dark = 1, lit = 0, edges = 0, was = 0, e0, p0;
        int16_t b0;
        CHECK(!song.playing && !lnp_bg, "TAP: stopped, no clock (%u %u)", song.playing, lnp_bg);
        song.g[G_BPM] = 100, lnp_bpm_mom = 100;
        frames(12);
        CHECK(rgb(2, 0, 200 >> 3, 220 >> 3), "TAP: no clock, its pad dim (%u %u %u)", c[2][0], c[2][1], c[2][2]);
        t0 = fm1_ms;                                     /* the hit's ms, not the frame's */
        lnp_pad_in(2, 100);
        fm1_ms += 9;
        frames(1);
        CHECK(lnp_tp_t[lnp_tp_j & 15u] == t0 && lnp_tp_n == 1u, "TAP pad: the hit's ms (%u, the hit %u, now %u)",
              lnp_tp_t[lnp_tp_j & 15u], t0, fm1_ms);
        frames(1);
        CHECK(rgb(2, 200, 200, 200), "TAP pad held: white (%u %u %u)", c[2][0], c[2][1], c[2][2]);
        lnp_pad_in(2, 0);
        frames(190);                                     /* (a pause: a new burst) */
        CHECK(song.g[G_BPM] == 100, "TAP: one tap, the tempo as it was (%d)", song.g[G_BPM]);
        taps(2, 5, 30);                                  /* 480 ms: 125 BPM, a quarter a tap */
        CHECK(song.g[G_BPM] == 125 && lnp_bpm_mom == 125, "TAP pad x5 at 480 ms: 125 BPM (%d, %d)", song.g[G_BPM],
              lnp_bpm_mom);
        CHECK(!lnp_unsaved() && !lnp_dirty(), "TAP pad: the tempo momentary, not unsaved");
        CHECK(lnp_bg && !song.playing, "TAP pad stopped: the background clock runs (%u)", lnp_bg);
        CHECK(lnp_list_pos(lnp_place) == 0u && !lnp_drums_muted(), "TAP pad: nothing else changes");
        lnp_pad_in(2, 100);                              /* (one more, on the beat: white at once) */
        frames(1);
        lnp_pad_in(2, 0);
        frames(1);
        CHECK(rgb(2, 200, 200, 200), "TAP: a tap, white (%u %u %u)", c[2][0], c[2][1], c[2][2]);
        frames(10);
        for (i = 0; i < 240u; i++) {                     /* two bars (3840 ms): the light by the clock's beat (PLAY's) */
            frames(1);
            st = lnp_pled;
            lnp_pads_rgb(c);
            l = (uint32_t)c[2][0] + c[2][1] + c[2][2];
            if (st < 5u && l > top[st])
                top[st] = l;
            if (st == 1u && l)
                dark = 0;
            if (l && !was)
                edges++;
            lit += l != 0u, was = l != 0u;
        }
        CHECK(dark, "TAP: dark between the beats, as PLAY");
        CHECK(top[3] == (200u >> 2) + (220u >> 2) && top[2] == (200u >> 4) + (220u >> 4) && !top[4],
              "TAP stopped (the background clock): mid on the 1 (%u), low on the beats (%u), never full (%u)", top[3],
              top[2], top[4]);
        CHECK(edges == 8u, "TAP: 8 beats lit in two bars of 4/4 (%u)", edges);
        transport_req = 1;                               /* PLAY: waits for the 1 (WAIT 1), then plays */
        frames(150);
        CHECK(song.playing, "TAP: PLAY with the background clock: playing");
        memset(top, 0, sizeof top);
        for (i = 0; i < 240u; i++) {
            frames(1);
            st = lnp_pled;
            lnp_pads_rgb(c);
            l = (uint32_t)c[2][0] + c[2][1] + c[2][2];
            if (st < 5u && l > top[st])
                top[st] = l;
        }
        CHECK(top[4] == 200u + 220u && top[3] == (200u >> 2) + (220u >> 2) && !top[1],
              "TAP playing: full on the 1 (%u), mid on the beats (%u), dark between (%u)", top[4], top[3], top[1]);
        transport_req = 2;
        frames(10);
        transport_req = 2;                               /* (STOP again: the background clock off) */
        frames(10);
        CHECK(!song.playing && !lnp_bg, "TAP: stopped, the clock off (%u %u)", song.playing, lnp_bg);
        frames(2);
        CHECK(rgb(2, 0, 200 >> 3, 220 >> 3), "TAP: no clock again, dim (%u %u %u)", c[2][0], c[2][1], c[2][2]);
        /* SHOW: the pad taps, nothing written */
        b0 = song.g[G_BPM];
        lnp_show_enter();
        frames(10);
        e0 = fl_erases, p0 = fl_progs;
        CHECK(lnp_smk_stage == 1u, "SHOW: STAGE's pads (%u)", lnp_smk_stage);
        taps(2, 5, 25);                                  /* 400 ms: 150 BPM */
        CHECK(song.g[G_BPM] == 150 && b0 != 150, "SHOW: TAP pad x5 at 400 ms, 150 BPM (%d)", song.g[G_BPM]);
        transport_req = 2;
        frames(190);
        CHECK(fl_erases == e0 && fl_progs == p0, "SHOW: TAP pad, no flash written (%u erases, %u writes)",
              fl_erases - e0, fl_progs - p0);
        lnp_show_exit();
        frames(5);
        if (song.playing || lnp_bg)
            transport_req = 2, frames(5);
        /* STAGE only: SONG+TRACKS' pad 2 still STOP > (no tempo), SOUNDS' a place */
        b0 = song.g[G_BPM] = 100;
        lnp_smk_play = 3;
        frames(3);
        CHECK(lnp_smk_stage == 3u, "SONG+TRACKS (%u)", lnp_smk_stage);
        CHECK(rgb(2, 0, 0, 0), "SONG+TRACKS: nothing else sounding, STOP > dark");
        i = lnp_tp_n;
        taps(2, 4, 30);
        CHECK(song.g[G_BPM] == b0 && lnp_tp_n == i, "SONG+TRACKS: pad 2 no TAP (%d, %u taps)", song.g[G_BPM], lnp_tp_n);
        CHECK(!strcmp(ui.msg, "NOTHING RINGING"), "SONG+TRACKS: pad 2 STOP > (%s)", ui.msg);
        lnp_smk_play = 2;
        frames(3);
        taps(2, 4, 30);
        CHECK(song.g[G_BPM] == b0, "SOUNDS: pad 2 no TAP (%d)", song.g[G_BPM]);
        lnp_play_place(lnp_place_of(0));
        lnp_smk_play = 0;
        frames(3);
        CHECK(lnp_smk_stage == 1u, "STAGE again (%u)", lnp_smk_stage);
    }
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
    if (lnp_cur != LNP_NONE) {                           /* (2.0: pad n chooses place n, as SELECT) */
        uint32_t want = lnp_place_of(lnp_nsounds() - 1u), e = 0;
        if (want < 16u) {
            tap(want < 8u ? want + 8u : want - 8u);      /* (place n: the top row first, as the hardware's slots) */
            frames(2);
            CHECK(lnp_place == want, "SOUNDS: place %u chosen (%u; %s)", want + 1u, lnp_place, ui.msg);
        }
        while (e < 16u && lnp_list_pos(e) != LNP_NONE)
            e++;
        if (e < 16u) {
            tap(e < 8u ? e + 8u : e - 8u);
            frames(1);
            CHECK(lnp_place == want && !strcmp(ui.msg, "EMPTY PLACE"), "SOUNDS: an empty place, said (%s)", ui.msg);
            CHECK(rgb(e < 8u ? e + 8u : e - 8u, 0, 0, 0), "SOUNDS: an empty place dark");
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
    lnp_play_place(lnp_place_of(0));
    tap(1);
    CHECK(lnp_list_pos(lnp_place) == 1u, "SONG+TRACKS: pad 1, SOUND+ (%u)", lnp_list_pos(lnp_place));
    tap(3);
    CHECK(lnp_drums_muted(), "SONG+TRACKS: pad 3, DRUMS muted");
    tap(3);
    tap(4);
    CHECK(lnp_latch, "SONG+TRACKS: pad 4, LATCH on");
    tap(4);
    CHECK(!lnp_latch, "SONG+TRACKS: pad 4 again, LATCH off");
    (void)i;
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
        lnp_scene_apply(lnp_scene, 0);                   /* (2.0: the song as saved first: the fader's moves above were
                                                          * rehearsal's edits, gone with Show; a sound's own level the
                                                          * default now, not the one the player had) */
        lnp_show_enter();
        frames(2);
        sv = trk[0].p[P_LEVEL];
        lnp_fader_in(0, (uint32_t)sv);
        lnp_fader_in(0, 40);
        CHECK(trk[0].p[P_LEVEL] == 40, "QF-05: in SHOW, fader A1 moves T1's LEVEL (%d)", trk[0].p[P_LEVEL]);
        lnp_show_exit();
        frames(2);
        CHECK(trk[0].p[P_LEVEL] == sv && !lnp_unsaved(), "QF-05: Show left, T1's LEVEL as before (%d), not unsaved",
              trk[0].p[P_LEVEL]);
    }
    {   /* (2.0 "sounds") the pedal's SND- / SND+ the song's list, DRUMS the drums' mute, STOP > CC 80 by default (QA MIDI M2) */
        uint32_t c;
        lnp_pedset = 6u, lnp_rmt_sync();                 /* (PEDAL CH 5, as GLO > MIDI CHANNELS sets it) */
#define PED(cc) do { lnp_on_show_msg(0xB0u, 4u, (cc), 127u); fm1_ms += 400; frames(2); lnp_on_show_msg(0xB0u, 4u, (cc), 0u); \
                     fm1_ms += 400; frames(2); } while (0)
        CHECK(lnp_ped[LNP_PA_STOP] == 80u && !strcmp(LNP_PAN[LNP_PA_STOP], "STOP") && !strcmp(LNP_PAN[LNP_PA_MUTE], "DR MUTE"),
              "pedal: STOP > on CC 80 by default (%u), MUTE named DR MUTE (QA QF-57; was DRUMS)", lnp_ped[LNP_PA_STOP]);
        lnp_play_place(lnp_place_of(0));
        PED(lnp_ped[LNP_PA_SNDU]);
        CHECK(lnp_list_pos(lnp_place) == 1u, "pedal SND+: the second sound (%u)", lnp_list_pos(lnp_place));
        PED(lnp_ped[LNP_PA_SNDD]);
        CHECK(lnp_list_pos(lnp_place) == 0u, "pedal SND-: the first again (%u)", lnp_list_pos(lnp_place));
        c = (uint32_t)lnp_drums_muted();
        PED(lnp_ped[LNP_PA_MUTE]);
        CHECK((uint32_t)lnp_drums_muted() == !c && !lnp_mute, "pedal DRUMS: the drums' mute (%d), not the master",
              lnp_drums_muted());
        PED(lnp_ped[LNP_PA_MUTE]);
        CHECK((uint32_t)lnp_drums_muted() == c, "pedal DRUMS again: back");
        PED(lnp_ped[LNP_PA_STOP]);
        CHECK(lnp_list_pos(lnp_place) == 0u, "pedal STOP >: nothing ringing, nothing else changes");
        lnp_ped[LNP_PA_STOP] = 40u;                      /* (kept in the setlist object's ext[7]) */
        lnp_set_touch();
        lnp_set_save();
        lnp_ped[LNP_PA_STOP] = 0u;
        lnp_set_read();
        CHECK(lnp_ped[LNP_PA_STOP] == 40u && lnp_setobj_xip->ext[7] == 40u, "pedal STOP > on CC 40: kept (%u)",
              lnp_ped[LNP_PA_STOP]);
        {   /* (2.0.1, QA MAN-2) a NOTE 64..127 (0xC0..) kept too; 0.9's KEY VELOCITY mark there, unmarked: CC 80 */
            static const uint8_t NC[] = {0x80u | 50u, 0x80u | 64u, 0x80u | 100u, 0x80u | 127u, LNP_PED_OFF};
            uint32_t k;
            for (k = 0; k < sizeof NC; k++) {
                lnp_ped[LNP_PA_STOP] = NC[k];
                lnp_set_touch();
                lnp_set_save();
                lnp_ped[LNP_PA_STOP] = 0u;
                lnp_set_read();
                CHECK(lnp_ped[LNP_PA_STOP] == NC[k], "pedal STOP > on code 0x%02X: kept (0x%02X)", NC[k], lnp_ped[LNP_PA_STOP]);
            }
            lnp_ped[LNP_PA_STOP] = LNP_PED_STOP0;
            {
                lnp_setobj_t *o = (lnp_setobj_t *)(uintptr_t)lnp_setobj_xip;
                o->ext[7] = 0xC1u;                       /* (a 0.9 set: its mark; the host's flash is RAM) */
            }
            lnp_set_touch();
            lnp_set_save();                              /* (kept as it was at CC 80, rmt[54] bit 3 clear) */
            CHECK(lnp_setobj_xip->ext[7] == 0xC1u && !(lnp_setobj_xip->rmt[54] & LNP_RMT_STOPHI),
                  "pedal STOP > at CC 80: 0.9's mark kept unmarked (%x %x)", lnp_setobj_xip->ext[7], lnp_setobj_xip->rmt[54]);
            lnp_ped[LNP_PA_STOP] = 0u;
            lnp_set_read();
            CHECK(lnp_ped[LNP_PA_STOP] == LNP_PED_STOP0, "pedal STOP >: 0.9's mark 0xC1 unmarked reads as CC 80 (%u)",
                  lnp_ped[LNP_PA_STOP]);
            lnp_ped[LNP_PA_STOP] = 40u;
        }
        /* the master MUTE, action 15 (its code ^ 0x80 in ext[5]: 0, a 1.x set's, OFF) */
        CHECK(!strcmp(LNP_PAN[LNP_PA_MALL], "ALL MUTE") && LNP_PA == 15u, "pedal: action 15 ALL MUTE (QA QF-57; was MUTE) (%s)", LNP_PAN[LNP_PA_MALL]);
        lnp_ped[LNP_PA_MALL] = 41u, lnp_ped_sync();
        c = (uint32_t)lnp_drums_muted();
        PED(41u);
        CHECK(lnp_mute && (uint32_t)lnp_drums_muted() == c, "pedal MUTE: the master (%u), the drums as they were", lnp_mute);
        PED(41u);
        CHECK(!lnp_mute, "pedal MUTE again: sound on");
        lnp_set_touch();
        lnp_set_save();
        lnp_ped[LNP_PA_MALL] = 0u;
        lnp_set_read();
        CHECK(lnp_ped[LNP_PA_MALL] == 41u && lnp_setobj_xip->ext[5] == (41u ^ 0x80u) && lnp_ped[LNP_PA_STOP] == 40u,
              "pedal MUTE on CC 41: kept (%u, ext[5] %02X)", lnp_ped[LNP_PA_MALL], lnp_setobj_xip->ext[5]);
        lnp_ped[LNP_PA_MALL] = 0xDBu;                    /* (NOTE 91: 0x5B, the parts' mark of 0.7..1.0) */
        lnp_set_touch();
        lnp_set_save();
        lnp_set_read();
        CHECK(lnp_ped[LNP_PA_MALL] == 0xDBu && !lnp_parts_on, "pedal MUTE on NOTE 91: kept, no parts (%02X)",
              lnp_ped[LNP_PA_MALL]);
        lnp_ped[LNP_PA_MALL] = LNP_PED_OFF;
        lnp_set_touch();
        lnp_set_save();
        lnp_set_read();
        CHECK(lnp_ped[LNP_PA_MALL] == LNP_PED_OFF && lnp_setobj_xip->ext[5] == 0u, "pedal MUTE OFF: ext[5] 0, as 1.x writes");
        lnp_ped_sync();
        lnp_pedset = 0u, lnp_rmt_sync();
    }
    /* 8 (2.0.1) ENGINE */
    {
        /* the spec's table (modo-engine-pads-especificacion-es.txt, D2-D5 as decided), group by group: its pads, the
         * engine's own label of the E it writes, the value its last pad gives from the group's first value */
        static const struct {
            uint8_t e, p0, p1;
            const char *lb;
            int16_t v;
        } SP[] = {
            {ENGI_ANALOG, 9, 15, "WAVE", 6}, {ENGI_ANALOG, 1, 4, "DTN", 64}, {ENGI_ANALOG, 5, 8, "DRV", 127},
            {ENGI_ACID, 9, 10, "WAVE", 1}, {ENGI_ACID, 11, 14, "RES", 127}, {ENGI_ACID, 15, 15, "ACC", 110},
            {ENGI_ACID, 1, 4, "DEC", 127}, {ENGI_ACID, 5, 8, "ENVM", 127},
            {ENGI_BLADE, 9, 12, "BAL", 127}, {ENGI_BLADE, 13, 15, "SLOW", 127}, {ENGI_BLADE, 1, 4, "DTUN", 30},
            {ENGI_BLADE, 5, 8, "TCH", 127},
#if LNP_CHIP                     /* (2.7: CHIP retired; its pads with it) */
            {ENGI_CHIP, 9, 9, "CHIP", 0}, {ENGI_CHIP, 10, 15, "CHIP", 7}, {ENGI_CHIP, 1, 8, "WAVE", 7},
#endif
            {ENGI_CLAV, 9, 12, "PICK", 3}, {ENGI_CLAV, 13, 15, "FILT", 2}, {ENGI_CLAV, 1, 4, "DEC", 127},
            {ENGI_CLAV, 5, 8, "MUTE", 127},
            {ENGI_DCO, 9, 10, "WAVE", 2}, {ENGI_DCO, 11, 11, "SUB", 80},
            {ENGI_DCO, 12, 15, "CHOR", 3}, {ENGI_DCO, 1, 4, "HPF", 3}, {ENGI_DCO, 5, 7, "NOIS", 127},
            {ENGI_DRAWBAR, 9, 15, "REG", 6}, {ENGI_DRAWBAR, 1, 3, "ROTR", 2}, {ENGI_DRAWBAR, 4, 8, "PERC", 4},
            {ENGI_FISA, 9, 15, "REG", 6}, {ENGI_FISA, 1, 3, "ROTR", 2}, {ENGI_FISA, 4, 8, "PERC", 4},
            {ENGI_FM6, 9, 12, "FB", 7}, {ENGI_FM6, 13, 15, "DTUN", 127}, {ENGI_FM6, 1, 4, "MLVL", 63}, {ENGI_FM6, 5, 8, "MEG", 63},
            {ENGI_FORMANT, 9, 12, "VOWL", 127}, {ENGI_FORMANT, 13, 15, "SHIFT", 12}, {ENGI_FORMANT, 1, 4, "BUZZ", 127},
            {ENGI_FORMANT, 5, 8, "BRTH", 127},
#if LNP_JU8                                              /* (2.6; XMOD: X1, EDIT 3's) */
            {ENGI_JU8, 9, 12, "WAV1", 3}, {ENGI_JU8, 13, 15, "WAV2", 2}, {ENGI_JU8, 1, 4, "XMOD", 127}, {ENGI_JU8, 5, 8, "RES", 127},
#endif
            {ENGI_LA, 9, 15, "ATK", 6}, {ENGI_LA, 1, 4, "WAVE", 3}, {ENGI_LA, 5, 8, "SWEL", 127},
            {ENGI_LADDER, 9, 12, "WAVE", 3}, {ENGI_LADDER, 13, 15, "OSC2", 127}, {ENGI_LADDER, 1, 4, "EMPH", 127},
            {ENGI_LADDER, 5, 8, "DRV", 127},
            {ENGI_NOISE, 9, 12, "MODE", 3}, {ENGI_NOISE, 13, 15, "DRFT", 127}, {ENGI_NOISE, 1, 4, "COLR", 127},
            {ENGI_NOISE, 5, 8, "DENS", 127},
#if LNP_OPS4                     /* (2.7: OPS4 retired; its pads with it) */
            {ENGI_OPS4, 9, 15, "ALG", 6}, {ENGI_OPS4, 1, 4, "IDX", 127}, {ENGI_OPS4, 5, 8, "MDEC", 127},
#endif
            {ENGI_PHASE, 9, 15, "WAVE", 6}, {ENGI_PHASE, 1, 4, "DCW", 127}, {ENGI_PHASE, 5, 5, "LINE", 1},
            {ENGI_PHASE, 6, 8, "FOLD", 127},
            {ENGI_PHYS, 9, 12, "MODEL", 3}, {ENGI_PHYS, 13, 15, "EXC", 127}, {ENGI_PHYS, 1, 4, "DAMP", 127},
            {ENGI_PHYS, 5, 8, "BRIT", 127},
            {ENGI_POLYMOD, 9, 12, "WAVA", 3}, {ENGI_POLYMOD, 13, 15, "WAVB", 2}, {ENGI_POLYMOD, 1, 4, "ROUT", 3},
            {ENGI_POLYMOD, 5, 8, "FENV", 127},
            {ENGI_REED, 9, 15, "REG", 6}, {ENGI_REED, 1, 4, "SHKE", 127}, {ENGI_REED, 5, 8, "BELW", 127},
            {ENGI_SAMPLE, 9, 15, "SET", 6}, {ENGI_SAMPLE, 1, 1, "LOOP", 1}, {ENGI_SAMPLE, 2, 4, "BITS", 127},
            {ENGI_SAMPLE, 5, 8, "DRV", 127},
            {ENGI_SLICE, 9, 13, "DIV", 4}, {ENGI_SLICE, 14, 15, "MODE", 1}, {ENGI_SLICE, 1, 4, "SRC", 3},
            {ENGI_SLICE, 5, 5, "REV", 1}, {ENGI_SLICE, 6, 8, "DCAY", 127},
            {ENGI_STRINGS, 9, 12, "VLN", 127}, {ENGI_STRINGS, 13, 15, "ENS", 127}, {ENGI_STRINGS, 1, 4, "TONE", 127},
            {ENGI_STRINGS, 5, 8, "CRSC", 127},
            {ENGI_SUPERSAW, 9, 11, "SAWS", 2}, {ENGI_SUPERSAW, 12, 15, "DTUN", 127}, {ENGI_SUPERSAW, 1, 4, "MIX", 127},
            {ENGI_SUPERSAW, 5, 8, "SUB", 127},
            {ENGI_TINE, 9, 10, "MODE", 1}, {ENGI_TINE, 11, 13, "TREM", 127}, {ENGI_TINE, 14, 14, "BARK", 100},
            {ENGI_TINE, 1, 4, "BELL", 127}, {ENGI_TINE, 5, 8, "DEC", 127},
            {ENGI_WAVE, 9, 15, "TABL", 6}, {ENGI_WAVE, 1, 4, "POS", 127}, {ENGI_WAVE, 5, 8, "VECT", 127},
            {ENGI_OBX, 9, 12, "WAV1", 3}, {ENGI_OBX, 13, 15, "MIX", 127}, {ENGI_OBX, 1, 4, "WAV2", 3}, {ENGI_OBX, 5, 8, "RES", 127},
        };
#define EG_TAP(sp) tap(LNP_PP_DEG((uint32_t)(sp) - 1u))  /* (the spec's pad 1..16: slot sp - 1) */
        track_t *t;
        uint32_t k, j, n, seen = 0;
        int16_t v8[LNP_EGV], s8[LNP_EGV];
        uint32_t e0, p0;
        lnp_show = 0, lnp_stage = 1, ui.menu = 0, ui.home = 1;
        lnp_play_place(lnp_place_of(0));
        lnp_smk_play = 4;
        frames(2);
        CHECK(lnp_smk_stage == 4u && lnp_pad_pick == 0xFFFFu, "ENGINE: every pad taken (%u)", lnp_smk_stage);
        t = &trk[song.sel % NTRK];
        CHECK(!is_drum(t), "ENGINE: a synth player chosen (%u)", song.sel);
        /* the spec's table: every group of the firmware's there, each one's label, its last pad's value */
        for (k = 0; k < NELEM(SP); k++) {
            const lnp_eg_t *g;
            const param_desc_t *d;
            if (t->eng_req != SP[k].e)
                set_engine_of(t, SP[k].e), frames(1);
            g = lnp_eg_at(t, SP[k].p0 - 1u);
            CHECK(g && LNP_EG_P0(g) == SP[k].p0 - 1u && LNP_EG_N(g) == SP[k].p1 - SP[k].p0 + 1u,
                  "%s pads %u-%u: a group", ENGINES[SP[k].e]->name, SP[k].p0, SP[k].p1);
            if (!g)
                continue;
            d = LNP_EG_E(g) < 8u ? &ENGINES[SP[k].e]->edit[LNP_EG_E(g)] : &ENGINES[SP[k].e]->xedit[LNP_EG_E(g) - 8u];
            CHECK(!strcmp(d->label, SP[k].lb), "%s pads %u-%u: %s (E%u: %s)", ENGINES[SP[k].e]->name, SP[k].p0, SP[k].p1,
                  SP[k].lb, LNP_EG_E(g) + 1u, d->label);
            if (SP[k].e == ENGI_CHIP && SP[k].p0 == 1u)
                t->p[P_E0] = 5;                          /* (CHIP's waves: SID's 8) */
            t->p[P_E0 + LNP_EG_E(g)] = (int16_t)(LNP_EG_K(g) == LNP_EG_R || LNP_EG_K(g) == LNP_EG_W ? g->a : LNP_EV[g->a][0]);
            frames(1);
            {
                int32_t lv = LNP_EG_K(g) == LNP_EG_W ? 2 :    /* (J-106: SAW on, its last pad adds PLS) */
                             LNP_EG_K(g) == LNP_EG_T ? LNP_EV[g->a][1] : lnp_eg_val(g, LNP_EG_N(g) - 1u);
                CHECK(lv == SP[k].v, "%s pad %u: %s %d in the table (%d)", ENGINES[SP[k].e]->name, SP[k].p1, SP[k].lb,
                      SP[k].v, lv);
            }
            if (lnp_eg_off(t, g, d, SP[k].v))
                continue;                                /* (2.0.1, QA ENG-03: a SAMPLE set not installed here: dark) */
            EG_TAP(SP[k].p1);
            CHECK(t->p[P_E0 + LNP_EG_E(g)] == SP[k].v, "%s pad %u: %s %d (%d)", ENGINES[SP[k].e]->name, SP[k].p1,
                  SP[k].lb, SP[k].v, t->p[P_E0 + LNP_EG_E(g)]);
        }
        for (k = 0; k < NELEM(LNP_EG); k++)              /* (none of the firmware's groups left out of the spec's) */
            for (j = 0; j < NELEM(SP); j++)
                if (SP[j].e == LNP_EG[k].eng && SP[j].p0 - 1u == LNP_EG_P0(&LNP_EG[k]))
                    seen++;
        CHECK(seen == NELEM(LNP_EG) && NELEM(LNP_EG) == NELEM(SP), "the spec's groups: %u of %u (%u)", seen,
              (uint32_t)NELEM(LNP_EG), (uint32_t)NELEM(SP));
        /* every engine, every pad: its value, lit full; the step lit tapped: the first; a knob's value: its pad lit */
        for (k = 0; k < NELEM(LNP_EG); k++) {
            const lnp_eg_t *g = &LNP_EG[k];
            uint32_t x = P_E0 + LNP_EG_E(g), cl = LNP_EG_C(g);
            if (t->eng_req != g->eng)
                set_engine_of(t, g->eng), frames(1);
            if (g->eng == ENGI_CHIP && LNP_EG_E(g) == 1u)
                t->p[P_E0] = 5;
            for (j = 0; j < LNP_EG_N(g); j++) {
                uint32_t p = LNP_EG_P0(g) + j, num = LNP_PP_DEG(p);
                int32_t lo = LNP_EG_K(g) == LNP_EG_W ? 3 : LNP_EG_K(g) == LNP_EG_R ? g->a : LNP_EV[g->a][0], want;
                want = LNP_EG_K(g) == LNP_EG_R || LNP_EG_K(g) == LNP_EG_W ? g->a + (int32_t)j : LNP_EV[g->a][LNP_EG_K(g) == LNP_EG_T ? 1 : j];
                t->p[x] = (int16_t)lo;
                frames(1);
                tap(num);
                if (lnp_eg_off(t, g, track_desc(t, x), want)) {   /* (2.0.1, QA ENG-03: a SAMPLE set not installed here:
                                                          * dark, nothing) */
                    CHECK(t->p[x] == lo && rgb(num, 0, 0, 0), "%s pad %u: not installed, dark, nothing (%d)",
                          ENGINES[g->eng]->name, p + 1u, t->p[x]);
                    continue;
                }
                CHECK(t->p[x] == want, "%s pad %u: %d (%d)", ENGINES[g->eng]->name, p + 1u, want, t->p[x]);
                {
                    char m[40], val[8];
                    const char *u;
                    param_format(track_desc(t, x), want, val, &u);
                    snprintf(m, sizeof m, "%s %s: %s%s", ENGINES[g->eng]->name, track_desc(t, x)->label, val, u);
                    m[sizeof ui.msg - 1u] = 0;
                    CHECK(!strcmp(ui.msg, m), "%s pad %u: said \"%s\" (\"%s\")", ENGINES[g->eng]->name, p + 1u, m, ui.msg);
                }
                frames(1);
                CHECK(rgb(num, LNP_EG_COL[cl][0], LNP_EG_COL[cl][1], LNP_EG_COL[cl][2]), "%s pad %u: lit full (%u %u %u)",
                      ENGINES[g->eng]->name, p + 1u, c[num][0], c[num][1], c[num][2]);
                if (LNP_EG_K(g) != LNP_EG_R && (LNP_EG_K(g) == LNP_EG_T || j)) {
                    tap(num);                            /* (T: the other; S: the step lit tapped, the first) */
                    if (g->eng == ENGI_PHASE && LNP_EG_K(g) == LNP_EG_T && LNP_EG_E(g) == 5u) {
                        CHECK(t->p[x] == 2, "J-CZ1 LINE: NOISE after RING (%d)", t->p[x]);   /* (2.6: MIX RING NOISE) */
                        tap(num);
                    }
                    CHECK(t->p[x] == lo, "%s pad %u again: %d (%d)", ENGINES[g->eng]->name, p + 1u, lo, t->p[x]);
                }
                t->p[x] = (int16_t)want;                 /* (a knob there: its pad lit, the group's others not) */
                if (LNP_EG_K(g) == LNP_EG_S && j)
                    t->p[x] = (int16_t)(want - (want - LNP_EV[g->a][j - 1u]) / 3);   /* (nearer this step) */
                frames(1);
                for (n = 0; n < LNP_EG_N(g); n++) {
                    uint32_t on = rgb(LNP_PP_DEG(LNP_EG_P0(g) + n), LNP_EG_COL[cl][0], LNP_EG_COL[cl][1], LNP_EG_COL[cl][2]);
                    CHECK(on == (n == j || (LNP_EG_K(g) == LNP_EG_T)), "%s pad %u at %d (knob): pad %u %s",
                          ENGINES[g->eng]->name, p + 1u, t->p[x], LNP_EG_P0(g) + n + 1u, on ? "lit" : "dim");
                }
                if (LNP_EG_K(g) == LNP_EG_S && j && t->p[x] != want) {   /* (coordinator on QA VIBE: lit, near it, not
                                                          * it: a tap sets the step's value, never the first) */
                    tap(num);
                    CHECK(t->p[x] == want, "%s pad %u near its step: %d (%d)", ENGINES[g->eng]->name, p + 1u, want, t->p[x]);
                }
            }
        }
#if LNP_CHIP
        /* CHIP: LOFI's chips have 5 waves, the pads past them dark and taking nothing */
        set_engine_of(t, ENGI_CHIP), frames(1);
        EG_TAP(9);
        CHECK(t->p[P_E0] == 0, "CHIP pad 9: 4BIT (%d)", t->p[P_E0]);
        t->p[P_E1] = 1;
        EG_TAP(8);
        frames(1);
        CHECK(t->p[P_E1] == 1 && rgb(LNP_PP_DEG(7u), 0, 0, 0), "CHIP 4BIT, pad 8: dark, nothing (%d)", t->p[P_E1]);
        EG_TAP(5);
        CHECK(t->p[P_E1] == 4 && !strcmp(ui.msg, "CHIP WAVE: WRAM"), "CHIP 4BIT, pad 5: WRAM (%d, %s)", t->p[P_E1], ui.msg);
#else
        for (k = 0; k < NELEM(LNP_EG); k++)
            CHECK(LNP_EG[k].eng != ENGI_CHIP && (LNP_OPS4 || LNP_EG[k].eng != ENGI_OPS4), "2.7: no pads for CHIP or OPS4, retired");
#endif
        {   /* (2.0.1, QA ENG-03) SAMPLE: a set not installed, its pad dark and taking nothing (not TINE EP under it) */
            uint32_t v, miss = SMP_NSETS;
            for (k = 0; k < NENGINES && ENGINES[k] != &ENG_SAMPLE; k++)
                ;
            set_engine_of(t, k), frames(1);
            for (v = 0; v < 7u && v < SMP_NSETS && miss == SMP_NSETS; v++)
                if (smp_res(v) >= SMP_NALL)
                    miss = v;
            if (miss < SMP_NSETS) {
                t->p[P_E0] = (int16_t)(miss ? 0 : 1);
                EG_TAP(9u + miss);
                frames(1);
                CHECK(t->p[P_E0] == (miss ? 0 : 1) && rgb(LNP_PP_DEG(8u + miss), 0, 0, 0),
                      "SAMPLE: set %u not installed: its pad dark, nothing (%d)", miss, t->p[P_E0]);
            }
        }
        /* RESET: the 8 values of the sound's preset */
        set_engine_of(t, ENGI_DCO), frames(1);
        apply_preset_to(t, 16u), frames(1);
        for (k = 0; k < 8u; k++)
            s8[k] = t->p[P_E0 + k];
        EG_TAP(15), EG_TAP(9), EG_TAP(1), EG_TAP(7);    /* (PALE AIR: CHOR I+II, SAW with the pulse, HPF 0, NOIS full) */
        for (k = 0, n = 0; k < 8u; k++)
            n += t->p[P_E0 + k] != s8[k];
        CHECK(n == 4u && t->p[P_E7] == 3 && t->p[P_E0] == 2 && !t->p[P_E4] && t->p[P_E3] == 127, "DCO: the pads changed %u values",
              n);
        CHECK(lnp_snd_edited(song.sel), "DCO: rehearsal, the pads' change an edit, as a knob's");
        EG_TAP(16);                                      /* (2.3, QA M3: an edit to lose, asked first; again: RESET) */
        for (k = 0, n = 0; k < 8u; k++)
            n += t->p[P_E0 + k] != s8[k];
        CHECK(n == 4u && !strcmp(ui.msg, "PAD 16 AGAIN: RESET"), "DCO RESET over the edit: asked, nothing reset (%u, %s)",
              n, ui.msg);
        EG_TAP(16);
        for (k = 0, n = 0; k < 8u; k++)
            n += t->p[P_E0 + k] != (int16_t)ENG_DCO.presets[16].e[k];
        CHECK(!n && !strcmp(ui.msg, "J-106 RESET"), "DCO RESET: preset %s's 8 values (%u differ, %s)", ENG_DCO.presets[16].name,
              n, ui.msg);
        frames(1);
        CHECK(rgb(LNP_PP_DEG(15u), 150 >> 2, 60 >> 2, 255 >> 2), "RESET: violet");
        /* SHOW: the pads act, given back at its end; nothing written, no red mark */
        if (lnp_set.n < 2u) {                            /* (a second song in the set: this one as it is, saved again) */
            uint32_t c0 = lnp_cur, k2 = c0 ? 0u : 1u;
            CHECK(lnp_put(k2, 1) == 0, "a second song saved (%u)", k2);
            lnp_set.slot[lnp_set.n++] = (uint8_t)k2;
            lnp_set_touch();
            lnp_set_save();
            lnp_load_now(c0);
            frames(2);
        }
        lnp_scn[1] = lnp_scn[0];                         /* (a second part, RAM only: the same sound) */
        lnp_scn[1].used = LNP_SCN_USED;
        lnp_tsnd[0] = lnp_tsnd[1] = lnp_tsnd[2] = LNP_NONE;   /* (the song's sound as saved first) */
        lnp_play_place(lnp_place_of(0));
        frames(1);
        t = &trk[song.sel % NTRK];
        lnp_show_enter();
        frames(2);
        lnp_smk_play = 4;
        frames(2);
        e0 = fl_erases, p0 = fl_progs;
        for (k = 0; k < 8u; k++)
            v8[k] = t->p[P_E0 + k];
        CHECK(lnp_smk_stage == 4u && lnp_eg_has(t), "SHOW: ENGINE's pads (%u, %s)", lnp_smk_stage,
              ENGINES[t->eng_req % NENGINES]->name);
        for (k = 0; k < 16u; k++)
            if (k != 15u)
                EG_TAP(k + 1u);
        for (k = 0, n = 0; k < 8u; k++)
            n += t->p[P_E0 + k] != v8[k];
        fm1_ms += 400, frames(2);
        CHECK(n && !lnp_dirty(), "SHOW: the pads changed %u values, no red mark", n);
        {                                                /* (a part change: given back, where the sound stays) */
            uint32_t ti = (uint32_t)(t - trk), pl = lnp_tsnd[ti];
            lnp_scene_apply(lnp_scene ? 0u : 1u, 0);
            frames(2);
            CHECK(lnp_tsnd[ti] == pl, "SHOW: part %u, the same sound on its player (%u %u)", lnp_scene + 1u, lnp_tsnd[ti], pl);
            for (k = 0, n = 0; k < 8u; k++)
                n += t->p[P_E0 + k] != v8[k];
            CHECK(!n, "SHOW: a part change, the values given back (%u differ)", n);
            CHECK(!lnp_eg_svm, "SHOW: a part change, nothing kept (%x)", lnp_eg_svm);
            t = &trk[song.sel % NTRK];
            for (k = 0; k < 8u; k++)
                v8[k] = t->p[P_E0 + k];
        }
        for (k = 0; k < 7u; k++)
            EG_TAP(k + 9u);
        CHECK(lnp_eg_svm != 0u, "SHOW: the values before kept (%x)", lnp_eg_svm);
        CHECK(lnp_set.n >= 2u, "SHOW: a set of songs (%u)", lnp_set.n);
        if (lnp_set.n >= 2u) {                           /* (another song and back: each as saved, nothing kept) */
            int32_t at = lnp_at(lnp_cur, lnp_spos);
            uint32_t c0 = lnp_cur;
            lnp_set_go(at > 0 ? 0u : 1u);
            frames(5);
            CHECK(lnp_cur != c0 && !lnp_eg_svm, "SHOW: another song (%u), nothing kept (%x)", lnp_cur, lnp_eg_svm);
            lnp_set_go((uint32_t)(at > 0 ? at : 0));
            frames(5);
            t = &trk[song.sel % NTRK];
            CHECK(lnp_cur == c0 && lnp_eg_saved(t, s8), "SHOW: back on song %u", lnp_cur);
            for (k = 0, n = 0; k < 8u; k++)
                n += t->p[P_E0 + k] != s8[k];
            CHECK(!n, "SHOW: back on the song, its sound as saved (%u differ)", n);
            for (k = 0; k < 8u; k++)
                v8[k] = t->p[P_E0 + k];
            for (k = 0; k < 7u; k++)
                EG_TAP(k + 1u);
        }
        fm1_ms += 400, frames(2);
        CHECK(fl_erases == e0 && fl_progs == p0, "SHOW: no flash written (%u erases, %u writes)", fl_erases - e0,
              fl_progs - p0);
        lnp_show_exit();
        frames(2);
        for (k = 0, n = 0; k < 8u; k++)
            n += t->p[P_E0 + k] != v8[k];
        CHECK(!n && !lnp_unsaved(), "SHOW left: the values as before (%u differ), not unsaved", n);
        {   /* (2.0.1, QA ENG-01) a fader on an engine value and a pad on the same one, in either order: as before Show */
            const lnp_eg_t *g = lnp_eg_at(t, 8u);
            uint32_t x = g ? P_E0 + LNP_EG_E(g) : P_E0, o;
            int16_t v0 = t->p[x];
            CHECK(g != 0, "ENG-01: pad 9 has a group");
            for (o = 0; o < 2u && g; o++) {
                lnp_show_enter();
                frames(2);
                if (!o)
                    lnp_fsv_keep(&t->p[x]), t->p[x] = (int16_t)(v0 == 1 ? 2 : 1);   /* (the fader first) */
                EG_TAP(o ? 9u : 10u);
                if (o)
                    lnp_fsv_keep(&t->p[x]), t->p[x] = (int16_t)(v0 == 1 ? 2 : 1);   /* (the pad first) */
                lnp_show_exit();
                frames(2);
                CHECK(t->p[x] == v0 && !lnp_unsaved(), "ENG-01: %s first, Show left: E%u %d (%d)", o ? "the pad" : "the fader",
                      x - P_E0 + 1u, v0, t->p[x]);
                t->p[x] = v0;
            }
        }
        fm1_ms += 400, frames(2);
        CHECK(!lnp_dirty(), "rehearsal: no red mark");
        {   /* rehearsal: a pad's change as a knob's on its EDIT page (the sound edited, the header's mark the same) */
            int dk, ek, dp, ep;
            ui.home = 0, ui.page = (uint8_t)page_first(FAM_EDIT), ui.force = 1;
            frames(2);
            edit_param(0, 1);
            fm1_ms += 400, frames(2);
            dk = lnp_dirty(), ek = lnp_snd_edited(song.sel);
            EG_TAP(16);
            CHECK(lnp_snd_edited(song.sel) && !strcmp(ui.msg, "PAD 16 AGAIN: RESET"), "rehearsal: RESET after a knob, "
                  "asked first (%s)", ui.msg);
            EG_TAP(16);                                  /* (2.3, QA M3: the same pad again) */
            fm1_ms += 400, frames(2);
            CHECK(!lnp_dirty() && !lnp_snd_edited(song.sel), "rehearsal: RESET after a knob, as saved");
            for (k = 0; k < 7u; k++)
                EG_TAP(k + 9u);
            fm1_ms += 400, frames(2);
            dp = lnp_dirty(), ep = lnp_snd_edited(song.sel);
            CHECK(ek && ep && dk == dp, "rehearsal: the pads' change as a knob's (edited %d %d, mark %d %d)", ek, ep, dk, dp);
            EG_TAP(16);
            CHECK(lnp_snd_edited(song.sel) && !strcmp(ui.msg, "PAD 16 AGAIN: RESET"), "rehearsal: RESET asked first (%s)",
                  ui.msg);
            EG_TAP(16);                                  /* (2.3, QA M3: the same pad again) */
            fm1_ms += 400, frames(2);
            CHECK(!lnp_dirty() && !lnp_snd_edited(song.sel), "rehearsal: RESET, as saved");
            ui.home = 1, ui.force = 1;
        }
        {   /* SHOW: the player's sound changed under the pads (the editor, a reload): nothing of the old one given back */
            uint32_t e1;
            lnp_show_enter();
            frames(2);
            t = &trk[song.sel % NTRK];
            for (k = 0; k < 7u; k++)
                EG_TAP(k + 1u);
            CHECK(lnp_eg_svm, "SHOW again: kept");
            e1 = t->eng_req == ENGI_FM6 ? ENGI_DCO : ENGI_FM6;
            set_engine_of(t, e1);
            for (k = 0; k < 8u; k++)
                s8[k] = t->p[P_E0 + k];
            frames(2);
            CHECK(!lnp_eg_svm, "SHOW: another engine on the player, nothing kept (%x)", lnp_eg_svm);
            lnp_show_exit();
            frames(2);
            for (k = 0, n = 0; k < 8u; k++)
                n += t->p[P_E0 + k] != s8[k];
            CHECK(!n, "SHOW left: the new engine's values untouched (%u differ)", n);
            lnp_tsnd[0] = lnp_tsnd[1] = lnp_tsnd[2] = LNP_NONE;
            lnp_play_place(lnp_place_of(0));
            frames(2);
        }
        memset(&lnp_scn[1], 0, sizeof lnp_scn[1]);
        /* the drums: dark, NO ENGINE, nothing changed */
        {
            uint32_t s0 = song.sel;
            int16_t d[8];
            song.sel = TRK_DRUM;
            for (k = 0; k < 8u; k++)
                d[k] = TDRUM->p[P_E0 + k];
            frames(1);
            for (k = 0, n = 0; k < 16u; k++)
                n += !rgb(k, 0, 0, 0);
            EG_TAP(9);
            EG_TAP(16);
            for (k = 0, j = 0; k < 8u; k++)
                j += TDRUM->p[P_E0 + k] != d[k];
            CHECK(!n && !j && !strcmp(ui.msg, "NO ENGINE"), "the drums: dark (%u lit), nothing changed (%u), %s", n, j,
                  ui.msg);
            song.sel = (uint8_t)s0;
        }
#undef EG_TAP
        lnp_smk_play = 0;
    }
    {   /* (2.5) a function pad that bounces, on landing or as it is let go: one hit; two taps 130 ms apart: two; a pad that
         * plays: each its note, as it was */
        uint32_t n = 0;
        frames(20);
        lnp_pad_pick = 0xFFFFu, lnp_pad_xhit = 0;
#define HIT(v, ms) (lnp_pad_in(6, v), n += lnp_pad_xhit != 0, lnp_pad_xhit = 0, fm1_ms += (ms))
        HIT(100, 6), HIT(0, 8), HIT(100, 200), HIT(0, 12), HIT(40, 10), HIT(0, 300);
        CHECK(n == 1u, "a press that bounces twice: %u hits", n);
        n = 0, HIT(100, 60), HIT(0, 70), HIT(100, 60), HIT(0, 300);
        CHECK(n == 2u, "two taps 130 ms apart: %u hits", n);
        {   /* (QA S25-04) a DAW's notes end to end, each let go as the next comes: every one */
            uint32_t j, k;
            static const uint8_t gap[3] = {0, 1, 25};
            for (k = 0; k < 3u; k++) {
                n = 0;
                for (j = 0; j < 100u; j++)
                    HIT(90, 125u - gap[k]), HIT(0, gap[k]);
                CHECK(n == 100u, "100 notes end to end, %u ms between: %u hits", (unsigned)gap[k], n);
            }
            fm1_ms += 300, n = 0;
            HIT(120, 125), HIT(0, 1);
            for (j = 0; j < 20u; j++)
                HIT(30, 124), HIT(0, 1);
            CHECK(n >= 18u, "soft ones after a loud one: %u of 21", n);
            fm1_ms += 300, n = 0;
            HIT(110, 150), HIT(0, 8), HIT(45, 6), HIT(0, 8), HIT(35, 6), HIT(0, 8), HIT(20, 6), HIT(0, 300);
            CHECK(n == 1u, "a release that bounces three times: %u hits", n);
        }
#undef HIT
    }
    printf(fails ? "lnp_pads: FAILED\n" : "lnp_pads: ok\n");
    return fails ? 1 : 0;
}
