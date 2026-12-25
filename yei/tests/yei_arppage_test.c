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
static char ylog[8192];
static void yhk_text(int32_t x1, const char *s, uint32_t flags)
{
    if (strlen(ylog)+strlen(s)+2u < sizeof ylog) { strcat(ylog, s); strcat(ylog, "|"); }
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
static uint32_t ybx_n, ylim_blits, yblits;
static void yhk_box(int32_t x0, int32_t y0, int32_t x1, int32_t y1, const char *s)
{
    if (ybx_n < 24u) {
        ybx[ybx_n].x0 = x0, ybx[ybx_n].y0 = y0, ybx[ybx_n].x1 = x1, ybx[ybx_n].y1 = y1;
        strncpy(ybx[ybx_n].s, s, 15);
        ybx[ybx_n++].s[15] = 0;
    }
}
#define GFX_HOOK_TEXT(x0, y0, x1, y1, s, flags) (yhk_text(x1, s, flags), yhk_box(x0, y0, x1, y1, s))
#define GFX_HOOK_BLIT(x, y, r0) (yhk_blit(y), yblits++, ylim_blits += (y) == 197u)
#define GFX_HOOK_BEGIN() (ypend[0] = 0, ypend_cut = 0, ypend_x1 = 0, ybx_n = 0)
#define GFX_HOOK_PIXELS(n) ((void)0)
static unsigned padled_rgb[16];
#define padled_set(p, r, g, b) (padled_rgb[p] = (unsigned)(g) << 16 | (unsigned)(r) << 8 | (unsigned)(b))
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
    ok &= smk_pad_tap == 16u;
    for (i = 0; i < 5u; i++) {
        uint32_t next, stall = 0, q = 0, want = clamp((int32_t)((60000u + MS[i] / 2u) / MS[i]), GP[G_BPM].min, GP[G_BPM].max);
        fm1_ms += 5000u;
        next = fm1_ms + 7u;
        for (j = 0; j < 6u * MS[i]; j++) {                   /* a ms at a time: a press each beat, a pass every 15 ms, now */
            fm1_ms++;                                       /* and then one that comes 450 ms late */
            if (fm1_ms == next) {
                next += MS[i];
                smk_pad_hits |= 0x8000u;
                smk_tap_ms[smk_tap_n++] = fm1_ms;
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
        ok &= song.g[G_BPM] == (int32_t)want;
        if (song.g[G_BPM] != (int32_t)want)
            printf("yei:   a tap each %u ms: %d BPM (%u)\n", MS[i], song.g[G_BPM], want);
    }
    ycheck(ok && two, "0.6 TAP: the tempo of the presses' own times, 60 .. 300 BPM (240 the most it takes), a loop 450 ms late");
    jr_patch = 1;
    ysettle();
    i = smk_pad_tap;
    jr_patch = 0;
    ysettle();
    ycheck(!i && smk_pad_tap == 16u, "0.6 TAP: in PATCH pad 16 is a preset's, back in SWITCHES TAP again");
    song.g[G_BPM] = 120;
}

/* (0.6) pad 3, a function of each synth's: what it does, its LED, and that no other pad nor SEQ does the same */
static void ypad3(void)
{
    static const char *const NM[11] = {"TOUCH", "VIBRATO", "VOICE", "CHORUS", "LAYER", "VIBRATO", "DRIVE", "LONG",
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
            if (!pn->pad[2].name || strcmp(pn->pad[2].name, NM[g]) || !changed || l0 == l1 || !ui.msg[0] ||
                d3 != (YG11[g] != YEI_GA && YG11[g] != YEI_GR)) {
                bad++;
                printf("yei:   %s %u: pad 3 %s: changed %u, LED %u -> %u, dirty %d, '%s'\n", pn->logo, pi + 1u,
                       pn->pad[2].name ? pn->pad[2].name : "-", changed, l0, l1, d3, ui.msg);
            }
            for (q = 0; q <= 15u && !pi; q++) {          /* every other pad (15: SEQ), from the same preset */
                if (q == 2u)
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
        uint32_t soft, hard, ok = velo_get(0) == VELO_OFF && !jr_pn()->pad_lit(2) && velo_apply(ENGI_JUNO, 30) == 127u;
        jr_pad(2);
        ok &= velo_get(0) == VELO_HARD && jr_pn()->pad_lit(2) == 1 && !strcmp(ui.msg, "TOUCH ON") && !jr_dirty;
        hard = velo_apply(ENGI_JUNO, 30);
        ok &= hard < 80u && favorites.factory[VELO_ROW][velo_at_crv(0)] == VELO_HARD + 1u && set_later.on;
        jr_pad(2);
        ok &= velo_get(0) == VELO_OFF && velo_apply(ENGI_JUNO, 30) == 127u && !strcmp(ui.msg, "TOUCH OFF");
        velo_set(0, VELO_SOFT);                          /* (MENU > VELO) */
        jr_pad(2);
        ok &= velo_get(0) == VELO_OFF;
        jr_pad(2);
        soft = velo_apply(ENGI_JUNO, 30);
        ok &= velo_get(0) == VELO_SOFT && soft > hard;
        ycheck(ok, "0.6 J-106's TOUCH: OFF (every key 127) -> HARD -> OFF; MENU's SOFT comes back; no asterisk, saved later")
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
    for (y = 197; y < 212u; y++)
        for (x = 50; x < 121u; x++)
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
            n += (li == ybx_n) != (k == 4u || k == 5u);  /* (PATCH and WRITE have none) */
            if (li < ybx_n && ybx[li + 1u].x1 > (int32_t)worst)
                worst = (uint32_t)ybx[li + 1u].x1;
        }
    jr_page = jr_pads = jr_patch = jr_write = 0;
    jr_view_t = 0;
    smk_fbank = 0;
    ycheck(!n && worst <= JR_LIMC_X + JR_LIMC_W && worst < 229u, "0.6 LIM: on the 11 synths' footers (pages, PADS, PATCH, WRITE, ENV): over nothing, inside its place")
        || printf("yei:   %u overlaps, its right end %u\n", n, worst);
    lim_env = LIM_T, lim_top = 0;
    jr_lm.db = jr_lm.pk = 0;
    yload(0);
}


static uint32_t rs=12345; static uint32_t rnd(void){rs=rs*1664525u+1013904223u;return rs>>8;}



int main(void)
{
    static const uint8_t AP[8] = {YEI_K_BPM, P_AMODE, P_ARATE, P_AOCT, P_AGATE, P_ASWING, P_APROB, P_AORDER};
    uint32_t g, bad = 0, k, i, shots = 0;
    ysetup();
    for (g = 0; g < 11; g++) {
        track_t *t; int16_t snap[P_COUNT]; int dirty0 = 0, dirty1 = 0; uint8_t pg0; char n[16], v[24];
        yload(YG11[g] * 64u); ydraw(); t = TSEL;
        jr_pads = 0; jr_pk = 0; jr_page = 0; ydraw(); pg0 = jr_page;
        jr_ed_now(&dirty0);
        for (i = 0; i < P_COUNT; i++) snap[i] = t->p[i];
        yui_button(B_ARP, JR_LR_HOLD + 60); ydraw();
        if (!jr_arpg) { bad++; printf("%u: ARP held did not open the page\n", g); continue; }
        if (t->p[P_AMODE] != snap[P_AMODE]) bad++, printf("%u: the hold changed ARP on/off\n", g);
        if (!jr_dial()) bad++, printf("%u: not round knobs\n", g);
        for (k = 0; k < 8; k++) {
            const yei_knob_t *kn = jr_knob(k); const param_desc_t *d; int32_t x;
            if (!kn || kn->param != AP[k]) { bad++; printf("%u: knob %u wrong\n", g, k); continue; }
            if (AP[k] == YEI_K_BPM) {                        /* the tempo: a global, no parameter of the track touched */
                int32_t b = song.g[G_BPM];
                for (i = 0; i < 2000; i++) jr_turn(k, -1);
                if (song.g[G_BPM] != GP[G_BPM].min) bad++, printf("%u: BPM low end %d\n", g, song.g[G_BPM]);
                for (i = 0; i < 2000; i++) jr_turn(k, 1);
                if (song.g[G_BPM] != GP[G_BPM].max) bad++, printf("%u: BPM high end %d\n", g, song.g[G_BPM]);
                jr_kshow(k, n, v); ydraw();
                if (!v[0]) bad++, printf("%u: BPM shows nothing\n", g);
                song.g[G_BPM] = (int16_t)b;
                continue;
            }
            d = track_desc(t, AP[k]);
            for (i = 0; i < 300; i++) { jr_turn(k, -1); if (!(i % 37)) ydraw(); }
            if (t->p[AP[k]] != d->min) bad++, printf("%u: knob %u low end %d, not %d\n", g, k, t->p[AP[k]], d->min);
            x = jr_kshow(k, n, v); ydraw();
            if (x != 0 || !v[0]) bad++, printf("%u: knob %u shows %d '%s' at the low end\n", g, k, x, v);
            for (i = 0; i < 300; i++) { jr_turn(k, 1); if (!(i % 37)) ydraw(); }
            if (t->p[AP[k]] != d->max) bad++, printf("%u: knob %u high end %d, not %d\n", g, k, t->p[AP[k]], d->max);
            x = jr_kshow(k, n, v); ydraw();
            if (x != 100 || !v[0]) bad++, printf("%u: knob %u shows %d '%s' at the high end\n", g, k, x, v);
            if (g == 2 && k == 7 && !shots++) yshot("arp_page_jpro");
            jr_turn(k, 1); jr_turn(k, 1);
            if (t->p[AP[k]] != d->max) bad++, printf("%u: knob %u past the top\n", g, k);
            for (i = 0; i < 300; i++) jr_turn(k, -1);
            for (i = 0; t->p[AP[k]] < snap[AP[k]] && i < 400; i++) jr_turn(k, 1);     /* back as it was (a wide one: near) */
            yei_put_moment(t, AP[k], snap[AP[k]]);
        }
        for (i = 0; i < P_COUNT; i++) if (t->p[i] != snap[i]) { bad++; printf("%u: parameter %u changed (%d -> %d)\n", g, i, snap[i], t->p[i]); break; }
        jr_ed_now(&dirty1);
        if (dirty1 != dirty0) bad++, printf("%u: the arpeggio's knobs left the preset EDITED\n", g);
        yui_button(B_ARP, 30);                               /* a tap: on / off, the page stays */
        if (!jr_arpg || t->p[P_AMODE] == snap[P_AMODE]) bad++, printf("%u: a tap with the page open\n", g);
        yui_button(B_ARP, 30);
        jr_page_next(); ydraw();
        if (jr_arpg || jr_page != pg0 || jr_pads) bad++, printf("%u: KNOB BANK did not go back to the page before\n", g);
        if (jr_knob(0) && jr_knob(0)->param == YEI_K_BPM) bad++, printf("%u: still the arpeggio's knobs\n", g);
        yui_button(B_ARP, JR_LR_HOLD + 60);
        jr_fx_page(); ydraw();
        if (jr_arpg || jr_page != jr_fxp()) bad++, printf("%u: FX did not close it\n", g);
        jr_page = 0;
        yui_button(B_ARP, JR_LR_HOLD + 60); yui_button(B_ARP, JR_LR_HOLD + 60); ydraw();
        if (jr_arpg) bad++, printf("%u: ARP held again did not close it\n", g);
        jr_patch = 1; yui_button(B_ARP, JR_LR_HOLD + 60);
        if (jr_arpg) bad++, printf("%u: opened over PATCH\n", g);
        jr_patch = 0;
        yui_button(B_ARP, JR_LR_HOLD + 60); jr_pads = jr_pk = 1; ydraw(); jr_turn(1, 1); ydraw();   /* a pad's PADS, then a knob */
        if (!jr_arpg || jr_pads || !jr_dial()) bad++, printf("%u: a knob after a pad's PADS\n", g);
        yei_put_moment(t, P_ARATE, snap[P_ARATE]);
        jr_page_next();
    }
    printf("arp page: 11 synths, bad %u\n", bad);
    return bad != 0;
}
