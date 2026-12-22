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
static void ok(const char *what, int is)
{
    printf("batt: %s: %s\n", what, is ? "ok" : "FAIL");
    bad += !is;
}
int main(void)
{
#if BOARD_SMK37
    t(700, "~9H30", 100);                                 /* (over full: full) */
    t(651, "~9H30", 100);
    t(620, "~9H", 91);                                    /* (2.5: the battery's own readings, 31 under 2.4's) */
    t(587, "~6H", 63);
    t(558, "~4H", 42);
    t(539, "~2H", 19);                                    /* (between 547 and 535: 152..91) */
    t(535, "~1H30", 15);
    t(529, "~1H", 11);                                    /* (64 min: an hour, its last flat one below) */
    t(528, "<1H", 10);
    t(500, "<1H", 10);
    usb.config = 1;
    t(600, "USB", -1);
    usb.suspended = 1;                                     /* (the cable out: config stays, suspended says so) */
    t(569, "~5H", 50);
    usb.config = usb.suspended = 0;
    {                                                      /* the warnings: once each, again after a charge */
        static const int32_t R[] = {640, 549, 535, 535, 531, 528, 528, 525, 589, 534};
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
    t(700, "~11H", 100);                                  /* (2.5: the battery's own readings, 31 under 2.4's, that read */
    t(633, "~11H", 100);                                  /* full for its first 1 h 45: of 668 min, not of 563) */
    t(602, "~9H30", 84);
    t(587, "~8H", 73);
    t(572, "~6H30", 57);
    t(564, "~6H", 52);                                    /* (between 572 and 556: 387..316) */
    t(540, "~3H", 26);
    t(535, "~2H30", 21);
    t(529, "~1H30", 15);
    t(527, "~1H30", 13);
    t(524, "<1H", 10);                                    /* (its last 70 min read flat) */
    t(500, "<1H", 10);
    usb.config = 1;
    t(600, "USB", -1);
    usb.suspended = 1;
    t(569, "~6H", 55);
    usb.config = usb.suspended = 0;
    {
        static const int32_t R[] = {630, 549, 527, 527, 526, 524, 524, 522, 589, 527};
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
    {   /* (2.5) the reading (lnp_bt_filt): the battery itself, on the way down, on charge, and as a power-on now reads it */
        int32_t i, k, r0, hi, lo, worst = 0;
        song.batt_raw = 0;
        song.batt_raw = lnp_bt_filt(560);
        ok("the first reading, at once", song.batt_raw == 560);
        for (k = 560; k >= 520; k--) {                     /* a point each ~2 minutes */
            for (i = 0; i < 8000; i++)
                song.batt_raw = lnp_bt_filt(k + (i * 7 % 13 - 6));
            worst = song.batt_raw - k > worst ? song.batt_raw - k : worst;
        }
        ok("a discharge of 40, under the old filter's 32 too: never more than 2 over the battery", worst <= 2);
        r0 = song.batt_raw;
        for (k = 521; k <= 545; k++)
            for (i = 0; i < 8000; i++)
                song.batt_raw = lnp_bt_filt(k + (i * 7 % 13 - 6));
        ok("a charge of 25 shows (it stayed at 74 %)", r0 <= 522 && song.batt_raw >= 543);
        for (hi = 0, lo = 9999, i = 0; i < 200000; i++) {
            song.batt_raw = lnp_bt_filt(545 + (i * 7 % 13 - 6));
            hi = song.batt_raw > hi ? song.batt_raw : hi, lo = song.batt_raw < lo ? song.batt_raw : lo;
        }
        ok("a still battery with +-6 of noise: the reading does not move", hi == lo);
    }
    printf("%s\n", bad ? "lnp_batt: FAIL" : "lnp_batt: ok");
    return bad != 0;
}
