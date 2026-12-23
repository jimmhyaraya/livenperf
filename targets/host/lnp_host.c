/* SPDX-License-Identifier: GPL-3.0-only
 * targets/host/lnp_host.c (2.0-A A2): the one host implementation of the FM-1's contract in portable C (the flash in
 * RAM, the screen, the inputs, the time), shared by the browser emulator (web/emu/livenperf_web.c, which only includes
 * it) and the VIBE (targets/vibe/livenperf). Before 2.0 this was web/emu/livenperf_web.c itself.
 * LIVEnPERF in the browser: the firmware's sources as SLOOP's host tests build them (tests/editor_host.c's
 * harness: tests/hostsim.c's engines, voices, FX and sequencer, then the UI, storage, projects, the editor and the
 * splash, in src/felucca.c's order), compiled to WebAssembly and run in an AudioWorklet against a simulated FM-1.
 * The approach (the device clock driven by the audio the worklet asks for, the exports, the flash handed back before
 * boot) follows Felucca's web/emu/felucca_web.c (Leo Kuroshita, Hügelton Instruments) and X0X's web/emu/x0x_web.c
 * (charlesvestal/fm1-x0x), both GPL-3.0.
 *   - the clock: fm1_ms advances with the samples rendered (44.1 kHz); mix_block renders CTL samples at a time;
 *     the main loop (main.c) runs every 15 ms, with ui_input in between;
 *   - the panel: buttons by printed label (panel.c maps them to the matrix), keys as fm1_in.notes, encoders by role;
 *     LEDs read back from fm1_led / fm1_led_dim / fm1_led_bg through the key matrix;
 *   - the flash: a 1 MiB NOR image in RAM; the page keeps its storage sectors and gives them back at boot.
 * Not here: USB, TRS MIDI, the second core, the battery, the crash and UBOOT paths. Nothing of the firmware changes.
 *   web/emu/build.sh  ->  build/emu/{livenperf.wasm, worklet.js, index.html} */
#define NDEBUG 1
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#define FELUCCA_ARRANGER 1
#define FELUCCA_FLASH 1
#define UI_MS_TICKS 1     /* (1.4.2) the UI's timers in ms, as the FM-1 (lnp_ui.h) */
#define FELUCCA_OTA 1
#define LNP_NO_CALIB 1                  /* (1.0: GLO > SETUP CALIB waits on the hardware keys; not here) */
#ifndef LNP_GD_FM1
#define LNP_GD_FM1 1                    /* (1.2.3: the FM-1's GUIDE screen on an empty flash, as the unit; VIBE: 0) */
#endif
#define LNP_ATUN 1                      /* (0.7 quick start: an empty flash boots on the factory banks, 2.3: MYGIRLS first, as the unit; tests/hostsim.c: 0) */
/* the flash: a RAM image, read where it is (the XIP window) */
static uint8_t nor[0x100000] __attribute__((aligned(4096)));
#define SMP_USER_XIP(k) ((const uint8_t *)nor + SMP_USER_OFF((uint32_t)(k)))
#define FM6_BANK_XIP(copy) ((const uint8_t *)nor + st_sector(OBJ_FM6BANK, copy) + ST_PAYLOAD_OFF)
#define ST_XIP_PTR(off) ((const uint8_t *)nor + (off))
/* (the user slots' zones are rebased onto SMP_DATA, eng_sample.c smp_user_scan: one 32-bit offset space, as the flash
 * is on the FM-1, so their reads go past SMP_DATA into the flash image, through eng_sample.c smp_mem: LIVEnPERF 1.1) */
#define main hostsim_main
#include "../../tests/hostsim.c"
#undef main
#include <assert.h>
static uint16_t screen[240*240];
static uint32_t web_draws;
static void lcd_sync(void) {}
#include "../../firmware/src/lnp_dhash.h"   /* (the screen's hash, as the FM-1's TEST build: web_draw_crc) */
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ uint32_t i,j; lnp_dh_prim(1u,x,y,w,h,p,0); for(j=0;j<h&&y+j<240u;j++) for(i=0;i<w&&x+i<240u;i++) screen[(y+j)*240+x+i]=p[j*w+i]; web_draws++; }
#include "../../firmware/src/gfx.c"
static void lcd_fill(uint32_t x,uint32_t y,uint32_t w,uint32_t h,uint16_t c)
{ uint32_t i,j; lnp_dh_prim(2u,x,y,w,h,0,c); for(j=0;j<h&&y+j<240u;j++)for(i=0;i<w&&x+i<240u;i++)screen[(y+j)*240+x+i]=swap16(c); web_draws++; }
static int32_t encs[7];
static uint32_t fm1_ticks(void) { return fm1_ms * 1000u * 24u; }
#define FM1_TICKS_PER_US 24u
static int32_t fm1_enc_take(uint32_t e) { int32_t s = encs[e]; encs[e] = 0; return s; }
static uint8_t fm1_led[11], fm1_led_dim[11], fm1_led_bg[11];
static volatile uint16_t fm1_led_bg_ns;
#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL] = {      /* as hal/fm1_input.h: key id at (column, row bit) */
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    { 5, 11,  4, 10,  3,  9,  2,  8, -1, -1, -1},
    {34, 35, 36, 37, 38, 40, 39, 13,  7,  6, 12},
    {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33},
    { 0,  1, 15, 14, 17, 16, 19, 18, 20, 21, 22},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};
static void fm1_led_key(uint32_t id, int on)          /* as hal/fm1_input.h */
{
    uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][p] == (int8_t)id) {
                if (on) fm1_led[p] |= (uint8_t)(1u << r);
                else fm1_led[p] &= (uint8_t)~(1u << r);
            }
}
static uint32_t edges_btn, notes_seen;
static uint32_t fm1_input_edges(int x) { uint32_t e = edges_btn; (void)x; edges_btn = 0; return e; }
static uint32_t fm1_input_note_edges(void) { uint32_t e = fm1_in.notes & ~notes_seen; notes_seen = fm1_in.notes; return e; }
static void fm1_wdt_feed(void) {}
static int32_t fm1_adc_read(int c) { (void)c; return -1; }
static struct { uint32_t magic, stage, page, home, ui_frames; } felucca_dbg;
#define FELUCCA_ICONS 1
#define SCOPE_N 512u
static int16_t scope_buf[SCOPE_N], scope_bufr[SCOPE_N];
static uint32_t scope_w;
#include "../../firmware/src/panel.c"
#include "../../firmware/src/ui.c"
#include "../../firmware/src/ui_song.c"
#include "../../firmware/src/ui_studio.c"
#include "../../firmware/src/icons.c"
#include "../../firmware/src/ui_draw.c"
#include "../../firmware/src/ui_vis.c"
#include "../../firmware/src/ui_layers.c"
#include "../../firmware/src/ui_menu.c"
#include "../../firmware/src/ui_input.c"
/* ---- felucca.c's flash part, on the RAM image (as hal/fm1_flash.h: ranges, one page a program) */
#define FL_DATA_LO 0x00097000u
#define FL_DATA_HI 0x000E0000u
#define FL_GLOB_LO 0x000FC000u
#define FL_GLOB_HI 0x000FF000u
#define FL_OTA_LO 0x000E0000u
#define FL_OTA_HI 0x000E5000u
#define FL_FM6_LO 0x000E5000u
#define FL_FM6_HI 0x000E7000u
#define FL_USR4_LO 0x000E7000u
#define FL_USR4_HI 0x000FB000u
#define FL_LNG_LO 0x0008B000u                           /* (2.5) the language pack, as the FM-1's */
#define FL_LNG_HI 0x00093000u
#ifndef LNG_XIP
#define LNG_XIP() (nor + FL_LNG_LO)
#endif
#define FL_IN(off, n, lo, hi) ((uint32_t)(off) >= (lo) && (uint32_t)(off) <= (hi) && (uint32_t)(n) <= (hi) - (uint32_t)(off))
#define FL_STORE_OK(off, n) (FL_IN(off, n, FL_DATA_LO, FL_DATA_HI) || FL_IN(off, n, FL_GLOB_LO, FL_GLOB_HI) || \
                             FL_IN(off, n, FL_FM6_LO, FL_FM6_HI) || FL_IN(off, n, FL_USR4_LO, FL_USR4_HI) || \
                             FL_IN(off, n, 0x000FB000u, 0x000FC000u))   /* (0.9: the pattern bank's copy A) */
#define FL_RANGE_OK(off, n) (FL_STORE_OK(off, n) || FL_IN(off, n, FL_OTA_LO, FL_OTA_HI) || \
                             FL_IN(off, n, FL_LNG_LO, FL_LNG_HI))
#define FL_FAR(fn) fn
static uint32_t fl_erases, fl_progs, fl_bad;          /* counters; fl_bad: a refused (out of range) access */
static int fl_fail_at = -1;                           /* > 0: the n-th program from now fails (a torn write) */
#include "fm1_flash_id.h"              /* FL_JEDEC_OK, as project.c / recovery.c see it through hal/fm1_flash.h */
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static void fl_plain_window_init(void) {}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; }
static int fl_erase4k_ram(uint32_t off, uint32_t *took)
{
    *took = 0;
    if ((off & 0xFFFu) || !FL_RANGE_OK(off, 0x1000u)) { fl_bad++; return -1; }
    memset(nor + off, 0xFF, 0x1000u);
    fl_erases++;
    return 0;
}
static int fl_prog_ram(uint32_t off, const uint8_t *src, uint32_t n, uint32_t *took)
{
    uint32_t i;
    *took = 0;
    if (!FL_RANGE_OK(off, n) || n == 0 || n > 256u || ((off & 0xFFu) + n) > 256u) { fl_bad++; return -1; }
    if (fl_fail_at > 0 && --fl_fail_at == 0) { fl_fail_at = -1; return -3; }
    for (i = 0; i < n; i++)
        nor[off + i] &= src[i];
    fl_progs++;
    return 0;
}
static int fl_read_ram(uint32_t off, uint8_t *dst, uint32_t n)
{
    if (off >= sizeof nor || n > sizeof nor - off) { fl_bad++; return -1; }
    memcpy(dst, nor + off, n);
    return 0;
}
static int fl_write(uint32_t off, const uint8_t *src_ram, uint32_t n)
{
    uint32_t took;
    while (n) {
        uint32_t chunk = 256u - (off & 0xFFu);
        int rc;
        if (chunk > n) chunk = n;
        rc = fl_prog_ram(off, src_ram, chunk, &took);
        if (rc) return rc;
        off += chunk; src_ram += chunk; n -= chunk;
    }
    return 0;
}
static uint8_t flash_ok;
static int st_read(uint32_t off, void *dst, uint32_t n)
{
    uint8_t *d = dst;
    while (n) {
        uint32_t k = n > 256u ? 256u : n;
        int rc = fl_read_ram(off, d, k);
        if (rc) return rc;
        off += k; d += k; n -= k;
    }
    return 0;
}
static void audio_silence(void) {}
static int fl_erase4k_quiet(uint32_t off, uint32_t *took) { audio_silence(); return fl_erase4k_ram(off, took); }
static int st_erase(uint32_t off) { uint32_t took; if (!FL_STORE_OK(off, 0x1000u)) return -8; return fl_erase4k_quiet(off, &took); }
static int st_prog(uint32_t off, const void *src, uint32_t n) { if (!FL_STORE_OK(off, n)) return -8; return fl_write(off, src, n); }
#include "../../firmware/src/storage.c"
#include "../../firmware/src/upreset.c"
#include "../../firmware/src/project.c"
#include "../../firmware/src/lnp.c"
/* ---- the ota hooks usb.c needs (felucca.c) */
static uint32_t ota_now_ms(void) { return fm1_ms; }
static void rx_take(void);
static void ota_idle(void) { rx_take(); }             /* the host takes the replies */
#include "../../firmware/src/editor.c"
#include "../../firmware/src/splash.c"
/* ------------------------------------------------------------ the device --- */
#undef __attribute__                     /* (hostsim.c defines it away for the host build) */
#define EXPORT __attribute__((used, visibility("default")))

static uint32_t web_booted, web_boot_ms, web_last_frame, web_master_adc = 700, web_samples, web_ms_seen;
static int32_t web_knob = 700 * 16;

/* main.c felucca_init (power-on: defaults, the last session, the FM-1's settings) */
static void web_init(void)
{
    uint32_t i;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    fm6_init();
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        track_defaults(t);
        if (i < NPART) {
            set_engine_of(t, TRK_DEF[i][0]);
            apply_preset_to(t, TRK_DEF[i][1]);
            t->engine = t->eng_req;
        }
        track_defaults_steps(t);
    }
    TDRUM->p[P_E0] = DRUM_DEFAULT_KIT;
    song.sel = 0;
    song.master_q12 = 2048;
    autosave_resume();
    lnp_boot();
    song.g[G_SYNC] = (int16_t)lights_sync;
    song.g[G_MIDI] = (int16_t)lights_mout;
    song.g[G_ROUTE] = (int16_t)lights_min;
    song.g[G_CH1] = midi_set[0], song.g[G_CH2] = midi_set[1], song.g[G_CH3] = midi_set[2];
    song.g[G_DRCH] = midi_set[3], song.g[G_CHOTH] = midi_set[4], song.g[G_BEND] = midi_set[5];
    song.g[G_FXCH] = midi_set[6];
    song.g[G_DRMAP] = midi_set[7];
    song.g[G_CLKOUT] = midi_set[9];
    song.g[G_RMCH] = midi_set[8];
    song.g[G_FXFADE] = fxfade;
    layers_init();
    go_home();
    ui.force = 1;
}

/* main.c fm1_main's boot, up to the main loop (no USB, no UART, no second core) */
static void web_power_on(void)
{
    persist_boot();
    settings_init();
    sloop_splash();                       /* splash.c: the LIVEnPERF logo */
    panel_init();
    web_init();
    web_boot_ms = fm1_ms + 930u;          /* main.c: 30 + 900 ms of logo */
    web_booted = 1;
}

/* main.c: MASTER, a slow follower of the pot, squared */
static void web_master_poll(void)
{
    uint32_t k10;
    web_knob += ((int32_t)web_master_adc * 16 - web_knob) / 8;
    k10 = (uint32_t)(web_knob / 16);
    if (ed_master) {                      /* main.c: the level set from outside (CC 89, a fader), until the knob turns */
        if (ed_master_k == 0xFFFFu)
            ed_master_k = (uint16_t)k10;
        if (k10 + 48u < ed_master_k || k10 > ed_master_k + 48u)
            ed_master = 0;
        else
            k10 = (ed_master - 1u) * 1023u / 126u;
    }
    song.master_q12 = (k10 * k10) >> 8;
}

static void web_btn_merge(void);
/* (2.5.1, UX) GROOVE is one of the drums' four pages: its light is SEQ, as GRID's, KIT's and DRUM's, not SAVE (the core's
 * page is of SAVE's family, ui_input.c cur_btn). The FM-1's lights and a controller's both, before they are sent */
static void web_grv_led(void)
{
#if !BOARD_SMK37
    uint32_t sv = led_pos[panel.btn[B_SAVE]], sq = led_pos[panel.btn[B_SEQ]], bg = lights_lvl != 0;
    if (ui.home || ui.menu || lnp_stage || lnp_show || ui.layer != LY_PLAY || cur_page()->graph != GR_LGRV ||
        sv == 0xFFu || sq == 0xFFu)
        return;
    fm1_led[sv >> 3] &= (uint8_t)~(1u << (sv & 7u)), fm1_led[sq >> 3] |= (uint8_t)(1u << (sq & 7u));
    fm1_led_bg[sq >> 3] &= (uint8_t)~(1u << (sq & 7u));
    if (bg)
        fm1_led_bg[sv >> 3] |= (uint8_t)(1u << (sv & 7u));
    if (lnp_ctlh_on)
        lnp_ctlh_lvl[B_SAVE] = (uint8_t)bg, lnp_ctlh_lvl[B_SEQ] = 3u;
#endif
}
/* one pass of main.c's loop (what the browser has) */
static void web_frame(void)
{
    web_master_poll();
    felucca_dbg.ui_frames++;
    web_btn_merge();
    ui_input();
    ui_leds();
    web_grv_led();
#if LNP_PADS && !BOARD_SMK37
    lnp_pads_poll();                                /* (2.0, as main.c: a port's pads, lnp_pads.c) */
#endif
    ui_draw();
    if (!lnp_show) {
        autosave_tick();
        sections_flush();
    }
    lnp_poll();
}

#ifdef WEB_UI_EXTERN
static volatile uint32_t web_ui_ready;
#endif
/* every millisecond of device time: the boot, then the loop */
static void web_tick_ms(void)
{
    if (!web_booted || (int32_t)(fm1_ms - web_boot_ms) < 0)
        return;
    if (web_boot_ms) {
        web_boot_ms = 0;
        lcd_fill(0, 0, 240, 240, C_BLACK);
        web_last_frame = fm1_ms - 15u;
    }
#ifdef WEB_UI_EXTERN
    web_ui_ready = 1;                                    /* (targets/vibe: the main loop runs in the control flow) */
    return;
#endif
    if (fm1_ms - web_last_frame >= 15u) {
        web_last_frame = fm1_ms;
        web_frame();
    } else {
        web_btn_merge();
        ui_input();
    }
}

/* the output ring, stereo float */
#define RING 4096u
static float ring[RING * 2];
static uint32_t ring_w, ring_r;

static void web_block(void)
{
    static int32_t o[CTL * 2];
    uint32_t k;
    mix_block(o, CTL);
    for (k = 0; k < CTL; k++) {
        uint32_t i = (ring_w++ % RING) * 2u;
        float l = (float)o[2u * k] / 32768.0f, r = (float)o[2u * k + 1u] / 32768.0f;
        ring[i] = l > 1.0f ? 1.0f : l < -1.0f ? -1.0f : l;
        ring[i + 1] = r > 1.0f ? 1.0f : r < -1.0f ? -1.0f : r;
        if (k & 1u) {
            scope_bufr[scope_w & (SCOPE_N - 1u)] = vis_tap[2u * k + 1u];
            scope_buf[scope_w++ & (SCOPE_N - 1u)] = vis_tap[2u * k];
        }
    }
    web_samples += CTL;
    while ((uint32_t)((uint64_t)web_samples * 1000u / FS) != web_ms_seen) {
        web_ms_seen++;
        fm1_ms++;
        web_tick_ms();
    }
}

static float out_l[1024], out_r[1024];
EXPORT float *web_out_l(void) { return out_l; }
EXPORT float *web_out_r(void) { return out_r; }
EXPORT void web_render(uint32_t n)
{
    uint32_t k;
    if (n > 1024u)
        n = 1024u;
    while (ring_w - ring_r < n)
        web_block();
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_r++ % RING) * 2u;
        out_l[k] = ring[i];
        out_r[k] = ring[i + 1];
    }
}

/* the flash */
EXPORT uint8_t *web_nor(void) { return nor; }
EXPORT uint32_t web_nor_size(void) { return sizeof nor; }
EXPORT void web_nor_erase(void) { memset(nor, 0xFF, sizeof nor); }
/* (LIVEnPERF 1.1) the factory sample sets are examples the installer writes into the user slots: the page puts
 * PIANO (the installer's default) into USR1 while that slot is empty, as on a unit installed with it */
EXPORT uint32_t web_smp_off(uint32_t k) { return SMP_USER_OFF(k); }
EXPORT uint32_t web_flash_writes_count(void) { return fl_erases + fl_progs; }
EXPORT uint32_t web_rebooted(void) { return lnp_rebooted; }   /* GLO > DEVICE SETUP, FACTORY: the page starts again */
EXPORT void web_boot(void)
{
    if (!web_booted) {
        panel = PANEL_DEFAULT;
        web_power_on();
    }
}

/* input by printed label: buttons bit b = B_FX .. B_OCTUP, keys bit k = key k (F3 .. G5), encoders by role */
static uint32_t web_btn_off;                             /* held, but not told (targets/vibe v_btn_off) */
static uint32_t web_btn;                                 /* the page's buttons (matrix ids); the MIDI remote's join them */
static void web_btn_merge(void)                          /* (fm1_input.h: a button held over MIDI reads as closed) */
{
    uint32_t m = (web_btn | fm1_remote_btn) & ~web_btn_off, old = fm1_in.buttons;
    edges_btn |= m & ~old;
    if (m & ~old)
        fm1_press_ms = fm1_ms;                           /* (1.0.1: TAP's press, as the input's scan has it) */
    fm1_in.buttons = m;
}
EXPORT void web_buttons(uint32_t labels)
{
    uint32_t m = 0, b;
    for (b = 0; b < NB; b++)
        if ((labels >> b) & 1u)
            m |= 1u << panel.btn[b];
    web_btn = m;
    web_btn_merge();
}
EXPORT void web_keys(uint32_t mask) { fm1_in.notes = mask & ((1u << 27) - 1u); }
EXPORT void web_enc(uint32_t role, int32_t n)
{
    if (role < NE)
        encs[panel.enc[role] % 7u] += n * panel.dir[role];
}
EXPORT void web_master(uint32_t v) { web_master_adc = v > 1023u ? 1023u : v; }
EXPORT uint32_t web_midi(uint32_t status, uint32_t d1, uint32_t d2)
{
    if (status < 0x80u || status >= 0xF0u)
        return 1;
    midi_in_event((status >> 4) | status << 8 | (d1 & 127u) << 16 | (d2 & 127u) << 24);
    return 1;
}

/* the LEDs: bit b = the button labelled b lit, keys bit k */
static uint32_t led_on(const uint8_t *l, uint32_t id)
{
    uint32_t c, r;
    for (c = 0; c < FM1_NCOL; c++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][c] == (int8_t)id)
                return (l[c] >> r) & 1u;
    return 0;
}
static uint32_t led_buttons(const uint8_t *l)
{
    uint32_t b, m = 0;
    for (b = 0; b < NB; b++)
        m |= led_on(l, panel.btn[b]) << b;
    return m;
}
static uint32_t led_keys(const uint8_t *l)
{
    uint32_t k, m = 0;
    for (k = 0; k < 27u; k++)
        m |= led_on(l, 14u + k) << k;
    return m;
}
EXPORT uint32_t web_lit_buttons(void) { return led_buttons(fm1_led); }
EXPORT uint32_t web_lit_keys(void) { return led_keys(fm1_led); }
EXPORT uint32_t web_dim_buttons(void) { return led_buttons(fm1_led_dim); }
EXPORT uint32_t web_dim_keys(void) { return led_keys(fm1_led_dim); }
EXPORT uint32_t web_dim_level(void) { return 0; }
EXPORT uint32_t web_breath_buttons(void) { return 0; }
EXPORT uint32_t web_breath_keys(void) { return 0; }
EXPORT uint32_t web_mid_keys(void) { return led_keys(fm1_led_bg); }   /* the backlight (menu LIGHTS) */

EXPORT uint16_t *web_screen(void) { return screen; }
EXPORT uint32_t web_screen_draws(void) { return web_draws; }
EXPORT uint32_t web_now_ms(void) { return fm1_ms; }
/* the screen's hash (firmware/src/lnp_dhash.h, TEST-PROTOCOL.txt sub 5): reset (y0: the first row hashed, 0 = 20, the
 * header's band), then the CRC, the primitives since, the ms since the last */
EXPORT void web_draw_crc_reset(uint32_t y0) { lnp_dh_reset(y0 ? y0 : LNP_DH_HDR); ui.force = 1; }
EXPORT uint32_t web_draw_crc(void) { return lnp_dh_crc(); }
EXPORT uint32_t web_draw_count(void) { return lnp_dh_draws | (uint32_t)lnp_dh_full << 31; }
EXPORT uint32_t web_draw_idle_ms(void) { return fm1_ms - lnp_dh_ms; }
EXPORT uint32_t web_playing(void) { return song.playing; }
EXPORT uint32_t web_sample_rate(void) { return FS; }

/* the web editor (web/editor, through index.html's bridge and the worklet): a SysEx frame F0..F7 in, as the FM-1 takes
 * it over USB (usb.c leaves it in sx_frames; ed_service answers in the main loop), the replies out as the FM-1 sends
 * them (one or more frames F0..F7, one after the other). Contract v1, section 5 (web/editor/PROTOCOL.txt) */
static uint8_t web_sx_in[1024], web_sx_out[4096];
static uint32_t web_sx_n;
static void rx_take(void)
{
    while (so_r != so_w) {
        uint32_t pkt = sx_out_q[so_r % SXQ], cin = pkt & 15u, k, nb = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
        so_r++;
        for (k = 0; k < nb; k++)
            if (web_sx_n < sizeof web_sx_out)
                web_sx_out[web_sx_n++] = (uint8_t)(pkt >> (8u * (k + 1u)));
    }
}
static void web_sx_service(void)                         /* (usb.c sends while configured only: so while it answers) */
{
    uint8_t c = usb.config;
    usb.config = 1;
    ed_service();
    rx_take();
    usb.config = c;
}
EXPORT uint8_t *web_sysex_buf(void) { return web_sx_in; }
EXPORT uint8_t *web_sysex_out(void) { return web_sx_out; }
EXPORT uint32_t web_sysex(uint32_t len)
{
    uint32_t a = len && web_sx_in[0] == 0xF0u ? 1u : 0u, b = len > sizeof web_sx_in ? sizeof web_sx_in : len;
    web_sx_n = 0;
    if (!web_booted)
        return 0;
    if (b > a && web_sx_in[b - 1u] == 0xF7u)
        b--;
    if (b - a > sizeof sx_frames[0])
        return 0;
    sx_fr = sx_fw;
    memcpy(sx_frames[sx_fw & (SXF - 1u)], web_sx_in + a, b - a);
    sx_frame_len[sx_fw & (SXF - 1u)] = b - a;
    sx_fw++;
    web_sx_service();
    sx_fr = sx_fw;                                       /* (a frame that is not the editor's: dropped) */
    return web_sx_n;
}
EXPORT uint32_t web_sysex_idle(void)                     /* WATCH's pushes, without a request */
{
    web_sx_n = 0;
    if (!web_booted)
        return 0;
    web_sx_service();
    return web_sx_n;
}
