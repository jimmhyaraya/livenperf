/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0 (QA QW-V20-E28, the coordinator): a tempo moved by ALGORITHM, or tapped, is momentary until SAVE, as
 * 1.4.4's tapped tempo: no red mark, no NOT SAVED (the next song, the next part, HOME 3 s to Show); SAVE held writes
 * it. The tempo set on SONG's page (KNOB 1) is an edit of the song: unsaved, as before. On the real firmware (the
 * editor's harness), each case in its own process */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "editor_host.c"

static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static void knob(uint32_t e, int32_t s) { encs[panel.enc[e]] += s; frames(3); fm1_ms += 400; frames(2); }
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
}
static void stage(void) { lnp_stage = 1; ui.force = 1; frames(4); ui.msg_t = 0; }
static int dirty(void) { fm1_ms += 400; return lnp_dirty(); }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
                           fails++; } } while (0)
#define FORK(...) do { int st_; fflush(stdout); pid_t p_ = fork(); if (!p_) { __VA_ARGS__; fflush(stdout); \
                       _exit(fails ? 1 : 0); } waitpid(p_, &st_, 0); if (!WIFEXITED(st_) || WEXITSTATUS(st_)) fails++; } while (0)

int main(void)
{
    int16_t b0;
    harness_init();
    frames(10);
    lnp_put(1, 1);
    lnp_set_save();
    frames(5);
    stage();
    b0 = song.g[G_BPM];
    CHECK(lnp_cur != LNP_NONE && !lnp_unsaved() && !dirty(), "a song loaded, as saved");

    /* 1. STAGE, ALGORITHM +3: the tempo moves; nothing unsaved, no mark, the next song and part do not ask, HOME 3 s
     *    goes to Show without RF-11's question */
    FORK(knob(EN_ALGO, 3);
         CHECK(song.g[G_BPM] != b0, "ALGORITHM on STAGE: the tempo (%d)", song.g[G_BPM]);
         CHECK(!lnp_unsaved() && !dirty(), "ALGORITHM's tempo: not unsaved, no red mark");
         CHECK(!lnp_nsv_hold() && !strstr(ui.msg_t ? ui.msg : "", "NOT SAVED"), "the next song: no NOT SAVED");
         lnp_home_mode();
         CHECK(!lnp_ask && lnp_show, "HOME 3 s: Show, nothing asked"));
    /* 2. a tempo tapped: the same */
    FORK(lnp_tap(fm1_ms); fm1_ms += 400; lnp_tap(fm1_ms); fm1_ms += 400; lnp_tap(fm1_ms); fm1_ms += 400; lnp_tap(fm1_ms);
         frames(2);
         CHECK(song.g[G_BPM] != b0, "TAP: the tempo (%d)", song.g[G_BPM]);
         CHECK(!lnp_unsaved() && !dirty() && !lnp_nsv_hold(), "TAP's tempo: not unsaved"));
    /* 3. SAVE held after ALGORITHM: the tempo written with the song; loaded again, the song's */
    FORK(int16_t b; knob(EN_ALGO, 4); b = song.g[G_BPM];
         CHECK(lnp_put(lnp_cur, 1) == 0 && lnp_song(lnp_cur)->bpm == (uint16_t)b, "SAVE: the tempo kept (%d)", b);
         lnp_load_now(lnp_cur); frames(4);
         CHECK(song.g[G_BPM] == b && !lnp_unsaved(), "loaded again: %d, as saved", song.g[G_BPM]));
    /* 4. SONG's page, KNOB 1 (BPM): an edit of the song, unsaved and asked for; also after ALGORITHM moved it */
    FORK(go(page_of(GR_LSONG)); knob(EN_K1, 2);
         CHECK(song.g[G_BPM] != b0 && lnp_unsaved() && dirty(), "SONG > BPM: unsaved (%d)", song.g[G_BPM]));
    FORK(knob(EN_ALGO, 3); go(page_of(GR_LSONG)); knob(EN_K1, 2);
         CHECK(lnp_unsaved() && dirty(), "ALGORITHM, then SONG > BPM: unsaved (%d)", song.g[G_BPM]));
    /* 5. ALGORITHM and another edit: that one still asks */
    FORK(knob(EN_ALGO, 3); go(page_of(GR_LSONG)); knob(EN_K2, 3);
         CHECK(lnp_unsaved(), "ALGORITHM and SWING: SWING unsaved"));
    /* 6. (QA BF-H-01) the drums' GRID, KIT, DRUM: ALGORITHM the tempo both ways, the drums kept (not a player's EDIT) */
    FORK(uint32_t pg; for (pg = 1; pg <= 3u; pg++) {
             int16_t b = song.g[G_BPM];
             lnp_drums_open(pg); frames(2);
             knob(EN_ALGO, 2);
             CHECK(song.g[G_BPM] > b && song.sel == TRK_DRUM && on_drum_page(), "drums %u, ALGORITHM +2: tempo %d, sel %u",
                   pg, song.g[G_BPM], song.sel);
             knob(EN_ALGO, -3);
             CHECK(song.g[G_BPM] < b && song.sel == TRK_DRUM && on_drum_page(), "drums %u, ALGORITHM -3: tempo %d, sel %u",
                   pg, song.g[G_BPM], song.sel);
         });
    /* 7. (QA BF-F-01) STAGE > SEQ: GROOVE on the song's groove, not the last one looked at */
    FORK(lnp_scn[0].drum = (uint8_t)(5u << 1 | 1u); lnp_grv_sel = 1; lnp_drums_open(0); frames(2);
         CHECK(cur_page()->graph == GR_LGRV && lnp_grv_sel == 5u, "SEQ: GROOVE on the song's (%u)", lnp_grv_sel));
    /* 8. (QA BF-F-06) SETLIST's picker, then another page (FX, GLO): its footer not "ADD TO SET" */
    FORK(go(page_of(GR_LSET)); lnp_pick_open(0); frames(2);
         CHECK(lnp_spk, "SETLIST > ADD SONG > SAVE: the picker");
         go(page_of(GR_LSONG)); frames(2);
         CHECK(!lnp_spk, "another page: the picker left"));
    if (fails) {
        printf("lnp_tempo_test: %d FAILED\n", fails);
        return 1;
    }
    printf("lnp_tempo_test: OK (ALGORITHM / TAP momentary until SAVE, SONG > BPM an edit)\n");
    return 0;
}
