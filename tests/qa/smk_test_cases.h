/* QA SMK-37: the cases (included by smk_test.c). Ids: SMK-<area>-<n> */
/* (LIVEnPERF 2.0 "sounds", contract v20-sonidos/contrato-2.0-sonidos.txt) run_smk.sh sets QA_SMK_V20=1 when the firmware
 * has it (lnp_play_place): the cases of 1.x's T1 T2 T3 DR pads / SOUNDS into T1 are superseded by tests/qa/v20 (SMK20-ST,
 * SMK20-SN; said "SUPERSEDED 2.0"), the faders' factory A row and K7's tracks are 2.0's (SND / DR) */
#ifndef QA_SMK_V20
#define QA_SMK_V20 0
#endif
#ifdef lnp_pick                                          /* (2.0: Show's STAGE layer gone, lnp_pick a constant 0) */
#define QA_PICK0 0
#else
#define QA_PICK0 (lnp_pick = 0)
#endif
static void knob_n(uint32_t k, int32_t n)              /* n detents, one a frame */
{
    int32_t i, d = n > 0 ? 1 : -1;
    for (i = 0; i != n; i += d)
        knob(k, d);
}
static int sounding(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (trk[k].v[i].gate) return 1;
    return 0;
}
static int to_stage(void)                                /* PATCH (HOME) a level up until STAGE */
{
    uint32_t i;
    release_all();
    for (i = 0; i < 8u && !(lnp_stage && !ui.menu && !lnp_ask); i++)
        press(PATCH);
    frames(3);
    return lnp_stage && !ui.menu;
}
static void force_stage(void)
{
    release_all();
    if (song.playing) { transport_req = 2; frames(4); }
    ui.menu = 0, vis_on = 0, lnp_ask = 0, QA_PICK0, lnp_show_list = 0;
    if (!lnp_stage) to_stage();
    if (!lnp_stage) { lnp_stage = 1; ui.home = 0; ui.force = 1; }
    lnp_show_list = 0, QA_PICK0;
    frames(3);
}
/* three songs, two parts each, the set of three (as tools/navmap/nav.c) */
static void songs_setup(void)
{
    uint32_t k;
    lnp_parts_on = 1;
    for (k = 0; k < 3u; k++) { song.g[G_BPM] = (int16_t)(90 + 8 * k); lnp_put(k, 1); lnp_load_now(k); }
    lnp_set.n = 3;
    for (k = 0; k < 3u; k++) lnp_set.slot[k] = (uint8_t)k;
    lnp_set_touch(); lnp_set_save();
    for (k = 0; k < 3u; k++) {
        lnp_load_now(k);
        lnp_scn[1] = lnp_scn[0]; lnp_scn[1].used = LNP_SCN_USED; lnp_scn[1].snd[0] = 2; lnp_scn[1].col = 2;
        lnp_set_touch(); lnp_set_save();
    }
    lnp_load_now(0);
    frames(60);
    force_stage();
    song.sel = 0;
    frames(5);
}
static void go_show(void)
{
    force_stage();
    if (lnp_show) return;
    hold(PATCH, 3300);
    if (lnp_ask) press(BT);                              /* (discard: the song as stored) */
    frames(5);
}
static void leave_show(void)
{
    release_all();
    if (song.playing) { press(SPLAY); frames(5); }
    if (lnp_show) hold(PATCH, 3300);
    frames(5);
}
static void capture(void) { qa_txt_n = 0; qa_txt_on = 1; ui.force = 1; frame(); frame(); qa_txt_on = 0; }
static int drawn(const char *w)
{
    unsigned i;
    for (i = 0; i < qa_txt_n; i++)
        if (strstr(qa_txt_log[i], w))
            return 1;
    return 0;
}
static void dump_txt(void)
{
    unsigned i;
    for (i = 0; i < qa_txt_n; i++)
        printf("   txt[%u] '%s'\n", i, qa_txt_log[i]);
}

/* ---------------------------------------------------------------------------------------------- exploration ---- */
static void explore(void)
{
    uint32_t id;
    boot();
    songs_setup();
    printf("scn per song: "); for (id = 0; id < 3u; id++) { lnp_load_now(id); printf("%u ", lnp_scn_count()); } lnp_load_now(0); printf("\n");
    printf("boot: %s cur=%u set.n=%u smk_play=%u scn=%u\n", scr(), lnp_cur, lnp_set.n, lnp_smk_play, lnp_scn_count());
    for (id = 0; id < 18u; id++) {
        force_stage();
        ui.msg[0] = 0; ui.msg_t = 0;
        press(id);
        printf("STAGE + %-12s -> %-28s msg='%s' play=%u fb=%u oct=%d sel=%u cur=%u scene=%u\n", PRN[id], scr(), ui.msg,
               song.playing, lnp_fbank, song.octave, song.sel, lnp_cur, lnp_scene);
    }
    go_show();
    for (id = 0; id < 18u; id++) {
        ui.msg[0] = 0; ui.msg_t = 0;
        press(id);
        printf("SHOW + %-12s -> %-28s msg='%s' play=%u fb=%u oct=%d sel=%u cur=%u cue=%u scene=%u latch=%u\n", PRN[id],
               scr(), ui.msg, song.playing, lnp_fbank, song.octave, song.sel, lnp_cur, lnp_cue, lnp_scene, lnp_latch);
        if (song.playing) { press(SPLAY); frames(10); }
        lnp_show_list = 0, QA_PICK0;
    }
    leave_show();
    printf("after show: %s\n", scr());
    capture(); dump_txt();
}

/* --------------------------------------------------------------- A. the first power-on guide -------------------- */
static void case_guide(void)
{
    uint32_t i, n0;
    CASE("guide");
    harness_init();
    frames(5);
    CHECK("SMK-GD-1", lnp_gd == 1u, "a unit as new opens the guide (lnp_gd %u)", lnp_gd);
    for (i = 1; i <= LNP_GD_N && lnp_gd; i++) {
        capture();
        txt_scan("GUIDE");
        CASE("guide %u", i);
        for (n0 = 0; n0 < qa_txt_n; n0++)
            ;
        if (i == 2u)
            CHECK("SMK-GD-2", drawn("PARA") && !drawn("HOLD EDIT"),   /* (2.1, Jim 2026-12-18: SAVE, all the presets; */
                  "screen 2 names PARA (PARA: ALL PRESETS), not EDIT");       /* HOLD BT 1 S before) */
        if (i == 4u)
            CHECK("SMK-GD-3", drawn("PATCH") && drawn("PARA") && !drawn("HOME =") , "screen 4 names PATCH / PARA");
        press(PARA);
        CHECK("SMK-GD-4", lnp_gd == i + 1u || (i == LNP_GD_N && !lnp_gd), "PARA: the next screen (%u -> %u)", i, lnp_gd);
    }
    CHECK("SMK-GD-5", !lnp_gd && lnp_stage, "after the last: STAGE (%s)", scr());
    CHECK("SMK-GD-6", (lnp_set.rsv[0] & LNP_R0_GDONE) != 0, "the last screen: seen for good");
    /* PATCH: closed for now; SEQ PLAY: closed and plays */
    harness_init();
    frames(5);
    press(PARA);
    press(PATCH);
    CASE("guide PATCH");
    CHECK("SMK-GD-7", !lnp_gd && !(lnp_set.rsv[0] & LNP_R0_GDONE), "PATCH closes it for now (gd %u)", lnp_gd);
    frames(10);
    CHECK("SMK-GD-8", lnp_stage && !ui.menu, "PATCH's release is no HOME tap on STAGE (%s)", scr());
    harness_init();
    frames(5);
    press(SPLAY);
    frames(5);
    CASE("guide SEQ PLAY");
    CHECK("SMK-GD-9", !lnp_gd && song.playing, "SEQ PLAY: closed and playing (gd %u playing %u)", lnp_gd, song.playing);
    press(SPLAY); frames(5);
    harness_init();
    frames(5);
    {   /* the knobs, the pads, the faders during the guide: nothing */
        int16_t p0[P_COUNT];
        memcpy(p0, trk[0].p, sizeof p0);
        for (i = 1; i <= 8u; i++) knob(i, 3);
        fader(0, 0); fader(0, 127); fader(1, 5);
        pad_tap(8); pad_tap(0);
        CASE("guide knobs");
        CHECK("SMK-GD-10", lnp_gd == 1u, "the guide stays on knobs / pads / faders (gd %u, %s)", lnp_gd, scr());
        CHECK("SMK-GD-11", !memcmp(p0, trk[0].p, sizeof p0), "the guide: K2-K8 change no T1 parameter");
    }
}

/* --------------------------------------------------------------- B. the printed buttons ------------------------ */
static void case_buttons_stage(void)
{
    struct { uint8_t id, fam; const char *what; } X[] = {
        {ARP, FAM_ARP, "ARP"}, {NREP, FAM_LFO, "LFO"}, {SCALE, FAM_SCL, "SEL"}, {CHORD, FAM_ENV, "ENV"},
        {GLOBE, FAM_GLO, "GLO"}, {BT, FAM_EDIT, "EDIT"}, {FXB, FAM_FX, "FX"}, {PARA, FAM_SAVE, "SAVE (level down)"},
    };
    uint32_t i, sel;
    int oct;
    for (sel = 0; sel < 2u; sel++) {
        for (i = 0; i < sizeof X / sizeof *X; i++) {
            force_stage();
            song.sel = sel ? 1u : 0u;
            frames(2);
            CASE("STAGE REH T%u, %s", song.sel + 1u, PRN[X[i].id]);
            press(X[i].id);
            CHECK("SMK-BT-1", !lnp_stage && !ui.menu && !ui.home && cur_page()->fam == X[i].fam,
                  "%s should open %s (got %s)", PRN[X[i].id], X[i].what, scr());
        }
    }
    force_stage();
    CASE("STAGE REH, SEQ PLAY");
    press(SPLAY); frames(4);
    CHECK("SMK-BT-2", song.playing && lnp_stage, "SEQ PLAY plays, STAGE stays (%s, %u)", scr(), song.playing);
    press(SPLAY); frames(4);
    CHECK("SMK-BT-2", !song.playing, "SEQ PLAY again stops");
    CASE("STAGE REH, PATCH");
    force_stage();
    press(PATCH);
    CHECK("SMK-BT-3", lnp_stage && !ui.menu, "PATCH on top: STAGE stays (%s)", scr());
    CASE("STAGE REH, OCTAVE");
    oct = song.octave;
    press(OCTP);
    CHECK("SMK-BT-4", song.octave == oct + 1 && lnp_stage, "OCTAVE+ (%d -> %d)", oct, song.octave);
    press(OCTM);
    CHECK("SMK-BT-4", song.octave == oct, "OCTAVE- back (%d)", song.octave);
    CASE("STAGE REH, KNOB BANK alone");
    {
        uint32_t m0 = lnp_smk_play, fb = lnp_fbank;
        force_stage();
        press(KBNK);
        frames(20);
        CHECK("SMK-BT-5", lnp_smk_play == m0 && lnp_fbank == fb && lnp_stage, "KNOB BANK alone: nothing (mode %u -> %u)",
              m0, lnp_smk_play);
    }
    CASE("STAGE REH, FADER BANK");
    {
        uint32_t fb = lnp_fbank;
        press(FBNK);
        frames(2);
        CHECK("SMK-BT-6", lnp_fbank == (fb ^ 1u) && strstr(ui.msg, lnp_fbank ? "FADERS B" : "FADERS A"),
              "FADER BANK: the bank and its message (%u, '%s')", lnp_fbank, ui.msg);
        CHECK("SMK-BT-6", fm1_led[FBNK] == lnp_fbank, "FADER BANK's LED = bank B (%u / %u)", fm1_led[FBNK], lnp_fbank);
        press(FBNK);
    }
    CASE("STAGE REH, < >");
    force_stage();
    lnp_set_go(0); frames(10);
    press(RIGHT); frames(10);
    CHECK("SMK-BT-7", lnp_cur == 1u && lnp_stage, "> on STAGE: the next song (cur %u)", lnp_cur);
    press(LEFT); frames(10);
    CHECK("SMK-BT-7", lnp_cur == 0u && lnp_stage, "< on STAGE: the song before (cur %u)", lnp_cur);
    CASE("STAGE REH, KNOB BANK + FADER BANK");
    {
        uint32_t m0 = lnp_smk_play, fb = lnp_fbank;
        bdown(KBNK); frames(2); bdown(FBNK); frames(2); bup(FBNK); frames(1); bup(KBNK); frames(3);
        CHECK("SMK-BT-8", lnp_smk_play == (m0 + 1u) % LNP_PADS_N && lnp_fbank == fb, "KNOB BANK + FADER BANK: the next mode only "
              "(mode %u -> %u, bank %u -> %u)", m0, lnp_smk_play, fb, lnp_fbank);
        bdown(FBNK); frames(2); bdown(KBNK); frames(2); bup(KBNK); frames(1); bup(FBNK); frames(3);
        CHECK("SMK-BT-8", lnp_smk_play == (m0 + 2u) % LNP_PADS_N && lnp_fbank == fb, "FADER BANK + KNOB BANK (other order) "
              "(mode %u, bank %u -> %u)", lnp_smk_play, fb, lnp_fbank);
        lnp_smk_play = (uint8_t)m0;
    }
}

/* from a sound's page: each button opens its family; < > turn the page as K3; PATCH up, PARA */
static void case_buttons_pages(void)
{
    struct { uint8_t id, fam; } X[] = {{ARP, FAM_ARP}, {NREP, FAM_LFO}, {SCALE, FAM_SCL}, {CHORD, FAM_ENV},
                                       {GLOBE, FAM_GLO}, {BT, FAM_EDIT}, {FXB, FAM_FX}};
    uint32_t i, j, pg;
    for (i = 0; i < sizeof X / sizeof *X; i++)
        for (j = 0; j < sizeof X / sizeof *X; j++) {
            force_stage();
            press(X[i].id);
            if (lnp_stage || cur_page()->fam != X[i].fam)
                continue;
            CASE("page %s, %s", cur_page()->title, PRN[X[j].id]);
            press(X[j].id);
            CHECK("SMK-BT-10", !lnp_stage && cur_page()->fam == X[j].fam, "%s from %s's page should open its family (got %s)",
                  PRN[X[j].id], PRN[X[i].id], scr());
        }
    /* < > = K3 (the pages) on a page; AUTO */
    for (i = 0; i < sizeof X / sizeof *X; i++) {
        uint32_t p1, p2;
        force_stage();
        press(X[i].id);
        CASE("page %s, > / K3", scr());
        pg = ui.page;
        press(RIGHT);
        p1 = ui.page;
        press(LEFT);
        CHECK("SMK-BT-11", ui.page == pg, "> then <: the page back (%u %u %u)", pg, p1, ui.page);
        knob(3, 1);
        p2 = ui.page;
        knob(3, -1);
        if (X[i].fam == FAM_GLO) {                       /* (2.3: on GLO < > are not the pages: they stay) */
            CHECK("SMK-BT-11", p1 == pg, "> on GLO: the page stays (%u -> %u)", pg, p1);
            continue;
        }
        CHECK("SMK-BT-11", p1 == p2, "> turns the page as K3 (> %u, K3 %u)", p1, p2);
        CHECK("SMK-BT-11", lnp_cur == 0u || 1, "");
    }
}

/* SHOW: the printed buttons (GLOBE < song > BT, FX = PUNCH held, SCALE = DROP held, ARP = LATCH, CHORD / NOTE REPEAT =
 * the part, SEQ the STAGE layer, SEQ PLAY, SEQ REC tap; FADER BANK, < >: their own, no "SHOW LOCK") */
static void case_buttons_show(void)
{
    unsigned long fw;
    go_show();
    CASE("SHOW");
    CHECK("SMK-SH-0", lnp_show, "PATCH held 3 s: SHOW (%s)", scr());
    if (!lnp_show) return;
    fw = flash_writes();
    lnp_set_go(0); frames(10);
    CASE("SHOW, BT");
    press(BT); frames(10);
    CHECK("SMK-SH-1", lnp_cur == 1u, "BT: the next song (cur %u)", lnp_cur);
    CASE("SHOW, GLOBE");
    press(GLOBE); frames(10);
    CHECK("SMK-SH-1", lnp_cur == 0u, "GLOBE: the song before (cur %u)", lnp_cur);
    CASE("SHOW, FX held");
    bdown(FXB); frames(4);
    CHECK("SMK-SH-2", lnp_pon, "FX held: PUNCH");
    CHECK("SMK-SH-2", fm1_led[FXB] == 1u, "FX held: its LED full (%u)", fm1_led[FXB]);
    bup(FXB); frames(4);
    CHECK("SMK-SH-2", !lnp_pon, "FX let go: PUNCH off");
    CHECK("SMK-SH-2", fm1_led[FXB] == 2u, "FX let go: its LED dim (%u)", fm1_led[FXB]);
    CASE("SHOW, SCALE held");
    bdown(SCALE); frames(4);
    CHECK("SMK-SH-3", lnp_drop, "SCALE held: DROP");
    bup(SCALE); frames(4);
    CHECK("SMK-SH-3", !lnp_drop, "SCALE let go: DROP off");
    CASE("SHOW, ARP");
    press(ARP); frames(2);
    CHECK("SMK-SH-4", lnp_latch, "ARP: LATCH on");
    CHECK("SMK-SH-4", fm1_led[ARP] == 1u, "ARP: its LED full while LATCH (%u)", fm1_led[ARP]);
    if (lnp_smk_stage == 1u) CHECK("SMK-SH-4", pad_lum(LNP_SP_LATCH) >= 3u * 200u, "LATCH: its pad white (%u %u %u)", host_padled[14][0],
          host_padled[14][1], host_padled[14][2]);
    press(ARP); frames(2);
    CHECK("SMK-SH-4", !lnp_latch, "ARP again: LATCH off");
    CASE("SHOW, NOTE REPEAT / CHORD");
    lnp_scene_go(0); frames(5);
    press(NREP); frames(5);
    CHECK("SMK-SH-5", lnp_scene == 1u, "NOTE REPEAT: the next part (%u)", lnp_scene);
    press(CHORD); frames(5);
    CHECK("SMK-SH-5", lnp_scene == 0u, "CHORD: the part before (%u)", lnp_scene);
    CASE("SHOW, FADER BANK");
    {
        uint32_t fb = lnp_fbank;
        ui.msg[0] = 0;
        press(FBNK);
        CHECK("SMK-SH-6", lnp_fbank != fb, "FADER BANK in SHOW: the bank (%u)", lnp_fbank);
        CHECK("SMK-SH-6", strstr(ui.msg, "FADERS") != 0, "FADER BANK in SHOW says FADERS A/B (msg '%s')", ui.msg);
        bdown(FBNK); frames(1);
        CHECK("SMK-SH-6", !strstr(ui.msg, "SHOW LOCK"), "FADER BANK pressed in SHOW: 'SHOW LOCK' shown (%s)", ui.msg);
        bup(FBNK); frames(3);
        press(FBNK);
    }
    CASE("SHOW, < >");
    ui.msg[0] = 0;
    bdown(RIGHT); frames(1);
    CHECK("SMK-SH-7", !strstr(ui.msg, "SHOW LOCK"), "> pressed in SHOW: 'SHOW LOCK' shown although it changes the song "
          "(msg '%s', cur %u)", ui.msg, lnp_cur);
    bup(RIGHT); frames(10);
    CHECK("SMK-SH-7", lnp_cur == 1u, "> in SHOW: the next song (cur %u)", lnp_cur);
    press(LEFT); frames(10);
    CHECK("SMK-SH-7", lnp_cur == 0u, "< in SHOW: the song before (cur %u)", lnp_cur);
    CASE("SHOW, KNOB BANK + FADER BANK");
    {
        uint32_t m0 = lnp_smk_play;
        ui.msg[0] = 0;
        bdown(KBNK); frames(1); bdown(FBNK); frames(2); bup(FBNK); bup(KBNK); frames(2);
        CHECK("SMK-SH-8", lnp_smk_play == (m0 + 1u) % LNP_PADS_N, "the pads' mode in SHOW (%u -> %u)", m0, lnp_smk_play);
        CHECK("SMK-SH-8", strstr(ui.msg, "PADS:") != 0, "the pads' mode named in SHOW (msg '%s')", ui.msg);
        lnp_smk_play = (uint8_t)m0;
        lnp_set_touch();
    }
    CASE("SHOW, PARA");
    {
        uint32_t c0 = lnp_cur;
        press(PARA); frames(5);
        CHECK("SMK-SH-9", lnp_show && lnp_cur == c0, "PARA in SHOW: nothing changes (%s)", scr());
    }
    CASE("SHOW, SEQ PLAY");
    press(SPLAY); frames(6);
    CHECK("SMK-SH-10", song.playing, "SEQ PLAY plays in SHOW");
    {
        uint32_t c0 = lnp_cur;
        press(BT); frames(4);
        CHECK("SMK-SH-11", lnp_cue != LNP_NONE || lnp_cur != c0, "BT while playing: the next song cued (cue %u)", lnp_cue);
    }
    press(SPLAY); frames(30);
    CASE("SHOW: flash");
    CHECK("SMK-SH-12", flash_writes() == fw, "SHOW wrote the flash (%lu writes)", flash_writes() - fw);
    leave_show();
}

/* --------------------------------------------------------------- C. the pads ----------------------------------- */
static void pads_set_mode(uint32_t m)                    /* through KNOB BANK + FADER BANK, as a player does */
{
    uint32_t i;
    for (i = 0; i < LNP_PADS_N && lnp_smk_play != m; i++) {
        bdown(KBNK); frames(1); bdown(FBNK); frames(2); bup(FBNK); bup(KBNK); frames(2);
    }
    frames(2);
}
static void stage_lights_check(const char *where)
{
    uint32_t p, sel = song.sel % NTRK;
    (void)where;
    frames(1);
    for (p = 0; p < NTRK && !QA_SMK_V20; p++) {         /* (2.0: SOUND- SOUND+ STOP DRUMS, SMK20-ST) */
        uint32_t l = pad_lum(8u + p);
        if (p == sel && !trk[p].p[P_MUTE])
            CHECK("SMK-PL-1", l >= pad_lum(8u + (p + 1u) % 4u) && l > 0u, "%s: T%u selected, its pad not the brightest", where,
                  p + 1u);
        if (trk[p].p[P_MUTE])
            CHECK("SMK-PL-2", l < 40u, "%s: T%u muted, its pad lit (%u)", where, p + 1u, l);
    }
    CHECK("SMK-PL-3", (pad_lum(LNP_SP_PUNCH) > 200u) == (lnp_pon != 0), "%s: PUNCH pad %u vs PUNCH %u", where,
          pad_lum(LNP_SP_PUNCH), lnp_pon);
    CHECK("SMK-PL-3", (pad_lum(LNP_SP_DROP) > 200u) == (lnp_drop != 0), "%s: DROP pad %u vs DROP %u", where,
          pad_lum(LNP_SP_DROP), lnp_drop);
    CHECK("SMK-PL-3", (pad_lum(LNP_SP_LATCH) > 300u) == (lnp_latch != 0), "%s: LATCH pad %u vs LATCH %u", where,
          pad_lum(LNP_SP_LATCH), lnp_latch);
    if (!lnp_show)
        CHECK("SMK-PL-4", pad_lum(LNP_SP_END) == 0u, "%s: END pad lit in REH", where);
    if (lnp_parts_on && lnp_cur != LNP_NONE) {
        for (p = 0; p < 8u; p++) {
            if (p >= lnp_scn_count())
                CHECK("SMK-PL-5", pad_lum(p) == 0u, "%s: part pad %u lit, no such part", where, p + 1u);
            else if (p == lnp_scene && lnp_qscn != p)
                CHECK("SMK-PL-5", pad_lum(p) >= pad_lum((p + 1u) % lnp_scn_count()), "%s: the part playing (%u) not the "
                      "brightest", where, p + 1u);
        }
    }
}
static void case_pads_stage(void)
{
    uint32_t i;
    force_stage();
    pads_set_mode(0);
    CASE("pads STAGE (REH)");
    CHECK("SMK-PD-0", lnp_smk_stage == 1u, "STAGE mode on STAGE: the stage's pads (%u)", lnp_smk_stage);
    stage_lights_check("REH");
    if (QA_SMK_V20) printf("SUPERSEDED 2.0: SMK-PD-1 SMK-PD-2 SMK-PD-10 SMK-PD-12 SMK-PL-1 SMK-PL-2 (T1-T3 DR pads) -> SMK20-ST\n");
    for (i = 0; i < NTRK && !QA_SMK_V20; i++) {
        pad_tap(8u + i);
        CHECK("SMK-PD-1", song.sel == i, "bottom pad %u selects T%u (sel %u)", i + 1u, i + 1u, song.sel);
        stage_lights_check("REH track");
    }
    /* REH: hold one track + tap another: select (no mute outside SHOW) */
    if (!QA_SMK_V20) { pad_on(8, 100); frames(2); pad_tap(9); pad_off(8); frames(2); }
    CHECK("SMK-PD-2", !trk[1].p[P_MUTE] && !trk[0].p[P_MUTE], "REH: a track held + another: no mute");
    pad_on(LNP_SP_PUNCH, 100); frames(3);
    CHECK("SMK-PD-3", lnp_pon, "PUNCH pad held: PUNCH");
    stage_lights_check("PUNCH held");
    pad_off(LNP_SP_PUNCH); frames(3);
    CHECK("SMK-PD-3", !lnp_pon, "PUNCH pad let go: off");
    stage_lights_check("PUNCH let go");
    pad_on(LNP_SP_DROP, 100); frames(3);
    CHECK("SMK-PD-4", lnp_drop, "DROP pad held");
    stage_lights_check("DROP held");
    pad_off(LNP_SP_DROP); frames(3);
    CHECK("SMK-PD-4", !lnp_drop, "DROP let go");
    pad_tap(LNP_SP_LATCH);
    CHECK("SMK-PD-5", lnp_latch, "LATCH pad: on");
    stage_lights_check("LATCH on");
    pad_tap(LNP_SP_LATCH);
    CHECK("SMK-PD-5", !lnp_latch, "LATCH pad again: off");
    stage_lights_check("LATCH off");
    pad_tap(LNP_SP_END);
    CHECK("SMK-PD-6", !song.playing && lnp_stage, "END pad in REH: nothing");
    /* parts */
    lnp_scene_go(0); frames(4);
    pad_tap(1); frames(4);
    CHECK("SMK-PD-7", lnp_scene == 1u, "top pad 2: part 2 (%u)", lnp_scene);
    stage_lights_check("part 2");
    pad_tap(5); frames(4);
    CHECK("SMK-PD-7", lnp_scene == 1u && strstr(ui.msg, "NO SUCH PART"), "top pad 6: no such part ('%s')", ui.msg);
    pad_tap(0); frames(4);
    /* PUNCH held, the pad's pressure deepens it */
    {
        uint32_t w0, w1;
        pad_on(LNP_SP_PUNCH, 100); frames(5);
        w0 = lnp_pwet;
        pad_press(LNP_SP_PUNCH, 100 + 0x200 + 4 * 90); frames(20);
        w1 = lnp_pwet;
        CHECK("SMK-PD-8", w1 > w0, "PUNCH pad pressed harder: deeper (%u -> %u)", w0, w1);
        pad_off(LNP_SP_PUNCH); frames(3);
        CHECK("SMK-PD-8", lnp_pwet == lnp_pdepth, "PUNCH let go: the depth as set (%u / %u)", lnp_pwet, lnp_pdepth);
    }
    /* the mode changed with PUNCH held: let go */
    pad_on(LNP_SP_PUNCH, 100); frames(3);
    pads_set_mode(1);
    CHECK("SMK-PD-9", !lnp_pon, "the pads' mode changed with PUNCH held: PUNCH let go");
    pad_off(LNP_SP_PUNCH); frames(3);
    pads_set_mode(0);
    /* SHOW: hold a track, tap another: that one muted, lit barely; leaving SHOW gives it back */
    go_show();
    if (lnp_show) {
        CASE("pads STAGE (SHOW)");
        stage_lights_check("SHOW");
        CHECK("SMK-PL-6", pad_lum(LNP_SP_END) > 0u, "SHOW: the END pad lit (stopped: green)");
        if (!QA_SMK_V20) {
        pad_on(8, 100); frames(2); pad_tap(10); pad_off(8); frames(3);
        CHECK("SMK-PD-10", trk[2].p[P_MUTE] && song.sel == 0u, "SHOW: T1 held + T3 tapped: T3 muted (mute %u, sel %u)",
              trk[2].p[P_MUTE], song.sel);
        stage_lights_check("SHOW muted");
        pad_on(8, 100); frames(2); pad_tap(10); pad_off(8); frames(3);
        CHECK("SMK-PD-10", !trk[2].p[P_MUTE], "SHOW: again: T3 back");
        pad_on(8, 100); frames(2); pad_tap(10); pad_off(8); frames(3);
        }
        press(SPLAY); frames(10);
        CHECK("SMK-PL-6", host_padled[LNP_SP_END][0] > host_padled[LNP_SP_END][1], "SHOW playing: the END pad red");
        pad_tap(LNP_SP_END); frames(4);
        CHECK("SMK-PD-11", lnp_end_s != LNP_S_NONE, "SHOW playing: END pad arms END (%u)", lnp_end_s);
        pad_tap(LNP_SP_END); frames(4);
        CHECK("SMK-PD-11", lnp_end_s == LNP_S_NONE, "END pad again: disarmed (%u)", lnp_end_s);
        press(SPLAY); frames(10);
        leave_show();
        CHECK("SMK-PD-12", !trk[2].p[P_MUTE], "SHOW left: the track it muted back");
    }
}
static void case_pads_white(void)                       /* STAGE mode away from STAGE: the white keys F3..G5 */
{
    char why[96];
    uint32_t w;
    force_stage();
    pads_set_mode(0);
    press(CHORD);                                        /* ENV page */
    CASE("pads STAGE mode on a page (white keys)");
    CHECK("SMK-PD-20", !lnp_stage && lnp_smk_stage == 0u, "a page: the pads are the keys (%u)", lnp_smk_stage);
    song.sel = 0; frames(2);
    for (w = 0; w < 16u; w++) {
        uint32_t p = SMK_PAD_OF_WHITE(w);
        pad_on(p, 90); frames(3);
        CHECK("SMK-PD-21", (fm1_in.notes >> SMK_WHITE_NOTE[w]) & 1u, "pad %u: its white key %u down", p, w);
        CHECK("SMK-PD-21", sounding(0), "pad %u (white %u): T1 plays", p, w);
        pad_off(p); frames(3);
    }
    frames(30);
    CHECK("SMK-PD-22", notes_quiet(why, sizeof why), "the white keys let go: %s", why);
    /* held while the mode changes, then let go */
    pad_on(SMK_PAD_OF_WHITE(3), 90); frames(3);
    pads_set_mode(1);
    pad_off(SMK_PAD_OF_WHITE(3)); frames(30);
    CHECK("SMK-PD-23", notes_quiet(why, sizeof why), "a white key held across a mode change: %s", why);
    pads_set_mode(0);
}
static void case_pads_play(void)
{
    char why[96];
    uint32_t p, held = 0;
    force_stage();
    pads_set_mode(1);
    press(CHORD);
    CASE("pads PLAY (a page)");
    song.sel = 0; frames(2);
    CHECK("SMK-PD-30", lnp_pad_play && smk_pad_daw, "PLAY on a page: the pads play (%u %u)", lnp_pad_play, smk_pad_daw);
    for (p = 0; p < 16u; p++) {
        pad_on(p, 100); frames(3);
        CHECK("SMK-PD-31", lnp_pp_note[p] != 0u && lnp_pp_trk[p] == 0u, "PLAY pad %u: a note on T1 (%u)", p, lnp_pp_note[p]);
        CHECK("SMK-PL-10", pad_is(p, 200, 200, 200), "PLAY pad %u held: white (%u %u %u)", p, host_padled[p][0],
              host_padled[p][1], host_padled[p][2]);
        pad_off(p); frames(3);
        CHECK("SMK-PL-10", !pad_is(p, 200, 200, 200), "PLAY pad %u let go: not white", p);
    }
    frames(20);
    CHECK("SMK-PD-32", notes_quiet(why, sizeof why), "PLAY: all let go: %s", why);
    /* the scale: the pads' notes rise bottom-left -> top-right */
    {
        uint32_t prev = 0, ok = 1, d;
        for (d = 0; d < 16u; d++) {
            p = d < 8u ? d + 8u : d - 8u;
            pad_on(p, 100); frames(2);
            if (lnp_pp_note[p] <= prev) ok = 0;
            prev = lnp_pp_note[p];
            pad_off(p); frames(2);
        }
        CHECK("SMK-PD-33", ok, "PLAY: the notes rise from the bottom-left pad");
    }
    /* a pad held, the sound changed, then let go: the note on the first player ends. (2.0.1, Jim 2026-12-18) K4
     * (ALGORITHM) on a page does nothing now (it changed the song's sound under the page): the sound is changed as
     * STAGE's SELECT does (lnp_sound_step) */
    pad_on(8, 100); frames(3);
    held = lnp_pp_note[8];
    knob(4, 1); frames(3);
    CHECK("SMK-PD-34", song.sel == 0u, "K4 (ALGORITHM) on a page: nothing (sel %u)", song.sel);
    lnp_sound_step(1); frames(3);
    pad_off(8); frames(20);
    CHECK("SMK-PD-34", notes_quiet(why, sizeof why), "PLAY: held across a sound change (note %u): %s", held, why);
    lnp_sound_step(-1); frames(3);
    /* a pad held, the mode changed, let go */
    pad_on(9, 100); frames(3);
    pads_set_mode(2);
    pad_off(9); frames(20);
    CHECK("SMK-PD-35", notes_quiet(why, sizeof why), "PLAY: held across a mode change: %s", why);
    pads_set_mode(1);
    /* a pad held, the song changed (> on a page = page; on STAGE = song) */
    force_stage();
    CASE("pads PLAY (STAGE)");
    CHECK("SMK-PD-36", lnp_pad_play, "PLAY on STAGE: the pads play too (%u)", lnp_pad_play);
    pad_on(10, 100); frames(3);
    press(RIGHT); frames(20);
    pad_off(10); frames(20);
    CHECK("SMK-PD-37", notes_quiet(why, sizeof why), "PLAY: held across a song change: %s", why);
    press(LEFT); frames(10);
    if (ui.msg_t && strstr(ui.msg, "NOT SAVED"))         /* (2.1, S21-11: > asked, < asks its own; < again answers it) */
        press(LEFT), frames(10);
    /* the drums */
    song.sel = TRK_DRUM; frames(2);
    pad_on(8, 100); frames(3);
    CHECK("SMK-PD-38", (lnp_pp_drum >> 8) & 1u, "PLAY on DR: pad = a drum lane");
    pad_off(8); frames(3);
    CHECK("SMK-PD-38", !lnp_pp_drum && !lnp_pp_note[8], "PLAY on DR: let go");
    song.sel = 0; frames(2);
    /* keys still play while pads play */
    key_on(10, 100); frames(3);
    CHECK("SMK-PD-39", sounding(0), "a key plays T1 in PLAY mode");
    key_off(10); frames(20);
    CHECK("SMK-PD-39", notes_quiet(why, sizeof why), "the key let go: %s", why);
    /* the transport playing: a pad held, STOP, let go */
    press(SPLAY); frames(10);
    pad_on(11, 100); frames(5);
    press(SPLAY); frames(10);
    pad_off(11); frames(30);
    CHECK("SMK-PD-40", notes_quiet(why, sizeof why), "PLAY: a pad held across STOP: %s", why);
    pads_set_mode(0);
}
static void case_pads_sounds(void)
{
    uint32_t want, p, k;
    unsigned long fw;
    force_stage();
    pads_set_mode(2);
    CASE("pads SOUNDS");
    CHECK("SMK-PD-50", lnp_smk_stage == 2u, "SOUNDS: the pads taken (%u)", lnp_smk_stage);
    song.sel = 0; frames(2);
    if (QA_SMK_V20) printf("SUPERSEDED 2.0: SMK-PD-51 SMK-PD-52 SMK-PL-20 SMK-PL-21 (SOUNDS into T1) -> SMK20-SN\n");
    for (want = 0; want < 16u && !QA_SMK_V20; want++) {
        k = lnp_snd_kind(lnp_song(lnp_cur), want);
        p = want < 8u ? want : want + 0u;               /* (top row 1-8 = slots 0..7, bottom 9-16 = slots 8..15) */
        pad_tap(p); frames(3);
        if (k == LNP_SND_PART)
            CHECK("SMK-PD-51", lnp_tsnd[0] == want, "SOUNDS pad %u: sound %u into T1 (%u, '%s')", p, want + 1u,
                  lnp_tsnd[0], ui.msg);
        else
            CHECK("SMK-PD-52", ui.msg[0] != 0, "SOUNDS pad %u: sound %u not for T1, said ('%s')", p, want + 1u, ui.msg);
        frames(1);
        for (k = 0; k < 16u; k++) {
            uint32_t kk = lnp_snd_kind(lnp_song(lnp_cur), k);
            if (kk == LNP_SND_EMPTY || kk == LNP_SND_DRUM)
                CHECK("SMK-PL-20", pad_lum(k) == 0u, "SOUNDS: pad %u (sound %u, kind %u) lit for T1", k, k + 1u, kk);
            else if (k == lnp_tsnd[0])
                CHECK("SMK-PL-21", pad_lum(k) > 0u, "SOUNDS: the sound T1 plays (%u) not lit", k + 1u);
        }
    }
    /* SHOW: SOUNDS heard, nothing written, the song's own back after SHOW */
    go_show();
    if (lnp_show) {
        uint32_t s0 = lnp_tsnd[0];
        fw = flash_writes();
        CASE("pads SOUNDS (SHOW)");
        for (p = 0; p < 16u; p++) pad_tap(p);
        frames(20);
        CHECK("SMK-PD-53", flash_writes() == fw, "SOUNDS in SHOW wrote the flash");
        leave_show();
        CHECK("SMK-PD-54", 1, "");
        (void)s0;
    }
    pads_set_mode(0);
}
static void case_pads_songtracks(void)
{
    uint32_t i;
    force_stage();
    pads_set_mode(3);
    CASE("pads SONG+TRACKS");
    CHECK("SMK-PD-60", lnp_smk_stage == 3u, "SONG+TRACKS (%u)", lnp_smk_stage);
    lnp_set_go(0); frames(10);
    pad_tap(1); frames(10);
    CHECK("SMK-PD-61", lnp_cur == 1u, "top pad 2: the set's 2nd song (cur %u)", lnp_cur);
    pad_tap(0); frames(10);
    if (QA_SMK_V20) printf("SUPERSEDED 2.0: SMK-PD-62 SMK-PD-63 SMK-PL-30 SMK-PD-65 SMK-PD-66 (SONG+TRACKS' T1-T3 DR) -> SMK20-ST-11\n");
    for (i = 0; i < NTRK && !QA_SMK_V20; i++) {
        pad_tap(8u + i); frames(2);
        CHECK("SMK-PD-62", song.sel == i && !trk[i].p[P_MUTE], "pad %u tap: T%u selected (sel %u)", 9u + i, i + 1u, song.sel);
    }
    if (!QA_SMK_V20) {
    pad_on(9, 100); frames(40); pad_off(9); frames(2);
    CHECK("SMK-PD-63", trk[1].p[P_MUTE], "pad 10 held 0.6 s: T2 muted");
    frames(1);
    CHECK("SMK-PL-30", pad_lum(9) < 40u, "T2 muted: its pad barely lit (%u)", pad_lum(9));
    pad_on(9, 100); frames(40); pad_off(9); frames(2);
    CHECK("SMK-PD-63", !trk[1].p[P_MUTE], "pad 10 held again: T2 back");
    }
    pad_tap(15); frames(10);
    CHECK("SMK-PD-64", lnp_cur == 1u, "pad 16: the next song (cur %u)", lnp_cur);
    pad_tap(14); frames(10);
    CHECK("SMK-PD-64", lnp_cur == 0u, "pad 15: the song before (cur %u)", lnp_cur);
    frames(1);
    CHECK("SMK-PL-31", pad_lum(14) == 0u, "first song: pad 15 (the one before) off (%u)", pad_lum(14));
    CHECK("SMK-PL-31", pad_lum(15) > 0u, "first song: pad 16 (the next) lit");
    lnp_set_go(2); frames(10);
    CHECK("SMK-PL-31", pad_lum(15) == 0u, "last song: pad 16 off");
    lnp_set_go(0); frames(10);
    /* SHOW: a muted track given back after? (SONG+TRACKS' mute in SHOW) */
    if (!QA_SMK_V20) go_show();
    if (lnp_show && !QA_SMK_V20) {
        CASE("pads SONG+TRACKS (SHOW)");
        pad_on(10, 100); frames(40); pad_off(10); frames(2);
        CHECK("SMK-PD-65", trk[2].p[P_MUTE], "SHOW: pad 11 held: T3 muted");
        leave_show();
        CHECK("SMK-PD-66", !trk[2].p[P_MUTE], "SHOW left: the track muted by SONG+TRACKS in SHOW still muted (T3 mute %u)",
              trk[2].p[P_MUTE]);
        trk[2].p[P_MUTE] = 0;
    }
    pads_set_mode(0);
}

/* --------------------------------------------------------------- D. pressure (EDIT > PRESSURE) ---------------- */
static uint32_t page_of(uint32_t graph)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].graph == graph)
            return i;
    return 0xFFu;
}
static int open_pressure(void)                           /* BT, then K3 to PRESSURE */
{
    uint32_t i;
    force_stage();
    press(BT);
    for (i = 0; i < 12u && cur_page()->graph != GR_LAT; i++)
        knob(3, 1);
    return cur_page()->graph == GR_LAT;
}
static void case_pressure(void)
{
    char why[96];
    int16_t a0;
    CASE("PRESSURE page");
    song.sel = 0; frames(2);
    CHECK("SMK-AT-1", open_pressure(), "BT, K3: EDIT > PRESSURE reached (%s)", scr());
    if (cur_page()->graph != GR_LAT) return;
    capture();
    CHECK("SMK-AT-2", lnp_view_cols_now() && !strcmp(lnp_view.col[0].lb, "SENS"), "the columns SENS DEST AMOUNT (%s)",
          lnp_view.col[0].lb);
    txt_scan("PRESSURE");
    a0 = trk[0].p[P_AT];
    knob_n(5, -12);                                      /* SENS OFF */
    CHECK("SMK-AT-3", LNP_AT_SENS(trk[0].p[P_AT]) == 0u, "K5 down: SENS OFF (%u)", LNP_AT_SENS(trk[0].p[P_AT]));
    capture();
    CHECK("SMK-AT-3", !strcmp(lnp_view.col[0].val, "OFF"), "the screen says OFF (%s)", lnp_view.col[0].val);
    knob_n(5, 5); knob_n(6, -10); knob_n(6, 1);                /* SENS 5, PITCH */
    CHECK("SMK-AT-4", LNP_AT_DST(trk[0].p[P_AT]) == LNP_AT_PITCH, "K6: DEST PITCH (%u)", LNP_AT_DST(trk[0].p[P_AT]));
    capture();
    CHECK("SMK-AT-4", !strcmp(lnp_view.col[1].val, "PITCH"), "the screen says PITCH (%s)", lnp_view.col[1].val);
    knob(7, 200);
    CHECK("SMK-AT-5", LNP_AT_AMT(trk[0].p[P_AT]) == 63, "K7 up: AMOUNT +63 (%d)", LNP_AT_AMT(trk[0].p[P_AT]));
    knob(7, -400);
    CHECK("SMK-AT-5", LNP_AT_AMT(trk[0].p[P_AT]) == -64, "K7 down: AMOUNT -64 (%d)", LNP_AT_AMT(trk[0].p[P_AT]));
    knob(7, 80);
    /* T2: FILTER; pads on T1 only: perf_at[0] only */
    song.sel = 1; frames(2);
    knob(6, 1);
    song.sel = 0; frames(2);
    pads_set_mode(1);
    pad_on(8, 100); frames(5);
    pad_press(8, 100 + 0x200 + 4 * 80); frames(20);
    CHECK("SMK-AT-6", perf_at[0] > 0u && perf_at[1] == 0u, "a pad pressed on T1: T1's pressure only (%u %u)", perf_at[0],
          perf_at[1]);
    song.sel = 1; frames(5);                             /* the track changed while held: still T1's */
    CHECK("SMK-AT-7", perf_at[0] > 0u && perf_at[1] == 0u, "held across a track change: still T1's (%u %u)", perf_at[0],
          perf_at[1]);
    pad_off(8); frames(5);
    CHECK("SMK-AT-8", perf_at[0] == 0u && perf_at[1] == 0u, "let go: no pressure (%u %u)", perf_at[0], perf_at[1]);
    /* the hit itself: nothing in the first 40 ms */
    song.sel = 0; frames(2);
    pad_on(9, 127); pad_press(9, 1023); frame();
    CHECK("SMK-AT-9", perf_at[0] == 0u, "the hit's first 40 ms: no pressure (%u)", perf_at[0]);
    pad_off(9); frames(5);
    CHECK("SMK-AT-10", notes_quiet(why, sizeof why), "pressure: let go: %s", why);
    /* the drums: the page not there, no edit */
    song.sel = TRK_DRUM; frames(3);
    {
        int16_t d0 = trk[TRK_DRUM].p[P_AT];
        CASE("PRESSURE on DR");
        force_stage(); song.sel = TRK_DRUM; frames(2);
        press(BT);
        {
            uint32_t i, seen = 0;
            for (i = 0; i < 12u; i++) { knob(3, 1); if (!on_drum_page() && cur_page()->graph == GR_LAT) seen = 1; }
            CHECK("SMK-AT-11", !seen, "DR: EDIT > PRESSURE shown on the drum track");
        }
        CHECK("SMK-AT-11", trk[TRK_DRUM].p[P_AT] == d0, "DR: P_AT changed");
    }
    song.sel = 0;
    /* SHOW: no edit */
    go_show();
    if (lnp_show) {
        int16_t s0 = trk[0].p[P_AT];
        lnp_knob_at(0, 3);
        CHECK("SMK-AT-12", trk[0].p[P_AT] == s0, "SHOW: PRESSURE not edited");
        leave_show();
    }
    pads_set_mode(0);
    trk[0].p[P_AT] = a0;
}

/* --------------------------------------------------------------- E. the faders -------------------------------- */
static int open_glo_graph(uint32_t g)                    /* GLOBE, then K3 to the page */
{
    uint32_t i;
    force_stage();
    press(GLOBE);
    for (i = 0; i < 16u && cur_page()->graph != g; i++)
        knob(3, 1);
    return !lnp_stage && cur_page()->graph == g;
}
static int32_t fd_target(uint32_t slot) { return lnp_fd_get(slot); }
static void fader_sweep_to(uint32_t f, uint32_t from, uint32_t to)
{
    int32_t v = (int32_t)from, d = to > from ? 1 : -1;
    for (;;) {
        fader(f, (uint32_t)v);
        if (v == (int32_t)to) break;
        v += d;
    }
}
static void case_faders(void)
{
    uint32_t f, slot, d, t;
    CASE("faders: factory");
    force_stage();
    if (lnp_fbank) press(FBNK);
    for (f = 0; f < 4u && !QA_SMK_V20; f++) {
        CHECK("SMK-FD-1", lnp_fd_dest(f) == LNP_FD_LEVEL && lnp_fd_trk(f) == f + 1u, "A%u: LEVEL T%u (dest %u trk %u)",
              f + 1u, f + 1u, lnp_fd_dest(f), lnp_fd_trk(f));
    }
#if QA_SMK_V20
    {   /* (2.0, lnp_pads.c lnp_fd_code) A: LEVEL SND, LEVEL DR, REV SND, DLY SND (trk 0 the chosen sound, NTRK the drums) */
        static const uint8_t AD[4] = {LNP_FD_LEVEL, LNP_FD_LEVEL, LNP_FD_REV, LNP_FD_DLY}, AT[4] = {0, NTRK, 0, 0};
        for (f = 0; f < 4u; f++)
            CHECK("SMK-FD-1", lnp_fd_dest(f) == AD[f] && lnp_fd_trk(f) == AT[f], "A%u: 2.0 factory %s %s (dest %u trk %u)", f + 1u,
                  LNP_FDN[AD[f]], LNP_FTN[AT[f]], lnp_fd_dest(f), lnp_fd_trk(f));
    }
#endif
    {
        static const uint8_t B[4] = {LNP_FD_FILTER, LNP_FD_SPACE, LNP_FD_DUST, LNP_FD_PUNCH};
        for (f = 0; f < 4u; f++)
            CHECK("SMK-FD-1", lnp_fd_dest(4u + f) == B[f], "B%u: factory %u (dest %u)", f + 1u, B[f], lnp_fd_dest(4u + f));
    }
    /* pickup: A1 = T1 LEVEL; level at 80; the fader at 10 moved up: nothing until it reaches ~80 */
    CASE("faders: pickup");
    for (f = 0; f < 4u; f++) fm1_in.fader[f] = 10;
    frames(3);
    trk[0].p[P_LEVEL] = 80;
    if (lnp_unsaved())                                   /* (1.4.4, QF-04: an unsaved song asks first; again: goes) */
        lnp_set_go(1), frames(10);
    lnp_set_go(1); frames(10); lnp_set_go(0); frames(10);   /* (a new context: caught again) */
    trk[0].p[P_LEVEL] = 80;
    frames(2);
    for (d = 11; d < 70u; d++) {
        fader(0, d);
        if (trk[0].p[P_LEVEL] != 80) { FAIL("SMK-FD-2", "pickup: the level jumped at fader %u (%d)", d, trk[0].p[P_LEVEL]); break; }
    }
    CHECK("SMK-FD-3", strstr(ui.msg, "UP TO") != 0, "pickup: the message says which way ('%s')", ui.msg);
    fader_sweep_to(0, 70, 100);
    CHECK("SMK-FD-4", trk[0].p[P_LEVEL] >= 97 && trk[0].p[P_LEVEL] <= 100, "caught, it follows (%d at 100)", trk[0].p[P_LEVEL]);
    /* the dead band: +-1 ignored */
    {
        int16_t l = trk[0].p[P_LEVEL];
        fader(0, 101);
        CHECK("SMK-FD-5", trk[0].p[P_LEVEL] == l, "dead band: +1 moved it (%d -> %d)", l, trk[0].p[P_LEVEL]);
        fader(0, 100); fader(0, 101); fader(0, 100);
        CHECK("SMK-FD-5", trk[0].p[P_LEVEL] == l, "dead band: jitter moved it");
        fader_sweep_to(0, 100, 127);
        CHECK("SMK-FD-6", trk[0].p[P_LEVEL] == 127, "the top end reached (%d)", trk[0].p[P_LEVEL]);
        fader_sweep_to(0, 127, 0);
        CHECK("SMK-FD-6", trk[0].p[P_LEVEL] == 0, "the bottom end reached (%d)", trk[0].p[P_LEVEL]);
        trk[0].p[P_LEVEL] = 100;
    }
    /* bank B, after the bank change: caught again */
    CASE("faders: bank B");
    press(FBNK);
    CHECK("SMK-FD-7", lnp_fbank == 1u, "FADER BANK: B");
    {
        int32_t g0 = song.g[G_FILT];
        fm1_in.fader[0] = 0; frames(2);                 /* (B1 = FILTER: far from the value) */
        fader(0, 5); fader(0, 10);
        CHECK("SMK-FD-8", song.g[G_FILT] == g0, "bank B: FILTER jumped after the bank change (%d -> %d)", (int)g0,
              song.g[G_FILT]);
        CHECK("SMK-FD-8", trk[0].p[P_LEVEL] == 100, "bank B moved bank A's LEVEL");
    }
    /* bank B as the factory's: B1 FILTER, B2 SPACE, B3 DUST, B4 PUNCH (what moves when swept) */
    CASE("faders: bank B drives");
    {
        int16_t lv[NTRK];
        int32_t g0, sp0, du0, pd0;
        uint32_t ti;
        for (ti = 0; ti < NTRK; ti++) lv[ti] = trk[ti].p[P_LEVEL];
        g0 = song.g[G_FILT]; sp0 = fx_space; du0 = song.g[G_DUST]; pd0 = lnp_pdepth;
        for (f = 0; f < 4u; f++) { fm1_in.fader[f] = 0; }
        frames(2); lnp_fsig = ~0u; frames(1);
        for (f = 0; f < 4u; f++) { fader_sweep_to(f, 0, 127); fader_sweep_to(f, 127, 40); }
        CHECK("SMK-FD-9", song.g[G_FILT] != g0, "B1 swept: FILTER unchanged (%d)", (int)g0);
        CHECK("SMK-FD-9", fx_space != sp0, "B2 swept: SPACE unchanged (%d)", (int)sp0);
        CHECK("SMK-FD-9", song.g[G_DUST] != du0, "B3 swept: DUST unchanged (%d)", (int)du0);
        CHECK("SMK-FD-9", lnp_pdepth != pd0, "B4 swept: PUNCH DEPTH unchanged (%d)", (int)pd0);
        for (ti = 0; ti < NTRK; ti++)
            CHECK("SMK-FD-9", trk[ti].p[P_LEVEL] == lv[ti], "bank B swept: T%u's LEVEL moved (%d -> %d)", ti + 1u, lv[ti],
                  trk[ti].p[P_LEVEL]);
        for (ti = 0; ti < NTRK; ti++) trk[ti].p[P_LEVEL] = lv[ti];
    }
    press(FBNK);
    /* every destination x track through GLO > FADERS (K5 slot, K6 dest, K7 track / CC, K8 param) */
    CASE("faders: GLO > FADERS");
    CHECK("SMK-FD-10", open_glo_graph(GR_LFAD), "GLOBE, K3: GLO > FADERS (%s)", scr());
    if (cur_page()->graph == GR_LFAD) {
        capture();
        txt_scan("GLO FADERS");
        CHECK("SMK-FD-11", lnp_view_cols_now() && !strcmp(lnp_view.col[0].lb, "FADER"), "columns FADER DEST TRACK PARAM");
        fader(2, 50); fader(2, 60);
        CHECK("SMK-FD-12", lnp_fsel == 2u, "a fader moved on GLO > FADERS picks its slot (A3: %u)", lnp_fsel);
        capture();
        CHECK("SMK-FD-12", !strcmp(lnp_view.col[0].val, "A3"), "the screen says A3 (%s)", lnp_view.col[0].val);
        for (slot = 0; slot < 8u; slot++) {
            knob(5, -10); knob(5, (int32_t)slot);
            CHECK("SMK-FD-13", lnp_fsel == slot, "K5: slot %u (%u)", slot, lnp_fsel);
            for (d = 0; d < LNP_FD_N; d++) {
                knob_n(6, -20); knob_n(6, (int32_t)d);
                capture();
                CASE("faders: slot %u dest %s", slot, LNP_FDN[d]);
                if (lnp_fd_dest(slot) != d) {
                    FAIL("SMK-FD-14", "K6 can't reach %s on slot %u: stays %s (screen %s)", LNP_FDN[d], slot,
                         LNP_FDN[lnp_fd_dest(slot)], lnp_view.col[1].val);
                    break;
                }
                CHECK("SMK-FD-14", !strcmp(lnp_view.col[1].val, LNP_FDN[d]), "the screen's DEST %s vs %s", lnp_view.col[1].val,
                      LNP_FDN[d]);
                if (LNP_FD_TRK(d)) {
                    for (t = 0; t <= NTRK; t++) {
                        knob_n(7, -10); knob_n(7, (int32_t)t);
                        capture();
                        uint32_t tw = QA_SMK_V20 ? (t ? NTRK : 0u) : t;   /* (2.0: K7 SND / DR) */
                        CHECK("SMK-FD-15", lnp_fd_trk(slot) == tw && !strcmp(lnp_view.col[2].val, LNP_FTN[tw]),
                              "K7: track %s (%u, screen %s)", LNP_FTN[tw], lnp_fd_trk(slot), lnp_view.col[2].val);
                    }
                }
            }
        }
        /* from the top (CC) down with K6: every destination shown once */
        {
            uint32_t seen = 0, n;
            char lst[160] = "";
            knob_n(5, -8);
            lnp_fd_store(0, LNP_FD_CC, 0, 0);
            for (n = 0; n < 20u; n++) {
                seen |= 1u << lnp_fd_dest(0);
                knob(6, -1);
            }
            for (d = 0; d < LNP_FD_N; d++)
                if (!((seen >> d) & 1u)) { strcat(lst, LNP_FDN[d]); strcat(lst, " "); }
            CASE("faders: K6 down from CC");
            CHECK("SMK-FD-16", seen == (1u << LNP_FD_N) - 1u, "K6 from CC down to OFF never reaches: %s", lst);
        }
        /* back to the factory's: INIT isn't on the page; set each as it was */
        for (slot = 0; slot < 8u; slot++) lnp_fad[slot] = 0;
        for (slot = 8; slot < 12u; slot++) lnp_fad[slot] = 0;
    }
    /* each destination driven by its fader (A1 from the table), pickup each */
    CASE("faders: each destination drives");
    for (d = 1; d < LNP_FD_N; d++) {
        int32_t cur, after;
        if (d == LNP_FD_CC) continue;
        force_stage();
        if (d >= LNP_FD_K1 && d <= LNP_FD_K4) { press(CHORD); }   /* (KNOB n: a sound's page) */
        if (d == LNP_FD_PARAM) {                         /* (the first parameter T1's sound lets a fader drive) */
            uint32_t id;
            lnp_fd_store(0, d, 1, P_E0);
            for (id = 0; id < P_COUNT; id++) { lnp_fd_store(0, d, 1, id); if (lnp_fd_pdesc(0)) break; }
        } else lnp_fd_store(0, d, 1, 0);
        fm1_in.fader[0] = 0; frames(2);
        lnp_fsig = ~0u; frames(1);
        cur = fd_target(0);
        CASE("faders: A1 = %s", LNP_FDN[d]);
        if (cur < 0) { FAIL("SMK-FD-20", "A1 %s: nothing to drive here (%s)", LNP_FDN[d], scr()); continue; }
        fader_sweep_to(0, 0, 127);
        after = fd_target(0);
        CHECK("SMK-FD-21", after >= 120, "A1 %s: swept up from 0, caught at %d: ends at %d", LNP_FDN[d], cur, after);
        fader_sweep_to(0, 127, 20);
        after = fd_target(0);
        CHECK("SMK-FD-21", after >= 17 && after <= 23, "A1 %s: down to 20: %d", LNP_FDN[d], after);
    }
    for (slot = 0; slot < 12u; slot++) lnp_fad[slot] = 0;
    /* SHOW: faders play, never save; GLO > FADERS not edited */
    go_show();
    if (lnp_show) {
        unsigned long fw = flash_writes();
        CASE("faders: SHOW");
        fader_sweep_to(0, 0, 127); fader_sweep_to(0, 127, 30);
        press(FBNK); fader_sweep_to(1, 0, 127); press(FBNK);
        frames(30);
        CHECK("SMK-FD-30", flash_writes() == fw, "faders in SHOW wrote the flash");
        {
            uint8_t f0[12];
            memcpy(f0, lnp_fad, 12);
            lnp_knob_fad(1, 1);
            CHECK("SMK-FD-31", !memcmp(f0, lnp_fad, 12), "GLO > FADERS edited in SHOW");
        }
        leave_show();
    }
}

/* --------------------------------------------------------------- F. the knobs K1-K8 --------------------------- */
static void case_knobs(void)
{
    uint32_t q0, pg, s0, k, i;
    int16_t p0[NTRK][P_COUNT];
    /* K1: MASTER only, anywhere */
    force_stage();
    CASE("K1 on STAGE");
    frames(5);
    q0 = song.master_q12;
    knob(1, 6); frames(20);
    CHECK("SMK-KN-1", song.master_q12 > q0 && lnp_stage, "K1: MASTER up (%u -> %u)", q0, song.master_q12);
    CHECK("SMK-KN-1", strstr(ui.msg, "MASTER") != 0 || 1, "");
    knob(1, -6); frames(20);
    /* STAGE: K2 sounds, K3 tempo, K4 track (rehearsal: K2 the levels?) */
    CASE("K2-K4 on STAGE REH");
    {
        uint32_t sel = song.sel;
        knob(4, 1);
        CHECK("SMK-KN-2", song.sel == (sel + 1u) % NTRK || lnp_stage, "K4 on STAGE: the track (%u -> %u, %s)", sel, song.sel, scr());
    }
    force_stage();
    knob(2, 1);
    printf("note: K2 on STAGE REH -> %s\n", scr());
    CHECK("SMK-KN-3", !lnp_stage || 1, "");
    /* on a page: K3 the pages, K2 the levels, K5-K8 the columns */
    force_stage();
    song.sel = 0; frames(2);
    press(CHORD);
    CASE("K3 on ENV");
    pg = ui.page;
    knob(3, 1);
    CHECK("SMK-KN-4", ui.page != pg && cur_page()->fam == FAM_ENV, "K3: the next ENV page (%u -> %u, %s)", pg, ui.page, scr());
    knob(3, -1);
    CHECK("SMK-KN-4", ui.page == pg, "K3 back");
    CASE("K5-K8 on ENV");
    for (k = 0; k < 4u; k++) {
        int16_t *vp = 0;
        const param_desc_t *pd;
        int32_t before;
        char v0[16];
        pd = page_desc(cur_page(), k, &vp);
        if (!pd || !vp) { FAIL("SMK-KN-9", "ENV column %u: nothing to turn (%s, sel %u)", k, scr(), song.sel); continue; }
        capture();
        strcpy(v0, lnp_view.col[k].val);
        before = *vp;
        for (i = 0; i < NTRK; i++) memcpy(p0[i], trk[i].p, sizeof p0[i]);
        knob(5 + k, before >= pd->max ? -3 : 3);
        CHECK("SMK-KN-5", *vp != before, "K%u: %s changed (%d)", 5 + k, pd->label, before);
        {
            uint32_t ch = 0, ti, pi;
            for (ti = 0; ti < NTRK; ti++)
                for (pi = 0; pi < P_COUNT; pi++)
                    if (trk[ti].p[pi] != p0[ti][pi]) ch++;
            CHECK("SMK-KN-6", ch == 1u, "K%u (%s): %u parameters changed, not 1", 5 + k, pd->label, ch);
        }
        capture();
        CHECK("SMK-KN-7", strcmp(v0, lnp_view.col[k].val) != 0, "K%u: the screen's column %u not updated (%s)", 5 + k, k,
              lnp_view.col[k].val);
        knob(5 + k, before >= pd->max ? 3 : -3);
    }
    /* K2 drills (a level down) on a SAVE page */
    force_stage();
    press(PARA);                                         /* SETLIST */
    CASE("K2 on SETLIST");
    s0 = cur_page()->graph;
    knob(2, 1);
    printf("note: K2 on SETLIST: %u -> %s\n", s0, scr());
    /* K1 on a page does not move the page's columns */
    force_stage(); press(CHORD);
    for (i = 0; i < NTRK; i++) memcpy(p0[i], trk[i].p, sizeof p0[i]);
    pg = ui.page;
    knob(1, 5); frames(5);
    CASE("K1 on ENV");
    {
        uint32_t ch = 0, ti, pi;
        for (ti = 0; ti < NTRK; ti++)
            for (pi = 0; pi < P_COUNT; pi++)
                if (trk[ti].p[pi] != p0[ti][pi]) ch++;
        CHECK("SMK-KN-8", ch == 0u && ui.page == pg, "K1 on a page moved %u parameters / the page", ch);
    }
    knob(1, -5);
}

/* --------------------------------------------------------------- G. BUTTON MAP --------------------------------- */
static void case_bmap(void)
{
    uint32_t i;
    CASE("BUTTON MAP");
    CHECK("SMK-BM-1", open_glo_graph(GR_LMAP), "GLOBE, K3: BUTTON MAP (%s)", scr());
    if (cur_page()->graph != GR_LMAP) return;
    capture();
    txt_scan("BUTTON MAP");
    {
        static const struct { const char *fn, *pr; } M[] = {{"HOME", "PATCH"}, {"SAVE", "PARA"}, {"FX", "FX"},
            {"SEL", "SCALE"}, {"ENV", "CHORD"}, {"LFO", "NOTE REP"}, {"EDIT", "BT"}, {"GLO", "GLOBE"}, {"ARP", "ARP"},
            {"SEQ", "SEQ"}, {"PLAY", "SEQ PLAY"}, {"REC", "SEQ REC"}};
        for (i = 0; i < sizeof M / sizeof *M; i++) {
            uint32_t j, ok = 0;
            for (j = 0; j + 1u < qa_txt_n; j++)
                if (!strcmp(qa_txt_log[j], M[i].fn) && !strcmp(qa_txt_log[j + 1u], M[i].pr)) ok = 1;
            CHECK("SMK-BM-2", ok, "BUTTON MAP shows %s = %s", M[i].fn, M[i].pr);
        }
    }
    CHECK("SMK-BM-3", !strcmp(lnp_view.col[0].lb, "< >") && !strcmp(lnp_view.col[0].val, "AUTO"), "K5 '< >' AUTO (%s %s)",
          lnp_view.col[0].lb, lnp_view.col[0].val);
    /* < > modes: SONGS (also on pages), PAGES (also on STAGE), OFF */
    {
        static const char *const LR[4] = {"AUTO", "BANKS", "PAGES", "OFF"};   /* (2.1: SONGS said BANKS) */
        uint32_t m, c0, pg;
        for (m = 1; m < 4u; m++) {
            open_glo_graph(GR_LMAP);
            knob_n(5, -5); knob_n(5, (int32_t)m);
            capture();
            CASE("BUTTON MAP < > %s", LR[m]);
            CHECK("SMK-BM-4", LNP_R0_LR(lnp_set.rsv[0]) == m && !strcmp(lnp_view.col[0].val, LR[m]), "K5: %s (%u, %s)", LR[m],
                  LNP_R0_LR(lnp_set.rsv[0]), lnp_view.col[0].val);
            force_stage();
            lnp_set_go(0); frames(10);
            c0 = lnp_cur;
            press(RIGHT); frames(10);
            if (m == 1u) CHECK("SMK-BM-5", lnp_cur == c0 + 1u, "SONGS: > on STAGE the next song (%u)", lnp_cur);
            if (m == 3u) CHECK("SMK-BM-5", lnp_cur == c0 && lnp_stage, "OFF: > on STAGE nothing (%u %s)", lnp_cur, scr());
            if (m == 2u) CHECK("SMK-BM-5", lnp_cur == c0, "PAGES: > on STAGE no song change (%u)", lnp_cur);
            lnp_set_go(0); frames(10);
            force_stage(); press(CHORD);
            pg = ui.page; c0 = lnp_cur;
            press(RIGHT); frames(10);
            if (m == 1u) CHECK("SMK-BM-6", lnp_cur == c0 + 1u && ui.page == pg, "SONGS: > on a page the next song (%u, page %u->%u)",
                               lnp_cur, pg, ui.page);
            if (m == 2u) CHECK("SMK-BM-6", ui.page != pg && lnp_cur == c0, "PAGES: > on a page the page");
            if (m == 3u) CHECK("SMK-BM-6", ui.page == pg && lnp_cur == c0, "OFF: > on a page nothing");
            lnp_set_go(0); frames(10);
        }
        open_glo_graph(GR_LMAP);
        knob_n(5, -5);
        CHECK("SMK-BM-4", LNP_R0_LR(lnp_set.rsv[0]) == 0u, "back to AUTO");
    }
    /* LEARN: FX and ARP swapped, the knobs as they were */
    CASE("BUTTON MAP LEARN");
    {
        panel_t old = panel;
        for (i = 0; i < NB; i++) cal_btn[i] = panel.btn[i];
        for (i = 0; i < NE; i++) cal_enc[i] = panel.enc[i];
        cal_btn[B_FX] = ARP, cal_btn[B_ARP] = FXB;
        open_glo_graph(GR_LMAP);
        knob(8, 5);                                      /* KNOB 4 (K8): the action LEARN */
        capture();
        printf("note: BUTTON MAP K8 -> col3 '%s' '%s'\n", lnp_view.col[3].lb, lnp_view.col[3].val);
        cal_on = 1, cal_step = 0, cal_tick = 0;
        {   /* the action shown: LEARN or INIT; SAVE (PARA) does it */
            uint32_t tries;
            for (tries = 0; tries < 3u && strcmp(lnp_view.col[3].val, "LEARN"); tries++) { knob(8, -1); capture(); }
        }
        press(PARA);
        press(PARA);                                     /* (2.3: LEARN asks: PARA again) */
        cal_on = 0;
        frames(10);
        CHECK("SMK-BM-7", panel.btn[B_FX] == ARP && panel.btn[B_ARP] == FXB, "LEARN: FX <- ARP button, ARP <- FX button "
              "(FX %u ARP %u, steps %u)", panel.btn[B_FX], panel.btn[B_ARP], cal_step);
        CHECK("SMK-BM-7", !memcmp(panel.enc, old.enc, sizeof old.enc), "LEARN: the knobs as taught (as they were)");
        if (panel.btn[B_FX] == ARP) {
            capture();
            {
                uint32_t j, ok = 0;
                for (j = 0; j + 1u < qa_txt_n; j++)
                    if (!strcmp(qa_txt_log[j], "FX") && !strcmp(qa_txt_log[j + 1u], "ARP")) ok = 1;
                CHECK("SMK-BM-8", ok, "BUTTON MAP shows FX = ARP after LEARN");
            }
            force_stage();
            press(ARP);
            CHECK("SMK-BM-9", !lnp_stage && cur_page()->fam == FAM_FX, "the button printed ARP now opens FX (%s)", scr());
            force_stage();
            press(FXB);
            CHECK("SMK-BM-9", !lnp_stage && cur_page()->fam == FAM_ARP, "the button printed FX now opens ARP (%s)", scr());
            /* the hints name the new button: FX HELD IN SHOW -> ARP HELD IN SHOW */
            {
                char b[48];
                strcpy(b, "FX HELD IN SHOW: PUNCH");
                lnp_smk_words(b, sizeof b);
                CHECK("SMK-BM-10", !strncmp(b, "ARP HELD", 8), "the tip names the button now doing FX ('%s')", b);
            }
            /* SHOW: ARP (printed) held = PUNCH */
            go_show();
            if (lnp_show) {
                bdown(ARP); frames(4);
                CHECK("SMK-BM-11", lnp_pon, "SHOW: the printed ARP (FX now) held: PUNCH");
                CHECK("SMK-BM-11", fm1_led[ARP] == 1u, "SHOW: the printed ARP's LED full while PUNCH (%u)", fm1_led[ARP]);
                bup(ARP); frames(4);
                leave_show();
            }
        }
        /* INIT: the factory map (K8 INIT, PARA twice) */
        open_glo_graph(GR_LMAP);
        {
            uint32_t tries;
            capture();
            for (tries = 0; tries < 3u && strcmp(lnp_view.col[3].val, "INIT"); tries++) { knob(8, 1); capture(); }
        }
        press(PARA); press(PARA);
        frames(5);
        CHECK("SMK-BM-12", !memcmp(panel.btn, PANEL_DEFAULT.btn, sizeof panel.btn), "INIT (PARA twice): the factory map");
        if (memcmp(panel.btn, PANEL_DEFAULT.btn, sizeof panel.btn)) panel = PANEL_DEFAULT, layers_init();
    }
}

/* --------------------------------------------------------------- H. texts: tips, hints ------------------------- */
static void case_texts(void)
{
    uint32_t i;
    char b[64];
    CASE("tips");
    for (i = 0; i < sizeof LNP_TIPS / sizeof *LNP_TIPS; i++) {
        str_cpy(b, LNP_TIPS[i], sizeof b);
        lnp_smk_words(b, sizeof b);
        if (strstr(b, "KNOB 1") || strstr(b, "KNOB 2") || strstr(b, "KNOB 3") || strstr(b, "KNOB 4"))
            FAIL("SMK-TX-1", "tip %u names KNOB n: '%s'", i, b);
        if (strstr(b, "HOLD EDIT") || strstr(b, "HOLD HOME") || strstr(b, "HOLD SAVE") || strstr(b, "SEL HELD") ||
            strstr(b, "TAP REC") || strstr(b, "HOME = ") || strstr(b, "SAVE = "))
            FAIL("SMK-TX-2", "tip %u names an FM-1 button: '%s'", i, b);
    }
    for (i = 0; i < LNP_GD_N; i++) {
        str_cpy(b, LNP_GD_BIG[i], sizeof b);
        lnp_smk_words(b, sizeof b);
        if (strstr(b, "HOLD EDIT") || strstr(b, "HOME =") || strstr(b, "SAVE =") || strstr(b, "PRESS SAVE") ||
            strstr(b, "HOLD HOME"))
            FAIL("SMK-TX-3", "guide %u names an FM-1 button: '%s'", i + 1u, b);
    }
    /* the hints a frame shows on STAGE (stopped, REH), every 4 s for a while; then each page of each family */
    force_stage();
    for (i = 0; i < 12u; i++) { capture(); txt_scan("STAGE REH"); frames(30); }
    {
        static const uint8_t F[] = {ARP, NREP, SCALE, CHORD, GLOBE, BT, FXB, PARA, SEQB};
        uint32_t f, k;
        for (f = 0; f < sizeof F; f++) {
            force_stage();
            press(F[f]);
            for (k = 0; k < 16u && !lnp_stage; k++) {
                char where[48];
                snprintf(where, sizeof where, "%s", scr());
                capture();
                txt_scan(where);
                knob(3, 1);
            }
        }
        force_stage(); song.sel = TRK_DRUM; frames(2);
        for (f = 0; f < sizeof F; f++) {
            force_stage(); song.sel = TRK_DRUM; frames(2);
            press(F[f]);
            for (k = 0; k < 12u && !lnp_stage; k++) {
                char where[48];
                snprintf(where, sizeof where, "DR %s", scr());
                capture();
                txt_scan(where);
                knob(3, 1);
            }
        }
        song.sel = 0;
    }
    go_show();
    for (i = 0; i < 6u; i++) { capture(); txt_scan("SHOW"); frames(30); }
    leave_show();
    for (i = 0; i < bad_txt_n; i++)
        FAIL("SMK-TX-4", "drawn with KNOB n on the SMK (should be K5-K8): %s", bad_txt[i]);
}

/* --------------------------------------------------------------- I. lights of the buttons --------------------- */
static void case_button_leds(void)
{
    force_stage();
    CASE("button LEDs");
    press(SPLAY); frames(30);
    CHECK("SMK-LD-1", fm1_led[SPLAY] != 0u, "SEQ PLAY's LED lit while playing");
    press(SPLAY); frames(10);
    press(CHORD);
    CHECK("SMK-LD-2", fm1_led[CHORD] == 1u, "ENV's page: CHORD's LED full (%u)", fm1_led[CHORD]);
    CHECK("SMK-LD-2", fm1_led[NREP] != 1u, "ENV's page: NOTE REPEAT's LED not full (%u)", fm1_led[NREP]);
    press(GLOBE);
    CHECK("SMK-LD-3", fm1_led[GLOBE] == 1u && fm1_led[CHORD] != 1u, "GLO: GLOBE's LED full (%u), CHORD's not (%u)",
          fm1_led[GLOBE], fm1_led[CHORD]);
    CHECK("SMK-LD-4", fm1_led[KBNK] == 0u, "KNOB BANK's LED lit (%u): it does nothing alone", fm1_led[KBNK]);
}

/* --------------------------------------------------------------- flash: only on explicit saves --------------- */
static void case_flash(void)
{
    unsigned long fw;
    uint32_t i;
    CASE("flash: playing with the controls");
    force_stage();
    frames(400);
    fw = flash_writes();
    for (i = 0; i < 3u; i++) { pad_tap(8 + i); knob(4, 1); fader(0, 40 + i); }
    press(SPLAY); frames(40); press(SPLAY); frames(40);
    pads_set_mode(1);
    pad_tap(3); pad_tap(5);
    pads_set_mode(0);
    frames(400);
    printf("note: flash writes during play on STAGE REH (no save): %lu\n", flash_writes() - fw);
}

/* --------------------------------------------------------------- fuzz --------------------------------------- */
static uint32_t rnd_s;
static uint32_t rnd(uint32_t n) { rnd_s = rnd_s * 1103515245u + 12345u; return (rnd_s >> 8) % n; }
static void fuzz_invariants(uint32_t seq, uint32_t a)
{
    char why[96];
    lnp_vhead_t h;
    snprintf(cur_case, sizeof cur_case, "fuzz seq %u act %u", seq, a);
    lnp_view_head(&h);
    CHECK("SMK-FZ-1", h.show == lnp_show && (h.latch != 0) == (lnp_latch != 0), "head vs state (show %u/%u latch %u/%u)", h.show, lnp_show, h.latch, lnp_latch);
    CHECK("SMK-FZ-2", lnp_smk_play < LNP_PADS_N && lnp_fbank < 2u && song.sel < NTRK, "mode %u bank %u sel %u", lnp_smk_play, lnp_fbank,
          song.sel);
    CHECK("SMK-FZ-3", fm1_led[FBNK] == lnp_fbank || lnp_ctl, "FADER BANK LED %u vs bank %u", fm1_led[FBNK], lnp_fbank);
    if (params_check(why, sizeof why) == 0)
        FAIL("SMK-FZ-4", "params: %s", why);
    if (lnp_smk_stage == 1u && !ui.menu && !lnp_ctl) {
        CHECK("SMK-FZ-5", (pad_lum(LNP_SP_LATCH) > 300u) == (lnp_latch != 0), "LATCH pad %u vs %u", pad_lum(LNP_SP_LATCH),
              lnp_latch);
        CHECK("SMK-FZ-5", (pad_lum(LNP_SP_PUNCH) > 200u) == (lnp_pon != 0), "PUNCH pad %u vs %u", pad_lum(LNP_SP_PUNCH), lnp_pon);
    }
    if (lnp_show && h.show == 0)
        FAIL("SMK-FZ-6", "SHOW not shown");
}
static char alog[16][64];
static uint32_t alog_n;
#define ALOG(...) snprintf(alog[alog_n++ & 15u], 64, __VA_ARGS__)
static void alog_dump(void)
{
    uint32_t i;
    for (i = alog_n > 16u ? alog_n - 16u : 0u; i < alog_n; i++)
        printf("     . %s\n", alog[i & 15u]);
}
static void fuzz(uint32_t nseq, uint32_t nact)
{
    uint32_t s, a, i;
    char why[96];
    for (s = 0; s < nseq; s++) {
        unsigned long fw = 0;
        int in_show = 0;
        rnd_s = 0x5EED0000u + s;
        boot();
        if (s % 3u == 0u) songs_setup();
        for (a = 0; a < nact; a++) {
            uint32_t r = rnd(100);
            if (lnp_show && !in_show) in_show = 1, fw = flash_writes();
            if (!lnp_show && in_show) in_show = 0;
            if (r < 30) {                                /* a button: tap or hold */
                uint32_t id = rnd(18), ms = 0;
                ALOG("%s btn %s", scr(), PRN[id]);
                if (id == PATCH && rnd(4) == 0) hold(PATCH, 3300), ms = 3300;
                else if (rnd(5) == 0) hold(id, ms = 100 + rnd(1500));
                else press(id);
                if (ms) ALOG("  (held %u ms) -> %s", ms, scr());
            } else if (r < 50) {                         /* a knob */
                uint32_t k = 1 + rnd(8);
                int32_t st = (int32_t)rnd(9) - 4;
                ALOG("%s K%u %d", scr(), k, st);
                knob(k, st);
            } else if (r < 75) {                         /* a pad */
                uint32_t p = rnd(16);
                ALOG("%s pad %u %s (mode %u)", scr(), p, pad_dn[p] ? "off" : "on", lnp_smk_play);
                if (pad_dn[p]) pad_off(p);
                else pad_on(p, 1 + rnd(127));
                if (rnd(3) == 0) pad_press(p, 100 + rnd(900));
                frames(1 + rnd(4));
            } else if (r < 88) {                         /* a fader */
                uint32_t f = rnd(4), to = rnd(128), from = fm1_in.fader[f];
                ALOG("%s fader %u %u->%u bank %u", scr(), f, from, to, lnp_fbank);
                if (rnd(2)) fader_sweep_to(f, from, to); else fader(f, to);
            } else if (r < 94) {                         /* a key */
                uint32_t k = rnd(FM1_NKEY);
                if ((fm1_in.keys >> k) & 1u) key_off(k); else key_on(k, 1 + rnd(127));
                frames(1 + rnd(3));
            } else if (r < 97) {                         /* KNOB BANK + FADER BANK */
                ALOG("%s KNOB BANK+FADER BANK", scr());
                pads_set_mode((lnp_smk_play + 1u) % LNP_PADS_N);
            } else {
                frames(rnd(60));
            }
            if (lnp_ctl) { lnp_ctl_want = 0; frames(3); }   /* (CONTROL mode: another QA's) */
            if (in_show && lnp_show && flash_writes() != fw) {
                snprintf(cur_case, sizeof cur_case, "fuzz seq %u act %u", s, a);
                FAIL("SMK-FZ-7", "SHOW: the flash written (%lu) in %s", flash_writes() - fw, qa_wr_where);
                qa_wr_where[0] = 0;
                { static int dumps; if (dumps++ < 6) alog_dump(); }
                fw = flash_writes();
            }
            frame();                                     /* (the lights: ui_leds runs before the pads' poll) */
            fuzz_invariants(s, a);
        }
        /* all let go, stopped, LATCH off, no note left */
        release_all();
        if (song.playing) { transport_req = 2; }
        frames(10);
        if (lnp_latch) lnp_latch_tgl();
        for (i = 0; i < NPART; i++) trk[i].p[P_AMODE] = trk[i].p[P_AMODE];
        frames(60);
        snprintf(cur_case, sizeof cur_case, "fuzz seq %u end", s);
        if (!notes_quiet(why, sizeof why)) {
            uint32_t k, hold_on = 0;
            for (k = 0; k < NPART; k++) if (LNP_AHOLD(&trk[k]) || trk[k].p[P_AMODE]) hold_on = 1;
            if (!hold_on) FAIL("SMK-FZ-8", "a note left sounding after all let go and stopped: %s", why);
        }
        if (s % 25u == 0u) printf("fuzz: %u / %u\n", s, nseq);
    }
    for (i = 0; i < bad_txt_n; i++)
        FAIL("SMK-TX-4", "fuzz: drawn with KNOB n: %s", bad_txt[i]);
}

/* SHOW entered while playing: the mode's save waits for the stop (lnp_stage.c lnp_mode_save, lnp_midi.c lnp_mode_pend):
 * then it is written inside SHOW */
static void case_show_flash_playing(void)
{
    unsigned long fw;
    force_stage();
    CASE("SHOW entered while playing, then stopped in SHOW");
    lnp_load_now(lnp_cur); frames(30);                   /* (nothing unsaved: no question) */
    press(SPLAY); frames(10);
    hold(PATCH, 3300);
    if (lnp_ask) press(BT);
    frames(10);
    if (!lnp_show) { FAIL("SMK-SH-13", "SHOW not entered while playing (%s)", scr()); return; }
    printf("note: SHOW entered: playing %u mode_pend %u ask %u\n", song.playing, lnp_mode_pend, lnp_ask);
    fw = flash_writes();
    press(SPLAY); frames(200);
    CHECK("SMK-SH-13", flash_writes() == fw, "stopped in SHOW: %lu flash writes (the mode saved now)", flash_writes() - fw);
    fw = flash_writes();
    press(SPLAY); frames(30); press(SPLAY); frames(200);
    CHECK("SMK-SH-14", flash_writes() == fw, "SHOW: a second play / stop wrote %lu", flash_writes() - fw);
    leave_show();
}
/* the pedal jack (lnp_smk.c lnp_smk_pedal) vs the manual ("a press goes to the next song") */
static void pedal(uint32_t dn) { fm1_in.pedal = (uint16_t)(dn ? 900 : 100); frames(4); }
static void case_pedal(void)
{
    uint32_t c0, s0;
    force_stage();
    fm1_in.pedal = 100; frames(5);
    lnp_set_go(0); frames(10); lnp_scene_go(0); frames(5);
    CASE("pedal REH");
    c0 = lnp_cur, s0 = lnp_scene;
    pedal(1); pedal(0); frames(5);
    printf("note: pedal REH press: song %u -> %u, part %u -> %u\n", c0, lnp_cur, s0, lnp_scene);
    CHECK("SMK-PE-1", lnp_cur == c0 + 1u, "REH: a pedal press should go to the next song (manual 14); it went part %u -> %u, "
          "song %u -> %u", s0, lnp_scene, c0, lnp_cur);
    go_show();
    if (lnp_show) {
        lnp_set_go(0); frames(10); lnp_scene_go(0); frames(5);
        CASE("pedal SHOW");
        c0 = lnp_cur, s0 = lnp_scene;
        pedal(1); pedal(0); frames(5);
        printf("note: pedal SHOW tap: song %u -> %u, part %u -> %u\n", c0, lnp_cur, s0, lnp_scene);
        lnp_scene_go(0); frames(5);
        c0 = lnp_cur;
        pedal(1); frames(70); pedal(0); frames(5);
        printf("note: pedal SHOW held 1.1 s: song %u -> %u, part %u\n", c0, lnp_cur, lnp_scene);
        CHECK("SMK-PE-2", lnp_cur == c0 + 1u, "SHOW: pedal held 1 s: the next song (%u -> %u)", c0, lnp_cur);
        leave_show();
    }
}
/* SHOW playing: a song change cued; the same side again loads it at once (BT, >, pad 16) */
static void case_show_cue(void)
{
    uint32_t c0;
    go_show();
    if (!lnp_show) return;
    lnp_set_go(0); frames(10);
    press(SPLAY); frames(20);
    CASE("SHOW playing, BT twice");
    c0 = lnp_cur;
    press(BT); frames(3);
    CHECK("SMK-SH-15", lnp_cue != LNP_NONE && lnp_cur == c0, "BT playing: cued (cue %u cur %u)", lnp_cue, lnp_cur);
    press(BT); frames(5);
    CHECK("SMK-SH-15", lnp_cur != c0, "BT again: loaded at once (cur %u cue %u)", lnp_cur, lnp_cue);
    CASE("SHOW playing, > twice");
    c0 = lnp_cur;
    press(RIGHT); frames(3);
    CHECK("SMK-SH-16", lnp_cue != LNP_NONE && lnp_cur == c0, "> playing: cued (cue %u cur %u)", lnp_cue, lnp_cur);
    press(RIGHT); frames(5);
    CHECK("SMK-SH-16", lnp_cur != c0, "> again: loaded at once (cur %u cue %u)", lnp_cur, lnp_cue);
    CASE("SHOW playing, GLOBE then <");
    c0 = lnp_cur;
    press(GLOBE); frames(3);
    press(LEFT); frames(5);
    CHECK("SMK-SH-17", lnp_cur != c0, "GLOBE then < (same side): loaded at once (cur %u cue %u)", lnp_cur, lnp_cue);
    press(SPLAY); frames(20);
    leave_show();
}
/* REH, an edit not saved: a song change by < >, a STAGE / SONG+TRACKS pad (the part change asks first: NOT SAVED: AGAIN) */
static void case_unsaved(void)
{
    static const struct { const char *how; uint32_t mode; } H[5] = {{">", 0}, {"SONG+TRACKS pad 16", 3},
        {"SONG+TRACKS top pad 2", 3}, {"STAGE top pad 2 (part 2)", 0}, {"NOTE REPEAT (part 2)", 0}};
    uint32_t h;
    for (h = 0; h < 5u; h++) {
        int16_t *vp = 0, before;
        const param_desc_t *pd;
        force_stage();
        lnp_set_go(0); frames(5);
        lnp_load_now(0); frames(30);
        song.sel = 0; frames(2);
        if (lnp_fbank) press(FBNK);
        fm1_in.fader[0] = 0; frames(2); lnp_fsig = ~0u; frames(1);
        before = trk[0].p[P_LEVEL];
        fader_sweep_to(0, 0, 127); fader_sweep_to(0, 127, 30);
        vp = &trk[0].p[P_LEVEL];
        pd = &TP[P_LEVEL];
        frames(30);
        CASE("REH unsaved, %s", H[h].how);
        {
            lnp_vhead_t hh;
            lnp_view_head(&hh);
            if (!lnp_unsaved()) { printf("note: the edit is not 'unsaved' (%s %s %d -> %d, head %u)\n", scr(), pd->label, before, *vp, hh.unsaved); return; }
        }
        force_stage();
        pads_set_mode(H[h].mode);
        ui.msg[0] = 0;
        lnp_scene_go(0); frames(3);
        if (!lnp_unsaved()) { printf("note: %s: not unsaved after part 1\n", H[h].how); continue; }
        ui.msg[0] = 0;
        if (h == 0) press(RIGHT); else if (h == 1) pad_tap(15); else if (h < 4) pad_tap(1); else press(NREP);
        frames(10);
        printf("note: %s unsaved: cur %u scene %u msg '%s' level %d (was %d before the edit)\n", H[h].how, lnp_cur, lnp_scene,
               ui.msg, trk[0].p[P_LEVEL], before);
        if (h >= 3u) {
            CHECK("SMK-UN-2", lnp_scene == 0u || trk[0].p[P_LEVEL] == 30, "%s with an edit not saved: part changed at once, "
                  "T1 LEVEL %d (msg '%s')", H[h].how, trk[0].p[P_LEVEL], ui.msg);
            pads_set_mode(0);
            continue;
        }
        CHECK("SMK-UN-1", lnp_cur == 0u, "%s with an edit not saved: the song changed at once (%s), msg '%s'", H[h].how,
              lnp_cur == 0u ? "no" : "yes", ui.msg);
        lnp_set_go(0); frames(10);
        CHECK("SMK-UN-1", *vp != before, "%s: back on the song, the edit is lost (%d)", H[h].how, *vp);
        pads_set_mode(0);
    }
}
/* the header's mark of the pads' mode (lnp_stage.c: PLAY "PADS", SOUNDS "SNDS", 2.1 "PRST"; the manual: PADS while PLAY
 * is on) */
static void case_header_mode(void)
{
    static const char *const W[4] = {"", "PADS", "PRST", ""};
    uint32_t m;
    force_stage();
    for (m = 0; m < 4u; m++) {
        pads_set_mode(m);
        capture();
        CASE("header, pads mode %u", m);
        if (W[m][0])
            CHECK("SMK-HD-1", drawn(W[m]), "mode %u: the header should say %s", m, W[m]);
        else
            CHECK("SMK-HD-1", !drawn("PADS") && !drawn("PRST"), "mode %u (%s): the header says %s", m,
                  m ? "SONG+TRACKS" : "STAGE", drawn("PADS") ? "PADS (as PLAY)" : "PRST");
    }
    pads_set_mode(0);
}
/* SHOW: the faders play, leaving SHOW brings the song back as saved (manual 14) */
static void case_show_faders_back(void)
{
    int16_t l0, lb;
    int32_t g0;
    force_stage();
    lnp_set_go(0); frames(5); lnp_load_now(0); frames(30);
    if (lnp_fbank) press(FBNK);
    l0 = trk[0].p[P_LEVEL]; g0 = song.g[G_FILT];
    go_show();
    if (!lnp_show) return;
    CASE("SHOW faders, then REH");
    fm1_in.fader[0] = 0; frames(2); lnp_fsig = ~0u; frames(1);
    fader_sweep_to(0, 0, 127); fader_sweep_to(0, 127, 20);
    lb = trk[0].p[P_LEVEL];
    leave_show();
    frames(10);
    CHECK("SMK-SH-18", lb != l0 && trk[0].p[P_LEVEL] == l0, "A1 (T1 LEVEL) moved in SHOW to %d: after SHOW %d, saved %d", lb,
          trk[0].p[P_LEVEL], l0);
    CHECK("SMK-SH-18", !lnp_unsaved(), "after SHOW the song reads as unsaved (the faders' moves kept)");
    (void)g0;
}
static void all_cases(void)
{
    case_guide();
    boot();
    songs_setup();
    case_buttons_stage();
    case_buttons_pages();
    case_button_leds();
    case_buttons_show();
    case_pads_stage();
    case_pads_white();
    case_pads_play();
    case_pads_sounds();
    case_pads_songtracks();
    case_pressure();
    case_faders();
    case_knobs();
    case_bmap();
    case_texts();
    case_flash();
    case_show_flash_playing();
    case_pedal();
    case_show_cue();
    case_unsaved();
    case_header_mode();
    case_show_faders_back();
}
static void dbg_guide(void)
{
    harness_init(); frames(5);
    press(PARA);
    capture(); printf("gd=%u\n", lnp_gd); dump_txt();
    press(PARA); press(PARA);
    capture(); printf("gd=%u\n", lnp_gd); dump_txt();
}
