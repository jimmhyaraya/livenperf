/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 1.0 (Jim 2026-12-09, Product Owner's texts): STAGE's TIPS (lnp_stage.c lnp_tip), the FM-1's names; on the
 * SMK-37 its printed ones by lnp_bw (lnp_smkw.c). One line of 30 letters at most, after that */
static const char *const LNP_TIPS[] = {
    "HOLD EDIT FOR SOUNDS", "HOME = BACK, SAVE = ENTER", "HOLD SAVE 1 S: SAVE THE SONG", "HOLD HOME 3S: SHOW MODE",
    "TAP REC TWICE: TAP TEMPO", BOARD_SMK37 ? "K5-K8: FILTER SPACE DUST PUNCH" : "KNOBS: FILTER SPACE DUST PUNCH",
    "FX HELD IN SHOW: PUNCH", "SEL HELD IN SHOW: DROP DRUMS", "ARP IN SHOW: LATCH THE SOUND", "SHOW NEVER WRITES MEMORY",
#if BOARD_SMK37
    "KNOB BNK+FADR BNK: PADS MODE", "PADS: TAP A SOUND OF THE SONG", "PAD PRESSURE SHAPES THE SOUND",
    "GLO > FADERS: ASSIGN FADERS", "FADERS PICK UP, NO JUMPS", "PEDAL JACK: NEXT SONG OR PART", "K1 MASTER, K2 PAGES",
    "K3 MOVES BETWEEN LEVELS", "K5-K8 EDIT THE SCREEN", "GLO > INFO: VERSION, CREDITS",
#endif
};
#if BOARD_SMK37
/* (1.0) the SMK-37's first-power-on GUIDE (lnp_stage.c lnp_gd_draw): big lines of 15 letters, small ones of 30 */
#define LNP_GD_N 8u
static const char *const LNP_GD_BIG[LNP_GD_N] = {"WELCOME TO\nLIVENPERF", "HOME = BACK\nSAVE = ENTER", "K1 VOLUME\nK2 PAGES",
                                                 "K5-K8 EDIT", "PADS PLAY\nTHE SONG", "FADERS", "HOLD HOME 3S:\nSHOW MODE",
                                                 "PRESS SAVE\nTO PLAY"};
static const char *const LNP_GD_SMALL[LNP_GD_N] = {"SONGS, SOUNDS AND A SHOW", "", "K3 MOVES BETWEEN LEVELS",
                                                   "WHAT THE SCREEN SHOWS", "THE SONG'S 16 SOUNDS\nHOLD EDIT: ALL SOUNDS",
                                                   "MIX AND EFFECTS\nGLO > FADERS", "SAFE ON STAGE", ""};
#endif
