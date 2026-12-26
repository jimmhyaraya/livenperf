/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.3 (UX's GLO review for 2.3, the coordinator's decisions 2026-12-19): GLO, the unit's settings, on the real
 * firmware (the editor's harness, the FM-1; -DBOARD_SMK37=1 the SMK-37's panel through the same roles), each case in
 * its own process:
 *   1. the left wheels walk GLO's pages, all three alike (PRESETS, SELECT, ALGORITHM; the SMK's K3, K2, K4), one page a
 *      detent, stopping at the first and the last; GLO tapped again still the next page, round
 *   2. on every page those wheels change no setting (ALGORITHM was a second KNOB 1: the keys' channel to OFF)
 *   3. SAVE held in GLO saves nothing and says nothing (was BANK SAVED); SAVE tapped on a page without actions:
 *      "GLO SAVES ITSELF"
 *   4. PLAYER CH only while MULTI is ON: the walk skips it, the footer counts without it, every title by its page;
 *      the help's and the messages' "GLO k/n" as the footer counts
 *   5. CLICK: OFF / ON (no REC); the SMK's SYNC: INT / USB (no TRS)
 *   6. PEDAL MAP: KNOB 1 out of LEARN says LEARN OFF ("PRESS A PEDAL" stayed)
 *   7. the SMK: BUTTON MAP's MODE CONTROL asked by K6, done only by PARA; another control a no. Its LEARN (the
 *      calibration) asks for PARA twice; INIT says FACTORY MAP
 *   8. the SMK: < > do nothing while GLO is open (AUTO and BANKS); PRESETS', BANKS', ENGINE's pads nothing either */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "editor_host.c"

#if BOARD_SMK37
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_smk_poll(); lnp_poll(); } }
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; fm1_in.pressed |= 1u << panel.btn[b]; fm1_press_ms = fm1_ms; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); fm1_in.released |= 1u << panel.btn[b]; }
#define ENC_ADD(e, s) (fm1_in.enc_steps[panel.enc[e]] = (int16_t)(fm1_in.enc_steps[panel.enc[e]] + (s)))
#else
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; edges_btn |= 1u << panel.btn[b]; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); }
#define ENC_ADD(e, s) (encs[panel.enc[e]] += (s))
#endif
static void press(uint32_t b) { bdown(b); frames(3); bup(b); frames(3); }
static void knob(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(3); fm1_ms += 500; frames(2); }
static void stage(void) { lnp_stage = 1; ui.home = 0; ui.force = 1; frames(4); ui.msg_t = 0; }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
                           fails++; } } while (0)
#define FORK(...) do { int st_; fflush(stdout); pid_t p_ = fork(); if (!p_) { fails = 0; __VA_ARGS__; fflush(stdout); \
                       _exit(fails ? 1 : 0); } waitpid(p_, &st_, 0); if (!WIFEXITED(st_) || WEXITSTATUS(st_)) fails++; } while (0)

static uint32_t glo_n(int multi)                         /* GLO's pages as the footer counts them */
{
    uint32_t i, n = 0;
    for (i = 0; i < NPAGES; i++)
        n += PAGES[i].fam == FAM_GLO && (multi || PAGES[i].graph != GR_LTCH);
    return n;
}
static uint32_t gnow(void) { return lnp_stage || ui.home || cur_fam() != FAM_GLO ? 0xFFFFu : cur_page()->graph; }
static uint32_t pos_now(uint32_t *n) { return page_pos(n); }
static uint32_t sig(void)                                /* the settings GLO's first columns hold */
{
    uint32_t h = 2166136261u, v[16], i, k = 0;
    v[k++] = (uint32_t)song.g[G_CLOCK], v[k++] = (uint32_t)song.g[G_SYNC], v[k++] = lnp_quant, v[k++] = vel_curve;
    v[k++] = lnp_play, v[k++] = lnp_mpc_off, v[k++] = (uint32_t)song.g[G_CH1], v[k++] = lnp_pact, v[k++] = lnp_rsel;
    v[k++] = lnp_rmode, v[k++] = lights_lvl, v[k++] = lnp_set.rsv[0], v[k++] = lnp_cur, v[k++] = (uint32_t)song.g[G_BPM];
#if LNP_FADERS
    v[k++] = lnp_fsel;
#endif
    for (i = 0; i < k; i++)
        h = (h ^ v[i]) * 16777619u;
    return h;
}

int main(void)
{
    uint32_t i, n, k;
    harness_init();
    frames(10);
#if BOARD_SMK37
    frames(30);
    if (lnp_gd) {
        bdown(B_HOME); frames(1); bdown(B_SAVE); frames(2); bup(B_SAVE); bup(B_HOME); frames(4);
    }
#endif
    if (lnp_cur == LNP_NONE || lnp_set.n < 3u) {         /* (three banks: a pad, < > would have somewhere to go) */
        for (i = 1; lnp_set.n < 3u && i < 4u; i++)
            if (!lnp_used(i))
                lnp_put(i, 1), lnp_set_add(i);
        lnp_set_save();
    }
    if (lnp_cur == LNP_NONE)
        lnp_load_now(lnp_set.slot[0]);
    frames(5);
    stage();
    CHECK(lnp_cur != LNP_NONE && lnp_set.n >= 3u, "a bank loaded, three in the list (%u)", lnp_set.n);
    CHECK(!lnp_multi, "MULTI OFF from the factory");

    /* 1. the three left wheels walk the pages, no wrap; GLO tapped round */
    {
        /* (2.7, Jim 2026-12-25, UX definicion-de-controles 3: the fourth wheel is the intensity of what the screen shows;
         * GLO has none, so it does nothing there: the pages by the two left wheels and GLO) */
        static const uint32_t W[2] = {EN_SELECT, EN_PRESET};
        static const char *const WN[2] = {"PRESETS (EN_SELECT)", "SELECT (EN_PRESET)"};
        FORK(uint32_t nn, p0;
             press(B_GLO);
             knob(EN_PRESET, 1);
             p0 = pos_now(&nn);
             knob(EN_ALGO, 1); knob(EN_ALGO, 3); knob(EN_ALGO, -2);
             CHECK(gnow() == GR_LPLAY && pos_now(&nn) == p0, "ALGORITHM in GLO: the same page (%x, %u)", gnow(), pos_now(&nn)));
        for (k = 0; k < 2u; k++)
            FORK(uint32_t p0, p1, nn;
                 press(B_GLO);
                 CHECK(gnow() == GR_NONE && pos_now(&nn) == 1u, "GLO: page 1 (%x)", gnow());
                 knob(W[k], -1);
                 CHECK(gnow() == GR_NONE, "%s -1 on page 1: still page 1 (%x)", WN[k], gnow());
                 knob(W[k], 1);
                 p0 = pos_now(&nn);
                 CHECK(gnow() == GR_LPLAY && p0 == 2u, "%s +1: LIVE TIMING 2/n (%x, %u)", WN[k], gnow(), p0);
                 knob(W[k], 2);
                 CHECK(gnow() == GR_LMCH, "%s +2: MIDI CHANNELS (%x)", WN[k], gnow());
                 knob(W[k], -1);
                 CHECK(gnow() == GR_LVEL, "%s -1: KEY VELOCITY (%x)", WN[k], gnow());
                 for (i = 0; i < 20u; i++)
                     knob(W[k], 1);
                 p1 = pos_now(&nn);
                 CHECK(gnow() == GR_LLANG && p1 == nn && nn == glo_n(0), "%s to the end: LANGUAGE %u/%u", WN[k], p1, nn);
                 knob(W[k], 1);
                 CHECK(gnow() == GR_LLANG, "%s +1 on LANGUAGE: still LANGUAGE, no wrap (%x)", WN[k], gnow());
                 press(B_GLO);
                 CHECK(gnow() == GR_NONE, "GLO tapped on LANGUAGE: page 1, round (%x)", gnow()));
    }

    /* 2. on every page, the left wheels change no setting */
    FORK(uint32_t s0, g, nn, bad = 0;
         press(B_GLO);
         for (i = 0; i < 16u; i++) {
             g = gnow();
             s0 = sig();
             k = pos_now(&nn) == nn ? (uint32_t)-1 : 1u;   /* (the last page: back, then forth) */
             knob(EN_ALGO, (int32_t)k); knob(EN_ALGO, -(int32_t)k); knob(EN_PRESET, (int32_t)k); knob(EN_PRESET, -(int32_t)k);
             if (gnow() != g || sig() != s0)
                 bad++, printf("  page %x: %x, settings %s (%u/%u)\n", g, gnow(), sig() != s0 ? "changed" : "kept",
                               pos_now(&nn), nn);
             if (pos_now(&nn) == nn)
                 break;
             knob(EN_SELECT, 1);
         }
         CHECK(!bad && gnow() == GR_LLANG, "every GLO page: ALGORITHM and SELECT back and forth change nothing (%u)", bad);
         lnp_open_graph(GR_LMCH); frames(2);
         n = lnp_play;
         knob(EN_ALGO, -2);
         CHECK(lnp_play == n, "MIDI CHANNELS: ALGORITHM -2 leaves PLAY's channel (%u, was %u)", lnp_play, n));

    /* 3. SAVE in GLO */
    FORK(uint32_t c = lnp_cur, nn;
         press(B_GLO); knob(EN_SELECT, 1);
         ui.msg_t = 0;
         press(B_SAVE);
         CHECK(ui.msg_t && !strcmp(ui.msg, "GLO SAVES ITSELF"), "LIVE TIMING, SAVE tapped: GLO SAVES ITSELF (%s)", ui.msg);
         ui.msg_t = 0;
         bdown(B_SAVE); for (i = 0; i < 40u; i++) { fm1_ms += 50; frames(1); } bup(B_SAVE); frames(3);
         CHECK(!ui.msg_t || !strstr(ui.msg, "SAVED"), "SAVE held 2 s in GLO: nothing saved, nothing said (%s)",
               ui.msg_t ? ui.msg : "-");
         CHECK(gnow() == GR_LPLAY && lnp_cur == c && pos_now(&nn) == 2u, "SAVE held: the page, the bank kept (%x)", gnow());
         lnp_open_graph(GR_LMCH); frames(2);
         ui.msg_t = 0;
         press(B_SAVE);
         CHECK(ui.msg_t && !strcmp(ui.msg, "GLO SAVES ITSELF"), "MIDI CHANNELS, SAVE tapped (%s)", ui.msg));
    FORK(stage();                                        /* (STAGE: SAVE held still the bank's save) */
         ui.msg_t = 0;
         bdown(B_SAVE); for (i = 0; i < 30u; i++) { fm1_ms += 50; frames(1); } bup(B_SAVE); frames(3);
         CHECK(ui.msg_t && strstr(ui.msg, "SAVED"), "STAGE, SAVE held: the bank saved, as before (%s)", ui.msg));

    /* 4. PLAYER CH only with MULTI */
    FORK(uint32_t nn, seen = 0, t = 0, bad = 0;
         char ti[20];
         press(B_GLO);
         for (i = 0; i < 16u; i++) {
             uint32_t kk = pos_now(&nn);
             seen |= gnow() == GR_LTCH;
             lnp_foot_name(song.sel, ti);
             if (gnow() == GR_LPED && strcmp(ti, "PEDAL MAP"))
                 bad++, printf("  PEDAL MAP's title %s\n", ti);
             if (gnow() == GR_LINFO && strcmp(ti, "INFO"))
                 bad++, printf("  INFO's title %s\n", ti);
             if (gnow() == GR_LMIDI && strcmp(ti, "MIDI OPTIONS"))
                 bad++, printf("  MIDI OPTIONS' title %s\n", ti);
             t++;
             if (kk == nn)
                 break;
             knob(EN_SELECT, 1);
         }
         CHECK(!seen && t == glo_n(0) && nn == glo_n(0) && !bad, "MULTI OFF: no PLAYER CH, %u pages of %u, titles (%u)", t,
               nn, bad);
         lnp_open_graph(GR_LMCH); frames(2);
         knob(EN_K4, 1);
         CHECK(lnp_multi, "MIDI CHANNELS, KNOB 4: MULTI ON");
         knob(EN_SELECT, 2);
         lnp_foot_name(song.sel, ti);
         CHECK(gnow() == GR_LTCH && pos_now(&nn) == 6u && nn == glo_n(1) && !strcmp(ti, "PLAYER CH"),
               "MULTI ON: PLAYER CH 6/%u (%x, %u/%u, %s)", glo_n(1), gnow(), pos_now(&nn), nn, ti);
         knob(EN_SELECT, 1);
         lnp_foot_name(song.sel, ti);
         CHECK(gnow() == GR_LPED && !strcmp(ti, "PEDAL MAP") && pos_now(&nn) == 7u, "then PEDAL MAP 7 (%s)", ti));
    FORK(char want[32];
         const char *s;
         lnp_play = 2, lnp_rctl = 0, lnp_pedset = 0, lnp_multi = 0, lnp_rmt_sync();   /* (CTRL, PEDAL off) */
         snprintf(want, sizeof want, "SET IT IN GLO 4/%u", glo_n(0));
         s = lnp_glo_help(GR_LPED, 1, 0);
         CHECK(s && !strcmp(s, want), "PEDAL MAP's help, MULTI OFF: %s (%s)", want, s ? s : "-");
         snprintf(want, sizeof want, "CTRL CHANNEL: GLO 4/%u", glo_n(0));
         s = lnp_glo_help(GR_LRMT, 1, 0);
         CHECK(s && !strcmp(s, want), "REMOTE MAP's help: %s (%s)", want, s ? s : "-");
         lnp_open_graph(GR_LPED); frames(2);
         press(B_SAVE);
         snprintf(want, sizeof want, "PEDAL CH: GLO 4/%u", glo_n(0));
         CHECK(ui.msg_t && !strcmp(ui.msg, want), "PEDAL MAP's LEARN: %s (%s)", want, ui.msg);
         lnp_play = 2, lnp_rctl = 1, lnp_pedset = 1, lnp_multi = 1, lnp_rmt_sync();
         snprintf(want, sizeof want, "MULTI: PLAYER CH, GLO 6/%u", glo_n(1));
         s = lnp_glo_help(GR_LMCH, 1, 0);
         CHECK(s && !strcmp(s, want), "MIDI CHANNELS' help, MULTI ON: %s (%s)", want, s ? s : "-"));

    /* 5. CLICK OFF / ON; the SMK's SYNC INT / USB */
    FORK(press(B_GLO);
         song.g[G_CLOCK] = 0;
         knob(EN_K1, 1);
         CHECK(song.g[G_CLOCK] == 2, "CLICK +1: ON (%d)", song.g[G_CLOCK]);
         knob(EN_K1, 1);
         CHECK(song.g[G_CLOCK] == 2, "CLICK +1 again: ON (%d)", song.g[G_CLOCK]);
         knob(EN_K1, -1);
         CHECK(song.g[G_CLOCK] == 0, "CLICK -1: OFF, no REC (%d)", song.g[G_CLOCK]);
         song.g[G_SYNC] = 0;
         knob(EN_K3, 1); knob(EN_K3, 1);
         CHECK(song.g[G_SYNC] == (BOARD_SMK37 ? 1 : 2), "SYNC +2: %s (%d)", BOARD_SMK37 ? "USB, no TRS on the SMK" : "TRS",
               song.g[G_SYNC]));

    /* 6. PEDAL MAP: KNOB 1 ends LEARN, said */
    FORK(lnp_open_graph(GR_LPED); frames(2);
         press(B_SAVE);
         CHECK(lnp_plearn && ui.msg_t && !strcmp(ui.msg, "PRESS A PEDAL"), "PEDAL MAP, SAVE: LEARN (%s)", ui.msg);
         knob(EN_K1, 1);
         CHECK(!lnp_plearn && ui.msg_t && !strcmp(ui.msg, "LEARN OFF"), "KNOB 1: LEARN OFF said (%s)", ui.msg));

#if BOARD_SMK37
    /* 7. BUTTON MAP */
    FORK(lnp_open_graph(GR_LMAP); frames(2);
         knob(EN_K2, 1);
         CHECK(!lnp_ctl_want && ui.arm == 0xDDu && ui.msg_t && !strcmp(ui.msg, "PARA: CONTROL, NO SOUND"),
               "K6 right: asked, not done (%u, %x, %s)", lnp_ctl_want, ui.arm, ui.msg);
         knob(EN_K2, 1);
         CHECK(!lnp_ctl_want, "K6 again: still asked only (%u)", lnp_ctl_want);
         press(B_SAVE);
         CHECK(lnp_ctl_want == 1u, "PARA: CONTROL (%u)", lnp_ctl_want));
    FORK(lnp_open_graph(GR_LMAP); frames(2);
         knob(EN_K2, 1);
         press(B_OCTUP);
         CHECK(!ui.arm, "another button: not asked any more (%x)", ui.arm);
         press(B_SAVE);
         CHECK(!lnp_ctl_want, "then PARA: SYNTH kept, LEARN asked instead (%u)", lnp_ctl_want));
    FORK(lnp_open_graph(GR_LMAP); frames(2);
         knob(EN_K2, 1);
         knob(EN_SELECT, 1);
         CHECK(!lnp_ctl_want && gnow() != GR_LMAP && !ui.arm, "the page left: not asked (%u, %x)", lnp_ctl_want, ui.arm));
    FORK(lnp_open_graph(GR_LMAP); frames(2);
         press(B_SAVE);
         CHECK(ui.arm == 0xD4u && ui.msg_t && strstr(ui.msg, "AGAIN: LEARN"), "LEARN: the first PARA asks (%x, %s)", ui.arm, ui.msg);
         knob(EN_K4, 1);
         press(B_SAVE);
         CHECK(ui.arm == 0xD7u && ui.msg_t && strstr(ui.msg, "FACTORY MAP"), "INIT: FACTORY MAP asked (%x, %s)", ui.arm,
               ui.msg));

    /* 8. < > and the pads in GLO */
    for (k = 0; k < 2u; k++)
        FORK(uint32_t c = lnp_cur, g;
             lnp_set.rsv[0] = (uint8_t)((LNP_R0_UP(lnp_set.rsv[0]) & ~0x18u) | (k ? 1u : 0u) << 3);   /* AUTO, BANKS */
             press(B_GLO); knob(EN_SELECT, 2);
             g = gnow();
             fm1_in.buttons |= 1u << SMK_BTN_RIGHT; frames(3); fm1_in.buttons &= ~(3u << SMK_BTN_LEFT); frames(3);
             fm1_ms += 600;
             fm1_in.buttons |= 1u << SMK_BTN_LEFT; frames(3); fm1_in.buttons &= ~(3u << SMK_BTN_LEFT); frames(3);
             frames(20);
             CHECK(gnow() == g && lnp_cur == c, "< > (%s) in GLO: nothing (%x, was %x; bank %u, was %u)",
                   k ? "BANKS" : "AUTO", gnow(), g, lnp_cur, c);
             stage();
             fm1_in.buttons |= 1u << SMK_BTN_RIGHT; frames(3); fm1_in.buttons &= ~(3u << SMK_BTN_LEFT); frames(20);
             CHECK(lnp_cur != c, "> on STAGE: the next bank, as before (%u, %s, unsaved %d)", lnp_cur, ui.msg, lnp_unsaved()));
#if LNP_PADS
    FORK(uint32_t c = lnp_cur, at1 = (uint32_t)lnp_at(lnp_cur, lnp_spos) + 1u, g;
         lnp_smk_play = 3u, frames(3);                   /* (PADS: BANKS, the top row the set's places) */
         press(B_GLO); knob(EN_SELECT, 1);
         g = gnow();
         smk__padq(at1, 100), frames(3), smk__padq(at1, 0), frames(20);
         CHECK(gnow() == g && lnp_cur == c, "PADS: BANKS in GLO: a place's pad does nothing (%u, was %u)", lnp_cur, c);
         stage();
         smk__padq(at1, 100), frames(3), smk__padq(at1, 0), frames(20);
         CHECK(lnp_cur != c, "on STAGE the same pad: that bank, as before (%u, %s, unsaved %d)", lnp_cur, ui.msg, lnp_unsaved()));
    FORK(uint32_t s0;
         lnp_smk_play = 2u, frames(3);                   /* (PADS: PRESETS) */
         press(B_GLO);
         s0 = lnp_place;
         smk__padq(3, 100), frames(3), smk__padq(3, 0), frames(10);
         CHECK(lnp_place == s0 && gnow() == GR_NONE, "PADS: PRESETS in GLO: nothing (%u, was %u)", lnp_place, s0));
#endif
#endif
    (void)n;
    printf(fails ? "lnp_glo23: %d failures\n" : "lnp_glo23: ok\n", fails);
    return fails != 0;
}
