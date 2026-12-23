/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* lnp_vibe_ctl_test.c: targets/linux/lnp_vibe_ctl.h, a controller's contract as the VIBE FM SDK's controls and back, alone
 * and behind lnp_ctlr.h's Launchkey. Compile with -I<vibe-fm-sdk>/sdk/include */
#include <math.h>
#include "../targets/linux/lnp_vibe_ctl.h"
#include "../targets/linux/lnp_ctlr.h"

static int fails;
static void check(int ok, int line, const char *what)
{
    if (!ok)
        printf("FAIL lnp_vibe_ctl_test.c:%d %s\n", line, what), fails++;
}
#define CHECK(c) check((c) ? 1 : 0, __LINE__, #c)
static char evs[8192];
static uint8_t last[16][64];                          /* the last frame of each command, and how many */
static int count[16], frames;
static void on_ev(void *u, int t, int id, int dn, float v)
{
    size_t l = strlen(evs);
    (void)u;
    snprintf(evs + l, sizeof evs - l, "%d:%d:%d:%.2f ", t, id, dn, (double)v);
}
static ctlr lk;
static int through;
static void on_out(void *u, const uint8_t *b, int n)
{
    int i;
    (void)u;
    CHECK(n >= 6 && n <= 64 && b[0] == 0xF0 && b[1] == 0x7D && b[2] == 0x4C && b[3] == 0x50 && b[4] < 16 && b[n - 1] == 0xF7);
    for (i = 1; i < n - 1; i++)
        CHECK(b[i] < 128);
    memset(last[b[4]], 0, 64);
    memcpy(last[b[4]], b + 5, (size_t)n - 6);
    count[b[4]]++, frames++;
    if (through)
        CHECK(ctlr_fw_in(&lk, b, n));
}
static vc c;
static vc_look k;
static uint32_t now;
static int in(int a, int b, int d) { uint8_t m[3] = { (uint8_t)a, (uint8_t)b, (uint8_t)d }; return vc_in(&c, m, 3, now); }
static void hello(int model) { uint8_t m[8] = { 0xF0, 0x7D, 0x4C, 0x50, 7, 1, (uint8_t)model, 0xF7 }; CHECK(vc_in(&c, m, 8, now)); }
static void run(int ms, uint32_t gap) { for (; ms > 0; ms -= 15) now += 15, vc_tick(&c, &k, now, gap); }
static int said(const char *w) { int ok = !strcmp(evs, w); if (!ok) printf("  got \"%s\", not \"%s\"\n", evs, w); evs[0] = 0; return ok; }
static void open_(void) { memset(&c, 0, sizeof c); memset(&k, 0, sizeof k); c.ev = on_ev, c.out = on_out, c.id = "obervave", c.vol = 1.0f, evs[0] = 0, now = 1000, frames = 0; memset(count, 0, sizeof count); }
static void lk_dev(void *u, int role, const uint8_t *b, int n) { (void)u, (void)role, (void)b, (void)n; }
static void lk_fw(void *u, const uint8_t *b, int n) { (void)u; vc_in(&c, b, n, now); }
static void lk_cc(int ch, int cc, int v) { uint8_t m[3] = { (uint8_t)(0xB0 | ch), (uint8_t)cc, (uint8_t)v }; ctlr_dev_in(&lk, CTLR_CTL, m, 3); }

int main(void)
{
    char x[200];
    int i, j;
    /* no HELLO: channel 16 is a keyboard's, nothing is sent; a host's own HELLO (model 0) is no controller */
    open_();
    CHECK(!in(0xBF, 102, 127) && !in(0x9F, 36, 100)), hello(0), run(100, 0);
    CHECK(!c.hosted && !frames && said(""));
    /* the buttons, by the house style; each let go */
    hello(1);
    CHECK(!in(0x90, 60, 100) && !in(0xB0, 102, 127));     /* channel 1: the keys, not ours */
    in(0xBF, 102, 127), in(0xBF, 102, 0), in(0xBF, 108, 127), in(0xBF, 108, 0), in(0xBF, 106, 127), in(0xBF, 106, 0);
    CHECK(said("3:14:1:0.00 3:14:0:0.00 3:17:1:0.00 3:17:0:0.00 3:6:1:0.00 3:6:0:0.00 "));
    in(0xBF, 102, 0), in(0xBF, 103, 127), in(0xBF, 103, 127), in(0xBF, 103, 0);   /* (a release alone, a press twice) */
    CHECK(said("3:10:1:0.00 3:10:0:0.00 "));
    in(0xBF, 90, 127), in(0xBF, 90, 0), in(0xBF, 23, 127), in(0xBF, 23, 0), in(0xBF, 41, 127);
    CHECK(said("3:18:1:0.00 3:18:0:0.00 6:0:1:0.00 6:0:0:0.00 17:0:0:1.00 "));
    /* the knobs: the SMK's and the Launchkey's numbers */
    in(0xBF, 116, 1), in(0xBF, 119, 127), in(0xBF, 87, 2), in(0xBF, 93, 2), in(0xBF, 86, 1), in(0xBF, 88, 1), in(0xBF, 96, 3), in(0xBF, 116, 0), in(0xBF, 116, 64);
    CHECK(said("4:0:0:1.00 4:3:0:-1.00 4:6:0:2.00 4:6:0:2.00 4:4:0:1.00 4:5:0:1.00 4:2:0:3.00 "));
    in(0xBF, 89, 64 + 13);                                 /* -51 of 127 */
    CHECK(fabsf(c.vol - 0.6f) < 0.01f && said(""));
    for (i = 0; i < 9; i++) in(0xBF, 89, 65);
    CHECK(c.vol == 0.0f), in(0xBF, 89, 63), in(0xBF, 89, 63), in(0xBF, 89, 63), CHECK(c.vol == 1.0f);
    /* the pads: above first; a pad's mode changed while it is down lets go what it pressed */
    in(0x9F, 44, 127), in(0xBF, 92, 127), in(0xBF, 92, 0), in(0x9F, 44, 0), in(0x9F, 36, 127), in(0xBF, 92, 127), in(0x8F, 36, 64);
    CHECK(said("1:0:1:1.00 1:0:0:0.00 3:7:1:0.00 3:7:0:0.00 "));
    CHECK(in(0xAF, 36, 50) && said(""));
    /* a button in two places: down once, up at the last */
    in(0xBF, 92, 127), in(0xBF, 108, 127), in(0x9F, 43, 100), in(0xBF, 108, 0);
    CHECK(said("3:17:1:0.00 ")), in(0x9F, 43, 0), CHECK(said("3:17:0:0.00 "));
    /* unplugged with things down: all let go, and channel 16 a keyboard's again */
    in(0x9F, 36, 100), in(0xBF, 110, 127), evs[0] = 0, run(5100, 33);
    CHECK(said("3:7:0:0.00 3:13:0:0.00 "));
    CHECK(!c.hosted && !c.cc_dn && !c.pad_dn && !in(0xBF, 102, 127));
    for (i = 0; i < VB_COUNT; i++) CHECK(!c.n_dn[i]);

    /* back: all of it, at most a frame every 33 ms, and lights that never rest do not hold the words back */
    open_(), hello(1);
    strcpy(k.page, "Filter "), k.pad_rgb[0] = 0xFF8000, k.pad_lvl[0] = 1.0f, k.btn_rgb[VB_K5] = 0xFFFFFF, k.btn_lvl[VB_K5] = 1.0f;
    strcpy(k.name[0], "Cutoff"), strcpy(k.value[0], "1.2 kHz"), k.ring[0] = 0.5f, k.ring_kind[0] = 3.0f;
    for (i = 0; i < 100; i++) k.pad_lvl[5] = (float)(i & 1), k.pad_rgb[5] = 0xFFFFFF, run(15, 33);
    CHECK(frames <= 1500 / 33 + 1 && count[7] == 1 && count[4] && count[6] && count[12] && count[5] >= 4);
    CHECK(last[2][3 * 8] == 126 && last[2][3 * 8 + 1] > 60 && last[2][3 * 8 + 2] == 0 && last[4][0] == 3 && last[4][1] == 1);
    CHECK(!strcmp(c.s_txt[0], "OBERVAVE") && !strcmp(c.s_txt[1], "FILTER") && !strcmp((char *)last[12], "OBERVAVE"));
    in(0xBF, 116, 1), run(120, 33);
    CHECK(last[10][0] == 4 && last[10][1] == 63 && last[10][2] == 1 && !strcmp((char *)last[10] + 3, "CUTOFF|1.2 KHZ"));
    CHECK(last[5][0] == 5 && !strcmp((char *)last[5] + 1, "CUTOFF 1.2 KHZ"));
    /* what a firmware says wrong stays in its place */
    for (i = 0; i < 16; i++) k.pad_rgb[i] = 0xFFFFFFFFu, k.pad_lvl[i] = i & 1 ? 1e30f : -1e30f;
    { union { uint32_t u; float f; } nan = { 0x7FC00000u }; k.pad_lvl[3] = k.btn_lvl[3] = k.ring[0] = nan.f; }
    memset(k.page, 0x80 | 5, 19), memset(k.name, 1, 11), memset(k.value, 0xFF, 11);
    in(0xBF, 116, 1), run(500, 0);
    in(0xBF, 92, 127), run(100, 0), CHECK(!strcmp(c.s_txt[3], "PADS: BUTTONS")), run(1600, 0), CHECK(!c.s_txt[3][0]);

    /* behind a Launchkey: its messages in, its screen's lines out */
    open_(), memset(&lk, 0, sizeof lk), through = 1;
    lk.dev = lk_dev, lk.fw = lk_fw;
    ctlr_open(&lk, ctlr_by_id("launchkey-mk4"), now);
    strcpy(k.page, "SOUND"), strcpy(k.name[0], "CUTOFF"), strcpy(k.value[0], "64%");
    for (j = 0; j < 20; j++) ctlr_tick(&lk, now), run(15, 0);
    CHECK(c.hosted && lk.hosted && !strcmp(lk.s_line[0], "OBERVAVE") && !strcmp(lk.s_line[1], "SOUND"));
    lk_cc(0, 0x69, 127), lk_cc(0, 0x69, 0), lk_cc(15, 0x55 + 4, 65);
    CHECK(said("3:14:1:0.00 3:14:0:0.00 4:0:0:1.00 "));
    for (j = 0; j < 4; j++) run(15, 0), ctlr_tick(&lk, now);
    CHECK(!strcmp(lk.s_line[0], "CUTOFF") && !strcmp(lk.s_line[1], "64%"));
    lk_cc(0, 0x6B, 127), lk_cc(0, 0x6B, 0);
    { uint8_t m[3] = { 0x99, 40, 100 }; ctlr_dev_in(&lk, CTLR_CTL, m, 3), m[2] = 0, ctlr_dev_in(&lk, CTLR_CTL, m, 3); }
    CHECK(said("3:0:1:0.00 3:0:0:0.00 "));
    lk_cc(0, 0x6A, 127), lk_cc(0, 0x6A, 0), CHECK(!c.btns);
    lk_cc(0, 0x4B, 127), lk_cc(0, 0x4B, 0), lk_cc(0, 0x4B, 127), lk_cc(0, 0x4B, 0), lk_cc(0, 0x4B, 127), lk_cc(0, 0x4B, 0);   /* K4 K1 K4 */
    sprintf(x, "3:%d:1:0.00 3:%d:0:0.00 3:%d:1:0.00 3:%d:0:0.00 3:%d:1:0.00 3:%d:0:0.00 ", VB_K4, VB_K4, VB_K1, VB_K1, VB_K4, VB_K4), CHECK(said(x));
    lk_cc(0, 0x4C, 127), lk_cc(0, 0x4C, 0), sprintf(x, "3:%d:1:0.00 3:%d:0:0.00 ", VB_K2, VB_K2), CHECK(said(x));
    { static const int B[6][2] = { { 0x67, VB_LEFT }, { 0x66, VB_RIGHT }, { 0x33, VB_LEFT }, { 0x34, VB_RIGHT }, { 0x74, VB_STOP }, { 0x69, VB_K5 } };
      for (i = 0; i < 6; i++) {
          lk_cc(0, B[i][0], 127), lk_cc(0, B[i][0], 0), run(90, 0), sprintf(x, "3:%d:1:0.00 3:%d:0:0.00 ", B[i][1], B[i][1]), CHECK(said(x));
      } }
    lk_cc(0, 0x68, 127), lk_cc(0, 0x69, 127), lk_cc(0, 0x69, 0), lk_cc(0, 0x68, 0), run(90, 0);
    sprintf(x, "3:%d:1:0.00 3:%d:1:0.00 3:%d:0:0.00 3:%d:0:0.00 ", VB_SHIFT, VB_RETURN, VB_SHIFT, VB_RETURN), CHECK(said(x));
    lk_cc(0, 0x4A, 127), evs[0] = 0, ctlr_close(&lk, 1);   /* pulled out with HOME down */
    CHECK(said("3:17:0:0.00 "));
    puts(fails ? "lnp_vibe_ctl_test: FAIL" : "lnp_vibe_ctl_test: PASSED");
    return fails != 0;
}
