/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7.x (Jim on the FM-1, 2026-12-27: Show not entered, the red mark for good, BANK SAVED all the same: the mark
 * was another preset's, edited and left). The real firmware on the editor's harness, its buttons and knobs, the FM-1 and
 * the SMK-37:
 *   1. a preset edited and another asked for (the wheel): said, not changed; again: changed, the edit gone, no mark, Show
 *      at the first HOME of 3 s; back on it: as stored. The turn that asked does not answer itself; the text gone: asked
 *      again; saved first: not asked
 *   1b. another control between: a no; the keys played: not one
 *   2. a note held on the preset left keeps its sound; gone once it is silent. Its LAYER is not leaving it: nothing asked
 *   3. Show: never asked; entered with the preset edited: at once, the edit there until another one is chosen
 *   3b, 3c. Show and back with the third preset or its LAYER edited: both there; the LAYER edited let go: said first
 *   4. SAVE held on a preset's own page: that preset, never the bank nor a kit: a factory one into a USER, its place on it;
 *      nothing edited: NO CHANGES TO SAVE; its LEVEL: into its place; ROOT and SCALE, the bank's: the bank
 *   5. every engine, every knob of a preset's pages to both ends, SAVE held: never still marked (exits on the first) */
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
static void hold(uint32_t b) { bdown(b); frames(90); bup(b); frames(3); }   /* (1.4 s: SAVE held) */
static void knob(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(3); fm1_ms += 500; frames(2); }
static void knob_now(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(1); }   /* (a turn: no rest after) */
static void stage(void) { lnp_stage = 1; ui.home = 0; ui.force = 1; frames(4); ui.msg_t = 0; }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_leave: FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
                           fails++; } } while (0)
static int red(void) { fm1_ms += 400; return lnp_unsaved_said() | (lnp_dirty() != 0) << 1; }
static int said(const char *m) { return ui.msg_t && !strcmp(ui.msg, m); }
static void hold3(void) { bdown(B_HOME); frames(200); bup(B_HOME); frames(4); }
#define ASK "EDITS LOST IF YOU GO ON"
static uint32_t ptrk(uint32_t place) { return lnp_place_trk(place); }
static void fresh(void)                                  /* bank 1 as stored, STAGE, its first preset */
{
    if (lnp_show)
        lnp_show_exit();
    lnp_sc_gone(), lnp_load_now(1), stage(), lnp_play_place(0), frames(100);
    ui.msg_t = 0;
}
static void edit(void) { press(B_ENV); knob(EN_K1, 5); stage(); }
static uint32_t busy_ref(void) { return st_crc32(lnp_song(1), sizeof *lnp_song(1)); }

int main(int ac, char **av)
{
    uint32_t e, p, q, k, g, t, r, n = 0;
    int16_t a0, a1;
    (void)av;
    harness_init(), frames(30), lnp_gd = 0, song.playing = 0;
    if (!lnp_used(1))
        lnp_put(1, 1);
    lnp_set_add(1), lnp_set_save();
    /* 1. */
    fresh();
    CHECK(!red() && lnp_place == 0, "the bank loaded: red %d", red());
    a0 = TSEL->p[P_ATK], edit(), a1 = TSEL->p[P_ATK];
    CHECK(a1 != a0 && red() == 3, "ATTACK turned: %d, %d; red %d", a0, a1, red());
    knob_now(EN_SELECT, 1), frames(2);
    CHECK(lnp_place == 0 && said(ASK), "the wheel: said, not changed: place %u, %s", lnp_place, ui.msg);
    knob_now(EN_SELECT, 1), frames(2);
    CHECK(lnp_place == 0 && said(ASK), "the same turn does not answer: place %u", lnp_place);
    frames(400);
    CHECK(!ui.msg_t && red() == 3, "the text gone, the edit there");
    knob(EN_SELECT, 1);
    CHECK(lnp_place == 0 && said(ASK), "asked again: place %u, %s", lnp_place, ui.msg);
    knob(EN_SELECT, 1), frames(60);
    CHECK(lnp_place == 1 && !red() && !lnp_nsv_lost(), "again: changed: place %u red %d", lnp_place, red());
    for (t = 0; t < NPART; t++)
        CHECK(!lnp_snd_edited(t), "player %u: no edit left", t);
    hold3();
    CHECK(lnp_show && !red(), "HOME 3 s: Show (%s)", ui.msg);
    hold3(), frames(100);
    CHECK(!lnp_show, "rehearsal");
    lnp_play_place(1), frames(5), knob(EN_SELECT, -1);
    CHECK(lnp_place == 0 && TSEL->p[P_ATK] == a0 && !red(), "back on it: as stored: %d, %d", TSEL->p[P_ATK], a0);
    fresh(), edit(), knob(EN_SELECT, 1), knob(EN_SELECT, 1), knob(EN_SELECT, -1);
    CHECK(lnp_place == 0 && TSEL->p[P_ATK] == a0, "back at once: as stored: place %u, %d", lnp_place, TSEL->p[P_ATK]);
    fresh(), edit();
    CHECK(lnp_snd_pick(3) && lnp_place == 0 && said(ASK), "the remote's, the keys' pick: the same: %u %s", lnp_place, ui.msg);
    /* 1b. another control between: a no, asked again; a key played: not one (heard, then on to the next) */
    fresh(), edit(), knob(EN_SELECT, 1), press(B_OCTUP), fm1_ms += 500;
    CHECK(!said(ASK), "OCT+: a no, the text gone");
    knob(EN_SELECT, 1);
    CHECK(lnp_place == 0 && said(ASK), "then asked again: place %u, %s", lnp_place, ui.msg);
    knob(EN_K1, 1), knob(EN_SELECT, 1);
    CHECK(lnp_place == 0 && said(ASK), "KNOB 1 between: asked again: place %u, %s", lnp_place, ui.msg);
    lnp_on_touch(0, 1u), frames(2), knob(EN_SELECT, 1);
    CHECK(lnp_place == 1, "a key played between: on: place %u, %s", lnp_place, ui.msg);
    /* 2. */
    fresh(), edit(), t = song.sel;
    trk_note_on(&trk[t], 60, 100), knob(EN_SELECT, 1), knob(EN_SELECT, 1), frames(60);
    CHECK(lnp_place == 1 && song.sel != t && trk[t].p[P_ATK] == a1 && !red(), "a note held on the one left: its sound (%d), red %d",
          trk[t].p[P_ATK], red());
    trk_all_off(&trk[t]);
    for (k = 0; k < NVOICE; k++)
        trk[t].v[k].active = 0, trk[t].v[k].stage = 0;
    frames(60);
    CHECK(trk[t].p[P_ATK] == a0, "silent: as stored (%d)", trk[t].p[P_ATK]);
    fresh(), lnp_lay_pair(0, 1), lnp_play_place(0), frames(5), edit();
    k = ptrk(0);
    CHECK(red(), "edited, its LAYER with it");
    knob(EN_SELECT, 1), frames(60);
    CHECK(lnp_place == 1 && !said(ASK) && trk[k].p[P_ATK] == a1 && red(), "to its LAYER: nothing asked nor lost: place %u, %d", lnp_place,
          trk[k].p[P_ATK]);
    { char nm[13]; trk_short_name(k, nm);
      CHECK(!memcmp(lnp_red_what(), "UNSAVED: ", 9) && !strcmp(lnp_red_what() + 9, nm), "the red line names it: %s", lnp_red_what()); }
    lnp_lay_k = 0;
    /* 3. */
    fresh(), edit(), hold3();
    CHECK(lnp_show && said("SHOW") && TSEL->p[P_ATK] == a1, "edited, HOME 3 s: Show at once: %d %s", lnp_show, ui.msg);
    lnp_sound_step(1), frames(60);
    CHECK(lnp_place == 1 && !said(ASK), "Show: never asked: place %u %s", lnp_place, ui.msg);
    lnp_sound_step(-1), frames(5);
    CHECK(TSEL->p[P_ATK] == a0, "Show, another and back: as stored: %d", TSEL->p[P_ATK]);
    fresh(), edit(), hold3(), hold3();
    CHECK(!lnp_show && TSEL->p[P_ATK] == a1 && red() == 3, "Show and back, no other chosen: the edit there: %d", TSEL->p[P_ATK]);
    /* 3b. (QA SHOW-1) not the bank's first preset: Show and back, it and its LAYER there with their edits; nothing edited:
     * the first one, as ever */
    fresh(), lnp_play_place(2), frames(5), hold3(), frames(100), hold3(), frames(60);
    CHECK(!lnp_show && lnp_place == 0, "nothing edited: Show and back: the first: %u", lnp_place);
    fresh(), lnp_play_place(2), frames(5), edit(), a1 = TSEL->p[P_ATK];
    hold3();
    CHECK(lnp_show && lnp_place == 2 && TSEL->p[P_ATK] == a1, "place 3 edited: Show with it: %u %d", lnp_place, TSEL->p[P_ATK]);
    frames(100), hold3(), frames(100);
    CHECK(!lnp_show && lnp_place == 2 && TSEL->p[P_ATK] == a1 && red() == 3, "and back: still it, edited: place %u, %d of %d", lnp_place,
          TSEL->p[P_ATK], a1);
    knob(EN_SELECT, 1);
    CHECK(lnp_place == 2 && said(ASK), "and said when it is left: %u %s", lnp_place, ui.msg);
    fresh(), lnp_lay_pair(2, 3), lnp_play_place(2), frames(5), hold(B_SAVE), frames(200), k = ptrk(3), a1 = (int16_t)(trk[k].p[P_ATK] > 60 ? 20 : 90);
    trk[k].p[P_ATK] = a1, frames(100), hold3();
    CHECK(lnp_show && !lnp_ask, "its LAYER edited: Show (%s)", ui.msg);
    frames(100), hold3(), frames(100);
    CHECK(!lnp_show && lnp_place == 2 && lnp_link && ptrk(3) == k && trk[k].p[P_ATK] == a1 && red(),
          "its LAYER edited: Show and back: both there: place %u link %u, %d of %d", lnp_place, lnp_link, trk[k].p[P_ATK], a1);
    /* 3c. (QA SHOW-2) the LAYER edited let go (KNOB 2): said first; the second time it goes. Only the preset edited: no */
    ui.msg_t = 0, lnp_knob_layer(1, -20), frames(60);
    CHECK(lnp_place_layer(2) == 3 && said(ASK) && trk[k].p[P_ATK] == a1, "the LAYER edited let go: said: %u %s", lnp_place_layer(2), ui.msg);
    fm1_ms += 600, lnp_knob_layer(1, -20), frames(60);
    CHECK(lnp_place_layer(2) == LNP_NONE && !lnp_any_snd_edited(), "again: gone: %u, red %d", lnp_place_layer(2), red());
    fresh(), lnp_lay_pair(2, 3), lnp_play_place(2), frames(5), edit(), a1 = TSEL->p[P_ATK], lnp_knob_layer(1, -20), frames(60);
    CHECK(lnp_place_layer(2) == LNP_NONE && !said(ASK) && TSEL->p[P_ATK] == a1, "only the preset edited: its LAYER let go at once: %u %s, %d",
          lnp_place_layer(2), ui.msg, TSEL->p[P_ATK]);
    knob(EN_SELECT, 1), knob(EN_SELECT, 1), lnp_play_place(2), lnp_knob_layer(1, -20), stage(), hold(B_SAVE);   /* (no pair left) */
    fresh(), a0 = TSEL->p[P_ATK], edit(), a1 = TSEL->p[P_ATK];
    /* 4. */
    fresh(), r = busy_ref(), press(B_ENV), hold(B_SAVE);
    CHECK(said("NO CHANGES TO SAVE") && busy_ref() == r, "ENV, nothing edited: %s", ui.msg);
    frames(200), knob(EN_K1, 5), lnp_groove_put(3), frames(3), hold(B_SAVE);
    CHECK(!strncmp(ui.msg, "PRESET SAVED AS U", 17) && !lnp_mq2[0] && !red(), "ENV, edited: %s, %s, red %d", ui.msg, lnp_mq2, red());
    k = TSEL->user;
    CHECK(k && lnp_su(&lnp_song(1)->snd[0]) == k, "its place on it: %u, %u", k, lnp_su(&lnp_song(1)->snd[0]));
    frames(200), knob(EN_K1, 5), hold(B_SAVE);
    CHECK(!strncmp(ui.msg, "PRESET U", 8) && !lnp_mq2[0] && !red(), "its own USER, edited: %s, %s", ui.msg, lnp_mq2);
    frames(200), TSEL->p[P_LEVEL] -= 9, frames(3);
    CHECK(red(), "LEVEL turned: the mark");
    hold(B_SAVE);
    CHECK(said("PRESET STORED") && !red(), "LEVEL: into its place: %s, red %d", ui.msg, red());
    frames(200), stage(), hold(B_SAVE);
    CHECK(said("BANK SAVED"), "STAGE: the bank: %s", ui.msg);
    frames(200), knob(EN_SELECT, 1);
    CHECK(lnp_place == 1 && !said(ASK), "saved: not asked");
    knob(EN_SELECT, -1), up_put(k - 1u, 0, 0);
    fresh(), lnp_asoff = 1, press(B_SCL), knob(EN_K1, 2), hold(B_SAVE);
    CHECK(said("BANK SAVED") && !red(), "SEL's ROOT, the bank's: %s", ui.msg);
    lnp_asoff = 0;
    /* 5. */
    for (e = 0; e < NENGINES && !fails; e++) {
        if (ENG_HIDDEN(e) || !ENGINES[e]->npresets)
            continue;
        for (p = 0; p < ENGINES[e]->npresets; p += ac > 1 ? 1u : ENGINES[e]->npresets) for (q = 0; q < 2u; q++) {
            lnp_song_t *w = lnp_wget(1);
            w->snd[5] = w->snd[0];
            w->snd[5].kind = LNP_SND_PART, w->snd[5].engine = (uint8_t)e, w->snd[5].preset = (uint8_t)p, w->snd[5].user = 0;
            lnp_su_set(&w->snd[5], 0), lnp_wput(1), fresh(), lnp_play_place(5), frames(6);
            for (g = 0; g < NPAGES; g++)
                for (k = 0; k < 4u; k++) {
                    lnp_stage = 0, ui.home = 0, ui.menu = 0, ui.page = (uint8_t)g;
                    if (cur_page() != &PAGES[g] || !lnp_on_preset_page() || !page_shown(&PAGES[g]))
                        continue;
                    for (t = 0; t < 6u; t++)
                        ENC_ADD(EN_K1 + k, q ? 40 : -40), frames(1);
                    if (!lnp_snd_edited(song.sel))
                        continue;
                    lnp_save_held(), n++, frames(2);
                    CHECK(!lnp_any_snd_edited(), "%s %u, %s, KNOB %u: stored (%s), still an edit", ENGINES[e]->name, p, PAGES[g].title,
                          k + 1u, ui.msg);
                }
            if (TSEL->user)
                up_put(TSEL->user - 1u, 0, 0);
        }
    }
    CHECK(n > 300u, "only %u stores", n);
    if (!fails)
        printf("lnp_leave: a preset left: said, then gone; Show; SAVE on a preset's page: ok (%u stores)\n", n);
    return fails != 0;
}
