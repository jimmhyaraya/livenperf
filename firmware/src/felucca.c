/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* SLOOP (based on FELUCCA): one compilation unit (the HAL is header-only). Order matters. */
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#if BOARD_SMK37
#include "smk_input.h"           /* SMK-37 Pro (Snoop37): keys with velocity, buttons, knobs, LEDs, pads, faders, wheels,
                                  * battery; the FM-1's input API */
#else
#include "fm1_input.h"
#endif
#include "fm1_timer.h"
#include "fm1_audio.h"
#if !BOARD_SMK37
#include "fm1_adc.h"
#endif
#include "fm1_lcd_hw.h"
#include "fm1_cpu1.h"      /* the second core (X0X): started in main.c, used by the render later */
#include "felucca_tables.h"

#include "libc.c"
#if BOARD_SMK37
#include "smk_padlight.h"        /* SMK-37: the pads' brightness, every pad colour through it (lcd.c padled_set) */
#endif
#include "lcd.c"
#ifndef LNP_TEST
#define LNP_TEST 0               /* LIVEnPERF: 1 the hardware tests' build (tools/build.py LNP_TEST=1, never a release) */
#endif
#if LNP_TEST
#include "lnp_test.h"            /* (the screen's hash on lcd_*, the watchdog for TEST sub 8) */
#endif
#include "gfx.c"
#include "core.h"
#include "cpu1.h"           /* the second core's job API (defined in cpu1.c; the host tests have their own) */
#include "engines.c"
#include "drums.c"
#include "params.c"
#include "voice.c"
#include "slicer.c"          /* per-track SLICER insert, used by fx.c */
#include "fx.c"
#ifndef FELUCCA_OTA
#define FELUCCA_OTA 1            /* M-UPGRADE update entry; needs FELUCCA_FLASH */
#endif
#ifndef FELUCCA_OTA_DRYRUN
#define FELUCCA_OTA_DRYRUN 0     /* 1 = stage, ask "success", then undo: no record, no reset */
#endif
#ifndef FELUCCA_CPU1
#define FELUCCA_CPU1 1          /* the second core (cpu1.c); 0: one core, as SLOOP 2.5 */
#endif
#ifndef FELUCCA_ID
#if BOARD_SMK37
#define FELUCCA_ID SMK_MODEL "_900"   /* package identity (build.py: the .fwsc marker string) */
#else
#define FELUCCA_ID "FM-1_900"    /* package identity (build.py: the .fwsc marker string) */
#endif
#endif
#ifndef FELUCCA_CDC
#define FELUCCA_CDC 0            /* USB CDC-ACM serial console, a developer's tool (menu USB SERIAL). 2.7: out of the FM-1
                                  * build (its 6-8 KB: the flash is full); FELUCCA_CDC=1 builds it back */
#endif
#ifndef FELUCCA_UAC                      /* (before usb.c: it defaults to 0) */
#define FELUCCA_UAC 1            /* USB audio input: the master output, 16-bit stereo 44.1 kHz (usb.c, after Felucca 1.0) */
#endif
#if LNP_TEST && !BOARD_SMK37 && !defined(FELUCCA_UAC_48K)   /* (LIVEnPERF 1.0.1, Jim 2026-12-10: the FM-1's -test fits */
#define FELUCCA_UAC_48K 0        /* again: its USB audio at 44.1 kHz only, as tools/hil records it; the release keeps 48) */
#endif
#ifndef FELUCCA_UAC_TONE
#define FELUCCA_UAC_TONE 0       /* bench: the USB input sends test triangles instead of the music */
#endif
#if BOARD_SMK37
#include "smk_uart_tx.h"
#include "smk_midi_out.h"        /* SMK-37: TRS MIDI OUT (UART1 TX, PC7), fed by usb.c midi_out_event (Snoop37) */
#endif
#include "usb.c"
#ifndef FELUCCA_UART
#if BOARD_SMK37
#define FELUCCA_UART 0           /* SMK-37 Pro: the jack is MIDI OUT, there is no MIDI IN; PH8 is a key-matrix row there
                                  * and must never become UART RX (Snoop37) */
#else
#define FELUCCA_UART 1           /* TRS MIDI IN on UART1 (3.5 mm jack) */
#endif
#endif
#if BOARD_SMK37 && FELUCCA_UART
#error "BOARD_SMK37: midi_uart.c is the FM-1 MIDI IN driver (RX on PH8, a key-matrix row on the SMK)"
#endif
#if FELUCCA_UART
#include "midi_uart.c"
#endif
#define FELUCCA_ARRANGER 1
#include "arranger.c"
#if BOARD_SMK37
#include "smk_vel.h"             /* SMK-37: key and pad velocity (read by seq.c) */
#include "smk_wheel.h"           /* SMK-37: the wheels (main.c smk_wheels, voice.c) */
#endif
#include "lnp_vel.h"             /* LIVEnPERF 1.1: GLO > VELO, the keys' and MIDI's velocity (read by seq.c) */
#include "seq.c"
#include "audio.c"
#include "cpu1.c"           /* the second core: boot, self-test, state (ABOUT, console) */
#include "panel.c"
#include "ui.c"
#include "ui_song.c"
#include "ui_studio.c"
#include "icons.c"           /* parameter icons (FELUCCA_ICONS), used by ui_draw.c */
#include "ui_draw.c"
#include "ui_vis.c"           /* the full-screen visualiser (HOME on HOME, 2.4) */
#include "ui_layers.c"       /* hold a function button: what the keys and knobs do (TE style) */
#include "ui_menu.c"
#include "ui_input.c"
#ifndef FELUCCA_FLASH
#define FELUCCA_FLASH 1          /* flash driver + storage.c */
#endif
#if FELUCCA_OTA && !FELUCCA_FLASH
#error "FELUCCA_OTA needs FELUCCA_FLASH"
#endif
#if FELUCCA_FLASH
/* LIVEnPERF 1.4.2 (Jim: the lights blinked at every save): the LEDs are multiplexed from the 10 kHz tick (fm1_input_tick,
 * one column or one step each 100 us); an erase stops the interrupts ~50 ms, so one column or one group stayed lit and
 * the rest went dark. The scan goes on from the flash's wait loop (fm1_flash_wait.h FL_WAIT_IDLE), the same steps
 * without the keys: inlined into the RAM code, so registers and RAM only (no call, no table in the flash: build.py
 * checks .ram_text for calls). The tick takes over where it left off */
static uint8_t fl_leds_ready;                       /* main.c, after fm1_input_init: the erases of before (persist_boot,
                                                     * ota_boot_cleanup) leave the LEDs alone (Auditor M2) */
#if BOARD_SMK37
FM1_INLINE void fl_leds_keep(void)
{
    static uint32_t t, w;
    uint32_t col, next, now = FM1_T4_CNT;
    if (!fl_leds_ready || now - t < 100u * FM1_TICKS_PER_US)
        return;
    t = now;
    col = smk_col;
    if (col == 0u)
        smk__common(smk_grp);
    smk__latch();                                   /* the word shifted the step before */
    next = (col + 1u) & 15u;
    smk_col = (uint8_t)next;
    if (next == 0u)
        smk_grp = (uint8_t)(smk_grp ^ 1u);          /* (smk__leds' turn, the words as they were) */
    w = SMK_COLW(next) & (next < smk_glow ? smk_ledg[smk_grp] : next < smk_mid ? smk_ledm[smk_grp] : smk_ledw[smk_grp]) &
        smk_muxw;
    SMK_SPI2_CON |= 0x4000u;
    SMK_SPI2_ADR = (uint32_t)(uintptr_t)&w;
    SMK_SPI2_CNT = 4u;
}
#else
FM1_INLINE void fl_led_lines(uint32_t m)            /* fm1__led_lines without its tables: bits 1..4 = PA9 PA10 PH6 PH9 */
{
    uint32_t a = FM1_PR(FM1_PA, FM1_OUT) & ~(3u << 9), h = FM1_PR(FM1_PH, FM1_OUT) & ~(1u << 6 | 1u << 9);
    FM1_PR(FM1_PA, FM1_OUT) = a | (m >> 1 & 1u) << 9 | (m >> 2 & 1u) << 10;
    FM1_PR(FM1_PH, FM1_OUT) = h | (m >> 3 & 1u) << 6 | (m >> 4 & 1u) << 9;
}
FM1_INLINE void fl_leds_keep(void)
{
    static uint32_t t;
    uint32_t p, n, w, i, lit, dim, now = FM1_T4_CNT;
    if (!fl_leds_ready || now - t < 100u * FM1_TICKS_PER_US)
        return;
    t = now;
    p = fm1__tick_col;
    n = p + 1u == FM1_NCOL ? 0u : p + 1u;
    w = 0xFFFFu ^ (1u << n) ^ (n < 2u ? 1u << (11u + n) : 0u);
    fl_led_lines(0);
    for (i = 0; i < 16u; i++) {                     /* fm1__sr_word: PA4 data, PA3 clock, PA1 latch */
        if (w & (0x8000u >> i))
            FM1_PR(FM1_PA, FM1_OUT) |= 1u << 4;
        else
            FM1_PR(FM1_PA, FM1_OUT) &= ~(1u << 4);
        FM1_PR(FM1_PA, FM1_OUT) |= 1u << 3;
        FM1_PR(FM1_PA, FM1_OUT) &= ~(1u << 3);
    }
    FM1_PR(FM1_PA, FM1_OUT) |= 1u << 1;
    FM1_PR(FM1_PA, FM1_OUT) &= ~(1u << 1);
    lit = fm1_led[n];
    dim = (fm1_led_dim[n] | (fm1_led_bg_ns ? fm1_led_bg[n] : 0u)) & ~lit;
    if (dim) {                                      /* the glow and the backlight: one short pulse (FM1_GLOW_NS) */
        fl_led_lines(lit | dim);
        while (FM1_T4_CNT - now < FM1__NS_T(FM1_GLOW_NS))
            ;
    }
    fl_led_lines(lit);
    fm1__tick_col = (uint8_t)n;
}
#endif
#define FL_WAIT_IDLE() fl_leds_keep()
#include "fm1_flash.h"
static uint8_t flash_ok;                 /* JEDEC id matched at boot (persist_boot) */
static int st_read(uint32_t off, void *dst, uint32_t n)   /* 256-byte IRQ-off windows: audio keeps up */
{
    uint8_t *d = dst;
    while (n) {
        uint32_t k = n > 256u ? 256u : n, f = irq_save();
        int rc = FL_FAR(fl_read_ram)(off, d, k);
        irq_restore(f);
        if (rc)
            return rc;
        off += k;
        d += k;
        n -= k;
    }
    return 0;
}
/* LIVEnPERF 1.4.2 (Jim: every save clicked): an erase stops the audio ~50 ms (the code runs from the flash). An automatic
 * write waits for the output's silence (project.c AUDIO_OUT_QUIET); any other, a SAVE by hand while a tail sounds: the
 * output faded out first (audio.c audio_gate, one half: 5.8 ms), kept silent through the writes, and faded back in
 * ~40 ms after the last one (AUDIO_DUCK_TICK, lnp_poll). A step of the output is a click; a fade is not */
static uint32_t audio_duck_ms;
static void audio_duck_out(void)
{
    uint32_t t0 = fm1_ticks();
    audio_duck_ms = fm1_ms;
    if (!audio_duck && audio_pk_last <= AUDIO_QUIET_Q15 && audio_pk <= AUDIO_QUIET_Q15)
        return;                                 /* silent already (and at power-on: no halves yet) */
    audio_duck = 1;
    while (audio_ducked < 3u && fm1_ticks() - t0 < 30000u * FM1_TICKS_PER_US)   /* the ramp half played (two halves */
        fm1_wdt_feed();                         /* later; an ISR not running: 30 ms at most) */
}
#define AUDIO_DUCK_TICK() do { if (audio_duck && fm1_ms - audio_duck_ms > 40u) audio_duck = 0; } while (0)
static void audio_silence(void)                 /* IRQs off: the DMA would loop stale audio (buzz) */
{
    uint32_t i;
    for (i = 0; i < sizeof abuf / sizeof abuf[0]; i++)
        abuf[i] = 0;
}
/* a sector erase with the audio silenced inside the same interrupts-off window (silenced before it, the
 * audio interrupt could render a fresh half that the DMA then loops for the whole erase: a buzz) */
#if BOARD_SMK37
static void st_stock_touch(uint32_t off);        /* storage.c: the stock mapping's end marker, before USRFLASH */
#endif
static int fl_erase4k_quiet(uint32_t off, uint32_t *took)
{
#if BOARD_SMK37
    uint32_t f;
    int rc;
    st_stock_touch(off);                         /* (an erase in the stock USRFLASH: its marker goes first) */
    audio_duck_out();                            /* (LIVEnPERF 1.4.2) */
    f = irq_save();
#else
    uint32_t f;
    int rc;
    audio_duck_out();                            /* (LIVEnPERF 1.4.2: faded out, unless silent) */
    f = irq_save();
#endif
    audio_silence();
    rc = FL_FAR(fl_erase4k_ram)(off, took);
    irq_restore(f);
    audio_duck_ms = fm1_ms;                      /* (LIVEnPERF 1.4.2: the duck from the erase's end) */
    return rc;
}
/* LIVEnPERF (Auditor F3): an erase or a program that ended late (FL_ERR_LATE_READY, hal/fm1_flash_wait.h: the part did
 * finish, a slow one) counts as done; storage.c reads the whole record back after a save, so a write that did not
 * take is still caught */
static int st_erase(uint32_t off)
{
    uint32_t took;
    int rc;
#if BOARD_SMK37
    if (!FL_STORE_OK(off, 0x1000u) && !FL_STOCKTAG_OK(off, 0x1000u))
#else
    if (!FL_STORE_OK(off, 0x1000u))
#endif
        return -8;
    rc = fl_erase4k_quiet(off, &took);
    return rc == FL_ERR_LATE_READY ? 0 : rc;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    int rc;
    if (!FL_STORE_OK(off, n))
        return -8;
    rc = fl_write(off, src, n);
    audio_duck_ms = fm1_ms;                      /* (LIVEnPERF 1.4.2: a duck lasts to the last write) */
    return rc == FL_ERR_LATE_READY ? 0 : rc;
}
#define ST_XIP_PTR(off) fm1_xip_ptr(off)   /* sloop-lab: storage.c st_xip, an object read where it is (fm1_xip.h) */
#include "storage.c"
#if LNP_TEST                     /* (LIVEnPERF: every flash write counted and capped while TEST is on, lnp_test.c) */
static int lnp_t_st_save(uint32_t obj, const void *p, uint32_t n);
#define st_save(o, p, n) lnp_t_st_save(o, p, n)
#endif
#endif
#include "upreset.c"          /* user presets (read in the XIP window; the host test keeps a RAM mirror) */
#include "project.c"
#define LNP_HW 1                 /* (lnp_stats.c: the unit's own counters, in STATS) */
#include "lnp.c"               /* LIVEnPERF: its own layer (lnp.c lists its files) */
#if FELUCCA_OTA
static uint8_t recovery_active;
#if BOARD_SMK37
#define OTA_IDENTITY (recovery_active ? SMK_MODEL "_000" : FELUCCA_ID)
#else
#define OTA_IDENTITY (recovery_active ? "FM-1_000" : FELUCCA_ID)
#endif
/* 2.7 beta: the update (ota.c) keeps its own buffers, as in 2.6: the update path never shares RAM */
#include "ota.c"
static void recovery_poll(void);
static uint32_t ota_now_ms(void) { return fm1_ms; }
static void ota_idle(void)
{
    fm1_wdt_feed();
    if (recovery_active) recovery_poll();
}
static int ota_in_area(uint32_t off, uint32_t n) { return FL_IN(off, n, OTA_AREA, OTA_AREA + OTA_AREA_LEN); }
static int ota_erase(uint32_t off)
{
    uint32_t took;
    if (!ota_in_area(off, 0x1000u) || (off & 0xFFFu))
        return -8;
    return fl_erase4k_quiet(off, &took);
}
static int ota_prog(uint32_t off, const void *p, uint32_t n)
{
    if (!ota_in_area(off, n))
        return -8;
    return fl_write(off, p, n);
}
static int ota_fread(uint32_t off, void *p, uint32_t n) { return st_read(off, p, n); }
static void ota_show(uint32_t step, int32_t code)
{
    static const char *const STEP[] = {"", "PACKAGE", "CHECK HEAD", "LOADER", "CONFIRM", "RESTART"};
    char b[24];
    if (recovery_active) return;             /* keep polled USB alive during OTA */
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 92, 240, &FONT_S, "UPDATE", C_WHITE, 1);
    if (step < 9u) {
        draw_text_box(0, 124, 240, &FONT_S, STEP[step < 6u ? step : 0], C_HI, 1);
        return;
    }
    if (code == 1)
        str_cpy(b, "DRY RUN OK", sizeof b);
    else {
        uint32_t k = 0, v = (uint32_t)-code;
        str_cpy(b, "FAILED  -", sizeof b);
        while (b[k])
            k++;
        if (v >= 10u)
            b[k++] = (char)('0' + v / 10u);
        b[k++] = (char)('0' + v % 10u);
        b[k] = 0;
    }
    draw_text_box(0, 124, 240, &FONT_S, b, C_HI, 1);
    fm1_delay_ms(1500);
}
static void ota_commit(const uint8_t *parm)
{
    bootguard_clear(&bootguard);                        /* intentional update reset */
    usb_detach();
    fm1_delay_ms(30);
    fm1_enter_update(parm);                             /* record into RAM, core reset (fm1_sys.h) */
}
#endif
#if FELUCCA_OTA
#include "editor.c"          /* web editor SysEx (needs the OTA SysEx plumbing) */
#endif
#if FELUCCA_CDC
#include "console.c"
#endif
#if FELUCCA_OTA
#include "recovery.c"        /* early, polled USB updater; no synth or settings */
#endif
#include "splash.c"          /* SLOOP boot logo (build/gen/sloop_logo.h) */
#include "main.c"
