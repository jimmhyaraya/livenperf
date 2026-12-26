/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.7: an engine's own values (P_X0 .. 23) packed in a USER record, for the engines with more of them than
 * the record has bytes to spare. ONE table, read by the firmware (upreset.c) and by the editor: nobody copies it.
 *
 * The record (upreset.c up_crec_t, 90 B) has no bytes of its own for them: they go in the places of the 15 values a
 * sound never brings, in this order (LNP_XPK_AT): ROOT SCALE QUANT SLEN SDIV SSWING SGATE CHORD TFLT STRUM VLEAD MUTE
 * LEVEL PAN FTYPE: 120 bits, the first value's lowest bit in the lowest bit of the first place, on from there with no
 * gaps; the bits past the last value are 0.
 * A packed record has bit 0x40 of its kind byte (UP_KIND_PK) with 2.6's 0x80 (UP_KIND_X). Without 0x40 the record is
 * 2.6's: P_X0 .. 11 a byte each in the first 12 places (and for the engines with engine_t.xat, P_X12 .. in theirs),
 * the rest at their defaults: it loads as it did. 2.6 does not show a packed record (its kind is unknown to it).
 * Each value is kept as (value - min) in its bits; read back, it is clamped to its range (engine_t.xedit): a damaged
 * record gives values in range, never others. A value not listed is not stored: it reads at its default.
 *
 * A line with LNP_XPK_OVER(y) for its min: a value that goes past its 127 in another, P_X<y> (which counts only over a
 * 127): the bits hold the two as one number, value + what y adds; read back, the value is 127 at most and y the rest.
 * y has no line of its own.
 *
 * XPK(x, bits, min): P_X<x>; the lines of an engine in the order they are packed. To add a value: a line at the END (a
 * record stored before has 0 there: min, so make min what a sound of before has, or 0 mean it). */
#define LNP_XPK_BITS 120
#define LNP_XPK_OVER(y) (-128 + (y))    /* (a min under -100: no value has one) */
#define LNP_XPK_ISOVER(min) ((min) < -100)

/* J-PRO (engine 13, eng_polymod.c): 119 bits, 1 free. The last line's two: the original's laws (the pulse that closes
 * with them) and the RELEASE switch's place. P_X2 .. 7 are 0 in a 2.6 record: 0 is "as before" in each */
#define LNP_XPK_PRO(XPK) \
    XPK(0, 7, -64)  /* PW A */                  XPK(1, 2, 0)   /* the filter's KEYBOARD: OFF 1/2 1/1 */ \
    XPK(8, 8, LNP_XPK_OVER(18))                 /* the filter envelope's ATTACK, with P_X18's steps past 127: 0..154 */ \
    XPK(9, 7, 0) XPK(10, 7, 0) XPK(11, 7, 0)    /* .. its D S R */ \
    XPK(2, 7, 0)    /* NOISE */ \
    XPK(3, 7, 0)    /* waves: bit 0 A's other, 1..3 B's, 4 PW B with A, 5 6 the LFO not on A, B */ \
    XPK(4, 7, 0)    /* PW B (0, 64: the square) */ \
    XPK(5, 6, 0)    /* POLY MOD's destinations: bit 0 FREQ A, 1 PW A, 2 FILTER, 3 none, 4 5 (0: the routes of before) */ \
    XPK(6, 7, 0)    /* POLY MOD from B */ \
    XPK(7, 7, 0)    /* B's FINE */ \
    XPK(12, 7, 0)   /* A turned down in the mixer, 127 - its level (0 in a sound of before: A full) */ \
    XPK(13, 7, 0)   /* A above the key, semitones 0..48; bit 6 B's KEYBOARD the other way */ \
    XPK(14, 6, 0)   /* the LFO's shapes (0: the sound's LFO as before) */ \
    XPK(15, 7, 0)   /* WHEEL-MOD's SOURCE MIX, noise 0..100 */ \
    XPK(16, 4, 0)   /* WHEEL-MOD: 0 the wheel a vibrato (before); 8 + bit 0 FREQ, 1 PW, 2 FILTER */ \
    XPK(17, 7, 0)   /* CUTOFF's steps past its value: 1..40 over a 127, 41..80 under a 0 (40 - them) */ \
    XPK(19, 2, 0)   /* (after 2.7) bit 0: the original's laws (eng_polymod.c LNP_PRO_ORIG); bit 1 kept for the RELEASE switch */

/* J-CZ1 (engine 2, eng_phase.c): 112 bits, 8 free. P_X4 0: a sound of before, by its own values; 2: a complete tone, whose
 * P_X6 names its envelopes: 1..40 the factory's (lnp_cz_book.h), 41.. one of the store's (lnp_czt.c). (P_X4 .. 6 were not
 * stored before: a 2.6 record has them at 0) */
#define LNP_XPK_CZ1(XPK) \
    XPK(0, 4, 0)    /* line 2's WAVE | FIRST */ XPK(1, 6, 0) /* its PITCH */ XPK(2, 7, 0) /* its LEVEL */ \
    XPK(3, 4, 0)    /* line 2's TRK | DCW 1 KEY */ \
    XPK(4, 2, 0)    /* 0, 2: a complete tone */ XPK(5, 1, 0) /* the vibrato's DEPTH is odd */ XPK(6, 7, 0) /* TREF */ \
    XPK(8, 7, 0) XPK(9, 7, 0) XPK(10, 7, 0) XPK(11, 7, 0)   /* DCW's A D S R | SECOND 2, LINE SELECT, OCT, NOTE */ \
    XPK(12, 7, 0)   /* ENV=VOL | DETUNE - */ \
    XPK(13, 7, 0) XPK(14, 7, 0) XPK(15, 7, 0) XPK(16, 7, 0)   /* L1 DCW, L1 LVL, L2 DCW, L2 FADE */ \
    XPK(17, 4, 0)   /* VOL KEY | DCA 1 KEY */ \
    XPK(18, 7, 0) XPK(19, 7, 0)   /* PIT TIM, PIT ENV | DCW 2 KEY, DCA 2 KEY */

/* an engine's list as engine_t.xpk wants it: {x, bits, min} each, then -1 */
#define LNP_XPK_ROW(x, bits, min) x, bits, min,
#define LNP_XPK_SUM(x, bits, min) + bits
