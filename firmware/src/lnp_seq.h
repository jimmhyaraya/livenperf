/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF in the sequencer: its state and its hooks' names. Included once, by seq.c (after its layers), so every
 * build of seq.c has them (the firmware, the host tests, the preview, the emulator); the hooks themselves are in
 * lnp_seq.c, included at the end of seq.c. Moved here from seq.c 2026-12-05, no change (UPSTREAM.txt). */

/* 6.4 LINK: the other tracks a key played, their notes */
static uint8_t kb_lnk[27], kb_lnt[27][NPART];
static volatile uint8_t lnp_link;                 /* the scene's linked tracks (bit per part; lnp_parts.c): the keys play them all */

/* (UX v0.2, level A): the layers whose hold is off, a bit each. Rehearsal: EDIT (erase), SEQ (steps) and SAVE
 * (sections), the sequencer's; Show: all (lnp_stage.c). Their buttons only tap; the keys play under them */
#ifndef LNP_DGRID
#define LNP_DGRID 1                      /* 7.2: the DRUMS GRID page back (the user grooves are made there) */
#endif
#ifndef LNP_SEQ_UI
#define LNP_SEQ_UI 0                     /* 1: SLOOP's sequencer interface as it was (its host tests: tests/run_tests.sh) */
#endif
#ifndef LNP_ED_SEQ                               /* 1: SLOOP's editor commands for the sequencer, projects and user */
#define LNP_ED_SEQ LNP_SEQ_UI            /* presets over USB (editor.c; the web editor, option B: off) */
#endif
static volatile uint8_t lnp_drec;        /* (0.9, Jim 2026-12-08) GRID: REC records the drums live (seq.c drum_input
                                          * only: SONG_REC stays a constant, SLOOP's recording out of the build) */
#define SONG_REC (LNP_SEQ_UI ? song.rec : 0u)
#define FT_ON (LNP_SEQ_UI ? ft_on : 0u)
static volatile uint8_t ft_on;           /* (SLOOP's: a free take runs; declared here for FT_ON) */
#define LNP_LY_REH (LNP_SEQ_UI ? 0u : (1u << LY_ERASE) | (1u << LY_STEP) | (1u << LY_SONG) | (1u << LY_MIX))   /* (MIX: GLO held, SLOOP's mute / solo; off, Jim 2026-12-04) */
static volatile uint8_t lnp_ly_off = LNP_LY_REH;
static volatile uint8_t lnp_kb_pick;     /* Show's STAGE layer open: a key picks a scene / sound, plays nothing (lnp_stage.c) */
static uint32_t lnp_ly_mask(void);
/* SLOOP's recording and sections, out of the interface: constants, so their code leaves the build (seq.c declares
 * the variables only with LNP_SEQ_UI) */
#if LNP_SEQ_UI
#define REC_WAIT_SET(v) (rec_wait = (uint8_t)(v))
#define LIVE_REQ_SET(v) (live_req = (int8_t)(v))
#define CHAIN_N_SET(v) (chain_n = (uint8_t)(v))
#define SREC_SET(v) (srec = (v))
#else
#define rec_wait 0u                      /* REC never arms a recording (tap tempo, MUTE; the editor's REC is out too) */
#define REC_WAIT_SET(v) ((void)(v))
#define live_req (-1)                    /* no section is ever asked for (the sections and the editor's chains are out) */
#define LIVE_REQ_SET(v) ((void)0)
#define chain_n 0u
#define CHAIN_N_SET(v) ((void)0)
#define srec 0u                          /* SONG REC is out of the interface, never armed */
#define SREC_SET(v) ((void)0)
#endif

/* 6.3, PAT: the track's own notes (fixed, as recorded: the key played only starts them, nothing transposes them), in
 * the order recorded, while a key is down (or HOLD keeps one). Each song sound keeps its own (lnp_parts.c); recorded
 * on ARP PAT with REC on (arp_prec: the track + 1), the keys then play straight, each note added */
#define ARP_PATN 64u                     /* (0.9, Jim 2026-12-08: 64, the long ones in the pattern bank, lnp_parts.c) */
#define LNP_PAT16 16u                    /* (the first 16 kept in the song too: its sound's own, as before 0.9) */
static uint8_t arp_pat[NPART][ARP_PATN], arp_plen[NPART];
static uint8_t arp_pref[NPART];          /* (0.9) the bank pattern the track's PAT is (1 + its slot), 0: the sound's own */
static volatile uint8_t arp_prec, arp_pgen;
/* (PAT events) a byte is a note (0..127, one step) or a run: 0x80 | n a TIE (the note before goes on n steps),
 * 0xC0 | n a REST (n steps silent); up to ARP_PSTEPS steps in all (4 bars of 1/16) */
#define ARP_PSTEPS 128u                  /* (0.9: 8 bars, 64 before) */
static inline uint32_t pat_dur(uint32_t b);
static uint32_t arp_psteps(uint32_t ti);
static int arp_pat_ev(uint32_t kind);
/* (2.0, editor's request) a bank pattern's NEXT (lnp_patrec_t next, 1 + slot, 0: none): at its end PAT plays that one,
 * then its next, back to the head at the chain's end. Only the head is the track's own (arp_pat, saved with the
 * sound); the rest read from the bank. Each pattern once (a loop ends it), LNP_PCH at most; ties cut at the border */
#define LNP_PCH 24u
static volatile uint8_t lnp_pbgen;       /* (the bank read again: lnp_pbank_find) */
static struct {
    uint8_t ok, gen, pg, pref, n, slot[LNP_PCH], st[LNP_PCH];
    uint16_t head, tot;
} lnp_pchn[NPART];
static const uint8_t *volatile lnp_pbank_raw;   /* (the bank's patterns, 80 B each: used 0, len 1, next 10, ev 16;
                                                  * lnp_song.c lnp_pbank_find, 0: none) */
static uint32_t lnp_pch_tot(uint32_t ti);

/* (phase 4): the Show channel (GLO > MIDI 4 > SHOW CH, kept with the setlist): Program Change n the set's song n + 1
 * (PC: OFF leaves Program Change to the tracks); the CCs and NOTEs mapped on GLO > MIDI 5 (phase 8; by default
 * CC 20..29: song - / +, scene - / +, tap, scene 1..8 by value, sound - / +, latch, mute; a press from 64). Queued here
 * for the UI (lnp_midi.c lnp_midi_poll); what is mapped, and the PCs of that channel, go nowhere else */
#define LNP_MQ 16u
/* v0.3 (Jim, the live functions 2..5): what plays on the transport's sixteenths (clk_beat * 4 + the sixteenth it is
 * in): the FILL (snare and toms) over the last beat before a part waiting for its bar, END (a crash and a kick on the
 * one, then STOP), DROP (the drums' steps silent; let go, back on the one); the COUNT IN's bar */
#define LNP_S_NONE 0xFFFFFFFFu
static volatile uint32_t lnp_fill_s = LNP_S_NONE, lnp_fill_e;   /* the fill's next hit, the sixteenth it leads to */
static volatile uint32_t lnp_end_s = LNP_S_NONE;   /* END: the one it ends on */
static volatile uint32_t lnp_drop_s = LNP_S_NONE;  /* DROP let go: the one the drums come back on */
static volatile uint8_t lnp_drop;                  /* the drums' steps silent */
static volatile uint8_t lnp_ci_e, lnp_ci_c;        /* COUNT IN: its bar in eighths (0: off), a click every c eighths */
static uint32_t lnp_six(void);
static uint32_t lnp_dmask(void);                   /* the drum lanes the steps may play now */
static volatile uint8_t lnp_mch, lnp_mpc_off;      /* the channel + 1 (0 OFF); 1: Program Change not taken */
static volatile uint32_t lnp_mq[LNP_MQ];         /* (bit 16: it came by TRS, lnp_msrc) */
/* (2.0, coordinator, QA MIDI 7) GLO 4's LAST IN: the last message that came, what it did (lnp_rmt.c lnp_min_what); on
 * every board (the FM-1 since the Auditor measured it: ~590 B) */
#ifndef LNP_MLAST
#define LNP_MLAST 1                     /* (coordinator on the Auditor: the FM-1 too, ~590 B) */
#endif
#if LNP_MLAST
static volatile uint32_t lnp_min;                       /* 1 << 31 | the status' high nibble << 24 | ch << 16 | d1 << 8 | d2 */
#define LNP_MIN_REC(st, ch, d1, d2) \
    ((st) != 0x80u && !((st) == 0x90u && !(d2)) ? (void)(lnp_min = 1u << 31 | (st) >> 4 << 24 | (ch) << 16 | (d1) << 8 | (d2)) \
                                                : (void)0)
#else
#define LNP_MIN_REC(st, ch, d1, d2) ((void)0)
#endif
static volatile uint8_t lnp_mnote;                /* (2.2, QA NF-02) a MIDI note played came (lnp_seq.c), lnp_poll: a key */
static volatile uint8_t lnp_msrc;                 /* the message under way came by TRS (seq.c events_block): USB gone, what
                                                 * TRS holds stays held (Auditor P2) */
static volatile uint8_t lnp_mq_w, lnp_mq_r;
/* the burst filter (Jim, 2026-12-05: a controller that sends all its CCs again on a preset change must not step the
 * show): the pedal map's messages wait until LNP_BURST ms pass with none; two codes or more in that time, or two CCs
 * / NOTEs of the Show channel the map does not use (two numbers: an expression pedal is one), and the lot is dropped
 * (lnp_midi.c). The ms of the first one waiting,
 * of the last one, of the last CC / NOTE the map does not use; the TAP pedal's press, its ms (taken on the message) */
#define LNP_BURST 20u
static volatile uint32_t lnp_mfirst, lnp_mlast, lnp_munm = 0x80000000u, lnp_mun_t = 0x80000000u;
static volatile uint16_t lnp_mun_c = 0xFFFFu;           /* (the last CC / NOTE not mapped, its ms: two numbers, a burst) */
static volatile uint32_t lnp_tq_ms;
/* phase 8 (the pedalboard, GLO > MIDI 5): which CCs (codes 0..127) and NOTEs (128 + n) of the Show channel are mapped
 * (lnp_midi.c lnp_ped_sync), LEARN taking any, the TAP's code (its ms taken on the message: no UI frame late), the
 * latch's note on / off for the audio side (lnp_lreq: 0x8000 | on << 14 | track << 8 | note) */
static volatile uint32_t lnp_pmap[8];
static volatile uint8_t lnp_plearn;
static volatile uint16_t lnp_ptap = 0xFFFFu, lnp_lreq;
/* (1.4.2, Jim 2026-12-15) LATCH armed: the track it holds for plays as HOLD TGL (a key latches its note, the same key
 * again lets it go; with the arp, it joins / leaves the arpeggio) whatever its HOLD; nothing sounds until a key is
 * played. lnp_lat_p the track (0: none, the main loop's), lnp_lat_rel its notes let go at LATCH off (track + 1) */
static track_t *volatile lnp_lat_p;
static volatile uint8_t lnp_lat_rel;
/* (2.0, QA QF-42) LATCH on a sound with a LAYER: its partner's player held too (lnp_lat_lnk, a bit a player, set when
 * LATCH goes on); LATCH off lets both go (lnp_lat_relm) */
static volatile uint8_t lnp_lat_lnk, lnp_lat_relm;
#define LNP_AHOLD(t) ((t) == lnp_lat_p || (lnp_lat_p && ((lnp_lat_lnk >> (uint32_t)((t) - trk)) & 1u)) ? 2 : (t)->p[P_AHOLD])
/* (2.3.1, Jim: the arpeggio LATCH held played again ~800 ms after a DAW's panic) MIDI CC 120 / 123 on a channel the
 * unit plays (seq.c events_block, lnp_seq.c lnp_midi_panic); lnp_pan_lat: 120 reached LATCH's track, the main loop
 * turns LATCH off (lnp_midi.c lnp_poll) */
static void lnp_midi_panic(uint32_t ch, uint32_t cc);
static void lnp_midi_rac(uint32_t ch);                   /* (2.4) CC 121 */
static volatile uint8_t lnp_pan_lat;
/* (1.0.1, Jim 2026-12-10) TAP and the background clock (lnp_seq.c, lnp_ui.c lnp_tap): lnp_bg the clock runs stopped
 * too; lnp_w1 PLAY waits for the next 1; the song's bar in eighths and the tap's figure in sixteenths (lnp_poll); the
 * UI's ask (lnp_tpq: 1 the pulse onto the nearest tap, 2 the bar onto lnp_tph units into it, 3 the same, the clock
 * started; lnp_tpu the tap's units); lnp_bgx the clock off (a song loaded); lnp_bgev for the UI (1 WAIT 1, 2 CLOCK
 * OFF) */
static volatile uint8_t lnp_bg, lnp_w1, lnp_tpq, lnp_bgx, lnp_bgev, lnp_bar_e = 8, lnp_tapu = 4;
static uint8_t lnp_smp_fb_on = 1;              /* (1.1) lnp_parts.c lnp_smp_fb: on (the host tests: off, tests/hostsim.c) */
static volatile uint32_t lnp_tph, lnp_tpu;
static void lnp_bg_block(uint32_t n);
/* (1.2.3, Jim on the Elite) PLAY's light from the clock, each audio block (lnp_seq.c lnp_pled_blk): lnp_pled 0 not
 * this (the UI's own), 1 dark, then Jim's three levels: 2 low, 3 mid, 4 full; where the light is (the UI sets it,
 * lnp_stage.c lnp_on_leds): fm1_led's byte (the FM-1: fm1_led_dim's, fm1_led_bg's too, and the bit); dark between
 * the beats, LIGHTS too; after a TAP's move, no beat till the next one (lnp_pled_hold) */
#define LNP_BG_IDLE 30000u                               /* (1.2.3) the background clock on: flash written only so long untouched */
/* (2.3.1, Jim: GLO's CLICK, TUNE, DUCK lost at a power-off within ~20 s of the change) GLO's own values the working
 * project carries (backup object 98, lnp_bk.c LNP_BK_GLO_G): changed, project.c autosave_tick writes them ~2 s after
 * the last touch (LNP_GLO_IDLE, then its check each second), not after its 20 s between two saves nor the background
 * clock's 30 s untouched (as the unit's settings, project.c sections_flush); still never playing, in the COUNT IN,
 * WAIT 1 or SHOW. lnp_glo_sv: their signature as stored (0: not read yet) */
#define LNP_GLO_IDLE 1500u
#define LNP_GLO_SIG() (1u | ((uint32_t)song.g[G_CLOCK] & 3u) << 1 | ((uint32_t)song.g[G_TUNE] & 0xFFu) << 3 | \
                       ((uint32_t)song.g[G_DUCK] & 0xFFu) << 11)
static uint32_t lnp_glo_sv;
static volatile uint8_t lnp_pled, lnp_pled_bit, lnp_pled_hold;
static uint8_t *volatile lnp_pled_p, *volatile lnp_pled_dp, *volatile lnp_pled_bp;
/* the MIDI remote (Jim 2026-12-05, lnp_rmt.c, GLO > REMOTE): 25 controls, the 14 buttons in panel.c's order, KNOB
 * 1..4, SELECT, PRESETS, ALGORITHM (steps, as the FM-1's knobs), then FILTER, SPACE, DUST and PUNCH's effect (a value,
 * whatever the screen). Each a code as the pedal's (0..127 a CC, 0x81.. a NOTE, 0x80 OFF) and a channel (0: CONTROL's,
 * 1..16 its own, learned). CONTROL: 0 OFF, 1 SAME (PLAY's), 2..17 channel 1..16; the knobs ABS, REL 64 or REL 2C (lnp_rmode).
 * The audio side (lnp_on_rmt_msg) holds the buttons as SLOOP's REMOTE did (seq.c remote_cc), adds the knobs' steps and
 * keeps the direct values for the UI; LEARN takes the next CC or NOTE of any channel (lnp_rlrn: 1 waiting, then 0x8000
 * | channel << 8 | code) */
#define LNP_RC 25u
enum { LNP_RC_K1 = 14, LNP_RC_SEL = 18, LNP_RC_PRE, LNP_RC_ALG, LNP_RC_FLT, LNP_RC_SPC, LNP_RC_DST, LNP_RC_PCH };
static volatile uint8_t lnp_rc[LNP_RC], lnp_rch[LNP_RC], lnp_rctl = 1, lnp_rmode, lnp_ron = 1, lnp_rshare = 1;
static volatile uint32_t lnp_rmap[8];                   /* the codes a control has (lnp_rmt_sync) */
static volatile int16_t lnp_rsteps[7];                  /* the knobs' steps, by panel.c's role (lnp_on_enc) */
static volatile uint8_t lnp_rraw;                       /* (2.0, coordinator, QA MIDI M3) the roles a MIDI knob's steps */
static uint8_t lnp_enc_raw;                             /* wait for (not an SMK controller's); the roles read so: */
                                                         /* one value a step, never accel()'s sweep (ui_input.c) */
#define LNP_ENC_RAW(role) (((uint32_t)lnp_enc_raw >> (role)) & 1u)
static volatile uint8_t lnp_rlast[7], lnp_rdv[4];       /* ABS: the last value; the direct ones: value + 0x80 when new */
static volatile uint32_t lnp_rlast_t[7], lnp_rbt[14];   /* ABS: its time; when each button went down */
static volatile uint32_t lnp_rhup;                       /* HOME let go over MIDI: when (fm1_ms | 1, the ISR; 0: down) */
static volatile uint16_t lnp_rtrs;                 /* the buttons held from TRS (USB gone: still held, Auditor P2) */
static uint32_t lnp_rkey[4];                            /* the notes taken as keys at their note-on (the ISR's): their */
                                                        /* note-off follows, whatever the mode is by then */
static volatile uint16_t lnp_rlrn;
/* MIDI in (Jim 2026-12-05, two channels): PLAY's notes play the selected track; CONTROL the remote (SAME: PLAY's);
 * PEDAL the pedal map and PC (SAME: CONTROL's); MULTI on: each track its own channel too (GLO > MIDI 3/8); every
 * other channel ignored. The settings (lnp_rmt.c, kept in rmt[]): PLAY 1 OFF / 2..17, PEDAL 0 OFF / 1 SAME / 2..17;
 * lnp_rctl CONTROL 0 OFF / 1 SAME / 2..17. What they come to (lnp_rmt_sync), the channel + 1 (0 none): lnp_pch,
 * lnp_cch, lnp_mch; seq.c's routing by SLOOP's IN (CH n, or NOTES with MULTI) and OTHER = OFF, and these two: */
static uint8_t lnp_play = 2u, lnp_pedset = 1u, lnp_multi;
static volatile uint8_t lnp_pch = 1u, lnp_cch = 1u;
#define LNP_KNOB_MS 2000u   /* (2.0, coordinator, QA MIDI M1) a CC's values between 0 and 127, two unlike within it: a knob,
                             * not a pedal's or a button's press (lnp_midi_poll, lnp_rmt_msg0) */
/* (2.0, coordinator, QA MIDI M5) a note on the drums' channel (GLO > DRUMS CH, 10): the drums always, MULTI or not
 * (with MULTI OFF IN = CH n, PLAY's only, took it); not PLAY's, CONTROL's or PEDAL's channel */
#define LNP_DR_IN(st, ch) (!LNP_SEQ_UI && song.g[G_ROUTE] >= 2 && ((st) == 0x90u || (st) == 0x80u) && song.g[G_DRCH] && \
                           (ch) + 1u == (uint32_t)song.g[G_DRCH] && !LNP_CH_FREE(ch))
/* (2.0, coordinator, QA MIDI 6) the keys' notes to MIDI OUT on PLAY's channel, whatever player the sound is on (the
 * players are not seen in 2.0; P1-P3 are the sequencer's); PLAY OFF: the player's, as before */
#define LNP_KEY_CH(i) (!LNP_SEQ_UI && lnp_pch && (i) < NPART ? lnp_pch - 1u : trk_midi_ch(i))
#define LNP_CH_FREE(ch) (!LNP_SEQ_UI && ((ch) + 1u == lnp_pch || (ch) + 1u == lnp_cch || (ch) + 1u == lnp_mch))
#define LNP_CHOTH(ch) (song.g[G_CHOTH] && (LNP_SEQ_UI || (ch) + 1u != lnp_pch))   /* (PLAY: the selected track) */
static void remote_cc(uint32_t k, uint32_t value);
/* the hardware tests' build (LNP_TEST=1, lnp_test.c): unlocked, the buttons it holds (matrix bits, with the remote's in
 * ui_input.c remote_poll), the marks (TEST sub 6: 1 MIDI in taken, 2 an action, 3 a part, 4 a song, 5 / 6 a flash
 * write begins / ends, 7 a button, 8 / 9 a key down / its first sample out). The release: none of it */
#ifndef LNP_TEST
#define LNP_TEST 0
#endif
#if LNP_TEST
static uint8_t lnp_t_on;
static volatile uint32_t lnp_t_bm;
static void lnp_t_mark(uint32_t type, uint32_t code);
static void lnp_t_poll(void);
static void lnp_t_blk(void);
static void lnp_t_klat(uint32_t k);
#define LNP_T_ON() lnp_t_on
#define LNP_T_BTN() lnp_t_bm
#define LNP_T_MARK(t, c) lnp_t_mark(t, c)
#define LNP_T_BLK() lnp_t_blk()                          /* (seq.c keyboard_block: each audio block) */
#define LNP_T_KEY(k) lnp_t_klat(k)
static void lnp_t_leds(void);
#define LNP_T_LEDS() lnp_t_leds()                        /* (ui_input.c ui_leds' last: TEST's LED overrides, sub 13) */
#if BOARD_SMK37
static void lnp_t_plat(uint32_t p);
#define LNP_T_PAD(p) lnp_t_plat(p)                       /* (lnp_smk.c lnp_on_ext_pad: a pad's note) */
#endif
#else
#define LNP_T_ON() 0u
#define LNP_T_BTN() 0u
#define LNP_T_MARK(t, c) ((void)0)
#define LNP_T_BLK() ((void)0)
#define LNP_T_KEY(k) ((void)0)
#define LNP_T_LEDS() ((void)0)
#define LNP_T_PAD(p) ((void)0)
#endif
static int lnp_on_rmt_msg(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2);
static int32_t lnp_on_enc(uint32_t role);
static uint8_t lnp_touched;                                     /* (2.1, QA N21-01) the knobs turned since lnp_poll (a bit per
                                                                 * EN_* role), bit 7 a button or key (lnp_stage.c lnp_bw_poll) */
/* (2.1, QA S21-10 / S21-11) the controls, as NOT SAVED's question knows them (lnp_parts.c lnp_nsv_touch, lnp_nsv_hold) */
#define LNP_NS_KNOB(r) (0x100u | (r))                    /* a knob's role (EN_PRESET: the levels' wheel) */
#define LNP_NS_BTN(b) (0x200u | (b))                     /* a button, its bit in fm1_in.buttons */
#define LNP_NS_PED(c) (0x300u | (c))                     /* a pedal: its CC / NOTE (MIDI, the remote) */
#define LNP_NS_PC 0x400u
#define LNP_NS_PAD(p) (0x500u | (p))                     /* a stage pad (lnp_pads.c: STAGE, BANKS) */
#define LNP_NS_CTLH(i) (0x600u | (i))                    /* an SMK-37 controller heard: < >, its pedal */
#define LNP_NS_KEYS 0x700u                               /* the keys, a fader, a pad of another mode */
#define LNP_NS_CUE 0x800u                                /* the bank waiting, held at its load (lnp_cue_held) */
#define LNP_NS_PADX(p) (0x900u | (p))                    /* (2.2, QA S21-15) a pad of STAGE / BANKS that asks for no bank
                                                          * (TAP, LATCH, PUNCH..: lnp_tch_bnk) */
static void lnp_nsv_touch(uint32_t id);
static uint8_t lnp_tch_pad;                                     /* (2.1, S21-10) lnp_on_touch's notes are the stage pads' hits */
static uint16_t lnp_tch_bnk;                                    /* (2.2, QA S21-15) of them, the pads that ask for a bank */
static uint8_t lnp_turned;                                      /* (1.4.3) a knob turned (panel.c panel_enc), lnp_arm_poll;
                                                                 * (2.0, QA NV-09) a button but SAVE, a key (lnp_on_touch) */
#define LNP_RMT_ON() (lnp_ron != 0u || lnp_ctlh_on)     /* (ui_input.c remote_poll: the buttons kept; 2.0 an SMK-37
                                                          * controller's too, REMOTE off) */
/* the CCs a keyboard sends as music (modulation, breath, foot, volume, pan, expression, the pedals): never a burst */
#define LNP_STDCC(c) ((c) < 12u ? (0xC96u >> (c)) & 1u : (c) >= 64u && (c) <= 67u)

/* the hooks: one call each in seq.c (UPSTREAM.txt lists where) */
static uint32_t lnp_on_arp_list(const track_t *t, uint32_t *list, uint32_t *cnt);
static int lnp_on_arp_tick(track_t *t, uint32_t slen);
static void lnp_on_arp_new(const track_t *t);
/* (1.2, Jim 2026-12-12) ENTRY ON THE 1: tracks 1..3 whose sound has it (bit t; lnp_midi.c lnp_qpoll keeps it); a chord
 * on one while playing starts its arp / PAT on the bar's next 1 (within an eighth after a 1: on that one, now) */
static volatile uint8_t lnp_arp_bar;
static uint32_t lnp_arp_at[3];
#define LNP_ARP_GRACE 2u                                /* (sixteenths after the 1: an eighth, Jim) */
static int lnp_on_input(track_t *t, uint32_t note, uint32_t vel);
static void lnp_on_key_down(uint32_t k, uint32_t sel);
static void lnp_on_key_up(uint32_t k);
static void lnp_on_mel_tick(track_t *t);
static void lnp_grid_block(void);
static void lnp_count_in(uint32_t n);
static int lnp_on_show_msg(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2);
/* (2.0, QA Web M2, the coordinator) CC 7 / CC 10 over MIDI, as the tempo ALGORITHM moves (lnp_bpm_mom): momentary, not
 * "unsaved"; SAVE / STORE writes them. Per track (the drums' level is GLO's G_DRLVL): the value MIDI set and the place
 * it was on (lnp_ccm_on: bit 2t level, 2t + 1 pan; the place taken by the UI, lnp_parts.c lnp_ccm_bind); lnp_cap_crc
 * takes the stored one while it stands (lnp_stage.c) */
static volatile uint8_t lnp_ccm_on, lnp_ccm_new;   /* (new: set here, its place not taken yet: lnp_ccm_bind) */
static volatile int16_t lnp_ccm_v[NTRK][2];
static uint8_t lnp_ccm_pl[NTRK];
static void lnp_on_wheel(uint32_t ch, const track_t *t, uint32_t cc);   /* seq.c events_block: a CC on a track's channel */
static void lnp_on_cc_mix(const track_t *t, const int16_t *slot);   /* seq.c midi_cc: a value the map set */
#if LNP_AT
static int lnp_on_at_msg(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2);   /* (2.0-A) a keyboard's pressure */
#endif
static void lnp_on_ui_req(void);
/* (2.0) an SMK-37 controller heard, any board (lnp_ctlh.c): its channel 16 (lnp_on_show_msg's first), its pads played
 * as the white keys here with the keys' own (keyboard_block), its SysEx (editor.c ed_service), the lights (lnp_on_leds) */
static volatile uint32_t lnp_ctlh_kb, lnp_ctlh_hit;     /* (2.5.1, QA) hit: pressed since the last block, let go and all */
static volatile uint8_t lnp_ctlh_on;                 /* (hosted now: lnp_ctlh_input's; 1 USB, 2 the TRS jack) */
static volatile uint16_t lnp_ctlh_bt, lnp_ctlh_pd;    /* its buttons (B_* order) and pads (number) held: let go when it
                                                       * goes (Auditor M1) */
#define LNP_CH_EXIT() (lnp_ctlh_on && (lnp_ctlh_bt & (1u << B_HOME | 1u << B_SAVE)) == (1u << B_HOME | 1u << B_SAVE))
                                                      /* its HOME + SAVE: held 2 s there, back to SYNTH; no SAVE here */
#define LNP_CH_CH 15u                                 /* (channel 16) */
#define LNP_CH_REL(v) ((v) < 64u ? (int32_t)(v) : (int32_t)(v) - 128)
static const uint8_t LNP_CH_WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};   /* F3.. (FM-1 keys) */
static volatile uint8_t lnp_ctlh_ev;                  /* the audio side's for the main loop: 1 <, 2 >, 4 the pads' mode,
                                                       * 8 the pedal down, 16 up */
static volatile int16_t lnp_ctlh_mst;                 /* MASTER's steps */
static volatile uint8_t lnp_ctlh_fad[8];              /* a fader's value | 0x80: new */
static volatile int16_t lnp_ctlh_frl[8];              /* (2.5, Port) a fader slot's relative steps (CC 49..56) */
static volatile uint32_t lnp_ctlh_touch;              /* a knob, MASTER or a fader moved: fm1_ms's low 24 bits | 1, its
                                                       * role << 24 (panel.c EN_*; 0xFF MASTER, 0xFE a fader) */
#if defined(LNP_PADS) && LNP_PADS
static int lnp_pad_in(uint32_t n, uint32_t v);        /* (lnp_pads.c) */
static void lnp_pad_press(uint32_t n, uint32_t v);
#endif
static int lnp_ctlh_msg(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2);
static int lnp_ctlh_frame(const uint8_t *p, uint32_t n);
static void lnp_ctlh_input(void);
static void lnp_ctlh_out(void);
static void lnp_ctlh_leds(const uint8_t *nl, const uint8_t *dl, const uint8_t *bl);
static void lnp_rmt_btn(uint32_t i, uint32_t v);
static void lnp_rmt_steps(uint32_t r, int32_t n);
#if BOARD_SMK37
static void lnp_on_ext_pad(uint32_t k, uint32_t v);   /* seq.c ext_keys_block: a pad in PLAY (lnp_pads.c) */
/* (2.0) the SMK-37 as a MIDI controller (lnp_ctl.c): on, the keys' octave there; keyboard_block's first, the SysEx */
static volatile uint8_t lnp_ctl;
static volatile int8_t lnp_ctl_oct;
static uint8_t lnp_ctl_want;                          /* (the setlist's rmt[54] bit 2, BUTTON MAP > MODE) */
static void lnp_ctl_input(void);
static void lnp_ctl_set(uint32_t on);
static void lnp_ctl_draw(void);
static void lnp_ctl_poll(void);
static void lnp_ctl_leds(void);
static int lnp_ctl_keys(void);
static int lnp_ctl_frame(const uint8_t *p, uint32_t n);
static uint8_t lnp_ctl_abs;                           /* (2.4: the setlist's rmt[54] bit 4, BUTTON MAP > KNOBS ABS) */
static void lnp_ctl_midi(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2);   /* (2.4) the receiver's CC back */
#define LNP_CTL_ON() (lnp_ctl != 0u)
#define LNP_CTL_WANT (lnp_ctl_want != 0u)
#define LNP_CTL_ABS (lnp_ctl_abs != 0u)
#define LNP_CTL_MIDI lnp_ctl_midi
#define LNP_CTL_FRAME lnp_ctl_frame                   /* (the SMK's own first: CONTROL's lights; SYNTH, lnp_ctlh_frame) */
#else
#define LNP_CTL_FRAME lnp_ctlh_frame
#define LNP_CTL_ON() 0
#define LNP_CTL_WANT 0u
#define LNP_CTL_ABS 0u
#define LNP_CTL_MIDI(st, ch, d1, d2) ((void)0)
#endif
