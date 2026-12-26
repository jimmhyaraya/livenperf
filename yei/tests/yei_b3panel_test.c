/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition: J-B3's panel as the console's (yei_panels_b3.c) on the host.
 *   P-1  looking at a sound of before (every page and screen) changes nothing of it; a control at its end neither; the first
 *        that moves makes it the console's, once, with every other control where it was shown, and marks it edited
 *   P-2  every knob end to end, up and down, on the 24 factory sounds: in range, both ends reached, the text its value
 *   P-3  the pads: each its tablet alone, there and back, its light with it; the free ones nothing
 *   P-4  the faders: BARS, the first four drawbars: they take over where the sound is, and set 0 .. 8 from end to end
 *   P-5  random turns, pads and faders on random sounds: in range, a render in bounds
 *   P-6  QA YB3-1, YB3-2: under a held chord, a sound picked, before's or the console's: the next note starts no sharper than
 *        that sound's own; the first control that moves, SPREAD at 0 and at 90, no sharper than the chord's own start
 *   P-7  LESLIE slow, stop, fast, the last three pads: one of them lit, always; a sound stored with an INSERT too
 *   P-8  the wheel, the expression pedal once it has been at the top, until another sound or synth; -26 dB at the bottom, -14
 *        for the bass; no step while it moves; a MIDI pedal (CC 11) as it was
 *   P-9  a sound stored with an INSERT: INS on pad 13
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
static int32_t shown(uint32_t k, char *v) { char n[JR_KN]; return jr_kshow(k, n, v); }
static void load(uint32_t pr) { yload(YEI_GH * YEI_GSIZE + pr); jr_dirty = 0; }
static int in_range(const track_t *t)
{
    uint32_t k;
    if (t->p[TONE_LAW] != 2)
        return 0;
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

/* the sharpest corner of the output (4th difference) in n blocks */
static double corner(uint32_t n)
{
    static double h[2][5];
    static int32_t o[2 * CTL];
    double m = 0;
    uint32_t i, c, j;
    while (n--) {
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            double *q = h[i & 1u], d;
            for (j = 4; j; j--)
                q[j] = q[j - 1u];
            q[0] = o[i];
            d = fabs(q[0] - 4 * q[1] + 6 * q[2] - 4 * q[3] + q[4]);
            m = d > m ? d : m;
        }
    }
    return m;
}
static void chord(int on)
{
    static const uint8_t K[4] = {36, 48, 55, 60};
    uint32_t i;
    for (i = 0; i < 4u; i++)
        midi_in_q[mi_w++ % MQ] = (on ? 0x09u | 0x90u << 8 : 0x08u | 0x80u << 8) | (uint32_t)K[i] << 16 | (on ? 110u << 24 : 0u);
}
/* the chord's own start, the sharpest of twelve: when its contacts close against the wheels is chance */
static double start_of(void)
{
    double m = 0, d;
    uint32_t i;
    for (i = 0; i < 48u; i++) {                         /* (a peak is chance: the phases) */
        chord(0), corner(1500u + i * 37u), chord(1), d = corner(40u);
        m = d > m ? d : m;
    }
    chord(0), corner(1500u);
    return m;
}
static void dress(track_t *t, uint32_t law, uint32_t s)
{
    static const char *const B[4] = {"888888888", "888000000", "008000000", "800000568"};
    uint32_t i;
    t->p[P_REV] = t->p[P_DLY] = t->p[P_CHOR] = 0;
    if (law < 2u)
        return;
    for (i = 0; i < 9u; i++)
        t->p[B3_BAR(i)] = (int16_t)(B[s % 4u][i] - '0');
    t->p[B3_VON] = s % 3u > 0u, t->p[B3_VSEL] = (int16_t)(s % 6u), t->p[B3_PERC] = (int16_t)(s % 8u);
    t->p[TONE_LAW] = 2, t->p[P_E6] = s % 2u ? 90 : 0;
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
        for (i = 0; i < 19u + 4u; i++) {
            load(pr);
            memcpy(before, t->p, sizeof before);
            for (k = 0; k < 3u; k++)
                page(k), ydraw();
            jr_pads = 1, ydraw(), jr_pads = 0;
            jr_plv = 1, ydraw(), jr_plv = 0;
            look(s0, l0);
            for (k = 0; k < 11u; k++) {                 /* (at their ends: K at 8 up, at 0 down) */
                page(k / 8u);
                if (k == 10u ? !t->p[P_E6] || t->p[P_E6] == 127 : k != 9u && (!strcmp(s0[k], "8") || !strcmp(s0[k], "0")))
                    kturn(k % 8u, k == 10u ? (t->p[P_E6] ? 1 : -1) : s0[k][0] == '8' ? 1 : -1);
            }
            if (!before[P_E6] || before[P_E6] == 127)
                jr_dirty = 0;                           /* (a plain knob marks the sound edited at its end too, on every synth) */
            bad += memcmp(before, t->p, sizeof before) != 0 || jr_dirty;
            if (i < 11u)
                page(i / 8u), kturn(i % 8u, i == 10u ? (t->p[P_E6] > 60 ? -8 : 8) : !strcmp(s0[i], "8") || !strcmp(s0[i], "C3") ? -1 : 1);
            else if (i < 18u && jr_pn()->pad[i - 11u].name)
                jr_pad(i - 11u);
            else if (i >= 19u)
                jr_pn()->adsr(t, i - 19u, atoi(s0[i - 19u]) ? 0 : 127);
            else
                continue;
            n++;
            look(s1, l1);
            for (k = 0; k < 11u; k++)
                bad += (strcmp(s0[k], s1[k]) != 0) != (i < 11u ? k == i : i >= 19u && k == i - 19u);
            for (k = 0; k < 7u; k++)
                bad += (l0[k] != l1[k]) != (i >= 11u && i < 18u && k == i - 11u);
            bad += t->p[TONE_LAW] != 2 || !jr_dirty || !in_range(t);
        }
    CK(!bad, "P-1 a sound looked at: as it was; %u first moves: only what moved moves (%u bad)", n, bad);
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
        for (k = 0; k < 13u; k++) {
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
            jr_fader(k, (uint32_t)at);                  /* there */
            for (x = 0; x <= 127; x++) {
                jr_fader(k, (uint32_t)x);
                bad += drw_level(t->p, 0) > 8 || t->p[B3_BAR(k)] != (x * 8 + 63) / 127 || !in_range(t);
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
        y = JR_HEAD_H + JR_BAND_HC + JR_BAR_Y + (127 - jr_adsr(t, 0)) * (JR_BAR_H - 18) / 127 + 6;
        bad += px(y * 240 + 34) != JR_AMBER || (k && px((JR_HEAD_H + JR_BAND_HC + JR_BAR_Y + JR_BAR_H - 12) * 240 + 34) == JR_AMBER);
    }
    CK(!bad && !strcmp(jr_fbn(), "BARS"), "P-4 the faders: BARS, taken over at the sound's, 0 .. 8 (%u bad)", bad);
    for (n = bad = 0; n < 4000u; n++) {                 /* P-5 */
        if (n % 40u == 0u)
            load(rnd(24u));
        if (n % 10u == 0u)
            page(rnd(3u));
        switch (rnd(3u)) {
        case 0: kturn(rnd(8u), (int32_t)rnd(9u) - 4); break;
        case 1: jr_pad(rnd(16u)); break;
        default: jr_fader(rnd(4u), rnd(128u));
        }
        bad += !in_range(t);
        if (n % 100u == 99u)
            ydraw();
    }
    CK(!bad, "P-5 %u random moves: in range (%u bad)", n, bad);
    smk_master = 1023, song.master_q12 = 1600;          /* P-6: what leaves the mix */
    {
        double w = 0, x, a, h;
        for (n = bad = 0; n < 96u; n++) {
            uint32_t s = n % 24u, to = 1u + (n / 24u & 1u);
            jr_load_q(YEI_GH * YEI_GSIZE + s, 1), dress(t, 1u + n / 48u, s);
            corner(380), chord(1), corner(1300), h = corner(100);
            jr_load_q(YEI_GH * YEI_GSIZE + (s + 5u) % 24u, 1), dress(t, to, s + 1u);
            x = corner(46), a = start_of();
            a = h > 2 * a ? h / 2 : a;                  /* (no sharper than the held chord was, as it fades) */
            w = x / a > w ? x / a : w, bad += x > 2 * a || a < 4;
        }
        CK(!bad, "P-6 a sound picked under a chord, 96: at most %.1f of its own start (%u bad)", w, bad);
    }
    for (pr = bad = 0; pr < 24u; pr++)                  /* P-7 */
        for (n = 0; n < 9u; n++) {
            static const uint8_t ROT[3] = {1, 0, 2};
            uint32_t was = n / 3u, to = n % 3u;
            load(pr);
            t->p[P_ITYPE] = pr & 1u;
            t->p[P_E7] = ROT[was];
            jr_pad(13u + to);
            bad += t->p[P_E7] != ROT[to] || t->p[P_ITYPE] != (int32_t)(pr & 1u);
            for (k = 0; k < 3u; k++) {
                uint32_t on;
                bad += jr_pn()->pad_lit(13 + (int)k) != (k == to);
                (void)jr_pad_col(jr_pn(), 13u + k, &on);
                bad += (on != 0) != (k == to);
            }
        }
    CK(!bad, "P-7 LESLIE slow, stop, fast: one lit, always (%u bad)", bad);
    {
        double a, m, w = 0, f[2][2];
        uint32_t j;
        yload(3), t->mw = 0, corner(20);
        load(0), corner(20);
        bad = ORG_EXPR(t) != 127;                       /* the wheel down, never moved */
        t->mw = 2, corner(4), t->mw = 0, corner(4), bad += ORG_EXPR(t) != 127;
        load(5), corner(20), bad += ORG_EXPR(t) != 127;
        t->mw = 40, corner(4), t->mw = 110, corner(4), bad += ORG_EXPR(t) != 127;     /* not at the top yet */
        t->mw = 125, corner(4), t->mw = 40, corner(4), bad += ORG_EXPR(t) != 40;      /* from there on, it has it */
        t->mw = 0, corner(4), bad += ORG_EXPR(t) != 0;
        load(7), corner(20), bad += ORG_EXPR(t) != 127;                               /* another sound: at full */
        t->mw = 30, corner(4), bad += ORG_EXPR(t) != 127;
        t->mw = 127, corner(4), t->mw = 30, corner(4), bad += ORG_EXPR(t) != 30;
        yload(3), corner(20), bad += t->ex_off != 0;
        load(0), corner(20), bad += ORG_EXPR(t) != 127;
        CK(!bad, "P-8 the wheel: its pedal once at the top, given back with another sound or synth (%u bad)", bad);
        yload(3), t->ex_off = 60, corner(4);            /* QA YR-2: a MIDI pedal half down goes through J-B3 as it was */
        load(0), corner(4), bad += t->ex_off != 60;
        t->mw = 127, corner(4), t->mw = 20, corner(4), bad += ORG_EXPR(t) != 20;
        load(2), corner(4), bad += t->ex_off != 60;
        t->mw = 127, corner(4), t->mw = 20, corner(4), t->ex_off = 90, corner(4), bad += t->ex_off != 90;
        yload(3), corner(4), bad += t->ex_off != 90;
        t->ex_off = 0, t->mw = 0;
        CK(!bad, "P-8 .. a MIDI pedal keeps its place through J-B3 (%u bad)", bad);
        for (k = 0; k < 2u; k++)                        /* the bass alone, the treble alone, up and down */
            for (j = 0; j < 2u; j++) {
                static int32_t o[2 * CTL];
                uint32_t i;
                load(0), t->p[P_E7] = 0, t->p[P_E6] = 0, t->p[B3_VON] = 0, t->p[B3_PERC] = 0;
                for (i = 0; i < 9u; i++)
                    t->p[B3_BAR(i)] = i == (k ? 7u : 0u) ? 8 : 0;
                t->mw = 60, corner(4), t->mw = 127, corner(4), t->mw = j ? 0 : 127, corner(400);
                midi_in_q[mi_w++ % MQ] = 0x09u | 0x90u << 8 | (k ? 84u : 36u) << 16 | 110u << 24;
                corner(400);
                for (a = 0, n = 0; n < 700u; n++)
                    for (mix_block(o, CTL), i = 0; i < 2u * CTL; i++)
                        a += (double)o[i] * o[i];
                f[k][j] = 10 * log10(a + 1);
                midi_in_q[mi_w++ % MQ] = 0x08u | 0x80u << 8 | (k ? 84u : 36u) << 16;
                corner(1400);
            }
        a = f[0][1] - f[0][0], m = f[1][1] - f[1][0];
        CK(a < -13 && a > -17 && m < -24 && m > -27, "P-8 .. at the bottom: C1 at 16' %.1f dB, C6 at 1 1/3' %.1f", a, m);
        for (n = 0; n < 24u; n++) {                     /* swept end to end in ~90 ms, up and down, under a chord */
            load(n);
            t->mw = 60, corner(4), t->mw = 127, corner(400), chord(1), corner(300);
            a = corner(1700);                           /* (a turn of the horn on SLOW) */
            for (m = 0, k = 0; k < 512u; k++) {
                double x;
                t->mw = (uint8_t)(k & 128u ? 127u - (k & 127u) : 0) + (uint8_t)(k & 128u ? 0 : k & 127u);
                x = corner(1), m = x > m ? x : m;
            }
            w = m / a > w ? m / a : w;
            chord(0), corner(1400);
        }
        CK(w < 1.5, "P-8 .. swept under a chord, 24 sounds: the sharpest corner %.2f of the held chord's own", w);
        t->mw = 0;
    }
    {   /* a sound stored with an INSERT: INS on pad 13, free on this panel; the Leslie's three stay as they are */
        int16_t was;
        load(0);
        bad = jr_pad_def(jr_pn(), 12u)->name != 0;
        TSEL->p[P_ITYPE] = 2;
        bad += !jr_pad_def(jr_pn(), 12u)->lab || strcmp(jr_pad_def(jr_pn(), 12u)->lab, "INS") || strcmp(jr_pad_def(jr_pn(), 15u)->name, "LESLIE FAST");
        was = TSEL->p[P_E7];
        jr_pad(12), bad += TSEL->p[P_ITYPE] != 0 || TSEL->p[P_E7] != was;
        jr_pad(12), bad += TSEL->p[P_ITYPE] != 2 || TSEL->p[P_E7] != was;
        CK(!bad, "P-9 a sound with an INSERT: INS on pad 13, out and back (%u bad)", bad);
        if (argc > 1)
            jr_pads = 1, jr_page = 2, ui.force = 1, ydraw(), yshot("b3_ins");
    }
    printf(cfails ? "yei b3panel: %d FAIL\n" : "yei b3panel: all ok\n", cfails);
    return cfails != 0;
}
