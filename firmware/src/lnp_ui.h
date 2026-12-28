/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF in the interface: its state, the names of its functions the interface calls (lnp_pages.c, lnp_stage.c ...,
 * or the host tests' doubles) and of its hooks (lnp_ui.c, included at the end of ui_input.c). Included once, by ui.c.
 * Moved here from ui.c, ui_draw.c and drums.c 2026-12-05, no change (UPSTREAM.txt). */

#include "lnp_gfx.h"                                           /* (2.0 image D) rounded shapes, dotted guides */
#include "lnp_view.h"                                          /* (2.0-A) the page's model for a port: its hooks, empty unless LNP_VIEW */
static uint32_t lnp_sig(void);                                  /* LIVEnPERF: lnp_song.c, the SETLIST / SONG / SONGS pages */
static void lnp_graph(uint32_t g);
static void lnp_columns(uint32_t g);
static void lnp_knob(uint32_t g, uint32_t slot, int32_t steps);
static uint8_t lnp_stage, lnp_stage_last;                       /* LIVEnPERF: the ESCENARIO screen up; drawn last frame */
static uint8_t lnp_from_stg;                                    /* a sound's page opened from STAGE: HOME goes back there (Jim, O4) */
static uint8_t lnp_lib_back;                                    /* (2.1, QA N21-03) BANKS again by HOME from a page its button
                                                                 * opened there: its row kept (lnp_midi.c lnp_poll) */
static uint8_t lnp_pdr, lnp_pdr_r[2];                   /* (2.3, QA VIBE V23-04) a preset's pages opened from the drums: 1 + the
                                                         * drums' page (0..3) HOME goes back to, their own lnp_ret / lnp_from_stg */
static uint8_t lnp_ret;                                         /* (2.1) a preset's or the drums' pages opened from another one:
                                                                 * HOME goes back there; 1 + its page, LNP_RET_MIX (lnp_ui.c) */
#define LNP_RET_MIX 0xFFu
static int lnp_bun_save(void);                                  /* (2.4) the same before the bank is stored */
static int lnp_bun_new(void);                                   /* (2.4) on its NEW row, edited, not saved */
static uint32_t lnp_bun_lent(void);                             /* (2.4) its track lent to a USER preset's EDIT */
static void lnp_bun_back(void);                                 /* (1.4.3) BROWSE's sound tried, given back (lnp_pages.c) */
static uint8_t lnp_newnm;                                       /* (1.2.3, Jim) NAME opened for a song just made: ENTER saves, back on the set */
static uint8_t lnp_fx_back;                                     /* (1.2.2, Jim) FX opened from a sound's page: 1 + that page, HOME goes back there */
static uint8_t lnp_show;                                        /* LIVEnPERF: Show mode (lnp_song.c): no edits, no writes */
static uint8_t lnp_ly_skip;                                     /* 2.6 (UX): Show just left: a button still held since then is
                                                                 * not a tap when let go (layers_input; FX opened its page) */
static int16_t lnp_bpm_mom = -1;                                /* (2.0, E28, the coordinator) the tempo ALGORITHM or TAP
                                                                 * left: momentary, not "unsaved" while it stands (lnp_cap_crc);
                                                                 * SAVE keeps it. -1: none (a song loaded) */
static int lnp_home_poll(void);
static uint32_t lnp_new_eng(void);                             /* (1.1) USER's NEW SOUND: its engine (lnp_ui.c) */
static uint8_t lnp_new_e;
static void lnp_show_input(uint32_t pressed, uint32_t home);
#if BOARD_SMK37   /* (1.0) the header's battery: the SMK-37's thresholds from its measured discharge (Jim's Pro, 2026-12-10: */
#define LNP_BT_L3 587   /* 3 bars over ~63 %, 2 over ~32 %, 1 over ~16 % (1 h 30 left), none under it); the FM-1's the same */
#define LNP_BT_L2 550   /* from its own (1.0.1, Jim's FM-1 2026-12-11: 668 min; lnp_batt.c) */
#define LNP_BT_L1 535
#else
#define LNP_BT_L3 564
#define LNP_BT_L2 540
#define LNP_BT_L1 527
#endif
static uint8_t lnp_ask;                                         /* LIVEnPERF: RF-11 asked (unsaved changes before Show) */
static void lnp_ask_input(uint32_t pressed, uint32_t home);
static void lnp_scene_step(int32_t d);                          /* LIVEnPERF: the previous / next scene (lnp_song.c) */
static void lnp_show_leds(uint8_t *nl, uint8_t *dl);
static void lnp_on_leds(uint8_t *nl, uint8_t *dl, uint8_t *bl);
#if LNP_PADS
static void lnp_pads_leds(const uint8_t *nl, const uint8_t *dl, const uint8_t *bl);   /* (2.0) the pads (lnp_pads.c) */
static void lnp_pads_poll(void);
#endif
#if LNP_FADERS
static void lnp_graph_fad(void);                                /* GLO > FADERS (lnp_pads.c) */
static void lnp_cols_fad(void);
static void lnp_knob_fad(uint32_t slot, int32_t steps);
#endif
#if BOARD_SMK37
static void lnp_smk_leds(const uint8_t *nl, const uint8_t *dl, const uint8_t *bl);   /* LIVEnPERF, lnp_smk.c: the SMK-37's */
static void lnp_smk_poll(void);                                 /* button LEDs and pads; its faders and pedal (main loop) */
static int lnp_wheel_setup(void);                              /* (1.0) HARDWARE CALIBRATION's wheels (lnp_smk.c) */
static void lnp_wheels_only(void);                              /* (2.4) the wheels alone (lnp_smk.c) */
static void lnp_graph_at(void);                                 /* EDIT > PRESSURE, the sound's AFTERTOUCH (lnp_smk.c) */
static void lnp_cols_at(void);
static void lnp_knob_at(uint32_t slot, int32_t steps);
#endif                                                          /* (2.3: no LNP_GLO_OF, "GLO k/n" by the table:
                                                                 * lnp_ui.c lnp_glo_ref) */
static void lnp_stage_draw(void);
static int lnp_stage_tap(uint32_t layer);
static void lnp_stage_knob(uint32_t k, int32_t st);
static int lnp_save_tap(void);
static void lnp_home_tap(void);
static void lnp_snd_step(int32_t d);
static void lnp_seq_tap(void);
static void lnp_hold(uint32_t l, uint32_t d, uint32_t dt, uint8_t *used, uint32_t *pressed);
static int lnp_foot_name(uint32_t t, char *b);                 /* LIVEnPERF: the footer, a song's sound (lnp_song.c) */
static uint16_t lnp_trk_label(uint32_t i, char *b, char *e);   /* LIVEnPERF: TRACKS, the instruments (lnp_song.c) */
static void lnp_trk_snd(int32_t d);
#define LNP_AGAIN (LNP_SEQ_UI ? "AGAIN: " : "SAVE AGAIN: ")   /* LIVEnPERF: SAVE confirms, not a knob */
/* (1.4.2, Jim on the FM-1: the messages went by in ~0.3 s) the UI's timers (ui_timers) count ticks of UI_TICK_MS of the
 * clock, not frames: the FM-1's loop turns ~130 times a second, the emulator's 60. UI_MS_TICKS 1: the FM-1, the SMK and
 * the emulator (build.py, livenperf_web.c); 0: the host tests, a frame a tick. A message 1.5 s, a question (SAVE
 * twice) shown while it is armed, 2.5 s. (2.3.1, Jim: a third longer at least; UX's guardado-2.3.1: a message 2 s,
 * STAGE's 2.4 s, a save's result 2.5 s, a question and NOT SAVED 3.5 s, its answer as long as it is shown; the
 * coordinator: BANK SAVED 2 s, a USER's number 2.5 s, lnp_msg_dur. SHOW as 2.3, 1.5 s, 1.8 s, a question 2.5 s: the
 * drums' row under them; nothing is saved there) */
#ifndef UI_MS_TICKS
#define UI_MS_TICKS 0
#endif
#define UI_TICK_MS 20u
#define LNP_MSG_REH 100u
#define LNP_MSG_SHOW 75u
#define UI_MSG_T (lnp_show ? LNP_MSG_SHOW : LNP_MSG_REH)
#define UI_ARM_T (lnp_show ? 125u : 175u)
#define LNP_MSG_STAGE (lnp_show ? 90u : 120u)
#define LNP_MSG_SAVED 125u
#define LNP_NSV_MS 3500
static int lnp_act_knob(uint32_t slot, int32_t steps);
static void lnp_latch_off(void);                                 /* (lnp_midi.c; lnp_parts.c at a song change) */
static void lnp_act_cols(uint32_t from);
#define LNP_PAGE(pg) ((pg)->graph >= GR_LSET && (pg)->graph <= GR_LLANG)   /* (1.1: VELO; 2.5: LANGUAGE) */
static const char *lnp_version(void);                          /* "v0.5" (splash.c) */
static void lnp_graph_info(void);                              /* GLO > INFO (lnp_pages.c) */
#if BOARD_SMK37
static void lnp_graph_map(void);                               /* GLO > BUTTON MAP, the SMK-37's (lnp_pages.c) */
static void lnp_knob_map(uint32_t slot);
#endif
static uint8_t lnp_spk;                                        /* (1.2.1, Jim: SETLIST > ADD SONG, the songs to pick from: lnp_pages.c) */
static int16_t lnp_big_r[4];                                    /* (Jim 2026-12-12) the columns' gauges, for the knob's view */
static int lnp_focus_draw(void); static int lnp_alg_cell(uint32_t c, int32_t x0, int32_t y0); static void lnp_fx_tag(void);                                /* a page without a graph: the knob turned, large (lnp_pages.c) */
static void lnp_ops_draw(void);
static uint32_t lnp_focus_sig(void);
static char lnp_menu_ti[12];                                    /* (the setup menu's footer title, "SETUP 2/5": ui_menu.c, Jim N5) */
static void drum_std_cols(void);                               /* the drums' pages in the pages' frame (lnp_ui.c) */
static void drum_std_pads(void);
static void lnp_grid_title(char *b);                            /* (the GRID's title: the groove; lnp_pages.c) */
static int lnp_dtw_tuned(uint32_t kit);                 /* (2.3) a kit with its TUNE / DECAY kept (lnp_dtw.c) */
static uint32_t lnp_drum_ix(void);                      /* (2.3) the bank's drums: 0 OFF, 1 KEYS, 1 + its groove (lnp_parts.c) */
static uint32_t lnp_drum_grv(void);
static void lnp_grv_none(int32_t x, int32_t y, uint32_t ix);   /* (2.3, UX D2) no grid: what to do (lnp_pages.c) */
static uint32_t lnp_level(const page_t *p);                     /* a SAVE page's level (lnp_ui.c) */
/* USR4 and USR3+4 out of the kits the knobs and Program Change reach (USR4's flash holds the songs) */
#define LNP_KIT_OFF(k) ((k) < DRUM_SAMPLED || (k) == DRUM_USR + 3u || (k) == DRUM_PAIR)   /* (1.1: the GM kits too) */
/* LIVEnPERF 2.5: the factory kits in KNOB 1's list, a bit each (kit - DRUM_SAMPLED); the others hidden: a bank with one
 * plays and shows it, Program Change reaches it. Jim's 18 (2026-12-22): 808 909 606 80S VINTAGE TRAP BOOMBAP
 * LO-FI HOUSE TECHNO DISCO JUNGLE LATIN CHIP INDUSTR JAZZ ARCADE GLITCH */
#ifndef LNP_KIT_SHOWN
#define LNP_KIT_SHOWN 0x9E4295BFu
#endif
static uint32_t lnp_kit_bank(void);                     /* the loaded bank's kit as stored (lnp_dtw.c) */
static uint32_t lnp_kit_real(int32_t k);
static int16_t lnp_kit_step(int32_t k, int32_t s);
/* (2.5) the user's kits on the screen (lnp_kit.c) */
enum { LNP_KP_OUT, LNP_KP_SOUND, LNP_KP_MORE, LNP_KP_NAME };
static uint8_t lnp_kpg, lnp_kq, lnp_kq_was;              /* the kit's page (LNP_KP_*, 0 out); the question; it was drawn */
#define LNP_KIT_VIO RGB(176, 112, 255)                   /* (what is a kit's, not the bank's) */
static int lnp_kin(void);
static uint32_t lnp_ugr_in(uint32_t s, uint32_t skip);   /* (2.4: the banks on USER groove s, lnp_pages.c) */
static int lnp_kit_dirty(void);
static int lnp_kit_drop(void);
static void lnp_kit_touch(uint32_t id);
static void lnp_kit_poll(void);
static int lnp_kit_home(void);
static int lnp_kit_save_tap(void);
static int lnp_kit_store(char *m, uint32_t sz);
static int lnp_kit_name_done(void);
static int lnp_kit_leaves(uint32_t go);
static void lnp_kit_input(void);
static int lnp_kit_page(int32_t s);
static void lnp_kit_cols(void);
static void lnp_kit_graph(void);
static const char *lnp_kit_hint(char *b, uint32_t sz);
static void lnp_kq_draw(void);
static void lnp_kq_input(uint32_t pressed, uint32_t home);
static int16_t lnp_col_z;                                /* draw_column: where its gauge fills from (LEVEL: 0 dB) */
static const char *lnp_up_name(char *nm);                       /* USER SAVE: the sound's name (Jim N8; lnp_pages.c) */

/* the hooks: one call each in the interface (UPSTREAM.txt lists where) */
static int lnp_on_open_family(uint32_t fam);                    /* ui.c */
static void lnp_on_family_opened(uint32_t fam);
static int lnp_page_walk(int32_t s);
static int lnp_page_step(int32_t s);
static uint8_t lnp_say_n;                                       /* (2.1) the notices said (ui_say), lnp_msg_poll */                            /* (2.1) a step of a level's pages (lnp_ui.c) */
static int lnp_lists_wheel(uint32_t role, int32_t s);           /* (2.1) the lists' wheels, swapped (lnp_stage.c) */
static uint32_t lnp_lists_pages_role(void);
static int lnp_on_draw_graph(void);                             /* ui_draw.c */
#if BOARD_SMK37
static void lnp_smk_words(char *b, uint32_t cap);               /* lnp_pages.c */
static const char *const LNP_PR[FM1_NBTN];                      /* the SMK-37's printed buttons (lnp_pages.c) */
#endif
static void lnp_on_say(char *m);                                /* ui.c ui_say: the SMK-37's button names (0.9) */
static void lnp_on_page(void);                                  /* ui.c page_entered: nothing armed from before (1.4.3) */
static void lnp_on_arm_out(uint32_t id);                        /* ui_draw.c: a question not answered in time (1.4.3) */
static const char *lnp_bw(const char *s);
static const char *lnp_bname(uint32_t b);                       /* a hint's button names, the SMK-37's (0.9) */
static const char *lnp_drum_hint(const page_t *pg, const char *l1);
static void lnp_on_graph(uint32_t g);
/* (2.0, Jim 2026-12-16) GLO's help lines, one table for every board (lnp_rmt.c): line k of graph g's help, NULL after the
 * last; m (or 0): where the FM-1 draws it (x, y on the graph), its colour (pal[tone]) and the knob it speaks of (0-3;
 * 0xFF the page). The VIBE's GLO puts a knob's lines under its row; the FM-1 and the SMK-37 draw them all (lnp_glo_draw) */
typedef struct {
    uint8_t x, y, tone, knob;
} lnp_gh_t;
static const char *lnp_glo_help(uint32_t g, uint32_t k, lnp_gh_t *m);
static void lnp_glo_draw(uint32_t g);
static void lnp_foot_title(const page_t *pg, char *ti, uint32_t *k, uint32_t *n);
static void lnp_drums_take(void);                               /* (2.7, lnp_play.c) the keys and the pages on the drums; lnp_poll gives the player back */
static int lnp_foot_groups(const page_t *pg);                   /* (2.7) the footer's first row: the groups of pages, this one lit */
static int32_t lnp_foot_badge(const track_t *t, char *en);
static uint8_t lnp_ft_bare;                                     /* (2.2, Jim: ALL PRESETS, BANK PRESETS) lnp_foot_title: the
                                                                 * title whole, no sound's name beside it (ui_draw.c draw_foot) */
static uint32_t lnp_pick_lv(void);
static uint32_t lnp_head_sig(void);                             /* ui_draw.c draw_head: the pick's level, the states */
static void lnp_head_state(void);                               /* .. the states (lnp_stage.c) */
static uint32_t lnp_msg_sig(void);                              /* ui_draw.c draw_foot: the message's */
static void lnp_foot_msg(int32_t y);                            /* .. the message, a white bar */
static void lnp_row(int32_t y, const char *tag, const char *nm, int sel, uint16_t c, int cur, int cue);
static int32_t lnp_pick_draw(uint32_t lv);
static int32_t lnp_head_pick(void);                             /* ui_draw.c draw_head: the pick, top left; its room */
/* (0.7, Jim 2026-12-08) the parts shown: off (the factory's), a song is one part and its sounds; the pages, the pick,
 * the pedal and the pads skip them (GLO > PLAY, kept in the setlist object's ext[5]) */
static uint8_t lnp_parts_on;
static uint8_t lnp_ed_on;                               /* (1.1) the web editor WATCHes (editor.c ed_w.on) */
/* (0.7, Jim 2026-12-08: play at once) LIBRARY's KNOB 4, where SAVE stores the sound: song k's sound n at k * 16 + n
 * (1.1, Jim 2026-12-11: any song, MYAT01..16, CONV01..), LNP_LDST_USER + k user slot k, 0xFFFF the song's sound the
 * track plays; lnp_lconf: SAVE's question on screen */
#define LNP_LDST_USER (LNP_SONGS * LNP_SNDS)    /* (0.9, Jim 2026-12-08: user slot k, U01..U144 / U240) */
#define LNP_LDST_END (LNP_LDST_USER + UP_SLOTS)
static uint16_t lnp_ldest = 0xFFFFu;                   /* (1.0: 16 + 240 slots) */
static uint8_t lnp_lconf;
static void lnp_lib_col(void);
static void lnp_ldst_knob(int32_t s);
static int lnp_lib_store(void);
static int lnp_lib_box(void);
static void lnp_graph_browse(void);                             /* (1.4.1) BROWSE: the list (lnp_pages.c) */
static void lnp_brw_knob(uint32_t k, int32_t s);
static void lnp_brw_cols(void);
static uint8_t lnp_btype;                                       /* (1.4.1) BROWSE's TYPE: 0 ALL, 1 FAV, 2 USER, 3 + BK_*, 11 ---- */
static uint16_t lnp_lib_pos;                                    /* (1.0) BROWSE's row + 1 (0: none), its track and song */
static uint8_t lnp_lib_trk, lnp_lib_song;
static uint16_t lnp_uedit;                                      /* (0.9.2) a user sound's EDIT: its slot + 1 (HOME: BROWSE) */
/* (1.4) BROWSE's own screens, SEND TO (1) and NEW (2), on the page lnp_usub_pg; NAME's kind (0 ----) */
static uint8_t lnp_usub, lnp_usub_pg, lnp_urn_k;
static uint32_t lnp_usub_on(void);
static uint8_t lnp_pon_src, lnp_pon_pg, lnp_pon_row, lnp_pon_cf;   /* (1.4.1) PUT ON (lnp_pages.c lnp_pon_*; 1.4.2:
                                                          * its own, not PUNCH's lnp_pon, Port Developer) */
#define LNP_PON_NPL 16u                                         /* (2.0) PUT ON's rows 0..15: the places */
#define LNP_PON_BRW 0xFFu                                       /*         BROWSE's (else the song's sound + 1) */
static uint32_t lnp_pon_on(void);
static int lnp_pon_box(void);
static void lnp_pon_knob(int32_t s);
static void lnp_pon_cols(void);
static void lnp_pon_save(void);
static void lnp_pon_open(uint32_t src);
static uint16_t lnp_urn;                                        /* (1.0) USER's NAME: its slot + 1, the page, the letter */
static uint8_t lnp_urn_pg, lnp_urn_pos;
static char lnp_urn_nm[13];                                     /*       the name under edit (12, spaces at the end) */
static uint8_t lnp_lib_eng;                                     /* BROWSE's ENGINE: 0 ALL, e + 1 engine e (KNOB 3) */
static void lnp_big(uint32_t y, const char *s, uint16_t col, uint32_t num, uint32_t den);
#if LNP_PADS
static uint8_t lnp_smk_play;                     /* the pads' mode: 0 the stage's, 1 PLAY (an instrument), 2 SOUNDS, 3 SONG+TRACKS (lnp_pads.c),
                                                 * 4 ENGINE (2.0.1) */
#define LNP_SMK_PLAY lnp_smk_play
#define LNP_PADS_N 5u                            /* (the modes) */
#else
#define LNP_SMK_PLAY 0u
#endif
static int lnp_on_columns_top(void);
static int lnp_panel_row(const page_t *pg);                     /* (2.7) the synths' panels (lnp_ui.c) */
static const synsw_t *lnp_panel_vp(const page_t *pg, uint32_t slot);   /* (2.7) .. a place over several values (core.h) */
static uint32_t lnp_panel_pages(const synpanel_t *pn);
static int lnp_panel_pic(void);
static void lnp_panel_tick(void);
static uint32_t lnp_wave_k(const char *v);                       /* (lnp_pages.c) */
static void lnp_panel_count(const page_t *pg, char *ti, uint32_t *k, uint32_t *n);
static int lnp_on_columns(const page_t *pg);
static int lnp_on_user_cols(void);
static int lnp_on_user_graph(void);                             /* (1.0) USER > NAME (lnp_pages.c lnp_urn_*) */
static int lnp_urn_on(void);
static void lnp_urn_knob(uint32_t slot, int32_t steps);
static void lnp_urn_graph(void);
static void lnp_urn_cols(void);
static int lnp_on_draw(void);
static uint32_t lnp_on_menu_draw(uint32_t sec);                 /* ui_menu.c */
static void lnp_text_hugelton(int32_t y);
static int32_t lnp_menu_value(int32_t y, int32_t xv, const char *v, uint16_t vc, int cur);
static void lnp_on_tracks_head(uint32_t *head, int32_t sect);   /* ui_studio.c */
static void lnp_on_tracks_vals(const track_t *t, char (*v)[8], int32_t *ratio);
static int lnp_on_drum_input(uint32_t home);
static void lnp_drum_leave(void);
static void lnp_grid_len(void);                                 /* (0.9) GRID: OCT+ the LEN */
static void lnp_knob_pat(uint32_t slot, int32_t steps);         /* (0.9) ARP PAT: REC arms it too (lnp_pages.c) */
static int lnp_on_tap_tempo(void);                              /* ui_layers.c */
static int lnp_on_tracks_knob(uint32_t *slot, int32_t steps);   /* ui_input.c */
/* (2.0) the song's sounds, no T1 / T2 / T3 (lnp_play.c; the contract: v20-sonidos/contrato-2.0-sonidos.txt) */
static uint8_t lnp_place = 0xFFu;                               /* the chosen sound's place 0..15, 0xFF none */
static uint32_t lnp_puse[3], lnp_pclk;                          /* each player's last choice (a count; 0 never) */
static uint32_t lnp_nsounds(void);
static uint32_t lnp_place_of(uint32_t i);
static uint32_t lnp_list_pos(uint32_t place);
static void lnp_play_place(uint32_t place);
static void lnp_sound_step(int32_t d);
static void lnp_sound_knob(int32_t d);                  /* (2.0.1) STAGE's knob: the list while searching (lnp_play.c) */
static void lnp_sound_look(void);                       /* (2.7) the list shown, nothing chosen (lnp_play.c) */
static int lnp_snd_listing(void);
static uint32_t lnp_place_trk(uint32_t place);
static int lnp_place_ringing(uint32_t place);
static int lnp_trk_rings(uint32_t t);
static int lnp_on_tracks_draw(void);                /* (2.0) MIX: a row per sound + DRUMS (lnp_play.c) */
static int lnp_mix_knob(uint32_t slot, int32_t steps);
static uint32_t lnp_place_layer(uint32_t place);
static void lnp_knob_layer(uint32_t slot, int32_t steps);   /* (2.0, E7) SONG's LAYER page (lnp_play.c) */
static void lnp_graph_layer(void);
static uint32_t lnp_pv_place(const track_t *t);   /* (2.0) SOUNDS browsing on t: the place heard (lnp_pages.c) */
static void lnp_ring_stop(void);
static int lnp_drums_muted(void);
static void lnp_drums_mute(int on);
static void lnp_drums_mute_toggle(void);
static void lnp_tempo_step(int32_t d);
static void lnp_drums_open(uint32_t page);
static int lnp_drum_sib(int32_t s);                 /* (2.0) SELECT on the drums' four pages (lnp_ui.c) */
static uint8_t lnp_drst;                              /* (2.3, UX K4) DRUM 4/4's KNOB 4: 0 none, 1 RESET, 2 RESET ALL */
static int lnp_armed(uint32_t id, const char *what);
static void lnp_drum_go(uint32_t i, uint32_t j);     /* (2.3) from one of them to another (lnp_ui.c) */
static void lnp_drums_back(void);                   /* (2.0) off the drums: the chosen sound's player (lnp_play.c) */
static uint32_t lnp_place_info(uint32_t place, char *nm, char *eng);
static void lnp_drum_what(char *b);
static void lnp_play_sync(void);
static int lnp_on_edit_param(const page_t *pg, uint32_t slot, int32_t steps);
static int lnp_on_layer_tap(uint32_t layer);
static void lnp_on_drum_open(void);
static void lnp_on_touch(uint32_t pressed, uint32_t notes);
static int lnp_on_ui_input(uint32_t pressed, uint32_t home);
static int lnp_on_menu_home(uint32_t home);
static uint32_t lnp_on_rec_tap(uint32_t pressed);
static int lnp_on_home_tap(void);
static int lnp_on_oct(uint32_t b);
static void lnp_lvl_wheel(void);
static void lnp_prst_wheel(int32_t s);              /* (2.5) the presets' wheel off STAGE (lnp_stage.c) */
static int lnp_on_knob(uint32_t k, int32_t s);
static int lnp_on_algo(int32_t s);                             /* (2.0) ALGORITHM: tempo on STAGE, else the sounds */
#if BOARD_SMK37 && FELUCCA_FLASH
static uint8_t st_foreign;                                       /* (2.7.2) storage.c: another firmware's data, asked first */
static void lnp_fq_draw(void);                                   /* (lnp_stage.c) */
static void lnp_fq_input(uint32_t pressed, uint32_t home);
#endif
static uint8_t lnp_tips = 1, lnp_gd;                            /* (1.0) TIPS on STAGE (GLO > SETUP); the SMK-37's GUIDE:
                                                                 * its screen + 1 (0: off; lnp_stage.c) */
static void lnp_gd_draw(void);                                  /* (1.2.3: the FM-1 too, one screen) */
static void lnp_gd_input(uint32_t pressed, uint32_t home);
static uint8_t lnp_gd_eat;                                      /* HOME + SAVE left it: HOME's release eaten */
/* a 0..127 value as 0.0 .. 100.0 (%): a decimal, so every knob step is seen (Jim J1); the 0 before the point (QA C13-1) */
static void lnp_pct1(char *v, int32_t g)
{
    int32_t t = (g * 1000 + 63) / 127;
    if (t < 10)
        v[0] = '0', fmt_fix(v + 1, t, 1);
    else
        fmt_fix(v, t, 1);
}
