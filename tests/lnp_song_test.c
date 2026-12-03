/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF songs and setlist (firmware/src/lnp_song.c) on the editor harness's RAM flash (tests/editor_host.c):
 *   - a song keeps every track's sound, BPM, swing, key, scale and time; loading it brings them back
 *   - 27 songs in 9 banks, each save touching only its bank; every flash access inside USR4's old area
 *   - the setlist survives a power cycle; an erased song leaves the set
 *   - a song asked for while playing waits for STOP (CUE)
 *   - the pages: random knobs on SETLIST / SONG / SONGS and the stage screen keep every value in range */
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_song: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }

static void set_sound(uint32_t t, uint32_t eng, uint32_t preset)
{
    set_engine_of(&trk[t], eng);
    apply_preset_to(&trk[t], preset);
    trk[t].engine = trk[t].eng_req;
}

static void open_page(uint8_t graph)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].graph == graph) {
            open_family(PAGES[i].fam);
            ui.page = (uint8_t)i;
            ui.fam_last[PAGES[i].fam] = (uint8_t)i;
            page_entered();
            ui.force = 1;
        }
    frames(2);
}

int main(void)
{
    int16_t keep[NTRK][P_COUNT];
    uint8_t eng[NTRK];
    uint32_t i, k, before;
    char why[160];
    harness_init();
    frames(5);

    /* a song: the tracks as they are */
    set_sound(0, 2, 3);
    set_sound(1, 5, 1);
    trk[2].p[P_LEVEL] = 77;
    trk[0].p[P_ROOT] = 2;
    trk[1].p[P_ROOT] = 2;
    trk[2].p[P_ROOT] = 2;
    trk[0].p[P_SCALE] = 2;
    trk[1].p[P_SCALE] = 2;
    trk[2].p[P_SCALE] = 2;
    TDRUM->p[P_E0] = 3;
    song.g[G_BPM] = 128;
    song.g[G_SWING] = 20;
    lnp_sig_now = 4;
    for (k = 0; k < NTRK; k++) {
        memcpy(keep[k], trk[k].p, sizeof keep[k]);
        eng[k] = trk[k].eng_req;
    }
    before = fl_bad;
    CHECK(lnp_put(4, 1) == 0, "save song 5");
    CHECK(lnp_used(4) && !lnp_used(3) && !lnp_used(5), "only song 5 is used");

    /* something else, then the song back */
    set_sound(0, 7, 0);
    set_sound(1, 0, 0);
    trk[2].p[P_LEVEL] = 10;
    TDRUM->p[P_E0] = 0;
    song.g[G_BPM] = 90;
    song.g[G_SWING] = 0;
    lnp_sig_now = 0;
    for (k = 0; k < NPART; k++)
        trk[k].p[P_ROOT] = 0;
    lnp_go(4);
    frames(30);                                          /* (the engine switch fades) */
    for (k = 0; k < NPART; k++) {
        CHECK(trk[k].eng_req == eng[k], "track %u engine %u, want %u", k, trk[k].eng_req, eng[k]);
        for (i = 0; i < P_COUNT; i++)
            if (!param_kept(i) || i == P_LEVEL || i == P_PAN || i == P_MUTE)
                CHECK(trk[k].p[i] == keep[k][i], "track %u p[%u] = %d, want %d", k, i, trk[k].p[i], keep[k][i]);
    }
    CHECK(TDRUM->p[P_E0] == 3, "the drum kit back (%d)", TDRUM->p[P_E0]);
    CHECK(song.g[G_BPM] == 128 && song.g[G_SWING] == 20, "BPM %d swing %d", song.g[G_BPM], song.g[G_SWING]);
    CHECK(lnp_sig_now == 4 && lnp_cur == 4, "time %u, current %u", lnp_sig_now, lnp_cur);
    CHECK(params_check(why, sizeof why), "after a load: %s", why);

    /* every slot, each in its bank; the other songs untouched */
    for (k = 0; k < LNP_SONGS; k++) {
        song.g[G_BPM] = (int16_t)(60 + k);
        CHECK(lnp_put(k, 1) == 0, "save song %u", k + 1);
    }
    for (k = 0; k < LNP_SONGS; k++)
        CHECK(lnp_used(k) && lnp_song(k)->bpm == (int16_t)(60 + k), "song %u bpm %d", k + 1, lnp_song(k)->bpm);
    CHECK(fl_bad == before, "a flash access outside the store ranges");
    for (i = 0x97000u; i < 0xE7000u; i += 0x1000u)       /* (nothing below USR4's old area: projects, samples, presets) */
        if (i < 0xDC000u || i >= 0xE0000u) {
            uint32_t j, w = 0;
            for (j = 0; j < 0x1000u; j++)
                w |= nor[i + j] != 0xFFu;
            if (i >= 0xA0000u && i < 0xDC000u)
                CHECK(!w, "sector %05X (user samples) written", i);
        }

    /* the setlist: the saves added them (lnp_set_add is the page's); through a power cycle */
    lnp_set.n = 0;
    lnp_set.slot[lnp_set.n++] = 4;
    lnp_set.slot[lnp_set.n++] = 26;
    lnp_set.slot[lnp_set.n++] = 0;
    lnp_set_touch();
    fm1_ms += 2000;
    lnp_poll();
    CHECK(!lnp_set_dirty, "setlist saved when quiet");
    memset(&lnp_set, 0, sizeof lnp_set);
    lnp_boot();
    CHECK(lnp_set.n == 3 && lnp_set.slot[0] == 4 && lnp_set.slot[1] == 26 && lnp_set.slot[2] == 0, "setlist after boot: %u",
          lnp_set.n);
    CHECK(lnp_used(26) && lnp_song(26)->bpm == 86, "songs after boot");

    /* an erased song leaves the set */
    CHECK(lnp_put(26, 0) == 0 && !lnp_used(26), "erase song 27");
    lnp_set_clean();
    CHECK(lnp_set.n == 2 && lnp_set.slot[1] == 0, "the set without it");

    /* CUE: while playing a song waits; at STOP it loads */
    lnp_load_now(4);
    song.playing = 1;
    lnp_go(0);
    frames(3);
    CHECK(lnp_cur == 4 && lnp_cue == 0, "cued while playing (cur %u cue %u)", lnp_cur, lnp_cue);
    song.playing = 0;
    frames(3);
    CHECK(lnp_cur == 0 && lnp_cue == LNP_NONE, "loaded at stop (cur %u)", lnp_cur);

    /* the stage: EDIT / GLO walk the set */
    lnp_stage = 1;
    lnp_step(-1);
    CHECK(lnp_cur == 4, "stage: previous (%u)", lnp_cur);
    lnp_step(1);
    CHECK(lnp_cur == 0, "stage: next (%u)", lnp_cur);
    lnp_step(1);
    CHECK(lnp_cur == 0, "stage: the end of the set stays (%u)", lnp_cur);
    frames(2);
    lnp_stage = 0;

    /* the pages, turned at random (GO buttons too): values in range, the set clean */
    srand(7);
    for (i = 0; i < 6000u; i++) {
        static const uint8_t G[3] = {GR_LSET, GR_LSONG, GR_LLIB};
        if (i % 200u == 0u)
            open_page(G[(i / 200u) % 3u]);
        encs[panel.enc[EN_K1 + (uint32_t)rand() % 4u]] += (rand() % 7) - 3;
        if (rand() % 50 == 0)
            song.playing ^= 1u;
        if (rand() % 300 == 0) {
            lnp_stage = 1;
            frames(1);
            lnp_stage_tap(rand() % 2 ? LY_ERASE : LY_MIX);
            lnp_stage = 0;
        }
        frames(1);
        if (!params_check(why, sizeof why)) {
            CHECK(0, "fuzz %u: %s", i, why);
            break;
        }
        for (k = 0; k < lnp_set.n; k++)
            if (lnp_set.slot[k] >= LNP_SONGS || !lnp_used(lnp_set.slot[k])) {
                CHECK(0, "fuzz %u: set position %u holds %u", i, k, lnp_set.slot[k]);
                break;
            }
        CHECK(song.g[G_BPM] >= GP[G_BPM].min && song.g[G_BPM] <= GP[G_BPM].max && lnp_sig_now < LNP_NSIG &&
              lnp_pos <= lnp_set.n && lnp_slot < LNP_SONGS, "fuzz %u: page state", i);
    }
    CHECK(fl_bad == before, "a flash access outside the store ranges (fuzz)");
    song.playing = 0;
    frames(5);
    printf("lnp_song: %s (%u songs, set of %u, %u erases)\n", fails ? "FAILED" : "ok", (unsigned)LNP_SONGS,
           (unsigned)lnp_set.n, (unsigned)fl_erases);
    return fails ? 1 : 0;
}
