/* LIVEnPERF 2.7 (Jim 2026-12-25, UX definicion-de-controles-lnp): the wheels' logic.
 *   1 editing a preset, its pages are one sequence (EDIT ENV LFO FX ARP SEL) by either wheel, stopping at the ends; a
 *     button opens its group's first page
 *   2 the drums: GROOVE GRID KIT DRUM, then their pages of FX, and back
 *   3 GLO: the two wheels its pages, the fourth nothing
 *   4 SHOW: the banks' wheel says the bank, then changes it; the presets' wheel the preset; the fourth the tempo; SAVE
 *     the shift for one action (the drums' and the preset's volume), over by itself
 *   5 the fourth wheel off STAGE: the intensity of what is seen, its first detent only shown
 *   6 a knob turned with SAVE down: no save
 *   8 a panel of several screens: K2 (and the SMK's < >) a screen a detent, K3 a row; GROOVE's FX the drums'; a kit of
 *     the user's SOUND MORE NAME
 *   7 the footer's first row while editing: the groups of pages, this one lit; LAYER: K4 the chosen preset's volume
 * The FM-1's roles: EN_PRESET the banks' wheel (K2), EN_SELECT the presets' (K3), EN_ALGO the fourth (K4).
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o lnp_wheels_test tests/lnp_wheels_test.c -lm */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "editor_host.c"
#define K2 EN_PRESET
#define K3 EN_SELECT
#define K4 EN_ALGO
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define FORK(...) do { int st_ = 0; pid_t p_; fflush(stdout); if (!(p_ = fork())) { __VA_ARGS__; fflush(stdout); \
                       _exit(fails ? 1 : 0); } waitpid(p_, &st_, 0); fails += st_ != 0; } while (0)
#if BOARD_SMK37                                         /* (the SMK-37's panel: K2, K3, K4 the same roles) */
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_smk_poll(); lnp_poll(); } }
static void down(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; fm1_in.pressed |= 1u << panel.btn[b]; fm1_press_ms = fm1_ms; }
static void up(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); fm1_in.released |= 1u << panel.btn[b]; }
#define ENC_ADD(e, s) (fm1_in.enc_steps[panel.enc[e]] = (int16_t)(fm1_in.enc_steps[panel.enc[e]] + (s)))
#else
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static void down(uint32_t b) { uint32_t i = panel.btn[b]; fm1_in.buttons |= 1u << i, edges_btn |= 1u << i; }
static void up(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); }
#define ENC_ADD(e, s) (encs[panel.enc[e]] += (s))
#endif
static void press(uint32_t b) { down(b); frames(3); up(b); frames(3); }
static void knob(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(3); fm1_ms += 500; frames(1); }
static void rest(uint32_t ms) { fm1_ms += ms; frames(2); }
static int diff(const track_t *a, const track_t *b)
{
    int c = 0;
    uint32_t i;
    for (i = 0; i < sizeof a->p / sizeof a->p[0]; i++)
        c += a->p[i] != b->p[i];
    return c;
}
static void boot(void)
{
    harness_init(); frames(10); lnp_put(1, 1); lnp_put(2, 1);
    lnp_set.slot[lnp_set.n++] = 1; lnp_set.slot[lnp_set.n++] = 2; lnp_set_touch(); lnp_set_save(); frames(5);
    lnp_stage = 1; ui.force = 1; frames(5); ui.msg_t = 0; lnp_gd = 0; lnp_step(1); frames(10); ui.msg_t = 0;
}
static int seq_at(uint32_t fam)
{
    static const uint8_t F[6] = {FAM_EDIT, FAM_ENV, FAM_LFO, FAM_FX, FAM_ARP, FAM_SCL};
    int i;
    for (i = 0; i < 6; i++)
        if (F[i] == fam)
            return i;
    return -1;
}
static void t_sequence(uint32_t wheel, const char *nm)
{
    uint8_t seen[256] = {0};
    uint32_t i, n = 0, want = 0, first, fams = 0;
    int at = 0;
    press(B_EDIT);
    frames(300);
    first = ui.page;
    for (i = 0; i < NELEM(PAGES); i++)
        want += seq_at(PAGES[i].fam) >= 0 && PAGES[i].scope != SC_SONG && PAGES[i].scope != SC_DRUM &&
                PAGES[i].scope != SC_STEP && page_shown(&PAGES[i]) &&
                !(wheel == K2 && lnp_panel_row(&PAGES[i]) > 0 && (lnp_panel_row(&PAGES[i]) & 1));   /* (K2: a screen a
                                                          * detent, a panel's two rows one screen; K3 every row) */
    for (i = 0; i < 80u; i++) {
        uint32_t p = ui.page;
        int a = seq_at(cur_page()->fam);
        CHECK(a >= at, "%s: page '%s' after a later group's", nm, cur_page()->title);
        CHECK(!seen[p], "%s: page '%s' twice", nm, cur_page()->title);
        CHECK(wheel != K2 || lnp_panel_row(cur_page()) < 0 || !(lnp_panel_row(cur_page()) & 1), "%s: on a screen's second row (%d)",
              nm, lnp_panel_row(cur_page()));
        at = a, seen[p] = 1, n++, fams |= 1u << a;
        knob(wheel, 1);
        if (ui.page == p)
            break;
    }
    CHECK(n == want && fams == 0x3Fu, "%s: %u pages walked of %u, groups %#x", nm, n, want, fams);
    CHECK(cur_page()->fam == FAM_SCL, "%s: the last page is '%s'", nm, cur_page()->title);
    for (i = 0; i < 80u; i++)
        knob(wheel, -1);
    CHECK(ui.page == first, "%s: back, not on the first page", nm);
    knob(wheel, -1);
    CHECK(ui.page == first && !lnp_stage, "%s: it does not stop at the first page", nm);
}
static void t_buttons(void)
{
    static const uint8_t B[6] = {B_EDIT, B_ENV, B_LFO, B_FX, B_ARP, B_SCL};
    uint32_t f, p0;
    for (f = 0; f < 6u; f++) {
        press(B[f]);
        frames(20);
        p0 = ui.page;
        knob(K2, 1);
        press(B_HOME);
        frames(20);
        press(B[f]);
        frames(20);
        CHECK(ui.page == p0, "button %u: not its group's first page", f);
    }
}
static void t_drums(uint32_t wheel, const char *nm)
{
    uint32_t i, fx = 0, p;
    press(B_SEQ);
    frames(300);
    CHECK(cur_page()->graph == GR_LGRV, "%s: SEQ not on GROOVE", nm);
    for (i = 1; i <= 3u; i++) {
        knob(wheel, 1);
        CHECK(on_drum_page() && lnp_drum_sib_at() == i, "%s: the drums' page %u", nm, i);
    }
    for (i = 0; i < 12u; i++) {
        p = ui.page;
        knob(wheel, 1);
        if (ui.page == p && !on_drum_page())
            break;
        CHECK(!on_drum_page() && cur_page()->fam == FAM_FX && is_drum(TSEL) && page_for_drum(cur_page()),
              "%s: after DRUM, '%s' (drums %d)", nm, cur_page()->title, is_drum(TSEL));
        fx++;
    }
    CHECK(fx >= 4u, "%s: %u of the drums' pages of FX", nm, fx);
    for (i = 0; i < fx; i++)
        knob(wheel, -1);
    CHECK(on_drum_page() && lnp_drum_sib_at() == 3u, "%s: back from the drums' FX, not on DRUM", nm);
    for (i = 0; i < 6u; i++)
        knob(wheel, -1);
    CHECK(cur_page()->graph == GR_LGRV && !on_drum_page(), "%s: back, not on GROOVE", nm);
}
static void t_glo(void)
{
    int16_t g[sizeof song.g / sizeof song.g[0]];
    uint32_t p;
    press(B_GLO);
    frames(300);
    p = ui.page;
    memcpy(g, song.g, sizeof g);
    knob(K4, 1), knob(K4, 2), knob(K4, -1);
    CHECK(ui.page == p && !memcmp(g, song.g, sizeof g), "GLO: the fourth wheel did something");
    knob(K2, 1);
    CHECK(ui.page != p && cur_page()->fam == FAM_GLO, "GLO: the banks' wheel not its pages");
    p = ui.page;
    knob(K3, 1);
    CHECK(ui.page != p && cur_page()->fam == FAM_GLO, "GLO: the presets' wheel not its pages");
}
static int32_t vol(uint32_t dr) { int32_t sv; return lnp_vol_get(dr, &sv); }
static void t_show(void)
{
    uint32_t b0, pl;
    int32_t d0, v0;
    int16_t bpm;
    lnp_show = 1;
    frames(5);
    ui.msg_t = 0;
    b0 = lnp_cur;
    knob(K2, 1);
    CHECK(lnp_cur == b0 && ui.msg_t && !strncmp(ui.msg, "BANK ", 5), "SHOW: the bank's first detent: '%s'", ui.msg);
    knob(K2, 1);
    frames(30);
    CHECK(lnp_cur != b0, "SHOW: the bank's second detent did not change it");
    pl = lnp_place;
    knob(K3, 1);
    CHECK(lnp_place != pl, "SHOW: the presets' wheel");
    bpm = song.g[G_BPM];
    knob(K4, 1);
    CHECK(song.g[G_BPM] == bpm + 1, "SHOW: the fourth wheel is not the tempo");
    bpm = song.g[G_BPM], d0 = vol(1), v0 = vol(0), pl = lnp_place;
    ui.msg_t = 0;
    press(B_SAVE);
    CHECK(lnp_shf_on() && ui.msg_t && !strncmp(ui.msg, "DRUMS ", 6), "SHOW: SAVE, the shift: '%s'", ui.msg);
    knob(K3, 2);
    CHECK(vol(1) > d0 && vol(0) == v0 && lnp_place == pl, "SHOW, shift: K3 is not the drums' volume");
    knob(K4, -2);
    CHECK(vol(0) < v0 && song.g[G_BPM] == bpm, "SHOW, shift: K4 is not the preset's volume");
    CHECK(lnp_shf_on(), "SHOW, shift: over while turning");
    rest(2100);
    CHECK(!lnp_shf_on(), "SHOW, shift: on 2 s after the last detent");
    knob(K4, 1);
    CHECK(song.g[G_BPM] == bpm, "SHOW: just after the shift K4's first detent moved the tempo");
    knob(K4, 1);
    CHECK(song.g[G_BPM] == bpm + 1, "SHOW: K4's second detent");
    press(B_SAVE);
    rest(2500);
    CHECK(lnp_shf_on(), "SHOW, shift: over before 3 s");
    rest(700);
    CHECK(!lnp_shf_on(), "SHOW, shift: on after 3 s with nothing turned");
    press(B_SAVE);
    knob(EN_K1, 1);
    CHECK(!lnp_shf_on(), "SHOW, shift: on after another knob");
    press(B_SAVE);
    press(B_SAVE);
    CHECK(!lnp_shf_on(), "SHOW, shift: SAVE again does not end it");
    d0 = vol(1);
    down(B_SAVE);
    frames(3);
    rest(3500);
    knob(K3, 1);
    CHECK(vol(1) > d0, "SHOW: SAVE held and K3 turned is not the drums' volume");
    up(B_SAVE);
    frames(3);
    CHECK(d0 >= 0, "SHOW: no volume");
    lnp_show_exit();
    frames(5);
    CHECK(!lnp_shf_on(), "the shift out of Show");
}
static void k4_one(const char *nm, uint32_t id, int32_t dir)   /* on the page shown: the first detent, then the next */
{
    track_t a = *TSEL;
    int16_t g = song.g[G_DRLVL];
    ui.msg_t = 0;
    rest(2500);
    knob(K4, dir);
    CHECK(!diff(&a, TSEL) && song.g[G_DRLVL] == g, "K4 on %s: the first detent moved something", nm);
    CHECK(ui.msg_t, "K4 on %s: the first detent says nothing", nm);
    knob(K4, dir);
    if (id == LNP_K4_DRUMS)
        CHECK(song.g[G_DRLVL] == g + dir, "K4 on %s: not the drums' volume", nm);
    else
        CHECK(diff(&a, TSEL) == 1 && TSEL->p[id] == a.p[id] + dir, "K4 on %s: value %u %d -> %d, %d changed", nm,
              (unsigned)id, a.p[id], TSEL->p[id], diff(&a, TSEL));
}
static void goto_page(uint32_t btn, const char *title)
{
    uint32_t i;
    press(btn);
    for (i = 0; i < 12u && strcmp(cur_page()->title, title); i++)
        knob(K2, 1);
    CHECK(!strcmp(cur_page()->title, title), "no page '%s'", title);
}
static void t_k4(void)
{
    uint32_t e, i;
    TSEL->p[P_LEVEL] = 90, TSEL->p[P_ED_FLT] = 10, TSEL->p[P_SLDEPTH] = 60, TSEL->p[P_IMIX] = 60;
    goto_page(B_ENV, "ENV"), k4_one("ENV", P_LEVEL, 1);
    goto_page(B_ENV, "ENV DEST"), k4_one("ENV DEST", P_ED_FLT, -1);
    goto_page(B_LFO, "LFO"), k4_one("LFO, no target", P_LD_PIT, 1);
    press(B_HOME);
    TSEL->p[P_LD_PIT] = 3, TSEL->p[P_LD_FLT] = -20;
    goto_page(B_LFO, "LFO DEST"), k4_one("LFO DEST, the filter's the highest", P_LD_FLT, 1);
    goto_page(B_FX, "FX"), k4_one("FX SENDS", P_LEVEL, -1);
    goto_page(B_FX, "SLICER"), k4_one("SLICER", P_SLDEPTH, 1);
    goto_page(B_FX, "INSERT"), k4_one("INSERT", P_IMIX, 1);
    goto_page(B_FX, "DLY"), k4_one("DELAY", P_DLY, 1);
    goto_page(B_FX, "REV/CHO"), k4_one("REVERB", P_REV, 1);
    goto_page(B_SCL, "SEL"), k4_one("SEL", P_LEVEL, 1);
    goto_page(B_EDIT, "VINTAGE"), k4_one("VINTAGE", P_VINT, 1);
    press(B_SEQ), frames(300), k4_one("GROOVE", LNP_K4_DRUMS, 1);
    knob(K2, 2), k4_one("KIT", LNP_K4_DRUMS, -1);
    press(B_HOME), frames(20);
    for (i = 0; i < NELEM(LNP_K4_ROW); i++) {            /* the table: a value its engine has, on a row it has */
        const uint8_t *r = LNP_K4_ROW[i];
        e = r[0];
        CHECK(e < NENGINES && !ENG_HIDDEN(e), "the table's line %u: engine %u", i, e);
        TSEL->eng_req = (uint8_t)e;
        CHECK(r[2] == LNP_K4_LFO || lnp_k4_has(r[2]), "the table's line %u: %s has no value %u", i, ENGINES[e]->name, r[2]);
        CHECK(ENGINES[e]->panel ? r[1] * 4u < ENGINES[e]->panel->n : r[1] < 2u, "the table's line %u: %s has no row %u", i,
              ENGINES[e]->name, r[1]);
    }
}
static void t_k4_row(void)                               /* the first sound's engine, its first row of EDIT */
{
    uint32_t e = TSEL->eng_req % NENGINES, i, id = P_LEVEL;
    press(B_EDIT);
    frames(300);
    for (i = 0; i < NELEM(LNP_K4_ROW); i++)
        if (LNP_K4_ROW[i][0] == e && !LNP_K4_ROW[i][1])
            id = LNP_K4_ROW[i][2];
    CHECK(lnp_panel_row(cur_page()) == 0, "EDIT: not on the first row");
    if (id != LNP_K4_LFO)
        k4_one("EDIT's first row", id, id == P_LEVEL ? -1 : 1);
}
/* 7 the footer's first row: the groups, this page's lit (amber), further right group by group; the drums' two */
static int strip_x(void)                                 /* the lit box's left edge, -1: none */
{
    int32_t x, y, n, best = -1;
    ui.msg_t = 0, ui.force = 1, frames(2);
    for (x = 0; x < 240 && best < 0; x++) {
        for (y = 203, n = 0; y < 216; y++)
            n += screen[y * 240 + x] == C_AMB || screen[y * 240 + x] == swap16(C_AMB);
        if (n >= 12)
            best = x;
    }
    return best;
}
static void t_strip(void)
{
    static const uint8_t B[6] = {B_EDIT, B_ENV, B_LFO, B_FX, B_ARP, B_SCL};
    static const char *const N[6] = {"EDIT", "ENV", "LFO", "FX", "ARP", "SEL"};
    int32_t i, x, last = -1, d0, d1;
    for (i = 0; i < 6; i++) {
        press(B[i]), frames(3);
        x = strip_x();
        CHECK(x > last, "%s: its group lit at x %d, the one before at %d", N[i], x, last);
        CHECK(lnp_foot_groups(cur_page()), "%s: no row of groups", N[i]);
        last = x;
    }
    press(B_EDIT), frames(3), x = strip_x();
    knob(K2, 1);
    if (cur_page()->fam == FAM_EDIT)
        CHECK(strip_x() == x, "EDIT's second page: the same group lit");
    press(B_GLO), frames(3);
    CHECK(!lnp_foot_groups(cur_page()), "GLO: a row of groups");
    press(B_HOME), frames(3);
    lnp_open_graph(GR_LSND), frames(3);
    CHECK(!lnp_foot_groups(cur_page()), "BANK PRESETS: a row of groups");
    lnp_stage = 1, ui.home = 0, frames(3);
    press(B_SEQ), frames(300);
    d0 = strip_x();
    CHECK(d0 >= 0 && lnp_foot_groups(cur_page()), "the drums' pages: their group lit (%d)", d0);
    knob(K2, 1), knob(K2, 1), knob(K2, 1), knob(K2, 1);
    CHECK(lnp_drum_fx(), "the drums' FX not reached");
    d1 = strip_x();
    CHECK(d1 > d0, "the drums' FX: the second group lit (%d, the first %d)", d1, d0);
}
static void t_layer(void)                                /* LAYER: the chosen preset's volume */
{
    lnp_open_graph(GR_LSCNL), frames(3);
    CHECK(cur_page()->graph == GR_LSCNL, "no LAYER page");
    TSEL->p[P_LEVEL] = 90;
    k4_one("LAYER", P_LEVEL, -1);
}
/* 8 a panel of several screens (J-8): K2 a screen, to its first row, back to the one before's first; K3 a row; the
 * SMK's < > as K2 */
static void t_screens(void)
{
    int r;
    host_preset(TSEL, ENGI_JU8, 0), frames(6);
    press(B_EDIT), frames(20);
    CHECK(lnp_panel_row(cur_page()) == 0, "J-8, EDIT: row %d", lnp_panel_row(cur_page()));
    knob(K3, 1);
    CHECK(lnp_panel_row(cur_page()) == 1, "J-8, K3 +1: row %d, not 1", lnp_panel_row(cur_page()));
    knob(K2, 1);
    CHECK(lnp_panel_row(cur_page()) == 2, "J-8, K2 +1 from row 1: row %d, not 2 (the next screen's first)", lnp_panel_row(cur_page()));
    knob(K3, 1);
    knob(K2, -1);
    CHECK(lnp_panel_row(cur_page()) == 0, "J-8, K2 -1 from row 3: row %d, not 0 (the screen before's first)", lnp_panel_row(cur_page()));
    knob(K2, 1), knob(K2, 1);
    r = lnp_panel_row(cur_page());
    CHECK(r == 4, "J-8, K2 +1 twice: row %d, not 4", r);
    knob(K3, -1);
    CHECK(lnp_panel_row(cur_page()) == 3, "J-8, K3 -1: row %d, not 3", lnp_panel_row(cur_page()));
#if BOARD_SMK37
    fm1_in.buttons |= 1u << (SMK_BTN_LEFT + 1), fm1_in.pressed |= 1u << (SMK_BTN_LEFT + 1), frames(3);
    fm1_in.buttons &= ~(1u << (SMK_BTN_LEFT + 1)), frames(6);
    CHECK(lnp_panel_row(cur_page()) == 4, "J-8, > from row 3: row %d, not 4 (as K2)", lnp_panel_row(cur_page()));
#endif
}
/* 9 GROOVE: FX is the drums' too (the button its group's shortcut); a kit of the user's: SOUND MORE NAME, 3/3 */
static void t_groove_fx(void)
{
    track_t a;
    uint32_t sel = song.sel;
    press(B_SEQ), frames(300);
    CHECK(cur_page()->graph == GR_LGRV, "SEQ: not GROOVE");
    press(B_FX), frames(20);
    CHECK(lnp_drum_fx() && is_drum(TSEL), "FX on GROOVE: not the drums' FX (page '%s', track %u)", cur_page()->title, song.sel);
    a = trk[sel];
    knob(EN_K1, 3);
    CHECK(!diff(&a, &trk[sel]), "FX on GROOVE, KNOB 1: the preset moved");
    press(B_HOME), frames(30);
    press(B_HOME), frames(30);
    press(B_EDIT), frames(30);
    CHECK(!is_drum(TSEL) || on_drum_page(), "after the drums' FX, EDIT: the drum track's pages as a preset's");
}
static void t_kit_name(void)
{
    char ti[20];
    uint32_t k, n;
    lnp_drums_open(2), frames(4);
    TDRUM->p[P_E0] = (int16_t)(DRUM_SAMPLED + 1u), frames(3);
    press(B_SAVE), press(B_SAVE), frames(260), ui.msg_t = 0;
    CHECK(lnp_kin() == LNP_KP_SOUND, "not in the kit (%d)", lnp_kin());
    knob(K2, 1), knob(K2, 1);
    lnp_foot_title(cur_page(), ti, &k, &n);
    CHECK(lnp_kin() == LNP_KP_NAME && k == 3u && n == 3u, "the kit, K2 twice: page %d, %s %u/%u, not NAME 3/3", lnp_kin(), ti, k, n);
    knob(K2, 1);
    CHECK(lnp_kin() == LNP_KP_NAME, "NAME, K2 +1: left it");
    knob(K3, -1);
    CHECK(lnp_kin() == LNP_KP_MORE, "NAME, K3 -1: not MORE (%d)", lnp_kin());
    knob(K2, -1);
    CHECK(lnp_kin() == LNP_KP_SOUND, "MORE, K2 -1: not SOUND (%d)", lnp_kin());
}
/* 10 the shift's line: both volumes as they are after each turn, up while the shift is on, gone with it */
static void t_shift_line(void)
{
    char m[32];
    lnp_show_enter(), frames(4), rest(3000), ui.msg_t = 0;
    press(B_SAVE);
    CHECK(ui.msg_t && !strncmp(ui.msg, "DRUMS ", 6), "SAVE in Show: '%s'", ui.msg_t ? ui.msg : "");
    knob(K3, -9);
    snprintf(m, sizeof m, "DRUMS %d  PRESET %d", song.g[G_DRLVL] * 100 / 127, TSEL->p[P_LEVEL] * 100 / 127);
    CHECK(ui.msg_t && !strcmp(ui.msg, m), "the shift, K3 -9: the line '%s', not '%s'", ui.msg_t ? ui.msg : "", m);
    knob(K4, -11);
    snprintf(m, sizeof m, "DRUMS %d  PRESET %d", song.g[G_DRLVL] * 100 / 127, TSEL->p[P_LEVEL] * 100 / 127);
    CHECK(ui.msg_t && !strcmp(ui.msg, m), "the shift, K4 -11: the line '%s', not '%s'", ui.msg_t ? ui.msg : "", m);
    {
        uint32_t i, on = 0, bad = 0;
        for (i = 0; i < 400u && lnp_shf_on(); i++) {     /* (frame by frame, far longer than a message lasts) */
            frames(1);
            if (lnp_shf_on())
                on++, bad += !(ui.msg_t && !strcmp(ui.msg, m));
        }
        CHECK(on > 20u && !bad, "the shift on for %u frames: its line away in %u of them", on, bad);
        frames(2);
        CHECK(i < 400u && !(ui.msg_t && !strncmp(ui.msg, "DRUMS ", 6)), "the shift over: its line still up");
    }
    press(B_SAVE), knob(K3, 1);                          /* (UX: another notice that starts as its line is not the shift's) */
    ui_message("DRUMS MUTED");
    {
        uint32_t t0 = ui.msg_t;
        frames(4);
        CHECK(lnp_shf_on() && ui.msg_t && ui.msg_t < t0 && !strcmp(ui.msg, "DRUMS MUTED"),
              "the shift on, DRUMS MUTED said: held up as its line (%u of %u, '%s')", (unsigned)ui.msg_t, (unsigned)t0, ui.msg);
        ui_message("DRUMS ON");
        lnp_shf_off();
        CHECK(ui.msg_t && !strcmp(ui.msg, "DRUMS ON"), "the shift over: DRUMS ON taken down with it");
    }
}
static void t_shift_after(void)                          /* (QA CT-1) */
{
    uint32_t pl, i;
    int16_t d0;
    lnp_show_enter(), frames(4), rest(3000), ui.msg_t = 0;
    pl = lnp_place;
    press(B_SAVE), knob(K3, -3);
    for (i = 0; i < 600u && lnp_shf_on(); i++)           /* the shift's turn runs out */
        frames(1);
    CHECK(!lnp_shf_on(), "the shift does not end");
    d0 = song.g[G_DRLVL];
    knob(K3, 1);
    CHECK(lnp_place == pl && song.g[G_DRLVL] == d0, "the shift just over, K3 +1: the preset changed (%u, was %u)",
          (unsigned)lnp_place, (unsigned)pl);
    knob(K3, 1);
    CHECK(lnp_place != pl, "K3's second detent: the preset");
    knob(K3, -1), rest(3000);
    pl = lnp_place;
    press(B_SAVE), knob(K3, -2);                         /* SAVE, K3, SAVE, K3: the shift off (UX), the preset stays */
    d0 = song.g[G_DRLVL];
    press(B_SAVE);
    CHECK(!lnp_shf_on(), "SAVE again: the shift still on");
    knob(K3, 1);
    CHECK(lnp_place == pl && song.g[G_DRLVL] == d0, "SAVE K3 SAVE K3: the preset %u (%u), the drums %d (%d)",
          (unsigned)lnp_place, (unsigned)pl, song.g[G_DRLVL], d0);
    press(B_SAVE), knob(K4, -2), press(B_SAVE);          /* the preset's volume turned, not the drums': K3 at once */
    knob(K3, 1);
    CHECK(lnp_place != pl, "SAVE K4 SAVE K3: the preset not chosen");
    knob(K3, -1), rest(3000);
    press(B_SAVE);
    CHECK(lnp_shf_on(), "SAVE: the shift");
    press(B_SAVE);
    CHECK(!lnp_shf_on(), "SAVE twice with nothing turned: off");
    rest(3000), pl = lnp_place;
    knob(K3, 1);
    CHECK(lnp_place != pl, "a shift with nothing turned, long over: K3 the preset at once");
}
static void t_lfo_again(void)                            /* (QA CT-2) */
{
    TSEL->p[P_LD_PIT] = 3, TSEL->p[P_LD_FLT] = -20;
    goto_page(B_LFO, "LFO DEST"), k4_one("LFO DEST, the filter's", P_LD_FLT, 1);
    press(B_HOME), frames(20);
    TSEL->p[P_LD_PIT] = 40;                              /* the pitch's the highest now; K4 not turned anywhere else */
    rest(2500);
    goto_page(B_LFO, "LFO DEST"), k4_one("LFO DEST come back to, the pitch's the highest", P_LD_PIT, 1);
    TSEL->p[P_LD_FLT] = 60;                              /* still turning: the one picked stays */
    {
        int16_t f = TSEL->p[P_LD_FLT], q = TSEL->p[P_LD_PIT];
        knob(K4, 1);
        CHECK(TSEL->p[P_LD_PIT] == q + 1 && TSEL->p[P_LD_FLT] == f, "K4 kept turning: its target changed under it");
    }
}
static void t_mix(void)                                  /* (QA, f775bb36's review: MIX, reached by the wheel from the bank's page) */
{
    uint32_t i, r, n;
    int32_t pan;
    press(B_HOME), frames(20);
    lnp_stage = 0;
    for (i = 0; i < NPAGES && PAGES[i].graph != GR_LSONG; i++)
        ;
    ui.page = (uint8_t)i, ui.force = 1, frames(5);
    for (i = 0; i < 9u && !ui.home && cur_page()->scope != SC_TRK; i++)
        knob(K2, 1), frames(3);
    CHECK(ui.home || cur_page()->scope == SC_TRK, "no MIX from the bank's page ('%s')", cur_page()->title);
    for (r = 0; r < 4u; r++) {
        int32_t v[LNP_SNDS + 1];
        uint32_t ch = 0, pl = lnp_place, was = 0;
        int16_t bpm = song.g[G_BPM];
        rest(2500);
        for (n = 0; n <= LNP_SNDS; n++)
            v[n] = (int32_t)lnp_mix_val(n, &pan);
        knob(K4, -5), frames(3);
        for (n = 0; n <= LNP_SNDS; n++)
            if ((int32_t)lnp_mix_val(n, &pan) != v[n])
                ch++, was = n;
        CHECK(ch == 1u && (int32_t)lnp_mix_val(was, &pan) == v[was] - 5 && song.g[G_BPM] == bpm && lnp_place == pl,
              "MIX, row %u, K4 -5: %u levels changed (%d, was %d), tempo %d (%d), preset %u (%u)", r, ch,
              (int)lnp_mix_val(was, &pan), (int)v[was], song.g[G_BPM], bpm, (unsigned)lnp_place, (unsigned)pl);
        knob(EN_K1, 1), frames(3);
    }
}
static void t_save(void)
{
    char said[48] = "";
    uint32_t t;
    int16_t bpm = song.g[G_BPM];
    track_t a;
    press(B_EDIT), frames(20), knob(EN_K1, 2), press(B_HOME), frames(20);
    CHECK(lnp_stage, "not on STAGE");
    a = *TSEL;
    ui.msg_t = 0;
    down(B_SAVE);
    frames(3);
    for (t = 0; t < 1500u; t += 50u) {
        fm1_ms += 50u;
        if (t == 300u)
            ENC_ADD(K4, 1);
        frames(1);
        if (ui.msg_t)
            strcpy(said, ui.msg);
    }
    up(B_SAVE);
    frames(3);
    CHECK(!strcmp(said, "SAVE CANCELLED"), "SAVE held and a knob turned: '%s'", said);
    CHECK(song.g[G_BPM] == bpm && !diff(&a, TSEL), "SAVE held: the knob turned moved something");
    said[0] = 0, ui.msg_t = 0;
    down(B_SAVE);
    frames(3);
    for (t = 0; t < 1500u; t += 50u) {
        fm1_ms += 50u;
        frames(1);
        if (ui.msg_t)
            strcpy(said, ui.msg);
    }
    up(B_SAVE);
    frames(3);
    CHECK(strcmp(said, "SAVE CANCELLED") && said[0], "SAVE held alone: '%s'", said);
}
int main(void)
{
    boot();
    FORK(t_sequence(K2, "the banks' wheel"));
    FORK(t_sequence(K3, "the presets' wheel"));
    FORK(t_buttons());
    FORK(t_drums(K2, "the banks' wheel"));
    FORK(t_drums(K3, "the presets' wheel"));
    FORK(t_glo());
    FORK(t_show());
    FORK(t_k4());
    FORK(t_k4_row());
    FORK(t_strip());
    FORK(t_layer());
    FORK(t_screens());
    FORK(t_groove_fx());
    FORK(t_kit_name());
    FORK(t_shift_line());
    FORK(t_shift_after());
    FORK(t_lfo_again());
    FORK(t_mix());
    FORK(t_save());
    printf("the wheels: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
