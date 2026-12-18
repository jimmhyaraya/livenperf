/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 1.0 (Jim 2026-12-09, Product Owner's texts): STAGE's TIPS (lnp_stage.c lnp_tip), the FM-1's names; on the
 * SMK-37 its printed ones by lnp_bw (lnp_smkw.c). One line of 30 letters at most, after that */
static const char *const LNP_TIPS[] = {
    BOARD_SMK37 ? "K3: PRESET  K4: BPM" : "PRESETS: PRESET  ALGO: BPM",   /* (E12: as printed) */   /* (2.0, UX: the new gesture first) */
    BOARD_SMK37 ? "K2: THE NEXT BANK" : "SELECT: THE NEXT BANK",   /* (2.1, Jim: the levels' knob on STAGE; 0.7's
                                                         * "HOLD EDIT FOR SOUNDS": SAVE, the line under the tips) */
    "HOME = BACK, SAVE = ENTER", "HOLD SAVE 1 S: SAVE THE BANK", "A BANK CAN BE A SONG",   /* (2.1, Jim: BANK, once said) */
    "HOLD HOME 3S: SHOW MODE",
    "TAP REC TWICE: TAP TEMPO", BOARD_SMK37 ? "K5-K8: FILTER SPACE DUST PUNCH" : "KNOBS: FILTER SPACE DUST PUNCH",
    "FX HELD IN SHOW: PUNCH", "SEL HELD IN SHOW: DROP DRUMS", "ARP IN SHOW: LATCH THE SOUND", "SHOW NEVER WRITES MEMORY",
#if BOARD_SMK37
    "KNOB BNK+FADR BNK: PADS MODE", "PADS: TAP THE BANK'S PRESETS", "PAD PRESSURE SHAPES THE SOUND",
    "GLO > FADERS: ASSIGN FADERS", "FADERS PICK UP, NO JUMPS", "PEDAL JACK: NEXT BANK OR PART", "K1 MASTER, K2 BANK",
    "K5-K8 EDIT THE SCREEN", "PADS: PRESET -/+, STOP, DRUMS", "GLO > INFO: VERSION, CREDITS",
#endif
};
/* (1.0) the first-power-on GUIDE (lnp_stage.c lnp_gd_draw): big lines of 15 letters, small ones of 30. (1.2.3, Jim)
 * the way to every sound first; the FM-1 one screen of it. (2.1, Jim 2026-12-18) that way is SAVE (EDIT held 1 s
 * before); K2 the bank (the levels before) */
#if BOARD_SMK37
#define LNP_GD_N 8u
static const char *const LNP_GD_BIG[LNP_GD_N] = {"WELCOME TO\nLIVENPERF", "SAVE:\nALL PRESETS", "K5-K8\nSHAPE IT",
                                                 "HOME = BACK\nSAVE = ENTER", "K1 VOLUME\nK2 BANK", "FADERS",
                                                 "HOLD HOME 3S:\nSHOW MODE", "PRESS SAVE\nTO PLAY"};
static const char *const LNP_GD_SMALL[LNP_GD_N] = {"PLAY FIRST, LEARN LATER", "TAP A PAD: THE BANK'S PRESETS",
                                                   "FILTER SPACE DUST PUNCH", "", "K3 PRESET OR PAGE, K4 TEMPO",
                                                   "MIX AND EFFECTS\nGLO > FADERS", "SAFE ON STAGE", ""};
/* what each screen lights: 0 the screen, 1 HOME + SAVE, 2 K1-K3, 3 K5-K8, 5 the faders, 6 HOME, 7 SAVE, 8 SAVE + the
 * pads (2.1; EDIT + the pads before) */
static const uint8_t LNP_GD_HL[LNP_GD_N] = {0, 8, 3, 1, 2, 5, 6, 7};
#else
#define LNP_GD_N 1u
static const char *const LNP_GD_BIG[LNP_GD_N] = {"SAVE:\nALL PRESETS"};
static const char *const LNP_GD_SMALL[LNP_GD_N] = {"WELCOME TO LIVENPERF\nEVERY SOUND, BY ENGINE"};
#endif
/* (1.2.3, Jim) STAGE, stopped, on a unit as new: the way to every sound, where the tips go, till LIBRARY is opened
 * (2.1: SAVE, as the line under it says; that line shows the knobs then) */
#define LNP_TIP_ALLS "SAVE: ALL PRESETS"
