/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: the panel tables of J-MINI, J-PRO, J-FISA and J-C80 (firmware/src/yei_panels_*.c) on the host, with the
 * engines and parameters of the firmware (hostsim.c) and the framework's helpers stubbed (yei_put: jr106.c jr_put's
 * write; yei_manual; ui_say):
 *   1. every knob of the OSC / FILTER .. pages is a real parameter (a track parameter or the engine's E0..E7, or one of
 *      the global codes of yei_panels_common.h), shown in a way its format allows, none twice; the FX page is J-106's;
 *      (0.6) its last knob the preset's LEVEL, on no other page; (0.7.3, JJ) its first the tempo,
 *      INSERT on no knob (a sound stored with one: pad 16);
 *      labels of 3 characters at most, names of 12; logos, models and pad names free of trademarks;
 *      Yei 0.3: an empty knob (lab "": J-FISA VIBRATO K3) is skipped; J-MINI's YEI_K_W2 is OSC 2's wave (P_E1);
 *   2. every pad (1..15; pad 16 is free in the tables, the framework's TAP since 0.6: no name, dark, nothing; 0.6: pads 1
 *      and 3 a function of the synth's) does something: pressed on every preset of the synth's group, a parameter changes
 *      (or MANUAL is asked for), and what it writes is in range; its LED follows (pressing a lit radio pad keeps it lit);
 *      2000 random presses over random presets leave every parameter in range;
 *   3. SEQ (0.6: SEQ PLAY steps the synths): a switch, on, off as before, dropped by a load. */
#define main hostsim_main
#include "hostsim.c"
#undef main

static uint32_t puts_n, manual_n;
static void yei_put(track_t *t, uint32_t id, int32_t v)
{
    t->p[id] = (int16_t)v;
    puts_n++;
}
static void yei_manual(void) { manual_n++; }
static void yei_put_moment(track_t *t, uint32_t id, int32_t v) { t->p[id] = (int16_t)v; }   /* (jr106.c: no asterisk) */
static uint8_t ypn_which;                              /* (jr106.c: SEQ 0, a pad's switch 1) */
static uint32_t jr_load_gen = 1;                       /* (jr106.c: the framework's loads) */
static uint8_t jr_seq_mw;                               /* (.. the wheel a SEQ holds) */
static uint32_t jr_cur(const track_t *t) { (void)t; return 0; }   /* (jr106.c: the preset number; one here) */
static uint32_t hits_n, hit_note;                     /* (seq.c yei_hit: J-BEAT's pads strike a drum) */
static void yei_hit(const track_t *t, uint32_t note, uint32_t vel) { (void)t; (void)vel; hits_n++; hit_note = note; }
static char said[64];
static void ui_say(const char *a, const char *b) { snprintf(said, sizeof said, "%s%s", a, b); }
#include "../firmware/src/yei_panel.h"
#include "../firmware/src/yei_panels_mono.c"
#include "../firmware/src/yei_panels_five.c"
#include "../firmware/src/yei_panels_combo.c"
#include "../firmware/src/yei_panels_80.c"
#include "../firmware/src/yei_panels_beat.c"
#ifdef ENGI_OBX
#include "../firmware/src/yei_panels_obx.c"
#endif

static int fails;
#define FAIL(...) (printf("FAIL: " __VA_ARGS__), printf("\n"), fails++)
#ifdef ENGI_OBX
#define NPN 6u
static const yei_panel_t *const PN[NPN] = {&YEI_PMONO, &YEI_PFIVE, &YEI_PCOMBO, &YEI_P80, &YEI_PBEAT, &YEI_POBX};
static const uint32_t P0[NPN] = {0, 0, WHEEL_COMBO_P0, 0, 0, 0};
#else
#define NPN 5u
static const yei_panel_t *const PN[NPN] = {&YEI_PMONO, &YEI_PFIVE, &YEI_PCOMBO, &YEI_P80, &YEI_PBEAT};
static const uint32_t P0[NPN] = {0, 0, WHEEL_COMBO_P0, 0, 0};
#endif

static int kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE) ||
           (i >= P_SLCR && i <= P_SLDEPTH) || i == P_CHRD || i == P_VOIC || i == P_SQNT;
}
static void load(track_t *t, uint32_t e, uint32_t pi)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        if (!kept(i) || i == P_LEVEL)
            t->p[i] = TP[i].def;
    host_preset(t, e, pi);
    yei_preset_x(t->p, e, pi);
}
static const param_desc_t *desc_of(uint32_t e, uint32_t id)
{
    return id >= P_E0 && id < P_COUNT ? &ENGINES[e]->edit[id - P_E0] : &TP[id];
}
static int in_range(const track_t *t, uint32_t e, const char *what)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++) {
        const param_desc_t *d = desc_of(e, i);
        if (t->p[i] < d->min || t->p[i] > d->max) {
            FAIL("%s: parameter %u = %d out of %d..%d", what, i, t->p[i], d->min, d->max);
            return 0;
        }
    }
    return 1;
}
static int tm(const char *s)
{
    static const char *const TM[] = {"JUNO", "MOOG", "MINIMOOG", "PROPHET", "FARFISA", "VOX", "HAMMOND", "ROLAND", "LESLIE",
                                     "SEQUENTIAL", "YAMAHA", "CS-80", "CS80"};
    uint32_t k;
    for (k = 0; k < NELEM(TM); k++)
        if (strstr(s, TM[k]))
            return 1;
    return 0;
}

int main(void)
{
    uint32_t y, g, k, pi, n, np, seen[256];
    track_t *t = &trk[0];
    static const yei_page_t FXP = YEI_FX_PAGE;
    for (y = 0; y < NPN; y++) {
        const yei_panel_t *P = PN[y];
        const engine_t *en = ENGINES[P->engi];
        memset(seen, 0, sizeof seen);
        if (tm(P->logo) || tm(P->model))
            FAIL("%s: a trademark in the logo / model", P->logo);
        for (np = 0; np < YEI_NPG && P->pg[np].name; np++)   /* (0.7: three pages or four, the last one FX) */
            ;
        for (g = 0; g < np; g++)
            for (k = 0; k < 8u; k++) {
                const yei_knob_t *K = &P->pg[g].k[k];
                uint32_t id = K->param;
                if (!K->lab[0]) {                       /* (an empty knob: nothing) */
                    if (K->param != YEI_K_NONE)
                        FAIL("%s %s K%u: empty, but a parameter", P->logo, P->pg[g].name, k + 1u);
                    continue;
                }
                if (strlen(K->lab) > 3u || strlen(K->name) > 12u || tm(K->name))
                    FAIL("%s %s K%u: label '%s' / name '%s'", P->logo, P->pg[g].name, k + 1u, K->lab, K->name);
                if (g == np - 1u) {
                    if (id == P_ITYPE && k == 0u)       /* (0.6: INSERT first where no other page has it, J-C80) */
                        seen[id]++;
                    else if (id == P_E7 && k == 1u && P->engi == ENGI_DRUM)   /* (J-BEAT, no VINTAGE: its DRIVE) */
                        seen[id]++;
                    else if (id != FXP.k[k].param || K->show != FXP.k[k].show)
                        FAIL("%s FX K%u: not J-106's", P->logo, k + 1u);
                    continue;
                }
                if (id == YEI_K_W2) {                   /* (J-MINI's OSC 2 WAVE: P_E1's wave bits) */
                    if (P->engi != ENGI_LADDER)
                        FAIL("%s %s K%u: OSC 2 WAVE off J-MINI", P->logo, P->pg[g].name, k + 1u);
                    id = P_E1;
                } else if (id >= YEI_K_VOLUME && id <= YEI_K_TUNE) {
                    if (id != YEI_K_TUNE)
                        FAIL("%s %s K%u: an FX-page control off the FX page", P->logo, P->pg[g].name, k + 1u);
                } else if (id >= YEI_K_OWN && id < YEI_K_OWN + 16u) {   /* (0.7) the panel's own: it shows and turns them */
                    char b[24];
                    if (!P->kshow || !P->kturn || P->kshow(t, id, b) < 0)
                        FAIL("%s %s K%u: its own knob, not shown or turned", P->logo, P->pg[g].name, k + 1u);
                } else if (id >= P_COUNT) {
                    FAIL("%s %s K%u: parameter %u is none", P->logo, P->pg[g].name, k + 1u, id);
                    continue;
                } else {
                    const param_desc_t *d = desc_of(P->engi, id);
                    if (d->max <= d->min)
                        FAIL("%s %s K%u (%s): parameter %u does nothing here", P->logo, P->pg[g].name, k + 1u, K->name, id);
                    if (K->show == 1u && d->fmt != F_ENUM && d->fmt != F_INT)
                        FAIL("%s %s K%u (%s): shown as names, format %u", P->logo, P->pg[g].name, k + 1u, K->name, d->fmt);
                    if (K->show == 2u && d->min >= 0)
                        FAIL("%s %s K%u (%s): signed, but %d..%d", P->logo, P->pg[g].name, k + 1u, K->name, d->min, d->max);
                }
                if (seen[id]++)
                    FAIL("%s %s K%u (%s): parameter %u on two knobs", P->logo, P->pg[g].name, k + 1u, K->name, id);
            }
        if (seen[P_LEVEL] || seen[P_ITYPE] || seen[P_IMIX] || np < 3u || P->pg[np - 1u].k[7].param != P_LEVEL || P->pg[np - 1u].k[0].param != YEI_K_BPM)
            FAIL("%s: LEVEL is the FX page's K8 only, BPM its K1, INSERT on no knob (0.7.3)", P->logo);
        for (k = 0; k < 31u; k++) {         /* (0.7: a second page, where there is one; with it a pad may be free) */
            const yei_pad_t *D = k < 16u ? &P->pad[k] : P->pad2 ? &P->pad2[k - 16u] : 0;
            if (!D || (k != 15u && !D->name && !D->col && !D->lab))       /* (a free pad; 0.7.9: J-B3's 5, J-FISA's 6 too) */
                continue;
            if (k == 15u ? D->name || D->col || D->lab :
                           tm(D->name) || strlen(D->name) > 9u || D->col > 0xFFFFFFu ||
                           !D->col || (D->lab && (tm(D->lab) || strlen(D->lab) > 9u)))
                FAIL("%s pad %u: name '%s' / label / colour (pad 16: free)", P->logo, k + 1u,
                     D->name ? D->name : "-");
        }
        for (k = 15; k < 16u; k++) {        /* pad 16, free: even if pressed, nothing, and dark */
            int16_t before[P_COUNT];
            host_tracks_init();
            load(t, P->engi, P0[y]);
            memcpy(before, t->p, sizeof before);
            P->pad_press((int)k);
            if (memcmp(before, t->p, sizeof before) || P->pad_lit((int)k))
                FAIL("%s pad %u (free): it did something, or it is lit", P->logo, k + 1u);
        }
        for (k = 1; k < 15u; k++)           /* (0.6: no white pads; the LEDs: yei_lights_test.c) */
            if (P->pad[k].name && P->pad[k].col != P->pad[0].col)   /* (0.7: a free pad of a panel of two pages) */
                FAIL("%s pad %u: not the synth's colour", P->logo, k + 1u);
        /* 2: each pad on each preset */
        for (pi = P0[y]; pi < en->npresets; pi++)
            for (k = 0; k < 16u; k++) {
                int16_t before[P_COUNT];
                uint32_t m0 = manual_n, h0 = hits_n, i, changed = 0;
                int lit0, lit1;
                if (k == 15u)                           /* (the framework's, jr106.c never passes it) */
                    continue;
                host_tracks_init();
                load(t, P->engi, pi);
                memcpy(before, t->p, sizeof before);
                if (!P->pad[k].name)                    /* (0.7: a free pad of a panel of two pages) */
                    continue;
                lit0 = P->pad_lit((int)k);
                P->pad_press((int)k);
                lit1 = P->pad_lit((int)k);
                for (i = 0; i < P_COUNT; i++)
                    changed += t->p[i] != before[i];
                if (P == &YEI_PBEAT && k >= 3u && k <= 14u) {   /* (0.5) J-BEAT's drums: a hit, nothing changed, a flash */
                    if (hits_n != h0 + 1u || changed || hit_note < 35u || hit_note > 81u || lit1 != 1)
                        FAIL("%s/%u: pad %u (%s): no hit (note %u), a change, or no flash", P->logo, pi, k + 1u,
                             P->pad[k].name, hit_note);
                    continue;
                }
                if (!changed && manual_n == m0) {
                    /* a radio pad already lit (a wave, a registration) may change nothing: it stays lit */
                    if (!(lit0 && lit1))
                        FAIL("%s/%u %s: pad %u (%s) did nothing", P->logo, pi, en->presets[pi].name, k + 1u, P->pad[k].name);
                }
                if (changed && k != 1u && lit0 == lit1 && !(lit0 && lit1))
                    FAIL("%s/%u %s: pad %u (%s): its LED did not follow", P->logo, pi, en->presets[pi].name, k + 1u,
                         P->pad[k].name);
                if (!in_range(t, P->engi, P->pad[k].name))
                    break;
            }
        /* random presses */
        srand(1234u + y);
        host_tracks_init();
        load(t, P->engi, P0[y]);
        for (n = 0; n < 2000u; n++) {
            uint32_t p = (uint32_t)rand() % 16u;
            if (p == 15u)
                continue;
            if (n % 97u == 0u)
                load(t, P->engi, P0[y] + (uint32_t)rand() % (en->npresets - P0[y]));
            P->pad_press((int)p);
            if (!in_range(t, P->engi, "random presses"))
                break;
        }
        /* 3: SEQ (Yei 0.5, JJ: a switch: pressed on, let go it stays; pressed again, what was there back; a
         * load drops it) */
        if (P->seq_btn) {
            for (k = 0; k < 1u; k++) {              /* (SEQ PLAY has none of the panel's since 0.6) */
                int16_t before[P_COUNT];
                uint32_t i, changed = 0;
                host_tracks_init();
                load(t, P->engi, P0[y]);
                memcpy(before, t->p, sizeof before);
                ypn_which = (uint8_t)k;
                P->seq_btn((int)k, 1);
                ypn_gl_land();                          /* (0.5: a glide's value at once) */
                for (i = 0; i < P_COUNT; i++)
                    changed += t->p[i] != before[i];
                if (!changed && !ypn_seq_lit(k))        /* (0.5, QA A5-01: on adds; a preset already there: lit) */
                    FAIL("%s: SEQ pressed did nothing", P->logo);
                in_range(t, P->engi, "SEQ");
                P->seq_btn((int)k, 0);
                if (k == 0u) {
                    if (changed && !memcmp(before, t->p, sizeof before))
                        FAIL("%s: SEQ let go switched it off (a switch now)", P->logo);
                    if (!ypn_seq_lit(0))
                        FAIL("%s: SEQ on, its LED off", P->logo);
                    P->seq_btn(0, 1);
                    P->seq_btn(0, 0);
                    ypn_gl_land();
                    if (memcmp(before, t->p, sizeof before))
                        FAIL("%s: SEQ pressed again left a change", P->logo);
                    if (ypn_seq_lit(0))
                        FAIL("%s: SEQ off, its LED on", P->logo);
                    P->seq_btn(0, 1);           /* on, then a load: off */
                    ypn_drop();
                    if (ypn_seq_lit(0))
                        FAIL("%s: SEQ on across a load", P->logo);
                }
            }
        }
        printf("yei panels: %-7s (%s, engine %u): 16 knobs + FX, 15 pads (16 free) on %u presets, SEQ: %s\n", P->logo,
               en->name, P->engi, en->npresets - P0[y], fails ? "FAIL" : "ok");
    }
    return fails != 0;
}
