/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: the FM-1's key scan (hal/fm1_input.h fm1_input_tick) against a model of the panel. Every access to a GPIO
 * register goes through reg(): the two 74HC595 (data, clock, latch), the diode matrix read back on the rows, the four
 * LED lines and a clock that a register access moves on. What a change in the scan's speed must not change:
 *   - each column is selected, whole and alone, once a frame, its LEDs dark while another one is latched, also after a
 *     clock pulse too many (noise): right again within a frame;
 *   - a lit LED is lit nearly all its tick; the glow and the backlight for their own time a frame, on every column;
 *   - the keys and buttons: a press in 2 frames, a release in 8, none lost, none on another key; the knobs' steps.
 * It prints what a tick costs in register accesses and in the time waited for a pulse (the model's: to compare).
 *   cc -O1 -w -Ifirmware/hal -o build/host/lnp_scan_test tests/lnp_scan_test.c */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../firmware/hal/fm1_time.h"
#include "../firmware/hal/fm1_gpio.h"

/* ---- the panel ---- */
#define CYC 360u                                   /* CPU cycles a us; TIMER4: 24 ticks */
#define T_REG 11u                                  /* cycles a register access (a read-modify-write is two; a plain read or
                                                    * write counts as one of those too: fm1__led_lines comes out dear) */
static uint32_t regs[16][16];                      /* port, register / 4 */
static uint64_t cyc;                               /* the CPU's clock */
static uint32_t acc;                               /* register accesses */
static uint32_t pa, sr, sr_out;                    /* PORTA as last seen; the 595s: what they hold, what they show */
static uint32_t key[11];                           /* the matrix: closed rows (packed) of each column */
static uint32_t lines;                             /* the LED lines, as the rows' bits 1..4 */
static uint64_t lines_t;
static uint64_t lit_t[11][6];                      /* cycles each LED was lit */
static uint32_t bad_lit;                           /* the lines on with no column, or two, selected at the latch */
static int fails;

static int col_of(uint32_t w)                      /* the column the 595s select, -1 none or more than one */
{
    int c;
    for (c = 0; c < 11; c++)
        if ((w & 0xFFFFu) == (0xFFFFu ^ (1u << c) ^ (c < 2 ? 1u << (11 + c) : 0u)))
            return c;
    return -1;
}
static void lines_now(void)                        /* the time the lines were as they were */
{
    int c = col_of(sr_out), r;
    for (r = 1; r < 5; r++)
        if (c >= 0 && (lines >> r) & 1u)
            lit_t[c][r] += cyc - lines_t;
    lines_t = cyc;
}
static void settle(void)                           /* what the last write did */
{
    uint32_t a = regs[FM1_PA][FM1_OUT / 4], h = regs[FM1_PH][FM1_OUT / 4], up = a & ~pa, l;
    l = (a >> 9 & 1u) << 1 | (a >> 10 & 1u) << 2 | (h >> 6 & 1u) << 3 | (h >> 9 & 1u) << 4;
    if (l != lines)
        lines_now(), lines = l;
    if (up & 1u << 3)
        sr = (sr << 1 | (a >> 4 & 1u)) & 0xFFFFu;
    if (up & 1u << 1) {
        lines_now();
        bad_lit += lines != 0u;
        sr_out = sr;
    }
    pa = a;
}
static volatile uint32_t *reg(uint32_t p, uint32_t r)
{
    settle();
    cyc += T_REG * (r == FM1_IN ? 1u : 2u);
    acc++;
    if (r == FM1_IN) {                             /* the rows of the selected column: low = closed */
        int c = col_of(sr_out);
        uint32_t k = c < 0 ? 0u : key[c];
        regs[FM1_PA][FM1_IN / 4] = ~((k & 1u) | (k & 0x1Eu) << 4);
        regs[FM1_PB][FM1_IN / 4] = ~((k & 0x20u) << 2);
    }
    return &regs[p][r / 4];
}
static uint32_t waits;
static uint32_t ticks_now(void) { settle(); cyc += T_REG; waits++; return (uint32_t)(cyc * 24u / CYC); }
#undef FM1_PR
#define FM1_PR(p, r) (*reg((p), (r)))
#define fm1_ticks ticks_now
__asm__(".macro cli\n.endm\n.macro sti\n.endm\n.macro csync\n.endm\n");
#include "../firmware/hal/fm1_input.h"

/* ---- the 10 kHz interrupt ---- */
static uint64_t next_t, cost_sum, cost_max;
static uint32_t cost_n, acc_sum, acc_max;
static int wrong_col;
static void tick(void)
{
    uint64_t t0;
    uint32_t a0 = acc;
    if (cyc < next_t)
        cyc = next_t;
    next_t = cyc + 100u * CYC;
    t0 = cyc;
    fm1_input_tick();
    settle();
    wrong_col += col_of(sr_out) != (int)fm1__tick_col;
    cost_sum += cyc - t0, cost_n++;
    cost_max = cyc - t0 > cost_max ? cyc - t0 : cost_max;
    acc_sum += acc - a0;
    acc_max = acc - a0 > acc_max ? acc - a0 : acc_max;
}
static void frames(uint32_t n) { for (n *= FM1_NCOL; n; n--) tick(); }
static void check(const char *what, int ok) { printf("scan: %-96s %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }
static void leds(uint32_t lit, uint32_t glow, uint32_t bg, uint32_t bg_ns)
{
    memset(fm1_led, (int)lit, sizeof fm1_led);
    memset(fm1_led_dim, (int)glow, sizeof fm1_led_dim);
    memset(fm1_led_bg, (int)bg, sizeof fm1_led_bg);
    fm1_led_bg_ns = (uint16_t)bg_ns;
}
static double lo[6], hi[6];                        /* us a frame each row's LEDs were lit: the darkest column, the brightest */
static void measure(uint32_t n)
{
    int c, r;
    frames(3);
    lines_now();
    memset(lit_t, 0, sizeof lit_t);
    cost_sum = cost_max = 0, cost_n = 0, acc_sum = acc_max = 0;
    frames(n);
    lines_now();
    for (r = 1; r < 5; r++)
        for (lo[r] = 1e9, hi[r] = 0, c = 0; c < 11; c++) {
            double us = (double)lit_t[c][r] / CYC / n;
            lo[r] = us < lo[r] ? us : lo[r], hi[r] = us > hi[r] ? us : hi[r];
        }
}
static void cost(const char *what)
{
    printf("scan:   %-60s %6.1f register accesses a tick (most %u), %5.0f cycles (most %u)\n", what,
           (double)acc_sum / cost_n, acc_max, (double)cost_sum / cost_n, (uint32_t)cost_max);
}

int main(void)
{
    uint32_t r, c, id, k, ok;
    char s[160];
    fm1_input_init();
    settle();
    frames(4);
    /* the lights */
    leds(0, 0, 0, 0), measure(50);
    check("nothing lit: dark", hi[1] + hi[2] + hi[3] + hi[4] == 0);
    cost("nothing lit");
    leds(2, 0, 0, 0), measure(50);
    snprintf(s, sizeof s, "a lit LED: %.1f..%.1f us of its 100", lo[1], hi[1]);
    check(s, lo[1] > 88 && hi[1] <= 100 && hi[2] + hi[3] + hi[4] == 0);
    cost("lit LEDs alone");
    for (k = 0; k < 3u; k++) {
        static const uint32_t NS[3] = {500, 1000, 2000};
        leds(2, 4, 8 | 16, NS[k]), measure(50);
        snprintf(s, sizeof s, "the three at once, LIGHTS %u ns: lit %.1f..%.1f, glow %.2f..%.2f, backlight %.2f..%.2f us", NS[k],
                 lo[1], hi[1], lo[2], hi[2], lo[3], hi[3]);
        /* (the pulse's end is seen after a bit or a key: up to ~0.35 us late) */
        check(s, lo[1] > 88 && lo[2] >= 3.9 && hi[2] < 4.5 && lo[3] >= NS[k] / 1000. - .1 && hi[3] < NS[k] / 1000. + .5);
        snprintf(s, sizeof s, "glow and backlight %u ns", NS[k]);
        cost(s);
    }
    leds(2, 4, 0, 0), measure(50);
    snprintf(s, sizeof s, "the glow alone, no LIGHTS: %.2f..%.2f us", lo[2], hi[2]);
    check(s, lo[2] >= 3.9 && hi[2] < 4.5 && hi[3] == 0);
    cost("glow alone");
    leds(2, 0, 4 | 8, 500), measure(50);
    snprintf(s, sizeof s, "the backlight alone, the lowest: %.2f..%.2f us", lo[3], hi[3]);
    check(s, lo[3] >= .4 && hi[3] < 1. && hi[4] == 0);
    cost("backlight 500 ns alone");
    check("each column whole and alone at every latch, the lines dark", !wrong_col && !bad_lit);
    /* every key, one at a time, under each kind of light */
    for (k = 0; k < 2u; k++) {
        leds(2, k ? 4 : 0, k ? 8 : 0, 1000);
        frames(12);
        for (ok = 1, id = 0; id < FM1_NKEY; id++) {
            uint64_t want = (uint64_t)1 << id, got;
            uint32_t n;
            for (c = 0; c < 11; c++)
                for (r = 1; r < 5; r++)
                    if (FM1_KEYMAP[r][c] == (int)id)
                        key[c] |= 1u << r;
            for (n = 0; n < 40u && !(fm1_in.notes | fm1_in.buttons); n++)
                tick();
            got = (uint64_t)fm1_in.notes << 14 | fm1_in.buttons;
            ok &= got == want && n >= FM1_NCOL && n <= 2u * FM1_NCOL;
            frames(3);
            ok &= ((uint64_t)fm1_in.notes << 14 | fm1_in.buttons) == want;
            memset(key, 0, sizeof key);
            for (n = 0; n < 200u && (fm1_in.notes | fm1_in.buttons); n++)
                tick();
            ok &= n > 7u * FM1_NCOL && n <= 9u * FM1_NCOL;
        }
        check(k ? "every key and button, glow and backlight on: pressed in 2 frames, let go in 8, no other one"
                : "every key and button, no glow: pressed in 2 frames, let go in 8, no other one", ok);
    }
    /* one stray sample plays nothing; ten keys at once */
    fm1_input_note_edges();
    key[4] = 1u << 3, frames(1), key[4] = 0, frames(3);
    check("a key closed for one frame: nothing", !fm1_in.notes && !fm1_input_note_edges());
    for (c = 0; c < 11; c++)
        key[c] = 1u << 3;
    frames(3);
    check("eleven keys at once (PA7's row)", fm1_in.notes == 0x7FFu << 9 && fm1_input_note_edges() == 0x7FFu << 9);
    memset(key, 0, sizeof key), frames(12);
    /* the knobs: five clicks each way, 2 frames a transition */
    for (ok = 1, k = 0; k < FM1_NENC; k++) {
        static const uint8_t CW[4] = {0, 1, 3, 2};
        const uint8_t *m = FM1_ENC[k];
        int dir, i;
        for (dir = 1; dir >= -1; dir -= 2) {
            uint32_t e;
            for (i = 1; i <= 20; i++) {
                uint32_t st = CW[(uint32_t)(dir * i) & 3u];
                key[m[0]] = (key[m[0]] & ~(1u << m[1])) | (st >> 1) << m[1];
                key[m[2]] = (key[m[2]] & ~(1u << m[3])) | (st & 1u) << m[3];
                frames(2);
            }
            frames(2);
            for (e = 0; e < FM1_NENC; e++)
                ok &= fm1_enc_take(e) == (e == k ? 5 * dir : 0);
        }
    }
    check("every knob: five clicks each way, no other one moves", ok);
    /* a clock pulse too many (noise) */
    for (ok = 1, k = 0; k < 11u; k++) {
        uint32_t n;
        while (fm1__tick_col != k)
            tick();
        sr = (sr << 1 | 1u) & 0xFFFFu;
        for (n = 0; n < FM1_NCOL; n++)
            tick();
        wrong_col = 0;
        frames(2);
        ok &= !wrong_col;
    }
    check("a clock pulse too many: the columns right again within a frame", ok);
    printf("scan: %d failures\n", fails);
    return fails != 0;
}
