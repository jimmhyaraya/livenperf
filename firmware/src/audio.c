/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* I2S output (ALNK0 -> external codec) and the audio ISR: each half buffer is
 * rendered in blocks of CTL samples by mix_block (fx.c: events -> each synth part
 * -> dist -> level / pan -> sends -> drums -> buses -> master), then scaled to 24-bit stereo. */
/* registers: hal/fm1_audio.h */
#define HALF_WORDS (HALF_FRAMES * 2u)
#define OUT_SHIFT 7               /* Q15 -> 24-bit, -6 dBFS ceiling */

static int32_t abuf[2u * HALF_WORDS] __attribute__((aligned(4)));

/* diagnostics, kept across resets and UBOOT entry: read with `fm1t memr` */
#define DBG_MAGIC 0x44424731u                       /* "DBG1" */
struct felucca_dbg {
    uint32_t magic, halves, max_us, nested;
    volatile uint32_t in_audio;           /* TIMER5 reads it to decide what may nest in the render */
    uint32_t late, timer_irqs, ui_frames;
    uint32_t last_us, cpu_q8, boots;
    uint32_t stage, page, home;           /* where the main loop is (breadcrumbs) */
    uint32_t prev_stage, prev_page, prev_home, prev_rst, prev_frames;   /* as found at boot */
} felucca_dbg __attribute__((section(".noinit")));
static volatile uint32_t audio_halves, audio_max_us;
static volatile uint32_t t5_nested_ticks;              /* TIMER4 ticks TIMER5 spent nested in this ISR (main.c) */
#define SCOPE_N 512u
static int16_t scope_buf[SCOPE_N], scope_bufr[SCOPE_N];   /* left, right (the visualiser): the mix at full level */
static uint32_t scope_w;

/* LIVEnPERF 1.4.2 (Jim on the FM-1, 2026-12-15: every autosave clicked, a live instrument must never): the output's
 * level, so a flash write (felucca.c fl_erase4k_quiet: the audio stops ~50 ms) waits for real silence (an automatic one:
 * project.c AUDIO_OUT_QUIET, the reverb's and the DUST's tails too, not only the voices) or fades the output out first and
 * back in after (audio_duck: a SAVE by hand while a tail still sounds). Quiet: every sample within +-8 of Q15 (~-72 dBFS) */
#define AUDIO_QUIET_Q15 8
#define AUDIO_QUIET_HALVES 52u                  /* ~300 ms of halves under it */
static uint32_t audio_pk;                       /* the half being rendered: its peak (Q15) */
static volatile uint32_t audio_loud_half, audio_pk_last;   /* audio_halves when one went over it; the last half's peak */
static volatile uint8_t audio_duck, audio_ducked;   /* main: 1 = fade out and hold silent, 0 = back; the ISR: silent halves */
/* (LIVEnPERF 2.6.3, QA S261-1) a write begun in silence, the transport stopped (felucca.c audio_duck_out): nothing is
 * rendered until it ends, main: 1 .. 0. A note played meanwhile waits for it, whole: it was heard for a moment, cut by
 * the next erase or by the program's interrupts-off windows, a click */
static volatile uint8_t audio_hold;
static uint32_t audio_unheld;                   /* audio_halves when it was let go (AUDIO_DUCK_TICK) */
/* an automatic write waits for that silence, but never for ever (Auditor B1: TEXTURE ALWAYS, or a drone left on, is
 * never that quiet, and the setlist, SONG/NAME, the settings and the autosave would never be written): one kept waiting
 * AUDIO_QUIET_WAIT goes anyway, faded out and back by audio_duck (the sound pauses ~50 ms, no click). A wait not asked
 * about for 3 s is over (nothing pending any more) */
#define AUDIO_QUIET_WAIT 10000u
/* (2.4, DevOps on the Elite: notes by MIDI touch no control, and a write in a rest took 230 ms of the next one) nor before
 * no voice has sounded for so long, however silent the output is */
#define AUDIO_REST 3000u
static uint32_t audio_qw0, audio_qw_last;
static uint32_t audio_voice_ms;                 /* a voice last seen sounding (audio_voice_look) */
static int audio_quiet(void);                   /* project.c: no voice sounding, the drums' too */
static void audio_voice_look(void)              /* main.c, each turn: (2.4, QA) those who ask look at audio_quiet first, so a
                                                 * wait was not begun again by a note: its 10 s ended between two of them */
{
    if (!audio_quiet())
        audio_voice_ms = fm1_ms;
}
static int audio_out_quiet(void)
{
    uint32_t now = fm1_ms;
    if (audio_hold || audio_halves - audio_unheld < 3u)   /* (2.6.3, QA F263-2: another write due in the same turn: the */
        return 0;                               /* note that waited is heard first, then that one waits its rest) */
    if (audio_halves - audio_loud_half >= AUDIO_QUIET_HALVES) {
        audio_qw0 = 0;
        return now - audio_voice_ms >= AUDIO_REST;
    }
    if (!audio_qw0 || now - audio_qw_last > 3000u)
        audio_qw0 = now | 1u;
    audio_qw_last = now;
    if (!audio_quiet()) {                       /* (2.4, the Auditor's sound pass: someone plays: the 10 s are for what */
        audio_qw0 = now | 1u;                   /* sounds by itself, TEXTURE ALWAYS; they start when the last voice ends) */
        return 0;
    }
    if (now - (audio_qw0 & ~1u) < AUDIO_QUIET_WAIT || now - audio_voice_ms < AUDIO_QUIET_WAIT)   /* (bit 0: a wait on) */
        return 0;
    audio_qw0 = 0;                              /* (the next one waits its own 10 s) */
    return 1;
}
#define AUDIO_OUT_QUIET() audio_out_quiet()
/* (2.6.3, QA S261-1) a sound or a bank chosen over MIDI: someone is about to play it. The write it brings waits
 * AUDIO_REST from here (it came within the second, on the first note) */
#define AUDIO_TOUCHED() ((void)(audio_voice_ms = fm1_ms))
static void audio_gate(int32_t *o)              /* the ISR, a half rendered: its level, then the duck's ramps */
{
    uint32_t i, n = 2u * HALF_FRAMES;
    audio_pk_last = audio_pk;
    if (audio_pk > AUDIO_QUIET_Q15)
        audio_loud_half = audio_halves;
    audio_pk = 0;
    if (audio_duck || LNP_CTL_ON()) {           /* (LIVEnPERF 2.0: the SMK-37 as a controller, silent) */
        if (!audio_ducked)                      /* a half down to nothing (5.8 ms), then silence */
            for (i = 0; i < n; i++)
                o[i] = (o[i] >> 8) * (int32_t)(HALF_FRAMES - (i >> 1));
        else
            for (i = 0; i < n; i++)
                o[i] = 0;
        if (audio_ducked < 255u)
            audio_ducked++;
    } else if (audio_ducked) {                  /* back: a half up from nothing */
        for (i = 0; i < n; i++)
            o[i] = (o[i] >> 8) * (int32_t)(i >> 1);
        audio_ducked = 0;
    }
}

static void audio_block(int32_t *out, uint32_t n)       /* mix (fx.c), then Q15 -> 24 bit */
{
    uint32_t i;
    if (audio_hold)                             /* (LIVEnPERF 2.6.3: a flash write, above) */
        for (i = 0; i < 2u * n; i++)
            out[i] = 0;
    else
        mix_block(out, n);
#if FELUCCA_UAC
    uac_tap(usb_full_now ? usb_out : out, n);           /* the USB audio input: the master output, or at full level */
#endif
    for (i = 0; i < n; i++) {
        if (i & 1u)
        {
            scope_bufr[scope_w & (SCOPE_N - 1u)] = vis_tap[2u * i + 1u];   /* (fx.c: MASTER all the way up) */
            scope_buf[scope_w++ & (SCOPE_N - 1u)] = vis_tap[2u * i];
        }
        {   /* (LIVEnPERF 1.4.2: the level, audio_gate) */
            uint32_t a = (uint32_t)(out[2u * i] < 0 ? -out[2u * i] : out[2u * i]);
            uint32_t b = (uint32_t)(out[2u * i + 1u] < 0 ? -out[2u * i + 1u] : out[2u * i + 1u]);
            a = a > b ? a : b;
            if (a > audio_pk)
                audio_pk = a;
        }
        out[2u * i] <<= OUT_SHIFT;
        out[2u * i + 1u] <<= OUT_SHIFT;
    }
}

/* overload: shed_voice (voice.c) */
static volatile uint8_t shed_req;
static uint8_t shed_over;                      /* bit k: the half k halves ago was over 85 % */

void fm1_alnk0_irq(void)                       /* via isr_alnk0 (hal/fm1_isr.S) */
{
    uint8_t p;
    uint32_t t0;
    felucca_dbg.in_audio = 1;                   /* first: TIMER5 nests from here on (main.c) */
    p = fm1_audio_pending();
    t0 = fm1_ticks();
    t5_nested_ticks = 0;
    fm1_audio_ack_aux(p);
    if (p & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half(), b, us;
        int32_t *o = &abuf[half * HALF_WORDS];
        if (shed_req) {
            shed_req = 0;
            shed_voice();
        }
#if FELUCCA_UAC
        uac_render_start();
        usb_full_now = (uint8_t)(usb_full && uac.feed);  /* menu USB AUDIO = FULL, while the computer records */
#endif
        for (b = 0; b < HALF_FRAMES; b += CTL)
            audio_block(o + 2u * b, CTL);
        audio_gate(o);                                  /* (LIVEnPERF 1.4.2: the level; the duck around a flash write) */
        fm1_audio_ack_half();
        audio_halves++;
#if FELUCCA_CPU1
        cpu1_load_half(HALF_FRAMES * 1000000u / FS);     /* core 1's load and core 0's wait for it (fx.c) */
#endif
        {   /* the deadline sees the render and TIMER5 nested in it (the USB audio stream); the load
             * figures the render alone (after Felucca 1.0) */
            uint32_t all = fm1_ticks() - t0;
            us = (all - t5_nested_ticks) / FM1_TICKS_PER_US;
            shed_over = (uint8_t)(shed_over << 1 | (all / FM1_TICKS_PER_US * 100u > (HALF_FRAMES * 1000000u / FS) * 85u));
        }
        if (us > audio_max_us)
            audio_max_us = us;
        if ((shed_over & 3u) == 3u)
            shed_req = 1;                               /* two in a row */
        song.cpu_q8 = (song.cpu_q8 * 15u + (us * 256u) / (HALF_FRAMES * 1000000u / FS)) / 16u;
        if (fm1_audio_free_half() != half)
            felucca_dbg.late++;                         /* the DMA moved on while we rendered */
        felucca_dbg.halves++;
        felucca_dbg.last_us = us;
        if (us > felucca_dbg.max_us)
            felucca_dbg.max_us = us;
        felucca_dbg.cpu_q8 = song.cpu_q8;
    }
    felucca_dbg.in_audio = 0;
}
extern void isr_alnk0(void);

static void audio_init(void)                   /* hal/fm1_audio.h */
{
    uint32_t i;
    for (i = 0; i < 2u * HALF_WORDS; i++)
        abuf[i] = 0;
    fm1_audio_init(abuf, HALF_WORDS, isr_alnk0, 3);
}
