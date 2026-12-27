/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0: a question armed ("SAVE AGAIN: ...") is a no to anything but SAVE (QA navigation NV-09..NV-14, NV-03):
 * a button (PLAY, OCT, EDIT), a key, a knob; its text off the screen with it (NV-11); PAT BANK's DELETE one of them,
 * naming the pattern (NV-10); SEND TO's question too; SOUNDS' TO says the sound (NV-13); the level wheel from the drums
 * where HOME goes (NV-14); the song's DRUMS page shows KNOB 4's ENTER (NV-03). And SAVE, SAVE still does it.
 * Each case from the same start (MY ATUN loaded), in a fork(). */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "editor_host.c"

#if LNP_PADS
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_pads_poll(); lnp_poll(); } }   /* (as main.c) */
#else
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
#endif
static void down(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; edges_btn |= 1u << panel.btn[b]; }
static void up(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); }
static void press(uint32_t b) { down(b); frames(3); up(b); frames(3); }
static void knob(uint32_t e, int32_t s) { encs[panel.enc[e]] += s; frames(3); fm1_ms += 200; frames(1); }
static void key(uint32_t n) { fm1_in.notes |= 1u << n; frames(3); fm1_in.notes &= ~(1u << n); frames(3); }
static const char *msg(void) { return ui.msg_t ? ui.msg : ""; }
static uint32_t page_of(uint32_t graph)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].graph == graph)
            return i;
    return 0xFFu;
}
static void go(uint32_t page)
{
    lnp_stage = 0, ui.home = 0, ui.menu = 0;
    ui.page = (uint8_t)page;
    ui.force = 1;
    page_entered();
    frames(4);
    ui.msg_t = 0;
}
static void stage(void) { lnp_stage = 1; ui.force = 1; frames(4); ui.msg_t = 0; }
static void k4_to(uint32_t idx)                         /* (KNOB 4's list: from the first) */
{
    uint32_t i;
    for (i = 0; i < 12u && lnp_act; i++)
        knob(EN_K4, -1);
    if (idx)
        knob(EN_K4, (int32_t)idx);
}
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
    fflush(stdout); _exit(1); } } while (0)
#define FORK(...) do { int st_; fflush(stdout); pid_t p_ = fork(); if (!p_) { __VA_ARGS__; fflush(stdout); _exit(0); } \
    waitpid(p_, &st_, 0); if (!WIFEXITED(st_) || WEXITSTATUS(st_)) fails++; } while (0)

/* the setups: KNOB 4 on the action, nothing asked yet */
static void s_setlist(void) { lnp_set.slot[lnp_set.n++] = 1; lnp_set_touch(); go(page_of(GR_LSET)); lnp_pos = 1; k4_to(1); }
                                                         /* (2.1: BANK LIST's KNOB 4 LOAD, REMOVE; ENTER, MOVE?, REMOVE before) */
static void s_songs(void) { go(page_of(GR_LLIB)); knob(EN_K1, 1); k4_to(3); }
static void s_store(void) { go(page_of(GR_LSND)); k4_to(2); }
static void s_grv(void)                                 /* (2.3, UX D5: GROOVE's KNOB 4 none, STORE, CLEAR; LOAD gone: */
{                                                       /* CLEAR of a USER that holds one, SAVE twice) */
    if (!lnp_ugr(0))
        lnp_groove_put(1), lnp_ugr_save(0, 0);
    go(page_of(GR_LGRV));
    lnp_gst = 0;
    k4_to(2);
}
static void s_rmt(void) { go(page_of(GR_LRMT)); k4_to(1); }
static void s_pbk(void)
{
    static const uint8_t ev[8] = {60, 100, 4, 0, 62, 100, 4, 0};
    CHECK(!lnp_pat_put(0, ev, 8, 0) && lnp_patrec(0), "a pattern in P01");
    go(page_of(GR_LPBK));
    k4_to(0);
}
typedef void (*setup_f)(void);
static const struct { const char *nm; setup_f f; } ARM[] = {
    {"SETLIST REMOVE", s_setlist}, {"SONGS ERASE", s_songs}, {"SOUNDS STORE", s_store}, {"GROOVE CLEAR", s_grv},
    {"REMOTE INIT", s_rmt}, {"PAT BANK DELETE", s_pbk},
};
#define NARM (sizeof ARM / sizeof ARM[0])
static const char *const CN[] = {"PLAY", "OCT+", "OCT-", "a key", "EDIT", "KNOB 1", "KNOB 2", "KNOB 4", "the page wheel"};
#define NCN (sizeof CN / sizeof CN[0])
static void cancel(uint32_t c)
{
    switch (c) {
    case 0: press(B_PLAY); press(B_PLAY); break;         /* (started and stopped: the flash writes ask stopped) */
    case 1: press(B_OCTUP); break;
    case 2: press(B_OCTDN); break;
    case 3: key(5); break;
    case 4: press(B_EDIT); break;
    case 5: knob(EN_K1, 1); break;
    case 6: knob(EN_K2, 1); break;
    case 7: knob(EN_K4, 1); break;
    default: knob(EN_SELECT, 1); break;
    }
}
static uint32_t snap(void)                               /* what any of the actions changes */
{
    const lnp_patrec_t *r = lnp_patrec(0);
    return lnp_set.n * 7u + lnp_used(1) * 131u + (r != 0) * 1009u + (lnp_ugr(0) != 0) * 7919u + lnp_gen * 0u;
}

int main(void)
{
    uint32_t i, c;
    harness_init();
    frames(10);
    lnp_put(1, 1);
    lnp_set_save();
    frames(5);

    /* 1. each question: armed by SAVE, named; then another control: not armed, its text gone, the SAVE after it asks
     *    again (nothing done) */
    for (i = 0; i < NARM; i++)
        for (c = 0; c < NCN; c++)
            FORK(ARM[i].f(); press(B_SAVE);
                 CHECK(ui.arm && strstr(msg(), "AGAIN"), "%s: armed, asked (\"%s\")", ARM[i].nm, msg());
                 uint32_t s0 = snap(); cancel(c);
                 CHECK(!ui.arm, "%s, %s: still armed", ARM[i].nm, CN[c]);
                 CHECK(!strstr(msg(), "AGAIN"), "%s, %s: the question still on the screen (\"%s\")", ARM[i].nm, CN[c], msg());
                 press(B_SAVE);
                 CHECK(snap() == s0, "%s, %s: the SAVE after it did the action (\"%s\")", ARM[i].nm, CN[c], msg()));
    printf("questions armed: PLAY, OCT, a key, EDIT, the knobs are a no; the text goes with them (%u x %u)\n",
           (unsigned)NARM, (unsigned)NCN);

    /* 2. SAVE, SAVE still acts */
    FORK(s_setlist(); uint32_t n = lnp_set.n; press(B_SAVE); press(B_SAVE);
         CHECK(lnp_set.n == n - 1u, "SETLIST REMOVE: SAVE, SAVE removes (%u -> %u)", n, lnp_set.n));
    FORK(s_songs(); press(B_SAVE); press(B_SAVE); CHECK(!lnp_used(1), "SONGS ERASE: SAVE, SAVE erases S02"));
    FORK(s_pbk(); press(B_SAVE); CHECK(!strcmp(msg(), "SAVE AGAIN: DELETE P01"), "PAT BANK: \"%s\"", msg());
         press(B_SAVE); CHECK(!lnp_patrec(0), "PAT BANK: SAVE, SAVE deletes P01"); CHECK(!strcmp(msg(), "P01 DELETED"),
         "PAT BANK: \"%s\"", msg()));
    printf("SAVE, SAVE: REMOVE, ERASE, DELETE P01 done\n");

    /* 3. NV-10: PAT BANK's question gone with KNOB 2, the wheels (lnp_arm_poll's, no own 0xE2 any more) */
    FORK(s_pbk(); press(B_SAVE); knob(EN_K2, 1); press(B_SAVE); CHECK(lnp_patrec(0), "PAT BANK: KNOB 2, SAVE deleted"));
    FORK(s_pbk(); press(B_SAVE); knob(EN_PRESET, 1); frames(2); press(B_SAVE);
         CHECK(lnp_patrec(0), "PAT BANK: the level wheel, SAVE deleted"));

    /* 4. NV-14: from each of the drums' pages, the level wheel goes where HOME goes, the keys back on the sound.
     *    (2.1, Jim 2026-12-18: the level wheel walks no levels: on the drums' pages it does nothing; HOME goes back where
     *    SEQ was tapped, STAGE here, the keys back on the sound) */
    for (c = 0; c < 4; c++)
        FORK(stage(); uint32_t s0 = song.sel; press(B_SEQ); for (i = 0; i < c; i++) knob(EN_PRESET, 1); fm1_ms += 300;
             uint32_t pg = ui.page, dp = drum_page, od = (uint32_t)on_drum_page(), ds = song.sel;
             knob(EN_SELECT, -1);                        /* (2.5: the presets' wheel; SELECT walks them) */
             /* (2.7, Jim 2026-12-25, UX: the two wheels walk the same pages; 2.1 to 2.6.2: the presets' did nothing here)
              * a page back, GROOVE the first: no level left, the keys still on the drums */
             if (!c)
                 CHECK(!lnp_stage && ui.page == pg && (uint32_t)on_drum_page() == od && song.sel == ds,
                       "drums 0: the presets' wheel back off the first page (%u %s)", ui.page, PAGES[ui.page].title);
             else {
                 uint32_t p1 = ui.page, d1 = drum_page, o1 = (uint32_t)on_drum_page();
                 CHECK(!lnp_stage && (!o1 || song.sel == ds) && (p1 != pg || o1 != od || d1 != dp),
                       "drums %u: the presets' wheel -1: no page back (%u %s)", c, ui.page, PAGES[ui.page].title);
                 knob(EN_SELECT, 1), knob(EN_PRESET, -1);
                 CHECK(ui.page == p1 && drum_page == d1 && (uint32_t)on_drum_page() == o1,
                       "drums %u: SELECT -1 and the presets' wheel -1: not the same page", c);
             }
             press(B_HOME);
             CHECK(lnp_stage, "drums %u: HOME: STAGE, where SEQ was tapped", c);
             CHECK(song.sel == s0, "drums %u: the keys back on %u (%u)", c, s0, song.sel));
    printf("NV-14 (2.1): GROOVE, GRID, KIT, DRUM: the level wheel nothing, HOME back to STAGE\n");

    /* 5. NV-03: the song's DRUMS page (parts hidden): KNOB 4 ENTER in its column, SAVE enters GROOVES */
    FORK(go(page_of(GR_LSCN2)); CHECK(lnp_view_cols_now() && !strcmp(lnp_view.col[3].val, "ENTER"),
         "DRUMS page: KNOB 4 \"%s\"", lnp_view_cols_now() ? lnp_view.col[3].val : "?");
         knob(EN_K4, 3); CHECK(!strcmp(lnp_view.col[3].val, "ENTER"), "DRUMS page: KNOB 4 turned to \"%s\"",
         lnp_view.col[3].val);
         press(B_SAVE); CHECK(cur_page()->graph == GR_LGRV, "DRUMS page: SAVE on %s", PAGES[ui.page].title));
    printf("NV-03: the song's DRUMS page, KNOB 4 ENTER shown, nothing else\n");

    /* 6. NV-13: SOUNDS' TO says the sound chosen */
    FORK(go(page_of(GR_LSND)); k4_to(1); press(B_SAVE); CHECK(msg()[0] == '1' && msg()[1] == ':', "TO: \"%s\"", msg()));
    printf("NV-13: TO says the sound (\"1: ...\")\n");

    /* 7. SEND TO's question (BROWSE > USE on another sound, then a place taken: SAVE asks) a no to a key */
    FORK(go(page_of(GR_BROWSE)); knob(EN_K1, 40); press(B_SAVE); press(B_SAVE); uint32_t n0 = lnp_nsounds();
         (void)n0; lnp_lconf = 1; key(5); CHECK(!lnp_lconf, "SEND TO's question: a key, still asked"));
    printf("SEND TO's question: a key is a no\n");

    /* 8. NV-05: no KNOB 4 action is called SAVE (SONGS, GROOVES: STORE); the question says STORE */
    {
        static const uint32_t G[2] = {GR_LLIB, GR_LGRV};
        for (c = 0; c < 2; c++)
            FORK(go(page_of(G[c])); for (i = 0; i < 6; i++) { knob(EN_K4, 1);
                 CHECK(lnp_view_cols_now() && strcmp(lnp_view.col[3].val, "SAVE"), "%s: KNOB 4 on SAVE",
                       PAGES[ui.page].title); });
    }
    FORK(s_songs(); k4_to(2); CHECK(!strcmp(lnp_view.col[3].val, "STORE"), "SONGS: KNOB 4 \"%s\"", lnp_view.col[3].val);
         press(B_SAVE); CHECK(ui.arm && strstr(msg(), "STORE"), "SONGS STORE: \"%s\"", msg()));
    printf("NV-05: no action called SAVE on KNOB 4 (STORE)\n");

    /* 9. NV-06: NOT SAVED takes SAVE: saved, then SHOW */
    FORK(stage(); lnp_ask = 1; ui.force = 1; frames(2); press(B_SAVE);
         CHECK(!lnp_ask && lnp_show && !strcmp(msg(), "SAVED - SHOW"), "NOT SAVED, SAVE: ask %u show %u \"%s\"", lnp_ask,
               lnp_show, msg()));
    printf("NV-06: NOT SAVED, SAVE saves and goes to SHOW\n");

    /* 10. NV-07: NAME, KNOB 4 on DEL: SAVE, SAVE takes two letters out, KNOB 4 stays on DEL */
    FORK(go(page_of(GR_LNAME)); lnp_nm_sync(); memcpy(lnp_nm, "ABCDEF      ", 12); lnp_nm_pos = 0; k4_to(1);
         CHECK(!strcmp(lnp_view.col[3].val, "DEL"), "NAME: KNOB 4 \"%s\"", lnp_view.col[3].val);
         press(B_SAVE); CHECK(!strcmp(lnp_view.col[3].val, "DEL"), "NAME: after DEL, KNOB 4 \"%s\"", lnp_view.col[3].val);
         press(B_SAVE); CHECK(!memcmp(lnp_nm, "CDEF", 4), "NAME: DEL twice, \"%.12s\"", lnp_nm));
    printf("NV-07: NAME's DEL stays on KNOB 4, letter after letter\n");

    /* NV-16: Show entered: "SHOW", a sound edited too (2.7.x, Jim: not asked nor said there) */
    FORK(stage(); lnp_show_enter(); CHECK(!strcmp(msg(), "SHOW"), "NV-16: nothing edited, \"%s\"", msg()));
    FORK(stage(); trk[song.sel].p[P_REL] = (int16_t)(trk[song.sel].p[P_REL] + 9); lnp_show_enter();
         CHECK(!strcmp(msg(), "SHOW") && lnp_snd_edited(song.sel), "NV-16: a sound edited, \"%s\"", msg()));
    printf("NV-16: Show entered with a sound not stored: SHOW, its edit kept\n");

#if LNP_PADS
    /* 11. the pads a mode takes (SOUNDS) on a page: a no to a question armed */
    FORK(s_setlist(); lnp_smk_play = 2; frames(2); press(B_SAVE); CHECK(ui.arm, "pads: armed");
         lnp_pad_in(5, 100); frames(2); lnp_pad_in(5, 0); frames(2);
         CHECK(!ui.arm, "pads SOUNDS: a pad, still armed"));
    printf("the pads (SOUNDS): a pad is a no\n");
    /* 12. NV-15: the pads played in PLAY (the audio side's), a fader: a no too; SAVE after it removes nothing */
    FORK(s_setlist(); lnp_smk_play = 1; frames(2); press(B_SAVE); CHECK(ui.arm, "PLAY pads: armed");
         uint32_t s0 = snap(); lnp_pad_in(5, 100); frames(2); lnp_pad_in(5, 0); frames(2);
         CHECK(!ui.arm, "NV-15: a pad played in PLAY, still armed"); press(B_SAVE);
         CHECK(snap() == s0, "NV-15: the SAVE after the pad did it"));
    FORK(s_setlist(); frames(2); press(B_SAVE); CHECK(ui.arm, "fader: armed");
         { uint32_t v; for (v = 10; v <= 120; v += 10) { lnp_fader_in(0, v); frames(1); } }
         CHECK(!ui.arm, "NV-15: a fader moved, still armed"));
    printf("NV-15: a pad played in PLAY, a fader: a no\n");
#endif
    /* 13. (QA VIBE D12, the coordinator; 2.3, QA MU-04) KNOB 4's actions stop at their ends: past the last, the last;
     *     before the first, the first (no wrap onto ERASE) */
    FORK(go(page_of(GR_LLIB)); knob(EN_K1, 1); k4_to(3);
         CHECK(lnp_act == 3u, "SONGS: KNOB 4 on the last (%u)", lnp_act);
         knob(EN_K4, 1);
         CHECK(lnp_act == 3u, "past the last: the last still (%u)", lnp_act);
         k4_to(0);
         knob(EN_K4, -1);
         CHECK(lnp_act == 0u, "before the first: the first still, not ERASE (%u)", lnp_act));

    if (fails) {
        printf("lnp_arm_test: %d FAILED\n", fails);
        return 1;
    }
    printf("lnp_arm_test: OK\n");
    return 0;
}
