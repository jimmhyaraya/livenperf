/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0: the pads' four modes and the faders' table on a board that is not the SMK-37 (LNP_PADS, LNP_FADERS on
 * the FM-1's host build, as a port sets them: the VIBE), through the API a port calls (lnp_pads.c):
 *   1. a unit as new: SOUNDS; the mode steps STAGE -> PLAY -> SOUNDS -> SONG+TRACKS and round
 *   2. away from STAGE in STAGE mode: a pad is the white key n (not taken, its release not taken either)
 *   3. STAGE: (2.0 "sounds") SOUND- SOUND+ STOP > DRUMS, PUNCH and DROP while held, LATCH toggles; the lights by pad
 *      number
 *   4. SOUNDS: pad n chooses the song's place n (an empty one said, dark)
 *   5. PLAY: a note on the chosen sound's player, its pressure, its release
 *   6. SONG+TRACKS: SOUND+, DRUMS, LATCH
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
        CHECK(rgb(2, 0, 0, 0), "STAGE: nothing else sounding, STOP > dark");
        tap(2);                                          /* (STOP >: nothing to let go, nothing happens) */
        CHECK(lnp_list_pos(lnp_place) == 0u && !lnp_drums_muted(), "STAGE: STOP > alone changes nothing");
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
    printf(fails ? "lnp_pads: FAILED\n" : "lnp_pads: ok\n");
    return fails ? 1 : 0;
}
