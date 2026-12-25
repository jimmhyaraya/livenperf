/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.5 (Jim 2026-12-22: on a preset's pages SELECT did nothing and PRESETS turned them; the table is UX's, the
 * wheels screen by screen): SELECT turns the pages on every screen that has more than one. The real firmware (the
 * editor's harness, the FM-1; -DBOARD_SMK37=1 the SMK-37's panel: K2, K3 and < >), every page of the table shown (each
 * engine's EDIT, the families with a sound and with the drums, the lists, the bank's with MIX, GLO), the drums' four and
 * a user kit's: none is named here, so a page added later is in. On each:
 *   1. SELECT +1 / -1: the next / previous page as the footer counts them (k/n), stopping at the first and the last
 *      (no wrap), nothing edited, the same preset, bank and kit; with one page, nothing
 *   2. PRESETS: a list's rows, GLO's pages (as before); elsewhere nothing moves, and with more than one page it says
 *      "PAGES: SELECT" (the SMK: "PAGES: K2") once a turn
 *   3. the SMK's < >: as SELECT, but in GLO (nothing)
 *   4. the whole level is walked: from page 1, n - 1 steps of SELECT pass every k once
 * and a kit's NAME, PUT IN BANK: none of the two leaves them; STAGE: SELECT the bank, PRESETS the preset */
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
static void arrow(uint32_t r)                            /* < (0), > (1) */
{
    fm1_in.buttons |= 1u << (SMK_BTN_LEFT + r), frames(3), fm1_in.buttons &= ~(1u << (SMK_BTN_LEFT + r)), frames(3);
    fm1_ms += 500, frames(2);
}
#else
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; edges_btn |= 1u << panel.btn[b]; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); }
#define ENC_ADD(e, s) (encs[panel.enc[e]] += (s))
#endif
static void press(uint32_t b) { bdown(b); frames(3); bup(b); frames(3); }
static void knob_now(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(3); }
static void knob(uint32_t e, int32_t s) { knob_now(e, s); fm1_ms += 500; frames(2); }
static int fails;
static uint32_t npg, nsteps;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
                           fails++; } } while (0)
#define FORK(...) do { int st_; fflush(stdout); pid_t p_ = fork(); if (!p_) { fails = 0; __VA_ARGS__; fflush(stdout); \
                       _exit(fails ? 1 : 0); } waitpid(p_, &st_, 0); if (!WIFEXITED(st_) || WEXITSTATUS(st_)) fails++; } while (0)

typedef struct { uint32_t k, n; char t[20]; } pos_t;
static pos_t where(void)                                 /* the footer: k/n and its title, as drawn */
{
    pos_t p;
    memset(&p, 0, sizeof p);
    p.k = page_pos(&p.n);
    strncpy(p.t, cur_page()->title, 9);
    lnp_foot_title(cur_page(), p.t, &p.k, &p.n);
    return p;
}
static uint32_t scr(void)                                /* the screen: the page, MIX, STAGE, the drums' and the kit's */
{
    return (uint32_t)ui.page | (uint32_t)(ui.home != 0) << 8 | (uint32_t)(lnp_stage != 0) << 9 |
           (uint32_t)(on_drum_page() ? drum_page + 1u : 0u) << 10 | (uint32_t)lnp_kin() << 13;
}
static uint32_t sum(uint32_t h, const void *p, uint32_t n) { return st_crc32(p, n) * 31u + h * 16777619u; }
static uint32_t vals(void)                               /* what a wheel must never change: the sounds, kit, bank, place */
{
    uint32_t h = 1, i;
    for (i = 0; i < NTRK; i++)
        h = sum(h, trk[i].p, sizeof trk[i].p), h = h * 31u + trk[i].eng_req, h = h * 31u + trk[i].preset;
    h = sum(h, song.g, sizeof song.g), h = sum(h, drum_tune, sizeof drum_tune), h = sum(h, drum_dec, sizeof drum_dec);
    return h * 31u + lnp_cur * 7u + lnp_spos * 3u + song.sel;
}
static int is_glo(void) { return !ui.home && !on_drum_page() && cur_fam() == FAM_GLO; }
static const char *what;
static void row_back(uint32_t s0, int d) { (void)s0; knob(EN_SELECT, -d); }

static void check_here(void)                             /* this screen */
{
    uint32_t s0 = scr(), v0 = vals(), q;
    pos_t p = where(), r;
    int lists = lnp_on_lists(), glo = is_glo(), d;
    npg++;
    CHECK(p.k >= 1u && p.k <= p.n, "%s: the footer's %s %u/%u", what, p.t, p.k, p.n);
    for (d = -1; d <= 1; d += 2) {
        uint32_t to = d < 0 ? (p.k > 1u ? p.k - 1u : 1u) : (p.k < p.n ? p.k + 1u : p.n);
        for (q = 0; q < (BOARD_SMK37 && !glo ? 2u : 1u); q++) {
#if BOARD_SMK37
            if (q)
                arrow(d > 0);
            else
#endif
                knob(EN_PRESET, d);
            r = where();
            nsteps++;
            CHECK(r.k == to && r.n == p.n && !lnp_stage, "%s, %s %u/%u: %s %+d -> %s %u/%u, not %u", what, p.t, p.k, p.n,
                  q ? "< >" : "SELECT", d, r.t, r.k, r.n, to);
            CHECK((scr() != s0) == (to != p.k), "%s, %s %u/%u: %s %+d, the screen %x -> %x", what, p.t, p.k, p.n,
                  q ? "< >" : "SELECT", d, s0, scr());
            if (to != p.k)
                knob(EN_PRESET, -d);
            CHECK(scr() == s0 && (lists || vals() == v0), "%s, %s %u/%u: SELECT %+d and back: %s", what, p.t, p.k, p.n, d,
                  scr() != s0 ? "another screen" : "something edited");
            if (scr() != s0)
                return;
        }
        ui.msg_t = 0, ui.msg[0] = 0;
        fm1_ms += 1000, frames(1);
        knob_now(EN_SELECT, d);
        r = where();
        if (glo) {
            CHECK(r.k == to && vals() == v0, "%s, GLO %u/%u: PRESETS %+d -> %u, not %u", what, p.k, p.n, d, r.k, to);
            if (to != p.k)
                knob(EN_SELECT, -d);
        } else {
            const char *m = BOARD_SMK37 ? "PAGES: K2" : "PAGES: SELECT";
            CHECK(scr() == s0, "%s, %s %u/%u: PRESETS %+d changes the page (%s %u/%u)", what, p.t, p.k, p.n, d, r.t, r.k, r.n);
            if (scr() != s0)
                return;
            if (lists) {
                CHECK(!ui.msg_t || strcmp(ui.msg, m), "%s, %s: PRESETS walks the rows, no notice", what, p.t);
                row_back(s0, d);
            } else {
                CHECK(vals() == v0, "%s, %s %u/%u: PRESETS %+d edits something", what, p.t, p.k, p.n, d);
                CHECK((ui.msg_t && !strcmp(ui.msg, m)) == (p.n > 1u), "%s, %s %u/%u: PRESETS says \"%s\" (%s)", what, p.t,
                      p.k, p.n, m, ui.msg_t ? ui.msg : "");
                ui.msg_t = 0;
                fm1_ms += 100, knob_now(EN_SELECT, d);
                CHECK(!ui.msg_t && scr() == s0 && vals() == v0, "%s, %s: the same turn: said once (%s)", what, p.t, ui.msg);
            }
        }
        fm1_ms += 1000, frames(2);
    }
}
static void walk_level(void)                             /* from this level's first page to its last, SELECT alone */
{
    pos_t p, r;
    uint32_t i, seen[24], j;
    for (i = 0; i < 24u && where().k > 1u; i++)
        knob(EN_PRESET, -1);
    p = where();
    CHECK(p.k == 1u, "%s: back to page 1 with SELECT (%s %u/%u)", what, p.t, p.k, p.n);
    for (i = 0; i < p.n && i < 24u; i++) {
        r = where();
        CHECK(r.k == i + 1u && r.n == p.n, "%s: page %u of %u by SELECT is %s %u/%u", what, i + 1u, p.n, r.t, r.k, r.n);
        seen[i] = scr();
        for (j = 0; j < i; j++)
            CHECK(seen[j] != seen[i], "%s: page %u is page %u again", what, i + 1u, j + 1u);
        knob(EN_PRESET, 1);
    }
    CHECK(where().k == p.n, "%s: it stops at the last (%u/%u)", what, where().k, p.n);
}

int main(void)
{
    uint32_t i, e, n;
    static char nm[64];
    what = nm;
    harness_init();
    frames(30);
    lnp_gd = 0;
    song.playing = 0;
    for (i = 1; lnp_set.n < 3u && i < 4u; i++)
        if (!lnp_used(i))
            lnp_put(i, 1), lnp_set_add(i);
    lnp_set_save();
    if (lnp_cur == LNP_NONE)
        lnp_load_now(lnp_set.slot[0]);
    frames(5);
    lnp_stage = 1, ui.home = 0, frames(4), ui.msg_t = 0;

    /* every page of the table shown, with the sound chosen and with the drums */
    for (e = 0; e < 2u; e++)
        for (i = 0; i < NPAGES; i++) {
            FORK(uint32_t t = TRK_DRUM;
                 if (e) { track_select(t); frames(3); }
                 if (PAGES[i].scope == SC_SONG || PAGES[i].scope == SC_DRUM || PAGES[i].fam == FAM_TRK || !page_shown(&PAGES[i])) _exit(0);
                 lnp_open_idx(i); frames(4); ui.msg_t = 0;
                 snprintf(nm, sizeof nm, "%s%s (%u)", e ? "the drums, " : "", PAGES[i].title, i);
                 check_here();
                 walk_level());
        }
    /* EDIT, each engine's */
    n = 0;
    for (e = 0; e < NENGINES; e++) {
        if (e == ENGI_DIGITAL || e == ENGI_TRIO || e == ENGI_GRAIN || ENG_HIDDEN(e))   /* (retired: another loads) */
            continue;
        n++;
        FORK(host_preset(TSEL, e, 0); frames(6);
             open_family(FAM_EDIT); frames(4); ui.msg_t = 0;
             snprintf(nm, sizeof nm, "EDIT, %s", ENGINES[e]->name);
             CHECK(TSEL->eng_req == e, "%s: the engine loaded (%u)", nm, TSEL->eng_req);
             uint32_t m = where().n;
             walk_level();
             for (uint32_t k = m; k; k--) { check_here(); if (k > 1u) knob(EN_PRESET, -1); });
    }
    CHECK(n >= 20u, "the engines tried (%u)", n);
    /* the bank's last, MIX; the drums' four; a user kit's; a NAME alone */
    FORK(strcpy(nm, "MIX"); lnp_open_graph(GR_LSONG); frames(3); go_home(); frames(4); ui.msg_t = 0;
         CHECK(!strcmp(where().t, "MIX") && where().k == 5u && where().n == 5u, "MIX 5/5 (%s %u/%u)", where().t, where().k, where().n);
         check_here(); walk_level());
    for (i = 0; i < 4u; i++)
        FORK(snprintf(nm, sizeof nm, "the drums' %u", i + 1u); lnp_drums_open(i); frames(4); ui.msg_t = 0;
             CHECK(where().k == i + 1u && where().n == 4u, "%s: %s %u/%u", nm, where().t, where().k, where().n);
             uint32_t kit = drum_kit();
             check_here(); walk_level();
             CHECK(drum_kit() == kit, "%s: the same kit (%u, %u)", nm, drum_kit(), kit));
    FORK(strcpy(nm, "a user's kit"); lnp_drums_open(2); frames(4);
         TDRUM->p[P_E0] = (int16_t)(DRUM_SAMPLED + 1u); frames(3);
         press(B_SAVE); press(B_SAVE); frames(260); ui.msg_t = 0;
         CHECK(lnp_kin() == LNP_KP_SOUND && where().n == 2u, "in the kit, SOUND 1/2 (%u, %u)", lnp_kin(), where().n);
         check_here(); knob(EN_PRESET, 1);
         CHECK(lnp_kin() == LNP_KP_MORE, "MORE 2/2"); check_here(); walk_level();
         lnp_kpg = LNP_KP_NAME; frames(3); ui.msg_t = 0;
         CHECK(lnp_kin() == LNP_KP_NAME && !where().n, "NAME, no number");
         uint32_t s0 = scr();
         knob(EN_PRESET, 1); knob(EN_PRESET, -2); CHECK(scr() == s0, "NAME: SELECT nothing");
         knob_now(EN_SELECT, 1); CHECK(scr() == s0 && !ui.msg_t, "NAME: PRESETS nothing, no notice (%s)", ui.msg));
    /* (the Auditor's) a detent of SELECT with a button's hold pending: dropped, KIT's kit never its */
    FORK(lnp_drums_open(2); frames(4); int16_t kit = TDRUM->p[P_E0];
         enc_hold = 0; ui.hold_kind = 1; ENC_ADD(EN_PRESET, 1); lnp_lvl_wheel(); drum_screen_input(0, 0, 0);
         CHECK(TDRUM->p[P_E0] == kit, "KIT, a hold pending, SELECT: the kit %d -> %d", kit, TDRUM->p[P_E0]));
    /* PUT IN BANK's places */
    FORK(lnp_open_graph(GR_BROWSE); frames(3); knob(EN_K1, 3); press(B_SAVE);
         CHECK(lnp_pon_on(), "PUT IN BANK (%s)", ui.msg);
         uint32_t s0 = scr();
         knob(EN_PRESET, 1); knob(EN_PRESET, -2);
         CHECK(lnp_pon_on() && scr() == s0, "PUT IN BANK: SELECT does not leave it"));
    CHECK(lnp_stage && lnp_lists_pages_role() == EN_SELECT, "STAGE, the SMK's < > as PAGES: a preset, not a bank");
    /* STAGE as before: SELECT the bank, PRESETS the preset */
    FORK(uint32_t b0 = lnp_cur, k0 = lnp_place, v0 = vals(); fm1_ms += 1000;
         knob(EN_SELECT, 1); CHECK(lnp_stage && lnp_cur == b0 && (lnp_place != k0 || vals() != v0), "STAGE: PRESETS the preset (%u, was %u)", lnp_place, k0);
         fm1_ms += 1000; knob(EN_PRESET, lnp_at(lnp_cur, lnp_spos) > 0 ? -1 : 1);
         CHECK(lnp_stage && lnp_cur != b0, "STAGE: SELECT the bank (%u)", lnp_cur));
    printf(fails ? "FAILED: %d\n" : "PASS: SELECT turns the pages on every screen, PRESETS none (GLO apart)\n", fails);
    return fails != 0;
}
