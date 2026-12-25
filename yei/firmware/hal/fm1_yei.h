/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF Yei Edition on the FM-1: what the panel framework (src/jr106.c) reads from the SMK-37's input HAL
 * (smk_input.h) that the FM-1 has not: sixteen pads, four faders in two banks, K1 as an encoder. The pads and faders come
 * from a control surface instead, over MIDI on channel 16, as an SMK-37 in LIVEnPERF's CONTROL mode sends them:
 *   notes 36..51   the pads, 36 the bottom left one
 *   CC 41..44      the faders on ENV: attack, decay, sustain, release
 *   CC 45..48      the faders on FX: volume, reverb, delay, chorus
 * Written by the audio ISR (seq.c), read by the main loop. Everything else on channel 16 stays MIDI IN's.
 * The volume is the MASTER pot (master.c): smk_master follows it. */
#pragma once
#include <stdint.h>

static volatile uint32_t fm1y_pads;            /* bit p: pad p (0..7 the top row, 8..15 the bottom one) was hit */
static volatile uint8_t fm1y_fader[8];         /* 0..3 ENV, 4..7 FX: the last value */
static volatile uint32_t fm1y_fnew;            /* bit i: fader i moved */
static int32_t smk_master = 724;               /* 0..1023 */
static uint8_t smk_fbank, smk_fbank_new;
/* jr_poll's (the SMK's pads and TAP presses: none here, jr_fm1.c presses them) */
static volatile uint8_t smk_pad_jr, smk_k1_jr, smk_pad_tap, smk_tap_n;
static volatile uint16_t smk_pad_hits, smk_pad_fn;
static volatile uint32_t smk_tap_ms[4];
#define SMK_BTN_KNOB_BANK 0u                    /* (no such button: its LED is never written, jr106.c) */

/* a channel message of MIDI IN: 1 = the surface's, taken */
static int fm1y_midi(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
    if (ch != 15u)
        return 0;
    if ((st == 0x90u || st == 0x80u) && d1 >= 36u && d1 < 52u) {
        if (st == 0x90u && d2)
            fm1y_pads |= 1u << (d1 < 44u ? d1 - 36u + 8u : d1 - 44u);
        return 1;
    }
    if (st == 0xB0u && d1 >= 41u && d1 < 49u) {
        fm1y_fader[d1 - 41u] = (uint8_t)d2;
        fm1y_fnew |= 1u << (d1 - 41u);
        return 1;
    }
    return 0;
}
