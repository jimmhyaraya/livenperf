/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF's own layer, one unit with the rest (felucca.c, tests/editor_host.c and the emulator include this file
 * where lnp_song.c was): the files in this order, each after what it uses.
 *   lnp_song.c   songs, the setlist, the flash, the boot
 *   lnp_parts.c  a song's tracks and parts, grooves, sounds, loading, a part change
 *   lnp_midi.c   LATCH, the SHOW channel, the pedal, QUANT, END, the main loop's tick
 *   lnp_lng.c    (2.5) the language: its pack in the flash, GLO > LANGUAGE
 *   lnp_pages.c  NAME, the footers, each LIVEnPERF page's graph, columns, SAVE action and knobs
 *   lnp_stage.c  the STAGE screen, REHEARSAL / SHOW, the buttons on LIVEnPERF's pages
 *   lnp_bk.c     the setlist and the songs through the editor's backup (the web editor)
 *   lnp_stats.c  STATS: the unit's counters over the editor's SysEx (the hardware tests)
 *   lnp_state.c  STATE: what the unit is doing, for the Companion app (cmd 99, pushes 100)
 *   lnp_pads.c   (2.0) the pads' four modes and the faders' table: the SMK-37's, a port's (LNP_PADS, LNP_FADERS)
 *   lnp_ctlh.c   (2.0) an SMK-37 controller heard (its channel 16, its HELLO; the lights, text and state back), any board
 *   lnp_view.c   (2.0-A) the page's model (title, columns, rows, header) for a port's own screens (LNP_VIEW)
 *   lnp_smk.c    the SMK-37 Pro build only (BOARD_SMK37): its pads' pressure and lights, faders read, the pedal */
#include "lnp_song.c"
#include "lnp_parts.c"
#include "lnp_dtw.c"              /* (2.3) the drums' TUNE / DECAY a kit's, 16 kits with the settings */
#include "lnp_midi.c"
#include "lnp_lng.c"              /* (2.5) the loaded language: where it is kept, GLO > LANGUAGE */
#include "lnp_pages.c"
#include "lnp_stage.c"
#include "lnp_kit.c"              /* (2.5) the user's kits on the screen: copy, edit, delete */
#include "lnp_play.c"             /* (2.0) the song's sounds: the one chosen, the players, the drums' mute */
#include "lnp_rmt.c"
#include "lnp_bk.c"
#include "lnp_stats.c"
#include "lnp_state.c"
#if LNP_PADS || LNP_FADERS
#include "lnp_pads.c"            /* (2.0) the pads' modes and the faders' table, any board with them */
#endif
#include "lnp_ctlh.c"            /* (2.0) an SMK-37 controller heard, any board */
#if BOARD_SMK37
#include "lnp_smk.c"             /* the SMK-37 Pro's own controls */
#include "lnp_ctl.c"             /* (2.0) the SMK-37 as a MIDI controller */
#endif
#if LNP_VIEW
#include "lnp_view.c"            /* (2.0-A) the page's model for a port that draws its own screens (the VIBE) */
#endif
#if LNP_TEST
#include "lnp_test.c"            /* the hardware tests' build only: cmd 98 TEST */
#endif
