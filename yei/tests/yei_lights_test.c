/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: the pads of the 11 synths, both banks, on every factory preset, pressed with the panel's own code (jr106.c
 * jr_pad) and read as their LEDs are sent (jr_pad_col). Rewritten for 0.9.4: since 0.7 the panels are the originals', free
 * pads are dark, an off is the colour dimmed and no option has a shade of its own (its name on the screen says which).
 *   L-1  a pad's colour its section's (jr106.c JR_HUE, every table of it), away from red (the LED: WS2812, light in proportion to the value)
 *   L-2  a pad with a function is dim or full, never dark; a free pad is dark and does nothing; J-BEAT's drums a third, full
 *        on a hit
 *   L-3  a press changes the sound, and says so, or opens a page (J-CZ1's envelopes); one that changes nothing is a choice
 *        already made, or says why
 *   L-4  the light says the state: a pad's own state changed, its light or its name on the screen changed
 *   L-5  the same pad again and again goes round, in 6 presses at most (a choice of a group: the others of its group bring
 *        it back). Where the round leaves out the sound as it was (its first press brings an older sound to the original's
 *        way), it is listed, no fault: KEPT
 *   L-6  a group (GROUP below, the originals' interlocked buttons): one lit at the most, the one pressed; where the panel
 *        has it so, the lit one pressed goes out
 *   L-7  UNISON on and off, VOICE all the way round: the voice mode as it was
 *   L-8  no two pads do the same from the same sound
 *   L-9  KNOB BANK goes round the panel's pages, PADS' too, and back
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_lights_test tests/yei_lights_test.c -lm */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
static int cfails;
static uint32_t nf, bad[10], done[10];
#define FAIL(i, ...) (bad[i]++, nf++ < 60u ? (printf("  L-%u ", i), printf(__VA_ARGS__), printf("\n")) : 0)

/* the interlocked pads, as the panels number them (PADS 2: 16 ..); off: the lit one pressed goes out */
static const struct { uint8_t list; int8_t off, n; uint8_t p[12]; } GROUP[] = {
    {0, 0, 3, {2, 3, 4}},                                   /* J-106 RANGE */
    {8, 0, 3, {0, 1, 2}}, {8, 0, 3, {3, 4, 5}}, {8, 0, 4, {16, 17, 18, 19}}, {8, 0, 3, {24, 25, 26}},   /* J-8 FREQ MOD, PWM, ASSIGN MODE, KEY MODE */
    {6, 0, 3, {13, 14, 15}},                                 /* J-B3's LESLIE */
    {4, 0, 6, {0, 1, 2, 3, 4, 5}}, {4, 0, 5, {8, 9, 10, 11, 12}}, {4, 0, 12, {16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}},   /* J-C80 FEET, SUB OSC, TONE */
    {5, 0, 4, {4, 5, 6, 7}},                                /* J-CZ1 LINE SELECT */
    {10, 0, 2, {2, 3}}, {10, 0, 2, {6, 7}}, {10, 1, 2, {9, 10}}, {10, 0, 3, {16, 17, 18}}, {10, 1, 2, {24, 25}},   /* J-OBX SAW / PULSE, OSC 2, LFO, SPLIT / DOUBLE */
};
static uint32_t top(uint32_t c) { uint32_t r = c >> 16 & 255u, g = c >> 8 & 255u, b = c & 255u; return r > g ? (r > b ? r : b) : g > b ? g : b; }
static uint32_t lvl(uint32_t p)                              /* % of the synth's colour */
{
    uint32_t l, c = jr_pad_col(jr_pn(), p, &l), m = top(jr_gled(jr_pn(), jr_sec(jr_pn()->psec, jr_pp2 && jr_pn()->pad2 ? p + 16u : p)));
    return m ? (top(c) * 100u + m / 2u) / m : top(c);
}
static const char *name_(uint32_t p)
{
    const yei_pad_t *d = jr_pad_def(jr_pn(), p);
    const char *o = jr_pad_opt(jr_pn(), d, p);
    return o ? o : d->lab ? d->lab : d->name ? d->name : "";
}
static void uv(uint32_t c, double *q)                        /* u'v' of the light */
{
    double r = c >> 16 & 255u, g = c >> 8 & 255u, b = c & 255u, X = .4124 * r + .3576 * g + .1805 * b,
           Y = .2126 * r + .7152 * g + .0722 * b, Z = .0193 * r + .1192 * g + .9505 * b, d = X + 15 * Y + 3 * Z;
    q[0] = 4 * X / d, q[1] = 9 * Y / d;
}
static double duv(uint32_t a, uint32_t b)
{
    double p[2], q[2];
    uv(a, p), uv(b, q);
    return hypot(p[0] - q[0], p[1] - q[1]);
}
typedef struct { int16_t p[P_COUNT]; int32_t extra; } snap_t;
static void snap(snap_t *s)
{
    ypn_gl_land();
    memcpy(s->p, TSEL->p, sizeof s->p);
    s->extra = (int32_t)velo_get(0) | chord_mem_on(TSEL) << 8;
}
static int same(const snap_t *a, const snap_t *b) { return !memcmp(a, b, sizeof *a); }
static void pad_press_(uint32_t p) { ui.msg[0] = 0, ui.msg_t = 0, jr_pad(p), ypn_gl_land(); }

int main(void)
{
    uint32_t l, k, bank, p, q, i, g;
    static snap_t s0, s1, s2, first[16];
    static uint16_t scr[240 * 240], kept[JR_LUSER][32];
    int opens;
    ysetup();
    ui.home = 1;
    for (l = 0; l < JR_LUSER; l++) {
        const yei_panel_t *pn;
        uint32_t np = jr_list_len(l), nb, was = nf, col;
        jr_load_q(jr_list_at(l, 0), 1);
        pn = jr_pn();
        nb = pn->pad2 ? 2u : 1u;
        jr_pp2 = 0;
        for (i = 0; i < 3u; i++) {                          /* L-1: its three lights, in every table of colours */
            for (ui_prefs2 = 0, q = 0; q < JR_HUES; q++) {
                ui_prefs2 = (uint8_t)((q & 1u) << 4 | (q & 2u) << 5);
                col = jr_gled(pn, i);
                done[1]++;
                if (jr_hue(pn)->engi != pn->engi || duv(col, 0xFF0000u) < 0.10)
                    FAIL(1, "%s: colours %u, light %u: %06X: %.3f from red", pn->logo, q, i, (unsigned)col, duv(col, 0xFF0000u));
            }
            ui_prefs2 = 0;
        }
        {                                                   /* L-9 */
            uint32_t seen = 0, kb = 0, home = BT_NONE, pr = 0, at, n0, b2 = 0;
            int32_t lr = 0;
#define KB_AT() (jr_pads ? 8u + jr_pp2 : (uint32_t)jr_page)
#define KB_TAP() (kb = 1, jr_poll(&kb, &home, &pr, &lr))
#define KB_WAIT() (fm1_ms += JR_KB_DBL + 1u, jr_poll(&kb, &home, &pr, &lr))
            jr_draw(), KB_WAIT();                           /* (the synth's first page) */
            n0 = KB_AT();
            i = 0;
            do {
                at = KB_AT(), seen |= 1u << at;
                if (at >= 8u && nb > 1u)                    /* (PADS: twice, the other bank, and back) */
                    KB_TAP(), KB_TAP(), b2 = KB_AT() == 17u - at, KB_WAIT(), KB_TAP(), KB_TAP(), b2 &= KB_AT() == at, KB_WAIT();
                KB_TAP(), KB_WAIT();
            } while (++i < 12u && KB_AT() != n0);
            for (q = seen, at = 0; q; q &= q - 1u)
                at++;
            done[9]++;
            if (i > 11u || at != i || at < (pn == &YEI_PCOMBO ? 3u : 4u) || !(seen >> 8) || b2 != nb - 1u)
                FAIL(9, "%s: KNOB BANK: %u presses round, pages %x, the other bank %u", pn->logo, i, (unsigned)seen, b2);
            jr_page = jr_pads = jr_pp2 = 0;
        }
        for (k = 0; k < np; k++)
            for (bank = 0; bank < nb; bank++) {
#define LOAD() (pair_mode() ? pair_press(0) : (void)0, (jr_load_q(jr_list_at(l, k), 1), ypn_gl_land(), fm1_ms += 1000u, jr_pads = 1, jr_pp2 = (uint8_t)bank))
                for (p = 0; p < 16u; p++) {
                    const yei_pad_t *d;
                    uint32_t v, w, n, id = bank * 16u + p, off = 0, grp = 0;
                    char nm[24];
                    int drum;
                    LOAD();
                    d = jr_pad_def(pn, p);
                    snap(&s0), first[p] = s0;
                    v = lvl(p);
                    done[2]++;
                    if (p == 15u && !d->name)
                        continue;                       /* (the framework's: tests/yei_render.c) */
                    if (!d->name) {
                        pad_press_(p), snap(&s1);
                        if (v || !same(&s0, &s1) || ui.msg[0])
                            FAIL(2, "%s %u pad %u, free: light %u, '%s'", pn->logo, k + 1u, id + 1u, v, ui.msg);
                        continue;
                    }
                    {   const yei_psec_t *e = pn->psec;             /* (each pad with a function in a section: a colour chosen) */
                        while (e && e->name && (id < e->a || id > e->b))
                            e++;
                        if (!e || !e->name)
                            FAIL(1, "%s pad %u (%s): in no section", pn->logo, id + 1u, d->name);
                    }
                    drum = l == 7u && p >= 3u;
                    if (drum) {
                        pad_press_(p), w = lvl(p), fm1_ms += 400u, q = lvl(p);
                        if (w != 100u || q != v || v < 20u || v > 60u)
                            FAIL(2, "%s pad %u (%s): %u, a hit %u, then %u", pn->logo, id + 1u, d->name, v, w, q);
                        continue;
                    }
                    if (v != 100u && (v < 2u || v > YEI_PAD_OFF + 3u))
                        FAIL(2, "%s %u pad %u (%s): light %u", pn->logo, k + 1u, id + 1u, d->name, v);
                    for (g = 0; g < NELEM(GROUP); g++)
                        for (i = 0; i < (uint32_t)GROUP[g].n; i++)
                            if (GROUP[g].list == l && GROUP[g].p[i] == id)
                                grp = g + 1u, off = (uint32_t)GROUP[g].off;
                    /* the first press */
                    strcpy(nm, name_(p));
                    ui.force = 1, ui_draw(), memcpy(scr, host_screen, sizeof scr);
                    pad_press_(p), snap(&s1), first[p] = s1;
                    w = lvl(p);
                    done[3]++;
                    opens = 0;
                    if (!ui.msg[0]) {
                        ui.force = 1, ui_draw();
                        opens = same(&s0, &s1) && memcmp(scr, host_screen, sizeof scr);
                    }
                    if (opens || (same(&s0, &s1) && ui.msg[0] && (v != w || strcmp(nm, name_(p)) || !strcmp(ui.msg, "TURN A KNOB"))))   /* (J-C80: Ch II, what the pages edit; PANEL, nothing kept yet) */
                        continue;
                    if (!ui.msg[0])
                        FAIL(3, "%s %u pad %u (%s): says nothing", pn->logo, k + 1u, id + 1u, d->name);
                    if (same(&s0, &s1) && !(grp && v == 100u) && !(!l && (p == 10u || !p) && v == 100u) && !strstr(ui.msg, "ONE STAYS") && strcmp(ui.msg, "WHOLE") &&
                        !strstr(ui.msg, "HOLD A CHORD") && strncmp(ui.msg, "SPLIT", 5) && !strstr(ui.msg, "DEPTH IS 0") && strncmp(ui.msg, "USE ", 4))
                        FAIL(3, "%s %u pad %u (%s): nothing changed, light %u to %u, '%s'", pn->logo, k + 1u, id + 1u, d->name, v, w, ui.msg);
                    done[4]++;
                    if (!same(&s0, &s1) && !grp && v == w && !strcmp(nm, name_(p)) && l != 7u)   /* (J-BEAT's RANGE has no names) */
                        FAIL(4, "%s %u pad %u (%s): changed ('%s') and its light stays at %u", pn->logo, k + 1u, id + 1u, d->name, ui.msg, w);
                    if (grp) {
                        uint32_t on = 0;
                        done[6]++;
                        for (i = 0; i < (uint32_t)GROUP[grp - 1u].n; i++)
                            on += lvl(GROUP[grp - 1u].p[i] & 15u) == 100u;
                        if (w != (off && v == 100u ? YEI_PAD_OFF : 100u) && !(off && v == 100u && w < 100u) || on != (w == 100u))
                            FAIL(6, "%s %u pad %u (%s): %u, %u of its group lit", pn->logo, k + 1u, id + 1u, d->name, w, on);
                        continue;
                    }
                    done[5]++;
                    if (!same(&s0, &s1)) {
                        for (n = 0, i = 0; n < 6u && !(n && same(&first[p], &s1)) && !(n > 1u && same(&s2, &s1)); n++) {
                            pad_press_(p), snap(&s1), i |= (uint32_t)same(&s0, &s1);
                            if (!n)
                                s2 = s1;
                        }
                        if (!same(&first[p], &s1) && !same(&s2, &s1))
                            FAIL(5, "%s %u pad %u (%s): six presses and not round", pn->logo, k + 1u, id + 1u, d->name);
                        kept[l][id] += !i;
                        if (!i && !strcmp(d->name, "UNISON"))
                            FAIL(7, "%s %u UNISON: on and off is not the sound as it was", pn->logo, k + 1u);
                    }
                    if (!strcmp(d->name, "UNISON") || !strcmp(d->name, "VOICE")) {
                        LOAD();
                        for (n = 0; n < (d->name[0] == 'U' ? 2u : 3u); n++)
                            pad_press_(p);
                        done[7]++;
                        if (s0.p[P_VOICE] != TSEL->p[P_VOICE])
                            FAIL(7, "%s %u %s: voice mode %d, then %d", pn->logo, k + 1u, d->name, s0.p[P_VOICE], TSEL->p[P_VOICE]);
                    }
                }
                LOAD(), snap(&s0);
                for (p = 0; p < 16u; p++)                   /* L-8 */
                    for (q = 0; q < p; q++)
                        if (jr_pad_def(pn, p)->name && jr_pad_def(pn, q)->name && !same(&first[p], &s0)) {
                            done[8]++;
                            if (same(&first[p], &first[q]) && !(!l && q == 10u))   /* (J-106: OFF, and the one lit put out) */
                                FAIL(8, "%s %u: pads %u and %u do the same", pn->logo, k + 1u, bank * 16u + q + 1u, bank * 16u + p + 1u);
                        }
            }
        printf("yei lights: %-6s %u bank%s on %3u presets, colour %06X (%.3f from white, %.3f from red) %s\n", pn->logo, nb,
               nb > 1u ? "s" : " ", np, (unsigned)col, duv(col, 0xFFFFFFu), duv(col, 0xFF0000u), nf == was ? "ok" : "FAIL");
    }
    for (l = 0; l < JR_LUSER; l++) {
        for (p = 0, q = 0; p < 32u; p++)
            q += kept[l][p] != 0u;
        for (p = 0; q && p < 32u; p++)
            if (kept[l][p])
                printf("  KEPT: %s pad %u, on %u presets the round leaves out the sound as it was\n", JR_SYN_NAME[l], p + 1u, kept[l][p]);
    }
    for (i = 1; i < 10u; i++) {
        printf("yei lights: L-%u %6u checks, %u bad %s\n", i, done[i], bad[i], bad[i] ? "FAIL" : "ok");
        cfails += bad[i] != 0;
    }
    printf("yei lights: %s\n", cfails ? "FAILED" : "all ok");
    return cfails != 0;
}
