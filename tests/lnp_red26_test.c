/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.6 (Jim on the Pro, a set kept from 2.3.1): the red mark, NOT SAVED, only for what was edited. The real
 * firmware on the editor's harness, the FM-1 and the SMK-37:
 *   1. a bank's preset of an engine retired since (TRIO, DIGITAL, GRAIN: MY ATUN's SYNC LEAD of 0.7..1.0), every one of
 *      them, a USER sound of one, a USER sound or a preset gone: chosen, no mark, no NOT SAVED at the next bank; SAVE
 *      keeps the bank's reference as stored; an edit of it still is one
 *   2. (UX's rule) DRUMS (the pad, the pedal, MIDI): muted, nothing unsaved; another bank and back: the bank's own. SAVE
 *      held with something else: not kept, still muted; on GROOVE: kept, and said. A bank whose drums are OFF: DRUMS on
 *      for now, the bank and the set as they were
 *   3. the groove running with the drums muted: the last bank is written too; not with them heard, nor recording, nor
 *      with a clock in or out */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "editor_host.c"
#if BOARD_SMK37
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_smk_poll(); lnp_poll(); } }
#else
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
#endif
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_red26: FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
                           fails++; } } while (0)
static int red(void) { fm1_ms += 400; return lnp_unsaved_said() | lnp_dirty() << 1; }
static uint32_t bk;                                      /* the bank under test */
static void bank(void)                                   /* loaded as at a power-on */
{
    lnp_sc_gone();
    lnp_load_now(bk);
    frames(6);
}
static void place(uint32_t n, uint32_t e, uint32_t p, uint32_t su)   /* the bank's place n: a reference */
{
    lnp_song_t *w = lnp_wget(bk);
    w->snd[n] = w->snd[0];
    w->snd[n].kind = LNP_SND_PART, w->snd[n].engine = (uint8_t)e, w->snd[n].preset = (uint8_t)p, w->snd[n].user = 0;
    lnp_su_set(&w->snd[n], su);
    CHECK(lnp_wput(bk) == 0, "the bank written");
    lnp_sc_gone();
}
static uint32_t nt;
static void chosen(const char *what, uint32_t e, uint32_t p, uint32_t su)
{
    lnp_snd_t o;
    int16_t *q;
    uint32_t t;
    nt++;
    place(5, e, p, su);
    bank();
    CHECK(!red(), "%s %u/%u user %u: the bank loaded", what, e, p, su);
    lnp_play_place(5);
    CHECK(!red(), "%s %u/%u user %u: chosen, the same frame", what, e, p, su);
    frames(6);
    CHECK(lnp_place == 5u && !red() && !lnp_nsv_lost(), "%s %u/%u user %u: chosen: red %d", what, e, p, su, red());
    CHECK(!ENG_HIDDEN(TSEL->eng_req), "%s: a live engine plays", what);
    lnp_play_place(0), frames(4), lnp_play_place(5), frames(4);
    CHECK(!red(), "%s %u/%u user %u: another and back", what, e, p, su);
    o = lnp_song(bk)->snd[5];
    CHECK(lnp_put(bk, 1) == 0 && !memcmp(&lnp_song(bk)->snd[5], &o, 4), "%s %u/%u user %u: SAVE: the reference as stored", what,
          e, p, su);
    CHECK(!red(), "%s: saved, no mark", what);
    t = song.sel, q = &trk[t].p[P_ATK], *q = (int16_t)(*q > 60 ? *q - 9 : *q + 9);
    CHECK(red() == 3, "%s %u/%u user %u: ATTACK edited: the mark (%d)", what, e, p, su, red());
    *q = (int16_t)(*q > 60 ? *q - 9 : *q + 9);
    q = &trk[t].p[P_LEVEL], *q = (int16_t)(*q - 7);
    CHECK(red() == 3, "%s %u/%u user %u: LEVEL moved: the mark (%d)", what, e, p, su, red());
    *q = (int16_t)(*q + 7);
}
static uint32_t wr(void) { return fl_erases + fl_progs; }

int main(void)
{
    static const uint8_t RE[3] = {ENGI_TRIO, ENGI_DIGITAL, ENGI_GRAIN};
    uint32_t i, p, e, g, other;
    harness_init();
    frames(30);
    lnp_gd = 0, song.playing = 0, lnp_stage = 1, ui.home = 0;
    for (i = 0; i < 3u; i++) {
        if (!lnp_used(i))
            lnp_put(i, 1);
        lnp_set_add(i);
    }
    lnp_set_save();
    bk = 1, other = 2;
    /* 1. */
    for (i = 0; i < 3u; i++)
        for (p = 0; p < (i == 0u ? ENG_TRIO.npresets : i == 1u ? NELEM(LNP_NEAR_DIG) + 1u : NELEM(LNP_NEAR_GRN) + 1u); p++)
            chosen("a retired preset", RE[i], p, 0);
    chosen("a preset gone", ENGI_ACID, 200, 0);
    chosen("a USER sound gone", ENGI_ACID, 0, 41);
    for (i = 0; i < 3u; i++) {                           /* USER sounds of theirs, as an old set brings them */
        up_rec_t r;
        const preset_t *pr = i ? &ENG_FM6.presets[1] : &ENG_TRIO.presets[1];
        track_select(0);
        lnp_play_place(0);
        memset(&r, 0, sizeof r);
        r.used = UP_USED, r.ver = UP_VER, r.engine = RE[i], r.np = P_COUNT, memcpy(r.name, "OLD", 4);
        for (e = 0; e < P_COUNT; e++)
            r.p[e] = e < P_E0 ? TP[e].def : 0;
        for (e = 0; e < 8u; e++)
            r.p[P_E0 + e] = pr->e[e];
        CHECK(up_put(20 + i, &r, 1) == 0, "USER sound %u", 21 + i);
        chosen("a USER sound of a retired engine", RE[i], 0, 21 + i);
    }
    place(5, 0, 1, 0);
    /* 2. */
    bank();
    lnp_scn[0].drum |= 1u, lnp_set_save(), lnp_put(bk, 1), bank();
    CHECK(!lnp_drums_muted() && !red(), "the drums on");
    lnp_drums_mute_toggle(), frames(5);
    CHECK(lnp_drums_muted() && !red() && !lnp_nsv_lost(), "DRUMS: muted, nothing unsaved (%d)", red());
    lnp_load_now(other), frames(5), lnp_load_now(bk), frames(5);
    CHECK(!lnp_drums_muted(), "another bank and back: the bank's drums");
    lnp_drums_mute_toggle(), frames(5), lnp_save_bank();
    CHECK(!strcmp(ui.msg, "BANK SAVED") && !lnp_mq2[0] && lnp_drums_muted(), "SAVE on STAGE: %s, %s; still muted", ui.msg, lnp_mq2);
    bank();
    CHECK(!lnp_drums_muted() && !red(), ".. the mute not kept");
    for (i = 0; i < 2u; i++) {                           /* GROOVE: muted, then on again */
        for (p = 0; p < NELEM(PAGES) && PAGES[p].graph != GR_LGRV; p++)
            ;
        lnp_stage = 0, ui.home = 0, lnp_open_graph(GR_LGRV), frames(3);
        CHECK(lnp_on_groove(), "GROOVE on the screen");
        lnp_drums_mute_toggle(), frames(3);
        CHECK(!red(), "GROOVE, DRUMS: nothing unsaved");
        lnp_save_bank();
        CHECK(!strcmp(ui.msg, "BANK SAVED") && !strcmp(lnp_mq2, i ? "IT STARTS DRUMS ON" : "IT STARTS DRUMS MUTED"),
              "SAVE on GROOVE: %s, %s", ui.msg, lnp_mq2);
        lnp_save_bank();
        CHECK(!lnp_mq2[0], "again: the bank alone (%s)", lnp_mq2);
        lnp_stage = 1, bank();
        CHECK(lnp_drums_muted() == !i && !red(), "it starts so");
    }
    lnp_scn[0].drum = 0, lnp_set_touch(), lnp_set_save(), bank();
    CHECK(lnp_drums_muted() && !red(), "a bank with its drums OFF");
    for (i = 0; i < 3u; i++) {
        lnp_drums_mute_toggle(), frames(300);
        CHECK(lnp_drums_muted() == (i & 1u) && !lnp_scn[0].drum && !lnp_set_dirty && !red(), "OFF, DRUMS %u: the bank as it was", i);
    }
    lnp_load_now(other), frames(5), lnp_load_now(bk), frames(5);
    CHECK(lnp_drums_muted(), "OFF, on, another bank and back: OFF");
    /* 3. */
    lnp_scn[0].drum = 1, bank(), lnp_drums_mute(0), frames(400);
    for (i = 0; i < 6u; i++) {                           /* heard, muted, recording, SYNC, CLOCK out, muted again */
        fm1_ms += 6000, frames(1);
        song.playing = 1, song.rec = i == 2u, song.g[G_SYNC] = i == 3u, song.g[G_CLKOUT] = i == 4u;
        lights_sync = (uint8_t)song.g[G_SYNC], midi_set[9] = (uint8_t)song.g[G_CLKOUT], settings_later = 0;
        TDRUM->p[P_MUTE] = i != 0u;
        for (e = 0; e < 200u && !(audio_quiet() && AUDIO_OUT_QUIET()); e++)
            audio_blocks(20), fm1_ms += 16;
        fm1_ms += 6000, bank_last = (uint8_t)(bk + 1u), place_last = (uint8_t)(i + 1u), g = wr();
        for (e = 0; e < 10u; e++)
            sections_flush(), fm1_ms += 1000;
        CHECK((wr() != g) == (i == 1u || i == 5u), "running, case %u: %u written", i, wr() - g);
    }
    printf("lnp_red26: %s (%u sounds)\n", fails ? "FAIL" : "ok", nt);
    return fails != 0;
}
