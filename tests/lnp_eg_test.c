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
 *      its presets; the rest dark; the modes do not step
 *   7. Show: the next part, another bank and back, a fader and a pad on one value in either order; the web editor's
 *      writes under the pads; a SAMPLE set not installed
 *   8. a tap under a chord: no step in the wave (QA PE-1) */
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
                    const synsw_t *x;
                    int16_t *v = lnp_psw_at(p, &d, &w, &x), v0;
                    if (x) {                             /* (J-PRO's, over several values: tapped it turns, again it is back) */
                        const char *old;
                        int was = lnp_vp_v(x, -1, &old), mid;
                        lnp_psw_tap(p), mid = lnp_vp_v(x, -1, &old), lnp_psw_tap(p);
                        CHECK(c[num][0] != 0, "%s: its pad is lit", x->lab);
                        if (e == ENGI_PHASE && x - ENGINES[e]->sw->sw >= CZ_S_L1 - P_SW0 && x - ENGINES[e]->sw->sw <= CZ_S_L11 - P_SW0) {
                            CHECK(mid == 1 && lnp_vp_v(x, -1, &old) == 1, "LINE SELECT %s: on, and stays: one of four", x->lab);
                            lit++, sw++;
                            continue;
                        }
                        CHECK(mid == !was && lnp_vp_v(x, -1, &old) == was, "%s: the pad's switch %s turns and comes back", ENGINES[e]->name, x->lab);
                        lit++, sw++;
                        continue;
                    }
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
    /* 7. what else moves the sound under the pads (QA a4f6cc9b): the part changed and another bank, both in Show; a fader
     * and a pad on one value, in either order; the web editor's own write; a SAMPLE set not installed */
    {
        uint32_t o, c0, c1, q;
        home(), lnp_load_now(lnp_cur), frames(3);
        c0 = lnp_cur, c1 = c0 ? 0u : 1u;
        if (!lnp_used(c1))
            CHECK(!lnp_put(c1, 1), "a second bank");
        lnp_play_place(lnp_place_of(1)), frames(3);
        lnp_play_place(lnp_place_of(0)), frames(3);
        t = &trk[song.sel % NTRK], snap(t);
        lnp_scn[1] = lnp_scn[0];
        for (o = 0; o < 4u; o++) {
            lnp_show_enter(), lnp_smk_play = 4, frames(3);
            CHECK(!diff(t), "7.%u: Show starts as stored", o);
            e0 = fl_erases, p0 = fl_progs;
            if (o == 0) {                                /* the part */
                for (p = 0; p < 13u; p++) lnp_eg_tap(p);
                CHECK(lnp_eg_on(), "Show: moved");
                lnp_scene_apply(1, 0), frames(3);
                CHECK(lnp_scene == 1u && !lnp_eg_on() && !diff(&trk[song.sel % NTRK]), "Show, the next part: as stored (%u, %u differ)", lnp_scene, diff(&trk[song.sel % NTRK]));
                lnp_scene_apply(0, 0), frames(3);
            } else if (o == 1u) {                        /* another bank and back */
                for (p = 0; p < 13u; p++) lnp_eg_tap(p);
                lnp_load_now(c1), frames(4);
                CHECK(lnp_cur == c1 && !lnp_eg_on(), "Show, another bank: nothing kept");
                lnp_load_now(c0), frames(4);
                lnp_play_place(lnp_place_of(0)), frames(3);
                t = &trk[song.sel % NTRK];
                CHECK(!diff(t), "Show, the bank again: as stored (%u differ)", diff(t));
            } else {                                     /* ENG-01: SUS by a fader and by VOL ENV */
                int16_t *v = &t->p[P_SUS];
                if (o == 3u)
                    lnp_eg_tap(EG_VENV), frames(1);
                lnp_fsv_keep(v), *v = 33, frames(1);
                if (o == 2u)
                    lnp_eg_tap(EG_VENV), frames(1);
            }
            CHECK(fl_erases == e0 && fl_progs == p0, "7.%u: Show writes nothing", o);
            lnp_show_exit(), frames(3);
            t = &trk[song.sel % NTRK];
            CHECK(!diff(t) && !lnp_eg_on() && !lnp_unsaved(), "7.%u: Show left: as before (%u differ, unsaved %d)", o, diff(t), lnp_unsaved());
        }
        home(), frames(2);
        for (e = 0; e < NENGINES; e++) {                 /* the editor writes a value the pads hold, or another sound */
            if (ENG_HIDDEN(e) || ENG_LACK(e))
                continue;
            set_engine_of(t, e), apply_preset_to(t, 0), frames(1), snap(t);
            for (p = 0; p < 13u; p++) lnp_eg_tap(p);
            for (q = 0; q < lnp_eg.n && lnp_eg.m[q].id != P_REL; q++)
                ;
            t->p[P_REL] = 77, t->p[P_PAN] = 9, frames(1);
            lnp_eg_tap(15);
            CHECK(t->p[P_REL] == 77 && t->p[P_PAN] == 9, "%s: the editor's values stay after RESET (%d %d)", ENGINES[e]->name, t->p[P_REL], t->p[P_PAN]);
            t->p[P_REL] = a[P_REL], t->p[P_PAN] = a[P_PAN];
            CHECK(!diff(t), "%s: and the rest as it was (%u differ)", ENGINES[e]->name, diff(t));
            for (p = 0; p < 13u; p++) lnp_eg_tap(p);
            apply_preset_to(t, 1u % ENGINES[e]->npresets), snap(t), frames(2);
            CHECK(ENGINES[e]->npresets < 2u || (!lnp_eg_on() && !diff(t)), "%s: another sound under the pads: that one (%u differ)", ENGINES[e]->name, diff(t));
            lnp_eg_tap(15);
        }
        set_engine_of(t, ENGI_SAMPLE), apply_preset_to(t, 0), frames(1);   /* ENG-03 */
        for (q = 0; q < SMP_NALL; q++) {
            t->p[P_E0] = (int16_t)q, snap(t);
            for (p = 0; p < 15u; p++) {
                lnp_eg_tap(p);
                CHECK(t->p[P_E0] == (int16_t)q, "SAMPLE pad %u: its SET stays (%u, %d)", p + 1u, q, t->p[P_E0]);
            }
            lnp_eg_tap(15);
            CHECK(!diff(t), "SAMPLE set %u, RESET: as it was (%u differ)", q, diff(t));
        }
    }
    /* 8. (QA PE-1) a tap under a chord: the value at once for every reader, the wave without a step: the fourth
     * difference of the output over the 50 ms from it, against the sound's own at rest, before, on and back */
    {
        static const struct { uint8_t eng; const char *pre; uint8_t pad; } C[] = {
            {ENGI_PHASE, "RESO SWEEP", 9}, {ENGI_ACID, "ACID DEEP", 2}, {ENGI_ACID, "TECHNO BAS", 2}, {ENGI_LADDER, "WHISTLE", 8},
            {ENGI_LA, "VOX PAD", 8}, {ENGI_ANALOG, "SUB BASS", 8}, {ENGI_DCO, "PALE AIR", 5}, {ENGI_PHYS, "STEEL GTR", 11}};
        static int32_t out[2 * CTL];
        const uint32_t S = 44100u / CTL;
        uint32_t q, b, k, y, w;
        for (q = 0; q < NELEM(C); q++) {
            int64_t d[2][5] = {{0}}, x, top[5] = {0}, rest;   /* rest, the tap, on, the tap back, back */
            for (pi = 0; pi < ENGINES[C[q].eng]->npresets && strcmp(ENGINES[C[q].eng]->presets[pi].name, C[q].pre); pi++)
                ;
            CHECK(pi < ENGINES[C[q].eng]->npresets, "%s: a preset", C[q].pre);
            home(), set_engine_of(t, C[q].eng), apply_preset_to(t, pi), frames(2), snap(t);
            for (b = 0; b < 4u; b++) input_on(t, 48 + (int)b * 5, 100);
            for (b = 0; b < S * 3u / 2u; b++) {
                if (b == S * 3u / 4u || b == S * 21u / 20u)
                    lnp_eg_tap(C[q].pad);
                if (b == S * 3u / 4u)
                    CHECK(diff(t) && pad_gl.n, "%s: at once in t->p, the render on its way", C[q].pre);
                w = b < S / 2u ? 9u : b < S * 3u / 4u ? 0u : b < S * 4u / 5u ? 1u : b < S * 21u / 20u ? 2u : b < S * 11u / 10u ? 3u : 4u;
                mix_block(out, CTL);
                for (k = 0; k < 2u * CTL; k++) {
                    int64_t *z = d[k & 1u];
                    for (y = 4; y; y--) z[y] = z[y - 1u];
                    z[0] = out[k], x = z[0] - 4 * z[1] + 6 * z[2] - 4 * z[3] + z[4], x = x < 0 ? -x : x;
                    if (w < 5u && x > top[w])
                        top[w] = x;
                }
            }
            rest = top[0] > top[2] ? top[0] : top[2], rest = top[4] > rest ? top[4] : rest;
            printf("lnp_eg: %s pad %u: %d and %d, at rest %d\n", C[q].pre, C[q].pad + 1u, (int)top[1], (int)top[3], (int)rest);
            CHECK(!pad_gl.n && !diff(t), "%s: there, and back as it was (%u left)", C[q].pre, pad_gl.n);
            CHECK((top[1] > top[3] ? top[1] : top[3]) <= rest * 3 + 600, "%s pad %u: a step in the wave", C[q].pre, C[q].pad + 1u);
            for (b = 0; b < 4u; b++) input_off(t, 48 + (int)b * 5);
            for (b = 0; b < S * 2u; b++) mix_block(out, CTL);
        }
    }
    song.sel = TRK_DRUM;
    lnp_eg_tap(8);
    CHECK(!strcmp(ui.msg, "NO ENGINE"), "the drums (%s)", ui.msg);
    printf("lnp_eg: %d failed\n", fails);
    return fails != 0;
}
