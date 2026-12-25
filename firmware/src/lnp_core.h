/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF in the engine's core: the state its audio side reads (voice.c, fx.c) and the one helper fx.c calls. Included
 * once, by core.h. Moved here from core.h and fx.c 2026-12-05, no change (UPSTREAM.txt). */

static volatile uint8_t fx_space;       /* STAGE KNOB 2 (SPACE), 0..127: both THROWs held that far (lnp_stage.c) */
/* tracks a scene silenced while they still ring (bit per track): no new notes, the tails go on (lnp_parts.c mutes them
 * once their voices are done; voice.c trk_note_on) */
static volatile uint8_t lnp_hush;
static volatile uint8_t lnp_mute;       /* phase 8: the pedal's MUTE, the master at 0 (fx.c, ramped) */
static uint32_t lnp_flash_id;           /* the flash's JEDEC id read at power-on (project.c persist_boot; lnp_stats.c) */
static volatile uint8_t fx_mono;        /* the menu's OUTPUT MONO, left + right summed at the very end (fx.c) */
/* AFTERTOUCH (0.6, after Felucca 1.8): a sound's P_AT packs SENS 0..10 (0 OFF), DEST and AMOUNT -64..63 (signed, the top
 * 7 bits: -8192..8191, as the editor's v14 carries a value; Web Developer) */
/* (2.0-A, capabilities not boards) the pads' four modes and the faders' table (lnp_pads.c): the SMK-37's; a port sets
 * them (the VIBE). The FM-1: none (its build the same) */
#ifndef LNP_PADS
#define LNP_PADS BOARD_SMK37
#endif
#ifndef LNP_FADERS
#define LNP_FADERS BOARD_SMK37
#endif
enum { LNP_AT_OFF, LNP_AT_PITCH, LNP_AT_CUT, LNP_AT_SHAPE, LNP_AT_VIB, LNP_AT_NDST };
#define LNP_AT_SENS(v) ((uint32_t)(v) & 15u)
#define LNP_AT_DST(v) (((uint32_t)(v) >> 4) & 7u)
#define LNP_AT_AMT(v) ((int32_t)(int16_t)(v) >> 7)
#define LNP_AT_PACK(s, d, a) ((int16_t)((int32_t)(s) + (int32_t)(d) * 16 + (int32_t)(a) * 128))
/* PUNCH DEPTH (0.6, the SMK-37's faders and pads' pressure): how far the punch-in effect is mixed in, 0..127 (127 all
 * of it, as before); punch.c's wet gain goes to it, not to full */
static volatile uint8_t lnp_pdepth = 127u;
static volatile uint8_t lnp_pwet = 127u;        /* what punch.c mixes: the depth, on the SMK-37 times the PUNCH pad's
                                                   pressure while it holds the effect (lnp_smk.c) */
#define LNP_PUNCH_WET() (lnp_pwet >= 127u ? 32767u : (uint32_t)lnp_pwet * 258u)
#ifndef LNP_TEXTURE
#define LNP_TEXTURE 0                   /* GLO > TEXTURE out (Jim, 2026-12-04; its host tests set it) */
#endif
/* a THROW's send (fx.c mix_block, thr_rev / thr_dly) one block on: to full while held, else to SPACE's floor, 1928 a
 * block either way */
static inline int32_t lnp_thr(int32_t x, uint32_t held)
{
    int32_t t = held ? 32767 : (int32_t)fx_space * 258;
    return x < t ? (x + 1928 > t ? t : x + 1928) : (x - 1928 < t ? t : x - 1928);
}
