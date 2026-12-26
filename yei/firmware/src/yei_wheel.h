/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The mod wheel's reading to 0 .. 127 (main.c smk_wheels; tests/yei_stuck_test.c). Up is a lower one: raw ~629 .. 474 on one
 * unit. Its range is learnt as it plays, for each unit has its own; its rest is the higher end. Taken at once, a lone false
 * reading (the faders have them too), or the wheel pushed on against its stop, moved that end for good: from then on the
 * wheel at rest was a little way up, a vibrato on every sound until power-off (JJ, 26-Dec, J-OBX, whose wheel goes to 8.8
 * semitones). So an end moves only to a reading that stays: the rest 1 s, the top 60 ms */
#ifndef YEI_WHEEL_H
#define YEI_WHEEL_H
enum { WH_DEAD = 12, WH_LO = 485, WH_HI = 615, WH_REST = 575, WH_STEADY = 3, WH_REST_MS = 1000, WH_TOP_MS = 60 };
typedef struct {
    int32_t lo, hi, at;        /* the ends (0: no reading yet); where the reading past one of them stands */
    uint32_t since;            /* .. since when, ms */
} yei_wheel_t;
static uint32_t yei_wheel_mod(yei_wheel_t *w, int32_t m, uint32_t ms)
{
    int32_t r;
    if (!w->hi) {
        w->lo = m < WH_LO ? m : WH_LO;
        w->hi = m > WH_REST ? m : WH_HI;                /* (at power-on it is most likely at rest: its own rest) */
        w->at = m;
        w->since = ms;
    }
    if (m - w->at > WH_STEADY || w->at - m > WH_STEADY)
        w->at = m, w->since = ms;
    if (m > w->hi && ms - w->since >= WH_REST_MS)
        w->hi = m;
    if (m < w->lo && ms - w->since >= WH_TOP_MS)
        w->lo = m;
    r = w->hi - m - WH_DEAD;
    if (r <= 0)
        return 0;
    r = r * 127 / (w->hi - w->lo - WH_DEAD);
    return r > 127 ? 127u : (uint32_t)r;
}
#endif
