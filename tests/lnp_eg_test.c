/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7: ENGINE, the pads' mode (lnp_eg.c), every engine's every factory preset, on the editor harness:
 *   1. each pad not dark: a tap changes its light (a selector: lights it), a second gives back every value; the values
 *      in their ranges; a dark pad changes nothing; the log never full
 *   2. rehearsal: not an edit, no red mark; all of them at random, then RESET: the sound as it was; a knob's edit after
 *      a pad stays, and is one
 *   3. another preset, another bank, Show's start and end: given back
 *   4. SAVE held on STAGE: the preset stored as heard (a USER), the bank on it; SAVE with nothing moved: only the bank
 *   5. Show writes nothing; the drums: dark, NO ENGINE
 *   6. away from STAGE and Show the pads are the screen's: a switch a pad, where it is; GROOVE the drums, BANK PRESETS
 *      its presets; the rest dark; the modes do not step */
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
                int sel = p < 8u && ((g->p[p].k == EG_RO && (g->p[p].a >> 4) == (g->p[p].a & 15)) || g->p[p].k == EG_AB || g->p[p].k == EG_LIN);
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
                CHECK(sel ? k2 == 1 : p < 8u && ((g->p[p].k == EG_BIT && (g->p[p].a & EG_KEEP)) || g->p[p].k == EG_TAB) ? 1 : k2 == !k,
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
    /* J-CZ1's lines, one lit at a time and each playing; J-106's ENV inverted: FREQ up with it, FILTER over it and back */
    set_engine_of(t, ENGI_PHASE);
    for (i = 0; i < ENGINES[ENGI_PHASE]->npresets; i++) {
        apply_preset_to(t, i), frames(1);
        for (p = 0; p < 4u; p++) {
            uint32_t q, lit = 0;
            lnp_eg_tap(p);
            for (q = 0; q < 4u; q++)
                lit |= (uint32_t)(lnp_eg_lit(t, lnp_eg_of(t), q) == 1) << q;
            CHECK(lit == 1u << p && (t->p[P_X14] > 0 || (t->p[P_X2] > 0 && !t->p[P_E5])), "J-CZ1 %u: line %u alone lit (%x)", i, p, lit);
        }
        lnp_eg_tap(15);
    }
    set_engine_of(t, ENGI_DCO), apply_preset_to(t, 0), frames(1);
    t->p[P_ED_FLT] = 20, t->p[P_E5] = 40, t->p[P_E6] = 0;
    lnp_eg_tap(5);
    CHECK(t->p[P_ED_FLT] == -20 && t->p[P_E5] == 80, "ENV INV: %d, FREQ %d", t->p[P_ED_FLT], t->p[P_E5]);
    lnp_eg_tap(8);
    CHECK(t->p[P_E5] == 127, "FILTER open over it");
    lnp_eg_tap(8);
    CHECK(t->p[P_E5] == 80, "FILTER back: inverted's (%d)", t->p[P_E5]);
    lnp_eg_tap(5);
    CHECK(t->p[P_ED_FLT] == 20 && t->p[P_E5] == 40 && !lnp_eg.n, "ENV INV off: as it was (%d)", t->p[P_E5]);
    set_engine_of(t, ENGI_SUPERSAW), apply_preset_to(t, 4), frames(1), snap(t);   /* (a preset with more of its own) */
    lnp_eg_tap(10);
    CHECK(t->p[P_ED_FX] <= a[P_ED_FX] - 22, "SAW STAB, VOL ENV off: the level down (%d, was %d)", t->p[P_ED_FX], a[P_ED_FX]);
    lnp_eg_tap(10);
    CHECK(!diff(t) && !lnp_eg.n, "and back");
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
    /* J-FISA's tabs kept: stored, the bank loaded again, a USER preset applied: the same ones */
    {
        uint32_t u;
        home(), frames(2);
        t = &trk[song.sel % NTRK];
        set_engine_of(t, ENGI_FISA), apply_preset_to(t, 3), frames(3);
        lnp_eg_tap(2), lnp_eg_tap(4), frames(1);
        CHECK(t->p[P_E0] == 7 + 22 && lnp_eg_lit(t, lnp_eg_of(t), 1) == 1 && lnp_eg_lit(t, lnp_eg_of(t), 0) == 0,
              "J-FISA: REED and TRUMPET 8, FLUTE 4 (%d)", t->p[P_E0]);
        snap(t);
        lnp_save_held(), frames(2);
        if (ui.arm)
            lnp_save_held(), frames(2);
        t = &trk[song.sel % NTRK], u = user_of(t);
        CHECK(u < UP_SLOTS && !diff(t), "J-FISA's tabs stored (user %u, %u differ)", u, diff(t));
        lnp_load_now(lnp_cur), frames(4);
        t = &trk[song.sel % NTRK];
        CHECK(t->eng_req == ENGI_FISA && t->p[P_E0] == 7 + 22, "the bank again: engine %u, REG %d", t->eng_req, t->p[P_E0]);
        CHECK(track_desc(t, P_E0)->max == 38, "REG's knob reaches them");
        t->p[P_E0] = 3;
        CHECK(track_desc(t, P_E0)->max == 7, "and not from a registration");
        up_load_to(t, u), frames(2);
        CHECK(t->p[P_E0] == 7 + 22, "the USER preset: REG %d", t->p[P_E0]);
    }
    /* 6. the pads by the screen */
    {
        uint8_t c[16][3];
        uint32_t pg, r, sw = 0, lit, rows = 0;
        lnp_stage = 0, ui.home = 0, ui.menu = 0;
        for (e = 0; e < NENGINES; e++) {
            if (ENG_HIDDEN(e) || ENG_LACK(e))
                continue;
            set_engine_of(t, e), song.sel = (uint8_t)(t - trk), frames(1);
            for (pg = 0; pg < NPAGES; pg++) {
                if ((PAGES[pg].scope != SC_TRACK && PAGES[pg].scope != SC_ENGINE) || !page_shown(&PAGES[pg]) || PAGES[pg].graph == GR_LSND)
                    continue;
                ui.page = (uint8_t)pg, ui.force = 1, frames(2);
                if (cur_page() != &PAGES[pg])
                    continue;
                rows++;
                CHECK(lnp_smk_stage == 5u && !lnp_pad_play, "%s page %u: the screen's pads (%u)", ENGINES[e]->name, pg, lnp_smk_stage);
                lnp_pads_rgb(c);
                for (p = 0, lit = 0; p < 16u; p++) {
                    const param_desc_t *d;
                    const lnp_sw_t *w;
                    uint32_t num = LNP_PP_DEG(p);
                    int16_t *v = lnp_psw_at(p, &d, &w), v0;
                    int on;
                    CHECK((c[num][0] != 0) == (v != 0), "%s page %u pad %u: light %u, switch %u", ENGINES[e]->name, pg, p + 1u, c[num][0], v != 0);
                    if (!v)
                        continue;
                    lit++, sw++, v0 = *v, on = lnp_psw_on(v, d, w);
                    CHECK((p & 7u) < 4u, "pads 1-4, 9-12");
                    lnp_psw_tap(p);
                    CHECK(lnp_psw_on(v, d, w) == !on && *v >= d->min && *v <= d->max, "%s page %u pad %u: %d then %d", ENGINES[e]->name, pg, p + 1u, v0, *v);
                    lnp_psw_tap(p);
                    CHECK(*v == v0, "%s page %u pad %u: back", ENGINES[e]->name, pg, p + 1u);
                }
            }
        }
        printf("lnp_eg: %u pages, %u switches on pads\n", rows, sw);
        CHECK(sw > 20u, "switches (%u)", sw);
        for (r = 0; r < NPAGES; r++) {                   /* the drums' pages, BANK PRESETS, GLO */
            uint32_t want = PAGES[r].graph == GR_LGRV ? LNP_PS_DRUM : PAGES[r].graph == GR_LSND ? LNP_PS_LSND : 99u;
            if (want == 99u)
                continue;
            ui.page = (uint8_t)r, ui.force = 1, frames(2);
            CHECK(lnp_pad_scr == want && lnp_smk_stage == (want == LNP_PS_LSND ? 2u : 0u) && lnp_pad_play == (want == LNP_PS_DRUM),
                  "page %u: %u (%u %u %u)", r, want, lnp_pad_scr, lnp_smk_stage, lnp_pad_play);
        }
        i = lnp_smk_play;
        lnp_pads_mode_next();
        CHECK(lnp_smk_play == i, "the modes: STAGE's and Show's");
        home(), frames(2);
        CHECK(lnp_smk_stage == 4u, "back on STAGE: its mode again (%u)", lnp_smk_stage);
    }
    song.sel = TRK_DRUM;
    lnp_eg_tap(8);
    CHECK(!strcmp(ui.msg, "NO ENGINE"), "the drums (%s)", ui.msg);
    printf("lnp_eg: %d failed\n", fails);
    return fails != 0;
}
