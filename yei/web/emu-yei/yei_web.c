/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF Yei Edition in the browser: the firmware's sources, as src/felucca.c builds them for the SMK-37
 * (BOARD_SMK37=1, FELUCCA_JUNO=1, FELUCCA_SLICE=0), compiled to WebAssembly and run in an AudioWorklet against a
 * simulated SMK-37. After web/emu/felucca_web.c (Felucca's emulator of the FM-1, Leo Kuroshita, GPL-3.0), whose
 * design follows X0X's browser build (charlesvestal/fm1-x0x, GPL-3.0):
 *   - the device clock: TIMER4 ticks (24 MHz) and fm1_ms advance with the audio the worklet asks for; the audio
 *     ISR (audio.c fm1_alnk0_irq, the real one) renders each I2S half as the DMA would ask for it, and main.c's
 *     loop (fm1_main's body, below in web_frame) runs every 15 ms, with ui_input in between;
 *   - the SMK-37's panel in place of hal/smk_input.h (the matrix scan, the ADC): the 18 buttons and 8 encoders by
 *     their hardware ids (KNOB BANK = 0 .. SEQ REC = 17, K1..K8 = 0..7), the 37 keys with a velocity, the 16 pads
 *     (hits and releases as smk__padq has them), the 4 faders (0..127), the two wheels (raw, as the ADC reads);
 *     the button LEDs (fm1_led) and the pads' RGB (lcd.c padled_set) read back;
 *   - the screen: lcd_fill / lcd_blit into a 240 x 240 RGB565 frame;
 *   - the flash: a 1 MiB NOR image behind storage.c's hooks (the SMK layout, hal/fm1_flash_map.h): settings,
 *     user presets, the Yei store (yei_store.c: FL_YEI_LO..FL_YEI_HI); the page keeps FL_DATA in localStorage.
 * Not here: USB (but MIDI notes from Web MIDI, as USB MIDI packets), TRS MIDI OUT, the console, the battery
 * (full), the crash / UBOOT paths, the second core. Nothing of the firmware changes for this file.
 *   web/emu-yei/build.sh  ->  build/emu-yei/{yei.wasm, worklet.js, index.html} */
#include <stdio.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define BOARD_SMK37 1
#define FELUCCA_JUNO 1
#define FELUCCA_SLICE 0
#define FELUCCA_WEB 1
#define FELUCCA_CDC 1                    /* as src/felucca.c (the menu as the unit's; nothing behind it here) */
#define FELUCCA_FLASH 1
#define FELUCCA_OTA 0
#define FELUCCA_UAC 0
#define FELUCCA_UART 0
#define FELUCCA_CPU2 0
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "v1.6.1"
#endif
#define FELUCCA_ID "SMK-37 Pro_900"

#define __attribute__(x)
#define memset felucca_memset
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "felucca_tables.h"
#include "../../firmware/src/libc.c"
#undef memset
#undef memcpy
#undef memcmp
#include "../../firmware/hal/fm1_cc.h"
#include "../../firmware/hal/fm1_flash_map.h"

static uint8_t nor[0x100000];            /* the SPI NOR (erased: 0xFF), the SMK-37's 1 MiB */
#define SMP_USER_XIP(k) ((const uint8_t *)nor + SMP_USER_BASE + (k) * SMP_USER_SIZE)   /* eng_sample.c */

/* ------------------------------------------------------------ the clock --- */
#define FM1_TICKS_PER_US 24u             /* TIMER4: 24 MHz */
static uint32_t web_ticks;
static uint32_t fm1_ticks(void) { return web_ticks; }
static volatile uint32_t fm1_ms;
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void fm1_wdt_feed(void) {}

/* --------------------------------------- the SMK-37's panel (smk_input.h's API) --- */
#define FM1_INPUT_IDLE() ((void)0)
#define FM1_NCOL 16u
#define FM1_NBTN 18u
#define FM1_NKEY 37u
#define FM1_NENC 8u
#define SMK_NPAD 16u
#define SMK_NLED 19u
#define SMK_KEY_F3 5u
enum { FM1_BTN_OCT_DOWN = 4, FM1_BTN_OCT_UP = 5 };
enum { SMK_BTN_KNOB_BANK = 0, SMK_BTN_FADER_BANK = 1, SMK_BTN_LEFT = 2, SMK_BTN_RIGHT = 3 };
#define FM1_OCT_BOTH (1u << FM1_BTN_OCT_DOWN | 1u << FM1_BTN_OCT_UP)
static const uint8_t SMK_WHITE_NOTE[SMK_NPAD] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static volatile uint8_t smk_pad_jr, smk_k1_jr, smk_pad_grid, smk_pad_piano;
static volatile uint16_t smk_pad_hits, smk_pad_fn;
static volatile uint8_t smk_pad_tap, smk_tap_n;
static volatile uint32_t smk_tap_ms[4];
#define SMK_PAD_OF_WHITE(w) (smk_pad_grid ? (w) : (w) < 8u ? (w) + 8u : (w) - 8u)
#define SMK_WHITE_OF_PAD(p) (smk_pad_grid ? (p) : (p) < 8u ? (p) + 8u : (p) - 8u)
static const int8_t SMK_PIANO_NOTE[SMK_NPAD] = {7, 9, 11, 12, 14, 16, 18, 19, 8, 10, -1, 13, 15, 17, -1, 20};
static uint8_t smk_pad_note[SMK_NPAD];
static struct {
    uint32_t notes, knotes, pnotes, buttons, pressed, released, notes_pressed;
    uint64_t keys;
    uint8_t key_vel[FM1_NKEY];
    int16_t enc_steps[FM1_NENC];
    uint8_t pad_press[SMK_NPAD];
    uint8_t fader[4];
    uint16_t wheel[2], pedal, batt;
    uint32_t frames;
} fm1_in;
#define SMK_EXTQ 32u
static uint16_t smk_extq[SMK_EXTQ];
static uint8_t smk_extq_w, smk_extq_r;
static uint8_t fm1_led[SMK_NLED];
static void smk__extq(uint32_t k, uint32_t vel)
{
    uint8_t w = smk_extq_w;
    if ((uint8_t)(w + 1u) % SMK_EXTQ == smk_extq_r)
        return;
    smk_extq[w] = (uint16_t)(k << 8 | vel);
    smk_extq_w = (uint8_t)((w + 1u) % SMK_EXTQ);
}
static void smk__key_event(uint32_t k, uint32_t vel)     /* (smk_input.h's) vel 0 = release */
{
    if (vel)
        fm1_in.key_vel[k] = (uint8_t)vel;
    if (k >= SMK_KEY_F3 && k < SMK_KEY_F3 + 27u) {
        uint32_t bit = 1u << (k - SMK_KEY_F3);
        if (vel) {
            fm1_in.knotes |= bit;
            fm1_in.notes_pressed |= bit;
        } else {
            fm1_in.knotes &= ~bit;
        }
        fm1_in.notes = fm1_in.knotes | fm1_in.pnotes;
    } else {
        smk__extq(k, vel);
    }
    if (vel)
        fm1_in.keys |= (uint64_t)1u << k;
    else
        fm1_in.keys &= ~((uint64_t)1u << k);
}
static void smk__padq(uint32_t pad, uint32_t vel)        /* (smk_input.h's) a pad hit (vel) or release (0) */
{
    int32_t n0 = smk_pad_piano ? SMK_PIANO_NOTE[pad] : (int32_t)SMK_WHITE_NOTE[SMK_WHITE_OF_PAD(pad)];
    uint32_t n, bit;
    if (vel && smk_pad_jr) {
        smk_pad_hits |= (uint16_t)(1u << pad);
        if (pad + 1u == smk_pad_tap && smk_tap_n < 4u)
            smk_tap_ms[smk_tap_n++] = fm1_ms;
        return;
    }
    if (vel) {
        if (n0 < 0)
            return;
        smk_pad_note[pad] = (uint8_t)(n0 + 1);
    } else {
        if (!smk_pad_note[pad])
            return;
        n0 = smk_pad_note[pad] - 1;
        smk_pad_note[pad] = 0;
    }
    n = (uint32_t)n0;
    bit = 1u << n;
    if (vel) {
        fm1_in.key_vel[SMK_KEY_F3 + n] = (uint8_t)vel;
        fm1_in.pnotes |= bit;
        fm1_in.notes_pressed |= bit;
    } else {
        fm1_in.pnotes &= ~bit;
    }
    fm1_in.notes = fm1_in.knotes | fm1_in.pnotes;
}
static uint32_t fm1__lock(void) { return 0; }
static void fm1__unlock(uint32_t v) { (void)v; }
static void fm1_input_init(void) {}
static void fm1_input_tick(void) {}
static void fm1_input_scan(void) {}
static int32_t fm1_enc_take(uint32_t e)
{
    int32_t s = e < FM1_NENC ? fm1_in.enc_steps[e] : 0;
    if (e < FM1_NENC)
        fm1_in.enc_steps[e] = 0;
    return s;
}
static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t p = fm1_in.pressed;
    if (released)
        *released = fm1_in.released;
    fm1_in.pressed = fm1_in.released = 0;
    return p;
}
static uint32_t fm1_input_note_edges(void)
{
    uint32_t p = fm1_in.notes_pressed;
    fm1_in.notes_pressed = 0;
    return p;
}
static int32_t smk_extkey_take(void)
{
    int32_t v = -1;
    if (smk_extq_r != smk_extq_w) {
        v = smk_extq[smk_extq_r];
        smk_extq_r = (uint8_t)((smk_extq_r + 1u) % SMK_EXTQ);
    }
    return v;
}
static void fm1_led_key(uint32_t id, int on)
{
    if (id < SMK_NLED)
        fm1_led[id] = (uint8_t)(on != 0);
}
#define SMK_TRIM_FLASH 0xC1000u
static int smk_trim_load(const uint8_t *rec) { (void)rec; return 0; }
enum { FM1_ADC_BATT = 3, FM1_ADC_MASTER = 4 };
#define SMK_ENC_MASTER 0u
static int32_t smk_master = 724;
static void fm1_adc_init(void) {}
static int32_t fm1_adc_read(uint32_t ch)
{
    if (ch == FM1_ADC_BATT)
        return fm1_in.batt ? (int32_t)fm1_in.batt : -1;
    if (ch == FM1_ADC_MASTER) {
        if (!smk_k1_jr)
            smk_master += fm1_enc_take(SMK_ENC_MASTER) * 24;
        smk_master = smk_master < 0 ? 0 : smk_master > 1023 ? 1023 : smk_master;
        return smk_master;
    }
    return -1;
}
/* smk_compat.h: no glow, no sweep */
static void fm1_led_dim_level(uint32_t lo) { (void)lo; }
static void fm1_led_anim_start(uint32_t glow) { (void)glow; }
static int fm1_led_anim_on(void) { return 0; }
static void fm1_led_idle_start(uint32_t glow) { (void)glow; }
static int fm1_led_idle_on(void) { return 0; }
static void fm1_led_anim_stop(void) {}

/* ------------------------------------------------------------- the sound --- */
#include "../../firmware/src/core.h"
#include "../../firmware/src/engines.c"
#include "../../firmware/src/params.c"
#include "../../firmware/src/mod.c"
#include "../../firmware/src/voice.c"
#include "../../firmware/src/slicer.c"
#include "../../firmware/src/fx.c"
#include "../../firmware/src/usb.c"
#include "../../firmware/src/song_chain.c"
#include "../../firmware/src/seq.c"

/* ------------------------------------------------------ audio (ALNK0) --- */
static uint32_t web_half;
#define FM1_AUDIO_HALF 1u
static uint8_t fm1_audio_pending(void) { return FM1_AUDIO_HALF; }
static void fm1_audio_ack_aux(uint8_t p) { (void)p; }
static uint32_t fm1_audio_free_half(void) { return web_half; }
static void fm1_audio_ack_half(void) {}
static void fm1_audio_init(int32_t *buf, uint32_t words, void (*isr)(void), uint32_t prio)
{ (void)buf; (void)words; (void)isr; (void)prio; }
static void fm1_audio_stop(void) {}
void isr_alnk0(void) {}
#include "../../firmware/src/audio.c"

/* ----------------------------------------------------------- the screen --- */
static uint16_t web_fb[240 * 240];       /* RGB565 as the panel gets it (high byte first) */
static uint32_t web_draws;
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    uint16_t sw = (uint16_t)((c >> 8) | (c << 8));
    for (j = 0; j < h && y + j < 240u; j++)
        for (i = 0; i < w && x + i < 240u; i++)
            web_fb[(y + j) * 240u + x + i] = sw;
    web_draws++;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t i, j;
    for (j = 0; j < h && y + j < 240u; j++)
        for (i = 0; i < w && x + i < 240u; i++)
            web_fb[(y + j) * 240u + x + i] = p[j * w + i];
    web_draws++;
}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s)
{
    if (!s) {
        memset(web_fb, 0, sizeof web_fb);
        web_draws++;
    }
}
static void lcd_wake_now(void) {}
static void lcd_init(void) {}
/* the 16 RGB pads (lcd.c's): their colours kept for the page */
#define PADLED_N 16u
static uint32_t padled_rgb[PADLED_N];    /* (g << 16 | r << 8 | b, as lcd.c) */
static uint32_t padled_hold_until;
static void padled_set(uint32_t pad, uint8_t r, uint8_t g, uint8_t b)
{
    if (pad < PADLED_N)
        padled_rgb[pad] = (uint32_t)g << 16 | (uint32_t)r << 8 | b;
}
static void padled_flush(void) {}

#include "../../firmware/src/gfx.c"
#include "../../firmware/src/panel.c"
#include "../../firmware/src/ui.c"
#include "../../firmware/src/menu_items.c"
#include "../../firmware/src/icons.c"
#include "../../firmware/src/ui_graph.c"
#include "../../firmware/src/ui_draw.c"
#include "../../firmware/src/ui_menu.c"
#include "../../firmware/src/ui_input.c"
#include "../../firmware/src/ui_layer.c"

/* ------------------------------------------------------------ the flash --- */
static uint32_t web_flash_writes;
static uint8_t flash_ok;
static void st_stock_release(void);
static int st_in_usrflash(uint32_t off);
static int st_read(uint32_t off, void *dst, uint32_t n)
{
    if (off >= sizeof nor || n > sizeof nor - off)
        return -1;
    memcpy(dst, nor + off, n);
    return 0;
}
static int st_erase(uint32_t off)
{
    if (!FL_STORE_OK(off, 0x1000u) && !FL_STOCKTAG_OK(off, 0x1000u))
        return -8;
    if (st_in_usrflash(off))
        st_stock_release();
    memset(nor + (off & ~4095u), 0xFF, 4096);
    web_flash_writes++;
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)       /* NOR: a write only clears bits */
{
    const uint8_t *s = src;
    uint32_t i;
    if (off >= sizeof nor || n > sizeof nor - off)
        return -8;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    web_flash_writes++;
    return 0;
}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0xEB6014u; }             /* the SMK-37 Pro's part */
static void fl_plain_window_init(void) {}
#define FL_FAR(fn) (fn)
#include "../../firmware/src/storage.c"
#include "../../firmware/src/upreset.c"
#include "../../firmware/src/project.c"
#include "../../firmware/src/yei_last.c"

/* ------------------------------------------------- main.c and its HAL --- */
typedef struct { uint32_t magic, count, vec, pc, emu, dbg, rets; } fm1_crash_t;
#define FM1_CRASH_MAGIC 0x43525348u
static fm1_crash_t fm1_crash;
static struct { uint8_t p3_rst, wdt_con; uint32_t rst_src; } fm1_boot;
uint32_t _data_start[1], _data_end[1], _data_load[1], _bss_start[1], _bss_end[1];
uint32_t _pool_start[1], _pool_end[1], _rt_start[1], _rt_end[1], _rt_load[1];
static void fm1_timer5_ack(void) {}
static void fm1_timer5_start(void (*isr)(void), uint32_t prio) { (void)isr; (void)prio; }
void isr_timer5(void) {}
static void fm1_reboot(void) {}
static void fm1_enter_uboot(void) {}
static void fm1_guard_lock_top(void) {}
static void fm1_irq_enable_all(void) {}
static void fm1_irq_init(void) {}
static void fm1_time_init(void) {}
static void fm1_reset_reason(void) {}
static void fm1_wdt_arm(uint32_t v) { (void)v; }
static void fm1_mailbox_clear(void) {}
static void fm1_guard_enable(uint32_t m) { (void)m; }
enum { FM1_GUARD_STACK = 1, FM1_GUARD_WRITE = 2, FM1_GUARD_BUS = 4, FM1_GUARD_PC = 8 };
static void cdc_task(void) {}
#define usb_poll() ((void)0)
#define usb_start() ((void)0)
#define usb_retry(ms) ((void)(ms))
#define usb_detach() ((void)0)
#include "../../firmware/src/master.c"
#include "yei_files.h"
#include "../../firmware/src/main.c"
#undef usb_poll
#undef usb_start
#undef usb_retry
#undef usb_detach

/* --------------------------------------------------------- the device --- */
static uint32_t web_booted, web_boot_ms, web_last_frame;

/* main.c fm1_main's boot, up to the main loop (no USB, no UART, no panel setup) */
static void web_power_on(void)
{
    persist_boot();
    settings_init();
    usb_serial_apply();
    lcd_init();
    draw_splash();
    memset(&felucca_dbg, 0, sizeof felucca_dbg);
    felucca_dbg.magic = DBG_MAGIC;
    fm1_input_init();
    fm1_adc_init();
    panel_init();
    felucca_init();
    master_boot();
    kb_boot_hold = 1;
    audio_init();
    boot_leds();
    autosave_boot(boot_clean);
    yei_store_init();                     /* main.c: the Yei store, then the Jr-106 framework */
    jr_last_on = (uint16_t)last_boot();
    master_boot();
    jr_boot();
    web_boot_ms = fm1_ms + 430u;          /* main.c: 30 + 400 ms of splash */
    web_booted = 1;
}

/* one pass of main.c fm1_main's loop (the SMK's: smk_grid, smk_faders, smk_wheels) */
static void web_frame(void)
{
    master_poll();
    felucca_dbg.ui_frames++;
    ui_input();
    settings_poll();
    autosave_poll();
    last_poll();
    smk_grid();
    ui_leds();
    smk_faders();
    smk_wheels();
    padled_flush();
#ifndef YEI_HOST_LOOP                     /* (targets/vibe draws its own screens, when its host asks) */
    ui_draw();
#endif
}

#define RING 4096u
static float ring[RING * 2];
static uint32_t ring_w, ring_r, web_samples_due, web_frame_us;

/* one millisecond of the device */
static void web_ms(void)
{
    fm1_ms++;
    web_ticks += 1000u * FM1_TICKS_PER_US;
    web_frame_us += 1000u;
    while (web_frame_us >= 1600u) {                      /* smk_input.h: a scan frame every 1.6 ms */
        web_frame_us -= 1600u;
        fm1_in.frames++;
    }
    web_samples_due += FS;
    while (web_samples_due >= 1000u * HALF_FRAMES) {
        uint32_t k;
        const int32_t *o = &abuf[web_half * HALF_WORDS];
        web_samples_due -= 1000u * HALF_FRAMES;
        fm1_alnk0_irq();
        for (k = 0; k < HALF_FRAMES; k++) {
            uint32_t i = (ring_w++ % RING) * 2u;
            ring[i] = (float)o[2u * k] / 8388608.0f;
            ring[i + 1] = (float)o[2u * k + 1u] / 8388608.0f;
        }
        web_half ^= 1u;
    }
#ifdef YEI_HOST_LOOP                       /* (targets/vibe: the audio alone here, the main loop in the host's other flow) */
}
static void web_loop(void)
{
#endif
    if (!web_booted || (int32_t)(fm1_ms - web_boot_ms) < 0)
        return;
    if (web_boot_ms) {
        web_boot_ms = 0;
        kb_boot_hold = 0;
        lcd_fill(0, 0, 240, 240, T_BG);
        scrn.idle = fm1_ms;
        web_last_frame = fm1_ms - 15u;
    }
    if (fm1_ms - web_last_frame >= 15u) {
        web_last_frame = fm1_ms;
        web_frame();
    } else {
        ui_input();
        smk_wheels();
        smk_grid();
    }
}

#undef __attribute__
#ifndef EXPORT                            /* (targets/vibe: static, nothing exported) */
#define EXPORT(n) __attribute__((used, export_name(#n)))
#endif

static float out_l[1024], out_r[1024];
EXPORT(web_out_l) float *web_out_l(void) { return out_l; }
EXPORT(web_out_r) float *web_out_r(void) { return out_r; }
EXPORT(web_render) void web_render(uint32_t n)
{
    uint32_t k;
    if (n > 1024u)
        n = 1024u;
    while (ring_w - ring_r < n)
        web_ms();
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_r++ % RING) * 2u;
        out_l[k] = ring[i];
        out_r[k] = ring[i + 1];
    }
}

EXPORT(web_nor) uint8_t *web_nor(void) { return nor; }
EXPORT(web_nor_size) uint32_t web_nor_size(void) { return sizeof nor; }
EXPORT(web_nor_erase) void web_nor_erase(void) { memset(nor, 0xFF, sizeof nor); }
EXPORT(web_flash_writes_count) uint32_t web_flash_writes_count(void) { return web_flash_writes; }
EXPORT(web_data_lo) uint32_t web_data_lo(void) { return FL_DATA_LO; }
EXPORT(web_data_hi) uint32_t web_data_hi(void) { return FL_DATA_HI; }
EXPORT(web_boot) void web_boot(void)
{
    if (!web_booted) {
        fm1_in.wheel[0] = 540;                 /* the pitch wheel at rest (main.c smk_wheels: its centre) */
        fm1_in.wheel[1] = 629;                 /* the mod wheel down */
        fm1_in.batt = 0;
        web_power_on();
    }
}

/* the panel: button id b (0..17, smk_input.h's), down or up */
EXPORT(web_button) void web_button(uint32_t b, uint32_t down)
{
    uint32_t m = 1u << b;
    if (b >= FM1_NBTN)
        return;
    if (down && !(fm1_in.buttons & m)) {
        fm1_in.buttons |= m;
        fm1_in.pressed |= m;
    } else if (!down && (fm1_in.buttons & m)) {
        fm1_in.buttons &= ~m;
        fm1_in.released |= m;
    }
}
EXPORT(web_buttons_held) uint32_t web_buttons_held(void) { return fm1_in.buttons; }
/* encoder e (K1..K8 = 0..7) turned n detents, + clockwise */
EXPORT(web_enc) void web_enc(uint32_t e, int32_t n)
{
    if (e < FM1_NENC)
        fm1_in.enc_steps[e] = (int16_t)(fm1_in.enc_steps[e] + n);
}
/* keybed key k (0 = C3 .. 36 = C6), velocity 1..127, 0 = released */
EXPORT(web_key) void web_key(uint32_t k, uint32_t vel)
{
    if (k >= FM1_NKEY)
        return;
    if (vel && ((fm1_in.keys >> k) & 1u))
        return;
    if (!vel && !((fm1_in.keys >> k) & 1u))
        return;
    smk__key_event(k, vel > 127u ? 127u : vel);
}
/* pad p (0..7 top row, 8..15 bottom row), velocity 1..127, 0 = released */
EXPORT(web_pad) void web_pad(uint32_t p, uint32_t vel)
{
    if (p >= SMK_NPAD)
        return;
    fm1_in.pad_press[p] = (uint8_t)(vel > 127u ? 127u : vel);
    smk__padq(p, vel > 127u ? 127u : vel);
}
EXPORT(web_fader) void web_fader(uint32_t f, uint32_t v)
{
    if (f < 4u)
        fm1_in.fader[f] = (uint8_t)(v > 127u ? 127u : v);
}
EXPORT(web_fader_get) uint32_t web_fader_get(uint32_t f) { return f < 4u ? fm1_in.fader[f] : 0u; }
/* the wheels, raw as the ADC reads them (pitch ~445..640, rest 540; mod 474..629, down 629) */
EXPORT(web_wheel) void web_wheel(uint32_t w, uint32_t raw)
{
    if (w < 2u)
        fm1_in.wheel[w] = (uint16_t)raw;
}
/* a channel message from Web MIDI, as a USB-MIDI packet arrives (usb.c midi_enqueue) */
EXPORT(web_midi) uint32_t web_midi(uint32_t status, uint32_t d1, uint32_t d2)
{
    if (status < 0x80u || status >= 0xF0u)
        return 1;
    return (uint32_t)midi_enqueue((status >> 4) | status << 8 | (d1 & 127u) << 16 | (d2 & 127u) << 24, 1);
}
/* the button LEDs: bit i = LED i (= button i; 16 SEQ PLAY green, 17 SEQ REC, 18 SEQ PLAY red) */
EXPORT(web_leds) uint32_t web_leds(void)
{
    uint32_t i, m = 0;
    for (i = 0; i < SMK_NLED; i++)
        m |= (uint32_t)(fm1_led[i] != 0) << i;
    return m;
}
/* pad p's colour, 0xRRGGBB */
EXPORT(web_pad_rgb) uint32_t web_pad_rgb(uint32_t p)
{
    uint32_t c = p < PADLED_N ? padled_rgb[p] : 0u;
    return ((c >> 8) & 0xFFu) << 16 | ((c >> 16) & 0xFFu) << 8 | (c & 0xFFu);
}
EXPORT(web_screen) uint16_t *web_screen(void) { return web_fb; }
EXPORT(web_screen_draws) uint32_t web_screen_draws(void) { return web_draws; }
EXPORT(web_now_ms) uint32_t web_now_ms(void) { return fm1_ms; }
EXPORT(web_sample_rate) uint32_t web_sample_rate(void) { return FS; }
/* for the test: the selected track's engine, its Yei preset number, the knob page */
EXPORT(web_engine) uint32_t web_engine(void) { return eng_idx(TSEL->eng_req); }
EXPORT(web_preset) uint32_t web_preset(void) { return jr_cur(TSEL); }
EXPORT(web_page) uint32_t web_page(void) { return jr_page; }
EXPORT(web_preset_label) const char *web_preset_label(void)
{
    static char b[40];
    uint32_t i = jr_cur(TSEL), n;
    str_cpy(b, JR_SYN_NAME[jr_list_cur(TSEL)], sizeof b);   /* "J-106 12 Brass", "USER 3 MY PAD" (Yei 0.3) */
    n = str_len(b);
    b[n++] = ' ';
    if (i < YEI_NPRESET)
        fmt_int(b + n, (int32_t)jr_lin(i) + 1);
    else
        str_cpy(b + n, "-", 2);
    n = str_len(b);
    b[n++] = ' ';
    jr_name_of(i, b + n);
    return b;
}
/* the page's labels: the synth's logo, pad p's name (the SWITCHES layer), knob j's name on the page shown;
 * "" when not on the panel */
EXPORT(web_synth) const char *web_synth(void) { const yei_panel_t *pn = jr_pn(); return pn ? pn->logo : ""; }
EXPORT(web_pad_name) const char *web_pad_name(uint32_t p)
{
    const yei_panel_t *pn = jr_pn();
    if (!pn || p >= 16u)
        return "";
    if (jr_write)
        return p < 8u ? (p < JR_NUSER / 8u ? "PAGE" : "") : "NUMBER";
    if (jr_patch)
        return p < 8u ? "PAGE" : "PRESET";
    return jr_pad_def(pn, p)->name ? jr_pad_def(pn, p)->name : "";   /* (16 TAP: the framework's) */
}
EXPORT(web_knob_name) const char *web_knob_name(uint32_t j)
{
    const yei_knob_t *k = jr_knob(j);
    return k && k->name ? k->name : "";
}
EXPORT(web_fader_bank) uint32_t web_fader_bank(void) { return smk_fbank; }
EXPORT(web_on_panel) uint32_t web_on_panel(void) { return (uint32_t)jr_active(); }
