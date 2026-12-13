/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 0.7 quick start ("tocar al tiro", Product Owner / Jim 2026-12-08) on the editor harness's RAM flash:
 *   - a unit with nothing stored boots on the factory song MY ATUN (lnp_atun, lnp_parts.c): the set's only song,
 *     7 sounds of its own (the drums the 7th) and 9 factory sounds by reference, PART A on sounds 1, 4 and 5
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
static void knob4(int32_t d) { encs[panel.enc[EN_K4]] += d; frames(2); }
static void to_dest(uint32_t n)                         /* KNOB 4 until LIBRARY's TO is n (16: USER) */
{
    uint32_t i;
    for (i = 0; i < 40u && lnp_ldst() != n; i++)
        knob4(lnp_ldst() < n ? 1 : -1);
}

int main(void)
{
    const lnp_song_t *s;
    uint32_t i, sets;
    harness_init();
    CHECK(flash_ok, "the harness's flash known");
    CHECK(strcmp(ui.msg, "HOLD EDIT FOR SOUNDS") == 0 && ui.msg_t >= 200u, "power-on: the hint (%s, %u)", ui.msg,
          (unsigned)ui.msg_t);
    frames(5);

    /* the factory song */
    s = lnp_song(0);
    CHECK(lnp_used(0) && s && !strncmp(s->name, "MY ATUN", 8), "MY ATUN in song 1");
    for (i = 1; i < LNP_SONGS; i++)
        CHECK(!lnp_used(i), "only song 1 (%u used)", (unsigned)i);
    CHECK(lnp_set.n == 1u && lnp_set.slot[0] == 0u, "the set: MY ATUN alone (%u)", (unsigned)lnp_set.n);
    CHECK(lnp_cur == 0u && lnp_stage && !lnp_show, "boots on it, STAGE, rehearsal (%u)", (unsigned)lnp_cur);
    for (i = 0; i < LNP_SND; i++)
        CHECK(lnp_snd_kind(s, i) == (i == 6u ? LNP_SND_DRUM : LNP_SND_PART), "sound %u's kind", (unsigned)i + 1u);
    for (i = 0; i < LNP_NREF; i++)
        CHECK(s->ref[i].kind == LNP_REF_FAC, "sound %u: a factory reference", (unsigned)(i + LNP_SND + 1u));
    CHECK(!strncmp(s->snd[0].name, "TINE EP", 8), "sound 1 TINE EP (%.8s)", s->snd[0].name);
    CHECK(lnp_tsnd[0] == 0u && lnp_tsnd[1] == 3u && lnp_tsnd[2] == 4u && lnp_drum_snd == 6u,
          "PART A: sounds 1, 4, 5, the drums 7 (%u %u %u %u)", lnp_tsnd[0], lnp_tsnd[1], lnp_tsnd[2], lnp_drum_snd);
    CHECK(!strncmp(lnp_scn[0].name, "PART A", 6), "the part's name");
    CHECK(song.g[G_BPM] == 100, "100 BPM (%d)", song.g[G_BPM]);
    /* a second power-on: not made again, no second song */
    sets = fl_erases;
    lnp_boot();
    frames(3);
    CHECK(fl_erases == sets && lnp_set.n == 1u && !lnp_used(1), "reboot: MY ATUN not made again");

    /* EDIT held 1 s: LIBRARY on the track; a tap does not */
    go_home();
    frames(3);
    song.sel = 0;
    press(B_EDIT);
    CHECK(cur_page()->graph != GR_BROWSE, "EDIT tapped: not LIBRARY");
    go_home();
    frames(3);
    hold_edit(1100);
    CHECK(cur_page()->graph == GR_BROWSE && lnp_ldst() == lnp_tsnd[0], "EDIT held 1 s: LIBRARY, TO the track's sound (%u)",
          (unsigned)lnp_ldst());

    /* KNOB 4: SONG 1..16, USER */
    to_dest(1);
    CHECK(lnp_ldst() == 1u, "KNOB 4: SONG 2 (%u)", (unsigned)lnp_ldst());
    knob4(-40);
    CHECK(lnp_ldst() == 0u, "KNOB 4: down to SONG 1");
    knob4(40);
    CHECK(lnp_ldst() == LNP_LDST_USER, "KNOB 4: up to USER");

    /* SAVE asks, HOME says no */
    to_dest(1);
    lnp_save_tap();
    CHECK(lnp_lconf && cur_page()->graph == GR_BROWSE, "SAVE once: the box");
    press(B_HOME);
    CHECK(!lnp_lconf && cur_page()->graph == GR_BROWSE && !strcmp(ui.msg, "NOT STORED"), "HOME: NOT STORED (%s)", ui.msg);
    /* SAVE, SAVE: stored in sound 2 */
    sets = fl_erases;
    lnp_save_tap();
    lnp_save_tap();
    s = lnp_song(0);
    CHECK(fl_erases != sets && !strcmp(ui.msg, "SOUND STORED") && cur_page()->graph == GR_LSND && lnp_snd_sel == 1u,
          "SAVE twice: stored in SONG 2, SOUNDS on it (%s)", ui.msg);
    CHECK(s->snd[1].engine == trk[0].eng_req, "sound 2 is the track's (%u, %u)", s->snd[1].engine, trk[0].eng_req);

    /* to USER */
    hold_edit(1100);
    to_dest(LNP_LDST_USER);
    lnp_save_tap();
    lnp_save_tap();
    CHECK(!strcmp(ui.msg, "SAVED AS U01"), "USER: %s", ui.msg);
    /* (0.9, Jim) USER again: on the first free, U02; KNOB 4 back to U01, used: REPLACE, its name shown */
    hold_edit(1100);
    to_dest(15);
    knob4(1);
    CHECK(lnp_ldst() == LNP_LDST_USER + 1u, "KNOB 4 into USER: the first free, U02 (%u)", (unsigned)lnp_ldst());
    {
        char v[8], u[8], nm[13];
        u[0] = 0;
        lnp_ldst_txt(v);
        CHECK(!strcmp(v, "U02") && !u[0], "TO shows U02 whole (%s %s)", v, u);
        knob4(-1);
        lnp_save_tap();
        frames(2);
        CHECK(lnp_lconf && lnp_ldst() == LNP_LDST_USER, "U01, SAVE once: the box");
        up_name(0, nm);
        CHECK(nm[0] != 0, "U01 has a name (%s)", nm);
        lnp_save_tap();
        CHECK(!strcmp(ui.msg, "REPLACED U01") && !up_used(1), "SAVE again: %s, U02 still free", ui.msg);
    }
    hold_edit(1100);
    to_dest(15);
    knob4(40);
    CHECK(lnp_ldst() == LNP_LDST_USER + 1u, "KNOB 4 fast into USER: still the first free (%u)", (unsigned)lnp_ldst());
    {
        uint32_t i;
        for (i = 0; i < 40u && lnp_ldst() != LNP_LDST_END - 1u; i++)
            knob4(40);
    }
    CHECK(lnp_ldst() == LNP_LDST_END - 1u && LNP_LDST_END - LNP_LDST_USER == UP_SLOTS && UP_SLOTS == 252u,
          "KNOB 4 on to U252 (1.4: 42 a bank) (%u)", (unsigned)lnp_ldst());

    /* (1.0, Jim 2026-12-09 on the Pro) LIBRARY: the sound heard goes to USER, under its own name; two in a row stay two;
     * back on LIBRARY, the list where it was */
    {
        uint32_t tot, at, k, eng, pre;
        int16_t p5;
        char want[16], nm[16];
        for (k = 0; k < 2u; k++) {
            hold_edit(1100);
            encs[panel.enc[EN_K1]] += 7 + 5 * (int32_t)k;
            frames(3);
            at = preset_pos(&tot);
            eng = TSEL->eng_req, pre = TSEL->preset, p5 = TSEL->p[5];
            str_cpy(want, ENGINES[eng]->presets[pre % ENGINES[eng]->npresets].name, 16);
            to_dest(15);
            knob4(1);                                    /* (the first free) */
            {
                uint32_t u = lnp_ldst() - LNP_LDST_USER;
                lnp_save_tap();
                lnp_save_tap();
                up_name(u, nm);
                CHECK(up_used(u) && !strncmp(nm, want, 12), "LIBRARY -> U%02u: the sound heard's name (%s, want %s)",
                      (unsigned)u + 1u, nm, want);
                trk[1].eng_req = 0;
                up_load_to(&trk[1], u);
                CHECK(trk[1].eng_req == eng && trk[1].p[5] == p5, "U%02u: the sound heard (eng %u/%u)", (unsigned)u + 1u,
                      trk[1].eng_req, (unsigned)eng);
            }
            encs[panel.enc[EN_SELECT]] += 1;             /* (Jim: on to USER, a slot loaded there, back) */
            frames(3);
            CHECK(cur_page()->graph == GR_USER && !lnp_act, "SELECT: USER, KNOB 4 on EDIT (%u)", cur_page()->graph);
            knob4(1);                                    /* (0.9.2: LOAD second) */
            press(B_SAVE);
            press(B_SAVE);
            CHECK(user_of(TSEL) < UP_SLOTS, "USER, LOAD, SAVE twice: a user sound on the track (%s)", ui.msg);
            encs[panel.enc[EN_SELECT]] -= 1;
            frames(3);
            CHECK(cur_page()->graph == GR_BROWSE && preset_pos(&tot) == at && TSEL->eng_req == eng && TSEL->preset == pre,
                  "back on LIBRARY: the list where it was, heard (%u, was %u)", preset_pos(&tot), at);
            {
                char f[16];
                CHECK(!lnp_foot_name(song.sel, f), "the footer: the sound heard's own name, not the song's");
            }
        }
    }

    /* (0.9.2, Jim) USER: KNOB 4 on EDIT first; SAVE opens the slot's EDIT pages (loaded on the track), HOME back to USER
     * on that slot with KNOB 4 on SAVE, SAVE twice stores the edit there */
    {
        uint32_t u = 0, i3, same = 1, diff = 0;
        char nm0[16], nm1[16];
        track_t chk, orig;
        hold_edit(1100);
        encs[panel.enc[EN_SELECT]] += 1;
        frames(3);
        CHECK(cur_page()->graph == GR_USER && !lnp_act, "USER: KNOB 4 on EDIT (%u, act %u)", cur_page()->graph, lnp_act);
        while (u < UP_SLOTS && !up_used(u))
            u++;
        encs[panel.enc[EN_K1]] += (int32_t)u - (int32_t)ui.uslot;
        frames(3);
        up_name(u, nm0);
        memcpy(&orig, TSEL, sizeof orig);
        up_load_to(&orig, u);
        press(B_SAVE);
        CHECK(cur_page()->fam == FAM_EDIT && user_of(TSEL) == u, "EDIT: U%02u on the track, its EDIT page (fam %u)",
              (unsigned)u + 1u, cur_page()->fam);
        encs[panel.enc[EN_K1]] += 9;
        encs[panel.enc[EN_K2]] -= 7;
        frames(4);
        press(B_HOME);
        CHECK(cur_page()->graph == GR_USER && ui.uslot == u && lnp_act == 2u, "HOME: USER, U%02u, KNOB 4 on SAVE (%u %u %u)",
              (unsigned)u + 1u, cur_page()->graph, ui.uslot, lnp_act);
        press(B_SAVE);
        press(B_SAVE);
        up_name(u, nm1);
        CHECK(!strncmp(ui.msg, "SAVED", 5) && !strcmp(nm0, nm1), "SAVE twice: stored, the name kept (%s, %s)", ui.msg, nm1);
        memcpy(&chk, TSEL, sizeof chk);
        up_load_to(&chk, u);
        for (i3 = 0; i3 < P_COUNT; i3++)
            same &= chk.p[i3] == TSEL->p[i3], diff += chk.p[i3] != orig.p[i3];
        CHECK(same && diff, "U%02u: the edit stored (%u values changed)", (unsigned)u + 1u, diff);
        go_home();
        frames(3);
    }

    /* (1.0, Jim 2026-12-09) USER > NAME: KNOB 2 the place, KNOB 3 the letter, SAVE writes it; HOME leaves it as it was;
     * the sound and the slot's other records untouched */
    {
        uint32_t u = 0;
        char nm0[16], nm1[16];
        up_crec_t r0;
        hold_edit(1100);
        encs[panel.enc[EN_SELECT]] += 1;
        frames(3);
        while (u < UP_SLOTS && !up_used(u))
            u++;
        encs[panel.enc[EN_K1]] += (int32_t)u - (int32_t)ui.uslot;
        frames(3);
        up_name(u, nm0);
        r0 = *up_crec(u);
        knob4(3);
        CHECK(lnp_act == 3u, "USER: KNOB 4 on NAME (%u)", lnp_act);
        press(B_SAVE);
        CHECK(lnp_urn == u + 1u && lnp_urn_on() && !strncmp(lnp_urn_nm, nm0, strlen(nm0)), "SAVE: the name under edit (%s)",
              lnp_urn_nm);
        encs[panel.enc[EN_K1]] += 5;                     /* (KNOB 1 stays on the slot) */
        encs[panel.enc[EN_K3]] += 1;                     /* the first letter one on */
        frames(3);
        CHECK(ui.uslot == u && lnp_urn_nm[0] == lnp_char_step(nm0[0], 1), "KNOB 3: the letter (%s), KNOB 1 still U%02u",
              lnp_urn_nm, (unsigned)u + 1u);
        press(B_HOME);
        up_name(u, nm1);
        CHECK(!lnp_urn && !strcmp(nm0, nm1) && !strcmp(ui.msg, "NAME NOT SAVED") && cur_page()->graph == GR_USER,
              "HOME: as it was (%s), still USER", ui.msg);
        knob4(3);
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
        knob4(-1);
        press(B_SAVE);
        up_name(u, nm1);
        CHECK(!lnp_urn && !strcmp(ui.msg, "NAME SAVED") && nm1[10] == 'Z' && !strncmp(nm1, nm0 + 1, strlen(nm0) - 1u) &&
                  !memcmp(up_crec(u)->p, r0.p, sizeof r0.p) && up_crec(u)->engine == r0.engine,
              "SAVE: written (%s), the sound as it was", nm1);
        go_home();
        frames(3);
    }

    /* (1.0, Jim 2026-12-09) LIBRARY: KNOB 2 filters by engine; KNOB 1 walks inside it; ALL again */
    {
        uint32_t i2, ok = 1, tot;
        hold_edit(1100);
        CHECK(!lnp_lib_eng && cur_page()->graph == GR_BROWSE, "EDIT held: LIBRARY on ALL (%u)", cur_page()->graph);
        encs[panel.enc[EN_K2]] += 1;
        frames(3);
        CHECK(lnp_lib_eng == 1u && TSEL->eng_req == 0u && cur_page()->graph == GR_BROWSE, "KNOB 2: ANALOG, a sound of it (eng %u, %u)", TSEL->eng_req, cur_page()->graph);
        encs[panel.enc[EN_K2]] += 6;                     /* (1.1: PHASE, CHIP, SAMPLE, VOICE, WHEEL, FM6; the retired skipped) */
        frames(3);
        CHECK(lnp_lib_eng == 10u && TSEL->eng_req == 9u, "KNOB 2 on: FM6 (filter %u, eng %u)", lnp_lib_eng, TSEL->eng_req);
        for (i2 = 0; i2 < 40u; i2++) {
            encs[panel.enc[EN_K1]] += i2 & 2u ? -3 : 2;
            frames(2);
            ok &= TSEL->eng_req == 9u && cur_page()->graph == GR_BROWSE;
        }
        CHECK(ok, "KNOB 1 under FM6: FM6 sounds only");
        encs[panel.enc[EN_K2]] += NENGINES + 1 - 10;   /* (from FM6's filter, 10: the engines after it, USER, ALL) */
        frames(3);
        CHECK(lnp_lib_eng == 0u, "KNOB 2 past the last engine: ALL (%u)", lnp_lib_eng);
        preset_pos(&tot);
        encs[panel.enc[EN_K1]] += 1;
        frames(3);
        CHECK(preset_pos(&tot) < tot, "ALL: KNOB 1 walks the whole list");
        go_home();
        frames(3);
    }

    /* the drums: 1..7 only */
    go_home();
    frames(3);
    song.sel = TRK_DRUM;
    hold_edit(1100);
    to_dest(8);
    lnp_save_tap();
    CHECK(!lnp_lconf && !strcmp(ui.msg, "NO DRUMS IN 8-16"), "drums to 9: %s", ui.msg);
    song.sel = 0;

    /* playing: stopped only */
    to_dest(2);
    song.playing = 1;
    lnp_save_tap();
    CHECK(!lnp_lconf && !strcmp(ui.msg, "STOP TO SAVE"), "playing: %s", ui.msg);
    song.playing = 0;

    /* Show: EDIT held does not open LIBRARY, no hint at power-on */
    go_home();
    frames(3);
    lnp_show = 1;
    hold_edit(1100);
    CHECK(cur_page()->graph != GR_BROWSE, "Show: EDIT held, no LIBRARY");
    lnp_set.rsv[0] = 1u;                                 /* (switched off in Show) */
    lnp_set_save();
    ui.msg_t = 0;
    lnp_boot();
    CHECK(lnp_show && !(ui.msg_t && !strcmp(ui.msg, "HOLD EDIT FOR SOUNDS")), "Show power-on: no hint");
    lnp_set.rsv[0] = 0u;
    lnp_set_save();
    lnp_show = 0;

    printf("lnp_atun: %s (%d failures)\n", fails ? "FAIL" : "ok", fails);
    return fails != 0;
}
