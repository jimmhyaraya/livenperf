/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7: ENGINE, the pads' mode (lnp_eg.c), every engine's every factory preset, on the editor harness:
 *   1. each pad not dark: a tap changes its light (a selector: lights it), a second gives back every value; the values
 *      in their ranges; a dark pad changes nothing; the log never full
 *   2. rehearsal: not an edit, no red mark; all of them at random, then RESET: the sound as it was; a knob's edit after
 *      a pad stays, and is one
 *   3. another preset, another bank, Show's start and end: given back
 *   4. SAVE held on STAGE: the preset stored as heard (a USER), the bank on it; SAVE with nothing moved: only the bank
 *   5. Show writes nothing; the drums: dark, NO ENGINE */
#if !(defined(BOARD_SMK37) && BOARD_SMK37)
#define LNP_PADS 1
#define LNP_FADERS 1
#endif
#define LNP_ATUN 1
#include "editor_host.c"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { if (fails++ < 40) { printf("lnp_eg: FAIL " __VA_ARGS__); printf("\n"); } } } while (0)
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_pads_poll(); lnp_poll(); } }
static uint32_t rn(uint32_t n) { static uint32_t s = 7; s = s * 1664525u + 1013904223u; return (s >> 16) % n; }
static int16_t a[P_NALL];
static uint32_t diff(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < P_NALL; i++)
        if (!fm6_view(t, i) && t->p[i] != a[i])
            n++;
    return n;
}
static void snap(const track_t *t) { memcpy(a, t->p, sizeof a); }
static void home(void) { lnp_show = 0, lnp_stage = 1, ui.menu = 0, ui.home = 1, lnp_smk_play = 4; }
int main(void)
{
    uint32_t e, pi, p, i, n = 0, dark = 0, most = 0, e0, p0;
    track_t *t;
    harness_init();
    frames(3);
    home();
    lnp_play_place(lnp_place_of(0));
    frames(3);
    t = &trk[song.sel % NTRK];
    CHECK(lnp_smk_stage == 4u && !is_drum(t), "ENGINE's pads on STAGE (%u)", lnp_smk_stage);
    for (e = 0; e < NENGINES; e++) {
        const lnp_egt_t *g;
        if (ENG_HIDDEN(e) || ENG_LACK(e))
            continue;
        set_engine_of(t, e), frames(1);
        g = lnp_eg_of(t);
        CHECK(g && lnp_eg_of(t) == g, "%s: a row", ENGINES[e]->name);
        if (!g)
            continue;
        for (pi = 0; pi < ENGINES[e]->npresets; pi++) {
            const char *nm = ENGINES[e]->presets[pi].name;
            apply_preset_to(t, pi), frames(1);
            g = lnp_eg_of(t);                            /* (J-B3's combo ones are J-FISA's) */
            snap(t);
            CHECK(!lnp_eg_on() && !lnp_snd_edited(song.sel), "%s %s: as stored", ENGINES[e]->name, nm);
            for (p = 0; p < 15u; p++) {
                int k = lnp_eg_lit(t, g, p), k2;
                int sel = p < 8u && ((g->p[p].k == EG_RO && (g->p[p].a >> 4) == (g->p[p].a & 15)) || g->p[p].k == EG_AB);
                lnp_eg_tap(p);
                k2 = lnp_eg_lit(t, g, p);
                n++;
                if (k < 0) {
                    dark++;
                    CHECK(!diff(t) && k2 < 0, "%s %s pad %u: dark, nothing", ENGINES[e]->name, nm, p + 1u);
                    continue;
                }
                for (i = 0; i < P_NALL; i++) {
                    const param_desc_t *d = track_desc(t, i);
                    CHECK(!d || t->p[i] == a[i] || (t->p[i] >= d->min && t->p[i] <= d->max), "%s %s pad %u: p[%u] %d out",
                          ENGINES[e]->name, nm, p + 1u, i, t->p[i]);
                }
                CHECK(sel ? k2 == 1 : p < 8u && g->p[p].k == EG_BIT && (g->p[p].a & EG_KEEP) ? 1 : k2 == !k,
                      "%s %s pad %u: %d then %d (value %d)", ENGINES[e]->name, nm, p + 1u, k, k2,
                      p < 8u ? t->p[g->p[p].id] : 0);
                frames(1);
                CHECK(!lnp_snd_edited(song.sel), "%s %s pad %u: not an edit", ENGINES[e]->name, nm, p + 1u);
                if (sel || k2 == k)
                    lnp_eg_tap(15);
                else
                    lnp_eg_tap(p);
                CHECK(!diff(t) && !lnp_eg.n, "%s %s pad %u again: as it was (%u differ, %u kept)", ENGINES[e]->name, nm, p + 1u,
                      diff(t), lnp_eg.n);
                lnp_eg_tap(15);
            }
            for (i = 0; i < 60u; i++) {
                lnp_eg_tap(rn(15));
                most = lnp_eg.n > most ? lnp_eg.n : most;
            }
            for (p = 8; p < 13u; p++)
                if (lnp_eg_lit(t, g, p) == 1)
                    lnp_eg_tap(p);
            most = lnp_eg.n > most ? lnp_eg.n : most;
            CHECK(!lnp_snd_edited(song.sel), "%s %s: every pad: not an edit", ENGINES[e]->name, nm);
            lnp_eg_tap(15);
            CHECK(!diff(t) && !lnp_eg_on(), "%s %s: RESET: %u differ", ENGINES[e]->name, nm, diff(t));
        }
    }
    printf("lnp_eg: %u taps (%u dark), at most %u of %u values kept\n", n, dark, most, EG_LOG);
    CHECK(most < EG_LOG, "the log full");
    /* a knob after a pad: that value the knob's, an edit; RESET leaves it */
    set_engine_of(t, ENGI_DCO), apply_preset_to(t, 0), frames(2);
    snap(t);
    lnp_eg_tap(8), lnp_eg_tap(10), frames(1);
    t->p[P_E5] = 60, frames(1);
    CHECK(lnp_snd_edited(song.sel), "a knob over FILTER: an edit");
    lnp_eg_tap(15);
    CHECK(t->p[P_E5] == 60 && t->p[P_SUS] == a[P_SUS], "RESET: the knob's value stays (%d)", t->p[P_E5]);
    apply_preset_to(t, 0), lnp_load_now(lnp_cur), frames(2);   /* (the edits gone) */
    /* another preset, another bank */
    lnp_tsnd[0] = lnp_tsnd[1] = lnp_tsnd[2] = LNP_NONE;
    lnp_play_place(lnp_place_of(0)), frames(2);
    t = &trk[song.sel % NTRK];
    snap(t);
    for (p = 0; p < 13u; p++) lnp_eg_tap(p);
    CHECK(lnp_eg_on(), "moved");
    lnp_play_place(lnp_place_of(1)), frames(2);
    CHECK(!lnp_eg_on(), "another preset: nothing kept");
    lnp_play_place(lnp_place_of(0)), frames(2);
    t = &trk[song.sel % NTRK];
    CHECK(!diff(t), "back on it: as stored (%u differ)", diff(t));
    /* Show: starts and ends as stored, writes nothing */
    for (p = 0; p < 13u; p++) lnp_eg_tap(p);
    fm1_ms += 400, frames(2);
    CHECK(lnp_eg_on() && !lnp_unsaved() && !lnp_any_snd_edited() && !lnp_dirty(), "rehearsal: no red mark, nothing unsaved (%d %d %d %d)", lnp_eg_on(), lnp_unsaved(), lnp_any_snd_edited(), lnp_dirty());
    lnp_show_enter(), frames(3);
    t = &trk[song.sel % NTRK];
    CHECK(lnp_show && !lnp_eg_on() && !diff(t), "Show starts as stored (%u differ)", diff(t));
    e0 = fl_erases, p0 = fl_progs;
    lnp_smk_play = 4, frames(1);
    for (p = 0; p < 13u; p++) lnp_eg_tap(p);
    frames(4);
    CHECK(lnp_eg_on() && fl_erases == e0 && fl_progs == p0, "Show: moved, nothing written (%u %u)", fl_erases - e0, fl_progs - p0);
    lnp_show_exit(), frames(3);
    t = &trk[song.sel % NTRK];
    CHECK(!lnp_eg_on() && !diff(t), "Show left: as before (%u differ)", diff(t));
    /* SAVE held on STAGE */
    home(), frames(2);
    e0 = fl_progs;
    lnp_eg_tap(10), lnp_eg_tap(11), frames(1);
    snap(t);
    p = t->user;
    lnp_save_held(), frames(2);
    if (ui.arm)
        lnp_save_held(), frames(2);
    t = &trk[song.sel % NTRK];
    CHECK(!lnp_eg_on() && !lnp_snd_edited(song.sel) && user_of(t) < UP_SLOTS && !diff(t) && fl_progs != e0,
          "SAVE held: stored as heard (user %u -> %u, %u differ, %s)", p, t->user, diff(t), ui.msg);
    { int16_t v[P_NALL]; uint32_t d = 0;
      CHECK(lnp_snd_vals(song.sel, v), "its USER");
      for (i = 0; i < P_NALL; i++) d += !param_kept(i) && !lnp_song_prm(i) && v[i] != a[i];
      CHECK(!d, "the USER's values as heard (%u differ)", d); }
    lnp_eg_tap(15);
    CHECK(!diff(t), "RESET after it: nothing");
    i = t->user;
    lnp_save_held(), frames(2);
    CHECK(t->user == i && strstr(ui.msg, "BANK SAVED"), "SAVE held, nothing moved: the bank (%s)", ui.msg);
    song.sel = TRK_DRUM;
    lnp_eg_tap(8);
    CHECK(!strcmp(ui.msg, "NO ENGINE"), "the drums (%s)", ui.msg);
    printf("lnp_eg: %d failed\n", fails);
    return fails != 0;
}
