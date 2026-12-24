/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* (2.0) LIVEnPERF's pads and faders on any board that has them (LNP_PADS, LNP_FADERS: lnp_ui.h; the SMK-37's by
 * default, a port's when it sets them, the VIBE's), taken out of lnp_smk.c as they were (Jim 2026-12-16: the pads keep
 * their four modes, STAGE, PLAY, SOUNDS, SONG+TRACKS, wherever LIVEnPERF runs; 2.0.1 a fifth, ENGINE). The pads, lit
 * and read every UI frame:
 *   STAGE        the top row the song's parts (or the set's songs), the bottom PRESET- PRESET+ TAP DRUMS, PUNCH,
 *                DROP, LATCH, END (2.1, Jim 2026-12-18: TAP TEMPO on a pad, where 2.0 had STOP >; STOP > stays on
 *                BANKS' pads, the pedal and the remote)
 *   PLAY         an instrument for the chosen sound (its scale), with pressure
 *   SOUNDS       pad n the song's place n: chosen (2.0, lnp_play_place)
 *   SONG+TRACKS  the set's songs; SOUND- SOUND+ STOP > DRUMS; LATCH; the song before / after
 *   ENGINE       (2.0.1) the chosen sound's engine: its telling settings, a pad an option (lnp_eg_*)
 * A pad's NUMBER (what a port and the MIDI speak) is 0..15 from the bottom left, the bottom row 0-7, as the SMK's white
 * keys; inside, its SLOT is the SMK's hardware pad, the top row 0-7: LNP_PP_DEG turns either into the other.
 * The board gives the pads down, their pressure and the hits of the pads the main loop takes (the SMK: its HAL, Snoop37's
 * smk_input.h; any board: lnp_pad_in, lnp_pad_press), and takes the colours (the SMK: padled_set; any: lnp_pads_rgb):
 *   lnp_pad_in(n, vel)        a pad hit (vel 1..127) or let go (0), on the audio side as the keys; 0: not taken (the
 *                             pad is the white key n, F3..G5: the board plays it as its key)
 *   lnp_pad_press(n, v)       its pressure now, 0..127 (the SMK: its own pads' from the HAL)
 *   lnp_pads_mode_step(d)     STAGE -> PLAY -> SOUNDS -> SONG+TRACKS -> ENGINE (the SMK: KNOB BANK + FADER BANK)
 *   lnp_pads_poll()           the main loop, every frame
 *   lnp_pads_leds(nl, dl, bl) ui_leds' picture -> the pads' colours
 *   lnp_pads_rgb(c)           the colours by pad number, 0..255
 *   lnp_fader_in(slot, v)     a fader at v 0..127, slot 0..7 (bank A 0-3, B 4-7; the main loop): GLO > FADERS' table,
 *                             with pickup and a dead band
 *   lnp_fader_rel(slot, s)    (2.5) the same slot s steps from the value it has: an endless knob, nothing to catch */
#if LNP_PADS
#define LNP_NPAD 16u
#if BOARD_SMK37
_Static_assert(SMK_NPAD == LNP_NPAD, "the SMK's pads");
#define LNP_PAD_HWDN(s) (fm1_in.pad_st[s] & 0x80u)
#define LNP_PAD_LIT(l, id) ((l)[id])                     /* (ui_input.c: the SMK's picture, a byte per id) */
#define LNP_PAD_WHITE SMK_WHITE_NOTE
#define LNP_PAD_LVL(v) smk_vel_lvl(v)
#else
#define LNP_PAD_HWDN(s) 0u
#define LNP_PAD_LIT(l, id) (led_pos[id] != 0xFFu && (((l)[led_pos[id] >> 3] >> (led_pos[id] & 7u)) & 1u))   /* (ui_input.c:
                                                          * the FM-1's picture, a bit per LED by its column) */
static const uint8_t LNP_PAD_WHITE[LNP_NPAD] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};   /* F3.. */
#define LNP_PAD_LVL(v) ((v) < 40u ? LV_GHOST : (v) < 80u ? LV_SOFT : (v) > 112u ? LV_HARD : LV_NORM)   /* (smk_vel.h) */
#define SMK_EXT_DAW 0x60u                                /* (lnp_on_ext_pad's key: SMK_EXT_DAW + the slot) */
#endif
#ifndef LNP_AT
#define LNP_AT BOARD_SMK37                               /* (voice.c perf_at: the tracks' pressure) */
#endif
static volatile uint16_t lnp_pad_xdn, lnp_pad_xhit;      /* lnp_pad_in's: down, hit since the last frame (slot bits) */
static uint8_t lnp_pad_xkey[LNP_NPAD];                   /* its hits given back as a white key, not let go yet (2.6, QA
                                                          * T25-01: two, the unit's pad and a controller's at once) */
static uint16_t lnp_pad_pick;                            /* the slots the main loop takes (no note) */
static uint8_t lnp_pad_play;                             /* PLAY's pads now (lnp_pads_leds): lnp_pad_in's play */
static uint8_t lnp_pad_c[LNP_NPAD][3];                   /* the colours, by slot */
#define LNP_PAD_DN(s) (LNP_PAD_HWDN(s) || ((lnp_pad_xdn >> (s)) & 1u))
static void lnp_pad_led(uint32_t s, uint8_t r, uint8_t g, uint8_t b)
{
    lnp_pad_c[s][0] = r, lnp_pad_c[s][1] = g, lnp_pad_c[s][2] = b;
#if BOARD_SMK37
    padled_set(s, r, g, b);
#endif
}

/* the screen's track colours (TE_COL), for the pads */
static const uint8_t LNP_SMK_PAL[NTRK][3] = {{40, 124, 255}, {30, 204, 112}, {255, 198, 24}, {255, 98, 26}};
#define LNP_SMK_TOP(p) ((p) < 8u)                        /* hardware pads 0..7: the top row, 8..15 the bottom */
/* (2.0 "sounds", Jim 2026-12-17) the bottom row: SOUND- SOUND+ STOP > DRUMS (were T1 T2 T3 DR), then the stage's */
enum { LNP_SP_SDN = 8, LNP_SP_SUP, LNP_SP_STOP, LNP_SP_DRUMS, LNP_SP_PUNCH, LNP_SP_DROP, LNP_SP_LATCH, LNP_SP_END };
/* (2.1, Jim 2026-12-18: "TAP TEMPO on a pad is better than on the small button") STAGE's third pad of the bottom row
 * (pad 11; a port's number 2) taps the tempo as REC does (lnp_ui.c lnp_tap: momentary until SAVE, nothing written in
 * SHOW), at the hit's ms. It was STOP > (lit only while another sound still rang, mostly LATCH's: LATCH's own pad lets
 * that go); STOP > stays on BANKS' pads, the pedal and the remote. Lit with PLAY's light (lnp_seq.c lnp_pled_blk) */
#define LNP_SP_TAP LNP_SP_STOP
static volatile uint32_t lnp_pad_hms;                    /* lnp_pad_in: the last pad taken, its hit's ms */
static uint8_t lnp_smk_stage;                            /* the pads now: 1 the stage's, 2 SOUNDS', 0 the UI's */
static uint16_t lnp_smk_held;                            /* stage pads held (hardware pad bits) */
static uint8_t lnp_smk_muted;                            /* (2.0: none; the drums' mute in SHOW is the core's) */

static void lnp_smk_dim(uint32_t p, const uint8_t *c, uint32_t sh)
{
    lnp_pad_led(p, (uint8_t)(c[0] >> sh), (uint8_t)(c[1] >> sh), (uint8_t)(c[2] >> sh));
}
static void lnp_smk_565(uint16_t v, uint8_t *c)          /* the screen's RGB565 -> the pads' RGB */
{
    c[0] = (uint8_t)((v >> 11) << 3), c[1] = (uint8_t)(((v >> 5) & 63u) << 2), c[2] = (uint8_t)((v & 31u) << 3);
}
static void lnp_smk_scol(uint8_t *c)                     /* (2.0) the sounds' colour: the song's */
{
    lnp_smk_565(LNP_SCOL[lnp_cur != LNP_NONE ? lnp_song_col(lnp_cur) : 0u], c);
}
/* (2.0) SOUND- SOUND+ STOP > DRUMS (STAGE, SONG+TRACKS): - + the song's colour, dark at the list's end; STOP > white
 * while a sound other than the chosen one still sounds (2.1: SONG+TRACKS only, STAGE's TAP there); DRUMS its colour,
 * barely when muted. Held: full */
UI_SMALL static void lnp_smk_four_leds(void)
{
    static const uint8_t WHITE[3] = {200, 200, 200};
    uint32_t n = lnp_nsounds(), at = lnp_place != LNP_NONE ? lnp_list_pos(lnp_place) : LNP_NONE, p, ring = 0;
    uint8_t c[3];
    lnp_smk_scol(c);
    for (p = 0; p < 16u; p++)
        if (p != lnp_place && lnp_place_ringing(p))
            ring = 1;
    if (!n || (at != LNP_NONE && at == 0u))
        lnp_pad_led(LNP_SP_SDN, 0, 0, 0);
    else
        lnp_smk_dim(LNP_SP_SDN, c, LNP_PAD_DN(LNP_SP_SDN) ? 0u : 3u);
    if (!n || (at != LNP_NONE && at + 1u >= n))
        lnp_pad_led(LNP_SP_SUP, 0, 0, 0);
    else
        lnp_smk_dim(LNP_SP_SUP, c, LNP_PAD_DN(LNP_SP_SUP) ? 0u : 3u);
    if (lnp_smk_stage == 1u)
        ;                                                /* (2.1: STAGE's TAP there, lnp_smk_tap_led) */
    else if (ring)
        lnp_smk_dim(LNP_SP_STOP, WHITE, LNP_PAD_DN(LNP_SP_STOP) ? 0u : 1u);
    else
        lnp_pad_led(LNP_SP_STOP, 0, 0, 0);
    lnp_smk_dim(LNP_SP_DRUMS, LNP_SMK_PAL[TRK_DRUM], lnp_drums_muted() ? 5u : LNP_PAD_DN(LNP_SP_DRUMS) ? 0u : 2u);
}
UI_SMALL static void lnp_smk_four(uint32_t p)            /* (2.0) one of them hit */
{
    if (p == LNP_SP_SDN || p == LNP_SP_SUP) {
        if (lnp_cur == LNP_NONE)
            ui_message("NO BANK LOADED");
        else
            lnp_sound_step(p == LNP_SP_SDN ? -1 : 1);
    } else if (p == LNP_SP_STOP) {
        lnp_ring_stop();
    } else {
        lnp_drums_mute_toggle();
        ui_message(lnp_drums_muted() ? "DRUMS MUTED" : "DRUMS ON");
    }
    ui.force = 1;
}

/* (2.1) TAP's light: PLAY's, from the clock (lnp_pled: playing full on the 1, mid on the beats; stopped with the
 * background clock mid on the 1, low on the beats; dark between them and after a TAP's move); no clock (stopped, or
 * recording): dim, available; a tap (here or REC) or the pad held: white, as REC's flash */
#define LNP_TAP_COL {0, 200, 220}
UI_SMALL static void lnp_smk_tap_led(void)
{
    static const uint8_t TAP[3] = LNP_TAP_COL, WHITE[3] = {200, 200, 200};
    uint32_t st = lnp_pled;
    if (LNP_PAD_DN(LNP_SP_TAP) || fm1_ms - lnp_tap_t < 120u)
        lnp_smk_dim(LNP_SP_TAP, WHITE, 0u);
    else if (st == 1u)
        lnp_pad_led(LNP_SP_TAP, 0, 0, 0);
    else
        lnp_smk_dim(LNP_SP_TAP, TAP, st == 4u ? 0u : st == 3u ? 2u : st == 2u ? 4u : 3u);
}
UI_SMALL static uint32_t lnp_pad_ms(void)                /* the TAP pad's hit, its ms (the frame's if none near) */
{
    uint32_t t = lnp_pad_hms;
#if BOARD_SMK37
    if (fm1_ms - smk_pick_ms < fm1_ms - t)
        t = smk_pick_ms;                                 /* (the SMK's own pads: its HAL's) */
#endif
    return fm1_ms - t < 200u ? t : fm1_ms;
}

/* the stage pads' lights (lnp_smk_leds, every UI frame) */
UI_SMALL static void lnp_smk_stage_leds(void)
{
    static const uint8_t PUNCH[3] = {255, 60, 0}, DROP[3] = {183, 127, 196}, WHITE[3] = {200, 200, 200},
                         RED[3] = {255, 0, 0}, GREEN[3] = {0, 220, 60};
    uint32_t p, beat = (lnp_six() & 3u) < 2u, n = lnp_cur == LNP_NONE ? 0u : lnp_scn_count();
    uint8_t c[3];
    if (!lnp_parts_on) {                                 /* (0.7: the parts hidden, the set's places, 8 a row: the one
                                                         * playing full, the one waiting blinks, others dim) */
        int32_t at = lnp_at(lnp_cur, lnp_spos), q = lnp_cue != LNP_NONE ? lnp_at(lnp_cue, lnp_qpos) : -1;
        uint32_t b0 = at > 0 ? (uint32_t)at / 8u * 8u : 0u;
        for (p = 0; p < 8u; p++) {
            uint32_t i = b0 + p;
            if (i >= lnp_set.n) {
                lnp_pad_led(p, 0, 0, 0);
                continue;
            }
            lnp_smk_565(LNP_SCOL[lnp_song_col(lnp_set.slot[i])], c);   /* (1.1: each song its colour) */
            lnp_smk_dim(p, c, (int32_t)i == q ? (beat ? 0u : 4u) : (int32_t)i == at ? 0u : 3u);
        }
        n = 0;
    }
    for (p = 0; p < 8u && lnp_parts_on; p++) {           /* the parts: playing full, waiting blinks, others dim */
        if (p >= n || p >= LNP_SCN) {
            lnp_pad_led(p, 0, 0, 0);
            continue;
        }
        lnp_smk_565(LNP_SCOL[lnp_scn_col(p)], c);
        if (p == lnp_qscn)
            lnp_smk_dim(p, c, beat ? 0u : 4u);
        else
            lnp_smk_dim(p, c, p == lnp_scene ? 0u : 3u);
    }
    lnp_smk_four_leds();
    lnp_smk_tap_led();
    lnp_smk_dim(LNP_SP_PUNCH, PUNCH, lnp_pon ? 0u : 3u);
    lnp_smk_dim(LNP_SP_DROP, DROP, lnp_drop ? 0u : 3u);
    lnp_smk_dim(LNP_SP_LATCH, WHITE, lnp_latch ? 0u : 4u);
    if (!lnp_show)
        lnp_pad_led(LNP_SP_END, 0, 0, 0);
    else if (!song.playing)
        lnp_smk_dim(LNP_SP_END, GREEN, 0u);              /* (after END: the next song) */
    else
        lnp_smk_dim(LNP_SP_END, RED, lnp_end_s != LNP_S_NONE ? (beat ? 0u : 4u) : 3u);
}

/* PLAY (KNOB BANK + FADER BANK): the 16 pads an instrument for the selected track, the bottom row first (left to right),
 * then the top: a synth track's scale from its root, 16 degrees (C3 + ROOT, OCT, TRANS); the drums' 16 sounds.
 * Velocity as the keys'. The notes in the audio block (seq.c ext_keys_block -> lnp_on_ext_pad: SMK_EXT_DAW + pad) */
static uint8_t lnp_pp_note[LNP_NPAD], lnp_pp_trk[LNP_NPAD];   /* a pad's note + 1 (or its drum lane + 1), its track */
static uint16_t lnp_pp_drum;                                 /* pads that hold a drum */
#define LNP_PP_DEG(p) ((p) >= 8u ? (p) - 8u : (p) + 8u)       /* a pad's degree / drum lane, 0..15 */
static uint32_t lnp_pp_root(const track_t *t)
{
    return (uint32_t)clamp(48 + t->p[P_ROOT] + 12 * song.octave + t->p[P_TRANS], 0, 103);
}
static void lnp_on_ext_pad(uint32_t k, uint32_t v)
{
    uint32_t p = k - SMK_EXT_DAW, sel = song.sel % NTRK, d, n, lvl;
    track_t *t = &trk[sel];
    if (p >= LNP_NPAD)
        return;
    d = LNP_PP_DEG(p);
    if (!v) {                                            /* let go: what it played, wherever it is now */
        if (!lnp_pp_note[p])
            return;
        n = lnp_pp_note[p] - 1u;
        if ((lnp_pp_drum >> p) & 1u) {
            midi_out_note(trk_midi_ch(TRK_DRUM), (uint32_t)LANE_NOTE[n & 15u], 0);
        } else {
            input_off(&trk[lnp_pp_trk[p] % NTRK], n);
            midi_out_note(LNP_KEY_CH(lnp_pp_trk[p] % NTRK), n, 0);   /* (2.0: PLAY's channel, QA MIDI 6) */
        }
        lnp_pp_note[p] = 0, lnp_pp_drum &= (uint16_t)~(1u << p);
        return;
    }
    if (layer_now() != LY_PLAY || lnp_pp_note[p])
        return;
    LNP_T_PAD(p);
    if (is_drum(t)) {
        lvl = LNP_PAD_LVL(v);
        lnp_pp_note[p] = (uint8_t)(d + 1u), lnp_pp_drum |= (uint16_t)(1u << p);
        drum_input(d, lvl, 0, 1);
        midi_out_note(trk_midi_ch(TRK_DRUM), (uint32_t)LANE_NOTE[d], lvl_vel(lvl, 100));
        if ((lnp_grid_shown() || lnp_kin()) && drum_lane != d)   /* (0.9) the GRID: the pad's sound under KNOB 1 too */
            drum_lane = (uint8_t)d, ui.force = 1;
        return;
    }
    n = scale_up(t, lnp_pp_root(t), d);
    if (n > 127u)
        return;
    lnp_pp_note[p] = (uint8_t)(n + 1u), lnp_pp_trk[p] = (uint8_t)sel;
    input_on(t, n, v);
    midi_out_note(LNP_KEY_CH(sel), n, v);
}
/* PLAY's pressure: each track's, the hardest of its pads held, for its sound's AFTERTOUCH (P_AT, voice.c); the hardest
 * of all as channel aftertouch on its MIDI channel (on a change, at most every 10 ms; 0 when let go) */
static uint8_t lnp_pp_at, lnp_pp_ch = 0xFFu;           /* what was sent, on which channel */
static uint32_t lnp_pp_at_t;
/* (1.0, Jim's Elite 2026-12-09: LEAD ROBOT's "wah" on a pad hit) a pad's pressure as the sounds take it: over the
 * pad's rest (its baseline), nothing in the hit's first 40 ms (the strike itself, not a press), then rising to it in
 * ~120 ms at most, falling at once (lnp_smk.c lnp_smk_ppoll). The HAL's pad_press (absolute, the hit's tail in it)
 * stays for TEST. (2.0) Another board's: lnp_pad_press, as it comes */
static uint8_t lnp_pp_v[LNP_NPAD];
UI_SMALL static void lnp_smk_pressure(void)
{
    uint32_t p, a = 0, ch = 0xFFu, t;
    uint8_t at[NTRK] = {0};
    for (p = 0; p < LNP_NPAD; p++)
        if (lnp_pp_note[p] && !((lnp_pp_drum >> p) & 1u)) {
            t = lnp_pp_trk[p] % NTRK;
            if (lnp_pp_v[p] > at[t])
                at[t] = lnp_pp_v[p];
            if (lnp_pp_v[p] > a)
                a = lnp_pp_v[p], ch = LNP_KEY_CH(t);   /* (2.0: PLAY's channel) */
        }
#if LNP_AT
    for (t = 0; t < NTRK; t++)
        perf_at[t] = at[t] > lnp_at_ext[t] ? at[t] : lnp_at_ext[t];   /* (2.0: a MIDI keyboard's too, QA MIDI M6) */
#endif
    if (a == lnp_pp_at || (a && fm1_ms - lnp_pp_at_t < 10u))
        return;
    if (!a)
        ch = lnp_pp_ch;                                  /* (let go: 0 where it went) */
    lnp_pp_at = (uint8_t)a, lnp_pp_at_t = fm1_ms, lnp_pp_ch = (uint8_t)ch;
    if (ch <= 15u)
        lnp_ui_midi(0x0Du | (0xD0u | ch) << 8 | a << 16);
}
UI_SMALL static void lnp_smk_play_leds(void)         /* the song's colour (2.0): the roots full, the rest dim; held white */
{
    const track_t *t = &trk[song.sel % NTRK];
    uint8_t col[3];
    uint32_t p, r = lnp_pp_root(t) % 12u;
    lnp_smk_scol(col);
    for (p = 0; p < LNP_NPAD; p++) {
        if (LNP_PAD_DN(p))
            lnp_pad_led(p, 200, 200, 200);
        else if (is_drum(t) && lnp_kin()) {              /* (2.5, UX: a user's kit: the drum chosen full, one from */
            static const uint8_t AMB[3] = {255, 160, 0}, VIO[3] = {176, 80, 255};   /* another kit violet) */
            uint32_t d = LNP_PP_DEG(p), o = lnp_ukw[LNP_UKT_DR + 3u * d] != lnp_ukw[1];
            lnp_smk_dim(p, o && d != drum_lane ? VIO : AMB, d == drum_lane ? 0u : o ? 1u : 3u);
        } else if (is_drum(t))
            lnp_smk_dim(p, col, 2u);
        else
            lnp_smk_dim(p, col, scale_up(t, lnp_pp_root(t), LNP_PP_DEG(p)) % 12u == r ? 0u : 3u);
    }
}

/* SOUNDS (KNOB BANK + FADER BANK, after PLAY; Jim 2026-12-08): pad n the song's place n (top row 1-8, bottom 9-16).
 * (2.0 "sounds", Jim 2026-12-17) the screen's mirror: a pad chooses its sound (lnp_play_place), as SELECT. Lit in the
 * song's colour: the chosen one full, its LAYER half, one still sounding (LATCH: the screen's ">") blinks with the
 * beat, the rest dim; an empty place off */
UI_SMALL static void lnp_smk_snd_leds(void)
{
    uint8_t col[3];
    uint32_t p, beat = (lnp_six() & 3u) < 2u, ly = lnp_place != LNP_NONE ? lnp_place_layer(lnp_place) : LNP_NONE;
    lnp_smk_scol(col);
    for (p = 0; p < LNP_NPAD; p++) {
        if (lnp_cur == LNP_NONE || lnp_list_pos(p) == LNP_NONE)
            lnp_pad_led(p, 0, 0, 0);
        else if (p == lnp_place)
            lnp_smk_dim(p, col, 0u);
        else if (lnp_place_ringing(p))
            lnp_smk_dim(p, col, beat ? 1u : 4u);
        else
            lnp_smk_dim(p, col, p == ly ? 1u : 3u);
    }
}
/* (1.1, Jim 2026-12-11) SONG + TRACKS: the top row the set's songs in their colours (as STAGE without parts); the
 * bottom (2.0 "sounds") SOUND- SOUND+ STOP > DRUMS, LATCH, 14 dark, 15 and 16 the song before and after in the set
 * (lnp_step, Jim 2026-12-12) */
UI_SMALL static void lnp_smk_st_leds(void)
{
    int32_t at = lnp_at(lnp_cur, lnp_spos), q = lnp_cue != LNP_NONE ? lnp_at(lnp_cue, lnp_qpos) : -1;
    uint32_t p, b0 = at > 0 ? (uint32_t)at / 8u * 8u : 0u, beat = (lnp_six() & 3u) < 2u;
    uint8_t c[3];
    for (p = 0; p < 8u; p++) {
        uint32_t i = b0 + p;
        if (i >= lnp_set.n) {
            lnp_pad_led(p, 0, 0, 0);
            continue;
        }
        lnp_smk_565(LNP_SCOL[lnp_song_col(lnp_set.slot[i])], c);
        lnp_smk_dim(p, c, (int32_t)i == q ? (beat ? 0u : 4u) : (int32_t)i == at ? 0u : 3u);
    }
    {
        static const uint8_t WHITE[3] = {200, 200, 200};
        lnp_smk_four_leds();
        lnp_smk_dim(12u, WHITE, lnp_latch ? 0u : 4u);    /* (LATCH, as STAGE's) */
        lnp_pad_led(13u, 0, 0, 0);
    }
    for (p = 14u; p < 16u; p++) {                        /* (the song before / after: its colour, none at the end) */
        int32_t j = at + (p == 14u ? -1 : 1);
        if (at < 0 || j < 0 || j >= (int32_t)lnp_set.n)
            lnp_pad_led(p, 0, 0, 0);
        else
            lnp_smk_565(LNP_SCOL[lnp_song_col(lnp_set.slot[j])], c),
                lnp_smk_dim(p, c, LNP_PAD_DN(p) ? 0u : 3u);
    }
}
UI_SMALL static void lnp_smk_st_poll(uint32_t hits)
{
    uint32_t p, dr = hits && !lnp_stage && !ui.menu && !ui.home && on_drum_page();
    for (p = 0; p < LNP_NPAD; p++) {
        uint32_t i = p - 8u;
        if (LNP_SMK_TOP(p)) {
            if ((hits >> p) & 1u) {
                int32_t at = lnp_at(lnp_cur, lnp_spos);
                lnp_nsv_src = LNP_NS_PAD(p);             /* (2.1, S21-10: the same pad answers its NOT SAVED) */
                if (!lnp_set.n)
                    ui_message("THE LIST IS EMPTY");
                else
                    lnp_set_go((at > 0 ? (uint32_t)at / 8u * 8u : 0u) + p);
            }
            continue;
        }
        if ((hits >> p) & 1u) {
            if (i < 4u)
                lnp_smk_four(p);
            else if (p == 12u)
                lnp_latch_tgl();
            else if (p >= 14u)
                lnp_nsv_src = LNP_NS_PAD(p), lnp_song_dir(p == 14u ? -1 : 1);   /* (1.1.2: as EDIT / GLO) */
        }
    }
    if (dr && song.sel != TRK_DRUM) {                    /* (2.4, QA M-1 on fed7bd05, H-10's BANKS half: GRID, KIT, DRUM */
        if (song.sel < NPART)                            /* kept after a bank or a preset, as GROOVE and PRESETS' pads */
            lnp_grid_sel = (uint8_t)(song.sel + 1u);     /* do; the keys get that player when the drums are left) */
        track_select(TRK_DRUM);
        ui.force = 1;
    }
}
/* (2.0.1, Jim 2026-12-18) ENGINE (KNOB BANK + FADER BANK, after SONGS; the Product Owner's
 * modo-engine-pads-especificacion-es.txt): the 16 pads the chosen sound's engine, its telling settings as Jr-106's
 * switches (a pad an option, dim off, full on, a colour a section): pads 9-15 (the bottom row) its main selector, pads
 * 1-4 and 5-8 two groups; pad 16 RESET (its values, EDIT's, as its preset or USER sound has them). A pad writes E1..E8 of the
 * player as a knob does (rehearsal: unsaved, kept by a save); in SHOW for the moment: given back at a part, a song or
 * Show's end (lnp_eg_back). The lights follow the values (a knob, a preset). Kinds: R one of several (lit: the value),
 * T two values (lit: not the first), S steps (lit: the nearest; the lit one tapped: the first). The drums, an engine
 * with no row: dark, "NO ENGINE" */
enum { LNP_EG_R, LNP_EG_T, LNP_EG_S,
       LNP_EG_W };   /* (2.6, J-106) a wave a pad, each on or off, of E = SAW PLS S+P OFF: lit those that sound */
enum { LNP_EC_B, LNP_EC_O, LNP_EC_G, LNP_EC_C, LNP_EC_A };   /* oscillator, filter, level, chorus / layers, motion */
static const uint8_t LNP_EG_COL[6][3] = {{40, 124, 255}, {255, 98, 26}, {30, 204, 112}, {0, 200, 200}, {255, 176, 0},
                                         {150, 60, 255}};   /* (+ RESET's violet) */
/* the steps (S: 3 or 4) and the two values (T) */
enum { LNP_EV_P4, LNP_EV_P3, LNP_EV_DTN, LNP_EV_RES, LNP_EV_FB, LNP_EV_BI, LNP_EV_SEMI, LNP_EV_ACC, LNP_EV_SAW,
       LNP_EV_PLS, LNP_EV_SUB, LNP_EV_BARK, LNP_EV_ON, LNP_EV_CT };
static const int8_t LNP_EV[][4] = {{0, 43, 85, 127}, {0, 64, 127}, {0, 8, 25, 64}, {0, 50, 90, 127}, {0, 2, 4, 7},
                                   {0, 21, 42, 63}, {-12, 0, 12}, {20, 110}, {0, 110}, {0, 64}, {0, 80}, {0, 100}, {0, 1},
                                   {0, 7, 15, 30}};
/* a group: engine, first pad (1..16, the spec's: 1-8 the top row = the hardware's slots 0-7), pads, kind, E1..E8,
 * colour; R its first value, T / S its values (LNP_EV) */
#define ENGI_ANALOG 0u                                   /* (engines.c ENGINES[]: the ones core.h does not name) */
#define ENGI_FORMANT 5u
_Static_assert(ENGI_DRAWBAR == 7u, "ENGINES[]");
typedef struct {
    uint8_t eng, pn, ke;
    int8_t a;
} lnp_eg_t;
/* (2.6) x 9..16: X1..X8 (P_X0.., EDIT 3 and 4), which follow E8: bit 7 of pn */
_Static_assert(P_X0 == P_E0 + 8, "LNP_EG_E");
#define EG(e, p, n, k, x, c, a) {ENGI_##e, (uint8_t)(((p) - 1) | ((n) - 1) << 4 | (((x) - 1) & 8) << 4), \
                                (uint8_t)((k) | (((x) - 1) & 7) << 2 | (c) << 5), (a)}
#define R_ LNP_EG_R
#define T_ LNP_EG_T
#define S_ LNP_EG_S
static const lnp_eg_t LNP_EG[] = {
    EG(ANALOG, 9, 7, R_, 1, LNP_EC_B, 0), EG(ANALOG, 1, 4, S_, 2, LNP_EC_B, LNP_EV_DTN), EG(ANALOG, 5, 4, S_, 7, LNP_EC_O, LNP_EV_P4),
    EG(ACID, 9, 2, R_, 1, LNP_EC_B, 0), EG(ACID, 11, 4, S_, 3, LNP_EC_O, LNP_EV_RES), EG(ACID, 15, 1, T_, 6, LNP_EC_A, LNP_EV_ACC),
    EG(ACID, 1, 4, S_, 5, LNP_EC_A, LNP_EV_P4), EG(ACID, 5, 4, S_, 4, LNP_EC_O, LNP_EV_P4),
    EG(BLADE, 9, 4, S_, 1, LNP_EC_C, LNP_EV_P4), EG(BLADE, 13, 3, S_, 5, LNP_EC_A, LNP_EV_P3),
    EG(BLADE, 1, 4, S_, 4, LNP_EC_B, LNP_EV_CT), EG(BLADE, 5, 4, S_, 6, LNP_EC_A, LNP_EV_P4),
#if LNP_CHIP
    EG(CHIP, 9, 1, R_, 1, LNP_EC_B, 0), EG(CHIP, 10, 6, R_, 1, LNP_EC_B, 2),   /* (4BIT, 8BIT .. SIDHP: 4B/2, SIDNT the knob's) */
    EG(CHIP, 1, 8, R_, 2, LNP_EC_B, 0),                                       /* (SID: TRIO's first 8; the others: LOFI's 5) */
#endif
    EG(CLAV, 9, 4, R_, 1, LNP_EC_B, 0), EG(CLAV, 13, 3, R_, 2, LNP_EC_O, 0), EG(CLAV, 1, 4, S_, 4, LNP_EC_A, LNP_EV_P4),
    EG(CLAV, 5, 4, S_, 8, LNP_EC_O, LNP_EV_P4),
    EG(DCO, 9, 2, LNP_EG_W, 1, LNP_EC_B, 0), EG(DCO, 11, 1, T_, 3, LNP_EC_B, LNP_EV_SUB),
    EG(DCO, 12, 4, R_, 8, LNP_EC_C, 0), EG(DCO, 1, 4, R_, 5, LNP_EC_O, 0), EG(DCO, 5, 3, S_, 4, LNP_EC_G, LNP_EV_P3),
    EG(DRAWBAR, 9, 7, R_, 1, LNP_EC_B, 0), EG(DRAWBAR, 1, 3, R_, 8, LNP_EC_C, 0), EG(DRAWBAR, 4, 5, R_, 5, LNP_EC_A, 0),
#if LNP_FISA
    EG(FISA, 9, 7, R_, 1, LNP_EC_B, 0), EG(FISA, 1, 3, R_, 8, LNP_EC_C, 0), EG(FISA, 4, 5, R_, 5, LNP_EC_A, 0),
#endif
    EG(FM6, 9, 4, S_, 2, LNP_EC_B, LNP_EV_FB), EG(FM6, 13, 3, S_, 7, LNP_EC_C, LNP_EV_P3), EG(FM6, 1, 4, S_, 3, LNP_EC_O, LNP_EV_BI),
    EG(FM6, 5, 4, S_, 5, LNP_EC_A, LNP_EV_BI),
    EG(FORMANT, 9, 4, S_, 1, LNP_EC_O, LNP_EV_P4), EG(FORMANT, 13, 3, S_, 4, LNP_EC_B, LNP_EV_SEMI),
    EG(FORMANT, 1, 4, S_, 5, LNP_EC_B, LNP_EV_P4), EG(FORMANT, 5, 4, S_, 6, LNP_EC_G, LNP_EV_P4),
#if LNP_JU8
    EG(JU8, 9, 4, R_, 5, LNP_EC_B, 0), EG(JU8, 13, 3, R_, 6, LNP_EC_B, 0), EG(JU8, 1, 4, S_, 9, LNP_EC_A, LNP_EV_P4),   /* (XMOD) */
    EG(JU8, 5, 4, S_, 2, LNP_EC_O, LNP_EV_P4),
#endif
    EG(LA, 9, 7, R_, 1, LNP_EC_B, 0), EG(LA, 1, 4, R_, 4, LNP_EC_B, 0), EG(LA, 5, 4, S_, 6, LNP_EC_A, LNP_EV_P4),
    EG(LADDER, 9, 4, R_, 1, LNP_EC_B, 0), EG(LADDER, 13, 3, S_, 4, LNP_EC_G, LNP_EV_P3),   /* (OSC2's level: WAV2's interval the knob's) */
    EG(LADDER, 1, 4, S_, 7, LNP_EC_O, LNP_EV_P4), EG(LADDER, 5, 4, S_, 8, LNP_EC_O, LNP_EV_P4),   /* (DRV orange as elsewhere, QA ENG-04) */
    EG(NOISE, 9, 4, R_, 1, LNP_EC_B, 0), EG(NOISE, 13, 3, S_, 7, LNP_EC_A, LNP_EV_P3), EG(NOISE, 1, 4, S_, 2, LNP_EC_O, LNP_EV_P4),
    EG(NOISE, 5, 4, S_, 6, LNP_EC_G, LNP_EV_P4),
#if LNP_OPS4
    EG(OPS4, 9, 7, R_, 1, LNP_EC_B, 0), EG(OPS4, 1, 4, S_, 5, LNP_EC_O, LNP_EV_P4), EG(OPS4, 5, 4, S_, 6, LNP_EC_A, LNP_EV_P4),
#endif
    EG(PHASE, 9, 7, R_, 1, LNP_EC_B, 0), EG(PHASE, 1, 4, S_, 3, LNP_EC_O, LNP_EV_P4), EG(PHASE, 5, 1, T_, 6, LNP_EC_B, LNP_EV_ON),
    EG(PHASE, 6, 3, S_, 8, LNP_EC_G, LNP_EV_P3),
    EG(PHYS, 9, 4, R_, 1, LNP_EC_B, 0), EG(PHYS, 13, 3, S_, 8, LNP_EC_G, LNP_EV_P3), EG(PHYS, 1, 4, S_, 4, LNP_EC_A, LNP_EV_P4),
    EG(PHYS, 5, 4, S_, 3, LNP_EC_O, LNP_EV_P4),
    EG(POLYMOD, 9, 4, R_, 1, LNP_EC_B, 0), EG(POLYMOD, 13, 3, R_, 2, LNP_EC_B, 0), EG(POLYMOD, 1, 4, R_, 6, LNP_EC_A, 0),
    EG(POLYMOD, 5, 4, S_, 5, LNP_EC_O, LNP_EV_P4),
    EG(REED, 9, 7, R_, 1, LNP_EC_B, 0), EG(REED, 1, 4, S_, 6, LNP_EC_A, LNP_EV_P4), EG(REED, 5, 4, S_, 5, LNP_EC_G, LNP_EV_P4),
    EG(SAMPLE, 9, 7, R_, 1, LNP_EC_B, 0), EG(SAMPLE, 1, 1, T_, 4, LNP_EC_A, LNP_EV_ON), EG(SAMPLE, 2, 3, S_, 3, LNP_EC_G, LNP_EV_P3),
    EG(SAMPLE, 5, 4, S_, 7, LNP_EC_O, LNP_EV_P4),                            /* (DRV: E7, the spec's E6 is empty) */
#if FELUCCA_SLICE
    EG(SLICE, 9, 5, R_, 2, LNP_EC_B, 0), EG(SLICE, 14, 2, R_, 5, LNP_EC_A, 0), EG(SLICE, 1, 4, R_, 1, LNP_EC_B, 0),
    EG(SLICE, 5, 1, T_, 6, LNP_EC_A, LNP_EV_ON), EG(SLICE, 6, 3, S_, 7, LNP_EC_G, LNP_EV_P3),
#endif
    EG(STRINGS, 9, 4, S_, 1, LNP_EC_G, LNP_EV_P4), EG(STRINGS, 13, 3, S_, 6, LNP_EC_C, LNP_EV_P3),
    EG(STRINGS, 1, 4, S_, 5, LNP_EC_O, LNP_EV_P4), EG(STRINGS, 5, 4, S_, 7, LNP_EC_A, LNP_EV_P4),
    EG(SUPERSAW, 9, 3, R_, 3, LNP_EC_B, 0), EG(SUPERSAW, 12, 4, S_, 1, LNP_EC_C, LNP_EV_P4),
    EG(SUPERSAW, 1, 4, S_, 2, LNP_EC_G, LNP_EV_P4), EG(SUPERSAW, 5, 4, S_, 4, LNP_EC_B, LNP_EV_P4),
    EG(TINE, 9, 2, R_, 1, LNP_EC_B, 0), EG(TINE, 11, 3, S_, 5, LNP_EC_A, LNP_EV_P3), EG(TINE, 14, 1, T_, 3, LNP_EC_O, LNP_EV_BARK),
    EG(TINE, 1, 4, S_, 2, LNP_EC_G, LNP_EV_P4), EG(TINE, 5, 4, S_, 4, LNP_EC_A, LNP_EV_P4),
#if LNP_WAVE
    EG(WAVE, 9, 7, R_, 1, LNP_EC_B, 0), EG(WAVE, 1, 4, S_, 2, LNP_EC_A, LNP_EV_P4), EG(WAVE, 5, 4, S_, 5, LNP_EC_C, LNP_EV_P4),
#endif
#if LNP_OBX
    EG(OBX, 9, 4, R_, 5, LNP_EC_B, 0), EG(OBX, 13, 3, S_, 4, LNP_EC_G, LNP_EV_P3), EG(OBX, 1, 4, R_, 6, LNP_EC_B, 0),
    EG(OBX, 5, 4, S_, 2, LNP_EC_O, LNP_EV_RES),
#endif
#if LNP_CUERPO
    EG(CUERPO, 9, 5, R_, 5, LNP_EC_B, 0), EG(CUERPO, 1, 4, R_, 1, LNP_EC_C, 0), EG(CUERPO, 5, 4, S_, 3, LNP_EC_A, LNP_EV_P4),
#endif
};
#undef R_
#undef T_
#undef S_
#undef EG
#define LNP_EG_P0(g) ((g)->pn & 15u)                     /* its first slot */
#define LNP_EG_N(g) ((((g)->pn >> 4) & 7u) + 1u)
#define LNP_EG_K(g) ((g)->ke & 3u)
#define LNP_EG_E(g) (((g)->ke >> 2 & 7u) | ((g)->pn >> 7) << 3)
#define LNP_EGV 16u                                      /* the values it keeps and resets: E1..E8, X1..X8 */
#define LNP_EG_C(g) ((g)->ke >> 5)
#define LNP_EG_WB(v) (((uint32_t)(v) + 1u) & 3u)         /* (W) the waves on: 1 SAW, 2 PLS */
#define LNP_EG_RESET 15u                                 /* (pad 16) */
static uint8_t lnp_eg_svm, lnp_eg_svs, lnp_eg_svp[NPART];   /* SHOW: the players whose values the pads moved, the part, */
static uint16_t lnp_eg_svc;                              /* the song, each one's place, its sound (engine, preset, */
static uint8_t lnp_eg_svk[NPART][2];                     /* USER), its values before */
static uint16_t lnp_eg_svu[NPART];
static int16_t lnp_eg_sv[NPART][LNP_EGV];
UI_SMALL static track_t *lnp_eg_trk(void)                /* the chosen sound's player, 0: the drums */
{
    track_t *t = &trk[song.sel % NTRK];
    return is_drum(t) ? 0 : t;
}
UI_SMALL static const lnp_eg_t *lnp_eg_at(const track_t *t, uint32_t p)   /* slot p's group, 0: none */
{
    uint32_t i;
    for (i = 0; t && i < NELEM(LNP_EG); i++)
        if (LNP_EG[i].eng == t->eng_req && p >= LNP_EG_P0(&LNP_EG[i]) && p < LNP_EG_P0(&LNP_EG[i]) + LNP_EG_N(&LNP_EG[i]))
            return &LNP_EG[i];
    return 0;
}
UI_SMALL static int lnp_eg_has(const track_t *t)         /* its engine has a row */
{
    uint32_t i;
    for (i = 0; t && i < NELEM(LNP_EG); i++)
        if (LNP_EG[i].eng == t->eng_req)
            return 1;
    return 0;
}
/* the value pad i of g gives (S: step i) */
UI_SMALL static int32_t lnp_eg_val(const lnp_eg_t *g, uint32_t i)
{
    return LNP_EG_K(g) == LNP_EG_R || LNP_EG_K(g) == LNP_EG_W ? g->a + (int32_t)i : LNP_EV[g->a][i];
}
/* the pad of g lit now: R the value's (none: LNP_NONE), T 1 on / 0 off, S the step nearest */
UI_SMALL static uint32_t lnp_eg_lit(const track_t *t, const lnp_eg_t *g)
{
    int32_t v = t->p[P_E0 + LNP_EG_E(g)], d, best = 0x7FFF;
    uint32_t i, n = LNP_EG_N(g), k = LNP_NONE;
    if (LNP_EG_K(g) == LNP_EG_T)
        return v != LNP_EV[g->a][0];
    for (i = 0; i < n; i++) {
        d = v - lnp_eg_val(g, i);
        d = d < 0 ? -d : d;
        if (LNP_EG_K(g) == LNP_EG_R ? !d : d < best)
            best = d, k = i;
    }
    return k;
}
/* (QA ENG-03) a pad's value this sound cannot take: out of range (CHIP's LOFI waves), a SAMPLE set not installed */
UI_SMALL static int lnp_eg_off(const track_t *t, const lnp_eg_t *g, const param_desc_t *d, int32_t v)
{
    if (v < d->min || v > d->max)
        return 1;
    return LNP_EG_K(g) == LNP_EG_R && !LNP_EG_E(g) && ENGINES[t->eng_req % NENGINES] == &ENG_SAMPLE &&
           (uint32_t)v < SMP_NSETS && smp_res((uint32_t)v) >= SMP_NALL;
}
/* the values (LNP_EGV) its sound has as saved (its USER sound's, else its preset's); 0: none to go back to */
UI_SMALL static int lnp_eg_saved(const track_t *t, int16_t *v8)
{
    uint32_t u = user_of(t), i;
    int16_t v[P_NALL];
    if (u < UP_SLOTS) {
        up_cvalues(up_crec(u), v);
    } else {
        const engine_t *e = ENGINES[t->eng_req % NENGINES];
        if (!e->npresets || (uint32_t)(t - trk) >= NPART || lnp_smp_subbed((uint32_t)(t - trk)))
            return 0;
        preset_x(v, t->eng_req, t->preset % e->npresets);
        for (i = 0; i < 8u; i++)
            v[P_E0 + i] = (int16_t)e->presets[t->preset % e->npresets].e[i];
    }
    for (i = 0; i < LNP_EGV; i++)
        v8[i] = v[P_E0 + i];
    return 1;
}
UI_SMALL static int lnp_eg_same(uint32_t k)             /* player k still on the sound kept */
{
    return lnp_tsnd[k] == lnp_eg_svp[k] && trk[k].eng_req == lnp_eg_svk[k][0] && trk[k].preset == lnp_eg_svk[k][1] &&
           trk[k].user == lnp_eg_svu[k];
}
#if LNP_FADERS
static void lnp_fsv_orig(uint32_t t, uint32_t id, int16_t *v);   /* (below: a fader's kept value, QA ENG-01) */
#endif
UI_SMALL static void lnp_eg_keep(const track_t *t)       /* SHOW: its values before the pads' first change */
{
    uint32_t k = (uint32_t)(t - trk), i;
    if (!lnp_show || k >= NPART || ((lnp_eg_svm >> k) & 1u))
        return;
    if (!lnp_eg_svm)
        lnp_eg_svc = (uint16_t)lnp_cur, lnp_eg_svs = lnp_scene;
    lnp_eg_svm |= (uint8_t)(1u << k), lnp_eg_svp[k] = lnp_tsnd[k];
    lnp_eg_svk[k][0] = t->eng_req, lnp_eg_svk[k][1] = t->preset, lnp_eg_svu[k] = t->user;
    for (i = 0; i < LNP_EGV; i++) {
        lnp_eg_sv[k][i] = t->p[P_E0 + i];
#if LNP_FADERS
        lnp_fsv_orig(k, P_E0 + i, &lnp_eg_sv[k][i]);     /* (a fader moved it first in this Show: the value before it) */
#endif
    }
}
UI_SMALL static void lnp_eg_back(void)                   /* SHOW's values given back (its end, a part change) */
{
    uint32_t k, i;
    for (k = 0; k < NPART; k++)
        if (((lnp_eg_svm >> k) & 1u) && lnp_cur == lnp_eg_svc && lnp_eg_same(k))
            for (i = 0; i < LNP_EGV; i++)
                trk[k].p[P_E0 + i] = lnp_eg_sv[k][i];
    lnp_eg_svm = 0;
}
UI_SMALL static void lnp_eg_poll(void)                   /* every frame: SHOW's part changed; another song, a sound */
{
    uint32_t k;
    if (!lnp_eg_svm)
        return;
    if (!lnp_show || lnp_cur != lnp_eg_svc)              /* (Show left by lnp_show_exit: given back there; a song */
        lnp_eg_svm = 0;                                  /* loaded: its sounds as saved) */
    else if (lnp_scene != lnp_eg_svs)
        lnp_eg_back();
    for (k = 0; k < NPART; k++)                          /* (another sound on that player: the song's, as saved) */
        if (!lnp_eg_same(k))
            lnp_eg_svm &= (uint8_t)~(1u << k);
}
UI_SMALL static void lnp_eg_leds(void)
{
    const track_t *t = lnp_eg_trk();
    uint32_t p;
    if (!lnp_eg_has(t)) {
        for (p = 0; p < LNP_NPAD; p++)
            lnp_pad_led(p, 0, 0, 0);
        return;
    }
    for (p = 0; p < LNP_NPAD; p++) {
        const lnp_eg_t *g = lnp_eg_at(t, p);
        const param_desc_t *d;
        uint32_t i, k;
        int32_t v;
        if (p == LNP_EG_RESET) {
            lnp_smk_dim(p, LNP_EG_COL[5], LNP_PAD_DN(p) ? 0u : 2u);
            continue;
        }
        if (!g) {
            lnp_pad_led(p, 0, 0, 0);
            continue;
        }
        i = p - LNP_EG_P0(g), k = lnp_eg_lit(t, g), v = lnp_eg_val(g, i);
        d = track_desc(t, P_E0 + LNP_EG_E(g));
        if (LNP_EG_K(g) == LNP_EG_R && lnp_eg_off(t, g, d, v))
            lnp_pad_led(p, 0, 0, 0);                     /* (not this mode's: CHIP's LOFI waves; a SAMPLE set not here) */
        else if (LNP_EG_K(g) == LNP_EG_S)                /* (the steps up to the value: a bar) */
            lnp_smk_dim(p, LNP_EG_COL[LNP_EG_C(g)], i == k ? 0u : i < k ? 2u : 3u);
        else
            lnp_smk_dim(p, LNP_EG_COL[LNP_EG_C(g)], (LNP_EG_K(g) == LNP_EG_W ? (LNP_EG_WB(t->p[P_E0 + LNP_EG_E(g)]) >> i) & 1u :
                                                    LNP_EG_K(g) == LNP_EG_T ? k != 0u : i == k) ? 0u : 3u);
    }
}
UI_SMALL static void lnp_eg_say(const track_t *t, const param_desc_t *d, int32_t v)   /* "<ENGINE> <param>: <value>" */
{
    char b[40], val[8];
    const char *u;
    str_cpy(b, ENGINES[t->eng_req % NENGINES]->name, 12);
    str_cpy(b + str_len(b), " ", 2);
    if (!d) {
        str_cpy(b + str_len(b), "RESET", 6);
    } else {
        param_format(d, v, val, &u);
        str_cpy(b + str_len(b), d->label, 8);
        str_cpy(b + str_len(b), ": ", 3);
        str_cpy(b + str_len(b), val, 8);
        str_cpy(b + str_len(b), u, 5);
    }
    ui_message(b);
}
/* (2.3, QA M3) RESET's question: ui.arm's (its 2.5 s, shown while armed), not a page's (0xD0.., lnp_arm_poll: the pad's
 * own touch would end it); asked for that player (+ 1) */
#define LNP_EG_ARM 0xCEu
static uint8_t lnp_eg_ask;
UI_SMALL static void lnp_eg_tap(uint32_t p)
{
    track_t *t = lnp_eg_trk();
    const lnp_eg_t *g = lnp_eg_at(t, p);
    const param_desc_t *d;
    int16_t v8[LNP_EGV];
    uint32_t i, k, e;
    int32_t v;
    ui.force = 1;
    if (!lnp_eg_has(t)) {
        ui_message("NO ENGINE");
        return;
    }
    if (ui.arm == LNP_EG_ARM && (p != LNP_EG_RESET || lnp_eg_ask != (uint8_t)(t - trk + 1)))
        ui.arm = 0, ui.arm_t = 0;                        /* (another pad, another player: a no) */
    if (p == LNP_EG_RESET) {                             /* the values as saved */
        if (lnp_eg_saved(t, v8)) {
            for (i = 0; i < LNP_EGV && t->p[P_E0 + i] == v8[i]; i++)
                ;
            if (i < LNP_EGV && !lnp_show && ui.arm != LNP_EG_ARM) {   /* (2.3, QA M3 on 2.2: rehearsal, an edit to lose:
                                                          * asked first, as SAVE twice; the same pad again resets,
                                                          * anything else is a no. Show: at once, as ever, nothing there
                                                          * is kept: lnp_eg_back) */
                ui.arm = LNP_EG_ARM, ui.arm_t = UI_ARM_T;
                lnp_eg_ask = (uint8_t)(t - trk + 1);
                ui_message("PAD 16 AGAIN: RESET");
                return;
            }
            ui.arm = 0, ui.arm_t = 0;
            lnp_eg_keep(t);
            for (i = 0; i < LNP_EGV; i++)
                t->p[P_E0 + i] = v8[i];
        } else if (lnp_smp_subbed((uint32_t)(t - trk))) {
            ui_message("SAMPLES NOT INSTALLED");         /* (QA ENG-02: TINE EP in a SAMPLE's place, nothing to reset) */
            return;
        }
        lnp_eg_say(t, 0, 0);
        return;
    }
    if (!g)
        return;
    e = LNP_EG_E(g), i = p - LNP_EG_P0(g), k = lnp_eg_lit(t, g);
    d = track_desc(t, P_E0 + e);
    if (LNP_EG_K(g) == LNP_EG_W)
        v = (int32_t)(((LNP_EG_WB(t->p[P_E0 + e]) ^ (1u << i)) - 1u) & 3u);
    else if (LNP_EG_K(g) == LNP_EG_T)
        v = d->names && d->max > 1 ? (t->p[P_E0 + e] >= d->max ? 0 : t->p[P_E0 + e] + 1)   /* (2.6: J-CZ1's LINE, round) */
                                   : LNP_EV[g->a][k ? 0 : 1];
    else if (LNP_EG_K(g) == LNP_EG_S && i == k && t->p[P_E0 + e] == lnp_eg_val(g, i))
        v = LNP_EV[g->a][0];                             /* (the step's own value tapped: the first, OFF; near it, the
                                                          * step's value: coordinator on QA VIBE, ANALOG DTN 10 ct, 8) */
    else
        v = lnp_eg_val(g, i);
    if (lnp_eg_off(t, g, d, v))
        return;                                          /* (a dark pad: not this mode's, a set not installed) */
    lnp_eg_keep(t);
    t->p[P_E0 + e] = (int16_t)v;
    lnp_eg_say(t, track_desc(t, P_E0 + e), v);
}

UI_SMALL static void lnp_smk_sound(uint32_t p)
{
    uint32_t dr = !lnp_stage && !ui.menu && !ui.home && (on_drum_page() || cur_page()->graph == GR_LGRV);
    char nm[16];
    if (lnp_cur == LNP_NONE)                             /* (0.9, Jim: what to do, said) */
        ui_message("NO BANK LOADED");
    else if (lnp_list_pos(p) == LNP_NONE)
        ui_message("EMPTY PLACE");
    else {
        lnp_play_place(p);                               /* (2.0: the sound chosen, as SELECT) */
        if (dr && on_drum_page()) {                      /* (2.3, QA H-10: GRID, KIT, DRUM kept, on the drums; the */
            if (song.sel < NPART)                        /* chosen preset's player the keys get when the drums are */
                lnp_grid_sel = (uint8_t)(song.sel + 1u); /* left, lnp_drums_back, lnp_poll) */
            track_select(TRK_DRUM);
        }
        if (dr && !(ui.msg_t && str_eq(ui.msg, "LOST: PRESET UNSTORED"))) {   /* (and GROOVE's: said, nothing else
                                                         * shows it; a lost edit said first) */
            lnp_snd_label(nm, lnp_cur, p);
            ui_say("PRESET ", nm);
        }
    }
    ui.force = 1;
}

/* a stage pad down / up (lnp_smk_poll) */
UI_SMALL static void lnp_smk_press(uint32_t p)
{
    if (LNP_SMK_TOP(p) && !lnp_parts_on) {               /* (0.7: the parts hidden) the set's place, 8 a row */
        int32_t at = lnp_at(lnp_cur, lnp_spos);
        lnp_nsv_src = LNP_NS_PAD(p);                     /* (2.1, S21-10: the same pad answers its NOT SAVED) */
        lnp_set_go((at > 0 ? (uint32_t)at / 8u * 8u : 0u) + p);
        return;
    }
    if (LNP_SMK_TOP(p)) {                                /* a part: as a STAGE-layer key (QUANT: on its bar) */
        if (lnp_cur == LNP_NONE)
            ui_message("NO BANK");
        else if (p < lnp_scn_count())
            lnp_scene_go(p);
        else
            ui_message("NO SUCH PART");
        return;
    }
    if (p == LNP_SP_TAP) {                               /* (2.1: TAP, as REC; ui.bpm_t shows the tempo) */
        lnp_tap(lnp_pad_ms());
        ui.force = 1;
    } else if (p >= LNP_SP_SDN && p <= LNP_SP_DRUMS) {   /* (2.0: PRESET- PRESET+ DRUMS) */
        lnp_smk_four(p);
    } else if (p == LNP_SP_PUNCH) {
        lnp_punch_hold(1);
    } else if (p == LNP_SP_DROP) {
        lnp_drop_hold(1);
    } else if (p == LNP_SP_LATCH) {
        lnp_latch_tgl();
    } else if (p == LNP_SP_END && lnp_show) {
        if (song.playing)
            lnp_end_tgl();
        else
            lnp_step(1);                                 /* (stopped: the next song) */
    }
}
UI_SMALL static void lnp_smk_release(uint32_t p)
{
    if (p == LNP_SP_PUNCH && !(lnp_sbtn & 1u))           /* (FX still held in SHOW: its PUNCH goes on) */
        lnp_punch_hold(0);
    else if (p == LNP_SP_DROP && !(lnp_sbtn & 2u))
        lnp_drop_hold(0);
}

/* the PUNCH pad's pressure: while it holds the effect (not FX held in SHOW) the depth goes from a third of PUNCH
 * DEPTH (touched) to all of it (pressed hard) [the curve to tune on the unit]; else PUNCH DEPTH as it is */
#define LNP_SMK_PFLOOR 48u
UI_SMALL static void lnp_smk_pwet(void)
{
    uint32_t w = lnp_pdepth;
    if (((lnp_smk_held >> LNP_SP_PUNCH) & 1u) && !(lnp_sbtn & 1u))
        w = w * (LNP_SMK_PFLOOR + lnp_pp_v[LNP_SP_PUNCH]) / (LNP_SMK_PFLOOR + 127u);   /* (1.0: as the sounds' pressure) */
    lnp_pwet = (uint8_t)w;
}

static volatile uint8_t lnp_pad_touch;               /* (2.0, QA NV-15) a pad played in PLAY (the audio side): seen by */
                                                     /* lnp_pads_poll, a no to a question armed as a key */
/* (2.0) a board's pads (not the SMK's own: its HAL routes those, smk_input.h smk__padq) */
static int lnp_pad_in(uint32_t n, uint32_t v)
{
    static lnp_bnc_t bn[LNP_NPAD];                       /* (lnp_seq.c lnp_bounce) */
    uint32_t s, b;
    if (n >= LNP_NPAD)
        return 0;
    s = LNP_PP_DEG(n), b = 1u << s;
    if (!v) {                                            /* let go: where its hit went */
        lnp_pad_xdn &= (uint16_t)~b;
        bn[s].off = fm1_ms | 1u;
#if !BOARD_SMK37
        lnp_pp_v[s] = 0;
#endif
        if (lnp_pad_xkey[s]) {
            lnp_pad_xkey[s]--;
            return 0;
        }
        lnp_on_ext_pad(SMK_EXT_DAW + s, 0);
        return 1;
    }
    if (!(lnp_pad_xdn & b))
        lnp_pad_xkey[s] = 0;                             /* (a let go lost: not counted) */
    lnp_pad_xdn |= (uint16_t)b;
    if (lnp_pad_pick & b) {
        if (lnp_bounce(&bn[s], v))
            return 1;
        lnp_pad_xhit |= (uint16_t)b;
        lnp_pad_hms = fm1_ms;                            /* (2.1: TAP's ms) */
        return 1;
    }
    if (lnp_pad_play) {
        lnp_pad_touch = 1;                               /* (QA NV-15: a no to a question armed, lnp_pads_poll) */
        lnp_on_ext_pad(SMK_EXT_DAW + s, v > 127u ? 127u : v);
        return 1;
    }
    if (lnp_pad_xkey[s] < 2u)
        lnp_pad_xkey[s]++;                               /* (the white key n: the board's) */
    return 0;
}
static void lnp_pad_press(uint32_t n, uint32_t v)
{
#if BOARD_SMK37
    (void)n, (void)v;                                    /* (the SMK: its own pads' only, lnp_smk_ppoll) */
#else
    if (n < LNP_NPAD && ((lnp_pad_xdn >> LNP_PP_DEG(n)) & 1u))
        lnp_pp_v[LNP_PP_DEG(n)] = (uint8_t)(v > 127u ? 127u : v);
#endif
}
static void lnp_pads_rgb(uint8_t c[LNP_NPAD][3])
{
    uint32_t n;
    for (n = 0; n < LNP_NPAD; n++)
        c[n][0] = lnp_pad_c[LNP_PP_DEG(n)][0], c[n][1] = lnp_pad_c[LNP_PP_DEG(n)][1],
        c[n][2] = lnp_pad_c[LNP_PP_DEG(n)][2];
}
UI_SMALL static void lnp_pads_mode_step(int32_t d)        /* d 1: STAGE -> PLAY -> SOUNDS -> SONG+TRACKS (2.0.1: said
                                                          * "PADS: SONGS", no tracks in 2.0) -> ENGINE (2.0.1),
                                                          * round; d -1: the other way (2.6, UX, the Launchkey's) */
{
    static const char *const M[LNP_PADS_N] = {"PADS: STAGE", "PADS: PLAY", "PADS: PRESETS", "PADS: BANKS", "PADS: ENGINE"};
    if (lnp_kin())
        return;                                          /* (2.5, UX S6: in a kit the pads are its drums) */
    lnp_smk_play = (uint8_t)((lnp_smk_play + (d < 0 ? LNP_PADS_N - 1u : 1u)) % LNP_PADS_N);   /* (1.1: SONG + TRACKS; 2.0.1: ENGINE) */
    ui_message(M[lnp_smk_play]);
    lnp_set_touch();                                     /* (0.7: remembered, the setlist's ext[6]) */
    ui.force = 1;
}
static void lnp_pads_mode_next(void) { lnp_pads_mode_step(1); }

/* ui_leds' picture (one byte per id, the note keys LED_KEY(k)) -> the pads: a mode's, else the white keys F3..G5, lit /
 * glowing / backlit as the FM-1's in the track's colour */
UI_SMALL static void lnp_pads_leds(const uint8_t *nl, const uint8_t *dl, const uint8_t *bl)
{
    uint8_t col[3];
    uint32_t w, g = 0;
    lnp_smk_scol(col);
    lnp_pad_play = (lnp_smk_play == 1u || lnp_kin()) && layer_now() == LY_PLAY && !ui.menu;   /* (a layer held: its pads, as before) */
    if (lnp_pad_play) {
        lnp_smk_play_leds();
        return;
    }
    if (lnp_smk_stage == 2u) {
        lnp_smk_snd_leds();
        return;
    }
    if (lnp_smk_stage == 3u) {
        lnp_smk_st_leds();
        return;
    }
    if (lnp_smk_stage == 4u) {
        lnp_eg_leds();
        return;
    }
    if (lnp_smk_stage) {
        lnp_smk_stage_leds();
        return;
    }
    g = (uint32_t)grid_keys_on();                        /* (2.3.1, Jim: the GRID's steps in reading order, as STEPS: the
                                                          * top row 1-8, the bottom 9-16; smk_input.h smk_pad_grid, the
                                                          * pads and their lights alike; 2.5, Port: on every board, a controller's
                                                          * pads as lnp_seq.c lnp_ctlh_pad reads them) */
#if BOARD_SMK37
    smk_pad_grid = (uint8_t)g;
#endif
    for (w = 0; w < LNP_NPAD; w++) {
        uint32_t id = LED_KEY(LNP_PAD_WHITE[w]), p = g ? w : LNP_PP_DEG(w);
        if (LNP_PAD_LIT(nl, id))
            lnp_pad_led(p, col[0], col[1], col[2]);
        else if (LNP_PAD_LIT(dl, id))
            lnp_pad_led(p, (uint8_t)(col[0] >> 3), (uint8_t)(col[1] >> 3), (uint8_t)(col[2] >> 3));
        else if (LNP_PAD_LIT(bl, id))
            lnp_pad_led(p, 10, 10, 10);
        else
            lnp_pad_led(p, 0, 0, 0);
    }
}

/* the main loop, every frame (after the board's pressure): the PUNCH pad's depth, PLAY's pressure, the pads' mode, its
 * hits */
UI_SMALL static void lnp_pads_poll(void)
{
    uint32_t st = (lnp_stage || lnp_show) && !lnp_smk_play, hits, p, f;
    if (lnp_smk_play >= 2u && !ui.menu && layer_now() == LY_PLAY)
        st = lnp_smk_play;                               /* SOUNDS, 1.1 SONG + TRACKS, 2.0.1 ENGINE (a layer held, the
                                                          * menu: their pads, as before) */
    if (lnp_kin())
        st = 0;                                          /* (2.5: a user's kit: the pads its 16 drums, any mode) */
    lnp_eg_poll();
    lnp_smk_pwet();
    lnp_smk_pressure();
#if BOARD_SMK37
    if (smk_ext_touch)                                   /* (2.0, QA NV-15: PLAY's, DRUM KIT's, STEPS' pads, the keys past */
        smk_ext_touch = 0, lnp_on_touch(0, 1);           /* the 27th: a no to a question armed, as a key) */
#endif
    if (lnp_pad_touch)
        lnp_pad_touch = 0, lnp_on_touch(0, 1);
    if (st != lnp_smk_stage) {
        for (p = 0; lnp_smk_stage == 1u && p < LNP_NPAD; p++)   /* (what was held lets go) */
            if ((lnp_smk_held >> p) & 1u)
                lnp_smk_release(p);
        lnp_smk_held = 0;
        lnp_pad_pick = (uint16_t)(st ? 0xFFFFu : 0u);
        f = irq_save();
#if BOARD_SMK37
        smk_pad_pick = lnp_pad_pick;
        smk_pick_hits = 0;
#endif
        lnp_pad_xhit = 0;
        irq_restore(f);
        lnp_smk_stage = (uint8_t)st;
        ui.force = 1;
    }
    if (!st)
        return;
    f = irq_save();
#if BOARD_SMK37
    hits = smk_pick_hits | lnp_pad_xhit;
    smk_pick_hits = 0;
#else
    hits = lnp_pad_xhit;
#endif
    lnp_pad_xhit = 0;
    irq_restore(f);
    if (st >= 2u && lnp_in_glo())
        hits = 0;                                        /* (2.3, the coordinator on UX's GLO review 5.4: PRESETS', BANKS',
                                                          * ENGINE's pads do nothing while GLO is open; PLAY's play, as
                                                          * the keys) */
    lnp_tch_bnk = (uint16_t)(st == 3u ? 0xC0FFu : st == 1u && !lnp_parts_on ? 0x00FFu : 0u);   /* (2.2, S21-15: the top
                                                         * row the set's places; BANKS' 15, 16 the bank before / after) */
    if (hits)                                            /* (QA NV-09: a pad taken by its mode, SOUNDS, SONG + TRACKS on */
        lnp_tch_pad = st == 1u || st == 3u, lnp_on_touch(0, hits), lnp_tch_pad = 0;   /* any page: a no to a question
                                                         * armed, as a key; 2.1, S21-10: STAGE's, BANKS' pads by their
                                                         * own, the one that asked answers) */
    if (st == 3u) {
        lnp_smk_st_poll(hits);
        return;
    }
    for (p = 0; p < LNP_NPAD; p++) {
        if (st >= 2u) {
            if ((hits >> p) & 1u) {
                if (st == 2u)
                    lnp_smk_sound(p);
                else
                    lnp_eg_tap(p);
            }
            continue;
        }
        if ((hits >> p) & 1u) {
            lnp_smk_press(p);
            lnp_smk_held |= (uint16_t)(1u << p);
        }
        if (((lnp_smk_held >> p) & 1u) && !LNP_PAD_DN(p)) {   /* (a tap within a frame: down, up) */
            lnp_smk_held &= (uint16_t)~(1u << p);
            lnp_smk_release(p);
        }
    }
}

#endif /* LNP_PADS */
#if LNP_FADERS
/* ------------------------------------------------------------------ the faders (step c, Jim 2026-12-06) ---
 * 2 banks (FADER BANK) x 4 faders, each a destination and a track (or a CC / a parameter), global for the unit, kept
 * in the setlist object's last 12 bytes (lnp_fad[], fad[]): per slot a code 1..31 (0: the factory's) in bits 0-4 and
 * a 7-bit argument (the CC, the P_* parameter), its bits 0-2 in bits 5-7 and bits 3-6 in fad[8 + slot / 2] (low
 * nibble: the even slot). Codes: 1 OFF, 2..6 FILTER SPACE DUST PUNCH MASTER, 7..10 KNOB 1-4, 11 CC, then per track
 * (SND, then 2.0's SND for 1.x's T1 T2 T3, DR) 12 LEVEL, 17 REV, 22 DLY, 27 SOUND PARAM. PICKUP: after a song, part, track, page or bank change a
 * fader does nothing until it reaches the value it drives (the message says which way); a dead band of 3 / 127 (the
 * ends always reachable) */
enum { LNP_FD_OFF, LNP_FD_LEVEL, LNP_FD_FILTER, LNP_FD_SPACE, LNP_FD_DUST, LNP_FD_PUNCH, LNP_FD_MASTER, LNP_FD_REV,
       LNP_FD_DLY, LNP_FD_K1, LNP_FD_K2, LNP_FD_K3, LNP_FD_K4, LNP_FD_PARAM, LNP_FD_CC };
_Static_assert(LNP_FD_CC + 1u == LNP_FD_N, "lnp_song.c LNP_FD_N: the destinations");
_Static_assert(LNP_FD_DEST(2u) == LNP_FD_FILTER && LNP_FD_DEST(6u) == LNP_FD_MASTER && LNP_FD_DEST(10u) == LNP_FD_K4 && LNP_FD_DEST(11u) == LNP_FD_CC &&
               LNP_FD_DEST(17u) == LNP_FD_REV && LNP_FD_DEST(22u) == LNP_FD_DLY && LNP_FD_DEST(27u) == LNP_FD_PARAM, "lnp_song.c LNP_FD_DEST");
static const char *const LNP_FDN[LNP_FD_N] = {"OFF", "LEVEL", "FILTER", "SPACE", "DUST", "PUNCH", "MASTER", "REV",
                                              "DLY", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4", "PARAM", "CC"};
/* (2.0 "sounds") a fader on the chosen sound or the drums: the codes of T1-T3 (1.x) read as SND */
static const char *const LNP_FTN[NTRK + 1u] = {"PRST", "PRST", "PRST", "PRST", "DR"};   /* (2.1: was SND) */
#define LNP_FD_TRK(d) ((d) == LNP_FD_LEVEL || (d) == LNP_FD_REV || (d) == LNP_FD_DLY || (d) == LNP_FD_PARAM)
#define LNP_FD_DB 3                                      /* the dead band, and how near counts as caught */
_Static_assert(NTRK + 1u == 5u && LNP_FD_CPRM == 27u, "lnp_song.c: the codes' tracks");
static uint8_t lnp_fbank;                                /* the faders' bank: 0 A, 1 B (the SMK's FADER BANK) */
static uint8_t lnp_fsel, lnp_fcaught, lnp_fknown;        /* (2.0: by slot, 8; known: its last value seen) */
static uint8_t lnp_fprev[8], lnp_flast[8];
static uint32_t lnp_fsig, lnp_fmsg;

static uint32_t lnp_fd_code(uint32_t i)
{
    static const uint8_t F[8] = {12, 16, 17, 22, 2, 3, 4, 5};   /* (2.0) A: LEVEL SND, LEVEL DR, REV SND, DLY SND;
                                                          * B: FILTER SPACE DUST PUNCH */
    uint32_t c = LNP_FD_CODE(lnp_fad, i);
    return c ? c : F[i & 7u];
}
static uint32_t lnp_fd_dest(uint32_t i)
{
    uint32_t c = lnp_fd_code(i);
    return LNP_FD_DEST(c);                               /* (1.4.3, QA VB-06: 2..6 are FILTER..MASTER as stored, not one off) */
}
static uint32_t lnp_fd_trk(uint32_t i)                   /* 0 the chosen sound, 4 DR (2.0: 1..3, T1-T3, as 0) */
{
    uint32_t c = lnp_fd_code(i);
    return c >= 12u && (c - 12u) % 5u == NTRK ? NTRK : 0u;
}
static uint32_t lnp_fd_arg(uint32_t i) { return LNP_FD_ARG(lnp_fad, i); }
/* SOUND PARAM: what a fader may drive. Not a list of names (a mode, a wave), not a short range, not the steps' LEN
 * (lnp_bk.c checks the same, rc 2); the engine's E1..E8 by the engine's own description at the time */
static int lnp_fd_pok_id(uint32_t id) { return LNP_FD_POK(id); }
static const param_desc_t *lnp_fd_pdesc(uint32_t i)
{
    uint32_t id = lnp_fd_arg(i), t = lnp_fd_trk(i);
    const param_desc_t *d;
    if (!lnp_fd_pok_id(id))
        return 0;
    d = track_desc(&trk[(t ? t - 1u : song.sel) % NTRK], id);
    return d && d->label && !d->names && d->max - d->min >= 16 ? d : 0;
}
static void lnp_fd_store(uint32_t i, uint32_t d, uint32_t t, uint32_t a)
{
    uint32_t c = LNP_FD_ENC(d, LNP_FD_TRK(d) ? t % 5u : 0u), h = 8u + i / 2u, sh = 4u * (i & 1u);
    a &= 127u;
    lnp_fad[i] = (uint8_t)(c | (a & 7u) << 5);
    lnp_fad[h] = (uint8_t)((lnp_fad[h] & ~(15u << sh)) | (a >> 3) << sh);
    lnp_fcaught = 0;
    lnp_set_touch();                                     /* (kept with the set, as the remote's map) */
}
static uint32_t lnp_fd_isqrt(uint32_t x)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > x)
        b >>= 2;
    for (; b; b >>= 2)
        if (x >= r + b)
            x -= r + b, r = (r >> 1) + b;
        else
            r >>= 1;
    return r;
}
/* what a slot drives: its value now, 0..127 (-1: none to catch), and its description for a KNOB / PARAM */
static int16_t *lnp_fd_ptr(uint32_t i, const param_desc_t **dp)
{
    uint32_t d = lnp_fd_dest(i), t = lnp_fd_trk(i), id;
    track_t *tr = &trk[(t ? t - 1u : song.sel) % NTRK];
    const page_t *pg = cur_page();
    int16_t *vp = 0;
    *dp = 0;
    if (d == LNP_FD_PARAM) {
        id = lnp_fd_arg(i);
        if (!(*dp = lnp_fd_pdesc(i)))
            return 0;
        return &tr->p[id];
    }
    if (d < LNP_FD_K1 || d > LNP_FD_K4 || ui.home || lnp_stage || ui.menu || LNP_PAGE(pg) ||
        (pg->scope != SC_TRACK && pg->scope != SC_ENGINE) || (is_drum(TSEL) && !page_for_drum(pg)))
        return 0;                                        /* (KNOB n: a sound's page only, as its knob there) */
    *dp = page_desc(pg, d - LNP_FD_K1, &vp);
    return *dp && vp && (*dp)->max != (*dp)->min ? vp : 0;
}
static int32_t lnp_fd_get(uint32_t i)
{
    uint32_t d = lnp_fd_dest(i), t = lnp_fd_trk(i);
    const track_t *tr = &trk[(t ? t - 1u : song.sel) % NTRK];
    const param_desc_t *pd;
    int16_t *vp;
    switch (d) {
    case LNP_FD_LEVEL: return tr->p[P_LEVEL];
    case LNP_FD_REV: return tr->p[P_REV];
    case LNP_FD_DLY: return tr->p[P_DLY];
    case LNP_FD_FILTER: return song.g[G_FILT] + 64;
    case LNP_FD_SPACE: return fx_space;
    case LNP_FD_DUST: return song.g[G_DUST];
    case LNP_FD_PUNCH: return lnp_pdepth;
    case LNP_FD_MASTER:
        if (ed_master)
            return (int32_t)(ed_master - 1u) * 127 / 126;
        return (int32_t)(lnp_fd_isqrt(song.master_q12 << 8) * 127u / 1023u);
    case LNP_FD_CC: case LNP_FD_OFF: return -1;
    default:
        if (!(vp = lnp_fd_ptr(i, &pd)))
            return -1;
        return (*vp - pd->min) * 127 / (pd->max - pd->min);
    }
}
/* (2.0, QA QF-05) what a fader moves on a track in SHOW does not stay, as the rest of Show (lnp_show_exit): each value
 * as it was before its first move, given back when Show ends on the same song (another one: loaded as saved) */
#define LNP_FSV 8u
static struct {
    uint8_t t, id;
    uint16_t cur;
    int16_t v;
} lnp_fsv[LNP_FSV];
static uint8_t lnp_fsvn;
static void lnp_fsv_keep(const int16_t *vp)
{
    uint32_t t, k;
    if (!lnp_show || lnp_cur == LNP_NONE)
        return;
    for (t = 0; t < NTRK && !(vp >= trk[t].p && vp < trk[t].p + P_NALL); t++)
        ;
    if (t >= NTRK)
        return;
    for (k = 0; k < lnp_fsvn; k++)
        if (lnp_fsv[k].t == t && lnp_fsv[k].id == vp - trk[t].p && lnp_fsv[k].cur == lnp_cur)
            return;
    if (lnp_fsvn < LNP_FSV) {
        int16_t v = *vp;
        uint32_t id = (uint32_t)(vp - trk[t].p);
#if LNP_PADS
        if (id >= P_E0 && id < P_E0 + LNP_EGV && t < NPART && ((lnp_eg_svm >> t) & 1u) && lnp_cur == lnp_eg_svc && lnp_eg_same(t))
            v = lnp_eg_sv[t][id - P_E0];                 /* (2.0.1, QA ENG-01: an ENGINE pad moved it first in this Show) */
#endif
        lnp_fsv[lnp_fsvn].t = (uint8_t)t, lnp_fsv[lnp_fsvn].id = (uint8_t)id,
        lnp_fsv[lnp_fsvn].cur = (uint16_t)lnp_cur, lnp_fsv[lnp_fsvn++].v = v;
    }
}
#if LNP_PADS
static void lnp_fsv_orig(uint32_t t, uint32_t id, int16_t *v)   /* a fader's kept value of trk[t].p[id] in this Show */
{
    uint32_t k;
    for (k = 0; k < lnp_fsvn; k++)
        if (lnp_fsv[k].t == t && lnp_fsv[k].id == id && lnp_fsv[k].cur == lnp_cur)
            *v = lnp_fsv[k].v;
}
#endif
UI_SMALL static void lnp_fsv_back(void)
{
    uint32_t k;
    for (k = 0; k < lnp_fsvn; k++)
        if (lnp_fsv[k].cur == lnp_cur)
            trk[lnp_fsv[k].t].p[lnp_fsv[k].id] = lnp_fsv[k].v;
    lnp_fsvn = 0;
}
static void lnp_fd_set(uint32_t i, uint32_t v)
{
    uint32_t d = lnp_fd_dest(i), t = lnp_fd_trk(i);
    track_t *tr = &trk[(t ? t - 1u : song.sel) % NTRK];
    const param_desc_t *pd;
    int16_t *vp;
    char b[24];
    b[0] = 0;
    switch (d) {
    case LNP_FD_OFF: return;
    case LNP_FD_LEVEL: lnp_fsv_keep(&tr->p[P_LEVEL]), tr->p[P_LEVEL] = (int16_t)v; break;
    case LNP_FD_REV: lnp_fsv_keep(&tr->p[P_REV]), tr->p[P_REV] = (int16_t)v; break;
    case LNP_FD_DLY: lnp_fsv_keep(&tr->p[P_DLY]), tr->p[P_DLY] = (int16_t)v; break;
    case LNP_FD_FILTER: song.g[G_FILT] = (int16_t)((int32_t)v - 64); break;
    case LNP_FD_SPACE: fx_space = (uint8_t)v; break;
    case LNP_FD_DUST: song.g[G_DUST] = (int16_t)v; break;
    case LNP_FD_PUNCH: lnp_pdepth = (uint8_t)v; break;
    case LNP_FD_MASTER:                                  /* (as the editor's LIVE page: until MASTER turns) */
        ed_master_k = 0xFFFFu;
        ed_master = (uint8_t)(1u + v * 126u / 127u);
        break;
    case LNP_FD_CC:
        if (lnp_cch >= 1u && lnp_cch <= 16u)
            lnp_ui_midi(0x0Bu | (0xB0u | (lnp_cch - 1u)) << 8 | (uint32_t)lnp_fd_arg(i) << 16 | v << 24);
        str_cpy(b, "CC ", sizeof b), fmt_int(b + 3, lnp_fd_arg(i));
        break;
    default:
        if (!(vp = lnp_fd_ptr(i, &pd)))
            return;
        if (d != LNP_FD_PARAM && cur_page()->scope == SC_TRACK && param_touch(TSEL, page_id(cur_page(), d - LNP_FD_K1)))
            vp = lnp_fd_ptr(i, &pd);                     /* (2.6: its own from here) */
        lnp_fsv_keep(vp);
        *vp = (int16_t)(pd->min + (int32_t)v * (pd->max - pd->min) / 127);
        str_cpy(b, pd->label, sizeof b);
        break;
    }
    if (!b[0]) {
        str_cpy(b, LNP_FD_TRK(d) ? LNP_FTN[t] : "", sizeof b);
        if (b[0])
            str_cpy(b + str_len(b), " ", 2);
        str_cpy(b + str_len(b), LNP_FDN[d], sizeof b - str_len(b));
    }
    str_cpy(b + str_len(b), " ", 2);
    fmt_int(b + str_len(b), (int32_t)v * 100 / 127);
    str_cpy(b + str_len(b), "%", 2);
    ui_message(b);
    if (lnp_show && d == LNP_FD_LEVEL && !lnp_show_list)   /* (2.7: Show's volume, big on STAGE; the list: said) */
        ui.msg_t = 0, lnp_vol_view(t != 0u);
}

/* (2.0) a fader at v (0..127), slot i (0..7, bank A 0-3, B 4-7), the main loop; from the SMK's own (lnp_smk.c
 * lnp_faders, its bank's 4 every frame) or a board's / the MIDI's. A new context (a song, part, track, bank, page
 * change): every slot caught again, its first value after only seen */
UI_SMALL static void lnp_fader_in(uint32_t i, uint32_t v)
{
    uint32_t sig = lnp_cur ^ (uint32_t)lnp_scene << 8 ^ (uint32_t)song.sel << 12 ^ (uint32_t)lnp_place << 24 ^ (uint32_t)lnp_fbank << 15 ^
                   (uint32_t)lnp_show << 16 ^ (uint32_t)lnp_stage << 17 ^ (uint32_t)ui.home << 18 ^ (uint32_t)ui.page << 20,
             prev, b = 1u << (i & 7u);
    int32_t cur;
    if (sig != lnp_fsig)
        lnp_fsig = sig, lnp_fcaught = 0, lnp_fknown = 0;
    if (i >= 8u || v > 127u)
        return;
    if (!(lnp_fknown & b)) {
        lnp_fknown |= (uint8_t)b;
        lnp_fprev[i] = lnp_flast[i] = (uint8_t)v;
        return;
    }
    prev = lnp_fprev[i];
    if (v == prev)
        return;
    lnp_fprev[i] = (uint8_t)v;
    if (!ui.home && !lnp_stage && !ui.menu && cur_page()->graph == GR_LFAD && lnp_fsel != i)
        lnp_fsel = (uint8_t)i, ui.force = 1;             /* (on GLO > FADERS a fader picks its slot) */
    if (!(lnp_fcaught & b)) {
        cur = lnp_fd_get(i);
        if (cur >= 0 && clamp((int32_t)v - cur, -LNP_FD_DB, LNP_FD_DB) != (int32_t)v - cur &&
            ((int32_t)prev < cur) == ((int32_t)v < cur)) {
            if (fm1_ms - lnp_fmsg > 300u) {              /* (not caught yet: which way) */
                char m[24];
                m[0] = (char)('A' + i / 4u), m[1] = (char)('1' + i % 4u), m[2] = 0;
                str_cpy(m + 2, (int32_t)v < cur ? ": UP TO " : ": DOWN TO ", sizeof m - 2);
                fmt_int(m + str_len(m), cur * 100 / 127);
                str_cpy(m + str_len(m), "%", 2);
                ui_message(m);
                lnp_fmsg = fm1_ms;
                lnp_on_touch(0, 1);                      /* (QA NV-15: a fader moved, a no to a question armed) */
            }
            return;
        }
        lnp_fcaught |= (uint8_t)b;
        lnp_flast[i] = (uint8_t)prev;
    }
    if (v != 0u && v != 127u && clamp((int32_t)v - lnp_flast[i], -(LNP_FD_DB - 1), LNP_FD_DB - 1) ==
                                    (int32_t)v - lnp_flast[i])
        return;                                          /* (the dead band) */
    lnp_on_touch(0, 1);                                  /* (QA NV-15: a fader that acts, a no to a question armed) */
    lnp_flast[i] = (uint8_t)v;
    lnp_fd_set(i, v);
}

/* (2.5, Port) slot i's value moved s steps of 127 from where it is now: an endless knob on another make of controller
 * (lnp_ctlh.c, CC 49..56), no pickup, no dead band. A CC slot has no value here to read: from the last one it sent. The
 * value it is left at, 0..127; -1 nothing there (OFF, a KNOB n without its page) */
static int lnp_fd_same(uint32_t i, int32_t v)            /* lnp_fd_set(i, v) would leave the value as it is */
{
    const param_desc_t *pd;
    int16_t *vp;
    if (lnp_fd_dest(i) == LNP_FD_MASTER)
        return ed_master == (uint8_t)(1 + v * 126 / 127);
    return lnp_fd_dest(i) >= LNP_FD_K1 && lnp_fd_dest(i) <= LNP_FD_PARAM && (vp = lnp_fd_ptr(i, &pd)) &&
           *vp == pd->min + v * (pd->max - pd->min) / 127;
}
UI_SMALL static int32_t lnp_fader_rel(uint32_t i, int32_t s)
{
    int32_t v;
    if (i >= 8u || !s)
        return -1;
    v = lnp_fd_dest(i) == LNP_FD_CC ? (int32_t)lnp_flast[i] : lnp_fd_get(i);
    if (v < 0)
        return -1;
    for (v = clamp(v + s, 0, 127); v > 0 && v < 127 && lnp_fd_same(i, v); )
        v += s < 0 ? -1 : 1;                             /* (a range that is not 128 values: on to its next one, else a
                                                          * step at a time would stay where it was) */
    if (!ui.home && !lnp_stage && !ui.menu && cur_page()->graph == GR_LFAD && lnp_fsel != i)
        lnp_fsel = (uint8_t)i, ui.force = 1;             /* (on GLO > FADERS it picks its slot, as a fader) */
    lnp_on_touch(0, 1);                                  /* (as a fader that acts: a no to a question armed) */
    lnp_fcaught &= (uint8_t)~(1u << i);                  /* (a real fader on this slot catches it again: no jump back) */
    lnp_flast[i] = (uint8_t)v;
    lnp_fd_set(i, (uint32_t)v);
    return v;
}
/* (2.7) SHOW's knob moved the chosen preset's level (dr: the drums'): a fader on it catches it again, no jump back */
UI_SMALL static void lnp_fader_free(uint32_t dr)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        if (lnp_fd_dest(i) == LNP_FD_LEVEL && !lnp_fd_trk(i) == !dr)
            lnp_fcaught &= (uint8_t)~(1u << i);
}

/* GLO > FADERS: the 8 slots, KNOB 1 the slot, 2 the destination, 3 the track (or the CC), 4 the parameter */
UI_SMALL static void lnp_graph_fad(void)
{
    uint32_t i, top = lnp_fsel >= 7u ? lnp_fsel - 6u : 0u;
    for (i = top; i < top + 7u && i < 8u; i++) {
        char b[16];
        int32_t y = 4 + (int32_t)(i - top) * 17;
        uint32_t d = lnp_fd_dest(i), sel = i == lnp_fsel;
        if (sel)
            lnp_rrect(0, y - 1, 240, 17, C_AMB);
        b[0] = (char)('A' + i / 4u), b[1] = (char)('1' + i % 4u), b[2] = 0;
        cv_text(14, y, &FONT_S, b, sel ? C_BLACK : i / 4u == lnp_fbank ? C_HI : C_GRAY);
        cv_text(50, y, &FONT_S, LNP_FDN[d], sel ? C_BLACK : d == LNP_FD_OFF ? C_DIM : C_HI);
        if (LNP_FD_TRK(d))
            cv_text(130, y, &FONT_S, LNP_FTN[lnp_fd_trk(i)], sel ? C_BLACK : C_GRAY);
        if (d == LNP_FD_CC)
            fmt_int(b, lnp_fd_arg(i)), cv_text(130, y, &FONT_S, b, sel ? C_BLACK : C_GRAY);
        if (d == LNP_FD_PARAM && lnp_fd_pdesc(i))
            cv_text(170, y, &FONT_S, lnp_fd_pdesc(i)->label, sel ? C_BLACK : C_GRAY);
    }
}
UI_SMALL static void lnp_cols_fad(void)
{
    char v[8];
    uint32_t i = lnp_fsel, d = lnp_fd_dest(i);
    v[0] = (char)('A' + i / 4u), v[1] = (char)('1' + i % 4u), v[2] = 0;
    draw_column(0, "FADER", v, "", VAL(0u), -1, ICON_AUTO);
    draw_column(1, "DEST", LNP_FDN[d], "", VAL(1u), -1, ICON_AUTO);
    if (d == LNP_FD_CC)
        fmt_int(v, lnp_fd_arg(i)), draw_column(2, "CC", v, "", VAL(2u), -1, ICON_AUTO);
    else
        draw_column(2, "ON", LNP_FD_TRK(d) ? LNP_FTN[lnp_fd_trk(i)] : "--", "", LNP_FD_TRK(d) ? VAL(2u) : C_DIM, -1,
                    ICON_AUTO);
    draw_column(3, "PARAM", d == LNP_FD_PARAM && lnp_fd_pdesc(i) ? lnp_fd_pdesc(i)->label : "--", "",
                d == LNP_FD_PARAM ? VAL(3u) : C_DIM, -1, ICON_AUTO);
}
UI_SMALL static void lnp_knob_fad(uint32_t slot, int32_t steps)
{
    uint32_t i = lnp_fsel, d = lnp_fd_dest(i), t = lnp_fd_trk(i), a = lnp_fd_arg(i);
    if (lnp_show)
        return;                                          /* (SHOW: nothing edited) */
    if (slot == 0u) {
        lnp_fsel = (uint8_t)clamp((int32_t)lnp_fsel + steps, 0, 7);
        return;
    }
    if (slot == 1u) {
        d = (uint32_t)clamp((int32_t)d + (steps > 0 ? 1 : -1), 0, LNP_FD_N - 1);
        if (d == LNP_FD_PARAM && !lnp_fd_pok_id(a))
            a = P_E0;                                    /* (the engine's first: its main one) */
    } else if (slot == 2u && d == LNP_FD_CC) {
        a = (uint32_t)clamp((int32_t)a + accel(EN_K1 + 2u, steps, 127), 0, 127);
    } else if (slot == 2u && LNP_FD_TRK(d)) {
        t = steps > 0 ? NTRK : 0u;                       /* (2.0: SND or DR) */
    } else if (slot == 3u && d == LNP_FD_PARAM) {
        int32_t n = (int32_t)a, s1 = steps > 0 ? 1 : -1;
        do
            n += s1;
        while (n >= 0 && n < (int32_t)P_COUNT && !lnp_fd_pok_id((uint32_t)n));
        if (n < 0 || n >= (int32_t)P_COUNT)
            return;
        a = (uint32_t)n;
    } else {
        return;
    }
    lnp_fd_store(i, d, t, a);
}
#endif
