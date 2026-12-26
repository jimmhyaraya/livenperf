/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.3 (Jim 2026-12-19): a first installation ships 3 example banks, on the editor harness's RAM flash:
 *   - a unit with nothing stored: MYGIRLS, MYATUN, MYMILA in songs 1..3 and in the setlist in that order; each with
 *     the drums on and a groove in PART A (never 0, KEYS: the bank's own grid, empty, silent), its own kit and tempo,
 *     its sounds none of the others'; it boots on MYGIRLS; each loaded has its groove in the drum steps PLAY runs
 *   - a second power-on writes nothing
 *   - an upgrade (a unit with banks or a setlist from an older version) keeps them as they are: nothing written, no
 *     factory bank added: a 2.2 unit with MY ATUN alone (edited), songs without a setlist object, a setlist object
 *     with every song erased
 * Built for the FM-1 and the SMK-37 (-DBOARD_SMK37=1). */
#define LNP_ATUN 1
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_fbank: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static uint32_t used_n(void) { uint32_t k, n = 0; for (k = 0; k < LNP_SONGS; k++) n += lnp_used(k) ? 1u : 0u; return n; }
static uint32_t drum_hits(void)
{
    uint32_t k, hits = 0;
    for (k = 0; k < 16u; k++)
        hits += dstep_mask(&trk[TRK_DRUM].dstep[k]) != 0u;
    return hits;
}
static void load_check(uint32_t k, const char *nm)       /* bank k loaded: its groove in the drum steps PLAY runs */
{
    lnp_load_now(k);
    frames(3);
    CHECK(lnp_cur == k, "%s loaded (%u)", nm, lnp_cur);
    CHECK((lnp_scn[0].drum & 1u) && lnp_scn_groove(&lnp_scn[0]) != 0u && drum_hits() >= 4u && !lnp_drums_muted() &&
              !LNP_KIT_OFF((uint32_t)TDRUM->p[P_E0]) && TDRUM->p[P_E0] == LNP_SP(&lnp_song(k)->snd[LNP_PL_DRUM], P_E0),
          "%s: its groove in the drum steps (%u), its kit (%d) loaded, not muted", nm, drum_hits(), TDRUM->p[P_E0]);
}

int main(void)
{
    static const char *const NM[3] = {"MYGIRLS", "MYATUN", "MYMILA"};
    static const char *const GRV[3] = {"POP", "ROCK", "FUNK"};
    static const int BPM[3] = {104, 100, 112};
    uint32_t k, i, j, sets, kit[3], prs = 0;
    uint16_t ref[3][LNP_SNDS];
    harness_init();
    CHECK(flash_ok, "the harness's flash known");
    frames(5);

    /* 1. a first installation: 3 banks, in this order */
    CHECK(used_n() == 3u && lnp_set.n == 3u, "3 banks stored, 3 in the set (%u, %u)", used_n(), (unsigned)lnp_set.n);
    for (k = 0; k < 3u; k++) {
        const lnp_song_t *s = lnp_song(k);
        const lnp_scn_t *sc = lnp_scn_of(k);
        char nm[13], g[12];
        lnp_name(k, nm);
        CHECK(lnp_used(k) && s && !strcmp(nm, NM[k]) && strlen(s->name) < 12u, "bank %u: %s (%s)", k + 1u, NM[k], nm);
        CHECK(lnp_set.slot[k] == k, "the set's %u: bank %u (%u)", k + 1u, k + 1u, (unsigned)lnp_set.slot[k]);
        CHECK(sc && sc[0].used == LNP_SCN_USED && (sc[0].drum & 1u) && lnp_scn_groove(&sc[0]) != 0u,
              "%s: its PART A stored, the drums on, a groove (%u)", NM[k], sc ? (unsigned)sc[0].drum : 0u);
        if (sc) {
            lnp_groove_name(lnp_scn_groove(&sc[0]), g);
            CHECK(!strcmp(g, GRV[k]), "%s: the groove %s (%s)", NM[k], GRV[k], g);
            CHECK(!strncmp(sc[0].name, "PART A", 6) && sc[0].snd[0] == 0u && sc[0].snd[1] == 3u && sc[0].snd[2] == 4u,
                  "%s: PART A on places 1, 4, 5 (%u %u %u)", NM[k], sc[0].snd[0], sc[0].snd[1], sc[0].snd[2]);
            for (i = 0; i < 3u; i++)
                CHECK(lnp_snd_kind(s, sc[0].snd[i]) == LNP_SND_PART, "%s: PART A's track %u has a sound", NM[k], i + 1u);
        }
        CHECK(s && s->bpm == BPM[k], "%s: %d BPM (%d)", NM[k], BPM[k], s ? s->bpm : 0);
        kit[k] = s ? (uint32_t)LNP_SP(&s->snd[LNP_PL_DRUM], P_E0) : 0u;
        CHECK(s && s->snd[LNP_PL_DRUM].kind == LNP_SND_DRUM && kit[k] < DRUM_KITS && !LNP_KIT_OFF(kit[k]),
              "%s: its own drums, a kit that plays (%u)", NM[k], kit[k]);
        for (i = 0; i < LNP_SNDS; i++) {                 /* (15 sounds by reference, place 16 free) */
            ref[k][i] = 0xFFFFu;
            CHECK(s && lnp_snd_kind(s, i) == (i == LNP_SNDS - 1u ? LNP_SND_EMPTY : LNP_SND_PART) && !lnp_su(&s->snd[i]),
                  "%s: sound %u's kind", NM[k], i + 1u);
            if (s && lnp_snd_kind(s, i) == LNP_SND_PART)
                ref[k][i] = (uint16_t)(s->snd[i].engine << 8 | s->snd[i].preset), prs++;
        }
    }
    CHECK(prs == 45u, "45 sounds: none of the factory names missing (%u)", prs);
    CHECK(kit[0] != kit[1] && kit[1] != kit[2] && kit[0] != kit[2], "a kit each (%u %u %u)", kit[0], kit[1], kit[2]);
    for (k = 0; k < 3u; k++)                             /* (no sound in two banks) */
        for (i = 0; i < LNP_SNDS; i++)
            for (j = 0; ref[k][i] != 0xFFFFu && j < 3u * LNP_SNDS; j++)
                if (j != k * LNP_SNDS + i)
                    CHECK(ref[j / LNP_SNDS][j % LNP_SNDS] != ref[k][i], "%s's sound %u again in %s's %u", NM[k], i + 1u,
                          NM[j / LNP_SNDS], j % LNP_SNDS + 1u);
    {
        const lnp_song_t *s = lnp_song(1);               /* (MYATUN: 0.7's MY ATUN, renamed) */
        char nm[16];
        lnp_load_now(1);
        lnp_snd_label(nm, 1, 0);
        CHECK(s && !strncmp(nm, "TINE EP", 8) && kit[1] == DRUM_SAMPLED + 3u, "MYATUN: TINE EP first, the kit 80S (%s)", nm);
    }

    /* the unit boots on the set's first, MYGIRLS, with PART A as stored */
    lnp_boot();
    frames(3);
    CHECK(lnp_cur == 0u && lnp_stage && !lnp_show, "boots on MYGIRLS (%u)", lnp_cur);
    CHECK((lnp_scn[0].drum & 1u) && lnp_scn_groove(&lnp_scn[0]) != 0u && lnp_tsnd[0] == 0u,
          "MYGIRLS loaded: the drums on, its groove (%u)", (unsigned)lnp_scn[0].drum);
    for (k = 0; k < 3u; k++)
        load_check(k, NM[k]);

    /* 2. a second power-on: nothing written, nothing made again */
    sets = fl_erases + fl_progs;
    lnp_boot();
    frames(3);
    CHECK(fl_erases + fl_progs == sets && used_n() == 3u && lnp_set.n == 3u, "reboot: no bank made again, nothing written");

    /* 3. an upgrade from 2.2: MY ATUN alone, edited by its owner (120 BPM, KEYS in PART A): kept as it is */
    {
        lnp_song_t *w;
        for (k = 2u; k >= 1u; k--) {                     /* (an empty record: lnp_w_c5 writes zeros) */
            w = lnp_wget(k);
            memset(w, 0, sizeof *w);
            CHECK(lnp_wput(k) == 0, "setup: song %u erased", k + 1u);
        }
        w = lnp_wget(0);
        memset(w->name, 0, sizeof w->name);
        memcpy(w->name, "MY ATUN", 7);
        w->bpm = 120;
        CHECK(lnp_wput(0) == 0, "setup: MY ATUN");
        lnp_cur = LNP_NONE;
        lnp_scn_pn = 0;
        lnp_set.n = 1, lnp_set.slot[0] = 0;
        lnp_scn_default(lnp_scn_pd[0]);                  /* (its PART A: the drums on, KEYS: no groove) */
        lnp_scn_pk[0] = 0, lnp_scn_pn = 1;
        lnp_set_save();
        sets = fl_erases + fl_progs;
        lnp_boot();
        frames(3);
        {
            char nm[13];
            const lnp_scn_t *sc = lnp_scn_of(0);
            lnp_name(0, nm);
            CHECK(fl_erases + fl_progs == sets, "2.2's MY ATUN: nothing written at the power-on");
            CHECK(used_n() == 1u && lnp_set.n == 1u && !strcmp(nm, "MY ATUN") && lnp_song(0)->bpm == 120 &&
                      sc && sc[0].drum == 1u, "2.2's MY ATUN kept as its owner left it (%u songs, %s, %d BPM)", used_n(), nm,
                  lnp_song(0)->bpm);
        }
    }
    /* 4. songs with no setlist object (its both copies gone): no bank added */
    {
        st_erase(st_sector(OBJ_SETLIST, 0));
        st_erase(st_sector(OBJ_SETLIST, 1));
        lnp_setobj_find();
        CHECK(!lnp_setobj_xip, "setup: no setlist object");
        sets = fl_erases + fl_progs;
        lnp_boot();
        frames(3);
        CHECK(fl_erases + fl_progs == sets && used_n() == 1u && lnp_used(0) && !lnp_used(1),
              "songs without a setlist: no factory bank (%u songs)", used_n());
    }
    /* 5. a setlist object with every song erased: the owner's choice, kept (no bank added) */
    {
        lnp_song_t *w = lnp_wget(0);
        memset(w, 0, sizeof *w);
        CHECK(lnp_wput(0) == 0, "setup: song 1 erased");
        lnp_cur = LNP_NONE, lnp_scn_pn = 0;
        lnp_set.n = 0;
        lnp_set_save();
        CHECK(lnp_setobj_xip && !used_n(), "setup: a setlist object, no song");
        sets = fl_erases + fl_progs;
        lnp_boot();
        frames(3);
        CHECK(fl_erases + fl_progs == sets && !used_n() && !lnp_set.n, "every song erased: none made again (%u)", used_n());
    }
    /* 6. a flash as new again (a RESET): the 3 banks again */
    {
        memset(nor, 0xFF, sizeof nor);
        persist_boot();
        lnp_boot();
        frames(3);
        CHECK(used_n() == 3u && lnp_set.n == 3u && lnp_cur == 0u, "a flash as new: the 3 banks again, on MYGIRLS (%u)",
              used_n());
    }
    if (fails)
        printf("lnp_fbank %s: FAIL (%d failures)\n", BOARD_SMK37 ? "smk" : "fm1", fails);
    else
        printf("lnp_fbank %s: ok (MYGIRLS, MYATUN, MYMILA: in the set in order, drums on with POP / ROCK / FUNK, 45 sounds "
               "none shared; reboot and upgrades: nothing written, the owner's banks kept)\n", BOARD_SMK37 ? "smk" : "fm1");
    return fails ? 1 : 0;
}
