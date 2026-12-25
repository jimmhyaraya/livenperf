/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * LIVEnPERF Yei Edition: the panel framework (firmware/src/jr106.c, yei_*.c) on the host: its screens drawn by the real
 * drawing code (ui_test.c's stubs, JR_HOST: the SMK's panel without the SMK) into PPMs (tests/yei_render.sh makes PNGs),
 * and checks of what the framework does: < / > through the groups (another synth's preset switches the engine), GROUP,
 * the PATCH layer, BT SAVE (EDITED), SEQ REC held (BACK TO FACTORY), WRITE (BT held), J-106's pads and knobs as Jr-106.
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_render tests/yei_render.c -lm
 *   build/host/yei_render OUTDIR        (build/gen/yei_files.h and yei_logos.h first: tests/yei_render.sh) */
#define UI_TEST_NO_MAIN 1
#define JR_HOST 1
#define YEI_STORE_RAM 1                    /* (yei_store.c: the store in RAM) */
/* (Yei 0.3) the texts the footer (rows 201..239) was drawn with, "J-106|106|PRESET|11|", and whether one was cut or
 * ellipsised, its right end (gfx.c's hooks: the texts of a canvas, kept when it is blitted there) */
#include <stdint.h>
#include <string.h>
static char ypend[1024], yfoot[1024];
static int ypend_cut, yfoot_cut;
static int32_t ypend_x1, yfoot_x1;
static void yhk_text(int32_t x1, const char *s, uint32_t flags)
{
    size_t n = strlen(ypend);
    if (n + strlen(s) + 2u < sizeof ypend) {
        strcpy(ypend + n, s);
        strcat(ypend, "|");
    }
    ypend_cut |= (flags & 3u) != 0u;
    if (x1 > ypend_x1)
        ypend_x1 = x1;
}
static void yhk_blit(uint32_t y)
{
    if (y == 195u) {                                    /* (0.4, screen B: the footer from row 195; 0.6: LIM alone at 197) */
        strcpy(yfoot, ypend);
        yfoot_cut = ypend_cut;
        yfoot_x1 = ypend_x1;
    }
}
/* (0.6) every text of the footer's canvas as a box, for LIM's: nothing over it; and how often LIM is drawn alone */
static struct { int32_t x0, y0, x1, y1; char s[16]; } ybx[24];
static uint32_t ybx_n, ylim_blits, yblits, ylim_y = 197u;  /* (LIM's row: 197, or the thin footer's) */
static void yhk_box(int32_t x0, int32_t y0, int32_t x1, int32_t y1, const char *s)
{
    if (ybx_n < 24u) {
        ybx[ybx_n].x0 = x0, ybx[ybx_n].y0 = y0, ybx[ybx_n].x1 = x1, ybx[ybx_n].y1 = y1;
        strncpy(ybx[ybx_n].s, s, 15);
        ybx[ybx_n++].s[15] = 0;
    }
}
#define GFX_HOOK_TEXT(x0, y0, x1, y1, s, flags) (yhk_text(x1, s, flags), yhk_box(x0, y0, x1, y1, s))
#define GFX_HOOK_BLIT(x, y, r0) (yhk_blit(y), yblits++, ylim_blits += (uint32_t)(y) == ylim_y)
#define GFX_HOOK_BEGIN() (ypend[0] = 0, ypend_cut = 0, ypend_x1 = 0, ybx_n = 0)
#define GFX_HOOK_PIXELS(n) ((void)0)
#include "ui_test.c"
#include "yei_files.h"

static const char *ydir = "build/yei";
static int yfail;
/* the 11 synths' groups */
static const uint8_t YG11[11] = {YEI_GA, YEI_GM, YEI_GP, YEI_GO, YEI_GE, YEI_GZ, YEI_GH, YEI_GR, YEI_GJ, YEI_GX, YEI_GQ};
#define YR_LLAST (JR_LUSER - 1u)   /* the synth before J-FAV in the SYNTH round (jr106.c's lists): the checks of the
                                    * round below go by it, so a synth added to the list needs no change here */
static int ycheck(int ok, const char *what)
{
    printf("yei: %-72s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        yfail = 1;
    return ok;
}

/* the screen as a PPM (host_screen: RGB565, bytes swapped as the LCD takes them) */
static void yshot(const char *name)
{
    char p[512];
    FILE *f;
    uint32_t k;
    snprintf(p, sizeof p, "%s/%s.ppm", ydir, name);
    f = fopen(p, "wb");
    if (!f) {
        fprintf(stderr, "cannot write %s\n", p);
        yfail = 1;
        return;
    }
    fprintf(f, "P6\n240 240\n255\n");
    for (k = 0; k < 240u * 240u; k++) {
        uint16_t v = (uint16_t)((host_screen[k] >> 8) | (host_screen[k] << 8));
        uint8_t rgb[3] = {(uint8_t)((v >> 11) << 3 | (v >> 13)), (uint8_t)(((v >> 5) & 63u) << 2 | ((v >> 9) & 3u)),
                          (uint8_t)((v & 31u) << 3 | ((v >> 2) & 7u))};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("yei: screen %s\n", p);
}
static void ydraw(void)
{
    ui.force = 1;
    ui.msg_t = 0;                                       /* (no message over the status bar) */
    ui_draw();
}

/* the selected track's sound: preset number idx (a Yei number) */
static int yload(uint32_t idx) { return jr_load_q(idx, 1); }

/* a button held ms milliseconds through jr_buttons (the panel's BT, SEQ REC, SEQ, SEQ PLAY) */
static void ybutton(uint32_t label, uint32_t ms)
{
    uint32_t pressed = 1u << panel.btn[label], t;
    fm1_in.buttons |= pressed;
    jr_buttons(&pressed);
    for (t = 0; t < ms; t += 10u) {
        fm1_ms += 10u;
        pressed = 0;
        jr_buttons(&pressed);
    }
    fm1_in.buttons &= ~(1u << panel.btn[label]);
    fm1_ms += 10u;
    pressed = 0;
    jr_buttons(&pressed);
}

/* a button through ui_input, as the SMK's loop runs it (Felucca's pages too): pressed, held ms, let go */
static void yui_button(uint32_t label, uint32_t ms)
{
    uint32_t t;
    fm1_in.buttons |= 1u << panel.btn[label];
    host_pressed |= 1u << panel.btn[label];
    ui_input();
    for (t = 0; t < ms; t += 10u) {
        fm1_ms += 10u;
        host_ticks += 10000u;
        ui_input();
    }
    fm1_in.buttons &= ~(1u << panel.btn[label]);
    fm1_ms += 10u;
    host_ticks += 10000u;
    ui_input();
}
/* a button pressed (jr_buttons), or let go */
static void ybtn_down(uint32_t label)
{
    uint32_t pressed = 1u << panel.btn[label];
    fm1_in.buttons |= pressed;
    jr_buttons(&pressed);
}
static void ybtn_up(uint32_t label)
{
    uint32_t pressed = 0;
    fm1_in.buttons &= ~(1u << panel.btn[label]);
    fm1_ms += 10u;
    jr_buttons(&pressed);
}
/* SEQ REC tapped (0.6): the next synth */
static void ysynth(void) { ybutton(B_REC, 30); }
static void yblocks(uint32_t n)
{
    static int32_t o[2u * CTL];
    while (n--) {
        memset(o, 0, sizeof o);
        mix_block(o, CTL);
        host_ticks += CTL * 1000000u / FS;
    }
}
static void ysettle(void)              /* (0.5) 40 ms of jr_poll: a switch's glide lands */
{
    uint32_t kb = 0, home = BT_NONE, pressed = 0, i;
    int32_t lr = 0;
    for (i = 0; i < 40u; i++) {
        fm1_ms += 1u;
        jr_poll(&kb, &home, &pressed, &lr);
    }
}
static uint32_t ygates(const track_t *t)
{
    uint32_t i, g = 0;
    for (i = 0; i < NVOICE; i++)
        g += t->v[i].gate != 0;
    return g;
}

static void ysetup(void)
{
    ui_power_on();
    settings.palette = 0;
    palette_set(0);
    song.playing = 0;
    fm1_ms = 100000u;
    jr_boot();
    jr_force = 0;
    jr_patch = jr_write = 0;
    jr_view_t = 0;
}

/* (0.6) fader 4 of the FX bank: CHORUS, a send on the synths (DRIVE stays a knob), J-106's a mode in four zones with a
 * dead band between them, J-BEAT's still DRIVE. Leaves J-106 loaded */
static void ychorus(void)
{
    track_t *t = TSEL;
    uint32_t v, k, flips, ok;
    int32_t was, d0;
    static const uint8_t SEND[9] = {YEI_GM, YEI_GP, YEI_GO, YEI_GE, YEI_GZ, YEI_GH, YEI_GJ, YEI_GX, YEI_GQ};
    /* the sends: picked up, then followed, the asterisk, DRIVE left alone */
    for (k = 0, ok = 1; k < 9u; k++) {
        yload(SEND[k] * 64u + 1u);
        t->p[P_CHOR] = 50;
        d0 = t->p[P_DIST];
        jr_fx_reset();
        jr_fseed(3, 0);
        jr_dirty = 0;
        jr_ffx(3, 10);
        ok &= jr_target(t, P_CHOR) == 50 && !jr_dirty && !strcmp(ui.msg, "CHORUS 3.9 UP");
        jr_ffx(3, 49);
        jr_ffx(3, 127);
        jr_glide_flush(t);
        ok &= t->p[P_CHOR] == 127 && jr_dirty && !strcmp(ui.msg, "CHORUS 10.0") && t->p[P_DIST] == d0;
        jr_ffx(3, 0);
        jr_glide_flush(t);
        ok &= t->p[P_CHOR] == 0;
    }
    ycheck(ok, "0.6 FX bank: fader 4 CHORUS on nine synths: picked up at its value, 0 .. 10.0, the asterisk; DRIVE untouched");
    /* no page has a CHORUS knob since 0.6.3 (the fader is it): the lit knob stays where it was */
    ok = 1;
    for (k = 0; k < 4u; k++) {
        static const uint8_t G[4] = {YEI_GE, YEI_GO, YEI_GZ, YEI_GX}, PG[4] = {0, 1, 0, 0};
        yload(G[k] * 64u);
        jr_draw();                                      /* (the new synth's first page, its first knob) */
        jr_page = PG[k];
        jr_hot = 3;
        jr_ffx(3, 60);
        ok &= jr_hot == 3;
    }
    ycheck(ok, "0.6.3 FX bank: CHORUS is the fader's alone: no page's knob is lit for it");
    /* J-106: OFF I II I+II */
    yload(3u);
    jr_draw();
    t->p[P_CHOR] = 2;
    jr_fx_reset();
    jr_fseed(3, 0);
    jr_dirty = 0;
    jr_ffx(3, 5);
    ok = t->p[P_CHOR] == 2 && !jr_dirty && !strcmp(ui.msg, "CHORUS II UP");
    jr_ffx(3, 40);
    ok &= t->p[P_CHOR] == 2 && !strcmp(ui.msg, "CHORUS II UP");
    jr_ffx(3, 70);
    ok &= t->p[P_CHOR] == 2 && !jr_dirty && !strcmp(ui.msg, "CHORUS II");
    ycheck(ok, "0.6 FX bank: J-106's CHORUS II: fader 4 says II UP until its zone, no jump, no asterisk");
    jr_ffx(3, 127);
    ok = t->p[P_CHOR] == 3 && jr_dirty && !strcmp(ui.msg, "CHORUS I+II");
    jr_ffx(3, 45);
    ok &= t->p[P_CHOR] == 1 && !strcmp(ui.msg, "CHORUS I");
    jr_ffx(3, 0);
    ok &= t->p[P_CHOR] == 0 && !strcmp(ui.msg, "CHORUS OFF");
    ycheck(ok, "0.6 FX bank: .. then I+II at the top, I, OFF at the bottom");
    for (v = 0, was = 0, flips = 0; v <= 127u; v++) {    /* slowly up, each step shaken by one back: 3 changes */
        jr_ffx(3, v);
        flips += t->p[P_CHOR] != was, was = t->p[P_CHOR];
        jr_ffx(3, v ? v - 1u : 0u);
        flips += t->p[P_CHOR] != was, was = t->p[P_CHOR];
    }
    ycheck(flips == 3u && was == 3, "0.6 FX bank: J-106: up the whole travel with a shaking hand: three changes, no flutter")
        || printf("yei:   %u changes\n", flips);
    /* the value a send had is not a mode's: fader 4 left at 2 on J-C80, then J-106 with II (2 too): no jump */
    yload(YEI_GE * 64u);
    t->p[P_CHOR] = 2;
    jr_ffx(3, 0);
    jr_ffx(3, 2);
    jr_glide_flush(t);
    yload(3u);
    t->p[P_CHOR] = 2;
    jr_dirty = 0;
    jr_ffx(3, 3);
    ycheck(t->p[P_CHOR] == 2 && !jr_dirty, "0.6 FX bank: J-C80's CHORUS 2 of 127, then J-106 on II: the fader waits");
    /* J-BEAT: DRIVE, as before (a chorus only blurs the drums) */
    yload(YEI_GR * 64u);
    jr_draw();
    d0 = t->p[P_CHOR];
    jr_ffx(3, (uint32_t)clamp(t->p[P_DIST], 0, 127));
    jr_ffx(3, 90);
    jr_glide_flush(t);
    ycheck(t->p[P_DIST] == 90 && t->p[P_CHOR] == d0 && !strcmp(ui.msg, "DRIVE 7.1"), "0.6 FX bank: J-BEAT's fader 4 is DRIVE")
        || printf("yei:   %s\n", ui.msg);
    smk_fbank = 1;
    jr_fbank_say();
    ok = !strcmp(ui.msg, "FX: VOL REV ECHO DRV");
    yload(0);
    jr_fbank_say();
    ok &= !strcmp(ui.msg, "FX: VOL REV ECHO CHO");
    smk_fbank = 0;
    jr_fbank_say();
    ok &= !strcmp(ui.msg, "FADER BANK ENV  A D S R");
    ycheck(ok, "0.6 FADER BANK says what the four faders are: FX: VOL REV ECHO CHO (J-BEAT: DRV)");
    jr_fx_reset();                                      /* QA YEI-F-01: a new bank, the fader at the bottom, CHORUS OFF */
    yload(YEI_GE * 64u);
    t->p[P_CHOR] = 0;
    jr_fseed(3, 0);
    jr_ffx(3, 3);                                       /* (a fast push: its first reading already 3) */
    jr_ffx(3, 60);
    jr_glide_flush(t);
    ycheck(t->p[P_CHOR] == 60, "FX bank: a fast first push from the bottom past CHORUS 0 takes it over (YEI-F-01)");
    yload(YEI_GE * 64u);
    t->p[P_CHOR] = 40;
    jr_draw();
    smk_fbank = 1;                                      /* (the FX faders' view: J-C80's CHORUS moved) */
    jr_fx_reset();
    jr_ffx(3, 40);
    jr_ffx(3, 82);
    jr_glide_flush(t);
    ui.force = 1;
    ui_draw();
    yshot("j80_fx_fader_chorus");
    yload(3u);
    jr_draw();
    jr_fbank_say();
    ui.force = 1;
    ui_draw();
    yshot("j106_fader_bank_msg");
    t->p[P_CHOR] = 1;
    jr_fx_reset();
    jr_ffx(3, 40);
    jr_ffx(3, 80);
    ui.force = 1;
    ui_draw();
    yshot("j106_fx_fader_chorus");
    smk_fbank = 0;
    ui.msg_t = 0;
    yload(0);
}

/* a button's LED as ui_leds sets it (the host's key matrix is empty: the button gets column 0, row bit 1) */
static int ybtn_led(uint32_t b)
{
    uint8_t pos0[sizeof led_pos];
    int on;
    ui_leds();                                          /* (its positions made once, then ours) */
    memcpy(pos0, led_pos, sizeof pos0);
    memset(led_pos, 0xFF, sizeof led_pos);
    led_pos[panel.btn[b]] = 1;
    ui_leds();
    on = fm1_led[0] >> 1 & 1;
    memcpy(led_pos, pos0, sizeof pos0);
    return on;
}

/* (0.6) TAP from the pad's queue (smk_input.h: when each press came), the loop looking at it only now and then: the tempo
 * from the presses' times, not the loop's; two in one pass both count; in PATCH the pad is a preset's */
static void ytap(void)
{
    static const uint32_t MS[5] = {500, 200, 353, 750, 1000};   /* a beat, ms: 120 300 170 80 60 BPM */
    uint32_t kb = 0, home = BT_NONE, pr = 0, i, j, ok = 1, two = 0;
    int32_t lr = 0;
    ysetup();
    ui.home = 1;
    ysettle();
    ok &= smk_pad_tap == 0u;                             /* (0.7.3, JJ: no TAP pad: the tempo is FX's first knob) */
    song.g[G_BPM] = 120;
    for (i = 0; i < 5u; i++) {
        uint32_t next, stall = 0, q = 0, want = clamp((int32_t)((60000u + MS[i] / 2u) / MS[i]), GP[G_BPM].min, GP[G_BPM].max);
        fm1_ms += 5000u;
        next = fm1_ms + 7u;
        for (j = 0; j < 6u * MS[i]; j++) {                   /* a ms at a time: a press each beat, a pass every 15 ms, now */
            fm1_ms++;                                       /* and then one that comes 450 ms late */
            if (fm1_ms == next) {
                next += MS[i];
                smk_pad_hits |= 0x8000u;                    /* (the HAL keeps a press's time only for smk_pad_tap: none) */
                q++;
            }
            if (j % 15u || (stall && --stall))
                continue;
            if (q == 2u && !stall)
                stall = 30u;
            two += smk_tap_n > 1u;
            jr_poll(&kb, &home, &pr, &lr);
        }
        jr_poll(&kb, &home, &pr, &lr);
        (void)want;
        ok &= song.g[G_BPM] == 120 && smk_pad_tap == 0u;
        if (song.g[G_BPM] != 120)
            printf("yei:   pad 16 each %u ms: %d BPM (it was 120)\n", MS[i], song.g[G_BPM]);
    }
    ycheck(ok && !two, "0.7.3: pad 16 pressed in time, 60 .. 300 BPM: no TAP, the tempo stays (FX's first knob sets it)");
    jr_patch = 1;
    ysettle();
    i = smk_pad_tap;
    jr_patch = 0;
    ysettle();
    ycheck(!i && smk_pad_tap == 0u, "0.7.3: pad 16 is no TAP, in PATCH (a preset's) or in SWITCHES");
    song.g[G_BPM] = 120;
}

/* (0.6) pad 3, a function of each synth's: what it does, its LED, and that no other pad nor SEQ does the same */
static void ypad3(void)
{
    /* (0.7: J-106's pads one a button of the original's, pad 3 RANGE 16', one of three: lit once pressed, a change only
     * when it was another; J-MINI's GLIDE and J-PRO's POLY-MOD FILTER, the originals' switches) */
    static const char *const NM[11] = {"16'", "GLIDE", "PM FILTER", "CHORUS", "LAYER", "VIBRATO", "DRIVE", "LONG",
                                       "KEY FOLLOW", "CHORUS", "VIBRATO"};
    track_t *t = TSEL;
    uint32_t g, q, pi, l0, l1, bad = 0, same = 0;
    for (g = 0; g < 11u; g++) {
        const yei_panel_t *pn;
        for (pi = 0; pi < yg_count(YG11[g]) && pi < 64u; pi++) {
            int16_t p0[P_COUNT], p3[P_COUNT];
            uint32_t v0, v3, changed;
            int d3;
            yload(YG11[g] * 64u + pi);
            pn = jr_pn();
            if (pn == &YEI_PCZ)                         /* (J-CZ1 complete: its pads are the original's; tests/yei_czpanel_test.c) */
                break;
            memcpy(p0, t->p, sizeof p0);
            v0 = velo_get(0);
            jr_dirty = 0;
            (void)jr_pad_col(pn, 2u, &l0);
            l0 = pn->pad_lit(2);
            jr_pad(2);
            l1 = pn->pad_lit(2);
            v3 = velo_get(0);
            d3 = jr_dirty;
            memcpy(p3, t->p, sizeof p3);
            changed = memcmp(p0, p3, sizeof p0) != 0 || v3 != v0;
            /* (TOUCH and LONG are not the preset's: no asterisk; the others' edits have it) */
            if (!pn->pad[2].name || strcmp(pn->pad[2].name, NM[g]) || !ui.msg[0] ||
                (YG11[g] == YEI_GA ? l1 != 1u || changed != (l0 != l1) || d3 != (int)changed
                                   : !changed || l0 == l1 || d3 != (YG11[g] != YEI_GR))) {
                bad++;
                printf("yei:   %s %u: pad 3 %s: changed %u, LED %u -> %u, dirty %d, '%s'\n", pn->logo, pi + 1u,
                       pn->pad[2].name ? pn->pad[2].name : "-", changed, l0, l1, d3, ui.msg);
            }
            for (q = 0; q <= 15u && !pi; q++) {          /* every other pad (15: SEQ), from the same preset */
                if (q == 2u || !changed || (q < 15u && !pn->pad[q].name))   /* (a free pad; pad 3 with nothing to do) */
                    continue;
                yload(YG11[g] * 64u + pi);
                velo_set(0, v0);
                if (q < 15u) {
                    jr_pad(q);
                } else {
                    ypn_which = 0;
                    pn->seq_btn(0, 1);
                    pn->seq_btn(0, 0);
                    ypn_gl_land();
                }
                if (!memcmp(t->p, p3, sizeof p3) && velo_get(0) == v3) {
                    same++;
                    printf("yei:   %s: pad 3 does what %s does\n", pn->logo, q < 15u ? pn->pad[q].name : "SEQ");
                }
            }
            velo_set(0, v0);
        }
    }
    ycheck(!bad, "0.6 pad 3: each synth's function on every preset (J-106's first 64): it does it, says it, its LED follows");
    ycheck(!same, "0.6 pad 3: none does what another pad or SEQ does");
    /* TOUCH: J-106's VELOCITY OFF <-> its last curve, else HARD; the notes follow; no asterisk; kept with the settings */
    yload(3u);
    velo_import((const uint8_t (*)[32])memset(favorites.factory, 0, sizeof favorites.factory));
    jr_dirty = 0;
    set_later.on = 0;
    {
        /* (0.7: J-106's pads are the original's buttons, no TOUCH pad: the keys' velocity is MENU > VELO's alone) */
        uint32_t soft, hard, q, ok = velo_get(0) == VELO_OFF && velo_apply(ENGI_JUNO, 30) == 127u;
        for (q = 0; q < 16u; q++)
            ok &= !jr_pn()->pad[q].name || strcmp(jr_pn()->pad[q].name, "TOUCH");
        velo_set(0, VELO_HARD);
        hard = velo_apply(ENGI_JUNO, 30);
        ok &= hard < 80u && !jr_dirty;
        velo_set(0, VELO_SOFT);
        soft = velo_apply(ENGI_JUNO, 30);
        ok &= soft > hard && soft < 127u && !jr_dirty;
        velo_set(0, VELO_OFF);
        ok &= velo_apply(ENGI_JUNO, 30) == 127u;
        ycheck(ok, "0.7 J-106: no TOUCH pad; MENU's VELO: OFF every key 127, HARD, SOFT louder than HARD; no asterisk")
            || printf("yei:   curve %u, a soft key %u / %u\n", velo_get(0), hard, soft);
        velo_set(0, VELO_OFF);
        velo_import((const uint8_t (*)[32])memset(favorites.factory, 0, sizeof favorites.factory));
    }
    /* J-C80's LAYER: the preset's balance, I alone, II alone, the preset's again */
    {
        uint32_t ok = 1;
        for (pi = 0; pi < yg_count(YEI_GE); pi++) {
            int32_t b;
            yload(YEI_GE * 64u + pi);
            b = t->p[P_E3];
            jr_pad(2);
            ok &= t->p[P_E3] == 0 && !strcmp(ui.msg, "LAYER I") && jr_pn()->pad_lit(2) == 39;
            jr_pad(2);
            ok &= t->p[P_E3] == 127 && !strcmp(ui.msg, "LAYER II") && jr_pn()->pad_lit(2) == 1;
            jr_pad(2);
            ok &= t->p[P_E3] == b && !strcmp(ui.msg, "LAYER I+II") && jr_pn()->pad_lit(2) == 10;
        }
        ycheck(ok, "0.6 J-C80's LAYER: I, II, then the preset's own balance, on its 24 presets");
    }
    /* J-BEAT's LONG: played, not the preset's; SEQ PLAY's LED stays dark with it; a load drops it */
    {
        int32_t d;
        uint32_t ok;
        yload(YEI_GR * 64u);
        d = t->p[P_E3];
        jr_dirty = 0;
        jr_pad(2);
        ok = t->p[P_E3] == clamp(d + 40, 0, 127) && !jr_dirty && jr_pn()->pad_lit(2) == 1 && !ypn_seq_lit(0);
        ok &= !ybtn_led(B_PLAY) && !ybtn_led(B_SEQ);
        ybtn_down(B_SEQ);                               /* (SEQ's DRIVE with it: both, each its own) */
        ybtn_up(B_SEQ);
        ok &= ypn_seq_lit(0) && jr_pn()->pad_lit(2) == 1 && ybtn_led(B_SEQ) && !ybtn_led(B_PLAY);
        ybtn_down(B_SEQ);
        ybtn_up(B_SEQ);
        jr_pad(2);
        ok &= t->p[P_E3] == d && !jr_pn()->pad_lit(2);
        jr_pad(2);
        yload(YEI_GR * 64u);
        ok &= t->p[P_E3] == d && !jr_pn()->pad_lit(2);
        ycheck(ok, "0.6 J-BEAT's LONG: DECAY +40 while on, no asterisk, SEQ and SEQ PLAY dark, a load drops it");
        velo_pick = 7;                                  /* MENU > VELO on J-BEAT: BEND does nothing: "-", and stays */
        ok = !strcmp(menu_vname(MI_VBEND, menu_get(MI_VBEND)), "-") && menu_n(MI_VBEND) == 1u &&
             menu_step(MI_VBEND, 1) == 0u && menu_step(MI_VBEND, -1) == 0u;
        velo_pick = 6;
        ok &= menu_n(MI_VBEND) == 12u && !strcmp(menu_vname(MI_VBEND, menu_get(MI_VBEND)), "2 ST");
        velo_pick = 7;
        ui.menu = 1;
        ui.menu_sel = MI_VBEND;
        ydraw();
        yshot("menu_velo_jbeat");
        ui.menu = 0;
        ycheck(ok, "0.6 MENU > VELO on J-BEAT: BEND shows - and does nothing (J-B3: 2 ST)");
        velo_pick = 0;
    }
    yload(0);
}

/* (0.6) LIM, the output limiter's dB on the footer (jr106.c jr_lim_poll): the limiter's true lowest gain */
static double ylim_true(uint32_t blocks, double amp, int32_t *peak)   /* a 1 kHz sine of amp through master_out, sample */
{                                                                    /* by sample: the largest reduction, dB */
    static double ph;
    double g = 1.0;
    uint32_t i;
    for (i = 0; i < blocks * CTL; i++) {
        int32_t l = (int32_t)(amp * sin(ph)), r2 = l;
        ph += 2 * 3.14159265358979 * 1000 / FS;
        master_out(&l, &r2);
        if (lim_env > LIM_T && (double)LIM_T / lim_env < g)
            g = (double)LIM_T / lim_env;
        if (peak && abs(l) > *peak)
            *peak = abs(l);
    }
    return -20 * log10(g);
}
static uint32_t ylim_ink(uint16_t c)                 /* pixels of colour c in LIM's place on the screen */
{
    uint32_t x, y, n = 0;
    c = (uint16_t)(c >> 8 | c << 8);
    /* (0.7: the pages of round knobs have the thin footer, LIM after the page's name) */
    uint32_t x0 = jr_cmp() ? JR_LIMC_X - 2u : 50u, x1 = jr_cmp() ? JR_LIMC_X + JR_LIMC_W : 121u;
    for (y = ylim_y; y < ylim_y + 15u; y++)
        for (x = x0; x < x1; x++)
            n += host_screen[y * 240u + x] == c;
    return n;
}
static void ylim_frame(void) { fm1_ms += 16u; ui_draw(); }
static void ylim(void)
{
    static const double AMP[9] = {9000, 17900, 18250, 20200, 25400, 25900, 36000, 72000, 400000};
    const uint16_t GRN = RGB(110, 200, 120), YEL = RGB(255, 210, 60), RED = RGB(255, 80, 70);
    uint32_t k, g, n, worst = 0, ok, b0;
    double w = 0;
    yload(YEI_GP * 64u);
    ui.home = 1;
    ylim_y = jr_cmp() ? (uint32_t)(240 - JR_FOOT_HC + JR_LIMC_Y) : 197u;
    /* its number against the limiter's own gain, and the integer logarithm against the real one */
    for (k = LIM_T; k < 12000000u; k += k / 97u + 1u) {
        double e = fabs(jr_lim_db10(k) - 200 * log10((double)k / LIM_T));
        w = e > w ? e : w;
    }
    ycheck(w < 0.65 && jr_lim_db10(0) == 0 && jr_lim_db10(LIM_T) == 0, "0.6 LIM: the logarithm within 0.07 dB from 0 to 56 dB")
        || printf("yei:   %.3f tenths\n", w);
    for (k = 0, ok = 1; k < 9u; k++) {
        double d;
        uint32_t p;
        lim_env = LIM_T, lim_top = 0;
        dc_l = dc_r = dce_l = dce_r = 0;
        fm1_ms += 2000u;
        ylim_frame();
        for (p = 0; p < 10u; p++)                       /* (the frames of a second's attack) */
            ylim_true(30, AMP[k], 0), ylim_frame();
        lim_env = LIM_T, lim_top = 0;
        jr_lm.db = jr_lm.pk = 0;
        for (p = 0, d = 0; p < 10u; p++) {
            double e = ylim_true(30, AMP[k], 0);
            d = e > d ? e : d;
            ylim_frame();
        }
        ok &= fabs(jr_lm.db - 10 * d) <= 1.0;
        printf("yei:   LIM: a sine of %6.0f: the limiter's lowest gain -%.2f dB, shown %u.%u\n", AMP[k], d, jr_lm.db / 10u,
               jr_lm.db % 10u);
    }
    ycheck(ok, "0.6 LIM: nine levels, the number shown is the limiter's true reduction (within 0.1 dB)");
    /* one block's peak between two looks is not missed, held about a second, then the number falls */
    lim_env = LIM_T, lim_top = 0;
    fm1_ms += 3000u;
    ylim_frame();
    ok = jr_lm.db == 0u && ylim_ink(GRN) && !ylim_ink(YEL) && !ylim_ink(RED);
    yshot("lim_green");
    ycheck(ok, "0.6 LIM: nothing: a green 0");
    ylim_true(1, 30000, 0);
    lim_env = LIM_T;                                    /* (over before the screen looks: only its peak is left) */
    for (k = 0; k < 10u; k++)
        ylim_frame();
    ok = jr_lm.db >= 30u;
    worst = jr_lm.db;
    for (n = 0; jr_lm.db == worst && n < 300u; n++)
        ylim_frame();
    ycheck(ok && n * 16u >= 800u && n * 16u <= 1200u && jr_lm.db == 0u, "0.6 LIM: one block's peak seen, held about 1 s, then 0")
        || printf("yei:   %u tenths, held %u ms, then %u\n", worst, n * 16u, jr_lm.db);
    /* the colours: yellow 0.1 .. 3.0, red over; only the number drawn, at most 8 times a second */
    for (k = 1, ok = 1; k <= 60u; k++) {
        lim_env = (int32_t)(LIM_T * pow(10, k / 200.0) + 0.5);
        jr_lm.db = 0;
        fm1_ms += 130u;
        ui_draw();
        ok &= jr_lm.db == k && (k <= 30u ? ylim_ink(YEL) && !ylim_ink(RED) : ylim_ink(RED) && !ylim_ink(YEL)) &&
              !ylim_ink(GRN);
        if (k == 14u)
            yshot("lim_yellow");
        if (k == 58u)
            yshot("lim_red");
    }
    ycheck(ok, "0.6 LIM: 0.1 .. 3.0 dB yellow, 3.1 .. 6.0 red");
    ui.msg_t = 0;
    ui_draw();
    yblits = ylim_blits = 0;
    b0 = fm1_ms;
    for (k = 0; k < 250u; k++) {                         /* 4 s of a level that keeps growing */
        lim_env = LIM_T + 100 * (int32_t)k;
        ylim_frame();
    }
    ycheck(yblits == ylim_blits && ylim_blits >= 8u && ylim_blits <= 4u * 8u + 1u, "0.6 LIM: growing for 4 s: only the number drawn, at most 8 times a second")
        || printf("yei:   %u of %u blits in %u ms\n", ylim_blits, yblits, fm1_ms - b0);
    /* nothing of the footer over it, inside the visible screen: every synth, page, PATCH, WRITE, EDITED, FADERS */
    for (g = 0, n = 0, worst = 0; g < 11u; g++)
        for (k = 0; k < 7u; k++) {
            uint32_t i, j, li;
            yload(YG11[g] * 64u + (g ? 0u : 255u));
            jr_page = (uint8_t)(k < 3u ? k : 2u), jr_pads = k == 3u, jr_patch = k == 4u, jr_write = k == 5u;
            jr_plist = 0, jr_ppage = (uint8_t)(k == 4u ? 31u : 0u);
            smk_fbank = k & 1u;
            jr_view_t = k == 6u ? 50 : 0, jr_view = 2;
            jr_lm.db = 888;                             /* (the widest) */
            jr_lm.t = jr_lm.hold = fm1_ms;
            ui.force = 1;
            jr_draw_bank(jr_pn());                      /* (the footer alone, its boxes still there) */
            for (li = 0; li < ybx_n && strcmp(ybx[li].s, "LIM"); li++)
                ;
            for (i = li; li < ybx_n && i < li + 2u; i++)
                for (j = 0; j < ybx_n; j++)
                    if (j != li && j != li + 1u && ybx[j].x0 < ybx[i].x1 && ybx[j].x1 > ybx[i].x0 &&
                        ybx[j].y0 + 3 < ybx[i].y1 - 3 && ybx[j].y1 - 3 > ybx[i].y0 + 3) {
                        printf("yei:   %s view %u: LIM's '%s' over '%s'\n", jr_pn()->logo, k, ybx[i].s, ybx[j].s);
                        n++;
                    }
            n += li == ybx_n;
            if (li < ybx_n && ybx[li + 1u].x1 > (int32_t)worst)
                worst = (uint32_t)ybx[li + 1u].x1;
        }
    jr_page = jr_pads = jr_patch = jr_write = 0;
    jr_view_t = 0;
    smk_fbank = 0;
    ycheck(!n && worst <= JR_LIMC_X + JR_LIMC_W && JR_LIM_X + JR_LIM_W <= 125 && worst < 229u, "0.6 LIM: on the 11 synths' footers (pages, PADS, PATCH, WRITE, ENV): over nothing, inside its place")
        || printf("yei:   %u overlaps, its right end %u\n", n, worst);
    lim_env = LIM_T, lim_top = 0;
    jr_lm.db = jr_lm.pk = 0;
    yload(0);
}

#ifndef YEI_RENDER_LIB                                  /* (tests/yei_czpanel_test.c: its helpers alone) */
int main(int argc, char **argv)
{
    uint32_t i, c;
    if (argc > 1)
        ydir = argv[1];

    /* ---- what the framework does ---- */
    ysetup();
    ycheck(eng_idx(TSEL->eng_req) == ENGI_JUNO && jr_pn() == &YEI_P106 && jr_cur(TSEL) == 0u,
           "power-on: track 1 J-106, A11 (preset number 0)");
    {   /* (0.7.9, JJ) SEQ does nothing, on every synth: no value moves, no pressure, no wheel, its light off */
        uint32_t g, bad = 0;
        for (g = 0; g < 16u; g++) {
            track_t *t;
            int16_t was[P_COUNT];
            yload(g * YEI_GSIZE);
            t = TSEL;
            memcpy(was, t->p, sizeof was);
            ybtn_down(B_SEQ);
            bad += memcmp(was, t->p, sizeof was) != 0 || t->at || t->mw || ypn_seq_lit(0);
            ybtn_up(B_SEQ);
            bad += memcmp(was, t->p, sizeof was) != 0 || t->at || t->mw || ypn_seq_lit(0) || jr_dirty;
        }
        ycheck(!bad, "0.7.9 (JJ): SEQ has no function on any synth: nothing moves, its light off, no asterisk");
        for (g = 0; g < 2u; g++) {      /* (0.7.9, JJ) J-B3 (group 10), J-FISA (6): the mod wheel is the rotary's lever */
            track_t *t;
            int ok;
            TSEL->mw = 0;
            yload(0);
            jr_rot_wheel();
            yload((g ? 6u : 10u) * YEI_GSIZE);
            t = TSEL;
            t->p[P_E7] = 2;                                 /* a sound with FAST, the wheel down */
            jr_rot_wheel();
            t->mw = 20, jr_rot_wheel();                     /* brushed inside its third: still FAST */
            ok = t->p[P_E7] == 2;
            t->mw = 60, jr_rot_wheel();
            ok &= t->p[P_E7] == 1 && !strcmp(ui.msg, "ROTARY SLOW");
            t->mw = 86, jr_rot_wheel();                     /* inside the margin: no change */
            ok &= t->p[P_E7] == 1;
            t->mw = 127, jr_rot_wheel();
            ok &= t->p[P_E7] == 2 && !strcmp(ui.msg, "ROTARY FAST");
            t->mw = 82, jr_rot_wheel();
            ok &= t->p[P_E7] == 2;
            t->mw = 0, jr_rot_wheel();
            ok &= t->p[P_E7] == 0 && !strcmp(ui.msg, "ROTARY OFF");
            ycheck(ok, g ? "0.7.9 (JJ): J-FISA's mod wheel: OFF, SLOW, FAST by thirds, only when it crosses, the margins hold"
                         : "0.7.9 (JJ): J-B3's mod wheel: OFF, SLOW, FAST by thirds, only when it crosses, the margins hold");
        }
        TSEL->mw = 0;
        yload(0);
        jr_seq_fn = 1;                  /* (the panels keep their seq_btn: what follows still tests it) */
    }
    ycheck(yei_panel_for(ENGI_JUNO) == &YEI_P106 && yei_panel_for(ENGI_WHEEL) == &YEI_PCOMBO &&
           yei_panel_for(ENGI_DUAL) == &YEI_P80 && yei_panel_for(ENGI_FM6) == &YEI_PDX7,
           "yei_panel_for: JUNO J-106, WHEEL J-FISA, DUAL J-C80, FM6 J-DX7");
    jr_patch_step(1);
    ycheck(jr_cur(TSEL) == 1u && TSEL->preset == 1u, "> : J-106 1 -> 2");
    jr_patch_step(-1);
    jr_patch_step(-1);
    ycheck(jr_cur(TSEL) == 255u && eng_idx(TSEL->eng_req) == ENGI_JUNO && jr_pn() == &YEI_P106 && jr_lin(255u) == 255u,
           "Yei 0.3: < from J-106 1: J-106 256 (round inside the synth, not another synth's)");
    jr_patch_step(1);
    ycheck(jr_cur(TSEL) == 0u && eng_idx(TSEL->eng_req) == ENGI_JUNO, "Yei 0.3: > from J-106 256: J-106 1 again");
    yload(YEI_GM * YEI_GSIZE);
    jr_patch_step(-1);
    ycheck(jr_cur(TSEL) == jr_list_at(JR_LMINI, yg_count(YEI_GM) - 1u) && jr_pn() == &YEI_PMONO,
           "Yei 0.3: < from J-MINI 1: J-MINI's last");
    jr_patch_step(1);
    ycheck(jr_cur(TSEL) == YEI_GM * YEI_GSIZE, "Yei 0.3: > from J-MINI's last: J-MINI 1");
    /* the numbers: J-106's groups A B C D in a row (C11 is 129), the others 1..N, USER 1..32 */
    ycheck(jr_lin(2u * 64u) == 128u && jr_lin(3u * 64u + 63u) == 255u && jr_list_len(JR_L106) == 256u &&
           jr_list_of(3u * 64u) == JR_L106 && jr_list_of(YEI_GE * 64u) == JR_LC80 && jr_list_len(JR_LUSER) == 32u &&
           jr_list_at(JR_L106, 200u) == 200u && jr_list_at(JR_LMINI, 3u) == YEI_GM * 64u + 4u &&
           jr_list_at(JR_LMINI, 23u) == YEI_GM * 64u + 3u && jr_lin(YEI_GM * 64u + 3u) == 23u &&
           jr_list_at(JR_LPRO, 4u) == YEI_GP * 64u + 28u && jr_lin(YEI_GP * 64u + 28u) == 4u &&
           jr_list_at(JR_LPRO, 35u) == YEI_GP * 64u && jr_lin(YEI_GP * 64u + 4u) == yg_count(YEI_GP) - 1u &&   /* (0.7: the original's 35 first, then ours, INIT last) */
           jr_list_at(JR_LC80, 23u) == YEI_GE * 64u + 23u && jr_list_at(JR_LFISA, 3u) == YEI_GO * 64u + 3u &&
           jr_list_at(JR_LMINI, yg_count(YEI_GM)) == YEI_NONE && jr_lin(YEI_GU * 64u + 13u) == 13u,
           "Yei 0.3: linear numbers: J-106 1..256 (C11 = 129), J-MINI 1..N (0.3.1: INIT 24), USER 1..32");
    {
        char l[12];
        jr_label(2u * 64u + 8u * 2u + 4u, l);           /* C35 */
        ycheck(!strcmp(l, "149"), "Yei 0.3: C35's label is J-106 149");
        jr_label(YEI_GU * 64u + 13u, l);
        ycheck(!strcmp(l, "FAV 14"), "Yei 0.6: U26's label is FAV 14 (J-FAV, USER before)");
    }
    /* < / > keep the web editor's order, within the synth being played */
    {
        static const uint16_t ORD[3] = {YEI_GM * 64u + 2u, 4u, YEI_GM * 64u + 0u};
        uint32_t last = jr_list_at(JR_LMINI, yg_count(YEI_GM) - 1u);
        ycheck(yei_order_set(ORD, 3) == YEI_OK, "Yei 0.3: an order set: J-MINI 3, J-106 5, J-MINI 1, the rest");
        yload(YEI_GM * 64u + 2u);
        jr_patch_step(1);
        c = jr_cur(TSEL);
        jr_patch_step(1);
        ycheck(c == YEI_GM * 64u && jr_cur(TSEL) == YEI_GM * 64u + 1u,
               "Yei 0.3: > in the order: J-MINI 3 -> 1 (J-106 5 skipped) -> 2");
        yload(last);
        jr_patch_step(1);
        ycheck(jr_cur(TSEL) == YEI_GM * 64u + 2u, "Yei 0.3: > from J-MINI's last in the order: round to J-MINI 3 (its first)");
        jr_patch_step(-1);
        ycheck(jr_cur(TSEL) == last, "Yei 0.3: < from there: J-MINI's last again");
        yei_order_set(0, 0);
    }
    /* MIDI Program Change n: the n + 1-th of the synth played */
    yload(5u);
    jr_midi_pc(TSEL, 200u);
    ycheck(jr_cur(TSEL) == 200u, "Yei 0.3: PC 200 on J-106: J-106 201 (group D, D19)");
    jr_midi_pc(TSEL, 0u);
    ycheck(jr_cur(TSEL) == 0u, "Yei 0.3: PC 0 on J-106: J-106 1");
    jr_midi_pc(TSEL, 256u);
    ycheck(jr_cur(TSEL) == 0u, "Yei 0.3: PC 256 on J-106: ignored (past 256)");
    yload(YEI_GP * 64u);
    jr_midi_pc(TSEL, 3u);
    ycheck(jr_cur(TSEL) == jr_list_at(JR_LPRO, 3u) && jr_pn() == &YEI_PFIVE, "Yei 0.3: PC 3 on J-PRO: J-PRO 4");
    jr_midi_pc(TSEL, yg_count(YEI_GP));
    ycheck(jr_cur(TSEL) == jr_list_at(JR_LPRO, 3u), "Yei 0.3: PC past J-PRO's last: ignored");
    /* (QA YEI-D-01) J-106 129-256 by MIDI: Bank Select CC 0 = 1 then PC 0-127; CC 0 = 0 back to 1-128 */
    {
        uint32_t ch;
        for (ch = 0; ch < 16u && midi_track(ch) != TSEL; ch++)
            ;
        yload(5u);
        midi_event(0xB0u, ch, 0u, 1u);
        midi_event(0xC0u, ch, 4u, 0u);
        midi_pc_poll();
        ycheck(jr_cur(TSEL) == 132u, "Yei 0.3: CC 0 = 1 + PC 4 on J-106: J-106 133");
        midi_event(0xC0u, ch, 127u, 0u);
        midi_pc_poll();
        ycheck(jr_cur(TSEL) == 255u, "Yei 0.3: CC 0 = 1 + PC 127: J-106 256 (bank kept)");
        midi_event(0xB0u, ch, 0u, 0u);
        midi_event(0xC0u, ch, 4u, 0u);
        midi_pc_poll();
        ycheck(jr_cur(TSEL) == 4u, "Yei 0.3: CC 0 = 0 + PC 4: J-106 5");
        yload(YEI_GP * 64u);
        midi_event(0xB0u, ch, 0u, 1u);
        midi_event(0xC0u, ch, 4u, 0u);
        midi_pc_poll();
        ycheck(jr_cur(TSEL) == jr_list_at(JR_LPRO, 4u), "Yei 0.3: CC 0 = 1 + PC 4 on J-PRO: the bank not used, J-PRO 5 (QA D-03)");
        midi_event(0xB0u, ch, 0u, 0u);
        /* WRITE open, then a PC: WRITE ends (it would save the sound loaded) */
        jr_write = 1;
        midi_event(0xC0u, ch, 2u, 0u);
        midi_pc_poll();
        ycheck(!jr_write && jr_cur(TSEL) == jr_list_at(JR_LPRO, 2u), "Yei 0.3: a PC during WRITE ends WRITE");
    }

    /* SEQ REC / SEQ PLAY tapped (0.6; SYNTH, pad 16, before): the next / previous synth, each on its preset played
     * last, else its first */
    ysetup();
    yload(36u);                                          /* J-106 37 */
    {
        /* every synth after J-106 in the list's order, then J-FAV empty (a stop: the last synth still playing),
         * then J-106 */
        char seen[256] = "";
        int ok = 1;
        for (i = 0; i < YR_LLAST + 2u; i++) {
            uint32_t want = i < YR_LLAST ? JR_LMINI + i : i == YR_LLAST ? YR_LLAST : JR_L106;
            ysynth();
            ok &= jr_synth_of(TSEL) == want && !strcmp(ui.msg, i == YR_LLAST ? "J-FAV EMPTY: HOLD BT" : JR_SYN_NAME[want]);
            strcat(seen, ui.msg);
            strcat(seen, " ");
        }
        ycheck(ok && jr_cur(TSEL) == 36u, "Yei 0.6: SEQ REC round from J-106 37: every synth in the list's order, J-FAV empty (says so), J-106, "
               "J-106 on its 37 again");
        printf("yei:   SEQ REC: %s\n", seen);
        ycheck(jr_cur(TSEL) == 36u && (ysynth(), jr_cur(TSEL) == YEI_GM * 64u),
               "Yei 0.3: SEQ REC: J-MINI on its first (none played since power-on but the first)");
        jr_patch_step(1);
        jr_patch_step(1);                                /* J-MINI 3 */
        for (i = 0; i < YR_LLAST + 1u; i++)
            ysynth();                                  /* .. J-106 */
        ysynth();
        ycheck(jr_cur(TSEL) == YEI_GM * 64u + 2u, "Yei 0.3: SEQ REC round: J-MINI on its 3 (played last)");
        jr_store(5u, 0);                                 /* a J-FAV sound (J-MINI's): FAV 6 */
        ycheck(jr_cur(TSEL) == YEI_GU * 64u + 5u && jr_synth_of(TSEL) == JR_LUSER, "Yei 0.3: WRITE to FAV 6: the J-FAV list");
        ycheck(jr_pn() == &YEI_PMONO, "Yei 0.3: on J-FAV: J-MINI's panel");
        ysynth();
        ycheck(jr_synth_of(TSEL) == JR_L106 && jr_cur(TSEL) == 36u, "Yei 0.3: SEQ REC from J-FAV: J-106 (its 37)");
        jr_synth_jump(-1);
        ycheck(jr_cur(TSEL) == YEI_GU * 64u + 5u && !strcmp(ui.msg, "J-FAV"), "Yei 0.6: < held from J-106: J-FAV (its 6)");
        jr_synth_jump(-1);
        ycheck(jr_synth_of(TSEL) == YR_LLAST, "Yei 0.6: < held from J-FAV: the synth before it");
        up_put(5u, 0);                                   /* (J-FAV empty again) */
    }
    /* (QA YEI-L-01) an unsaved edit: a PATCH pad asks for a second tap within 2 s */
    {
        uint32_t c0;
        yload(YEI_GM * 64u + 2u);
        c0 = jr_cur(TSEL);
        yload(YEI_GM * 64u + 2u);
        jr_mark_edit(TSEL);
        jr_patch = 1;
        jr_plist = (uint8_t)JR_LMINI;
        jr_ppage = 0;
        jr_pad(8u + 2u);
        ycheck(jr_cur(TSEL) == c0 && jr_dirty, "Yei 0.3: PATCH, the same preset over its edit: asks first");
        fm1_ms += 2500u;
        jr_pad(8u + 2u);
        ycheck(jr_cur(TSEL) == c0 && jr_dirty && !strcmp(ui.msg, "NOT SAVED: AGAIN TO GO"),
               "Yei 0.3: .. the second tap after 2 s: asks again");
        jr_pad(8u + 2u);
        ycheck(jr_cur(TSEL) == c0 && !jr_dirty, "Yei 0.3: PATCH, second tap: loaded again (edit dropped)");
        jr_pad(8u + 0u);
        ycheck(jr_cur(TSEL) == YEI_GM * 64u, "Yei 0.3: PATCH without an edit: loads at once");
        /* (QA YEI-L-02) the arm is the action's: another PATCH page, a load between: asks again */
        jr_mark_edit(TSEL);
        jr_pad(8u + 1u);
        jr_ppage = 1;
        jr_pad(8u + 1u);
        ycheck(jr_cur(TSEL) == YEI_GM * 64u && jr_dirty, "Yei 0.3: the same pad on another PATCH page: asks again");
        jr_ppage = 0;
        jr_pad(8u + 1u);
        jr_patch_step(1);
        jr_mark_edit(TSEL);
        jr_pad(8u + 1u);
        ycheck(jr_dirty && jr_synth_of(TSEL) == JR_LMINI, "Yei 0.3: armed, < > load, a new edit: the pad asks again");
        jr_patch = 1;
        jr_ppage = 0;
        /* (QA L-04) armed in J-MINI's PATCH page, another list on the same page: asks again */
        jr_plist = (uint8_t)JR_LMINI;
        jr_mark_edit(TSEL);
        jr_pad(8u + 3u);
        jr_plist = (uint8_t)JR_LPRO;
        jr_pad(8u + 3u);
        ycheck(jr_synth_of(TSEL) == JR_LMINI && jr_dirty, "Yei 0.3: PATCH, armed on J-MINI, J-PRO's same page: asks again (L-04)");
        jr_plist = (uint8_t)JR_LMINI;
        jr_ppage = 0;
        /* OCT+ past the last synth in PATCH: J-FAV skipped while empty (QA 0.3) */
        jr_plist = (uint8_t)YR_LLAST;
        jr_ppage = 0;
        jr_patch_window(1);
        ycheck(jr_plist == JR_L106, "Yei 0.6: PATCH OCT+ from the last synth: J-106 (J-FAV empty, skipped)");
        jr_patch = 0;
        ycheck(!(layer_bits() & ly_bit(LAYER_EDIT)), "Yei 0.3: PARA held opens no [EDIT] SET (engine / INIT / CLEAN picker)");
        /* (0.3.1, JJ) on the PADS page, another synth: PADS stays; on a knob page: its first page */
        jr_pads = 1;
        jr_page = 2;
        ysynth();
        ysynth();
        jr_draw();
        ycheck(jr_pads && jr_page == 2u, "Yei 0.3.1: another synth from the PADS page: the PADS page stays");
        jr_pads = 0;
        jr_page = 1;
        jr_draw();
        {
            uint32_t kd = jr_kind_of(jr_pn(), 1);
            ysynth();
            ysynth();
            jr_draw();
            ycheck(!jr_pads && (jr_kind_of(jr_pn(), jr_page) == kd || jr_page == jr_pn()->page0),
                   "Yei 0.9: another synth from knob page 2: its page of the same kind (tests/yei_page_test.c)");
        }
    }
    /* TAP (pad 16 since 0.6, pad 3 before): the tempo of the taps on every synth, from the third */
    {
        int ok = 1;
        uint32_t lit;
        for (i = 0; i < 11u; i++) {
            yload(YG11[i] * 64u);
            fm1_ms += 5000u;                            /* (a new run of taps) */
            song.g[G_BPM] = 120;
            jr_dirty = 0;
            jr_pad(15);
            fm1_ms += 500u;
            jr_pad(15);
            fm1_ms += 500u;
            jr_pad(15);
            fm1_ms += 400u;
            jr_pad(15);
            ok &= song.g[G_BPM] == 120 && !jr_dirty;     /* (0.7.3, JJ: no TAP: four presses, the tempo and the sound as they were) */
            (void)jr_pad_col(jr_pn(), 15u, &lit);
            ok &= !jr_pad_def(jr_pn(), 15u)->name && lit == 0u;   /* (a free pad: no name, dark) */
            if (jr_pad_def(jr_pn(), 15u)->name || lit || song.g[G_BPM] != 120 || jr_dirty)
                printf("yei:   synth %u: pad 16 name %s lit %u bpm %d dirty %d\n", (unsigned)i, jr_pad_def(jr_pn(), 15u)->name ? jr_pad_def(jr_pn(), 15u)->name : "-", (unsigned)lit, song.g[G_BPM], (int)jr_dirty);
        }
        song.g[G_BPM] = 120;
        ycheck(ok, "0.7.3: pad 16 on the 11 synths: free (no TAP): no tempo, no asterisk, no name, dark");
        ytap();
    }

    /* Yei 0.6: which pads are function buttons (smk_input.h smk__pad_fn: one press = one action): all but J-BEAT's drums */
    ysetup();
    ui.home = 1;
    ysettle();
    ycheck(smk_pad_jr && smk_pad_fn == 0xFFFFu, "0.6 pads: J-106's 16 are function buttons");
    yload(YEI_GR * 64u);
    ysettle();
    ycheck(jr_pn() == &YEI_PBEAT && smk_pad_fn == 0x8007u, ".. J-BEAT: SNAP, RANGE, LONG, TAP; 4..15 drums as before");
    jr_patch = 1;
    ysettle();
    ycheck(smk_pad_fn == 0xFFFFu, ".. J-BEAT's PATCH layer: all 16");
    jr_patch = 0;
    ypad3();
    ylim();
    /* PATCH layer (Yei 0.3): the top row the pages of 8, the bottom row their presets, OCT+ / OCT- the 64 after /
     * before, then the next / previous synth */
    ysetup();
    {
        uint32_t kb = 0, home = BT_TAP, pressed = 0;
        int32_t lr = 0;
        yload(20u);                                      /* J-106 21: page 3 (17-24) */
        ui.home = 1;
        jr_poll(&kb, &home, &pressed, &lr);
        ycheck(jr_patch == 1u && jr_plist == JR_L106 && jr_ppage == 2u, "PATCH tapped: the PATCH layer, J-106, page 3 (17-24)");
        home = BT_NONE;
        jr_pad(1);
        ycheck(jr_ppage == 1u && !strcmp(ui.msg, "J-106 9-16"), "PATCH: top pad 2: page 9-16");
        jr_pad(8 + 4);
        ycheck(jr_cur(TSEL) == 12u, "PATCH: bottom pad 5: J-106 13");
        pressed = 1u << panel.btn[B_OCTUP];
        jr_poll(&kb, &home, &pressed, &lr);
        ycheck(jr_plist == JR_L106 && jr_ppage == 9u && !(pressed & (1u << panel.btn[B_OCTUP])) &&
               !strcmp(ui.msg, "J-106 65-128"), "PATCH + OCT+: J-106 65-128 (not the octave), the same page: 73-80");
        jr_pad(8 + 0);
        ycheck(jr_cur(TSEL) == 72u, "PATCH: bottom pad 1: J-106 73 (B21)");
        for (i = 0; i < 3u; i++) {
            pressed = 1u << panel.btn[B_OCTUP];
            jr_poll(&kb, &home, &pressed, &lr);
        }
        ycheck(jr_plist == JR_LMINI && jr_ppage == 1u && !strncmp(ui.msg, "J-MINI 1-", 9),
               "PATCH + OCT+ x3: past J-106 256: J-MINI (1-N), its page 2");
        jr_pad(8 + 0);
        ycheck(jr_cur(TSEL) == YEI_GM * 64u + 9u && jr_pn() == &YEI_PMONO, "PATCH: bottom pad 1: J-MINI 9 (0.3.1: key 9)");
        c = jr_cur(TSEL);
        jr_pad(7);                                       /* page 57-64: past J-MINI's last */
        ycheck(jr_ppage == 1u && jr_cur(TSEL) == c, "PATCH: a top pad past J-MINI's last: nothing");
        pressed = 1u << panel.btn[B_OCTDN];
        jr_poll(&kb, &home, &pressed, &lr);
        ycheck(jr_plist == JR_L106 && jr_ppage == 25u && !strcmp(ui.msg, "J-106 193-256"), "PATCH + OCT-: back to J-106 193-256");
        pressed = 1u << panel.btn[B_OCTDN];
        jr_poll(&kb, &home, &pressed, &lr);
        pressed = 1u << panel.btn[B_OCTDN];
        jr_poll(&kb, &home, &pressed, &lr);
        pressed = 1u << panel.btn[B_OCTDN];
        jr_poll(&kb, &home, &pressed, &lr);
        pressed = 1u << panel.btn[B_OCTDN];
        jr_poll(&kb, &home, &pressed, &lr);
        ycheck(jr_plist == YR_LLAST && !strncmp(ui.msg, JR_SYN_NAME[YR_LLAST], strlen(JR_SYN_NAME[YR_LLAST])),
               "PATCH + OCT- past J-106 1: the last synth (J-FAV empty, skipped; round)");
        printf("yei:   %s\n", ui.msg);
        jr_store(0u, 0);                                 /* (a USER sound: USER 1) */
        jr_patch = 1;
        jr_plist = (uint8_t)JR_L106;
        jr_ppage = 0;
        pressed = 1u << panel.btn[B_OCTDN];
        jr_poll(&kb, &home, &pressed, &lr);
        ycheck(jr_plist == JR_LUSER && !strcmp(ui.msg, "J-FAV 1-32"), "PATCH + OCT- past J-106 1 with a J-FAV sound: J-FAV 1-32 (round)");
        c = jr_cur(TSEL);
        jr_pad(8 + 2);
        ycheck(jr_cur(TSEL) == c && strstr(ui.msg, "EMPTY"), "PATCH: an empty USER slot: EMPTY, nothing loaded");
        up_put(0u, 0);
        home = BT_TAP;
        jr_poll(&kb, &home, &pressed, &lr);
        ycheck(!jr_patch, "PATCH tapped again: the switches");
    }

    /* BT tap: SAVE in place (EDITED); SEQ REC held 2 s: back to factory; BT held 2 s: WRITE */
    ysetup();
    jr_page = 1;                                        /* (0.7: VCF, the second page; FREQ its K2) */
    jr_turn(1, 3);
    jr_page = 0;
    jr_glide_run();
    ycheck(jr_dirty && jr_target(TSEL, P_E4) != JUNO_PRESETS[0].e[4], "K1 turned: FREQ moves, the patch marked changed *");
    ybutton(B_SAVE, 100);
    ycheck(jr_dirty && !yei_store_edited(0) && str_eq(ui.msg, "SAVE? BT AGAIN"), "BT tapped once: SAVE? BT AGAIN, nothing saved (0.3.1)");
    ybutton(B_SAVE, 100);
    ycheck(!jr_dirty && yei_store_edited(0) && !jr_write, "BT tapped: SAVED, EDITED, no asterisk");
    ybutton(B_REC, 300);
    ycheck(yei_store_edited(0) && jr_synth_of(TSEL) == JR_LMINI, "(0.6, JJ) SEQ REC tapped: the next synth (J-MINI)");
    yload(0);
    jr_turn(0, 3);
    ybutton(B_REC, 2100);
    ycheck(!yei_store_edited(0) && !jr_dirty && TSEL->p[P_E4] == JUNO_PRESETS[0].e[4],
           "SEQ REC held 2 s: back to factory (not EDITED, the factory FREQ)");
    ybutton(B_SAVE, 2100);
    ycheck(jr_write == 1u, "BT held 2 s: WRITE (save as)");
    ybutton(B_SAVE, 100);
    ycheck(jr_write == 0u, "BT tapped in WRITE: cancelled");
    yei_store_save(5);
    yei_store_save(70);
    yload(5);
    jr_restore_all();
    ycheck(!yei_store_edited(5) && !yei_store_edited(70), "RESTORE ALL: nothing EDITED");

    /* YEI-P-01 / P-02: RANGE (P_TRANS) and LEVEL are part of the preset: loaded, saved, back to factory, never carried */
    {
        int16_t f_tr, f_lv, p_tr[3], p_lv[3];
        static const uint32_t OTHER[3] = {YEI_GP * 64u, YEI_GO * 64u + 2u, YEI_GE * 64u + 1u};   /* P11 O13 E12 */
        char nm[16];
        int ok = 1;
        ysetup();
        yload(1);                                        /* A12 as it comes */
        f_tr = TSEL->p[P_TRANS];
        f_lv = TSEL->p[P_LEVEL];
        for (i = 0; i < 3u; i++) {                       /* the others as they come, after A12 */
            yload(OTHER[i]);
            p_tr[i] = TSEL->p[P_TRANS];
            p_lv[i] = TSEL->p[P_LEVEL];
        }
        yload(1);
        TSEL->p[P_TRANS] = (int16_t)(f_tr == 12 ? -12 : 12);   /* (RANGE to another octave, VCA LEVEL down) */
        TSEL->p[P_LEVEL] = (int16_t)(f_lv - 20);
        for (i = 0; i < 3u; i++) {                       /* .. not carried into another synth's preset */
            yload(OTHER[i]);
            ok &= TSEL->p[P_TRANS] == p_tr[i] && TSEL->p[P_LEVEL] == p_lv[i];
        }
        ycheck(ok, "P-01/P-02: RANGE and LEVEL changed, then P11 O13 E12: each its own (nothing carried)");
        yload(1);
        TSEL->p[P_TRANS] = (int16_t)(f_tr == 12 ? -12 : 12);
        TSEL->p[P_LEVEL] = (int16_t)(f_lv - 20);
        ybutton(B_SAVE, 100);
        ybutton(B_SAVE, 100);
        yload(OTHER[0]);
        yload(1);
        ycheck(yei_store_edited(1) && TSEL->p[P_TRANS] == (f_tr == 12 ? -12 : 12) && TSEL->p[P_LEVEL] == f_lv - 20,
               "P-01/P-02: BT saves RANGE and LEVEL: A12 opens with them again");
        ycheck(yei_store_load(1, 0, nm) && !strncmp(nm, JUNO_PRESETS[1].name, 12) && strncmp(nm, "PRESET", 6),
               "G-07: the user's version is named as the factory preset");
        ybutton(B_REC, 2100);
        ycheck(!yei_store_edited(1) && TSEL->p[P_TRANS] == f_tr && TSEL->p[P_LEVEL] == f_lv,
               "P-01/P-02: SEQ REC held 2 s: RANGE and LEVEL back to factory too");
        yload(OTHER[0]);                                 /* J-PRO P11 the same */
        TSEL->p[P_TRANS] = (int16_t)(p_tr[0] == 12 ? 0 : 12);
        ybutton(B_SAVE, 100);
        ybutton(B_SAVE, 100);
        ybutton(B_REC, 2100);
        ycheck(!yei_store_edited(OTHER[0]) && TSEL->p[P_TRANS] == p_tr[0] && TSEL->p[P_LEVEL] == p_lv[0],
               "P-01: J-PRO P11 saved at another RANGE, SEQ REC held 2 s: its factory RANGE");
        TSEL->p[P_TRANS] = -24;
        TSEL->p[P_LEVEL] = 50;
        jr_store(3, 0);                                  /* WRITE to U14 */
        yload(1);
        jr_load(YEI_GU * 64u + 3u);
        ycheck(TSEL->user == 4u && TSEL->p[P_TRANS] == -24 && TSEL->p[P_LEVEL] == 50,
               "P-01/P-02: WRITE to U14: U14 opens with its RANGE and LEVEL (not the last preset's)");
    }

    /* YEI-G-02: a U preset comes back at power-on (the session keeps track 1's U slot) */
    {
        static project_t pj;
        static project_store_t st;
        jr_load(YEI_GU * 64u + 3u);                      /* U14, J-PRO's sound */
        project_capture(&pj);
        ycheck(proj_pack(&st, &pj) && pj.rsv == 4u, "G-02: the session holds track 1's U slot");
        yload(5);
        ycheck(proj_import(&pj, &st, sizeof st) && !project_restore_runtime(&pj) && TSEL->user == 4u,
               "G-02: .. restored with the session");
        jr_boot();
        ycheck(jr_cur(TSEL) == YEI_GU * 64u + 3u && TSEL->p[P_TRANS] == -24 && eng_idx(TSEL->eng_req) == ENGI_POLYMOD,
               "G-02: power-on: U14 again (its sound, its synth), not the preset it came from");
        up_put(3, 0);
        jr_load(YEI_GU * 64u + 3u);
        TSEL->user = 4u;
        jr_boot();
        ycheck(TSEL->user == 0u && jr_cur(TSEL) != YEI_NONE, "G-02: a U slot emptied since: a preset, not EMPTY");
    }

    /* YEI-G-06: a user's version of another synth (YEI_PUT): refused; one stored before plays factory */
    {
        up_rec_t r;
        ycheck(ys_fits(0, ENGI_JUNO) && !ys_fits(0, ENGI_LADDER) && !ys_fits(YEI_GU * 64u, ENGI_JUNO) &&
               ys_fits(YEI_GM * 64u, ENGI_LADDER) && !ys_fits(YEI_GM * 64u + 63u, ENGI_LADDER),
               "G-06: a user's version fits its preset's synth only (not U, not past a group's presets)");
        yload(YEI_GM * 64u);                             /* a LADDER sound .. */
        up_rec_from(&r, TSEL);
        ys_put_rec(0, &r);                               /* .. as A11's (as YEI_PUT took it before) */
        yload(0);
        ycheck(eng_idx(TSEL->eng_req) == ENGI_JUNO && jr_cur(TSEL) == 0u, "G-06: A11 holding a LADDER sound: J-106, A11");
        yei_store_reset(0);
    }

    /* (0.6, JJ) SEQ PLAY tapped: the synth before, SEQ REC tapped: the one after; (Jim) both together: J-FAV */
    ysetup();
    ybutton(B_PLAY, 100);
    ycheck(jr_synth_of(TSEL) == JR_L106 && jr_cur(TSEL) == 0u && str_eq(ui.msg, "J-FAV EMPTY: HOLD BT"),
           "0.6: SEQ PLAY from J-106: J-FAV empty, says so, the sound kept");
    ybutton(B_PLAY, 100);
    ycheck(jr_synth_of(TSEL) == YR_LLAST && str_eq(ui.msg, JR_SYN_NAME[YR_LLAST]), "0.6: SEQ PLAY again: the last synth (the stop passed)");
    ybutton(B_REC, 100);
    ycheck(jr_synth_of(TSEL) == YR_LLAST && str_eq(ui.msg, "J-FAV EMPTY: HOLD BT"), "0.6: SEQ REC from the last synth: J-FAV empty");
    ybutton(B_REC, 100);
    ycheck(jr_synth_of(TSEL) == JR_L106 && jr_cur(TSEL) == 0u, "0.6: SEQ REC again: J-106 on its A11");
    ybutton(B_REC, 100);
    ycheck(jr_synth_of(TSEL) == JR_LMINI && str_eq(ui.msg, "J-MINI"), "0.6: SEQ REC: J-MINI");
    jr_store(3u, 0);                                    /* (J-MINI's sound into FAV 4) */
    yload(YEI_GP * YEI_GSIZE + 1u);                     /* J-PRO */
    ybtn_down(B_PLAY);
    fm1_ms += 30u;
    ybtn_down(B_REC);
    ybtn_up(B_PLAY);
    ybtn_up(B_REC);
    ycheck(jr_cur(TSEL) == YEI_GU * YEI_GSIZE + 3u && str_eq(ui.msg, "J-FAV") && jr_pn() == &YEI_PMONO,
           "0.6 (Jim): SEQ PLAY + SEQ REC together from J-PRO: J-FAV (FAV 4, J-MINI's panel), nothing stepped on release");
    yload(0);
    ybtn_down(B_REC);
    ybtn_down(B_PLAY);
    ybtn_up(B_REC);
    ybtn_up(B_PLAY);
    ycheck(jr_cur(TSEL) == YEI_GU * YEI_GSIZE + 3u, "0.6: .. SEQ REC first, then SEQ PLAY: J-FAV too");
    up_put(3u, 0);                                      /* (J-FAV empty again) */
    yload(0);
    {   /* (QA C-02) J-C80 TOUCH on, then a knob moves its LFO > PITCH: the switch let go, and its pressure */
        yload(YEI_GE * YEI_GSIZE + 2u);
        ybutton(B_SEQ, 100);
        ycheck(ypn_seq_lit(0) && TSEL->at == 127, "0.5: J-C80 SEQ: TOUCH on, the pressure full");
        TSEL->p[P_LD_PIT]++;
        ysettle();
        ycheck(!ypn_seq_lit(0) && TSEL->at == 0, "0.5 (QA C-02): a knob moves TOUCH's value: let go, the pressure back to 0");
        yload(0);
        yblocks(40);
        ysetup();
    }
    TSEL->p[P_AMODE] = 0;
    ybutton(B_PLAY, 100);
    ybutton(B_PLAY, 100);
    ycheck(TSEL->p[P_AMODE] == AM_OFF, "0.5 (JJ): J-106 SEQ PLAY: not the ARP (its type is SCALE's now)");
    yui_button(B_SCL, 100);
    ycheck(TSEL->p[P_AMODE] == AM_UP && !strcmp(ui.msg, "ARP UP"), "0.5 (JJ): SCALE tapped, the ARP off: ARP UP");
    yui_button(B_SCL, 100);
    ycheck(TSEL->p[P_AMODE] == AM_DN, "0.5 (JJ): SCALE tapped again: ARP DN");
    {
        uint32_t k, mx = track_desc(TSEL, P_AMODE)->max, ok = 1;
        for (k = 2; k < mx; k++)
            yui_button(B_SCL, 100);
        ok &= TSEL->p[P_AMODE] == (int16_t)mx;
        yui_button(B_SCL, 100);
        ok &= TSEL->p[P_AMODE] == AM_UP;            /* (round, never OFF: ARP turns it off) */
        ycheck(ok, "0.5 (JJ): SCALE goes round every type back to UP (OFF is the ARP button's)");
    }
    {
        static const uint8_t RT[6] = {0, 1, 4, 2, 5, 3};
        uint32_t k, ok = 1;
        TSEL->p[P_ARATE] = 0;
        jr_dirty = 0;                               /* (the chorus above marked it) */
        for (k = 1; k <= 6u; k++) {
            yui_button(B_ENV, 100);
            ok &= TSEL->p[P_ARATE] == RT[k % 6u];
        }
        ycheck(ok && !jr_dirty, "0.5 (JJ): CHORD steps the ARP's rate 1/8 1/8T 1/16 1/16T 1/32 1/4 (no asterisk)");
    }
    TSEL->p[P_AMODE] = AM_OFF;
    go_home();

    /* J-106's pads as Jr-106's */
    ysetup();
    /* (0.7: a pad a button of the original's: 3 4 5 RANGE 16' 8' 4', 9 the VCF's ENV inverted, 11 12 13 CHORUS OFF I II) */
    jr_pad(2);
    ycheck(TSEL->p[P_TRANS] == -12 && j6_lit(2) && !j6_lit(3) && !j6_lit(4), "RANGE 16': an octave down, its pad alone lit");
    jr_pad(4);
    ycheck(TSEL->p[P_TRANS] == 12 && j6_lit(4) && !j6_lit(2), "RANGE 4': an octave up");
    jr_pad(3);
    ycheck(TSEL->p[P_TRANS] == 0 && j6_lit(3) && !j6_lit(4), "RANGE 8': back");
    {
        int32_t e = TSEL->p[P_ED_FLT];
        jr_pad(8);
        ycheck(TSEL->p[P_ED_FLT] == (e == 0 ? -1 : e == -1 ? 0 : clamp(-e, -64, 63)) && j6_lit(8) == (TSEL->p[P_ED_FLT] < 0),
               "ENV +/-: the sign flipped");
    }
    jr_pad(10);
    jr_pad(12);
    ycheck(TSEL->p[P_CHOR] == 2 && j6_lit(12) && !j6_lit(10) && !j6_lit(11), "CHORUS II: lit, OFF dark");
    jr_page_next();
    ycheck(jr_page == 1u, "KNOB BANK: the DCO page");
    jr_turn(7, 3);
    ycheck(jr_page == 1u && !jr_knob(7), "DCO K8: empty, nothing");
    jr_page_next();
    ycheck(jr_page == 2u && !jr_pads, "KNOB BANK: the FX page");
    jr_hot = 4;
    jr_page_next();
    ycheck(jr_pads && jr_page == 2u && jr_hot == 4u, "Yei 0.3: KNOB BANK after FX: the PADS page (FX's knob kept)");
    {
        int32_t r = TSEL->p[P_DLY];
        jr_turn(6, 3);
        jr_glide_flush(TSEL);
        ycheck(jr_pads && TSEL->p[P_DLY] != r, "Yei 0.3: PADS page: the knobs edit the page before it (FX K7 DLY)");
    }
    jr_page_next();
    ycheck(jr_page == 0u && !jr_pads, "KNOB BANK x3: FX, PADS, VCF again");
    {   /* (0.7) HPF is a knob again (the VCF page's first), the 106's four positions; no pad of that name */
        const yei_page_t *pg = &jr_pn()->pg[1];
        uint32_t k, q;
        int ok = !strcmp(pg->name, "VCF");
        jr_page = 1;
        for (k = 0; k < 8u && pg->k[k].param != P_E6; k++)
            ;
        ok &= k < 8u && !strcmp(pg->k[k].name, "HPF");
        for (q = 0; q < 16u; q++)
            ok &= !jr_pn()->pad[q].name || strcmp(jr_pn()->pad[q].name, "HPF");
        if (k < 8u) {
            jr_turn(k, -8);
            jr_glide_flush(TSEL);
            ok &= TSEL->p[P_E6] == 0;
            for (q = 1; q <= 3u; q++) {
                jr_turn(k, 1);
                jr_glide_flush(TSEL);
                ok &= TSEL->p[P_E6] == (int32_t)q && jr_page == 1u && !jr_pads;
            }
            jr_turn(k, 5);
            jr_glide_flush(TSEL);
            ok &= TSEL->p[P_E6] == 3;
        }
        jr_page = 0;
        ycheck(ok, "Yei 0.7: J-106's HPF: a knob of the VCF page, its 4 positions, no pad; the knobs' page left alone");
    }
    {   /* KNOB BANK's button, its LED lit on any page but the first */
        uint32_t kb = 1, home = 0, pr = 0, n;
        int32_t lr = 0;
        int ok = 1;
        for (n = 1; n <= 4u; n++) {
            kb = 1;
            jr_poll(&kb, &home, &pr, &lr);
            jr_pad_leds();
            ok = ok && (n == 3u ? jr_pads : !jr_pads && jr_page == n % 4u) && fm1_led[SMK_BTN_KNOB_BANK] == (n != 4u);
        }
        ycheck(ok, "Yei 0.3: KNOB BANK: 2, FX, PADS, 1 (its LED off on the first only)");
    }
    /* Yei 0.6: pad 16 free in every synth's table (the framework's TAP), pads 1, 3, 14 and 15 the synth's; the ARP button:
     * tap on / off, held its pages */
    {
        /* (0.7: the 11 synths; J-106 and J-PRO follow the original's panel and leave pads free: J-106 its 14, J-PRO 4, 5,
         * 14 and 15, no other synth any but the 16th; 0.7.3: no TAP) */
        uint32_t g, q, nf, n;
        int ok = 1;
        for (g = 0; g < 11u; g++) {
            yload(YG11[g] * YEI_GSIZE);
            for (q = 0, nf = 0; q < 16u; q++) {
                nf += !jr_pn()->pad[q].name;
                ok = ok && (!jr_pn()->pad[q].name || jr_pn()->pad[q].col == jr_pn()->pad[0].col);
            }
            ok = ok && (jr_pn()->pad[2].name || jr_pn() == &YEI_PCZ) && !jr_pn()->pad[15].name && jr_pn()->pad[0].name &&
                 strcmp(jr_pn()->pad[0].name, "KNOBS") && nf == (YG11[g] == YEI_GA ? 2u : YG11[g] == YEI_GP ? 5u :
                        jr_pn() == &YEI_PB3 || jr_pn() == &YEI_PCOMBO ? 2u : jr_pn() == &YEI_PCZ ? 3u : 1u);   /* (0.7.9, JJ: no ROT pad, the wheel) */
        }
        ycheck(ok, "Yei 0.7: pad 16 free in the 11 tables, 1 and 3 the synth's, one colour; free pads: J-106's 14, J-PRO's 4, 5, 14, 15, J-B3's 5, J-FISA's 6, J-CZ1's 3, 4");
        ysetup();
        TSEL->p[P_AMODE] = 0;
        yui_button(B_ARP, 100);
        ycheck(TSEL->p[P_AMODE] == AM_UP && ui.home && !jr_dirty, "Yei 0.3: ARP tapped: the ARP on (UP), the panel stays");
        yui_button(B_ARP, 100);
        ycheck(TSEL->p[P_AMODE] == AM_OFF && ui.home, "Yei 0.3: ARP tapped again: off");
        yui_button(B_ARP, 800);
        ycheck(TSEL->p[P_AMODE] == AM_OFF && ui.home && jr_arpg && jr_knob(0) && jr_knob(0)->param == YEI_K_BPM && jr_knob(1) && jr_knob(1)->param == P_AMODE,
               "0.7.6: ARP held 0.6 s: its page of round knobs in the panel (the ARP unchanged)");
        {   /* BPM there: the song's (no asterisk), up and down, its ends */
            int32_t b0 = song.g[G_BPM];
            fm1_ms += 300, jr_turn(0, 1);
            ok = song.g[G_BPM] == b0 + 1 && !jr_dirty;
            fm1_ms += 300, jr_turn(0, -1);
            ok = ok && song.g[G_BPM] == b0;
            ycheck(ok, "the ARP page's K1: BPM, one a step, the sound not marked");
            ydraw(), yshot("j106_arp_page");
        }
        {   /* a project stored with HOLD on, the ARP on or off: NOTE REPEAT lets it go */
            for (n = 0, ok = 1; n < 2u; n++) {
                TSEL->p[P_AMODE] = n ? AM_UP : AM_OFF, TSEL->p[P_AHOLD] = 1;
                yui_button(B_LFO, 100);
                ok = ok && !TSEL->p[P_AHOLD];
            }
            TSEL->p[P_AMODE] = AM_OFF;
            ycheck(ok, "a stored HOLD, the ARP on or off: NOTE REPEAT turns it off (it has no knob now)");
        }
        yui_button(B_ARP, 100);
        ycheck(TSEL->p[P_AMODE] == AM_UP && ui.home && jr_arpg,
               "0.7.6: ARP tapped on its page: on, the page stays");
        TSEL->p[P_AHOLD] = 0;
        yui_button(B_LFO, 100);
        ycheck(TSEL->p[P_AHOLD] == 1 && ui.home && jr_arpg,
               "0.7.6: NOTE REPEAT tapped on the ARP page: HOLD on, the page stays");
        jr_page_next();
        ycheck(!jr_arpg && jr_page == 0u, "0.7.6: KNOB BANK on the ARP page: the page before it");
        TSEL->p[P_AMODE] = 0;
        go_home();
        jr_dirty = 0;
        yui_button(B_LFO, 100);
        ycheck(TSEL->p[P_AHOLD] == 0 && ui.home && !jr_dirty, "Yei 0.3: NOTE REPEAT tapped on the panel: HOLD off, not marked *");
        yui_button(B_LFO, 100);
        ycheck(TSEL->p[P_AHOLD] == 0 && ui.home && !jr_dirty && !strcmp(ui.msg, "HOLD: ARP IS OFF"),
               "0.5 (JJ): NOTE REPEAT tapped with the ARP off: HOLD stays off (HOLD: ARP IS OFF said)");
        TSEL->p[P_AMODE] = AM_UP;
        yui_button(B_LFO, 100);
        ycheck(TSEL->p[P_AHOLD] == 1 && ui.home && !jr_dirty && !strcmp(ui.msg, "HOLD ON"),
               "Yei 0.3: NOTE REPEAT tapped with the ARP on: HOLD on (HOLD ON said), the panel stays");
        ydraw();
        yshot("j106_hold_btn");
        TSEL->p[P_AHOLD] = 0;
        {   /* the faders' bank on the footer, every page (PATCH too): ENV white, FX blue, at its small line's end */
            static uint16_t s0[240 * 240];
            uint32_t q, pg, k, fy, fl;
            int ok = 1;
            for (pg = 0; pg < 5u; pg++) {
                jr_page = pg < 3u ? pg : 2u;
                jr_pads = pg == 3u;
                jr_patch = pg == 4u;
                smk_fbank = 0;
                ydraw();
                memcpy(s0, host_screen, sizeof s0);
                /* (0.7: the thin footer of the round knobs' pages and PADS: the bank a word in its one line) */
                fl = jr_cmp() ? (uint32_t)(JR_LIMC_X + JR_LIMC_W) : (uint32_t)JR_FB_L;
                smk_fbank = 1;
                ydraw();
                ok &= memcmp(s0, host_screen, sizeof s0);
                for (k = 0; k < 240u * 240u; k++)       /* (nothing else moved) */
                    if (s0[k] != host_screen[k] && (k / 240u < (uint32_t)(240 - JR_FH) || k % 240u < fl))
                        ok = 0;
                if (pg == 3u)
                    yshot("pads_j106_fx_bank");
            }
            smk_fbank = 0;
            jr_page = jr_pads = jr_patch = 0;
            ycheck(ok, "Yei 0.3: the faders' bank (FADERS ENV / FX) on the footer of every page (PATCH too)");
        }
    }

    /* ---- QA round 1 (f4c51e1): regression checks ---- */
    /* YEI-A-01: SEQ, SEQ PLAY, SEQ REC never reach Felucca's sequencer, on any screen */
    ysetup();
    ui.home = 0;                                        /* a Felucca page (the ARP button opened its page) */
    TSEL->p[P_AMODE] = 0;
    yui_button(B_PLAY, 50);
    yblocks(4);
    ycheck(!song.playing && !transport_req,
           "A-01: SEQ PLAY on a Felucca page: no transport");
    yui_button(B_REC, 100);
    yblocks(4);
    ycheck(!song.rec && !song.playing && !ui.ly && !ui.layer, "A-01: SEQ REC tapped there: no recording, no layer");
    yui_button(B_REC, 1500);
    ycheck(!song.rec && !ui.ly && !ui.layer, "A-01: SEQ REC held there: no REC layer");
    yui_button(B_SEQ, 100);
    ycheck(cur_fam() != FAM_SEQ && !ui.ly && !ui.layer,
           "A-01: SEQ tapped there: no SEQ page or layer");
    yui_button(B_SEQ, 1500);
    ycheck(!ui.ly && !ui.layer, "A-01: SEQ held there: no SEQ TOOLS layer");
    ui.home = 1;
    yui_button(B_PLAY, 50);
    yblocks(4);
    ycheck(!song.playing && !transport_req, "A-01: SEQ PLAY on the panel (through ui_input): no transport");
    yui_button(B_REC, 50);
    ycheck(!song.rec, "A-01: SEQ REC on the panel (through ui_input): no recording");
    ui.menu = 1;
    {
        int32_t m = TSEL->p[P_AMODE];
        yui_button(B_PLAY, 50);
        yblocks(4);
        ycheck(!song.playing && TSEL->p[P_AMODE] == m, "A-01: SEQ PLAY in the menu: nothing");
    }
    ui.menu = 0;
    song.rec = 1;                                       /* (armed by another path: the editor, a session) */
    ui_input();
    ycheck(!song.rec, "A-01: recording armed by another path: off again");
    {                                                   /* a transport from another path (a DAW's MIDI Start) with a */
        track_t *t = TSEL;                              /* pattern in the track: no step plays */
        uint32_t k, g = 0;
        TSEL->p[P_AMODE] = 0;
        t->p[P_SLEN] = 4;
        for (k = 0; k < 4u; k++) {
            memset(&t->step[k], 0, sizeof t->step[k]);
            t->step[k].time = ST_NOTE;
            t->step[k].n = 1;
            t->step[k].note[0] = 60;
            t->step[k].vel = 100;
        }
        transport_req = 1;
        for (k = 0; k < 400u; k++) {
            yblocks(1);
            g |= ygates(t);
        }
        ycheck(song.playing && !g, "A-01: transport started by MIDI with steps in the pattern: no step sounds");
        transport_req = 2;
        yblocks(4);
        for (k = 0; k < 4u; k++)
            memset(&t->step[k], 0, sizeof t->step[k]);
    }

    /* YEI-P-03: RANGE's LED on J-MINI / J-PRO / J-FISA / J-C80: lit in every position (0.6: four even steps) */
    ysetup();
    {
        /* (0.7: J-MINI and J-PRO have the original's switches there, no RANGE pad; every synth that has one) */
        uint32_t k, r, n = 0, ok = 1;
        for (k = 0; k < 11u; k++) {
            yload(YG11[k] * YEI_GSIZE);
            if (!jr_pn()->pad[1].name || strcmp(jr_pn()->pad[1].name, "RANGE"))
                continue;
            for (r = 0, n++; r < 4u; r++) {
                static const int W[4] = {10, 26, 55, 1};
                /* (J-8's is VCO-1's, 16' .. 2'; the others' 32' .. 4') */
                TSEL->p[P_TRANS] = (int16_t)(r * 12 - (YG11[k] == YEI_GJ ? 12 : 24));
                ok &= jr_pn()->pad_lit(1) == W[r] || (printf("yei:   %s RANGE %u: %d\n", jr_pn()->logo, r, jr_pn()->pad_lit(1)), 0);
            }
        }
        ysetup();
        ycheck(ok && n == 7u, "P-03: RANGE pad lit 10 / 26 / 55 / 100 % on the seven synths that have it");
    }

    /* YEI-P-04: the faders pick the value up again after the same preset is loaded again (A12 Brass Swell: A11's
     * ATTACK is 3 since 0.6.4, inside a fader's own catch at 1) */
    ysetup();
    yload(1);
    {
        int32_t a0 = TSEL->p[P_ATK], v;
        for (v = 127; v >= 0; v -= 4)
            jr_fader(0, (uint32_t)v);
        jr_fader(0, 0);
        ycheck(TSEL->p[P_ATK] == 0, "P-04: fader 1 caught ATTACK, down to 0");
        yload(1);                                       /* (PATCH to the same number, BACK TO FACTORY ..) */
        a0 = TSEL->p[P_ATK];
        jr_fader(0, 1);
        ycheck(TSEL->p[P_ATK] == a0 && a0 > 6, "P-04: A12 loaded again: the fader does not jump (picks it up again)");
        jr_turn(0, 3);
        ybutton(B_REC, 2100);                           /* BACK TO FACTORY */
        a0 = TSEL->p[P_ATK];
        jr_fader(0, 2);
        ycheck(TSEL->p[P_ATK] == a0 && a0 > 6, "P-04: BACK TO FACTORY: the fader does not jump");
    }

    /* Yei 0.2: the FX fader bank (jr_ffx): 1 VOLUME, 2 REV LEVEL, 3 DLY LEVEL, 4 CHORUS (0.6) of the selected track, the
     * knobs' own values; each picks its value up first (nothing jumps), VOLUME global (no asterisk), the rest the patch's */
    ysetup();
    {
        track_t *t = TSEL;
        int32_t r0 = t->p[P_REV], v, st = r0 < 64 ? 127 : 0;
        smk_master = 724;
        jr_fx_reset();
        jr_dirty = 0;
        jr_ffx(0, 0);
        ycheck(smk_master == 724 && strstr(ui.msg, "VOLUME") && strstr(ui.msg, " UP"),
               "FX bank: fader 1 far below VOLUME: nothing yet, VOLUME .. UP");
        for (v = 0; v <= 127; v += 4)
            jr_ffx(0, (uint32_t)v);
        jr_ffx(0, 127);
        ycheck(smk_master == 1023 && !jr_dirty, "FX bank: fader 1 picked VOLUME up, to the top; global, no asterisk");
        jr_ffx(1, (uint32_t)st);
        ycheck(jr_target(t, P_REV) == r0 && !jr_dirty, "FX bank: fader 2 away from REV LEVEL: no jump");
        for (v = st; st ? v >= 0 : v <= 127; v += st ? -4 : 4)
            jr_ffx(1, (uint32_t)v);
        jr_ffx(1, st ? 0u : 127u);                      /* (the end of the travel: past REV LEVEL) */
        jr_ffx(1, 40);
        jr_glide_flush(t);
        ycheck(t->p[P_REV] == 40 && jr_dirty, "FX bank: fader 2 picked REV LEVEL up: 40, the asterisk");
        jr_ffx(2, (uint32_t)clamp(t->p[P_DLY], 0, 127));
        jr_ffx(2, 30);
        jr_glide_flush(t);
        ycheck(t->p[P_DLY] == 30, "FX bank: fader 3 at DLY LEVEL takes it: 30");
        t->p[P_DLY] = 100;                              /* (changed elsewhere: a knob, MIDI) */
        jr_ffx(2, 32);
        jr_glide_flush(t);
        ycheck(t->p[P_DLY] == 100 && strstr(ui.msg, " UP"), "FX bank: DLY LEVEL changed elsewhere: fader 3 picks it up again");
        jr_ffx(2, 99);
        jr_glide_flush(t);
        ycheck(t->p[P_DLY] == 99, "FX bank: .. reached, it follows again");
        jr_page = 2;                                    /* (the FX page) */
        ychorus();
        jr_page = 2;
        jr_fseed(0, 0);                                 /* the ENV bank too: ATTACK 0, a fast push */
        t->p[P_ATK] = 0;
        jr_fader(0, 4);
        ycheck(t->p[P_ATK] == 4, "ENV bank: a fast first push from the bottom past ATTACK 0 takes it over (YEI-F-01)");
        jr_ffx(1, 41);
        ycheck(jr_hot == 2u, "FX bank: fader 2: REV LEVEL's knob lit");
        smk_fbank = 1;                                  /* (the footer: FADERS FX, as main.c's fader path has it) */
        ydraw();
        yshot("j106_fx_fader");                         /* the FX page, REV LEVEL lit */
        jr_page = 0;
        t->p[P_DLY] = 127;                              /* (a long message: DLY LEVEL 10.0 UP) */
        jr_ffx(2, 20);
        ycheck(!strcmp(ui.msg, "ECHO LEVEL 10.0 UP"), "FX bank: the status bar says what fader 3 has to reach");
        ui.force = 1;
        ui_draw();
        yshot("j106_fx_fader_msg");                     /* the VCF page, the FX fader's value on the status bar */
        smk_fbank = 0;
        ui.msg_t = 0;
        smk_master = 724;
    }
    {                                                   /* (0.3.1, JJ) the factory sounds of J-MINI J-PRO J-FISA */
        static const uint8_t G[4] = {YEI_GM, YEI_GP, YEI_GO, YEI_GE};   /* J-C80: no reverb, delay or drive */
        uint32_t g, k, bad = 0;
        ysetup();
        for (g = 0; g < 4u; g++)
            for (k = 0; k < 24u; k++)
                if (yload(G[g] * YEI_GSIZE + (k / 8u) * 8u + k % 8u) &&
                    (TSEL->p[P_REV] | TSEL->p[P_DLY] | TSEL->p[P_DIST]))
                    bad++;
        ycheck(!bad, "factory J-MINI J-PRO J-FISA J-C80: REV DLY DRIVE at 0 (0.3.1)");
    }

    /* YEI-P-05 / A-04: the momentary SEQ functions: never into another preset, never stuck */
    ysetup();
    yload(YEI_GM * YEI_GSIZE);                          /* J-MINI M11 */
    {
        track_t *t = TSEL;
        int32_t p0, p1;
        yload(YEI_GM * YEI_GSIZE + 1u);
        p1 = t->p[P_LD_PIT];
        yload(YEI_GM * YEI_GSIZE);
        t->p[P_LD_PIT] = 20;                            /* (M11 edited) */
        p0 = 20;
        jr_patch_step(1);                               /* > : M12 (0.6: SEQ PLAY steps synths, no vibrato switch) */
        (void)p0;
        ybtn_down(B_SEQ);                               /* GLIDE the other way */
        yload(0);                                       /* another synth while held */
        ybtn_up(B_SEQ);
        yload(YEI_GM * YEI_GSIZE + 1u);
        {
            int32_t g = t->p[P_GLIDE];
            ybtn_down(B_SEQ);
            ycheck(ypn_seq_lit(0) && t->p[P_GLIDE] >= g, "P-05: J-MINI SEQ after a synth change while on: works at once");
            ybtn_up(B_SEQ);
            ybtn_down(B_SEQ);
            ybtn_up(B_SEQ);
            ycheck(t->p[P_GLIDE] == g, "0.5 (JJ): .. pressed again: off, its GLIDE back");
        }
        yload(YEI_GE * YEI_GSIZE);                      /* J-C80: TOUCH held, J-106 loaded, let go */
        ybtn_down(B_SEQ);
        ycheck(t->at == 127, "P-05: J-C80 SEQ held: TOUCH (pressure 127)");
        yload(0);
        ybtn_up(B_SEQ);
        ycheck(t->at == 0, "P-05: .. J-106 loaded while held: no pressure left");
        yload(YEI_GE * YEI_GSIZE);
        ybtn_down(B_SEQ);
        jr_patch_step(-1);
        ycheck(t->at == 0, "P-05: J-C80 TOUCH on, < : the pressure off at once");
        ybtn_up(B_SEQ);
        yload(YEI_GE * YEI_GSIZE);
        ybtn_down(B_SEQ);
        ybtn_up(B_SEQ);
        ycheck(t->at == 127, "0.5 (JJ): J-C80 TOUCH a switch: let go, the pressure stays");
        ybtn_down(B_SEQ);
        ybtn_up(B_SEQ);
        ycheck(t->at == 0, "0.5 (JJ): .. SEQ again: the pressure off");
    }
    /* YEI-A-05: BT with a SEQ function held saves the preset's value, not the momentary one */
    ysetup();
    yload(YEI_GM * YEI_GSIZE);
    {
        track_t *t = TSEL;
        int32_t g = t->p[P_GLIDE];
        ybtn_down(B_SEQ);
        ycheck(t->p[P_GLIDE] != g, "A-05: J-MINI M11 SEQ held: GLIDE the other way");
        ybutton(B_SAVE, 50);
        ybutton(B_SAVE, 50);
        ybtn_up(B_SEQ);
        ycheck(t->p[P_GLIDE] != g && ypn_seq_lit(0), "0.5 (JJ): .. saved with SEQ on: the switch stays on");
        yload(YEI_GM * YEI_GSIZE + 1u);
        yload(YEI_GM * YEI_GSIZE);
        ycheck(yei_store_edited(YEI_GM * YEI_GSIZE) && t->p[P_GLIDE] == g,
               "A-05: BT tapped with SEQ on: M11 saved with its own GLIDE");
        yei_store_reset(YEI_GM * YEI_GSIZE);
    }

    /* (0.6.2, JJ) J-MINI's brass, pads, stabs, bell and INIT are POLY as in LIVEnPERF, the basses and leads mono */
    ysetup();
    {
        static const char *const PO[8] = {"Fat Brass", "Init", "Sweep Pad", "Fat Stab", "Soft Brass", "Brass Stab", "Hollow Pad", "Tine Bell"};
        uint32_t k, j, ok = 1, np = 0;
        for (k = 0; k < yg_count(YEI_GM); k++) {
            const char *nm;
            yload(YEI_GM * YEI_GSIZE + k);
            nm = ENGINES[ENGI_LADDER]->presets[TSEL->preset].name;
            for (j = 0; j < 8u && !str_eq(nm, PO[j]); j++)
                ;
            np += j < 8u;
            ok &= TSEL->p[P_VOICE] == (j < 8u ? V_POLY : V_LEGATO);
        }
        ycheck(ok && np == 8u, "J-MINI: 8 presets load POLY, 16 LEGATO");
        yload(YEI_GM * YEI_GSIZE);
        TSEL->p[P_VOICE] = V_LEGATO;
        /* (0.7, the Minimoog's panel: VOICE is pad 15) */
        ok = !strcmp(YEI_PMONO.pad[14].name, "VOICE");
        jr_pad(14);
        ycheck(ok && TSEL->p[P_VOICE] == V_POLY && YEI_PMONO.pad_lit(14) == 10, "J-MINI VOICE: LEGATO -> POLY (its least light)");
        jr_pad(14);
        ycheck(TSEL->p[P_VOICE] == V_MONO && YEI_PMONO.pad_lit(14) == 39, "J-MINI VOICE: POLY -> MONO");
        jr_pad(14);
        ycheck(TSEL->p[P_VOICE] == V_LEGATO && YEI_PMONO.pad_lit(14) == 1, "J-MINI VOICE: MONO -> LEGATO (full)");
    }

    /* YEI-P-08: WRITE asks before it replaces an occupied U slot */
    ysetup();
    {
        char n[17];
        jr_write = 1;
        jr_ppage = 2;
        jr_pad(8 + 2);                                  /* U33: empty, written at once */
        ycheck(jr_cur(TSEL) == YEI_GU * YEI_GSIZE + 18u && jr_user_info(18, n) && str_eq(n, JUNO_PRESETS[0].name),
               "P-08: WRITE to an empty U slot: written at once");
        yload(1);                                       /* A12 */
        jr_write = 1;
        jr_ppage = 2;
        jr_pad(8 + 2);                                  /* U33 holds A11's: asks */
        ycheck(jr_write && jr_cur(TSEL) == 1u && jr_user_info(18, n) && str_eq(n, JUNO_PRESETS[0].name),
               "P-08: WRITE to an occupied U slot: the first tap asks (U33 USED), nothing written");
        jr_pad(8 + 3);                                  /* another slot: the question is gone */
        jr_write = 1;
        jr_pad(8 + 2);
        ycheck(jr_write && jr_user_info(18, n) && str_eq(n, JUNO_PRESETS[0].name), "P-08: another pad between: asks again");
        jr_pad(8 + 2);
        ycheck(!jr_write && jr_cur(TSEL) == YEI_GU * YEI_GSIZE + 18u && jr_user_info(18, n) && !str_eq(n, JUNO_PRESETS[0].name),
               "P-08: the same slot tapped again: replaced");
    }

    /* YEI-P-09: ENV at its full positive travel reads 10.0; YEI-P-11: DLY TYPE's names whole */
    ysetup();
    {
        char nm[16], v[24];
        uint32_t k;
        jr_page = 1;
        TSEL->p[P_ED_FLT] = 63;
        jr_kshow(3, nm, v);
        ycheck(str_eq(v, "10.0"), "P-09: J-106 ENV + at its maximum: 10.0");
        TSEL->p[P_ED_FLT] = -64;
        jr_kshow(3, nm, v);
        jr_page = 0;
        ycheck(str_eq(v, "10.0"), "P-09: ENV - at its maximum: 10.0");
        jr_page = 2;
        for (k = 0; k < 8u && !(jr_knob(k) && jr_knob(k)->param == YEI_K_DLYTYPE); k++)
            ;
        song.g[G_JDTYPE] = 1;
        jr_kshow(k, nm, v);
        ycheck(str_eq(v, N_JDTYPE[1]), "P-11: DLY TYPE: its word whole");
        song.g[G_JDTYPE] = 0;
        jr_page = 0;
    }

    /* YEI-G-03: BACK TO FACTORY says when it could not (here: the transport the store refuses to erase under) */
    ysetup();
    jr_turn(0, 3);
    jr_glide_flush(TSEL);
    ybutton(B_SAVE, 50);
    ybutton(B_SAVE, 50);
    ycheck(yei_store_edited(0), "G-03: A11 saved (EDITED)");
    ybutton(B_REC, 2100);
    ycheck(!yei_store_edited(0) && str_eq(ui.msg, "BACK TO FACTORY"), "G-03: BACK TO FACTORY when it did");

    /* ---- the screens ---- */
    ysetup();
    yload(0u * 64u + 8u * 1u + 2u);                     /* A23 */
    jr_page = 0;
    jr_hot = 4;
    ydraw();
    yshot("j106_vcf");
    {   /* the battery as LIVEnPERF's (JJ, 25-Dec): three bars at its three levels, none under them; USB: 1, 2, 3 in turn */
        int32_t p0, p1, p2, p3, pu;
        usb.config = 0;
        song.batt_raw = 587, p0 = jr_batt_shown();
        song.batt_raw = 586, p1 = jr_batt_shown();
        ydraw();
        yshot("batt_2");
        song.batt_raw = 549, p2 = jr_batt_shown();
        ydraw();
        yshot("batt_1");
        song.batt_raw = 534, p3 = jr_batt_shown();
        ydraw();
        yshot("batt_0");
        usb.config = 1;
        pu = jr_batt_shown();
        ydraw();
        yshot("batt_usb");                              /* (0.6, Jim's photo) inside the SMK's visible screen */
        {
            int32_t xx, yy, far = 0;
            for (yy = 0; yy < 28; yy++)
                for (xx = 230; xx < 240; xx++)
                    far |= host_screen[yy * 240 + xx] != host_screen[yy * 240];   /* (the header's ground, x 0) */
            ycheck(!far, "the battery on USB: nothing past x 229 (the SMK's edge)");
        }
        song.batt_raw = 0;
        ydraw();
        ycheck(p0 == 3 && p1 == 2 && p2 == 1 && p3 == 0 && pu >= 4 && pu <= 6,
               "the battery's bars at LIVEnPERF's levels (3 2 1 0; USB in turn)") ||
            printf("yei:   %d %d %d %d %d\n", (int)p0, (int)p1, (int)p2, (int)p3, (int)pu);
    }
    jr_page = 1;
    jr_hot = 1;
    ydraw();
    yshot("j106_dco");
    jr_page = 2;
    jr_hot = 4;
    ydraw();
    yshot("j106_fx");
    jr_page = 0;
    jr_hot = 0;
    jr_turn(0, 5);
    jr_glide_flush(TSEL);
    jr_dirty = 1;
    ydraw();
    yshot("j106_changed");                              /* the asterisk */
    jr_save_here();
    jr_save_here();                                     /* (0.3.1: the second tap saves) */
    ydraw();
    yshot("j106_edited");                               /* SAVED: the EDITED tag */
    TSEL->p[P_AMODE] = AM_CHORD;                        /* (YEI-A-09: the arp's mode and HOLD on the status bar) */
    TSEL->p[P_AHOLD] = 1;
    jr_page = 2;
    ydraw();
    yshot("j106_arp_hold");
    TSEL->p[P_AMODE] = AM_REPEAT;                       /* (the longest, with J-106's chorus: nothing over the logo) */
    TSEL->p[P_CHOR] = 3;
    jr_page = 0;
    ydraw();
    yshot("j106_arp_chorus");
    TSEL->p[P_CHOR] = 0;
    TSEL->p[P_AMODE] = 0;
    TSEL->p[P_AHOLD] = 0;
    jr_page = 0;
    jr_fader(1, 20);
    ydraw();
    yshot("j106_env");                                  /* a fader: the envelope view, for a moment */
    jr_view_t = 0;
    jr_patch = 1;
    jr_plist = JR_L106;
    jr_ppage = 18;                                      /* J-106 145-152 (C-) */
    ydraw();
    yshot("j106_patch");
    ycheck(!strcmp(yfoot, "FADERS|ENV|KNOBS|LIM|0|PATCH|145-152|J-106|") && !yfoot_cut && yfoot_x1 <= 232,
           "Yei 0.4: PATCH's footer (screen B): PATCH, 145-152, J-106") || printf("yei:   footer %s\n", yfoot);
    jr_patch = 0;
    jr_write = 1;
    jr_ppage = 0;
    ydraw();
    yshot("j106_write");
    ycheck(!strcmp(yfoot, "FADERS|ENV|KNOBS|LIM|0|WRITE|1-8|J-FAV|"), "Yei 0.6: WRITE's footer (screen B): WRITE, 1-8, J-FAV") || printf("yei:   footer %s\n", yfoot);
    jr_write = 0;
    {   /* Yei 0.3: the footer: the list, PRESET and the number in it (no GROUP, no BANK); the widest: 256 EDITED */
        int ok;
        yload(255u);                                     /* J-106 256 (D88) */
        yei_store_save(255u);
        ydraw();
        yshot("j106_footer_256");
        ok = jr_dial() || (!strcmp(yfoot, "FADERS|ENV|KNOBS|LIM|0|VCF|256|EDITED|") && !yfoot_cut && yfoot_x1 <= 232);   /* (round knobs: the number and EDITED on the band) */
        ycheck(ok, "Yei 0.4: footer (screen B): VCF, 256, EDITED: fits, nothing cut") || printf("yei:   footer %s\n", yfoot);
        yei_store_reset(255u);
        yload(YEI_GO * 64u + 12u);                       /* J-FISA 13 */
        ydraw();
        yshot("jcombo_footer_13");
        ycheck(jr_dial() || !strcmp(yfoot, "FADERS|ENV|KNOBS|LIM|0|VOICES|13|"), "Yei 0.4: footer (screen B): VOICES, 13") || printf("yei:   footer %s\n", yfoot);
        jr_store(13u, 0);                                /* USER 14 (J-FISA's sound) */
        ydraw();
        yshot("user_footer_14");
        ycheck(jr_dial() || !strcmp(yfoot, "FADERS|ENV|KNOBS|LIM|0|VOICES|14|J-FAV|") && !strstr(yfoot, "GROUP") && !strstr(yfoot, "BANK"),
               "Yei 0.6: footer (screen B): VOICES, 14, J-FAV") || printf("yei:   footer %s\n", yfoot);
        jr_patch = 1;
        jr_ppage = 1;
        ydraw();
        yshot("user_patch");
        jr_patch = 0;
        up_put(13u, 0);
        yload(10u);
    }
    {   /* Yei 0.1.1 (UX's mock-up 2): every preset name of every group fits the top band with its asterisk, in the
         * largest of AF_Q 46, AF_R 40, AF_P 34, AF_J 24, AF_M within 226 px (jr_draw_name); how many in each; the
         * J-106's widest in AF_Q, shown */
        static const aafont_t *const F[5] = {&AF_R, &AF_R, &AF_P, &AF_J, &AF_M};   /* (0.4, screen B: 40 at most) */
        char n[24];
        uint32_t g, l, best = 0, bw = 0, worst = 0, cnt[5] = {0}, all = 0, k;
        int ok = 1;
        for (g = 0; g < YEI_GU; g++)
            for (l = 0; l < yg_count(g); l++) {
                uint32_t w = 0, wq;
                if (!jr_name_of(g * YEI_GSIZE + l, n))
                    continue;
                str_cpy(n + str_len(n), "*", sizeof n - str_len(n));
                for (k = 0; k < 5u; k++)
                    if ((w = (uint32_t)text_w(F[k], n)) <= 226u || k == 4u)
                        break;
                cnt[k]++;
                all++;
                if (k >= 3u && getenv("YEI_LONGNAMES"))      /* (the list for UX: the names below AF_P) */
                    printf("yei: long name %c%u%u \"%s\" %u px in AF_P\n", YEI_GROUPS[g].letter, (unsigned)(l / 8u + 1u),
                           (unsigned)(l % 8u + 1u), n, (unsigned)text_w(&AF_P, n));
                wq = (uint32_t)text_w(&AF_Q, n);
                if (w > 226u)
                    ok = 0;
                if (w > worst)
                    worst = w;
                if (YEI_GROUPS[g].engi == ENGI_JUNO && wq > bw)
                    bw = wq, best = g * YEI_GSIZE + l;
            }
        printf("yei: widest name %u px; of %u names (with *): %u -, %u AF_R 40, %u AF_P 34, %u AF_J, %u AF_M "
               "(J-106's widest in AF_Q: %u px, %c%u%u)\n", (unsigned)worst, (unsigned)all, (unsigned)cnt[0],
               (unsigned)cnt[1], (unsigned)cnt[2], (unsigned)cnt[3], (unsigned)cnt[4], (unsigned)bw,
               YEI_GROUPS[best / YEI_GSIZE].letter, (unsigned)(best % 64u / 8u + 1u), (unsigned)(best % 8u + 1u));
        ycheck(ok, "Yei 0.1.1: every preset name fits the top band (with the asterisk)");
        yload(best);
        jr_page = 0;
        ydraw();
        yshot("j106_longname");
    }
    jr_page = 0;
    yload(YEI_GO * YEI_GSIZE + 1u);                     /* J-FISA: O12 */
    ydraw();
    yshot("jcombo");
    {   /* (0.7, the Minimoog's panel) J-MINI's OSC page: K5 is OSC-2's wave alone, the original's six (TRI SHARK SAW SQR
         * WIDE NARR), its RANGE (K3) and FREQUENCY (K4) kept */
        char n[16], v[24], r0[24], f0[24], r1[24], f1[24];
        int ok = 1, i;
        static const char *const W[6] = {"TRI", "SHARK", "SAW", "SQR", "WIDE", "NARR"};
        yload(YEI_GM * YEI_GSIZE);
        jr_page = 1;
        jr_turn(2, 1), jr_turn(3, 5);                   /* (a RANGE and a FREQUENCY of its own) */
        jr_glide_flush(TSEL);
        jr_kshow(2, n, r0);
        ok &= !strcmp(n, "OSC-2 RANGE");
        jr_kshow(3, n, f0);
        for (i = 0; i < 8; i++)
            jr_turn(4, -1);
        jr_glide_flush(TSEL);
        for (i = 0; i < 6; i++) {
            jr_kshow(4, n, v);
            jr_kshow(2, r1, r1), jr_kshow(3, f1, f1);
            ok &= !strcmp(n, "OSC-2 WAVE") && !strcmp(v, W[i]) && !strcmp(r0, r1) && !strcmp(f0, f1);
            jr_turn(4, 1);
            jr_glide_flush(TSEL);
        }
        jr_kshow(4, n, v);
        ok &= !strcmp(v, "NARR");                       /* (the last: it stays) */
        ycheck(ok, "Yei 0.7: J-MINI OSC K5 OSC-2 WAVE: TRI SHARK SAW SQR WIDE NARR, its range and frequency kept");
        jr_page = 0;
        yload(YEI_GM * YEI_GSIZE);
    }
    {   /* YEI-A-13: the arp's mode and HOLD on the status bar, every synth, every page (no bare "ARP") */
        static const uint32_t G[5] = {YEI_GA, YEI_GM, YEI_GP, YEI_GO, YEI_GE};
        uint32_t g, pg, m, h;
        int ok = 1;
        for (g = 0; g < 5u; g++) {
            yload(G[g] * YEI_GSIZE);
            TSEL->p[P_CHOR] = 0;
            for (pg = 0; pg < 4u; pg++)                 /* (3: the PADS page, Yei 0.3) */
                for (m = 0; m < NELEM(N_AMODE); m++)
                    for (h = 0; h < 2u; h++) {
                        char want[16];
                        if (!m && !h)
                            continue;
                        jr_page = (uint8_t)(pg < 3u ? pg : 2u);
                        jr_pads = pg == 3u;
                        TSEL->p[P_AMODE] = (int16_t)m;
                        TSEL->p[P_AHOLD] = (int16_t)h;
                        ydraw();
                        str_cpy(want, m ? N_AMODE[m] : "", sizeof want);
                        if (strncmp(jr_arp_txt, want, strlen(want)) ||
                            (h && !strchr(jr_arp_txt + strlen(want), 'H'))) {
                            ok = 0;
                            printf("yei: A-13 %s page %u mode %s hold %u: '%s'\n", jr_pn()->logo, pg, N_AMODE[m], h,
                                   jr_arp_txt);
                        }
                    }
            TSEL->p[P_AMODE] = 0;
            TSEL->p[P_AHOLD] = 0;
        }
        jr_page = jr_pads = 0;
        ycheck(ok, "YEI-A-13: the arp's mode and HOLD (or H) fit on the status bar of every synth's every page");
        yload(YEI_GO * YEI_GSIZE + 1u);
        jr_page = 0;
        TSEL->p[P_AMODE] = AM_UPDN;
        TSEL->p[P_AHOLD] = 1;
        ydraw();
        yshot("jcombo_arp_hold");
        TSEL->p[P_AMODE] = 0;
        TSEL->p[P_AHOLD] = 0;
    }
    {   /* YEI-P-10: every J-106 factory patch saved unchanged and opened again: every value as it was (B27, B32, B76
         * VCF LFO and C18 P_ED_SHP are 64, 10 patches with 0.6.4's depths: not clamped to 63) */
        static int16_t f[P_COUNT];
        uint32_t i, bad = 0, n64 = 0;
        for (i = 0; i < 256u; i++) {
            yload(i);
            memcpy(f, TSEL->p, sizeof f);
            n64 += TSEL->p[P_LD_FLT] == 64 || TSEL->p[P_LD_SHP] == 64 || TSEL->p[P_ED_SHP] == 64;
            jr_save_here();
            jr_save_here();                                     /* (0.3.1: the second tap saves) */
            yload((i + 1u) % 256u);
            yload(i);
            if (memcmp(f, TSEL->p, sizeof f))
                for (uint32_t q = 0; q < P_COUNT; q++)
                    if (f[q] != TSEL->p[q])
                        bad++, printf("yei: P-10 %c%u%u: parameter %u %d -> %d by save + load\n", 'A' + i / 64u,
                                      i / 8u % 8u + 1u, i % 8u + 1u, q, f[q], TSEL->p[q]);
            yei_store_reset((uint16_t)i);
        }
        ycheck(!bad && n64 == 10u, "YEI-P-10: the 256 J-106 patches saved unchanged come back the same (the ten at 64)");
        yload(64u + 8u + 6u);                           /* B27: K5 VCF LFO 10.0 at 64 */
        {
            char n[16], v[24];
            const yei_knob_t *k;
            jr_page = 1;
            for (i = 0; i < 8u; i++)
                if ((k = jr_knob(i)) && k->param == P_LD_FLT)
                    break;
            jr_kshow(i, n, v);
            fm1_ms += 500u;                             /* (a click of its own: no acceleration from a turn before) */
            ycheck(i < 8u && TSEL->p[P_LD_FLT] == 64 && !strcmp(v, "10.0") &&
                   (jr_turn(i, -1), jr_glide_flush(TSEL), TSEL->p[P_LD_FLT] == 63),
                   "YEI-P-10: B27's VCF LFO 64 reads 10.0, a click down 63");
        }
    }
    {   /* YEI-P-13: what a pad keeps to put back (GLIDE, VIB ON, PERC) is forgotten by a load (0.7: J-MINI's GLIDE is
         * pad 3; J-PRO's B LO FREQ keeps nothing, B's waves are lit pads of their own: below) */
        struct { uint32_t g; const yei_panel_t *pn; int pad; uint32_t id; int16_t set, def; const char *what; } C[3] = {
            {YEI_GM, &YEI_PMONO, 2, P_GLIDE, 90, YPN_GLIDE_DEF, "YEI-P-13: J-MINI GLIDE: what it kept is forgotten by a load"},
            {YEI_GO, &YEI_PCOMBO, 3, P_LD_PIT, 40, YC_VIB_DEF, "YEI-P-13: J-FISA VIB ON: the same"},
            {YEI_GO, &YEI_PCOMBO, 4, P_E4, 4, 1, "YEI-P-13: J-FISA PERC: the same"}};
        uint32_t c, i;
        ycheck(!strcmp(YEI_PMONO.pad[2].name, "GLIDE") && !strcmp(YEI_PCOMBO.pad[3].name, "VIB ON") &&
               !strcmp(YEI_PCOMBO.pad[4].name, "PERC"), "YEI-P-13: the pads that keep a value are where the check presses");
        for (c = 0; c < 3u; c++) {
            int ok = 1;
            yload(C[c].g * YEI_GSIZE);
            TSEL->p[C[c].id] = C[c].set;                /* (this preset's value, edited) */
            C[c].pn->pad_press(C[c].pad);               /* off: kept */
            C[c].pn->pad_press(C[c].pad);               /* on: the kept value back */
            ok &= TSEL->p[C[c].id] == C[c].set;
            C[c].pn->pad_press(C[c].pad);               /* off again, then another preset (with it off) */
            for (i = 1; i < 24u; i++) {
                yload(C[c].g * YEI_GSIZE + i / 8u * 8u + i % 8u);
                if (!TSEL->p[C[c].id])
                    break;
            }
            C[c].pn->pad_press(C[c].pad);
            ok &= i < 24u && TSEL->p[C[c].id] == C[c].def;
            ycheck(ok, C[c].what);
        }
        {   /* (0.7) J-PRO's B LO FREQ (PADS 2's pad 12): on and off again, B's lit waves, LO FREQ and B's KEYBOARD as the
             * preset has them, on its 59 sounds; pressed once, another sound loads as its own */
            uint32_t n = yg_count(YEI_GP), bad = 0;
            int ok = YEI_PFIVE.pad2 && !strcmp(YEI_PFIVE.pad2[11].name, "B LO FREQ");
            for (i = 0; i < n; i++) {
                uint32_t w0, w1, q;
                int l0, k0;
                int16_t f[P_COUNT];
                yload(YEI_GP * YEI_GSIZE + i);
                memcpy(f, TSEL->p, sizeof f);
                w0 = yf_wb(TSEL), l0 = YEI_PFIVE.pad_lit(27), k0 = YEI_PFIVE.pad_lit(28);
                YEI_PFIVE.pad_press(27);
                w1 = yf_wb(TSEL);
                q = w1 == w0 && YEI_PFIVE.pad_lit(27) == !l0 && YEI_PFIVE.pad_lit(28) == k0;
                YEI_PFIVE.pad_press(27);
                q = q && yf_wb(TSEL) == w0 && YEI_PFIVE.pad_lit(27) == l0 && YEI_PFIVE.pad_lit(28) == k0;
                YEI_PFIVE.pad_press(27);
                yload(YEI_GP * YEI_GSIZE + (i + 1u) % n);
                yload(YEI_GP * YEI_GSIZE + i);
                q = q && !memcmp(f, TSEL->p, sizeof f);
                if (!q)
                    bad++, printf("yei:   J-PRO %u: B LO FREQ on / off: waves %u -> %u\n", i, w0, w1);
            }
            ycheck(ok && !bad, "YEI-P-13: J-PRO B LO FREQ: on / off keeps B's waves and KEYBOARD on the 59 sounds, a load its own");
        }
        {   /* (0.7.6, QA Y76-1) J-PRO's two POLY-MOD amounts, FILT ENV (MOD K1) and OSC B (K2), on the 59 sounds: before
             * any turn each knob shows the amount it has (a sound of before keeps one amount and a route: the route's
             * source shows it, the other 0.0), so the first click of one never changes the other's number */
            uint32_t n = yg_count(YEI_GP), bad = 0, own = 0, w;
            for (i = 0; i < n; i++)
                for (w = 0; w < 2u; w++) {
                    char nm[16], a0[24], b0[24], a1[24], b1[24];
                    yload(YEI_GP * YEI_GSIZE + i);
                    jr_page = 0;
                    jr_kshow(0, nm, a0);
                    if (strcmp(nm, "PM FILT ENV"))
                        bad++;
                    jr_kshow(1, nm, b0);
                    if (strcmp(nm, "PM OSC B"))
                        bad++;
                    own += !w && !TSEL->p[PRO_PMDST] && strcmp(b0, "0.0");
                    fm1_ms += 500u;
                    jr_turn(w, 1);
                    jr_glide_flush(TSEL);
                    jr_kshow(0, nm, a1), jr_kshow(1, nm, b1);
                    if (strcmp(w ? a0 : b0, w ? a1 : b1))
                        bad++, printf("yei:   J-PRO %u: a click of %s: the other %s -> %s\n", i, w ? "OSC B" : "FILT ENV",
                                      w ? a0 : b0, w ? a1 : b1);
                }
            ycheck(!bad && own == 10u, "0.7.6 (Y76-1): J-PRO FILT ENV and OSC B show their own amount before a turn, a click of one leaves the other")
                || printf("yei:   %u bad, %u sounds of before with OSC B's amount\n", bad, own);
        }
        yload(0);
    }
    {   /* YEI-P-14: the global knobs (not the preset's) are marked: FX RTM HDS ETM REP, J-106 / J-FISA TUNE */
        static const yei_panel_t *const PN[5] = {&YEI_P106, &YEI_PMONO, &YEI_PFIVE, &YEI_PCOMBO, &YEI_P80};
        /* (TUNE on J-106's DCO, J-MINI's CTRL and J-FISA's) */
        static const uint32_t NG[5] = {5, 5, 4, 5, 4};
        uint32_t y, pg, k, n;
        int ok = 1;
        for (y = 0; y < 5u; y++) {
            for (n = 0, pg = 0; pg < jr_npage(PN[y]); pg++)
                for (k = 0; k < 8u; k++) {
                    const yei_knob_t *kn = &PN[y]->pg[pg].k[k];
                    if (jr_kglobal(kn)) {
                        n++;
                        ok &= (kn->param >= YEI_K_VOLUME && kn->param <= YEI_K_TUNE) || kn->param == YEI_K_DLYREP || kn->param == YEI_K_REVTIME;
                    } else {
                        ok &= kn->param < P_COUNT || kn->param == YEI_K_ENV || kn->param == YEI_K_PWM ||
                              kn->param == YEI_K_W2 || (kn->param >= YEI_K_OWN && kn->param < YEI_K_OWN + 16u) || !kn->lab || !kn->lab[0];
                    }
                }
            if (n != NG[y])
                ok = 0, printf("yei: P-14 %s: %u global knobs\n", PN[y]->logo, n);
        }
        ycheck(ok, "YEI-P-14: every global knob (REV TIME, ECHO HEADS TIME REPEAT, TUNE) is drawn as one, no other");
    }
    {   /* (0.6, JJ) the preset's LEVEL is the last knob of the FX page on the eleven synths, LEVEL / LVL, and on no
         * other knob; INSERT, which was there, is on one knob */
        uint32_t y, pg, k, w;
        int ok = VELO_NSYN == 11u, one = 1;
        for (y = 0; y < VELO_NSYN; y++) {
            const yei_panel_t *pn = yei_panel_for(VELO_ENG[y]);
            uint32_t nl = 0, ni = 0;
            const yei_knob_t *fx;
            if (!pn) {
                ok = 0, printf("yei: LEVEL: engine %u has no panel\n", VELO_ENG[y]);
                continue;
            }
            for (w = 0; w < y; w++)
                ok &= yei_panel_for(VELO_ENG[w]) != pn;
            for (pg = 0; pg < jr_npage(pn); pg++)
                for (k = 0; k < 8u; k++) {
                    const yei_knob_t *kn = &pn->pg[pg].k[k];
                    if (kn->lab && kn->lab[0])
                        nl += kn->param == P_LEVEL, ni += kn->param == P_ITYPE;
                }
            /* (JJ: FX K1 is VINTAGE, J-BEAT's DRIVE; the tempo the ARP page's K1; INSERT has no knob, a sound saved with one says INS on pad 16) */
            if (pn->pg[jr_npage(pn) - 1u].k[0].param != (VELO_ENG[y] == ENGI_DRUM ? P_E7 : P_VINT) || jr_arp_pg.k[0].param != YEI_K_BPM)
                one = 0, printf("yei: %s: FX K1 or the ARP page's\n", pn->logo);
            fx = &pn->pg[jr_npage(pn) - 1u].k[7];
            if (nl != 1u || fx->param != P_LEVEL || strcmp(fx->name, "LEVEL") || strcmp(fx->lab, "LVL") || fx->show ||
                strcmp(pn->pg[jr_npage(pn) - 1u].name, "FX"))
                ok = 0, printf("yei: %s: FX K8 is %s, LEVEL on %u knobs\n", pn->logo, fx->name, nl);
            if (ni != 0u)
                one = 0, printf("yei: %s: INSERT on %u knobs\n", pn->logo, ni);
        }
        ycheck(ok, "(0.6) LEVEL (LVL) is the FX page's K8 on the eleven synths, and on no other knob");
        ycheck(one, "FX K1 is VINTAGE on each synth (J-BEAT: DRIVE), the tempo the ARP page's K1; INSERT is on no knob");
    }
    {   /* VINTAGE (Jim): the FX page's K1 on the ten synths with voices, the sound's own, 0.0 .. 10.0; J-BEAT's is DRIVE */
        uint32_t y, pg, k;
        int ok = 1;
        for (y = 0; y < VELO_NSYN; y++) {
            const yei_panel_t *pn = yei_panel_for(VELO_ENG[y]);
            const uint32_t fx = pn ? jr_npage(pn) - 1u : 0u, beat = VELO_ENG[y] == ENGI_DRUM;
            uint32_t nv = 0;
            for (pg = 0; pn && pg <= fx; pg++)
                for (k = 0; k < 8u; k++)
                    nv += pn->pg[pg].k[k].param == P_VINT;
            if (!pn || nv != (beat ? 0u : 1u) || pn->pg[fx].k[0].param != (beat ? P_E7 : P_VINT) ||
                (!beat && (strcmp(pn->kdial[fx][0], "VINTAGE") || jr_kglobal(&pn->pg[fx].k[0]))))
                ok = 0, printf("yei: VINTAGE: %s\n", pn ? pn->logo : "no panel");
        }
        ycheck(ok, "VINTAGE is the FX page's K1 on the ten synths with voices, the sound's; J-BEAT has none");
        for (ok = 1, y = 0; y < 11u; y++) {
            char n[16], v[24];
            uint32_t i;
            if (y == 7u)                                /* J-BEAT */
                continue;
            yload(jr_list_at(y, 0));
            jr_page = (uint8_t)(jr_npage(jr_pn()) - 1u), jr_arpg = 0;
            ok &= TSEL->p[P_VINT] == 0 && jr_kshow(0, n, v) == 0 && !strcmp(v, "0.0") && !strcmp(n, "VINTAGE");
            for (i = 0; i < 40u; i++)
                fm1_ms += 300, jr_turn(0, 1), jr_glide_run();
            ok &= TSEL->p[P_VINT] == 10 && jr_kshow(0, n, v) == 100 && !strcmp(v, "10.0");
            for (i = 0; i < 40u; i++)
                fm1_ms += 300, jr_turn(0, -1), jr_glide_run();
            ok &= TSEL->p[P_VINT] == 0;
            if (!ok)
                printf("yei: VINTAGE knob on %s: %d %s %s\n", jr_pn()->logo, TSEL->p[P_VINT], n, v);
        }
        jr_page = 0;
        yload(0);
        ycheck(ok, "VINTAGE's knob: 0.0 in every factory preset, up to 10.0 and back to 0.0");
    }
    {   /* (JJ) the echo's four knobs: HEADS eight words, REPEAT to its ends, all global; shots of each */
        char n[16], v[24], nm[24];
        uint32_t i, k;
        int ok = 1;
        yload(0);
        ydraw();
        jr_page = (uint8_t)jr_fxp(), jr_arpg = 0, jr_dirty = 0;
        for (i = 0; i < 8u; i++) {
            song.g[G_JDTYPE] = (int16_t)i;
            jr_hot = 3;
            ok &= jr_kshow(3, n, v) == (int32_t)(i * 100u / 7u) && str_eq(v, N_JDTYPE[i]);
            snprintf(nm, sizeof nm, "fx_heads_%u", (unsigned)i);
            ydraw(), yshot(nm);
        }
        song.g[G_JDTYPE] = 0;
        ok &= song.g[G_JDINT] == 60;
        for (k = 0; k < 2u; k++) {
            for (i = 0; i < 200u; i++)
                fm1_ms += 300, jr_turn(5, k ? -1 : 1);
            ok &= song.g[G_JDINT] == (k ? 0 : 127) && jr_kshow(5, n, v) == (k ? 0 : 100) && str_eq(v, k ? "0.0" : "10.0");
        }
        song.g[G_JDINT] = GP[G_JDINT].def;
        ycheck(ok && !jr_dirty, "FX K4 HEADS (8 words), K6 REPEAT 0.0 .. 10.0, 60 from the factory: globals, no asterisk");
        jr_page = 0;
    }
    {   /* YEI-G-10: the first boot after another firmware's data was cleared says so, once */
        jr_old_cleared = 1;
        jr_boot();
        ycheck(ui.msg_t && !strcmp(ui.msg, "OLD DATA CLEARED") && !jr_old_cleared,
               "YEI-G-10: OLD DATA CLEARED on the boot that cleared another firmware's data");
        ui.msg_t = 0;
        jr_boot();
        ycheck(!ui.msg_t, "YEI-G-10: .. once (not on the next boot)");
    }
    yload(YEI_GM * YEI_GSIZE);                          /* J-MINI: M11 */
    jr_page = 0;
    ydraw();
    yshot("jmono");
    yload(YEI_GP * YEI_GSIZE + 1u);                     /* J-PRO: P12, its second page */
    jr_page = 1;
    jr_hot = 3;
    ydraw();
    yshot("jfive");
    jr_page = 0;
    yload(YEI_GE * YEI_GSIZE);                          /* J-C80: E11 (Dual Brass), its LAYERS page */
    ycheck(eng_idx(TSEL->eng_req) == ENGI_DUAL && jr_pn() == &YEI_P80 && jr_cur(TSEL) == YEI_GE * YEI_GSIZE,
           "E11: DUAL, the J-C80 panel");
    ydraw();
    yshot("j80_layers");
    jr_page = 1;
    jr_hot = 0;
    ydraw();
    yshot("j80_filter");
    jr_page = 0;
    {                                                   /* (0.4, JJ) PARA: every parameter at once */
        uint32_t pressed = 1u << panel.btn[B_EDIT], g;
        static const uint32_t G[4] = {YEI_GA * YEI_GSIZE, YEI_GM * YEI_GSIZE, YEI_GH * YEI_GSIZE, 344};   /* (J-PRO: four pages) */
        static const char *const SH[4] = {"para_j106", "para_jmini", "para_jb3", "para_jpro"};
        int ok = 1;
        for (g = 0; g < 4u; g++) {
            yload(G[g]);
            jr_page = 1;
            jr_hot = 2;
            jr_plv = 0;                                 /* (it stays across loads: off for each) */
            pressed = 1u << panel.btn[B_EDIT];
            jr_para_btn(&pressed, 1);
            ok &= jr_plv && !pressed && !strcmp(ui.msg, "PARA: ALL PARAMETERS");
            ui.msg_t = 0;
            if (g == 3u)                                /* (QA Y70-19: ANALOG in four letters) */
                song.g[G_DRLVL] = 3;
            ydraw();
            yshot(SH[g]);
            if (g == 3u) {                              /* (QA Y70-20: EDITED on the round knobs' thin band) */
                pressed = 1u << panel.btn[B_EDIT];
                jr_para_btn(&pressed, 1);
                jr_page = 3;
                yei_store_save(344);
                ydraw();
                yshot("jpro_edited_fx");
                song.g[G_DRLVL] = 0;
                pressed = 1u << panel.btn[B_EDIT];
                jr_para_btn(&pressed, 1);
            }
        }
        pressed = 1u << panel.btn[B_EDIT];
        jr_para_btn(&pressed, 1);
        ok &= !jr_plv;
        pressed = 1u << panel.btn[B_EDIT];
        jr_para_btn(&pressed, 1);
        ok &= jr_plv;
        jr_page_next();                                  /* (0.5, JJ) KNOBS keeps it */
        ok &= jr_plv;
        pressed = 1u << panel.btn[B_EDIT];
        jr_para_btn(&pressed, 1);
        ok &= !jr_plv;
        jr_page = 0;
        jr_pads = 0;
        ycheck(ok, "PARA (0.4, JJ): the list of every parameter, again: off; 0.5: KNOBS keeps it open");
    }
    {                                                   /* (0.4) J-CZ1 and J-B3: their panels, their pages, their pads */
        static const struct { uint32_t g, e; const yei_panel_t *pn; const char *sh[4]; } N[2] = {
            {YEI_GZ, ENGI_PHASE, &YEI_PCZ, {"jcz1_dco", "jcz1_mod", "jcz1_fx", "jcz1_pads"}},
            {YEI_GH, ENGI_TONE, &YEI_PB3, {"jb3_bars", "jb3_rotary", "jb3_fx", "jb3_pads"}}};
        uint32_t k, pg, bad = 0;
        for (k = 0; k < 2u; k++) {
            yload(N[k].g * YEI_GSIZE);
            bad |= eng_idx(TSEL->eng_req) != N[k].e || jr_pn() != N[k].pn || jr_cur(TSEL) != N[k].g * YEI_GSIZE;
            for (pg = 0; pg < 4u; pg++) {
                jr_pads = pg == 3u;
                jr_page = (uint8_t)(pg < 3u ? pg : 0u);
                ydraw();
                yshot(N[k].sh[pg]);
            }
            jr_pads = 0;
            jr_page = 0;
            jr_pad(1);                                  /* RANGE (0.7.9: J-B3's pad 5, ROTARY, is free) */
            bad |= !jr_dirty;
            yload(N[k].g * YEI_GSIZE + 23u);
            {
                char b[17];
                bad |= !jr_name_of(jr_cur(TSEL), b) || strcmp(b, "Init");
            }
        }
        ycheck(!bad, "Yei 0.4: J-CZ1 (Z, PHASE) and J-B3 (H, TONE): their panels, 24 presets each (INIT the 24th), a pad edits");
    }
#ifdef ENGI_JU8
    {                                                   /* J-8 (J, JU8): its panel, its pages, its pads, its 64 presets */
        static const char *const SH[4] = {"j8_vco", "j8_vcf", "j8_fx", "j8_pads"};
        uint32_t pg;
        int bad = 0;
        char b[17];
        yload(YEI_GJ * YEI_GSIZE + 8u);                  /* Grand Pad */
        bad |= eng_idx(TSEL->eng_req) != ENGI_JU8 || jr_pn() != &YEI_PJ8 || jr_cur(TSEL) != YEI_GJ * YEI_GSIZE + 8u ||
               jr_synth_of(TSEL) != JR_LJ8 || yg_count(YEI_GJ) != 64u;
        for (pg = 0; pg < 4u; pg++) {
            jr_pads = pg == 3u;
            jr_page = (uint8_t)(pg < 3u ? pg : 0u);
            ydraw();
            yshot(SH[pg]);
        }
        jr_pads = 0;
        jr_page = 0;
        jr_dirty = 0;
        jr_pad(8);                                      /* 24 DB */
        bad |= !jr_dirty;
        yload(YEI_GJ * YEI_GSIZE + 63u);
        ycheck(!bad && jr_name_of(jr_cur(TSEL), b) && !strcmp(b, "Riser"),
               "J-8 (J, JU8): its panel, its list, 64 presets (Riser the 64th), a pad edits");
    }
#endif
    {                                                   /* (0.5, Jim) J-BEAT: the electronic drums, synthesized */
        static const char *const SH[4] = {"jbeat_kit", "jbeat_mix", "jbeat_fx", "jbeat_pads"};
        uint32_t pg, i, act;
        int bad = 0;
        char b[17];
        yload(YEI_GR * YEI_GSIZE);
        bad |= eng_idx(TSEL->eng_req) != ENGI_DRUM || jr_pn() != &YEI_PBEAT || jr_cur(TSEL) != YEI_GR * YEI_GSIZE ||
               jr_synth_of(TSEL) != JR_LBEAT;
        for (pg = 0; pg < 4u; pg++) {
            jr_pads = pg == 3u;
            jr_page = (uint8_t)(pg < 3u ? pg : 0u);
            ydraw();
            yshot(SH[pg]);
        }
        jr_pads = 0;
        jr_page = 0;
        ycheck(!bad && TSEL->p[P_REV] == 0 && TSEL->p[P_DLY] == 0, "Yei 0.5: J-BEAT (R, DRUM): its panel, its list, no reverb / delay");
        yload(YEI_GR * YEI_GSIZE + 23u);
        ycheck(jr_name_of(jr_cur(TSEL), b) && !strcmp(b, "Init") && TSEL->p[P_E0] == 0, "Yei 0.5: J-BEAT: 24 kits, INIT the 24th (STD)");
        jr_turn(0, 1);                                  /* KIT: STD -> 80 (the retired 1..3 stepped over) */
        i = (uint32_t)TSEL->p[P_E0];
        jr_turn(0, -1);
        ycheck(i == 4u && TSEL->p[P_E0] == 0, "Yei 0.5: J-BEAT KIT knob: STD -> 80 -> STD (no retired alias in between)");
        yload(YEI_GR * YEI_GSIZE);
        jr_dirty = 0;
        yblocks(4);
        jr_pad(3);                                      /* KICK */
        yblocks(2);
        for (act = 0, i = 0; i < NVOICE; i++)
            act += TSEL->v[i].active != 0;
        ycheck(act == 1u && !jr_dirty, "Yei 0.5: J-BEAT pad 4 KICK: one drum struck, nothing marked edited");
        jr_pad(4);
        jr_pad(7);
        yblocks(2);
        for (act = 0, i = 0; i < NVOICE; i++)
            act += TSEL->v[i].active != 0;
        ycheck(act == 3u, "Yei 0.5: .. SNARE and HAT CL on top: three lanes ring together");
    }
    {                                                   /* J-DX7: six-operator FM (FM6, engine 12), group Q */
        static const char *const SH[4] = {"jdx7_fm", "jdx7_env", "jdx7_fx", "jdx7_pads"};
        uint32_t pg, i, act;
        int bad = 0;
        char b[17];
        yload(YEI_GQ * YEI_GSIZE);
        bad |= eng_idx(TSEL->eng_req) != ENGI_FM6 || jr_pn() != &YEI_PDX7 || jr_cur(TSEL) != YEI_GQ * YEI_GSIZE ||
               jr_synth_of(TSEL) != JR_LDX7 || strcmp(JR_SYN_NAME[JR_LDX7], "J-DX7");
        for (pg = 0; pg < 4u; pg++) {
            jr_pads = pg == 3u;
            jr_page = (uint8_t)(pg < 3u ? pg : 0u);
            ydraw();
            yshot(SH[pg]);
        }
        jr_pads = 0;
        jr_page = 0;
        ycheck(!bad && jr_name_of(jr_cur(TSEL), b) && !strcmp(b, "Tine Piano") && TSEL->p[P_REV] == 0 && TSEL->p[P_DLY] == 0,
               "J-DX7 (Q, FM6): its panel, its list, preset 1, no reverb / delay");
        yload(YEI_GQ * YEI_GSIZE + 63u);
        ycheck(jr_name_of(jr_cur(TSEL), b) && !strcmp(b, "Space Drone") && !jr_name_of(YEI_GQ * YEI_GSIZE + 64u, b) &&
               TSEL->p[P_E7] == 63, "J-DX7: 64 presets (eight banks of eight), each its own patch");
        yload(YEI_GQ * YEI_GSIZE);
        i = (uint32_t)TSEL->p[P_E0];
        jr_turn(0, 1);                                  /* ALGORITHM: 5 -> 6 */
        jr_glide_flush(TSEL);
        ycheck(i == 5u && TSEL->p[P_E0] == 6 && TSEL->p[P_E7] == 0, "J-DX7 ALG knob: algorithm 5 -> 6, the patch stays");
        jr_turn(0, -1);
        jr_glide_flush(TSEL);
        jr_dirty = 0;
        yblocks(4);
        jr_pad(3);                                      /* OP 1 off */
        ycheck(TSEL->p[P_ED_FX] == 1 && jr_dirty, "J-DX7 pad 4 OP 1: the operator off, the preset marked edited");
        jr_pad(3);
        ycheck(TSEL->p[P_ED_FX] == 0, "J-DX7 pad 4 again: on");
        trk_note_on(TSEL, 60, 100);
        yblocks(8);
        for (act = 0, i = 0; i < NVOICE; i++)
            act += TSEL->v[i].active != 0;
        ycheck(act == 1u, "J-DX7: a key, one voice");
        trk_note_off(TSEL, 60);
        yload(YEI_GQ * YEI_GSIZE);
        jr_dirty = 0;
    }
    {   /* (0.5, QA UI5-01/02/03) every synth: SEQ and SEQ PLAY switches with their LEDs, no asterisk, off puts the
         * preset back; WRITE to USER and BT x2 with one on save the preset's own value, the switch stays on after */
        static const uint8_t G[11] = {YEI_GA, YEI_GM, YEI_GP, YEI_GO, YEI_GE, YEI_GZ, YEI_GH, YEI_GR, YEI_GQ, YEI_GJ, YEI_GX};
        uint32_t g, w, bad = 0;
        for (g = 0; g < NELEM(G); g++)
            for (w = 0; w < 1u; w++) {                  /* (0.6: SEQ only; SEQ PLAY steps synths) */
                int16_t before[P_COUNT], on[P_COUNT];
                uint32_t b = w ? B_PLAY : B_SEQ, i, diff = 0;
                yload(G[g] * YEI_GSIZE + 2u);
                if (!jr_pn()->seq_btn)                  /* (J-CZ1 complete: SEQ is nothing of the original's) */
                    continue;
                jr_dirty = 0;
                memcpy(before, TSEL->p, sizeof before);
                ybtn_down(b);
                ybtn_up(b);
                ysettle();
                memcpy(on, TSEL->p, sizeof on);
                for (i = 0; i < P_COUNT; i++)
                    diff += on[i] != before[i];
                if (!diff || !ypn_seq_lit(w) || jr_dirty) {
                    bad++;
                    printf("yei: switch %s %s: changed %u, LED %d, dirty %d\n", JR_SYN_NAME[jr_synth_of(TSEL)],
                           w ? "SEQ PLAY" : "SEQ", diff, ypn_seq_lit(w), jr_dirty);
                }
                jr_store(6u, 0);                        /* WRITE to USER 7 with it on */
                if (!ypn_seq_lit(w) || memcmp(on, TSEL->p, sizeof on)) {
                    bad++;
                    printf("yei: switch %s %s: after WRITE LED %d\n", JR_SYN_NAME[jr_synth_of(TSEL)], w ? "SEQ PLAY" : "SEQ",
                           ypn_seq_lit(w));
                }
                ybtn_down(b);
                ybtn_up(b);
                ysettle();
                if (ypn_seq_lit(w) || memcmp(before, TSEL->p, sizeof before)) {
                    bad++;
                    printf("yei: switch %s %s: off after WRITE left it on / a change\n", JR_SYN_NAME[jr_synth_of(TSEL)],
                           w ? "SEQ PLAY" : "SEQ");
                }
                yload(YEI_GU * YEI_GSIZE + 6u);         /* USER 7 again: the preset's own values */
                for (i = 0; i < P_COUNT; i++)
                    if (i != P_LEVEL && TSEL->p[i] != before[i] && (i == P_LD_PIT || i == P_CHOR || i == P_VOICE ||
                                                                  i >= P_E0)) {
                        bad++;
                        printf("yei: switch %s: USER 7 holds the switch's value (param %u: %d, preset %d)\n",
                               JR_SYN_NAME[g == 7u ? JR_LBEAT : jr_synth_of(TSEL)], i, TSEL->p[i], before[i]);
                    }
                up_put(6u, 0);
            }
        ycheck(!bad, "0.5 (QA UI5-01..03): SEQ of the 8 synths: switches with LEDs, no asterisk; WRITE with one on "
               "writes the preset's own value, the switch still on and SEQ turns it off");
        yload(0);                                       /* (back where the checks after this expect: the engine */
        yblocks(40);                                    /* running JUNO again, J-B3 INIT loaded) */
        yload(YEI_GH * YEI_GSIZE + 23u);
    }
    jr_patch = 1;
    jr_plist = JR_LC80;
    jr_ppage = 1;
    ydraw();
    yshot("j80_patch");
    jr_patch = 0;
    {   /* Yei 0.3: the PADS page of each synth (after FX): the 16 pads as their LEDs, their labels; the labels fit (a
         * line's advance at most 32 px, two neighbours' lines 2 px apart at least by their advances).
         * (0.7) measured as the page draws them (jr106.c jr_center_pads): a size up (AF_M) where every label of the synth
         * fits so, AF_S where not; a wave's name (SAW, TRI, PLS, SQR) is its drawing, 17 px */
        static const uint8_t *const G = YG11;            /* (0.6: the 11) */
        static const char *const N[11] = {"pads_j106", "pads_jmono", "pads_jfive", "pads_jcombo", "pads_j80", "pads_jcz1",
                                         "pads_jb3", "pads_jbeat", "pads_j8", "pads_jobx", "pads_jdx7"};
        uint32_t g, p, ln;
        int fit = 1, redraw = 1;
        for (g = 0; g < 11u; g++) {
            const yei_panel_t *pn;
            int32_t w[16][2];
            const aafont_t *fo = &AF_M;
            yload(G[g] * YEI_GSIZE + (g == 0u ? 10u : 1u));
            pn = jr_pn();
          again:
            for (p = 0; p < 16u; p++) {
                const yei_pad_t *pd = jr_pad_def(pn, p);   /* (16 TAP: the framework's) */
                const char *s = pd->lab ? pd->lab : pd->name;
                const char *sp = s ? strchr(s, ' ') : 0;
                char a[16] = "";
                if (s)
                    snprintf(a, sizeof a, "%.*s", sp ? (int)(sp - s) : (int)strlen(s), s);
                w[p][0] = jr_wave(0, -99, a) ? 17 : text_w(fo, a);
                w[p][1] = sp ? text_w(fo, sp + 1) : 0;
                if (pn == &YEI_PCZ && w[p][0] <= 34) {  /* (its page of drawn names: jr_lab_row moves them aside; the most
                                                         * they are moved, and that the row holds: tests/yei_czpanel_test.c) */
                    continue;
                }
                for (ln = 0; ln < 2u; ln++)
                    if (w[p][ln] > 32 || (p % 8u && (w[p][ln] + w[p - 1u][ln] + 1) / 2 > 28)) {
                        if (fo == &AF_M) {              /* (not a size up: the page draws this synth's in AF_S) */
                            fo = &AF_S;
                            goto again;
                        }
                        fit = 0;
                        printf("yei: %s pad %u label '%s' line %u: %d px (does not fit)\n", pn->logo, p + 1u, s, ln + 1u,
                               (int)w[p][ln]);
                    }
            }
            {                                           /* (0.7) an option as the label: 30 px a line at most */
                static const yei_opt_t FIVE[] = {{"", {"LFO SAW", "LFO TRI", "LFO SQR"}}, {"", {"FRQ A", "FRQ B", "FRQ A+B"}},
                                                 {"", {"PW A", "PW A+B"}}, {0}};
                const yei_opt_t *o;
                uint32_t k;
                for (o = pn->opt ? pn->opt : pn == &YEI_PFIVE ? FIVE : 0; o && o->name; o++)
                    for (k = 0; k < 5u && o->o[k]; k++) {
                        const char *s = o->o[k], *sp = strchr(s, ' ');
                        char a[16];
                        snprintf(a, sizeof a, "%.*s", sp ? (int)(sp - s) : (int)strlen(s), s);
                        if (text_w(&AF_S, a) > 30 || (sp && text_w(&AF_S, sp + 1) > 30)) {
                            fit = 0;
                            printf("yei: %s option label '%s': %d / %d px (30 a line)\n", pn->logo, s, (int)text_w(&AF_S, a),
                                   sp ? (int)text_w(&AF_S, sp + 1) : 0);
                        }
                    }
            }
            jr_pshown = pn;                             /* (another synth: not its first page again) */
            jr_page = 2;
            jr_pads = 1;
            jr_hot = 0;
            ydraw();
            yshot(N[g]);
            {   /* a pad pressed: the page drawn again (its LED changed) */
                static uint16_t s0[240 * 240];
                uint32_t q = g == 0u || pn == &YEI_PCZ ? 4u : pn == &YEI_PFIVE ? 0u : 3u;   /* (SAW / PM FREQ A / VIB ON / I SAW / SAW) */
                memcpy(s0, host_screen, sizeof s0);
                jr_pad(q);
                ui_draw();
                if (!memcmp(s0, host_screen, sizeof s0)) printf("yei: pads page not redrawn: %s\n", pn->logo);
                redraw = redraw && memcmp(s0, host_screen, sizeof s0);
                jr_pad(q);
            }
        }
        ycheck(fit, "Yei 0.3: PADS page: every pad label of the 11 synths fits (30 px a pad)");
        ycheck(redraw, "Yei 0.3: PADS page: a pad pressed, the page redrawn");
        jr_page = jr_pads = 0;
    }
    yload(0);
    ui.confirm = CF_YEI_RESTORE;
    ydraw();
    yshot("restore_all_dialog");
    ui.confirm = 0;
    ui.menu = 1;
    ui.menu_sel = MI_YRESTORE;
    ydraw();
    yshot("menu_restore_all");
    /* ---- Yei 0.2 / 0.3: MENU > VELOCITY > SYNTH / CURVE / MIN / MAX (yei_velo.h): J-MINI SOFT, MIN 20, MAX 110 ---- */
    memset(yei_velo, 0, sizeof yei_velo);
    memset(yei_vlo, 0, sizeof yei_vlo);
    memset(yei_vhi, 0, sizeof yei_vhi);
    ycheck(menu_get(MI_VSYN) < VELO_NSYN && velo_get(0) == VELO_OFF && velo_get(1) == VELO_HARD,
           "VELO: the defaults (J-106 OFF, the others HARD)");
    menu_put(MI_VSYN, 1);
    menu_put(MI_VCRV, velo_crv_pos(VELO_SOFT));   /* (0.4: the row's order, softest to hardest) */
    menu_put(MI_VMIN, 19u);
    menu_put(MI_VMAX, 109u);
    ycheck(velo_get(1) == VELO_SOFT && velo_get(0) == VELO_OFF && favorites.factory[VELO_ROW][VELO_AT + 1] == 2u &&
           velo_lo(1) == 20u && velo_hi(1) == 110u && favorites.factory[VELO_ROW][VELO_LO_AT + 1] == 20u &&
           favorites.factory[VELO_ROW][VELO_HI_AT + 1] == 110u &&
           str_eq(menu_vname(MI_VSYN, menu_get(MI_VSYN)), "J-MINI") && str_eq(menu_vname(MI_VCRV, menu_get(MI_VCRV)), "SOFT") &&
           str_eq(menu_vname(MI_VMIN, menu_get(MI_VMIN)), "20") && str_eq(menu_vname(MI_VMAX, menu_get(MI_VMAX)), "110") &&
           MI_TAB[MI_VSYN] == MTAB_VELO && MI_TAB[MI_VMAX] == MTAB_VELO && mtab_rows(MTAB_VELO) <= MTAB_ROWS &&
           mtab_rows(MTAB_AUDIO) <= MTAB_ROWS,
           "VELO: MENU > VELOCITY: J-MINI SOFT, MIN 20, MAX 110 (set, its settings bytes too)");
    menu_put(MI_VMAX, 9u);
    ycheck(velo_hi(1) == 10u && velo_lo(1) == 10u, "VELO: MAX under MIN brings MIN down");
    menu_put(MI_VMIN, 19u);
    menu_put(MI_VMAX, 109u);
    ui.menu_sel = MI_VMIN;
    mt.pos = (int16_t)(MTAB_VELO * MT_ONE);             /* (the tab bar there, not sliding from SYSTEM) */
    ui.force = 1;
    ydraw();
    yshot("menu_velocity");
    {                                                   /* (0.4, JJ) BEND per synth, 1..12 semitones: the wheel's range */
        uint32_t s0 = velo_syn(eng_idx(TSEL->eng_req)), was = menu_get(MI_VBEND);
        int ok;
        velo_pick = (uint8_t)s0;
        ok = menu_n(MI_VBEND) == 12u && bend_get(s0) == 2u && !strcmp(menu_vname(MI_VBEND, 11u), "12 ST");
        menu_put(MI_VBEND, 6u);                         /* 7 semitones */
        {
            midi_channel_t c;
            memset(&c, 0, sizeof c);
            c.semis = 2;                                /* (RPN 0's 2: the synth's own wins) */
            c.bend = 8191;
            midi_expression(TSEL, &c);
            ok &= bend_get(s0) == 7u && midi_bend_target[song.sel] == 7 * 256 &&
                  favorites.factory[VELO_ROW][VELO_BEND_AT + s0] == 7u;
            c.bend = 0;
            midi_expression(TSEL, &c);
        }
        menu_put(MI_VBEND, was);
        ok &= bend_get(s0) == 2u;
        ui.menu_sel = MI_VBEND;
        ui.force = 1;
        ydraw();
        yshot("menu_bend");
        ycheck(ok, "MENU > VELO > BEND (0.4): 1..12 ST per synth, pitch bend at the top: that many semitones, saved");
    }
    ycheck(MTAB_COUNT == 5u && !strcmp(MTAB_NAME[0], "CONTROL") && MI_TAB[MI_COLOR] >= MTAB_COUNT &&
           MI_TAB[MI_SCOPE] >= MTAB_COUNT && mtab_first(0) < MI_COUNT,
           "MENU: no DISPLAY tab (0.4, JJ): CONTROL first");
    palette_apply();
    ycheck((ui_prefs & PREF_LARGE) && (ui_prefs & PREF_ANIM_OFF) && ui_style == 0,
           "MENU: LARGE on, ANIM off, FLAT, fixed (0.4)");
    ui.menu_sel = (uint8_t)mtab_first(0);
    mt.pos = 0;
    ui.force = 1;
    ydraw();
    yshot("menu_first");
    ui.menu_sel = MI_ACCEL;
    mt.pos = (int16_t)(MTAB_CONTROL * MT_ONE);
    ui.force = 1;
    ydraw();
    yshot("menu_control");
    {                                                   /* (0.4, only synths) the sequencer's rows gone, steps skip them */
        uint32_t k, seen = 0, bad = 0;
        ui.menu_sel = (uint8_t)mtab_first(MTAB_CONTROL);
        for (k = 0; k < 2u * mtab_rows(MTAB_CONTROL); k++) {
            menu_move(1);
            bad |= MI_TAB[ui.menu_sel] != MTAB_CONTROL;
            seen |= ui.menu_sel == MI_ACCEL ? 1u : ui.menu_sel == MI_SCLLED || ui.menu_sel == MI_PREVIEW || ui.menu_sel == MI_SELECT ||
                    ui.menu_sel == MI_HOLD || ui.menu_sel == MI_LATCH || ui.menu_sel == MI_BPMLOCK ? 2u : 0u;
        }
        ycheck(!bad && seen == 1u && MI_TAB[MI_CLICK] >= MTAB_COUNT && MI_TAB[MI_COUNTIN] >= MTAB_COUNT &&
               MI_TAB[MI_TCH2] >= MTAB_COUNT && MI_TAB[MI_MFOLLOW] >= MTAB_COUNT && MI_TAB[MI_TCH1] == MTAB_MIDI &&
               MI_TAB[MI_RESTORE] >= MTAB_COUNT,
               "MENU (0.4): no SCALE LEDS, STEP PREVIEW, CHORD ENTRY, CLICK, COUNT-IN, T2-T4, AUTO SELECT, HOLD, FX LATCH, BPM LOCK, SELECT, RESTORE LAST; PRESETS skips them");
        ui.menu_sel = (uint8_t)mtab_first(MTAB_MIDI);
        mt.pos = (int16_t)(MTAB_MIDI * MT_ONE);
        ui.force = 1;
        ydraw();
        yshot("menu_midi");
    }
    memset(yei_velo, 0, sizeof yei_velo);
    memset(yei_vlo, 0, sizeof yei_vlo);
    memset(yei_vhi, 0, sizeof yei_vhi);
    velo_export(favorites.factory[VELO_ROW]);
    ui.menu = 0;
    {   /* Yei 0.4 (QA A-01): J-CZ1's voices (FOLD 0 marks s[4]) and then J-106: its voices start clean (no filter state
         * left by another engine: the first chord stepped +8 dB) */
        uint32_t k, bad = 0;
        yload(YEI_GZ * YEI_GSIZE + 23u);                 /* J-CZ1 INIT (FOLD 0) */
        yblocks(40);
        for (k = 0; k < 8u; k++)
            trk_note_on(TSEL, 48u + k, 100u);
        yblocks(60);
        for (k = 0; k < 8u; k++)
            trk_note_off(TSEL, 48u + k);
        yblocks(1500);
        yload(0u);                                       /* J-106 1 */
        yblocks(400);
        for (k = 0; k < NVOICE; k++)
            bad += TSEL->v[k].s[4] == (-2147483647 - 1);
        ycheck(TSEL->engine == ENGI_JUNO && !bad, "Yei 0.4 (QA A-01): J-CZ1 then J-106: no voice keeps J-CZ1's state");
    }
    /* Yei 0.4 (QA R-02): MIDI IN is TRACK (MENU > MIDI CHANNEL decides), its row hidden. (R-01's autosave needs the
     * flash: this build has none, QA's harness checks it) */
    ycheck(song.g[G_ROUTE] == 5 && MI_TAB[MI_MIDIIN] == MTAB_COUNT, "Yei 0.4 (QA R-02): MIDI IN is TRACK, its row hidden");
    {   /* (QA N-01) OMNI: every channel plays track 1, never the hidden 2..4 */
        uint32_t c, ok = 1, keep = mch_get(0);
        mch_set(0, MCH_OMNI);
        for (c = 0; c < 16u; c++)
            ok &= midi_slot(c) == 0;
        mch_set(0, 0);
        ok &= midi_slot(0) == 0 && midi_slot(1) < 0 && midi_slot(3) < 0;
        mch_set(0, keep);
        ycheck(ok, "Yei 0.4 (QA N-01): MIDI CHANNEL OMNI: all 16 channels play the synth; 1: only channel 1");
    }
    {   /* Yei 0.4 (QA UI-01..03): of Felucca's pages only ARP's; from it BT, GLOBE, SCALE: the panel's screen (no SLOT
         * page writing the USER slots), FX: the panel's FX page; no flash written */
        uint32_t ok = 1, k;
        static const uint32_t B[4] = {B_SAVE, B_GLO, B_SCL, B_FX};
        go_home();
        ui.force = 1;
        ydraw();
        for (k = 0; k < 4u; k++) {
            jr_page = 0;
            yui_button(B_ARP, 900);
            if (!ui.home || !jr_arpg)
                printf("yei:   button %u: ARP held, no ARP page\n", (unsigned)k), ok = 0;
            yui_button(B[k], 30);
            yui_button(B[k], 30);
            yui_button(B[k], 30);
            if (!(ui.home && !ui.menu && !ui.confirm && !name_on() && (k != 3u || jr_page == 2u))) {
                printf("yei:   button %u: home %d menu %d confirm %d name %d page %u\n", (unsigned)k, (int)ui.home,
                       (int)ui.menu, (int)ui.confirm, (int)name_on(), (unsigned)jr_page);
                ok = 0;
            }
            if (k == 3u && jr_arpg)
                printf("yei:   FX left the ARP page open\n"), ok = 0;
            jr_arpg = 0;
            jr_write = 0;
        }
        ycheck(ok, "Yei 0.4 (QA UI-01..03): from ARP's page BT, GLOBE, SCALE go to the panel (no SLOT, CONFIRM or NAME), FX its FX page");
        jr_page = 0;
        go_home();
    }
    {   /* Yei 0.4.1: GLOBE turns MIDI LEARN on, a panel knob picks its parameter, GLOBE again done */
        const yei_knob_t *kn;
        uint32_t j, ok;
        ml_off();
        go_home();
        jr_page = 0;
        jr_pads = 0;
        yui_button(B_GLO, 30);
        ok = ui.ml.on;
        for (j = 4u; j < 8u && !((kn = jr_knob(j)) && kn->param < P_COUNT); j++)
            ;
        jr_turn(j, 1);
        ok &= ui.ml.pick && ui.ml.id == jr_knob(j)->param && ui.ml.trk == trk_index(TSEL);
        yui_button(B_GLO, 30);
        ok &= !ui.ml.on && ui.home;
        ycheck(ok, "Yei 0.4.1: GLOBE: MIDI LEARN on, a knob picks its parameter, GLOBE: done");
    }
    {   /* Yei 0.5 (QA M-1): MIDI LEARN on: OCT+ still moves the octave, PATCH ends it, another synth ends it */
        uint32_t kb = 0, home = BT_NONE, pressed = 0, ok;
        int32_t lr = 0, o;
        ml_off();
        go_home();
        jr_page = 0;
        jr_pads = 0;
        o = song.octave;
        yui_button(B_GLO, 30);
        ok = ui.ml.on;
        yui_button(B_OCTUP, 30);
        ok &= ui.ml.on && song.octave == o + 1;
        yui_button(B_OCTDN, 30);
        ok &= song.octave == o;
        home = BT_TAP;
        jr_poll(&kb, &home, &pressed, &lr);
        ok &= !ui.ml.on && !strcmp(ui.msg, "LEARN DONE") && !jr_patch;
        ycheck(ok, "Yei 0.5 (QA M-1): MIDI LEARN: OCT+/OCT- move the octave, PATCH ends it (LEARN DONE, no PATCH layer)");
        jr_patch = 0;
        go_home();
        yui_button(B_GLO, 30);
        ok = ui.ml.on;
        yload(YEI_GR * 64u);
        home = BT_NONE;
        jr_poll(&kb, &home, &pressed, &lr);
        ok &= !ui.ml.on;
        ycheck(ok, "Yei 0.5 (QA M-1): MIDI LEARN ends when another synth loads");
        ml_off();
        yload(0);
        go_home();
    }
    draw_splash();
    yshot("splash");
    {   /* (0.7) J-PRO as the original's panel: its four pages and the pads, on two of the original's programs */
        static const char *const NM[2] = {"brass", "sync1"};
        uint32_t w, pg;
        char n[40];
        for (w = 0; w < 2u; w++) {
            yload(YEI_GP * YEI_GSIZE + 24u + (w ? 6u : 0u));
            ydraw();                                    /* (the synth's first page taken) */
            for (pg = 0; pg < 6u; pg++) {
                jr_page = (uint8_t)(pg < 4u ? pg : 3u), jr_pads = pg >= 4u, jr_pp2 = pg == 5u, jr_hot = 0;
                ui.force = 1;
                ydraw();
                snprintf(n, sizeof n, "jpro_%s_%u", NM[w], pg + 1u);
                yshot(n);
            }
        }
        {   /* (0.7) KNOB BANK on a synth with two pages of pads: one press acts after JR_KB_DBL, two go to the pads */
            uint32_t kb, home = 0, pr = 0;
            int32_t lr = 0;
            int ok;
            jr_page = 1, jr_pads = jr_pp2 = 0;
            kb = 1, jr_poll(&kb, &home, &pr, &lr);
            ok = jr_page == 1u && !jr_pads;                 /* (not yet) */
            fm1_ms += JR_KB_DBL + 1u;
            kb = 0, jr_poll(&kb, &home, &pr, &lr);
            ok = ok && jr_page == 2u && !jr_pads;           /* one press: the next page, late */
            kb = 1, jr_poll(&kb, &home, &pr, &lr);
            fm1_ms += 100u;
            kb = 1, jr_poll(&kb, &home, &pr, &lr);
            ok = ok && jr_page == 2u && jr_pads && !jr_pp2; /* two: PADS 1, the knobs' page kept */
            kb = 1, jr_poll(&kb, &home, &pr, &lr);
            fm1_ms += 100u;
            kb = 1, jr_poll(&kb, &home, &pr, &lr);
            ok = ok && jr_pads && jr_pp2;                   /* two again: PADS 2 */
            jr_pad(0);                                      /* its pad 1: A SAW, not PADS 1's POLY-MOD FREQ A */
            ok = ok && !strncmp(ui.msg, "OSC A SAW", 9);
            fm1_ms += JR_KB_DBL + 1u;
            kb = 0, jr_poll(&kb, &home, &pr, &lr);
            ok = ok && jr_pads && jr_pp2;                   /* (nothing was left waiting) */
            ycheck(ok, "0.7: J-PRO, KNOB BANK twice: PADS 1, PADS 2; once: the next page after the wait");
        }
        jr_page = jr_pads = jr_pp2 = 0;
        yload(0);
    }
    /* ---- Auditor L-B1 / L-M3 / L-M4: the edition's name on screen, no trademark as the engine's name ---- */
    ycheck(str_eq(ENGINES[ENGI_JUNO]->name, "J-106") && str_eq(N_ENGNAME[ENGI_JUNO], "J-106"),
           "L-M4: engine 13 shows as J-106 (ENGINES name, engine menu), ENGI_JUNO kept");
    ycheck(str_eq(MENU_CREDITS[0].text, "LIVEnPERF Yei Edition") && MENU_CREDITS[0].kind == MC_TITLE,
           "L-B1: CREDITS start with LIVEnPERF Yei Edition");
    {
        static const char *const ab[] = {"Yei Edition, by Jimmhy Araya", "Built on Jr-106 (FLM Firmware Lab),",
                                         "Felucca (H\xFCgelton Instr.), KR-106.", "GPL-3.0-only"};
        int fit = text_w(&AF_J, "LIVEnPERF") <= 228 && text_w(&AF_M, FELUCCA_VERSION) + 6 < 232 - text_w(&AF_S, __DATE__);
        for (i = 0; i < NELEM(ab); i++)
            fit = fit && text_w(&AF_S, ab[i]) <= 228;
        ycheck(fit, "L-B1: ABOUT's Yei lines fit the screen (228 px)");
    }
    printf("yei: %s\n", yfail ? "FAILED" : "all ok");
    return yfail;
}
#endif
