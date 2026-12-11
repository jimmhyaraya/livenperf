/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 1.0 (Jim 2026-12-09/10): the time left on the SMK-37's battery from its measured discharge (Jim's Pro,
 * 578 min): the text, the percent, USB, and the warnings once each (lnp_batt.c) */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define UI_SMALL
#ifndef BOARD_SMK37                                       /* (1.0.1: -DBOARD_SMK37=0, the FM-1's, 668 min) */
#define BOARD_SMK37 1
#endif
static struct { int32_t batt_raw; } song;
static struct { uint8_t config, suspended; } usb;
static struct { char msg[24]; uint8_t msg_t; } ui;
static uint32_t str_len(const char *s) { return (uint32_t)strlen(s); }
static void str_cpy(char *d, const char *s, uint32_t n) { strncpy(d, s, n - 1); d[n - 1] = 0; }
static void fmt_int(char *b, int32_t v) { sprintf(b, "%d", (int)v); }
static void ui_message(const char *s) { str_cpy(ui.msg, s, sizeof ui.msg); ui.msg_t = 40; }
#include "../firmware/src/lnp_batt.c"

static int bad;
static void t(int32_t raw, const char *want, int32_t pc)
{
    char b[24];
    int32_t p;
    song.batt_raw = raw;
    p = lnp_bt_text(b);
    printf("batt %3d: %-6s %3d %%  %s\n", (int)raw, b, (int)p, strcmp(b, want) || p != pc ? "FAIL" : "ok");
    bad += strcmp(b, want) || p != pc;
}
int main(void)
{
#if BOARD_SMK37
    t(700, "~9H30", 100);                                 /* (over full: full) */
    t(651, "~9H30", 100);
    t(618, "~6H", 63);
    t(589, "~4H", 42);
    t(570, "~2H", 19);                                    /* (between 578 and 566: 152..91) */
    t(566, "~1H30", 15);
    t(560, "~1H", 11);                                    /* (64 min: an hour, its last flat one below) */
    t(559, "<1H", 10);
    t(500, "<1H", 10);
    usb.config = 1;
    t(600, "USB", -1);
    usb.suspended = 1;                                     /* (the cable out: config stays, suspended says so) */
    t(600, "~5H", 50);
    usb.config = usb.suspended = 0;
    {                                                      /* the warnings: once each, again after a charge */
        static const int32_t R[] = {640, 580, 566, 566, 562, 559, 559, 556, 620, 565};
        static const char *const W[] = {"", "", "BATTERY: ~1H30 LEFT", "", "", "BATTERY LOW: <1H", "", "", "", "BATTERY: ~1H30 LEFT"};
        uint32_t i;
        for (i = 0; i < sizeof R / sizeof R[0]; i++) {
            ui.msg[0] = 0;
            song.batt_raw = R[i];
            lnp_bt_poll();
            printf("batt warn %3d: %-20s %s\n", (int)R[i], ui.msg, strcmp(ui.msg, W[i]) ? "FAIL" : "ok");
            bad += strcmp(ui.msg, W[i]) != 0;
        }
    }
#else
    t(700, "~9H30", 100);                                 /* (full reads 633 for 1 h 45: the time left at its end) */
    t(633, "~9H30", 100);
    t(618, "~8H", 87);
    t(603, "~6H30", 68);
    t(595, "~6H", 62);                                    /* (between 603 and 587: 387..316) */
    t(571, "~3H", 31);
    t(566, "~2H30", 25);
    t(560, "~1H30", 18);
    t(558, "~1H30", 16);
    t(555, "<1H", 12);                                    /* (its last 70 min read flat) */
    t(500, "<1H", 12);
    usb.config = 1;
    t(600, "USB", -1);
    usb.suspended = 1;
    t(600, "~6H", 66);
    usb.config = usb.suspended = 0;
    {
        static const int32_t R[] = {630, 580, 558, 558, 557, 555, 555, 553, 620, 558};
        static const char *const W[] = {"", "", "BATTERY: ~1H30 LEFT", "", "", "BATTERY LOW: <1H", "", "", "", "BATTERY: ~1H30 LEFT"};
        uint32_t i;
        for (i = 0; i < sizeof R / sizeof R[0]; i++) {
            ui.msg[0] = 0;
            song.batt_raw = R[i];
            lnp_bt_poll();
            printf("batt warn %3d: %-20s %s\n", (int)R[i], ui.msg, strcmp(ui.msg, W[i]) ? "FAIL" : "ok");
            bad += strcmp(ui.msg, W[i]) != 0;
        }
    }
#endif
    printf("%s\n", bad ? "lnp_batt: FAIL" : "lnp_batt: ok");
    return bad != 0;
}
