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

/* (0.5) J-TAPE's tapes: the user sample slot commands 11..15 as editor.c handles them (BEGIN erases the header sector,
 * WRITE erases a 4 KiB sector when it reaches its start, END checks the header and the data's CRC and writes the
 * header last, then the slot is scanned), on host_slots as a NOR flash. Only USR1 / USR2 have flash (the SMK). */
static uint32_t mk_unpack7(const uint8_t *a, uint32_t na, uint8_t *out, uint32_t max)
{
    uint32_t n = 0;
    while (na && n < max) {
        uint32_t m = *a++, j, k;
        na--;
        k = na > 7u ? 7u : na;
        if (!k || n + k > max || (m >> k))
            return 0;
        for (j = 0; j < k; j++, na--)
            out[n++] = (uint8_t)(*a++ | ((m >> j) & 1u) << 7);
    }
    return na ? 0u : n;
}
static int mock_smp(uint32_t cmd, const uint8_t *a, uint32_t na)
{
    uint8_t *fl = (uint8_t *)host_slots, buf[512];
    uint32_t k = na ? a[0] : 99u, i;
    if (cmd < 11u || cmd > 15u)
        return 0;
    if (cmd == 15u) {                                  /* SMP_INFO */
        ed_b(SMP_USER_SLOTS);
        ed_b(SMP_USER_SIZE / 1024u);
        for (i = 0; i < SMP_USER_SLOTS; i++) {
            const smp_user_hdr_t *h = (const smp_user_hdr_t *)smp_user_xip(i);
            char nm[9] = {0};
            uint32_t j;
            ed_b(usr_nz[i]);
            for (j = 0; usr_nz[i] && j < 8u; j++)
                nm[j] = h->name[j] >= 32 && h->name[j] < 127 ? h->name[j] : 0;
            ed_str(nm, 8);
            ed_b(usr_nz[i] ? (h->data_len + 1023u) / 1024u : 0u);
        }
        return 1;
    }
    if (k >= SMP_USER_SLOTS)
        return 0;
    if (cmd == 11u || cmd == 14u) {                    /* SMP_BEGIN / SMP_ERASE */
        ed_b(k);
        if (k >= 2u) {
            ed_b(1);
            return 1;
        }
        usr_nz[k] = 0;
        memset(fl + k * SMP_USER_SIZE, 0xFF, cmd == 14u ? SMP_USER_SIZE : 0x1000u);
        smp_user_scan(k);
        ed_b(0);
        return 1;
    }
    if (cmd == 12u) {                                  /* SMP_WRITE */
        uint32_t off = na >= 5u ? (uint32_t)a[1] | (uint32_t)a[2] << 7 | (uint32_t)a[3] << 14 : 0u, rc = 0;
        uint32_t len = na >= 5u ? mk_unpack7(a + 4, na - 4u, buf, 256u) : 0u;
        if (off < SMP_USER_DATA || (off & 0xFFu) || !len || off + len > SMP_USER_SIZE)
            rc = 1;
        else if (usr_nz[k] || k >= 2u)
            rc = 4;
        else {
            if (!(off & 0xFFFu))
                memset(fl + k * SMP_USER_SIZE + off, 0xFF, 0x1000u);
            for (i = 0; i < len; i++)
                fl[k * SMP_USER_SIZE + off + i] &= buf[i];
        }
        ed_b(k), ed_b(off), ed_b(off >> 7), ed_b(off >> 14), ed_b(rc);
        return 1;
    }
    {                                                  /* SMP_END */
        const smp_user_hdr_t *h = (const smp_user_hdr_t *)buf;
        uint32_t rc = 0;
        ed_b(k);
        if (k >= 2u)
            rc = 4;
        else if (na < 2u || mk_unpack7(a + 1, na - 1u, buf, sizeof(smp_user_hdr_t)) != sizeof(smp_user_hdr_t))
            rc = 1;
        else if (h->magic != SMP_USER_MAGIC || h->version != 1 || !h->nz || h->nz > 16u ||
                 h->data_len > SMP_USER_SIZE - SMP_USER_DATA)
            rc = 2;
        else if (usr_nz[k])
            rc = memcmp(h, smp_user_xip(k), sizeof *h) ? 2u : 0u;
        else if (st_crc32(smp_user_xip(k) + SMP_USER_DATA, h->data_len) != h->crc)
            rc = 3;
        else {
            for (i = 0; i < sizeof(smp_user_hdr_t); i++)
                fl[k * SMP_USER_SIZE + i] &= buf[i];
            smp_user_scan(k);
            rc = usr_nz[k] ? 0u : 5u;
        }
        ed_b(rc);
        return 1;
    }
}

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
    memset(host_slots, 0xFF, sizeof host_slots);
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
        } else if (mock_smp(f[3], f + 4, n - 4) || ed_yei_handle(f[3], f + 4, n - 4))
            reply(f[3]);
    }
    return 0;
}
