/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7 (Jim 2026-12-23, ux/show-volumen): the volumes by knob in SHOW, and only there. The real firmware (the
 * editor's harness, the FM-1; -DBOARD_SMK37=1 the SMK-37's panel: K2, K3, K4), the factory banks:
 * (Jim 2026-12-25, UX definicion-de-controles 2: under Show's shift, SAVE tapped; K3 the drums', K4 the preset's)
 *   1. the shift and ALGORITHM (EN_ALGO, K4): the chosen preset's level, +1 / -1 a detent, 0..127, the same preset; a
 *      layer moves the same steps
 *   2. the shift and PRESETS (EN_SELECT, K3): the drums' level (G_DRLVL and the drum track's), the tempo as it was;
 *      muted: still muted
 *   3. PRESETS without the shift chooses the presets; each keeps what was turned while Show is on that bank
 *   4. Show left: every place's level, MIX's kept rows and the drums' as Show found them; another bank and back while
 *      Show is on: as turned (2.7, Jim 2026-12-25)
 *   5. HOME's list open: the value changes and is said ("PRESET VOL 62", 23 letters at most)
 *   6. the screen: the bar and the saved value's mark over rows 120..174 for 1.5 s, then those rows as before and
 *      "VOL nn" on the engine's line (amber) and the drums' row (red) while it is not the saved one
 *   7. rehearsal's STAGE: the wheels as before (the preset, the tempo), no level moved
 *   8. no flash write in Show; the SMK: the knob lets go of the fader on that level, a fader's move shows the same view */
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
static void knob_now(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(3); }
static void knob(uint32_t e, int32_t s) { knob_now(e, s); fm1_ms += 500; frames(2); }   /* (a rest: no acceleration) */
/* (2.7, Jim 2026-12-25, UX definicion-de-controles 2) the volumes under Show's shift: SAVE tapped, then the presets' wheel
 * (K3) the drums', the fourth (K4) the preset's; without it K3 chooses the preset, K4 the tempo, K2 the bank */
#define SND EN_SELECT
#define VP EN_ALGO
#define VD EN_SELECT
static void shift(void) { if (!lnp_shf_on()) { press(B_SAVE); ui.msg_t = 0; ui.force = 1; frames(1); } }
static void vknob_now(uint32_t e, int32_t s) { shift(); knob_now(e, s); }
static void vknob(uint32_t e, int32_t s) { shift(); knob(e, s); }
static void sknob(uint32_t e, int32_t s) { if (lnp_shf_on()) { press(B_SAVE); ui.msg_t = 0; } knob(e, s); }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
                           fails++; } } while (0)
#define FORK(...) do { int st_; fflush(stdout); pid_t p_ = fork(); if (!p_) { fails = 0; __VA_ARGS__; fflush(stdout); \
                       _exit(fails ? 1 : 0); } waitpid(p_, &st_, 0); if (!WIFEXITED(st_) || WEXITSTATUS(st_)) fails++; } while (0)

static int32_t lv(uint32_t n) { int32_t pan; return (int32_t)lnp_mix_val(n, &pan); }   /* place n's level (LNP_SNDS: drums) */
static int32_t plv(void) { return trk[song.sel].p[P_LEVEL]; }   /* the level the keys play */
static void all_lv(int32_t *a) { uint32_t n; for (n = 0; n <= LNP_SNDS; n++) a[n] = lv(n); }
static void show(void) { lnp_show_enter(); frames(4); fm1_ms += 3000; frames(2); ui.msg_t = 0; ui.force = 1; frames(3); }
static void rest(void) { fm1_ms += 1600; frames(3); ui.msg_t = 0; ui.force = 1; frames(3); }   /* the big view gone */
static uint16_t px(int32_t x, int32_t y) { return screen[y * 240 + x]; }
static int is(uint16_t p, uint16_t c) { return p == c || p == swap16(c); }
static uint32_t count(int32_t x0, int32_t x1, int32_t y0, int32_t y1, uint16_t c)   /* pixels of colour c */
{
    int32_t x, y;
    uint32_t n = 0;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            n += is(px(x, y), c);
    return n;
}
#define RED RGB(255, 60, 60)
static void big_is(const char *w, int32_t v, int32_t sv, uint16_t c)   /* rows 120..174: the bar, the mark, as drawn */
{
    int32_t bw = 232 * v / 127, mx = 4 + 232 * sv / 127;
    ui.force = 1, frames(1);
    CHECK(count(4, 236, 166, 167, c) + (mx >= 4 && mx < 4 + bw ? 2u : 0u) == (uint32_t)bw,
          "%s: the bar %u px of %d (level %d)", w, count(4, 236, 166, 167, c), bw, v);
    CHECK(is(px(mx, 159), C_WHITE) && is(px(mx + 1, 173), C_WHITE) && is(px(mx, 166), C_WHITE),
          "%s: the saved value's mark at x %d", w, mx);
    CHECK(count(4, 170, 121, 121 + 30, c) > 200u, "%s: its name in its colour", w);
    CHECK(count(170, 236, 121, 121 + 30, C_WHITE) > 100u, "%s: its value in white, right", w);
}
static void layer_on(uint32_t a, uint32_t b)         /* places a and b layered (not saved), a chosen */
{
    uint32_t n;
    for (n = 0; n < LNP_SNDS; n++)
        lnp_lay_new[n] = lnp_song(lnp_cur)->layer[n];
    lnp_lay_new[a] = (uint8_t)(b + 1u), lnp_lay_new[b] = (uint8_t)(a + 1u);
    lnp_lay_k = (uint8_t)(lnp_cur + 1u);
    lnp_play_place(a);
    frames(3);
}

int main(void)
{
    uint32_t i;
    harness_init();
    frames(30);
    lnp_gd = 0;
    song.playing = 0;
    for (i = 1; lnp_set.n < 3u && i < 4u; i++)
        if (!lnp_used(i))
            lnp_put(i, 1), lnp_set_add(i);
    lnp_set_save();
    lnp_load_now(lnp_set.slot[0]);
    frames(5);
    lnp_stage = 1, ui.home = 0, frames(4), ui.msg_t = 0;
    if (lnp_nsounds() < 3u || lnp_set.n < 2u || lnp_place >= LNP_SNDS) {
        printf("lnp_showvol: FAIL the factory set: %u presets, %u banks\n", (unsigned)lnp_nsounds(), (unsigned)lnp_set.n);
        return 1;
    }

    /* 1. PRESETS: the chosen preset's level, a value a detent, 0..127; the preset stays */
    FORK(uint32_t p0; int32_t l0, d0, b0;
         show(); p0 = lnp_place, l0 = plv(), d0 = song.g[G_DRLVL], b0 = song.g[G_BPM];
         vknob(VP, -3);
         CHECK(plv() == l0 - 3 && lv(p0) == l0 - 3, "SHOW, PRESETS -3: the level %d, was %d", plv(), l0);
         CHECK(lnp_place == p0, "SHOW, PRESETS: the preset changed (%u, was %u)", (unsigned)lnp_place, (unsigned)p0);
         vknob(VP, 2);
         CHECK(plv() == l0 - 1, "SHOW, PRESETS +2: the level %d, was %d", plv(), l0 - 3);
         CHECK(song.g[G_DRLVL] == d0 && song.g[G_BPM] == b0, "SHOW, PRESETS: the drums' level or the tempo moved");
         for (i = 0; i < 140u; i++) vknob(VP, 1);
         CHECK(plv() == 127, "SHOW, PRESETS up: stops at 127 (%d)", plv());
         for (i = 0; i < 140u; i++) vknob(VP, -1);
         CHECK(plv() == 0, "SHOW, PRESETS down: stops at 0 (%d)", plv());
         CHECK(!ui.msg_t || strcmp(ui.msg, "SHOW LOCK"), "SHOW, PRESETS: SHOW LOCK"));

    /* 2. ALGORITHM: the drums' level; the tempo stays; muted: still muted */
    FORK(int32_t l0, d0, b0;
         show(); l0 = plv(), d0 = song.g[G_DRLVL], b0 = song.g[G_BPM];
         vknob(VD, -4);
         CHECK(song.g[G_DRLVL] == d0 - 4 && TDRUM->p[P_LEVEL] == d0 - 4, "SHOW, ALGORITHM -4: the drums %d / %d, were %d",
               song.g[G_DRLVL], TDRUM->p[P_LEVEL], d0);
         CHECK(song.g[G_BPM] == b0, "SHOW, ALGORITHM: the tempo %d, was %d", song.g[G_BPM], b0);
         CHECK(plv() == l0, "SHOW, ALGORITHM: the preset's level moved");
         frames(20);
         CHECK(song.g[G_DRLVL] == d0 - 4 && TDRUM->p[P_LEVEL] == d0 - 4, "SHOW, ALGORITHM: the drums' level did not stay");
         press(B_SEQ);
         CHECK(lnp_drums_muted(), "SHOW, SEQ: the drums not muted");
         vknob(VD, 2);
         CHECK(song.g[G_DRLVL] == d0 - 2 && lnp_drums_muted(), "SHOW, the drums muted, ALGORITHM +2: %d, muted %d",
               song.g[G_DRLVL], lnp_drums_muted());
         for (i = 0; i < 140u; i++) vknob(VD, 1);
         CHECK(song.g[G_DRLVL] == 127, "SHOW, ALGORITHM up: stops at 127 (%d)", song.g[G_DRLVL]));

    /* 3. SELECT still chooses the presets; each keeps what was turned in this Show. 4. Show left: all as it found them */
    FORK(uint32_t p0, p1; int32_t a0[LNP_SNDS + 1], a1[LNP_SNDS + 1], l1; uint32_t e0, w0;
         all_lv(a0);
         show(); p0 = lnp_place; e0 = fl_erases, w0 = fl_progs;
         vknob(VP, -5);
         sknob(SND, 1); p1 = lnp_place;
         CHECK(p1 != p0, "SHOW, SELECT: the preset did not change");
         l1 = plv();
         CHECK(l1 == a0[p1], "SHOW, the next preset: its own level %d, saved %d", l1, a0[p1]);
         vknob(VP, 4);
         CHECK(plv() == clamp(l1 + 4, 0, 127) && lv(p0) == a0[p0] - 5, "SHOW: the second preset %d, the first %d (was %d)",
               plv(), lv(p0), a0[p0]);
         sknob(SND, -1);
         CHECK(lnp_place == p0 && plv() == a0[p0] - 5, "SHOW, back on the first preset: %d, turned to %d", plv(), a0[p0] - 5);
         sknob(SND, 2);
         CHECK(lv(p1) == clamp(l1 + 4, 0, 127), "SHOW, the second preset left: %d, turned to %d", lv(p1), l1 + 4);
         vknob(VD, -6);
         CHECK(fl_erases == e0 && fl_progs == w0, "SHOW's volumes wrote the flash");
         lnp_show_exit(); frames(5);
         all_lv(a1);
         for (i = 0; i <= LNP_SNDS; i++)
             CHECK(a1[i] == a0[i], "Show left: place %u's level %d, was %d", (unsigned)i, a1[i], a0[i]);
         for (i = 0; i < LNP_SNDS; i++)
             if (lnp_mix_k == lnp_cur + 1u && ((lnp_mix_has >> i) & 1u))
                 CHECK(lnp_mix_lv[i] == a0[i], "Show left: MIX's kept row %u %d, was %d", (unsigned)i, lnp_mix_lv[i], a0[i]);
         CHECK(song.g[G_DRLVL] == a0[LNP_SNDS] && TDRUM->p[P_LEVEL] == a0[LNP_SNDS], "Show left: the drums %d / %d, were %d",
               song.g[G_DRLVL], TDRUM->p[P_LEVEL], a0[LNP_SNDS]);
         CHECK(!lnp_unsaved(), "Show left: the bank says NOT SAVED");
         lnp_play_place(p0); frames(3);
         CHECK(plv() == a0[p0], "Show left, the first preset chosen: %d, was %d", plv(), a0[p0]));

    /* 4. another bank and back, still in Show: as turned (2.7, Jim 2026-12-25, UX definicion-de-controles 2: until Show is
     * left; 2.7's first builds: as saved). Show left: both banks as saved, nothing written */
    FORK(uint32_t k0, k1, p0, p1; int32_t a0[LNP_SNDS + 1], a1[LNP_SNDS + 1], b1[LNP_SNDS + 1]; uint32_t e0, w0;
         all_lv(a0);
         show(); k0 = lnp_cur, p0 = lnp_place; e0 = fl_erases, w0 = fl_progs;
         vknob(VP, -7); vknob(VD, -9);
         sknob(SND, 1);                                  /* (QA CT-1: the drums' wheel just turned under the shift: its
                                                          * first detent after it chooses nothing) */
         CHECK(lnp_place == p0, "SHOW, the shift just over: the drums' wheel chose a preset at once");
         knob(SND, 1); p1 = lnp_place; vknob(VP, -2); sknob(SND, -1);
         press(lnp_at(lnp_cur, lnp_spos) ? (BOARD_SMK37 ? B_GLO : B_EDIT) : (BOARD_SMK37 ? B_EDIT : B_GLO)); frames(5);
         CHECK(lnp_cur != k0, "SHOW: the bank did not change");
         k1 = lnp_cur;
         all_lv(b1);
         vknob(VP, -3); vknob(VD, 3);
         CHECK(plv() == b1[lnp_place] - 3 && song.g[G_DRLVL] == clamp(b1[LNP_SNDS] + 3, 0, 127),
               "SHOW, the next bank: the preset %d (was %d), the drums %d (were %d)", plv(), b1[lnp_place], song.g[G_DRLVL],
               b1[LNP_SNDS]);
         lnp_load_now(k0); frames(5);
         all_lv(a1);
         for (i = 0; i <= LNP_SNDS; i++) {
             int32_t w = i == p0 ? a0[i] - 7 : i == p1 ? a0[i] - 2 : i == LNP_SNDS ? a0[i] - 9 : a0[i];
             CHECK(a1[i] == clamp(w, 0, 127), "SHOW, back in the first bank: place %u's level %d, turned to %d (saved %d)",
                   (unsigned)i, a1[i], w, a0[i]);
         }
         lnp_play_place(p1); frames(3);
         CHECK(plv() == a0[p1] - 2, "SHOW, back in the first bank, its second preset chosen: %d, turned to %d", plv(), a0[p1] - 2);
         lnp_load_now(k1); frames(5);
         CHECK(song.g[G_DRLVL] == clamp(b1[LNP_SNDS] + 3, 0, 127), "SHOW, the second bank again: the drums %d, turned to %d",
               song.g[G_DRLVL], b1[LNP_SNDS] + 3);
         CHECK(fl_erases == e0 && fl_progs == w0, "SHOW's volumes over two banks wrote the flash");
         lnp_show_exit(); frames(5);
         all_lv(a1);
         for (i = 0; i <= LNP_SNDS; i++)
             CHECK(a1[i] == b1[i], "Show left in the second bank: place %u's level %d, saved %d", (unsigned)i, a1[i], b1[i]);
         CHECK(!lnp_unsaved(), "Show left after two banks: NOT SAVED");
         lnp_load_now(k0); frames(5);
         all_lv(a1);
         for (i = 0; i <= LNP_SNDS; i++)
             CHECK(a1[i] == a0[i], "Show left, the first bank: place %u's level %d, saved %d", (unsigned)i, a1[i], a0[i]);
         show(); all_lv(a1);
         for (i = 0; i <= LNP_SNDS; i++)
             CHECK(a1[i] == a0[i], "Show again: place %u's level %d, saved %d: nothing of the last Show", (unsigned)i, a1[i], a0[i]));

    /* 1. a layer: both the same steps */
    FORK(uint32_t a = lnp_place_of(0), b = lnp_place_of(1), ta, tb; int32_t la, lb;
         layer_on(a, b);
         CHECK(lnp_place_layer(a) == b, "the layer not made");
         show();
         ta = lnp_place_trk(a), tb = lnp_place_trk(b);
         CHECK(ta < NPART && tb < NPART && ta != tb, "the layer's players: %u %u", (unsigned)ta, (unsigned)tb);
         if (ta < NPART && tb < NPART) {
             la = trk[ta].p[P_LEVEL], lb = trk[tb].p[P_LEVEL];
             vknob(VP, -6);
             CHECK(trk[ta].p[P_LEVEL] == la - 6 && trk[tb].p[P_LEVEL] == lb - 6, "SHOW, a layer, PRESETS -6: %d and %d, were %d and %d",
                   trk[ta].p[P_LEVEL], trk[tb].p[P_LEVEL], la, lb);
             vknob(VP, 2);
             CHECK(trk[ta].p[P_LEVEL] == la - 4 && trk[tb].p[P_LEVEL] == lb - 4, "SHOW, a layer, PRESETS +2: %d and %d",
                   trk[ta].p[P_LEVEL], trk[tb].p[P_LEVEL]);
             {   /* (UX) one of the two at the top: both stop, their difference kept */
                 int32_t i, df = trk[ta].p[P_LEVEL] - trk[tb].p[P_LEVEL], top;
                 for (i = 0; i < 40; i++)
                     vknob(VP, 8);
                 top = trk[ta].p[P_LEVEL] > trk[tb].p[P_LEVEL] ? trk[ta].p[P_LEVEL] : trk[tb].p[P_LEVEL];
                 CHECK(top == 127 && trk[ta].p[P_LEVEL] - trk[tb].p[P_LEVEL] == df, "SHOW, a layer at the top: %d and %d, their difference %d",
                       trk[ta].p[P_LEVEL], trk[tb].p[P_LEVEL], df);
                 for (i = 0; i < 40; i++)
                     vknob(VP, -8);
                 CHECK((trk[ta].p[P_LEVEL] == 0 || trk[tb].p[P_LEVEL] == 0) && trk[ta].p[P_LEVEL] - trk[tb].p[P_LEVEL] == df,
                       "SHOW, a layer at the bottom: %d and %d, their difference %d", trk[ta].p[P_LEVEL], trk[tb].p[P_LEVEL], df);
             }
             lnp_show_exit(); frames(5);
             CHECK(trk[ta].p[P_LEVEL] == la && trk[tb].p[P_LEVEL] == lb, "Show left, a layer: %d and %d, were %d and %d",
                   trk[ta].p[P_LEVEL], trk[tb].p[P_LEVEL], la, lb);
         });

    /* 5. HOME's list open: the value moves and is said */
    FORK(int32_t l0, d0; char m[32];
         show(); l0 = plv(), d0 = song.g[G_DRLVL];
         press(B_HOME); frames(3);
         CHECK(lnp_show_list, "SHOW, HOME: no list");
         ui.msg_t = 0;
         vknob_now(VP, -2);
         snprintf(m, sizeof m, "PRESET VOL %d", (int)((l0 - 2) * 100 / 127));
         CHECK(plv() == l0 - 2 && ui.msg_t && !strcmp(ui.msg, m), "SHOW's list, PRESETS -2: %d, said '%s', not '%s'", plv(),
               ui.msg_t ? ui.msg : "", m);
         fm1_ms += 500; frames(2); ui.msg_t = 0;
         vknob_now(VD, -3);
         snprintf(m, sizeof m, "DRUMS VOL %d", (int)((d0 - 3) * 100 / 127));
         CHECK(song.g[G_DRLVL] == d0 - 3 && ui.msg_t && !strcmp(ui.msg, m), "SHOW's list, ALGORITHM -3: %d, said '%s', not '%s'",
               song.g[G_DRLVL], ui.msg_t ? ui.msg : "", m);
         CHECK(lnp_show_list, "SHOW's list closed by a volume");
         CHECK(strlen("PRESET VOL 100") <= 23u, "the message's length"));

    /* 6. the screen */
    FORK(static uint16_t before[240 * 240]; int32_t l0, d0;
         show(); l0 = plv(), d0 = song.g[G_DRLVL];
         memcpy(before, screen, sizeof before);
         CHECK(!count(82, 150, 103, 119, C_AMB) && !count(180, 240, 176, 195, RED), "SHOW at rest: a VOL shown, nothing turned");
         vknob_now(VP, -9);
         big_is("PRESET VOL", l0 - 9, l0, C_AMB);
         fm1_ms += 1000; frames(2);
         big_is("PRESET VOL (1 s)", l0 - 9, l0, C_AMB);
         rest();
         CHECK(!memcmp(before + 120 * 240, screen + 120 * 240, 55u * 240u * 2u), "1.5 s after: rows 120..174 not as before");
         CHECK(LNP_VOL_SMALL ? count(82, 150, 103, 119, C_AMB) > 30u : !count(82, 150, 103, 119, C_AMB),
               "at rest, the preset turned: VOL on the engine's line (%u px)", count(82, 150, 103, 119, C_AMB));
         CHECK(!count(180, 240, 176, 195, RED), "at rest: the drums' VOL shown, not turned");
         vknob_now(VD, 5);
         big_is("DRUMS VOL", d0 + 5, d0, RED);
         rest();
         CHECK(!memcmp(before + 120 * 240, screen + 120 * 240, 55u * 240u * 2u), "1.5 s after the drums': rows 120..174");
         CHECK(LNP_VOL_SMALL ? count(180, 240, 176, 195, RED) > 30u : !count(180, 240, 176, 195, RED),
               "at rest, the drums turned: VOL on their row (%u px)", count(180, 240, 176, 195, RED));
         vknob(VD, -5); vknob(VP, 9);
         rest();
         /* (from row 14: the battery's drawing, rows 4..12, goes with the time, and SAVE's taps take some) */
         CHECK(!memcmp(before + 14 * 240, screen + 14 * 240, sizeof before - 14u * 240u * 2u),
               "both back at the saved value: the screen not as before"));

    /* 7. rehearsal: the wheels as before */
    FORK(uint32_t p0 = lnp_place; int32_t a0[LNP_SNDS + 1], a1[LNP_SNDS + 1], b0 = song.g[G_BPM];
         all_lv(a0);
         knob(EN_ALGO, 2);
         CHECK(song.g[G_BPM] == b0 + 2, "rehearsal, ALGORITHM: the tempo %d, was %d", song.g[G_BPM], b0);
         knob(EN_SELECT, 1);
         CHECK(lnp_place != p0, "rehearsal, PRESETS: the preset did not change");
         all_lv(a1);
         for (i = 0; i <= LNP_SNDS; i++)
             CHECK(a1[i] == a0[i], "rehearsal: place %u's level %d, was %d", (unsigned)i, a1[i], a0[i]);
         CHECK(!lnp_vol_on(), "rehearsal: the volume's view"));

#if BOARD_SMK37
    /* 8. the SMK: the knob lets go of the fader on that level (A1 the preset's, A2 the drums'); a fader's move: the view */
    FORK(int32_t l0;
         show(); l0 = plv();
         lnp_fcaught = 0xFFu;
         vknob(VP, -2);
         CHECK(lnp_fcaught == 0xFEu, "SHOW, K3: the faders caught %02X, A1 let go alone", lnp_fcaught);
         lnp_fcaught = 0xFFu;
         vknob(VD, -2);
         CHECK(lnp_fcaught == 0xFDu, "SHOW, K4: the faders caught %02X, A2 let go alone", lnp_fcaught);
         rest();
         CHECK(!lnp_vol_on(), "the view still on");
         CHECK(lnp_fader_rel(0, -5) == l0 - 7 && plv() == l0 - 7, "SHOW, the preset's fader: %d", plv());
         CHECK(lnp_vol_on() == 1u && !ui.msg_t, "SHOW, the preset's fader: the view %u, a message %d", (unsigned)lnp_vol_on(),
               ui.msg_t);
         big_is("PRESET VOL (fader)", l0 - 7, l0, C_AMB);
         lnp_show_exit(); frames(5);
         CHECK(plv() == l0, "Show left, a fader and the knob: %d, was %d", plv(), l0));
#endif

#if LNP_VOL_SMALL
    /* 8 (QA S27-01). the engine's line with a layer's name, the count, the volume at 100 and OCT: all of it inside the
     * screen: nothing amber at the edge, and what is amber there is both the volume and OCT (more than either alone) */
    { uint32_t ly;
      for (ly = 0; ly < 2u; ly++)
          FORK(uint32_t a = lnp_place_of(0), b = lnp_place_of(1), v0, v1, o1;
               if (ly) layer_on(a, b);
               show();
               vknob_now(VP, 127);
               rest();
               v0 = count(0, 240, 103, 119, C_AMB);
               song.octave = 1; ui.force = 1; frames(3);
               v1 = count(0, 240, 103, 119, C_AMB);
               CHECK(plv() == 127 && v0 > 15u, "%s: the volume at 100 on the engine's line (%u px)", ly ? "a layer" : "no layer", v0);
               CHECK(v1 > v0 + 15u || v1 > 60u, "%s: OCT beside it (%u px, %u the volume alone)", ly ? "a layer" : "no layer", v1, v0);
               CHECK(!count(237, 240, 103, 119, C_AMB), "%s: nothing at the screen's edge", ly ? "a layer" : "no layer");
               vknob_now(VP, -127); rest();
               o1 = count(0, 240, 103, 119, C_AMB);
               CHECK(o1 > 30u && !count(237, 240, 103, 119, C_AMB), "%s: the volume at 0 and OCT: inside too (%u px)", ly ? "a layer" : "no layer", o1));
    }
#endif

#if BOARD_SMK37
    /* 9 (QA S27-09). the SMK's < > with BUTTON MAP's PAGES: in SHOW they choose the preset, as in 2.6; no level moves */
    FORK(uint32_t p0; int32_t l0;
         lnp_set.rsv[0] = (uint8_t)((lnp_set.rsv[0] & ~(3u << 3)) | 2u << 3);
         show(); p0 = lnp_place, l0 = lv(p0);
         fm1_in.buttons |= 1u << (SMK_BTN_LEFT + 1), fm1_in.pressed |= 1u << (SMK_BTN_LEFT + 1), frames(3);
         fm1_in.buttons &= ~(1u << (SMK_BTN_LEFT + 1)), frames(6);
         CHECK(lnp_place != p0, "SHOW, > with PAGES: another preset (%u, was %u)", (unsigned)lnp_place, (unsigned)p0);
         CHECK(lv(p0) == l0, "SHOW, > with PAGES: the preset's level as it was (%d, was %d)", lv(p0), l0));
#endif

    if (fails)
        printf("lnp_showvol %s: FAIL (%d cases)\n", BOARD_SMK37 ? "smk" : "fm1", fails);
    else
        printf("lnp_showvol %s: ok (SHOW's shift: ALGORITHM the preset's volume, PRESETS the drums', a layer, the list, the screen; "
               "given back leaving Show)\n", BOARD_SMK37 ? "smk" : "fm1");
    return fails != 0;
}
