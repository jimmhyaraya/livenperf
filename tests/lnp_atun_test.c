/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 0.7 quick start ("tocar al tiro", Product Owner / Jim 2026-12-08) on the editor harness's RAM flash:
 *   - a unit with nothing stored boots on the factory song MY ATUN (lnp_atun, lnp_parts.c): the set's only song,
 *     7 sounds of its own (the drums the 7th) and 9 factory sounds by reference, PART A on sounds 1, 4 and 5
 *     (2.3, Jim 2026-12-19: 3 factory banks, MYGIRLS, MYATUN (was MY ATUN), MYMILA, the set in that order; it boots
 *     on MYGIRLS, the same shape: 15 sounds by reference, place 16 free; tests/lnp_fbank_test.c checks the three)
 *   - a second boot does not make it again; the power-on hint HOLD EDIT FOR SOUNDS (never in Show)
 *   - EDIT held 1 s: LIBRARY; KNOB 4 picks where SAVE stores (SONG 1..16, USER); SAVE asks in a box, SAVE again
 *     stores, HOME says NOT STORED; the drums only in 1..7; stopped only
 * (the SMK-37's pads on SOUNDS as new, remembered in the setlist's ext[6]: the host harness is the FM-1's only;
 *  on the hardware, QA) */
#define LNP_ATUN 1
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_atun: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static void hold_btn(uint32_t b, int down)
{
    if (down) {
        fm1_in.buttons |= 1u << panel.btn[b];
        edges_btn |= 1u << panel.btn[b];
    } else {
        fm1_in.buttons &= ~(1u << panel.btn[b]);
    }
}
static void press(uint32_t b) { hold_btn(b, 1); frames(3); hold_btn(b, 0); frames(3); }
static void hold_edit(uint32_t ms)
{
    uint32_t t0 = fm1_ms;
    hold_btn(B_EDIT, 1);
    while (fm1_ms - t0 < ms)
        frames(1);
    hold_btn(B_EDIT, 0);
    frames(3);
}
/* the selected track with user preset k loaded, into *d: on another track of trk[] for a moment (up_load_to indexes its
 * track in trk[]; a copy outside it shifted by a huge index, Auditor M3) */
static void up_peek(track_t *d, uint32_t k)
{
    uint32_t x = (song.sel + 1u) % NPART;
    static track_t keep;
    memcpy(&keep, &trk[x], sizeof keep);
    memcpy(&trk[x], TSEL, sizeof keep);
    up_load_to(&trk[x], k);
    memcpy(d, &trk[x], sizeof *d);
    memcpy(&trk[x], &keep, sizeof keep);
}
static void knob4(int32_t d) { encs[panel.enc[EN_K4]] += d; frames(2); }
static void row_to(uint32_t v)                           /* (1.4.1) BROWSE: KNOB 1 until row v (the rows shown) */
{
    uint32_t i;
    for (i = 0; i < 900u && lnp_bsel != v; i++) {
        encs[panel.enc[EN_K1]] += lnp_bsel < v ? 1 : -1;
        frames(3);
    }
}
static void act_to(uint32_t a)                          /* KNOB 4 until action a */
{
    uint32_t i;
    for (i = 0; i < 20u && lnp_act != a; i++)
        knob4(lnp_act < a ? 1 : -1);
}
static void dest1(uint32_t n)                           /* (1.4) SEND TO: KNOB 1 until the destination is n */
{
    uint32_t i;
    for (i = 0; i < 900u && lnp_ldst() != n; i++) {
        encs[panel.enc[EN_K1]] += lnp_ldst() < n ? 1 : -1;
        frames(2);
    }
}
static void to_send(uint32_t r)                          /* (1.4.1) USE: PUT ON, KNOB 1 on row r (3 OTHER PLACE, 4 USER), SAVE */
{
    uint32_t i;
    r = LNP_PON_NPL + r - 3u;                            /* (2.0: after the 16 places) */
    press(B_SAVE);
    for (i = 0; i < 40u && lnp_pon_on() && lnp_pon_row != r; i++) {
        encs[panel.enc[EN_K1]] += lnp_pon_row < r ? 1 : -1;
        frames(2);
    }
    press(B_SAVE);
}
static uint32_t first_free(void) { uint32_t k = 0; while (k < UP_SLOTS && up_used(k)) k++; return k; }
int main(void)
{
    const lnp_song_t *s;
    uint32_t i, sets;
    harness_init();
    CHECK(flash_ok, "the harness's flash known");
    CHECK(strcmp(ui.msg, "SAVE: BANK PRESETS") == 0 && ui.msg_t >= 90u,   /* (2.2: was SAVE: ALL PRESETS) */ "power-on: the hint (%s, %u)", ui.msg,   /* (2.1) */
          (unsigned)ui.msg_t);
    frames(5);

    /* the factory song */
    s = lnp_song(0);
    CHECK(lnp_used(0) && s && !strncmp(s->name, "MYGIRLS", 8), "MYGIRLS in song 1 (2.3; MY ATUN alone before)");
    CHECK(lnp_used(1) && lnp_song(1) && !strncmp(lnp_song(1)->name, "MYATUN", 7), "MYATUN in song 2 (2.3)");
    CHECK(lnp_used(2) && lnp_song(2) && !strncmp(lnp_song(2)->name, "MYMILA", 7), "MYMILA in song 3 (2.3)");
    for (i = 3; i < LNP_SONGS; i++)
        CHECK(!lnp_used(i), "only songs 1..3 (%u used)", (unsigned)i);
    CHECK(lnp_set.n == 3u && lnp_set.slot[0] == 0u && lnp_set.slot[1] == 1u && lnp_set.slot[2] == 2u,
          "the set: MYGIRLS, MYATUN, MYMILA (%u)", (unsigned)lnp_set.n);
    CHECK(lnp_cur == 0u && lnp_stage && !lnp_show, "boots on it, STAGE, rehearsal (%u)", (unsigned)lnp_cur);
    for (i = 0; i < LNP_SNDS; i++)                      /* (2.0: 15 factory references in a row, place 16 free) */
        CHECK(lnp_snd_kind(s, i) == (i == LNP_SNDS - 1u ? LNP_SND_EMPTY : LNP_SND_PART) && !lnp_su(&s->snd[i]),
              "sound %u's kind", (unsigned)i + 1u);
    CHECK(s->snd[LNP_PL_DRUM].kind == LNP_SND_DRUM, "2.0: the song's own drums");
    {
        char nm[16];
        lnp_snd_label(nm, 1, 0);                         /* (1.4.1: the preset's name, the song keeps none) */
        CHECK(!strncmp(nm, "TINE EP", 8), "MYATUN's sound 1 TINE EP (%s)", nm);   /* (2.3: song 2) */
        CHECK(s->snd[0].kind == LNP_SND_PART && !strcmp(ENGINES[s->snd[0].engine]->presets[s->snd[0].preset].name,
                                                         "DIGI PIANO"), "MYGIRLS's sound 1 DIGI PIANO (2.3)");
    }
    CHECK(lnp_tsnd[0] == 0u && (!lnp_parts_on || (lnp_tsnd[1] == 3u && lnp_tsnd[2] == 4u)) && lnp_drum_snd == LNP_PL_DRUM,
          "PART A: sound 1 (with parts: 4, 5), the song's drums (%u %u %u)", lnp_tsnd[0], lnp_tsnd[1], lnp_tsnd[2]);
    CHECK(!strncmp(lnp_scn[0].name, "PART A", 6), "the part's name");
    {   /* (1.4.5, Jim) PLAY on the factory song: the drums play (its part: the groove ROCK, 2.0, Jim 2026-12-17; it was
         * POP), its kit loaded: 80S, not muted. (2.3: it boots on MYGIRLS: POP on DISCO; MYATUN keeps ROCK on 80S) */
        char g[12];
        uint32_t k, hits = 0;
        lnp_groove_name(lnp_scn_groove(&lnp_scn[0]), g);
        for (k = 0; k < 16u; k++)
            hits += dstep_mask(&trk[TRK_DRUM].dstep[k]) != 0u;
        CHECK((lnp_scn[0].drum & 1u) && !strcmp(g, "POP") && hits >= 8u, "PART A: the drums on, POP (%s, %u steps)", g,
              (unsigned)hits);
        CHECK(s->snd[LNP_PL_DRUM].kind == LNP_SND_DRUM && LNP_SP(&s->snd[LNP_PL_DRUM], P_E0) == DRUM_SAMPLED + 15u &&
              TDRUM->p[P_E0] == DRUM_SAMPLED + 15u && !strcmp(DRUM_KIT_NAMES[TDRUM->p[P_E0]], "DISCO") &&
              !LNP_KIT_OFF((uint32_t)TDRUM->p[P_E0]) && !lnp_drums_muted(),
              "the song's kit: DISCO, loaded, not muted (%d, %d)", LNP_SP(&s->snd[LNP_PL_DRUM], P_E0), TDRUM->p[P_E0]);
        CHECK(LNP_SP(&lnp_song(1)->snd[LNP_PL_DRUM], P_E0) == LNP_ATUN_KIT &&
              !strcmp(DRUM_KIT_NAMES[LNP_ATUN_KIT], "80S"), "MYATUN's kit: 80S (2.3: song 2)");
    }
    CHECK(song.g[G_BPM] == 104 && lnp_song(1)->bpm == 100, "104 BPM (MYATUN 100) (%d)", song.g[G_BPM]);
    /* a second power-on: not made again, no second song */
    sets = fl_erases;
    lnp_boot();
    frames(3);
    CHECK(fl_erases == sets && lnp_set.n == 3u && !lnp_used(3), "reboot: the factory banks not made again");

    /* (1.4.1, Jim 2026-12-13) EDIT held 1 s: BROWSE (LIBRARY and USER as one) on the track's sound; a tap does not */
    go_home();
    frames(3);
    song.sel = 0;
    press(B_EDIT);
    CHECK(cur_page()->graph != GR_BROWSE, "EDIT tapped: not BROWSE");
    go_home();
    frames(3);
    hold_edit(1100);
    CHECK(cur_page()->graph == GR_BROWSE && !lnp_btype && !lnp_lib_eng && lnp_bsel < LNP_BN &&
              lnp_bsid(lnp_bsel) == lnp_btsid() && !lnp_act && lnp_acts() && lnp_acts()->g == GR_BRWF,
          "EDIT held 1 s: BROWSE, ALL, on the track's sound, KNOB 4 USE (%u %u)", cur_page()->graph, lnp_bsel);
    CHECK(!strcmp(cur_page()->title, "ALL PRESETS"), "the page: ALL PRESETS (2.2; PRESETS in 2.1, BROWSE before) (%s)",
          cur_page()->title);

    /* (2.0, coordinator 2026-12-17) USE: PUT ON, the song's 16 places (the one holding the sound heard first), OTHER
     * SONG..., USER...; KNOB 2, 3 nothing; HOME back */
    press(B_SAVE);
    {
        char nm[16], n2[16];
        CHECK(lnp_pon_on() == LNP_PON_BRW && lnp_pon_row == lnp_tsnd[song.sel] && lnp_pon_rows() == LNP_PON_NPL + 2u &&
                  lnp_acts() && lnp_acts()->g == GR_PON, "USE, SAVE: PUT ON, on the place it is in (%u)", lnp_pon_row);
        lnp_pon_label(nm, 1);
        snprintf(n2, sizeof n2, "%s", ENGINES[lnp_song(lnp_cur)->snd[1].engine]->presets[lnp_song(lnp_cur)->snd[1].preset].name);
                                                         /* (2.3: the preset's whole name, BALLAD EP: the 8 of lnp_snd_label
                                                          * were MY ATUN's STAGE EP's whole name) */
        CHECK(!strcmp(lnp_pon_tag(1), "2") && !strcmp(lnp_pon_tag(15), "16") && !strcmp(nm, n2) &&
                  !strcmp(lnp_pon_tag(LNP_PON_NPL), "OTHER BANK..."),
              "PUT ON: place 2 with what it holds, 16, OTHER BANK... (%s)", nm);
        encs[panel.enc[EN_K2]] += 1;
        encs[panel.enc[EN_K3]] += 1;
        frames(3);
        CHECK(!lnp_btype && !lnp_lib_eng && lnp_pon_on() && song.sel == 0u, "PUT ON: KNOB 2, 3 do nothing");
        press(B_HOME);
        CHECK(!lnp_pon_src && cur_page()->graph == GR_BROWSE && !strcmp(ui.msg, "NOT PUT IN BANK"), "PUT ON, HOME: %s", ui.msg);
    }
    /* OTHER PLACE...: SEND TO, on the song's sound the track plays; KNOB 1 where; a taken place SAVE twice; HOME NOT SENT */
    to_send(3);
    CHECK(lnp_usub_on() == 1u && lnp_ldst() == lnp_tsnd[0], "USE, SAVE: SEND TO, TO the track's sound (%u)",
          (unsigned)lnp_ldst());
    dest1(1);
    CHECK(lnp_ldst() == 1u, "KNOB 1: SONG 2 (%u)", (unsigned)lnp_ldst());
    encs[panel.enc[EN_K2]] += 1;
    encs[panel.enc[EN_K3]] += 1;
    frames(3);
    CHECK(!lnp_btype && !lnp_lib_eng && lnp_usub_on() == 1u, "SEND TO: KNOB 2, 3 do nothing");
    press(B_SAVE);
    CHECK(lnp_lconf && lnp_usub_on() == 1u, "SAVE once, a taken place: asks");
    press(B_HOME);
    CHECK(!lnp_usub && !lnp_lconf && cur_page()->graph == GR_BROWSE && !strcmp(ui.msg, "NOT SENT"), "HOME: %s", ui.msg);
    sets = fl_erases;
    to_send(3);
    dest1(1);
    press(B_SAVE);
    press(B_SAVE);
    s = lnp_song(0);
    CHECK(fl_erases != sets && !strcmp(ui.msg, "PRESET STORED") && cur_page()->graph == GR_LSND && lnp_snd_sel == 1u,
          "SAVE twice: stored in SONG 2, SOUNDS on it (%s)", ui.msg);
    CHECK(s->snd[1].engine == trk[0].eng_req, "sound 2 is the track's (%u, %u)", s->snd[1].engine, trk[0].eng_req);

    /* USE into USER: the first free, at once; KNOB 1 on to the last slot */
    hold_edit(1100);
    to_send(4);
    dest1(LNP_LDST_USER);
    CHECK(lnp_ldst() == LNP_LDST_USER, "KNOB 1 into USER: the first free, U01 (%u)", (unsigned)lnp_ldst());
    press(B_SAVE);
    CHECK(!strcmp(ui.msg, "SAVED AS U01") && !lnp_usub, "USER: %s", ui.msg);
    to_send(4);
    dest1(LNP_LDST_USER + 1u);
    CHECK(lnp_ldst() == LNP_LDST_USER + 1u, "SEND TO again: U02, the first free (%u)", (unsigned)lnp_ldst());
    dest1(LNP_LDST_USER);
    press(B_SAVE);
    CHECK(lnp_lconf, "U01, taken: SAVE asks");
    press(B_SAVE);
    CHECK(!strcmp(ui.msg, "REPLACED U01") && !up_used(1), "SAVE again: %s, U02 still free", ui.msg);
    to_send(4);
    dest1(LNP_LDST_END - 1u);
    CHECK(lnp_ldst() == LNP_LDST_END - 1u && LNP_LDST_END - LNP_LDST_USER == UP_SLOTS && UP_SLOTS == 504u,
          "KNOB 1 on to U546 (1.4.1: 42 a bank, 13 banks) (%u)", (unsigned)lnp_ldst());
    press(B_HOME);

    /* (1.0, Jim on the Pro) the sound heard goes to USER under its own name; two in a row stay two; back on BROWSE,
     * the row where it was, heard again */
    {
        uint32_t k, eng, pre, v, u;
        int16_t p5;
        char want[16], nm[16];
        for (k = 0; k < 2u; k++) {
            hold_edit(1100);
            encs[panel.enc[EN_K1]] += 7 + 5 * (int32_t)k;
            frames(3);
            v = lnp_bsel;
            eng = TSEL->eng_req, pre = TSEL->preset, p5 = TSEL->p[5];
            CHECK(lnp_bsid(v) == lnp_btsid(), "KNOB 1: the row heard (%u)", v);
            str_cpy(want, ENGINES[eng]->presets[pre % ENGINES[eng]->npresets].name, 16);
            to_send(4);
            u = first_free();
            dest1(LNP_LDST_USER + u);
            press(B_SAVE);
            up_name(u, nm);
            CHECK(up_used(u) && !strncmp(nm, want, 12), "BROWSE -> U%02u: the sound heard's name (%s, want %s)",
                  (unsigned)u + 1u, nm, want);
            trk[1].eng_req = 0;
            up_load_to(&trk[1], u);
            CHECK(trk[1].eng_req == eng && trk[1].p[5] == p5, "U%02u: the sound heard (eng %u/%u)", (unsigned)u + 1u,
                  trk[1].eng_req, (unsigned)eng);
            encs[panel.enc[EN_PRESET]] -= 1;             /* (2.1: BANKS, PRESETS' sibling (SOUNDS before); another sound
                                                          * on the track there; back. The lists' pages on the banks'
                                                          * wheel, the wheels swapped there; 2.2: BANKS 2/4 before ALL
                                                          * PRESETS 3/4) */
            frames(3);
            CHECK(cur_page()->graph == GR_LLIB, "the banks' wheel: BANKS (%u)", cur_page()->graph);
            up_load(0);
            frames(2);
            encs[panel.enc[EN_PRESET]] += 1;
            frames(3);
            CHECK(cur_page()->graph == GR_BROWSE && lnp_bsel == v && TSEL->eng_req == eng && TSEL->preset == pre &&
                      user_of(TSEL) >= UP_SLOTS,
                  "back on BROWSE: the row where it was, heard (%u, was %u)", lnp_bsel, v);
            {
                char f[16];
                CHECK(!lnp_foot_name(song.sel, f), "the footer: the sound heard's own name, not the song's");
            }
        }
    }

    /* KNOB 3 the engine; KNOB 1 walks inside it; KNOB 2 TYPE; a filter that leaves the row out: the first row, heard */
    {
        uint32_t i2, ok = 1, s0, b0;
        hold_edit(1100);
        encs[panel.enc[EN_K3]] += 1;
        frames(3);
        CHECK(lnp_lib_eng == ENGI_LADDER + 1u && TSEL->eng_req == ENGI_LADDER && lnp_bsel == lnp_bnext(-1, 1),
              "KNOB 3: J-MINI, its first row heard (eng %u, %u)", TSEL->eng_req, lnp_bsel);   /* (2.6: ENG_ORDER) */
        for (i2 = eng_ord(ENGI_FM6); i2 != eng_ord(ENGI_LADDER); i2 = eng_ord_next((int32_t)i2, -1))
            encs[panel.enc[EN_K3]]++;                    /* (.. J-DX7: the places offered between) */
        frames(3);
        CHECK(lnp_lib_eng == 10u && TSEL->eng_req == 9u, "KNOB 3 on: FM6 (filter %u, eng %u)", lnp_lib_eng, TSEL->eng_req);
        for (i2 = 0; i2 < 40u; i2++) {
            encs[panel.enc[EN_K1]] += i2 & 2u ? -3 : 2;
            frames(2);
            ok &= TSEL->eng_req == 9u && cur_page()->graph == GR_BROWSE && lnp_bsid(lnp_bsel) == lnp_btsid();
        }
        CHECK(ok, "KNOB 1 under FM6: FM6 sounds only, each heard");
        encs[panel.enc[EN_K3]] += NENGINES + 1;
        frames(3);
        CHECK(lnp_lib_eng == ENGI_NOISE + 1u, "KNOB 3 past the last engine: it stays (2.6, UX: two ends) (%u)", lnp_lib_eng);
        encs[panel.enc[EN_K3]] -= NENGINES + 1;
        frames(3);
        CHECK(lnp_lib_eng == 0u, "KNOB 3 back: ALL, the other end (%u)", lnp_lib_eng);
        encs[panel.enc[EN_K2]] += 2;                     /* ALL USER BASS (2.1: FAV last) */
        frames(3);
        CHECK(lnp_btype == 3u, "KNOB 2: BASS (%u)", lnp_btype);
        for (i2 = 0, ok = 1; i2 < 30u; i2++) {
            uint32_t sd;
            encs[panel.enc[EN_K1]] += i2 < 15u ? 2 : -1;
            frames(2);
            sd = lnp_bsid(lnp_bsel);
            ok &= sd & 0x8000u ? up_kind(sd & 0x7FFFu) == 1u : BANK[bank_list[sd]].kind == BK_BASS;
        }
        CHECK(ok, "TYPE BASS: bass sounds only");
        {   /* (UX Expert 1.4.1) the engine filter on the track's bass's engine: it stays on it, not the first row */
            uint32_t s1 = lnp_btsid(), e1 = lnp_beng(s1), x = lnp_lib_eng, n = 0;
            for (x = eng_ord_next(-1, 1); x < NORDER; x = eng_ord_next((int32_t)x, 1)) {   /* (2.6: those with none of
                                                          * this TYPE are no stop) */
                lnp_lib_eng = (uint8_t)(ENG_ORDER[x] + 1u);
                n += lnp_bnext(-1, 1) < LNP_BN;
                if (lnp_lib_eng == e1 + 1u)
                    break;
            }
            lnp_lib_eng = 0;
            encs[panel.enc[EN_K3]] += (int32_t)n;
            frames(3);
            CHECK(lnp_lib_eng == e1 + 1u && lnp_btsid() == s1 && lnp_bsid(lnp_bsel) == s1,
                  "ENGINE %s: the track's bass still selected (%u)", ENGINES[e1]->name, lnp_bsel);
            encs[panel.enc[EN_K3]] -= (int32_t)NENGINES;     /* (back to ALL in one turn: still on it) */
            frames(3);
            CHECK(!lnp_lib_eng && lnp_btsid() == s1 && lnp_bsid(lnp_bsel) == s1, "ENGINE ALL: still on it (%u)", lnp_bsel);
        }
        {   /* (UX Expert 1.4.1) TYPE FAV, no favourites: no row, KNOB 4 nothing, SAVE nothing */
            uint16_t fv[FAV_N];
            uint32_t s1 = lnp_btsid(), x;
            memcpy(fv, fav, sizeof fv);
            for (x = 0; x < FAV_N; x++)
                fav[x] = FAV_NONE;
            encs[panel.enc[EN_K2]] += 12;                /* BASS .. FX (----) FAV (2.1: FAV last; 2.2: no wrap, FAV
                                                          * the end: more turns stay there) */
            frames(3);
            CHECK(lnp_btype == 1u && (lnp_bsel >= LNP_BN || !lnp_bok(lnp_bsel)) && !lnp_acts(),
                  "TYPE FAV, none: no row, no action (%u)", lnp_bsel);
            press(B_SAVE);
            frames(3);
            CHECK(cur_page()->graph == GR_BROWSE && !lnp_usub_on() && lnp_btsid() == s1 && !ui.arm && !lnp_lconf,
                  "TYPE FAV, none: SAVE does nothing");
            memcpy(fav, fv, sizeof fv);
            encs[panel.enc[EN_K2]] -= 12;                /* back to BASS: ALL, the other end (2.2: no wrap) ... */
            frames(3);
            CHECK(lnp_btype == 0u, "TYPE: back to ALL, no wrap past it (%u)", lnp_btype);
            encs[panel.enc[EN_K2]] -= 1;                 /* (a turn back from ALL: still ALL, not FAV) */
            frames(3);
            CHECK(lnp_btype == 0u, "TYPE: ALL, a turn back stays (2.2, UX: not an empty FAV) (%u)", lnp_btype);
            encs[panel.enc[EN_K2]] += 2;                 /* ... then ALL USER BASS */
            frames(3);
        }
        s0 = lnp_btsid(), b0 = lnp_bsel;
        encs[panel.enc[EN_K2]] -= 1;                     /* USER: the NEW row first, a bass of the factory out */
        frames(3);
        CHECK(lnp_btype == 2u && (lnp_bsid(b0) & 0x8000u ? lnp_bsel == b0 : !lnp_bsel && lnp_btsid() == s0 &&
                                                                               lnp_acts()->g == GR_BRWN),
              "TYPE USER: on the NEW row, nothing heard, KNOB 4 NEW (%u)", lnp_bsel);
        go_home();
        frames(3);
    }

    /* an own sound: EDIT (HOME back on it, KNOB 4 on SAVE, SAVE twice stores the edit), NAME (HOME, DEL, its kind), FAV,
     * ERASE; TYPE FX and an engine show only those */
    {
        uint32_t a = UP_SLOTS - 3u, b = UP_SLOTS - 2u, e, i, ok = 1, seen = 0, same = 1, diff = 0, i3;
        up_crec_t r;
        char nm0[16], nm1[16];
        track_t chk, orig;
        r = *up_crec(0);
        e = r.engine;
        r.kind = 8;                                      /* FX */
        memset(r.name, 0, sizeof r.name);
        memcpy(r.name, "FX ONE", 6);
        CHECK(!up_putc(a, &r), "U%u stored", (unsigned)a + 1u);
        memcpy(r.name, "FX TWO", 6);
        CHECK(!up_putc(b, &r), "U%u stored", (unsigned)b + 1u);
        hold_edit(1100);
        encs[panel.enc[EN_K2]] += 9;                     /* ALL USER BASS .. FX (2.1: FAV last) */
        frames(3);
        for (i = 0; i < NENGINES + 1u && lnp_lib_eng != e + 1u; i++) {
            encs[panel.enc[EN_K3]] += 1;
            frames(3);
        }
        CHECK(lnp_btype == 10u && lnp_lib_eng == e + 1u, "TYPE FX (%u), ENGINE %s (%u)", lnp_btype, ENGINES[e]->name,
              lnp_lib_eng);
        for (i = 0; i < 24u; i++) {
            uint32_t sd;
            encs[panel.enc[EN_K1]] += i < 12u ? 1 : -1;
            frames(3);
            sd = lnp_bsid(lnp_bsel);
            ok &= lnp_beng(sd) == e && (sd & 0x8000u ? up_kind(sd & 0x7FFFu) == 8u : BANK[bank_list[sd]].kind == BK_FX);
            seen |= (sd == (0x8000u | a)) | (sd == (0x8000u | b)) << 1;
        }
        CHECK(ok && seen == 3u, "KNOB 1: only FX of %s, U%u and U%u among them (seen %u)", ENGINES[e]->name,
              (unsigned)a + 1u, (unsigned)b + 1u, seen);
        row_to(LNP_BO + a);
        CHECK(lnp_bsel == LNP_BO + a && user_of(TSEL) == a && lnp_acts()->g == GR_BRWU, "U%u: heard, its six actions",
              (unsigned)a + 1u);
        /* EDIT */
        up_name(a, nm0);
        up_peek(&orig, a);
        act_to(2);
        press(B_SAVE);
        CHECK(cur_page()->fam == FAM_EDIT && user_of(TSEL) == a && lnp_uedit == a + 1u, "EDIT: U%u's EDIT page (fam %u)",
              (unsigned)a + 1u, cur_page()->fam);
        encs[panel.enc[EN_K1]] += 9;
        encs[panel.enc[EN_K2]] -= 7;
        frames(4);
        press(B_HOME);
        CHECK(cur_page()->graph == GR_BROWSE && lnp_bsel == LNP_BO + a && lnp_act == 3u,
              "HOME: BROWSE on U%u, KNOB 4 on SAVE (%u %u)", (unsigned)a + 1u, lnp_bsel, lnp_act);
        press(B_SAVE);
        CHECK(!strncmp(ui.msg, "SAVE AGAIN", 10), "SAVE once: asks (%s)", ui.msg);
        press(B_SAVE);
        up_name(a, nm1);
        CHECK(!strncmp(ui.msg, "SAVED", 5) && !strcmp(nm0, nm1), "SAVE twice: stored, the name kept (%s, %s)", ui.msg, nm1);
        up_peek(&chk, a);
        for (i3 = 0; i3 < P_COUNT; i3++)
            same &= chk.p[i3] == TSEL->p[i3], diff += chk.p[i3] != orig.p[i3];
        CHECK(same && diff, "U%u: the edit stored (%u values changed)", (unsigned)a + 1u, diff);
        /* FAV */
        act_to(1);
        press(B_SAVE);
        CHECK(fav_has(FAV_USER | a), "FAV: U%u a favourite", (unsigned)a + 1u);
        /* NAME: HOME as it was; the letter; DEL; its kind (STAB: out of TYPE FX, the nearest row heard) */
        act_to(4);
        press(B_SAVE);
        CHECK(lnp_urn == a + 1u && lnp_urn_on() && lnp_urn_k == 8u && !strncmp(lnp_urn_nm, nm1, strlen(nm1)),
              "NAME: the name under edit (%s), its kind FX", lnp_urn_nm);
        encs[panel.enc[EN_K3]] += 1;
        frames(3);
        CHECK(lnp_urn_nm[0] == lnp_char_step(nm1[0], 1), "KNOB 3: the letter (%s)", lnp_urn_nm);
        press(B_HOME);
        up_name(a, nm0);
        CHECK(!lnp_urn && !strcmp(nm0, nm1) && !strcmp(ui.msg, "NAME NOT SAVED") && cur_page()->graph == GR_BROWSE &&
                  lnp_bsel == LNP_BO + a,
              "HOME: as it was (%s), still BROWSE on U%u", ui.msg, (unsigned)a + 1u);
        act_to(4);
        press(B_SAVE);
        encs[panel.enc[EN_K2]] += 11;                    /* the last place: "Z" */
        frames(3);
        CHECK(lnp_urn_pos == 11u, "KNOB 2: the place (%u)", lnp_urn_pos);
        encs[panel.enc[EN_K3]] += 26;
        frames(3);
        encs[panel.enc[EN_K2]] -= 11;                    /* the first one out: DEL */
        frames(3);
        knob4(1);
        press(B_SAVE);
        CHECK(lnp_urn_on() && lnp_urn_nm[10] == 'Z', "DEL: the rest moved left (%s)", lnp_urn_nm);
        encs[panel.enc[EN_K1]] -= 1;                     /* (KNOB 1: the kind, STAB) */
        frames(3);
        CHECK(lnp_urn_k == 7u, "KNOB 1: STAB (%u)", lnp_urn_k);
        knob4(-1);
        press(B_SAVE);
        frames(3);
        up_name(a, nm0);
        CHECK(!lnp_urn && nm0[10] == 'Z' && !strncmp(nm0, nm1 + 1, strlen(nm1) - 1u) && up_kind(a) == 7u &&
                  up_crec(a)->engine == e,
              "NAME SAVED: %s, STAB, the sound as it was", nm0);
        CHECK(lnp_bsel != LNP_BO + a && lnp_bok(lnp_bsel) && lnp_bsid(lnp_bsel) == lnp_btsid(),
              "STAB out of TYPE FX: the nearest row, heard (%u)", lnp_bsel);
        /* ERASE (1.4.1: a USER sound in a song says so) */
        {
            lnp_song_t *w = lnp_wget(5);
            const lnp_song_t *m = lnp_song(0);
            *w = *m, w->name[0] = 'X';
            lnp_su_set(&w->snd[2], b + 1u);
            CHECK(lnp_wput(5) == 0 && lnp_used(5) && lnp_user_songs(b) == 1u && !lnp_user_songs(a),
                  "U%u in song 6", (unsigned)b + 1u);
            row_to(LNP_BO + b);
            act_to(5);
            press(B_SAVE);
            CHECK(up_used(b) && !strcmp(ui.msg, "IN 1 BANK: SAVE AGAIN"), "ERASE, SAVE once: in a song, said (%s)", ui.msg);
            frames(UI_ARM_T + 10u);                      /* (not confirmed: the question goes) */
            w = lnp_wget(5);
            memset(w, 0, sizeof *w);
            CHECK(lnp_wput(5) == 0 && !lnp_used(5) && !lnp_user_songs(b), "song 6 gone");
        }
        row_to(LNP_BO + b);
        act_to(5);
        press(B_SAVE);
        CHECK(up_used(b) && lnp_bsel == LNP_BO + b && !strncmp(ui.msg, "SAVE AGAIN: ERASE U", 19),
              "ERASE, SAVE once: asks (%s)", ui.msg);
        press(B_SAVE);
        frames(3);
        CHECK(!up_used(b) && up_used(a) && lnp_bsel != LNP_BO + b && (lnp_bsel == LNP_BN || lnp_bok(lnp_bsel)), "SAVE again: U%u erased (%s), U%u kept",
              (unsigned)b + 1u, ui.msg, (unsigned)a + 1u);
        /* TYPE FAV: U(a) there */
        {                                                /* FX ---- FAV (2.1: FAV last; QA F21-04: ---- a stop only */
            uint32_t u2, unt = 0;                        /* while a USER preset has no type) */
            for (u2 = 0; u2 < UP_SLOTS; u2++)
                unt |= up_used(u2) && up_crec(u2)->kind == 0u;
            encs[panel.enc[EN_K2]] += unt ? 2 : 1;
        }
        frames(3);
        CHECK(lnp_btype == 1u, "KNOB 2: FAV (%u)", lnp_btype);
        encs[panel.enc[EN_K3]] -= (int32_t)NENGINES + 1;
        frames(3);
        for (i = 0; i < NENGINES + 1u && lnp_lib_eng; i++) {
            encs[panel.enc[EN_K3]] += 1;
            frames(3);
        }
        CHECK(lnp_bsel && lnp_bsel < LNP_BO && lnp_bsid(lnp_bsel) == (0x8000u | a), "TYPE FAV: U%u (%u)", (unsigned)a + 1u,
              lnp_bsel);
        go_home();
        frames(3);
    }

    /* NEW (TYPE USER's first row): an engine filter, NEW of it at once, its EDIT; HOME: the NEW row, SAVE puts it in the
     * first free slot (once); under ALL its screen (KNOB 1 the engine, HOME back) */
    {
        uint32_t e = LNP_CHIP ? 3u : 2u, ff = first_free(), ff2, e0, e1, i;   /* (CHIP; 2.7, retired: J-CZ1) */
        hold_edit(1100);
        encs[panel.enc[EN_K2]] += 1;                     /* ALL USER (2.1: FAV last) */
        frames(3);
        for (i = 0; i < NENGINES + 1u && lnp_lib_eng != e + 1u; i++) {
            encs[panel.enc[EN_K3]] += 1;
            frames(3);
        }
        row_to(0);
        CHECK(lnp_btype == 2u && !lnp_bsel && lnp_acts()->g == GR_BRWN, "TYPE USER, %s: the NEW row (%u)", ENGINES[e]->name,
              lnp_bsel);
        press(B_SAVE);
        CHECK(cur_page()->fam == FAM_EDIT && TSEL->eng_req == e && lnp_uedit == ff + 1u, "NEW: %s in U%u, its EDIT (eng %u)",
              ENGINES[e]->name, (unsigned)ff + 1u, TSEL->eng_req);
        press(B_HOME);
        CHECK(cur_page()->graph == GR_BROWSE && !lnp_bsel && lnp_bnew == ff + 1u && !up_used(ff) &&
                  lnp_acts()->g == GR_BRWP && !lnp_act,
              "HOME: BROWSE on the NEW row, KNOB 4 SAVE, nothing stored yet (%u %u)", lnp_bsel, lnp_bnew);
        press(B_SAVE);
        CHECK(up_used(ff) && up_crec(ff)->engine == e && lnp_bsel == LNP_BO + ff && !lnp_bnew, "SAVE: U%u stored (%s)",
              (unsigned)ff + 1u, ui.msg);
        CHECK(user_of(TSEL) == ff, "SAVE: the track plays U%u now (QA VB-16: %u)", (unsigned)ff + 1u, TSEL->user);
        encs[panel.enc[EN_K3]] -= (int32_t)NENGINES + 1;
        frames(3);
        for (i = 0; i < NENGINES + 1u && lnp_lib_eng; i++) {
            encs[panel.enc[EN_K3]] += 1;
            frames(3);
        }
        row_to(0);
        ff2 = first_free();
        press(B_SAVE);
        CHECK(lnp_usub_on() == 2u && ui.uslot == ff2, "ALL: NEW, its screen (%u)", lnp_usub);
        press(B_HOME);
        CHECK(!lnp_usub && !strcmp(ui.msg, "NO NEW PRESET") && cur_page()->graph == GR_BROWSE, "HOME: %s", ui.msg);
        press(B_SAVE);
        e0 = lnp_new_eng();
        encs[panel.enc[EN_K1]] += 1;
        frames(3);
        e1 = lnp_new_eng();
        CHECK(lnp_usub_on() == 2u && e1 != e0 && ui.uslot == ff2, "KNOB 1: the engine (%s), the slot kept",
              ENGINES[e1]->name);
        press(B_SAVE);
        CHECK(cur_page()->fam == FAM_EDIT && TSEL->eng_req == e1 && lnp_uedit == ff2 + 1u, "SAVE: NEW %s in U%u (eng %u)",
              ENGINES[e1]->name, (unsigned)ff2 + 1u, TSEL->eng_req);
        press(B_HOME);
        go_home();
        frames(3);
    }

    /* (1.4, QA C15-1) a sound sent to the song's sound a track plays: the song saved after it keeps it */
    {
        uint32_t m, a = 0, eng, pre;
        go_home();
        frames(3);
        song.sel = 0;
        m = lnp_tsnd[0];
        while (a < UP_SLOTS && !up_used(a))
            a++;
        hold_edit(1100);
        encs[panel.enc[EN_K2]] += 1;                     /* USER (2.1: FAV last, ALL USER) */
        frames(3);
        row_to(LNP_BO + a);
        act_to(0);
        to_send(3);
        dest1(lnp_cur * LNP_SNDS + m);
        press(B_SAVE);
        press(B_SAVE);
        go_home();
        frames(3);
        CHECK(lnp_put(lnp_cur, 1) == 0 && lnp_su(&lnp_song(lnp_cur)->snd[m]) == a + 1u,
              "C15-1: U%u sent to the sound T1 plays, the song saved: it stays (user %u)", (unsigned)a + 1u,
              (unsigned)lnp_su(&lnp_song(lnp_cur)->snd[m]));
        hold_edit(1100);
        encs[panel.enc[EN_K1]] += 5;
        frames(3);
        eng = TSEL->eng_req, pre = TSEL->preset;
        to_send(3);
        CHECK(lnp_ldst() == lnp_cur * LNP_SNDS + m, "C15-1: SEND TO the sound T1 plays (%u)", (unsigned)lnp_ldst());
        press(B_SAVE);
        press(B_SAVE);
        go_home();
        frames(3);
        CHECK(lnp_put(lnp_cur, 1) == 0 && lnp_song(lnp_cur)->snd[m].engine == eng && lnp_song(lnp_cur)->snd[m].preset == pre &&
                  !lnp_su(&lnp_song(lnp_cur)->snd[m]),
              "C15-1: the factory sound stored there, the song saved: it stays (eng %u/%u, preset %u/%u)",
              lnp_song(lnp_cur)->snd[m].engine, (unsigned)eng, lnp_song(lnp_cur)->snd[m].preset, (unsigned)pre);
    }

    /* the drums: into no place (2.0: the song's own, the KIT page) */
    go_home();
    frames(3);
    song.sel = TRK_DRUM;
    hold_edit(1100);
    press(B_SAVE);
    dest1(8);
    press(B_SAVE);
    CHECK(!lnp_lconf && !strcmp(ui.msg, "THE DRUMS: KIT PAGE"), "2.0: the drums into a place: %s", ui.msg);
    press(B_HOME);
    song.sel = 0;

    /* playing: stopped only */
    hold_edit(1100);
    to_send(3);
    dest1(2);
    song.playing = 1;
    press(B_SAVE);
    CHECK(!lnp_lconf && !strcmp(ui.msg, "STOP TO SAVE"), "playing: %s", ui.msg);
    song.playing = 0;
    press(B_HOME);

    {   /* (2.0) PUT ON: another sound heard goes into a place of the song: MY ATUN's place 16 free, the default; a taken
         * place asks once; the place put is the chosen sound, the part keeps it; the same sound again: its place, nothing
         * written. SOUNDS: KNOB 2 does nothing, TO chooses the sound */
        uint32_t s1 = lnp_tsnd[0], e, pr, fe;
        char nm[16];
        go_home();
        frames(3);
        song.sel = 0;
        hold_edit(1100);
        encs[panel.enc[EN_K1]] += 9;
        frames(3);
        for (pr = 0; pr < 9u && lnp_pon_same() != LNP_NONE; pr++) {   /* (one the song has not: BANK's order moves) */
            encs[panel.enc[EN_K1]] += 1;
            frames(3);
        }
        uint32_t se, sp;
        e = TSEL->eng_req, pr = TSEL->preset;
        CHECK(!TSEL->user && (e != lnp_song(lnp_cur)->snd[s1].engine || pr != lnp_song(lnp_cur)->snd[s1].preset),
              "PUT ON: another factory sound heard (%u %u)", (unsigned)e, (unsigned)pr);
        press(B_SAVE);
        CHECK(lnp_pon_on() && (lnp_pon_same() != LNP_NONE || lnp_pon_row == LNP_SNDS - 1u),
              "PUT ON: on the first free place, 16 (%u)", lnp_pon_row + 1u);
        encs[panel.enc[EN_K1]] -= 14;                    /* (place 2: taken) */
        frames(2);
        CHECK(lnp_pon_on() && lnp_pon_row == 1u && lnp_pon_taken(1), "PUT ON: KNOB 1 on place 2, taken (%u)", lnp_pon_row);
        fe = fl_erases;
        press(B_SAVE);
        CHECK(lnp_pon_on() && ui.arm == 0xD6u && !strcmp(ui.msg, "SAVE AGAIN: REPLACE 2") && fl_erases == fe,
              "PUT ON on a taken place: SAVE once asks, a question armed (QA VB-40: %s)", ui.msg);
        press(B_SAVE);
        lnp_lbl_n = 12;                                  /* (the message says the whole name) */
        lnp_snd_label(nm, lnp_cur, 1);
        lnp_lbl_n = 8;
        se = lnp_song(lnp_cur)->snd[1].engine, sp = lnp_song(lnp_cur)->snd[1].preset;
        org_fac_live(&se, &sp);                          /* (2.6: J-FISA's combos of 2.5 are kept by WHEEL's numbers) */
        CHECK(!lnp_pon_src && lnp_place == 1u && lnp_tsnd[song.sel] == 1u && se == e && sp == pr && fl_erases != fe && !strncmp(ui.msg, "2: ", 3) &&
                  !strcmp(ui.msg + 3, nm),
              "SAVE again: into place 2 of the song, chosen, said (%s)", ui.msg);
        CHECK(trk[song.sel].eng_req == e && trk[song.sel].preset == pr && cur_page()->graph == GR_BROWSE,
              "the chosen sound plays it (%u)", trk[song.sel].eng_req);
        press(B_SAVE);
        fe = fl_erases;
        CHECK(lnp_pon_on() && lnp_pon_row == 1u && !lnp_pon_taken(1), "PUT ON again: on its place, 2, not taken");
        press(B_SAVE);
        CHECK(lnp_pon_on() && lnp_place == 1u && fl_erases == fe && !strcmp(ui.msg, "ALREADY HERE"),
              "the same sound: its place, SAVE does nothing (UX: ALREADY HERE)");
        press(B_HOME);
        go_home();
        frames(3);
        lnp_open_graph(GR_LSND);
        frames(2);
        lnp_snd_sel = (uint8_t)s1;
        lnp_knob(GR_LSND, 1, 1);
        lnp_knob(GR_LSND, 1, -1);
        CHECK(lnp_place == 1u && !lnp_pon_src, "SOUNDS: KNOB 2 neither chooses nor puts (%u)", lnp_place);
        lnp_act_run = 1;
        lnp_knob(GR_LSND, 1, 1);
        lnp_act_run = 0;
        CHECK(!lnp_pon_src && lnp_place == s1 && lnp_tsnd[song.sel] == s1, "2.0: SOUNDS, TO: the sound chosen (%u)",
              lnp_place);
        go_home();
        frames(3);
    }

    /* Show: EDIT held does not open BROWSE, no hint at power-on */
    go_home();
    frames(3);
    lnp_show = 1;
    hold_edit(1100);
    CHECK(cur_page()->graph != GR_BROWSE, "Show: EDIT held, no BROWSE");
    lnp_set.rsv[0] = 1u;                                 /* (switched off in Show) */
    lnp_set_save();
    ui.msg_t = 0;
    lnp_boot();
    CHECK(lnp_show && !(ui.msg_t && !strcmp(ui.msg, "HOLD EDIT FOR SOUNDS")), "Show power-on: no hint");
    lnp_set.rsv[0] = 0u;
    lnp_set_save();
    lnp_show = 0;

    {   /* (1.4.1) a favourite USER sound past slot 255: fav_list took slot & 0xFF (U301 listed as U45, or left out) */
        static up_rec_t r;
        uint32_t u = 0, b[FAV_N], n, i;
        while (u < UP_SLOTS && !up_used(u))
            u++;
        CHECK(u < UP_SLOTS, "a USER sound to copy (%u)", (unsigned)u);
        up_get(u, &r);
        CHECK(up_put(300u, &r, up_kind(u)) == 0 && up_used(300u), "USER sound into U301");
        for (i = 0; i < FAV_N; i++)
            fav[i] = FAV_NONE;
        fav[0] = (uint16_t)(FAV_USER | 300u);
        n = fav_list(b);
        CHECK(n == 1u && b[0] == bank_n + up_rank(300u), "FAV U301: listed as U301 (%u, %u)", (unsigned)n,
              (unsigned)(n ? b[0] : 0u));
        fav[0] = FAV_NONE;
        up_put(300u, 0, 0);
    }

    printf("lnp_atun: %s (%d failures)\n", fails ? "FAIL" : "ok", fails);
    return fails != 0;
}
