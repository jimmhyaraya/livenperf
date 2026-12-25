/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.6: the pads of the 11 synths, 16 each, walked with the panel's own code (jr106.c jr_pad, jr_pad_col: what
 * goes to the LEDs), on every factory preset. JJ's rules:
 *   - the light says the state: an on / off function dark / full; N options, none an off, even steps from the least to
 *     full, in the order the pad steps them; an off among them dark and the others so; one of a group chosen full, the
 *     others dark; a drum always lit, full on its hit; TAP always lit, full. The PADS page's squares the same
 *   - no white pad: a synth's 16 (but TAP) are of one colour, as the LEDs give it (WS2812: light in proportion to the
 *     value) away from white; TAP alone is red, and no synth's colour comes near it
 *   - UNISON on and off again leaves the voice mode as it was
 *   - pad 1 is a function of the synth: never a press that does nothing, it says what it does, and nothing else on the
 *     panel (pads, SEQ) does the same; KNOB BANK alone goes round the pages
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_lights_test tests/yei_lights_test.c -lm */
#define UI_TEST_NO_MAIN 1
#define JR_HOST 1
#define YEI_STORE_RAM 1
#include "ui_test.c"
#include "yei_files.h"

/* each pad's kind (jr106.c JR_L* order): T on / off; S the same, but a layer's last wave stays on (it says so); 2 3 4 that many options; b c d an off and 2 3 4 more; R one of a
 * group (a run of Rs), Q the same, the one lit pressed again: off (L: off, back to the others'); P a pad of J-PRO's POLY MOD (three pads, two sources
 * each: the pad chosen the least / full, the others dark); D a drum; A TAP */
static const char *const KIND[] = {
    "43TTT222RRRR2TTA",   /* J-106 */
    "T4TRRRRT44432c4A",   /* J-MINI */
    "T432bTRRRLPPPT4A",   /* J-PRO */
    "T4TTTbTRRRRRRRRA",   /* J-FISA */
    "b43SSSSSSTT32T4A",   /* J-C80 */
    "T4TRRRRRRRRbTT2A",   /* J-CZ1 */
    "TT-TTTT--------A",   /* J-B3 (0.9.1: the console's tablets) */
    "T4TDDDDDDDDDDDDA",   /* J-BEAT */
    "T4d4433324d4c3cA",   /* J-8 */
    "34TTTTTTT32TT4TA",   /* J-DX7 */
    "T4TTTTTTcT2TT33A",   /* J-OBX */
};
_Static_assert(NELEM(KIND) == JR_LUSER, "a row per synth");
/* pad 1's function (its first word is what it says) */
static const char *const PAD1[JR_LUSER] = {"HPF", "DRIVE", "POLY MOD", "TREMOLO", "RING MOD", "CHORUS", "VOLUME", "SNAP",
                                           "CHORUS", "MOD TIME", "GLIDE"};
static const uint8_t STEP[5][4] = {{100}, {100}, {10, 100}, {10, 39, 100}, {10, 26, 55, 100}};   /* % of the light */

static int fails;
static uint32_t nf;
#define FAIL(...) (fails++, nf++ < 400u ? (printf("FAIL: " __VA_ARGS__), printf("\n")) : 0)

static uint32_t top(uint32_t c) { uint32_t r = c >> 16 & 255u, g = c >> 8 & 255u, b = c & 255u; return r > g ? (r > b ? r : b) : g > b ? g : b; }
/* pad p's light now, % (of its own colour), from what the LED is sent */
static uint32_t lvl(uint32_t p)
{
    uint32_t l, c = jr_pad_col(jr_pn(), p, &l), m = top(jr_pad_def(jr_pn(), p)->col);
    return m ? (top(c) * 100u + m / 2u) / m : 0u;
}
static int near_(uint32_t a, uint32_t b) { return a <= b + 1u && b <= a + 1u; }
/* u'v' of a colour the LEDs emit in proportion to */
static void uv(uint32_t c, double *q)
{
    double r = c >> 16 & 255u, g = c >> 8 & 255u, b = c & 255u, X = .4124 * r + .3576 * g + .1805 * b,
           Y = .2126 * r + .7152 * g + .0722 * b, Z = .0193 * r + .1192 * g + .9505 * b, d = X + 15 * Y + 3 * Z;
    q[0] = 4 * X / d, q[1] = 9 * Y / d;
}
static double duv(uint32_t a, uint32_t b)
{
    double p[2], q[2];
    uv(a, p), uv(b, q);
    return sqrt((p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]));
}
static uint32_t nopt(char k) { return k >= '2' && k <= '4' ? (uint32_t)(k - '0') : 0u; }
static uint32_t noff(char k) { return k >= 'b' && k <= 'd' ? (uint32_t)(k - 'a') + 1u : 0u; }   /* (options but the off) */

/* the state of pad p's kind as its light must show it: 1 = allowed */
static int allowed(char k, uint32_t v)
{
    uint32_t n = nopt(k) ? nopt(k) : noff(k) ? noff(k) : k == 'P' ? 2u : 1u, i;
    if (v == 0u)
        return !nopt(k) && k != 'D' && k != 'A';
    if (k == 'D')
        return near_(v, 39);
    for (i = 0; i < n; i++)
        if (near_(v, STEP[n][i]))
            return 1;
    return 0;
}
static uint32_t load(uint32_t l, uint32_t k)                 /* list l's preset k, as the keyboard loads it */
{
    return (uint32_t)jr_load_q(jr_list_at(l, k), 1);
}
static uint32_t px(int32_t x, int32_t y)                     /* the screen (RGB565) */
{
    uint16_t v = host_screen[(uint32_t)y * 240u + (uint32_t)x];
    return (uint32_t)(uint16_t)(v >> 8 | v << 8);
}

int main(void)
{
    uint32_t l, p, k, i, n, was_fails, np;
    static int16_t p0[P_COUNT], p1[P_COUNT];
    track_t *t;
    ui_power_on();
    settings.palette = 0;
    palette_set(0);
    song.playing = 0;
    fm1_ms = 100000u;
    jr_boot();
    jr_force = 0;
    jr_patch = jr_write = 0;
    ui.home = 1;
    t = TSEL;
    for (l = 0; l < JR_LUSER; l++) {
        const yei_panel_t *pn;
        const char *K = KIND[l];
        char first[24];
        double w, r;
        was_fails = (uint32_t)fails;
        np = jr_list_len(l);
        load(l, 0);
        pn = jr_pn();
        /* the colours */
        for (p = 0; p < 16u; p++) {
            uint32_t c = jr_pad_def(pn, p)->col;
            if (p == 15u ? c != 0xFF0000u : c != jr_pad_def(pn, 1)->col)
                FAIL("%s pad %u: colour %06X (the synth's %06X)", pn->logo, p + 1u, (unsigned)c, (unsigned)pn->pad[1].col);
            w = duv(c, 0xFFFFFFu);
            if (w < 0.055)
                FAIL("%s pad %u (%s): %06X looks white on its LED (%.3f from it)", pn->logo, p + 1u, jr_pad_def(pn, p)->name,
                     (unsigned)c, w);
            r = duv(c, 0xFF0000u);
            if (p < 15u && r < 0.14)
                FAIL("%s pad %u: %06X is TAP's red, or nearly (%.3f)", pn->logo, p + 1u, (unsigned)c, r);
        }
        /* KNOB BANK alone: the four pages and back */
        {
            uint32_t seen = 0, kb, home = BT_NONE, pr = 0;
            int32_t lr = 0;
            jr_page = jr_pads = 0;
            for (i = 0; i < 4u; i++) {
                seen |= 1u << (jr_pads ? 3u : jr_page);
                kb = 1;
                jr_poll(&kb, &home, &pr, &lr);
            }
            if (seen != 15u || jr_page || jr_pads)
                FAIL("%s: KNOB BANK's pages %x", pn->logo, (unsigned)seen);
        }
        for (k = 0; k < np; k++) {
            uint32_t lv[16];
            load(l, k);
            fm1_ms += 1000u;                                 /* (the drums' flashes over) */
            for (p = 0; p < 16u; p++) {
                lv[p] = lvl(p);
                if (!allowed(K[p], lv[p]))
                    FAIL("%s %u pad %u (%s): its light %u %%, not one of its kind (%c)", pn->logo, k + 1u, p + 1u,
                         jr_pad_def(pn, p)->name, (unsigned)lv[p], K[p]);
            }
            for (p = 0; p < 15u; p++) {
                uint32_t a = 0, z, v, on, want;
                load(l, k);
                if (K[p] == 'T' || K[p] == 'S' || nopt(K[p]) || noff(K[p])) {
                    /* round once: every position seen, each press the next light up, off (dark) after full */
                    const uint32_t off = nopt(K[p]) ? 0u : 1u, m = K[p] == 'T' || K[p] == 'S' ? 1u : nopt(K[p]) ? nopt(K[p]) : noff(K[p]);
                    uint32_t at = 99;
                    v = lvl(p);
                    for (i = 0; i < m; i++)
                        if (near_(v, STEP[m][i]))
                            at = i + off;
                    if (off && !v)
                        at = 0;
                    for (i = 0; i < m + off && at != 99u; i++) {
                        memcpy(p0, t->p, sizeof p0);
                        z = velo_get(0);
                        jr_pad(p);
                        if (K[p] == 'S' && strstr(ui.msg, "ONE WAVE STAYS")) {
                            for (z = 0, on = 0; z < 3u; z++)
                                on += lvl((p - 3u) / 3u * 3u + 3u + z) != 0u;
                            if (on != 1u || lvl(p) != 100u)
                                FAIL("%s %u pad %u (%s): '%s', %u lit", pn->logo, k + 1u, p + 1u, pn->pad[p].name, ui.msg, on);
                            break;
                        }
                        at = (at + 1u) % (m + off);
                        want = off && !at ? 0u : STEP[m][at - off];
                        v = lvl(p);
                        if (!near_(v, want) || (want == 0u) != (v == 0u))
                            FAIL("%s %u pad %u (%s) press %u: %u %%, not %u (%s)", pn->logo, k + 1u, p + 1u, pn->pad[p].name,
                                 i + 1u, (unsigned)v, (unsigned)want, ui.msg);
                        if (!memcmp(p0, t->p, sizeof p0) && velo_get(0) == z)
                            FAIL("%s %u pad %u (%s) press %u: nothing changed", pn->logo, k + 1u, p + 1u, pn->pad[p].name, i + 1u);
                    }
                } else if (strchr("RQLP", K[p])) {
#define SAMEG(c) (K[p] == 'Q' || K[p] == 'P' ? (c) == K[p] : (c) == 'R' || (c) == 'L')
                    for (a = p; a && SAMEG(K[a - 1u]); a--)
                        ;
                    for (n = 0; n < 3u; n++) {               /* pressed, and twice again */
                        uint32_t was = lvl(p);
                        jr_pad(p);
                        for (z = a, on = 0; z < 15u && SAMEG(K[z]); z++)
                            on += lvl(z) != 0u;
                        v = lvl(p);
                        want = K[p] == 'P' ? (n ? was == 100u ? 10u : 100u : v ? v : 1u) :
                               was && (K[p] == 'Q' || K[p] == 'L') ? 0u : 100u;
                        if (!near_(v, want) || on != (v || K[p] == 'L') || (K[p] == 'P' && !near_(v, 10) && v != 100u))
                            FAIL("%s %u pad %u (%s) press %u: %u %% (from %u), not %u, %u of its group lit", pn->logo, k + 1u,
                                 p + 1u, pn->pad[p].name, n + 1u, (unsigned)v, (unsigned)was, (unsigned)want, (unsigned)on);
                    }
                } else if (K[p] == 'D' && k == 0u) {
                    jr_pad(p);
                    v = lvl(p);
                    fm1_ms += 400u;
                    if (v != 100u || !near_(lvl(p), 39))
                        FAIL("%s pad %u (%s): a hit %u %%, then %u", pn->logo, p + 1u, pn->pad[p].name, (unsigned)v, (unsigned)lvl(p));
                }
            }
            for (p = 0; p < 15u; p++)                        /* UNISON on and off: the voice mode as before (a MONO sound's too) */
                if (pn->pad[p].name && !strcmp(pn->pad[p].name, "UNISON")) {
                    load(l, k);
                    i = (uint32_t)t->p[P_VOICE];
                    if (i == V_UNISON)
                        continue;
                    jr_pad(p);
                    jr_pad(p);
                    if (t->p[P_VOICE] != (int32_t)i)
                        FAIL("%s %u: UNISON on and off: voice mode %u -> %d", pn->logo, k + 1u, i, t->p[P_VOICE]);
                }
            if (!k)                                          /* (QA Y63-01) SEQ's switch over a pad's amount (J-C80 TOUCH and
                                                              * VIBRATO, J-MINI GLIDE): never kept as the musician's */
                for (p = 0; p < 15u; p++) {
                    static const struct { const char *n; uint16_t id; } SW[2] = {{"VIBRATO", P_LD_PIT}, {"GLIDE", P_GLIDE}};
                    uint32_t c, q, z;
                    for (c = 0; c < 2u; c++) {
                        if (strcmp(pn->pad[p].name, SW[c].n) || pn->engi == ENGI_FM6 || pn->engi == ENGI_JU8)   /* (another parameter; steps) */
                            continue;
                        for (q = 0; q < 256u; q++) {         /* every sequence of 8: 0 the pad, 1 SEQ; then both off, on */
                            load(l, k);
                            t->p[SW[c].id] = 40;
                            for (z = 0; z < 8u; z++)
                                if (q >> z & 1u)
                                    ypn_which = 0, pn->seq_btn(0, 1), ypn_gl_land();
                                else
                                    jr_pad(p);
                            if (ypn_seq_lit(0))
                                ypn_which = 0, pn->seq_btn(0, 1), ypn_gl_land();
                            if (!t->p[SW[c].id])
                                jr_pad(p);
                            if (t->p[SW[c].id] != 40 || t->at) {
                                FAIL("%s: %s and SEQ, sequence %u: 40 came back as %d, pressure %d", pn->logo, SW[c].n, q,
                                     t->p[SW[c].id], t->at);
                                break;
                            }
                        }
                    }
                }
            for (p = 2; p < 15u; p++)                        /* VOICE three times round: the voice mode as before (0.6.3) */
                if (!strcmp(pn->pad[p].name, "VOICE")) {
                    load(l, k);
                    i = (uint32_t)t->p[P_VOICE];
                    jr_pad(p), jr_pad(p), jr_pad(p);
                    if (t->p[P_VOICE] != (int32_t)i)
                        FAIL("%s %u: VOICE three times: voice mode %u -> %d", pn->logo, k + 1u, i, t->p[P_VOICE]);
                }
            /* pad 1, on every preset: heard about, and it does something */
            load(l, k);
            memcpy(p0, t->p, sizeof p0);
            i = jr_page;
            ui.msg[0] = 0;
            jr_pad(0);
            if (!memcmp(p0, t->p, sizeof p0) || jr_page != i || jr_pads || !pn->pad[0].name || strcmp(pn->pad[0].name, PAD1[l]) ||
                strncmp(ui.msg, PAD1[l], strlen(PAD1[l])))
                FAIL("%s %u: pad 1 (%s, %s wanted): nothing, or the knobs' page ('%s')", pn->logo, k + 1u,
                     pn->pad[0].name ? pn->pad[0].name : "-", PAD1[l], ui.msg);
            if (k == 0u) {                                   /* .. and no other pad, nor SEQ, does the same */
                memcpy(p1, t->p, sizeof p1);
                for (p = 1; p < 16u; p++) {
                    load(l, k);
                    if (p < 15u)
                        jr_pad(p);
                    else if (pn->seq_btn) {
                        ypn_which = 0;
                        pn->seq_btn(0, 1);
                        pn->seq_btn(0, 0);
                        ypn_gl_land();
                    }
                    if (!memcmp(p1, t->p, sizeof p1))
                        FAIL("%s: pad 1 does what %s does", pn->logo, p < 15u ? pn->pad[p].name : "SEQ");
                }
            }
        }
        /* the PADS page: each square the pad's colour at the light (the screen's gamma), dark: black in an outline */
        load(l, 0);
        fm1_ms += 1000u;
        jr_page = 2, jr_pads = 1;
        ui.force = 1;
        ui.msg_t = 0;
        ui_draw();
        for (p = 0; p < 16u; p++) {
            uint32_t c = jr_pad_def(pn, p)->col, v = lvl(p), s = px((int32_t)(p % 8u) * 30 + 15, 68 + 24 + (int32_t)(p / 8u) * 43 + 9),
                     e = px((int32_t)(p % 8u) * 30 + 15, 68 + 24 + (int32_t)(p / 8u) * 43), g = (uint32_t)(sqrt(v * 100.0) + 0.5), q[2], b;
            for (i = 0; i < 2u; i++) {
                uint32_t a = i ? (v ? g : 100u) : (v ? g : 0u);
                q[i] = (c >> 16 & 255u) * a / 100u >> 3 << 11 | (c >> 8 & 255u) * a / 100u >> 2 << 5 | (c & 255u) * a / 100u >> 3;
            }
            if (!v)
                q[0] = RGB(5, 5, 6);
            for (i = 0; i < 2u; i++) {                       /* (within a step or two of each channel: the rounding) */
                uint32_t z = i ? e : s;
                b = (uint32_t)abs((int)(z >> 11) - (int)(q[i] >> 11)) > 2u || (uint32_t)abs((int)(z >> 5 & 63u) - (int)(q[i] >> 5 & 63u)) > 3u ||
                    (uint32_t)abs((int)(z & 31u) - (int)(q[i] & 31u)) > 2u;
                if (b)
                    FAIL("%s PADS page, pad %u (%u %%): %s %04X, %04X wanted", pn->logo, p + 1u, (unsigned)v, i ? "edge" : "fill",
                         (unsigned)z, (unsigned)q[i]);
            }
        }
        jr_page = jr_pads = 0;
        snprintf(first, sizeof first, "%s", pn->pad[0].name ? pn->pad[0].name : "-");
        printf("yei lights: %-6s 16 pads (%s) on %3u presets, pad 1 %-8s, colour %06X (white %.3f, TAP's red %.3f): %s\n",
               JR_SYN_NAME[l], K, np, first, (unsigned)pn->pad[1].col, duv(pn->pad[1].col, 0xFFFFFFu),
               duv(pn->pad[1].col, 0xFF0000u), (uint32_t)fails == was_fails ? "ok" : "FAIL");
    }
    if (nf > 400u)
        printf("(.. %u FAILs)\n", nf);
    printf("yei lights: %s\n", fails ? "FAILED" : "all ok");
    return fails != 0;
}
