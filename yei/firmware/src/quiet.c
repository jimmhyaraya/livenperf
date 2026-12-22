/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei 0.6: flash writes and the sound. A sector erase stops the interrupts, so the audio, for 17..45 ms: in the middle
 * of a sound that is a hole between two clicks. So every write waits for real silence (snd_quiet: no voice, no arpeggio,
 * the output under -72 dBFS for 300 ms, the effects' tails included), what was saved being in RAM meanwhile:
 *   - settings (MENU, MIDI LEARN), the autosave, the store's erases ahead of time: as long as it takes (st_soft: the
 *     erase itself refuses when a note came in between);
 *   - a save the player asked for (upreset.c sv_*, st_defer): who plays on gets it after SV_WAIT_MS, under a duck
 *     (snd_hush: the output down in 7 ms, the write, up again in 10 ms); the web editor's writes too (editor.c ed_wait).
 * Any other write that finds sound ducks as well: never a hard cut. Included by seq.c (its state, the voices); the audio
 * ISR calls snd_block (audio.c audio_block). */
#define SND_QUIET_MS 300u
#define SND_FLOOR 8u            /* a power of two: |out| under it, Q15 (-72 dBFS) */
#define HUSH_DN 102             /* the duck's gain a sample, Q15: 32768 / 102 = 321 samples, 7.3 ms down */
#define HUSH_UP 73              /* .. 449 samples, 10.2 ms up */
#define HUSH_ZERO (2u * HALF_FRAMES / CTL)   /* blocks at 0 until both halves of the DMA's buffer have played out */
#define ST_ELATER (-20)         /* st_erase: st_soft and a sound came in; nothing written */
#define UP_LATER 4              /* upreset.c up_put, yei_store_*: in RAM, written once it is quiet */
#define YEI_LATER 4

static volatile uint32_t snd_ms;               /* fm1_ms when the output was last over SND_FLOOR (0: never) */
static volatile uint8_t snd_run;               /* the audio ISR runs (snd_block called) */
static volatile uint8_t hush_req, hush_zero;   /* main: the output down; ISR: blocks at 0 since */
static int32_t hush_g = 32768;                 /* (ISR) the duck's gain */
static uint8_t st_soft, st_defer;              /* main: an automatic write: never over a sound; the panel's saves may wait */

static void snd_block(int32_t *out, uint32_t n)   /* the audio ISR: the master output of a block, before USB and the DAC */
{
    uint32_t i, m = 0;
    for (i = 0; i < 2u * n; i++)
        m |= (uint32_t)(out[i] ^ (out[i] >> 31));
    if (m >= SND_FLOOR)
        snd_ms = fm1_ms;
    snd_run = 1;
    if (!hush_req && hush_g == 32768)
        return;
    if (hush_zero < 255u)
        hush_zero++;
    if (hush_g)
        hush_zero = 0;
    for (i = 0; i < n; i++) {
        hush_g = clamp(hush_g + (hush_req ? -HUSH_DN : HUSH_UP), 0, 32768);
        out[2u * i] = (out[2u * i] * hush_g) >> 15;           /* (|out| <= 32767: the soft clip) */
        out[2u * i + 1u] = (out[2u * i + 1u] * hush_g) >> 15;
    }
}

static int snd_voices(uint32_t held)            /* a voice (held: its note still down) or an arpeggio, HOLD's between two */
{                                               /* notes too */
    uint32_t p, i;
    for (p = 0; p < NPART; p++) {
        const track_t *t = &trk[p];
        if (t->arp_note || (t->p[P_AMODE] && t->nheld))
            return 1;
        for (i = 0; i < NVOICE; i++)
            if (t->v[i].active && (!held || t->v[i].gate))
                return 1;
    }
    return 0;
}
static int snd_since(uint32_t ms)               /* no voice, and the output under SND_FLOOR for ms */
{
    uint32_t s = snd_ms;                        /* (before fm1_ms: the ISR moves both) */
    return !snd_voices(0) && (!s || fm1_ms - s >= ms);
}
static int snd_quiet(void) { return snd_since(SND_QUIET_MS); }
/* (0.6.1) an erase nobody asked for: 3 s. A note that comes in while a sector is erased is late or cut (measured on the
 * SMK-37 Elite with LIVEnPERF 2.4, up to 0.3 s over USB; none in rests of up to 2.7 s) */
#define SND_REST_MS 3000u
static int snd_rest(void) { return snd_since(SND_REST_MS); }
