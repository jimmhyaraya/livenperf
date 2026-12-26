/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.5 (Jim 2026-12-22: on a preset's pages SELECT did nothing and PRESETS turned them; the table is UX's, the
 * wheels screen by screen): SELECT turns the pages on every screen that has more than one. The real firmware (the
 * editor's harness, the FM-1; -DBOARD_SMK37=1 the SMK-37's panel: K2, K3 and < >), every page of the table shown (each
 * engine's EDIT, the families with a sound and with the drums, the lists, the bank's with MIX, GLO), the drums' four and
 * a user kit's: none is named here, so a page added later is in. On each:
 *   1. SELECT +1 / -1: the next / previous page as the footer counts them (k/n), stopping at the first and the last
 *      (no wrap), nothing edited, the same preset, bank and kit; with one page, nothing. (2.7, Jim 2026-12-25, UX
 *      definicion-de-controles 4) a preset's pages and the drums' are one sequence: past a group's last page comes the
 *      next group's first, and it stops at the sequence's ends
 *   2. PRESETS: a list's rows; elsewhere the pages, as SELECT (2.7; 2.5 to 2.6.2 it only said "PAGES: SELECT")
 *   3. the SMK's < >: as SELECT, but in GLO (nothing)
 *   4. the whole level is walked: from its first page SELECT passes every page once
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
    lnp_panel_count(cur_page(), p.t, &p.k, &p.n);           /* (2.7: a panel's two rows one screen, as the footer says it) */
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

/* (2.7, Jim 2026-12-25, UX definicion-de-controles 4) a preset's pages (EDIT ENV LFO FX ARP SEL) and the drums' (GROOVE
 * GRID KIT DRUM, their FX; a kit's) are one sequence: past a group's last page comes the next group's first */
static int seq_here(void)
{
    return !lnp_on_lists() && !is_glo() && !ui.home && !lnp_stage &&
           (on_drum_page() || lnp_kin() || cur_page()->graph == GR_LGRV || lnp_seq_fam(cur_page()->fam));
}
static void turn(uint32_t w, int d)                      /* 0 SELECT, 1 PRESETS, 2 the SMK's < > */
{
#if BOARD_SMK37
    if (w == 2u) { arrow(d > 0); return; }
#endif
    knob(w ? EN_SELECT : EN_PRESET, d);
}
static void check_here(void)                             /* this screen */
{
    static const char *const WN[3] = {"SELECT", "PRESETS", "< >"};
    uint32_t s0 = scr(), v0 = vals(), q;
    pos_t p = where(), r;
    int lists = lnp_on_lists(), glo = is_glo(), seq = seq_here(), d;
    int row0 = !ui.home && !lists && !glo ? lnp_panel_row(cur_page()) : -1;
    npg++;
    CHECK(p.k >= 1u && p.k <= p.n, "%s: the footer's %s %u/%u", what, p.t, p.k, p.n);
    for (d = -1; d <= 1; d += 2) {
        int in = d < 0 ? p.k > 1u : p.k < p.n;
        for (q = 0; q < (BOARD_SMK37 && !glo ? 3u : 2u); q++) {
            if (q == 1u && lists)
                continue;                                /* (PRESETS on a list: its rows, below) */
            turn(q, d);
            r = where();
            nsteps++;
            if (row0 >= 0 && q == 1u && lnp_panel_row(cur_page()) == row0 + d)
                CHECK(r.k == (uint32_t)(row0 + d) / 2u + 1u && r.n == p.n, "%s, row %d: PRESETS %+d: %s %u/%u", what, row0, d,
                      r.t, r.k, r.n);                    /* (PRESETS: a row a detent; its screen's number) */
            else if (row0 > 0 && (row0 & 1) && q != 1u && d < 0 && !in && lnp_panel_row(cur_page()) == row0 - 1) {
                knob(EN_SELECT, 1);                      /* (the first screen's second row, SELECT back: its first row) */
                CHECK(scr() == s0 && vals() == v0, "%s, row %d: %s -1 to the first row, PRESETS +1: not back", what, row0, WN[q]);
                if (scr() != s0)
                    return;
                continue;
            } else if (in)
                CHECK(r.k == p.k + (uint32_t)d && r.n == p.n && !lnp_stage, "%s, %s %u/%u: %s %+d -> %s %u/%u", what, p.t,
                      p.k, p.n, WN[q], d, r.t, r.k, r.n);
            else if (!seq)
                CHECK(scr() == s0, "%s, %s %u/%u: %s %+d at the end: another screen (%s %u/%u)", what, p.t, p.k, p.n, WN[q],
                      d, r.t, r.k, r.n);
            else
                CHECK(scr() == s0 || (!lnp_stage && (d > 0 ? r.k == 1u : r.k == r.n || !r.n)),
                      "%s, %s %u/%u: %s %+d past the group: %s %u/%u, not its %s page", what, p.t, p.k, p.n, WN[q], d, r.t,
                      r.k, r.n, d > 0 ? "first" : "last");
            if (scr() != s0)
                turn(q, -d);
            if (scr() != s0 && q != 1u && row0 > 0 && lnp_panel_row(cur_page()) == row0 - 1)
                knob(EN_SELECT, 1);                      /* (SELECT comes back to the screen's first row: the second by PRESETS) */
            CHECK(scr() == s0 && (lists || vals() == v0), "%s, %s %u/%u: %s %+d and back: %s", what, p.t, p.k, p.n, WN[q], d,
                  scr() != s0 ? "another screen" : "something edited");
            if (scr() != s0)
                return;
        }
        ui.msg_t = 0, ui.msg[0] = 0;
        fm1_ms += 1000, frames(1);
        if (lists) {                                     /* PRESETS: the list's rows, no page, no notice */
            knob_now(EN_SELECT, d);
            r = where();
            CHECK(scr() == s0, "%s, %s %u/%u: PRESETS %+d changes the page (%s %u/%u)", what, p.t, p.k, p.n, d, r.t, r.k, r.n);
            if (scr() != s0)
                return;
            CHECK(!ui.msg_t || strncmp(ui.msg, "PAGES:", 6), "%s, %s: PRESETS walks the rows, no notice", what, p.t);
            row_back(s0, d);
        }
        fm1_ms += 1000, frames(2);
    }
}
static void walk_level(void)                             /* from the first page to the last, SELECT alone */
{
    pos_t p, r, q;
    uint32_t i, seen[64], j, s1;
    int seq = seq_here();
    for (i = 0; i < 64u; i++) {
        s1 = scr();
        knob(EN_PRESET, -1);
        if (scr() == s1)
            break;
    }
    p = where();
    CHECK(p.k == 1u && i < 64u, "%s: back to page 1 with SELECT (%s %u/%u)", what, p.t, p.k, p.n);
    for (i = 0, q = p; i < 64u; i++) {
        r = where();
        if (i)
            CHECK((r.k == q.k + 1u && r.n == q.n) || (seq && q.k >= q.n && (r.k == 1u || !r.n)),
                  "%s: after %s %u/%u comes %s %u/%u", what, q.t, q.k, q.n, r.t, r.k, r.n);
        seen[i] = scr();
        for (j = 0; j < i; j++)
            CHECK(seen[j] != seen[i], "%s: page %u is page %u again", what, i + 1u, j + 1u);
        q = r;
        knob(EN_PRESET, 1);
        if (scr() == seen[i])
            break;
    }
    CHECK(i < 64u && (where().k == where().n || !where().n) && (seq || i + 1u == p.n), "%s: it stops at the last (%s %u/%u, %u pages)",
          what, where().t, where().k, where().n, i + 1u);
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
             open_family(FAM_EDIT); frames(4);
             for (uint32_t k = 1; k <= m; k++) { check_here(); if (k < m) knob(EN_PRESET, 1); });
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
         /* (2.7, Jim 2026-12-25, UX: NAME in the sequence, 3/3; 2.5: alone, reached by SAVE only) */
         CHECK(lnp_kin() == LNP_KP_SOUND && where().n == 3u, "in the kit, SOUND 1/3 (%u, %u)", lnp_kin(), where().n);
         check_here(); knob(EN_PRESET, 1);
         CHECK(lnp_kin() == LNP_KP_MORE, "MORE 2/3"); check_here(); walk_level();
         CHECK(lnp_kin() == LNP_KP_NAME && where().k == 3u && where().n == 3u, "NAME 3/3 the last (%u, %u/%u)", lnp_kin(),
               where().k, where().n);
         uint32_t s0 = scr();
         knob(EN_PRESET, 1); CHECK(scr() == s0, "NAME: SELECT +1 stays");
         knob_now(EN_SELECT, 1); CHECK(scr() == s0, "NAME: PRESETS +1 stays");
         knob(EN_PRESET, -1); CHECK(lnp_kin() == LNP_KP_MORE, "NAME: SELECT -1: MORE (%u)", lnp_kin()));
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
    printf(fails ? "FAILED: %d\n" : "PASS: SELECT and PRESETS turn the pages on every screen, a list's rows apart\n", fails);
    return fails != 0;
}
