/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 1.0 (Jim 2026-12-09, Product Owner's texts): STAGE's TIPS (lnp_stage.c lnp_tip), the FM-1's names; on the
 * SMK-37 its printed ones by lnp_bw (lnp_smkw.c). One line of 30 letters at most, after that; the band shows 26 (208
 * px, x 16 .. 224): a longer one starts cut and moves left after 1.5 s. (2.1, UX: the SMK's were read cut) on the SMK-37
 * every tip fits the band as it says it, 26 letters, never moving; the FM-1's longer ones move as before
 * (tests/smk_words_test.c, lnp_stage_strip_test.c) */
/* (2.1, UX) STAGE's knobs, as printed: the presets' wheel the preset, the banks' wheel the bank (a tip, and the line
 * under the tips when that one is the tip: lnp_stage.c) */
#ifndef LNP_TIPS_H
#define LNP_TIPS_H                                       /* (2.2: lnp_song.c includes it first, lnp_stage.c again) */
/* (2.2, Jim on the Elite) STAGE's help in rehearsal, the power-on hint, a unit as new's tip: SAVE on STAGE always opens
 * BANK PRESETS (2.1: SAVE: ALL PRESETS; 0.7's EDIT held 1 s, LIBRARY, kept as a way: lnp_hold). Show's: HOME, the
 * banks' order (2.1: BANK LIST); the SMK's PATCH: BANK ORDER is 136 px, wider than the 132 beside PCH DRP LAT, so
 * there HOME: ORDER (lnp_stage.c lnp_stage_half leaves out a hint that does not fit) */
#define LNP_HINT_ALLP "SAVE: BANK PRESETS"
#define LNP_HINT_ORDER "HOME: BANK ORDER"   /* (2.2: the SMK says PATCH: BANK ORDER, lnp_bw; it fits beside the pads' mode in the 1 m footer) */
#define LNP_TIP_KNOBS (BOARD_SMK37 ? "K3: PRESET  K2: BANK" : "PRESETS=PRESET SELECT=BANK")   /* (QA OBS-21-1: 26 letters, still) */
static const char *const LNP_TIPS[] = {
    LNP_TIP_KNOBS,                                       /* (E12: as printed; 2.0, UX: the new gesture first; 2.1, UX:
                                                         * the two wheels, the presets' and the banks') */
    BOARD_SMK37 ? "K2: THE NEXT BANK" : "SELECT: THE NEXT BANK",   /* (2.1, Jim: the levels' knob on STAGE; 0.7's
                                                         * "HOLD EDIT FOR SOUNDS": SAVE, the line under the tips) */
    BOARD_SMK37 ? "K2: THE PAGES" : "SELECT: THE PAGES",   /* (2.5, Jim: on every screen off STAGE) */
    BOARD_SMK37 ? "K4: BPM" : "ALGO: BPM", "SEQ: THE DRUMS",   /* (2.1, UX: the tempo and the drums, tips of their own) */
    "HOME = BACK, SAVE = ENTER", "HOLD SAVE 1 S: SAVE BANK", "A BANK CAN BE A SONG",   /* (2.1, Jim: BANK, once said;
                                                         * UX: SAVE BANK, was SAVE THE BANK, the SMK's 28 letters) */
    "HOLD HOME 3S: SHOW MODE",
    BOARD_SMK37 ? "REC TWICE: TAP TEMPO" : "TAP REC TWICE: TAP TEMPO",   /* (2.1, UX: the SMK's SEQ REC, 24 letters) */
#if BOARD_SMK37
    "K5 FILTER, K6 SPACE", "K7 DUST, K8 PUNCH",          /* (2.1, UX: two tips, was K5-K8: FILTER SPACE DUST PUNCH) */
#else
    "KNOBS: FILTER SPACE DUST PUNCH",
#endif
    "FX HELD IN SHOW: PUNCH", "SHOW, SEL HELD: NO DRUMS", "ARP IN SHOW: LATCH",   /* (2.1, UX: SCALE on the SMK, 26
                                                         * letters; were .. HELD IN SHOW: DROP DRUMS, LATCH THE PRESET) */
    "SHOW NEVER WRITES MEMORY",
#if BOARD_SMK37                                          /* (2.1, UX: 26 letters at most, each) */
    "KNOB BNK+FADR BNK: PADS", "PADS: THE BANK'S PRESETS", "PAD PRESSURE SHAPES PRESET",
    "GLO > FADERS: ASSIGN THEM", "FADERS PICK UP, NO JUMPS", "PEDAL: NEXT BANK", "K1 MASTER, K2 BANK",   /* (QA M21-21:
                                                         * no PART, the parts hidden; was .. NEXT BANK OR PART) */
    "K5-K8 EDIT THE SCREEN", "PADS: PRESET-/+ TAP DRUMS", "GLO > INFO: VERSION",
#endif
};
/* (1.0) the first-power-on GUIDE (lnp_stage.c lnp_gd_draw): big lines of 15 letters, small ones of 30. (1.2.3, Jim)
 * the way to every sound first; the FM-1 one screen of it. (2.1, Jim 2026-12-18) that way is SAVE (EDIT held 1 s
 * before); K2 the bank (the levels before) */
#if BOARD_SMK37
#define LNP_GD_N 8u
static const char *const LNP_GD_BIG[LNP_GD_N] = {"WELCOME TO\nLIVENPERF", "SAVE:\nBANK PRESETS", "K5-K8\nSHAPE IT",
                                                 "HOME = BACK\nSAVE = ENTER", "K1 VOLUME\nK2 BANK", "FADERS",
                                                 "HOLD HOME 3S:\nSHOW MODE", "PRESS SAVE\nTO PLAY"};
static const char *const LNP_GD_SMALL[LNP_GD_N] = {"PLAY FIRST, LEARN LATER", "TAP A PAD: THE BANK'S PRESETS",
                                                   "FILTER SPACE DUST PUNCH", "", "K3 PRESET, K4 TEMPO",
                                                   "MIX AND EFFECTS\nGLO > FADERS", "SAFE ON STAGE", ""};
/* what each screen lights: 0 the screen, 1 HOME + SAVE, 2 K1-K3, 3 K5-K8, 5 the faders, 6 HOME, 7 SAVE, 8 SAVE + the
 * pads (2.1; EDIT + the pads before) */
static const uint8_t LNP_GD_HL[LNP_GD_N] = {0, 8, 3, 1, 2, 5, 6, 7};
#else
#define LNP_GD_N 1u
static const char *const LNP_GD_BIG[LNP_GD_N] = {"SAVE:\nBANK PRESETS"};
static const char *const LNP_GD_SMALL[LNP_GD_N] = {"WELCOME TO LIVENPERF\nSAVE AGAIN: EDIT THE PRESET"};   /* (2.1,
                                                         * UX: PRESET, KNOB 2 TYPE and KNOB 3 ENGINE on PRESETS; QA M21-19:
                                                         * 28 letters, 8 px each side, was 30 edge to edge. 2.2: SAVE opens
                                                         * BANK PRESETS, SAVE there edits the one marked; was EVERY PRESET,
                                                         * BY TYPE/ENGINE) */
#endif
/* (1.2.3, Jim) STAGE, stopped, on a unit as new: the way to every sound, where the tips go, till LIBRARY is opened
 * (2.1: SAVE, as the line under it says; that line shows the knobs then) */
#define LNP_TIP_ALLS LNP_HINT_ALLP
#endif
