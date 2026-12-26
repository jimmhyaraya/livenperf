/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition: J-CZ1's complete panel (yei_panels_cz.c) on the host.
 *   P-1  looking at an older sound (every page, every screen) changes nothing of it; the first knob or pad of the tone's
 *        makes it complete as cz_convert has it, once, and marks it edited; the vibrato's and the portamento's do not
 *   P-2  every knob end to end, up and down, on the 64 factory sounds: in range at each step, both ends reached, the text
 *        shown its value; crossings: SUSTAIN and END at any step, FIRST and SECOND never both from 6 .. 8
 *   P-3  the pads: those that choose open their page with their knob and one alone is lit; LINE SELECT one of four; RING and
 *        NOISE one or none, and not with one line
 *   P-4  the faders: they read what they set; the steps' differences and the lines' stay; nothing past 0 .. 99
 *   P-5  random turns, pads and faders on random sounds: every value in range, a render in bounds
 *   P-6  only what changed is drawn: a page drawn by its cells is the same as drawn whole
 * With a directory: the screens. cc -O1 -w -pthread -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_czpanel_test ... */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
static int cfails;
#define CK(c, ...) do { int ok_ = !!(c); printf("yei czpanel: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); cfails += !ok_; } while (0)
static uint32_t R = 12345;
static uint32_t rnd(uint32_t n) { R = R * 1664525u + 1013904223u; return (R >> 8) % n; }

static int in_range(const track_t *t)
{
    const cz_tone_t *q = CZ_TONE(t);
    uint32_t i, k;
    if (!CZ_ISFULL(t->p))
        return 1;
    for (i = 0; i < YZ_NV; i++)
        if (t->p[YZ_P[i]] < (i == 4u) || t->p[YZ_P[i]] > YZ_MAX[i])
            return 0;
    for (k = 0; k < CZ_NENV; k++) {
        if (q->end[k] < 1 || q->end[k] > 8 || q->sus[k] >= q->end[k])
            return 0;
        for (i = 0; i < 8u; i++)
            if (q->rate[k][i] > 99 || q->level[k][i] > 99)
                return 0;
    }
    return (t->p[CF_W1A] < 5 || t->p[CF_W1B] < 6) && (t->p[CF_W2A] < 6 || t->p[CF_W2B] < 6);
}
static void kturn(uint32_t k, int32_t s) { fm1_ms += 200; jr_turn(k, s); jr_glide_run(); }
static void page(uint32_t pg) { jr_page = (uint8_t)pg; jr_pads = jr_pk = jr_arpg = jr_plv = 0; jr_view_t = 0; jr_pshown = jr_pn(); }
static int32_t shown(uint32_t k, char *v) { char n[JR_KN]; return jr_kshow(k, n, v); }

int main(int argc, char **argv)
{
    static int16_t before[P_COUNT], conv[P_COUNT];
    static cz_tone_t q;
    static uint8_t nt[8];
    uint32_t nn = 0;
    uint32_t i, k, pg, pr, bad, n;
    track_t *t;
    char v[24], w[24];
    ydir = argc > 1 ? argv[1] : ".";
    ysetup();
    t = TSEL;
    /* P-1 */
    for (pr = bad = 0; pr < 64u; pr++) {
        yload(YEI_GZ * YEI_GSIZE + pr);
        if (CZ_ISFULL(t->p))                                    /* (25 .. 64: complete from the start) */
            continue;
        memcpy(before, t->p, sizeof before);
        jr_dirty = 0;
        for (pg = 0; pg < 5u; pg++) {
            page(pg);
            ydraw();
        }
        for (pg = 0; pg < 2u; pg++)
            jr_pp2 = (uint8_t)pg, jr_pads = 1, ydraw();
        jr_pads = jr_pp2 = 0;
        bad += memcmp(before, t->p, sizeof before) != 0 || jr_dirty;
        page(0);
        kturn(1, 3);
        bad += CZ_ISFULL(t->p) != 0;
        yload(YEI_GZ * YEI_GSIZE + pr);
        memcpy(conv, t->p, sizeof conv);
        cz_convert(conv, &q);
        page(1);
        kturn(2, conv[CF_KFW(0)] < 9 ? 1 : -1);
        conv[CF_KFW(0)] += conv[CF_KFW(0)] < 9 ? 1 : -1;
        bad += memcmp(conv, t->p, sizeof conv) != 0 || memcmp(&q, CZ_TONE(t), sizeof q) != 0 || !jr_dirty;
    }
    CK(!bad, "P-1 an older sound: looked at, as it was; its first turn, cz_convert's (%u bad)", bad);
    /* P-2 */
    for (pr = bad = n = 0; pr < 64u; pr++) {
        yload(YEI_GZ * YEI_GSIZE + pr);
        for (pg = 0; pg < 4u; pg++)
            for (uint32_t e = 0; e < (pg == 2u ? 6u : 1u); e++)
                for (k = 0; k < 8u; k++) {
                    int32_t end[2] = {0, 0}, d;
                    page(pg);
                    ycz_env = (uint8_t)e;
                    ycz_step = 0;
                    if (!jr_knob(k))
                        continue;
                    for (d = -1; d <= 1; d += 2) {
                        for (i = 0; i < 140u; i++) {
                            int32_t was = shown(k, w), now;
                            kturn(k, d);
                            now = shown(k, v);
                            n++;
                            if ((now - was) * d < 0 || !in_range(t) || !v[0]) {
                                if (bad++ < 8u)
                                    printf("  preset %u page %u env %u knob %u turn %d: %s -> %s\n", pr, pg, e, k, (int)d, w, v);
                            }
                        }
                        end[d > 0] = shown(k, v);
                    }
                    if (end[1] <= end[0] && !(pg == 2u && (k == 2u || (k == 0u || k == 3u) && ycz_tone(t)->end[e] == 1u || k == 4u && ycz_tone(t)->sus[e] == 7u))) {
                        if (bad++ < 8u)
                            printf("  preset %u page %u env %u knob %u: ends %d %d\n", pr, pg, e, k, (int)end[0], (int)end[1]);
                    }
                }
    }
    CK(!bad, "P-2 every knob end to end on the 64 sounds: %u turns (%u bad)", n, bad);
    yload(YEI_GZ * YEI_GSIZE);
    for (bad = 0, k = 0; k < 6u; k++) {                         /* every step's RATE and LEVEL by the knobs, SUSTAIN by END */
        cz_tone_t *z;
        page(2);
        ycz_env = (uint8_t)k, ycz_step = 0;
        for (i = 0; i < 9u; i++)
            kturn(3, -1);
        for (i = 0; i < 9u; i++)
            kturn(4, 1);
        z = CZ_TONE(t);
        for (i = 0; i < 8u; i++) {
            uint32_t j;
            for (j = 0; j < 100u; j++)
                kturn(1, -1), kturn(2, -1);
            for (j = 0; j < 10u + i; j++)
                kturn(1, 1), kturn(2, 1);
            bad += z->rate[k][i] != 10u + i || (i < 7u && z->level[k][i] != 10u + i);
            kturn(0, 1);
        }
        for (i = 0; i < 9u; i++)
            kturn(3, 1);
        bad += z->sus[k] != 7u;
        for (i = 0; i < 9u; i++)
            kturn(4, -1);
        bad += z->end[k] != 8u;                                 /* (END stops a step after SUSTAIN) */
        kturn(3, -1), kturn(3, -1), kturn(4, -1);
        bad += z->sus[k] != 5u || z->end[k] != 7u || ycz_st(z) != 6u;
    }
    CK(!bad, "P-2 the eight steps of the six envelopes one by one; SUSTAIN and END stop at each other");
    page(1);
    for (i = 0; i < 9u; i++)
        kturn(0, -1), kturn(1, 1);
    bad = t->p[CF_W1A] != 0 || t->p[CF_W1B] != 8;
    for (i = 0; i < 9u; i++)
        kturn(0, 1);
    bad |= t->p[CF_W1A] != 7 || t->p[CF_W1B] != 5;
    for (i = 0; i < 9u; i++)
        kturn(1, 1);
    CK(!bad && t->p[CF_W1B] == 5, "P-2 FIRST to 6 .. 8 takes SECOND down to 5; SECOND stays there");
    /* P-3 */
    for (bad = 0, i = 0; i < 31u; i++) {
        uint32_t f = i == 15u ? YZ_NONE : YZ_AT[i], lit = 0;
        jr_pp2 = i > 15u;
        page(0);
        jr_pads = 1;
        if (f == YZ_NONE)
            continue;
        jr_pad(i & 15u);
        for (k = 0; k < 31u; k++)
            lit += k != 15u && YZ_AT[k] != YZ_NONE && YZ_AT[k] == ycz_chosen && ycz_lit((int)k);
        if (f == YZ_BNDR || f == YZ_TIME || f == YZ_KEY || f >= YZ_VIB)
            bad += jr_pads || jr_page != (YZ_OPEN[f] >= 0xF0u ? 2u : YZ_OPEN[f] >> 3) || !ycz_lit((int)i) || lit != 1u ||
                   !jr_knob(jr_hot) || (YZ_OPEN[f] >= 0xF0u && ycz_env != (YZ_OPEN[f] & 7u));
        else
            bad += !jr_pads;
        ydraw();
    }
    CK(!bad, "P-3 the pads that choose: their page, their knob, one lit");
    jr_pp2 = 0;
    for (bad = 0, i = 0; i < 4u; i++) {
        jr_pad(4u + i);
        for (k = 0; k < 4u; k++)
            bad += ycz_lit(4 + (int)k) != (k == i);
        yei_put(t, CZ_LINE, 0);
        jr_pad(13), bad += ycz_lit(13) != (i >= 2u) || ycz_lit(14);
        jr_pad(14), bad += ycz_lit(14) != (i >= 2u) || ycz_lit(13);
        jr_pad(14), bad += ycz_lit(14) || ycz_lit(13);
    }
    for (i = 1; i < 11u; i += i == 1u ? 8u : 1u) {              /* VIBRATO, PORTAMENTO, SOLO: on and off */
        int a;
        if (i == 1u && !t->p[P_LD_PIT]) {                   /* (VIBRATO at DEPTH 0: the pad does nothing) */
            jr_pad(i), bad += ycz_lit((int)i) != 0;
            yei_put(t, P_LD_PIT, 9);
        }
        a = ycz_lit((int)i);
        jr_pad(i), bad += ycz_lit((int)i) == a;
        jr_pad(i), bad += ycz_lit((int)i) != a;
    }
    CK(!bad, "P-3 LINE SELECT one of four; RING, NOISE one, none, not with one line; the switches");
    {   /* (0.9.6, JJ) as the original's manual: SOLO and TONE MIX, one puts the other out; SOLO's glide from a held key alone */
        uint32_t solo, tmix;
        int32_t from;
        for (solo = 0; solo < 31u && YZ_AT[solo] != YZ_SOLO; solo++)
            ;
        for (tmix = 0; tmix < 31u && YZ_AT[tmix] != YZ_TMON; tmix++)
            ;
        yload(YEI_GZ * YEI_GSIZE + 30u), bad = 0;
        for (k = 0; k < 40u; k++) {
            int32_t b[2 * CTL];
            mix_block(b, CTL);
        }
        if (!ycz_lit((int)solo))
            ycz_press((int)solo);
        ycz_press((int)tmix), bad += ycz_lit((int)solo) || !ycz_lit((int)tmix) || trk_vmode(t) != V_LEGATO;
        ycz_press((int)solo), bad += !ycz_lit((int)solo) || ycz_lit((int)tmix);
        ycz_press((int)solo), bad += ycz_lit((int)solo) || ycz_lit((int)tmix) || trk_vmode(t) != V_POLY;
        ycz_press((int)solo), yei_put(t, P_GLIDE, 100);
        for (i = 0; i < 2u; i++) {                          /* 0: 48 let go before 72; 1: still held */
            int32_t b[2 * CTL];
            yload(YEI_GZ * YEI_GSIZE + 30u), yei_put(t, P_VOICE, V_LEGATO), yei_put(t, P_GLIDE, 100);
            for (k = 0; k < 40u; k++) mix_block(b, CTL);
            trk_note_on(t, 48, 100);
            for (k = 0; k < 200u; k++) mix_block(b, CTL);
            if (!i)
                trk_note_off(t, 48);
            for (k = 0; k < 20u; k++) mix_block(b, CTL);
            trk_note_on(t, 72, 100);
            for (k = 0; k < 4u; k++) mix_block(b, CTL);
            from = gl_pos(&t->v[0]) / JE_GL_ONE;
                        bad += i ? from > 60 * 16 : from != 72 * 16;
            trk_note_off(t, 72), trk_note_off(t, 48);
            for (k = 0; k < 900u; k++) mix_block(b, CTL);
        }
        CK(!bad, "P-3 SOLO and TONE MIX one at a time; the portamento from a held key alone (%u bad)", bad);
    }
    /* P-4 */
    for (pr = bad = n = 0; pr < 64u; pr++) {
        yload(YEI_GZ * YEI_GSIZE + pr);
        (void)ycz_full(t);
        for (i = 0; i < 4u; i++) {
            int32_t x;
            const cz_tone_t *z = CZ_TONE(t);
            uint32_t l, has = 0;                                /* (no step for this fader in either line: it does nothing) */
            for (l = 0; l < 2u; l++) {
                uint32_t e = 3u * l + CZE_DCA;
                has |= i == 0u || (i == 1u ? (z->sus[e] ? z->sus[e] : z->end[e] - 1u) > 1u : i == 2u ? z->sus[e] != 0u : 1u);
            }
            if (!has)
                continue;
            for (x = 0; x <= 127; x++) {
                int32_t r = (ycz_adsr(t, i, x), ycz_adsr(t, i, -1));
                n++;
                bad += r - x > 1 || x - r > 1 || !in_range(t);
            }
        }
    }
    CK(!bad, "P-4 the faders read what they set (%u, %u bad)", n, bad);
    {
        cz_tone_t *z = CZ_TONE(t);
        cz_tone_init(z);
        for (k = 2; k < 6u; k += 3u) {
            for (i = 0; i < 8u; i++)
                z->rate[k][i] = (uint8_t)(40u + 3u * i + k), z->level[k][i] = (uint8_t)(50u + 4u * i + k);
            z->sus[k] = 4, z->end[k] = 7;
        }
        q = *z;
        t->p[CF_SEL] = 2;
        ycz_adsr(t, 1, 60);
        for (bad = 0, k = 2; k < 6u; k += 3u)
            for (i = 0; i < 8u; i++)
                bad += z->rate[k][i] - q.rate[k][i] != (i >= 1u && i < 4u ? z->rate[2][1] - q.rate[2][1] : 0) || z->level[k][i] != q.level[k][i];
        ycz_adsr(t, 3, 90), ycz_adsr(t, 2, 70), ycz_adsr(t, 0, 20);
        for (k = 2; k < 6u; k += 3u)
            bad += z->rate[k][5] - z->rate[k][4] != 3 || z->level[k][3] - q.level[k][3] != z->level[2][3] - q.level[2][3] || z->level[k][2] != q.level[k][2];
        CK(!bad, "P-4 .. each its steps alone, their differences and the lines' kept");
    }
    /* P-5 */
    for (bad = i = 0; i < 60000u; i++) {
        if (!(i % 500u))
            yload(YEI_GZ * YEI_GSIZE + rnd(24));
        page(rnd(4));
        k = rnd(24);
        jr_pp2 = (uint8_t)rnd(2);
        if (k < 16u)
            kturn(k & 7u, (int32_t)rnd(9) - 4);
        else if (k < 20u)
            jr_pad(rnd(15));
        else
            jr_fader(k & 3u, rnd(128));
        bad += !in_range(t);
        if (!(i % 97u)) {
            int32_t b[CTL];
            uint32_t j, x;
            k = 36u + rnd(60);
            if (rnd(3))
                trk_note_on(t, k, 100), nt[nn++ & 7u] = (uint8_t)k;
            else
                for (j = 0; j < 8u; j++)
                    trk_note_off(t, nt[j]);
            for (x = 0; x < 20u; x++) {
                memset(b, 0, sizeof b);
                engine_block(t);
                track_render(t, b, CTL);
                for (j = 0; j < CTL; j++)
                    bad += b[j] > 400000 || b[j] < -400000;
            }
        }
    }
    CK(!bad, "P-5 60000 random turns, pads and faders, playing (%u bad)", bad);
    /* P-6 */
    for (bad = i = 0; i < 1500u; i++) {
        static uint16_t a[240 * 240];
        if (!(i % 50u))
            yload(YEI_GZ * YEI_GSIZE + rnd(24)), page(rnd(4)), ydraw();
        k = rnd(8);
        kturn(k, (int32_t)rnd(9) - 4);
        ui.msg_t = 0;
        ui_draw();
        ui_draw();
        memcpy(a, host_screen, sizeof a);
        ydraw();
        if (memcmp(a + 240 * 56, host_screen + 240 * 56, 240 * 154 * 2)) {
            if (bad++ < 5u)
{
                uint32_t z, x0 = 240, x1 = 0, y0 = 240, y1 = 0;
                for (z = 240 * 56; z < 240 * 210; z++)
                    if (a[z] != host_screen[z]) {
                        x0 = z % 240 < x0 ? z % 240 : x0, x1 = z % 240 > x1 ? z % 240 : x1;
                        y0 = z / 240 < y0 ? z / 240 : y0, y1 = z / 240 > y1 ? z / 240 : y1;
                    }
                printf("  page %u knob %u: not as drawn whole: %u .. %u, %u .. %u\n", jr_page, k, x0, x1, y0, y1);
}
        }
    }
    CK(!bad, "P-6 a turn draws what it changed: the same as the page drawn whole (%u bad)", bad);
    if (argc > 1) {                                             /* the screens */
        yload(YEI_GZ * YEI_GSIZE + 1u);
        for (pg = 0; pg < 5u; pg++) {
            char nm[JR_KN];
            page(pg);
            ycz_env = CZE_DCA, ycz_step = 1;
            jr_hot = pg == 0u ? 4 : 0;
            ydraw();
            snprintf(nm, sizeof nm, "cz3_%u", pg);
            yshot(nm);
        }
        {
            cz_tone_t *z = ycz_full(t);                         /* (an envelope as the panel's diagram draws one) */
            static const uint8_t L[8] = {99, 62, 55, 20, 75, 35, 70, 0}, RT[8] = {60, 80, 60, 75, 60, 85, 80, 55};
            memcpy(z->level[1], L, 8), memcpy(z->rate[1], RT, 8);
            z->sus[1] = 5, z->end[1] = 8;
            t->p[CF_W2B] = 3;
            page(2), ycz_env = 1, ycz_step = 1, jr_hot = 2, ydraw(), yshot("cz3_env");
            page(1), jr_hot = 0, ydraw(), yshot("cz3_lines2");
            page(0), jr_plv = 1, ydraw(), yshot("cz3_para"), page(4), jr_plv = 1, ydraw(), yshot("cz3_para5"), jr_plv = 0;
            for (pg = 0; pg < 2u; pg++) {
                jr_pads = 1, jr_pp2 = (uint8_t)pg, ycz_chosen = YZ_EN1, ydraw();
                yshot(pg ? "cz3_pads2" : "cz3_pads1");
            }
            jr_pads = jr_pp2 = 0;
        }
    }
    printf("yei czpanel: %s (%d FAIL)\n", cfails ? "FAILED" : "all ok", cfails);
    return cfails != 0;
}
