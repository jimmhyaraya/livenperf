/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
 * Yei Edition: a mock device for the web editor's tests (web/yei-editor/test): the REAL firmware SysEx handler of the
 * Yei commands 82..89 (firmware/src/editor_yei.c) and the real store (yei_store.c) on a simulated NOR flash (as
 * tests/yei_store_test.c), with the real panel's preset numbering (jr106.c: 576 presets, a preset takes only its synth's
 * sound). It speaks SysEx frames on stdin / stdout (binary, F0 .. F7). INFO (1) gets a short reply (the version string).
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_mockdev tests/yei_mockdev.c -lm
 *   (FELUCCA_JUNO=1) */
#define JR_HOST 1
#ifndef FELUCCA_CDC
#define FELUCCA_CDC 1
#endif
#include <stddef.h>
#include <stdint.h>
static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
#define main hostsim_main
#include "hostsim.c"
#undef main

#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL];
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static void fm1_led_dim_level(uint32_t lo) { (void)lo; }
static int fm1_led_anim_on(void) { return 0; }
static void fm1_led_idle_start(uint32_t glow) { (void)glow; }
static int fm1_led_idle_on(void) { return 0; }
static void fm1_led_anim_stop(void) {}
#define FM1_TICKS_PER_US 1u
static uint32_t fm1_ticks(void) { return 0; }
static uint32_t fm1_input_edges(int x) { (void)x; return 0; }
static uint32_t fm1_input_note_edges(void) { return 0; }
static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_wdt_feed(void) {}
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
static struct { uint32_t stage; } felucca_dbg;
#define FELUCCA_FLASH 1
#define YEI_STORE_FORCE 1
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "YEI-MOCK"
#endif

/* the simulated NOR flash (whole 1 MiB, erased) */
static uint8_t nor[0x100000], flash_ok = 1;
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { if (off + 4096u > sizeof nor) return -8; memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    if (off + n > sizeof nor)
        return -9;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    return 0;
}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0; }
static void fl_plain_window_init(void) {}
#define FL_FAR(fn) (fn)

#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
#include "../firmware/src/icons.c"
#include "../firmware/src/ui_graph.c"
#include "../firmware/src/ui_draw.c"
#include "../firmware/src/ui_menu.c"
#include "../firmware/src/ui_input.c"
#include "../firmware/src/ui_layer.c"
#include "../firmware/src/storage.c"
#include "../firmware/src/upreset.c"
#include "../firmware/src/project.c"
#include "yei_files.h"                           /* (the panels: tools/gen_yei_files.py) */

static uint8_t rep[1024];
static uint32_t rep_n;
static void ed_b(uint32_t v) { if (rep_n < sizeof rep) rep[rep_n++] = (uint8_t)(v & 127u); }
static void ed_v(int32_t v)
{
    uint32_t u = (uint32_t)(clamp(v, -8192, 8191) + 8192);
    ed_b(u);
    ed_b(u >> 7);
}
static void ed_str(const char *s, uint32_t max)
{
    uint32_t i;
    for (i = 0; s && s[i] && i < max; i++)
        ed_b((uint8_t)s[i] & 0x7Fu);
    ed_b(0);
}
static int ed_flash_stop(void) { return transport_busy(); }
static int32_t ed_rv(const uint8_t *p) { return (int32_t)(p[0] | p[1] << 7) - 8192; }
#include "../firmware/src/editor_yei.c"

static void reply(uint32_t cmd)
{
    static const uint8_t h[5] = {0xF0, 0x7D, 0x46, 0x4C, 0};
    uint8_t c = (uint8_t)cmd, e = 0xF7;
    fwrite(h, 1, 4, stdout);
    fwrite(&c, 1, 1, stdout);
    fwrite(rep, 1, rep_n, stdout);
    fwrite(&e, 1, 1, stdout);
    fflush(stdout);
}

int main(int argc, char **argv)
{
    static uint8_t f[4096];
    uint32_t n = 0;
    int ch, in = 0;
    (void)argc; (void)argv;
    memset(nor, 0xFF, sizeof nor);
    song.sel = 0;
    set_engine_of(TSEL, ENGI_JUNO);
    yei_store_init();
    fprintf(stderr, "yei mockdev: presets %u, store %s\n", (unsigned)YEI_NPRESETS, ys.ready ? "ready" : "NOT READY");
    while ((ch = getchar()) != EOF) {
        if (ch == 0xF0) { in = 1; n = 0; continue; }
        if (!in)
            continue;
        if (ch != 0xF7) {
            if (n < sizeof f)
                f[n++] = (uint8_t)ch;
            continue;
        }
        in = 0;
        if (n < 4 || f[0] != 0x7D || f[1] != 0x46 || f[2] != 0x4C)
            continue;
        rep_n = 0;
        if (f[3] == 1 && n == 4) {                     /* INFO: the version string only (the mock) */
            ed_str("FELUCCA " FELUCCA_VERSION, 24);
            reply(1);
        } else if (ed_yei_handle(f[3], f + 4, n - 4))
            reply(f[3]);
    }
    return 0;
}
