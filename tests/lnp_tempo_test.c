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
         CHECK(!lnp_nsv_hold(0) && !strstr(ui.msg_t ? ui.msg : "", "NOT SAVED"), "the next song: no NOT SAVED");
         lnp_home_mode();
         CHECK(!lnp_ask && lnp_show, "HOME 3 s: Show, nothing asked"));
    /* 1b. (2.1, the coordinator: E28 kept) ALGORITHM's tempo, then another bank loaded and this one again: nothing
     *     written, the bank comes back with its own saved tempo */
    FORK(uint32_t k0 = lnp_cur, k1 = k0 ? 0u : 1u; uint16_t f0 = lnp_song(k0)->bpm; knob(EN_ALGO, 3);
         CHECK(song.g[G_BPM] != b0 && lnp_used(k1), "ALGORITHM on STAGE: the tempo (%d)", song.g[G_BPM]);
         lnp_load_now(k1); frames(4);
         CHECK(lnp_cur == k1 && lnp_song(k0)->bpm == f0, "the bank left: its tempo not written (%u, was %u)",
               lnp_song(k0)->bpm, f0);
         lnp_load_now(k0); frames(4);
         CHECK(lnp_cur == k0 && song.g[G_BPM] == b0, "loaded again: the bank's saved tempo (%d, was %d)", song.g[G_BPM], b0));
    /* 2. a tempo tapped: the same */
    FORK(lnp_tap(fm1_ms); fm1_ms += 400; lnp_tap(fm1_ms); fm1_ms += 400; lnp_tap(fm1_ms); fm1_ms += 400; lnp_tap(fm1_ms);
         frames(2);
         CHECK(song.g[G_BPM] != b0, "TAP: the tempo (%d)", song.g[G_BPM]);
         CHECK(!lnp_unsaved() && !dirty() && !lnp_nsv_hold(0), "TAP's tempo: not unsaved"));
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
    /* 6. (QA BF-H-01) the drums' GRID, KIT, DRUM: the drums kept (not a player's EDIT). (2.0.1, Jim 2026-12-18: only
     *    STAGE's ALGORITHM moves the tempo; elsewhere KNOB 1's) the tempo kept both ways */
    FORK(uint32_t pg; for (pg = 1; pg <= 3u; pg++) {
             int16_t b = song.g[G_BPM];
             lnp_drums_open(pg); frames(2);
             knob(EN_ALGO, 2);
             CHECK(song.g[G_BPM] == b && song.sel == TRK_DRUM && on_drum_page(), "drums %u, ALGORITHM +2: tempo %d, sel %u",
                   pg, song.g[G_BPM], song.sel);
             knob(EN_ALGO, -3);
             CHECK(song.g[G_BPM] == b && song.sel == TRK_DRUM && on_drum_page(), "drums %u, ALGORITHM -3: tempo %d, sel %u",
                   pg, song.g[G_BPM], song.sel);
         });
    /* 6b. (2.0.1) off STAGE ALGORITHM was KNOB 1: on SONG's page (KNOB 1 = BPM) it moved what KNOB 1 moves. (2.7, Jim
     *     2026-12-25, UX k4-intensidad-por-pantalla: the fourth wheel is the intensity of what is seen; the bank's page
     *     has none: nothing, the tempo by its own knob) */
    FORK(go(page_of(GR_LSONG)); { int16_t b = song.g[G_BPM]; knob(EN_ALGO, 2); frames(2); knob(EN_ALGO, 2); frames(2);
         CHECK(song.g[G_BPM] == b && !lnp_unsaved(), "SONG, ALGORITHM +2 twice: nothing (2.7): %d, was %d",
               song.g[G_BPM], b);
         knob(EN_K1, 2); frames(2);
         CHECK(song.g[G_BPM] == b + 2 && lnp_unsaved(), "SONG, KNOB 1 +2: the BPM, an edit: %d, was %d", song.g[G_BPM], b); });
    /* 6c. (2.0.1, coordinator on QA AMP-01) where KNOB 1 picks the song's sound (SOUNDS, LAYER, MIX): ALGORITHM nothing */
    FORK(static const uint32_t G[3] = {GR_LSND, GR_LSCNL, 0}; uint32_t g, p0;
         for (g = 0; g < 3u; g++) {
             lnp_play_place(lnp_place_of(0)); frames(2);
             if (G[g]) go(page_of(G[g])); else go(page_of(GR_LSONG)), ui.home = 1;
             frames(2); p0 = lnp_place;
             int32_t pan, l0 = (int32_t)lnp_mix_val(p0, &pan);
             knob(EN_ALGO, 1); frames(2); knob(EN_ALGO, -3); frames(2);
             CHECK(lnp_place == p0, "%s: ALGORITHM keeps the sound (%u, was %u)",
                   g == 0 ? "SOUNDS" : g == 1 ? "LAYER" : "MIX", lnp_place, p0);
             /* (2.7, UX: there the fourth wheel is the chosen preset's volume; was nothing. MIX is reached here by
              * hand, ui.home on the bank's page, where the wheel moves nothing: its volume is not checked here) */
             if (g < 2u)
                 CHECK((int32_t)lnp_mix_val(p0, &pan) < l0 && (int32_t)lnp_mix_val(p0, &pan) >= l0 - 3 && lnp_unsaved(),
                   "%s: ALGORITHM -3: the chosen preset's volume %d, was %d", g == 0 ? "SOUNDS" : g == 1 ? "LAYER" : "MIX",
                   (int)lnp_mix_val(p0, &pan), (int)l0);
             ui.home = 0;
         });
    /* 7. (QA BF-F-01) STAGE > SEQ: GROOVE on the song's groove, not the last one looked at */
    FORK(lnp_scn[0].drum = (uint8_t)(5u << 1 | 1u); lnp_grv_sel = 1; lnp_drums_open(0); frames(2);
         CHECK(cur_page()->graph == GR_LGRV && lnp_grv_sel == 5u, "SEQ: GROOVE on the song's (%u)", lnp_grv_sel));
    /* 7b. (2.0.1, QA PUB-H-01) the same by the SEQ button's way (lnp_seq_tap), from STAGE */
    FORK(lnp_scn[0].drum = (uint8_t)(5u << 1 | 1u); lnp_grv_sel = 1; lnp_stage = 1; lnp_seq_tap(); frames(2);
         CHECK(cur_page()->graph == GR_LGRV && lnp_grv_sel == 5u, "SEQ tapped: GROOVE on the song's (%u)", lnp_grv_sel));
    /* 8. (QA BF-F-06) SETLIST's picker, then another page (FX, GLO): its footer not "ADD TO LIST" */
    FORK(go(page_of(GR_LSET)); lnp_pick_open(0); frames(2);
         CHECK(lnp_spk, "SETLIST > ADD SONG > SAVE: the picker");
         go(page_of(GR_LSONG)); frames(2);
         CHECK(!lnp_spk, "another page: the picker left"));
    /* 9. (QA VIBE D3) SELECT on STAGE: a turn of 3 detents, 3 sounds on; ALGORITHM off STAGE too */
    FORK(uint32_t p0; lnp_play_place(lnp_place_of(0)); frames(2); p0 = lnp_list_pos(lnp_place);
         knob(EN_SELECT, 3);
         CHECK(lnp_nsounds() > 3u && lnp_list_pos(lnp_place) == p0 + 3u, "SELECT +3: 3 sounds on (%u -> %u)", p0,
               lnp_list_pos(lnp_place));
         knob(EN_SELECT, -2);
         CHECK(lnp_list_pos(lnp_place) == p0 + 1u, "SELECT -2: back 2 (%u)", lnp_list_pos(lnp_place)));
    /* 10. (QA VIBE D9) SOUNDS: KNOB 3 LEVEL on a sound no player holds: its level, kept until SAVE, unsaved */
    FORK(uint32_t n, t, k; int32_t pn; uint32_t l0;
         for (n = 0, k = LNP_NONE; n < lnp_nsounds() && k == LNP_NONE; n++) {
             k = lnp_place_of(n);
             for (t = 0; t < NPART; t++)
                 if (lnp_tsnd[t] == k) k = LNP_NONE;
         }
         CHECK(k != LNP_NONE, "a sound on no player");
         go(page_of(GR_LSND)); lnp_snd_sel = (uint8_t)k; lnp_pv_end(1); frames(2);
         l0 = lnp_mix_val(k, &pn);
         lnp_knob_snd(2, -6); frames(2);
         CHECK(lnp_mix_val(k, &pn) == l0 - 6u && lnp_snd_trk(k) >= NTRK, "LEVEL on it: %u -> %u, not chosen", l0,
               lnp_mix_val(k, &pn));
         CHECK(lnp_unsaved() && dirty(), "LEVEL on it: unsaved");
         CHECK(lnp_put(lnp_cur, 1) == 0, "SAVE");
         lnp_load_now(lnp_cur); frames(3);
         CHECK(lnp_mix_val(k, &pn) == l0 - 6u, "saved, loaded again: %u", lnp_mix_val(k, &pn)));
    /* 10b. (QA VIBE, Port 2026-12-17) SOUNDS: KNOB 3 on the chosen sound, KNOB 1 to the next row and back: the level kept
     *      (shown, unsaved), not the stored one; HOME: still it */
    FORK(int32_t pn; uint32_t a = lnp_place_of(0), l0, l1;
         lnp_play_place(a); frames(2);
         go(page_of(GR_LSND)); lnp_snd_sel = (uint8_t)a; frames(2);
         l0 = lnp_mix_val(a, &pn);
         lnp_knob_snd(2, 3); frames(2);
         l1 = lnp_mix_val(a, &pn);
         CHECK(l1 == l0 + 3u && dirty(), "KNOB 3: %u -> %u, unsaved", l0, l1);
         lnp_knob_snd(0, 1); frames(2);
         CHECK(lnp_mix_val(a, &pn) == l1 && dirty(), "KNOB 1 to the next: the level kept (%u), unsaved (%d)",
               lnp_mix_val(a, &pn), dirty());
         lnp_knob_snd(0, -1); frames(2);
         CHECK(lnp_mix_val(a, &pn) == l1 && dirty(), "KNOB 1 back: still %u (%u)", l1, lnp_mix_val(a, &pn));
         stage(); frames(2);
         CHECK(lnp_mix_val(a, &pn) == l1 && dirty(), "left: still %u (%u)", l1, lnp_mix_val(a, &pn)));
    /* 11. (QA VBF-SCR-6) Show: OCT- / OCT+ lit while the keys are shifted */
    FORK(uint8_t nl[LED_BUF], dl[LED_BUF], ref[LED_BUF]; uint32_t i, hit = 0;
         lnp_home_mode(); frames(2); CHECK(lnp_show, "Show");
         song.octave = -1;
         memset(nl, 0, sizeof nl), memset(dl, 0, sizeof dl), memset(ref, 0, sizeof ref);
         lnp_show_leds(nl, dl);
         led_put(ref, panel.btn[B_OCTDN], 1);
         for (i = 0; i < LED_BUF; i++) hit |= nl[i] & ref[i];
         CHECK(hit, "Show, octave -1: OCT- lit"));
    /* 12. (QA VIBE D11) KIT and a sound's LEVEL: unsaved at once on their pages (300 ms), not only on STAGE */
    FORK(lnp_drums_open(2); frames(2); knob(EN_K1, 1);
         CHECK(dirty(), "KIT changed: unsaved on KIT"));
    if (fails) {
        printf("lnp_tempo_test: %d FAILED\n", fails);
        return 1;
    }
    printf("lnp_tempo_test: OK (ALGORITHM / TAP momentary until SAVE, SONG > BPM an edit)\n");
    return 0;
}
