#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF 2.6.3 (QA S261-1): a note played while an automatic write runs, the transport stopped. audio.c's gate and
# block and felucca.c's audio_duck_out, taken as they are written, under a model of the rest: the DMA's two halves (it
# loops them while the interrupts are off), a sector's erase (45 ms, interrupts off), 16 pages programmed (0.9 ms each,
# off), two records one after the other, as a bank with its USER; and all that can be due after one rest (QA F263-2:
# the autosave, the settings with a song, the setlist, a bank's name: five records), each asking audio_out_quiet. The note's samples count themselves, so what comes out
# says it: whole and in order from its first sample, or cut. With the sequencer running nothing is held.
set -e
cd "$(dirname "$0")/.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
{
    cat <<'C'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define FELUCCA_UAC 0
#define FELUCCA_LNP 1
#define FM1_TICKS_PER_US 24u
#define CTL 32u
#define HALF_FRAMES 256u
#define OUT_SHIFT 8
#define SCOPE_N 512u
#define LNP_CTL_ON() 0
static uint32_t fm1_ms, ci_on, transport_req, scope_w;
static struct { uint32_t playing; } song;
static volatile uint32_t audio_halves;
static int16_t scope_buf[SCOPE_N], scope_bufr[SCOPE_N], vis_tap[2u * CTL];
static int voices;
static int audio_quiet(void) { return !voices; }
/* the voice: its sample n is 1000 + n % 20000, from the note's first render on */
static uint32_t v_n, v_on;
static void mix_block(int32_t *o, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++, v_n += v_on)
        o[2u * i] = o[2u * i + 1u] = v_on ? 1000 + (int32_t)(v_n % 20000u) : 0;
}
static void fm1_wdt_feed(void);
static uint32_t fm1_ticks(void);
static uint32_t irq_save(void);
static void irq_restore(uint32_t f);
C
    sed -n '/^#define AUDIO_QUIET_Q15/,/^#define AUDIO_QUIET_HALVES/p; /^static uint32_t audio_pk;/,/^static volatile uint32_t audio_loud_half/p' firmware/src/audio.c
    echo 'static volatile uint8_t audio_duck, audio_ducked;'
    echo 'static volatile uint8_t audio_hold;'
    sed -n '/^static uint32_t audio_unheld;/p; /^#define AUDIO_QUIET_WAIT/p; /^#define AUDIO_REST/p; /^static uint32_t audio_qw0/p; /^static uint32_t audio_voice_ms/p; /^static int audio_out_quiet/,/^}/p' firmware/src/audio.c
    sed -n '/^static void audio_gate(/,/^}/p; /^static void audio_block(/,/^}/p' firmware/src/audio.c
    sed -n '/^static uint32_t audio_duck_ms;/,/^static void audio_silence/{/^static void audio_silence/!p;}' firmware/src/felucca.c
    cat <<'C'
/* the machine: time in samples (44.1 kHz) */
static int32_t abuf[4u * HALF_FRAMES], out[400000];
static uint32_t now, on = 1, pend, dma;
static void isr(void)
{
    uint32_t b, h = dma ^ 1u;
    int32_t *o = &abuf[h * 2u * HALF_FRAMES];
    for (b = 0; b < HALF_FRAMES; b += CTL)
        audio_block(o + 2u * b, CTL);
    audio_gate(o);
    audio_halves++;
}
static uint32_t note_at;
static void adv(uint32_t n)
{
    while (n--) {
        out[now] = abuf[(dma * HALF_FRAMES + now % HALF_FRAMES) * 2u];
        now++;
        fm1_ms = now * 10u / 441u;
        if (now % HALF_FRAMES == 0u)
            dma ^= 1u, pend = 1;
        if (pend && on)
            pend = 0, isr();
        if (now == note_at)
            v_on = 1, v_n = 0, voices = 1;       /* (USB's note: the voice starts at the next render) */
    }
}
static void fm1_wdt_feed(void) { adv(1); }
static uint32_t fm1_ticks(void) { return (uint32_t)((uint64_t)now * 24000000u / 44100u); }
static uint32_t irq_save(void) { uint32_t f = on; on = 0; return f; }
static void irq_restore(uint32_t f) { on = f; if (on && pend) pend = 0, isr(); }
static void record(void)                         /* felucca.c fl_erase4k_quiet, st_prog */
{
    uint32_t i, f;
    audio_duck_out();
    f = irq_save();
    memset(abuf, 0, sizeof abuf);
    adv(1985);                                   /* 45 ms */
    irq_restore(f);
    audio_duck_ms = fm1_ms;
    for (i = 0; i < 16u; i++) {
        adv(20);
        f = irq_save(), adv(40), irq_restore(f);
        audio_duck_ms = fm1_ms;
    }
}
static int fails, all;                           /* all: the five records, not the two */
/* a note `at` samples after the write begins: 0 whole, else what is wrong; *late: samples from the note to its sound */
static int run(uint32_t at, uint32_t playing, uint32_t *late)
{
    uint32_t t0, i, first, end;
    now = 0, on = 1, pend = 0, dma = 0, v_on = v_n = 0, voices = 0;
    audio_halves = audio_pk = audio_pk_last = audio_loud_half = 0, audio_duck = audio_ducked = audio_hold = 0;
    audio_unheld = audio_qw0 = audio_qw_last = audio_voice_ms = 0;
    memset(abuf, 0, sizeof abuf);
    song.playing = playing;
    note_at = 0;
    adv(all ? 140000 : 9000);                   /* (3 s of rest) */
    t0 = now, note_at = t0 + at + 1u;
    if (!all)
        record(), record();
    for (i = 0; i < 12u; i++) {
        static uint8_t due;                      /* what is not written yet, a bit each */
        if (!i)
            due = all ? 15u : 0u;
        if (voices && v_n)
            audio_voice_ms = fm1_ms;             /* (audio_voice_look) */
        if ((due & 1u) && audio_out_quiet())
            due &= ~1u, record();
        if ((due & 2u) && audio_out_quiet())
            due &= ~2u, record(), record();
        AUDIO_DUCK_TICK();                       /* lnp_poll, each turn */
        if ((due & 4u) && audio_out_quiet())
            due &= ~4u, record();
        if ((due & 8u) && audio_out_quiet())
            due &= ~8u, record();
        adv(700);
    }
    end = now;
    for (first = t0; first < end && !out[first]; first++)
        ;
    *late = first - note_at;
    if (first == end)
        return 1;
    for (i = first; i < end; i++)
        if (out[i] >> OUT_SHIFT != 1000 + (int32_t)(i - first))
            return 2;
    return 0;
}
int main(void)
{
    uint32_t at, bad = 0, n = 0, late, most = 0, len, w;
    run(0, 0, &late);
  for (all = 0; all < 2; all++) {
    bad = n = most = 0;
    len = 2u * (1985u + 16u * 60u);             /* (the longest together) */
    for (at = 0; at < (all ? 5u * len / 2u : len) + 2000u; at += 13u, n++) {
        int r = run(at, 0, &late);
        bad += r != 0;
        if (r && bad < 4u)
            printf("  a note %u.%u ms into the write: %s\n", at * 10u / 441u, at * 100u / 441u % 10u, r == 1 ? "never heard" : "cut");
        if (!r && late > most)
            most = late;
    }
    printf("hold: %u notes over %s (%u ms the longest): %u cut, the latest %u ms after its key %s\n", n, all ? "all that can be due" : "two records' write",
           len * 10u / 441u, bad,
           most * 10u / 441u, bad ? "FAIL" : "ok");
    fails += bad != 0;
    w = most * 10u / 441u > len * 10u / 441u + 40u;
    printf("hold: none later than the write and a turn of the main loop %s\n", w ? "FAIL" : "ok"), fails += w;
  }
  all = 0;
    run(100, 1, &late);
    printf("hold: the sequencer running: nothing held %s\n", audio_hold ? "FAIL" : "ok"), fails += audio_hold != 0;
    return fails != 0;
}
C
} > "$d/t.c"
${CC:-cc} -O1 -w -o "$d/t" "$d/t.c"
"$d/t"
