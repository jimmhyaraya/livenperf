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
#include "ui_test.c"
#include "yei_files.h"

static const char *ydir = "build/yei";
static int yfail;
static void ycheck(int ok, const char *what)
{
    printf("yei: %-72s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        yfail = 1;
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
static void yblocks(uint32_t n)
{
    static int32_t o[2u * CTL];
    while (n--) {
        memset(o, 0, sizeof o);
        mix_block(o, CTL);
        host_ticks += CTL * 1000000u / FS;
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

int main(int argc, char **argv)
{
    uint32_t i, c;
    if (argc > 1)
        ydir = argv[1];

    /* ---- what the framework does ---- */
    ysetup();
    ycheck(eng_idx(TSEL->eng_req) == ENGI_JUNO && jr_pn() == &YEI_P106 && jr_cur(TSEL) == 0u,
           "power-on: track 1 J-106, A11 (preset number 0)");
    ycheck(yei_panel_for(ENGI_JUNO) == &YEI_P106 && yei_panel_for(ENGI_WHEEL) == &YEI_PCOMBO &&
           yei_panel_for(ENGI_DUAL) == &YEI_P80 && !yei_panel_for(ENGI_FM6),
           "yei_panel_for: JUNO J-106, WHEEL J-COMBO, DUAL J-80, FM6 none");
    jr_patch_step(1);
    ycheck(jr_cur(TSEL) == 1u && TSEL->preset == 1u, "> : A11 -> A12");
    jr_patch_step(-1);
    jr_patch_step(-1);
    c = jr_cur(TSEL);
    ycheck(c == YEI_GE * YEI_GSIZE + yg_count(YEI_GE) - 1u && eng_idx(TSEL->eng_req) == ENGI_DUAL &&
           jr_pn() == &YEI_P80, "< from A11: the last of group E (U empty): DUAL, J-80");
    jr_patch_step(1);
    ycheck(jr_cur(TSEL) == 0u && eng_idx(TSEL->eng_req) == ENGI_JUNO && jr_pn() == &YEI_P106,
           "> from there: A11 again, back to JUNO and J-106");
    yload(3u * 64u + 63u);                              /* D88 */
    jr_patch_step(1);
    ycheck(jr_cur(TSEL) == YEI_GM * YEI_GSIZE && eng_idx(TSEL->eng_req) == ENGI_LADDER && jr_pn() == &YEI_PMONO,
           "> from D88: M11, LADDER, J-MONO");
    yload(2u * 64u + 8u * 2u + 4u);                     /* C35 */
    jr_group = YEI_GC;
    jr_pad(2);
    ycheck(jr_cur(TSEL) == 3u * 64u + 20u, "GROUP (pad 3): C35 -> D35");
    jr_pad(2);
    ycheck(jr_cur(TSEL) == YEI_GM * 64u + 20u && jr_pn() == &YEI_PMONO, "GROUP: D35 -> M35 (J-MONO)");
    jr_pad(2);
    ycheck(jr_cur(TSEL) == YEI_GP * 64u + 20u && jr_pn() == &YEI_PFIVE, "GROUP: -> P35 (J-FIVE)");
    jr_pad(2);
    ycheck(jr_cur(TSEL) == YEI_GO * 64u + 20u && jr_pn() == &YEI_PCOMBO, "GROUP: -> O35 (J-COMBO)");
    jr_pad(2);
    ycheck(jr_cur(TSEL) == YEI_GE * 64u + 20u && jr_pn() == &YEI_P80, "GROUP: -> E35 (J-80)");
    jr_pad(2);                                           /* U35: empty */
    jr_pad(2);
    ycheck(jr_cur(TSEL) == 20u && jr_group == YEI_GA, "GROUP: .. -> U (banks 1-4) -> A35");

    /* PATCH layer: OCT+ the group, a bank, a number */
    {
        uint32_t kb = 0, home = BT_TAP, pressed = 0;
        int32_t lr = 0;
        ui.home = 1;
        jr_poll(&kb, &home, &pressed, &lr);
        ycheck(jr_patch == 1u && jr_group == YEI_GA, "PATCH tapped: the PATCH layer, group A");
        home = BT_NONE;
        pressed = 1u << panel.btn[B_OCTUP];
        jr_poll(&kb, &home, &pressed, &lr);
        ycheck(jr_group == YEI_GB && !(pressed & (1u << panel.btn[B_OCTUP])), "PATCH + OCT+: group B (not the octave)");
        jr_pad(1);
        jr_pad(8 + 4);
        ycheck(jr_cur(TSEL) == 64u + 8u + 4u, "PATCH: bank 2, number 5 -> B25");
        home = BT_TAP;
        jr_poll(&kb, &home, &pressed, &lr);
        ycheck(!jr_patch, "PATCH tapped again: the switches");
    }

    /* BT tap: SAVE in place (EDITED); SEQ REC held 2 s: back to factory; BT held 2 s: WRITE */
    ysetup();
    jr_turn(0, 3);
    jr_glide_run();
    ycheck(jr_dirty && jr_target(TSEL, P_E4) != JUNO_PRESETS[0].e[4], "K1 turned: FREQ moves, the patch marked changed *");
    ybutton(B_SAVE, 100);
    ycheck(!jr_dirty && yei_store_edited(0) && !jr_write, "BT tapped: SAVED, EDITED, no asterisk");
    ybutton(B_REC, 300);
    ycheck(yei_store_edited(0), "SEQ REC tapped: nothing");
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
        yload(OTHER[0]);
        yload(1);
        ycheck(yei_store_edited(1) && TSEL->p[P_TRANS] == (f_tr == 12 ? -12 : 12) && TSEL->p[P_LEVEL] == f_lv - 20,
               "P-01/P-02: BT saves RANGE and LEVEL: A12 opens with them again");
        ycheck(yei_store_load(1, 0, nm) && !strncmp(nm, JUNO_PRESETS[1].name, 12) && strncmp(nm, "PRESET", 6),
               "G-07: the user's version is named as the factory preset");
        ybutton(B_REC, 2100);
        ycheck(!yei_store_edited(1) && TSEL->p[P_TRANS] == f_tr && TSEL->p[P_LEVEL] == f_lv,
               "P-01/P-02: SEQ REC held 2 s: RANGE and LEVEL back to factory too");
        yload(OTHER[0]);                                 /* J-FIVE P11 the same */
        TSEL->p[P_TRANS] = (int16_t)(p_tr[0] == 12 ? 0 : 12);
        ybutton(B_SAVE, 100);
        ybutton(B_REC, 2100);
        ycheck(!yei_store_edited(OTHER[0]) && TSEL->p[P_TRANS] == p_tr[0] && TSEL->p[P_LEVEL] == p_lv[0],
               "P-01: J-FIVE P11 saved at another RANGE, SEQ REC held 2 s: its factory RANGE");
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
        jr_load(YEI_GU * 64u + 3u);                      /* U14, J-FIVE's sound */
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

    /* SEQ / SEQ PLAY (J-106): the chorus, the arpeggio's mode */
    ysetup();
    TSEL->p[P_CHOR] = 0;
    ybutton(B_SEQ, 100);
    ycheck(TSEL->p[P_CHOR] == 1, "SEQ tapped: CHORUS I");
    ybutton(B_SEQ, 100);
    ybutton(B_SEQ, 100);
    ybutton(B_SEQ, 100);
    ycheck(TSEL->p[P_CHOR] == 0, "SEQ x3 more: II, I+II, OFF");
    TSEL->p[P_AMODE] = 0;
    ybutton(B_PLAY, 100);
    ycheck(TSEL->p[P_AMODE] == AM_UP, "SEQ PLAY tapped: ARP UP");
    ybutton(B_PLAY, 100);
    ycheck(TSEL->p[P_AMODE] == AM_DN, "SEQ PLAY tapped: ARP DN");
    ybutton(B_PLAY, 900);
    ycheck(TSEL->p[P_AMODE] == AM_OFF, "SEQ PLAY held: ARP OFF");

    /* J-106's pads as Jr-106's */
    ysetup();
    jr_pad(1);
    ycheck(TSEL->p[P_TRANS] == 12 || TSEL->p[P_TRANS] == -12 || TSEL->p[P_TRANS] == 0, "RANGE: an octave");
    {
        int32_t e = TSEL->p[P_ED_FLT];
        jr_pad(6);
        ycheck(TSEL->p[P_ED_FLT] == clamp(-e, -64, 63), "ENV +/-: the sign flipped");
    }
    jr_pad(10);
    ycheck(TSEL->p[P_CHOR] == 2 && j6_lit(10) && !j6_lit(8), "CHORUS II: lit, OFF dim");
    jr_pad(0);
    ycheck(jr_page == 1u, "KNOBS: the DCO page");
    jr_turn(7, 3);
    ycheck(jr_page == 1u && !jr_knob(7), "DCO K8: empty, nothing");
    for (i = 0; i < 2u; i++)
        jr_pad(0);
    ycheck(jr_page == 0u, "KNOBS x2: VCF again");

    /* ---- QA round 1 (f4c51e1): regression checks ---- */
    /* YEI-A-01: SEQ, SEQ PLAY, SEQ REC never reach Felucca's sequencer, on any screen */
    ysetup();
    ui.home = 0;                                        /* a Felucca page (the ARP button opened its page) */
    TSEL->p[P_AMODE] = 0;
    yui_button(B_PLAY, 50);
    yblocks(4);
    ycheck(!song.playing && !transport_req && TSEL->p[P_AMODE] == AM_UP,
           "A-01: SEQ PLAY on a Felucca page: no transport, the arp's mode (UP)");
    yui_button(B_REC, 100);
    yblocks(4);
    ycheck(!song.rec && !song.playing && !ui.ly && !ui.layer, "A-01: SEQ REC tapped there: no recording, no layer");
    yui_button(B_REC, 1500);
    ycheck(!song.rec && !ui.ly && !ui.layer, "A-01: SEQ REC held there: no REC layer");
    yui_button(B_SEQ, 100);
    ycheck(cur_fam() != FAM_SEQ && !ui.ly && !ui.layer && TSEL->p[P_CHOR] != 0,
           "A-01: SEQ tapped there: no SEQ page or layer, the chorus (J-106)");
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

    /* YEI-P-03: RANGE's LED on J-MONO / J-FIVE / J-COMBO / J-80: brighter than off (10 %) in every position */
    ysetup();
    {
        static const yei_panel_t *const PN[4] = {&YEI_PMONO, &YEI_PFIVE, &YEI_PCOMBO, &YEI_P80};
        uint32_t k, r, ok = 1;
        for (k = 0; k < 4u; k++)
            for (r = 0; r < 4u; r++) {
                int v;
                TSEL->p[P_TRANS] = (int16_t)(r * 12 - 24);
                v = PN[k]->pad_lit(1);
                ok &= v == 1 || (v > 10 && v <= 100);
            }
        ycheck(ok, "P-03: RANGE pad lit 25 / 50 / 75 / 100 % on the four synths");
    }

    /* YEI-P-04: the faders pick the value up again after the same preset is loaded again */
    ysetup();
    {
        int32_t a0 = TSEL->p[P_ATK], v;
        for (v = 127; v >= 0; v -= 4)
            jr_fader(0, (uint32_t)v);
        jr_fader(0, 0);
        ycheck(TSEL->p[P_ATK] == 0, "P-04: fader 1 caught ATTACK, down to 0");
        yload(0);                                       /* (PATCH to the same number, BACK TO FACTORY ..) */
        a0 = TSEL->p[P_ATK];
        jr_fader(0, 1);
        ycheck(TSEL->p[P_ATK] == a0 && a0 > 3, "P-04: A11 loaded again: the fader does not jump (picks it up again)");
        jr_turn(0, 3);
        ybutton(B_REC, 2100);                           /* BACK TO FACTORY */
        a0 = TSEL->p[P_ATK];
        jr_fader(0, 2);
        ycheck(TSEL->p[P_ATK] == a0, "P-04: BACK TO FACTORY: the fader does not jump");
    }

    /* YEI-P-05 / A-04: the momentary SEQ functions: never into another preset, never stuck */
    ysetup();
    yload(YEI_GM * YEI_GSIZE);                          /* J-MONO M11 */
    {
        track_t *t = TSEL;
        int32_t p0, p1;
        yload(YEI_GM * YEI_GSIZE + 1u);
        p1 = t->p[P_LD_PIT];
        yload(YEI_GM * YEI_GSIZE);
        t->p[P_LD_PIT] = 20;                            /* (M11 edited) */
        p0 = 20;
        ybtn_down(B_PLAY);                              /* vibrato held */
        ycheck(t->p[P_LD_PIT] == 3 && !jr_dirty, "P-05: J-MONO SEQ PLAY held: vibrato, no asterisk");
        jr_patch_step(1);                               /* > : M12 */
        ybtn_up(B_PLAY);
        ycheck(jr_cur(t) == YEI_GM * YEI_GSIZE + 1u && t->p[P_LD_PIT] == p1 && !jr_dirty,
               "P-05: > while held: M12 keeps its own LFO > PITCH, not M11's, no asterisk");
        ybtn_down(B_PLAY);
        ycheck(t->p[P_LD_PIT] == 3, "P-05: the next SEQ PLAY held works at once (not stuck)");
        ybtn_up(B_PLAY);
        ycheck(t->p[P_LD_PIT] == p1, "P-05: .. and goes back on the release");
        (void)p0;
        ybtn_down(B_SEQ);                               /* GLIDE the other way */
        yload(0);                                       /* another synth while held */
        ybtn_up(B_SEQ);
        yload(YEI_GM * YEI_GSIZE + 1u);
        {
            int32_t g = t->p[P_GLIDE];
            ybtn_down(B_SEQ);
            ycheck(t->p[P_GLIDE] != g, "P-05: J-MONO SEQ after a synth change while held: works at once");
            ybtn_up(B_SEQ);
            ycheck(t->p[P_GLIDE] == g, "P-05: .. back on the release");
            ybtn_down(B_PLAY);                          /* another screen while held (ARP, FX, the menu) */
            ui.home = 0;
            {
                uint32_t pr = 0;
                jr_seq_guard(&pr);
            }
            ycheck(t->p[P_LD_PIT] == p1, "P-05: another screen while SEQ PLAY held: the vibrato off");
            ui.home = 1;
            ybtn_up(B_PLAY);
            ycheck(t->p[P_LD_PIT] == p1, "P-05: .. and its release later: nothing");
        }
        yload(YEI_GE * YEI_GSIZE);                      /* J-80: TOUCH held, J-106 loaded, let go */
        ybtn_down(B_SEQ);
        ycheck(t->at == 127, "P-05: J-80 SEQ held: TOUCH (pressure 127)");
        yload(0);
        ybtn_up(B_SEQ);
        ycheck(t->at == 0, "P-05: .. J-106 loaded while held: no pressure left");
        yload(YEI_GE * YEI_GSIZE);
        ybtn_down(B_SEQ);
        jr_patch_step(-1);
        ycheck(t->at == 0, "P-05: J-80 TOUCH held, < : the pressure off at once");
        ybtn_up(B_SEQ);
    }
    /* YEI-A-05: BT with a SEQ function held saves the preset's value, not the momentary one */
    ysetup();
    yload(YEI_GM * YEI_GSIZE);
    {
        track_t *t = TSEL;
        int32_t g = t->p[P_GLIDE];
        ybtn_down(B_SEQ);
        ycheck(t->p[P_GLIDE] != g, "A-05: J-MONO M11 SEQ held: GLIDE the other way");
        ybutton(B_SAVE, 50);
        ybtn_up(B_SEQ);
        yload(YEI_GM * YEI_GSIZE + 1u);
        yload(YEI_GM * YEI_GSIZE);
        ycheck(yei_store_edited(YEI_GM * YEI_GSIZE) && t->p[P_GLIDE] == g,
               "A-05: BT tapped while held: M11 saved with its own GLIDE");
        yei_store_reset(YEI_GM * YEI_GSIZE);
    }

    /* YEI-P-06: J-MONO is mono */
    ysetup();
    {
        uint32_t k, ok = 1;
        for (k = 0; k < yg_count(YEI_GM); k++) {
            yload(YEI_GM * YEI_GSIZE + k);
            ok &= TSEL->p[P_VOICE] == V_MONO || TSEL->p[P_VOICE] == V_LEGATO;
        }
        ycheck(ok, "P-06: every J-MONO preset loads MONO or LEGATO, none POLY");
        yload(YEI_GM * YEI_GSIZE);
        TSEL->p[P_VOICE] = V_LEGATO;
        jr_pad(11);
        ycheck(TSEL->p[P_VOICE] == V_MONO && !YEI_PMONO.pad_lit(11), "P-06: LEGATO off: MONO (each note), not POLY");
        jr_pad(11);
        ycheck(TSEL->p[P_VOICE] == V_LEGATO && YEI_PMONO.pad_lit(11), "P-06: LEGATO on again");
    }

    /* YEI-P-08: WRITE asks before it replaces an occupied U slot */
    ysetup();
    {
        char n[17];
        jr_write = 1;
        jr_bank = 2;
        jr_pad(8 + 2);                                  /* U33: empty, written at once */
        ycheck(jr_cur(TSEL) == YEI_GU * YEI_GSIZE + 18u && jr_user_info(18, n) && str_eq(n, JUNO_PRESETS[0].name),
               "P-08: WRITE to an empty U slot: written at once");
        yload(1);                                       /* A12 */
        jr_write = 1;
        jr_bank = 2;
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
        jr_page = 0;
        TSEL->p[P_ED_FLT] = 63;
        jr_kshow(2, nm, v);
        ycheck(str_eq(v, "10.0"), "P-09: J-106 ENV + at its maximum: 10.0");
        TSEL->p[P_ED_FLT] = -64;
        jr_kshow(2, nm, v);
        ycheck(str_eq(v, "10.0"), "P-09: ENV - at its maximum: 10.0");
        jr_page = 2;
        for (k = 0; k < 8u && !(jr_knob(k) && jr_knob(k)->param == YEI_K_DLYTYPE); k++)
            ;
        song.g[G_JDTYPE] = 1;
        jr_kshow(k, nm, v);
        ycheck(str_eq(v, "PING-PONG"), "P-11: DLY TYPE: PING-PONG, whole");
        song.g[G_JDTYPE] = 0;
        jr_page = 0;
    }

    /* YEI-G-03: BACK TO FACTORY says when it could not (here: the transport the store refuses to erase under) */
    ysetup();
    jr_turn(0, 3);
    jr_glide_flush(TSEL);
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
    jr_group = YEI_GC;
    jr_bank = 2;
    ydraw();
    yshot("j106_patch");
    jr_patch = 0;
    jr_write = 1;
    jr_bank = 0;
    ydraw();
    yshot("j106_write");
    jr_write = 0;
    jr_page = 0;
    yload(YEI_GO * YEI_GSIZE + 1u);                     /* J-COMBO: O12 */
    ydraw();
    yshot("jcombo");
    yload(YEI_GM * YEI_GSIZE);                          /* J-MONO: M11 */
    jr_page = 0;
    ydraw();
    yshot("jmono");
    yload(YEI_GP * YEI_GSIZE + 1u);                     /* J-FIVE: P12, its second page */
    jr_page = 1;
    jr_hot = 3;
    ydraw();
    yshot("jfive");
    jr_page = 0;
    yload(YEI_GE * YEI_GSIZE);                          /* J-80: E11 (DUAL BRASS), its LAYERS page */
    ycheck(eng_idx(TSEL->eng_req) == ENGI_DUAL && jr_pn() == &YEI_P80 && jr_cur(TSEL) == YEI_GE * YEI_GSIZE,
           "E11: DUAL, the J-80 panel");
    ydraw();
    yshot("j80_layers");
    jr_page = 1;
    jr_hot = 0;
    ydraw();
    yshot("j80_filter");
    jr_page = 0;
    jr_patch = 1;
    jr_group = YEI_GE;
    jr_bank = 1;
    ydraw();
    yshot("j80_patch");
    jr_patch = 0;
    yload(0);
    ui.confirm = CF_YEI_RESTORE;
    ydraw();
    yshot("restore_all_dialog");
    ui.confirm = 0;
    ui.menu = 1;
    ui.menu_sel = MI_YRESTORE;
    ydraw();
    yshot("menu_restore_all");
    ui.menu = 0;
    draw_splash();
    yshot("splash");
    printf("yei: %s\n", yfail ? "FAILED" : "all ok");
    return yfail;
}
