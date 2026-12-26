/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: the live input. LATCH, the MIDI SHOW channel and the pedal map (lnp_midi_poll), QUANT's pending change
 * (lnp_qpoll), END, and lnp_poll (the main loop's tick: the pedal, the cue, saving SONG / NAME by themselves). Was
 * lnp_song.c (split 2026-12-05, no change). */

/* LATCH (1.4.2, Jim 2026-12-15: armed, nothing sounds): the keys played on the selected track go on sounding, each until
 * it is played again (HOLD TGL, lnp_seq.h LNP_AHOLD); with its arp, they join and leave the arpeggio. Off, or another
 * song: what it held ends. (Up to 1.4.1 it held the song's key, C4 up, at once) */
static void lnp_set_go(uint32_t n);                      /* (lnp_stage.c) */
UI_SMALL static void lnp_latch_off(void)
{
    if (lnp_latch) {
        lnp_lat_p = 0;
        lnp_lat_relm = lnp_lat_lnk, lnp_lat_lnk = 0;   /* (2.0: its LAYER's player too) */
        lnp_lat_rel = (uint8_t)(((lnp_latch >> 8) & 3u) + 1u);
    }
    lnp_latch = 0;
}
UI_SMALL static void lnp_latch_tgl(void)
{
    if (lnp_latch) {
        lnp_latch_off();
        ui_message("LATCH OFF");
    } else if (song.sel >= NPART) {
        ui_message("NOT ON DRUMS");
    } else {
        lnp_latch = (uint16_t)(0xC000u | song.sel << 8);
        lnp_lat_lnk = (uint8_t)(lnp_link & 7u & ~(1u << song.sel));   /* (2.0, QA QF-42: the LAYER held with it) */
        lnp_lat_p = TSEL;
        ui_message("LATCH ON");
    }
}
/* PUNCH and DROP held (the pedal, or FX / SEL in Show): on at the press, off at the release */
UI_SMALL static void lnp_punch_hold(int on)              /* the STAGE's KNOB 4 effect */
{
    if (on)
        punch.req = (int8_t)lnp_pfx, punch.keybit = 0, lnp_pon = 1;
    else if (lnp_pon && !punch.keybit)
        punch.req = -1, lnp_pon = 0;
}
UI_SMALL static void lnp_drop_hold(int on)               /* (v0.3) the drums' steps silent while held, back on the bar */
{                                                        /* after it is let go */
    if (on)
        lnp_drop = 1, lnp_drop_s = LNP_S_NONE;
    else if (lnp_drop && song.playing)
        lnp_drop_s = lnp_bar_at(1);
    else
        lnp_drop = 0;
    lnp_gen++;
}
/* phase 4 / 8: what the Show channel asked (seq.c lnp_mq), in the main loop as the buttons */
static void lnp_ped_take(uint32_t c, int sure);         /* (lnp_rmt.c) */
static uint16_t lnp_ppend;                               /* (2.0) the pedal's LEARN: a standard code waiting for SAVE */
/* (2.0, coordinator, QA MIDI M1) a pedal's CC is a press, never a knob's turn: a generic controller's knobs on CC 20..31
 * (a Launchkey's 21..28) stepped songs, set 240 BPM, LATCH. 0 and 127 as they come (a pedal that sends 127 only: each a
 * press); a value between, a threshold crossed (64: a pedal that sends 100 / 0); two values between, unlike, within
 * LNP_KNOB_MS: a knob, all of that code's ignored till it rests that long (a DROP / PUNCH it held let go) */
static uint8_t lnp_ped_lv[LNP_PA], lnp_ped_kv[LNP_PA];
static uint32_t lnp_ped_kt[LNP_PA];
static uint16_t lnp_ped_kn;
static uint8_t lnp_mode_pend;                           /* the mode changed while playing: saved at the stop */
/* the burst filter (Jim 2026-12-05; seq.c lnp_on_show_msg): a controller that sends its CCs again on a preset change
 * must not step the show. What is mapped waits LNP_BURST ms with no CC / NOTE on the Show channel (LNP_BURST_MAX at
 * most); then two codes or more, or a CC / NOTE the map does not use near them, is a burst: its presses are dropped
 * (its releases kept: a DROP / PUNCH held lets go; PC is not filtered). LEARN takes all */
#define LNP_BURST_MAX 250u
UI_SMALL static void lnp_midi_poll(void)
{
    uint32_t burst = 0;
    uint8_t w = lnp_mq_w;                                /* (what came before the look; the rest, next frame) */
    if (lnp_mq_r != w && !lnp_plearn) {
        uint8_t i;
        uint32_t c0 = 0xFFFFu, n = 0, e;
        if (fm1_ms - lnp_mlast < LNP_BURST && fm1_ms - lnp_mfirst < LNP_BURST_MAX)
            return;
        for (i = lnp_mq_r; i != w; i++) {
            if ((e = lnp_mq[i % LNP_MQ]) & 0x8000u)
                continue;
            n++;
            if (c0 == 0xFFFFu)
                c0 = (e >> 7) & 0xFFu;
            else if (c0 != ((e >> 7) & 0xFFu))
                burst = 1;
        }
        e = lnp_mfirst - LNP_BURST;                      /* (a CC / NOTE not mapped from LNP_BURST before the first) */
        burst |= n && lnp_munm - e <= fm1_ms - e;
        if (burst)
            ui_message("MIDI BURST IGNORED");
    }
    while (lnp_mq_r != w) {
        uint32_t e = lnp_mq[lnp_mq_r % LNP_MQ], c = (e >> 7) & 0xFFu, v = e & 0x7Fu, a, m;
        lnp_mq_r++;
        if (burst && v && !(e & 0x8000u))
            continue;
        if (e & 0x8000u) {                               /* PC n: the set's song n + 1 (playing: CUE) */
            lnp_nsv_touch(LNP_NS_PC);                   /* (2.1, S21-10: a PC is a no to another's question; */
            if (v < lnp_set.n) {
                lnp_nsv_src = LNP_NS_PC;                 /* a PC to the same place answers its own) */
                if (!lnp_nsv_hold(v))                    /* (1.4.4, QF-04: rehearsal, NOT SAVED: a second PC goes) */
                    lnp_want = (uint8_t)v, lnp_go(lnp_set.slot[v]);   /* (that place: a song can be there twice) */
            } else
                ui_message("NO SUCH BANK");
            continue;
        }
        if (lnp_plearn) {                                /* LEARN: the first press, for the action shown */
            if (v && c != LNP_PED_OFF)
                lnp_ped_take(c, 0);                      /* (2.0, QA MIDI M7: the remote's rules, lnp_rmt.c) */
            continue;
        }
        for (a = 0; a < LNP_PA; a++) {
            if ((m = lnp_ped[a]) == LNP_PED_OFF || lnp_pa_yield(a))       /* (2.4: PART- / PART+ hidden, but a pedal set on them still steps
                                                          * the banks, as in 2.3.2: QA M-2 on 28abc69f) */
                continue;
            if (a == LNP_PA_SCN) {                       /* a CC by its value, NOTE n..n + 7 */
                uint32_t sc = m < 128u ? (c == m ? v : 0xFFu) : c >= m && c < m + 8u && v ? c - m : 0xFFu;
                if (m < 128u && c == m) {                /* (2.0.1, QA MAN-3: a momentary pedal's 127 then 0: a value */
                    uint32_t lv = lnp_ped_lv[a];         /* 64 and up is a press, not a place, and the 0 that */
                    lnp_ped_lv[a] = (uint8_t)v;          /* releases it nothing: no jump to place 1) */
                    if (v >= 64u || (!v && lv >= 64u))
                        continue;
                }
                if (sc == 0xFFu)
                    continue;
                LNP_T_MARK(2u, a);
                if (!lnp_parts_on)                       /* (0.7: the parts hidden, the set's place n) */
                    lnp_set_go(sc);
                else if (lnp_cur != LNP_NONE && sc < lnp_scn_count())
                    lnp_scene_go(sc);
                else
                    ui_message("NO SUCH PART");
                continue;
            }
            if (c != m)
                continue;
            if (m < 128u) {                              /* (a CC: a press, not a knob, above) */
                uint32_t lv = lnp_ped_lv[a], kn = lnp_ped_kt[a] && fm1_ms - lnp_ped_kt[a] < LNP_KNOB_MS;
                lnp_ped_lv[a] = (uint8_t)v;
                if (!kn)
                    lnp_ped_kn &= (uint16_t)~(1u << a);
                if (v && v < 127u) {
                    if (kn && lnp_ped_kv[a] != v)
                        lnp_ped_kn |= (uint16_t)(1u << a);
                    lnp_ped_kv[a] = (uint8_t)v, lnp_ped_kt[a] = fm1_ms | 1u;
                    v = v >= 64u ? (lv < 64u ? 127u : 0xFFu) : lv >= 64u ? 0u : 0xFFu;   /* (crossed: a press, a
                                                         * release; not: nothing) */
                }
                if ((lnp_ped_kn >> a) & 1u)
                    v = (lnp_ped_hi >> a) & 1u ? 0u : 0xFFu;
                if (v == 0xFFu)
                    continue;
            }
            /* (Jim 2026-12-05: whatever the pedal sends) any value above 0 is a press, 0 a release; one press in
             * LNP_PED_DEB ms (a bounce, a message sent twice). DROP / PUNCH last while held: on at a press, off at a
             * release, and a press while on is off too (a pedal that sends 127 only: on, off, in turns). The rest act
             * at the press; a release does nothing */
            if (v && fm1_ms - lnp_ped_t[a] < LNP_PED_DEB)
                continue;
            if (v)
                lnp_ped_t[a] = fm1_ms, lnp_nsv_touch(LNP_NS_PED(c));   /* (2.1, S21-10: another pedal, a no) */
            LNP_T_MARK(2u, a);
            if (a == LNP_PA_DROP || a == LNP_PA_PUNCH) {
                uint32_t on = v && !((lnp_ped_hi >> a) & 1u);
                if (!on && !((lnp_ped_hi >> a) & 1u))
                    continue;                            /* (a release with nothing held) */
                lnp_ped_hi = (uint16_t)(on ? lnp_ped_hi | 1u << a : lnp_ped_hi & ~(1u << a));
                lnp_ped_trs = (uint16_t)(on && (e >> 16 & 1u) ? lnp_ped_trs | 1u << a : lnp_ped_trs & ~(1u << a));
                if (a == LNP_PA_DROP)
                    lnp_drop_hold((int)on);
                else
                    lnp_punch_hold((int)on);
                continue;
            }
            if (!v)
                continue;
            if (a <= LNP_PA_SCNU) {                      /* (S21-11: the same pedal answers its question; 2.2, Auditor
                                                         * L3 of 2.1: said only by what asks for a bank or a part, and
                                                         * gone after it, not left for the next frame's control) */
                lnp_nsv_src = LNP_NS_PED(c);
                if (a <= LNP_PA_SONGU)
                    lnp_step(a ? 1 : -1);
                else
                    lnp_scene_step(a == LNP_PA_SCNU ? 1 : -1);
                lnp_nsv_src = 0;
            } else if (a == LNP_PA_TAP)
                lnp_tap(lnp_tq_ms);                      /* (its press's ms: the burst filter held it) */
            else if (a <= LNP_PA_SNDU)
                lnp_sound_step(a == LNP_PA_SNDU ? 1 : -1);   /* (2.0 "sounds": the song's list, as SELECT) */
            else if (a == LNP_PA_LATCH)
                lnp_latch_tgl();
            else if (a == LNP_PA_END)
                lnp_end_tgl();
            else if (a == LNP_PA_STOP)
                lnp_ring_stop();                         /* (2.0: STOP >) */
            else if (a == LNP_PA_MALL)
                lnp_mute_tgl();                          /* (2.0: MUTE, the master, as in 1.x) */
            else {
                lnp_drums_mute_toggle();                 /* (2.0: MUTE, the drums') */
                ui_message(lnp_drums_muted() ? "DRUMS MUTED" : "DRUMS ON");
            }
        }
    }
}
/* v0.3: what waits for its bar comes on it, the moment its last sixteenth is nearly over (a frame of the main loop
 * early at most: LNP_QLEAD ms, so the notes of the one are the new part's); stopped: at once */
#define LNP_QLEAD 30u
UI_SMALL static int lnp_q_due(uint32_t at)             /* stopped, or at's sixteenth all but here */
{
    int32_t d = (int32_t)(at - lnp_six());
    return !song.playing || !(d > 1 || (d == 1 && (BEAT_U / 4u - clk_pos % (BEAT_U / 4u)) / ((uint32_t)FS / 1000u) >
                                                       LNP_QLEAD * (uint32_t)song.g[G_BPM]));
}
UI_SMALL static void lnp_qpoll(void)
{
    {   /* (seq.c: the count-in's bar, its clicks; 1.0.1: the background clock's bar, TAP's figure, Jim 2026-12-10: a
         * beat of x/4, a dotted beat of 6/8 and 12/8 (or an eighth, GLO > PEDAL MAP's TAP 8THS, the count-in's clicks
         * too), an eighth of 5/8 and 7/8) */
        uint32_t g = lnp_sig_now % LNP_NSIG, e = LNP_SIGE[g], c = LNP_SIGC[g];
        lnp_bar_e = (uint8_t)e;
        lnp_tapu = (uint8_t)(c == 3u ? (LNP_TAP8() ? 2u : 6u) : e & 1u ? 2u : 4u);
        lnp_ci_e = lnp_cin ? e : 0u;
        lnp_ci_c = c == 3u && LNP_TAP8() ? 1u : c;
    }
    {
        uint32_t t, m = 0;                               /* (1.2: the tracks whose sound's arp waits for the 1) */
        for (t = 0; t < NPART; t++)
            if (lnp_cur != LNP_NONE && lnp_tsnd[t] < LNP_SNDS && LNP_ENTRY(lnp_tsnd[t]))
                m |= 1u << t;
        lnp_arp_bar = (uint8_t)m;
    }
    if (lnp_qsong && lnp_cue == LNP_NONE)
        lnp_qsong = 0;
    if (lnp_qscn == LNP_NONE && !lnp_qsong)
        return;
    if (!lnp_q_due(lnp_qat))
        return;
    if (lnp_qsong) {
        if (!lnp_cue_held())                             /* (2.1, QA fuzz: edited since it was cued: NOT SAVED) */
            lnp_load_now(lnp_cue);
    } else {
        uint32_t n = lnp_qscn;
        lnp_qscn = LNP_NONE;
        if (n < lnp_scn_count()) {
            lnp_scene_now(n);
            lnp_qscn = LNP_NONE;
        }
    }
}
UI_SMALL static void lnp_end_tgl(void)                   /* (v0.3) END: a crash on the next one, then STOP; again: not */
{
    if (!song.playing) {
        ui_message("END: NOT PLAYING");
        return;
    }
    if (lnp_end_s != LNP_S_NONE) {
        lnp_end_s = LNP_S_NONE;
        ui_message("END CANCELLED");
    } else {
        lnp_qscn = LNP_NONE, lnp_fill_s = LNP_S_NONE;   /* (the part waiting: not now) */
        lnp_end_s = lnp_bar_at(1) == lnp_six() ? lnp_six() + 2u * LNP_SIGE[lnp_sig_now % LNP_NSIG] : lnp_bar_at(1);
        ui_message("END ON THE NEXT ONE");
    }
    lnp_gen++;
}
/* lnp_poll's, once in a unit's life. LIVEnPERF 2.6.3: out of it, so that what this version added there leaves the engines
 * and the constants, all after it, where the 2.6.2 has them; LNP_PAD2 instructions that do nothing fill the rest */
#if defined(LNP_PAD2) && LNP_PAD2 > 0
#define LNP_FILL2() fm1_c1_fill()
#else
#define LNP_FILL2() do { } while (0)
#endif
UI_SMALL static LNP_LATE void lnp_poll_once(void)
{
    if (!(lnp_set.rsv[0] & LNP_R0_LT11)) {               /* (1.1, Jim 2026-12-11: once, LIGHTS OFF to LOW, the factory's
                                                          * since 1.0.1: OFF was never a choice before; OFF after it kept) */
        lnp_set.rsv[0] = (uint8_t)(LNP_R0_UP(lnp_set.rsv[0]) | LNP_R0_LT11);
        if (lights_lvl == LIGHTS_OFF)
            lights_lvl = LIGHTS_LOW, settings_later = 1;
        lnp_set_touch();
    }
    if (!(lnp_set.rsv[2] & 0x80u)) {                     /* (once, after the boot's settings: the AMBER identity over a
                                                          * palette kept from before; COLOR picks another after, kept) */
        lnp_set.rsv[2] |= 0x80u;
        theme_on = 0;
        settings.palette = 1;
        palette_set(1);
        settings_later = 1;
        lnp_set_touch();
        ui.force = 1;
    }
}
#ifndef LNP_BL   /* (1.0) the battery log (-test): the SMK-37's only, its sector 0xBA000 (the FM-1 has none left: the user
                  * presets took SLOOP's; its curve from 0.9.2 -test). The host test asks for it (its flash is RAM) */
#define LNP_BL (LNP_TEST && FELUCCA_FLASH && BOARD_SMK37)
#endif
#if LNP_BL
static void lnp_bl_poll(void);
#endif
#include "lnp_batt.c"                                   /* (1.0) the time left on the battery */
static void lnp_brw_poll(void);
static void lnp_arm_poll(void);
static void lnp_msg_poll(void);
static void lnp_bw_poll(void);
static void lnp_vel_poll(void);
/* (1.4.3, DevOps 2026-12-16: the Pro and the Elite left a request unanswered 2 s, now and then, the Elite at rest every
 * ~3 min; the FM-1 never) STATS: the main loop's longest turn (between two lnp_poll), the turns of 1 s or more and the
 * uptime of the last; the editor's replies dropped (editor.c ed_send: USB's ring full 200 ms) */
static uint32_t lnp_loop_t, lnp_loop_max, lnp_loop_slow, lnp_loop_slow_at, lnp_sx_drops, lnp_sx_out;
static uint8_t lnp_loop_on;                              /* (the first turn: no gap yet) */
UI_SMALL static void lnp_poll(void)
{
    static uint8_t lib_was;
    {
        uint32_t now = fm1_ms, d = now - lnp_loop_t;   /* (DevOps on the Elite: "now | 1" as the mark made d -1 in the
                                                          * same ms: a turn of 4294967295 ms; a plain flag now) */
        if (lnp_loop_on) {
            if (d > lnp_loop_max)
                lnp_loop_max = d;
            if (d >= 1000u)
                lnp_loop_slow++, lnp_loop_slow_at = now;
        }
        lnp_loop_t = now, lnp_loop_on = 1;
    }
    int lib = !ui.home && !lnp_stage && !ui.menu && cur_page()->graph == GR_LLIB;
    AUDIO_DUCK_TICK();                                   /* (1.4.2: the output back after a flash write, felucca.c) */
    if (lnp_pan_lat) {                                   /* (2.3.1) a MIDI ALL SOUND OFF on LATCH's track (lnp_seq.c */
        lnp_pan_lat = 0;                                 /* lnp_midi_panic): LATCH off, said */
        if (lnp_latch) {
            lnp_latch_off();
            ui_message("LATCH OFF");
        }
    }
    lnp_dtw_poll();                                      /* (2.3: the drums' TUNE / DECAY, the kit's; lnp_dtw.c) */
    lnp_mq_poll();                                       /* (2.3.1: a second message after the first, lnp_parts.c) */
    if (lib && !lib_was && lnp_cur != LNP_NONE && !lnp_lib_back)
        lnp_slot = lnp_cur, ui.force = 1;                /* (Jim N9: SONGS opens on the song loaded, as SETLIST; 2.1,
                                                          * QA N21-03: not back by HOME from a preset's page, its row) */
    lnp_lib_back = 0;
    lib_was = (uint8_t)lib;
    if (!LNP_SEQ_UI)
        lnp_brw_poll();                                  /* (1.4.1: BROWSE entered, its row) */
    if ((lnp_set.rsv[2] & LNP_R2_ALLS) && !ui.home && !ui.menu && !lnp_stage && cur_page()->graph == GR_BROWSE)
        lnp_set.rsv[2] &= (uint8_t)~LNP_R2_ALLS;         /* (1.2.3) STAGE's line to the presets, gone for good once ALL
                                                          * PRESETS is opened. 2.3: by any way (was: entered from another
                                                          * page only, not back from EDIT nor with LNP_SEQ_UI); the lists
                                                          * opened by its own SAVE too (lnp_open_lists). (2.1, QA N21-05:
                                                          * no write of its own, kept with the set's next one) */
    lnp_arm_poll();                                      /* (1.4.3: a question armed and left behind: gone) */
    lnp_msg_poll();                                      /* (2.1: a notice left behind: gone) */
    lnp_kit_poll();                                      /* (2.5: a user's kit left) */
    lnp_bw_poll();                                       /* (2.1, QA N21-01: the levels' wheel's NOT SAVED, no) */
    lnp_play_sync();                                     /* (2.0: the chosen sound, from the player the keys play) */
    lnp_vel_poll();                                      /* (1.2: VELO opens on the track's engine) */
    lnp_retired();                                       /* (1.1: DIGITAL, TRIO, GRAIN retired) */
    lnp_smp_fb();                                        /* (1.1: a SAMPLE sound without its set: FM6) */
    if (lnp_bgev) {                                      /* (1.0.1: the background clock, seq.c's side) */
        ui_message(lnp_bgev == 1u ? "WAIT 1" : "CLOCK OFF");
        lnp_bgev = 0;
    }
    if (lnp_mnote)                                       /* (2.2, QA NF-02: a MIDI note played, as a key: a no to NOT */
        lnp_mnote = 0, lnp_nsv_touch(LNP_NS_KEYS);       /* SAVED's question, the cue's too) */
    lnp_midi_poll();
    lnp_rmt_poll();
    lnp_ctlh_input();                                    /* (2.0: an SMK-37 controller, lnp_ctlh.c) */
    lnp_nsv_src = 0;                                     /* (2.2, Auditor L3 of 2.1: a control's id is its own question's,
                                                          * never left to the next frame's control) */
#if LNP_BT_N
    lnp_bt_poll();                                       /* (1.0: the battery's warnings) */
#endif
#if LNP_TEST
    lnp_t_poll();
#if LNP_BL
    lnp_bl_poll();                                       /* (0.9.1: the battery log, lnp_pages.c) */
#endif
#endif
    lnp_qpoll();
    lnp_factory_poll();
    if (!(lnp_set.rsv[0] & LNP_R0_LT11) || !(lnp_set.rsv[2] & 0x80u)) {
        lnp_poll_once();
        LNP_FILL2();
    }
    lnp_drlink();
    {                                                    /* (2.5, Jim 2026-12-22) the bank played last, 4 s on it, kept
                                                          * with the settings when quiet (ui.c vol_put); not in SHOW */
        static uint8_t at = LNP_NONE, pl;                /* (2.6: and its preset, 4 s on it) */
        static uint32_t t0;
        if (at != lnp_cur || pl != lnp_place || lnp_show)
            at = lnp_cur, pl = lnp_place, t0 = fm1_ms;
        else if (at < LNP_SONGS && fm1_ms - t0 >= 4000u &&
                 ((bank_last ? bank_last != at + 1u : at != lnp_cur0) || (pl < LNP_SNDS && pl != place_last)))
            bank_last = (uint8_t)(at + 1u), place_last = pl < LNP_SNDS ? pl : 0u;
    }
    if (lnp_rst.cur != lnp_cur || lnp_rst.scene != lnp_scene || lnp_rst.show != lnp_show || lnp_rst.vol != LNP_RST_VOL ||
        (lnp_rst.tries && fm1_ms >= 10000u) || !lnp_rst_ok())
        lnp_rst_put(lnp_rst.tries && fm1_ms < 10000u);   /* (10 s up: the resume worked, a later reset may again) */
    if (lnp_mode_pend && !lnp_show && !lnp_audio_busy() && AUDIO_OUT_QUIET()) {   /* (2.3, Auditor L2: COUNT IN too) */   /* (the mode, changed while playing; 1.4.2:
                                                         * after the tail, Auditor M1) */
        lnp_mode_pend = 0;
        lnp_set_save();
    }
    if (((lnp_set.rsv[2] >> 1) & 1u) != fx_mono && !lnp_show) {   /* the menu's OUTPUT (STEREO / MONO): with the set */
        lnp_set.rsv[2] = (uint8_t)((lnp_set.rsv[2] & ~2u) | (uint32_t)fx_mono << 1);
        lnp_set_touch();
    }
    /* (REC held is no MUTE: a foot kept on the tap must never silence the unit, Jim 2026-12-04; MUTE: the pedal) */
    if (lnp_hush) {                                      /* (a scene's silent tracks: muted once their tails end) */
        uint32_t t;
        for (t = 0; t < NPART; t++)
            if (((lnp_hush >> t) & 1u) && !lnp_ringing(t)) {
                trk[t].p[P_MUTE] = 1;
                lnp_hush &= (uint8_t)~(1u << t);
            }
    }
    {                                                    /* (0.9) the GRID's REC: off once the song stops, or off */
        static uint8_t pl;                               /* the GRID (the track, the page, Show) */
        if (lnp_drec && (!lnp_grid_shown() || (pl && !song.playing))) {
            lnp_drec = 0;
            ui.force = 1;
        }
        pl = lnp_drec && song.playing;
    }
    {                                                    /* (0.9, Jim 2026-12-08) an FX page entered: what it does, */
        static const char *const FXH[][2] = {{"FILTER", "LEFT DARK, RIGHT THIN"},   /* once, over the footer */
                                             {"SLICER", "CUTS THE SOUND IN TIME"}, {"DLY", "SHARED BY ALL PRESETS"},
                                             {"REV/CHO", "SHARED BY ALL PRESETS"}};
        static uint8_t pg0 = 0xFF;
        if (lnp_pmsg[0] && ui.msg_t < 20) {              /* (0.9: the pattern bank's word, after the save's own) */
            ui_message(lnp_pmsg);
            lnp_pmsg[0] = 0;
        }
        uint32_t pg = lnp_stage || ui.home || ui.menu ? 0xFFu : ui.page, i;
        if (pg != pg0 && pg != 0xFFu && cur_page()->fam == FAM_FX && ui.msg_t < 30)
            for (i = 0; i < sizeof FXH / sizeof FXH[0]; i++)
                if (str_eq(cur_page()->title, FXH[i][0]))
                    ui_message(FXH[i][1]);
        pg0 = (uint8_t)pg;
    }
    if ((lnp_pv.on || lnp_pv_osel) && (lnp_stage || ui.home || ui.menu || cur_page()->graph != GR_LSND)) {
        lnp_pv_keep();                                   /* (SOUNDS left: what was heard stays, 1.2, Jim; */
        lnp_pv_keys(LNP_SND_EMPTY);                      /* the keys to the track selected before) */
    }
    if ((lnp_plearn || lnp_ppend) && (lnp_stage || ui.home || ui.menu || cur_page()->graph != GR_LPED))
        lnp_plearn = 0, lnp_ppend = 0;                   /* (8: LEARN only on MIDI 5; 2.0, QA QW-V20-M1: HOME to STAGE leaves it too) */
    if (lnp_spk && (lnp_stage || ui.home || ui.menu || cur_page()->graph != GR_LSET))
        lnp_spk = 0;                                     /* (2.0, QA BF-F-06: SETLIST's picker left by a button, FX, GLO:
                                                          * not "ADD TO LIST" on their pages, HOME from them as theirs) */
    if (arp_prec && (cur_page()->graph != GR_LPAT || arp_prec != song.sel + 1u || ui.home))
        arp_prec = 0;                                    /* (6.3: REC only on ARP PAT, on its track) */
    if (lnp_cue != LNP_NONE && !song.playing && !lnp_cue_held())   /* (2.1, QA fuzz: edited since it was cued: */
        lnp_load_now(lnp_cue);                           /* NOT SAVED, not loaded) */
    if (lnp_set_dirty && !lnp_audio_busy() && !lnp_show && fm1_ms - lnp_set_t0 > 1500u && AUDIO_OUT_QUIET())   /* (1.4.2: silent,
                                                          * no click; 2.2, Auditor L-1: not under COUNT IN's clicks) */
        lnp_set_save();
    if (lnp_grid_sel && (lnp_stage || ui.home || ui.menu ||
                         (!on_drum_page() && !(lnp_pdr && is_drum(TSEL) && cur_page()->fam == FAM_FX)))) {   /* the GRID left
                                                          * (not for KIT). 2.6.3, UX: not by FX pressed on the drums' pages:
                                                          * FILTER, SLICER and INSERT opened from them are the drums', and the
                                                          * knobs moved the preset's */
        if (is_drum(TSEL))
            track_select(lnp_grid_sel - 1u);            /* the track selected before it, back (Jim N3) */
        lnp_grid_sel = 0;
    }
    if (lnp_hdr_t0 && !lnp_audio_busy() && (!lnp_bg || (fm1_ms - ui_input_ms >= LNP_BG_IDLE && audio_quiet())) && !lnp_show &&
        (int32_t)(fm1_ms - lnp_hdr_t0) > 1500 && AUDIO_OUT_QUIET())   /* (1.2.3: the clock on, 30 s untouched, nothing sounding:
                                                          * Auditor R1; 1.4.2 silent; 2.3: not under COUNT IN's clicks; 2.3, QA M2:
                                                          * signed, t0 is (ms | 1): polled in the same even ms, unsigned gave
                                                          * 0xFFFFFFFF, a save at every knob step) */
    {
        if (lnp_put_hdr(lnp_cur) == 0) {                 /* (SONG, NAME: by themselves, Jim O1 O2; 2.4, Jim: said) */
            if (!ui.arm)
                ui_message("AUTO SAVED");
        } else if (lnp_cur != LNP_NONE && lnp_used(lnp_cur)) {
            lnp_hdr_man = 1;                             /* (2.5, Auditor L-1: the write failed: said, NOT SAVED, SAVE */
            ui_message("AUTO SAVE FAILED");              /* held writes it) */
        }
    }
    lnp_grv_auto();                                      /* (2.4, Jim: the GRID too, one rule) */
    lnp_nsv_gone();                                      /* (2.3.1: NOT SAVED's text gone, its question too) */
}
