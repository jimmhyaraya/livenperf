/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition: J-B3's panel as the console's (yei_panels_b3.c) on the host.
 *   P-1  looking at a sound of before (every page and screen) changes nothing of it; a control at its end neither; the first
 *        that moves makes it the console's, once, with every other control where it was shown, and marks it edited
 *   P-2  every knob end to end, up and down, on the 24 factory sounds: in range, both ends reached, the text its value
 *   P-3  the pads: each its tablet alone, there and back, its light with it; the free ones nothing
 *   P-4  the faders: BARS, the first four drawbars: they take over where the sound is, and set 0 .. 8 from end to end
 *   P-5  random turns, pads and faders on random sounds: in range, a render in bounds
 * With a directory: the screens. cc -O1 -w -pthread -Ibuild/gen -Ifirmware/src -Itests -o X tests/yei_b3panel_test.c -lm */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
static int cfails;
#define CK(c, ...) do { int ok_ = !!(c); printf("yei b3panel: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); cfails += !ok_; } while (0)
static uint16_t px(int32_t k) { uint16_t v = host_screen[k]; return (uint16_t)(v >> 8 | v << 8); }
static uint32_t R = 12345;
static uint32_t rnd(uint32_t n) { R = R * 1664525u + 1013904223u; return (R >> 8) % n; }
static void kturn(uint32_t k, int32_t s) { fm1_ms += 200; jr_turn(k, s); jr_glide_run(); }
static void page(uint32_t pg) { jr_page = (uint8_t)pg; jr_pads = jr_pk = jr_arpg = jr_plv = 0; jr_view_t = 0; jr_pshown = jr_pn(); }
static int32_t shown(uint32_t k, char *v) { char n[16]; return jr_kshow(k, n, v); }
static void load(uint32_t pr) { yload(YEI_GH * YEI_GSIZE + pr); jr_dirty = 0; }
static int in_range(const track_t *t)
{
    uint32_t k;
    if (t->p[TONE_LAW] != 2)
        return t->p[TONE_LAW] == 1;
    for (k = 0; k < 9u; k++)
        if (t->p[B3_BAR(k)] < 0 || t->p[B3_BAR(k)] > 8)
            return 0;
    return t->p[B3_VSEL] >= 0 && t->p[B3_VSEL] <= 5 && t->p[B3_PERC] >= 0 && t->p[B3_PERC] < 32 && t->p[P_E6] >= 0 && t->p[P_E6] <= 127 &&
           t->p[P_LEVEL] >= 0 && t->p[P_LEVEL] <= 127;
}
/* the eleven knobs' texts and the seven pads' lights */
static void look(char s[11][24], int *l)
{
    uint32_t k;
    for (k = 0; k < 11u; k++)
        page(k / 8u), shown(k % 8u, s[k]);
    for (k = 0; k < 7u; k++)
        l[k] = jr_pn()->pad_lit((int)k);
}

int main(int argc, char **argv)
{
    static int16_t before[P_COUNT];
    static char s0[11][24], s1[11][24];
    int l0[7], l1[7];
    uint32_t i, k, pr, bad, n;
    track_t *t;
    char v[24];
    ydir = argc > 1 ? argv[1] : ".";
    ysetup();
    t = TSEL;
    for (pr = bad = n = 0; pr < 24u; pr++)              /* P-1 */
        for (i = 0; i < 18u + 4u; i++) {
            load(pr);
            memcpy(before, t->p, sizeof before);
            for (k = 0; k < 3u; k++)
                page(k), ydraw();
            jr_pads = 1, ydraw(), jr_pads = 0;
            jr_plv = 1, ydraw(), jr_plv = 0;
            look(s0, l0);
            for (k = 0; k < 10u; k++) {                 /* (at their ends: K at 8 up, at 0 down) */
                page(k / 8u);
                if (k != 9u && (!strcmp(s0[k], "8") || !strcmp(s0[k], "0")))
                    kturn(k % 8u, s0[k][0] == '8' ? 1 : -1);
            }
            bad += memcmp(before, t->p, sizeof before) != 0 || jr_dirty;
            if (i < 10u)
                page(i / 8u), kturn(i % 8u, !strcmp(s0[i], "8") || !strcmp(s0[i], "C3") ? -1 : 1);
            else if (i < 17u && jr_pn()->pad[i - 10u].name)
                jr_pad(i - 10u);
            else if (i >= 18u)
                jr_pn()->adsr(t, i - 18u, atoi(s0[i - 18u]) ? 0 : 127);
            else
                continue;
            n++;
            look(s1, l1);
            for (k = 0; k < 11u; k++)
                bad += (strcmp(s0[k], s1[k]) != 0) != (i < 10u ? k == i : i >= 18u && k == i - 18u);
            for (k = 0; k < 7u; k++)
                bad += (l0[k] != l1[k]) != (i >= 10u && i < 17u && k == i - 10u);
            bad += t->p[TONE_LAW] != 2 || !jr_dirty || !in_range(t);
        }
    CK(!bad, "P-1 a sound of before, looked at: as it was; %u first moves: the console's, only what moved moves (%u bad)", n, bad);
    for (pr = bad = 0; pr < 24u; pr++)                  /* P-2 */
        for (k = 0; k < 11u; k++) {
            uint32_t end = k == 9u ? 5u : 8u;
            load(pr);
            page(k / 8u);
            for (i = 0; i < 20u; i++)
                kturn(k % 8u, k == 10u ? -20 : -1);
            shown(k % 8u, v);
            bad += strcmp(v, k == 9u ? "V1" : k == 10u ? "0.0" : "0") != 0;
            for (i = 0; i < 20u; i++) {
                kturn(k % 8u, k == 10u ? 20 : 1), bad += !in_range(t);
                shown(k % 8u, v);
                bad += k < 9u && atoi(v) != (int)(i + 1u < end ? i + 1u : end);
            }
            shown(k % 8u, v);
            bad += strcmp(v, k == 9u ? "C3" : k == 10u ? "10.0" : "8") != 0;
        }
    CK(!bad, "P-2 the eleven knobs from end to end, 24 sounds (%u bad)", bad);
    for (pr = bad = 0; pr < 24u; pr++)                  /* P-3 */
        for (k = 0; k < 15u; k++) {
            int has = jr_pn()->pad[k].name != 0;
            load(pr);
            look(s0, l0);
            jr_pad(k);
            look(s1, l1);
            for (i = 0; i < 7u; i++)
                bad += (l0[i] != l1[i]) != (has && i == k);
            bad += has != (k < 7u && k != 2u) || memcmp(s0, s1, sizeof s0) != 0 || jr_dirty != has;
            jr_pad(k);
            look(s1, l1);
            bad += memcmp(l0, l1, sizeof l0) != 0;
        }
    CK(!bad, "P-3 the pads, their lights (%u bad)", bad);
    for (pr = bad = 0; pr < 24u; pr++)                  /* P-4 */
        for (k = 0; k < 4u; k++) {
            int32_t at, x;
            load(pr);
            at = jr_adsr(t, k);
            jr_fseed(k, at > 60 ? 0 : 127);
            jr_fader(k, at > 60 ? 10u : 117u);          /* not there yet */
            bad += t->p[TONE_LAW] == 2;
            jr_fader(k, (uint32_t)at);                  /* there */
            for (x = 0; x <= 127; x++) {
                jr_fader(k, (uint32_t)x);
                bad += drw_level(yb3_p(t), 0) > 8 || yb3_p(t)[B3_BAR(k)] != (x * 8 + 63) / 127 || !in_range(t);
                bad += atoi(jr_val) != (x * 8 + 63) / 127;
            }
        }
    jr_view = 2, jr_view_t = 50, ydraw(), yshot("jb3_faders");
    for (k = 0; k < 9u; k++) {                          /* (the handle where the fader is, from the bottom to the top) */
        int32_t x = (int32_t)(k * 127u + 4u) / 8, y;
        load(0);
        jr_fseed(0, (uint32_t)jr_adsr(t, 0));
        jr_fader(0, (uint32_t)jr_adsr(t, 0));
        jr_fader(0, (uint32_t)x);
        jr_view = 2, jr_view_t = 50, ydraw();
        y = JR_HEAD_H + JR_BAND_H + JR_BAR_Y + (127 - jr_adsr(t, 0)) * (JR_BAR_H - 18) / 127 + 6;
        bad += px(y * 240 + 34) != JR_AMBER || (k && px((JR_HEAD_H + JR_BAND_H + JR_BAR_Y + JR_BAR_H - 12) * 240 + 34) == JR_AMBER);
    }
    CK(!bad && !strcmp(jr_fbn(), "BARS"), "P-4 the faders: BARS, taken over at the sound's, 0 .. 8 (%u bad)", bad);
    for (n = bad = 0; n < 4000u; n++) {                 /* P-5 */
        if (n % 40u == 0u)
            load(rnd(24u));
        if (n % 10u == 0u)
            page(rnd(3u));
        switch (rnd(3u)) {
        case 0: kturn(rnd(8u), (int32_t)rnd(9u) - 4); break;
        case 1: jr_pad(rnd(15u)); break;
        default: jr_fader(rnd(4u), rnd(128u));
        }
        bad += !in_range(t);
        if (n % 100u == 99u)
            ydraw();
    }
    CK(!bad, "P-5 %u random moves: in range (%u bad)", n, bad);
    printf(cfails ? "yei b3panel: %d FAIL\n" : "yei b3panel: all ok\n", cfails);
    return cfails != 0;
}
