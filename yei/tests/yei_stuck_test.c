/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* What a control leaves behind (JJ, 26-Dec: a vibrato on J-OBX's sounds that only power-off took away): after the mod wheel, a
 * CC 1, PULL ON and PULL FOR SAW, HOLD, DUAL, SPLIT and DOUBLE, a sound of each synth is as from power-on: its parameters, its
 * levers, the second layer and its sends, the notes it plays. And the wheel's reading (yei_wheel.h): a lone false one, or a
 * push against its stop, does not move its rest */
#define YEI_WHEELS 1
#define YEI_RENDER_LIB 1
#include "yei_render.c"
#include "yei_wheel.h"
static int bad;
static int32_t o[2 * CTL];
static void ok(int c, const char *s, const char *w)
{
    if (!c)
        bad++, printf("yei stuck: %s after %s   FAIL\n", s, w);
}
static void run(uint32_t n)
{
    while (n--) {
        mix_block(o, CTL);
        fm1_ms += 1u;
        if (!(n & 7u))
            pair_poll(0);
    }
}
static void ld(uint32_t g) { yload(g); run(700); }
/* what a sound is, but for the clocks that never stop: the parts' values, the levers, what sounds */
enum { ST_N = P_COUNT + 11 + NVOICE };
static int32_t st[2][ST_N + 1];
static void state(void)
{
    uint32_t i, k, j;
    for (k = 0; k < 2u; k++) {
        const track_t *t = &trk[k];
        for (i = 0; i < P_COUNT; i++)                   /* (of LOWER, silent now: what still costs or sounds) */
            st[k][i] = k == 0u || i == P_REV || i == P_DLY || i == P_MUTE ? t->p[i] : 0;
        j = P_COUNT;
        st[k][j++] = k ? 0 : t->engine, st[k][j++] = t->mw, st[k][j++] = t->at, st[k][j++] = t->ex_off, st[k][j++] = t->nheld;
        st[k][j++] = t->armp, st[k][j++] = t->aholdp, st[k][j++] = midi_bend_target[k], st[k][j++] = obx_bend[k];
        st[k][j++] = ju8_bend[k], st[k][j++] = k ? ju8_pair : pair_mode();
        for (i = 0; i < NVOICE; i++)
            st[k][j++] = t->v[i].active;
    }
}
static void same(const int32_t r[2][ST_N + 1], uint32_t g, const char *w)
{
    uint32_t k, i;
    state();
    for (k = 0; k < 2u; k++)
        for (i = 0; i < ST_N; i++)
            if (st[k][i] != r[k][i]) {
                bad++;
                printf("yei stuck: preset %u after %s: part %u, %s %u: %d, from power-on %d   FAIL\n", g, w, k,
                       i < P_COUNT ? "parameter" : "state", i < P_COUNT ? i : i - P_COUNT, st[k][i], r[k][i]);
                return;
            }
}
static void keys(int on)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        midi_note_event(0, 48 + 5 * i, on ? 100 : 0);
}
static void wheel(uint32_t v) { smk_modw = (uint8_t)v; run(4); }
static uint32_t knob_sw(uint32_t b, uint32_t v) { TSEL->p[OBX_MSW] = (int16_t)(v ? TSEL->p[OBX_MSW] | b : TSEL->p[OBX_MSW] & ~b); return 0; }

int main(void)
{
    static const uint16_t G[] = {0, 266, 362, 398, 469, 590, 640, 835, 929, 965};
    static const char *const W[] = {"nothing", "the wheel", "a CC 1", "PULL ON and SAW", "HOLD", "DOUBLE", "SPLIT (J-OBX)", "DUAL",
                                    "SPLIT (J-8)"};
    static int32_t ref[NELEM(G)][2][ST_N + 1];
    uint32_t w, i;
    yei_wheel_t q = {0};
    ysetup();
    ydir = ".";
    fm1_in.notes = 0;
    kb_boot_hold = 0;
    song.master_q12 = 2000;
    fm1_ms = 1000;
    for (i = 0; i < NELEM(G); i++)
        ld(G[i]), state(), memcpy(ref[i], st, sizeof st);
    for (w = 0; w < NELEM(W); w++)
        for (i = 0; i < NELEM(G); i++) {
            if ((w == 5u || w == 6u ? 929 : w > 6u ? 835 : 0) == G[i])
                continue;                               /* (a pair made by hand stays in its own synth) */
            ld(w == 7u || w == 8u ? 880 : 929);
            switch (w) {
            case 1: keys(1), wheel(90), run(60), wheel(0), keys(0); break;
            case 2: midi_event(0xB0u, 0, 1, 40), keys(1), run(700), keys(0); break;
            case 3: knob_sw(3, 1), keys(1), run(60), keys(0); break;
            case 4: TSEL->p[P_AHOLD] = 1, keys(1), run(60), keys(0), run(60), TSEL->p[P_AHOLD] = 0, run(8); break;
            case 5: case 7: pair_press(1), run(60), keys(1), run(60), keys(0); break;
            case 6: case 8: pair_press(2), run(60), keys(1), run(60), keys(0); break;
            default: break;
            }
            ld(G[i]);
            run(3000);
            same(ref[i], G[i], W[w]);
        }
    /* the wheel: at rest 605; one false reading, smoothed as the scan does it; the wheel pushed on for 0.4 s; its whole way */
    {
        uint32_t ms = 5000, m = 0;
        int32_t r = 605 * 16;
#define RD(raw, n) do { uint32_t z_; for (z_ = 0; z_ < (n); z_++) r += ((raw) * 16 - r) / 4, m = yei_wheel_mod(&q, r / 16, ms), ms += 3; } while (0)
        RD(605, 700); ok(m == 0, "the wheel", "power-on");
        RD(1023, 1); RD(605, 400); ok(m == 0, "the wheel", "a false reading up");
        RD(0, 1); RD(605, 400); ok(m == 0, "the wheel", "a false reading down");
        RD(625, 130); RD(605, 400); ok(m == 0, "the wheel", "a push against its stop");
        RD(597, 400); ok(m == 0, "the wheel", "its rest 8 lower");
        RD(470, 60); ok(m == 127, "the wheel at the top", "all its way");
        RD(605, 60); ok(m == 0, "the wheel", "all its way and back");
        RD(560, 400); ok(m > 10 && m < 60, "the wheel a third up", "it");
        q.hi = 0; RD(560, 1); RD(605, 60); ok(m == 0, "the wheel", "power-on with it up");
    }
    printf("yei stuck: %s\n", bad ? "FAIL" : "all ok");
    return bad != 0;
}
