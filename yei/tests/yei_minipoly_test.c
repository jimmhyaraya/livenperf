/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition: J-MINI's pad POLY (yei_panels_mono.c) on the host.
 *   O-1  INIT: one voice, the lowest key held, no new attack while one is held; its light off
 *   O-2  the pad: chords, its light on; again: one voice as before
 *   O-3  every factory sound: POLY or one note as it was saved until the pad is pressed
 *   cc -O1 -w -pthread -DFELUCCA_JUNO=1 -Ibuild/gen -Ifirmware/src -Itests -o X tests/yei_minipoly_test.c -lm */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
static int cfails;
#define CK(c, ...) do { int ok_ = !!(c); printf("yei minipoly: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); cfails += !ok_; } while (0)
#define T (&trk[0])
static int32_t ob[2 * CTL];
static void go(uint32_t n) { while (n--) mix_block(ob, CTL); }
static uint32_t held(uint32_t *low, int32_t *env)       /* the voices with their key down; the first one's note, envelope */
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        if (T->v[i].active && T->v[i].gate) {
            if (!n)
                *low = T->v[i].note, *env = T->v[i].env_out;
            n++;
        }
    return n;
}
static uint32_t three(uint32_t *a, uint32_t *b, uint32_t *c, int *still)   /* C4, E4 over it, G3 under: what sounds */
{
    int32_t e0, e1;
    uint32_t n;
    trk_note_on(T, 60, 100), go(400), held(a, &e0);
    trk_note_on(T, 64, 100), go(1), held(b, &e1);
    *still = e1 > e0 * 9 / 10;
    trk_note_on(T, 55, 100), go(1);
    n = held(c, &e1);
    *still &= e1 > e0 * 9 / 10;
    trk_note_off(T, 60), trk_note_off(T, 64), trk_note_off(T, 55), go(4000);
    return n;
}
int main(void)
{
    uint32_t a, b, c, n, i, bad;
    int st;
    ysetup();
    yload(YEI_GM * YEI_GSIZE + 3u);
    go(50);
    n = three(&a, &b, &c, &st);
    CK(n == 1 && a == 60 && b == 60 && c == 55 && st && !jr_pn()->pad_lit(15), "O-1 INIT, C4 E4 G3: %u voice, notes %u %u %u, no new attack %d", n, a, b, c, st);
    jr_pad(15);
    n = three(&a, &b, &c, &st);
    CK(n == 3 && jr_pn()->pad_lit(15), "O-2 POLY on: %u voices", n);
    jr_pad(15);
    n = three(&a, &b, &c, &st);
    CK(n == 1 && a == 60 && b == 60 && c == 55 && st && !jr_pn()->pad_lit(15), "O-2 off again: %u voice, notes %u %u %u", n, a, b, c);
    for (i = bad = 0; i < yg_count(YEI_GM); i++) {
        int16_t v, p;
        yload(YEI_GM * YEI_GSIZE + i);
        v = TSEL->p[P_VOICE], p = TSEL->p[P_PRIO];
        ydraw();
        bad += TSEL->p[P_VOICE] != v || TSEL->p[P_PRIO] != p || p != (v != V_POLY) || jr_pn()->pad_lit(15) != (v == V_POLY);
        jr_pad(15);
        bad += (TSEL->p[P_VOICE] == V_POLY) == (v == V_POLY);
    }
    CK(!bad, "O-3 %u sounds as saved until the pad is pressed (%u bad)", i, bad);
    printf(cfails ? "yei minipoly: %d FAIL\n" : "yei minipoly: all ok\n", cfails);
    return cfails != 0;
}
